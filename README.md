# C+ Module Registry

Katalog terpisah untuk modul C+. Perintah installer akan menerima nama modul,
misalnya `cplus install nama_modul`, lalu mencarinya di `index.json`.

## Format katalog

`index.json` adalah objek dengan `schema_version` dan peta `modules`. Setiap
nama modul menunjuk ke repositori Git, versi, commit tetap, dan file `.cp`
yang menjadi entry point:

```json
{
  "schema_version": 1,
  "modules": {
    "nama_modul": {
      "git": "https://github.com/pemilik/nama-modul.git",
      "version": "1.0.0",
      "commit": "0123456789abcdef0123456789abcdef01234567",
      "entry": "nama_modul.cp"
    }
  }
}
```

Gunakan hash commit penuh agar instalasi dapat diulang dan tidak berubah hanya
karena branch atau tag dipindahkan. `entry` adalah path relatif di repositori
modul. Nama modul harus identifier C+: diawali huruf atau `_`, lalu boleh
berisi huruf, angka, dan `_`. MVP installer hanya memasang file entry `.cp`
tunggal; file pendamping belum disalin.

## Menambahkan modul

1. Tinjau kode dan lisensi repositori modul.
2. Pastikan file entry tersedia pada commit yang akan dipublikasikan.
3. Tambahkan entri ke `index.json` melalui pull request.

Modul menjalankan kode saat diimpor, jadi katalog hanya boleh memuat modul yang
telah ditinjau.

Katalog menyediakan `float_utils`, `rich`, `harbor`, dan `sqlite`. Modul
`float_utils`, `harbor`, dan `sqlite` adalah paket satu file yang source-nya
disimpan langsung di repositori ini (`packages/`); `rich` menunjuk ke repositori
terpisah. Paket `sqlite` membutuhkan interpreter C+ yang menyediakan driver
bawaan `sqlite_native` serta runtime library SQLite (`libsqlite3`).
