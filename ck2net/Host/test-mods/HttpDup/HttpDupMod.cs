using Ck2Net.Api;

namespace TestMods.HttpDup
{
    [Ck2NetMod("httpdup")]
    public sealed class HttpDupMod : Ck2NetMod
    {
        public override void Configure(ICk2Net net)
        {
            // Same method + template as the Http fixture's route: refused, first wins.
            net.HttpApi.MapGet("/httptest/hello", request => HttpResult.Ok(new { message = "second" }));

            // Same path, different method: not a duplicate.
            net.HttpApi.MapPost("/httptest/hello", request => HttpResult.Ok(new { message = "post-ok" }));

            // Reads the key the Http fixture wrote through OnGameThread; a different route ModId has
            // its own co-save section, so the value is absent.
            net.HttpApi.MapGetAsync("/httptest/cosave/other", async request =>
            {
                int value = await request.OnGameThread(() => net.Get<int>("game_counter"));
                return HttpResult.Ok(new { value });
            });
        }
    }
}
