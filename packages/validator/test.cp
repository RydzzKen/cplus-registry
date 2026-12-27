# Tests for validator module. Run from this directory:
#   cplus test.cp

from "./__init__.cp" use check, object, list, string, number, integer, bool, array, enum, any

let failed = 0

fn ok(name, cond) {
  if cond {
    print("ok", name)
  } else {
    failed = failed + 1
    print("FAIL", name)
  }
}

# string
let s = string({"required": true, "min": 2, "max": 5})
ok("string valid", check(s, "halo")["ok"] == true)
ok("string min", check(s, "a")["ok"] == false)
ok("string max", check(s, "terlalu")["ok"] == false)
ok("string required nil", check(s, nil)["ok"] == false)
ok("string type", check(string(), 123)["ok"] == false)
ok("string optional nil", check(string(), nil)["ok"] == true)

# pattern
let email_like = string({"pattern": "^[^@]+@[^@]+$"})
ok("pattern match", check(email_like, "a@b.com")["ok"] == true)
ok("pattern fail", check(email_like, "bukan-email")["ok"] == false)

# number / integer
ok("number valid", check(number({"min": 0, "max": 10}), 3)["ok"] == true)
ok("number float valid", check(number({"min": 0}), 1.5)["ok"] == true)
ok("number min fail", check(number({"min": 1}), 0)["ok"] == false)
ok("number type fail", check(number(), "1")["ok"] == false)
ok("integer valid", check(integer({"min": 0}), 7)["ok"] == true)
ok("integer float whole", check(integer(), 3.0)["ok"] == true)
ok("integer float frac fail", check(integer(), 3.2)["ok"] == false)
ok("integer normalizes to number", check(integer(), 3.0)["value"] == 3)

# bool / enum / any
ok("bool valid", check(bool(), true)["ok"] == true)
ok("bool fail", check(bool(), 1)["ok"] == false)
ok("enum valid", check(enum(["a", "b"]), "a")["ok"] == true)
ok("enum fail", check(enum(["a", "b"]), "c")["ok"] == false)
ok("any accepts nil optional", check(any(), nil)["ok"] == true)
ok("any accepts value", check(any(), [1,2])["ok"] == true)

# default
let with_default = string({"default": "guest"})
let d = check(with_default, nil)
ok("default applied", d["ok"] == true and d["value"] == "guest")

# array rule with item
let arr = array({"item": string({"min": 1}), "min": 1})
ok("array valid", check(arr, ["a", "b"])["ok"] == true)
ok("array item fail", check(arr, ["a", ""])["ok"] == false)
ok("array min fail", check(arr, [])["ok"] == false)
ok("array type fail", check(arr, "x")["ok"] == false)

# object schema
let schema = object({
  "name":  string({"required": true, "min": 1}),
  "age":   integer({"min": 0}),
  "role":  enum(["admin", "user"], {"default": "user"}),
  "tags":  array({"item": string({"min": 1})})
})

let good = {"name": "Budi", "age": 20, "tags": ["cplus", "cli"]}
let rg = check(schema, good)
ok("object valid ok", rg["ok"] == true)
ok("object default role", rg["value"]["role"] == "user")
ok("object keeps name", rg["value"]["name"] == "Budi")

let bad = {"age": -1, "tags": ["ok", ""]}
let rb = check(schema, bad)
ok("object invalid", rb["ok"] == false)
# should have errors for name(required) and age(min) and tags[1](min)
ok("object has 3+ errors", len(rb["errors"]) >= 3)

# nested path
let nested = object({
  "user": object({
    "email": string({"required": true, "pattern": "^[^@]+@[^@]+$"})
  })
})
let rn = check(nested, {"user": {"email": "bad"}})
ok("nested invalid", rn["ok"] == false)
ok("nested path", rn["errors"][0]["path"] == "user.email")

# list schema
let ls = list(integer({"min": 0}), {"min": 1})
ok("list valid", check(ls, [1,2,3])["ok"] == true)
ok("list item fail", check(ls, [1, -1])["ok"] == false)
ok("list empty fail", check(ls, [])["ok"] == false)

# missing optional field not added
let opt_schema = object({"name": string()})
let ro = check(opt_schema, {})
ok("optional missing ok", ro["ok"] == true)
let has_name = false
for k in ro["value"] {
  if str(k) == "name" { has_name = true }
}
ok("optional missing not forced", has_name == false)

# required object
let req_obj = object({"a": string()}, {"required": true})
ok("required object nil", check(req_obj, nil)["ok"] == false)
ok("required object ok", check(req_obj, {"a": "x"})["ok"] == true)

if failed > 0 {
  print("validator tests: FAILED", failed)
  exit(1)
}
print("validator tests: ok")
