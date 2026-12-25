using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Net;
using System.Text;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;
using Ck2Net.Api;
using ApiHttpRequest = Ck2Net.Api.HttpRequest;
using Microsoft.AspNetCore.Builder;
using Microsoft.AspNetCore.Hosting;
using Microsoft.AspNetCore.Http;
using Microsoft.AspNetCore.Http.Features;
using Microsoft.AspNetCore.Server.Kestrel.Core;
using Microsoft.Extensions.Logging;

namespace Ck2Net.Host
{
    /// <summary>The in-process HTTP listener: started once from a background thread, bound to 127.0.0.1 only.</summary>
    internal static class HttpServer
    {
        internal const int DefaultPort = 1066;

        private static readonly object Gate = new();
        private static Thread? _thread;
        private static ManualResetEventSlim? _stopSignal;
        private static bool _started;
        private static string _origin = string.Empty;
        private static volatile bool _listening;

        internal static string Origin => Volatile.Read(ref _origin);

        internal static bool IsListening => _listening;

        internal static void Start(HttpRouteRegistry routes)
        {
            lock (Gate)
            {
                if (_started)
                    return;
                _started = true;
            }

            int port = ResolvePort();
            var signal = new ManualResetEventSlim(false);
            var ready = new ManualResetEventSlim(false);
            var thread = new Thread(() => Run(routes, port, signal, ready))
            {
                IsBackground = true,
                Name = "ck2net-http",
            };
            lock (Gate)
            {
                _stopSignal = signal;
                _thread = thread;
            }

            try
            {
                thread.Start();
                ready.Wait(TimeSpan.FromSeconds(5));
            }
            catch (Exception exception)
            {
                Volatile.Write(ref _origin, string.Empty);
                _listening = false;
                ModLoader.Log(2, $"ck2net: HTTP API failed to start on 127.0.0.1:{port}: {OneLine(exception)}");
            }
        }

        internal static void Stop()
        {
            Thread? thread;
            ManualResetEventSlim? signal;
            lock (Gate)
            {
                thread = _thread;
                signal = _stopSignal;
            }

            try
            {
                signal?.Set();
            }
            catch (ObjectDisposedException)
            {
            }

            if (thread != null && thread != Thread.CurrentThread)
                thread.Join(TimeSpan.FromSeconds(5));
            _listening = false;
            Volatile.Write(ref _origin, string.Empty);
        }

        internal static int ResolvePort()
        {
            string? text = Environment.GetEnvironmentVariable("CK2NET_HTTP_PORT");
            if (string.IsNullOrWhiteSpace(text))
                return DefaultPort;
            if (int.TryParse(text.Trim(), NumberStyles.None, CultureInfo.InvariantCulture, out int port) &&
                port >= 1 && port <= 65535)
                return port;
            return DefaultPort;
        }

        private static void Run(HttpRouteRegistry routes, int port, ManualResetEventSlim signal,
            ManualResetEventSlim ready)
        {
            WebApplication? app = null;
            bool listening = false;
            try
            {
                if (signal.IsSet)
                    return;

                string contentRoot = Path.GetDirectoryName(typeof(HttpServer).Assembly.Location) ?? string.Empty;
                if (contentRoot.Length == 0 || !Path.IsPathRooted(contentRoot))
                    contentRoot = Path.GetFullPath(Directory.GetCurrentDirectory());
                WebApplicationBuilder builder = WebApplication.CreateSlimBuilder(new WebApplicationOptions
                {
                    ApplicationName = "CK2NET.Host",
                    ContentRootPath = contentRoot,
                    Args = Array.Empty<string>(),
                });
                builder.Logging.ClearProviders();
                builder.WebHost.ConfigureKestrel(kestrel =>
                {
                    kestrel.AddServerHeader = false;
                    kestrel.Listen(IPAddress.Loopback, port);
                });

                app = builder.Build();
                app.Run(context => HttpDispatcher.HandleAsync(context, routes));
                app.StartAsync().GetAwaiter().GetResult();
                listening = true;
                Volatile.Write(ref _origin,
                    "http://127.0.0.1:" + port.ToString(CultureInfo.InvariantCulture));
                _listening = true;
                ModLoader.Log(0, $"ck2net: HTTP API listening on http://127.0.0.1:{port}");
                ready.Set();

                signal.Wait();
                try
                {
                    using var timeout = new CancellationTokenSource(TimeSpan.FromSeconds(2));
                    app.StopAsync(timeout.Token).GetAwaiter().GetResult();
                    ModLoader.Log(0, $"ck2net: HTTP API stopped on http://127.0.0.1:{port}");
                }
                catch (Exception exception)
                {
                    ModLoader.Log(2, $"ck2net: HTTP API failed to stop on 127.0.0.1:{port}: {OneLine(exception)}");
                }
            }
            catch (Exception exception)
            {
                if (!listening)
                {
                    _listening = false;
                    Volatile.Write(ref _origin, string.Empty);
                    ModLoader.Log(2, $"ck2net: HTTP API failed to start on 127.0.0.1:{port}: {OneLine(exception)}");
                }
            }
            finally
            {
                ready.Set();
                if (app != null)
                {
                    try
                    {
                        app.DisposeAsync().AsTask().GetAwaiter().GetResult();
                    }
                    catch
                    {
                    }
                }
            }
        }

        internal static string OneLine(Exception exception)
        {
            Exception root = exception.GetBaseException();
            string text = $"{root.GetType().Name}: {root.Message}";
            var builder = new StringBuilder(text.Length);
            foreach (char character in text)
                builder.Append(char.IsWhiteSpace(character) ? ' ' : character);
            return builder.ToString();
        }
    }

    /// <summary>Turns a request into route matching, JSON binding and a JSON response, containing every handler failure as a 500 JSON result.</summary>
    internal static class HttpDispatcher
    {
        internal static async Task HandleAsync(HttpContext context, HttpRouteRegistry routes)
        {
            try
            {
                await DispatchAsync(context, routes).ConfigureAwait(false);
            }
            catch (OperationCanceledException) when (context.RequestAborted.IsCancellationRequested)
            {
            }
            catch (Exception exception)
            {
                try
                {
                    ModLoader.Log(2, $"ck2net: HTTP request failed: {HttpServer.OneLine(exception)}");
                    if (!context.Response.HasStarted)
                    {
                        bool isHead = string.Equals(context.Request.Method, "HEAD",
                            StringComparison.OrdinalIgnoreCase);
                        await WriteResultAsync(context, HttpResult.Error("internal server error"), isHead,
                            context.RequestAborted).ConfigureAwait(false);
                    }
                    else
                        context.Abort();
                }
                catch
                {
                    try
                    {
                        context.Abort();
                    }
                    catch
                    {
                    }
                }
            }
        }

        private static async Task DispatchAsync(HttpContext context, HttpRouteRegistry routes)
        {
            string method = context.Request.Method.ToUpperInvariant();
            bool isHead = method == "HEAD";
            string matchMethod = isHead ? "GET" : method;
            string path = context.Request.Path.Value ?? "/";
            if (string.IsNullOrEmpty(path))
                path = "/";
            if (path.Length > 1 && path[path.Length - 1] == '/')
                path = path.TrimEnd('/');

            HttpRoute? matched = null;
            Dictionary<string, string>? routeValues = null;
            int bestSpecificity = -1;
            bool pathMatchedOtherMethod = false;
            foreach (HttpRoute route in routes.Snapshot())
            {
                if (!TryMatch(route, path, out Dictionary<string, string> values, out int specificity))
                    continue;
                if (!string.Equals(route.Method, matchMethod, StringComparison.OrdinalIgnoreCase))
                {
                    pathMatchedOtherMethod = true;
                    continue;
                }
                if (specificity <= bestSpecificity)
                    continue;
                bestSpecificity = specificity;
                matched = route;
                routeValues = values;
            }

            if (matched == null)
            {
                HttpResult missing = pathMatchedOtherMethod
                    ? HttpResult.Error(405, $"method {method} not allowed for {path}")
                    : HttpResult.NotFound($"no route for {method} {path}");
                await WriteResultAsync(context, missing, isHead, context.RequestAborted).ConfigureAwait(false);
                return;
            }

            var query = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            foreach (KeyValuePair<string, Microsoft.Extensions.Primitives.StringValues> pair in context.Request.Query)
                query[pair.Key] = pair.Value.ToString();

            var headers = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            foreach (KeyValuePair<string, Microsoft.Extensions.Primitives.StringValues> pair in context.Request.Headers)
                headers[pair.Key] = pair.Value.ToString();

            byte[] bodyBytes = Array.Empty<byte>();
            using (var buffer = new MemoryStream())
            {
                await context.Request.Body.CopyToAsync(buffer, context.RequestAborted).ConfigureAwait(false);
                if (buffer.Length > 0)
                    bodyBytes = buffer.ToArray();
            }

            string rawTarget = context.Features.Get<IHttpRequestFeature>()?.RawTarget ?? path;
            var request = new ApiHttpRequest(method, path,
                routeValues ?? new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase),
                query, headers, rawTarget, bodyBytes, context.RequestAborted, matched.ModId);

            object? body = null;
            if (matched.BodyType != null)
            {
                if (bodyBytes.Length == 0)
                {
                    await WriteResultAsync(context, HttpResult.BadRequest("request body is required"),
                        isHead, context.RequestAborted).ConfigureAwait(false);
                    return;
                }
                try
                {
                    body = JsonSerializer.Deserialize(bodyBytes, matched.BodyType, HttpJson.Options);
                }
                catch (JsonException exception)
                {
                    await WriteResultAsync(context,
                        HttpResult.BadRequest($"invalid JSON body: {exception.Message}"),
                        isHead, context.RequestAborted).ConfigureAwait(false);
                    return;
                }
            }

            HttpResult result;
            try
            {
                result = await matched.Handler(request, body).ConfigureAwait(false) ??
                    HttpResult.Error("handler returned no result");
            }
            catch (JsonException exception)
            {
                result = HttpResult.BadRequest($"invalid JSON body: {exception.Message}");
            }
            catch (OperationCanceledException) when (context.RequestAborted.IsCancellationRequested)
            {
                throw;
            }
            catch (GameThreadUnavailableException exception)
            {
                ModLoader.Log(1,
                    $"ck2net: HTTP route {matched.Method} {matched.Template} game-thread unavailable: {HttpServer.OneLine(exception)}");
                result = HttpResult.Unavailable(exception.Message);
            }
            catch (Exception exception)
            {
                ModLoader.Log(2,
                    $"ck2net: HTTP route {matched.Method} {matched.Template} threw: {HttpServer.OneLine(exception)}");
                result = HttpResult.Error("internal server error");
            }

            await WriteResultAsync(context, result, isHead, context.RequestAborted).ConfigureAwait(false);
            if (result.AfterWrite != null)
            {
                // The reply is flushed and completed before the post-response action runs, so a
                // route that ends the process (POST /game/quit pushes SDL_QUIT) cannot outrun its 200.
                try
                {
                    await context.Response.CompleteAsync().ConfigureAwait(false);
                }
                catch (Exception)
                {
                }
                try
                {
                    await result.AfterWrite().ConfigureAwait(false);
                }
                catch (Exception exception)
                {
                    ModLoader.Log(1,
                        $"ck2net: HTTP route {matched.Method} {matched.Template} after-write failed: {HttpServer.OneLine(exception)}");
                }
            }
        }

        private static bool TryMatch(HttpRoute route, string path, out Dictionary<string, string> values,
            out int specificity)
        {
            values = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            specificity = 0;
            string[] pathSegments = path.Split('/', StringSplitOptions.RemoveEmptyEntries);
            int routeSegmentCount = route.Segments.Length;
            string catchAllName = string.Empty;
            bool catchAll = routeSegmentCount > 0 &&
                IsCatchAll(route.Segments[routeSegmentCount - 1], out catchAllName);
            if (catchAll)
            {
                if (pathSegments.Length < routeSegmentCount)
                    return false;
            }
            else if (pathSegments.Length != routeSegmentCount)
            {
                return false;
            }

            for (int index = 0; index < routeSegmentCount; index++)
            {
                string templateSegment = route.Segments[index];
                if (catchAll && index == routeSegmentCount - 1)
                {
                    var rest = new string[pathSegments.Length - index];
                    for (int offset = 0; offset < rest.Length; offset++)
                        rest[offset] = Uri.UnescapeDataString(pathSegments[index + offset]);
                    values[catchAllName] = string.Join("/", rest);
                    break;
                }

                string pathSegment = pathSegments[index];
                if (templateSegment.Length >= 2 && templateSegment[0] == '{' &&
                    templateSegment[templateSegment.Length - 1] == '}')
                {
                    string name = templateSegment.Substring(1, templateSegment.Length - 2);
                    values[name] = Uri.UnescapeDataString(pathSegment);
                    continue;
                }
                if (!string.Equals(templateSegment, pathSegment, StringComparison.OrdinalIgnoreCase))
                    return false;
                specificity++;
            }
            return true;
        }

        // A trailing "{name...}" template segment matches the remaining path segments as one value.
        private static bool IsCatchAll(string templateSegment, out string name)
        {
            name = string.Empty;
            if (templateSegment.Length < 5 || templateSegment[0] != '{' ||
                templateSegment[templateSegment.Length - 1] != '}')
                return false;
            int dots = templateSegment.Length - 4;
            if (templateSegment[dots] != '.' || templateSegment[dots + 1] != '.' ||
                templateSegment[dots + 2] != '.')
                return false;
            name = templateSegment.Substring(1, dots - 1);
            return name.Length > 0;
        }

        private static async Task WriteResultAsync(HttpContext context, HttpResult result, bool isHead,
            CancellationToken cancellationToken)
        {
            if (context.Response.HasStarted)
                return;

            context.Response.StatusCode = result.StatusCode;
            if (result.Headers != null)
            {
                foreach (KeyValuePair<string, string> header in result.Headers)
                    context.Response.Headers[header.Key] = header.Value;
            }
            if (IsAssetPath(context.Request.Path))
                context.Response.Headers["X-Content-Type-Options"] = "nosniff";

            if (result.IsBinary)
            {
                if (result.ContentType != null)
                    context.Response.ContentType = result.ContentType;
                byte[]? binary = result.BinaryBody;
                if (binary == null && result.FixedContentLength == null)
                    return;
                context.Response.ContentLength = binary?.Length ?? result.FixedContentLength!.Value;
                if (!isHead && binary != null)
                    await context.Response.Body.WriteAsync(binary, cancellationToken).ConfigureAwait(false);
                return;
            }

            if (!result.WriteBody)
                return;

            byte[] payload;
            if (result.Body == null)
                payload = Encoding.UTF8.GetBytes("null");
            else
                payload = JsonSerializer.SerializeToUtf8Bytes(result.Body, result.Body.GetType(), HttpJson.Options);

            context.Response.ContentType = "application/json; charset=utf-8";
            context.Response.ContentLength = payload.Length;
            if (!isHead)
                await context.Response.Body.WriteAsync(payload, cancellationToken).ConfigureAwait(false);
        }

        private static bool IsAssetPath(PathString path)
        {
            string value = path.Value ?? string.Empty;
            return value.Equals("/game/assets", StringComparison.OrdinalIgnoreCase) ||
                value.StartsWith("/game/assets/", StringComparison.OrdinalIgnoreCase);
        }
    }
}
