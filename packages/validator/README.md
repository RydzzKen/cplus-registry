# validator

Modul validasi schema untuk nilai `dictionary`/`array` di C+.

## Fitur

- Rule tipe: `string`, `number`, `integer`, `bool`, `array`, `enum`, `any`
- Schema komposit: `object({...})`, `list(rule, opts)`
- Opsi umum: `required`, `default`
- Opsi string: `min`, `max`, `len`, `pattern` (regex)
- Opsi number/integer: `min`, `max`
- Opsi array/list: `min`, `max`, `len`, `item`
- Hasil validasi berisi `ok`, `errors`, dan `value` (termasuk normalisasi/default)

## Contoh

```cplus
import "validator"

let schema = validator.object({
  "name":  validator.string({"required": true, "min": 1, "max": 50}),
  "age":   validator.integer({"min": 0}),
  "role":  validator.enum(["admin", "user"], {"default": "user"}),
  "tags":  validator.array({"item": validator.string({"min": 1})})
})

let data = {"name": "Budi", "age": 20, "tags": ["cplus", "cli"]}
let r = validator.check(schema, data)

if r["ok"] {
  print(r["value"])   # data tervalidasi/ternormalisasi
} else {
  print(r["errors"])  # [{"path":"name","rule":"required","message":"...","got":nil}, ...]
}
```

## Bentuk error

Setiap error berisi:

- `path`: lokasi field (contoh `name`, `user.email`, `items[0]`)
- `rule`: nama rule yang gagal (`required`, `type`, `min`, `pattern`, dll.)
- `message`: pesan singkat
- `got`: nilai/tipe yang diterima

## Catatan

- Field yang tidak ada dianggap `nil`; gunakan `required: true` untuk mewajibkan.
- `default` dipakai saat nilai `nil`/tidak ada.
- Untuk array, gunakan `item` agar elemen ikut divalidasi.
