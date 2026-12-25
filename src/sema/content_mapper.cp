// Source: bun-v1.5.0 src/sema/content_mapper.rs | Eco: standalone
//! Content mappers, new in TypeScript 7.1. A content mapper is a program that turns a file TypeScript can't read, such as
//! a `.vue` file, into TypeScript. A `tsconfig.json` lists them under `contentMappers`. Errors in the generated text are
//! reported at the matching position in the original file.
//!
//! A port of `internal/contentmapper`, `internal/spanmap` and `tspath/extensionrewrite.go`.
//!
//! Nothing here starts a process. A `Transport` does that, and a program only has one if the person who started the
//! check asked for it. Every response is untrusted: each offset is checked against the text it points into before it's
//! used, and no allocation is sized from a number in a response.
pub const INITIALIZE_TIMEOUT_SECONDS: u32 = 5;
pub const MAX_CONTENT_MAPPER_FAILURES: u32 = 5;
pub const FEATURE_MASK: i32 = (1 << 20) - 1;
pub const SUPPORTED_VIRTUAL_EXTENSIONS: [9][]const u8 = [
    ".js", ".jsx", ".mjs", ".cjs", ".ts", ".tsx", ".mts", ".cts", ".json",
];
// ───────────────────────────── RAII Containers ─────────────────────────────
pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,
    static fn fromSlice(s: []const u8): ByteBuf { let b = ByteBuf{}; b.appendSlice(s); return b; }
    static fn concat2(a: []const u8, b: []const u8): ByteBuf {
        let out = ByteBuf{};
        out.ensureCap(a.len + b.len);
        out.appendSlice(a);
        out.appendSlice(b);
        return out;
    }
    static fn concat3(a: []const u8, b: []const u8, c: []const u8): ByteBuf {
        let out = ByteBuf{};
        out.ensureCap(a.len + b.len + c.len);
        out.appendSlice(a);
        out.appendSlice(b);
        out.appendSlice(c);
        return out;
    }
    static fn concat4(a: []const u8, b: []const u8, c: []const u8, d: []const u8): ByteBuf {
        let out = ByteBuf{};
        out.ensureCap(a.len + b.len + c.len + d.len);
        out.appendSlice(a);
        out.appendSlice(b);
        out.appendSlice(c);
        out.appendSlice(d);
        return out;
    }
    fn clone(): ByteBuf { return ByteBuf.fromSlice(_.slice()); }
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 16) 16 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, b: u8) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = b; } _.len_val += 1; }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe { let p = _.ptr.?; @memcpy(p[_.len_val..(_.len_val + s.len)], s); }
        _.len_val += s.len;
    }
    fn drainFront(*_, n: usize) {
        if (n == 0) return;
        if (n >= _.len_val) { _.len_val = 0; return; }
        const rem = _.len_val - n;
        unsafe { let p = _.ptr.?; let i: usize = 0; while (i < rem) : (i += 1) { p[i] = p[i + n]; } }
        _.len_val = rem;
    }
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]u8 = undefined; return empty[0..0]; }
    fn len(): usize { return _.len_val; } fn isEmpty(): bool { return _.len_val == 0; } fn clear(*_) { _.len_val = 0; }
    fn take(*_): ByteBuf {
        const out = ByteBuf{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
        return out;
    }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}
pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = val; } _.len_val += 1; }
    fn swapRemove(*_, index: usize): T {
        const val = unsafe { _.ptr.?[index] };
        _.len_val -= 1;
        if (index < _.len_val) { unsafe { _.ptr.?[index] = _.ptr.?[_.len_val]; } }
        return val;
    }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]T = undefined; return empty[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]T = undefined; return empty[0..0]; }
    fn get(index: usize): T { return unsafe { _.ptr.?[index] }; }
    fn set(*_, index: usize, val: T) { unsafe { _.ptr.?[index] = val; } }
    fn len(): usize { return _.len_val; } fn isEmpty(): bool { return _.len_val == 0; } fn clear(*_) { _.len_val = 0; }
    fn takeAll(*_): List<T> {
        const out = List<T>{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
        return out;
    }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}
pub struct ByteBufList {
    ptr: ([*]ByteBuf!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(ByteBuf, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move val: ByteBuf) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = move val; } _.len_val += 1; }
    fn pushSlice(*_, s: []const u8) { _.push(ByteBuf.fromSlice(s)); }
    fn slice(): []const ByteBuf { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]ByteBuf = undefined; return empty[0..0]; }
    fn getSlice(index: usize): []const u8 { return unsafe { _.ptr.?[index].slice() }; }
    fn len(): usize { return _.len_val; } fn isEmpty(): bool { return _.len_val == 0; }
    fn clone(): ByteBufList {
        let out = ByteBufList{}; let i: usize = 0;
        while (i < _.len_val) : (i += 1) { out.pushSlice(_.getSlice(i)); }
        return out;
    }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub struct BytePair {
    first: ByteBuf = ByteBuf{}, second: ByteBuf = ByteBuf{},
    fn clone(): BytePair { return BytePair{ first: _.first.clone(), second: _.second.clone() }; }
    ~init() { _.first.~init(); _.second.~init(); }
}
pub struct BytePairList {
    ptr: ([*]BytePair!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(BytePair, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move pair: BytePair) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = move pair; } _.len_val += 1; }
    fn slice(): []const BytePair { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]BytePair = undefined; return empty[0..0]; }
    fn len(): usize { return _.len_val; }
    fn clone(): BytePairList {
        let out = BytePairList{}; let i: usize = 0;
        while (i < _.len_val) : (i += 1) { unsafe { out.push(_.ptr.?[i].clone()); } }
        return out;
    }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
// ───────────────────────────── Byte, ASCII & Number Helpers ─────────────────────────────
fn cmBytesEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}
fn cmAsciiLower(c: u8): u8 { if (c >= 'A' && c <= 'Z') return c + 32; return c; }
fn cmEqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (cmAsciiLower(a[i]) != cmAsciiLower(b[i])) return false; }
    return true;
}
fn cmIndexOfChar(s: []const u8, ch: u8): usize? { let i: usize = 0; while (i < s.len) : (i += 1) { if (s[i] == ch) return i; } return null; }
fn cmIndexOfAny(s: []const u8, chars: []const u8): usize? {
    let i: usize = 0;
    while (i < s.len) : (i += 1) { let j: usize = 0; while (j < chars.len) : (j += 1) { if (s[i] == chars[j]) return i; } }
    return null;
}
fn cmWithoutTrailingSlash(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 0 && (path[end - 1] == '/' || path[end - 1] == '\\')) { end -= 1; }
    return path[0..end];
}
fn cmTrimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) { start += 1; }
    let end = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) { end -= 1; }
    return s[start..end];
}
fn cmStripPrefix(s: []const u8, prefix: []const u8): ([]const u8)? {
    if (prefix.len > s.len) return null;
    if (!cmBytesEql(s[0..prefix.len], prefix)) return null;
    return s[prefix.len..s.len];
}
fn cmIsAscii(s: []const u8): bool { let i: usize = 0; while (i < s.len) : (i += 1) { if (s[i] >= 0x80) return false; } return true; }
fn cmFormatU64(val: u64): ByteBuf {
    let tmp: [24]u8 = undefined; let idx: usize = 24; let v = val;
    if (v == 0) { return ByteBuf.fromSlice("0"); }
    while (v > 0) { idx -= 1; tmp[idx] = ('0' as u8) + ((v % 10) as u8); v /= 10; }
    return ByteBuf.fromSlice(tmp[idx..24]);
}
fn cmFormatI64(val: i64): ByteBuf {
    if (val >= 0) return cmFormatU64(val as u64);
    let out = ByteBuf.fromSlice("-");
    const mag: u64 = if (val == -9223372036854775808) 9223372036854775808 else ((-val) as u64);
    const digits = cmFormatU64(mag);
    out.appendSlice(digits.slice());
    return out;
}
fn cmFormatI32(val: i32): ByteBuf { return cmFormatI64(val as i64); }
fn cmFormatU32(val: u32): ByteBuf { return cmFormatU64(val as u64); }
fn cmFormatUsize(val: usize): ByteBuf { return cmFormatU64(val as u64); }
fn cmFormatU8(val: u8): ByteBuf { return cmFormatU64(val as u64); }
fn cmHexDigit(n: u8): u8 { if (n < 10) return ('0' as u8) + n; return ('a' as u8) + (n - 10); }
fn cmAppendHexEscape(out: *ByteBuf, b: u8) {
    out.push('\\');
    out.push('x');
    out.push(cmHexDigit((b >> 4) & 0x0F));
    out.push(cmHexDigit(b & 0x0F));
}
pub struct Utf8CharStep { cp: u32 = 0, size: usize = 1, valid: bool = true, }
fn cmDecodeUtf8(text: []const u8, at: usize): Utf8CharStep {
    const b0 = text[at];
    if (b0 < 0x80) return Utf8CharStep{ cp: b0 as u32, size: 1, valid: true };
    if ((b0 & 0xE0) == 0xC0 && at + 1 < text.len) {
        const b1 = text[at + 1];
        if ((b1 & 0xC0) == 0x80) {
            const cp = (((b0 & 0x1F) as u32) << 6) | ((b1 & 0x3F) as u32);
            if (cp >= 0x80) return Utf8CharStep{ cp: cp, size: 2, valid: true };
        }
    } else if ((b0 & 0xF0) == 0xE0 && at + 2 < text.len) { const b1 = text[at + 1]; const b2 = text[at + 2];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            const cp = (((b0 & 0x0F) as u32) << 12) | (((b1 & 0x3F) as u32) << 6) | ((b2 & 0x3F) as u32);
            if (cp >= 0x800 && !(cp >= 0xD800 && cp <= 0xDFFF)) { return Utf8CharStep{ cp: cp, size: 3, valid: true }; }
        }
    } else if ((b0 & 0xF8) == 0xF0 && at + 3 < text.len) { const b1 = text[at + 1]; const b2 = text[at + 2]; const b3 = text[at + 3];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            const cp = (((b0 & 0x07) as u32) << 18)
                | (((b1 & 0x3F) as u32) << 12)
                | (((b2 & 0x3F) as u32) << 6)
                | ((b3 & 0x3F) as u32);
            if (cp >= 0x10000 && cp <= 0x10FFFF) { return Utf8CharStep{ cp: cp, size: 4, valid: true }; }
        }
    }
    return Utf8CharStep{ cp: 0xFFFD, size: 1, valid: false };
}
fn cmIsControl(cp: u32): bool { return cp < 0x20 || (cp >= 0x7F && cp <= 0x9F); }
fn cmIsWhitespaceOnly(s: []const u8): bool {
    let at: usize = 0;
    while (at < s.len) {
        const step = cmDecodeUtf8(s, at); const cp = step.cp;
        const is_ws = cp == 0x20 || cp == 0x09 || cp == 0x0A || cp == 0x0B || cp == 0x0C || cp == 0x0D
            || cp == 0x85 || cp == 0xA0 || cp == 0x1680
            || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x2028 || cp == 0x2029
            || cp == 0x202F || cp == 0x205F || cp == 0x3000;
        if (!is_ws) return false;
        at += step.size;
    }
    return true;
}
// ───────────────────────────── Resolve, Problem & JSON Standalone Model ─────────────────────────────
pub enum CaseSensitivity: u8 { Sensitive, Insensitive, }
pub enum ConfigLocation: u8 { Nowhere, ContentMappersKey, }
pub struct ProblemChain {
    level: u8 = 0, code: u32 = 0, args: ByteBufList = ByteBufList{},
    ~init() { _.args.~init(); }
}
pub struct ProblemChainList {
    ptr: ([*]ProblemChain!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 4) 4 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(ProblemChain, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: ProblemChain) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = move item; } _.len_val += 1; }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub struct Problem {
    code: u32 = 0, args: ByteBufList = ByteBufList{}, location: ConfigLocation = .Nowhere, chain: ProblemChainList = ProblemChainList{},
    static fn create(code: u32, args: []const []const u8, location: ConfigLocation): Problem {
        let p = Problem{ code: code, location: location }; let i: usize = 0;
        while (i < args.len) : (i += 1) { p.args.pushSlice(args[i]); }
        return p;
    }
    fn withDetail(*_, level: u8, code: u32, args: []const []const u8) {
        let item = ProblemChain{ level: level, code: code }; let i: usize = 0;
        while (i < args.len) : (i += 1) { item.args.pushSlice(args[i]); }
        _.chain.push(move item);
    }
    ~init() { _.args.~init(); _.chain.~init(); }
}
pub struct ProblemList {
    ptr: ([*]Problem!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(Problem, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: Problem) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = move item; } _.len_val += 1; }
    fn takeAll(*_): ProblemList {
        const out = ProblemList{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
        return out;
    }
    fn len(): usize { return _.len_val; }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub struct JsonList {
    ptr: ([*]Json!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(Json, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move val: Json) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = move val; } _.len_val += 1; }
    fn slice(): []const Json { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]Json = undefined; return empty[0..0]; }
    fn len(): usize { return _.len_val; }
    fn clone(): JsonList {
        let out = JsonList{}; let i: usize = 0;
        while (i < _.len_val) : (i += 1) { unsafe { out.push(_.ptr.?[i].clone()); } }
        return out;
    }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub struct JsonPair {
    key: ByteBuf = ByteBuf{}, value: Json = Json{ .null_val = {} },
    fn clone(): JsonPair { return JsonPair{ key: _.key.clone(), value: _.value.clone() }; }
    ~init() { _.key.~init(); _.value.~init(); }
}
pub struct JsonPairList {
    ptr: ([*]JsonPair!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(JsonPair, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move pair: JsonPair) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = move pair; } _.len_val += 1; }
    fn slice(): []const JsonPair { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]JsonPair = undefined; return empty[0..0]; }
    fn swapRemoveValue(*_, index: usize): Json {
        unsafe {
            let p = _.ptr.?;
            p[index].key.~init();
            const val = move p[index].value;
            _.len_val -= 1;
            if (index < _.len_val) { p[index] = move p[_.len_val]; }
            return val;
        }
    }
    fn len(): usize { return _.len_val; }
    fn clone(): JsonPairList {
        let out = JsonPairList{}; let i: usize = 0;
        while (i < _.len_val) : (i += 1) { unsafe { out.push(_.ptr.?[i].clone()); } }
        return out;
    }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub union(enum) Json {
    null_val: void, bool_val: bool, number_val: f64, string_val: ByteBuf, array_val: JsonList, object_val: JsonPairList,
    static fn fromStr(s: []const u8): Json { return Json{ .string_val = ByteBuf.fromSlice(s) }; }
    fn isNull(): bool { switch (_) { .null_val => return true, else => return false } }
    fn asStr(): ([]const u8)? { switch (_) { .string_val s => return s.slice(), else => return null, } }
    fn asArray(): ([]const Json)? { switch (_) { .array_val a => return a.slice(), else => return null, } }
    fn asObject(): ([]const JsonPair)? { switch (_) { .object_val o => return o.slice(), else => return null, } }
    fn getField(name: []const u8): (*const Json!)? {
        const pairs = _.asObject();
        if (ps := pairs) {
            let i: usize = ps.len;
            while (i > 0) { i -= 1; if (cmBytesEql(ps[i].key.slice(), name)) { return unsafe { &ps[i].value }; } }
        }
        return null;
    }
    fn clone(): Json {
        switch (_) {
            .null_val => return Json{ .null_val = {} },
            .bool_val b => return Json{ .bool_val = b },
            .number_val n => return Json{ .number_val = n },
            .string_val s => return Json{ .string_val = s.clone() },
            .array_val a => return Json{ .array_val = a.clone() },
            .object_val o => return Json{ .object_val = o.clone() },
        }
    }
    fn stringify(out: *ByteBuf) {
        switch (_) {
            .null_val => out.appendSlice("null"),
            .bool_val b => out.appendSlice(if (b) "true" else "false"),
            .number_val n => {
                let buf: [64]u8 = undefined;
                const formatted = std.fmt.bufPrint(&buf, "{d}", .{n}) catch "0";
                out.appendSlice(formatted);
            }
            .string_val s => {
                out.push('"');
                const bytes = s.slice(); let i: usize = 0;
                while (i < bytes.len) : (i += 1) {
                    const ch = bytes[i];
                    if (ch == '"') {
                        out.appendSlice("\\\"");
                    } else if (ch == '\\') { out.appendSlice("\\\\");
                    } else if (ch == '\n') { out.appendSlice("\\n");
                    } else if (ch == '\r') { out.appendSlice("\\r");
                    } else if (ch == '\t') { out.appendSlice("\\t");
                    } else if (ch < 0x20) {
                        out.appendSlice("\\u00");
                        out.push(cmHexDigit((ch >> 4) & 0x0F));
                        out.push(cmHexDigit(ch & 0x0F));
                    } else { out.push(ch); }
                }
                out.push('"');
            }
            .array_val a => {
                out.push('[');
                const items = a.slice(); let i: usize = 0;
                while (i < items.len) : (i += 1) { if (i > 0) out.push(','); items[i].stringify(out); }
                out.push(']');
            }
            .object_val o => {
                out.push('{');
                const pairs = o.slice(); let i: usize = 0;
                while (i < pairs.len) : (i += 1) {
                    if (i > 0) out.push(',');
                    const key_j = Json.fromStr(pairs[i].key.slice());
                    key_j.stringify(out);
                    out.push(':');
                    pairs[i].value.stringify(out);
                }
                out.push('}');
            }
        }
    }
    ~init() { switch (*_) { .string_val *s => s.~init(), .array_val *a => a.~init(), .object_val *o => o.~init(), else => {}, } }
}
fn jsonMember(name: []const u8, move val: Json): JsonPair { return JsonPair{ key: ByteBuf.fromSlice(name), value: move val }; }
// ───────────────────────────── Path Helpers ─────────────────────────────
fn equateStringCaseInsensitive(a: []const u8, b: []const u8): bool { return cmEqIgnoreAsciiCase(a, b); }
fn fileExtensionIs(path: []const u8, extension: []const u8): bool {
    if (path.len <= extension.len) return false;
    return cmBytesEql(path[(path.len - extension.len)..path.len], extension);
}
fn isDeclarationFileName(path: []const u8): bool {
    const decls: [3][]const u8 = [".d.ts", ".d.mts", ".d.cts"];
    let i: usize = 0;
    while (i < decls.len) : (i += 1) {
        if (path.len > decls[i].len && cmEqIgnoreAsciiCase(path[(path.len - decls[i].len)..path.len], decls[i])) { return true; }
    }
    return false;
}
fn hasTsImplementationExtension(path: []const u8): bool {
    const exts: [4][]const u8 = [".ts", ".tsx", ".mts", ".cts"];
    let i: usize = 0;
    while (i < exts.len) : (i += 1) {
        if (path.len > exts[i].len && cmEqIgnoreAsciiCase(path[(path.len - exts[i].len)..path.len], exts[i])) { return true; }
    }
    return false;
}
fn isRootedDiskPath(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/' || path[0] == '\\') return true;
    if (path.len >= 3 && ((path[0] >= 'a' && path[0] <= 'z') || (path[0] >= 'A' && path[0] <= 'Z')) && path[1] == ':' && (path[2] == '/' || path[2] == '\\')) {
        return true;
    }
    return false;
}
fn pathIsRelative(path: []const u8): bool {
    if (cmBytesEql(path, ".") || cmBytesEql(path, "..")) return true;
    if (path.len >= 2 && path[0] == '.' && (path[1] == '/' || path[1] == '\\')) return true;
    if (path.len >= 3 && path[0] == '.' && path[1] == '.' && (path[2] == '/' || path[2] == '\\')) return true;
    return false;
}
fn parentDirectory(path: []const u8): []const u8 {
    let i: usize = path.len;
    while (i > 0) { i -= 1; if (path[i] == '/' || path[i] == '\\') return path[0..i]; }
    let empty: [0]u8 = undefined;
    return empty[0..0];
}
fn joinPath(base: []const u8, rel: []const u8): ByteBuf {
    if (base.len == 0) return ByteBuf.fromSlice(rel);
    if (rel.len == 0) return ByteBuf.fromSlice(base);
    if (base[base.len - 1] == '/' || base[base.len - 1] == '\\') { return ByteBuf.concat2(base, rel); }
    return ByteBuf.concat3(base, "/", rel);
}
fn toPath(s: []const u8, case_sensitivity: CaseSensitivity): ByteBuf {
    if (case_sensitivity == .Sensitive) return ByteBuf.fromSlice(s);
    let out = ByteBuf{};
    out.ensureCap(s.len);
    let i: usize = 0;
    while (i < s.len) : (i += 1) { out.push(cmAsciiLower(s[i])); }
    return out;
}
fn displayedPath(path: []const u8): ByteBuf { return ByteBuf.fromSlice(path); }
pub struct SpecMatcher {
    specs: ByteBufList = ByteBufList{}, base_directory: ByteBuf = ByteBuf{}, case_sensitivity: CaseSensitivity = .Sensitive,
    static fn ofInclude(specs: *const ByteBufList!, base_directory: []const u8, case_sensitivity: CaseSensitivity): SpecMatcher? {
        if (unsafe { specs.isEmpty() }) return null;
        return SpecMatcher{
            specs: unsafe { specs.clone() },
            base_directory: ByteBuf.fromSlice(base_directory), case_sensitivity: case_sensitivity,
        };
    }
    fn matchesFileName(file_name: []const u8): bool {
        let i: usize = 0;
        while (i < _.specs.len()) : (i += 1) {
            const spec = _.specs.getSlice(i);
            if (cmBytesEql(spec, "**/*") || cmBytesEql(spec, "*")) return true;
            const full = joinPath(_.base_directory.slice(), spec); const full_s = full.slice();
            if (equalCase(file_name, full_s, _.case_sensitivity)) return true;
            if (file_name.len >= full_s.len && equalCase(file_name[0..full_s.len], full_s, _.case_sensitivity)) { return true; }
        }
        return false;
    }
    fn clone(): SpecMatcher {
        return SpecMatcher{ specs: _.specs.clone(), base_directory: _.base_directory.clone(), case_sensitivity: _.case_sensitivity, };
    }
    ~init() { _.specs.~init(); _.base_directory.~init(); }
}
// ───────────────────────────── Mapper, FileMatcher & ExtensionRewrite ─────────────────────────────
/// `contentmapper.Mapper`: an entry of `contentMappers`, with what its package's `package.json` says about it.
pub struct Mapper {
    package: ByteBuf = ByteBuf{}, extensions: ByteBufList = ByteBufList{}, include: ByteBufList? = null,
    output_extensions: BytePairList = BytePairList{}, options: Json? = null, name: ByteBuf = ByteBuf{}, version: ByteBuf = ByteBuf{},
    exec: ByteBufList = ByteBufList{}, dynamic_config: bool = false, package_directory: ByteBuf = ByteBuf{},
    /// `Identity`: `name@version`, or the name if the package has no version.
    fn identity(): ByteBuf { if (_.version.isEmpty()) return _.name.clone(); return ByteBuf.concat3(_.name.slice(), "@", _.version.slice()); }
    ~init() {
        _.package.~init(); _.extensions.~init();
        if (_.include != null) { let inc = _.include.?; inc.~init(); _.include = null; }
        _.output_extensions.~init();
        if (_.options != null) { let opt = _.options.?; opt.~init(); _.options = null; }
        _.name.~init(); _.version.~init(); _.exec.~init(); _.package_directory.~init();
    }
}
pub fn isValidExtension(extension: []const u8): bool { return extension.len >= 2 && extension[0] == '.' && !containsPathSeparator(extension); }
pub fn containsPathSeparator(extension: []const u8): bool { return cmIndexOfAny(extension, "/\\") != null; }
/// `HasReservedSourceExtension`: true if `extension` ends with one of TypeScript's own extensions, in any case.
pub fn hasReservedSourceExtension(extension: []const u8): bool {
    let i: usize = 0;
    while (i < SUPPORTED_VIRTUAL_EXTENSIONS.len) : (i += 1) {
        const native = SUPPORTED_VIRTUAL_EXTENSIONS[i];
        if (extension.len >= native.len) {
            const start = extension.len - native.len;
            if (cmEqIgnoreAsciiCase(extension[start..extension.len], native)) return true;
        }
    }
    return false;
}
/// `GetLongestExtensionFromPath`: returns the end of `path` that is the longest of `extensions` it ends with.
pub fn longestExtension(path_in: []const u8, extensions: *const ByteBufList!, case_sensitivity: CaseSensitivity): []const u8 {
    const path = cmWithoutTrailingSlash(path_in); let empty: [0]u8 = undefined; let longest: []const u8 = empty[0..0];
    const n = unsafe { extensions.len() }; let i: usize = 0;
    while (i < n) : (i += 1) {
        const ext = unsafe { extensions.getSlice(i) };
        if (ext.len > longest.len && path.len >= ext.len) {
            const start = path.len - ext.len; const end_slice = path[start..path.len];
            if (equalCase(end_slice, ext, case_sensitivity)) { longest = end_slice; }
        }
    }
    return longest;
}
fn equalCase(a: []const u8, b: []const u8, case_sensitivity: CaseSensitivity): bool {
    return cmBytesEql(a, b)
        || (case_sensitivity == .Insensitive && equateStringCaseInsensitive(a, b));
}
/// `ContentMapperExtensions`: the extensions of all the mappers, each once.
pub fn extensionsOf(mappers: []const Mapper): ByteBufList {
    let out = ByteBufList{}; let mi: usize = 0;
    while (mi < mappers.len) : (mi += 1) {
        let ei: usize = 0;
        while (ei < mappers[mi].extensions.len()) : (ei += 1) {
            const ext = mappers[mi].extensions.getSlice(ei); let seen = false; let oi: usize = 0;
            while (oi < out.len()) : (oi += 1) { if (cmBytesEql(out.getSlice(oi), ext)) { seen = true; break; } }
            if (!seen) out.pushSlice(ext);
        }
    }
    return out;
}
/// `ExtensionIsOneOf(ContentMapperExtensions())`: true if a mapper registers the extension of `path`.
pub fn hasExtensionOf(mappers: []const Mapper, path: []const u8): bool {
    let mi: usize = 0;
    while (mi < mappers.len) : (mi += 1) {
        let ei: usize = 0;
        while (ei < mappers[mi].extensions.len()) : (ei += 1) { if (fileExtensionIs(path, mappers[mi].extensions.getSlice(ei))) return true; }
    }
    return false;
}
pub struct MapperFiles {
    extensions: ByteBufList = ByteBufList{}, has_include: bool = false, include_matcher: SpecMatcher? = null,
    ~init() { _.extensions.~init(); if (_.include_matcher != null) { let m = _.include_matcher.?; m.~init(); _.include_matcher = null; } }
}
pub struct MapperFilesList {
    ptr: ([*]MapperFiles!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(MapperFiles, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: MapperFiles) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = move item; } _.len_val += 1; }
    fn slice(): []const MapperFiles {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]MapperFiles = undefined;
        return empty[0..0];
    }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub struct MatchedMapper { index: usize = 0, extension: []const u8 = "", }
pub struct FileMatcher {
    mappers: MapperFilesList = MapperFilesList{}, case_sensitivity: CaseSensitivity = .Sensitive,
    static fn create(mappers: []const Mapper, base_directory: []const u8, case_sensitivity: CaseSensitivity): FileMatcher {
        let out = FileMatcher{ case_sensitivity: case_sensitivity };
        let i: usize = 0;
        while (i < mappers.len) : (i += 1) {
            let mf = MapperFiles{ extensions: mappers[i].extensions.clone(), has_include: mappers[i].include != null, include_matcher: null, };
            if (inc := mappers[i].include) { mf.include_matcher = SpecMatcher.ofInclude(unsafe { &inc }, base_directory, case_sensitivity); }
            out.mappers.push(move mf);
        }
        return out;
    }
    fn find(file_name: []const u8): MatchedMapper? {
        let fallback: MatchedMapper? = null; const ms = _.mappers.slice(); let i: usize = 0;
        while (i < ms.len) : (i += 1) {
            const ext = longestExtension(file_name, unsafe { &ms[i].extensions }, _.case_sensitivity);
            if (ext.len == 0) continue;
            if (ms[i].has_include) {
                if (matcher := ms[i].include_matcher) {
                    if (matcher.matchesFileName(file_name)) { return MatchedMapper{ index: i, extension: ext }; }
                }
            } else {
                if (fb := fallback) {
                    if (ext.len > fb.extension.len) { fallback = MatchedMapper{ index: i, extension: ext }; }
                } else { fallback = MatchedMapper{ index: i, extension: ext }; }
            }
        }
        return fallback;
    }
    fn mapperForFileName(file_name: []const u8): usize? { if (found := _.find(file_name)) return found.index; return null; }
    fn extensionForFileName(file_name: []const u8): []const u8 {
        if (found := _.find(file_name)) return found.extension;
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }
    fn hasRegisteredExtension(file_name: []const u8): bool {
        const ms = _.mappers.slice(); let i: usize = 0;
        while (i < ms.len) : (i += 1) {
            const ext = longestExtension(file_name, unsafe { &ms[i].extensions }, _.case_sensitivity);
            if (ext.len > 0) return true;
        }
        return false;
    }
    fn isUnclaimed(file_name: []const u8): bool { return _.hasRegisteredExtension(file_name) && _.find(file_name) == null; }
    ~init() { _.mappers.~init(); }
}
pub struct ExtensionRewrite {
    source: ByteBuf = ByteBuf{}, target: ByteBuf = ByteBuf{}, runtime: bool = false,
    ~init() { _.source.~init(); _.target.~init(); }
}
pub struct ExtensionRewriteList {
    ptr: ([*]ExtensionRewrite!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(ExtensionRewrite, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: ExtensionRewrite) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = move item; }
        _.len_val += 1;
    }
    fn slice(): []const ExtensionRewrite {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]ExtensionRewrite = undefined;
        return empty[0..0];
    }
    fn sortBySourceLenDesc(*_) {
        if (_.len_val <= 1) return;
        unsafe {
            let p = _.ptr.?; let i: usize = 1;
            while (i < _.len_val) : (i += 1) {
                let j: usize = i;
                while (j > 0 && p[j - 1].source.len() < p[j].source.len()) : (j -= 1) {
                    const tmp = move p[j - 1];
                    p[j - 1] = move p[j];
                    p[j] = move tmp;
                }
            }
        }
    }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub fn hasRuntimeExtensionRewrites(rewrites: []const ExtensionRewrite): bool {
    let i: usize = 0;
    while (i < rewrites.len) : (i += 1) {
        if (rewrites[i].runtime && !cmBytesEql(rewrites[i].source.slice(), rewrites[i].target.slice())) return true;
    }
    return false;
}
pub fn hasFilteredExtensionRewrite(rewrites: []const ExtensionRewrite): bool {
    let i: usize = 0;
    while (i < rewrites.len) : (i += 1) {
        if (!rewrites[i].runtime && !cmBytesEql(rewrites[i].source.slice(), rewrites[i].target.slice())) return true;
    }
    return false;
}
pub fn findExtensionRewriteIndex(
    rewrites: []const ExtensionRewrite, extension: []const u8, case_sensitivity: CaseSensitivity,
): usize? {
    if (extension.len == 0) return null;
    const target = toPath(extension, case_sensitivity); let i: usize = 0;
    while (i < rewrites.len) : (i += 1) {
        const src = toPath(rewrites[i].source.slice(), case_sensitivity);
        if (cmBytesEql(src.slice(), target.slice())) return i;
    }
    return null;
}
pub fn filterExtensionRewrites(
    rewrites: []const ExtensionRewrite, extension: []const u8, case_sensitivity: CaseSensitivity,
): []const ExtensionRewrite {
    if (i := findExtensionRewriteIndex(rewrites, extension, case_sensitivity)) { return rewrites[i..(i + 1)]; }
    let empty: [0]ExtensionRewrite = undefined;
    return empty[0..0];
}
pub fn outputExtension(mapper: *const Mapper!, source: []const u8, case_sensitivity: CaseSensitivity): ([]const u8)? {
    const outputs = unsafe { mapper.output_extensions.slice() };
    let i: usize = 0;
    while (i < outputs.len) : (i += 1) { if (cmBytesEql(outputs[i].first.slice(), source)) return outputs[i].second.slice(); }
    if (case_sensitivity == .Insensitive) {
        i = 0;
        while (i < outputs.len) : (i += 1) { if (cmEqIgnoreAsciiCase(outputs[i].first.slice(), source)) return outputs[i].second.slice(); }
    }
    return null;
}
pub fn extensionRewrites(mappers: []const Mapper, case_sensitivity: CaseSensitivity): ExtensionRewriteList {
    let rewrites = ExtensionRewriteList{}; let has_non_identity = false; let mi: usize = 0;
    while (mi < mappers.len) : (mi += 1) {
        const m_ptr = unsafe { &mappers[mi] }; let ei: usize = 0;
        while (ei < mappers[mi].extensions.len()) : (ei += 1) {
            const source = mappers[mi].extensions.getSlice(ei); let target_slice = source;
            if (out_ext := outputExtension(m_ptr, source, case_sensitivity)) {
                if (!equalCase(out_ext, source, case_sensitivity)) { target_slice = out_ext; has_non_identity = true; }
            }
            rewrites.push(ExtensionRewrite{
                source: ByteBuf.fromSlice(source), target: ByteBuf.fromSlice(target_slice),
                runtime: mappers[mi].include == null,
            });
        }
    }
    if (!has_non_identity) { rewrites.~init(); return ExtensionRewriteList{}; }
    rewrites.sortBySourceLenDesc();
    return rewrites;
}
pub fn extensionRewrite(path: []const u8, rewrites: []const ExtensionRewrite, case_sensitivity: CaseSensitivity): usize? {
    let best: usize? = null; let best_len: usize = 0; let i: usize = 0;
    while (i < rewrites.len) : (i += 1) {
        const src = rewrites[i].source.slice();
        if (src.len > best_len && path.len > src.len && equalCase(path[(path.len - src.len)..path.len], src, case_sensitivity)) {
            best = i;
            best_len = src.len;
        }
    }
    return best;
}
pub fn rewriteExtension(path: []const u8, rewrites: []const ExtensionRewrite, case_sensitivity: CaseSensitivity): ByteBuf? {
    const idx = extensionRewrite(path, rewrites, case_sensitivity) ?? return null;
    const rw = rewrites[idx];
    if (equalCase(rw.source.slice(), rw.target.slice(), case_sensitivity)) return null;
    const stem = path[0..(path.len - rw.source.len())];
    return ByteBuf.concat2(stem, rw.target.slice());
}
pub fn shouldRewriteExtension(specifier: []const u8, rewrites: []const ExtensionRewrite, case_sensitivity: CaseSensitivity): bool {
    if (!pathIsRelative(specifier) || isDeclarationFileName(specifier)) return false;
    if (idx := extensionRewrite(specifier, rewrites, case_sensitivity)) {
        return !equalCase(rewrites[idx].source.slice(), rewrites[idx].target.slice(), case_sensitivity);
    }
    return hasTsImplementationExtension(specifier);
}
pub struct ResolveOptions {
    content_mapper_file_matcher: FileMatcher = FileMatcher{},
    content_mapper_extension_rewrites: ExtensionRewriteList = ExtensionRewriteList{},
    case_sensitivity: CaseSensitivity = .Sensitive, rewrite_relative_import_extensions: bool = false,
    fn isContentMapped(path: []const u8): bool { return _.content_mapper_file_matcher.mapperForFileName(path) != null; }
    fn contentMapperExtensionForFileName(path: []const u8): []const u8 { return _.content_mapper_file_matcher.extensionForFileName(path); }
    fn contentMapperRewritesForImport(importing_file: []const u8, specifier: []const u8): []const ExtensionRewrite {
        if (!pathIsRelative(specifier)) return _.content_mapper_extension_rewrites.slice();
        const path = joinPath(parentDirectory(importing_file), specifier);
        const ext = _.contentMapperExtensionForFileName(path.slice());
        if (idx := findExtensionRewriteIndex(_.content_mapper_extension_rewrites.slice(), ext, _.case_sensitivity)) {
            return _.content_mapper_extension_rewrites.slice()[idx..(idx + 1)];
        }
        let empty: [0]ExtensionRewrite = undefined;
        return empty[0..0];
    }
    fn rewrittenModuleSpecifier(importing_file: ([]const u8)?, specifier: []const u8): ByteBuf? {
        if (!_.rewrite_relative_import_extensions) return null;
        const rewrites = if (file := importing_file)
            _.contentMapperRewritesForImport(file, specifier)
        else
            _.content_mapper_extension_rewrites.slice();
        if (!shouldRewriteExtension(specifier, rewrites, _.case_sensitivity)) return null;
        return rewriteExtension(specifier, rewrites, _.case_sensitivity);
    }
    ~init() { _.content_mapper_file_matcher.~init(); _.content_mapper_extension_rewrites.~init(); }
}
// ───────────────────────────── Span Maps ─────────────────────────────
pub enum SegmentKind: u8 { Verbatim, Atom, Alias, }
pub struct Segment {
    virtual_start: u32 = 0, virtual_end: u32 = 0, original_start: u32 = 0, original_end: u32 = 0,
    kind: SegmentKind = .Verbatim,
    fn interpolate(position: u32): u32 {
        const offset = if (position > _.virtual_start) position - _.virtual_start else 0;
        const sum = _.original_start +| offset;
        if (sum < _.original_start) return _.original_start;
        if (sum > _.original_end) return _.original_end;
        return sum;
    }
}
pub enum Fidelity: u8 { Exact, Atom, Approximate, None, }
pub struct MappedSpan { start: u32 = 0, end: u32 = 0, fidelity: Fidelity = .None, }
pub enum Edge: u8 { Start, End, }
pub union(enum) Place {
    inside: usize, after: usize?,
    fn eql(other: Place): bool {
        switch (_) {
            .inside a => switch (other) { .inside b => return a == b, else => return false },
            .after a => switch (other) { .after b => return a == b, else => return false },
        }
    }
}
pub struct SpanMap {
    segments: List<Segment> = List<Segment>{},
    fn boundaryPosition(position: u32, place: Place, edge: Edge): u32 {
        switch (place) {
            .after prev => return _.insertionPoint(prev),
            .inside index => {
                const seg = _.segments.get(index);
                if (seg.kind == .Verbatim) return seg.interpolate(position);
                if (edge == .Start) return seg.original_start;
                return seg.original_end;
            }
        }
    }
    fn virtualToOriginalSpan(start: u32, end_in: u32): MappedSpan {
        const end = if (end_in > start) end_in else start;
        if (start == end) return _.virtualToOriginalPosition(start);
        const first = _.segmentIndexAt(start); const last = _.segmentIndexAt(end - 1);
        if (first.eql(last)) {
            switch (first) {
                .inside index => {
                    const seg = _.segments.get(index);
                    if (seg.kind == .Verbatim) {
                        const start_pos = seg.interpolate(start); const to_raw = seg.interpolate(end);
                        return MappedSpan{ start: start_pos, end: if (to_raw > start_pos) to_raw else start_pos, fidelity: .Exact, };
                    }
                    return MappedSpan{ start: seg.original_start, end: seg.original_end, fidelity: .Atom };
                }
                .after prev => { const at = _.insertionPoint(prev); return MappedSpan{ start: at, end: at, fidelity: .None }; }
            }
        }
        const start_pos = _.boundaryPosition(start, first, .Start);
        const to_raw = _.boundaryPosition(end, last, .End);
        return MappedSpan{start: start_pos, end: if (to_raw > start_pos) to_raw else start_pos, fidelity: .Approximate, };
    }
    fn virtualToOriginalPosition(position: u32): MappedSpan {
        switch (_.segmentIndexAt(position)) {
            .after prev => { const at = _.insertionPoint(prev); return MappedSpan{ start: at, end: at, fidelity: .None }; }
            .inside index => {
                const seg = _.segments.get(index);
                if (seg.kind == .Verbatim) { const at = seg.interpolate(position); return MappedSpan{ start: at, end: at, fidelity: .Exact }; }
                return MappedSpan{ start: seg.original_start, end: seg.original_start, fidelity: .Atom };
            }
        }
    }
    fn aliasForVirtualSpan(start: u32, end: u32): Segment? {
        switch (_.segmentIndexAt(start)) {
            .inside index => {
                const seg = _.segments.get(index);
                if (seg.kind == .Alias && seg.virtual_start == start && seg.virtual_end == end) { return seg; }
                return null;
            }
            else => return null,
        }
    }
    fn segmentIndexAt(position: u32): Place {
        const s = _.segments.slice(); let lo: usize = 0; let hi: usize = s.len;
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (s[mid].virtual_start <= position) { lo = mid + 1; } else { hi = mid; } }
        if (lo == 0) return Place{ .after = null };
        const index = lo - 1; const seg = s[index]; const is_last = index == s.len - 1;
        const is_inside = seg.virtual_start == position
            || position < seg.virtual_end
            || (is_last && position == seg.virtual_end);
        if (is_inside) return Place{ .inside = index };
        return Place{ .after = index };
    }
    fn insertionPoint(previous: usize?): u32 { if (index := previous) return _.segments.get(index).original_end; return 0; }
    ~init() { _.segments.~init(); }
}
pub struct VerbatimMismatchInfo { virtual_position: u32 = 0, original_position: u32 = 0, }
pub union(enum) MappingError { overlap: u32, out_of_bounds: u32, verbatim_mismatch: VerbatimMismatchInfo, kind: u32, feature: u32, }
pub struct UncheckedSegment {
    virtual_start: u32 = 0, virtual_end: u32 = 0, original_start: u32 = 0, original_end: u32 = 0, kind: i32 = 0,
    features: i32 = 0,
}
pub union(enum) ValidateSpanMapResult {
    ok: SpanMap, failure: MappingError,
    ~init() { switch (*_) { .ok *sm => sm.~init(), else => {}, } }
}
fn validateSpanMap(segments: []const UncheckedSegment, virtual_text: []const u8, original: []const u8): ValidateSpanMapResult {
    let valid = List<Segment>{}; let prev_virtual_end: u32 = 0; let i: usize = 0;
    while (i < segments.len) : (i += 1) {
        const s = segments[i]; const vpos = s.virtual_start; const opos = s.original_start;
        if (s.virtual_start < prev_virtual_end || s.virtual_end < s.virtual_start) {
            valid.~init();
            return ValidateSpanMapResult{ .failure = MappingError{ .overlap = vpos } };
        }
        prev_virtual_end = s.virtual_end;
        if (s.original_end < s.original_start) {
            valid.~init();
            return ValidateSpanMapResult{ .failure = MappingError{ .out_of_bounds = s.original_end } };
        }
        let kind: SegmentKind = .Verbatim;
        if (s.kind == 0) {
            kind = .Verbatim;
        } else if (s.kind == 1) { kind = .Atom;
        } else if (s.kind == 2) { kind = .Alias;
        } else { valid.~init(); return ValidateSpanMapResult{ .failure = MappingError{ .kind = vpos } }; }
        const vs = s.virtual_start as usize; const ve = s.virtual_end as usize; const os = s.original_start as usize;
        const oe = s.original_end as usize;
        if (kind == .Verbatim) {
            if (ve > virtual_text.len || oe > original.len || !cmBytesEql(virtual_text[vs..ve], original[os..oe])) {
                valid.~init();
                return ValidateSpanMapResult{
                    .failure = MappingError{ .verbatim_mismatch = VerbatimMismatchInfo{ virtual_position: vpos, original_position: opos }, },
                };
            }
        }
        if ((s.features & ~FEATURE_MASK) != 0) { valid.~init(); return ValidateSpanMapResult{ .failure = MappingError{ .feature = opos } }; }
        valid.push(Segment{
            virtual_start: s.virtual_start, virtual_end: s.virtual_end, original_start: s.original_start,
            original_end: s.original_end, kind: kind,
        });
    }
    return ValidateSpanMapResult{ .ok = SpanMap{ segments: valid.takeAll() } };
}
// ───────────────────────────── Protocol, FrameDecoder & Connection ─────────────────────────────
pub enum Method: u8 {
    Initialize, OpenProject, Transform, CloseProject,
    fn methodName(): []const u8 {
        switch (_) {
            .Initialize => return "initialize",
            .OpenProject => return "openProject",
            .Transform => return "transform",
            .CloseProject => return "closeProject",
        }
    }
    fn timeoutSeconds(): u32? {
        switch (_) { .Initialize => return INITIALIZE_TIMEOUT_SECONDS, .OpenProject, .Transform => return null, .CloseProject => return 0, }
    }
}
pub struct Call {
    mapper: *const Mapper!, method: Method = .Initialize, params: Json = Json{ .null_val = {} },
    ~init() { _.params.~init(); }
}
pub union(enum) CallError {
    not_started: ByteBuf, exited: i32, timed_out: void, failed: ByteBuf,
    fn clone(): CallError {
        switch (_) {
            .not_started d => return CallError{ .not_started = d.clone() },
            .exited c => return CallError{ .exited = c },
            .timed_out => return CallError{ .timed_out = {} },
            .failed d => return CallError{ .failed = d.clone() },
        }
    }
    ~init() { switch (*_) { .not_started *d => d.~init(), .failed *d => d.~init(), else => {}, } }
}
pub union(enum) CallResult {
    ok: Json?, failure: CallError,
    ~init() { switch (*_) { .ok *opt => { if (opt.* != null) { let v = opt.*.?; v.~init(); opt.* = null; } } .failure *f => f.~init(), } }
}
pub struct Transport {
    ctx: *!? = null,
    call_fn: *const fn (*!?, *const Call!) CallResult,
    stop_fn: *const fn (*!?, *const Mapper!),
    close_fn: *const fn (*!?),
    fn call(req: *const Call!): CallResult { return _.call_fn(_.ctx, req); }
    fn stop(mapper: *const Mapper!) { _.stop_fn(_.ctx, mapper); } fn close() { _.close_fn(_.ctx); }
}
pub enum FramePart: u8 { Header, Message, }
pub union(enum) FrameDecodeResult {
    message: []const u8, need_more: void, failure: ByteBuf,
    ~init() { switch (*_) { .failure *b => b.~init(), else => {}, } }
}
pub struct FrameDecoder {
    buffer: ByteBuf = ByteBuf{},
    consumed: usize = 0, searched: usize = 0, content_length: u64 = 0, reading: FramePart = .Header,
    fn push(*_, bytes: []const u8) {
        if (_.consumed > _.buffer.len() / 2) {
            _.buffer.drainFront(_.consumed);
            _.searched = if (_.searched > _.consumed) _.searched - _.consumed else 0;
            _.consumed = 0;
        }
        _.buffer.appendSlice(bytes);
    }
    fn next(*_): FrameDecodeResult {
        while (_.reading == .Header) {
            const start_idx = if (_.searched > _.consumed) _.searched else _.consumed;
            const buf_slice = _.buffer.slice();
            const found_opt = cmIndexOfChar(buf_slice[start_idx..buf_slice.len], '\n');
            if (found := found_opt) {
                const line_end = start_idx + found + 1; const line = buf_slice[_.consumed..line_end];
                _.consumed += line.len;
                if (cmBytesEql(line, "\r\n")) {
                    if (_.content_length == 0) { return FrameDecodeResult{ .failure = ByteBuf.fromSlice("jsonrpc: no content length") }; }
                    _.reading = .Message;
                    break;
                }
                const colon_opt = cmIndexOfChar(line, ':');
                if (colon := colon_opt) {
                    if (cmBytesEql(line[0..colon], "Content-Length")) {
                        const parsed = parseContentLength(cmTrimAscii(line[(colon + 1)..line.len]));
                        switch (parsed) {
                            .ok len_v => { _.content_length = len_v; }
                            .failure msg => return FrameDecodeResult{ .failure = msg.clone() },
                        }
                    }
                } else {
                    const q = goQuoted(line);
                    return FrameDecodeResult{ .failure = ByteBuf.concat2("jsonrpc: invalid header: ", q.slice()) };
                }
            } else { _.searched = buf_slice.len; return FrameDecodeResult{ .need_more = {} }; }
        }
        const avail = (_.buffer.len() - _.consumed) as u64;
        if (avail < _.content_length) return FrameDecodeResult{ .need_more = {} };
        const msg_start = _.consumed;
        _.consumed += _.content_length as usize;
        _.content_length = 0; _.reading = .Header;
        return FrameDecodeResult{ .message = _.buffer.slice()[msg_start.._.consumed] };
    }
    ~init() { _.buffer.~init(); }
}
pub union(enum) ParseLenResult {
    ok: u64, failure: ByteBuf,
    ~init() { switch (*_) { .failure *b => b.~init(), else => {}, } }
}
fn parseContentLength(digits: []const u8): ParseLenResult {
    const invalid = "jsonrpc: invalid content length: ";
    const parsing = "parse error: strconv.ParseInt: parsing ";
    if (digits.len == 0) {
        const q = goQuoted(digits);
        let msg = ByteBuf.concat4(invalid, parsing, q.slice(), ": invalid syntax");
        return ParseLenResult{ .failure = move msg };
    }
    let idx: usize = 0; let negative = false;
    if (digits[0] == '-') { negative = true; idx = 1; } else if (digits[0] == '+') { idx = 1; }
    if (idx >= digits.len) {
        const q = goQuoted(digits);
        let msg = ByteBuf.concat4(invalid, parsing, q.slice(), ": invalid syntax");
        return ParseLenResult{ .failure = move msg };
    }
    let val: u64 = 0; let overflow = false;
    while (idx < digits.len) : (idx += 1) {
        const ch = digits[idx];
        if (ch < '0' || ch > '9') {
            const q = goQuoted(digits);
            let msg = ByteBuf.concat4(invalid, parsing, q.slice(), ": invalid syntax");
            return ParseLenResult{ .failure = move msg };
        }
        const d = (ch - '0') as u64;
        const limit: u64 = if (negative) 9223372036854775808 else 9223372036854775807;
        if (val > (limit - d) / 10) { overflow = true; } else { val = val * 10 + d; }
    }
    if (overflow) {
        const q = goQuoted(digits);
        let msg = ByteBuf.concat4(invalid, parsing, q.slice(), ": value out of range");
        return ParseLenResult{ .failure = move msg };
    }
    if (negative && val > 0) {
        const num_s = cmFormatU64(val);
        let msg = ByteBuf.concat3(invalid, "negative value -", num_s.slice());
        return ParseLenResult{ .failure = move msg };
    }
    return ParseLenResult{ .ok = val };
}
/// Go's `%q`
fn goQuoted(text: []const u8): ByteBuf {
    let quoted = ByteBuf.fromSlice("\""); let at: usize = 0;
    while (at < text.len) {
        const step = cmDecodeUtf8(text, at); const bytes = text[at..(at + step.size)];
        if (step.valid && step.cp == '"') {
            quoted.appendSlice("\\\"");
        } else if (step.valid && step.cp == '\\') { quoted.appendSlice("\\\\");
        } else if (step.valid && step.cp == '\n') { quoted.appendSlice("\\n");
        } else if (step.valid && step.cp == '\r') { quoted.appendSlice("\\r");
        } else if (step.valid && step.cp == '\t') { quoted.appendSlice("\\t");
        } else if (!step.valid || cmIsControl(step.cp)) {
            let bi: usize = 0;
            while (bi < bytes.len) : (bi += 1) { cmAppendHexEscape(*quoted, bytes[bi]); }
        } else { quoted.appendSlice(bytes); }
        at += step.size;
    }
    quoted.push('"');
    return quoted;
}
/// `jsonrpc.Writer.Write`
fn frameBody(body: []const u8): ByteBuf {
    const len_str = cmFormatUsize(body.len);
    return ByteBuf.concat4("Content-Length: ", len_str.slice(), "\r\n\r\n", body);
}
pub struct BegunCall {
    id: u64 = 0, request: ByteBuf = ByteBuf{},
    ~init() { _.request.~init(); }
}
pub union(enum) BeginCallResult {
    ok: BegunCall, failure: CallError,
    ~init() { switch (*_) { .ok *b => b.~init(), .failure *f => f.~init(), } }
}
pub struct PendingCall {
    id: u64 = 0, has_response: bool = false, response: CallResult = CallResult{ .ok = null },
    ~init() { _.response.~init(); }
}
pub struct PendingCallList {
    ptr: ([*]PendingCall!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(PendingCall, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: PendingCall) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = move item; } _.len_val += 1; }
    fn swapRemove(*_, index: usize): PendingCall {
        unsafe {
            let p = _.ptr.?; const val = move p[index];
            _.len_val -= 1;
            if (index < _.len_val) { p[index] = move p[_.len_val]; }
            return val;
        }
    }
    fn sliceMut(*_): []PendingCall {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]PendingCall = undefined;
        return empty[0..0];
    }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub union(enum) ReceiveResult {
    ok: ByteBuf, failure: CallError,
    ~init() { switch (*_) { .ok *b => b.~init(), .failure *f => f.~init(), } }
}
fn closedError(): CallError { return CallError{ .failed = ByteBuf.fromSlice("ipc: connection closed") }; }
pub struct Connection {
    last_id: u64 = 0, pending: PendingCallList = PendingCallList{}, terminal: CallError? = null, decoder: FrameDecoder = FrameDecoder{},
    fn begin(*_, method: Method, params: *const Json!): BeginCallResult {
        if (term := _.terminal) { return BeginCallResult{ .failure = term.clone() }; }
        _.last_id += 1;
        const id = _.last_id;
        _.pending.push(PendingCall{ id: id });
        const id_s = cmFormatU64(id);
        let body = ByteBuf.concat4("{\"jsonrpc\":\"2.0\",\"id\":\"api", id_s.slice(), "\",\"method\":\"", method.methodName());
        body.appendSlice("\",\"params\":");
        unsafe { params.stringify(*body); }
        body.push('}');
        return BeginCallResult{ .ok = BegunCall{ id: id, request: frameBody(body.slice()) } };
    }
    fn pollWait(*_, id: u64): CallResult {
        const ps = _.pending.sliceMut(); let found_at: usize? = null; let i: usize = 0;
        while (i < ps.len) : (i += 1) { if (ps[i].id == id) { found_at = i; break; } }
        const at = found_at ?? return CallResult{ .failure = closedError() };
        if (ps[at].has_response || _.terminal != null) {
            let call = _.pending.swapRemove(at);
            if (call.has_response) { return move call.response; }
            if (term := _.terminal) return CallResult{ .failure = term.clone() };
            return CallResult{ .failure = closedError() };
        }
        * = _.pending.swapRemove(at);
        return CallResult{ .failure = CallError{ .timed_out = {} } };
    }
    fn receive(*_, bytes: []const u8, parse_json: *const fn ([]const u8) Json?): ReceiveResult {
        if (term := _.terminal) { return ReceiveResult{ .failure = term.clone() }; }
        _.decoder.push(bytes);
        let replies = ByteBuf{}; let cause = ByteBuf{};
        while (true) {
            const next_res = _.decoder.next(); let msg_bytes: []const u8 = "";
            switch (next_res) {
                .message m => { msg_bytes = m; }
                .need_more => return ReceiveResult{ .ok = replies.take() },
                .failure c => { cause = c.clone(); break; }
            }
            const parsed_opt = parse_json(msg_bytes);
            if (parsed := parsed_opt) {
                if (!handleMessage(move parsed, _.pending.sliceMut(), *replies)) {
                    cause = ByteBuf.fromSlice("jsonrpc: invalid message");
                    break;
                }
            } else { cause = ByteBuf.fromSlice("jsonrpc: invalid message"); break; }
        }
        const term = CallError{ .failed = ByteBuf.concat2("ipc: connection closed\n", cause.slice()) };
        _.end(term.clone());
        return ReceiveResult{ .failure = move term };
    }
    fn end(*_, move err_val: CallError) { if (_.terminal == null) { _.terminal = move err_val; } else { err_val.~init(); } }
    ~init() { _.pending.~init(); if (_.terminal != null) { let t = _.terminal.?; t.~init(); _.terminal = null; } _.decoder.~init(); }
}
fn parseApiCallId(s: []const u8): u64? {
    const rest = cmStripPrefix(s, "api") ?? return null;
    if (rest.len == 0) return null;
    let val: u64 = 0; let i: usize = 0;
    while (i < rest.len) : (i += 1) {
        if (rest[i] < '0' || rest[i] > '9') return null;
        const d = (rest[i] - '0') as u64;
        if (val > (18446744073709551615 - d) / 10) return null;
        val = val * 10 + d;
    }
    return val;
}
fn handleMessage(move message: Json, pending: []PendingCall, replies: *ByteBuf): bool {
    if (message.asObject() == null) return false;
    const fields = Fields.of(unsafe { &message }) ?? return false;
    if (ver := message.getField("jsonrpc")) {
        if (vs := unsafe { ver.asStr() }) { if (!cmBytesEql(vs, "2.0")) return false; } else { return false; }
    }
    const method = fields.getString("method") ?? return false;
    let call_err: CallError? = null;
    if (err_j := fields.get("error")) {
        const ef = Fields.of(err_j) ?? return false; const code = ef.getInt32("code") ?? return false;
        const text = ef.getString("message") ?? return false; const code_s = cmFormatI32(code);
        call_err = CallError{ .failed = ByteBuf.concat4("ipc: remote error [", code_s.slice(), "]: ", text) };
    }
    const id_ptr = fields.get("id") ?? return true; const id_str = unsafe { id_ptr.asStr() };
    if (id_str == null) { if (parseJsonInt32(id_ptr) == null) return false; }
    if (method.len > 0) {
        let err_obj = JsonPairList{};
        err_obj.push(jsonMember("code", Json{ .number_val = -32603.0 }));
        err_obj.push(jsonMember("message", Json{ .string_val = ByteBuf.concat2("content mapper sent an unexpected request: ", method) }));
        let resp_obj = JsonPairList{};
        resp_obj.push(jsonMember("jsonrpc", Json.fromStr("2.0")));
        resp_obj.push(jsonMember("id", unsafe { id_ptr.clone() }));
        resp_obj.push(jsonMember("error", Json{ .object_val = move err_obj }));
        const resp = Json{ .object_val = move resp_obj }; let body = ByteBuf{};
        resp.stringify(*body);
        const framed = frameBody(body.slice());
        replies.appendSlice(framed.slice());
        return true;
    }
    if (ids := id_str) {
        if (call_id := parseApiCallId(ids)) {
            let i: usize = 0;
            while (i < pending.len) : (i += 1) {
                if (pending[i].id == call_id && !pending[i].has_response) {
                    pending[i].has_response = true;
                    if (ce := call_err) {
                        pending[i].response = CallResult{ .failure = ce.clone() };
                    } else {
                        let result_val: Json? = null;
                        switch (message) {
                            .object_val obj => {
                                const ps = obj.slice(); let pi: usize = ps.len;
                                while (pi > 0) {
                                    pi -= 1;
                                    if (cmBytesEql(ps[pi].key.slice(), "result")) { result_val = ps[pi].value.clone(); break; }
                                }
                            }
                            else => {},
                        }
                        pending[i].response = CallResult{ .ok = move result_val };
                    }
                    break;
                }
            }
        }
    }
    return true;
}
// ───────────────────────────── Errors, Diagnostics & Problem Formatting ─────────────────────────────
pub enum PositionEncoding: u8 { Utf8, Utf16, }
pub struct ProcessStartInfo {
    command: ByteBuf = ByteBuf{}, detail: ByteBuf = ByteBuf{},
    fn clone(): ProcessStartInfo { return ProcessStartInfo{ command: _.command.clone(), detail: _.detail.clone() }; }
    ~init() { _.command.~init(); _.detail.~init(); }
}
pub union(enum) InitializeError {
    process_start: ProcessStartInfo, process_exit: i32, no_response: void, invalid_response: []const u8, request: ByteBuf,
    position_encoding: ByteBuf, empty_diagnostic_source: void, reserved_diagnostic_source: ByteBuf,
    fn clone(): InitializeError {
        switch (_) {
            .process_start info => return InitializeError{ .process_start = info.clone() },
            .process_exit c => return InitializeError{ .process_exit = c },
            .no_response => return InitializeError{ .no_response = {} },
            .invalid_response d => return InitializeError{ .invalid_response = d },
            .request d => return InitializeError{ .request = d.clone() },
            .position_encoding e => return InitializeError{ .position_encoding = e.clone() },
            .empty_diagnostic_source => return InitializeError{ .empty_diagnostic_source = {} },
            .reserved_diagnostic_source s => return InitializeError{ .reserved_diagnostic_source = s.clone() },
        }
    }
    fn problem(label: []const u8): Problem {
        const lbl: [1][]const u8 = [label]; let p = Problem.create(18099, lbl[0..1], .Nowhere);
        const empty_args: [0][]const u8 = undefined;
        switch (_) {
            .process_start info => { const a: [2][]const u8 = [info.command.slice(), info.detail.slice()]; p.withDetail(1, 18100, a[0..2]); }
            .process_exit code => { const s = cmFormatI32(code); const a: [1][]const u8 = [s.slice()]; p.withDetail(1, 18101, a[0..1]); }
            .no_response => {
                const s = cmFormatU32(INITIALIZE_TIMEOUT_SECONDS); const a: [1][]const u8 = [s.slice()];
                p.withDetail(1, 18102, a[0..1]);
            }
            .invalid_response detail => { const a: [1][]const u8 = [detail]; p.withDetail(1, 18103, a[0..1]); }
            .request detail => { const a: [1][]const u8 = [detail.slice()]; p.withDetail(1, 18104, a[0..1]); }
            .position_encoding enc => { const a: [1][]const u8 = [enc.slice()]; p.withDetail(1, 18087, a[0..1]); }
            .empty_diagnostic_source => p.withDetail(1, 18088, empty_args[0..0]),
            .reserved_diagnostic_source src => { const a: [1][]const u8 = [src.slice()]; p.withDetail(1, 18089, a[0..1]); }
        }
        return p;
    }
    ~init() {
        switch (*_) {
            .process_start *info => info.~init(),
            .request *d => d.~init(),
            .position_encoding *e => e.~init(),
            .reserved_diagnostic_source *s => s.~init(),
            else => {},
        }
    }
}
pub enum ProjectError: u8 {
    Failed, MalformedResponse, MissingConfigIdentity, NonAbsoluteWatchedFile, UnexpectedConfigIdentity,
    UnexpectedWatchedFiles,
}
pub union(enum) DirectiveErrorKind {
    invalid_range: void, invalid_policy: u8, expect_missing_unused_diagnostic: void, invalid_unused_diagnostic_index: void,
    overlap: void,
}
pub struct DirectiveErrorInfo {
    kind: DirectiveErrorKind = DirectiveErrorKind{ .invalid_range = {} },
    index: usize = 0, supplemental: usize? = null,
}
pub union(enum) TransformError {
    initialize: InitializeError, project: ProjectError, request: void, response: void, virtual_extension: ByteBuf,
    directive: DirectiveErrorInfo, mappings: MappingError, supplemental_file_collision: ByteBuf,
    fn problem(label: []const u8): Problem {
        const lbl: [1][]const u8 = [label]; const empty_args: [0][]const u8 = undefined;
        switch (_) {
            .initialize => { let p = Problem.create(18069, lbl[0..1], .Nowhere); p.withDetail(1, 18084, empty_args[0..0]); return p; }
            .project pe => {
                let code: u32 = 18091;
                switch (pe) {
                    .Failed => { code = 18091; }
                    .MalformedResponse => { code = 18090; }
                    .MissingConfigIdentity => { code = 18092; }
                    .NonAbsoluteWatchedFile => { code = 18093; }
                    .UnexpectedConfigIdentity => { code = 18094; }
                    .UnexpectedWatchedFiles => { code = 18095; }
                }
                let p = Problem.create(18069, lbl[0..1], .Nowhere);
                p.withDetail(1, code, empty_args[0..0]);
                return p;
            }
            .request => { let p = Problem.create(18069, lbl[0..1], .Nowhere); p.withDetail(1, 18085, empty_args[0..0]); return p; }
            .response => { let p = Problem.create(18069, lbl[0..1], .Nowhere); p.withDetail(1, 18086, empty_args[0..0]); return p; }
            .virtual_extension ext => {
                let p = Problem.create(18069, lbl[0..1], .Nowhere); const a: [1][]const u8 = [ext.slice()];
                p.withDetail(1, 18098, a[0..1]);
                return p;
            }
            .directive info => {
                let p = Problem.create(18069, lbl[0..1], .Nowhere); const idx_s = cmFormatUsize(info.index);
                const idx_a: [1][]const u8 = [idx_s.slice()];
                switch (info.kind) {
                    .invalid_range => p.withDetail(1, 18105, idx_a[0..1]),
                    .invalid_policy pol => {
                        const pol_s = cmFormatU8(pol); const pol_a: [1][]const u8 = [pol_s.slice()];
                        p.withDetail(1, 18106, pol_a[0..1]);
                    }
                    .expect_missing_unused_diagnostic => p.withDetail(1, 18107, idx_a[0..1]),
                    .invalid_unused_diagnostic_index => p.withDetail(1, 18110, idx_a[0..1]),
                    .overlap => p.withDetail(1, 18108, empty_args[0..0]),
                }
                if (sup := info.supplemental) {
                    const sup_s = cmFormatUsize(sup); const sup_a: [1][]const u8 = [sup_s.slice()];
                    p.withDetail(2, 18109, sup_a[0..1]);
                }
                return p;
            }
            .mappings me => {
                switch (me) {
                    .overlap vpos => {
                        const s = cmFormatU32(vpos); const a: [2][]const u8 = [label, s.slice()];
                        return Problem.create(18081, a[0..2], .Nowhere);
                    }
                    .out_of_bounds opos => {
                        const s = cmFormatU32(opos); const a: [2][]const u8 = [label, s.slice()];
                        return Problem.create(18072, a[0..2], .Nowhere);
                    }
                    .verbatim_mismatch vm => {
                        const vs = cmFormatU32(vm.virtual_position); const os = cmFormatU32(vm.original_position);
                        const a: [3][]const u8 = [label, vs.slice(), os.slice()];
                        return Problem.create(18073, a[0..3], .Nowhere);
                    }
                    .kind vpos => {
                        const s = cmFormatU32(vpos); const a: [2][]const u8 = [label, s.slice()];
                        return Problem.create(18083, a[0..2], .Nowhere);
                    }
                    .feature opos => {
                        const s = cmFormatU32(opos); const a: [2][]const u8 = [label, s.slice()];
                        return Problem.create(18082, a[0..2], .Nowhere);
                    }
                }
            }
            .supplemental_file_collision fname => {
                let p = Problem.create(18069, lbl[0..1], .Nowhere); const disp = displayedPath(fname.slice());
                const a: [1][]const u8 = [disp.slice()];
                p.withDetail(1, 18096, a[0..1]);
                return p;
            }
        }
    }
    ~init() {
        switch (*_) {
            .initialize *ie => ie.~init(),
            .virtual_extension *e => e.~init(),
            .supplemental_file_collision *f => f.~init(),
            else => {},
        }
    }
}
pub fn isFailure(code: u32): bool { return (code >= 18068 && code <= 18073) || (code >= 18081 && code <= 18083) || code == 18099; }
// ───────────────────────────── Diagnostics, MappedOutput & Transformed ─────────────────────────────
pub struct ExternalDiagnostic {
    start: u32 = 0, end: u32 = 0, source: ByteBuf = ByteBuf{}, code: i32 = 0, text: ByteBuf = ByteBuf{},
    ~init() { _.source.~init(); _.text.~init(); }
}
pub struct ExternalDiagnosticList {
    ptr: ([*]ExternalDiagnostic!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(ExternalDiagnostic, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: ExternalDiagnostic) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = move item; }
        _.len_val += 1;
    }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub struct DiagnosticDirective {
    virtual_start: u32 = 0, virtual_end: u32 = 0, if_unused: ExternalDiagnostic? = null,
    ~init() { if (_.if_unused != null) { let d = _.if_unused.?; d.~init(); _.if_unused = null; } }
}
pub struct DiagnosticDirectiveList {
    ptr: ([*]DiagnosticDirective!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(DiagnosticDirective, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: DiagnosticDirective) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = move item; }
        _.len_val += 1;
    }
    fn slice(): []const DiagnosticDirective {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]DiagnosticDirective = undefined;
        return empty[0..0];
    }
    fn len(): usize { return _.len_val; }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub struct MappedOutput {
    text: ByteBuf = ByteBuf{}, virtual_extension: []const u8 = "", span_map: SpanMap = SpanMap{},
    directives: DiagnosticDirectiveList = DiagnosticDirectiveList{},
    ~init() { _.text.~init(); _.span_map.~init(); _.directives.~init(); }
}
pub struct MappedOutputList {
    ptr: ([*]MappedOutput!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 4) 4 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(MappedOutput, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: MappedOutput) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = move item; } _.len_val += 1; }
    fn slice(): []const MappedOutput {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]MappedOutput = undefined;
        return empty[0..0];
    }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub struct Transformed {
    canonical: MappedOutput = MappedOutput{}, diagnostics: ExternalDiagnosticList = ExternalDiagnosticList{},
    supplemental: MappedOutputList = MappedOutputList{},
    ~init() { _.canonical.~init(); _.diagnostics.~init(); _.supplemental.~init(); }
}
pub union(enum) OptionPathSegment {
    property: ByteBuf, index: usize,
    ~init() { switch (*_) { .property *b => b.~init(), else => {}, } }
}
pub struct OptionPathSegmentList {
    ptr: ([*]OptionPathSegment!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 4) 4 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(OptionPathSegment, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: OptionPathSegment) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = move item; }
        _.len_val += 1;
    }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub struct OptionDiagnostic {
    mapper: usize = 0, path: OptionPathSegmentList = OptionPathSegmentList{}, source: ByteBuf = ByteBuf{}, code: i32 = 0,
    text: ByteBuf = ByteBuf{},
    ~init() { _.path.~init(); _.source.~init(); _.text.~init(); }
}
pub struct OptionDiagnosticList {
    ptr: ([*]OptionDiagnostic!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 4) 4 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(OptionDiagnostic, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: OptionDiagnostic) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = move item; }
        _.len_val += 1;
    }
    fn appendFrom(*_, other: *OptionDiagnosticList) {
        let i: usize = 0;
        while (i < other.len_val) : (i += 1) { unsafe { _.push(move other.ptr.?[i]); } }
        other.len_val = 0;
    }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
// ───────────────────────────── Processes & Project ─────────────────────────────
pub struct Initialized {
    encoding: PositionEncoding = .Utf8, diagnostic_source: ByteBuf = ByteBuf{},
    fn clone(): Initialized { return Initialized{ encoding: _.encoding, diagnostic_source: _.diagnostic_source.clone() }; }
    ~init() { _.diagnostic_source.~init(); }
}
pub union(enum) InitResult {
    ok: Initialized, failure: InitializeError,
    fn clone(): InitResult {
        switch (_) { .ok v => return InitResult{ .ok = v.clone() }, .failure f => return InitResult{ .failure = f.clone() }, }
    }
    ~init() { switch (*_) { .ok *v => v.~init(), .failure *f => f.~init(), } }
}
pub struct Handshake {
    identity: ByteBuf = ByteBuf{},
    result: InitResult = InitResult{ .failure = InitializeError{ .no_response = {} } },
    ~init() { _.identity.~init(); _.result.~init(); }
}
pub struct HandshakeList {
    ptr: ([*]Handshake!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 4) 4 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(Handshake, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: Handshake) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = move item; } _.len_val += 1; }
    fn slice(): []const Handshake { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]Handshake = undefined; return empty[0..0]; }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
fn isReservedDiagnosticSource(source: []const u8): bool {
    if (cmEqIgnoreAsciiCase(source, "typescript") || cmEqIgnoreAsciiCase(source, "tsc")) return true;
    const decls: [3][]const u8 = ["d.ts", "d.cts", "d.mts"];
    let i: usize = 0;
    while (i < decls.len) : (i += 1) { if (cmEqIgnoreAsciiCase(source, decls[i])) return true; }
    i = 0;
    while (i < SUPPORTED_VIRTUAL_EXTENSIONS.len) : (i += 1) {
        const ext = SUPPORTED_VIRTUAL_EXTENSIONS[i];
        if (cmEqIgnoreAsciiCase(source, ext[1..ext.len])) return true;
    }
    return false;
}
pub struct Processes {
    transport: Transport, connections: HandshakeList = HandshakeList{}, next_project: u64 = 0,
    static fn create(transport: Transport): Processes { return Processes{ transport: transport }; }
    fn close() { _.transport.close(); }
    fn connectionFor(*_, mapper: *const Mapper!): InitResult {
        const identity = unsafe { mapper.identity() }; const cs = _.connections.slice(); let i: usize = 0;
        while (i < cs.len) : (i += 1) { if (cmBytesEql(cs[i].identity.slice(), identity.slice())) { return cs[i].result.clone(); } }
        const res = _.initialize(mapper);
        switch (res) { .failure => _.transport.stop(mapper), else => {}, }
        const cloned = res.clone();
        _.connections.push(Handshake{ identity: identity.clone(), result: move res });
        return cloned;
    }
    fn initialize(mapper: *const Mapper!): InitResult {
        let encs = JsonList{};
        encs.push(Json.fromStr("utf-8"));
        encs.push(Json.fromStr("utf-16"));
        let params = JsonPairList{};
        params.push(jsonMember("positionEncodings", Json{ .array_val = move encs }));
        const req = Call{ mapper: mapper, method: .Initialize, params: Json{ .object_val = move params } };
        const call_res = _.transport.call(unsafe { &req }); let response_opt: Json? = null;
        switch (call_res) {
            .ok opt => { if (v := opt) response_opt = v.clone(); }
            .failure err_val => {
                switch (err_val) {
                    .not_started d => {
                        const cmd = if (unsafe { mapper.exec.len() } > 0)
                            ByteBuf.fromSlice(unsafe { mapper.exec.getSlice(0) })
                        else
                            ByteBuf{};
                        return InitResult{
                            .failure = InitializeError{ .process_start = ProcessStartInfo{ command: move cmd, detail: d.clone() } },
                        };
                    }
                    .exited c => return InitResult{ .failure = InitializeError{ .process_exit = c } },
                    .timed_out => return InitResult{ .failure = InitializeError{ .no_response = {} } },
                    .failed d => return InitResult{ .failure = InitializeError{ .request = d.clone() } },
                }
            }
        }
        const response = response_opt ?? return InitResult{ .failure = InitializeError{ .invalid_response = "jsontext: unexpected EOF" }, };
        const invalid_msg = "it isn't an object with the expected properties";
        const fields = Fields.of(unsafe { &response }) ?? return InitResult{ .failure = InitializeError{ .invalid_response = invalid_msg }, };
        const encoding_bytes = fields.getString("positionEncoding") ?? return InitResult{
            .failure = InitializeError{ .invalid_response = invalid_msg },
        };
        const source = fields.getString("diagnosticSource") ?? return InitResult{
            .failure = InitializeError{ .invalid_response = invalid_msg },
        };
        let encoding: PositionEncoding = .Utf8;
        if (cmBytesEql(encoding_bytes, "utf-8")) {
            encoding = .Utf8;
        } else if (cmBytesEql(encoding_bytes, "utf-16")) {
            encoding = .Utf16;
        } else { return InitResult{ .failure = InitializeError{ .position_encoding = ByteBuf.fromSlice(encoding_bytes) } }; }
        if (cmIsWhitespaceOnly(source)) { return InitResult{ .failure = InitializeError{ .empty_diagnostic_source = {} } }; }
        if (isReservedDiagnosticSource(source)) {
            return InitResult{ .failure = InitializeError{ .reserved_diagnostic_source = ByteBuf.fromSlice(source) } };
        }
        return InitResult{ .ok = Initialized{ encoding: encoding, diagnostic_source: ByteBuf.fromSlice(source) } };
    }
    ~init() { _.connections.~init(); }
}
pub struct ProjectEntry {
    handle: ByteBuf = ByteBuf{}, is_open: bool = false,
    option_diagnostics: OptionDiagnosticList = OptionDiagnosticList{},
    ~init() { _.handle.~init(); _.option_diagnostics.~init(); }
}
pub struct ProjectEntryList {
    ptr: ([*]ProjectEntry!)? = null, len_val: usize = 0, cap_val: usize = 0,
    static fn initN(n: usize): ProjectEntryList {
        let out = ProjectEntryList{};
        if (n == 0) return out;
        unsafe {
            let mem = std.heap.c_allocator.alloc(ProjectEntry, n) catch @panic("OOM");
            let i: usize = 0;
            while (i < n) : (i += 1) { mem[i] = ProjectEntry{}; }
            out.ptr = mem.ptr;
            out.len_val = n;
            out.cap_val = n;
        }
        return out;
    }
    fn sliceMut(*_): []ProjectEntry {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]ProjectEntry = undefined;
        return empty[0..0];
    }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub struct Failures { count: u32 = 0, is_unavailable: bool = false, }
pub struct Closed {
    diagnostics: ProblemList = ProblemList{},
    option_diagnostics: OptionDiagnosticList = OptionDiagnosticList{},
    ~init() { _.diagnostics.~init(); _.option_diagnostics.~init(); }
}
pub union(enum) Outcome {
    transformed: Transformed, failed: Problem?,
    ~init() {
        switch (*_) { .transformed *t => t.~init(), .failed *opt => { if (opt.* != null) { let p = opt.*.?; p.~init(); opt.* = null; } } }
    }
}
pub union(enum) TransformResult {
    ok: Transformed, failure: TransformError,
    ~init() { switch (*_) { .ok *t => t.~init(), .failure *f => f.~init(), } }
}
pub struct OpenProject {
    handle: ByteBuf = ByteBuf{}, initialized: Initialized = Initialized{},
    ~init() { _.handle.~init(); _.initialized.~init(); }
}
pub union(enum) OpenProjectResult {
    ok: OpenProject, failure: TransformError,
    ~init() { switch (*_) { .ok *o => o.~init(), .failure *f => f.~init(), } }
}
pub struct Project {
    processes: (*Processes!)? = null, mappers: []const Mapper = undefined, config_file_name: []const u8 = "",
    compiler_options: *const Json!, entries: ProjectEntryList = ProjectEntryList{}, failures: List<Failures> = List<Failures>{},
    diagnostics: ProblemList = ProblemList{},
    static fn create(
        processes: (*Processes!)?, mappers: []const Mapper, config_file_name: []const u8, compiler_options: *const Json!,
    ): Project {
        let failures = List<Failures>{}; let i: usize = 0;
        while (i < mappers.len) : (i += 1) { failures.push(Failures{}); }
        return Project{
            processes: processes, mappers: mappers, config_file_name: config_file_name, compiler_options: compiler_options,
            entries: ProjectEntryList.initN(mappers.len), failures: failures.takeAll(),
            diagnostics: ProblemList{},
        };
    }
    fn transform(
        *_, mapper: usize, file_name: []const u8, content: []const u8,
        file_exists: *const fn ([]const u8) bool,
    ): Outcome {
        const label = _.mappers[mapper].name.slice(); const cur_fail = _.failures.get(mapper);
        if (cur_fail.is_unavailable || cur_fail.count >= MAX_CONTENT_MAPPER_FAILURES) { return Outcome{ .failed = null }; }
        if (_.processes == null) {
            const empty_args: [0][]const u8 = undefined;
            return _.recordUnavailable(mapper, Problem.create(18068, empty_args[0..0], .ContentMappersKey));
        }
        const procs = _.processes.?;
        const req_res = _.requestTransform(procs, mapper, file_name, content);
        switch (req_res) {
            .ok transformed => {
                const sups = transformed.supplemental.slice(); let si: usize = 0;
                while (si < sups.len) : (si += 1) {
                    const sname = supplementalFileName(file_name, si, sups[si].virtual_extension);
                    if (file_exists(sname.slice())) {
                        const coll = TransformError{ .supplemental_file_collision = move sname };
                        return _.handleTransformFailure(mapper, label, coll);
                    }
                }
                return Outcome{ .transformed = move transformed };
            }
            .failure err_val => return _.handleTransformFailure(mapper, label, err_val),
        }
    }
    fn handleTransformFailure(*_, mapper: usize, label: []const u8, err_val: TransformError): Outcome {
        switch (err_val) { .initialize ie => return _.recordUnavailable(mapper, ie.problem(label)), else => {}, }
        let f = _.failures.get(mapper);
        if (f.count >= MAX_CONTENT_MAPPER_FAILURES) return Outcome{ .failed = null };
        f.count += 1;
        _.failures.set(mapper, f);
        if (f.count == MAX_CONTENT_MAPPER_FAILURES) {
            const times = cmFormatU32(MAX_CONTENT_MAPPER_FAILURES); const a: [2][]const u8 = [label, times.slice()];
            _.diagnostics.push(Problem.create(18070, a[0..2], .Nowhere));
        }
        return Outcome{ .failed = err_val.problem(label) };
    }
    fn recordUnavailable(*_, mapper: usize, move problem: Problem): Outcome {
        let f = _.failures.get(mapper);
        if (!f.is_unavailable) {
            f.is_unavailable = true;
            _.failures.set(mapper, f);
            _.diagnostics.push(move problem);
        } else { problem.~init(); }
        return Outcome{ .failed = null };
    }
    fn requestTransform(
        *_, processes: *Processes!, mapper_index: usize, file_name: []const u8, content: []const u8,
    ): TransformResult {
        const mapper = unsafe { &_.mappers[mapper_index] }; const opened_res = _.open(processes, mapper_index);
        let handle = ByteBuf{}; let initialized = Initialized{};
        switch (opened_res) {
            .ok op => { handle = op.handle.clone(); initialized = op.initialized.clone(); }
            .failure err_val => {
                let is_init_err = false;
                switch (err_val) { .initialize => { is_init_err = true; } else => {}, }
                if (is_init_err && unsafe { mapper.dynamic_config }) {
                    return TransformResult{ .failure = TransformError{ .project = .Failed } };
                }
                return TransformResult{ .failure = move err_val };
            }
        }
        let params = JsonPairList{};
        params.push(jsonMember("fileName", pathValue(file_name))); params.push(jsonMember("content", Json.fromStr(content)));
        params.push(jsonMember("projectHandle", Json{ .string_val = move handle }));
        const req = Call{ mapper: mapper, method: .Transform, params: Json{ .object_val = move params } };
        const resp_res = unsafe { processes.transport.call(&req) };
        switch (resp_res) {
            .ok opt => {
                const resp = opt ?? return TransformResult{ .failure = TransformError{ .response = {} } };
                return decodeTransformResult(unsafe { &resp }, content, unsafe { &initialized });
            }
            .failure => return TransformResult{ .failure = TransformError{ .request = {} } },
        }
    }
    fn open(*_, processes: *Processes!, mapper_index: usize): OpenProjectResult {
        let procs_ptr = processes; const mapper = unsafe { &_.mappers[mapper_index] }; let entries = _.entries.sliceMut();
        const init_res = unsafe { procs_ptr.connectionFor(mapper) };
        let initialized = Initialized{};
        switch (init_res) {
            .ok v => { initialized = v.clone(); }
            .failure f => return OpenProjectResult{ .failure = TransformError{ .initialize = f.clone() } },
        }
        if (entries[mapper_index].is_open) {
            return OpenProjectResult{ .ok = OpenProject{ handle: entries[mapper_index].handle.clone(), initialized: initialized.clone() }, };
        }
        if (entries[mapper_index].handle.isEmpty()) {
            const id = unsafe { processes.next_project };
            unsafe { processes.next_project += 1; }
            const ident = unsafe { mapper.identity() }; const id_s = cmFormatU64(id);
            entries[mapper_index].handle = ByteBuf.concat3(ident.slice(), ":", id_s.slice());
        }
        let params = JsonPairList{};
        params.push(jsonMember("configFileName", pathValue(_.config_file_name)));
        params.push(jsonMember("projectHandle", Json{ .string_val = entries[mapper_index].handle.clone() }));
        if (opts := unsafe { mapper.options }) { params.push(jsonMember("options", opts.clone())); }
        params.push(jsonMember("compilerOptions", unsafe { _.compiler_options.clone() }));
        const req = Call{ mapper: mapper, method: .OpenProject, params: Json{ .object_val = move params } };
        const resp_res = unsafe { processes.transport.call(&req) };
        switch (resp_res) {
            .ok opt => {
                const resp = opt ?? return OpenProjectResult{ .failure = TransformError{ .project = .MalformedResponse } };
                const dec_res = decodeOpenProjectResult(unsafe { &resp }, mapper, mapper_index, initialized.diagnostic_source.slice());
                switch (dec_res) {
                    .ok opt_diags => {
                        entries[mapper_index].is_open = true;
                        entries[mapper_index].option_diagnostics = move opt_diags;
                        return OpenProjectResult{
                            .ok = OpenProject{ handle: entries[mapper_index].handle.clone(), initialized: move initialized },
                        };
                    }
                    .failure pe => return OpenProjectResult{ .failure = TransformError{ .project = pe } },
                }
            }
            .failure => return OpenProjectResult{ .failure = TransformError{ .project = .Failed } },
        }
    }
    fn close(*_): Closed {
        let option_diagnostics = OptionDiagnosticList{};
        if (procs := _.processes) {
            let entries = _.entries.sliceMut(); let i: usize = 0;
            while (i < _.mappers.len && i < entries.len) : (i += 1) {
                if (!entries[i].is_open) continue;
                option_diagnostics.appendFrom(*entries[i].option_diagnostics);
                let params = JsonPairList{};
                params.push(jsonMember("projectHandle", Json{ .string_val = entries[i].handle.take() }));
                const req = Call{ mapper: unsafe { &_.mappers[i] }, method: .CloseProject, params: Json{ .object_val = move params }, };
                const res = unsafe { procs.transport.call(&req) };
                * = res;
            }
        }
        return Closed{diagnostics: _.diagnostics.takeAll(), option_diagnostics: move option_diagnostics, };
    }
    ~init() { _.entries.~init(); _.failures.~init(); _.diagnostics.~init(); }
}
pub fn supplementalFileName(file_name: []const u8, index: usize, virtual_extension: []const u8): ByteBuf {
    const idx_s = cmFormatUsize(index);
    return ByteBuf.concat4(file_name, ".", idx_s.slice(), virtual_extension);
}
fn pathValue(path: []const u8): Json { return Json{ .string_val = displayedPath(path) }; }
// ───────────────────────────── Decoding & Position Normalization ─────────────────────────────
pub struct Fields {
    pairs: []const JsonPair = undefined,
    static fn of(value: *const Json!): Fields? {
        if (unsafe { value.isNull() }) { let empty: [0]JsonPair = undefined; return Fields{ pairs: empty[0..0] }; }
        if (obj := unsafe { value.asObject() }) return Fields{ pairs: obj };
        return null;
    }
    fn get(name: []const u8): (*const Json!)? {
        let i: usize = _.pairs.len;
        while (i > 0) {
            i -= 1;
            if (cmBytesEql(_.pairs[i].key.slice(), name)) { if (_.pairs[i].value.isNull()) return null; return unsafe { &_.pairs[i].value }; }
        }
        return null;
    }
    fn getString(name: []const u8): ([]const u8)? {
        if (v := _.get(name)) return unsafe { v.asStr() };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }
    fn getList(name: []const u8): ([]const Json)? {
        if (v := _.get(name)) return unsafe { v.asArray() };
        let empty: [0]Json = undefined;
        return empty[0..0];
    }
    fn getInteger(name: []const u8): i64? { if (v := _.get(name)) return parseJsonInteger(v); return 0; }
    fn getInt32(name: []const u8): i32? { if (v := _.get(name)) return parseJsonInt32(v); return 0; }
}
fn parseJsonInteger(value: *const Json!): i64? {
    const limit: f64 = 9007199254740992.0;
    switch (unsafe { value.* }) {
        .number_val n => { if (@trunc(n) == n && @abs(n) <= limit) return @as(i64, @intFromFloat(n)); return null; }
        else => return null,
    }
}
fn parseJsonInt32(value: *const Json!): i32? {
    const n = parseJsonInteger(value) ?? return null;
    if (n < -2147483648 || n > 2147483647) return null;
    return n as i32;
}
fn segmentTuple(tuple: *const Json!): ([]const Json)? {
    if (unsafe { tuple.isNull() }) { let empty: [0]Json = undefined; return empty[0..0]; }
    return unsafe { tuple.asArray() };
}
fn segmentNumber(value: *const Json!): i32? { if (unsafe { value.isNull() }) return 0; return parseJsonInt32(value); }
pub struct WideCharacter { utf16_end: u32 = 0, extra_bytes: u32 = 0, }
pub struct ByteRange { start: u32 = 0, end: u32 = 0, }
pub struct PositionNormalizer {
    text: []const u8 = "", has_wide: bool = false, wide_characters: List<WideCharacter> = List<WideCharacter>{}, length: i64 = 0,
    static fn create(text: []const u8, encoding: PositionEncoding): PositionNormalizer? {
        if (text.len > 4294967295) return null;
        if (encoding == .Utf8 || cmIsAscii(text)) { return PositionNormalizer{text: text, has_wide: false, length: text.len as i64, }; }
        let wide = List<WideCharacter>{}; let delta: u32 = 0; let at: usize = 0;
        while (at < text.len) {
            if (text[at] < 0x80) { at += 1; continue; }
            const step = cmDecodeUtf8(text, at);
            at += step.size;
            const utf16_units: u32 = if (step.cp >= 0x10000) 2 else 1;
            delta += (step.size as u32) - utf16_units;
            wide.push(WideCharacter{ utf16_end: (at as u32) - delta, extra_bytes: delta });
        }
        return PositionNormalizer{ text: text, has_wide: true, wide_characters: wide.takeAll(), length: ((text.len as u32) - delta) as i64, };
    }
    fn normalize(position: i64): u32? {
        if (position < 0 || position > _.length) return null;
        const pos = position as u32; let byte_pos = pos;
        if (_.has_wide) {
            const ws = _.wide_characters.slice(); let lo: usize = 0; let hi: usize = ws.len;
            while (lo < hi) { const mid = lo + (hi - lo) / 2; if (ws[mid].utf16_end <= pos) { lo = mid + 1; } else { hi = mid; } }
            if (lo > 0) byte_pos += ws[lo - 1].extra_bytes;
        }
        const bidx = byte_pos as usize;
        if (bidx < _.text.len && (_.text[bidx] & 0xC0) == 0x80) return null;
        return byte_pos;
    }
    fn normalizeRange(start: i64, length: i64): ByteRange? {
        if (length < 0) return null;
        if (start > 9223372036854775807 - length) return null;
        const s = _.normalize(start) ?? return null; const e = _.normalize(start + length) ?? return null;
        return ByteRange{ start: s, end: e };
    }
    ~init() { _.wide_characters.~init(); }
}
pub struct RawOptionDiagnostic { path: []const Json = undefined, text: []const u8 = "", code: i32 = 0, }
pub struct RawDiagnostic { start: i64 = 0, length: i64 = 0, code: i32 = 0, text: []const u8 = "", }
pub union(enum) DecodeOpenProjectResult {
    ok: OptionDiagnosticList, failure: ProjectError,
    ~init() { switch (*_) { .ok *list => list.~init(), else => {}, } }
}
fn decodeOpenProjectResult(
    response: *const Json!, mapper: *const Mapper!, mapper_index: usize, diagnostic_source: []const u8,
): DecodeOpenProjectResult {
    const fields = Fields.of(response) ?? return DecodeOpenProjectResult{ .failure = .MalformedResponse };
    const config_identity = fields.getString("configIdentity") ?? return DecodeOpenProjectResult{ .failure = .MalformedResponse };
    const watched_files = fields.getList("watchedFiles") ?? return DecodeOpenProjectResult{ .failure = .MalformedResponse };
    const option_diagnostics = fields.getList("optionDiagnostics") ?? return DecodeOpenProjectResult{ .failure = .MalformedResponse };
    let i: usize = 0;
    while (i < watched_files.len) : (i += 1) {
        if (watched_files[i].asStr() == null) return DecodeOpenProjectResult{ .failure = .MalformedResponse };
    }
    let raw_decoded = List<RawOptionDiagnostic>{};
    i = 0;
    while (i < option_diagnostics.len) : (i += 1) {
        const df = Fields.of(unsafe { &option_diagnostics[i] }) ?? return DecodeOpenProjectResult{ .failure = .MalformedResponse };
        const p = df.getList("path") ?? return DecodeOpenProjectResult{ .failure = .MalformedResponse };
        const t = df.getString("messageText") ?? return DecodeOpenProjectResult{ .failure = .MalformedResponse };
        const c = df.getInt32("code") ?? return DecodeOpenProjectResult{ .failure = .MalformedResponse };
        raw_decoded.push(RawOptionDiagnostic{ path: p, text: t, code: c });
    }
    const is_dynamic = unsafe { mapper.dynamic_config };
    if (is_dynamic && config_identity.len == 0) return DecodeOpenProjectResult{ .failure = .MissingConfigIdentity };
    if (!is_dynamic && config_identity.len > 0) return DecodeOpenProjectResult{ .failure = .UnexpectedConfigIdentity };
    if (!is_dynamic && watched_files.len > 0) return DecodeOpenProjectResult{ .failure = .UnexpectedWatchedFiles };
    i = 0;
    while (i < watched_files.len) : (i += 1) {
        if (name := watched_files[i].asStr()) {
            if (!isRootedDiskPath(name)) return DecodeOpenProjectResult{ .failure = .NonAbsoluteWatchedFile };
        }
    }
    let out = OptionDiagnosticList{}; const rs = raw_decoded.slice();
    i = 0;
    while (i < rs.len) : (i += 1) {
        let segs = OptionPathSegmentList{}; let si: usize = 0;
        while (si < rs[i].path.len) : (si += 1) {
            switch (rs[i].path[si]) {
                .string_val prop => segs.push(OptionPathSegment{ .property = prop.clone() }),
                .number_val => {
                    const idx_opt = parseJsonInteger(unsafe { &rs[i].path[si] });
                    if (idx_v := idx_opt) {
                        if (idx_v < 0) return DecodeOpenProjectResult{ .failure = .MalformedResponse };
                        segs.push(OptionPathSegment{ .index = idx_v as usize });
                    } else { return DecodeOpenProjectResult{ .failure = .MalformedResponse }; }
                }
                else => return DecodeOpenProjectResult{ .failure = .MalformedResponse },
            }
        }
        out.push(OptionDiagnostic{
            mapper: mapper_index, path: move segs, source: ByteBuf.fromSlice(diagnostic_source), code: rs[i].code,
            text: ByteBuf.fromSlice(rs[i].text),
        });
    }
    return DecodeOpenProjectResult{ .ok = move out };
}
pub struct RawDirective {
    original_start: i64 = 0, original_length: i64 = 0, virtual_start: i64 = 0, virtual_end: i64 = 0, policy: u8 = 0,
    unused_expect_directive_index: i64? = null,
}
pub struct UnusedExpectDirectiveDiagnostic { code: i32 = 0, text: []const u8 = "", }
pub struct RawOutput {
    text: []const u8 = "", extension: []const u8 = "", mappings: []const Json = undefined,
    unused_expect_directive_diagnostics: List<UnusedExpectDirectiveDiagnostic> = List<UnusedExpectDirectiveDiagnostic>{},
    directives: List<RawDirective> = List<RawDirective>{},
    static fn of(fields: Fields): RawOutput? {
        let unused = List<UnusedExpectDirectiveDiagnostic>{}; let directives = List<RawDirective>{};
        if (all_ptr := fields.get("diagnosticDirectives")) {
            const all = Fields.of(all_ptr) ?? return null;
            const ulist = all.getList("unusedExpectDirectiveDiagnostics") ?? return null;
            let i: usize = 0;
            while (i < ulist.len) : (i += 1) {
                const df = Fields.of(unsafe { &ulist[i] }) ?? return null;
                const code = df.getInt32("code") ?? return null;
                const text = df.getString("messageText") ?? return null;
                unused.push(UnusedExpectDirectiveDiagnostic{ code: code, text: text });
            }
            const dlist = all.getList("directives") ?? return null;
            i = 0;
            while (i < dlist.len) : (i += 1) {
                const arr = dlist[i].asArray() ?? return null;
                if (arr.len != 5 && arr.len != 6) return null;
                const a = parseJsonInteger(unsafe { &arr[0] }) ?? return null;
                const b = parseJsonInteger(unsafe { &arr[1] }) ?? return null;
                const c = parseJsonInteger(unsafe { &arr[2] }) ?? return null;
                const d = parseJsonInteger(unsafe { &arr[3] }) ?? return null;
                const pol = parseJsonInteger(unsafe { &arr[4] }) ?? return null;
                if (pol < 0 || pol > 255) return null;
                let idx_val: i64? = null;
                if (arr.len == 6) { idx_val = parseJsonInteger(unsafe { &arr[5] }) ?? return null; }
                directives.push(RawDirective{
                    original_start: a, original_length: b, virtual_start: c, virtual_end: d, policy: pol as u8,
                    unused_expect_directive_index: idx_val,
                });
            }
        }
        const mappings = fields.getList("mappings") ?? return null;
        let mi: usize = 0;
        while (mi < mappings.len) : (mi += 1) {
            const tup = segmentTuple(unsafe { &mappings[mi] }) ?? return null;
            let ti: usize = 0;
            while (ti < tup.len) : (ti += 1) { if (segmentNumber(unsafe { &tup[ti] }) == null) return null; }
        }
        const text = fields.getString("text") ?? return null;
        const ext = fields.getString("extension") ?? return null;
        return RawOutput{
            text: text, extension: ext, mappings: mappings, unused_expect_directive_diagnostics: unused.takeAll(),
            directives: directives.takeAll(),
        };
    }
    ~init() { _.unused_expect_directive_diagnostics.~init(); _.directives.~init(); }
}
pub struct RawOutputList {
    ptr: ([*]RawOutput!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 4) 4 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(RawOutput, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: RawOutput) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = move item; } _.len_val += 1; }
    fn slice(): []const RawOutput { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]RawOutput = undefined; return empty[0..0]; }
    ~init() {
        unsafe {
            if (p := _.ptr) { let i: usize = 0; while (i < _.len_val) : (i += 1) { p[i].~init(); } std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}
pub struct NormalizedOutput {
    text: []const u8 = "", virtual_extension: []const u8 = "", segments: List<UncheckedSegment> = List<UncheckedSegment>{},
    directives: DiagnosticDirectiveList = DiagnosticDirectiveList{},
    fn validateOutput(*_, original: []const u8): ValidateOutputResult {
        const sm_res = validateSpanMap(_.segments.slice(), _.text, original);
        switch (sm_res) {
            .ok sm => {
                return ValidateOutputResult{
                    .ok = MappedOutput{
                        text: ByteBuf.fromSlice(_.text), virtual_extension: _.virtual_extension, span_map: move sm,
                        directives: move _.directives,
                    },
                };
            }
            .failure me => return ValidateOutputResult{ .failure = me },
        }
    }
    ~init() { _.segments.~init(); _.directives.~init(); }
}
pub union(enum) ValidateOutputResult {
    ok: MappedOutput, failure: MappingError,
    ~init() { switch (*_) { .ok *mo => mo.~init(), else => {}, } }
}
pub union(enum) NormalizeOutputResult {
    ok: NormalizedOutput, failure: TransformError,
    ~init() { switch (*_) { .ok *no => no.~init(), .failure *f => f.~init(), } }
}
pub union(enum) NormalizeDirectivesResult {
    ok: DiagnosticDirectiveList, failure: TransformError,
    ~init() { switch (*_) { .ok *d => d.~init(), .failure *f => f.~init(), } }
}
fn sortUncheckedSegments(list: *List<UncheckedSegment>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j: usize = i;
        while (j > 0 && s[j - 1].virtual_start > key.virtual_start) : (j -= 1) { s[j] = s[j - 1]; }
        s[j] = key;
    }
}
fn normalizeRawOutput(
    raw: *const RawOutput!, original_positions: *const PositionNormalizer!, initialized: *const Initialized!,
): NormalizeOutputResult {
    let virtual_extension: ([]const u8)? = null; let i: usize = 0;
    while (i < SUPPORTED_VIRTUAL_EXTENSIONS.len) : (i += 1) {
        if (cmBytesEql(SUPPORTED_VIRTUAL_EXTENSIONS[i], unsafe { raw.extension })) {
            virtual_extension = SUPPORTED_VIRTUAL_EXTENSIONS[i];
            break;
        }
    }
    const vext = virtual_extension ?? return NormalizeOutputResult{
        .failure = TransformError{ .virtual_extension = ByteBuf.fromSlice(unsafe { raw.extension }) },
    };
    const virtual_positions = PositionNormalizer.create(unsafe { raw.text }, unsafe { initialized.encoding }) ?? return NormalizeOutputResult{
        .failure = TransformError{ .response = {} },
    };
    let segments = List<UncheckedSegment>{}; const maps = unsafe { raw.mappings };
    i = 0;
    while (i < maps.len) : (i += 1) {
        const tup = segmentTuple(unsafe { &maps[i] }) ?? return NormalizeOutputResult{ .failure = TransformError{ .response = {} } };
        if (tup.len != 5 && tup.len != 6) return NormalizeOutputResult{ .failure = TransformError{ .response = {} } };
        let nums: [6]i32 = [0, 0, 0, 0, 0, FEATURE_MASK]; let ti: usize = 0;
        while (ti < tup.len) : (ti += 1) {
            nums[ti] = segmentNumber(unsafe { &tup[ti] }) ?? return NormalizeOutputResult{ .failure = TransformError{ .response = {} } };
        }
        const vs = nums[0] as i64; const vl = nums[1] as i64; const os = nums[2] as i64; const ol = nums[3] as i64;
        const nv_s = virtual_positions.normalize(vs) ?? return NormalizeOutputResult{ .failure = TransformError{ .response = {} } };
        const nv_e = virtual_positions.normalize(vs + vl) ?? return NormalizeOutputResult{ .failure = TransformError{ .response = {} } };
        const no_s = unsafe { original_positions.normalize(os) } ?? return NormalizeOutputResult{ .failure = TransformError{ .response = {} } };
        const no_e = unsafe { original_positions.normalize(os + ol) } ?? return NormalizeOutputResult{ .failure = TransformError{ .response = {} } };
        segments.push(UncheckedSegment{
            virtual_start: nv_s, virtual_end: nv_e, original_start: no_s, original_end: no_e, kind: nums[4],
            features: nums[5],
        });
    }
    sortUncheckedSegments(*segments);
    const dir_res = normalizeDirectives(
        raw,
        unsafe { &virtual_positions },
        original_positions,
        unsafe { initialized.diagnostic_source.slice() },
    );
    switch (dir_res) {
        .ok dirs => {
            return NormalizeOutputResult{
                .ok = NormalizedOutput{
                    text: unsafe { raw.text },
                    virtual_extension: vext, segments: segments.takeAll(), directives: move dirs,
                },
            };
        }
        .failure f => return NormalizeOutputResult{ .failure = move f },
    }
}
fn normalizeDirectives(
    raw: *const RawOutput!, virtual_positions: *const PositionNormalizer!, original_positions: *const PositionNormalizer!,
    diagnostic_source: []const u8,
): NormalizeDirectivesResult {
    const unused_diags = unsafe { raw.unused_expect_directive_diagnostics.slice() };
    const raw_dirs = unsafe { raw.directives.slice() }; let normalized = DiagnosticDirectiveList{}; let index: usize = 0;
    while (index < raw_dirs.len) : (index += 1) {
        const d = raw_dirs[index];
        let unused_opt: UnusedExpectDirectiveDiagnostic? = null;
        if (d.policy == 0) {
            unused_opt = null;
        } else if (d.policy == 1) { let at: i64 = 0;
            if (explicit := d.unused_expect_directive_index) {
                at = explicit;
            } else if (unused_diags.len == 1) { at = 0;
            } else {
                return NormalizeDirectivesResult{
                    .failure = TransformError{
                        .directive = DirectiveErrorInfo{
                            kind: DirectiveErrorKind{ .expect_missing_unused_diagnostic = {} },
                            index: index, supplemental: null,
                        },
                    },
                };
            }
            if (at < 0 || (at as usize) >= unused_diags.len) {
                return NormalizeDirectivesResult{
                    .failure = TransformError{
                        .directive = DirectiveErrorInfo{
                            kind: DirectiveErrorKind{ .invalid_unused_diagnostic_index = {} },
                            index: index, supplemental: null,
                        },
                    },
                };
            }
            unused_opt = unused_diags[at as usize];
        } else {
            return NormalizeDirectivesResult{
                .failure = TransformError{
                    .directive = DirectiveErrorInfo{ kind: DirectiveErrorKind{ .invalid_policy = d.policy }, index: index, supplemental: null, },
                },
            };
        }
        if (d.virtual_end < d.virtual_start) {
            return NormalizeDirectivesResult{
                .failure = TransformError{
                    .directive = DirectiveErrorInfo{ kind: DirectiveErrorKind{ .invalid_range = {} }, index: index, supplemental: null, },
                },
            };
        }
        const vs = unsafe { virtual_positions.normalize(d.virtual_start) } ?? return NormalizeDirectivesResult{
            .failure = TransformError{
                .directive = DirectiveErrorInfo{ kind: DirectiveErrorKind{ .invalid_range = {} }, index: index, supplemental: null },
            },
        };
        const ve = unsafe { virtual_positions.normalize(d.virtual_end) } ?? return NormalizeDirectivesResult{
            .failure = TransformError{
                .directive = DirectiveErrorInfo{ kind: DirectiveErrorKind{ .invalid_range = {} }, index: index, supplemental: null },
            },
        };
        let if_unused: ExternalDiagnostic? = null;
        if (u := unused_opt) {
            const orig_range = unsafe { original_positions.normalizeRange(d.original_start, d.original_length) } ?? return NormalizeDirectivesResult{
                .failure = TransformError{
                    .directive = DirectiveErrorInfo{ kind: DirectiveErrorKind{ .invalid_range = {} }, index: index, supplemental: null },
                },
            };
            if_unused = ExternalDiagnostic{
                start: orig_range.start, end: orig_range.end, source: ByteBuf.fromSlice(diagnostic_source), code: u.code,
                text: ByteBuf.fromSlice(u.text),
            };
        }
        normalized.push(DiagnosticDirective{ virtual_start: vs, virtual_end: ve, if_unused: move if_unused });
    }
    let sorted = List<usize>{}; let si: usize = 0;
    while (si < normalized.len()) : (si += 1) { sorted.push(si); }
    let ss = sorted.sliceMut(); const ns = normalized.slice(); let i: usize = 1;
    while (i < ss.len) : (i += 1) {
        const key = ss[i]; let j: usize = i;
        while (j > 0 && ns[ss[j - 1]].virtual_start > ns[key].virtual_start) : (j -= 1) { ss[j] = ss[j - 1]; }
        ss[j] = key;
    }
    i = 1;
    while (i < ss.len) : (i += 1) {
        const prev = ss[i - 1]; const next_idx = ss[i];
        if (ns[next_idx].virtual_start < ns[prev].virtual_end) {
            return NormalizeDirectivesResult{
                .failure = TransformError{
                    .directive = DirectiveErrorInfo{ kind: DirectiveErrorKind{ .overlap = {} }, index: next_idx, supplemental: null, },
                },
            };
        }
    }
    return NormalizeDirectivesResult{ .ok = move normalized };
}
fn decodeTransformResult(response: *const Json!, original: []const u8, initialized: *const Initialized!, ): TransformResult {
    const original_positions = PositionNormalizer.create(original, unsafe { initialized.encoding }) ?? return TransformResult{
        .failure = TransformError{ .response = {} },
    };
    const fields = Fields.of(response) ?? return TransformResult{ .failure = TransformError{ .response = {} } };
    const supplemental_json = fields.getList("supplemental") ?? return TransformResult{ .failure = TransformError{ .response = {} } };
    const reported = fields.getList("diagnostics") ?? return TransformResult{ .failure = TransformError{ .response = {} } };
    const raw = RawOutput.of(fields) ?? return TransformResult{ .failure = TransformError{ .response = {} } };
    let raw_supplemental = RawOutputList{}; let i: usize = 0;
    while (i < supplemental_json.len) : (i += 1) {
        const sf = Fields.of(unsafe { &supplemental_json[i] }) ?? return TransformResult{ .failure = TransformError{ .response = {} } };
        const ro = RawOutput.of(sf) ?? return TransformResult{ .failure = TransformError{ .response = {} } };
        raw_supplemental.push(move ro);
    }
    let raw_diagnostics = List<RawDiagnostic>{};
    i = 0;
    while (i < reported.len) : (i += 1) {
        const df = Fields.of(unsafe { &reported[i] }) ?? return TransformResult{ .failure = TransformError{ .response = {} } };
        const st = df.getInteger("start") ?? return TransformResult{ .failure = TransformError{ .response = {} } };
        const ln = df.getInteger("length") ?? return TransformResult{ .failure = TransformError{ .response = {} } };
        const cd = df.getInt32("code") ?? return TransformResult{ .failure = TransformError{ .response = {} } };
        const tx = df.getString("messageText") ?? return TransformResult{ .failure = TransformError{ .response = {} } };
        raw_diagnostics.push(RawDiagnostic{ start: st, length: ln, code: cd, text: tx });
    }
    let canonical_norm = NormalizedOutput{};
    const canon_res = normalizeRawOutput(unsafe { &raw }, unsafe { &original_positions }, initialized);
    switch (canon_res) { .ok no => { canonical_norm = move no; } .failure f => return TransformResult{ .failure = move f }, }
    let sup_outputs = MappedOutputList{}; const rsups = raw_supplemental.slice();
    i = 0;
    while (i < rsups.len) : (i += 1) {
        const sres = normalizeRawOutput(unsafe { &rsups[i] }, unsafe { &original_positions }, initialized);
        switch (sres) {
            .ok mut_no => {
                let no_local = move mut_no; const val_res = no_local.validateOutput(original);
                switch (val_res) {
                    .ok mo => sup_outputs.push(move mo),
                    .failure me => return TransformResult{ .failure = TransformError{ .mappings = me } },
                }
            }
            .failure err_val => {
                switch (err_val) {
                    .directive info => {
                        return TransformResult{
                            .failure = TransformError{ .directive = DirectiveErrorInfo{kind: info.kind, index: info.index, supplemental: i, }, },
                        };
                    }
                    else => return TransformResult{ .failure = move err_val },
                }
            }
        }
    }
    let diagnostics = ExternalDiagnosticList{}; const rds = raw_diagnostics.slice();
    i = 0;
    while (i < rds.len) : (i += 1) {
        const range = original_positions.normalizeRange(rds[i].start, rds[i].length) ?? return TransformResult{
            .failure = TransformError{ .response = {} },
        };
        diagnostics.push(ExternalDiagnostic{
            start: range.start, end: range.end, source: unsafe { initialized.diagnostic_source.clone() },
            code: rds[i].code, text: ByteBuf.fromSlice(rds[i].text),
        });
    }
    const canon_val = canonical_norm.validateOutput(original);
    switch (canon_val) {
        .ok canon_mo => {
            return TransformResult{
                .ok = Transformed{canonical: move canon_mo, diagnostics: move diagnostics, supplemental: move sup_outputs, },
            };
        }
        .failure me => return TransformResult{ .failure = TransformError{ .mappings = me } },
    }
}
