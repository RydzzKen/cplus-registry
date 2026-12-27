from "./format.cp" use has, get_or, is_dict, is_array, err, ok_result, fail_result, path_join, path_index
from "./rules.cp"  use validate_rule

fn object(fields, opts = nil) {
  let s = {"_v": "schema", "kind": "object", "fields": fields, "required": false}
  if opts != nil and is_dict(opts) {
    if has(opts, "required") { s["required"] = opts["required"] == true }
  }
  return s
}

fn list(item_rule, opts = nil) {
  let s = {"_v": "schema", "kind": "list", "item": item_rule, "required": false}
  if opts != nil and is_dict(opts) {
    if has(opts, "required") { s["required"] = opts["required"] == true }
    if has(opts, "min") { s["min"] = opts["min"] }
    if has(opts, "max") { s["max"] = opts["max"] }
    if has(opts, "len") { s["len"] = opts["len"] }
  }
  return s
}

fn _is_schema(v) { return is_dict(v) and has(v, "_v") and str(v["_v"]) == "schema" }
fn _is_rule(v) { return is_dict(v) and has(v, "_v") and str(v["_v"]) == "rule" }

fn _rule_has_default(r) {
  return is_dict(r) and has(r, "has_default") and r["has_default"] == true
}

fn check(schema, value, path = "") {
  let errors = []

  if _is_rule(schema) {
    let r = validate_rule(schema, value, path)
    # if rule is array with item rule/schema, validate items
    if r["ok"] == true and str(get_or(schema, "kind", "")) == "array" {
      if has(schema, "item") and schema["item"] != nil and is_array(value) {
        let item_rule = schema["item"]
        let out = []
        let i = 0
        for item in value {
          let ir = check(item_rule, item, path_index(path, i))
          if ir["ok"] == false {
            for e in ir["errors"] { push(errors, e) }
          }
          push(out, ir["value"])
          i = i + 1
        }
        if len(errors) > 0 { return fail_result(errors, out) }
        return ok_result(out)
      }
    }
    return r
  }

  if not _is_schema(schema) {
    if is_dict(schema) and has(schema, "kind") {
      return validate_rule(schema, value, path)
    }
    push(errors, err(path, "schema", "invalid schema", schema))
    return fail_result(errors, value)
  }

  let kind = str(schema["kind"])

  if kind == "object" {
    let required = has(schema, "required") and schema["required"] == true
    if value == nil {
      if required {
        push(errors, err(path, "required", "value is required", value))
        return fail_result(errors, value)
      }
      return ok_result(value)
    }
    if not is_dict(value) {
      push(errors, err(path, "type", "expected object", type(value)))
      return fail_result(errors, value)
    }

    let fields = get_or(schema, "fields", {})
    let out = {}
    for k in value { out[k] = value[k] }

    for name in fields {
      let field_rule = fields[name]
      let has_field = has(value, name)
      let field_value = nil
      if has_field { field_value = value[name] }

      let fr = check(field_rule, field_value, path_join(path, str(name)))
      if fr["ok"] == false {
        for e in fr["errors"] { push(errors, e) }
        # keep normalized value when present/defaulted for caller visibility
        if has_field or _rule_has_default(field_rule) { out[name] = fr["value"] }
      } else {
        if has_field or _rule_has_default(field_rule) {
          out[name] = fr["value"]
        }
        # missing optional with no default: do not add key
      }
    }

    if len(errors) > 0 { return fail_result(errors, out) }
    return ok_result(out)
  }

  if kind == "list" {
    let required = has(schema, "required") and schema["required"] == true
    if value == nil {
      if required {
        push(errors, err(path, "required", "value is required", value))
        return fail_result(errors, value)
      }
      return ok_result(value)
    }
    if not is_array(value) {
      push(errors, err(path, "type", "expected array", type(value)))
      return fail_result(errors, value)
    }
    if has(schema, "min") and schema["min"] != nil {
      if len(value) < int(schema["min"]) { push(errors, err(path, "min", "length must be >= " + str(schema["min"]), len(value))) }
    }
    if has(schema, "max") and schema["max"] != nil {
      if len(value) > int(schema["max"]) { push(errors, err(path, "max", "length must be <= " + str(schema["max"]), len(value))) }
    }
    if has(schema, "len") and schema["len"] != nil {
      if len(value) != int(schema["len"]) { push(errors, err(path, "len", "length must be " + str(schema["len"]), len(value))) }
    }

    let out = []
    let item_rule = get_or(schema, "item", nil)
    let i = 0
    for item in value {
      if item_rule != nil {
        let ir = check(item_rule, item, path_index(path, i))
        if ir["ok"] == false {
          for e in ir["errors"] { push(errors, e) }
        }
        push(out, ir["value"])
      } else {
        push(out, item)
      }
      i = i + 1
    }
    if len(errors) > 0 { return fail_result(errors, out) }
    return ok_result(out)
  }

  push(errors, err(path, "schema", "unknown schema kind: " + kind, kind))
  return fail_result(errors, value)
}
