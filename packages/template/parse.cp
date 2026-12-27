fn _slice(chars, start, end) {
  let out = ""
  let i = start
  while i < end and i < len(chars) {
    out = out + chars[i]
    i = i + 1
  }
  return out
}

fn _trim(s) {
  # trim spaces/tabs/newlines
  let chars = []
  for ch in str(s) { push(chars, ch) }
  let a = 0
  let b = len(chars)
  while a < b {
    let c = chars[a]
    if c == " " or c == "\n" or c == "\t" or c == "\r" { a = a + 1 }
    else { break }
  }
  while b > a {
    let c = chars[b - 1]
    if c == " " or c == "\n" or c == "\t" or c == "\r" { b = b - 1 }
    else { break }
  }
  return _slice(chars, a, b)
}

fn _starts(chars, i, s) {
  let pat = []
  for ch in str(s) { push(pat, ch) }
  if i + len(pat) > len(chars) { return false }
  let j = 0
  while j < len(pat) {
    if chars[i + j] != pat[j] { return false }
    j = j + 1
  }
  return true
}

fn _find_close(chars, i, close) {
  let j = i
  while j < len(chars) {
    if _starts(chars, j, close) { return j }
    j = j + 1
  }
  return -1
}

fn parse_template(src) {
  let chars = []
  for ch in str(src) { push(chars, ch) }

  let nodes = []
  let stack = []   # stack of {"name":..., "inv":..., "nodes":...}
  let cur = nodes
  let i = 0
  let n = len(chars)

  while i < n {
    if _starts(chars, i, "{{{") {
      let end = _find_close(chars, i + 3, "}}}")
      if end == -1 {
        # treat as text
        push(cur, {"t": "text", "v": _slice(chars, i, n)})
        i = n
      } else {
        let name = _trim(_slice(chars, i + 3, end))
        push(cur, {"t": "var", "name": name, "raw": true})
        i = end + 3
      }
    } else if _starts(chars, i, "{{") {
      let end = _find_close(chars, i + 2, "}}")
      if end == -1 {
        push(cur, {"t": "text", "v": _slice(chars, i, n)})
        i = n
      } else {
        let tag = _trim(_slice(chars, i + 2, end))
        if len(tag) == 0 {
          i = end + 2
        } else {
          let first = substr(tag, 0, 1)
          if first == "!" {
            # comment
            i = end + 2
          } else if first == "#" {
            let name = _trim(substr(tag, 1, len(tag) - 1))
            let section = {"t": "section", "name": name, "inv": false, "nodes": []}
            push(cur, section)
            push(stack, {"parent": cur, "section": section})
            cur = section["nodes"]
            i = end + 2
          } else if first == "^" {
            let name = _trim(substr(tag, 1, len(tag) - 1))
            let section = {"t": "section", "name": name, "inv": true, "nodes": []}
            push(cur, section)
            push(stack, {"parent": cur, "section": section})
            cur = section["nodes"]
            i = end + 2
          } else if first == "/" {
            let name = _trim(substr(tag, 1, len(tag) - 1))
            if len(stack) > 0 {
              let top = stack[len(stack) - 1]
              # pop only if matches or just pop for robustness
              let sec = top["section"]
              if sec["name"] == name or name == "" {
                # pop
                let new_stack = []
                let si = 0
                while si < len(stack) - 1 {
                  push(new_stack, stack[si])
                  si = si + 1
                }
                stack = new_stack
                cur = top["parent"]
              } else {
                # mismatched close - treat as text
                push(cur, {"t": "text", "v": _slice(chars, i, end + 2)})
              }
            } else {
              push(cur, {"t": "text", "v": _slice(chars, i, end + 2)})
            }
            i = end + 2
          } else if first == "&" {
            let name = _trim(substr(tag, 1, len(tag) - 1))
            push(cur, {"t": "var", "name": name, "raw": true})
            i = end + 2
          } else {
            push(cur, {"t": "var", "name": tag, "raw": false})
            i = end + 2
          }
        }
      }
    } else {
      # text until next "{{"
      let start = i
      while i < n and not _starts(chars, i, "{{") {
        i = i + 1
      }
      push(cur, {"t": "text", "v": _slice(chars, start, i)})
    }
  }

  # unclosed sections: leave as-is (they were already appended to parent)
  return nodes
}
