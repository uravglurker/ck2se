using System;

namespace Ck2se.Tools;

internal static class Program
{
    private const string Usage =
        "usage: Ck2se.Tools <command> [options]\n" +
        "  gen-abi [--check]\n" +
        "  gen-content [--check]\n" +
        "  gen-base-types [--check] [--coverage] [--scaffold]\n" +
        "  gen-scope-links [--check]\n" +
        "  gen-override-table [--check]\n" +
        "  gen-key-precedence [--check]\n" +
        "  gen-keybind-actions [--check]\n" +
        "  gen-keybind-actions --refresh --game <CK2 install folder> [--out <csv>] [--check]\n" +
        "  gen-native-keys [--check] [--coverage]\n" +
        "  import-base-members [--check]\n" +
        "  import-ck2al-names [--check]\n" +
        "  check-base-coverage\n" +
        "  ck2al-generate --exe <CK2game.exe> [options]\n" +
        "  ck2al-ledger-test <CK2game.exe>";

    public static int Main(string[] args)
    {
        Console.Out.NewLine = "\n";
        Console.Error.NewLine = "\n";
        if (args.Length == 0 || args[0] == "--help" || args[0] == "-h")
        {
            Console.WriteLine(Usage);
            return args.Length == 0 ? 2 : 0;
        }

        string command = args[0];
        string[] flags = args[1..];
        try
        {
            string root = ToolCommon.FindRepoRoot();
            switch (command)
            {
                case "gen-abi":
                    return GenAbi.Run(root, flags);
                case "gen-content":
                    return GenContent.Run(root, flags);
                case "gen-base-types":
                    return GenBaseTypes.Run(root, flags);
                case "gen-native-keys":
                    return GenNativeKeys.Run(root, flags);
                case "import-base-members":
                    return ImportBaseMembers.Run(root, flags);
                case "import-ck2al-names":
                    return ImportCk2alNames.Run(root, flags);
                case "gen-scope-links":
                    return GenScopeLinks.Run(root, flags);
                case "gen-override-table":
                    return GenOverrideTable.Run(root, flags);
                case "gen-key-precedence":
                    return GenKeyPrecedence.Run(root, flags);
                case "gen-keybind-actions":
                    return GenKeybindActions.Run(root, flags);
                case "check-base-coverage":
                    return CheckBaseCoverage.Run(root, flags);
                case "ck2al-generate":
                    return Ck2AlGenerate.Run(root, flags);
                case "ck2al-ledger-test":
                    return Ck2AlLedgerTest.Run(root, flags);
                default:
                    Console.Error.WriteLine($"unknown command '{command}'; {Usage}");
                    return 2;
            }
        }
        catch (ToolException ex)
        {
            Console.Error.WriteLine(ex.Message);
            return 1;
        }
    }
}
