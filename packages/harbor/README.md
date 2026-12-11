# harbor

A tiny HTTP server framework for C+, written as an external module on top of
the built-in `net`, `fs`, `shell`, `time`, and `datetime` modules.

Requires C+ v0.8 or newer, whose `net.select` releases the run token while
waiting.

```cplus
import "harbor"

let app = harbor.new()

app.get("/", fn(req) {
  return "Hello from C+"
})

app.get("/hello/:name", fn(req) {
  return "Hello, " + req.params.name
})

app.listen(8080)
```

```
$ cplus app.cp
harbor listening on http://127.0.0.1:8080
$ curl http://127.0.0.1:8080/hello/budi
Hello, budi
```

## Install

From the C+ registry:

```sh
cplus install harbor
```

Then `import "harbor"` in any project. The installer copies the single
`harbor.cp` file into `~/.local/share/cplus/modules/`.

Manual alternative if you prefer a per-project copy:

```sh
mkdir -p modules
cp packages/harbor/harbor.cp modules/
```

## Request

Every handler receives a request dictionary:

| Field | Type | Description |
|---|---|---|
| `req.method` | string | `GET`, `POST`, `PUT`, `PATCH`, `DELETE`, ... |
| `req.path` | string | path without the query string |
| `req.target` | string | original request target (path + query) |
| `req.query` | dictionary | decoded query parameters |
| `req.headers` | dictionary | header names lower-cased |
| `req.body` | string | request body (empty for most GETs) |
| `req.params` | dictionary | `:name` values captured by the route |

```cplus
app.get("/search", fn(req) {
  return "q = " + req.query["q"]
})

app.get("/user/:id", fn(req) {
  return "user " + req.params.id
})
```

## Response

Returning a string sends `200 text/plain`. Returning a dictionary gives full
control:

```cplus
app.get("/created", fn(req) {
  return {
    "status": 201,
    "headers": {"X-Example": "yes", "Content-Type": "text/plain"},
    "body": "created"
  }
})
```

Helpers:

| Helper | Result |
|---|---|
| `harbor.text(s)` | `200 text/plain` |
| `harbor.html(s)` | `200 text/html` from a string |
| `harbor.html_file(path)` | `200 text/html` from a file; `404` if unreadable |
| `harbor.file(path)` | file response with MIME type guessed from the extension; `404` if unreadable |
| `harbor.json(value)` | `200 application/json` using `json.stringify` |
| `harbor.status(code, body)` | arbitrary status with `text/plain` |
| `harbor.redirect(url)` | `302` with `Location` |
| `harbor.redirect_code(url, code)` | redirect with a custom status |
| `harbor.not_found()` | `404 Not Found` |

```cplus
app.get("/api", fn(req) {
  return harbor.json({"ok": true, "query": req.query})
})
```

HTML can be inline or loaded from a file:

```cplus
app.get("/", fn(req) {
  return harbor.html("<h1>Hello</h1>")          // inline
})

app.get("/about", fn(req) {
  return harbor.html_file("public/about.html")  // external file
})

app.get("/style.css", fn(req) {
  return harbor.file("public/style.css")        // MIME from .css
})
```

File paths are relative to the server process working directory. Do not pass an
untrusted request path straight into `html_file`/`file`: validate it and reject
`..` segments first. Files are read in-process with `fs.read`; `realpath` (from
`shell`) is used only for static mounts to resolve symlinks, so this part is
POSIX-only.

Handlers run inside `try/catch`; an uncaught C+ error becomes
`500 Internal Server Error` instead of killing the server. This also applies
when the error happens inside an `async fn` handler.

## Async handlers

Harbor accepts `async fn` handlers, and it awaits the returned task before
building the response. A handler that waits on `fs`, `shell`, `http`, or
`threading.sleep` releases the run token, so other connections keep being
served while it waits:

```cplus
import "harbor"
import "http"
import "threading"

let app = harbor.new()

app.get("/", fn(req) {
  return "Hello from C+"
})

app.get("/quote", async fn(req) {
  let res = http.get("https://example.com/api/quote")
  return harbor.json({"status": res.status_code, "body": res.text})
})

app.get("/slow", async fn(req) {
  threading.sleep(500)        // other requests still get answered
  return "finally"
})

app.listen(8080)
```

Requests are processed by a small pool of worker coroutines (currently 4).
Up to four slow handlers can therefore wait at the same time; more requests
queue in their worker and run as soon as it is free. Responses on a single
keep-alive connection are still written in request order, and errors from an
`async fn` become a normal `500` response.

## App API

| Method | Description |
|---|---|
| `app.get(path, handler)` | register a GET route |
| `app.post(path, handler)` | register a POST route |
| `app.put(path, handler)` | register a PUT route |
| `app.patch(path, handler)` | register a PATCH route |
| `app.delete(path, handler)` | register a DELETE route |
| `app.route(method, path, handler)` | register any method |
| `app.fallback(handler)` | handler for unmatched routes |
| `app.static(urlPrefix, directory)` | mount a directory under a URL prefix; returns `true` on success |
| `app.bind(port[, host])` | create a server socket; defaults to `127.0.0.1`; returns fd |
| `app.bind_all(port)` | same, but on `0.0.0.0` |
| `app.serve(server)` | accept loop for an existing server fd |
| `app.listen(port[, host])` | bind + print the address + serve; defaults to `127.0.0.1` |
| `app.listen_all(port)` | same, but on `0.0.0.0` |

Pass `"0.0.0.0"` to listen on every IPv4 interface, including the LAN:

```cplus
app.static("/", "public")
app.listen(8080, "0.0.0.0")
```

`0.0.0.0` is the bind address, not an address to open in a browser. Other
devices should connect to the server computer's LAN IP, for example
`http://192.168.1.20:8080/`. Binding all interfaces may expose the server beyond
the local network depending on firewall and router settings.

### Static directory

Mount a directory to serve its files under a URL prefix:

```cplus
app.static("/public", "public")
app.static("/assets", "assets", 86400)
```

Then `public/index.html` is served at `/public` and `/public/`, and
`public/css/site.css` at `/public/css/site.css`. The mount only handles `GET`;
explicit routes are checked first, and the most-specific matching static mount
wins. Missing files return `404`.

Static responses include `ETag`, `Last-Modified`, `Cache-Control`,
`Accept-Ranges: bytes`, and `Content-Length`. The optional third argument is the
`max-age` in seconds (default `3600`; `0` disables caching). An
`If-None-Match` request with a matching ETag returns `304 Not Modified`.

Single `Range: bytes=...` requests return `206 Partial Content` with
`Content-Range`; unsatisfiable ranges return `416 Range Not Satisfiable`.
Multi-range requests are ignored and receive the full `200` response. C+ strings
preserve their byte length, so `harbor.file` and `app.static` can serve binary
files, including files containing NUL bytes.

The directory is resolved when mounted. Requested paths are URL-decoded and
canonicalized before serving; paths and symlinks that resolve outside the
mounted directory are rejected with `404`. `app.static` returns `false` if its
prefix or directory is invalid. Do not put secrets in a directory you mount.
Paths are relative to the server process working directory.

`port` may be `0` to let the OS choose a free port. Use `net.port(server)` to
read the actual port, which is useful in tests:

```cplus
import "harbor"
import "net"
import "json"

let app = harbor.new()
app.get("/", fn(req) { return "ok" })

let server = app.bind(0)
json.write(arg(0), net.port(server))
app.serve(server)
```

## Limits

- One event loop with a pool of 4 worker coroutines. At most four requests are
  in progress at once; further requests wait in the worker queue. A handler that
  never yields still delays the worker running it, but not the accept loop or
  the other workers.
- HTTP/1.1 keep-alive is supported (idle timeout 15 s, max 100 requests per
  connection); `Connection: close` and HTTP/1.0 without `keep-alive` close the
  socket after the response. Buffered pipelined requests are handled in order.
- IPv4 only; no TLS.
- No middleware, cookies, or sessions yet.
- Request bodies must use `Content-Length`; chunked transfer encoding is not
  supported. Bodies are capped at 8 MB, headers at 64 KB.
- Header names are lower-cased on input. Response header names are written
  exactly as given.
- Request and response bodies are byte-oriented C+ strings and may contain NUL
  bytes. Paths, headers, and routing strings still follow their respective
  text/HTTP constraints.
- Logs printed from `listen` are line-buffered on a terminal, but may be fully
  buffered when stdout is redirected to a file.

## License

Same license as the C+ interpreter repository.
