# qrcode

Modul QR Code murni C+ (tanpa dependensi native). Mendukung pembuatan QR code (byte mode), render ASCII/SVG, dan ekspor file.

## Install

```sh
cplus install qrcode
```

## Penggunaan

```cplus
import "qrcode"

# Buat QR
let qr = qrcode.create("https://example.com")

# Simpan sebagai PNG atau SVG
qrcode.save(qr, "output.png")
qrcode.save(qr, "output.svg", {"format": "svg"})

# Kustomisasi
let qr2 = qrcode.create("Hello C+", {
  "size": 512,
  "error_correction": "H",
  "border": 4
})

qrcode.save(qr2, "hello.png")
```

Informasi dan ASCII:

```cplus
import "qrcode"

let qr = qrcode.create("C+ Runtime v2.1.0")

print(qrcode.info(qr))
print(qrcode.to_ascii(qr))
```

Contoh output `info()`:

```text
QR Code Information:
  Version: 2
  Size: 25x25
  Error Correction: M
  Encoding: Byte
  Mask: 1
```

## API

| Function | Kegunaan |
| --- | --- |
| `qrcode.create(data [, opts])` | Membuat objek QR dari string/data |
| `qrcode.save(qr, path [, opts])` | Menyimpan QR ke file (`svg`/`png`) |
| `qrcode.to_svg(qr [, opts])` | Menghasilkan string SVG |
| `qrcode.to_ascii(qr)` | Render QR sebagai teks terminal |
| `qrcode.info(qr)` | Informasi QR (versi, ukuran, EC, mode) |
| `qrcode.decode(source)` | Decode dari objek QR (`source` hasil `create`) |

Opsi `create`:
- `error_correction`: `"L" | "M" | "Q" | "H"` (default `"M"`)
- `border`: quiet zone dalam modul (default `4`)
- `size`: ukuran output target (px) untuk perhitungan skala saat save/render

Opsi `save`/`to_svg`:
- `format`: `"svg"` atau `"png"` (untuk `save`)
- `scale`: ukuran modul (px)
- `border`: quiet zone (modul)
- `dark` / `light`: warna SVG

## Catatan

- Implementasi pure C+ (byte mode, versi 1-6, auto-mask).
- `save` mendukung SVG dan PNG (PNG grayscale, tanpa kompresi eksternal).
- `decode` saat ini mendukung pembacaan balik dari objek QR yang dibuat modul ini; decode dari file gambar tidak didukung.
