using Ck2Net.Api;

namespace Hearthlight.Sprites
{
    /// <summary>The five sprite types the sample declares from C#: one png, jpeg and webp,
    /// and two animated images (a gif and a webp). The mod ships no .gfx sprite definition;
    /// the images are solid-colour squares under gfx/hearthlight.</summary>
    internal static class HearthSprites
    {
        internal const string Png = "GFX_hearthlight_png";
        internal const string Jpeg = "GFX_hearthlight_jpeg";
        internal const string Webp = "GFX_hearthlight_webp";
        internal const string Gif = "GFX_hearthlight_gif";
        internal const string WebpAnim = "GFX_hearthlight_webp_anim";

        internal static void Register(ICk2Net net)
        {
            net.Sprite(Png, "gfx/hearthlight/lantern.png");
            net.Sprite(Jpeg, "gfx/hearthlight/ember.jpg");
            net.Sprite(Webp, "gfx/hearthlight/glow.webp");
            net.Sprite(Gif, "gfx/hearthlight/spark.gif", s =>
            {
                s.PlayOnShow = true;
                s.LoopCount = 0;
            });
            net.Sprite(WebpAnim, "gfx/hearthlight/flicker.webp");
        }
    }
}
