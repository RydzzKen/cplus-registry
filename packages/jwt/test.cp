# Tests for the jwt module. Run from this directory:
#   cplus test.cp
# The script exits non-zero (via division by zero) when a check fails.

import "./jwt"
import "crypto"

let failed = 0

fn check(name, condition) {
  if condition {
    print("ok", name)
  } else {
    failed = failed + 1
    print("FAIL", name)
  }
}

let secret = "rahasia-uji-yang-panjang"
let options = {"expires_in": 60, "issuer": "cplus", "audience": "api", "jwt_id": "id-1"}
let token = jwt.sign({"sub": "user-1", "role": "admin"}, secret, options)

check("sign returns string", type(token) == "string")
let verify_options = {"issuer": "cplus", "audience": "api", "subject": "user-1"}
let claims = jwt.verify(token, secret, verify_options)
check("verify returns claims", claims != nil and claims["sub"] == "user-1")
check("verify keeps role", claims != nil and claims["role"] == "admin")
check("sign adds exp", claims != nil and type(claims["exp"]) == "number")
check("sign adds jti", claims != nil and claims["jti"] == "id-1")
check("last_error cleared on success", jwt.last_error() == "")

check("wrong secret rejected", jwt.verify(token, "salah") == nil)
check("wrong secret message", jwt.last_error() == "invalid signature")
check("tampered token rejected", jwt.verify(token + "x", secret) == nil)
check("empty token rejected", jwt.verify("", secret) == nil)
check("two parts rejected", jwt.verify("a.b", secret) == nil)
check("bad token type rejected", jwt.verify(1, secret) == nil)

let expired = jwt.sign({"sub": "u"}, secret, {"expires_in": -10})
check("expired token rejected", jwt.verify(expired, secret) == nil)
check("expired message", jwt.last_error() == "token expired")
check("expired accepted with leeway", jwt.verify(expired, secret, {"leeway": 60}) != nil)

let future = jwt.sign({"sub": "u"}, secret, {"not_before": 60})
check("future nbf rejected", jwt.verify(future, secret) == nil)
check("future nbf message", jwt.last_error() == "token not yet valid")
check("future nbf accepted with leeway", jwt.verify(future, secret, {"leeway": 120}) != nil)

check("issuer mismatch rejected", jwt.verify(token, secret, {"issuer": "lain"}) == nil)
check("issuer message", jwt.last_error() == "issuer mismatch")
check("audience mismatch rejected", jwt.verify(token, secret, {"audience": "web"}) == nil)
check("audience message", jwt.last_error() == "audience mismatch")
check("subject mismatch rejected", jwt.verify(token, secret, {"subject": "user-2"}) == nil)
check("subject message", jwt.last_error() == "subject mismatch")

let array_aud = jwt.sign({"sub": "u", "aud": ["api", "web"]}, secret)
check("audience array match", jwt.verify(array_aud, secret, {"audience": "web"}) != nil)
check("audience array miss", jwt.verify(array_aud, secret, {"audience": "mobile"}) == nil)

let hdr = jwt.header(token)
check("header alg", hdr != nil and hdr["alg"] == "HS256")
check("header typ", hdr != nil and hdr["typ"] == "JWT")
let unverified = jwt.decode(token)
check("decode payload", unverified != nil and unverified["sub"] == "user-1")

let none_header = crypto.base64url_encode("{\"alg\":\"none\",\"typ\":\"JWT\"}")
let none_payload = crypto.base64url_encode("{\"sub\":\"u\"}")
let none_token = none_header + "." + none_payload + "."
check("alg none rejected", jwt.verify(none_token, secret) == nil)

let kid_token = jwt.sign({"x": 1}, secret, {"key_id": "k1"})
check("kid header", jwt.header(kid_token)["kid"] == "k1")
let forced = jwt.sign({"x": 1}, secret, {"headers": {"alg": "none"}})
check("headers cannot override alg", jwt.header(forced)["alg"] == "HS256")
check("forced token verifies", jwt.verify(forced, secret) != nil)

check("payload must be dictionary", jwt.sign("x", secret) == nil)
check("empty secret rejected", jwt.sign({}, "") == nil)
check("bad options rejected", jwt.sign({}, secret, 1) == nil)
check("unsupported sign algorithm", jwt.sign({}, secret, {"algorithm": "HS512"}) == nil)
check("unsupported verify algorithm", jwt.verify(token, secret, {"algorithm": "HS512"}) == nil)

# Known HS256 vector from jwt.io (secret "your-256-bit-secret").
let vector = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJzdWIiOiIxMjM0NTY3ODkwIiwibmFtZSI6IkpvaG4gRG9lIiwiaWF0IjoxNTE2MjM5MDIyfQ.SflKxwRJSMeKKF2QT4fwpMeJf36POk6yJV_adQssw5c"
let known = jwt.verify(vector, "your-256-bit-secret")
check("external HS256 vector", known != nil and known["sub"] == "1234567890")
check("external vector name", known != nil and known["name"] == "John Doe")
check("external vector wrong secret", jwt.verify(vector, "salah") == nil)

if failed > 0 {
  print("jwt tests: FAILED", failed)
  1 / 0
}
print("jwt tests: ok")
