using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using System.Text.Json.Nodes;
using Ck2Net.Api;

namespace Ck2Net.Surface;

internal static partial class Validate
{
    /// <summary>One FAIL line per failing row, after the table it appeared in, and one note per assumed row saying what would have to be checked for it to become evidence.</summary>
    private static void Settle(string where, List<string[]> rows)
    {
        foreach (string[] row in rows)
        {
            if (row[^1] == "ok")
                continue;
            if (row[^1] == "assumption")
            {
                AssumptionNote(where, row[0]);
                continue;
            }

            _failures++;
            Console.WriteLine($"  FAIL  {where} {row[0]}: expected {row[1]}, observed {row[2]}");
        }
    }

    /// <summary>The two kinds whose equality is written by the dumper itself: it writes record.id and record.ord from one index, so comparing them proves nothing.</summary>
    private static void AssumptionNote(string where, string claim)
    {
        if (claim != "id == ord")
            return;

        string why = where switch
        {
            "title" => "this corpus's header carries no checks.title_id_words: the title walk compares the " +
                "record's +0x18 word with the slot index and records the count there, so a " +
                "corpus dumped after that block is answered, and this one is not checked",
            "province" => "the dumper writes record.id and record.ord from one index; " +
                "the engine's own walk is what makes the index the province id, and no row checks it",
            _ => "the dump cannot contradict this claim",
        };

        Console.WriteLine($"     assumption  {where} {claim}: {why}. A dumper assert would make it evidence.");
    }

    private static void Table(string[] head, List<string[]> rows)
    {
        var widths = new int[head.Length];
        for (int i = 0; i < head.Length; i++)
            widths[i] = head[i].Length;
        foreach (string[] row in rows)
        {
            for (int i = 0; i < head.Length && i < row.Length; i++)
                widths[i] = Math.Max(widths[i], row[i].Length);
        }

        PrintLine(head, widths);
        PrintLine(widths.Select(w => new string('-', w)).ToArray(), widths);
        foreach (string[] row in rows)
            PrintLine(row, widths);
    }

    private static void PrintLine(IReadOnlyList<string> cells, int[] widths)
    {
        var text = new StringBuilder("  ");
        for (int i = 0; i < widths.Length; i++)
        {
            string cell = i < cells.Count ? cells[i] : string.Empty;
            text.Append(cell.PadRight(widths[i]));
            if (i < widths.Length - 1)
                text.Append("  ");
        }

        Console.WriteLine(text.ToString().TrimEnd());
    }

    /// <summary>One manifest line's cells; every field that holds a comma is quoted.</summary>
    private static string[] SplitCsv(string line)
    {
        var cells = new List<string>();
        var cell = new StringBuilder();
        bool quoted = false;
        for (int i = 0; i < line.Length; i++)
        {
            char c = line[i];
            if (quoted)
            {
                if (c != '"')
                    cell.Append(c);
                else if (i + 1 < line.Length && line[i + 1] == '"')
                {
                    cell.Append('"');
                    i++;
                }
                else
                {
                    quoted = false;
                }
            }
            else if (c == '"')
            {
                quoted = true;
            }
            else if (c == ',')
            {
                cells.Add(cell.ToString());
                cell.Clear();
            }
            else
            {
                cell.Append(c);
            }
        }

        cells.Add(cell.ToString());
        return cells.ToArray();
    }

    private static string Cell(string[] cells, int index) =>
        index >= 0 && index < cells.Length ? cells[index] : string.Empty;

    /// <summary>The members a caller can name on the type - properties, methods, fields and events, in ordinal order.</summary>
    private static List<Member> PublicMembers(Type type)
    {
        var members = new List<Member>();
        foreach (PropertyInfo property in type.GetProperties(PublicDeclared))
        {
            members.Add(new Member(property.Name, property.Name + " : " + Shape(property.PropertyType) + " [" +
                (property.GetMethod is { IsPublic: true } ? "get" : "-") +
                (property.SetMethod is { IsPublic: true } ? "; set" : string.Empty) + "]"));
        }

        foreach (MethodInfo method in type.GetMethods(PublicDeclared))
        {
            if (method.IsSpecialName)
                continue;
            members.Add(new Member(method.Name, method.Name + "(" +
                string.Join(", ", method.GetParameters().Select(p => Shape(p.ParameterType))) +
                ") : " + Shape(method.ReturnType)));
        }

        foreach (FieldInfo field in type.GetFields(PublicDeclared))
            members.Add(new Member(field.Name, field.Name + " : " + Shape(field.FieldType)));
        foreach (EventInfo @event in type.GetEvents(PublicDeclared))
            members.Add(new Member(@event.Name, @event.Name + " : event"));

        members.Sort((left, right) => string.CompareOrdinal(left.Shape, right.Shape));
        return members;
    }

    private sealed class Member
    {
        internal Member(string name, string shape)
        {
            Name = name;
            Shape = shape;
        }

        internal string Name { get; }

        /// <summary>The member as a caller sees it, e.g. Name : string [get].</summary>
        internal string Shape { get; }
    }

    private static string Shape(Type? type)
    {
        if (type is null)
            return "?";
        if (type.IsArray)
            return Shape(type.GetElementType()) + "[]";
        if (type.IsGenericType)
        {
            string name = type.Name;
            int tick = name.IndexOf('`');
            if (tick >= 0)
                name = name[..tick];
            return name + "<" + string.Join(", ", type.GetGenericArguments().Select(Shape)) + ">";
        }

        return type == typeof(void) ? "void"
            : type == typeof(int) ? "int"
            : type == typeof(bool) ? "bool"
            : type == typeof(string) ? "string"
            : type.Namespace == "System" ? type.Name
            : type.Name;
    }

    private static string TypeKind(Type type) =>
        type.IsEnum ? "enum"
        : type.IsInterface ? "interface"
        : type.IsValueType ? "struct"
        : "class";
}
