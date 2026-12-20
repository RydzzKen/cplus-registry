fn _is_alpha_num(ch) {
    let o = ord(ch)
    if o == nil { return false }
    if o >= 48 and o <= 57 { return true }
    if o >= 65 and o <= 90 { return true }
    if o >= 97 and o <= 122 { return true }
    return false
}

fn _lower_char(ch) {
    let o = ord(ch)
    if o == nil { return ch }
    if o >= 65 and o <= 90 { return chr(o + 32) }
    return ch
}

fn slugify(s) {
    let out = ""
    let dash = false
    for ch in str(s) {
        if _is_alpha_num(ch) {
            out = out + _lower_char(ch)
            dash = false
        } else {
            if not dash and len(out) > 0 {
                out = out + "-"
                dash = true
            }
        }
    }
    if len(out) > 0 and substr(out, len(out) - 1, 1) == "-" {
        out = substr(out, 0, len(out) - 1)
    }
    return out
}
