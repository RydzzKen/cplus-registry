# Contoh bot Telegram dengan modul telegraf.
#
# Pasang modul lebih dulu (`cplus install telegraf`) atau letakkan telegraf.cp
# di folder `modules/` di samping berkas ini, lalu jalankan:
#   cplus example.cp
#
# Isi TOKEN lewat berkas .env di direktori ini:
#   TELEGRAM_BOT_TOKEN=123456:ABC...
#
# Atau ganti nilai `token` di bawah. Contoh ini memproses satu update tiruan
# supaya bisa dijalankan tanpa jaringan; hapus tanda komentar pada
# `bot.start()` untuk mulai polling sungguhan.

import "telegraf"
import "env"

let cfg = env.try_load(".env")
let token = "TOKEN"
if cfg != nil and cfg["TELEGRAM_BOT_TOKEN"] != nil {
  token = cfg["TELEGRAM_BOT_TOKEN"]
}
let offline = token == "TOKEN"
if offline {
  print("Isi TELEGRAM_BOT_TOKEN di .env untuk menjalankan bot sungguhan.")
  print("Mode contoh: request Telegram diganti transport lokal.")
}

let options = {
  "timeout": 35,
  "poll_timeout": 25,
  "retry_delay": 1
}
if offline {
  options["transport"] = fn(method, payload) {
    print("  [transport]", method)
    return {"ok": true, "result": {"message_id": 1}}
  }
}
let bot = telegraf.new(token, options)

bot.use(fn(ctx) {
  if ctx.from != nil and ctx.from["is_bot"] {
    print("abaikan update dari bot lain")
    return false
  }
})

bot.command("start", fn(ctx) {
  ctx.reply("Halo! Saya bot contoh.\nKirim /help atau tulis \"kucing\".")
})

bot.command("help", fn(ctx) {
  ctx.reply("Perintah: /start, /help, /poll")
})

bot.command("poll", fn(ctx) {
  ctx.send_poll("Pilih warna?", ["merah", "hijau", "biru"], {"is_anonymous": false})
})

bot.hears("^kucing$", fn(ctx) {
  ctx.reply("meong 🐈")
})

bot.action("^pilih:([a-z]+)$", fn(ctx) {
  ctx.answer("Kamu memilih " + ctx.match.groups[1])
  ctx.edit("Pilihan disimpan: " + ctx.match.groups[1])
})

bot.on("message", fn(ctx) {
  if ctx.text != nil and substr(ctx.text, 0, 1) != "/" {
    print("pesan dari", ctx.user_id, "di chat", ctx.chat_id, ":", ctx.text)
  }
})

bot.on_error(fn(message) {
  print("handler gagal:", message)
})

# Update tiruan hanya diproses saat mode contoh, supaya tidak mengirim
# pesan sungguhan ketika token asli tersedia.
if offline {
  bot.handle_update({
    "update_id": 1,
    "message": {
      "message_id": 10,
      "text": "/start",
      "chat": {"id": 42, "type": "private"},
      "from": {"id": 7, "is_bot": false, "first_name": "Budi"}
    }
  })
  print("offset:", bot.offset())
}

# Mulai polling sungguhan:
# bot.start({"drop_pending": true})
