# compression

Modul C+ external yang membungkus driver bawaan `compression_native` dengan API
yang lebih ramah. Mendukung gzip, zlib, raw deflate, checksum, dan helper file.

```cplus
import "compression"

let gz = compression.compress("hello hello hello")
print(compression.decompress(gz))        # hello hello hello

let zl = compression.zlib_compress("data")
print(compression.zlib_decompress(zl) == "data")

let target = compression.compress_file("catatan.txt", "catatan.txt.gz", 9)
print(target)
```

Pasang lewat registry dengan `cplus install compression`. Modul ini pure C+;
interpreter harus menyertakan driver `compression_native` dan dibangun dengan
zlib. Bila zlib tidak tersedia, fungsi kompresi memberi error yang jelas.

## API

| Fungsi | Hasil |
|---|---|
| `compression.compress(data[, level])` | gzip, alias `gzip_compress` |
| `compression.decompress(data)` | buka gzip, alias `gzip_decompress`; `nil` kalau invalid |
| `compression.zlib_compress(data[, level])` / `zlib_decompress(data)` | format zlib |
| `compression.deflate_compress(data[, level])` / `deflate_decompress(data)` | raw deflate |
| `compression.crc32(data)` / `adler32(data)` | checksum 32-bit |
| `compression.last_error()` | alasan kegagalan terakhir (`""` kalau sukses) |
| `compression.compress_file(path[, out_path[, level]])` | kompres file; default `path + ".gz"` |
| `compression.decompress_file(path, out_path)` | buka file gzip ke `out_path` |

`level` adalah -1 (default zlib) sampai 9. Data tidak valid mengembalikan `nil`
dan mengisi `last_error()`. Fungsi file mengembalikan path hasil, atau `nil` bila
kompresi/dekompresi gagal.
