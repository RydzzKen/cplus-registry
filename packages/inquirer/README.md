# inquirer

Modul C+ external untuk prompt CLI interaktif ala InquirerPy. Modul ini
ditulis sepenuhnya dalam C+ dan memakai driver bawaan `inquirer_native`
untuk membaca tombol terminal dalam mode raw, serta modul bawaan `secret`,
`process`, dan library standar `text`.

```cplus
import "inquirer"

let nama = inquirer.text("Siapa nama kamu?", {
  "default": "Anonim",
  "validate": fn(val) {
    if len(val) < 2 { return "Minimal 2 karakter" }
    return true
  }
})

let lanjut = inquirer.confirm("Lanjut buat proyek?", {"default": true})
let bahasa = inquirer.select("Pilih bahasa favorit:", {
  "choices": ["C+", "Python", "C"],
  "default": "C+"
})
let fitur = inquirer.checkbox("Pilih modul yang mau dipakai:", {
  "choices": ["harbor", "sqlite", "logging", "bytemark"]
})
let pin = inquirer.secret("Masukkan PIN:", {"mask": "*"})

print("Halo ${nama}! Favorit: ${bahasa}")
print(fitur)
```

Contoh lengkap yang mencakup kelima prompt dan penanganan `Ctrl+C` ada di
[`example.cp`](example.cp). Jalankan setelah memasang modul:

```sh
cplus example.cp
```

Pasang lewat registry dengan `cplus install inquirer`. Interpreter C+ harus
menyertakan modul bawaan `inquirer_native` dan dijalankan pada terminal
interaktif (POSIX). Modul ini pure C+; tidak ada dependensi library tambahan.

## API

| Fungsi | Hasil |
|---|---|
| `inquirer.text(prompt [, opts])` | String input satu baris; opsi `default` dan `validate` |
| `inquirer.confirm(prompt [, opts])` | Boolean; opsi `default` (default `true`), prompt `[Y/n]`/`[y/N]` |
| `inquirer.select(prompt, opts)` | Satu string dari `opts.choices`; opsi `default` string atau indeks |
| `inquirer.checkbox(prompt, opts)` | Array string terpilih; opsi `choices` dan `default` array string |
| `inquirer.secret(prompt [, opts])` | String tersembunyi; opsi `mask` (satu karakter ASCII printable) |

Semua prompt menerima opsi umum `"color": false` (matikan ANSI) dan `"style": {...}`
(kustomisasi warna per token; lihat bagian berikut).

`text` menerima `validate` berupa fungsi yang dipanggil dengan nilai akhir.
Fungsi itu mengembalikan `true` untuk valid, atau string pesan error / nilai lain
(falsy) untuk menampilkan pesan dan meminta input ulang. Input kosong memakai
`default` bila ada.

`select` dan `checkbox` memakai tombol panah atas/bawah (juga `k`/`j`), Home/End,
Enter untuk selesai, dan Spasi untuk mencentang pada checkbox. Pada `select`,
tombol `k` dan `j` juga tersedia; pada `checkbox`, `a` mencentang atau
membatalkan semua pilihan.

## Tampilan dan warna

Di terminal interaktif (ketika `inquirer_native.is_tty()` bernilai `true`), prompt
otomatis memakai warna ANSI dan simbol ala InquirerPy:

```text
? Pilih bahasa:
❯ C+
  Python
  C
```

`❯` menandai pilihan aktif. Pada `checkbox`, lingkaran `◉` berarti terpilih dan
`◯` berarti belum terpilih; Spasi mengubah tandanya:

```text
? Pilih modul:
❯ ◉ sqlite
  ◯ harbor
  ◯ logging
```

Berikan opsi `"color": false` untuk mematikan warna ANSI (simbol tetap tampil).
Di luar terminal (misalnya output di-pipe) warna otomatis mati.

## Kustomisasi warna

Warna dapat diatur per prompt dengan opsi `"style"` berupa dictionary token ke
spesifikasi gaya:

```cplus
let bahasa = inquirer.select("Pilih bahasa:", {
  "choices": ["C+", "Python", "C"],
  "style": {
    "questionmark": "bold yellow",
    "question": "bold",
    "pointer": "yellow",
    "highlighted": "bold yellow",
    "answer": "bold green"
  }
})
```

| Token | Dipakai untuk | Default |
|---|---|---|
| `questionmark` | simbol `?` | `bold green` |
| `question` | teks pertanyaan | `bold` |
| `answer` | jawaban akhir yang dipilih/ditampilkan | `bold cyan` |
| `pointer` | simbol `❯` | `bold cyan` |
| `highlighted` | opsi/baris yang sedang disorot kursor | `bold cyan` |
| `selected` | radio `◉` dan label checkbox terpilih | `bold green` |
| `unchecked` | radio `◯` checkbox belum terpilih | `dim` |
| `default` | hint `[Anon]` / `[Y/n]` | `dim` |
| `error` | pesan validasi | `red` |

Spesifikasi gaya boleh berisi satu atau beberapa token dipisah spasi:

- Nama warna: `black`, `red`, `green`, `yellow`, `blue`, `magenta`, `cyan`, `white`,
  `gray`, dan varian `bright_*`.
- Warna 256: angka `0`–`255` (mis. `"208"`).
- Warna 24-bit: hex `#rrggbb` (mis. `"#ff8800"`).
- Latar belakang: awalan `bg:` (mis. `"bg:blue"`, `"bg:#112233"`); awalan `fg:` opsional.
- Modifier: `bold`, `dim`, `italic`, `underline`, `blink`, `reverse`, `hidden`, `strike`.
- `""`, `"none"`, atau `"plain"` menghapus gaya untuk token tersebut.

Token yang tidak dikenal atau warna yang tidak valid menimbulkan error. Opsi
`"color": false` mematikan semua warna meskipun `"style"` diisi.

Saat `select`/`checkbox` menunggu tombol, kursor terminal disembunyikan agar tidak
berkedip di bawah daftar pilihan; kursor selalu ditampilkan kembali setelah selesai,
error, atau `Ctrl+C`.

## Ctrl+C dan terminal

Mode raw hanya aktif saat menunggu tombol; perubahan terminal selalu
dipulihkan setelah tombol, error, `Ctrl+C`, atau sinyal penghenti. `Ctrl+C`
menghasilkan error `KeyboardInterrupt` yang dapat ditangkap:

```cplus
try {
  let pilihan = inquirer.select("Pilih:", {"choices": ["A", "B"]})
} catch e {
  if e == "KeyboardInterrupt" {
    print("Dibatalkan.")
  }
}
```
