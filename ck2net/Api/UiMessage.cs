namespace Ck2Net.Api
{
    /// <summary>One message sent from a page to C# through <c>ck2ui.send(type, data)</c>.</summary>
    public sealed class UiMessage
    {
        internal UiMessage(string type, string json)
        {
            Type = type ?? string.Empty;
            Json = json ?? "null";
        }

        public string Type { get; }

        /// <summary>The JSON value the page sent; <c>"null"</c> when it sent none.</summary>
        public string Json { get; }
    }
}
