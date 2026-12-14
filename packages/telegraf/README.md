# telegraf

Kerangka bot Telegram dan pembungkus lengkap Telegram Bot API untuk C+. Satu
file, tanpa dependensi di luar modul bawaan C+ (`http`, `json`, `fs`, `crypto`,
`time`, dan `regex`).

Fitur utama:

- Objek bot dengan method `on`, `command`, `hears`, `action`, `use`, dan
  `on_error`; handler berjalan berurutan dan dapat dihentikan dengan
  mengembalikan `false`.
- Context handler berisi update, pesan, chat, pengirim, teks, argumen command,
  hasil regex, serta method balasan yang ringkas.
- Polling `getUpdates` dengan offset otomatis, penanganan error, dan backoff.
- Mode webhook: pemeriksaan `secret_token` dan penguraian body JSON.
- Pembungkus seluruh method Bot API yang tersedia saat rilis, termasuk pesan,
  chat, topik forum, stiker, inline, pembayaran, Passport, game, bisnis,
  hadiah, cerita, verifikasi, pesan sementara, widget, dan bot terkelola.
- Unggah berkas lewat `multipart/form-data`, baik untuk satu berkas maupun
  beberapa field sekaligus.
- `call()` generik untuk method apa pun, termasuk method yang belum memiliki
  pembungkus khusus.

## Instalasi

```sh
cplus install telegraf
```

## Mulai cepat

```cplus
import "telegraf"

let bot = telegraf.new("TOKEN_DARI_BOTFATHER")

bot.command("start", fn(ctx) {
  ctx.reply("Halo! Kirim /help untuk bantuan.")
})

bot.command("help", fn(ctx) {
  ctx.reply("Perintah: /start, /help, /kucing")
})

bot.hears("kucing", fn(ctx) {
  ctx.send_photo("https://example.com/kucing.jpg", {"caption": "meong"})
})

bot.action("^hapus:([0-9]+)$", fn(ctx) {
  ctx.answer("Dihapus")
  ctx.edit("Pesan sudah dihapus dari tampilan")
})

bot.on("message", fn(ctx) {
  if ctx.text != nil and ctx.text != "" and substr(ctx.text, 0, 1) != "/" {
    print("pesan dari", ctx.user_id, ":", ctx.text)
  }
})

bot.start()
```

`bot.start()` berjalan terus sampai `bot.stop()` dipanggil. Untuk satu putaran
polling saja (misalnya di dalam test atau worker), gunakan
`bot.start({"once": true})`.

## Opsi bot

```cplus
let bot = telegraf.new("TOKEN", {
  "api_base": "https://api.telegram.org",
  "timeout": 35,
  "poll_timeout": 25,
  "retry_delay": 1,
  "secret_token": "rahasia-webhook",
  "allowed_updates": ["message", "callback_query"],
  "transport": nil
})
```

| Opsi | Default | Arti |
|---|---|---|
| `api_base` | `https://api.telegram.org` | Basis URL Bot API, berguna untuk server lokal atau proxy |
| `timeout` | `35` | Timeout HTTP per request, dalam detik |
| `poll_timeout` | `25` | Nilai `timeout` long-polling `getUpdates` |
| `retry_delay` | `1` | Jeda awal sebelum mengulang polling yang gagal, dalam detik |
| `secret_token` | `nil` | Nilai `X-Telegram-Bot-Api-Secret-Token` yang diwajibkan pada webhook |
| `allowed_updates` | `nil` | Diteruskan ke `getUpdates` bila diisi |
| `transport` | `nil` | Fungsi pengganti HTTP untuk pengujian, menerima `(method, payload)` |

Semua opsi divalidasi saat `telegraf.new` dipanggil. `api_base` tanpa garis
miring di akhir; garis miring berlebih dibuang otomatis.

## Dispatch update

| Method bot | Arti |
|---|---|
| `on(event, handler)` | Jalankan handler bila update memiliki field `event`; `"update"` selalu cocok |
| `command(name, handler)` | Cocokkan `/name` dan `/name@bot`; isi `ctx.command` dan `ctx.args` |
| `hears(pattern, handler)` | Cocokkan regex pada `ctx.text`; hasil ada di `ctx.match` |
| `action(pattern, handler)` | Cocokkan regex pada `ctx.data` callback; hasil ada di `ctx.match` |
| `use(handler)` | Middleware, dijalankan pada setiap update |
| `on_error(handler)` | Terima pesan error bila handler melempar error |

Handler dijalankan sesuai urutan pendaftaran. Mengembalikan `false` dari
handler menghentikan handler berikutnya. Error di dalam handler tidak
menghentikan bot: pesan error diteruskan ke `on_error`, dan `bot.last_error()`
diperbarui.

`handle_update(update)` memproses satu dictionary update secara manual, dan
`handle_webhook(headers, body)` melakukan hal yang sama untuk body JSON dari
request webhook.

## Context

| Field | Arti |
|---|---|
| `update` | Dictionary update mentah |
| `message` | Pesan dari update, termasuk pesan edited/channel |
| `callback_query` | Data callback query |
| `inline_query` | Data inline query |
| `chat`, `from` | Dictionary chat dan pengirim |
| `text` | Teks pesan atau query inline |
| `data` | Data tombol callback |
| `chat_id`, `user_id` | ID chat dan pengirim |
| `message_id` | ID pesan |
| `callback_query_id`, `inline_query_id`, `inline_message_id` | ID terkait callback/inline |
| `command`, `args` | Nama command dan sisa teks setelah command |
| `match` | Hasil `regex.search` untuk `hears`/`action` |

Method context:

| Method | Arti |
|---|---|
| `reply(text, extra)` / `send(text, extra)` | Kirim pesan ke chat |
| `edit(text, extra)` | Edit pesan saat ini |
| `edit_caption(caption, extra)` | Edit caption media |
| `edit_markup(reply_markup, extra)` | Edit keyboard pesan |
| `delete()` | Hapus pesan |
| `answer(text, extra)` | Jawab callback query |
| `answer_inline(results, extra)` | Jawab inline query |
| `typing(action)` | Kirim chat action, default `"typing"` |
| `react(reaction, extra)` | Pasang reaksi pada pesan |
| `pin(extra)` / `stop_poll(extra)` | Sematkan pesan / hentikan poll |
| `get_chat()` | Ambil data chat |
| `send_photo`, `send_document`, `send_location`, `send_contact`, `send_poll` | Kirim media atau lokasi |
| `call(method, payload, options)` | Panggil method Bot API apa pun |

## Mengirim berkas

Nilai parameter berupa dictionary dengan field `file` dianggap sebagai berkas
dan dikirim lewat `multipart/form-data`:

```cplus
telegraf.send_photo(bot, 42, {
  "file": "gambar/kucing.png",
  "filename": "kucing.png",
  "content_type": "image/png"
}, {"caption": "meong"})
```

`filename` dan `content_type` opsional; nama berkas diambil dari path dan tipe
konten ditebak dari ekstensi. Berkas dibaca dengan `fs.read`, jadi isinya boleh
biner. Untuk mengunggah beberapa berkas sekaligus, letakkan spesifikasi berkas
sebagai nilai field tambahan:

```cplus
telegraf.send_media_group(bot, 42, [
  {"type": "photo", "media": "attach://foto1"},
  {"type": "photo", "media": "attach://foto2"}
], {
  "foto1": {"file": "satu.png"},
  "foto2": {"file": "dua.png"}
})
```

Berkas di dalam array tidak diubah menjadi multipart secara otomatis; gunakan
field tambahan seperti contoh di atas.

`telegraf.get_file(bot, file_id)` mengambil metadata berkas, lalu
`telegraf.file_url(bot, file_path)` menyusun URL unduhannya.

## Error dan hasil

Semua pembungkus mengembalikan `result` dari Telegram, atau `nil` bila gagal.
Pesan dan kode error terakhir tersedia lewat `bot.last_error()` dan
`bot.last_error_code()`:

```cplus
let pesan = bot.send_message(42, "halo")
if pesan == nil {
  print("gagal:", bot.last_error(), bot.last_error_code())
}
```

Error jaringan, body respons yang bukan JSON, dan `ok: false` dari Telegram
semuanya menghasilkan `nil` tanpa menghentikan program. Error pemakaian
(argumen salah tipe, token kosong, regex tidak valid) tetap berupa error C+
yang bisa ditangkap dengan `try`.

## Polling dan webhook

Polling:

```cplus
bot.start({"poll_timeout": 25, "retry_delay": 2})
```

`start({"once": true})` melakukan satu putaran, `start({"drop_pending": true})`
membuang update lama lebih dulu, dan `stop()` menghentikan loop setelah
permintaan yang sedang berjalan selesai. `poll(timeout)` melakukan satu
permintaan `getUpdates` dan mengembalikan jumlah update yang diproses.

Webhook (contoh dengan `harbor`):

```cplus
let bot = telegraf.new("TOKEN", {"secret_token": "rahasia"})
bot.command("start", fn(ctx) { ctx.reply("Halo") })

app.post("/telegram", fn(req) {
  let ok = bot.handle_webhook(req.headers, req.body)
  if ok {
    return {"status": 200, "body": "ok"}
  }
  return {"status": 400, "body": "ditolak"}
})
```

Daftarkan URL webhook dengan `bot.set_webhook("https://contoh.test/telegram")`.
Bila opsi `secret_token` diisi, nilainya otomatis ikut dikirim ke
`setWebhook` dan diverifikasi pada setiap request masuk.

## Daftar pembungkus API

Semua fungsi menerima objek bot (atau token string) sebagai argumen pertama,
diikuti parameter wajib secara posisional dan dictionary `extra` opsional untuk
parameter lain. Contoh: `telegraf.send_message(bot, chat_id, text, extra)`.

### Pembaruan dan bot

`get_updates`, `set_webhook`, `handle_webhook`, `delete_webhook`,
`get_webhook_info`, `get_me`, `log_out`, `close`

### Pesan

`send_message`, `forward_message`, `forward_messages`, `copy_message`,
`copy_messages`, `send_photo`, `send_audio`, `send_document`, `send_video`,
`send_animation`, `send_voice`, `send_video_note`, `send_media_group`,
`send_location`, `edit_message_live_location`, `stop_message_live_location`,
`send_venue`, `send_contact`, `send_poll`, `send_dice`, `send_chat_action`,
`set_message_reaction`, `edit_message_text`, `edit_message_caption`,
`edit_message_media`, `edit_message_reply_markup`, `delete_message`,
`delete_messages`, `get_user_profile_photos`, `get_user_profile_audios`,
`get_file`

### Chat dan topik

`ban_chat_member`, `unban_chat_member`, `restrict_chat_member`,
`promote_chat_member`, `set_chat_administrator_custom_title`,
`ban_chat_sender_chat`, `unban_chat_sender_chat`, `set_chat_permissions`,
`export_chat_invite_link`, `create_chat_invite_link`, `edit_chat_invite_link`,
`revoke_chat_invite_link`, `approve_chat_join_request`,
`decline_chat_join_request`, `answer_chat_join_request_query`,
`send_chat_join_request_web_app`, `set_chat_photo`, `delete_chat_photo`,
`set_chat_title`, `set_chat_description`, `pin_chat_message`,
`unpin_chat_message`, `unpin_all_chat_messages`, `leave_chat`, `get_chat`,
`get_chat_administrators`, `get_chat_member_count`, `get_chat_member`,
`set_chat_member_tag`, `get_user_chat_boosts`, `get_chat_share_theme_backdrops`,
`get_user_personal_chat_messages`, `set_chat_sticker_set`,
`delete_chat_sticker_set`, `get_forum_topic_icon_stickers`,
`create_forum_topic`, `edit_forum_topic`, `close_forum_topic`,
`reopen_forum_topic`, `delete_forum_topic`, `unpin_all_forum_topic_messages`,
`edit_general_forum_topic`, `close_general_forum_topic`,
`reopen_general_forum_topic`, `hide_general_forum_topic`,
`unhide_general_forum_topic`, `unpin_all_general_forum_topic_messages`,
`get_chat_menu_button`, `set_chat_menu_button`

### Stiker

`send_sticker`, `get_sticker_set`, `get_custom_emoji_stickers`,
`upload_sticker_file`, `create_new_sticker_set`, `add_sticker_to_set`,
`set_sticker_position_in_set`, `delete_sticker_from_set`,
`replace_sticker_in_set`, `set_sticker_emoji_list`, `set_sticker_keywords`,
`set_sticker_mask_position`, `set_sticker_set_title`,
`set_sticker_set_thumbnail`, `set_custom_emoji_sticker_set_thumbnail`,
`delete_sticker_set`

### Inline, callback, dan command

`answer_inline_query`, `answer_web_app_query`, `answer_widget_query`,
`answer_guest_query`, `save_prepared_inline_message`,
`save_prepared_keyboard_button`, `answer_callback_query`, `set_my_commands`,
`delete_my_commands`, `get_my_commands`

### Pembayaran, Passport, dan game

`send_invoice`, `create_invoice_link`, `answer_shipping_query`,
`answer_pre_checkout_query`, `get_star_transactions`, `refund_star_payment`,
`edit_user_star_subscription`, `get_my_star_balance`, `set_passport_data_errors`,
`send_game`, `set_game_score`, `get_game_high_scores`

### Bisnis

`get_business_connection`, `read_business_message`, `delete_business_messages`,
`set_business_account_name`, `set_business_account_username`,
`set_business_account_profile_photo`, `remove_business_account_profile_photo`,
`set_business_account_bio`, `set_business_account_gift_settings`,
`get_business_account_star_balance`, `transfer_business_account_stars`,
`get_business_account_gifts`, `convert_gift_to_stars`, `upgrade_gift`,
`transfer_gift`, `delete_business_account_gift`, `get_user_gifts`,
`get_chat_gifts`

### Hadiah, cerita, dan verifikasi

`send_gift`, `gift_premium_subscription`, `get_available_gifts`,
`get_unique_gift`, `post_story`, `repost_story`, `edit_story`, `delete_story`,
`verify_user`, `verify_chat`, `remove_user_verification`,
`remove_chat_verification`

### Pesan sementara dan widget

`edit_ephemeral_message_text`, `edit_ephemeral_message_caption`,
`edit_ephemeral_message_media`, `edit_ephemeral_message_reply_markup`,
`delete_ephemeral_message`, `send_live_photo`, `send_checklist`,
`edit_message_checklist`, `send_message_draft`, `send_rich_message`,
`send_rich_message_draft`, `send_widget`, `send_shared_widget`,
`edit_message_widget_data`, `edit_shared_widget_data`, `stop_poll`

### Profil, pengaturan, dan bot terkelola

`set_my_profile_photo`, `remove_my_profile_photo`, `set_my_settings`,
`set_user_emoji_status`, `get_my_name`, `set_my_name`, `get_my_description`,
`set_my_description`, `get_my_short_description`, `set_my_short_description`,
`get_my_default_administrator_rights`, `set_my_default_administrator_rights`,
`get_managed_bot_token`, `replace_managed_bot_token`,
`get_managed_bot_access_settings`, `set_managed_bot_access_settings`

### Saran kiriman dan media berbayar

`approve_suggested_post`, `decline_suggested_post`, `send_paid_media`,
`delete_message_reaction`, `delete_all_message_reactions`

## Batasan versi pertama

- Hanya mode polling dan webhook manual; belum ada scene, session, atau
  penyimpanan state otomatis.
- Handler berjalan berurutan pada satu proses. Untuk pekerjaan berat, gunakan
  `async fn` atau coroutine agar token run dilepas saat menunggu I/O.
- Nama method mengikuti gaya C+: `camelCase` Bot API dipetakan ke `snake_case`.
- Parameter opsional tidak divalidasi oleh modul; kesalahan nama atau tipe
  parameter diteruskan ke Telegram dan muncul sebagai `last_error`.
