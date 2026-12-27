using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>The routes core ck2net registers through the same registry mods use.</summary>
    internal static class CoreRoutes
    {
        internal static void Register(HttpApi api)
        {
            api.MapGet("/game/ping", _ => HttpResult.Ok(new { ok = true, service = "ck2net" }));
            api.MapGetAsync("/game/status", GameStatusEndpoint.HandleAsync);
            api.MapPostAsync("/game/event/{namespace}/{id}", EventFireEndpoint.HandleAsync);
            api.MapPostAsync("/game/time", GameTimeEndpoint.HandleAsync);
            api.MapPostAsync("/game/load", GameLoadEndpoint.HandleAsync);
            api.MapPostAsync("/game/launch", GameLaunchEndpoint.HandleAsync);
            api.MapPostAsync("/game/quit", GameQuitEndpoint.HandleAsync);
            api.MapPostAsync("/game/return-to-menu", GameReturnToMenuEndpoint.HandleAsync);
            api.MapPostAsync("/game/screenshot", GameScreenshotEndpoint.HandleAsync);
            api.MapGetAsync("/game/events/active", GameEventsActiveEndpoint.HandleAsync);
            api.MapPostAsync("/game/events/choice", GameEventsChoiceEndpoint.HandleAsync);
            api.MapGetAsync("/game/decisions", GameDecisionsEndpoint.HandleListAsync);
            api.MapPostAsync("/game/decisions/{decision}", GameDecisionsEndpoint.HandleTakeAsync);
            api.MapGetAsync("/game/character/{id}", GameCharacterEndpoint.HandleAsync);
            api.MapGetAsync("/game/character/{id}/opinion/{otherId}",
                GameCharacterEndpoint.HandleOpinionAsync);
            api.MapPostAsync("/game/character/{id}/play", GameCharacterEndpoint.HandlePlayAsync);
            api.MapGetAsync("/game/minor-titles", GameMinorTitlesEndpoint.HandleListAsync);
            api.MapGetAsync("/game/character/{id}/minor-titles",
                GameMinorTitlesEndpoint.HandleCharacterAsync);
            api.MapPostAsync("/game/character/{id}/minor-title",
                GameMinorTitlesEndpoint.HandleSetAsync);
            api.MapGetAsync("/game/title/{id}", GameTitleEndpoint.HandleAsync);
            api.MapPostAsync("/game/title/{id}/building", GameTitleEndpoint.HandleBuildingAsync);
            api.MapGetAsync("/game/rulers", GameRulersEndpoint.HandleAsync);
            api.MapGetAsync("/game/content", GameContentEndpoint.HandleAsync);
            api.MapGetAsync("/game/content/{kind}", GameContentEndpoint.HandleAsync);
            api.MapGetAsync("/game/gamerules", GameRulesEndpoint.HandleAsync);
            api.MapGetAsync("/game/gamerules/{name}", GameRulesEndpoint.HandleAsync);
            api.MapGetAsync("/game/dlc", GameDlcEndpoint.HandleAsync);
            api.MapGetAsync("/game/dlc/{name}", GameDlcEndpoint.HandleAsync);
            api.MapPostAsync("/game/console", GameConsoleEndpoint.HandleAsync);
            api.MapPostAsync("/game/input/key", GameInputEndpoint.HandleKeyAsync);
            api.MapPostAsync("/game/input/text", GameInputEndpoint.HandleTextAsync);
            api.MapPostAsync("/game/input/mouse", GameInputEndpoint.HandleMouseAsync);
            api.MapGet("/ui/{mod}", UiStaticEndpoint.Handle);
            api.MapGet("/ui/{mod}/{path...}", UiStaticEndpoint.Handle);
            api.MapGetAsync("/game/assets", GameAssetsEndpoint.HandleAsync);
            api.MapGetAsync("/game/assets/{root}", GameAssetsEndpoint.HandleAsync);
            api.MapGetAsync("/game/assets/{root}/{path...}", GameAssetsEndpoint.HandleAsync);
        }
    }
}
