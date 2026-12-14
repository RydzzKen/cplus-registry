# Tests for the telegraf module. Run from this directory:
#   cplus test.cp
# Every Telegram request goes through a local stub transport, so the tests do
# not touch the network. The script exits non-zero (via division by zero) when
# a check fails.

import "./telegraf"

let failed = 0
let log = []
let reply = {"ok": true, "result": {"message_id": 100}}
let updates = nil

fn check(name, condition) {
  if condition {
    print("ok", name)
  } else {
    failed = failed + 1
    print("FAIL", name)
  }
}

fn transport(method, payload) {
  push(log, {"method": method, "payload": payload})
  if method == "getUpdates" {
    if updates != nil {
      let items = updates
      updates = nil
      return {"ok": true, "result": items}
    }
  }
  return reply
}

fn last() {
  return log[len(log) - 1]
}

fn reset() {
  log = []
  reply = {"ok": true, "result": {"message_id": 100}}
}

# --- opsi ---------------------------------------------------------------

let bot = telegraf.new("123:ABC", {"transport": transport})
check("default api_base", bot.options["api_base"] == "https://api.telegram.org")
check("default timeout", bot.options["timeout"] == 35)
check("default poll_timeout", bot.options["poll_timeout"] == 25)
check("default secret", bot.options["secret_token"] == nil)

let trimmed = telegraf.new("1:T", {"api_base": "https://contoh.test///", "transport": transport})
check("api_base trailing slash", trimmed.options["api_base"] == "https://contoh.test")

let minimal = telegraf.new("2:T")
check("options optional", minimal.options["transport"] == nil)

# --- validasi -----------------------------------------------------------

fn expect_error(name, body) {
  let caught = false
  try {
    body()
  } catch e {
    caught = true
  }
  check(name, caught)
}

expect_error("token kosong ditolak", fn() { telegraf.new("") })
expect_error("token bukan string", fn() { telegraf.new(1) })
expect_error("transport bukan fungsi", fn() { telegraf.new("1:T", {"transport": 1}) })
expect_error("secret bukan string", fn() { telegraf.new("1:T", {"secret_token": 1}) })
expect_error("api_base kosong", fn() { telegraf.new("1:T", {"api_base": ""}) })
expect_error("timeout negatif", fn() { telegraf.new("1:T", {"timeout": 0}) })
expect_error("poll_timeout negatif", fn() { telegraf.new("1:T", {"poll_timeout": -1}) })
expect_error("payload bukan dictionary", fn() { telegraf.call(bot, "getMe", 1) })
expect_error("method kosong", fn() { telegraf.call(bot, "") })
expect_error("method bukan string", fn() { telegraf.call(bot, 1) })
expect_error("target salah", fn() { telegraf.call(1, "getMe") })
expect_error("pattern regex salah", fn() { bot.hears("(", fn(ctx) {}) })
expect_error("handler bukan fungsi", fn() { bot.command("x", 1) })
expect_error("event kosong", fn() { bot.on("", fn(ctx) {}) })

# --- balasan transport --------------------------------------------------

reset()
check("getMe result", telegraf.get_me(bot)["message_id"] == 100)
check("getMe method", last()["method"] == "getMe")
check("getMe payload kosong", len(keys(last()["payload"])) == 0)

reply = {"ok": false, "error_code": 403, "description": "Forbidden: bot was blocked"}
check("ok false -> nil", telegraf.send_message(bot, 1, "x") == nil)
check("last_error terisi", bot.last_error() == "Forbidden: bot was blocked")
check("last_error_code", bot.last_error_code() == 403)

reply = {"ok": false}
check("gagal tanpa deskripsi", telegraf.get_me(bot) == nil)
check("deskripsi default", bot.last_error() == "Telegram request failed")
check("kode kembali nol", bot.last_error_code() == 0)

reply = "bukan dictionary"
check("respons invalid", telegraf.get_me(bot) == nil)
check("pesan respons invalid", bot.last_error() == "invalid Telegram response")

reply = {"ok": true, "result": true}
let failing = telegraf.new("3:T", {"transport": fn(method, payload) { error("jaringan mati") }})
check("transport error -> nil", telegraf.get_me(failing) == nil)
check("transport error pesan", failing.last_error() == "transport failed: jaringan mati")

# --- pembungkus API -----------------------------------------------------

reset()
telegraf.send_message(bot, 42, "halo", {"parse_mode": "HTML", "kosong": nil})
check("sendMessage method", last()["method"] == "sendMessage")
check("sendMessage chat", last()["payload"]["chat_id"] == 42)
check("sendMessage text", last()["payload"]["text"] == "halo")
check("sendMessage extra", last()["payload"]["parse_mode"] == "HTML")
check("nil tidak dikirim", last()["payload"]["kosong"] == nil)

telegraf.forward_message(bot, 1, 2, 3)
check("forwardMessage", last()["method"] == "forwardMessage" and last()["payload"]["from_chat_id"] == 2)

telegraf.copy_message(bot, 1, 2, 3, {"caption": "salin"})
check("copyMessage", last()["method"] == "copyMessage" and last()["payload"]["caption"] == "salin")

telegraf.send_photo(bot, 1, {"file": "foto.png", "filename": "a.png"}, {"caption": "meong"})
check("sendPhoto file spec", last()["payload"]["photo"]["file"] == "foto.png")
check("sendPhoto caption", last()["payload"]["caption"] == "meong")

telegraf.send_media_group(bot, 1, [{"type": "photo", "media": "x"}])
check("sendMediaGroup", last()["method"] == "sendMediaGroup")

telegraf.send_poll(bot, 1, "pilih", ["a", "b"], {"is_anonymous": false})
check("sendPoll opsi", last()["payload"]["options"][1] == "b")
check("sendPoll extra", last()["payload"]["is_anonymous"] == false)

telegraf.send_location(bot, 1, -6.2, 106.8)
check("sendLocation", last()["payload"]["latitude"] == -6.2)

telegraf.edit_message_text(bot, 1, 2, "baru")
check("editMessageText", last()["method"] == "editMessageText" and last()["payload"]["message_id"] == 2)

telegraf.delete_messages(bot, 1, [2, 3])
check("deleteMessages", last()["payload"]["message_ids"][1] == 3)

telegraf.ban_chat_member(bot, 1, 9, {"until_date": 123})
check("banChatMember", last()["payload"]["until_date"] == 123)

telegraf.create_chat_invite_link(bot, 1, {"name": "undangan"})
check("createChatInviteLink", last()["payload"]["name"] == "undangan")

telegraf.get_chat(bot, 1)
check("getChat", last()["method"] == "getChat")

telegraf.pin_chat_message(bot, 1, 2, {"disable_notification": true})
check("pinChatMessage", last()["payload"]["disable_notification"] == true)

telegraf.get_user_profile_photos(bot, 7, {"limit": 3})
check("getUserProfilePhotos", last()["payload"]["limit"] == 3)

telegraf.answer_callback_query(bot, "cb", {"text": "ok", "show_alert": true})
check("answerCallbackQuery", last()["payload"]["callback_query_id"] == "cb")

telegraf.set_my_commands(bot, [{"command": "start", "description": "mulai"}])
check("setMyCommands", last()["payload"]["commands"][0]["command"] == "start")

telegraf.send_invoice(bot, 1, "judul", "deskripsi", "payload", "IDR", [{"label": "x", "amount": 10}])
check("sendInvoice", last()["method"] == "sendInvoice" and last()["payload"]["currency"] == "IDR")

telegraf.get_business_account_star_balance(bot, "bc")
check("business star balance", last()["payload"]["business_connection_id"] == "bc")

telegraf.post_story(bot, "bc", {"type": "photo", "photo": "x"}, 86400, {"caption": "c"})
check("postStory", last()["payload"]["active_period"] == 86400)

telegraf.send_widget(bot, 1, "<b>hai</b>", {"width": 320})
check("sendWidget", last()["payload"]["html"] == "<b>hai</b>")

telegraf.set_my_settings(bot, {"supports_inline_queries": true})
check("setMySettings", last()["payload"]["supports_inline_queries"] == true)

telegraf.delete_all_message_reactions(bot, 1, {"user_id": 2})
check("deleteAllMessageReactions", last()["payload"]["user_id"] == 2)

telegraf.edit_ephemeral_message_text(bot, 1, 2, 3, "teks", {"parse_mode": "HTML"})
check("editEphemeralMessageText", last()["payload"]["receiver_user_id"] == 2)

telegraf.get_chat_share_theme_backdrops(bot, 5, 10)
check("getChatShareThemeBackdrops", last()["payload"]["limit"] == 10)

telegraf.set_user_emoji_status(bot, 5, {"emoji_status_custom_emoji_id": "x"})
check("setUserEmojiStatus", last()["payload"]["user_id"] == 5)

telegraf.set_sticker_set_thumbnail(bot, "set", 5, nil, "static")
check("setStickerSetThumbnail format", last()["payload"]["format"] == "static")
check("thumbnail nil dihilangkan", last()["payload"]["thumbnail"] == nil)

telegraf.set_webhook(bot, "https://contoh.test/hook")
check("setWebhook", last()["payload"]["url"] == "https://contoh.test/hook")
check("setWebhook tanpa secret", last()["payload"]["secret_token"] == nil)

let secret_bot = telegraf.new("4:S", {"transport": transport, "secret_token": "rahasia"})
reset()
telegraf.set_webhook(secret_bot, "https://contoh.test/hook")
check("setWebhook secret otomatis", last()["payload"]["secret_token"] == "rahasia")

check("file_url", telegraf.file_url(bot, "documents/a.pdf") == "https://api.telegram.org/file/bot123:ABC/documents/a.pdf")

# --- context dan dispatch ----------------------------------------------

reset()
let seen = []
fn use_handler(ctx) {
  push(seen, "use")
}
bot.use(use_handler)
bot.command("start", fn(ctx) {
  push(seen, "command")
  if ctx.update["update_id"] == 5 {
    check("ctx.command", ctx.command == "start")
    check("ctx.args", ctx.args == "halo dunia")
    check("ctx.chat_id", ctx.chat_id == 42)
    check("ctx.user_id", ctx.user_id == 7)
  }
  ctx.reply("mulai", {"disable_notification": true})
  ctx.typing()
})
bot.hears("^ping", fn(ctx) {
  push(seen, "hears")
  check("ctx.match", ctx.match.text == "ping")
})
bot.on("message", fn(ctx) {
  push(seen, "message")
  if ctx.update["update_id"] == 5 {
    check("ctx.text", ctx.text == "/start halo dunia")
  }
})
let handled = bot.handle_update({
  "update_id": 5,
  "message": {"message_id": 3, "text": "/start halo dunia", "chat": {"id": 42}, "from": {"id": 7}}
})
check("semua handler berjalan", len(seen) == 3 and seen[0] == "use" and seen[1] == "command" and seen[2] == "message")
check("jumlah handler cocok", handled == 3)
check("reply method", log[0]["method"] == "sendMessage")
check("reply text", log[0]["payload"]["text"] == "mulai")
check("reply extra", log[0]["payload"]["disable_notification"] == true)
check("typing method", log[1]["method"] == "sendChatAction")

# Handler mengembalikan false menghentikan rantai.
reset()
let stops = []
bot.command("stop", fn(ctx) {
  push(stops, "first")
  return false
})
bot.command("stop", fn(ctx) { push(stops, "second") })
bot.handle_update({"update_id": 6, "message": {"message_id": 4, "text": "/stop", "chat": {"id": 1}}})
check("false menghentikan handler", len(stops) == 1)

# Command dengan nama bot dan callback.
reset()
let callback_done = false
bot.action("^yes$", fn(ctx) {
  callback_done = true
  check("ctx.data", ctx.data == "yes")
  check("callback id", ctx.callback_query_id == "cb1")
  check("ctx.from", ctx.from["id"] == 5)
  check("ctx.chat dari callback", ctx.chat_id == 8)
  ctx.answer("diterima", {"show_alert": true})
})
bot.handle_update({
  "update_id": 7,
  "callback_query": {"id": "cb1", "data": "yes", "from": {"id": 5},
                     "message": {"message_id": 2, "chat": {"id": 8}}}
})
check("action berjalan", callback_done)
check("answer method", last()["method"] == "answerCallbackQuery")
check("answer extra", last()["payload"]["show_alert"] == true)

reset()
let inline_done = false
bot.on("inline_query", fn(ctx) {
  inline_done = true
  check("inline text", ctx.text == "kucing")
  ctx.answer_inline([{"type": "article", "id": "1", "title": "x"}], {"cache_time": 1})
})
bot.handle_update({"update_id": 8, "inline_query": {"id": "iq1", "query": "kucing", "from": {"id": 3}}})
check("inline handler berjalan", inline_done)
check("answerInlineQuery", last()["method"] == "answerInlineQuery")
check("inline cache_time", last()["payload"]["cache_time"] == 1)

# Method context lain.
reset()
bot.on("message", fn(ctx) {
  if ctx.update["update_id"] != 9 { return }
  ctx.edit("baru", {"parse_mode": "HTML"})
  ctx.edit_caption("ket")
  ctx.edit_markup({"inline_keyboard": []})
  ctx.delete()
  ctx.react([{"type": "emoji", "emoji": "👍"}])
  ctx.pin({"disable_notification": true})
  ctx.stop_poll()
  ctx.get_chat()
})
bot.handle_update({"update_id": 9, "message": {"message_id": 10, "text": "x", "chat": {"id": 1}}})
check("ctx.edit", log[0]["method"] == "editMessageText")
check("ctx.edit_caption", log[1]["method"] == "editMessageCaption")
check("ctx.edit_markup", log[2]["method"] == "editMessageReplyMarkup")
check("ctx.delete", log[3]["method"] == "deleteMessage")
check("ctx.react", log[4]["method"] == "setMessageReaction")
check("ctx.pin", log[5]["method"] == "pinChatMessage")
check("ctx.stop_poll", log[6]["method"] == "stopPoll")
check("ctx.get_chat", log[7]["method"] == "getChat")

# Error handler.
reset()
let caught = ""
bot.on_error(fn(message) { caught = message })
bot.on("message", fn(ctx) { if ctx.update["update_id"] == 10 { error("ledakan") } })
bot.handle_update({"update_id": 10, "message": {"message_id": 11, "text": "x", "chat": {"id": 1}}})
check("error handler dipanggil", caught == "handler failed: ledakan")
check("last_error dari handler", bot.last_error() == "handler failed: ledakan")

# --- polling ------------------------------------------------------------

reset()
updates = [
  {"update_id": 20, "message": {"message_id": 12, "text": "/start", "chat": {"id": 1}}},
  {"update_id": 21, "message": {"message_id": 13, "text": "ping", "chat": {"id": 1}}}
]
let polled = bot.poll(0)
check("poll mengembalikan jumlah", polled == 2)
check("offset diperbarui", bot.offset() == 22)
check("getUpdates offset", log[0]["payload"]["offset"] == 0)
check("getUpdates timeout", log[0]["payload"]["timeout"] == 0)

updates = nil
let once_bot = telegraf.new("5:T", {"transport": transport, "poll_timeout": 0, "retry_delay": 0})
check("start once", once_bot.start({"once": true, "timeout": 0}) == true)
check("start once berhenti", once_bot.stop() == true)

# --- webhook ------------------------------------------------------------

reset()
let hook = telegraf.new("6:T", {"transport": transport, "secret_token": "rahasia"})
let hook_seen = false
hook.command("halo", fn(ctx) {
  hook_seen = true
  check("webhook args", ctx.args == "dunia")
})
check("secret salah ditolak", hook.handle_webhook({"X-Telegram-Bot-Api-Secret-Token": "salah"}, "{}") == false)
check("secret salah pesan", hook.last_error() == "webhook secret mismatch")
let body = "{\"update_id\": 30, \"message\": {\"message_id\": 20, \"text\": \"/halo dunia\", \"chat\": {\"id\": 1}}}"
check("secret benar diterima", hook.handle_webhook({"x-telegram-bot-api-secret-token": "rahasia"}, body) == true)
check("webhook handler berjalan", hook_seen)
check("body invalid ditolak", hook.handle_webhook({"x-telegram-bot-api-secret-token": "rahasia"}, "bukan json") == false)
check("body invalid pesan", hook.last_error() == "invalid webhook body: json.parse() received invalid JSON")
check("body array ditolak", telegraf.handle_webhook(hook, {"x-telegram-bot-api-secret-token": "rahasia"}, "[]") == false)
check("body array pesan", hook.last_error() == "invalid webhook body: expected a JSON object")

let open_bot = telegraf.new("7:T", {"transport": transport})
check("webhook tanpa secret", open_bot.handle_webhook({}, body) == true)

if failed > 0 {
  print("telegraf tests: FAILED", failed)
  1 / 0
}
print("telegraf tests: ok")
