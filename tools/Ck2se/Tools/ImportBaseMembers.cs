using System.Linq;

namespace Ck2se.Tools;

public static class ImportBaseMembers
{
    public static int Run(string root, string[] flags)
    {
        bool check = flags.Contains("--check");
        var sources = new ImportBaseMembersSources(root);
        ImportRowsResult state = ImportBaseMembersRows.BuildRows(sources);
        return ImportBaseMembersOutput.PublishRun(sources, state, check);
    }
}
