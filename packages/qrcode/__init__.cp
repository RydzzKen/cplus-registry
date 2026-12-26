# qrcode - pure C+ QR code generator
from "./encoder.cp" use build_qr
from "./render.cp" use qr_to_ascii
from "./render.cp" use qr_to_svg
from "./render.cp" use qr_to_png_bytes

import "fs"

fn _has(d, key) {
  let k = str(key)
  for x in d {
    if str(x) == k { return true }
  }
  return false
}

fn _lower(s) {
  let out = ""
  for ch in str(s) {
    let o = ord(ch)
    if o != nil and o >= 65 and o <= 90 { out = out + chr(o + 32) }
    else { out = out + ch }
  }
  return out
}

fn _ends_with(s, suffix) {
  let a = str(s)
  let b = str(suffix)
  if len(b) > len(a) { return false }
  return substr(a, len(a) - len(b), len(b)) == b
}

fn create(data, opts = nil) {
  let level = "M"
  let border = 4
  let out_size = nil

  if opts != nil and type(opts) == "dictionary" {
    if _has(opts, "error_correction") { level = str(opts["error_correction"]) }
    if _has(opts, "ec") { level = str(opts["ec"]) }
    if _has(opts, "border") { border = int(opts["border"]) }
    if _has(opts, "size") { out_size = int(opts["size"]) }
  }

  let qr = build_qr(str(data), level)
  if qr == nil { return nil }
  qr["border"] = border
  qr["out_size"] = out_size
  return qr
}

fn to_svg(qr, opts = nil) {
  if qr == nil { return "" }
  let o = {}
  if opts != nil and type(opts) == "dictionary" {
    for k in opts { o[k] = opts[k] }
  }
  if not _has(o, "border") and _has(qr, "border") { o["border"] = qr["border"] }
  # if out_size given, compute scale
  if not _has(o, "scale") and _has(qr, "out_size") and qr["out_size"] != nil {
    let border = 4
    if _has(o, "border") { border = int(o["border"]) }
    let total_modules = qr["size"] + border * 2
    let scale = int(qr["out_size"] / total_modules)
    if scale < 1 { scale = 1 }
    o["scale"] = scale
  }
  return qr_to_svg(qr, o)
}

fn to_ascii(qr) {
  return qr_to_ascii(qr)
}

fn info(qr) {
  if qr == nil { return "QR: nil" }
  let out = ""
  out = out + "QR Code Information:\n"
  out = out + "  Version: " + str(qr["version"]) + "\n"
  out = out + "  Size: " + str(qr["size"]) + "x" + str(qr["size"]) + "\n"
  out = out + "  Error Correction: " + str(qr["error_correction"]) + "\n"
  out = out + "  Encoding: Byte\n"
  out = out + "  Mask: " + str(qr["mask"])
  return out
}

fn save(qr, path, opts = nil) {
  if qr == nil { return false }
  let fmt = ""
  if opts != nil and type(opts) == "dictionary" and _has(opts, "format") {
    fmt = _lower(str(opts["format"]))
  }
  if fmt == "" {
    if _ends_with(_lower(str(path)), ".svg") { fmt = "svg" }
    else if _ends_with(_lower(str(path)), ".png") { fmt = "png" }
    else { fmt = "svg" }
  }

  if fmt == "svg" {
    let svg = to_svg(qr, opts)
    fs.write(str(path), svg)
    return true
  }

  if fmt == "png" {
    let o = {}
    if opts != nil and type(opts) == "dictionary" {
      for k in opts { o[k] = opts[k] }
    }
    if not _has(o, "border") and _has(qr, "border") { o["border"] = qr["border"] }
    if not _has(o, "scale") and _has(qr, "out_size") and qr["out_size"] != nil {
      let border = 4
      if _has(o, "border") { border = int(o["border"]) }
      let total_modules = qr["size"] + border * 2
      let scale = int(qr["out_size"] / total_modules)
      if scale < 1 { scale = 1 }
      o["scale"] = scale
    }
    let data = qr_to_png_bytes(qr, o)
    if data == nil { return false }
    fs.write(str(path), bytes(data))
    return true
  }

  # fallback: save as SVG content
  let svg = to_svg(qr, opts)
  fs.write(str(path), svg)
  return true
}

fn decode(source) {
  # Pure C+ implementation: decode from a QR object (passthrough) is supported.
  # Decoding from image files is not supported in this pure module.
  if source == nil { return nil }
  if type(source) == "dictionary" and _has(source, "text") and _has(source, "matrix") {
    return source["text"]
  }
  return nil
}
