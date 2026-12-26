# dom.cp - node helpers for beautifulsoup

fn _has(d, key) {
  let k = str(key)
  for x in d {
    if str(x) == k { return true }
  }
  return false
}


fn _is_space(ch) {
  return ch == " " or ch == "\t" or ch == "\n" or ch == "\r"
}

fn _trim(s) {
  let t = str(s)
  let i = 0
  let j = len(t)
  while i < j and _is_space(substr(t, i, 1)) {
    i = i + 1
  }
  while j > i and _is_space(substr(t, j - 1, 1)) {
    j = j - 1
  }
  if i == 0 and j == len(t) { return t }
  return substr(t, i, j - i)
}

fn _lower(s) {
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

fn _starts_with(s, prefix) {
  let a = str(s)
  let b = str(prefix)
  if len(b) > len(a) { return false }
  return substr(a, 0, len(b)) == b
}

fn _html_escape_text(s) {
  let out = ""
  for ch in str(s) {
    if ch == "&" {
      out = out + "&amp;"
    } else if ch == "<" {
      out = out + "&lt;"
    } else if ch == ">" {
      out = out + "&gt;"
    } else {
      out = out + ch
    }
  }
  return out
}

fn _html_escape_attr(s) {
  let out = ""
  for ch in str(s) {
    if ch == "&" {
      out = out + "&amp;"
    } else if ch == "\"" {
      out = out + "&quot;"
    } else if ch == "<" {
      out = out + "&lt;"
    } else if ch == ">" {
      out = out + "&gt;"
    } else {
      out = out + ch
    }
  }
  return out
}

fn _node_text(node) {
  if node == nil { return "" }
  if node["_kind"] == "text" {
    return node["_text"]
  }
  let out = ""
  let kids = node["_children"]
  for k in kids {
    out = out + _node_text(k)
  }
  return out
}

fn _node_html(node) {
  if node == nil { return "" }
  let kind = node["_kind"]
  if kind == "text" {
    return _html_escape_text(node["_text"])
  }
  if kind == "root" {
    let out = ""
    for k in node["_children"] {
      out = out + _node_html(k)
    }
    return out
  }
  let name = node["_name"]
  let out = "<" + name
  let attrs = node["_attrs"]
  for key in attrs {
    let val = attrs[key]
    if val == true {
      out = out + " " + key
    } else {
      out = out + " " + key + "=\"" + _html_escape_attr(str(val)) + "\""
    }
  }
  out = out + ">"
  # void/self-closing-like tags
  if name == "br" or name == "hr" or name == "img" or name == "input" or name == "meta" or name == "link" or name == "area" or name == "base" or name == "col" or name == "embed" or name == "source" or name == "track" or name == "wbr" {
    return out
  }
  for k in node["_children"] {
    out = out + _node_html(k)
  }
  out = out + "</" + name + ">"
  return out
}

fn _matches(node, name, attrs) {
  if node == nil { return false }
  if node["_kind"] != "tag" { return false }
  if name != nil and name != "" {
    if _lower(node["_name"]) != _lower(str(name)) { return false }
  }
  if attrs != nil {
    let nattrs = node["_attrs"]
    for key in attrs {
      let want = attrs[key]
      let have = nil
      # support "class" lookup directly
      if _has(nattrs, key) {
        have = nattrs[key]
      } else {
        # case-insensitive attr name fallback
        let lkey = _lower(str(key))
        for k2 in nattrs {
          if _lower(str(k2)) == lkey {
            have = nattrs[k2]
          }
        }
      }
      if want == true {
        if have == nil { return false }
      } else {
        if have == nil { return false }
        if str(have) != str(want) {
          # class attribute: allow matching one class token
          if _lower(str(key)) == "class" {
            if not _has_class(str(have), str(want)) { return false }
          } else {
            return false
          }
        }
      }
    }
  }
  return true
}

fn _has_class(class_attr, wanted) {
  let needle = _trim(wanted)
  if needle == "" { return false }
  let cur = ""
  let s = str(class_attr) + " "
  for ch in s {
    if _is_space(ch) {
      if cur != "" {
        if cur == needle { return true }
        cur = ""
      }
    } else {
      cur = cur + ch
    }
  }
  return false
}

fn _walk(node, out) {
  if node == nil { return out }
  let kids = node["_children"]
  for k in kids {
    if k["_kind"] == "tag" {
      push(out, k)
      _walk(k, out)
    }
  }
  return out
}

fn _make_id_counter() {
  let st = {"n": 0}
  fn next_id() {
    st["n"] = st["n"] + 1
    return st["n"]
  }
  return next_id
}

fn _new_node(kind, name, attrs, text, next_id) {
  let n = {}
  n["_kind"] = kind
  n["_name"] = name
  n["_attrs"] = attrs
  n["_children"] = []
  n["_parent"] = nil
  n["_text"] = text
  n["_id"] = next_id()
  return n
}

fn _append_child(parent, child) {
  push(parent["_children"], child)
  child["_parent"] = parent
  return child
}

fn _remove_child(parent, child) {
  if parent == nil or child == nil { return false }
  let kids = parent["_children"]
  let out = []
  let removed = false
  for k in kids {
    if not removed and k["_id"] == child["_id"] {
      removed = true
    } else {
      push(out, k)
    }
  }
  parent["_children"] = out
  if removed { child["_parent"] = nil }
  return removed
}

fn _get_attr(node, name) {
  if node == nil { return nil }
  let attrs = node["_attrs"]
  let key = str(name)
  if _has(attrs, key) { return attrs[key] }
  let lkey = _lower(key)
  for k in attrs {
    if _lower(str(k)) == lkey { return attrs[k] }
  }
  return nil
}

fn wrap_node(node, ctx) {
  # ctx: {"select_fn": fn(root, selector)->[raw_nodes], "next_id": fn}
  if node == nil { return nil }

  let w = {}
  w["_node"] = node
  w["name"] = node["_name"]
  w["attrs"] = node["_attrs"]
  w["text"] = _node_text(node)

  fn attr(name) {
    return _get_attr(node, name)
  }

  fn get_text() {
    return _node_text(node)
  }

  fn get_html() {
    return _node_html(node)
  }

  fn parent_fn() {
    let p = node["_parent"]
    if p == nil { return nil }
    if p["_kind"] == "root" { return nil }
    return wrap_node(p, ctx)
  }

  fn children_fn() {
    let out = []
    for k in node["_children"] {
      if k["_kind"] == "tag" {
        push(out, wrap_node(k, ctx))
      }
    }
    return out
  }

  fn find(name = nil, attrs = nil) {
    let matches = _find_all_raw(node, name, attrs)
    if len(matches) == 0 { return nil }
    return wrap_node(matches[0], ctx)
  }

  fn find_all(name = nil, attrs = nil) {
    let matches = _find_all_raw(node, name, attrs)
    let out = []
    for m in matches {
      push(out, wrap_node(m, ctx))
    }
    return out
  }

  fn select(selector) {
    let select_fn = ctx["select_fn"]
    let matches = select_fn(node, selector)
    let out = []
    for m in matches {
      push(out, wrap_node(m, ctx))
    }
    return out
  }

  fn select_one(selector) {
    let select_fn = ctx["select_fn"]
    let matches = select_fn(node, selector)
    if len(matches) == 0 { return nil }
    return wrap_node(matches[0], ctx)
  }

  fn remove(child = nil) {
    if child == nil {
      # remove self from parent
      let p = node["_parent"]
      if p == nil { return false }
      return _remove_child(p, node)
    }
    # remove given wrapped/raw child
    let target = child
    if type(child) == "dictionary" and _has(child, "_node") {
      target = child["_node"]
    }
    return _remove_child(node, target)
  }

  fn append(child) {
    if child == nil { return nil }
    let target = child
    if type(child) == "dictionary" and _has(child, "_node") {
      target = child["_node"]
    }
    if type(target) != "dictionary" { return nil }
    if not _has(target, "_kind") { return nil }
    # detach from old parent
    let oldp = target["_parent"]
    if oldp != nil { _remove_child(oldp, target) }
    _append_child(node, target)
    # refresh text cache on wrapper
    w["text"] = _node_text(node)
    return wrap_node(target, ctx)
  }

  w["attr"] = attr
  w["get_text"] = get_text
  w["get_html"] = get_html
  w["parent"] = parent_fn
  w["children"] = children_fn
  w["find"] = find
  w["find_all"] = find_all
  w["select"] = select
  w["select_one"] = select_one
  w["remove"] = remove
  w["append"] = append
  return w
}

fn _find_all_raw(node, name, attrs) {
  let out = []
  let all = []
  _walk(node, all)
  for n in all {
    if _matches(n, name, attrs) {
      push(out, n)
    }
  }
  return out
}
