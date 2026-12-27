import "socket"
from "./resp.cp" use encode_command, decode_reply, is_redis_error, redis_error_message

fn _fail(state, message) {
  state["last_error"] = str(message)
  return nil
}

fn _clear(state) {
  state["last_error"] = ""
}

fn _read_reply(state) {
  while true {
    let r = decode_reply(state["buf"])
    if r["ok"] == true {
      state["buf"] = r["rest"]
      let v = r["value"]
      if is_redis_error(v) {
        return _fail(state, redis_error_message(v))
      }
      return v
    }

    # error or incomplete
    if r["error"] != "incomplete" {
      return _fail(state, r["error"])
    }

    let chunk = state["sock"].recv(4096)
    if chunk == nil {
      let e = socket.last_error()
      if e == "" { e = "connection closed" }
      return _fail(state, e)
    }
    if len(chunk) == 0 {
      return _fail(state, "connection closed")
    }
    state["buf"] = state["buf"] + chunk
  }
}

fn _send_command(state, args) {
  _clear(state)
  if state["closed"] == true {
    return _fail(state, "client closed")
  }
  let payload = encode_command(args)
  let sent = state["sock"].sendall(payload)
  if sent == nil {
    let e = socket.last_error()
    if e == "" { e = "send failed" }
    return _fail(state, e)
  }
  return _read_reply(state)
}

fn connect(host, port = 6379, opts = nil) {
  let s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
  if s == nil {
    return nil
  }

  let timeout = nil
  if opts != nil and type(opts) == "dictionary" {
    # simple opts: timeout (seconds)
    for k in opts {
      if str(k) == "timeout" { timeout = opts[k] }
    }
  }
  if timeout != nil {
    s.settimeout(timeout)
  }

  let c = s.connect([str(host), int(port)])
  if c == nil {
    let e = socket.last_error()
    s.close()
    # return a dead client? better nil
    # but caller can't get last_error from client; keep socket.last_error
    return nil
  }

  let state = {"sock": s, "buf": "", "closed": false, "last_error": ""}
  let client = {}

  fn last_error() { return state["last_error"] }

  fn close() {
    if state["closed"] == true { return true }
    state["closed"] = true
    return state["sock"].close()
  }

  fn command(args) {
    return _send_command(state, args)
  }

  fn ping(message = nil) {
    if message == nil { return _send_command(state, ["PING"]) }
    return _send_command(state, ["PING", str(message)])
  }

  fn get(key) {
    return _send_command(state, ["GET", str(key)])
  }

  fn set(key, value) {
    return _send_command(state, ["SET", str(key), str(value)])
  }

  fn del(key) {
    return _send_command(state, ["DEL", str(key)])
  }

  fn incr(key) {
    return _send_command(state, ["INCR", str(key)])
  }

  fn expire(key, seconds) {
    return _send_command(state, ["EXPIRE", str(key), str(int(seconds))])
  }

  fn exists(key) {
    return _send_command(state, ["EXISTS", str(key)])
  }

  fn ttl(key) {
    return _send_command(state, ["TTL", str(key)])
  }

  client["last_error"] = last_error
  client["close"] = close
  client["command"] = command
  client["ping"] = ping
  client["get"] = get
  client["set"] = set
  client["del"] = del
  client["incr"] = incr
  client["expire"] = expire
  client["exists"] = exists
  client["ttl"] = ttl
  return client
}

fn last_error() {
  # module-level last error is not tracked; use client.last_error() or socket.last_error()
  return socket.last_error()
}
