fn _has(d, key) {
  if type(d) != "dictionary" { return false }
  let k = str(key)
  for x in d {
    if str(x) == k { return true }
  }
  return false
}

fn escape(value) {
  let s = str(value)
  let out = ""
  for ch in s {
    if ch == "&" { out = out + "&amp;" }
    else if ch == "<" { out = out + "&lt;" }
    else if ch == ">" { out = out + "&gt;" }
    else if ch == "\"" { out = out + "&quot;" }
    else if ch == "'" { out = out + "&#39;" }
    else { out = out + ch }
  }
  return out
}

fn raw(value) {
  return {"__raw__": true, "value": str(value)}
}

fn is_raw(value) {
  return type(value) == "dictionary" and _has(value, "__raw__") and value["__raw__"] == true
}

fn raw_value(value) {
  return str(value["value"])
}
