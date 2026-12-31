using System;
using System.Globalization;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace TestMods.Http
{
    public sealed class EchoBody
    {
        public string? Value { get; set; }

        public int Count { get; set; }
    }

    public sealed class EchoReply
    {
        public string Tag { get; set; } = string.Empty;

        public string Value { get; set; } = string.Empty;

        public int Count { get; set; }
    }

    public sealed class DispatchThreadReply
    {
        public int HandlerThreadId { get; set; }

        public int WorkThreadId { get; set; }

        public bool HandlerOnGameThread { get; set; }

        public bool WorkOnGameThread { get; set; }

        public bool NestedCompleted { get; set; }

        public int NestedThreadId { get; set; }
    }

    public sealed class DispatchThrowsReply
    {
        public string Caught { get; set; } = string.Empty;
    }

    public sealed class DispatchCounterReply
    {
        public int TimedOutWorkRuns { get; set; }
    }

    public sealed class ScopeReply
    {
        public int Id { get; set; }

        public bool Valid { get; set; }

        public bool Ran { get; set; }
    }

    [Ck2NetMod("httptest")]
    public sealed class HttpMod : Ck2NetMod
    {
        private static int s_timedOutWorkRuns;
        private static int s_concurrentCounter;
        private static int s_gameCounter;
        private static int s_eventFires;
        private ICk2Net? _net;

        public override void Configure(ICk2Net net)
        {
            _net = net;

            // A decision with a C# allow condition and the line that condition shows: the
            // AllowTooltip call must reach the host table with the decision name and key.
            net.Decision("httptest_condition_decision", d =>
            {
                d.Allow = me => me.IsLanded;
                d.AllowTooltip = "httptest_condition_line";
                d.Effect = me => { };
            });

            // The event the route fire test fires: its immediate body is the observable state.
            EventNamespace percas = net.Namespace("percas");
            percas.Event(2, e =>
            {
                e.Title = "percas_2_title";
                e.Desc = "percas_2_desc";
                e.HideWindow = true;
                e.Immediate = me => { Interlocked.Increment(ref s_eventFires); };
            });

            net.HttpApi.MapGet("/httptest/event-fires",
                request => HttpResult.Ok(new { fires = Volatile.Read(ref s_eventFires) }));
            net.HttpApi.MapGet("/httptest/hello",
                request => HttpResult.Ok(new { message = "hello" }));

            net.HttpApi.MapGet("/httptest/greet/{name}", request =>
                HttpResult.Ok(new
                {
                    greeting = "hi " + (request.RouteValue("name") ?? "") + (request.QueryValue("suffix") ?? ""),
                    name = request.RouteValue("name") ?? "",
                    suffix = request.QueryValue("suffix") ?? "",
                }));

            net.HttpApi.MapPost<EchoBody>("/httptest/echo/{tag}", (request, body) =>
                HttpResult.Ok(new EchoReply
                {
                    Tag = request.RouteValue("tag") ?? "",
                    Value = body.Value ?? "",
                    Count = body.Count,
                }));

            net.HttpApi.MapGet("/httptest/created", request => HttpResult.Created(new { id = 7 }));
            net.HttpApi.MapGet("/httptest/nocontent", request => HttpResult.NoContent());
            net.HttpApi.MapGet("/httptest/bad", request => HttpResult.BadRequest("bad request fixture"));
            net.HttpApi.MapGet("/httptest/missing", request => HttpResult.NotFound("missing fixture"));
            net.HttpApi.MapGet("/httptest/conflict", request => HttpResult.Conflict("conflict fixture"));
            net.HttpApi.MapGet("/httptest/error", request => HttpResult.Error("error fixture"));
            net.HttpApi.MapGet("/httptest/throws",
                request => throw new InvalidOperationException("http handler fixture throws"));

            net.HttpApi.MapGetAsync("/httptest/throws-async", async request =>
            {
                await Task.Yield();
                throw new InvalidOperationException("async handler fixture throws");
            });

            net.HttpApi.MapGet("/httptest/registration/late", request =>
            {
                bool registered = _net!.HttpApi.MapGet("/httptest/registration/dynamic",
                    _ => HttpResult.Ok(new { dynamic = true }));
                return HttpResult.Ok(new { registered });
            });

            net.HttpApi.MapGet("/httptest/concurrent/counter", request =>
            {
                int value = Interlocked.Increment(ref s_concurrentCounter);
                return HttpResult.Ok(new { value });
            });

            net.HttpApi.MapGetAsync("/httptest/concurrent/game", async request =>
            {
                var reply = await request.OnGameThread(() => new
                {
                    value = ++s_gameCounter,
                    onGameThread = request.IsOnGameThread,
                });
                return HttpResult.Ok(reply);
            });

            net.HttpApi.MapGetAsync("/httptest/dispatch/thread", async request =>
            {
                int handlerThread = Environment.CurrentManagedThreadId;
                bool handlerOnGameThread = request.IsOnGameThread;
                DispatchThreadReply reply = await request.OnGameThread(() =>
                {
                    int workThread = Environment.CurrentManagedThreadId;
                    Task<int> nested = request.OnGameThread(() => Environment.CurrentManagedThreadId);
                    int nestedThread = nested.IsCompleted ? nested.Result : -1;
                    return new DispatchThreadReply
                    {
                        HandlerThreadId = handlerThread,
                        WorkThreadId = workThread,
                        HandlerOnGameThread = handlerOnGameThread,
                        WorkOnGameThread = request.IsOnGameThread,
                        NestedCompleted = nested.IsCompleted,
                        NestedThreadId = nestedThread,
                    };
                });
                return HttpResult.Ok(reply);
            });

            net.HttpApi.MapPostAsync<EchoBody>("/httptest/dispatch/echo/{tag}",
                async (request, body) =>
                {
                    EchoReply reply = await request.OnGameThread(() => new EchoReply
                    {
                        Tag = request.RouteValue("tag") ?? "",
                        Value = body.Value ?? "",
                        Count = body.Count,
                    });
                    return HttpResult.Ok(reply);
                });

            net.HttpApi.MapGetAsync("/httptest/dispatch/throws", async request =>
            {
                try
                {
                    await request.OnGameThread<int>(
                        () => throw new InvalidOperationException("dispatch fixture throws"));
                    return HttpResult.Error("dispatch work did not throw");
                }
                catch (InvalidOperationException exception)
                {
                    return HttpResult.Ok(new DispatchThrowsReply { Caught = exception.Message });
                }
            });

            net.HttpApi.MapGetAsync("/httptest/dispatch/throw-uncaught", async request =>
            {
                await request.OnGameThread<int>(
                    () => throw new InvalidOperationException("pump work fixture throws"));
                return HttpResult.Ok();
            });

            net.HttpApi.MapGetAsync("/httptest/dispatch/timeout", async request =>
            {
                await request.OnGameThread(() =>
                {
                    Interlocked.Increment(ref s_timedOutWorkRuns);
                    return 1;
                }, TimeSpan.FromMilliseconds(150));
                return HttpResult.Error("dispatch work did not time out");
            });

            net.HttpApi.MapGet("/httptest/dispatch/counter", request =>
                HttpResult.Ok(new DispatchCounterReply
                {
                    TimedOutWorkRuns = Volatile.Read(ref s_timedOutWorkRuns),
                }));

            net.HttpApi.MapGetAsync("/httptest/scope", async request =>
            {
                ScopeReply reply = await request.OnGameThread(() =>
                {
                    Character c = Characters.ById(4242);
                    bool ran = false;
                    if (c.IsValid)
                    {
                        c.SetFlag("scope_probe_flag");
                        c.InScope(() =>
                        {
                            ran = true;
                            c.ClearFlag("scope_probe_flag");
                        });
                    }
                    return new ScopeReply { Id = c.Id, Valid = c.IsValid, Ran = ran };
                });
                return HttpResult.Ok(reply);
            });

            net.HttpApi.MapGet("/httptest/scope-offthread", request =>
            {
                Character c = Characters.ById(4242);
                bool ran = false;
                if (c.IsValid)
                    c.InScope(() => { ran = true; });
                return HttpResult.Ok(new ScopeReply { Id = c.Id, Valid = c.IsValid, Ran = ran });
            });

            // The co-save store over HTTP. A bare Kestrel handler has no ambient mod and is not the
            // game thread, so global and entity calls fail closed; route data access goes through
            // OnGameThread, which carries the route's ModId and runs on the pump thread.
            net.HttpApi.MapGet("/httptest/cosave/offthread", request =>
            {
                int globalValue = net.Get<int>("http_counter");
                net.Set("http_counter", 5);
                bool globalHas = net.Has("http_counter");
                Character character = Characters.ById(4242);
                int entityValue = character.Get<int>("entity_key");
                character.Set("entity_key", 5);
                bool entityHas = character.Has("entity_key");
                return HttpResult.Ok(new
                {
                    global = globalValue,
                    globalHas,
                    value = entityValue,
                    has = entityHas,
                });
            });

            net.HttpApi.MapGetAsync("/httptest/cosave/ongamethread", async request =>
            {
                var reply = await request.OnGameThread(() =>
                {
                    int before = net.Get<int>("game_counter");
                    net.Set("game_counter", before + 1);
                    Character character = Characters.ById(4242);
                    character.Set("visits", before + 10);
                    return new
                    {
                        value = net.Get<int>("game_counter"),
                        visits = character.Get<int>("visits"),
                        has = character.Has("visits"),
                    };
                });
                return HttpResult.Ok(reply);
            });

            // Save-event bridge fixtures: set one global and one entity value before a save
            // event, then read them back after the load event.
            net.HttpApi.MapGetAsync("/httptest/cosave/writevalue", async request =>
            {
                var reply = await request.OnGameThread(() =>
                {
                    net.Set("save_value", 12);
                    Character character = Characters.ById(4242);
                    character.Set("save_visit", 34);
                    return new
                    {
                        value = net.Get<int>("save_value"),
                        visit = character.Get<int>("save_visit"),
                    };
                });
                return HttpResult.Ok(reply);
            });

            net.HttpApi.MapGetAsync("/httptest/cosave/readvalue", async request =>
            {
                var reply = await request.OnGameThread(() =>
                {
                    Character character = Characters.ById(4242);
                    return new
                    {
                        value = net.Get<int>("save_value"),
                        visit = character.Get<int>("save_visit"),
                        has = net.Has("save_value"),
                    };
                });
                return HttpResult.Ok(reply);
            });

            // The world collections over HTTP: a bare Kestrel handler is not the game thread, so
            // every member fails closed without reading the world; the OnGameThread job runs on
            // the pump thread and walks the stand-in world and the store fast path.
            net.HttpApi.MapGet("/httptest/world/offthread", request =>
            {
                int characterCount = net.Characters.Count;
                int enumerated = 0;
                foreach (Character character in net.Characters)
                    ++enumerated;
                Character byId = net.Characters.ById(4242);
                int provinceCount = net.Provinces.Count;
                int titleCount = net.Titles.Count;
                int stored = net.Characters.GetAll<int>("world_key").Count();
                return HttpResult.Ok(new
                {
                    characterCount,
                    enumerated,
                    byIdValid = byId.IsValid,
                    provinceCount,
                    titleCount,
                    stored,
                });
            });

            net.HttpApi.MapGetAsync("/httptest/world/ongamethread", async request =>
            {
                var reply = await request.OnGameThread(() =>
                {
                    int characterCount = 0;
                    int validCharacters = 0;
                    string characterIds = string.Empty;
                    foreach (Character character in net.Characters)
                    {
                        string text = character.Id.ToString(CultureInfo.InvariantCulture);
                        characterIds = characterIds.Length == 0 ? text : characterIds + "," + text;
                        ++characterCount;
                        if (character.IsValid)
                            ++validCharacters;
                    }
                    int provinceCount = 0;
                    string provinceIds = string.Empty;
                    foreach (Province province in net.Provinces)
                    {
                        string text = province.Id.ToString(CultureInfo.InvariantCulture);
                        provinceIds = provinceIds.Length == 0 ? text : provinceIds + "," + text;
                        ++provinceCount;
                    }
                    int titleCount = 0;
                    string titleIds = string.Empty;
                    foreach (Title title in net.Titles)
                    {
                        string text = title.Id.ToString(CultureInfo.InvariantCulture);
                        titleIds = titleIds.Length == 0 ? text : titleIds + "," + text;
                        ++titleCount;
                    }
                    Character first = net.Characters.ById(4242);
                    Character dead = net.Characters.ById(4244);
                    first.Set("world_key", 5);
                    string stored = string.Empty;
                    int storedCount = 0;
                    foreach (int value in net.Characters.GetAll<int>("world_key"))
                    {
                        string text = value.ToString(CultureInfo.InvariantCulture);
                        stored = stored.Length == 0 ? text : stored + "," + text;
                        ++storedCount;
                    }
                    int storedPairs = 0;
                    foreach ((Character Entity, int Value) pair in net.Characters.GetAllWithEntities<int>("world_key"))
                    {
                        _ = pair.Entity;
                        _ = pair.Value;
                        ++storedPairs;
                    }
                    return new
                    {
                        characterCount,
                        characterIds,
                        validCharacters,
                        provinceCount,
                        provinceIds,
                        titleCount,
                        titleIds,
                        firstValid = first.IsValid,
                        firstId = first.Id,
                        deadValid = dead.IsValid,
                        stored,
                        storedCount,
                        storedPairs,
                    };
                });
                return HttpResult.Ok(reply);
            });
        }
    }
}
