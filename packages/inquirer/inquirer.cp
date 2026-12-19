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
let _s_bold = _esc + "[1m"
let _s_dim = _esc + "[2m"
let _s_red = _esc + "[31m"
let _s_green_bold = _esc + "[1;32m"
let _s_cyan_bold = _esc + "[1;36m"

fn _paint(text, code, enabled) {
  if not enabled { return text }
  return code + text + _s_reset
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

fn _prompt_head(prompt, color) {
  return _paint("?", _s_green_bold, color) + " " + _paint(prompt, _s_bold, color)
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

fn _select_lines(choices, selected, color) {
  let i = 0
  while i < len(choices) {
    let prefix = "  "
    let label = choices[i]
    if i == selected {
      prefix = _paint("❯", _s_cyan_bold, color) + " "
      label = _paint(choices[i], _s_cyan_bold, color)
    }
    process.write("\r" + _esc + "[K" + prefix + label + "\n")
    i = i + 1
  }
}

fn _redraw_select(choices, selected, color) {
  process.write(_esc + "[" + str(len(choices)) + "A")
  _select_lines(choices, selected, color)
  process.flush()
}

fn _checkbox_lines(choices, chosen, cursor, color) {
  let i = 0
  while i < len(choices) {
    let pointer = "  "
    let radio = _paint("◯", _s_dim, color)
    let label = choices[i]
    if chosen[i] {
      radio = _paint("◉", _s_green_bold, color)
      label = _paint(choices[i], _s_green_bold, color)
    }
    if i == cursor {
      pointer = _paint("❯", _s_cyan_bold, color) + " "
      label = _paint(choices[i], _s_cyan_bold, color)
    }
    process.write("\r" + _esc + "[K" + pointer + radio + " " + label + "\n")
    i = i + 1
  }
}

fn _redraw_checkbox(choices, chosen, cursor, color) {
  process.write(_esc + "[" + str(len(choices)) + "A")
  _checkbox_lines(choices, chosen, cursor, color)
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
  let color = _color_enabled(config)
  let shown = _prompt_head(prompt, color)
  if def != nil { shown = shown + " " + _paint("[" + def + "]", _s_dim, color) }
  shown = shown + " "
  while true {
    let value = input(shown)
    if value == nil { error("inquirer.text() input closed") }
    if value == "" and def != nil { value = def }
    if validate == nil { return value }
    let verdict = validate(value)
    if verdict == true { return value }
    if type(verdict) == "string" and len(verdict) > 0 {
      print(_paint(verdict, _s_red, color))
    } else {
      print(_paint("Input tidak valid.", _s_red, color))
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
  let color = _color_enabled(config)
  let hint = "[Y/n]"
  if not def { hint = "[y/N]" }
  let shown = _prompt_head(prompt, color) + " " + _paint(hint, _s_dim, color) + " "
  while true {
    let value = input(shown)
    if value == nil { error("inquirer.confirm() input closed") }
    let answer = _text_module.trim(_lower_ascii(value))
    if answer == "" { return def }
    if answer == "y" or answer == "yes" or answer == "ya" { return true }
    if answer == "n" or answer == "no" or answer == "tidak" { return false }
    print(_paint("Jawab y atau n.", _s_red, color))
  }
}

fn select(prompt, opts = nil) {
  _need_prompt(prompt, "select")
  let config = _options(opts)
  let choices = _choices(config, "select")
  let n = len(choices)
  let color = _color_enabled(config)
  let selected = _default_index(config, choices, "select")
  let done = false
  let answer = choices[selected]
  process.write(_prompt_head(prompt, color) + "\n")
  try {
    _select_lines(choices, selected, color)
    process.flush()
    while not done {
      let key = inquirer_native.read_key()
      if key == "up" or key == "k" {
        selected = (selected - 1 + n) % n
        _redraw_select(choices, selected, color)
      } else if key == "down" or key == "j" {
        selected = (selected + 1) % n
        _redraw_select(choices, selected, color)
      } else if key == "home" {
        selected = 0
        _redraw_select(choices, selected, color)
      } else if key == "end" {
        selected = n - 1
        _redraw_select(choices, selected, color)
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
  }
  process.write(_prompt_head(prompt, color) + " " + _paint(answer, _s_cyan_bold, color) + "\n")
  process.flush()
  return answer
}

fn checkbox(prompt, opts = nil) {
  _need_prompt(prompt, "checkbox")
  let config = _options(opts)
  let choices = _choices(config, "checkbox")
  let n = len(choices)
  let color = _color_enabled(config)
  let chosen = _checkbox_defaults(config, choices)
  let cursor = 0
  let done = false
  let answer = []
  process.write(_prompt_head(prompt, color) + "\n")
  try {
    _checkbox_lines(choices, chosen, cursor, color)
    process.flush()
    while not done {
      let key = inquirer_native.read_key()
      if key == "up" or key == "k" {
        cursor = (cursor - 1 + n) % n
        _redraw_checkbox(choices, chosen, cursor, color)
      } else if key == "down" or key == "j" {
        cursor = (cursor + 1) % n
        _redraw_checkbox(choices, chosen, cursor, color)
      } else if key == "home" {
        cursor = 0
        _redraw_checkbox(choices, chosen, cursor, color)
      } else if key == "end" {
        cursor = n - 1
        _redraw_checkbox(choices, chosen, cursor, color)
      } else if key == "space" {
        chosen[cursor] = not chosen[cursor]
        _redraw_checkbox(choices, chosen, cursor, color)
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
        _redraw_checkbox(choices, chosen, cursor, color)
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
  }
  let shown = _join(answer, ", ")
  process.write(_prompt_head(prompt, color) + " " + _paint(shown, _s_cyan_bold, color) + "\n")
  process.flush()
  return answer
}

fn secret(prompt, opts = nil) {
  _need_prompt(prompt, "secret")
  let config = _options(opts)
  let mask = config["mask"]
  let color = _color_enabled(config)
  let shown = _prompt_head(prompt, color)
  if mask == nil { return _secret_module.read(shown) }
  if type(mask) != "string" {
    error("inquirer.secret() option 'mask' must be a string")
  }
  return _secret_module.mask(shown, mask)
}
