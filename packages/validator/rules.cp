import "regex"
from "./format.cp" use has, get_or, is_nil, is_string, is_number, is_integer, is_bool, is_array, is_dict, err, value_type

fn _base(kind, opts) {
  let r = {"_v": "rule", "kind": kind, "required": false}
  if opts != nil and is_dict(opts) {
    if has(opts, "required") { r["required"] = opts["required"] == true }
    if has(opts, "min") { r["min"] = opts["min"] }
    if has(opts, "max") { r["max"] = opts["max"] }
    if has(opts, "len") { r["len"] = opts["len"] }
    if has(opts, "pattern") { r["pattern"] = str(opts["pattern"]) }
    if has(opts, "values") { r["values"] = opts["values"] }
    if has(opts, "item") { r["item"] = opts["item"] }
    if has(opts, "default") { r["default"] = opts["default"]; r["has_default"] = true }
  }
  return r
}

fn string(opts = nil) { return _base("string", opts) }
fn number(opts = nil) { return _base("number", opts) }
fn integer(opts = nil) { return _base("integer", opts) }
fn bool(opts = nil) { return _base("bool", opts) }
fn array(opts = nil) { return _base("array", opts) }
fn any(opts = nil) { return _base("any", opts) }

fn enum(values, opts = nil) {
  let r = _base("enum", opts)
  r["values"] = values
  return r
}

fn _is_missing(v) { return v == nil }

fn _check_common(rule, value, path) {
  let errors = []
  let required = has(rule, "required") and rule["required"] == true
  if _is_missing(value) {
    if required {
      push(errors, err(path, "required", "value is required", value))
    }
    return {"done": true, "errors": errors, "value": value}
  }
  return {"done": false, "errors": errors, "value": value}
}

fn validate_rule(rule, value, path) {
  let errors = []
  if not is_dict(rule) or not has(rule, "kind") {
    push(errors, err(path, "schema", "invalid rule schema", rule))
    return {"ok": false, "errors": errors, "value": value}
  }

  # default
  if _is_missing(value) and has(rule, "has_default") and rule["has_default"] == true {
    value = rule["default"]
  }

  let common = _check_common(rule, value, path)
  if common["done"] {
    if len(common["errors"]) > 0 { return {"ok": false, "errors": common["errors"], "value": value} }
    return {"ok": true, "errors": [], "value": value}
  }

  let kind = str(rule["kind"])

  if kind == "any" {
    # no type check
  } else if kind == "string" {
    if not is_string(value) {
      push(errors, err(path, "type", "expected string", value_type(value)))
      return {"ok": false, "errors": errors, "value": value}
    }
    if has(rule, "min") and rule["min"] != nil {
      if len(value) < int(rule["min"]) {
        push(errors, err(path, "min", "length must be >= " + str(rule["min"]), len(value)))
      }
    }
    if has(rule, "max") and rule["max"] != nil {
      if len(value) > int(rule["max"]) {
        push(errors, err(path, "max", "length must be <= " + str(rule["max"]), len(value)))
      }
    }
    if has(rule, "len") and rule["len"] != nil {
      if len(value) != int(rule["len"]) {
        push(errors, err(path, "len", "length must be " + str(rule["len"]), len(value)))
      }
    }
    if has(rule, "pattern") and rule["pattern"] != nil {
      let pat = str(rule["pattern"])
      let m = regex.search(pat, value)
      if m == nil {
        push(errors, err(path, "pattern", "value does not match pattern " + pat, value))
      }
    }
  } else if kind == "number" {
    if not is_number(value) {
      push(errors, err(path, "type", "expected number", value_type(value)))
      return {"ok": false, "errors": errors, "value": value}
    }
    if has(rule, "min") and rule["min"] != nil {
      if value < rule["min"] { push(errors, err(path, "min", "value must be >= " + str(rule["min"]), value)) }
    }
    if has(rule, "max") and rule["max"] != nil {
      if value > rule["max"] { push(errors, err(path, "max", "value must be <= " + str(rule["max"]), value)) }
    }
  } else if kind == "integer" {
    if not is_integer(value) {
      push(errors, err(path, "type", "expected integer", value_type(value)))
      return {"ok": false, "errors": errors, "value": value}
    }
    let n = int(value)
    if has(rule, "min") and rule["min"] != nil {
      if n < int(rule["min"]) { push(errors, err(path, "min", "value must be >= " + str(rule["min"]), value)) }
    }
    if has(rule, "max") and rule["max"] != nil {
      if n > int(rule["max"]) { push(errors, err(path, "max", "value must be <= " + str(rule["max"]), value)) }
    }
    value = n
  } else if kind == "bool" {
    if not is_bool(value) {
      push(errors, err(path, "type", "expected bool", value_type(value)))
      return {"ok": false, "errors": errors, "value": value}
    }
  } else if kind == "array" {
    if not is_array(value) {
      push(errors, err(path, "type", "expected array", value_type(value)))
      return {"ok": false, "errors": errors, "value": value}
    }
    if has(rule, "min") and rule["min"] != nil {
      if len(value) < int(rule["min"]) { push(errors, err(path, "min", "length must be >= " + str(rule["min"]), len(value))) }
    }
    if has(rule, "max") and rule["max"] != nil {
      if len(value) > int(rule["max"]) { push(errors, err(path, "max", "length must be <= " + str(rule["max"]), len(value))) }
    }
    if has(rule, "len") and rule["len"] != nil {
      if len(value) != int(rule["len"]) { push(errors, err(path, "len", "length must be " + str(rule["len"]), len(value))) }
    }
  } else if kind == "enum" {
    let allowed = get_or(rule, "values", [])
    let found = false
    for item in allowed {
      if item == value { found = true; break }
    }
    if not found {
      push(errors, err(path, "enum", "value must be one of allowed values", value))
    }
  } else {
    push(errors, err(path, "schema", "unknown rule kind: " + kind, kind))
  }

  if len(errors) > 0 { return {"ok": false, "errors": errors, "value": value} }
  return {"ok": true, "errors": [], "value": value}
}
