namespace HearthlightTests
{
    /// <summary>Runs the two helper proofs and answers the exit code.</summary>
    internal static class Program
    {
        private static int Main()
        {
            int failures = PickTests.Run();
            failures += WeightedListTests.Run();
            return failures == 0 ? 0 : 1;
        }
    }
}
