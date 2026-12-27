fn has(d, key) {
  if type(d) != "dictionary" { return false }
  let k = str(key)
  for x in d {
    if str(x) == k { return true }
  }
  return false
}

fn get_or(d, key, fallback) {
  if has(d, key) { return d[key] }
  return fallback
}

fn is_nil(v) { return v == nil or type(v) == "nil" }

fn is_string(v) { return type(v) == "string" }

fn is_number(v) {
  let t = type(v)
  return t == "number" or t == "float"
}

fn is_integer(v) {
  if type(v) == "number" { return true }
  if type(v) == "float" {
    # accept float that is a whole number
    let n = int(v)
    if n == nil { return false }
    return float(n) == v
  }
  return false
}

fn is_bool(v) { return type(v) == "boolean" }

fn is_array(v) { return type(v) == "array" }

fn is_dict(v) { return type(v) == "dictionary" }

fn value_type(v) {
  return type(v)
}

fn path_join(base, key) {
  if base == "" { return str(key) }
  return base + "." + str(key)
}

fn path_index(base, i) {
  if base == "" { return "[" + str(i) + "]" }
  return base + "[" + str(i) + "]"
}

fn err(path, rule, message, got) {
  return {
    "path": path,
    "rule": rule,
    "message": message,
    "got": got
  }
}

fn ok_result(value) {
  return {"ok": true, "errors": [], "value": value}
}

fn fail_result(errors, value) {
  return {"ok": false, "errors": errors, "value": value}
}
