# encoder.cp - QR matrix builder (byte mode, versions 1-6)
from "./util.cp" use _bxor
from "./util.cp" use _band
from "./util.cp" use _bor
from "./util.cp" use _brshift
from "./util.cp" use _blshift
from "./util.cp" use _bit_get
from "./util.cp" use _make_array
from "./util.cp" use _make_matrix
from "./ecc.cp" use rs_compute

fn _ec_level_bits(level) {
  let l = _upper(level)
  if l == "L" { return 1 } # 01
  if l == "M" { return 0 } # 00
  if l == "Q" { return 3 } # 11
  if l == "H" { return 2 } # 10
  return 0
}

fn _upper(s) {
  let out = ""
  for ch in str(s) {
    let o = ord(ch)
    if o != nil and o >= 97 and o <= 122 { out = out + chr(o - 32) }
    else { out = out + ch }
  }
  return out
}

# Spec per version+level.
# returns {"groups": [[num_blocks, data_cw], ...], "ecc_per_block": n}
# total data cw = sum(num_blocks * data_cw)
fn _spec(version, level) {
  let l = _upper(level)
  if version == 1 {
    if l == "L" { return {"groups": [[1, 19]], "ecc": 7} }
    if l == "M" { return {"groups": [[1, 16]], "ecc": 10} }
    if l == "Q" { return {"groups": [[1, 13]], "ecc": 13} }
    if l == "H" { return {"groups": [[1, 9]], "ecc": 17} }
  }
  if version == 2 {
    if l == "L" { return {"groups": [[1, 34]], "ecc": 10} }
    if l == "M" { return {"groups": [[1, 28]], "ecc": 16} }
    if l == "Q" { return {"groups": [[1, 22]], "ecc": 22} }
    if l == "H" { return {"groups": [[1, 16]], "ecc": 28} }
  }
  if version == 3 {
    if l == "L" { return {"groups": [[1, 55]], "ecc": 15} }
    if l == "M" { return {"groups": [[1, 44]], "ecc": 26} }
    if l == "Q" { return {"groups": [[2, 17]], "ecc": 18} }
    if l == "H" { return {"groups": [[2, 13]], "ecc": 22} }
  }
  if version == 4 {
    if l == "L" { return {"groups": [[1, 80]], "ecc": 20} }
    if l == "M" { return {"groups": [[2, 32]], "ecc": 18} }
    if l == "Q" { return {"groups": [[2, 24]], "ecc": 26} }
    if l == "H" { return {"groups": [[4, 9]], "ecc": 16} }
  }
  if version == 5 {
    if l == "L" { return {"groups": [[1, 108]], "ecc": 26} }
    if l == "M" { return {"groups": [[2, 43]], "ecc": 24} }
    if l == "Q" { return {"groups": [[2, 15], [2, 16]], "ecc": 18} }
    if l == "H" { return {"groups": [[2, 11], [2, 12]], "ecc": 22} }
  }
  if version == 6 {
    if l == "L" { return {"groups": [[2, 68]], "ecc": 18} }
    if l == "M" { return {"groups": [[4, 27]], "ecc": 16} }
    if l == "Q" { return {"groups": [[4, 19]], "ecc": 24} }
    if l == "H" { return {"groups": [[4, 15]], "ecc": 28} }
  }
  return nil
}

fn _spec_total_data(spec) {
  let total = 0
  for g in spec["groups"] {
    total = total + g[0] * g[1]
  }
  return total
}

fn _align_positions(version) {
  if version == 1 { return [] }
  if version == 2 { return [6, 18] }
  if version == 3 { return [6, 22] }
  if version == 4 { return [6, 26] }
  if version == 5 { return [6, 30] }
  if version == 6 { return [6, 34] }
  return []
}

fn _version_size(version) {
  return 17 + version * 4
}

fn _count_bits(n) {
  # number of bits needed for value
  if n <= 0 { return 1 }
  let c = 0
  let v = int(n)
  while v > 0 {
    c = c + 1
    v = int(v / 2)
  }
  return c
}

fn _append_bits(buf, value, length) {
  # append `length` bits of value (MSB first)
  let i = length - 1
  while i >= 0 {
    push(buf, _bit_get(value, i))
    i = i - 1
  }
  return buf
}

fn _bits_to_bytes(bits) {
  let out = []
  let i = 0
  while i < len(bits) {
    let v = 0
    let j = 0
    while j < 8 {
      v = v * 2
      if i + j < len(bits) { v = v + bits[i + j] }
      j = j + 1
    }
    push(out, v)
    i = i + 8
  }
  return out
}

fn _encode_data_bytes(text, version, level) {
  let spec = _spec(version, level)
  if spec == nil { return nil }
  let total_data = _spec_total_data(spec)

  let data = []
  let bytes_list = []
  for ch in str(text) {
    let o = ord(ch)
    if o == nil { o = 63 } # '?'
    # handle basic utf-8? for now treat as byte value < 256
    if o < 0 { o = 0 }
    if o > 255 {
      # encode as UTF-8 bytes
      if o < 2048 {
        push(bytes_list, 192 + int(o / 64))
        push(bytes_list, 128 + (o % 64))
      } else {
        push(bytes_list, 224 + int(o / 4096))
        let rem = o % 4096
        push(bytes_list, 128 + int(rem / 64))
        push(bytes_list, 128 + (rem % 64))
      }
    } else {
      push(bytes_list, o)
    }
  }

  # mode: byte = 0100
  let bits = []
  _append_bits(bits, 4, 4)
  # char count: 8 bits for v1-9
  let count_bits = 8
  if version >= 10 { count_bits = 16 }
  _append_bits(bits, len(bytes_list), count_bits)
  # data
  for b in bytes_list {
    _append_bits(bits, b, 8)
  }

  # terminator
  let cap_bits = total_data * 8
  let term = cap_bits - len(bits)
  if term > 4 { term = 4 }
  let t = 0
  while t < term { push(bits, 0); t = t + 1 }

  # pad to byte
  while len(bits) % 8 != 0 { push(bits, 0) }

  # pad bytes
  let pad = [236, 17] # 0xEC, 0x11
  let pi = 0
  while len(bits) < cap_bits {
    _append_bits(bits, pad[pi % 2], 8)
    pi = pi + 1
  }

  # trim
  if len(bits) > cap_bits {
    let trimmed = []
    let i = 0
    while i < cap_bits { push(trimmed, bits[i]); i = i + 1 }
    bits = trimmed
  }

  return _bits_to_bytes(bits)
}

fn _make_blocks(data_cw, spec) {
  let blocks = []
  let offset = 0
  for g in spec["groups"] {
    let count = g[0]
    let size = g[1]
    let bi = 0
    while bi < count {
      let b = []
      let j = 0
      while j < size {
        push(b, data_cw[offset + j])
        j = j + 1
      }
      push(blocks, b)
      offset = offset + size
      bi = bi + 1
    }
  }
  return blocks
}

fn _interleave(data_cw, spec) {
  let blocks = _make_blocks(data_cw, spec)
  let ecc_blocks = []
  for b in blocks {
    push(ecc_blocks, rs_compute(b, spec["ecc"]))
  }

  let result = []
  # interleave data
  let max_data = 0
  for b in blocks { if len(b) > max_data { max_data = len(b) } }
  let i = 0
  while i < max_data {
    for b in blocks {
      if i < len(b) { push(result, b[i]) }
    }
    i = i + 1
  }
  # interleave ecc
  let max_ecc = spec["ecc"]
  i = 0
  while i < max_ecc {
    for b in ecc_blocks {
      if i < len(b) { push(result, b[i]) }
    }
    i = i + 1
  }
  return result
}

fn _set_module(matrix, reserved, row, col, val, is_reserved) {
  let size = len(matrix)
  if row < 0 or row >= size or col < 0 or col >= size { return }
  matrix[row][col] = val
  if is_reserved { reserved[row][col] = 1 }
}

fn _place_finder(matrix, reserved, row, col) {
  let r = -1
  while r <= 7 {
    let c = -1
    while c <= 7 {
      let rr = row + r
      let cc = col + c
      if rr >= 0 and rr < len(matrix) and cc >= 0 and cc < len(matrix) {
        let val = 0
        let in_outer = (r == -1 or r == 7 or c == -1 or c == 7)
        let in_border = (r == 0 or r == 6 or c == 0 or c == 6)
        let in_inner = (r >= 2 and r <= 4 and c >= 2 and c <= 4)
        if in_outer {
          val = 0 # separator (white)
        } else if in_border or in_inner {
          val = 1
        } else {
          val = 0
        }
        _set_module(matrix, reserved, rr, cc, val, true)
      }
      c = c + 1
    }
    r = r + 1
  }
}

fn _place_timing(matrix, reserved) {
  let size = len(matrix)
  let i = 8
  while i < size - 8 {
    let val = 0
    if i % 2 == 0 { val = 1 }
    if reserved[6][i] == 0 {
      _set_module(matrix, reserved, 6, i, val, true)
    }
    if reserved[i][6] == 0 {
      _set_module(matrix, reserved, i, 6, val, true)
    }
    i = i + 1
  }
}

fn _place_alignment(matrix, reserved, version) {
  let positions = _align_positions(version)
  if len(positions) == 0 { return }
  for row in positions {
    for col in positions {
      # skip if overlaps finder
      let overlaps = false
      if row <= 8 and col <= 8 { overlaps = true }
      if row <= 8 and col >= len(matrix) - 9 { overlaps = true }
      if row >= len(matrix) - 9 and col <= 8 { overlaps = true }
      if overlaps { continue }
      let r = -2
      while r <= 2 {
        let c = -2
        while c <= 2 {
          let val = 0
          let ar = r
          if ar < 0 { ar = -ar }
          let ac = c
          if ac < 0 { ac = -ac }
          if ar == 2 or ac == 2 or (ar == 0 and ac == 0) { val = 1 }
          else { val = 0 }
          _set_module(matrix, reserved, row + r, col + c, val, true)
          c = c + 1
        }
        r = r + 1
      }
    }
  }
}

fn _reserve_format_areas(matrix, reserved) {
  let size = len(matrix)
  # around top-left finder
  let i = 0
  while i <= 8 {
    if i < size {
      if reserved[8][i] == 0 { _set_module(matrix, reserved, 8, i, 0, true) }
      if reserved[i][8] == 0 { _set_module(matrix, reserved, i, 8, 0, true) }
    }
    i = i + 1
  }
  # top-right
  i = 0
  while i < 8 {
    if reserved[8][size - 1 - i] == 0 { _set_module(matrix, reserved, 8, size - 1 - i, 0, true) }
    i = i + 1
  }
  # bottom-left
  i = 0
  while i < 8 {
    if reserved[size - 1 - i][8] == 0 { _set_module(matrix, reserved, size - 1 - i, 8, 0, true) }
    i = i + 1
  }
}

fn _place_dark_module(matrix, reserved, version) {
  let row = 4 * version + 9
  _set_module(matrix, reserved, row, 8, 1, true)
}

fn _place_data(matrix, reserved, data_bytes) {
  let size = len(matrix)
  # build bit stream from bytes
  let bits = []
  for b in data_bytes {
    let i = 7
    while i >= 0 {
      push(bits, _bit_get(b, i))
      i = i - 1
    }
  }

  let bit_idx = 0
  let col = size - 1
  let upward = true
  while col > 0 {
    if col == 6 { col = col - 1 } # skip timing column
    let i = 0
    while i < size {
      let row = i
      if upward { row = size - 1 - i }
      # two columns: col and col-1
      let c = 0
      while c < 2 {
        let cc = col - c
        if cc >= 0 and cc < size {
          if reserved[row][cc] == 0 {
            let val = 0
            if bit_idx < len(bits) { val = bits[bit_idx] }
            matrix[row][cc] = val
            bit_idx = bit_idx + 1
          }
        }
        c = c + 1
      }
      i = i + 1
    }
    upward = not upward
    col = col - 2
  }
}

fn _mask_bit(mask, row, col) {
  if mask == 0 { return (row + col) % 2 == 0 }
  if mask == 1 { return row % 2 == 0 }
  if mask == 2 { return col % 3 == 0 }
  if mask == 3 { return (row + col) % 3 == 0 }
  if mask == 4 { return (int(row / 2) + int(col / 3)) % 2 == 0 }
  if mask == 5 { return ((row * col) % 2) + ((row * col) % 3) == 0 }
  if mask == 6 { return (((row * col) % 2) + ((row * col) % 3)) % 2 == 0 }
  if mask == 7 { return (((row + col) % 2) + ((row * col) % 3)) % 2 == 0 }
  return false
}

fn _apply_mask(matrix, reserved, mask) {
  let size = len(matrix)
  let r = 0
  while r < size {
    let c = 0
    while c < size {
      if reserved[r][c] == 0 {
        if _mask_bit(mask, r, c) {
          if matrix[r][c] == 1 { matrix[r][c] = 0 }
          else { matrix[r][c] = 1 }
        }
      }
      c = c + 1
    }
    r = r + 1
  }
}

fn _format_bits(level, mask) {
  let ec = _ec_level_bits(level)
  let data = ec * 8 + mask # 5 bits: ec(2) + mask(3)
  # BCH(15,5)
  let d = data
  let g = 1335 # 10100110111
  let v = d * 1024 # shift left 10
  # polynomial division
  let val = v
  # find highest bit of val
  fn high_bit(x) {
    let hb = 0
    let t = 1
    let i = 0
    while t <= x {
      hb = i
      t = t * 2
      i = i + 1
    }
    return hb
  }
  let gv = g
  while high_bit(val) >= high_bit(gv) and val != 0 {
    let shift = high_bit(val) - high_bit(gv)
    val = _bxor(val, _blshift(gv, shift))
  }
  let rem = val
  let bits15 = d * 1024 + rem
  # xor mask 101010000010010
  bits15 = _bxor(bits15, 21522)
  return bits15
}

fn _place_format(matrix, level, mask) {
  let size = len(matrix)
  let bits = _format_bits(level, mask)
  # bit 14 is MSB
  fn getb(i) { return _bit_get(bits, 14 - i) }

  # around top-left
  # positions along row 8
  let pos_a = [
    [8,0],[8,1],[8,2],[8,3],[8,4],[8,5],[7,8],[8,8],[8,7],[8,6],[8,5]
  ]
  # standard positions
  # (row,col) for bits 0..14
  let positions1 = [
    [8,0],[8,1],[8,2],[8,3],[8,4],[8,5],[8,7],[8,8],[7,8],[5,8],[4,8],[3,8],[2,8],[1,8],[0,8]
  ]
  let positions2 = [
    [8,size-1],[8,size-2],[8,size-3],[8,size-4],[8,size-5],[8,size-6],[8,size-7],[8,size-8],
    [size-7,8],[size-6,8],[size-5,8],[size-4,8],[size-3,8],[size-2,8],[size-1,8]
  ]
  let i = 0
  while i < 15 {
    let b = getb(i)
    let p1 = positions1[i]
    matrix[p1[0]][p1[1]] = b
    let p2 = positions2[i]
    matrix[p2[0]][p2[1]] = b
    i = i + 1
  }
}

fn _penalty_score(matrix) {
  let size = len(matrix)
  let score = 0

  # Rule 1: runs of same color >= 5
  let r = 0
  while r < size {
    let run_color = -1
    let run_len = 0
    let c = 0
    while c < size {
      let v = matrix[r][c]
      if v == run_color {
        run_len = run_len + 1
      } else {
        if run_len >= 5 { score = score + 3 + (run_len - 5) }
        run_color = v
        run_len = 1
      }
      c = c + 1
    }
    if run_len >= 5 { score = score + 3 + (run_len - 5) }
    r = r + 1
  }
  # columns
  let c = 0
  while c < size {
    let run_color = -1
    let run_len = 0
    let rr = 0
    while rr < size {
      let v = matrix[rr][c]
      if v == run_color {
        run_len = run_len + 1
      } else {
        if run_len >= 5 { score = score + 3 + (run_len - 5) }
        run_color = v
        run_len = 1
      }
      rr = rr + 1
    }
    if run_len >= 5 { score = score + 3 + (run_len - 5) }
    c = c + 1
  }

  # Rule 2: 2x2 blocks
  r = 0
  while r < size - 1 {
    c = 0
    while c < size - 1 {
      let v = matrix[r][c]
      if v == matrix[r][c+1] and v == matrix[r+1][c] and v == matrix[r+1][c+1] {
        score = score + 3
      }
      c = c + 1
    }
    r = r + 1
  }

  # Rule 4: dark ratio
  let dark = 0
  r = 0
  while r < size {
    c = 0
    while c < size {
      if matrix[r][c] == 1 { dark = dark + 1 }
      c = c + 1
    }
    r = r + 1
  }
  let total = size * size
  let pct = int(dark * 100 / total)
  let prev5 = int(pct / 5) * 5
  let next5 = prev5 + 5
  let d1 = prev5 - 50
  if d1 < 0 { d1 = -d1 }
  let d2 = next5 - 50
  if d2 < 0 { d2 = -d2 }
  let m = int(d1 / 5)
  let m2 = int(d2 / 5)
  if m2 < m { m = m2 }
  score = score + m * 10

  return score
}

fn _clone_matrix(m) {
  let out = []
  for row in m {
    let nr = []
    for v in row { push(nr, v) }
    push(out, nr)
  }
  return out
}

fn build_qr(text, level) {
  let lvl = _upper(level)
  if lvl != "L" and lvl != "M" and lvl != "Q" and lvl != "H" { lvl = "M" }

  # choose version
  let version = 0
  let v = 1
  while v <= 6 {
    let spec = _spec(v, lvl)
    if spec != nil {
      let cap = _spec_total_data(spec)
      # estimate bytes needed (rough: 4 + 8 + len*8 bits)
      let bytes_list_len = 0
      for ch in str(text) {
        let o = ord(ch)
        if o == nil { o = 63 }
        if o > 255 { bytes_list_len = bytes_list_len + 3 }
        else { bytes_list_len = bytes_list_len + 1 }
      }
      let needed = 4 + 8 + bytes_list_len * 8
      let available = cap * 8
      if needed <= available {
        version = v
        break
      }
    }
    v = v + 1
  }
  if version == 0 { return nil }

  let spec = _spec(version, lvl)
  let data = _encode_data_bytes(text, version, lvl)
  if data == nil { return nil }
  let full = _interleave(data, spec)

  let size = _version_size(version)
  let matrix = _make_matrix(size, 0)
  let reserved = _make_matrix(size, 0)

  _place_finder(matrix, reserved, 0, 0)
  _place_finder(matrix, reserved, 0, size - 7)
  _place_finder(matrix, reserved, size - 7, 0)
  _place_timing(matrix, reserved)
  _place_alignment(matrix, reserved, version)
  _reserve_format_areas(matrix, reserved)
  _place_dark_module(matrix, reserved, version)
  _place_data(matrix, reserved, full)

  # choose best mask
  let best_mask = 0
  let best_score = -1
  let best_matrix = nil
  let m = 0
  while m <= 7 {
    let trial = _clone_matrix(matrix)
    _apply_mask(trial, reserved, m)
    _place_format(trial, lvl, m)
    let sc = _penalty_score(trial)
    if best_score < 0 or sc < best_score {
      best_score = sc
      best_mask = m
      best_matrix = trial
    }
    m = m + 1
  }

  let qr = {}
  qr["version"] = version
  qr["size"] = size
  qr["error_correction"] = lvl
  qr["mask"] = best_mask
  qr["matrix"] = best_matrix
  qr["text"] = str(text)
  qr["mode"] = "byte"
  return qr
}
