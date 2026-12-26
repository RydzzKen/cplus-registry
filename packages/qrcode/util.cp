# util.cp - bit/byte helpers for qrcode

fn _bxor(a, b) {
  let res = 0
  let bit = 1
  let x = int(a)
  let y = int(b)
  while x > 0 or y > 0 {
    let xb = x % 2
    let yb = y % 2
    if (xb + yb) % 2 == 1 { res = res + bit }
    x = int(x / 2)
    y = int(y / 2)
    bit = bit * 2
  }
  return res
}

fn _band(a, b) {
  let res = 0
  let bit = 1
  let x = int(a)
  let y = int(b)
  while x > 0 and y > 0 {
    let xb = x % 2
    let yb = y % 2
    if xb == 1 and yb == 1 { res = res + bit }
    x = int(x / 2)
    y = int(y / 2)
    bit = bit * 2
  }
  return res
}

fn _bor(a, b) {
  let res = 0
  let bit = 1
  let x = int(a)
  let y = int(b)
  while x > 0 or y > 0 {
    let xb = x % 2
    let yb = y % 2
    if xb == 1 or yb == 1 { res = res + bit }
    x = int(x / 2)
    y = int(y / 2)
    bit = bit * 2
  }
  return res
}

fn _brshift(a, n) {
  let x = int(a)
  let i = 0
  while i < n {
    x = int(x / 2)
    i = i + 1
  }
  return x
}

fn _blshift(a, n) {
  let x = int(a)
  let i = 0
  while i < n {
    x = x * 2
    i = i + 1
  }
  return x
}

fn _bit_get(v, bit_index) {
  # bit_index 0 = LSB
  return _brshift(int(v), bit_index) % 2
}

fn _make_array(n, val) {
  let a = []
  let i = 0
  while i < n {
    push(a, val)
    i = i + 1
  }
  return a
}

fn _make_matrix(size, val) {
  let m = []
  let r = 0
  while r < size {
    push(m, _make_array(size, val))
    r = r + 1
  }
  return m
}

fn _clamp(v, lo, hi) {
  if v < lo { return lo }
  if v > hi { return hi }
  return v
}
