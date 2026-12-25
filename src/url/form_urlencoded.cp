// Source: bun-v1.5.0 src/url/form_urlencoded.rs | Eco: standalone
// <https://url.spec.whatwg.org/#application/x-www-form-urlencoded>

pub struct FormBuf {
    ptr: [*]u8!? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn init(): FormBuf { return FormBuf{}; }

    ~init() {
        if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }

    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len] }; return ""; }

    fn ensure(*_, extra: usize)! {
        const needed = _.len + extra;
        if (needed <= _.cap) return;
        let next_cap = if (_.cap == 0) @as(usize, 64) else _.cap * 2;
        while (next_cap < needed) next_cap *= 2;
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, next_cap)?;
            if (p := _.ptr) { if (_.len > 0) @memcpy(mem[0.._.len], p[0.._.len]); std.heap.c_allocator.free(p[0.._.cap]); }
            _.ptr = mem.ptr; _.cap = next_cap;
        }
    }

    fn push(*_, b: u8)! { _.ensure(1)?; if (p := _.ptr) { let q = p; unsafe { q[_.len] = b; } _.len += 1; } }

    fn append(*_, data: []const u8)! {
        if (data.len == 0) return;
        _.ensure(data.len)?;
        if (p := _.ptr) { unsafe { @memcpy(p[_.len .. _.len + data.len], data); } _.len += data.len; }
    }
}

pub struct FormPair {
    name: []const u8,
    value: []const u8,
}

fn hexUpper(n: u8): u8 { return if (n < 10) '0' + n else 'A' + (n - 10); }

fn hexVal(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    return null;
}

fn decodesToItself(b: u8): bool { return b != '%' && b != '+'; }

fn isFormUnescaped(b: u8): bool {
    return b == '*' || b == '-' || b == '.' || b == '_' ||
        (b >= '0' && b <= '9') || (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z');
}

/// Decodes a single `application/x-www-form-urlencoded` key or value component.
pub fn decodeComponent(part: []const u8): FormBuf! {
    let out = FormBuf.init();
    out.ensure(part.len)?;
    let all_self = true;
    for (b of part) { if (!decodesToItself(b)) { all_self = false; break; } }
    if (all_self) {
        out.append(part)?;
    } else {
        let i: usize = 0;
        while (i < part.len) {
            const b = part[i];
            if (b == '%' && i + 2 < part.len) {
                if (hi := hexVal(part[i + 1])) {
                    if (lo := hexVal(part[i + 2])) {
                        out.push((hi << 4) | lo)?;
                        i += 3;
                        continue;
                    }
                }
            }
            out.push(if (b == '+') ' ' else b)?;
            i += 1;
        }
    }
    return move out;
}

/// Parses `application/x-www-form-urlencoded` bytes and invokes `each(ctx, name, value)` per pair.
pub fn parse(input: []const u8, ctx: *!, each: *const fn (*!, []const u8, []const u8) bool)! {
    let start: usize = 0;
    while (start < input.len) {
        let end = start;
        while (end < input.len && input[end] != '&') : (end += 1) {}
        if (end > start) {
            const pair = input[start..end];
            let eq = pair.len;
            let k: usize = 0;
            while (k < pair.len) : (k += 1) { if (pair[k] == '=') { eq = k; break; } }
            const raw_name = pair[0..eq];
            const raw_val = if (eq < pair.len) pair[eq + 1 ..] else "";
            const name_buf = decodeComponent(raw_name)?;
            const val_buf = decodeComponent(raw_val)?;
            if (!each(ctx, name_buf.slice(), val_buf.slice())) return;
        }
        start = end + 1;
    }
}

fn encodedPartLen(part: []const u8): usize {
    let total: usize = 0;
    for (b of part) {
        total += if (isFormUnescaped(b) || b == ' ') @as(usize, 1) else @as(usize, 3);
    }
    return total;
}

pub fn serializedLength(pairs: []const FormPair): usize {
    if (pairs.len == 0) return 0;
    let total: usize = pairs.len * 2 - 1;
    for (p of pairs) { total += encodedPartLen(p.name) + encodedPartLen(p.value); }
    return total;
}

fn encodePart(part: []const u8, out: *FormBuf)! {
    for (b of part) {
        if (isFormUnescaped(b)) { out.push(b)?; }
        else if (b == ' ') { out.push('+')?; }
        else { out.push('%')?; out.push(hexUpper(b >> 4))?; out.push(hexUpper(b & 0x0F))?; }
    }
}

pub fn serializeToBuf(pairs: []const FormPair): FormBuf! {
    let out = FormBuf.init();
    out.ensure(serializedLength(pairs))?;
    let i: usize = 0;
    while (i < pairs.len) : (i += 1) {
        if (i > 0) out.push('&')?;
        encodePart(pairs[i].name, *out)?;
        out.push('=')?;
        encodePart(pairs[i].value, *out)?;
    }
    return move out;
}
