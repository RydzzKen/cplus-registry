# harbor.cp - a tiny HTTP server framework for C+ (external module)
#
# Requires the built-in `net` and `fs` modules. Single-threaded: one connection
# at a time, with HTTP/1.1 keep-alive (idle timeout 15 s, max 100 requests per
# connection). Static files are read with `fs.read`; `realpath` (from `shell`)
# is only used to resolve symlinks and enforce the mount boundary, so this
# module stays POSIX-only, like `net`.
#
#   import "harbor"
#   let app = harbor.new()
#   app.get("/", fn(req) { return "Hello" })
#   app.listen(8080)
#
# Handler receives a request dictionary:
#   req.method   "GET", "POST", ...
#   req.path     path without query string
#   req.target   original request target (path + query)
#   req.query    dictionary of query parameters
#   req.headers  dictionary of lower-cased header names
#   req.body     request body (string)
#   req.params   dictionary of :params from the route pattern
#
# Handler returns a string (200 text/plain) or a response dictionary:
#   {"status": 200, "headers": {...}, "body": "..."}
# Helpers: harbor.json, harbor.text, harbor.html, harbor.html_file,
#          harbor.file, harbor.status, harbor.redirect,
#          harbor.redirect_code, harbor.not_found.
# App methods also include app.static(url_prefix, directory) for confined
# static file serving (GET only, with an index.html default).

import "net"
import "json"
import "fs"
import "shell"

let _json_mod = json

# ---------------------------------------------------------------- helpers

fn _index_of(s, sub) {
  if len(sub) == 0 { return 0 }
  let i = 0
  while i + len(sub) <= len(s) {
    if substr(s, i, len(sub)) == sub { return i }
    i = i + 1
  }
  return -1
}

fn _lower(s) {
  let up = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
  let lo = "abcdefghijklmnopqrstuvwxyz"
  let out = ""
  let i = 0
  while i < len(s) {
    let ch = substr(s, i, 1)
    let at = _index_of(up, ch)
    if at >= 0 {
      out = out + substr(lo, at, 1)
    } else {
      out = out + ch
    }
    i = i + 1
  }
  return out
}

fn _trim(s) {
  let start = 0
  let end = len(s)
  while start < end {
    let ch = substr(s, start, 1)
    if ch == " " or ch == "\t" or ch == "\r" or ch == "\n" {
      start = start + 1
    } else {
      break
    }
  }
  while end > start {
    let ch = substr(s, end - 1, 1)
    if ch == " " or ch == "\t" or ch == "\r" or ch == "\n" {
      end = end - 1
    } else {
      break
    }
  }
  return substr(s, start, end - start)
}

# bungkus path untuk /bin/sh, aman untuk spasi dan tanda kutip
fn _shell_quote(s) {
  let out = "'"
  let i = 0
  while i < len(s) {
    let ch = substr(s, i, 1)
    if ch == "'" {
      out = out + "'\\''"
    } else {
      out = out + ch
    }
    i = i + 1
  }
  return out + "'"
}

# baca isi file in-process; nil kalau tidak bisa dibaca
fn _read_file(path) {
  try {
    return fs.read(path)
  } catch e {
    return nil
  }
}

fn _real_path(path) {
  let r = shell.run("realpath -e -- " + _shell_quote(path))
  if not r.ok { return nil }
  let out = r.out
  if len(out) > 0 and substr(out, len(out) - 1, 1) == "\n" {
    out = substr(out, 0, len(out) - 1)
  }
  return out
}

fn _is_directory(path) {
  return fs.is_dir(path)
}

fn _is_regular_file(path) {
  return fs.is_file(path)
}

fn _within_directory(root, path) {
  if root == "/" { return len(path) > 0 and substr(path, 0, 1) == "/" }
  if len(path) <= len(root) { return false }
  let root_match = substr(path, 0, len(root)) == root
  let separator_match = substr(path, len(root), 1) == "/"
  return root_match and separator_match
}

fn _extension(path) {
  let i = len(path) - 1
  while i >= 0 {
    let ch = substr(path, i, 1)
    if ch == "." { return _lower(substr(path, i + 1, len(path) - i - 1)) }
    if ch == "/" { break }
    i = i - 1
  }
  return ""
}

fn _mime(path) {
  let ext = _extension(path)
  if ext == "html" or ext == "htm" { return "text/html; charset=utf-8" }
  if ext == "css" { return "text/css; charset=utf-8" }
  if ext == "js" { return "application/javascript; charset=utf-8" }
  if ext == "json" { return "application/json; charset=utf-8" }
  if ext == "txt" { return "text/plain; charset=utf-8" }
  if ext == "svg" { return "image/svg+xml" }
  if ext == "png" { return "image/png" }
  if ext == "jpg" or ext == "jpeg" { return "image/jpeg" }
  if ext == "gif" { return "image/gif" }
  if ext == "webp" { return "image/webp" }
  if ext == "ico" { return "image/x-icon" }
  if ext == "woff2" { return "font/woff2" }
  if ext == "pdf" { return "application/pdf" }
  return "application/octet-stream"
}

fn _split(s, sep) {
  let out = []
  if len(sep) == 0 { return out }
  let start = 0
  let i = 0
  while i + len(sep) <= len(s) {
    if substr(s, i, len(sep)) == sep {
      push(out, substr(s, start, i - start))
      i = i + len(sep)
      start = i
    } else {
      i = i + 1
    }
  }
  push(out, substr(s, start, len(s) - start))
  return out
}

fn _hexval(ch) {
  return _index_of("0123456789abcdef", _lower(ch))
}

# decode %XX and '+' in a query string or path segment
fn _url_decode(s) {
  let out = ""
  let i = 0
  while i < len(s) {
    let ch = substr(s, i, 1)
    if ch == "+" {
      out = out + " "
      i = i + 1
    } else if ch == "%" and i + 2 < len(s) {
      let hi = _hexval(substr(s, i + 1, 1))
      let lo = _hexval(substr(s, i + 2, 1))
      if hi >= 0 and lo >= 0 {
        let byte = hi * 16 + lo
        if byte != 0 { out = out + chr(byte) }
        i = i + 3
      } else {
        out = out + ch
        i = i + 1
      }
    } else {
      out = out + ch
      i = i + 1
    }
  }
  return out
}

fn _parse_query(qs) {
  let out = {}
  if qs == "" { return out }
  let pairs = _split(qs, "&")
  let i = 0
  while i < len(pairs) {
    let pair = pairs[i]
    let eq = _index_of(pair, "=")
    if eq >= 0 {
      let key = _url_decode(substr(pair, 0, eq))
      let value = _url_decode(substr(pair, eq + 1, len(pair) - eq - 1))
      out[key] = value
    } else {
      out[_url_decode(pair)] = ""
    }
    i = i + 1
  }
  return out
}

# ---------------------------------------------------------------- request

fn _read_request(c) {
  let raw = ""
  while true {
    let chunk = net.read(c, 4096)
    if chunk == nil { return nil }
    raw = raw + chunk
    if _index_of(raw, "\r\n\r\n") >= 0 { break }
    if len(raw) > 65536 { return nil }   # header terlalu besar
  }

  let end = _index_of(raw, "\r\n\r\n")
  let head = substr(raw, 0, end)
  let rest = substr(raw, end + 4, len(raw) - end - 4)
  let lines = _split(head, "\r\n")
  let first = _split(lines[0], " ")
  if len(first) < 2 { return nil }

  let method = first[0]
  let target = first[1]
  let version = ""
  if len(first) >= 3 { version = first[2] }
  let headers = {}
  let i = 1
  while i < len(lines) {
    let line = lines[i]
    let colon = _index_of(line, ":")
    if colon > 0 {
      let name = _lower(_trim(substr(line, 0, colon)))
      headers[name] = _trim(substr(line, colon + 1, len(line) - colon - 1))
    }
    i = i + 1
  }

  if headers["expect"] != nil and _lower(headers["expect"]) == "100-continue" {
    net.write(c, "HTTP/1.1 100 Continue\r\n\r\n")
  }

  let clen = 0
  if headers["content-length"] != nil {
    clen = int(headers["content-length"])
    if clen == nil or clen < 0 { clen = 0 }
  }
  if clen > 8388608 { return nil }   # body maksimal 8 MB
  let body = rest
  while len(body) < clen {
    let chunk = net.read(c, 4096)
    if chunk == nil { break }
    body = body + chunk
  }
  if len(body) > clen { body = substr(body, 0, clen) }

  let path = target
  let query = {}
  let q = _index_of(target, "?")
  if q >= 0 {
    path = substr(target, 0, q)
    query = _parse_query(substr(target, q + 1, len(target) - q - 1))
  }

  return {"method": method, "path": path, "target": target, "query": query,
          "headers": headers, "body": body, "params": {}, "version": version}
}

# true kalau header bernilai daftar token (dipisah koma) memuat token tertentu
fn _has_token(value, token) {
  if value == nil or type(value) != "string" { return false }
  let parts = _split(value, ",")
  let i = 0
  while i < len(parts) {
    if _lower(_trim(parts[i])) == token { return true }
    i = i + 1
  }
  return false
}

# HTTP/1.1 tetap hidup kecuali "Connection: close"; HTTP/1.0 hanya kalau
# klien meminta "Connection: keep-alive".
fn _wants_keep_alive(req) {
  let conn = req.headers["connection"]
  if _has_token(conn, "close") { return false }
  if req["version"] == "HTTP/1.1" { return true }
  if _has_token(conn, "keep-alive") { return true }
  return false
}

# params dictionary kalau route cocok, nil kalau tidak
fn _match_route(route, method, path) {
  if route.method != method { return nil }
  let want = _split(route.path, "/")
  let got = _split(path, "/")
  if len(want) != len(got) { return nil }
  let params = {}
  let i = 0
  while i < len(want) {
    let seg = want[i]
    if len(seg) > 0 and substr(seg, 0, 1) == ":" {
      params[substr(seg, 1, len(seg) - 1)] = _url_decode(got[i])
    } else if seg != got[i] {
      return nil
    }
    i = i + 1
  }
  return params
}

# Relative file path kalau URL berada di mount; nil jika tidak cocok.
fn _static_relative(prefix, path) {
  if prefix == "/" {
    if len(path) > 0 and substr(path, 0, 1) == "/" {
      return substr(path, 1, len(path) - 1)
    }
    return nil
  }
  if path == prefix { return "" }
  if len(path) > len(prefix) {
    if substr(path, 0, len(prefix)) != prefix { return nil }
    if substr(path, len(prefix), 1) != "/" { return nil }
    return substr(path, len(prefix) + 1, len(path) - len(prefix) - 1)
  }
  return nil
}

# Decode %XX in URL paths, preserving '+' as a literal plus sign.
fn _url_decode_path(s) {
  let out = ""
  let i = 0
  while i < len(s) {
    let ch = substr(s, i, 1)
    if ch == "%" and i + 2 < len(s) {
      let hi = _hexval(substr(s, i + 1, 1))
      let lo = _hexval(substr(s, i + 2, 1))
      if hi >= 0 and lo >= 0 {
        let byte = hi * 16 + lo
        if byte == 0 { return nil }
        out = out + chr(byte)
        i = i + 3
      } else {
        out = out + ch
        i = i + 1
      }
    } else {
      out = out + ch
      i = i + 1
    }
  }
  return out
}

fn _static_file(mount, relative) {
  if relative == "" { relative = "index.html" }
  let decoded = _url_decode_path(relative)
  if decoded == nil { return _status(400, "Bad Request") }

  # Resolve symlinks and dot segments, then enforce the canonical root boundary.
  let path = _real_path(mount.root + "/" + decoded)
  if path == nil or not _within_directory(mount.root, path) {
    return _status(404, "Not Found")
  }
  if not _is_regular_file(path) { return _status(404, "Not Found") }
  let body = _read_file(path)
  if body == nil { return _status(404, "Not Found") }
  return _response(200, {"Content-Type": _mime(path)}, body)
}

fn _dispatch_static(app, req) {
  if req.method != "GET" { return nil }
  let selected = nil
  let selected_relative = ""
  let best_len = -1
  let i = 0
  while i < len(app.statics) {
    let mount = app.statics[i]
    let relative = _static_relative(mount.prefix, req.path)
    if relative != nil and len(mount.prefix) > best_len {
      selected = mount
      selected_relative = relative
      best_len = len(mount.prefix)
    }
    i = i + 1
  }
  if selected == nil { return nil }
  return _static_file(selected, selected_relative)
}

# ---------------------------------------------------------------- response

fn _response(status, headers, body) {
  return {"status": status, "headers": headers, "body": body}
}

fn _reason(code) {
  if code == 200 { return "OK" }
  if code == 201 { return "Created" }
  if code == 202 { return "Accepted" }
  if code == 204 { return "No Content" }
  if code == 301 { return "Moved Permanently" }
  if code == 302 { return "Found" }
  if code == 303 { return "See Other" }
  if code == 304 { return "Not Modified" }
  if code == 307 { return "Temporary Redirect" }
  if code == 308 { return "Permanent Redirect" }
  if code == 400 { return "Bad Request" }
  if code == 401 { return "Unauthorized" }
  if code == 403 { return "Forbidden" }
  if code == 404 { return "Not Found" }
  if code == 405 { return "Method Not Allowed" }
  if code == 409 { return "Conflict" }
  if code == 418 { return "I'm a teapot" }
  if code == 422 { return "Unprocessable Entity" }
  if code == 429 { return "Too Many Requests" }
  if code == 500 { return "Internal Server Error" }
  if code == 502 { return "Bad Gateway" }
  if code == 503 { return "Service Unavailable" }
  return "OK"
}

fn _send(c, resp, keep_alive = false) {
  let status = 200
  let headers = {}
  let body = ""
  if type(resp) == "dictionary" {
    if resp["status"] != nil { status = resp["status"] }
    if resp["headers"] != nil { headers = resp["headers"] }
    if resp["body"] != nil { body = resp["body"] }
  } else if resp != nil {
    body = resp
  }
  if type(body) != "string" { body = str(body) }
  if headers["Content-Type"] == nil {
    headers["Content-Type"] = "text/plain; charset=utf-8"
  }

  let head = "HTTP/1.1 " + str(status) + " " + _reason(status) + "\r\n"
  head = head + "Content-Length: " + str(len(body)) + "\r\n"
  if keep_alive {
    head = head + "Connection: keep-alive\r\n"
  } else {
    head = head + "Connection: close\r\n"
  }
  let names = keys(headers)
  let i = 0
  while i < len(names) {
    head = head + names[i] + ": " + str(headers[names[i]]) + "\r\n"
    i = i + 1
  }
  head = head + "\r\n"
  net.write(c, head)
  if len(body) > 0 { net.write(c, body) }
}

fn _dispatch(app, req) {
  let i = 0
  while i < len(app.routes) {
    let route = app.routes[i]
    let params = _match_route(route, req.method, req.path)
    if params != nil {
      req["params"] = params
      try {
        return route.handler(req)
      } catch e {
        return _status(500, "Internal Server Error: " + e)
      }
    }
    i = i + 1
  }
  let static_response = _dispatch_static(app, req)
  if static_response != nil { return static_response }
  if app["on_fallback"] != nil {
    try {
      return app["on_fallback"](req)
    } catch e {
      return _status(500, "Internal Server Error: " + e)
    }
  }
  return _status(404, "Not Found")
}

fn _serve(app, server) {
  while true {
    let c = net.accept(server)
    net.timeout(c, 15000)   # batas idle antar-request (keep-alive)
    _serve_connection(app, c)
    net.close(c)
  }
}

# Layani satu koneksi; ulangi selama klien meminta keep-alive, maksimal 100
# request. Request pertama yang gagal di-parse tetap dibalas 400 seperti dulu;
# kegagalan pada request berikutnya (timeout/klien menutup) langsung ditutup.
fn _serve_connection(app, c) {
  let count = 0
  while count < 100 {
    let req = _read_request(c)
    if req == nil {
      if count == 0 { _send(c, _status(400, "Bad Request")) }
      return
    }
    count = count + 1
    let keep_alive = count < 100 and _wants_keep_alive(req)
    _send(c, _dispatch(app, req), keep_alive)
    if not keep_alive { return }
  }
}

# ---------------------------------------------------------------- public

fn _text_at(code, body) {
  return _response(code, {"Content-Type": "text/plain; charset=utf-8"}, body)
}

fn _status(code, body) {
  if body == nil { body = "" }
  return _text_at(code, str(body))
}

fn text(s) {
  return _text_at(200, s)
}

fn html(s) {
  return _response(200, {"Content-Type": "text/html; charset=utf-8"}, s)
}

# sajikan file HTML dari disk; 404 kalau tidak bisa dibaca
fn html_file(path) {
  let body = _read_file(path)
  if body == nil { return _status(404, "Not Found") }
  return _response(200, {"Content-Type": "text/html; charset=utf-8"}, body)
}

# sajikan file apa pun; tipe konten ditebak dari ekstensi
fn file(path) {
  let body = _read_file(path)
  if body == nil { return _status(404, "Not Found") }
  return _response(200, {"Content-Type": _mime(path)}, body)
}

fn _json_response(obj) {
  let headers = {"Content-Type": "application/json; charset=utf-8"}
  return _response(200, headers, _json_mod.stringify(obj))
}

fn status(code, body) {
  return _status(code, body)
}

fn redirect(url) {
  return _response(302, {"Location": url}, "")
}

fn redirect_code(url, code) {
  return _response(code, {"Location": url}, "")
}

fn not_found() {
  return _status(404, "Not Found")
}

fn new() {
  let app = {"routes": [], "statics": [], "on_fallback": nil}

  fn route(method, path, handler) {
    push(app.routes, {"method": method, "path": path, "handler": handler})
  }
  fn get(path, handler) { route("GET", path, handler) }
  fn post(path, handler) { route("POST", path, handler) }
  fn put(path, handler) { route("PUT", path, handler) }
  fn patch(path, handler) { route("PATCH", path, handler) }
  fn remove(path, handler) { route("DELETE", path, handler) }
  fn fallback(handler) { app["on_fallback"] = handler }
  fn static(prefix, directory) {
    if type(prefix) != "string" { return false }
    if type(directory) != "string" { return false }
    if len(prefix) == 0 { return false }
    if substr(prefix, 0, 1) != "/" { return false }
    if _index_of(prefix, "?") >= 0 { return false }
    if _index_of(prefix, "#") >= 0 { return false }
    while len(prefix) > 1 and substr(prefix, len(prefix) - 1, 1) == "/" {
      prefix = substr(prefix, 0, len(prefix) - 1)
    }
    let parts = _split(prefix, "/")
    let i = 0
    while i < len(parts) {
      if parts[i] == "." or parts[i] == ".." { return false }
      i = i + 1
    }
    let root = _real_path(directory)
    if root == nil or not _is_directory(root) { return false }
    push(app.statics, {"prefix": prefix, "root": root})
    return true
  }

  fn bind(port, host = "127.0.0.1") { return net.listen(port, host) }
  fn bind_all(port) { return bind(port, "0.0.0.0") }
  fn serve(server) { _serve(app, server) }

  fn listen(port, host = "127.0.0.1") {
    let server = net.listen(port, host)
    print("harbor listening on http://" + host + ":" + str(net.port(server)))
    _serve(app, server)
  }
  fn listen_all(port) {
    listen(port, "0.0.0.0")
  }

  app["route"] = route
  app["get"] = get
  app["post"] = post
  app["put"] = put
  app["patch"] = patch
  app["delete"] = remove
  app["fallback"] = fallback
  app["static"] = static
  app["bind"] = bind
  app["bind_all"] = bind_all
  app["serve"] = serve
  app["listen"] = listen
  app["listen_all"] = listen_all
  return app
}

# public alias: harbor.json(obj) -> response with JSON body
let json = _json_response
