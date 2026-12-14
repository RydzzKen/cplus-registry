# telegraf - kerangka bot Telegram dan pembungkus Bot API untuk C+.
#
#   import "telegraf"
#
#   let bot = telegraf.new("TOKEN")
#   bot.command("start", fn(ctx) {
#     ctx.reply("Halo!")
#   })
#   bot.on("message", fn(ctx) {
#     if ctx.text == "ping" { ctx.reply("pong") }
#   })
#   bot.start()
#
# Pembungkus API menerima objek bot (atau token string) sebagai argumen
# pertama. Parameter wajib diberikan posisional; parameter opsional lain
# lewat dictionary `extra`. Method apa pun juga bisa dipanggil lewat
# `bot.call("methodName", payload)` atau `telegraf.call(bot, "methodName", payload)`.
#
# Berkas yang diunggah memakai bentuk {"file": "path", "filename": "...",
# "content_type": "..."} sebagai nilai parameter. Bila payload berisi bentuk
# itu, modul menyusun body multipart/form-data; selain itu body dikirim JSON.
#
# Handler menerima objek context `ctx` dengan field update/message/chat/from/
# text/data/command/args/match dan method reply/send/edit/delete/answer/typing/
# send_photo/send_document/send_location/send_contact/send_poll/answer_inline/
# call. Handler berjalan berurutan; mengembalikan `false` menghentikan handler
# berikutnya.

import "http"
import "json"
import "fs"
import "crypto"
import "time"
import "regex"

# ---------- utilitas ----------

fn _index_of(s, sub) {
  if len(sub) == 0 { return 0 }
  let i = 0
  while i + len(sub) <= len(s) {
    if substr(s, i, len(sub)) == sub { return i }
    i = i + 1
  }
  return -1
}

fn _lower(s) {
  let up = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
  let lo = "abcdefghijklmnopqrstuvwxyz"
  let out = ""
  let i = 0
  while i < len(s) {
    let at = _index_of(up, substr(s, i, 1))
    if at >= 0 {
      out = out + substr(lo, at, 1)
    } else {
      out = out + substr(s, i, 1)
    }
    i = i + 1
  }
  return out
}

fn _trim(s) {
  let start = 0
  let end = len(s)
  while start < end {
    let ch = substr(s, start, 1)
    if ch == " " or ch == "\t" or ch == "\r" or ch == "\n" {
      start = start + 1
    } else {
      break
    }
  }
  while end > start {
    let ch = substr(s, end - 1, 1)
    if ch == " " or ch == "\t" or ch == "\r" or ch == "\n" {
      end = end - 1
    } else {
      break
    }
  }
  return substr(s, start, end - start)
}

fn _basename(path) {
  let i = len(path) - 1
  while i >= 0 {
    if substr(path, i, 1) == "/" { break }
    i = i - 1
  }
  return substr(path, i + 1, len(path) - i - 1)
}

fn _is_number(value) {
  let kind = type(value)
  return kind == "number" or kind == "float"
}

# Buang awalan "Error line N: " dari error bersarang supaya pesan publik
# tidak membocorkan nomor baris internal modul.
fn _clean_error(value) {
  let s = str(value)
  let prefix = "Error line "
  if len(s) > len(prefix) and substr(s, 0, len(prefix)) == prefix {
    let i = len(prefix)
    while i < len(s) and _index_of("0123456789", substr(s, i, 1)) >= 0 {
      i = i + 1
    }
    if i > len(prefix) and substr(s, i, 2) == ": " {
      return substr(s, i + 2, len(s) - i - 2)
    }
  }
  return s
}

fn _need_string(name, value) {
  if type(value) != "string" {
    error("telegraf: " + name + " must be a string")
  }
}

fn _need_dict(name, value) {
  if type(value) != "dictionary" {
    error("telegraf: " + name + " must be a dictionary")
  }
}

fn _need_positive(name, value) {
  if not _is_number(value) or value <= 0 {
    error("telegraf: " + name + " must be a positive number")
  }
}

fn _need_non_negative(name, value) {
  if not _is_number(value) or value < 0 {
    error("telegraf: " + name + " must be a non-negative number")
  }
}

fn _merge(base, extra) {
  if extra == nil { return base }
  _need_dict("options", extra)
  let ks = keys(extra)
  let i = 0
  while i < len(ks) {
    base[ks[i]] = extra[ks[i]]
    i = i + 1
  }
  return base
}

# Salin pasangan [key, value] yang tidak nil, lalu gabungkan `extra`.
fn _params(pairs, extra = nil) {
  let out = {}
  let i = 0
  while i < len(pairs) {
    let key = pairs[i][0]
    let value = pairs[i][1]
    if value != nil { out[key] = value }
    i = i + 1
  }
  if extra != nil {
    _need_dict("extra", extra)
    let ks = keys(extra)
    i = 0
    while i < len(ks) {
      let key = ks[i]
      if extra[key] != nil { out[key] = extra[key] }
      i = i + 1
    }
  }
  return out
}

# ---------- opsi bot ----------

fn _options(user) {
  let out = {
    "api_base": "https://api.telegram.org",
    "timeout": 35,
    "poll_timeout": 25,
    "retry_delay": 1,
    "secret_token": nil,
    "transport": nil
  }
  if user != nil { _merge(out, user) }
  _need_string("api_base", out["api_base"])
  if len(out["api_base"]) == 0 { error("telegraf: api_base must not be empty") }
  while len(out["api_base"]) > 1 and substr(out["api_base"], len(out["api_base"]) - 1, 1) == "/" {
    out["api_base"] = substr(out["api_base"], 0, len(out["api_base"]) - 1)
  }
  _need_positive("timeout", out["timeout"])
  _need_non_negative("poll_timeout", out["poll_timeout"])
  _need_non_negative("retry_delay", out["retry_delay"])
  if out["transport"] != nil and type(out["transport"]) != "function" {
    error("telegraf: transport must be a function")
  }
  if out["secret_token"] != nil {
    _need_string("secret_token", out["secret_token"])
  }
  return out
}

fn _new_state(token, options) {
  _need_string("token", token)
  if len(token) == 0 { error("telegraf: token must not be empty") }
  let opts = _options(options)
  return {
    "token": token,
    "options": opts,
    "handlers": [],
    "error_handler": nil,
    "running": false,
    "offset": 0,
    "last_error": "",
    "last_error_code": 0,
    "me": nil
  }
}

fn _state_of(target) {
  if type(target) == "dictionary" and target["_telegraf"] == true {
    return target["state"]
  }
  if type(target) == "string" {
    return _new_state(target, nil)
  }
  error("telegraf: expected a bot object or token string")
}

# ---------- HTTP dan multipart ----------

fn _endpoint(state, method) {
  return state["options"]["api_base"] + "/bot" + state["token"] + "/" + method
}

fn _file_spec(value) {
  return type(value) == "dictionary" and type(value["file"]) == "string"
}

fn _has_file(payload) {
  let ks = keys(payload)
  let i = 0
  while i < len(ks) {
    if _file_spec(payload[ks[i]]) { return true }
    i = i + 1
  }
  return false
}

fn _array_has_file(items) {
  let i = 0
  while i < len(items) {
    if _file_spec(items[i]) { return true }
    i = i + 1
  }
  return false
}

fn _field_text(value) {
  let kind = type(value)
  if kind == "string" { return value }
  if kind == "boolean" {
    if value { return "true" }
    return "false"
  }
  if kind == "number" or kind == "float" { return str(value) }
  return json.stringify(value)
}

fn _header_safe(value) {
  let out = ""
  let i = 0
  while i < len(value) {
    let ch = substr(value, i, 1)
    if ch == "\"" or ch == "\r" or ch == "\n" {
      out = out + "_"
    } else {
      out = out + ch
    }
    i = i + 1
  }
  return out
}

fn _content_type(filename) {
  let i = len(filename) - 1
  while i >= 0 {
    if substr(filename, i, 1) == "." { break }
    if substr(filename, i, 1) == "/" { return "application/octet-stream" }
    i = i - 1
  }
  let ext = _lower(substr(filename, i + 1, len(filename) - i - 1))
  if ext == "jpg" or ext == "jpeg" { return "image/jpeg" }
  if ext == "png" { return "image/png" }
  if ext == "gif" { return "image/gif" }
  if ext == "webp" { return "image/webp" }
  if ext == "pdf" { return "application/pdf" }
  if ext == "mp4" { return "video/mp4" }
  if ext == "mp3" { return "audio/mpeg" }
  if ext == "ogg" or ext == "oga" { return "audio/ogg" }
  if ext == "webm" { return "video/webm" }
  return "application/octet-stream"
}

fn _multipart(payload, boundary) {
  let body = ""
  let ks = keys(payload)
  let i = 0
  while i < len(ks) {
    let key = ks[i]
    let value = payload[key]
    if value != nil {
      if _file_spec(value) {
        let filename = value["filename"]
        if filename == nil { filename = _basename(value["file"]) }
        _need_string("file filename", filename)
        let content_type = value["content_type"]
        if content_type == nil { content_type = _content_type(filename) }
        let data = fs.read(value["file"])
        body = body + "--" + boundary + "\r\n"
        let disposition = "Content-Disposition: form-data; name=\"" + _header_safe(key) + "\""
        disposition = disposition + "; filename=\"" + _header_safe(filename) + "\"\r\n"
        body = body + disposition
        body = body + "Content-Type: " + content_type + "\r\n\r\n"
        body = body + data + "\r\n"
      } else if type(value) == "array" and _array_has_file(value) {
        error("telegraf: file uploads inside arrays are not supported")
      } else {
        body = body + "--" + boundary + "\r\n"
        body = body + "Content-Disposition: form-data; name=\"" + _header_safe(key) + "\"\r\n\r\n"
        body = body + _field_text(value) + "\r\n"
      }
    }
    i = i + 1
  }
  return body + "--" + boundary + "--\r\n"
}

fn _handle_reply(state, reply) {
  if type(reply) != "dictionary" {
    state["last_error"] = "invalid Telegram response"
    state["last_error_code"] = 0
    return nil
  }
  if reply["ok"] == true {
    state["last_error"] = ""
    state["last_error_code"] = 0
    return reply["result"]
  }
  let description = reply["description"]
  if description == nil or type(description) != "string" {
    description = "Telegram request failed"
  }
  state["last_error"] = description
  state["last_error_code"] = 0
  let code = reply["error_code"]
  if type(code) == "number" { state["last_error_code"] = code }
  return nil
}

fn _bot_call(state, method, payload = nil, options = nil) {
  if type(method) != "string" or len(method) == 0 {
    error("telegraf: method must be a non-empty string")
  }
  let data = payload
  if data == nil { data = {} }
  _need_dict("payload", data)
  let call_options = options
  if call_options != nil { _need_dict("options", call_options) }

  let transport = state["options"]["transport"]
  if transport != nil {
    let reply = nil
    try {
      reply = transport(method, data)
    } catch e {
      state["last_error"] = "transport failed: " + _clean_error(e)
      state["last_error_code"] = 0
      return nil
    }
    return _handle_reply(state, reply)
  }

  let timeout = state["options"]["timeout"]
  if call_options != nil and call_options["timeout"] != nil {
    timeout = call_options["timeout"]
    _need_positive("timeout", timeout)
  }
  let url = _endpoint(state, method)
  let response = nil
  try {
    if _has_file(data) {
      let boundary = "----cplus" + crypto.random_hex(16)
      let body = _multipart(data, boundary)
      response = http.request("POST", url, {
        "headers": {"Content-Type": "multipart/form-data; boundary=" + boundary},
        "body": body,
        "timeout": timeout
      })
    } else {
      response = http.post_json(url, json.stringify(data), {"timeout": timeout})
    }
  } catch e {
    state["last_error"] = "request failed: " + _clean_error(e)
    state["last_error_code"] = 0
    return nil
  }
  if response == nil {
    state["last_error"] = "request failed: " + http.error()
    state["last_error_code"] = 0
    return nil
  }
  let doc = nil
  try {
    doc = json.parse(response.text)
  } catch e {
    state["last_error"] = "invalid response (HTTP " + str(response.status_code) + ")"
    state["last_error_code"] = response.status_code
    return nil
  }
  return _handle_reply(state, doc)
}

# ---------- context ----------

fn _message_of(update) {
  let keys_msg = ["message", "edited_message", "channel_post", "edited_channel_post"]
  let i = 0
  while i < len(keys_msg) {
    if update[keys_msg[i]] != nil { return update[keys_msg[i]] }
    i = i + 1
  }
  return nil
}

fn _send_to(state, chat_id, text, extra = nil) {
  return _bot_call(state, "sendMessage", _params([
    ["chat_id", chat_id],
    ["text", text]
  ], extra))
}

fn _send_file(state, method, chat_id, field, value, extra = nil) {
  let pairs = [["chat_id", chat_id]]
  push(pairs, [field, value])
  return _bot_call(state, method, _params(pairs, extra))
}

fn _edit_text(state, chat_id, message_id, text, extra = nil) {
  return _bot_call(state, "editMessageText", _params([
    ["chat_id", chat_id],
    ["message_id", message_id],
    ["text", text]
  ], extra))
}

fn _delete_message(state, chat_id, message_id) {
  return _bot_call(state, "deleteMessage", {
    "chat_id": chat_id,
    "message_id": message_id
  })
}

fn _answer_callback(state, callback_query_id, text = nil, extra = nil) {
  return _bot_call(state, "answerCallbackQuery", _params([
    ["callback_query_id", callback_query_id],
    ["text", text]
  ], extra))
}

fn _chat_action(state, chat_id, action) {
  return _bot_call(state, "sendChatAction", {
    "chat_id": chat_id,
    "action": action
  })
}

fn _answer_inline(state, inline_query_id, results, extra = nil) {
  return _bot_call(state, "answerInlineQuery", _params([
    ["inline_query_id", inline_query_id],
    ["results", results]
  ], extra))
}

fn _context(state, update) {
  let msg = _message_of(update)
  let callback = update["callback_query"]
  let inline = update["inline_query"]
  if msg == nil and type(callback) == "dictionary" { msg = callback["message"] }

  let from = nil
  if type(msg) == "dictionary" { from = msg["from"] }
  if from == nil and type(callback) == "dictionary" { from = callback["from"] }
  if from == nil and type(inline) == "dictionary" { from = inline["from"] }

  let chat = nil
  if type(msg) == "dictionary" { chat = msg["chat"] }
  let text = nil
  if type(msg) == "dictionary" { text = msg["text"] }
  if text == nil and type(inline) == "dictionary" { text = inline["query"] }

  let data = nil
  if type(callback) == "dictionary" { data = callback["data"] }
  let chat_id = nil
  if type(chat) == "dictionary" { chat_id = chat["id"] }
  let user_id = nil
  if type(from) == "dictionary" { user_id = from["id"] }
  let message_id = nil
  if type(msg) == "dictionary" { message_id = msg["id"] }
  let callback_id = nil
  if type(callback) == "dictionary" { callback_id = callback["id"] }
  let inline_id = nil
  if type(inline) == "dictionary" { inline_id = inline["id"] }
  let inline_message_id = nil
  if type(callback) == "dictionary" { inline_message_id = callback["inline_message_id"] }

  return {
    "update": update,
    "message": msg,
    "callback_query": callback,
    "inline_query": inline,
    "chat": chat,
    "from": from,
    "text": text,
    "data": data,
    "chat_id": chat_id,
    "user_id": user_id,
    "message_id": message_id,
    "callback_query_id": callback_id,
    "inline_query_id": inline_id,
    "inline_message_id": inline_message_id,
    "command": nil,
    "args": nil,
    "match": nil,
    "call": fn(method, payload = nil, options = nil) {
      return _bot_call(state, method, payload, options)
    },
    "send": fn(text, extra = nil) {
      return _send_to(state, chat_id, text, extra)
    },
    "reply": fn(text, extra = nil) {
      return _send_to(state, chat_id, text, extra)
    },
    "edit": fn(text, extra = nil) {
      let payload = _params([
        ["chat_id", chat_id],
        ["message_id", message_id],
        ["inline_message_id", inline_message_id],
        ["text", text]
      ], extra)
      return _bot_call(state, "editMessageText", payload)
    },
    "delete": fn() {
      return _delete_message(state, chat_id, message_id)
    },
    "answer": fn(text = nil, extra = nil) {
      return _answer_callback(state, callback_id, text, extra)
    },
    "typing": fn(action = "typing") {
      return _chat_action(state, chat_id, action)
    },
    "send_photo": fn(photo, extra = nil) {
      return _send_file(state, "sendPhoto", chat_id, "photo", photo, extra)
    },
    "send_document": fn(document, extra = nil) {
      return _send_file(state, "sendDocument", chat_id, "document", document, extra)
    },
    "send_location": fn(latitude, longitude, extra = nil) {
      return _bot_call(state, "sendLocation", _params([
        ["chat_id", chat_id],
        ["latitude", latitude],
        ["longitude", longitude]
      ], extra))
    },
    "send_contact": fn(phone_number, first_name, extra = nil) {
      return _bot_call(state, "sendContact", _params([
        ["chat_id", chat_id],
        ["phone_number", phone_number],
        ["first_name", first_name]
      ], extra))
    },
    "send_poll": fn(question, options, extra = nil) {
      return _bot_call(state, "sendPoll", _params([
        ["chat_id", chat_id],
        ["question", question],
        ["options", options]
      ], extra))
    },
    "react": fn(reaction, extra = nil) {
      return _bot_call(state, "setMessageReaction", _params([
        ["chat_id", chat_id],
        ["message_id", message_id],
        ["reaction", reaction]
      ], extra))
    },
    "pin": fn(extra = nil) {
      return _bot_call(state, "pinChatMessage", _params([
        ["chat_id", chat_id],
        ["message_id", message_id]
      ], extra))
    },
    "edit_caption": fn(caption, extra = nil) {
      return _bot_call(state, "editMessageCaption", _params([
        ["chat_id", chat_id],
        ["message_id", message_id],
        ["inline_message_id", inline_message_id],
        ["caption", caption]
      ], extra))
    },
    "edit_markup": fn(reply_markup, extra = nil) {
      return _bot_call(state, "editMessageReplyMarkup", _params([
        ["chat_id", chat_id],
        ["message_id", message_id],
        ["inline_message_id", inline_message_id],
        ["reply_markup", reply_markup]
      ], extra))
    },
    "stop_poll": fn(extra = nil) {
      return _bot_call(state, "stopPoll", _params([
        ["chat_id", chat_id],
        ["message_id", message_id]
      ], extra))
    },
    "get_chat": fn() {
      return _bot_call(state, "getChat", {"chat_id": chat_id})
    },
    "answer_inline": fn(results, extra = nil) {
      return _answer_inline(state, inline_id, results, extra)
    }
  }
}

# ---------- dispatch ----------

fn _register(state, kind, value, handler) {
  if type(handler) != "function" {
    error("telegraf: handler must be a function")
  }
  push(state["handlers"], {"kind": kind, "value": value, "handler": handler})
  return true
}

fn _on(state, event, handler) {
  _need_string("event", event)
  if len(event) == 0 { error("telegraf: event must not be empty") }
  return _register(state, "event", event, handler)
}

fn _command(state, name, handler) {
  _need_string("command", name)
  if substr(name, 0, 1) == "/" { name = substr(name, 1, len(name) - 1) }
  if len(name) == 0 { error("telegraf: command must not be empty") }
  return _register(state, "command", name, handler)
}

fn _need_pattern(name, pattern) {
  _need_string(name, pattern)
  try {
    regex.search(pattern, "")
  } catch e {
    error("telegraf: invalid " + name + ": " + _clean_error(e))
  }
}

fn _hears(state, pattern, handler) {
  _need_pattern("pattern", pattern)
  return _register(state, "hears", pattern, handler)
}

fn _action(state, pattern, handler) {
  _need_pattern("pattern", pattern)
  return _register(state, "action", pattern, handler)
}

fn _use(state, handler) {
  return _register(state, "use", nil, handler)
}

fn _on_error(state, handler) {
  if type(handler) != "function" {
    error("telegraf: error handler must be a function")
  }
  state["error_handler"] = handler
  return true
}

fn _parse_command(text) {
  if type(text) != "string" or len(text) == 0 { return nil }
  if substr(text, 0, 1) != "/" { return nil }
  let i = 1
  while i < len(text) {
    let ch = substr(text, i, 1)
    if ch == " " or ch == "\t" or ch == "\n" { break }
    i = i + 1
  }
  let head = substr(text, 1, i - 1)
  let at = _index_of(head, "@")
  if at >= 0 { head = substr(head, 0, at) }
  let j = i
  while j < len(text) {
    let ch = substr(text, j, 1)
    if ch != " " and ch != "\t" and ch != "\n" { break }
    j = j + 1
  }
  return {"name": head, "args": substr(text, j, len(text) - j)}
}

fn _report_handler_error(state, message) {
  state["last_error"] = message
  let handler = state["error_handler"]
  if handler != nil {
    try {
      handler(message)
    } catch e {
      state["last_error"] = message + "; error handler failed: " + _clean_error(e)
    }
  }
}

fn _handle_update(state, update) {
  _need_dict("update", update)
  let ctx = _context(state, update)
  let text = ctx["text"]
  let data = ctx["data"]
  let handlers = state["handlers"]
  let executed = 0
  let i = 0
  while i < len(handlers) {
    let entry = handlers[i]
    let kind = entry["kind"]
    let value = entry["value"]
    let run = false
    if kind == "use" {
      run = true
    } else if kind == "event" {
      run = value == "update" or update[value] != nil
    } else if kind == "command" {
      let parsed = _parse_command(text)
      if parsed != nil and parsed["name"] == value {
        run = true
        ctx["command"] = parsed["name"]
        ctx["args"] = parsed["args"]
      }
    } else if kind == "hears" {
      if type(text) == "string" {
        let matched = regex.search(value, text)
        if matched != nil {
          run = true
          ctx["match"] = matched
        }
      }
    } else if kind == "action" {
      if type(data) == "string" {
        let matched = regex.search(value, data)
        if matched != nil {
          run = true
          ctx["match"] = matched
        }
      }
    }
    if run {
      executed = executed + 1
      let result = nil
      try {
        result = entry["handler"](ctx)
      } catch e {
        _report_handler_error(state, "handler failed: " + _clean_error(e))
      }
      if result == false { break }
    }
    i = i + 1
  }
  return executed
}

fn _poll(state, timeout = nil) {
  let wait = timeout
  if wait == nil { wait = state["options"]["poll_timeout"] }
  _need_non_negative("timeout", wait)
  let payload = {"timeout": wait, "offset": state["offset"]}
  let allowed = state["options"]["allowed_updates"]
  if allowed != nil { payload["allowed_updates"] = allowed }
  let updates = _bot_call(state, "getUpdates", payload, {"timeout": wait + 15})
  if updates == nil { return nil }
  if type(updates) != "array" {
    state["last_error"] = "getUpdates returned a non-array result"
    return nil
  }
  let i = 0
  while i < len(updates) {
    let update = updates[i]
    if type(update) == "dictionary" {
      let id = update["update_id"]
      if type(id) == "number" and id >= state["offset"] {
        state["offset"] = id + 1
      }
      _handle_update(state, update)
    }
    i = i + 1
  }
  return len(updates)
}

fn _drop_pending(state) {
  let updates = _bot_call(state, "getUpdates", {"offset": -1, "limit": 1, "timeout": 0}, {"timeout": 10})
  if type(updates) == "array" and len(updates) > 0 {
    let id = updates[0]["update_id"]
    if type(id) == "number" { state["offset"] = id + 1 }
  }
}

fn _header_get(headers, name) {
  let ks = keys(headers)
  let i = 0
  while i < len(ks) {
    if _lower(ks[i]) == name { return headers[ks[i]] }
    i = i + 1
  }
  return nil
}

# Memproses satu request webhook: memeriksa secret token (bila diatur),
# lalu mengurai body JSON dan menjalankan handler. Mengembalikan true bila
# update diproses, false bila ditolak atau body bukan JSON objek.
fn _handle_webhook(state, headers, body) {
  _need_string("body", body)
  let secret = state["options"]["secret_token"]
  if secret != nil and len(secret) > 0 {
    let got = nil
    if type(headers) == "dictionary" {
      got = _header_get(headers, "x-telegram-bot-api-secret-token")
    }
    if got != secret {
      state["last_error"] = "webhook secret mismatch"
      state["last_error_code"] = 0
      return false
    }
  }
  let update = nil
  try {
    update = json.parse(body)
  } catch e {
    state["last_error"] = "invalid webhook body: " + _clean_error(e)
    state["last_error_code"] = 0
    return false
  }
  if type(update) != "dictionary" {
    state["last_error"] = "invalid webhook body: expected a JSON object"
    state["last_error_code"] = 0
    return false
  }
  _handle_update(state, update)
  return true
}

fn _start(state, options = nil) {
  let wait = state["options"]["poll_timeout"]
  let retry = state["options"]["retry_delay"]
  let once = false
  if options != nil {
    _need_dict("options", options)
    if options["timeout"] != nil {
      wait = options["timeout"]
      _need_non_negative("timeout", wait)
    }
    if options["retry_delay"] != nil {
      retry = options["retry_delay"]
      _need_non_negative("retry_delay", retry)
    }
    if options["once"] == true { once = true }
    if options["drop_pending"] == true { _drop_pending(state) }
  }
  state["running"] = true
  let attempts = 0
  while state["running"] {
    let count = _poll(state, wait)
    if count == nil {
      attempts = attempts + 1
      let delay = retry * attempts
      if delay > 30 { delay = 30 }
      if delay < 0.1 { delay = 0.1 }
      time.sleep(delay)
    } else {
      attempts = 0
    }
    if once { break }
  }
  state["running"] = false
  return true
}

# ---------- objek bot ----------

fn new(token, options = nil) {
  let state = _new_state(token, options)
  return {
    "_telegraf": true,
    "token": token,
    "options": state["options"],
    "state": state,
    "call": fn(method, payload = nil, options = nil) {
      return _bot_call(state, method, payload, options)
    },
    "on": fn(event, handler) {
      return _on(state, event, handler)
    },
    "command": fn(name, handler) {
      return _command(state, name, handler)
    },
    "hears": fn(pattern, handler) {
      return _hears(state, pattern, handler)
    },
    "action": fn(pattern, handler) {
      return _action(state, pattern, handler)
    },
    "use": fn(handler) {
      return _use(state, handler)
    },
    "on_error": fn(handler) {
      return _on_error(state, handler)
    },
    "handle_update": fn(update) {
      return _handle_update(state, update)
    },
    "handle_webhook": fn(headers, body) {
      return _handle_webhook(state, headers, body)
    },
    "me": fn() {
      return _bot_call(state, "getMe", {})
    },
    "get_updates": fn(extra = nil) {
      return _bot_call(state, "getUpdates", _params([], extra))
    },
    "set_webhook": fn(url, extra = nil) {
      return _set_webhook_state(state, url, extra)
    },
    "delete_webhook": fn(extra = nil) {
      return _bot_call(state, "deleteWebhook", _params([], extra))
    },
    "webhook_info": fn() {
      return _bot_call(state, "getWebhookInfo", {})
    },
    "poll": fn(timeout = nil) {
      return _poll(state, timeout)
    },
    "start": fn(options = nil) {
      return _start(state, options)
    },
    "launch": fn(options = nil) {
      return _start(state, options)
    },
    "stop": fn() {
      state["running"] = false
      return true
    },
    "last_error": fn() {
      return state["last_error"]
    },
    "last_error_code": fn() {
      return state["last_error_code"]
    },
    "offset": fn() {
      return state["offset"]
    }
  }
}

fn call(target, method, payload = nil, options = nil) {
  return _bot_call(_state_of(target), method, payload, options)
}

fn file_url(target, file_path) {
  let state = _state_of(target)
  _need_string("file_path", file_path)
  return state["options"]["api_base"] + "/file/bot" + state["token"] + "/" + file_path
}

fn last_error(target) {
  return _state_of(target)["last_error"]
}

# ---------- getting updates ----------

fn get_updates(target, extra = nil) {
  return _bot_call(_state_of(target), "getUpdates", _params([], extra))
}

fn set_webhook(target, url, extra = nil) {
  return _set_webhook_state(_state_of(target), url, extra)
}

fn _set_webhook_state(state, url, extra = nil) {
  let payload = _params([["url", url]], extra)
  let secret = state["options"]["secret_token"]
  if secret != nil and len(secret) > 0 and payload["secret_token"] == nil {
    payload["secret_token"] = secret
  }
  return _bot_call(state, "setWebhook", payload)
}

fn handle_webhook(target, headers, body) {
  return _handle_webhook(_state_of(target), headers, body)
}

fn delete_webhook(target, extra = nil) {
  return _bot_call(_state_of(target), "deleteWebhook", _params([], extra))
}

fn get_webhook_info(target) {
  return _bot_call(_state_of(target), "getWebhookInfo", {})
}

# ---------- bot ----------

fn get_me(target) {
  return _bot_call(_state_of(target), "getMe", {})
}

fn log_out(target) {
  return _bot_call(_state_of(target), "logOut", {})
}

fn close(target) {
  return _bot_call(_state_of(target), "close", {})
}

# ---------- pesan ----------

fn send_message(target, chat_id, text, extra = nil) {
  return _bot_call(_state_of(target), "sendMessage", _params([
    ["chat_id", chat_id], ["text", text]
  ], extra))
}

fn forward_message(target, chat_id, from_chat_id, message_id, extra = nil) {
  return _bot_call(_state_of(target), "forwardMessage", _params([
    ["chat_id", chat_id], ["from_chat_id", from_chat_id], ["message_id", message_id]
  ], extra))
}

fn forward_messages(target, chat_id, from_chat_id, message_ids, extra = nil) {
  return _bot_call(_state_of(target), "forwardMessages", _params([
    ["chat_id", chat_id], ["from_chat_id", from_chat_id], ["message_ids", message_ids]
  ], extra))
}

fn copy_message(target, chat_id, from_chat_id, message_id, extra = nil) {
  return _bot_call(_state_of(target), "copyMessage", _params([
    ["chat_id", chat_id], ["from_chat_id", from_chat_id], ["message_id", message_id]
  ], extra))
}

fn copy_messages(target, chat_id, from_chat_id, message_ids, extra = nil) {
  return _bot_call(_state_of(target), "copyMessages", _params([
    ["chat_id", chat_id], ["from_chat_id", from_chat_id], ["message_ids", message_ids]
  ], extra))
}

fn send_photo(target, chat_id, photo, extra = nil) {
  return _bot_call(_state_of(target), "sendPhoto", _params([
    ["chat_id", chat_id], ["photo", photo]
  ], extra))
}

fn send_audio(target, chat_id, audio, extra = nil) {
  return _bot_call(_state_of(target), "sendAudio", _params([
    ["chat_id", chat_id], ["audio", audio]
  ], extra))
}

fn send_document(target, chat_id, document, extra = nil) {
  return _bot_call(_state_of(target), "sendDocument", _params([
    ["chat_id", chat_id], ["document", document]
  ], extra))
}

fn send_video(target, chat_id, video, extra = nil) {
  return _bot_call(_state_of(target), "sendVideo", _params([
    ["chat_id", chat_id], ["video", video]
  ], extra))
}

fn send_animation(target, chat_id, animation, extra = nil) {
  return _bot_call(_state_of(target), "sendAnimation", _params([
    ["chat_id", chat_id], ["animation", animation]
  ], extra))
}

fn send_voice(target, chat_id, voice, extra = nil) {
  return _bot_call(_state_of(target), "sendVoice", _params([
    ["chat_id", chat_id], ["voice", voice]
  ], extra))
}

fn send_video_note(target, chat_id, video_note, extra = nil) {
  return _bot_call(_state_of(target), "sendVideoNote", _params([
    ["chat_id", chat_id], ["video_note", video_note]
  ], extra))
}

fn send_media_group(target, chat_id, media, extra = nil) {
  return _bot_call(_state_of(target), "sendMediaGroup", _params([
    ["chat_id", chat_id], ["media", media]
  ], extra))
}

fn send_location(target, chat_id, latitude, longitude, extra = nil) {
  return _bot_call(_state_of(target), "sendLocation", _params([
    ["chat_id", chat_id], ["latitude", latitude], ["longitude", longitude]
  ], extra))
}

fn edit_message_live_location(target, chat_id, message_id, latitude, longitude, extra = nil) {
  return _bot_call(_state_of(target), "editMessageLiveLocation", _params([
    ["chat_id", chat_id], ["message_id", message_id],
    ["latitude", latitude], ["longitude", longitude]
  ], extra))
}

fn stop_message_live_location(target, chat_id, message_id, extra = nil) {
  return _bot_call(_state_of(target), "stopMessageLiveLocation", _params([
    ["chat_id", chat_id], ["message_id", message_id]
  ], extra))
}

fn send_venue(target, chat_id, latitude, longitude, title, address, extra = nil) {
  return _bot_call(_state_of(target), "sendVenue", _params([
    ["chat_id", chat_id], ["latitude", latitude], ["longitude", longitude],
    ["title", title], ["address", address]
  ], extra))
}

fn send_contact(target, chat_id, phone_number, first_name, extra = nil) {
  return _bot_call(_state_of(target), "sendContact", _params([
    ["chat_id", chat_id], ["phone_number", phone_number], ["first_name", first_name]
  ], extra))
}

fn send_poll(target, chat_id, question, options, extra = nil) {
  return _bot_call(_state_of(target), "sendPoll", _params([
    ["chat_id", chat_id], ["question", question], ["options", options]
  ], extra))
}

fn send_dice(target, chat_id, extra = nil) {
  return _bot_call(_state_of(target), "sendDice", _params([
    ["chat_id", chat_id]
  ], extra))
}

fn send_chat_action(target, chat_id, action, extra = nil) {
  return _bot_call(_state_of(target), "sendChatAction", _params([
    ["chat_id", chat_id], ["action", action]
  ], extra))
}

fn set_message_reaction(target, chat_id, message_id, reaction, extra = nil) {
  return _bot_call(_state_of(target), "setMessageReaction", _params([
    ["chat_id", chat_id], ["message_id", message_id], ["reaction", reaction]
  ], extra))
}

fn edit_message_text(target, chat_id, message_id, text, extra = nil) {
  return _bot_call(_state_of(target), "editMessageText", _params([
    ["chat_id", chat_id], ["message_id", message_id], ["text", text]
  ], extra))
}

fn edit_message_caption(target, chat_id, message_id, caption, extra = nil) {
  return _bot_call(_state_of(target), "editMessageCaption", _params([
    ["chat_id", chat_id], ["message_id", message_id], ["caption", caption]
  ], extra))
}

fn edit_message_media(target, chat_id, message_id, media, extra = nil) {
  return _bot_call(_state_of(target), "editMessageMedia", _params([
    ["chat_id", chat_id], ["message_id", message_id], ["media", media]
  ], extra))
}

fn edit_message_reply_markup(target, chat_id, message_id, reply_markup, extra = nil) {
  return _bot_call(_state_of(target), "editMessageReplyMarkup", _params([
    ["chat_id", chat_id], ["message_id", message_id], ["reply_markup", reply_markup]
  ], extra))
}

fn delete_message(target, chat_id, message_id) {
  return _bot_call(_state_of(target), "deleteMessage", {
    "chat_id": chat_id, "message_id": message_id
  })
}

fn delete_messages(target, chat_id, message_ids) {
  return _bot_call(_state_of(target), "deleteMessages", {
    "chat_id": chat_id, "message_ids": message_ids
  })
}

fn get_user_profile_photos(target, user_id, extra = nil) {
  return _bot_call(_state_of(target), "getUserProfilePhotos", _params([
    ["user_id", user_id]
  ], extra))
}

fn get_user_profile_audios(target, user_id, extra = nil) {
  return _bot_call(_state_of(target), "getUserProfileAudios", _params([
    ["user_id", user_id]
  ], extra))
}

fn get_file(target, file_id) {
  return _bot_call(_state_of(target), "getFile", {"file_id": file_id})
}

# ---------- chat ----------

fn ban_chat_member(target, chat_id, user_id, extra = nil) {
  return _bot_call(_state_of(target), "banChatMember", _params([
    ["chat_id", chat_id], ["user_id", user_id]
  ], extra))
}

fn unban_chat_member(target, chat_id, user_id, extra = nil) {
  return _bot_call(_state_of(target), "unbanChatMember", _params([
    ["chat_id", chat_id], ["user_id", user_id]
  ], extra))
}

fn restrict_chat_member(target, chat_id, user_id, permissions, extra = nil) {
  return _bot_call(_state_of(target), "restrictChatMember", _params([
    ["chat_id", chat_id], ["user_id", user_id], ["permissions", permissions]
  ], extra))
}

fn promote_chat_member(target, chat_id, user_id, extra = nil) {
  return _bot_call(_state_of(target), "promoteChatMember", _params([
    ["chat_id", chat_id], ["user_id", user_id]
  ], extra))
}

fn set_chat_administrator_custom_title(target, chat_id, user_id, custom_title) {
  return _bot_call(_state_of(target), "setChatAdministratorCustomTitle", {
    "chat_id": chat_id, "user_id": user_id, "custom_title": custom_title
  })
}

fn ban_chat_sender_chat(target, chat_id, sender_chat_id) {
  return _bot_call(_state_of(target), "banChatSenderChat", {
    "chat_id": chat_id, "sender_chat_id": sender_chat_id
  })
}

fn unban_chat_sender_chat(target, chat_id, sender_chat_id) {
  return _bot_call(_state_of(target), "unbanChatSenderChat", {
    "chat_id": chat_id, "sender_chat_id": sender_chat_id
  })
}

fn set_chat_permissions(target, chat_id, permissions) {
  return _bot_call(_state_of(target), "setChatPermissions", {
    "chat_id": chat_id, "permissions": permissions
  })
}

fn export_chat_invite_link(target, chat_id) {
  return _bot_call(_state_of(target), "exportChatInviteLink", {"chat_id": chat_id})
}

fn create_chat_invite_link(target, chat_id, extra = nil) {
  return _bot_call(_state_of(target), "createChatInviteLink", _params([
    ["chat_id", chat_id]
  ], extra))
}

fn edit_chat_invite_link(target, chat_id, invite_link, extra = nil) {
  return _bot_call(_state_of(target), "editChatInviteLink", _params([
    ["chat_id", chat_id], ["invite_link", invite_link]
  ], extra))
}

fn revoke_chat_invite_link(target, chat_id, invite_link) {
  return _bot_call(_state_of(target), "revokeChatInviteLink", {
    "chat_id": chat_id, "invite_link": invite_link
  })
}

fn approve_chat_join_request(target, chat_id, user_id) {
  return _bot_call(_state_of(target), "approveChatJoinRequest", {
    "chat_id": chat_id, "user_id": user_id
  })
}

fn decline_chat_join_request(target, chat_id, user_id) {
  return _bot_call(_state_of(target), "declineChatJoinRequest", {
    "chat_id": chat_id, "user_id": user_id
  })
}

fn set_chat_photo(target, chat_id, photo, extra = nil) {
  return _bot_call(_state_of(target), "setChatPhoto", _params([
    ["chat_id", chat_id], ["photo", photo]
  ], extra))
}

fn delete_chat_photo(target, chat_id) {
  return _bot_call(_state_of(target), "deleteChatPhoto", {"chat_id": chat_id})
}

fn set_chat_title(target, chat_id, title) {
  return _bot_call(_state_of(target), "setChatTitle", {
    "chat_id": chat_id, "title": title
  })
}

fn set_chat_description(target, chat_id, description = nil) {
  return _bot_call(_state_of(target), "setChatDescription", _params([
    ["chat_id", chat_id], ["description", description]
  ]))
}

fn pin_chat_message(target, chat_id, message_id, extra = nil) {
  return _bot_call(_state_of(target), "pinChatMessage", _params([
    ["chat_id", chat_id], ["message_id", message_id]
  ], extra))
}

fn unpin_chat_message(target, chat_id, message_id = nil) {
  return _bot_call(_state_of(target), "unpinChatMessage", _params([
    ["chat_id", chat_id], ["message_id", message_id]
  ]))
}

fn unpin_all_chat_messages(target, chat_id) {
  return _bot_call(_state_of(target), "unpinAllChatMessages", {"chat_id": chat_id})
}

fn leave_chat(target, chat_id) {
  return _bot_call(_state_of(target), "leaveChat", {"chat_id": chat_id})
}

fn get_chat(target, chat_id) {
  return _bot_call(_state_of(target), "getChat", {"chat_id": chat_id})
}

fn get_chat_administrators(target, chat_id) {
  return _bot_call(_state_of(target), "getChatAdministrators", {"chat_id": chat_id})
}

fn get_chat_member_count(target, chat_id) {
  return _bot_call(_state_of(target), "getChatMemberCount", {"chat_id": chat_id})
}

fn get_chat_member(target, chat_id, user_id) {
  return _bot_call(_state_of(target), "getChatMember", {
    "chat_id": chat_id, "user_id": user_id
  })
}

fn set_chat_sticker_set(target, chat_id, sticker_set_name) {
  return _bot_call(_state_of(target), "setChatStickerSet", {
    "chat_id": chat_id, "sticker_set_name": sticker_set_name
  })
}

fn delete_chat_sticker_set(target, chat_id) {
  return _bot_call(_state_of(target), "deleteChatStickerSet", {"chat_id": chat_id})
}

fn get_forum_topic_icon_stickers(target) {
  return _bot_call(_state_of(target), "getForumTopicIconStickers", {})
}

fn create_forum_topic(target, chat_id, name, extra = nil) {
  return _bot_call(_state_of(target), "createForumTopic", _params([
    ["chat_id", chat_id], ["name", name]
  ], extra))
}

fn edit_forum_topic(target, chat_id, message_thread_id, extra = nil) {
  return _bot_call(_state_of(target), "editForumTopic", _params([
    ["chat_id", chat_id], ["message_thread_id", message_thread_id]
  ], extra))
}

fn close_forum_topic(target, chat_id, message_thread_id) {
  return _bot_call(_state_of(target), "closeForumTopic", {
    "chat_id": chat_id, "message_thread_id": message_thread_id
  })
}

fn reopen_forum_topic(target, chat_id, message_thread_id) {
  return _bot_call(_state_of(target), "reopenForumTopic", {
    "chat_id": chat_id, "message_thread_id": message_thread_id
  })
}

fn delete_forum_topic(target, chat_id, message_thread_id) {
  return _bot_call(_state_of(target), "deleteForumTopic", {
    "chat_id": chat_id, "message_thread_id": message_thread_id
  })
}

fn unpin_all_forum_topic_messages(target, chat_id, message_thread_id) {
  return _bot_call(_state_of(target), "unpinAllForumTopicMessages", {
    "chat_id": chat_id, "message_thread_id": message_thread_id
  })
}

fn get_chat_menu_button(target, chat_id = nil) {
  return _bot_call(_state_of(target), "getChatMenuButton", _params([
    ["chat_id", chat_id]
  ]))
}

fn set_chat_menu_button(target, chat_id = nil, menu_button = nil) {
  return _bot_call(_state_of(target), "setChatMenuButton", _params([
    ["chat_id", chat_id], ["menu_button", menu_button]
  ]))
}

fn get_my_default_administrator_rights(target, extra = nil) {
  return _bot_call(_state_of(target), "getMyDefaultAdministratorRights", _params([], extra))
}

fn set_my_default_administrator_rights(target, rights = nil, extra = nil) {
  return _bot_call(_state_of(target), "setMyDefaultAdministratorRights", _params([
    ["rights", rights]
  ], extra))
}

fn get_my_short_description(target) {
  return _bot_call(_state_of(target), "getMyShortDescription", {})
}

fn set_my_short_description(target, short_description = nil) {
  return _bot_call(_state_of(target), "setMyShortDescription", _params([
    ["short_description", short_description]
  ]))
}

fn get_my_description(target) {
  return _bot_call(_state_of(target), "getMyDescription", {})
}

fn set_my_description(target, description = nil) {
  return _bot_call(_state_of(target), "setMyDescription", _params([
    ["description", description]
  ]))
}

fn get_my_name(target) {
  return _bot_call(_state_of(target), "getMyName", {})
}

fn set_my_name(target, name = nil, extra = nil) {
  return _bot_call(_state_of(target), "setMyName", _params([
    ["name", name]
  ], extra))
}

fn create_chat_subscription_invite_link(target, chat_id, subscription_period, subscription_price, extra = nil) {
  return _bot_call(_state_of(target), "createChatSubscriptionInviteLink", _params([
    ["chat_id", chat_id], ["subscription_period", subscription_period],
    ["subscription_price", subscription_price]
  ], extra))
}

fn edit_chat_subscription_invite_link(target, chat_id, invite_link, extra = nil) {
  return _bot_call(_state_of(target), "editChatSubscriptionInviteLink", _params([
    ["chat_id", chat_id], ["invite_link", invite_link]
  ], extra))
}

# ---------- stiker ----------

fn send_sticker(target, chat_id, sticker, extra = nil) {
  return _bot_call(_state_of(target), "sendSticker", _params([
    ["chat_id", chat_id], ["sticker", sticker]
  ], extra))
}

fn get_sticker_set(target, name) {
  return _bot_call(_state_of(target), "getStickerSet", {"name": name})
}

fn get_custom_emoji_stickers(target, custom_emoji_ids) {
  return _bot_call(_state_of(target), "getCustomEmojiStickers", {
    "custom_emoji_ids": custom_emoji_ids
  })
}

fn upload_sticker_file(target, user_id, sticker, sticker_format) {
  return _bot_call(_state_of(target), "uploadStickerFile", {
    "user_id": user_id, "sticker": sticker, "sticker_format": sticker_format
  })
}

fn create_new_sticker_set(target, user_id, name, title, stickers, extra = nil) {
  return _bot_call(_state_of(target), "createNewStickerSet", _params([
    ["user_id", user_id], ["name", name], ["title", title], ["stickers", stickers]
  ], extra))
}

fn add_sticker_to_set(target, user_id, name, sticker, extra = nil) {
  return _bot_call(_state_of(target), "addStickerToSet", _params([
    ["user_id", user_id], ["name", name], ["sticker", sticker]
  ], extra))
}

fn set_sticker_position_in_set(target, sticker, position) {
  return _bot_call(_state_of(target), "setStickerPositionInSet", {
    "sticker": sticker, "position": position
  })
}

fn delete_sticker_from_set(target, sticker) {
  return _bot_call(_state_of(target), "deleteStickerFromSet", {"sticker": sticker})
}

fn replace_sticker_in_set(target, user_id, name, old_sticker, sticker) {
  return _bot_call(_state_of(target), "replaceStickerInSet", {
    "user_id": user_id, "name": name, "old_sticker": old_sticker, "sticker": sticker
  })
}

fn set_sticker_emoji_list(target, sticker, emoji_list) {
  return _bot_call(_state_of(target), "setStickerEmojiList", {
    "sticker": sticker, "emoji_list": emoji_list
  })
}

fn set_sticker_keywords(target, sticker, keywords = nil) {
  return _bot_call(_state_of(target), "setStickerKeywords", _params([
    ["sticker", sticker], ["keywords", keywords]
  ]))
}

fn set_sticker_mask_position(target, sticker, mask_position = nil) {
  return _bot_call(_state_of(target), "setStickerMaskPosition", _params([
    ["sticker", sticker], ["mask_position", mask_position]
  ]))
}

fn set_sticker_set_title(target, name, title) {
  return _bot_call(_state_of(target), "setStickerSetTitle", {
    "name": name, "title": title
  })
}

fn set_sticker_set_thumbnail(target, name, user_id, thumbnail, format, extra = nil) {
  return _bot_call(_state_of(target), "setStickerSetThumbnail", _params([
    ["name", name], ["user_id", user_id], ["thumbnail", thumbnail], ["format", format]
  ], extra))
}

fn set_custom_emoji_sticker_set_thumbnail(target, name, custom_emoji_id = nil) {
  return _bot_call(_state_of(target), "setCustomEmojiStickerSetThumbnail", _params([
    ["name", name], ["custom_emoji_id", custom_emoji_id]
  ]))
}

fn delete_sticker_set(target, name) {
  return _bot_call(_state_of(target), "deleteStickerSet", {"name": name})
}

# ---------- inline ----------

fn answer_inline_query(target, inline_query_id, results, extra = nil) {
  return _bot_call(_state_of(target), "answerInlineQuery", _params([
    ["inline_query_id", inline_query_id], ["results", results]
  ], extra))
}

fn answer_web_app_query(target, web_app_query_id, result) {
  return _bot_call(_state_of(target), "answerWebAppQuery", {
    "web_app_query_id": web_app_query_id, "result": result
  })
}

fn save_prepared_inline_message(target, user_id, result, extra = nil) {
  return _bot_call(_state_of(target), "savePreparedInlineMessage", _params([
    ["user_id", user_id], ["result", result]
  ], extra))
}

# ---------- pembayaran ----------

fn send_invoice(target, chat_id, title, description, payload, currency, prices, extra = nil) {
  return _bot_call(_state_of(target), "sendInvoice", _params([
    ["chat_id", chat_id], ["title", title], ["description", description],
    ["payload", payload], ["currency", currency], ["prices", prices]
  ], extra))
}

fn create_invoice_link(target, title, description, payload, currency, prices, extra = nil) {
  return _bot_call(_state_of(target), "createInvoiceLink", _params([
    ["title", title], ["description", description], ["payload", payload],
    ["currency", currency], ["prices", prices]
  ], extra))
}

fn answer_shipping_query(target, shipping_query_id, ok, extra = nil) {
  return _bot_call(_state_of(target), "answerShippingQuery", _params([
    ["shipping_query_id", shipping_query_id], ["ok", ok]
  ], extra))
}

fn answer_pre_checkout_query(target, pre_checkout_query_id, ok, extra = nil) {
  return _bot_call(_state_of(target), "answerPreCheckoutQuery", _params([
    ["pre_checkout_query_id", pre_checkout_query_id], ["ok", ok]
  ], extra))
}

fn get_star_transactions(target, extra = nil) {
  return _bot_call(_state_of(target), "getStarTransactions", _params([], extra))
}

fn refund_star_payment(target, user_id, telegram_payment_charge_id) {
  return _bot_call(_state_of(target), "refundStarPayment", {
    "user_id": user_id, "telegram_payment_charge_id": telegram_payment_charge_id
  })
}

fn edit_user_star_subscription(target, user_id, telegram_payment_charge_id, is_canceled) {
  return _bot_call(_state_of(target), "editUserStarSubscription", {
    "user_id": user_id,
    "telegram_payment_charge_id": telegram_payment_charge_id,
    "is_canceled": is_canceled
  })
}

# ---------- passport dan game ----------

fn set_passport_data_errors(target, user_id, errors) {
  return _bot_call(_state_of(target), "setPassportDataErrors", {
    "user_id": user_id, "errors": errors
  })
}

fn send_game(target, chat_id, game_short_name, extra = nil) {
  return _bot_call(_state_of(target), "sendGame", _params([
    ["chat_id", chat_id], ["game_short_name", game_short_name]
  ], extra))
}

fn set_game_score(target, user_id, score, extra = nil) {
  return _bot_call(_state_of(target), "setGameScore", _params([
    ["user_id", user_id], ["score", score]
  ], extra))
}

fn get_game_high_scores(target, user_id, extra = nil) {
  return _bot_call(_state_of(target), "getGameHighScores", _params([
    ["user_id", user_id]
  ], extra))
}

# ---------- bisnis ----------

fn get_business_connection(target, business_connection_id) {
  return _bot_call(_state_of(target), "getBusinessConnection", {
    "business_connection_id": business_connection_id
  })
}

fn read_business_message(target, business_connection_id, chat_id, message_id) {
  return _bot_call(_state_of(target), "readBusinessMessage", {
    "business_connection_id": business_connection_id,
    "chat_id": chat_id, "message_id": message_id
  })
}

fn delete_business_messages(target, business_connection_id, message_ids) {
  return _bot_call(_state_of(target), "deleteBusinessMessages", {
    "business_connection_id": business_connection_id, "message_ids": message_ids
  })
}

fn set_business_account_name(target, business_connection_id, first_name, last_name = nil) {
  return _bot_call(_state_of(target), "setBusinessAccountName", _params([
    ["business_connection_id", business_connection_id],
    ["first_name", first_name], ["last_name", last_name]
  ]))
}

fn set_business_account_username(target, business_connection_id, username = nil) {
  return _bot_call(_state_of(target), "setBusinessAccountUsername", _params([
    ["business_connection_id", business_connection_id], ["username", username]
  ]))
}

fn set_business_account_profile_photo(target, business_connection_id, photo, extra = nil) {
  return _bot_call(_state_of(target), "setBusinessAccountProfilePhoto", _params([
    ["business_connection_id", business_connection_id], ["photo", photo]
  ], extra))
}

fn remove_business_account_profile_photo(target, business_connection_id) {
  return _bot_call(_state_of(target), "removeBusinessAccountProfilePhoto", {
    "business_connection_id": business_connection_id
  })
}

fn set_business_account_bio(target, business_connection_id, bio = nil) {
  return _bot_call(_state_of(target), "setBusinessAccountBio", _params([
    ["business_connection_id", business_connection_id], ["bio", bio]
  ]))
}

fn set_business_account_gift_settings(target, business_connection_id, show_gift_button, accepted_gift_types) {
  return _bot_call(_state_of(target), "setBusinessAccountGiftSettings", {
    "business_connection_id": business_connection_id,
    "show_gift_button": show_gift_button,
    "accepted_gift_types": accepted_gift_types
  })
}

fn get_business_account_star_balance(target, business_connection_id) {
  return _bot_call(_state_of(target), "getBusinessAccountStarBalance", {
    "business_connection_id": business_connection_id
  })
}

fn transfer_business_account_stars(target, business_connection_id, star_count) {
  return _bot_call(_state_of(target), "transferBusinessAccountStars", {
    "business_connection_id": business_connection_id, "star_count": star_count
  })
}

fn get_business_account_gifts(target, business_connection_id, extra = nil) {
  return _bot_call(_state_of(target), "getBusinessAccountGifts", _params([
    ["business_connection_id", business_connection_id]
  ], extra))
}

fn convert_gift_to_stars(target, business_connection_id, owned_gift_id) {
  return _bot_call(_state_of(target), "convertGiftToStars", {
    "business_connection_id": business_connection_id, "owned_gift_id": owned_gift_id
  })
}

fn upgrade_gift(target, business_connection_id, owned_gift_id, extra = nil) {
  return _bot_call(_state_of(target), "upgradeGift", _params([
    ["business_connection_id", business_connection_id], ["owned_gift_id", owned_gift_id]
  ], extra))
}

fn transfer_gift(target, business_connection_id, owned_gift_id, new_owner_chat_id) {
  return _bot_call(_state_of(target), "transferGift", {
    "business_connection_id": business_connection_id,
    "owned_gift_id": owned_gift_id,
    "new_owner_chat_id": new_owner_chat_id
  })
}

fn get_user_gifts(target, user_id, extra = nil) {
  return _bot_call(_state_of(target), "getUserGifts", _params([
    ["user_id", user_id]
  ], extra))
}

fn get_chat_gifts(target, chat_id, extra = nil) {
  return _bot_call(_state_of(target), "getChatGifts", _params([
    ["chat_id", chat_id]
  ], extra))
}

# ---------- hadiah dan media berbayar ----------

fn send_gift(target, user_id, gift_id, extra = nil) {
  return _bot_call(_state_of(target), "sendGift", _params([
    ["user_id", user_id], ["gift_id", gift_id]
  ], extra))
}

fn gift_premium_subscription(target, user_id, month_count, star_count, extra = nil) {
  return _bot_call(_state_of(target), "giftPremiumSubscription", _params([
    ["user_id", user_id], ["month_count", month_count], ["star_count", star_count]
  ], extra))
}

fn get_available_gifts(target) {
  return _bot_call(_state_of(target), "getAvailableGifts", {})
}

fn send_paid_media(target, chat_id, star_count, media, extra = nil) {
  return _bot_call(_state_of(target), "sendPaidMedia", _params([
    ["chat_id", chat_id], ["star_count", star_count], ["media", media]
  ], extra))
}

# ---------- verifikasi ----------

fn verify_user(target, user_id, extra = nil) {
  return _bot_call(_state_of(target), "verifyUser", _params([
    ["user_id", user_id]
  ], extra))
}

fn verify_chat(target, chat_id, extra = nil) {
  return _bot_call(_state_of(target), "verifyChat", _params([
    ["chat_id", chat_id]
  ], extra))
}

fn remove_user_verification(target, user_id) {
  return _bot_call(_state_of(target), "removeUserVerification", {"user_id": user_id})
}

fn remove_chat_verification(target, chat_id) {
  return _bot_call(_state_of(target), "removeChatVerification", {"chat_id": chat_id})
}

# ---------- callback dan command ----------

fn answer_callback_query(target, callback_query_id, extra = nil) {
  return _bot_call(_state_of(target), "answerCallbackQuery", _params([
    ["callback_query_id", callback_query_id]
  ], extra))
}

fn set_my_commands(target, commands, extra = nil) {
  return _bot_call(_state_of(target), "setMyCommands", _params([
    ["commands", commands]
  ], extra))
}

fn delete_my_commands(target, extra = nil) {
  return _bot_call(_state_of(target), "deleteMyCommands", _params([], extra))
}

fn get_my_commands(target, extra = nil) {
  return _bot_call(_state_of(target), "getMyCommands", _params([], extra))
}

# ---------- topik umum ----------

fn edit_general_forum_topic(target, chat_id, name) {
  return _bot_call(_state_of(target), "editGeneralForumTopic", {
    "chat_id": chat_id, "name": name
  })
}

fn close_general_forum_topic(target, chat_id) {
  return _bot_call(_state_of(target), "closeGeneralForumTopic", {"chat_id": chat_id})
}

fn reopen_general_forum_topic(target, chat_id) {
  return _bot_call(_state_of(target), "reopenGeneralForumTopic", {"chat_id": chat_id})
}

fn hide_general_forum_topic(target, chat_id) {
  return _bot_call(_state_of(target), "hideGeneralForumTopic", {"chat_id": chat_id})
}

fn unhide_general_forum_topic(target, chat_id) {
  return _bot_call(_state_of(target), "unhideGeneralForumTopic", {"chat_id": chat_id})
}

fn unpin_all_general_forum_topic_messages(target, chat_id) {
  return _bot_call(_state_of(target), "unpinAllGeneralForumTopicMessages", {"chat_id": chat_id})
}

# ---------- reaksi ----------

fn delete_message_reaction(target, chat_id, message_id, extra = nil) {
  return _bot_call(_state_of(target), "deleteMessageReaction", _params([
    ["chat_id", chat_id], ["message_id", message_id]
  ], extra))
}

fn delete_all_message_reactions(target, chat_id, extra = nil) {
  return _bot_call(_state_of(target), "deleteAllMessageReactions", _params([
    ["chat_id", chat_id]
  ], extra))
}

# ---------- pesan sementara ----------

fn edit_ephemeral_message_text(target, chat_id, receiver_user_id, ephemeral_message_id, text = nil, extra = nil) {
  return _bot_call(_state_of(target), "editEphemeralMessageText", _params([
    ["chat_id", chat_id], ["receiver_user_id", receiver_user_id],
    ["ephemeral_message_id", ephemeral_message_id], ["text", text]
  ], extra))
}

fn edit_ephemeral_message_caption(target, chat_id, receiver_user_id, ephemeral_message_id, caption = nil, extra = nil) {
  return _bot_call(_state_of(target), "editEphemeralMessageCaption", _params([
    ["chat_id", chat_id], ["receiver_user_id", receiver_user_id],
    ["ephemeral_message_id", ephemeral_message_id], ["caption", caption]
  ], extra))
}

fn edit_ephemeral_message_media(target, chat_id, receiver_user_id, ephemeral_message_id, media, extra = nil) {
  return _bot_call(_state_of(target), "editEphemeralMessageMedia", _params([
    ["chat_id", chat_id], ["receiver_user_id", receiver_user_id],
    ["ephemeral_message_id", ephemeral_message_id], ["media", media]
  ], extra))
}

fn edit_ephemeral_message_reply_markup(target, chat_id, receiver_user_id, ephemeral_message_id, extra = nil) {
  return _bot_call(_state_of(target), "editEphemeralMessageReplyMarkup", _params([
    ["chat_id", chat_id], ["receiver_user_id", receiver_user_id],
    ["ephemeral_message_id", ephemeral_message_id]
  ], extra))
}

fn delete_ephemeral_message(target, chat_id, receiver_user_id, ephemeral_message_id) {
  return _bot_call(_state_of(target), "deleteEphemeralMessage", {
    "chat_id": chat_id,
    "receiver_user_id": receiver_user_id,
    "ephemeral_message_id": ephemeral_message_id
  })
}

# ---------- kiriman baru ----------

fn send_live_photo(target, chat_id, live_photo, photo, extra = nil) {
  return _bot_call(_state_of(target), "sendLivePhoto", _params([
    ["chat_id", chat_id], ["live_photo", live_photo], ["photo", photo]
  ], extra))
}

fn send_checklist(target, business_connection_id, chat_id, checklist, extra = nil) {
  return _bot_call(_state_of(target), "sendChecklist", _params([
    ["business_connection_id", business_connection_id],
    ["chat_id", chat_id], ["checklist", checklist]
  ], extra))
}

fn edit_message_checklist(target, business_connection_id, chat_id, message_id, checklist, extra = nil) {
  return _bot_call(_state_of(target), "editMessageChecklist", _params([
    ["business_connection_id", business_connection_id],
    ["chat_id", chat_id], ["message_id", message_id], ["checklist", checklist]
  ], extra))
}

fn send_message_draft(target, chat_id, draft_id, text = nil, extra = nil) {
  return _bot_call(_state_of(target), "sendMessageDraft", _params([
    ["chat_id", chat_id], ["draft_id", draft_id], ["text", text]
  ], extra))
}

fn send_rich_message(target, chat_id, rich_message, extra = nil) {
  return _bot_call(_state_of(target), "sendRichMessage", _params([
    ["chat_id", chat_id], ["rich_message", rich_message]
  ], extra))
}

fn send_rich_message_draft(target, chat_id, draft_id, rich_message, extra = nil) {
  return _bot_call(_state_of(target), "sendRichMessageDraft", _params([
    ["chat_id", chat_id], ["draft_id", draft_id], ["rich_message", rich_message]
  ], extra))
}

fn send_widget(target, chat_id, html, extra = nil) {
  return _bot_call(_state_of(target), "sendWidget", _params([
    ["chat_id", chat_id], ["html", html]
  ], extra))
}

fn send_shared_widget(target, chat_id, widget_id, extra = nil) {
  return _bot_call(_state_of(target), "sendSharedWidget", _params([
    ["chat_id", chat_id], ["widget_id", widget_id]
  ], extra))
}

fn edit_message_widget_data(target, extra = nil) {
  return _bot_call(_state_of(target), "editMessageWidgetData", _params([], extra))
}

fn edit_shared_widget_data(target, widget_id, public_data, extra = nil) {
  return _bot_call(_state_of(target), "editSharedWidgetData", _params([
    ["widget_id", widget_id], ["public_data", public_data]
  ], extra))
}

fn stop_poll(target, chat_id, message_id, extra = nil) {
  return _bot_call(_state_of(target), "stopPoll", _params([
    ["chat_id", chat_id], ["message_id", message_id]
  ], extra))
}

# ---------- kueri lain ----------

fn answer_chat_join_request_query(target, chat_join_request_query_id, result) {
  return _bot_call(_state_of(target), "answerChatJoinRequestQuery", {
    "chat_join_request_query_id": chat_join_request_query_id, "result": result
  })
}

fn send_chat_join_request_web_app(target, chat_join_request_query_id, web_app_url) {
  return _bot_call(_state_of(target), "sendChatJoinRequestWebApp", {
    "chat_join_request_query_id": chat_join_request_query_id, "web_app_url": web_app_url
  })
}

fn answer_guest_query(target, guest_query_id, result) {
  return _bot_call(_state_of(target), "answerGuestQuery", {
    "guest_query_id": guest_query_id, "result": result
  })
}

fn answer_widget_query(target, widget_query_id, data = nil) {
  return _bot_call(_state_of(target), "answerWidgetQuery", _params([
    ["widget_query_id", widget_query_id], ["data", data]
  ]))
}

fn save_prepared_keyboard_button(target, user_id, button) {
  return _bot_call(_state_of(target), "savePreparedKeyboardButton", {
    "user_id": user_id, "button": button
  })
}

# ---------- saran kiriman ----------

fn approve_suggested_post(target, chat_id, message_id, extra = nil) {
  return _bot_call(_state_of(target), "approveSuggestedPost", _params([
    ["chat_id", chat_id], ["message_id", message_id]
  ], extra))
}

fn decline_suggested_post(target, chat_id, message_id, extra = nil) {
  return _bot_call(_state_of(target), "declineSuggestedPost", _params([
    ["chat_id", chat_id], ["message_id", message_id]
  ], extra))
}

# ---------- profil dan pengaturan bot ----------

fn set_my_profile_photo(target, photo) {
  return _bot_call(_state_of(target), "setMyProfilePhoto", {"photo": photo})
}

fn remove_my_profile_photo(target, extra = nil) {
  return _bot_call(_state_of(target), "removeMyProfilePhoto", _params([], extra))
}

fn set_my_settings(target, extra = nil) {
  return _bot_call(_state_of(target), "setMySettings", _params([], extra))
}

fn get_my_star_balance(target, extra = nil) {
  return _bot_call(_state_of(target), "getMyStarBalance", _params([], extra))
}

fn set_user_emoji_status(target, user_id, extra = nil) {
  return _bot_call(_state_of(target), "setUserEmojiStatus", _params([
    ["user_id", user_id]
  ], extra))
}

fn set_chat_member_tag(target, chat_id, user_id, tag = nil) {
  return _bot_call(_state_of(target), "setChatMemberTag", _params([
    ["chat_id", chat_id], ["user_id", user_id], ["tag", tag]
  ]))
}

fn get_user_chat_boosts(target, chat_id, user_id) {
  return _bot_call(_state_of(target), "getUserChatBoosts", {
    "chat_id": chat_id, "user_id": user_id
  })
}

# ---------- bot terkelola ----------

fn get_managed_bot_token(target, user_id) {
  return _bot_call(_state_of(target), "getManagedBotToken", {"user_id": user_id})
}

fn replace_managed_bot_token(target, user_id) {
  return _bot_call(_state_of(target), "replaceManagedBotToken", {"user_id": user_id})
}

fn get_managed_bot_access_settings(target, user_id) {
  return _bot_call(_state_of(target), "getManagedBotAccessSettings", {"user_id": user_id})
}

fn set_managed_bot_access_settings(target, user_id, is_access_restricted, extra = nil) {
  return _bot_call(_state_of(target), "setManagedBotAccessSettings", _params([
    ["user_id", user_id], ["is_access_restricted", is_access_restricted]
  ], extra))
}

# ---------- hadiah dan cerita ----------

fn get_unique_gift(target, name) {
  return _bot_call(_state_of(target), "getUniqueGift", {"name": name})
}

fn get_chat_share_theme_backdrops(target, user_id, limit) {
  return _bot_call(_state_of(target), "getChatShareThemeBackdrops", {
    "user_id": user_id, "limit": limit
  })
}

fn get_user_personal_chat_messages(target, user_id, limit) {
  return _bot_call(_state_of(target), "getUserPersonalChatMessages", {
    "user_id": user_id, "limit": limit
  })
}

fn delete_business_account_gift(target, business_connection_id, owned_gift_id) {
  return _bot_call(_state_of(target), "deleteBusinessAccountGift", {
    "business_connection_id": business_connection_id, "owned_gift_id": owned_gift_id
  })
}

fn post_story(target, business_connection_id, content, active_period, extra = nil) {
  return _bot_call(_state_of(target), "postStory", _params([
    ["business_connection_id", business_connection_id],
    ["content", content], ["active_period", active_period]
  ], extra))
}

fn repost_story(target, business_connection_id, from_chat_id, from_story_id, active_period, extra = nil) {
  return _bot_call(_state_of(target), "repostStory", _params([
    ["business_connection_id", business_connection_id],
    ["from_chat_id", from_chat_id], ["from_story_id", from_story_id],
    ["active_period", active_period]
  ], extra))
}

fn edit_story(target, business_connection_id, story_id, content, extra = nil) {
  return _bot_call(_state_of(target), "editStory", _params([
    ["business_connection_id", business_connection_id],
    ["story_id", story_id], ["content", content]
  ], extra))
}

fn delete_story(target, business_connection_id, story_id) {
  return _bot_call(_state_of(target), "deleteStory", {
    "business_connection_id": business_connection_id, "story_id": story_id
  })
}
