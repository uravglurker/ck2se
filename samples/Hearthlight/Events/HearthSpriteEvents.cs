using Ck2Net.Api;
using Hearthlight.Sprites;

namespace Hearthlight.Events
{
    /// <summary>Events 6 to 10, each showing one CK2NET-declared sprite as its picture: the
    /// three still formats and the two animated ones.</summary>
    internal static class HearthSpriteEvents
    {
        internal static string Event6Id = string.Empty;
        internal static string Event7Id = string.Empty;
        internal static string Event8Id = string.Empty;
        internal static string Event9Id = string.Empty;
        internal static string Event10Id = string.Empty;

        internal static void Register(ICk2Net net)
        {
            EventNamespace hearth = net.Namespace("hearthlight");
            Event6Id = hearth.Event(6, Event6);
            Event7Id = hearth.Event(7, Event7);
            Event8Id = hearth.Event(8, Event8);
            Event9Id = hearth.Event(9, Event9);
            Event10Id = hearth.Event(10, Event10);
        }

        private static void Event6(Event e) => SpriteEvent(e, 6, HearthSprites.Png);

        private static void Event7(Event e) => SpriteEvent(e, 7, HearthSprites.Jpeg);

        private static void Event8(Event e) => SpriteEvent(e, 8, HearthSprites.Webp);

        private static void Event9(Event e) => SpriteEvent(e, 9, HearthSprites.Gif);

        private static void Event10(Event e) => SpriteEvent(e, 10, HearthSprites.WebpAnim);

        private static void SpriteEvent(Event e, int ordinal, string picture)
        {
            e.Title = "hearthlight_event_" + ordinal + "_title";
            e.Desc = "hearthlight_event_" + ordinal + "_desc";
            e.Picture = picture;
            e.Border = "GFX_event_normal_frame_diplomacy";
            e.IsTriggeredOnly = true;

            e.Option(o =>
            {
                o.Text = "hearthlight_event_" + ordinal + "_option_close";
                o.Effect = me => { };
            });
        }
    }
}
