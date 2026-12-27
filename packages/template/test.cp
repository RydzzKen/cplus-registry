# Tests for template module. Run from this directory:
#   cplus test.cp

from "./__init__.cp" use render, compile, render_compiled, escape, raw

let failed = 0
fn ok(name, cond) {
  if cond { print("ok", name) }
  else { failed = failed + 1; print("FAIL", name) }
}

# basic variable
ok("var", render("Halo {{name}}", {"name": "Budi"}) == "Halo Budi")
ok("missing var", render("Hi {{name}}", {}) == "Hi ")
ok("nil context", render("Hi {{name}}", nil) == "Hi ")

# escaping
ok("escape html", render("{{x}}", {"x": "<b>&\"'"}) == "&lt;b&gt;&amp;&quot;&#39;")
ok("escape helper", escape("<a>") == "&lt;a&gt;")

# raw
ok("raw triple", render("{{{x}}}", {"x": "<b>x</b>"}) == "<b>x</b>")
ok("raw amp", render("{{& x}}", {"x": "<i>"}) == "<i>")
ok("raw helper", render("{{x}}", {"x": raw("<b>ok</b>")}) == "<b>ok</b>")

# section truthy/falsey
ok("section true", render("{{#ok}}YES{{/ok}}", {"ok": true}) == "YES")
ok("section false", render("{{#ok}}YES{{/ok}}", {"ok": false}) == "")
ok("section nil", render("{{#ok}}YES{{/ok}}", {"ok": nil}) == "")
ok("section missing", render("{{#ok}}YES{{/ok}}", {}) == "")

# inverted
ok("inverted false", render("{{^ok}}NO{{/ok}}", {"ok": false}) == "NO")
ok("inverted true", render("{{^ok}}NO{{/ok}}", {"ok": true}) == "")
ok("inverted empty array", render("{{^items}}kosong{{/items}}", {"items": []}) == "kosong")

# array loop
let items = [{"name": "A"}, {"name": "B"}]
ok("loop objects", render("{{#items}}{{name}},{{/items}}", {"items": items}) == "A,B,")

# dot item
ok("loop dot", render("{{#items}}{{.}}-{{/items}}", {"items": ["x", "y"]}) == "x-y-")

# nested object / dot path
let ctx = {"user": {"name": "Ana", "email": "a@b.com"}}
ok("dot path", render("{{user.name}} {{user.email}}", ctx) == "Ana a@b.com")

# section pushes dict context
ok("section dict", render("{{#user}}{{name}}{{/user}}", ctx) == "Ana")

# comment
ok("comment", render("A{{! ignore }}B", {}) == "AB")

# compile/render_compiled
let c = compile("Hi {{name}}")
ok("compiled", render_compiled(c, {"name": "Zed"}) == "Hi Zed")
ok("compiled again", render_compiled(c, {"name": "Yo"}) == "Hi Yo")

# no tags
ok("plain text", render("hello world", {}) == "hello world")

# boolean/nil values
ok("bool true", render("{{v}}", {"v": true}) == "true")
ok("bool false", render("{{v}}", {"v": false}) == "false")
ok("nil value", render("{{v}}", {"v": nil}) == "")

# mixed
let tpl = "<h1>{{title}}</h1>{{#items}}<li>{{.}}</li>{{/items}}{{^items}}<p>empty</p>{{/items}}"
ok("mixed", render(tpl, {"title": "T", "items": ["a"]}) == "<h1>T</h1><li>a</li>")
ok("mixed empty", render(tpl, {"title": "T", "items": []}) == "<h1>T</h1><p>empty</p>")

if failed > 0 {
  print("template tests: FAILED", failed)
  exit(1)
}
print("template tests: ok")
