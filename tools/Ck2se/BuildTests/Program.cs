using System;

namespace Ck2se.BuildTests;

internal static class Program
{
    private static int Main(string[] args)
    {
        _ = args;
        Console.Out.NewLine = "\n";
        var runner = new TestRunner();
        CliParsingTests.Register(runner);
        OptionResolverTests.Register(runner);
        VersionRulesTests.Register(runner);
        DeployGuardTests.Register(runner);
        LayoutRuleTests.Register(runner);
        PackagingRuleTests.Register(runner);
        ConfigStoreTests.Register(runner);
        ConfigureCommandTests.Register(runner);
        ConfiguredDeployTests.Register(runner);
        VerbCommandTests.Register(runner);
        PluginRuleTests.Register(runner);
        PluginCommandTests.Register(runner);
        NoticeTests.Register(runner);
        return runner.Run();
    }
}
