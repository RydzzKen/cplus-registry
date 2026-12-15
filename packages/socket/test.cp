# Tests for the socket module. Run from this directory:
#   cplus test.cp
# Sequential loopback tests (listen backlog queues the connection, so no
# server thread is needed). Exits non-zero (division by zero) on failure.

import "./socket"
import "crypto"
import "net"

let failed = 0

fn check(name, condition) {
  if condition {
    print("ok", name)
  } else {
    failed = failed + 1
    print("FAIL", name)
  }
}

check("constants", socket.AF_INET == 2 and socket.SOCK_STREAM == 1)
check("constants udp", socket.SOCK_DGRAM == 2 and socket.SHUT_WR == 1)
check("constant raw", socket.SOCK_RAW == 3)
check("tls_available is boolean", type(socket.tls_available()) == "boolean")
check("last_error starts empty", socket.last_error() == "")

# --- TCP echo, sequential -------------------------------------------------
let srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
check("socket fd", srv != nil and srv.fileno() >= 0)
check("default timeout nil", srv.gettimeout() == nil)
check("bind port 0", srv.bind(["127.0.0.1", 0]) == true)
let srv_name = srv.getsockname()
check("getsockname", srv_name[0] == "127.0.0.1" and srv_name[1] > 0)
let port = srv_name[1]
check("listen default", srv.listen() == true)

let cli = socket.socket()
cli.settimeout(5)
check("gettimeout after set", cli.gettimeout() == 5)
check("connect", cli.connect(["127.0.0.1", port]) == true)
check("last_error cleared", socket.last_error() == "")
check("getpeername port", cli.getpeername()[1] == port)

let accepted = srv.accept()
let conn = accepted[0]
check("accept addr", accepted[1][0] == "127.0.0.1" and accepted[1][1] > 0)
check("accepted getsockname", conn.getsockname()[1] == port)

check("send returns count", cli.send("palo") == 4)
check("server recv", conn.recv(64) == "palo")
check("sendall", conn.sendall("balas") == true)
check("client recv", cli.recv(64) == "balas")
cli.sendall(crypto.hex_decode("00ff41"))
check("binary roundtrip", crypto.hex_encode(conn.recv(64)) == "00ff41")

check("shutdown wr", cli.shutdown(socket.SHUT_WR) == true)
check("recv EOF is empty string", conn.recv(64) == "")
check("close conn", conn.close() == true)
check("close cli", cli.close() == true)
check("fileno after close", cli.fileno() == -1)
check("double close ok", cli.close() == true)
check("connect after close", cli.connect(["127.0.0.1", port]) == nil)
check("closed message", socket.last_error() == "socket closed")
srv.close()

# --- create_connection + timeouts -----------------------------------------
let srv2 = socket.socket()
srv2.bind(["127.0.0.1", 0])
let port2 = srv2.getsockname()[1]
srv2.listen(5)
let cc = socket.create_connection(["127.0.0.1", port2], 5)
check("create_connection", cc != nil)
check("create_connection timeout kept", cc.gettimeout() == 5)
let acc2 = srv2.accept()
let conn2 = acc2[0]

cc.settimeout(0.2)
check("recv timeout nil", cc.recv(64) == nil)
check("recv timeout message", socket.last_error() == "recv failed: timeout")
cc.settimeout(nil)
check("settimeout nil clears", cc.gettimeout() == nil)
conn2.sendall("sesudah-timeout")
check("recv after clear", cc.recv(64) == "sesudah-timeout")

cc.setblocking(false)
check("setblocking false is timeout 0", cc.gettimeout() == 0)
check("nonblock recv nil", cc.recv(64) == nil)
check("nonblock message", socket.last_error() == "recv failed: would_block")
cc.setblocking(true)
check("setblocking true clears", cc.gettimeout() == nil)
conn2.close()
cc.close()

srv2.settimeout(0.2)
check("accept timeout nil", srv2.accept() == nil)
check("accept timeout message", socket.last_error() == "accept failed: timeout")
srv2.settimeout(nil)
srv2.close()

# --- UDP loopback ----------------------------------------------------------
let rx = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
check("udp bind", rx.bind(["127.0.0.1", 0]) == true)
let rport = rx.getsockname()[1]
let tx = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
check("sendto count", tx.sendto("udp-halo", ["127.0.0.1", rport]) == 8)
let got = rx.recvfrom(64)
check("recvfrom data", got[0] == "udp-halo")
check("recvfrom addr", got[1][0] == "127.0.0.1" and got[1][1] > 0)
check("getpeername udp nil", tx.getpeername() == nil)
check("getpeername message", socket.last_error() == "getpeername failed: error")
tx.close()
rx.close()

# --- refused connection (must return nil, not abort) -----------------------
let probe = socket.socket()
probe.bind(["127.0.0.1", 0])
let closed_port = probe.getsockname()[1]
probe.close()
let bad = socket.create_connection(["127.0.0.1", closed_port], 3)
check("refused is nil", bad == nil)
check("refused message", socket.last_error() == "connect failed: connection_refused")

# --- invalid arguments -----------------------------------------------------
check("bad family", socket.socket(999, socket.SOCK_STREAM) == nil)
check("bad family message", socket.last_error() == "unsupported address family (only AF_INET)")
check("bad socktype", socket.socket(socket.AF_INET, 999) == nil)
check("bad socktype message", socket.last_error() == "unsupported socket type (only SOCK_STREAM, SOCK_DGRAM, and SOCK_RAW)")

let raw = socket.socket(socket.AF_INET, socket.SOCK_RAW, 1)
check("raw socket created or denied", raw == nil or raw.fileno() >= 0)
if raw != nil { raw.close() }
check("raw protocol range", socket.socket(socket.AF_INET, socket.SOCK_RAW, 300) == nil)
check("raw protocol message", socket.last_error() == "socket protocol must be between 0 and 255")

let s = socket.socket()
check("addr not array", s.connect("127.0.0.1") == nil)
check("addr not array message", socket.last_error() == "address must be [host, port]")
check("addr len", s.connect(["127.0.0.1"]) == nil)
check("addr host type", s.connect([1, 80]) == nil)
check("addr host message", socket.last_error() == "address host must be a string")
check("addr port range", s.connect(["127.0.0.1", 70000]) == nil)
check("addr port message", socket.last_error() == "address port must be between 0 and 65535")
check("recv bufsize 0", s.recv(0) == nil)
check("recv bufsize message", socket.last_error() == "recv bufsize must be between 1 and 1048576")
check("send non-string", s.send(42) == nil)
check("send message", socket.last_error() == "send data must be a string")
check("negative timeout", s.settimeout(-1) == nil)
check("negative timeout message", socket.last_error() == "timeout must be non-negative")
check("bad shutdown", s.shutdown(9) == nil)
check("bad shutdown message", socket.last_error() == "shutdown how must be 0 (SHUT_RD), 1 (SHUT_WR), or 2 (SHUT_RDWR)")
check("tls_wrap bad options", s.tls_wrap(5) == nil)
check("tls_wrap options message", socket.last_error() == "tls_wrap options must be a dictionary")
s.close()
check("connect_tls bad options", socket.connect_tls(["127.0.0.1", 1], 5) == nil)
check("connect_tls options message", socket.last_error() == "connect_tls options must be a dictionary")

# --- fromfd ---------------------------------------------------------------
let raw_fd = net.socket(2, 1)
let wrapped = socket.fromfd(raw_fd)
check("fromfd fileno", wrapped.fileno() == raw_fd)
wrapped.close()
check("fromfd bad", socket.fromfd(-1) == nil)
check("fromfd message", socket.last_error() == "fromfd requires a non-negative file descriptor")

if failed > 0 {
  print("socket tests: FAILED", failed)
  1 / 0
}
print("socket tests: ok")
