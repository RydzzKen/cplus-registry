from "./html.cp" use escape, is_raw, raw_value
from "./parse.cp" use parse_template

fn _is_falsey(v) {
  if v == nil { return true }
  if type(v) == "boolean" and v == false { return true }
  if type(v) == "array" and len(v) == 0 { return true }
  return false
}

fn _is_array(v) { return type(v) == "array" }
fn _is_dict(v) { return type(v) == "dictionary" }

fn _has(d, key) {
  if type(d) != "dictionary" { return false }
  let k = str(key)
  for x in d {
    if str(x) == k { return true }
  }
  return false
}

fn _split_dot(name) {
  let parts = []
  let cur = ""
  for ch in str(name) {
    if ch == "." {
      push(parts, cur)
      cur = ""
    } else {
      cur = cur + ch
    }
  }
  push(parts, cur)
  return parts
}

fn _lookup_name(ctx_stack, name) {
  if name == "." {
    # current context
    if len(ctx_stack) == 0 { return nil }
    return ctx_stack[len(ctx_stack) - 1]
  }

  let parts = _split_dot(name)
  let first = parts[0]

  # find the context that has `first`
  let i = len(ctx_stack) - 1
  let base = nil
  let found = false
  while i >= 0 {
    let ctx = ctx_stack[i]
    if _is_dict(ctx) and _has(ctx, first) {
      base = ctx[first]
      found = true
      break
    }
    i = i - 1
  }

  if not found {
    # maybe top-level scalar? no
    return nil
  }

  # resolve remaining path
  let pi = 1
  while pi < len(parts) {
    if base == nil { return nil }
    let key = parts[pi]
    if _is_dict(base) and _has(base, key) {
      base = base[key]
    } else {
      return nil
    }
    pi = pi + 1
  }
  return base
}

fn _to_text(v) {
  if v == nil { return "" }
  if type(v) == "boolean" {
    if v { return "true" }
    return "false"
  }
  return str(v)
}

fn _render_nodes(nodes, ctx_stack) {
  let out = ""
  for node in nodes {
    let t = node["t"]
    if t == "text" {
      out = out + node["v"]
    } else if t == "var" {
      let val = _lookup_name(ctx_stack, node["name"])
      if is_raw(val) {
        out = out + raw_value(val)
      } else {
        let txt = _to_text(val)
        if node["raw"] == true {
          out = out + txt
        } else {
          out = out + escape(txt)
        }
      }
    } else if t == "section" {
      let val = _lookup_name(ctx_stack, node["name"])
      let inv = node["inv"] == true
      if inv {
        if _is_falsey(val) {
          out = out + _render_nodes(node["nodes"], ctx_stack)
        }
      } else {
        if not _is_falsey(val) {
          if _is_array(val) {
            for item in val {
              let new_stack = []
              for c in ctx_stack { push(new_stack, c) }
              push(new_stack, item)
              out = out + _render_nodes(node["nodes"], new_stack)
            }
          } else if _is_dict(val) {
            let new_stack = []
            for c in ctx_stack { push(new_stack, c) }
            push(new_stack, val)
            out = out + _render_nodes(node["nodes"], new_stack)
          } else {
            # truthy scalar: render once with current context
            out = out + _render_nodes(node["nodes"], ctx_stack)
          }
        }
      }
    }
  }
  return out
}

fn render(tpl, context = nil) {
  let nodes = parse_template(tpl)
  let ctx = context
  if ctx == nil { ctx = {} }
  let stack = [ctx]
  return _render_nodes(nodes, stack)
}

fn compile(tpl) {
  let nodes = parse_template(tpl)
  return {"__template__": true, "nodes": nodes, "source": str(tpl)}
}

fn render_compiled(compiled, context = nil) {
  let ctx = context
  if ctx == nil { ctx = {} }
  let stack = [ctx]
  let nodes = compiled["nodes"]
  return _render_nodes(nodes, stack)
}
