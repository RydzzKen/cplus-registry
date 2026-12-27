# template

Modul template string/HTML dengan sintaks subset Mustache.

## Fitur

- Interpolasi variabel: `{{name}}` (HTML-escaped)
- Raw/unescaped: `{{{name}}}` atau `{{& name}}`
- Section/conditional: `{{#show}}...{{/show}}`
- Inverted section: `{{^items}}kosong{{/items}}`
- Loop array: `{{#items}}{{name}}{{/items}}`
- Dot path: `{{user.name}}`
- Current item: `{{.}}`
- Komentar: `{{! komentar }}`
- Helper: `escape()`, `raw()`
- Compile sekali, render berkali-kali: `compile()` + `render_compiled()`

## Contoh

```cplus
import "template"

let tpl = "Halo {{name}} {{#admin}}(admin){{/admin}}"
print(template.render(tpl, {"name": "Budi", "admin": true}))

let page = "<h1>{{title}}</h1><ul>{{#items}}<li>{{.}}</li>{{/items}}</ul>"
print(template.render(page, {"title": "Buah", "items": ["Apel", "Jeruk"]}))

let user_tpl = "Email: {{user.email}}"
print(template.render(user_tpl, {"user": {"email": "a@b.com"}}))

# raw HTML (tidak di-escape)
print(template.render("{{{html}}}", {"html": "<b>tebal</b>"}))

# compile + render
let c = template.compile("Hi {{name}}")
print(template.render_compiled(c, {"name": "Ana"}))
```

## Catatan

- Nilai `nil` / `false` / array kosong dianggap falsey untuk section.
- Lookup nama memakai dot path (`a.b.c`) pada context stack.
- `render()` meng-escape HTML secara default; gunakan `{{{...}}}` / `{{&...}}` atau `raw()` untuk konten yang aman.
