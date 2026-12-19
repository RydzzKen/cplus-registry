# Contoh interaktif paket inquirer.
#
# Pasang modulnya lebih dulu:
#   cplus install inquirer
# lalu jalankan:
#   cplus example.cp
#
# Semua prompt membutuhkan terminal interaktif. Tekan Ctrl+C untuk membatalkan.

# Warna ANSI dan simbol ❯ / ◉ / ◯ aktif otomatis di terminal.
# Tambahkan {"color": false} pada opsi prompt untuk mematikan warna.
# Warna bisa diatur per prompt, misalnya:
#   "style": {"pointer": "yellow", "highlighted": "bold yellow"}

import "inquirer"

fn jalankan() {
  print("== Contoh inquirer ==")

  let nama = inquirer.text("Siapa nama kamu?", {
    "default": "Anonim",
    "validate": fn(nilai) {
      if len(nilai) < 2 { return "Minimal 2 karakter" }
      return true
    }
  })

  let lanjut = inquirer.confirm("Lanjut membuat proyek?", {"default": true})
  if not lanjut {
    print("Dibatalkan.")
    return
  }

  let bahasa = inquirer.select("Pilih bahasa favorit:", {
    "choices": ["C+", "Python", "C"],
    "default": "C+"
  })

  let fitur = inquirer.checkbox("Pilih modul yang mau dipakai:", {
    "choices": ["harbor", "sqlite", "logging"],
    "default": ["sqlite"]
  })

  let pin = inquirer.secret("Masukkan PIN:", {"mask": "*"})

  print("")
  print("Halo, " + nama + "!")
  print("Bahasa : " + bahasa)
  print("Fitur  :", fitur)
  print("PIN    : " + str(len(pin)) + " karakter")
}

try {
  jalankan()
} catch e {
  if e == "KeyboardInterrupt" {
    print("")
    print("Dibatalkan dengan Ctrl+C.")
  } else {
    print("Error: " + e)
    exit(1)
  }
}
