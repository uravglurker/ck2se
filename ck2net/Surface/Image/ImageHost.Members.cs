using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api;

namespace Ck2Net.Surface;

internal sealed unsafe partial class ImageHost
{
    /// <summary>ABI entry 23 against the image.</summary>
    private int BaseRead(nint objectPointer, int entity, int member, int witness, long* outValue)
    {
        if (outValue == null)
            return -1;
        *outValue = 0;
        MembersTable.Row? row = Rows.RowAt(member);
        if (row is null)
        {
            Refuse("BaseRead", $"member {member} is not a row of this manifest ({Rows.Count} rows)");
            return -1;
        }
        if (row.Member != member || row.Entity != entity)
        {
            Refuse("BaseRead", $"member {member} is {row.Label} of entity {row.Entity}, not of entity {entity}");
            return -1;
        }
        if (row.GetWitness != witness)
        {
            Refuse("BaseRead", $"{row.Label}'s witness is {row.GetWitness}, the caller sent {witness}");
            return -1;
        }

        int code = ReadRow(row, objectPointer, out long value, out _);
        if (code == 1)
            *outValue = value;
        return code;
    }

    /// <summary>ABI entry 23 through a managed call, for the harness: the same row match and the same path walk.</summary>
    internal int ReadMember(nint objectPointer, int entity, int member, int witness, out long value)
    {
        long answer = 0;
        int code = BaseRead(objectPointer, entity, member, witness, &answer);
        value = answer;
        return code;
    }

    /// <summary>One row's path walked over the image, the one reader both the ABI entry and the runner use: a deref to null is the empty answer (0).</summary>
    internal int ReadRow(MembersTable.Row row, nint objectPointer, out long value, out long address)
    {
        int code = ReadRow(row, objectPointer, out value, out _, out address);
        return code;
    }

    /// <summary>The same read, with the name a name row decoded: text is null for a row that holds a number.</summary>
    internal int ReadRow(MembersTable.Row row, nint objectPointer, out long value, out string? text, out long address)
    {
        value = 0;
        text = null;
        address = (long)objectPointer;
        if (row.Hand)
            return ReadHandRow(row, objectPointer, out value, out text, out address);
        if (!row.Wired)
        {
            Refuse("BaseRead", row.Label + ": " + row.UnwiredReason);
            return -1;
        }
        if (objectPointer == 0)
            return 0;

        long at = (long)objectPointer;
        foreach (MembersTable.Step step in row.Steps)
        {
            switch (step.Kind)
            {
                case MembersTable.StepAdd:
                    at += step.Operand;
                    break;
                case MembersTable.StepDeref:
                    if (!_image.TryReadU64(at, out ulong next, out string deref))
                    {
                        address = at;
                        return Unreadable(row, at, deref);
                    }
                    if (next == 0)
                        return 0;
                    at = (long)next;
                    break;
                case MembersTable.StepLoad:
                    if (!ReadTyped(at, (byte)step.Operand, out value, out string load))
                    {
                        address = at;
                        return Unreadable(row, at, load);
                    }
                    address = at;
                    break;
                case MembersTable.StepMask:
                    value &= step.Operand;
                    break;
                case MembersTable.StepDateYear:
                    value = YearOfPackedDate(value);
                    break;
                case MembersTable.StepCall:
                    Refuse("BaseRead", row.Label + ": the path calls an engine function, which an image cannot run");
                    return -1;
                default:
                    Refuse("BaseRead", row.Label + ": unknown step kind " + step.Kind);
                    return -1;
            }
        }

        return 1;
    }

    private int Unreadable(MembersTable.Row row, long address, string refusal)
    {
        Refuse("BaseRead", $"{row.Label} (path {row.Path}): {refusal}");
        return -1;
    }

    /// <summary>A packed CK2 date counts days from 43800000 in 24-hour units, 365 days a year. 0x140B6A670#L17</summary>
    private static long YearOfPackedDate(long packed)
    {
        long days = (packed - 43800000) / 24;
        return (int)((double)days / 365.0);
    }

    /// <summary>The native terminal load: the width's value, sign- or zero-extended, a float's bits in the low 32.</summary>
    private bool ReadTyped(long address, byte type, out long value, out string refusal)
    {
        value = 0;
        int width = type switch
        {
            MembersTable.TypeI8 or MembersTable.TypeU8 => 1,
            MembersTable.TypeI16 or MembersTable.TypeU16 => 2,
            MembersTable.TypeI32 or MembersTable.TypeU32 or MembersTable.TypeF32 => 4,
            MembersTable.TypeI64 or MembersTable.TypeU64 or MembersTable.TypePtr => 8,
            _ => 0,
        };
        if (width == 0)
        {
            refusal = $"terminal type {type} is not a load";
            return false;
        }
        if (!_image.TryRead(address, width, out byte[]? bytes, out refusal))
            return false;

        value = type switch
        {
            MembersTable.TypeI8 => unchecked((sbyte)bytes![0]),
            MembersTable.TypeU8 => bytes![0],
            MembersTable.TypeI16 => BitConverter.ToInt16(bytes!, 0),
            MembersTable.TypeU16 => BitConverter.ToUInt16(bytes!, 0),
            MembersTable.TypeI32 => BitConverter.ToInt32(bytes!, 0),
            MembersTable.TypeU32 => BitConverter.ToUInt32(bytes!, 0),
            MembersTable.TypeF32 => BitConverter.ToUInt32(bytes!, 0),
            MembersTable.TypeI64 => BitConverter.ToInt64(bytes!, 0),
            MembersTable.TypeU64 => unchecked((long)BitConverter.ToUInt64(bytes!, 0)),
            _ => unchecked((long)BitConverter.ToUInt64(bytes!, 0)),
        };
        return true;
    }

    /// <summary>The rows of one Base the pass reads: the native rows, then every hand row this host implements.</summary>
    internal List<MembersTable.Row> RowsFor(int entity) => RowsFor(entity, out _);

    /// <summary>The same rows, and how many hand rows of this Base the host cannot answer.</summary>
    internal List<MembersTable.Row> RowsFor(int entity, out int unavailable)
    {
        List<MembersTable.Row> rows = Rows.RowsOf(entity);
        var unserved = new List<string>();
        foreach (MembersTable.Row row in Rows.HandRowsOf(entity))
        {
            if (_hand.ContainsKey(row.Label))
                rows.Add(row);
            else
                unserved.Add(row.Label);
        }

        foreach (MembersTable.Row row in Rows.BagRowsOf(entity))
            rows.Add(row);

        unavailable = unserved.Count;
        NoteUnserved(unserved);
        return rows;
    }

    /// <summary>Whether this host carries the implementation a hand row names.</summary>
    internal bool Serves(MembersTable.Row row) => row.Hand && _hand.ContainsKey(row.Label);

    private void NoteUnserved(List<string> labels)
    {
        if (labels.Count == 0 || !_said.Add("hand-unserved"))
            return;
        int named = Math.Min(labels.Count, 8);
        string list = string.Join(", ", labels.GetRange(0, named));
        Write(1, "ck2net image host: " + labels.Count + " hand row(s) are unavailable in an image - the " +
            "offline host carries no implementation for " + list +
            (labels.Count > named ? ", ..." : string.Empty) +
            " - they are not read and no cell of them is counted");
    }

    private int ReadHandRow(MembersTable.Row row, nint pointer, out long value, out string? text, out long address)
    {
        value = 0;
        text = null;
        address = (long)pointer;
        if (!_hand.TryGetValue(row.Label, out HandRead? read))
        {
            Refuse("BaseRead", row.Label + ": the offline host carries no implementation for this hand member");
            return -1;
        }
        if (pointer == 0)
            return 0;

        HandAnswer answer = read(row, pointer);
        value = answer.Value;
        text = answer.Text;
        address = answer.Address;
        return answer.Code;
    }

    private HandAnswer RefuseHand(MembersTable.Row row, string why) => RefuseHand(row.Label, why);

    private HandAnswer RefuseHand(string entry, string why)
    {
        Refuse("BaseRead", entry + ": " + why);
        return new HandAnswer(-1, 0, null, 0);
    }
}
