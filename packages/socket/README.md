# socket

Modul socket TCP/UDP untuk C+ dengan gaya Python, sebagai modul external
(satu file `socket.cp`) di atas primitif tingkat-fd bawaan `net`
(`net.socket`, `net.bind`, `net.connect_fd`, `net.sendto`, dst.).

> **Syarat:** interpreter C+ 1.6+ dengan primitif fd-level di modul `net`
> (`net.socket(family, type [, protocol])`, `net.bind`, `net.listen_fd`,
> `net.connect_fd`, `net.accept_addr`, `net.sendto`, `net.recvfrom`,
> `net.getsockname`, `net.getpeername`, `net.shutdown`). TLS membutuhkan build
> C+ dengan OpenSSL `libssl`; cek lewat `socket.tls_available()`.

## Install

```sh
cplus install socket
```

## Pemetaan dari Python

| Python | C+ (`socket`) |
|---|---|
| `socket.socket(socket.AF_INET, socket.SOCK_STREAM)` | `socket.socket(socket.AF_INET, socket.SOCK_STREAM)` |
| `socket.socket(socket.AF_INET, socket.SOCK_DGRAM)` | `socket.socket(socket.AF_INET, socket.SOCK_DGRAM)` |
| `socket.socket(socket.AF_INET, socket.SOCK_RAW, proto)` | `socket.socket(socket.AF_INET, socket.SOCK_RAW, proto)` |
| `s.connect(("host", port))` | `s.connect(["host", port])` |
| `s.bind(("host", port))` | `s.bind(["host", port])` |
| `s.listen()` | `s.listen()` / `s.listen(backlog)` |
| `conn, addr = s.accept()` | `let r = s.accept()` lalu `r[0]` dan `r[1]` |
| `s.send(data)` / `s.sendall(data)` | `s.send(data)` / `s.sendall(data)` |
| `s.recv(n)` | `s.recv(n)` |
| `s.sendto(data, ("host", port))` | `s.sendto(data, ["host", port])` |
| `data, addr = s.recvfrom(n)` | `let r = s.recvfrom(n)` lalu `r[0]` dan `r[1]` |
| `s.settimeout(sec)` / `s.gettimeout()` | `s.settimeout(sec)` / `s.gettimeout()` |
| `s.setblocking(flag)` | `s.setblocking(flag)` |
| `s.shutdown(socket.SHUT_WR)` | `s.shutdown(socket.SHUT_WR)` |
| `s.close()` / `s.fileno()` | `s.close()` / `s.fileno()` |
| `s.getsockname()` / `s.getpeername()` | `s.getsockname()` / `s.getpeername()` |
| `socket.create_connection((host, port), timeout=...)` | `socket.create_connection([host, port], timeout)` |
| TLS client (`ssl` + `wrap_socket`) | `socket.connect_tls([host, port], options)` atau `s.tls_wrap(options)` |

Perbedaan yang disengaja:

- Tuple Python ditulis sebagai array C+: `["host", port]`.
- Tidak ada exception. Operasi yang gagal mengembalikan `nil` (di `recv`,
  EOF mengembalikan `""` seperti `b""` di Python); alasannya ada di
  `socket.last_error()`, misalnya `"connect failed: timeout"`,
  `"connect failed: connection_refused"`, `"recv failed: would_block"`,
  `"socket closed"`.
- `settimeout(nil)` = blocking tanpa batas (seperti Python `None`);
  `settimeout(0)` = non-blocking; `settimeout(5)` = batas 5 detik.
  Timeout yang dipasang **sebelum** `connect` juga berlaku untuk connect.
- Hanya IPv4 (`AF_INET`). Konstanta mengikuti nilai POSIX/Linux:
  `AF_INET`=2, `SOCK_STREAM`=1, `SOCK_DGRAM`=2, `SOCK_RAW`=3.
- `SOCK_RAW` mengikuti izin OS: tanpa `CAP_NET_RAW`/root, `socket()` mengembalikan
  `nil` dan `socket.last_error()` berisi `"socket creation failed: error"`.

## Contoh

Client TCP:

```cplus
import "socket"

let s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
s.settimeout(5)
if s.connect(["example.com", 80]) == nil {
  print("gagal:", socket.last_error())
} else {
  s.sendall("GET / HTTP/1.1\r\nHost: example.com\r\n\r\n")
  print(s.recv(65536))
  s.close()
}
```

Server TCP (echo):

```cplus
import "socket"

let srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
srv.bind(["0.0.0.0", 8080])
srv.listen(5)
print("menunggu di 8080...")

let res = srv.accept()
let conn = res[0]
print("koneksi dari", res[1])
let data = conn.recv(1024)
if data != "" { conn.sendall(data) }
conn.close()
srv.close()
```

UDP:

```cplus
import "socket"

let server = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
server.bind(["0.0.0.0", 9090])
let masuk = server.recvfrom(1024)
print("dari", masuk[1], ":", masuk[0])
server.sendto("balasan", masuk[1])
server.close()
```

## API

### `socket.socket([family[, type[, protocol]]])`

Membuat socket. Default `AF_INET` + `SOCK_STREAM` + protocol `0`. type boleh
`SOCK_STREAM` (TCP), `SOCK_DGRAM` (UDP), atau `SOCK_RAW` (mis. protocol `1`
untuk ICMP). Mengembalikan objek socket, atau `nil` bila tidak didukung/gagal.

### `socket.tls_available()`

`true` bila interpreter dibangun dengan OpenSSL `libssl`.

### `socket.connect_tls([host, port][, options])`

Membuat socket TCP, connect, lalu handshake TLS client. Opsi sama dengan
`net.tls_wrap` (lihat di bawah). Mengembalikan objek socket yang sudah
terenkripsi, atau `nil` (socket otomatis ditutup).

### `socket.create_connection([host, port][, timeout])`

Membuat socket TCP lalu connect; `timeout` dalam detik (seperti
`settimeout`). Mengembalikan socket yang sudah terhubung, atau `nil`
(socket otomatis ditutup).

### `socket.fromfd(fd)`

Membungkus fd `net` yang sudah ada menjadi objek socket.

### Metode instance

| Metode | Arti |
|---|---|
| `s.connect([host, port])` | Connect TCP (atau tetapkan peer UDP). `true`/`nil` |
| `s.bind([host, port])` | Bind; port `0` = port bebas dari OS |
| `s.listen([backlog])` | Mulai mendengarkan, default backlog 128 |
| `s.accept()` | `[socket_client, [host, port]]` atau `nil` |
| `s.send(data)` | Kirim; mengembalikan jumlah byte terkirim |
| `s.sendall(data)` | Kirim semua; `true`/`nil` |
| `s.recv(bufsize)` | String; `""` saat peer menutup koneksi |
| `s.sendto(data, [host, port])` | Kirim datagram; jumlah byte |
| `s.recvfrom(bufsize)` | `[data, [host, port]]` atau `nil` |
| `s.settimeout(sec)` | `nil`/`0`/`>0` detik, lihat di atas |
| `s.gettimeout()` | Timeout sekarang (`nil`, `0`, atau detik) |
| `s.setblocking(flag)` | `true` = blocking, `false` = non-blocking |
| `s.shutdown(how)` | `SHUT_RD`/`SHUT_WR`/`SHUT_RDWR` (module constants) |
| `s.close()` | Tutup; idempoten (aman dipanggil dua kali) |
| `s.fileno()` | Nomor fd; `-1` setelah ditutup |
| `s.getsockname()` / `s.getpeername()` | `[host, port]` |
| `s.tls_wrap([options])` | Bungkus socket dengan TLS; `true`/`nil` |
| `s.tls_peer_cert()` | Dictionary sertifikat peer, atau `nil` |
| `s.tls_info()` | Dictionary sesi TLS (`protocol`, `cipher`, `alpn`, ...) |

Semua metode (kecuali `close`/`fileno`) mengembalikan `nil` dengan
`socket.last_error()` terisi bila socket sudah ditutup atau argumen salah.

### Konstanta module

`AF_INET`, `SOCK_STREAM`, `SOCK_DGRAM`, `SOCK_RAW`, `SOL_SOCKET`,
`SO_REUSEADDR`, `SHUT_RD`, `SHUT_WR`, `SHUT_RDWR`.

## Catatan

- Data biner aman: string C+ menyimpan panjang eksplisit, jadi byte `\x00`
  bisa dikirim dengan `sendall` dan diterima dengan `recv`.
- `close()` dua kali tidak error. Tapi hati-hati memakai objek lama yang
  nomor fd-nya sudah dipakai ulang OS untuk socket lain.

## TLS

`tls_wrap` mengubah socket yang sudah terhubung menjadi socket TLS; setelah itu
`send`, `sendall`, `recv`, dan `close` otomatis memakai TLS. Opsi yang dikenali:
`server`, `verify`, `server_name`, `ca_file`, `ca_path`, `cert_file`, `key_file`,
`min_version`, `max_version`, `ciphers`, `ciphersuites`, `alpn`, dan `timeout`
(milidetik; `-1` = tanpa batas). Client memverifikasi sertifikat dan hostname
secara default; mode server (`{"server": true}`) wajib `cert_file` + `key_file`.

```cplus
import "socket"

let s = socket.connect_tls(["example.com", 443], {
  "server_name": "example.com",
  "alpn": ["http/1.1"]
})
if s == nil {
  print("gagal:", socket.last_error())
} else {
  s.sendall("GET / HTTP/1.1\r\nHost: example.com\r\nConnection: close\r\n\r\n")
  print(s.recv(65536))
  let info = s.tls_info()
  print(info["protocol"], info["cipher"])
  s.close()
}
```

Server TLS: `accept()` seperti biasa, lalu panggil `conn.tls_wrap({"server": true,
"cert_file": "cert.pem", "key_file": "key.pem"})` sebelum `recv`.

## Batasan v0.2.0

- Hanya IPv4 (`AF_INET`); belum ada IPv6.
- Belum ada `setsockopt`/`getsockopt`, `connect_ex`, `dup`, atau
  `socketpair`.
- `settimeout(0)` lalu `connect` berperilaku seperti connect non-blocking
  dengan budget 0 — umumnya langsung `nil` ("timeout") kecuali connect
  selesai seketika.
- TLS membutuhkan core C+ yang dibangun dengan `libssl`; tanpa itu
  `tls_available()` bernilai `false` dan operasi TLS melaporkan error.

## Test

Dari direktori paket:

```sh
cplus test.cp
```

Test loopback TCP/UDP sekuensial (tanpa thread server): backlog `listen`
mengantrekan koneksi sehingga test satu proses bisa berjalan.
