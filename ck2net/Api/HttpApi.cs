using System;
using System.Collections.Generic;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

namespace Ck2Net.Api
{
    /// <summary>The HTTP route surface handed to a mod through <c>net.HttpApi</c>.</summary>
    public sealed class HttpApi
    {
        private readonly HttpRouteRegistry _routes;
        private readonly string _prefix;

        internal HttpApi(HttpRouteRegistry routes, string prefix)
        {
            _routes = routes;
            _prefix = prefix;
        }

        /// <summary>Returns a view of this map whose routes all start with <paramref name="prefix"/>.</summary>
        public HttpApi Group(string prefix)
        {
            ArgumentNullException.ThrowIfNull(prefix);
            return new HttpApi(_routes, Combine(_prefix, prefix));
        }

        /// <summary>Registers a GET route; false when the same method and template is already registered (first wins, one log line), or outside a mod's Configure.</summary>
        public bool MapGet(string path, Func<HttpRequest, HttpResult> handler)
        {
            ArgumentNullException.ThrowIfNull(path);
            ArgumentNullException.ThrowIfNull(handler);
            return RegisterRoute("GET", path, null, (request, _) => Task.FromResult(handler(request)));
        }

        /// <summary>Registers an async GET route; await game work through <see cref="HttpRequest.OnGameThread{T}"/> rather than blocking a server thread.</summary>
        public bool MapGetAsync(string path, Func<HttpRequest, Task<HttpResult>> handler)
        {
            ArgumentNullException.ThrowIfNull(path);
            ArgumentNullException.ThrowIfNull(handler);
            return RegisterRoute("GET", path, null, (request, _) => handler(request));
        }

        /// <summary>Registers a POST route; the handler reads its JSON body with <see cref="HttpRequest.Body{T}"/>.</summary>
        public bool MapPost(string path, Func<HttpRequest, HttpResult> handler)
        {
            ArgumentNullException.ThrowIfNull(path);
            ArgumentNullException.ThrowIfNull(handler);
            return RegisterRoute("POST", path, null, (request, _) => Task.FromResult(handler(request)));
        }

        /// <summary>Registers an async POST route; await game work through <see cref="HttpRequest.OnGameThread{T}"/>.</summary>
        public bool MapPostAsync(string path, Func<HttpRequest, Task<HttpResult>> handler)
        {
            ArgumentNullException.ThrowIfNull(path);
            ArgumentNullException.ThrowIfNull(handler);
            return RegisterRoute("POST", path, null, (request, _) => handler(request));
        }

        /// <summary>Registers a POST route whose JSON body is bound to <typeparamref name="TBody"/> before the handler runs.</summary>
        public bool MapPost<TBody>(string path, Func<HttpRequest, TBody, HttpResult> handler)
        {
            ArgumentNullException.ThrowIfNull(path);
            ArgumentNullException.ThrowIfNull(handler);
            return RegisterRoute("POST", path, typeof(TBody),
                (request, body) => Task.FromResult(handler(request, (TBody)body!)));
        }

        /// <summary>Registers an async POST route whose JSON body is bound to <typeparamref name="TBody"/> before the handler runs.</summary>
        public bool MapPostAsync<TBody>(string path, Func<HttpRequest, TBody, Task<HttpResult>> handler)
        {
            ArgumentNullException.ThrowIfNull(path);
            ArgumentNullException.ThrowIfNull(handler);
            return RegisterRoute("POST", path, typeof(TBody),
                (request, body) => handler(request, (TBody)body!));
        }

        internal HttpRouteRegistry Routes => _routes;

        private bool RegisterRoute(string method, string path, Type? bodyType,
            Func<HttpRequest, object?, Task<HttpResult>> handler)
        {
            string template = Combine(_prefix, path);
            string modId = Ck2NetRuntime.CurrentModId;
            if (modId.Length == 0)
            {
                Ck2NetRuntime.WriteWarning(
                    $"ck2net: route '{method} {template}' registered outside a mod's Configure - refused");
                return false;
            }
            return _routes.Register(method, template, modId, bodyType, handler);
        }

        private static string Combine(string prefix, string path)
        {
            string normalized = NormalizePath(path);
            string head = string.IsNullOrEmpty(prefix) ? string.Empty : NormalizePath(prefix);
            if (head.Length == 0 || head == "/")
                return normalized;
            return normalized == "/" ? head : head + normalized;
        }

        internal static string NormalizePath(string path)
        {
            if (string.IsNullOrWhiteSpace(path))
                throw new ArgumentException("a route path cannot be empty", nameof(path));
            string trimmed = path.Trim();
            if (trimmed[0] != '/')
                trimmed = "/" + trimmed;
            while (trimmed.Length > 1 && trimmed[trimmed.Length - 1] == '/')
                trimmed = trimmed.Substring(0, trimmed.Length - 1);
            return trimmed;
        }
    }

    /// <summary>One request as a route handler sees it: route values, query string and the raw JSON body.</summary>
    public sealed class HttpRequest
    {
        private readonly byte[] _body;
        private readonly IReadOnlyDictionary<string, string> _headers;

        internal HttpRequest(string method, string path, IReadOnlyDictionary<string, string> route,
            IReadOnlyDictionary<string, string> query, IReadOnlyDictionary<string, string> headers,
            string rawTarget, byte[] body, CancellationToken cancellationToken, string modId = "")
        {
            Method = method;
            Path = path;
            Route = route;
            Query = query;
            _headers = headers;
            RawTarget = rawTarget;
            _body = body;
            CancellationToken = cancellationToken;
            ModId = modId;
        }

        public string Method { get; }

        public string Path { get; }

        public IReadOnlyDictionary<string, string> Route { get; }

        internal string ModId { get; }

        public IReadOnlyDictionary<string, string> Query { get; }

        /// <summary>Aborted when the client disconnects; a game-thread wait cancels with it.</summary>
        public CancellationToken CancellationToken { get; }

        /// <summary>True only inside work running on the game thread (the pump tick or an inline re-entrant call).</summary>
        public bool IsOnGameThread => GameThreadDispatcher.IsGameThread;

        public string? RouteValue(string name) => Route.TryGetValue(name, out string? value) ? value : null;

        public string? QueryValue(string name) => Query.TryGetValue(name, out string? value) ? value : null;

        // The unparsed request target as received and the request headers; host routes such as the
        // static UI route validate the raw encoding and read conditional headers.
        internal string RawTarget { get; }

        internal string? HeaderValue(string name) =>
            _headers.TryGetValue(name, out string? value) ? value : null;

        /// <summary>Deserialises the request body with System.Text.Json; invalid JSON surfaces as a 400 response.</summary>
        public T? Body<T>() =>
            _body.Length == 0 ? default : JsonSerializer.Deserialize<T>(_body.AsSpan(), HttpJson.Options);

        /// <summary>Runs <paramref name="work"/> on the game thread (the pump tick) and awaits its copied result. A timeout, closed pump, full queue or shutdown raises <see cref="GameThreadUnavailableException"/>, which the host answers as 503 JSON; a client abort cancels the wait and rethrows <see cref="OperationCanceledException"/> without a 503. Called on the game thread it runs inline instead of deadlocking.</summary>
        public Task<T> OnGameThread<T>(Func<T> work, TimeSpan? timeout = null)
        {
            ArgumentNullException.ThrowIfNull(work);
            return GameThreadDispatcher.Run(work, timeout, CancellationToken, ModId);
        }

        /// <summary>The void form of <see cref="OnGameThread{T}"/>: the action runs on the game thread and completion is awaited.</summary>
        public Task OnGameThread(Action work, TimeSpan? timeout = null)
        {
            ArgumentNullException.ThrowIfNull(work);
            return GameThreadDispatcher.Run(() =>
            {
                work();
                return true;
            }, timeout, CancellationToken, ModId);
        }
    }

    /// <summary>The value a route handler returns: a status code plus an optional JSON or raw-bytes body.</summary>
    public sealed class HttpResult
    {
        private HttpResult(int statusCode, object? body, bool writeBody)
        {
            StatusCode = statusCode;
            Body = body;
            WriteBody = writeBody;
        }

        private HttpResult(int statusCode, byte[]? binaryBody, string? contentType,
            IReadOnlyDictionary<string, string>? headers)
        {
            StatusCode = statusCode;
            IsBinary = true;
            BinaryBody = binaryBody;
            ContentType = contentType;
            Headers = headers;
        }

        private HttpResult(int statusCode, long fixedContentLength, string? contentType,
            IReadOnlyDictionary<string, string>? headers)
        {
            StatusCode = statusCode;
            IsBinary = true;
            FixedContentLength = fixedContentLength;
            ContentType = contentType;
            Headers = headers;
        }

        public int StatusCode { get; }

        public object? Body { get; }

        internal bool WriteBody { get; }

        internal bool IsBinary { get; }

        internal byte[]? BinaryBody { get; }

        internal long? FixedContentLength { get; }

        internal string? ContentType { get; }

        internal IReadOnlyDictionary<string, string>? Headers { get; private set; }

        /// <summary>Adds response headers to any result kind; the host writes them before the body.</summary>
        internal HttpResult WithHeaders(IReadOnlyDictionary<string, string>? headers)
        {
            if (headers == null || headers.Count == 0)
                return this;
            if (Headers == null)
            {
                Headers = headers;
                return this;
            }
            var combined = new Dictionary<string, string>(Headers, StringComparer.Ordinal);
            foreach (KeyValuePair<string, string> header in headers)
                combined[header.Key] = header.Value;
            Headers = combined;
            return this;
        }

        /// <summary>Runs after the response is completed; null for an ordinary result.</summary>
        internal Func<Task>? AfterWrite { get; private set; }

        /// <summary>Attaches work that runs only after the response was written and completed.</summary>
        internal HttpResult WithAfterWrite(Func<Task> afterWrite)
        {
            ArgumentNullException.ThrowIfNull(afterWrite);
            AfterWrite = afterWrite;
            return this;
        }

        public static HttpResult Ok(object? value = null) => new(200, value, true);

        public static HttpResult Created(object? value = null) => new(201, value, true);

        /// <summary>202 Accepted: the request was taken and accepted for processing, with a JSON body describing what was done and what remains pending.</summary>
        public static HttpResult Accepted(object? value = null) => new(202, value, true);

        public static HttpResult NoContent() => new(204, null, false);

        /// <summary>A response with raw bytes, the given status code, media type and optional headers.</summary>
        public static HttpResult Binary(int statusCode, byte[] content, string contentType,
            IReadOnlyDictionary<string, string>? headers = null)
        {
            ArgumentNullException.ThrowIfNull(content);
            ArgumentNullException.ThrowIfNull(contentType);
            return new HttpResult(statusCode, content, contentType, headers);
        }

        /// <summary>200 with raw bytes, the given media type and optional response headers.</summary>
        public static HttpResult Bytes(byte[] content, string contentType,
            IReadOnlyDictionary<string, string>? headers = null) =>
            Binary(200, content, contentType, headers);

        /// <summary>304 Not Modified with no body and optional headers such as ETag and Cache-Control.</summary>
        public static HttpResult NotModified(IReadOnlyDictionary<string, string>? headers = null) =>
            new(304, null, null, headers);

        /// <summary>A binary HEAD response: headers and Content-Length without allocating the body bytes.</summary>
        internal static HttpResult HeadBinary(int statusCode, long contentLength, string contentType,
            IReadOnlyDictionary<string, string>? headers) =>
            new(statusCode, contentLength, contentType, headers);

        public static HttpResult BadRequest(string message) => FromError(400, message);

        public static HttpResult NotFound(string message) => FromError(404, message);

        public static HttpResult Conflict(string message) => FromError(409, message);

        public static HttpResult Unavailable(string message) => FromError(503, message);

        public static HttpResult Error(string message) => FromError(500, message);

        public static HttpResult Error(int statusCode, string message) => FromError(statusCode, message);

        private static HttpResult FromError(int statusCode, string message) =>
            new(statusCode, new HttpError(statusCode, message ?? string.Empty), true);
    }

    /// <summary>The JSON body of an error response: <c>{"status":400,"error":"..."}</c>.</summary>
    public sealed class HttpError
    {
        internal HttpError(int status, string error)
        {
            Status = status;
            Error = error;
        }

        public int Status { get; }

        public string Error { get; }
    }

    internal static class HttpJson
    {
        internal static readonly JsonSerializerOptions Options = new(JsonSerializerDefaults.Web);
    }

    internal sealed class HttpRoute
    {
        internal HttpRoute(string method, string template, string modId, Type? bodyType,
            Func<HttpRequest, object?, Task<HttpResult>> handler, string[] segments)
        {
            Method = method;
            Template = template;
            ModId = modId;
            BodyType = bodyType;
            Handler = handler;
            Segments = segments;
        }

        internal string Method { get; }

        internal string Template { get; }

        internal string ModId { get; }

        internal Type? BodyType { get; }

        internal Func<HttpRequest, object?, Task<HttpResult>> Handler { get; }

        internal string[] Segments { get; }
    }

    internal sealed class HttpRouteRegistry
    {
        private readonly object _gate = new();
        private HttpRoute[] _routes = Array.Empty<HttpRoute>();

        internal bool Register(string method, string template, string modId, Type? bodyType,
            Func<HttpRequest, object?, Task<HttpResult>> handler)
        {
            string normalizedMethod = method.ToUpperInvariant();
            string normalizedTemplate = HttpApi.NormalizePath(template);
            string[] segments = normalizedTemplate.Split('/', StringSplitOptions.RemoveEmptyEntries);

            lock (_gate)
            {
                foreach (HttpRoute existing in _routes)
                {
                    if (!string.Equals(existing.Method, normalizedMethod, StringComparison.Ordinal) ||
                        !string.Equals(existing.Template, normalizedTemplate, StringComparison.OrdinalIgnoreCase))
                        continue;

                    Ck2NetRuntime.WriteWarning(
                        $"ck2net: mod '{modId}' route '{normalizedMethod} {normalizedTemplate}' is already registered by mod '{existing.ModId}' - refused");
                    return false;
                }

                var route = new HttpRoute(normalizedMethod, normalizedTemplate, modId, bodyType, handler, segments);
                var next = new HttpRoute[_routes.Length + 1];
                Array.Copy(_routes, next, _routes.Length);
                next[next.Length - 1] = route;
                Volatile.Write(ref _routes, next);
                return true;
            }
        }

        internal HttpRoute[] Snapshot() => Volatile.Read(ref _routes);
    }
}
