using System;

namespace Ck2se.ToolsTests;

internal static class Program
{
    private static int Main(string[] args)
    {
        _ = args;
        Console.Out.NewLine = "\n";
        var runner = new TestRunner();
        BaseTypesTests.Register(runner);
        CensusKindMapTests.Register(runner);
        Ck2alNamesTests.Register(runner);
        GenAbiTests.Register(runner);
        GenContentTests.Register(runner);
        GenKeybindActionsTests.Register(runner);
        return runner.Run();
    }
}
