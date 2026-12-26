# ecc.cp - GF(256) and Reed-Solomon for QR code
from "./util.cp" use _bxor
from "./util.cp" use _blshift
from "./util.cp" use _brshift
from "./util.cp" use _make_array

fn _gf_build_tables() {
  # returns {"exp": [...512], "log": [...256]}
  let exp = _make_array(512, 0)
  let log = _make_array(256, 0)
  let x = 1
  let i = 0
  while i < 255 {
    exp[i] = x
    log[x] = i
    # multiply by 2 in GF(256)
    x = x * 2
    if x >= 256 {
      x = _bxor(x, 285) # 285 = 0x11D
    }
    i = i + 1
  }
  # extend exp
  i = 255
  while i < 512 {
    exp[i] = exp[i - 255]
    i = i + 1
  }
  let t = {}
  t["exp"] = exp
  t["log"] = log
  return t
}

let _GF = _gf_build_tables()

fn _gf_mul(a, b) {
  if a == 0 or b == 0 { return 0 }
  let la = _GF["log"][int(a)]
  let lb = _GF["log"][int(b)]
  let idx = la + lb
  if idx >= 255 { idx = idx - 255 }
  return _GF["exp"][idx]
}

fn _rs_poly_mul(p, q) {
  let rlen = len(p) + len(q) - 1
  let r = _make_array(rlen, 0)
  let i = 0
  while i < len(p) {
    let j = 0
    while j < len(q) {
      r[i + j] = _bxor(r[i + j], _gf_mul(p[i], q[j]))
      j = j + 1
    }
    i = i + 1
  }
  return r
}

fn _rs_generator_poly(nsym) {
  let g = [1]
  let i = 0
  while i < nsym {
    let term = [1, _GF["exp"][i]]
    g = _rs_poly_mul(g, term)
    i = i + 1
  }
  return g
}

fn rs_compute(data, nsym) {
  let gen = _rs_generator_poly(nsym)
  let ecc = _make_array(nsym, 0)
  for d in data {
    let factor = _bxor(int(d), ecc[0])
    # shift ecc left by 1
    let i = 0
    while i < nsym - 1 {
      ecc[i] = ecc[i + 1]
      i = i + 1
    }
    ecc[nsym - 1] = 0
    # xor with gen * factor
    i = 0
    while i < nsym {
      ecc[i] = _bxor(ecc[i], _gf_mul(gen[i + 1], factor))
      i = i + 1
    }
  }
  return ecc
}
