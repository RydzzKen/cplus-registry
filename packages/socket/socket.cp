# socket - Python-like socket interface for C+ (external module)
#
#   import "socket"
#   let s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
#   s.connect(["example.com", 80])
#   s.sendall("GET / HTTP/1.1\r\nHost: example.com\r\n\r\n")
#   let resp = s.recv(65536)
#   s.close()
#
# Built on the fd-level primitives of the built-in `net` module
# (net.socket/bind/listen_fd/connect_fd/accept_addr/sendto/recvfrom/...).
# Requires an interpreter with those primitives; methods return nil on
# failure - call socket.last_error() for the reason (no exceptions).

import "net"

let _last_error = ""

let AF_INET = 2
let SOCK_STREAM = 1
let SOCK_DGRAM = 2
let SOCK_RAW = 3
let SOL_SOCKET = 1
let SO_REUSEADDR = 2
let SHUT_RD = 0
let SHUT_WR = 1
let SHUT_RDWR = 2

fn last_error() {
  return _last_error
}

fn _fail(message) {
  _last_error = message
  return nil
}

fn _is_number(v) {
  let t = type(v)
  return t == "number" or t == "float"
}

fn _check_addr(addr) {
  _last_error = ""
  if type(addr) != "array" { return _fail("address must be [host, port]") }
  if len(addr) != 2 { return _fail("address must be [host, port]") }
  if type(addr[0]) != "string" { return _fail("address host must be a string") }
  if not _is_number(addr[1]) { return _fail("address port must be a number") }
  let port = int(addr[1])
  if port < 0 or port > 65535 {
    return _fail("address port must be between 0 and 65535")
  }
  return [addr[0], port]
}

fn _wrap(fd) {
  let state = {"fd": fd, "closed": false, "timeout": nil}
  let obj = {}

  fn is_closed() {
    if state["closed"] {
      _last_error = "socket closed"
      return true
    }
    return false
  }

  fn net_fail(op) {
    let e = net.last_error()
    if state["timeout"] != nil and state["timeout"] > 0 and e == "would_block" {
      return _fail(op + " failed: timeout")
    }
    return _fail(op + " failed: " + e)
  }

  fn check_bufsize(bufsize, op) {
    if not _is_number(bufsize) { return _fail(op + " bufsize must be a number") }
    let size = int(bufsize)
    if size < 1 or size > 1048576 {
      return _fail(op + " bufsize must be between 1 and 1048576")
    }
    return size
  }

  fn connect(addr) {
    _last_error = ""
    if is_closed() { return nil }
    let a = _check_addr(addr)
    if a == nil { return nil }
    let t = state["timeout"]
    let ms = -1
    if t != nil {
      if t == 0 {
        ms = 0
      } else {
        ms = int(t * 1000)
      }
    }
    let r = net.connect_fd(state["fd"], a[0], a[1], ms)
    if r == nil { return net_fail("connect") }
    return true
  }

  fn bind(addr) {
    _last_error = ""
    if is_closed() { return nil }
    let a = _check_addr(addr)
    if a == nil { return nil }
    let r = net.bind(state["fd"], a[0], a[1])
    if r == nil { return net_fail("bind") }
    return true
  }

  fn listen(backlog = 128) {
    _last_error = ""
    if is_closed() { return nil }
    if not _is_number(backlog) { return _fail("listen backlog must be a number") }
    let n = int(backlog)
    if n < 0 { return _fail("listen backlog must be non-negative") }
    let r = net.listen_fd(state["fd"], n)
    if r == nil { return net_fail("listen") }
    return true
  }

  fn accept() {
    _last_error = ""
    if is_closed() { return nil }
    let res = net.accept_addr(state["fd"])
    if res == nil { return net_fail("accept") }
    return [_wrap(res[0]), res[1]]
  }

  fn send(data) {
    _last_error = ""
    if is_closed() { return nil }
    if type(data) != "string" { return _fail("send data must be a string") }
    let n = net.write(state["fd"], data)
    if n == nil { return net_fail("send") }
    return n
  }

  fn sendall(data) {
    _last_error = ""
    if is_closed() { return nil }
    if type(data) != "string" { return _fail("sendall data must be a string") }
    let off = 0
    while off < len(data) {
      let n = net.write(state["fd"], substr(data, off, len(data) - off))
      if n == nil { return net_fail("sendall") }
      off = off + n
    }
    return true
  }

  fn recv(bufsize) {
    _last_error = ""
    if is_closed() { return nil }
    let size = check_bufsize(bufsize, "recv")
    if size == nil { return nil }
    let data = net.read(state["fd"], size)
    if data == nil {
      if net.last_error() == "closed" {
        _last_error = ""
        return ""
      }
      return net_fail("recv")
    }
    return data
  }

  fn sendto(data, addr) {
    _last_error = ""
    if is_closed() { return nil }
    if type(data) != "string" { return _fail("sendto data must be a string") }
    let a = _check_addr(addr)
    if a == nil { return nil }
    let n = net.sendto(state["fd"], data, a[0], a[1])
    if n == nil { return net_fail("sendto") }
    return n
  }

  fn recvfrom(bufsize) {
    _last_error = ""
    if is_closed() { return nil }
    let size = check_bufsize(bufsize, "recvfrom")
    if size == nil { return nil }
    let res = net.recvfrom(state["fd"], size)
    if res == nil { return net_fail("recvfrom") }
    return [res[0], res[1]]
  }

  fn settimeout(seconds = nil) {
    _last_error = ""
    if is_closed() { return nil }
    if seconds == nil {
      net.set_nonblock(state["fd"], 0)
      net.timeout(state["fd"], 0)
      state["timeout"] = nil
      return true
    }
    if not _is_number(seconds) { return _fail("timeout must be a number or nil") }
    if seconds < 0 { return _fail("timeout must be non-negative") }
    if seconds == 0 {
      net.set_nonblock(state["fd"], 1)
      state["timeout"] = 0
      return true
    }
    net.set_nonblock(state["fd"], 0)
    net.timeout(state["fd"], int(seconds * 1000))
    state["timeout"] = seconds
    return true
  }

  fn gettimeout() {
    _last_error = ""
    if is_closed() { return nil }
    return state["timeout"]
  }

  fn setblocking(flag = true) {
    _last_error = ""
    if type(flag) != "boolean" { return _fail("setblocking argument must be boolean") }
    if flag { return settimeout(nil) }
    return settimeout(0)
  }

  fn shutdown(how) {
    _last_error = ""
    if is_closed() { return nil }
    if not _is_number(how) { return _fail("shutdown how must be a number") }
    let h = int(how)
    if h < 0 or h > 2 {
      return _fail("shutdown how must be 0 (SHUT_RD), 1 (SHUT_WR), or 2 (SHUT_RDWR)")
    }
    let r = net.shutdown(state["fd"], h)
    if r == nil { return net_fail("shutdown") }
    return true
  }

  fn close() {
    _last_error = ""
    if state["closed"] { return true }
    state["closed"] = true
    net.close(state["fd"])
    return true
  }

  fn fileno() {
    if state["closed"] { return -1 }
    return state["fd"]
  }

  fn getsockname() {
    _last_error = ""
    if is_closed() { return nil }
    let res = net.getsockname(state["fd"])
    if res == nil { return net_fail("getsockname") }
    return res
  }

  fn getpeername() {
    _last_error = ""
    if is_closed() { return nil }
    let res = net.getpeername(state["fd"])
    if res == nil { return net_fail("getpeername") }
    return res
  }

  fn tls_wrap(options = {}) {
    _last_error = ""
    if is_closed() { return nil }
    if type(options) != "dictionary" {
      return _fail("tls_wrap options must be a dictionary")
    }
    let r = net.tls_wrap(state["fd"], options)
    if r == nil {
      let detail = net.tls_last_error()
      if detail != "" {
        return _fail("tls_wrap failed: " + net.last_error() + ": " + detail)
      }
      return net_fail("tls_wrap")
    }
    return true
  }

  fn tls_peer_cert() {
    _last_error = ""
    if is_closed() { return nil }
    let cert = net.tls_peer_cert(state["fd"])
    if cert == nil {
      let detail = net.tls_last_error()
      if detail != "" {
        return _fail("tls_peer_cert failed: " + net.last_error() + ": " + detail)
      }
      return net_fail("tls_peer_cert")
    }
    return cert
  }

  fn tls_info() {
    _last_error = ""
    if is_closed() { return nil }
    let info = net.tls_info(state["fd"])
    if info == nil { return net_fail("tls_info") }
    return info
  }

  obj["connect"] = connect
  obj["bind"] = bind
  obj["listen"] = listen
  obj["accept"] = accept
  obj["send"] = send
  obj["sendall"] = sendall
  obj["recv"] = recv
  obj["sendto"] = sendto
  obj["recvfrom"] = recvfrom
  obj["settimeout"] = settimeout
  obj["gettimeout"] = gettimeout
  obj["setblocking"] = setblocking
  obj["shutdown"] = shutdown
  obj["close"] = close
  obj["fileno"] = fileno
  obj["getsockname"] = getsockname
  obj["getpeername"] = getpeername
  obj["tls_wrap"] = tls_wrap
  obj["tls_peer_cert"] = tls_peer_cert
  obj["tls_info"] = tls_info
  return obj
}

fn socket(family = AF_INET, socktype = SOCK_STREAM, protocol = 0) {
  _last_error = ""
  if not _is_number(family) { return _fail("socket family must be a number") }
  if not _is_number(socktype) { return _fail("socket type must be a number") }
  if not _is_number(protocol) { return _fail("socket protocol must be a number") }
  if int(family) != AF_INET {
    return _fail("unsupported address family (only AF_INET)")
  }
  let t = int(socktype)
  if t != SOCK_STREAM and t != SOCK_DGRAM and t != SOCK_RAW {
    return _fail("unsupported socket type (only SOCK_STREAM, SOCK_DGRAM, and SOCK_RAW)")
  }
  let p = int(protocol)
  if p < 0 or p > 255 {
    return _fail("socket protocol must be between 0 and 255")
  }
  let fd = net.socket(AF_INET, t, p)
  if fd == nil { return _fail("socket creation failed: " + net.last_error()) }
  return _wrap(fd)
}

fn tls_available() {
  return net.tls_available()
}

fn connect_tls(addr, options = {}) {
  _last_error = ""
  let a = _check_addr(addr)
  if a == nil { return nil }
  if type(options) != "dictionary" {
    return _fail("connect_tls options must be a dictionary")
  }
  let s = socket(AF_INET, SOCK_STREAM)
  if s == nil { return nil }
  if s.connect(a) == nil {
    let e = _last_error
    s.close()
    _last_error = e
    return nil
  }
  if s.tls_wrap(options) == nil {
    let e = _last_error
    s.close()
    _last_error = e
    return nil
  }
  return s
}

fn create_connection(addr, timeout = nil) {
  _last_error = ""
  let a = _check_addr(addr)
  if a == nil { return nil }
  let s = socket(AF_INET, SOCK_STREAM)
  if s == nil { return nil }
  if timeout != nil {
    let r = s.settimeout(timeout)
    if r == nil {
      let e = _last_error
      s.close()
      _last_error = e
      return nil
    }
  }
  let ok = s.connect(a)
  if ok == nil {
    let e = _last_error
    s.close()
    _last_error = e
    return nil
  }
  return s
}

fn fromfd(fd) {
  _last_error = ""
  if not _is_number(fd) {
    return _fail("fromfd requires a numeric file descriptor")
  }
  let n = int(fd)
  if n < 0 { return _fail("fromfd requires a non-negative file descriptor") }
  return _wrap(n)
}
