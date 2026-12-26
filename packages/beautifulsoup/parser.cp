# parser.cp - simple HTML parser for beautifulsoup

fn _p_is_space(ch) {
  return ch == " " or ch == "\t" or ch == "\n" or ch == "\r"
}

fn _p_lower(s) {
  let out = ""
  for ch in str(s) {
    let o = ord(ch)
    if o != nil and o >= 65 and o <= 90 {
      out = out + chr(o + 32)
    } else {
      out = out + ch
    }
  }
  return out
}

fn _p_trim(s) {
  let t = str(s)
  let i = 0
  let j = len(t)
  while i < j and _p_is_space(substr(t, i, 1)) { i = i + 1 }
  while j > i and _p_is_space(substr(t, j - 1, 1)) { j = j - 1 }
  if i == 0 and j == len(t) { return t }
  return substr(t, i, j - i)
}

fn _p_is_name_char(ch) {
  let o = ord(ch)
  if o == nil { return false }
  if o >= 65 and o <= 90 { return true }
  if o >= 97 and o <= 122 { return true }
  if o >= 48 and o <= 57 { return true }
  return ch == "-" or ch == "_" or ch == ":" 
}

fn _is_void_tag(name) {
  let n = _p_lower(name)
  return n == "br" or n == "hr" or n == "img" or n == "input" or n == "meta" or n == "link" or n == "area" or n == "base" or n == "col" or n == "embed" or n == "source" or n == "track" or n == "wbr" or n == "param"
}

fn _parse_attrs(raw) {
  let attrs = {}
  let s = str(raw)
  let n = len(s)
  let i = 0
  while i < n {
    # skip whitespace
    while i < n and _p_is_space(substr(s, i, 1)) { i = i + 1 }
    if i >= n { break }
    # read name
    let name = ""
    while i < n {
      let ch = substr(s, i, 1)
      if _p_is_space(ch) or ch == "=" or ch == ">" or ch == "/" { break }
      name = name + ch
      i = i + 1
    }
    if name == "" {
      i = i + 1
      continue
    }
    name = _p_lower(name)
    # skip spaces
    while i < n and _p_is_space(substr(s, i, 1)) { i = i + 1 }
    let val = true
    if i < n and substr(s, i, 1) == "=" {
      i = i + 1
      while i < n and _p_is_space(substr(s, i, 1)) { i = i + 1 }
      if i < n {
        let q = substr(s, i, 1)
        if q == "\"" or q == "'" {
          i = i + 1
          let v = ""
          while i < n {
            let ch = substr(s, i, 1)
            if ch == q { i = i + 1; break }
            v = v + ch
            i = i + 1
          }
          val = v
        } else {
          let v = ""
          while i < n {
            let ch = substr(s, i, 1)
            if _p_is_space(ch) or ch == ">" or ch == "/" { break }
            v = v + ch
            i = i + 1
          }
          val = v
        }
      } else {
        val = ""
      }
    }
    attrs[name] = val
  }
  return attrs
}

fn parse_html(html, next_id) {
  # returns raw root node
  let root = {"_kind": "root", "_name": "", "_attrs": {}, "_children": [], "_parent": nil, "_text": "", "_id": next_id()}
  let stack = [root]
  let s = str(html)
  let n = len(s)
  let i = 0
  let text_buf = ""

  fn flush_text() {
    if text_buf != "" {
      let tn = {"_kind": "text", "_name": "", "_attrs": {}, "_children": [], "_parent": nil, "_text": text_buf, "_id": next_id()}
      let parent = stack[len(stack) - 1]
      push(parent["_children"], tn)
      tn["_parent"] = parent
      text_buf = ""
    }
  }

  while i < n {
    let ch = substr(s, i, 1)
    if ch == "<" {
      # comment
      if i + 4 <= n and substr(s, i, 4) == "<!--" {
        flush_text()
        let end = i + 4
        let found = false
        while end + 3 <= n {
          if substr(s, end, 3) == "-->" {
            end = end + 3
            found = true
            break
          }
          end = end + 1
        }
        if not found { end = n }
        i = end
        continue
      }
      # doctype or special <! ... >
      if i + 2 <= n and substr(s, i + 1, 1) == "!" {
        flush_text()
        let end = i + 2
        while end < n and substr(s, end, 1) != ">" { end = end + 1 }
        if end < n { end = end + 1 }
        i = end
        continue
      }
      # end tag
      if i + 2 <= n and substr(s, i + 1, 1) == "/" {
        flush_text()
        let end = i + 2
        while end < n and substr(s, end, 1) != ">" { end = end + 1 }
        let tag_name = _p_lower(_p_trim(substr(s, i + 2, end - (i + 2))))
        if end < n { end = end + 1 }
        i = end
        # pop until matching tag
        let j = len(stack) - 1
        let found = false
        while j > 0 {
          if stack[j]["_kind"] == "tag" and stack[j]["_name"] == tag_name {
            found = true
            break
          }
          j = j - 1
        }
        if found {
          while len(stack) - 1 >= j {
            # pop
            let last = stack[len(stack) - 1]
            # rebuild stack without last
            let new_stack = []
            let k = 0
            while k < len(stack) - 1 {
              push(new_stack, stack[k])
              k = k + 1
            }
            stack = new_stack
            if last["_name"] == tag_name { break }
          }
        }
        continue
      }
      # start tag or self-closing
      # parse tag
      let end = i + 1
      let in_q = ""
      while end < n {
        let c2 = substr(s, end, 1)
        if in_q != "" {
          if c2 == in_q { in_q = "" }
          end = end + 1
        } else {
          if c2 == "\"" or c2 == "'" {
            in_q = c2
            end = end + 1
          } else if c2 == ">" {
            break
          } else {
            end = end + 1
          }
        }
      }
      let raw = substr(s, i + 1, end - (i + 1))
      let self_close = false
      if len(raw) > 0 and substr(raw, len(raw) - 1, 1) == "/" {
        self_close = true
        raw = substr(raw, 0, len(raw) - 1)
      }
      if end < n { end = end + 1 }
      i = end

      # extract tag name
      let p = 0
      while p < len(raw) and _p_is_space(substr(raw, p, 1)) { p = p + 1 }
      let name = ""
      while p < len(raw) {
        let c3 = substr(raw, p, 1)
        if _p_is_space(c3) or c3 == "/" { break }
        name = name + c3
        p = p + 1
      }
      name = _p_lower(_p_trim(name))
      if name == "" { continue }
      # skip weird tags like <?xml
      if substr(name, 0, 1) == "?" { continue }

      flush_text()
      let attr_raw = ""
      if p < len(raw) { attr_raw = substr(raw, p, len(raw) - p) }
      let attrs = _parse_attrs(attr_raw)
      let node = {"_kind": "tag", "_name": name, "_attrs": attrs, "_children": [], "_parent": nil, "_text": "", "_id": next_id()}
      let parent = stack[len(stack) - 1]
      push(parent["_children"], node)
      node["_parent"] = parent

      if not self_close and not _is_void_tag(name) {
        push(stack, node)
      }
      continue
    } else {
      text_buf = text_buf + ch
      i = i + 1
    }
  }

  flush_text()
  return root
}
