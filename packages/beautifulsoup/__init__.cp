# beautifulsoup - HTML parser/query module for C+ (pure C+)
from "./dom.cp" use _make_id_counter
from "./dom.cp" use _node_text
from "./dom.cp" use _node_html
from "./dom.cp" use wrap_node
from "./parser.cp" use parse_html
from "./selector.cp" use _select_descendants

fn parse(html) {
  let next_id = _make_id_counter()
  let root = parse_html(html, next_id)
  let ctx = {"select_fn": _select_descendants, "next_id": next_id}

  # wrap root as a soup object (root kind)
  let soup = {}
  soup["_node"] = root
  soup["name"] = ""
  soup["attrs"] = {}
  soup["text"] = _node_text(root)

  fn get_text() { return _node_text(root) }
  fn get_html() { return _node_html(root) }

  fn find(name = nil, attrs = nil) {
    let w = wrap_node(root, ctx)
    return w.find(name, attrs)
  }

  fn find_all(name = nil, attrs = nil) {
    let w = wrap_node(root, ctx)
    return w.find_all(name, attrs)
  }

  fn select(selector) {
    let matches = _select_descendants(root, selector)
    let out = []
    for m in matches { push(out, wrap_node(m, ctx)) }
    return out
  }

  fn select_one(selector) {
    let matches = _select_descendants(root, selector)
    if len(matches) == 0 { return nil }
    return wrap_node(matches[0], ctx)
  }

  fn children() {
    let out = []
    for k in root["_children"] {
      if k["_kind"] == "tag" {
        push(out, wrap_node(k, ctx))
      }
    }
    return out
  }

  fn append(child) {
    if child == nil { return nil }
    let target = child
    if type(child) == "dictionary" and _has_key(child, "_node") { target = child["_node"] }
    if type(target) != "dictionary" { return nil }
    if not _has_key(target, "_kind") { return nil }
    let oldp = target["_parent"]
    if oldp != nil {
      # remove from old parent
      let kids = oldp["_children"]
      let nk = []
      let removed = false
      for k in kids {
        if not removed and k["_id"] == target["_id"] { removed = true }
        else { push(nk, k) }
      }
      oldp["_children"] = nk
    }
    push(root["_children"], target)
    target["_parent"] = root
    soup["text"] = _node_text(root)
    return wrap_node(target, ctx)
  }

  fn remove(child = nil) {
    if child == nil { return false }
    let target = child
    if type(child) == "dictionary" and _has_key(child, "_node") { target = child["_node"] }
    let kids = root["_children"]
    let nk = []
    let removed = false
    for k in kids {
      if not removed and k["_id"] == target["_id"] { removed = true }
      else { push(nk, k) }
    }
    root["_children"] = nk
    if removed { target["_parent"] = nil }
    soup["text"] = _node_text(root)
    return removed
  }

  soup["get_text"] = get_text
  soup["get_html"] = get_html
  soup["find"] = find
  soup["find_all"] = find_all
  soup["select"] = select
  soup["select_one"] = select_one
  soup["children"] = children
  soup["append"] = append
  soup["remove"] = remove
  return soup
}

fn _has_key(d, key) {
  let k = str(key)
  for x in d {
    if str(x) == k { return true }
  }
  return false
}
