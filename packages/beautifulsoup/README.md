# beautifulsoup

Parser HTML ringan untuk C+ (pure C+). Menyediakan API gaya query DOM untuk mencari elemen, membaca atribut/teks, dan memanipulasi node.

## Install

```sh
cplus install beautifulsoup
```

## Penggunaan

```cplus
import "beautifulsoup"

let html = "<html><body><h1>Hello C+</h1><p class='description'>Amazing language</p><a href='https://example.com'>Visit</a></body></html>"

let soup = beautifulsoup.parse(html)

let title = soup.find("h1")
print(title.text)

let decs = soup.find("p", {"class": "description"})
print(decs.text)
```

CSS selector:

```cplus
import "beautifulsoup"

let soup = beautifulsoup.parse(html)
let links = soup.select("a[href]")

for link in links {
  print(link.text)
  print(link.attr("href"))
}
```

## API

### Modul
- `beautifulsoup.parse(html)` -> objek soup/root

### Pencarian (soup/node)
- `find(name [, attrs])` -> node pertama atau `nil`
- `find_all(name [, attrs])` -> list node
- `select(css_selector)` -> list node
- `select_one(css_selector)` -> node atau `nil`

### Node
- `node.text` / `node.get_text()` -> teks dalam node
- `node.attr(name)` -> nilai atribut
- `node.get_html()` -> HTML node
- `node.parent()` -> parent node
- `node.children()` -> list child tag
- `node.append(child)` -> tambah child
- `node.remove([child])` -> hapus child / diri sendiri

Selector yang didukung: tag, `.class`, `#id`, `[attr]`, `[attr=value]`, selector descendant (spasi), dan gabungan dengan koma.

## Catatan

- Parser bersifat ringan/praktis untuk HTML umum.
- Implementasi pure C+, tidak memerlukan perubahan pada core interpreter.
