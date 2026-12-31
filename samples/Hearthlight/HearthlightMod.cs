using System.IO;
using Ck2Net.Api;
using Hearthlight.Content;
using Hearthlight.Decisions;
using Hearthlight.Events;
using Hearthlight.Hooks;
using Hearthlight.Sprites;

namespace Hearthlight
{
    /// <summary>The sample mod: a ruler's wayside hearth, written as C# content for CK2NET.</summary>
    [Ck2NetMod("hearthlight")]
    public sealed class HearthlightMod : Ck2NetMod
    {
        public override void Configure(ICk2Net net)
        {
            HearthEvents.Register(net);
            HearthSpriteEvents.Register(net);
            HearthSprites.Register(net);
            HearthHooks.Register(net);
            HearthDecisions.Register(net);
            HearthBuildings.Register(net);
            HearthEventModifiers.Register(net);
            HearthOpinionModifiers.Register(net);
            HearthMinorTitles.Register(net);
            HearthNicknames.Register(net);
            HearthGameRules.Register(net);
            HearthDefinedText.Register(net);
            string guide = Path.Combine(net.ModPath, "docs", "guide.md");
            string guideText = File.Exists(guide) ? File.ReadAllText(guide).Trim() : "(not shipped)";
            net.Log("hearthlight: mod path " + net.ModPath + "; guide " + guideText);
            net.Log("hearthlight: registered 10 events, 5 sprites, 2 decisions, 5 trigger/effect keys, "
                + "a yearly on_action event, 2 buildings, 2 event modifiers, 2 opinion modifiers, "
                + "a minor title, a nickname, a game rule and 2 defined_text providers");
        }
    }
}
