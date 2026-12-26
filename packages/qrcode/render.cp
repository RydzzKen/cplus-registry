# render.cp - QR rendering (ASCII/SVG)

fn qr_to_ascii(qr) {
  if qr == nil { return "" }
  let m = qr["matrix"]
  let size = qr["size"]
  let border = 2
  let out = ""

  # use two rows per line for compact output
  let r = -border
  while r < size + border {
    let line = ""
    let c = -border
    while c < size + border {
      let top = 0
      let bottom = 0
      let rr = r
      let rr2 = r + 1
      if rr >= 0 and rr < size and c >= 0 and c < size { top = m[rr][c] }
      else { top = 0 }
      if rr2 >= 0 and rr2 < size and c >= 0 and c < size { bottom = m[rr2][c] }
      else { bottom = 0 }

      # top=black? bottom=black?
      if top == 1 and bottom == 1 {
        line = line + "█"
      } else if top == 1 and bottom == 0 {
        line = line + "▀"
      } else if top == 0 and bottom == 1 {
        line = line + "▄"
      } else {
        line = line + " "
      }
      c = c + 1
    }
    out = out + line + "\n"
    r = r + 2
  }
  return out
}

fn qr_to_svg(qr, opts) {
  if qr == nil { return "" }
  let m = qr["matrix"]
  let size = qr["size"]
  let scale = 8
  let border = 4
  let dark = "#000000"
  let light = "#ffffff"

  if opts != nil and type(opts) == "dictionary" {
    if _has_key(opts, "scale") { scale = int(opts["scale"]) }
    if _has_key(opts, "border") { border = int(opts["border"]) }
    if _has_key(opts, "dark") { dark = str(opts["dark"]) }
    if _has_key(opts, "light") { light = str(opts["light"]) }
  }
  if scale < 1 { scale = 1 }
  if border < 0 { border = 0 }

  let full = (size + border * 2) * scale
  let svg = ""
  svg = svg + "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
  svg = svg + "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + str(full) + "\" height=\"" + str(full) + "\" viewBox=\"0 0 " + str(full) + " " + str(full) + "\">\n"
  svg = svg + "<rect width=\"" + str(full) + "\" height=\"" + str(full) + "\" fill=\"" + light + "\"/>\n"
  svg = svg + "<g fill=\"" + dark + "\">\n"

  let r = 0
  while r < size {
    let c = 0
    while c < size {
      if m[r][c] == 1 {
        let x = (c + border) * scale
        let y = (r + border) * scale
        svg = svg + "<rect x=\"" + str(x) + "\" y=\"" + str(y) + "\" width=\"" + str(scale) + "\" height=\"" + str(scale) + "\"/>\n"
      }
      c = c + 1
    }
    r = r + 1
  }

  svg = svg + "</g>\n</svg>\n"
  return svg
}

fn _has_key(d, key) {
  let k = str(key)
  for x in d {
    if str(x) == k { return true }
  }
  return false
}

# --- minimal PNG (uncompressed deflate) ---

fn _u32_to_bytes_be(n) {
  let v = int(n)
  let b0 = int(v / 16777216) % 256
  let b1 = int(v / 65536) % 256
  let b2 = int(v / 256) % 256
  let b3 = v % 256
  return [b0, b1, b2, b3]
}

fn _adler32(bytes_list) {
  let a = 1
  let b = 0
  for byte in bytes_list {
    a = (a + int(byte)) % 65521
    b = (b + a) % 65521
  }
  return b * 65536 + a
}

fn _crc_xor_u32(a, b) {
  # xor two uint32 values using arithmetic
  let res = 0
  let bit = 1
  let x = int(a)
  let y = int(b)
  let i = 0
  while i < 32 {
    let xb = x % 2
    let yb = y % 2
    if (xb + yb) % 2 == 1 { res = res + bit }
    x = int(x / 2)
    y = int(y / 2)
    bit = bit * 2
    i = i + 1
  }
  return res
}

fn _crc_xor_byte_low(crc, byte) {
  # xor low 8 bits of crc with byte
  let low = int(crc) % 256
  let res = 0
  let bit = 1
  let x = low
  let y = int(byte)
  let i = 0
  while i < 8 {
    let xb = x % 2
    let yb = y % 2
    if (xb + yb) % 2 == 1 { res = res + bit }
    x = int(x / 2)
    y = int(y / 2)
    bit = bit * 2
    i = i + 1
  }
  return res
}

fn _crc_make_table() {
  let table = []
  let n = 0
  while n < 256 {
    let c = n
    let k = 0
    while k < 8 {
      let low = c % 2
      c = int(c / 2)
      if low == 1 { c = _crc_xor_u32(c, 3988292384) }
      k = k + 1
    }
    push(table, c)
    n = n + 1
  }
  return table
}

let _CRC_TABLE = _crc_make_table()

fn _crc32(bytes_list) {
  # table-driven CRC32 (faster than per-bit)
  let crc = 4294967295
  for byte in bytes_list {
    let idx = _crc_xor_byte_low(crc, byte)
    crc = _crc_xor_u32(_CRC_TABLE[idx], int(crc / 256))
  }
  return _crc_xor_u32(crc, 4294967295)
}

fn _png_chunk(chunk_type, data) {
  # chunk_type is list of 4 byte values
  let crc_input = []
  for b in chunk_type { push(crc_input, b) }
  for b in data { push(crc_input, b) }
  let crc = _crc32(crc_input)

  let out = []
  let len_bytes = _u32_to_bytes_be(len(data))
  for b in len_bytes { push(out, b) }
  for b in chunk_type { push(out, b) }
  for b in data { push(out, b) }
  let crc_bytes = _u32_to_bytes_be(crc)
  for b in crc_bytes { push(out, b) }
  return out
}

fn _zlib_stored(data) {
  # zlib header + stored deflate blocks + adler32
  let out = []
  # zlib header: CMF=0x78 (deflate, 32k window), FLG=0x01 (check bits, no dict)
  push(out, 120)
  push(out, 1)

  # split into stored blocks of max 65535 bytes
  let pos = 0
  let n = len(data)
  if n == 0 {
    # single empty final block
    push(out, 1) # BFINAL=1, BTYPE=00
    push(out, 0); push(out, 0)
    push(out, 255); push(out, 255)
  }
  while pos < n {
    let remaining = n - pos
    let chunk = remaining
    if chunk > 65535 { chunk = 65535 }
    let is_final = 0
    if pos + chunk >= n { is_final = 1 }
    push(out, is_final) # BFINAL + BTYPE=00
    # LEN (little-endian)
    push(out, chunk % 256)
    push(out, int(chunk / 256) % 256)
    # NLEN
    let nlen = 65535 - chunk
    push(out, nlen % 256)
    push(out, int(nlen / 256) % 256)
    # data
    let i = 0
    while i < chunk {
      push(out, data[pos + i])
      i = i + 1
    }
    pos = pos + chunk
  }

  let ad = _adler32(data)
  let ad_bytes = _u32_to_bytes_be(ad)
  for b in ad_bytes { push(out, b) }
  return out
}

fn qr_to_png_bytes(qr, opts) {
  if qr == nil { return nil }
  let m = qr["matrix"]
  let size = qr["size"]
  let scale = 4
  let border = 4
  if opts != nil and type(opts) == "dictionary" {
    if _has_key(opts, "scale") { scale = int(opts["scale"]) }
    if _has_key(opts, "border") { border = int(opts["border"]) }
  }
  if scale < 1 { scale = 1 }
  if border < 0 { border = 0 }

  let full = (size + border * 2) * scale
  # build raw image rows (grayscale, filter 0 per row)
  let raw = []
  let y = 0
  while y < full {
    push(raw, 0) # filter type 0
    let x = 0
    while x < full {
      let mr = int(y / scale) - border
      let mc = int(x / scale) - border
      let black = false
      if mr >= 0 and mr < size and mc >= 0 and mc < size {
        if m[mr][mc] == 1 { black = true }
      }
      if black { push(raw, 0) }
      else { push(raw, 255) }
      x = x + 1
    }
    y = y + 1
  }

  let idat_data = _zlib_stored(raw)

  let out = []
  # PNG signature
  let sig = [137, 80, 78, 71, 13, 10, 26, 10]
  for b in sig { push(out, b) }

  # IHDR
  let ihdr = []
  let wbytes = _u32_to_bytes_be(full)
  let hbytes = _u32_to_bytes_be(full)
  for b in wbytes { push(ihdr, b) }
  for b in hbytes { push(ihdr, b) }
  push(ihdr, 8) # bit depth
  push(ihdr, 0) # color type grayscale
  push(ihdr, 0) # compression
  push(ihdr, 0) # filter
  push(ihdr, 0) # interlace
  let ihdr_chunk = _png_chunk([73, 72, 68, 82], ihdr) # IHDR
  for b in ihdr_chunk { push(out, b) }

  # IDAT
  let idat_chunk = _png_chunk([73, 68, 65, 84], idat_data) # IDAT
  for b in idat_chunk { push(out, b) }

  # IEND
  let iend_chunk = _png_chunk([73, 69, 78, 68], [])
  for b in iend_chunk { push(out, b) }

  return out
}
