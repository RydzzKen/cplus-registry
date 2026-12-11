# harbor.cp - a tiny HTTP server framework for C+ (external module)
#
# Requires the built-in `net`, `fs`, `shell`, `time`, and `datetime` modules,
# plus a C+ build whose `net.select` releases the run token while waiting
# (v0.8 or newer).
# Event loop: many connections are served concurrently with `net.select`.
# Every complete request is handed to a small pool of worker coroutines, so an
# `async fn` handler, or a regular handler waiting on `fs`/`shell`/`http` work,
# releases the run token and the event loop can keep serving other connections.
# HTTP/1.1 keep-alive has a 15 s idle timeout and a 100-request cap. Static
# files are read with `fs.read` and `fs.read_range`, served with
# ETag/Last-Modified/Cache-Control, conditional requests (304), and
# single-range requests (206/416). `realpath` (from `shell`) is only used to
# resolve symlinks and enforce the mount boundary, so this module stays
# POSIX-only, like `net`.
#
#   import "harbor"
#   let app = harbor.new()
#   app.get("/", fn(req) { return "Hello" })
#   app.get("/slow", async fn(req) {
#     let res = http.get("https://example.com/api")
#     return harbor.json({"status": res.status_code})
#   })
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
# App methods also include app.static(url_prefix, directory [, max_age]) for
# confined static file serving (GET only, with an index.html default, caching
# headers, and single-range requests).

import "net"
import "json"
import "fs"
import "shell"
import "time"
import "datetime"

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

fn _parse_buffered(raw) {
  let end = _index_of(raw, "\r\n\r\n")
  if end < 0 {
    if len(raw) > 65536 { return nil }   # header terlalu besar
    return {"more": true, "expect": false}
  }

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

  let clen = 0
  if headers["content-length"] != nil {
    clen = int(headers["content-length"])
    if clen == nil or clen < 0 { clen = 0 }
  }
  if clen > 8388608 { return nil }   # body maksimal 8 MB
  if len(rest) < clen {
    let expect = headers["expect"] != nil and _lower(headers["expect"]) == "100-continue"
    return {"more": true, "expect": expect}
  }

  let body = substr(rest, 0, clen)
  let leftover = substr(rest, clen, len(rest) - clen)
  let path = target
  let query = {}
  let q = _index_of(target, "?")
  if q >= 0 {
    path = substr(target, 0, q)
    query = _parse_query(substr(target, q + 1, len(target) - q - 1))
  }

  let req = {"method": method, "path": path, "target": target, "query": query,
             "headers": headers, "body": body, "params": {}, "version": version}
  return {"more": false, "req": req, "rest": leftover}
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

fn _http_date(ts) {
  return datetime.format_utc(ts, "%a, %d %b %Y %H:%M:%S GMT")
}

# ETag dari mtime + ukuran file: murah dan cukup sebagai validator statis.
fn _etag_for(size, mtime) {
  return "\"" + str(mtime) + "-" + str(size) + "\""
}

# If-None-Match: "*" atau daftar ETag dipisah koma (prefix weak W/ diabaikan).
fn _etag_matches(header, etag) {
  if header == nil or type(header) != "string" { return false }
  let parts = _split(header, ",")
  let i = 0
  while i < len(parts) {
    let v = _trim(parts[i])
    if v == "*" { return true }
    if len(v) > 2 and substr(v, 0, 2) == "W/" { v = substr(v, 2, len(v) - 2) }
    if v == etag { return true }
    i = i + 1
  }
  return false
}

# Satu rentang saja. Hasil:
#   nil                       -> tidak ada / tidak didukung (balas 200 penuh)
#   {"invalid": true}         -> tidak bisa dipenuhi (balas 416)
#   {"start": n, "end": n}    -> potongan inklusif
fn _parse_range(value, size) {
  if value == nil or type(value) != "string" { return nil }
  if len(value) < 6 or _lower(substr(value, 0, 6)) != "bytes=" { return nil }
  let spec = _trim(substr(value, 6, len(value) - 6))
  if _index_of(spec, ",") >= 0 { return nil }   # multi-range tidak didukung
  let dash = _index_of(spec, "-")
  if dash < 0 { return {"invalid": true} }
  let start_s = _trim(substr(spec, 0, dash))
  let end_s = _trim(substr(spec, dash + 1, len(spec) - dash - 1))
  if size <= 0 { return {"invalid": true} }
  if len(start_s) == 0 {
    let n = int(end_s)
    if n == nil or n <= 0 { return {"invalid": true} }
    if n > size { n = size }
    return {"start": size - n, "end": size - 1}
  }
  let start = int(start_s)
  if start == nil or start < 0 or start >= size { return {"invalid": true} }
  let last = size - 1
  if len(end_s) > 0 {
    let end = int(end_s)
    if end == nil or end < start { return {"invalid": true} }
    if end < last { last = end }
  }
  return {"start": start, "end": last}
}

fn _static_file(mount, relative, req) {
  if relative == "" { relative = "index.html" }
  let decoded = _url_decode_path(relative)
  if decoded == nil { return _status(400, "Bad Request") }

  # Resolve symlinks and dot segments, then enforce the canonical root boundary.
  let path = _real_path(mount.root + "/" + decoded)
  if path == nil or not _within_directory(mount.root, path) {
    return _status(404, "Not Found")
  }
  if not _is_regular_file(path) { return _status(404, "Not Found") }

  let size = fs.size(path)
  let mtime = fs.mtime(path)
  let etag = _etag_for(size, mtime)
  let headers = {
    "Content-Type": _mime(path),
    "ETag": etag,
    "Last-Modified": _http_date(mtime),
    "Cache-Control": "public, max-age=" + str(mount.max_age),
    "Accept-Ranges": "bytes"
  }

  # Klien sudah punya versi yang sama.
  if _etag_matches(req.headers["if-none-match"], etag) {
    return {"status": 304, "headers": headers, "body": ""}
  }

  let range = _parse_range(req.headers["range"], size)
  if range != nil {
    if range["invalid"] {
      headers["Content-Range"] = "bytes */" + str(size)
      return {"status": 416, "headers": headers, "body": ""}
    }
    let start = range["start"]
    let end = range["end"]
    let part = fs.read_range(path, start, end - start + 1)
    headers["Content-Range"] = "bytes " + str(start) + "-" + str(end) + "/" + str(size)
    return {"status": 206, "headers": headers, "body": part}
  }

  let body = _read_file(path)
  if body == nil { return _status(404, "Not Found") }
  return {"status": 200, "headers": headers, "body": body}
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
  return _static_file(selected, selected_relative, req)
}

# ---------------------------------------------------------------- response

fn _response(status, headers, body) {
  return {"status": status, "headers": headers, "body": body}
}

fn _reason(code) {
  if code == 200 { return "OK" }
  if code == 206 { return "Partial Content" }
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
  if code == 416 { return "Range Not Satisfiable" }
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
  # 304/204 tidak boleh membawa body; Content-Length juga dihilangkan untuk 304
  # supaya tidak menyesatkan klien tentang ukuran representasi.
  if status != 304 and status != 204 {
    head = head + "Content-Length: " + str(len(body)) + "\r\n"
  }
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
  # Kirim header dan body dalam satu write. Dua write kecil berturut-turut
  # bisa tertahan Nagle menunggu delayed ACK (~40 ms) pada koneksi keep-alive.
  if len(body) > 0 { head = head + body }
  net.write(c, head)
}

# Handler async fn mengembalikan task; await di sini supaya error dan hasilnya
# diproses seperti handler biasa. await atas nilai non-task mengembalikan nilai
# itu langsung.
fn _handler_result(out) {
  if type(out) == "task" { return await out }
  return out
}

fn _dispatch(app, req) {
  let i = 0
  while i < len(app.routes) {
    let route = app.routes[i]
    let params = _match_route(route, req.method, req.path)
    if params != nil {
      req["params"] = params
      try {
        return _handler_result(route.handler(req))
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
      return _handler_result(app["on_fallback"](req))
    } catch e {
      return _status(500, "Internal Server Error: " + e)
    }
  }
  return _status(404, "Not Found")
}

fn _list_has(list, value) {
  let i = 0
  while i < len(list) {
    if list[i] == value { return true }
    i = i + 1
  }
  return false
}

# Selesaikan satu request di worker coroutine. Handler async atau handler yang
# menunggu worker fs/http/shell melepas run token, sehingga event loop utama
# tetap bisa melayani koneksi lain.
fn _handle_request(app, conn, req, keep_alive) {
  try {
    let response = _dispatch(app, req)
    if conn["open"] {
      _send(conn.fd, response, keep_alive)
    }
    if not keep_alive {
      net.close(conn.fd)
      conn["open"] = false
    }
  } catch e {
    if conn["open"] {
      _send(conn.fd, _status(500, "Internal Server Error: " + e))
      net.close(conn.fd)
      conn["open"] = false
    }
  }
  conn["last"] = time.clock()
  conn["busy"] = false
}

# Worker coroutine dipakai ulang untuk banyak request. Ini menjaga jumlah
# coroutine tetap terbatas saat server berjalan lama, tanpa polling: semua
# worker menunggu di net.select pada socket bangunnya masing-masing, dan event
# loop menulis satu byte ke socket itu saat ada job baru.
let _REQUEST_WORKERS = 4
let _SELECT_TIMEOUT_MS = 100
let _WORKER_IDLE_MS = 5000

# `wake` adalah ujung yang dibaca worker, `wake_tx` ujung yang ditulis event
# loop, dan `done` ujung yang dipakai worker untuk membangunkan event loop
# setelah request selesai. Satu byte per job/callback sudah cukup; byte
# berlebih hanya membuat satu putaran select tambahan dan tidak berbahaya.
fn _new_worker(wake, wake_tx, done) {
  return {"items": [], "head": 0, "active": 0, "wake": wake,
          "wake_tx": wake_tx, "done": done}
}

fn _worker_loop(worker) {
  while true {
    if worker["head"] >= len(worker["items"]) {
      net.select([worker["wake"]], [], _WORKER_IDLE_MS)
      net.read(worker["wake"], 4096)
      continue
    }
    let job = worker["items"][worker["head"]]
    worker["items"][worker["head"]] = nil
    worker["head"] = worker["head"] + 1
    if worker["head"] >= 256 and worker["head"] * 2 >= len(worker["items"]) {
      let rest = []
      let i = worker["head"]
      while i < len(worker["items"]) {
        push(rest, worker["items"][i])
        i = i + 1
      }
      worker["items"] = rest
      worker["head"] = 0
    }
    _handle_request(job["app"], job["conn"], job["req"], job["keep_alive"])
    worker["active"] = worker["active"] - 1
    # Bangunkan event loop supaya koneksi ini bisa lanjut ke request berikutnya
    # (keep-alive/pipelining) tanpa menunggu timeout select.
    net.write(worker["done"], "x")
  }
}

# Hanya event loop yang menambah job; setiap worker hanya mengambil dari
# antreannya sendiri, jadi tidak perlu lock. `active` menghitung job yang
# sedang diproses juga, supaya request baru tidak menumpuk di worker yang
# masih sibuk (yang bisa menyebabkan deadlock pada handler yang saling tunggu).
fn _enqueue(workers, app, conn, req, keep_alive) {
  let best = 0
  let best_load = workers[0]["active"]
  let i = 1
  while i < len(workers) {
    if workers[i]["active"] < best_load {
      best = i
      best_load = workers[i]["active"]
    }
    i = i + 1
  }
  let job = {"app": app, "conn": conn, "req": req, "keep_alive": keep_alive}
  workers[best]["active"] = workers[best]["active"] + 1
  push(workers[best]["items"], job)
  net.write(workers[best]["wake_tx"], "x")
}

# Baca data yang tersedia untuk satu koneksi, lalu mulai satu request lengkap.
# Request berikutnya menunggu sampai handler sebelumnya selesai agar respons
# keep-alive tetap berurutan. Tidak memblokir: request yang belum utuh disimpan
# di buffer dan diproses saat data berikutnya tiba.
fn _service_conn(app, conn, workers, readable) {
  if readable {
    let chunk = net.read(conn.fd, 65536)
    if chunk == nil {
      net.close(conn.fd)
      conn["open"] = false
      return
    }
    conn["buf"] = conn["buf"] + chunk
  }
  if conn["busy"] { return }

  let parsed = _parse_buffered(conn.buf)
  if parsed == nil {
    _send(conn.fd, _status(400, "Bad Request"))
    net.close(conn.fd)
    conn["open"] = false
    return
  }
  if parsed["more"] {
    if parsed["expect"] and not conn["continued"] {
      net.write(conn.fd, "HTTP/1.1 100 Continue\r\n\r\n")
      conn["continued"] = true
    }
    return
  }
  conn["continued"] = false
  let req = parsed["req"]
  conn["buf"] = parsed["rest"]
  conn["count"] = conn["count"] + 1
  let keep_alive = conn["count"] < 100 and _wants_keep_alive(req)
  conn["busy"] = true
  _enqueue(workers, app, conn, req, keep_alive)
}

# Event loop: tunggu server atau klien mana pun yang siap, lalu layani satu
# langkah per koneksi. Request berjalan di worker coroutine, jadi handler
# lambat tidak menahan koneksi lain. Koneksi idle ditutup setelah 15 detik;
# koneksi yang sedang memproses request tidak di-timeout. `net.select` melepas
# run token, jadi worker tetap bisa menyelesaikan request selama event loop
# menunggu di sini.
fn _serve(app, server) {
  let wake_server = net.listen(0, "127.0.0.1")
  let wake_port = net.port(wake_server)
  let main_done_tx = net.connect("127.0.0.1", wake_port)
  let main_done_rx = net.accept(wake_server)
  let workers = []
  let w = 0
  while w < _REQUEST_WORKERS {
    let wake_tx = net.connect("127.0.0.1", wake_port)
    let wake_rx = net.accept(wake_server)
    let worker = _new_worker(wake_rx, wake_tx, main_done_tx)
    push(workers, worker)
    spawn(_worker_loop, worker)
    w = w + 1
  }
  net.close(wake_server)

  let conns = []
  while true {
    # Koneksi yang sedang diproses sengaja tidak ikut di-select. Kalau fd-nya
    # ikut di-select, close() dari worker menunggu select selesai, sehingga FIN
    # baru terkirim sampai timeout (~10 ms) dan klien menunggu EOF lebih lama.
    let watch = [server, main_done_rx]
    let i = 0
    while i < len(conns) {
      if conns[i]["open"] and not conns[i]["busy"] { push(watch, conns[i].fd) }
      i = i + 1
    }
    let ready = net.select(watch, [], _SELECT_TIMEOUT_MS)
    let can_read = ready["read"]
    if _list_has(can_read, main_done_rx) {
      net.read(main_done_rx, 4096)
    }

    if _list_has(can_read, server) {
      let c = net.accept(server)
      net.timeout(c, 15000)
      push(conns, {"fd": c, "buf": "", "last": time.clock(),
                   "count": 0, "continued": false, "open": true,
                   "busy": false})
    }

    let now = time.clock()
    let kept = []
    i = 0
    while i < len(conns) {
      let conn = conns[i]
      let readable = _list_has(can_read, conn.fd)
      if conn["open"] {
        if conn["busy"] {
          push(kept, conn)
        } else if readable or len(conn["buf"]) > 0 {
          conn["last"] = now
          _service_conn(app, conn, workers, readable)
          if conn["open"] { push(kept, conn) }
        } else if now - conn["last"] > 15000 {
          net.close(conn.fd)
          conn["open"] = false
        } else {
          push(kept, conn)
        }
      }
      i = i + 1
    }
    conns = kept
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
  fn static(prefix, directory, max_age = 3600) {
    if type(prefix) != "string" { return false }
    if type(directory) != "string" { return false }
    if type(max_age) != "number" or max_age < 0 { return false }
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
    push(app.statics, {"prefix": prefix, "root": root, "max_age": max_age})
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
