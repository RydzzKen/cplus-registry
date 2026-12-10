# jwt

HS256 (HMAC-SHA256) JSON Web Tokens for C+. This is a single-file external
module built on the built-in `crypto`, `json`, and `time` modules. Signing and
verification need an interpreter built with OpenSSL.

## Install

```sh
cplus install jwt
```

## Usage

```cplus
import "jwt"

let secret = "ganti-dengan-secret-acak-yang-panjang"
let token = jwt.sign(
  {"sub": "user-1", "role": "admin"},
  secret,
  {"expires_in": 3600, "issuer": "myapp", "audience": "api"}
)

let claims = jwt.verify(token, secret, {"issuer": "myapp", "audience": "api"})
if claims == nil {
  print("token ditolak:", jwt.last_error())
} else {
  print("halo", claims["sub"])
}
```

Token memakai format JWS compact standar:

```text
base64url(header) "." base64url(payload) "." base64url(hmac-sha256)
```

## API

### `jwt.sign(payload, secret [, options])`

Membuat token. `payload` harus dictionary dan `secret` harus string tidak
kosong. Mengembalikan string token, atau `nil` jika gagal.

Opsi:

| Opsi | Tipe | Arti |
|---|---|---|
| `algorithm` | string | Hanya `"HS256"` yang didukung |
| `expires_in` | number | Detik dari sekarang, disimpan sebagai klaim `exp` |
| `not_before` | number | Detik dari sekarang, disimpan sebagai klaim `nbf` |
| `issuer` | string | Klaim `iss` |
| `subject` | string | Klaim `sub` |
| `audience` | string | Klaim `aud` |
| `jwt_id` | string | Klaim `jti` |
| `key_id` | string | Header `kid` |
| `headers` | dictionary | Header tambahan; `alg` selalu dipaksa `HS256` |

`payload` asli tidak diubah; modul membuat salinan sebelum menambahkan klaim.

### `jwt.verify(token, secret [, options])`

Memeriksa signature dan klaim. Mengembalikan payload (dictionary), atau `nil`
jika token tidak valid.

Opsi:

| Opsi | Tipe | Arti |
|---|---|---|
| `algorithm` | string | Harus `"HS256"` jika diisi |
| `leeway` | number | Toleransi detik untuk `exp`/`nbf` (default `0`) |
| `issuer` | string | Wajib cocok dengan klaim `iss` |
| `subject` | string | Wajib cocok dengan klaim `sub` |
| `audience` | string | Wajib ada di klaim `aud` (string atau array) |

Pemeriksaan yang dilakukan:

- Signature HMAC-SHA256 dibandingkan constant-time lewat
  `crypto.timing_safe_equal`.
- `alg` selain `HS256` (termasuk `none`) ditolak.
- `exp` kedaluwarsa dan `nbf` di masa depan ditolak.
- `iss`, `sub`, dan `aud` diperiksa jika opsinya diberikan.

### `jwt.decode(token)` dan `jwt.header(token)`

Mengambil payload/header **tanpa memverifikasi signature**. Jangan pakai
hasilnya untuk keputusan keamanan; gunakan `jwt.verify`.

### `jwt.last_error()`

Pesan kegagalan terakhir, atau string kosong setelah operasi sukses.

## Catatan keamanan

- JWT di sini hanya **ditandatangani**, bukan dienkripsi. Siapa pun bisa membaca
  payload-nya.
- Gunakan secret acak yang panjang, misalnya
  `crypto.random_hex(32)`, dan simpan di tempat aman.
- Modul ini hanya menerima `HS256`, jadi serangan algorithm-confusion
  (`none`, RS256, dsb.) tidak berlaku.
- `decode` dan `header` tidak memverifikasi apa pun.
- Selalu berikan `leeway` kecil (misalnya `30`–`60` detik) jika klien dan server
  bisa memiliki jam yang sedikit berbeda.

## Batasan

- Hanya HS256; HS384/HS512/RS256/ES256 belum didukung.
- `payload` harus dictionary (JSON object).
- Opsi `audience` saat verifikasi berupa satu string; klaim `aud` di token boleh
  string atau array.
- Waktu memakai `time.now()` dengan integer 32-bit, mengikuti tipe angka C+.

## Test

Dari direktori paket:

```sh
cplus test.cp
```

Test memakai import relatif `./jwt`, termasuk vektor HS256 eksternal dari
jwt.io.
