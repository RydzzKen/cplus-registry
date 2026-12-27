from "./errors.cp" use ok, err

fn _crlf() { return "\r\n" }

fn _find_crlf(s) {
  let i = 0
  while i + 1 < len(s) {
    if substr(s, i, 1) == "\r" and substr(s, i + 1, 1) == "\n" {
      return i
    }
    i = i + 1
  }
  return -1
}

fn _parse_int(s) {
  # parse signed integer string
  if s == nil { return nil }
  let t = str(s)
  if len(t) == 0 { return nil }
  let sign = 1
  let i = 0
  let ch = substr(t, 0, 1)
  if ch == "-" {
    sign = -1
    i = 1
  } else if ch == "+" {
    i = 1
  }
  if i >= len(t) { return nil }
  let n = 0
  while i < len(t) {
    let c = substr(t, i, 1)
    let o = ord(c)
    if o == nil or o < 48 or o > 57 { return nil }
    n = n * 10 + (o - 48)
    i = i + 1
  }
  return sign * n
}

fn encode_command(args) {
  # args is array of string-convertible values
  let out = "*" + str(len(args)) + _crlf()
  for a in args {
    let s = str(a)
    out = out + "$" + str(len(s)) + _crlf() + s + _crlf()
  }
  return out
}

fn decode_reply(buf) {
  if buf == nil or len(buf) == 0 {
    return err("incomplete")
  }

  let prefix = substr(buf, 0, 1)
  let line_end = _find_crlf(buf)
  if line_end == -1 {
    return err("incomplete")
  }

  let line = substr(buf, 1, line_end - 1)
  let rest = substr(buf, line_end + 2, len(buf) - (line_end + 2))

  if prefix == "+" {
    return {"ok": true, "value": line, "rest": rest}
  }

  if prefix == "-" {
    return {"ok": true, "value": {"__redis_error__": true, "message": line}, "rest": rest}
  }

  if prefix == ":" {
    let n = _parse_int(line)
    if n == nil { return err("invalid integer reply") }
    return {"ok": true, "value": n, "rest": rest}
  }

  if prefix == "$" {
    let n = _parse_int(line)
    if n == nil { return err("invalid bulk length") }
    if n < 0 {
      return {"ok": true, "value": nil, "rest": rest}
    }
    let need = n + 2
    if len(rest) < need {
      return err("incomplete")
    }
    let data = substr(rest, 0, n)
    # expect CRLF
    if n + 1 >= len(rest) {
      return err("incomplete")
    }
    let tail = substr(rest, n, 2)
    if tail != _crlf() {
      return err("invalid bulk terminator")
    }
    let rest2 = substr(rest, need, len(rest) - need)
    return {"ok": true, "value": data, "rest": rest2}
  }

  if prefix == "*" {
    let n = _parse_int(line)
    if n == nil { return err("invalid array length") }
    if n < 0 {
      return {"ok": true, "value": nil, "rest": rest}
    }
    let items = []
    let cur = rest
    let i = 0
    while i < n {
      let r = decode_reply(cur)
      if r["ok"] == false {
        return r
      }
      push(items, r["value"])
      cur = r["rest"]
      i = i + 1
    }
    return {"ok": true, "value": items, "rest": cur}
  }

  return err("unknown RESP type: " + prefix)
}

fn is_redis_error(v) {
  return type(v) == "dictionary" and v["__redis_error__"] == true
}

fn redis_error_message(v) {
  if is_redis_error(v) { return str(v["message"]) }
  return ""
}
