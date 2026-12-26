# selector.cp - simple CSS selector matching for beautifulsoup

fn _has(d, key) {
  let k = str(key)
  for x in d {
    if str(x) == k { return true }
  }
  return false
}


fn _sel_is_space(ch) {
  return ch == " " or ch == "\t" or ch == "\n" or ch == "\r"
}

fn _sel_lower(s) {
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

fn _sel_trim(s) {
  let t = str(s)
  let i = 0
  let j = len(t)
  while i < j and _sel_is_space(substr(t, i, 1)) { i = i + 1 }
  while j > i and _sel_is_space(substr(t, j - 1, 1)) { j = j - 1 }
  if i == 0 and j == len(t) { return t }
  return substr(t, i, j - i)
}

fn _split_selector_groups(sel) {
  let groups = []
  let cur = ""
  let in_attr = false
  let quote = ""
  for ch in str(sel) {
    if in_attr {
      cur = cur + ch
      if quote != "" {
        if ch == quote { quote = "" }
      } else {
        if ch == "\"" or ch == "'" {
          quote = ch
        } else if ch == "]" {
          in_attr = false
        }
      }
    } else {
      if ch == "[" {
        in_attr = true
        cur = cur + ch
      } else if ch == "," {
        let t = _sel_trim(cur)
        if t != "" { push(groups, t) }
        cur = ""
      } else {
        cur = cur + ch
      }
    }
  }
  let t = _sel_trim(cur)
  if t != "" { push(groups, t) }
  return groups
}

fn _parse_simple_selector(token) {
  # returns dict: {tag, id, classes:[], attrs:[{name,op,value}]}
  let res = {"tag": "*", "id": nil, "classes": [], "attrs": []}
  let s = str(token)
  if s == "" or s == "*" {
    return res
  }
  let i = 0
  let n = len(s)
  # tag
  let tag = ""
  while i < n {
    let ch = substr(s, i, 1)
    if ch == "#" or ch == "." or ch == "[" { break }
    tag = tag + ch
    i = i + 1
  }
  if tag != "" { res["tag"] = _sel_lower(tag) }

  while i < n {
    let ch = substr(s, i, 1)
    if ch == "#" {
      i = i + 1
      let idv = ""
      while i < n {
        let c2 = substr(s, i, 1)
        if c2 == "#" or c2 == "." or c2 == "[" { break }
        idv = idv + c2
        i = i + 1
      }
      res["id"] = idv
    } else if ch == "." {
      i = i + 1
      let cls = ""
      while i < n {
        let c2 = substr(s, i, 1)
        if c2 == "#" or c2 == "." or c2 == "[" { break }
        cls = cls + c2
        i = i + 1
      }
      if cls != "" { push(res["classes"], cls) }
    } else if ch == "[" {
      i = i + 1
      let content = ""
      while i < n {
        let c2 = substr(s, i, 1)
        if c2 == "]" { i = i + 1; break }
        content = content + c2
        i = i + 1
      }
      let attr = {"name": "", "op": "exists", "value": ""}
      # parse name[=value]
      let eq = -1
      let j = 0
      while j < len(content) {
        if substr(content, j, 1) == "=" { eq = j; break }
        j = j + 1
      }
      if eq < 0 {
        attr["name"] = _sel_lower(_sel_trim(content))
      } else {
        attr["name"] = _sel_lower(_sel_trim(substr(content, 0, eq)))
        attr["op"] = "="
        let val = _sel_trim(substr(content, eq + 1, len(content) - eq - 1))
        # strip quotes
        if len(val) >= 2 {
          let q = substr(val, 0, 1)
          let last = substr(val, len(val) - 1, 1)
          if (q == "\"" and last == "\"") or (q == "'" and last == "'") {
            val = substr(val, 1, len(val) - 2)
          }
        }
        attr["value"] = val
      }
      if attr["name"] != "" { push(res["attrs"], attr) }
    } else {
      i = i + 1
    }
  }
  return res
}

fn _split_selector_tokens(sel) {
  # split by whitespace but not inside []
  let tokens = []
  let cur = ""
  let in_attr = false
  let quote = ""
  for ch in str(sel) {
    if in_attr {
      cur = cur + ch
      if quote != "" {
        if ch == quote { quote = "" }
      } else {
        if ch == "\"" or ch == "'" { quote = ch }
        else if ch == "]" { in_attr = false }
      }
    } else {
      if ch == "[" {
        in_attr = true
        cur = cur + ch
      } else if _sel_is_space(ch) {
        if cur != "" {
          push(tokens, cur)
          cur = ""
        }
      } else {
        cur = cur + ch
      }
    }
  }
  if cur != "" { push(tokens, cur) }
  return tokens
}

fn _sel_has_class(class_attr, wanted) {
  let needle = _sel_trim(str(wanted))
  if needle == "" { return false }
  let cur = ""
  let s = str(class_attr) + " "
  for ch in s {
    if _sel_is_space(ch) {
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

fn _simple_matches(node, simple) {
  if node == nil { return false }
  if node["_kind"] != "tag" { return false }

  let tag = simple["tag"]
  if tag != nil and tag != "*" and tag != "" {
    if _sel_lower(node["_name"]) != _sel_lower(tag) { return false }
  }

  let idv = simple["id"]
  if idv != nil {
    let attrs = node["_attrs"]
    let node_id = nil
    if _has(attrs, "id") { node_id = attrs["id"] }
    if node_id == nil { return false }
    if str(node_id) != str(idv) { return false }
  }

  let classes = simple["classes"]
  if len(classes) > 0 {
    let attrs = node["_attrs"]
    let class_attr = ""
    if _has(attrs, "class") { class_attr = attrs["class"] }
    for cls in classes {
      if not _sel_has_class(class_attr, cls) { return false }
    }
  }

  let attrs_sel = simple["attrs"]
  if len(attrs_sel) > 0 {
    let attrs = node["_attrs"]
    for a in attrs_sel {
      let aname = a["name"]
      let found = nil
      if _has(attrs, aname) {
        found = attrs[aname]
      } else {
        # case-insensitive lookup
        for k in attrs {
          if _sel_lower(str(k)) == aname {
            found = attrs[k]
          }
        }
      }
      if a["op"] == "exists" {
        if found == nil { return false }
      } else {
        if found == nil { return false }
        if str(found) != str(a["value"]) { return false }
      }
    }
  }

  return true
}

fn _walk_tags(node, out) {
  if node == nil { return out }
  let kids = node["_children"]
  for k in kids {
    if k["_kind"] == "tag" {
      push(out, k)
      _walk_tags(k, out)
    }
  }
  return out
}

fn _matches_chain(node, simples, index) {
  # match simples[index..end] where last must match node, ancestors match upward
  let last = len(simples) - 1
  if not _simple_matches(node, simples[last]) { return false }
  if index == last { return true }
  # need to match simples[index..last-1] against some ancestor
  let cur = node["_parent"]
  let target = last - 1
  while cur != nil {
    if cur["_kind"] == "tag" {
      if _simple_matches(cur, simples[target]) {
        if target == index { return true }
        target = target - 1
      }
    }
    cur = cur["_parent"]
  }
  return false
}

fn _select_descendants(root, selector_str) {
  let results = []
  let groups = _split_selector_groups(selector_str)
  if len(groups) == 0 { return results }

  # collect all tag nodes under root (include root if it's a tag)
  let all = []
  if root["_kind"] == "tag" {
    push(all, root)
  }
  _walk_tags(root, all)

  let seen = {}
  for g in groups {
    let tokens = _split_selector_tokens(g)
    if len(tokens) == 0 { continue }
    let simples = []
    for t in tokens {
      push(simples, _parse_simple_selector(t))
    }
    for node in all {
      if _matches_chain(node, simples, 0) {
        let key = str(node["_id"])
        if not _has(seen, key) {
          seen[key] = true
          push(results, node)
        }
      }
    }
  }
  return results
}
