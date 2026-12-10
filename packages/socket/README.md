# socket

Modul socket TCP/UDP untuk C+ dengan gaya Python, sebagai modul external
(satu file `socket.cp`) di atas primitif tingkat-fd bawaan `net`
(`net.socket`, `net.bind`, `net.connect_fd`, `net.sendto`, dst.).

> **Syarat:** interpreter C+ yang sudah punya primitif fd-level baru di modul
> `net` (`net.socket(family, type)`, `net.bind`, `net.listen_fd`,
> `net.connect_fd`, `net.accept_addr`, `net.sendto`, `net.recvfrom`,
> `net.getsockname`, `net.getpeername`, `net.shutdown`). Primitif ini masuk
> di commit `9429b42` repo C+ (lihat `[Unreleased]` di CHANGELOG).

## Install

```sh
cplus install socket
```

## Pemetaan dari Python

| Python | C+ (`socket`) |
|---|---|
| `socket.socket(socket.AF_INET, socket.SOCK_STREAM)` | `socket.socket(socket.AF_INET, socket.SOCK_STREAM)` |
| `socket.socket(socket.AF_INET, socket.SOCK_DGRAM)` | `socket.socket(socket.AF_INET, socket.SOCK_DGRAM)` |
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
  `AF_INET`=2, `SOCK_STREAM`=1, `SOCK_DGRAM`=2.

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

### `socket.socket([family[, type]])`

Membuat socket. Default `AF_INET` + `SOCK_STREAM`. type boleh
`SOCK_STREAM` (TCP) atau `SOCK_DGRAM` (UDP). Mengembalikan objek socket,
atau `nil` bila tidak didukung/gagal.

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

Semua metode (kecuali `close`/`fileno`) mengembalikan `nil` dengan
`socket.last_error()` terisi bila socket sudah ditutup atau argumen salah.

### Konstanta module

`AF_INET`, `SOCK_STREAM`, `SOCK_DGRAM`, `SOL_SOCKET`, `SO_REUSEADDR`,
`SHUT_RD`, `SHUT_WR`, `SHUT_RDWR`.

## Catatan

- Data biner aman: string C+ menyimpan panjang eksplisit, jadi byte `\x00`
  bisa dikirim dengan `sendall` dan diterima dengan `recv`.
- `close()` dua kali tidak error. Tapi hati-hati memakai objek lama yang
  nomor fd-nya sudah dipakai ulang OS untuk socket lain.
- Tidak ada TLS. Untuk HTTPS tetap pakai modul `http` bawaan (curl).

## Batasan v0.1.0

- Hanya IPv4 (`AF_INET`); belum ada IPv6.
- Belum ada `setsockopt`/`getsockopt`, `connect_ex`, `dup`, atau
  `socketpair`.
- `settimeout(0)` lalu `connect` berperilaku seperti connect non-blocking
  dengan budget 0 — umumnya langsung `nil` ("timeout") kecuali connect
  selesai seketika.

## Test

Dari direktori paket:

```sh
cplus test.cp
```

Test loopback TCP/UDP sekuensial (tanpa thread server): backlog `listen`
mengantrekan koneksi sehingga test satu proses bisa berjalan.
