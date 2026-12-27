fn ok(value) {
  return {"ok": true, "value": value}
}

fn err(message) {
  return {"ok": false, "error": str(message)}
}

fn is_err(r) {
  return type(r) == "dictionary" and r["ok"] == false
}

fn is_ok(r) {
  return type(r) == "dictionary" and r["ok"] == true
}
