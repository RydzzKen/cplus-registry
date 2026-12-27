# C+ Module Registry

Katalog terpisah untuk modul C+. Perintah installer akan menerima nama modul,
misalnya `cplus install nama_modul`, lalu mencarinya di `index.json`.

## Format katalog

`index.json` adalah objek dengan `schema_version` dan peta `modules`. Setiap
nama modul menunjuk ke repositori Git, versi, commit tetap, dan file `.cp`
yang menjadi entry point:

```json
{
  "schema_version": 2,
  "modules": {
    "nama_modul": {
      "git": "https://github.com/pemilik/nama-modul.git",
      "version": "1.0.0",
      "commit": "0123456789abcdef0123456789abcdef01234567",
      "entry": "nama_modul.cp",
      "app": true,
      "description": "Ringkasan singkat modul",
      "author": "Nama Penulis",
      "author_email": "opsional@example.com",
      "license": "MIT",
      "requires_cplus": ">=2.0.0",
      "dependencies": {
        "socket": ">=0.2.0"
      }
    }
  }
}
```

Gunakan hash commit penuh agar instalasi dapat diulang dan tidak berubah hanya
karena branch atau tag dipindahkan. `entry` adalah path relatif di repositori
modul. Nama modul harus identifier C+: diawali huruf atau `_`, lalu boleh
berisi huruf, angka, dan `_`.

Untuk paket satu file (default), cukup `entry` ke file `.cp`; installer lama
dan baru tetap mendukung format ini.

Untuk paket multi-file (opsional), tambahkan `files` berisi daftar path file
`.cp` relatif terhadap folder package (folder tempat `entry` berada). Entry
paket multi-file harus bernama `__init__.cp`, dan `files` harus menyertakan
entry tersebut. Contoh:

```json
"textkit": {
  "git": "https://github.com/RydzzKen/cplus-registry.git",
  "version": "0.1.0",
  "commit": "<commit-penuh>",
  "entry": "packages/textkit/__init__.cp",
  "files": ["__init__.cp", "case.cp", "slug.cp"]
}
```

Installer C+ akan memasang file yang terdaftar sebagai folder
`~/.local/share/cplus/modules/textkit/` agar bisa dipakai dengan
`import "textkit"`. File di luar `files` tidak disalin. Path `files` harus
relatif aman (tanpa `..`, tanpa path absolut).

Field opsional `"app": true` menandai paket sebagai aplikasi CLI. Selain
memasang modul, `cplus install` membuat launcher executable di
`~/.local/bin/<nama>` yang menjalankan `import "<nama>"`. Update me-refresh
launcher, dan uninstall hanya menghapus launcher yang masih ditandai
`# cplus-app-launcher: <nama>`. Paket app saat ini biasanya berupa satu file
`.cp` (atau paket dengan `__init__.cp` yang menjalankan CLI saat diimpor) dan
membaca argumen lewat `argc()`/`arg(i)`.

Field metadata opsional yang disimpan ke manifest lokal saat `install`/`update`
dan ditampilkan oleh `cplus show`:

- `description` — ringkasan satu kalimat; juga dipakai `cplus search`.
- `author` — nama penulis atau pemelihara modul.
- `author_email` — email kontak, opsional.
- `license` — nama lisensi pendek/SPDX, mis. `MIT`, `Apache-2.0`, `GPL-3.0`.

Semua field metadata bersifat opsional dan tidak mengandung tab/baris baru.
Entri lama yang belum memilikinya tetap valid; CLI lama juga mengabaikan field
yang tidak dikenalnya. Isi metadata sedetail mungkin saat menambahkan modul
baru agar `cplus show` dan `cplus search` berguna.

## Ketergantungan modul

Dua field opsional berikut membatasi apakah sebuah modul boleh dipasang/diperbarui
oleh installer C+ yang mendukungnya:

- `requires_cplus` — constraint versi interpreter C+ yang dibutuhkan, mis.
  `">=2.0.0"`.
- `dependencies` — objek berisi nama modul registry lain dan constraint versinya,
  mis. `{"socket": ">=0.2.0"}`.

Constraint versi berupa satu atau lebih comparator `>=`, `>`, `<=`, `<`, atau
`=` yang dipisah spasi atau koma dan digabung dengan AND. Batas atas bersifat
opsional; tulis comparator tambahan secara langsung, tanpa tanda kurung siku:

```json
"requires_cplus": ">=2.0.0, <3.0.0",
"dependencies": {
  "socket": ">=0.2.0 <1.0.0"
}
```

`requires_cplus` dibandingkan dengan versi interpreter C+ yang sedang
menjalankan installer. Setiap entri `dependencies` harus berupa modul registry
yang sudah terpasang dengan versi yang memenuhi constraint; auto-install
dependency transitive belum dilakukan, dan registry saat ini hanya menyimpan
satu versi terbaru per modul sehingga constraint dengan batas atas hanya bisa
dicek terhadap versi terbaru yang tersedia.

Field ini opsional; entri lama tetap valid. Installer C+ lama mengabaikan field
yang tidak dikenalnya, jadi penegakan `requires_cplus`/`dependencies` hanya
berlaku pada installer yang sudah mendukungnya. Naikkan `schema_version` saat
field baru mulai dipakai; saat ini katalog memakai `schema_version: 2`.

## Menambahkan modul

1. Tinjau kode dan lisensi repositori modul; `license` di `index.json` harus
   cocok dengan lisensi repositori tersebut.
2. Pastikan file entry tersedia pada commit yang akan dipublikasikan.
3. Tambahkan entri ke `index.json` lengkap dengan `description`, `author`,
   `license`, dan opsional `author_email` melalui pull request.

Modul menjalankan kode saat diimpor, jadi katalog hanya boleh memuat modul yang
telah ditinjau.

Katalog menyediakan `bytemark`, `sforce`, `float_utils`, `rich`, `harbor`,
`sqlite`, `fmt`, `jwt`, `socket`, `supervisor`, `compression`, `inquirer`,
`telegraf`, `textkit`, `cptorch`, `beautifulsoup`, `qrcode`, `validator`,
`template`, dan `redis`. `bytemark` dan `sforce` adalah paket app: install
membuat command dengan nama masing-masing. `bytemark` menyisipkan, membaca,
mencari, dan menghapus metadata pada file tanpa mengubah byte aslinya,
sedangkan `sforce` adalah runner wordlist multi-thread/multiprocess untuk
perintah shell. Sebagian besar adalah paket satu file yang source-nya disimpan
langsung di repositori ini (`packages/`); `bytemark`, `rich`, `fmt`, dan
`sforce` menunjuk ke repositori terpisah. `textkit`, `beautifulsoup`, `qrcode`,
`validator`, `template`, dan `redis` adalah paket multi-file (`__init__.cp` +
submodul). Paket `sqlite` membutuhkan
interpreter C+ yang menyediakan driver bawaan `sqlite_native` serta runtime
library SQLite (`libsqlite3`). Paket `inquirer` menyediakan prompt CLI interaktif berwarna dengan simbol `❯` dan
radio `◉`/`◯`, warna yang dapat dikustomisasi lewat opsi `style`, serta membutuhkan
driver bawaan `inquirer_native` pada interpreter C+.
Paket `telegraf` adalah kerangka bot Telegram
satu file yang memakai modul bawaan `http`, `json`, `fs`, `crypto`, `time`, dan
`regex`; pembungkus API-nya mencakup seluruh method Bot API yang tercantum pada
dokumentasi resmi saat modul ini dirilis.
Paket `cptorch` menyediakan operasi tensor dan inference functional/handle-based;
facade C+ menjalankan worker backend di proses terpisah lewat TCP loopback memakai
modul bawaan `process` dan `net`, sehingga build interpreter tetap tanpa dependensi
tambahan. Paket ini memerlukan C+ `>=2.1.0`, dan worker memerlukan Python 3 serta
backend tensor opsional; tanpa backend, `doctor()` melaporkan backend tidak tersedia
dan operasi tensor mengembalikan `BackendUnavailable`.
Paket `validator` menyediakan validasi schema dict/array dengan rule deklaratif
dan error path. Paket `template` menyediakan render template subset Mustache
untuk teks/HTML. Paket `redis` adalah client Redis RESP dasar (command umum +
helper `get/set/del/incr/expire`) di atas modul `socket`; butuh server Redis
yang dapat diakses dan modul dependency `socket`.
