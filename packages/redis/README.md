# redis

Client Redis (protokol RESP) untuk C+.

## Dependency

- Modul registry `socket` (`>=0.2.0`)

## Fitur (v0.1)

- Koneksi TCP ke Redis (`connect(host, port, opts)`)
- Command dasar: `ping`, `get`, `set`, `del`, `incr`, `expire`, `exists`, `ttl`
- Command umum: `command([arg1, arg2, ...])`
- Error Redis dikembalikan sebagai `nil` (lihat `client.last_error()`)

## Contoh

```cplus
import "redis"

let r = redis.connect("127.0.0.1", 6379)
if r == nil {
  print("gagal konek:", redis.last_error())
  exit(1)
}

print(r.ping())          # PONG
print(r.set("name", "cplus"))
print(r.get("name"))     # cplus
print(r.incr("counter"))
print(r.expire("name", 60))
print(r.ttl("name"))

# command bebas
print(r.command(["SET", "k", "v", "EX", "30"]))
print(r.command(["GET", "k"]))

r.close()
```

## Catatan

- `opts` mendukung `timeout` (detik), contoh: `redis.connect("127.0.0.1", 6379, {"timeout": 5})`.
- Jika server mengembalikan error RESP (`-ERR ...`), method mengembalikan `nil` dan pesan bisa dibaca lewat `client.last_error()`.
- `command()` menerima array argumen string/angka (dikonversi ke string saat encode).
- Butuh server Redis yang bisa diakses lewat jaringan.
