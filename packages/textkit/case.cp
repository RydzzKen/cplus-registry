fn _is_space(ch) {
    return ch == " " or ch == "\t" or ch == "\n" or ch == "\r"
}

fn _lower_char(ch) {
    let o = ord(ch)
    if o == nil { return ch }
    if o >= 65 and o <= 90 { return chr(o + 32) }
    return ch
}

fn _upper_char(ch) {
    let o = ord(ch)
    if o == nil { return ch }
    if o >= 97 and o <= 122 { return chr(o - 32) }
    return ch
}

fn lower(s) {
    let out = ""
    for ch in str(s) { out = out + _lower_char(ch) }
    return out
}

fn upper(s) {
    let out = ""
    for ch in str(s) { out = out + _upper_char(ch) }
    return out
}

fn title_case(s) {
    let out = ""
    let new_word = true
    for ch in str(s) {
        if _is_space(ch) {
            out = out + ch
            new_word = true
        } else if new_word {
            out = out + _upper_char(ch)
            new_word = false
        } else {
            out = out + _lower_char(ch)
        }
    }
    return out
}

fn snake_case(s) {
    let out = ""
    let prev_us = false
    for ch in str(s) {
        if _is_space(ch) or ch == "-" {
            if not prev_us and len(out) > 0 {
                out = out + "_"
                prev_us = true
            }
        } else {
            out = out + _lower_char(ch)
            prev_us = false
        }
    }
    if len(out) > 0 and substr(out, len(out) - 1, 1) == "_" {
        out = substr(out, 0, len(out) - 1)
    }
    return out
}

fn kebab_case(s) {
    let out = ""
    let prev = false
    for ch in str(s) {
        if _is_space(ch) or ch == "_" {
            if not prev and len(out) > 0 {
                out = out + "-"
                prev = true
            }
        } else {
            out = out + _lower_char(ch)
            prev = false
        }
    }
    if len(out) > 0 and substr(out, len(out) - 1, 1) == "-" {
        out = substr(out, 0, len(out) - 1)
    }
    return out
}
