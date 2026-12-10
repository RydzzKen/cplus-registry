# jwt - HS256 JSON Web Tokens for C+ (external module)
#
#   import "jwt"
#   let token = jwt.sign({"sub": "user-1"}, "rahasia", {"expires_in": 3600})
#   let claims = jwt.verify(token, "rahasia")
#   if claims == nil { print(jwt.last_error()) }
#
# Only HS256 (HMAC-SHA256) is implemented. A token uses the standard JWS
# compact serialization: base64url(header) "." base64url(payload) "." signature.
# Verification compares signatures in constant time with crypto.timing_safe_equal
# and checks exp, nbf, issuer, audience, and subject when requested.
#
# Signing and verification need the built-in `crypto` module built with OpenSSL.
# Failed operations return nil; call last_error() for the reason.

import "crypto"
import "json"
import "time"

let _last_error = ""

fn last_error() {
  return _last_error
}

fn _fail(message) {
  _last_error = message
  return nil
}

fn _is_string(v) {
  return type(v) == "string"
}

fn _is_number(v) {
  let t = type(v)
  return t == "number" or t == "float"
}

fn _is_dict(v) {
  return type(v) == "dictionary"
}

fn _split_dot(text) {
  let out = []
  let start = 0
  let i = 0
  while i < len(text) {
    if substr(text, i, 1) == "." {
      push(out, substr(text, start, i - start))
      start = i + 1
    }
    i = i + 1
  }
  push(out, substr(text, start, len(text) - start))
  return out
}

fn _parse_json(text) {
  let out = nil
  try { out = json.parse(text) } catch e { out = nil }
  return out
}

fn _stringify_json(value) {
  let out = nil
  try { out = json.stringify(value) } catch e { out = nil }
  return out
}

fn _hmac_sha256(secret, data) {
  let out = nil
  try { out = crypto.hmac_sha256(secret, data) } catch e { out = nil }
  return out
}

fn _b64url_encode(value) {
  let out = nil
  try { out = crypto.base64url_encode(value) } catch e { out = nil }
  return out
}

fn _b64url_decode(value) {
  let out = nil
  try { out = crypto.base64url_decode(value) } catch e { out = nil }
  return out
}

fn _copy_dict(source) {
  let out = {}
  let names = keys(source)
  let i = 0
  while i < len(names) {
    out[names[i]] = source[names[i]]
    i = i + 1
  }
  return out
}

fn _build_header(options) {
  let header = {"typ": "JWT"}
  if _is_dict(options) {
    let extra = options["headers"]
    if extra != nil {
      if not _is_dict(extra) { return _fail("headers must be a dictionary") }
      let names = keys(extra)
      let i = 0
      while i < len(names) {
        header[names[i]] = extra[names[i]]
        i = i + 1
      }
    }
    let key_id = options["key_id"]
    if key_id != nil {
      if not _is_string(key_id) { return _fail("key_id must be a string") }
      header["kid"] = key_id
    }
  }
  # alg selalu ditetapkan di akhir supaya headers tidak bisa menggantinya.
  header["alg"] = "HS256"
  if header["typ"] == nil { header["typ"] = "JWT" }
  return header
}

fn _apply_claim_options(claims, options) {
  if not _is_dict(options) { return claims }
  let now = time.now()

  let expires_in = options["expires_in"]
  if expires_in != nil {
    if not _is_number(expires_in) {
      return _fail("expires_in must be a number")
    }
    claims["exp"] = now + int(expires_in)
  }

  let not_before = options["not_before"]
  if not_before != nil {
    if not _is_number(not_before) {
      return _fail("not_before must be a number")
    }
    claims["nbf"] = now + int(not_before)
  }

  let issuer = options["issuer"]
  if issuer != nil {
    if not _is_string(issuer) { return _fail("issuer must be a string") }
    claims["iss"] = issuer
  }

  let subject = options["subject"]
  if subject != nil {
    if not _is_string(subject) { return _fail("subject must be a string") }
    claims["sub"] = subject
  }

  let audience = options["audience"]
  if audience != nil {
    if not _is_string(audience) { return _fail("audience must be a string") }
    claims["aud"] = audience
  }

  let jwt_id = options["jwt_id"]
  if jwt_id != nil {
    if not _is_string(jwt_id) { return _fail("jwt_id must be a string") }
    claims["jti"] = jwt_id
  }

  return claims
}

fn _decode_segment(part, label) {
  let raw = _b64url_decode(part)
  if raw == nil { return _fail(label + " is not valid base64url") }
  let value = _parse_json(raw)
  if value == nil { return _fail(label + " is not valid JSON") }
  return value
}

fn _audience_matches(audience, expected) {
  if _is_string(audience) { return audience == expected }
  if type(audience) == "array" {
    let i = 0
    while i < len(audience) {
      if audience[i] == expected { return true }
      i = i + 1
    }
  }
  return false
}

fn _check_claims(payload, options) {
  let leeway = 0
  if _is_dict(options) {
    let raw = options["leeway"]
    if raw != nil {
      if not _is_number(raw) { return _fail("leeway must be a number") }
      leeway = int(raw)
      if leeway < 0 { return _fail("leeway must be non-negative") }
    }
  }

  let now = time.now()

  let exp = payload["exp"]
  if exp != nil {
    if not _is_number(exp) { return _fail("exp claim must be a number") }
    if now > int(exp) + leeway { return _fail("token expired") }
  }

  let nbf = payload["nbf"]
  if nbf != nil {
    if not _is_number(nbf) { return _fail("nbf claim must be a number") }
    if now + leeway < int(nbf) { return _fail("token not yet valid") }
  }

  if _is_dict(options) {
    let issuer = options["issuer"]
    if issuer != nil {
      if not _is_string(issuer) { return _fail("issuer option must be a string") }
      if payload["iss"] != issuer { return _fail("issuer mismatch") }
    }
    let subject = options["subject"]
    if subject != nil {
      if not _is_string(subject) { return _fail("subject option must be a string") }
      if payload["sub"] != subject { return _fail("subject mismatch") }
    }
    let audience = options["audience"]
    if audience != nil {
      if not _is_string(audience) {
        return _fail("audience option must be a string")
      }
      if not _audience_matches(payload["aud"], audience) {
        return _fail("audience mismatch")
      }
    }
  }

  return payload
}

# Buat token HS256. payload harus dictionary; options opsional.
fn sign(payload, secret, options = nil) {
  _last_error = ""
  if not _is_dict(payload) { return _fail("payload must be a dictionary") }
  if not _is_string(secret) or len(secret) == 0 {
    return _fail("secret must be a non-empty string")
  }
  if options != nil and not _is_dict(options) {
    return _fail("options must be a dictionary or nil")
  }
  if _is_dict(options) and options["algorithm"] != nil and options["algorithm"] != "HS256" {
    return _fail("unsupported algorithm (only HS256 is available)")
  }

  let header = _build_header(options)
  if header == nil { return nil }

  let claims = _apply_claim_options(_copy_dict(payload), options)
  if claims == nil { return nil }

  let header_json = _stringify_json(header)
  if header_json == nil { return _fail("header cannot be serialized to JSON") }
  let payload_json = _stringify_json(claims)
  if payload_json == nil { return _fail("payload cannot be serialized to JSON") }

  let header_part = _b64url_encode(header_json)
  let payload_part = _b64url_encode(payload_json)
  if header_part == nil or payload_part == nil {
    return _fail("could not encode token")
  }

  let signing_input = header_part + "." + payload_part
  let signature_hex = _hmac_sha256(secret, signing_input)
  if signature_hex == nil {
    return _fail("HMAC-SHA256 is unavailable (build without OpenSSL?)")
  }
  let signature_raw = crypto.hex_decode(signature_hex)
  if signature_raw == nil { return _fail("could not encode signature") }
  let signature_part = _b64url_encode(signature_raw)
  if signature_part == nil { return _fail("could not encode signature") }

  return signing_input + "." + signature_part
}

# Verifikasi signature dan klaim. Mengembalikan payload (dictionary) atau nil.
fn verify(token, secret, options = nil) {
  _last_error = ""
  if not _is_string(token) { return _fail("token must be a string") }
  if not _is_string(secret) or len(secret) == 0 {
    return _fail("secret must be a non-empty string")
  }
  if options != nil and not _is_dict(options) {
    return _fail("options must be a dictionary or nil")
  }
  if _is_dict(options) and options["algorithm"] != nil and options["algorithm"] != "HS256" {
    return _fail("unsupported algorithm (only HS256 is available)")
  }

  let parts = _split_dot(token)
  if len(parts) != 3 or len(parts[0]) == 0 or len(parts[1]) == 0 or len(parts[2]) == 0 {
    return _fail("invalid token format")
  }

  let header = _decode_segment(parts[0], "header")
  if header == nil { return nil }
  if not _is_dict(header) { return _fail("header must be a JSON object") }
  if header["alg"] != "HS256" {
    return _fail("unsupported algorithm (only HS256 is accepted)")
  }

  let expected = _hmac_sha256(secret, parts[0] + "." + parts[1])
  if expected == nil {
    return _fail("HMAC-SHA256 is unavailable (build without OpenSSL?)")
  }
  let signature_raw = _b64url_decode(parts[2])
  if signature_raw == nil { return _fail("signature is not valid base64url") }
  if not crypto.timing_safe_equal(expected, crypto.hex_encode(signature_raw)) {
    return _fail("invalid signature")
  }

  let payload = _decode_segment(parts[1], "payload")
  if payload == nil { return nil }
  if not _is_dict(payload) { return _fail("payload must be a JSON object") }

  return _check_claims(payload, options)
}

# Ambil payload tanpa memverifikasi signature (jangan percaya hasilnya).
fn decode(token) {
  _last_error = ""
  if not _is_string(token) { return _fail("token must be a string") }
  let parts = _split_dot(token)
  if len(parts) != 3 or len(parts[1]) == 0 {
    return _fail("invalid token format")
  }
  let payload = _decode_segment(parts[1], "payload")
  if payload == nil { return nil }
  if not _is_dict(payload) { return _fail("payload must be a JSON object") }
  return payload
}

# Ambil header tanpa memverifikasi signature.
fn header(token) {
  _last_error = ""
  if not _is_string(token) { return _fail("token must be a string") }
  let parts = _split_dot(token)
  if len(parts) != 3 or len(parts[0]) == 0 {
    return _fail("invalid token format")
  }
  let value = _decode_segment(parts[0], "header")
  if value == nil { return nil }
  if not _is_dict(value) { return _fail("header must be a JSON object") }
  return value
}
