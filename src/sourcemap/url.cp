// Source: bun-v1.5.0 src/sourcemap/url.rs | Eco: standalone

pub struct UrlBuf {
    ptr: [*]u8!? = null, len: usize = 0, cap: usize = 0,
    static fn init(): UrlBuf { return UrlBuf{}; }
    ~init() { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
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
}

pub union(enum) PathCow {
    borrowed: []const u8,
    owned: UrlBuf,
    ~init() { switch (_) { .owned => |*buf| buf.~init(), .borrowed => {} } }
    fn slice(): []const u8 { return switch (_) { .borrowed => |s| s, .owned => |b| b.slice() }; }
}

fn changesMeaningInUrl(b: u8): bool { return b == '%' || b == '#' || b == '?'; }
fn needsCommentEscape(b: u8): bool {
    return changesMeaningInUrl(b) || b <= ' ' || b == '"' || b == '\'' || b == '*' || b == ':' || b == '<' || b == '\\' || b >= 0x7F;
}
fn hexUpper(n: u8): u8 { return if (n < 10) '0' + n else 'A' + (n - 10); }
fn hexVal(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    return if (b >= 'a' && b <= 'f') b - 'a' + 10 else null;
}
fn appendEscaped(out: *UrlBuf, path: []const u8, for_comment: bool)! {
    out.ensure(path.len)?;
    for (b of path) {
        if (if (for_comment) needsCommentEscape(b) else changesMeaningInUrl(b)) {
            out.push('%')?; out.push(hexUpper(b >> 4))?; out.push(hexUpper(b & 0x0F))?;
        } else { out.push(b)?; }
    }
}

/// An entry of `sources`. Many tools read it as a path, so it has as few escapes as possible.
pub fn sourceFromPath(path: []const u8): UrlBuf! {
    let source = UrlBuf.init(); appendEscaped(*source, path, false)?; return move source;
}

/// The inverse of `sourceFromPath`.
pub fn pathFromSource(source: []const u8): PathCow! {
    if (std.mem.indexOfScalar(u8, source, '%') == null) return PathCow{ borrowed: source };
    let path = UrlBuf.init(); path.ensure(source.len)?;
    let i: usize = 0;
    while (i < source.len) {
        if (source[i] == '%' && i + 2 < source.len) {
            if (h := hexVal(source[i + 1])) {
                if (l := hexVal(source[i + 2])) {
                    if (changesMeaningInUrl((h << 4) | l)) { path.push((h << 4) | l)?; i += 3; continue; }
                }
            }
        }
        path.push(source[i])?; i += 1;
    }
    return PathCow{ owned: move path };
}

/// Appends a relative `path` to a comment, in which a space, a quote or `*/` ends the URL.
pub fn appendToComment(comment: *UrlBuf, path: []const u8)! { appendEscaped(comment, path, true)?; }
