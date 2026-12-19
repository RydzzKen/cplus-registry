# inquirer: prompt CLI interaktif ala InquirerPy.
#
#   import "inquirer"
#
#   let nama = inquirer.text("Siapa nama kamu?", {
#     "default": "Anonim",
#     "validate": fn(val) {
#       if len(val) < 2 { return "Minimal 2 karakter" }
#       return true
#     }
#   })
#   let lanjut = inquirer.confirm("Lanjut buat proyek?")
#   let bahasa = inquirer.select("Pilih bahasa:", {
#     "choices": ["C+", "Python", "C"],
#     "default": "C+"
#   })
#   let fitur = inquirer.checkbox("Pilih modul:", {
#     "choices": ["harbor", "sqlite", "logging"]
#   })
#   let pin = inquirer.secret("Masukkan PIN:", {"mask": "*"})
#
# Prompt text/confirm/secret membaca satu baris (input biasa / terminal
# tersembunyi). Select/checkbox memakai mode tombol mentah lewat modul
# bawaan `inquirer_native`; terminal dipulihkan setelah setiap tombol,
# error, atau Ctrl+C.

import "inquirer_native"
import "process"
import "secret"
import "text"

let _secret_module = secret
let _text_module = text
let _esc = chr(27)
let _s_reset = _esc + "[0m"
let _hide_cursor = _esc + "[?25l"
let _show_cursor = _esc + "[?25h"

let _style_names = [
  "questionmark", "question", "answer", "pointer", "highlighted",
  "selected", "unchecked", "default", "error"
]

let _default_styles = {
  "questionmark": "bold green",
  "question": "bold",
  "answer": "bold cyan",
  "pointer": "bold cyan",
  "highlighted": "bold cyan",
  "selected": "bold green",
  "unchecked": "dim",
  "default": "dim",
  "error": "red"
}

fn _lower_ascii(s) {
  let out = ""
  let i = 0
  while i < len(s) {
    let c = ord(substr(s, i, 1))
    if c >= 65 and c <= 90 {
      out = out + chr(c + 32)
    } else {
      out = out + substr(s, i, 1)
    }
    i = i + 1
  }
  return out
}

fn _is_digit(ch) {
  let c = ord(ch)
  return c >= 48 and c <= 57
}

fn _hex_val(ch) {
  let c = ord(ch)
  if c >= 48 and c <= 57 { return c - 48 }
  if c >= 65 and c <= 70 { return c - 55 }
  if c >= 97 and c <= 102 { return c - 87 }
  return -1
}

fn _hex_pair(s) {
  let a = _hex_val(substr(s, 0, 1))
  let b = _hex_val(substr(s, 1, 1))
  if a < 0 or b < 0 { return -1 }
  return a * 16 + b
}

fn _parse_uint(s) {
  if len(s) == 0 { return -1 }
  let n = 0
  let i = 0
  while i < len(s) {
    if not _is_digit(substr(s, i, 1)) { return -1 }
    n = n * 10 + (ord(substr(s, i, 1)) - 48)
    i = i + 1
  }
  return n
}

fn _named_ansi(name, background) {
  let base = 30
  if background { base = 40 }
  if name == "black" { return base }
  if name == "red" { return base + 1 }
  if name == "green" { return base + 2 }
  if name == "yellow" { return base + 3 }
  if name == "blue" { return base + 4 }
  if name == "magenta" { return base + 5 }
  if name == "cyan" { return base + 6 }
  if name == "white" { return base + 7 }
  if name == "gray" or name == "grey" or name == "bright_black" { return base + 60 }
  if name == "bright_red" { return base + 61 }
  if name == "bright_green" { return base + 62 }
  if name == "bright_yellow" { return base + 63 }
  if name == "bright_blue" { return base + 64 }
  if name == "bright_magenta" { return base + 65 }
  if name == "bright_cyan" { return base + 66 }
  if name == "bright_white" { return base + 67 }
  return 0
}

fn _modifier_code(name) {
  if name == "bold" { return 1 }
  if name == "dim" or name == "faint" { return 2 }
  if name == "italic" { return 3 }
  if name == "underline" or name == "underscore" { return 4 }
  if name == "blink" { return 5 }
  if name == "reverse" { return 7 }
  if name == "hidden" { return 8 }
  if name == "strike" or name == "strikethrough" { return 9 }
  return 0
}

fn _style_code_word(word, background, codes) {
  let lower = _lower_ascii(word)
  let mod = _modifier_code(lower)
  if mod != 0 {
    push(codes, str(mod))
    return
  }
  let named = _named_ansi(lower, background)
  if named != 0 {
    push(codes, str(named))
    return
  }
  if len(word) == 7 and substr(word, 0, 1) == "#" {
    let r = _hex_pair(substr(word, 1, 2))
    let g = _hex_pair(substr(word, 3, 2))
    let b = _hex_pair(substr(word, 5, 2))
    if r < 0 or g < 0 or b < 0 {
      error("inquirer style has invalid color '" + word + "'")
    }
    let prefix = "38;2;"
    if background { prefix = "48;2;" }
    push(codes, prefix + str(r) + ";" + str(g) + ";" + str(b))
    return
  }
  let num = _parse_uint(word)
  if num >= 0 and num <= 255 {
    let prefix = "38;5;"
    if background { prefix = "48;5;" }
    push(codes, prefix + str(num))
    return
  }
  error("inquirer style has invalid color '" + word + "'")
}

fn _style_to_ansi(spec) {
  let trimmed = _text_module.trim(spec)
  let lower = _lower_ascii(trimmed)
  if trimmed == "" or lower == "none" or lower == "plain" { return "" }
  let parts = _text_module.split(trimmed, " ")
  let codes = []
  let i = 0
  while i < len(parts) {
    let word = _text_module.trim(parts[i])
    if word != "" {
      let lower_word = _lower_ascii(word)
      let background = false
      let color = word
      if _text_module.starts_with(lower_word, "bg:") {
        background = true
        color = substr(word, 3, len(word) - 3)
      } else if _text_module.starts_with(lower_word, "fg:") {
        color = substr(word, 3, len(word) - 3)
      }
      if color != "" {
        _style_code_word(color, background, codes)
      }
    }
    i = i + 1
  }
  if len(codes) == 0 { return "" }
  return _esc + "[" + _join(codes, ";") + "m"
}

fn _color_enabled(opts) {
  let color = opts["color"]
  if color == nil { return inquirer_native.is_tty() }
  if type(color) != "boolean" {
    error("inquirer option 'color' must be a boolean")
  }
  if not color { return false }
  return inquirer_native.is_tty()
}

fn _theme(opts) {
  let enabled = _color_enabled(opts)
  let custom = opts["style"]
  if custom != nil {
    if type(custom) != "dictionary" {
      error("inquirer option 'style' must be a dictionary")
    }
    for key in custom {
      if type(key) != "string" or not (key in _style_names) {
        error("inquirer style has unknown key '" + str(key) + "'")
      }
      if type(custom[key]) != "string" {
        error("inquirer style '" + key + "' must be a string")
      }
    }
  }
  let result = {}
  for name in _style_names {
    let spec = _default_styles[name]
    if custom != nil and custom[name] != nil { spec = custom[name] }
    let ansi = _style_to_ansi(spec)
    if enabled {
      result[name] = ansi
    } else {
      result[name] = ""
    }
  }
  return result
}

fn _apply(text, theme, token) {
  let prefix = theme[token]
  if prefix == nil or prefix == "" { return text }
  return prefix + text + _s_reset
}

fn _prompt_head(prompt, theme) {
  return _apply("?", theme, "questionmark") + " " + _apply(prompt, theme, "question")
}

fn _need_prompt(prompt, fn_name) {
  if type(prompt) != "string" {
    error("inquirer." + fn_name + "() prompt must be a string")
  }
}

fn _options(opts) {
  if opts == nil { return {} }
  if type(opts) != "dictionary" {
    error("inquirer options must be a dictionary")
  }
  return opts
}

fn _choices(opts, fn_name) {
  let choices = opts["choices"]
  if choices == nil {
    error("inquirer." + fn_name + "() requires option 'choices'")
  }
  if type(choices) != "array" {
    error("inquirer." + fn_name + "() option 'choices' must be an array")
  }
  if len(choices) == 0 {
    error("inquirer." + fn_name + "() option 'choices' must not be empty")
  }
  let i = 0
  while i < len(choices) {
    if type(choices[i]) != "string" {
      error("inquirer." + fn_name + "() option 'choices' must contain only strings")
    }
    i = i + 1
  }
  return choices
}

fn _choice_index(choices, value, fn_name) {
  let i = 0
  while i < len(choices) {
    if choices[i] == value { return i }
    i = i + 1
  }
  error("inquirer." + fn_name + "() default is not in 'choices'")
}

fn _default_index(opts, choices, fn_name) {
  let d = opts["default"]
  if d == nil { return 0 }
  if type(d) == "string" {
    return _choice_index(choices, d, fn_name)
  }
  if type(d) == "number" {
    if d < 0 or d >= len(choices) {
      error("inquirer." + fn_name + "() default index is out of range")
    }
    return d
  }
  error("inquirer." + fn_name + "() option 'default' must be a string or number")
}

fn _join(items, sep) {
  let out = ""
  let i = 0
  while i < len(items) {
    if i > 0 { out = out + sep }
    out = out + items[i]
    i = i + 1
  }
  return out
}

fn _clear_line_block(count) {
  let i = 0
  while i < count {
    process.write(_esc + "[1A\r" + _esc + "[K")
    i = i + 1
  }
  process.flush()
}

fn _select_lines(choices, selected, theme) {
  let i = 0
  while i < len(choices) {
    let prefix = "  "
    let label = choices[i]
    if i == selected {
      prefix = _apply("❯", theme, "pointer") + " "
      label = _apply(choices[i], theme, "highlighted")
    }
    process.write("\r" + _esc + "[K" + prefix + label + "\n")
    i = i + 1
  }
}

fn _redraw_select(choices, selected, theme) {
  process.write(_esc + "[" + str(len(choices)) + "A")
  _select_lines(choices, selected, theme)
  process.flush()
}

fn _checkbox_lines(choices, chosen, cursor, theme) {
  let i = 0
  while i < len(choices) {
    let pointer = "  "
    let radio = _apply("◯", theme, "unchecked")
    let label = choices[i]
    if chosen[i] {
      radio = _apply("◉", theme, "selected")
      label = _apply(choices[i], theme, "selected")
    }
    if i == cursor {
      pointer = _apply("❯", theme, "pointer") + " "
      label = _apply(choices[i], theme, "highlighted")
    }
    process.write("\r" + _esc + "[K" + pointer + radio + " " + label + "\n")
    i = i + 1
  }
}

fn _redraw_checkbox(choices, chosen, cursor, theme) {
  process.write(_esc + "[" + str(len(choices)) + "A")
  _checkbox_lines(choices, chosen, cursor, theme)
  process.flush()
}

fn _checkbox_defaults(opts, choices) {
  let chosen = []
  let i = 0
  while i < len(choices) {
    push(chosen, false)
    i = i + 1
  }
  let defaults = opts["default"]
  if defaults == nil { return chosen }
  if type(defaults) != "array" {
    error("inquirer.checkbox() option 'default' must be an array")
  }
  for value in defaults {
    if type(value) != "string" {
      error("inquirer.checkbox() option 'default' must contain only strings")
    }
    let index = _choice_index(choices, value, "checkbox")
    chosen[index] = true
  }
  return chosen
}

fn _checkbox_result(choices, chosen) {
  let result = []
  let i = 0
  while i < len(choices) {
    if chosen[i] { push(result, choices[i]) }
    i = i + 1
  }
  return result
}

fn text(prompt, opts = nil) {
  _need_prompt(prompt, "text")
  let config = _options(opts)
  let def = config["default"]
  if def != nil and type(def) != "string" {
    error("inquirer.text() option 'default' must be a string")
  }
  let validate = config["validate"]
  if validate != nil and type(validate) != "function" {
    error("inquirer.text() option 'validate' must be a function")
  }
  let theme = _theme(config)
  let shown = _prompt_head(prompt, theme)
  if def != nil { shown = shown + " " + _apply("[" + def + "]", theme, "default") }
  shown = shown + " "
  while true {
    let value = input(shown)
    if value == nil { error("inquirer.text() input closed") }
    if value == "" and def != nil { value = def }
    if validate == nil { return value }
    let verdict = validate(value)
    if verdict == true { return value }
    if type(verdict) == "string" and len(verdict) > 0 {
      print(_apply(verdict, theme, "error"))
    } else {
      print(_apply("Input tidak valid.", theme, "error"))
    }
  }
}

fn confirm(prompt, opts = nil) {
  _need_prompt(prompt, "confirm")
  let config = _options(opts)
  let def = config["default"]
  if def == nil { def = true }
  if type(def) != "boolean" {
    error("inquirer.confirm() option 'default' must be a boolean")
  }
  let theme = _theme(config)
  let hint = "[Y/n]"
  if not def { hint = "[y/N]" }
  let shown = _prompt_head(prompt, theme) + " " + _apply(hint, theme, "default") + " "
  while true {
    let value = input(shown)
    if value == nil { error("inquirer.confirm() input closed") }
    let answer = _text_module.trim(_lower_ascii(value))
    if answer == "" { return def }
    if answer == "y" or answer == "yes" or answer == "ya" { return true }
    if answer == "n" or answer == "no" or answer == "tidak" { return false }
    print(_apply("Jawab y atau n.", theme, "error"))
  }
}

fn select(prompt, opts = nil) {
  _need_prompt(prompt, "select")
  let config = _options(opts)
  let choices = _choices(config, "select")
  let n = len(choices)
  let theme = _theme(config)
  let selected = _default_index(config, choices, "select")
  let done = false
  let answer = choices[selected]
  process.write(_hide_cursor + _prompt_head(prompt, theme) + "\n")
  try {
    _select_lines(choices, selected, theme)
    process.flush()
    while not done {
      let key = inquirer_native.read_key()
      if key == "up" or key == "k" {
        selected = (selected - 1 + n) % n
        _redraw_select(choices, selected, theme)
      } else if key == "down" or key == "j" {
        selected = (selected + 1) % n
        _redraw_select(choices, selected, theme)
      } else if key == "home" {
        selected = 0
        _redraw_select(choices, selected, theme)
      } else if key == "end" {
        selected = n - 1
        _redraw_select(choices, selected, theme)
      } else if key == "enter" {
        answer = choices[selected]
        done = true
      } else if key == "ctrl_c" {
        error("KeyboardInterrupt")
      } else if key == "eof" {
        error("inquirer.select() input closed")
      }
    }
  } finally {
    _clear_line_block(n + 1)
    process.write(_show_cursor)
    process.flush()
  }
  process.write(_prompt_head(prompt, theme) + " " + _apply(answer, theme, "answer") + "\n")
  process.flush()
  return answer
}

fn checkbox(prompt, opts = nil) {
  _need_prompt(prompt, "checkbox")
  let config = _options(opts)
  let choices = _choices(config, "checkbox")
  let n = len(choices)
  let theme = _theme(config)
  let chosen = _checkbox_defaults(config, choices)
  let cursor = 0
  let done = false
  let answer = []
  process.write(_hide_cursor + _prompt_head(prompt, theme) + "\n")
  try {
    _checkbox_lines(choices, chosen, cursor, theme)
    process.flush()
    while not done {
      let key = inquirer_native.read_key()
      if key == "up" or key == "k" {
        cursor = (cursor - 1 + n) % n
        _redraw_checkbox(choices, chosen, cursor, theme)
      } else if key == "down" or key == "j" {
        cursor = (cursor + 1) % n
        _redraw_checkbox(choices, chosen, cursor, theme)
      } else if key == "home" {
        cursor = 0
        _redraw_checkbox(choices, chosen, cursor, theme)
      } else if key == "end" {
        cursor = n - 1
        _redraw_checkbox(choices, chosen, cursor, theme)
      } else if key == "space" {
        chosen[cursor] = not chosen[cursor]
        _redraw_checkbox(choices, chosen, cursor, theme)
      } else if key == "a" {
        let all_chosen = true
        let i = 0
        while i < n {
          if not chosen[i] { all_chosen = false }
          i = i + 1
        }
        i = 0
        while i < n {
          chosen[i] = not all_chosen
          i = i + 1
        }
        _redraw_checkbox(choices, chosen, cursor, theme)
      } else if key == "enter" {
        answer = _checkbox_result(choices, chosen)
        done = true
      } else if key == "ctrl_c" {
        error("KeyboardInterrupt")
      } else if key == "eof" {
        error("inquirer.checkbox() input closed")
      }
    }
  } finally {
    _clear_line_block(n + 1)
    process.write(_show_cursor)
    process.flush()
  }
  let shown = _join(answer, ", ")
  process.write(_prompt_head(prompt, theme) + " " + _apply(shown, theme, "answer") + "\n")
  process.flush()
  return answer
}

fn secret(prompt, opts = nil) {
  _need_prompt(prompt, "secret")
  let config = _options(opts)
  let mask = config["mask"]
  let theme = _theme(config)
  let shown = _prompt_head(prompt, theme)
  if mask == nil { return _secret_module.read(shown) }
  if type(mask) != "string" {
    error("inquirer.secret() option 'mask' must be a string")
  }
  return _secret_module.mask(shown, mask)
}
