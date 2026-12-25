// Source: bun-v1.5.0 src/js_parser/lower/import_meta_glob.rs | Eco: decouple

/// Expands Vite's `import.meta.glob()` into `{ [file]: () => import(file) }`,
/// or static imports when `eager: true`.

pub const QUERY_PUNCTUATION: []const u8 = ";,?:@$-_.!~*'()|`^";
pub const MAX_PATH_LEN: usize = 4096;

pub enum QueryPart: u8 { Value, Key }
pub enum BelowKind: u8 { Glob, Name }
pub enum ImportMetaGlobModeKind: u8 { LeaveAsWritten, Expand, ExpandAndRecord }
pub enum TokenKind: u8 { TEquals, TQuestionQuestionEquals, TBarBarEquals, TAmpersandAmpersandEquals, Other }
pub enum SymbolKind: u8 { Unbound, Hoisted, Constant, Other }
pub enum ImportKind: u8 { Stmt, Require, Dynamic, RequireResolve }
pub enum PropertyKind: u8 { Normal, Get, Set, Spread }
pub enum UnaryOp: u8 { UnNeg, UnPos, UnNot, Other }
pub enum ExprKind: u8 { Empty, ECall, EDot, EImportMeta, EIdentifier, EImportIdentifier, EArray, EObject, EString, ENumber, EBoolean, EUnary, EMissing, EImport, EArrow, ENew, Other }

/// Variant order matters: the parser keeps the `max` over every use in the file.
pub enum ImportMetaGlobUse: u8 {
    None = 0,
    Called = 1,
    ImportedEagerly = 2,
    Expanded = 3,
    Assigned = 4,

    fn rank(): u8 {
        return switch (_) {
            .None => 0,
            .Called => 1,
            .ImportedEagerly => 2,
            .Expanded => 3,
            .Assigned => 4,
        };
    }

    fn maxWith(other: ImportMetaGlobUse): ImportMetaGlobUse {
        return if (other.rank() > _.rank()) other else _;
    }
}

pub struct OwnedVec<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): OwnedVec<T> { return OwnedVec<T>{}; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn reserve(*_, min_cap: usize) {
        if (min_cap <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap;
        while (new_cap < min_cap) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(T, new_cap) catch @panic("OOM");
            if (_.len_val > 0) {
                if (old := _.ptr) {
                    @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.c_allocator.free(old[0.._.cap]);
                }
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }
    fn push(*_, item: T) {
        if (_.len_val == _.cap) _.reserve(if (_.cap == 0) 8 else _.cap * 2);
        if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; }
    }
    fn appendSlice(*_, items: []const T) {
        if (items.len == 0) return;
        _.reserve(_.len_val + items.len);
        if (*p := _.ptr) {
            unsafe { @memcpy(p[_.len_val.._.len_val + items.len], items); }
            _.len_val += items.len;
        }
    }
    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        if (p := _.ptr) return unsafe { p[_.len_val] };
        return null;
    }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

pub type OwnedBytes = OwnedVec<u8>;

/// Arena-backed byte slab that owns all formatted error messages and computed keys/paths.
pub struct ByteArena {
    buf: OwnedBytes = OwnedBytes.init(),

    static fn init(): ByteArena { return ByteArena{}; }
    fn dup(*_, src: []const u8): []const u8 {
        const start = _.buf.len();
        _.buf.appendSlice(src);
        return _.buf.slice()[start.._.buf.len()];
    }
    fn concat2(*_, a: []const u8, b: []const u8): []const u8 {
        const start = _.buf.len();
        _.buf.reserve(start + a.len + b.len);
        _.buf.appendSlice(a);
        _.buf.appendSlice(b);
        return _.buf.slice()[start.._.buf.len()];
    }
    fn concat3(*_, a: []const u8, b: []const u8, c: []const u8): []const u8 {
        const start = _.buf.len();
        _.buf.reserve(start + a.len + b.len + c.len);
        _.buf.appendSlice(a);
        _.buf.appendSlice(b);
        _.buf.appendSlice(c);
        return _.buf.slice()[start.._.buf.len()];
    }
}

pub struct Loc {
    start: i32 = -1,
    fn isEmpty(): bool { return _.start < 0; }
}

pub struct Ref {
    source_index: u32 = 0,
    inner_idx: u32 = 0,
    is_valid: bool = false,
    static fn none(): Ref { return Ref{}; }
    fn innerIndex(): usize { return _.inner_idx as usize; }
}

pub struct Symbol {
    original_name: []const u8,
    kind: SymbolKind = .Other,
    use_count_estimate: u32 = 0,
    has_namespace_alias: bool = false,
}

pub struct ImportAttribute {
    key: []const u8,
    value: []const u8,
    key_loc: Loc = Loc{},
    value_loc: Loc = Loc{},
}

pub struct ImportRecord {
    path: []const u8,
    kind: ImportKind = .Stmt,
    is_from_glob: bool = false,
    is_unused: bool = false,
    import_type_attr: ([]const u8)? = null,
}

pub struct ObjProp {
    kind: PropertyKind = .Normal,
    key_idx: u32? = null,
    value_idx: u32? = null,
}

pub struct Expr {
    kind: ExprKind = .Empty,
    loc: Loc = Loc{},
    ref_val: Ref = Ref.none(),
    text: []const u8 = "",
    num_val: f64 = 0.0,
    bool_val: bool = false,
    unary_op: UnaryOp = .Other,
    optional_chain: bool = false,
    child_idx: u32? = null,
    list_start: u32 = 0,
    list_len: u32 = 0,

    fn tagName(): []const u8 {
        return switch (_) {
            else => switch (_.kind) {
                .EString => "string",
                .ENumber => "number",
                .EBoolean => "boolean",
                .EArray => "array",
                .EObject => "object",
                .ECall => "call",
                .EDot => "member",
                .EIdentifier, .EImportIdentifier => "identifier",
                .EImportMeta => "import.meta",
                .EArrow => "arrow function",
                .ENew => "new",
                .EUnary => "unary",
                else => "expression",
            },
        };
    }
}

pub struct GlobEntry {
    key: []const u8,
    path: []const u8,
}

pub struct InvalidImportMetaGlob {
    start: i32,
    message: []const u8,
}

pub struct RecordedGlob {
    start: i32,
    is_ok: bool,
    only_keys: bool = false,
    eager: bool = false,
    import_name: []const u8 = "",
    import_type: ([]const u8)? = null,
    entries_start: u32 = 0,
    entries_len: u32 = 0,
    error_start: i32 = -1,
    error_message: []const u8 = "",
}

pub struct Options {
    eager: bool = false,
    exhaustive: bool = false,
    /// Empty means the whole namespace.
    import_name: []const u8 = "",
    /// Empty, or starts with `?`.
    query: []const u8 = "",
    base: []const u8 = "",
}

pub struct GlobLiteral {
    pattern: []const u8,
    loc: Loc,
}

pub struct Invalid {
    loc: Loc,
    message: []const u8,
}

pub struct Literals {
    globs: OwnedVec<GlobLiteral> = OwnedVec<GlobLiteral>.init(),
    options: Options = Options{},
    static fn init(): Literals { return Literals{}; }
}

pub struct Expansion {
    eager: bool = false,
    import_name: []const u8 = "",
    import_type: ([]const u8)? = null,
    path_loc: Loc = Loc{},
    entries: OwnedVec<GlobEntry> = OwnedVec<GlobEntry>.init(),
    static fn init(): Expansion { return Expansion{}; }
}

pub struct ReadResult {
    literals: Literals = Literals.init(),
    invalid: Invalid? = null,
}

pub struct ExpandResult {
    expansion: Expansion = Expansion.init(),
    invalid: Invalid? = null,
}

pub struct Pattern {
    negated: bool = false,
    dir: []const u8 = "",
    below_kind: BelowKind = .Name,
    below: []const u8 = "",

    fn matches(file: []const u8): bool {
        let rel: []const u8 = "";
        if (p := pathBelow(_.dir, file)) { rel = p; } else return false;
        if (_.below_kind == .Name) return std.mem.eql(u8, rel, _.below);
        let posix = withPosixSeparators(rel);
        const s = trimLeadingChar(posix.slice(), '/');
        return globMatch(_.below, s);
    }
}

pub fn isNodeModules(name: []const u8): bool {
    return std.mem.eql(u8, name, "node_modules");
}

pub fn isPathSep(b: u8): bool { return b == '/' || b == '\\'; }

pub fn containsByte(haystack: []const u8, needle: u8): bool {
    for (b of haystack) { if (b == needle) return true; }
    return false;
}

pub fn trimLeadingChar(s: []const u8, ch: u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && s[i] == ch) : (i += 1) {}
    return s[i..];
}

pub fn pathDirname(path: []const u8): ([]const u8)? {
    if (path.len == 0) return null;
    let end = path.len;
    while (end > 1 && isPathSep(path[end - 1])) : (end -= 1) {}
    let i = end;
    while (i > 0) {
        i -= 1;
        if (isPathSep(path[i])) {
            if (i == 0) return path[0..1];
            return path[0..i];
        }
    }
    return null;
}

pub fn pathBelow(ancestor: []const u8, path: []const u8): ([]const u8)? {
    if (ancestor.len == 0) return path;
    if (path.len < ancestor.len || !std.mem.eql(u8, path[0..ancestor.len], ancestor)) return null;
    const below = path[ancestor.len..];
    if (below.len == 0 || isPathSep(ancestor[ancestor.len - 1])) return below;
    if (isPathSep(below[0])) return below[1..];
    return null;
}

fn hexDigitUpper(nibble: u8): u8 {
    const n = nibble & 0x0F;
    return if (n < 10) ('0' + n) else ('A' + (n - 10));
}

fn isAsciiAlnum(b: u8): bool {
    return (b >= '0' && b <= '9') || (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z');
}

pub fn appendQueryComponent(out: *OwnedBytes, text: []const u8, part: QueryPart) {
    for (b of text) {
        if (isAsciiAlnum(b) || containsByte(QUERY_PUNCTUATION, b) || (b == '=' && part == .Value)) {
            out.push(b);
        } else if (b == ' ') {
            out.push('+');
        } else {
            out.push('%');
            out.push(hexDigitUpper(b >> 4));
            out.push(hexDigitUpper(b));
        }
    }
}

pub fn withPosixSeparators(path: []const u8): OwnedBytes {
    let out = OwnedBytes.init();
    out.reserve(path.len);
    for (b of path) { out.push(if (b == '\\') '/' else b); }
    return move out;
}

/// Resolves `rel` against `dir` into a normalized POSIX absolute path, returning `null` if > `MAX_PATH_LEN`.
pub fn absoluteFrom(dir: []const u8, rel: []const u8): OwnedBytes? {
    let joined = OwnedBytes.init();
    if (rel.len > 0 && isPathSep(rel[0])) {
        joined.appendSlice(rel);
    } else {
        joined.appendSlice(dir);
        if (dir.len > 0 && !isPathSep(dir[dir.len - 1])) joined.push('/');
        joined.appendSlice(rel);
    }
    let segs = OwnedVec<[]const u8>.init();
    const raw = joined.slice();
    let i: usize = 0;
    while (i < raw.len) {
        while (i < raw.len && isPathSep(raw[i])) : (i += 1) {}
        const start = i;
        while (i < raw.len && !isPathSep(raw[i])) : (i += 1) {}
        if (i == start) break;
        const seg = raw[start..i];
        if (std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            * = segs.pop();
            continue;
        }
        segs.push(seg);
    }
    let out = OwnedBytes.init();
    out.push('/');
    let idx: usize = 0;
    for (seg of segs.slice()) {
        if (idx > 0) out.push('/');
        out.appendSlice(seg);
        idx += 1;
    }
    if (out.len() > MAX_PATH_LEN) return null;
    return move out;
}

/// Computes a POSIX relative import specifier from `from_dir` to `to_file`, prefixed with `./` unless `../`.
pub fn specifierFrom(from_dir: []const u8, to_file: []const u8): OwnedBytes? {
    let from_norm = OwnedBytes.init();
    if (fn_opt := absoluteFrom(from_dir, "")) { from_norm.appendSlice(fn_opt.slice()); } else return null;
    let to_norm = OwnedBytes.init();
    if (tn_opt := absoluteFrom(to_file, "")) { to_norm.appendSlice(tn_opt.slice()); } else return null;
    let from_segs = OwnedVec<[]const u8>.init();
    let to_segs = OwnedVec<[]const u8>.init();

    const fs = from_norm.slice();
    let i: usize = 0;
    while (i < fs.len) {
        while (i < fs.len && fs[i] == '/') : (i += 1) {}
        const s = i;
        while (i < fs.len && fs[i] != '/') : (i += 1) {}
        if (i > s) from_segs.push(fs[s..i]);
    }
    const ts = to_norm.slice();
    i = 0;
    while (i < ts.len) {
        while (i < ts.len && ts[i] == '/') : (i += 1) {}
        const s = i;
        while (i < ts.len && ts[i] != '/') : (i += 1) {}
        if (i > s) to_segs.push(ts[s..i]);
    }

    const f_slice = from_segs.slice();
    const t_slice = to_segs.slice();
    let common: usize = 0;
    while (common < f_slice.len && common < t_slice.len && std.mem.eql(u8, f_slice[common], t_slice[common])) : (common += 1) {}

    let out = OwnedBytes.init();
    const ups = f_slice.len - common;
    if (ups == 0) {
        out.appendSlice("./");
    } else {
        let u: usize = 0;
        while (u < ups) : (u += 1) {
            if (u > 0) out.push('/');
            out.appendSlice("..");
        }
        if (common < t_slice.len) out.push('/');
    }
    let j = common;
    while (j < t_slice.len) : (j += 1) {
        if (j > common) out.push('/');
        out.appendSlice(t_slice[j]);
    }
    if (out.len() > MAX_PATH_LEN) return null;
    return move out;
}

pub fn isNotAnImportPath(path: []const u8, relative: []const u8, is_bundling: bool): bool {
    if (!std.unicode.utf8ValidateSlice(path)) return true;
    if (containsByte(relative, '\\')) return true;
    // The runtime parses everything after `?` as a query.
    if (!is_bundling && containsByte(path, '?')) return true;
    return false;
}

/// Folds `-1`, `+1` and `!0` (a minifier's `true`) into literals.
pub fn literalFold(exprs: []const Expr, root_idx: u32): Expr {
    if ((root_idx as usize) >= exprs.len) return Expr{};
    let ops = OwnedVec<UnaryOp>.init();
    let cur = exprs[root_idx as usize];
    while (cur.kind == .EUnary) {
        ops.push(cur.unary_op);
        if (ci := cur.child_idx) {
            if ((ci as usize) < exprs.len) { cur = exprs[ci as usize]; continue; }
        }
        return exprs[root_idx as usize];
    }
    let result = cur;
    let idx = ops.len();
    const op_slice = ops.slice();
    while (idx > 0) {
        idx -= 1;
        const op = op_slice[idx];
        if (op == .UnNeg && result.kind == .ENumber) {
            result.num_val = -result.num_val;
        } else if (op == .UnPos && result.kind == .ENumber) {
            // unchanged
        } else if (op == .UnNot && result.kind == .ENumber) {
            const is_falsy = result.num_val == 0.0 || std.math.isNan(result.num_val);
            result.kind = .EBoolean;
            result.bool_val = is_falsy;
        } else if (op == .UnNot && result.kind == .EBoolean) {
            result.bool_val = !result.bool_val;
        } else {
            return exprs[root_idx as usize];
        }
    }
    result.loc = exprs[root_idx as usize].loc;
    return result;
}

pub fn globClassEnd(pattern: []const u8, start: usize): usize? {
    if (start >= pattern.len || pattern[start] != '[') return null;
    let i = start + 1;
    if (i < pattern.len && (pattern[i] == '!' || pattern[i] == '^')) i += 1;
    if (i < pattern.len && pattern[i] == ']') i += 1;
    while (i < pattern.len) : (i += 1) {
        if (pattern[i] == '\\' && i + 1 < pattern.len) { i += 1; continue; }
        if (pattern[i] == ']') return i + 1;
    }
    return null;
}

pub fn detectGlobSyntax(segment: []const u8): bool {
    let i: usize = 0;
    while (i < segment.len) : (i += 1) {
        const b = segment[i];
        if (b == '\\' && i + 1 < segment.len) { i += 1; continue; }
        if (b == '*' || b == '?' || b == '[' || b == '{') return true;
    }
    return false;
}

/// Vite has no extglobs like `@(a|b)`. Escapes `(` as `[(]`, since the walker treats `\` as a separator on Windows.
pub fn withoutExtglobs(pattern: []const u8): OwnedBytes {
    if (!containsByte(pattern, '(')) {
        let simple = OwnedBytes.init();
        simple.appendSlice(pattern);
        return move simple;
    }
    let out = OwnedBytes.init();
    out.reserve(pattern.len + 4);
    let at: usize = 0;
    while (at < pattern.len) {
        const b = pattern[at];
        let step: usize = 1;
        if (b == '\\') {
            step = 2;
        } else if (b == '[') {
            if (end := globClassEnd(pattern, at)) step = end - at;
        }
        const end_idx = if (at + step < pattern.len) (at + step) else pattern.len;
        out.appendSlice(pattern[at..end_idx]);
        at += step;
        if ((b == '@' || b == '+' || b == '?' || b == '*' || b == '!') && at < pattern.len && pattern[at] == '(') {
            out.appendSlice("[(]");
            at += 1;
        }
    }
    return move out;
}

/// Matches a normalized glob pattern against a POSIX path (`*`, `**`, `?`, `[...]`, `\`).
pub fn globMatch(pattern: []const u8, text: []const u8): bool {
    return globMatchRec(pattern, 0, text, 0, 0);
}

fn globMatchRec(pat: []const u8, pi: usize, txt: []const u8, ti: usize, depth: u32): bool {
    if (depth > 128) return false;
    let p = pi;
    let t = ti;
    while (p < pat.len) {
        const ch = pat[p];
        if (ch == '*') {
            if (p + 1 < pat.len && pat[p + 1] == '*') {
                let next_p = p + 2;
                while (next_p < pat.len && pat[next_p] == '*') : (next_p += 1) {}
                if (next_p < pat.len && pat[next_p] == '/') next_p += 1;
                if (next_p == pat.len) return true;
                let k = t;
                while (k <= txt.len) : (k += 1) {
                    if (globMatchRec(pat, next_p, txt, k, depth + 1)) return true;
                }
                return false;
            }
            let next_p = p + 1;
            while (next_p < pat.len && pat[next_p] == '*') : (next_p += 1) {}
            let k = t;
            while (k <= txt.len) : (k += 1) {
                if (globMatchRec(pat, next_p, txt, k, depth + 1)) return true;
                if (k < txt.len && txt[k] == '/') break;
            }
            return false;
        }
        if (t >= txt.len) return false;
        if (ch == '?') {
            if (txt[t] == '/') return false;
            p += 1;
            t += 1;
        } else if (ch == '[') {
            if (end := globClassEnd(pat, p)) {
                let idx = p + 1;
                let negated = false;
                if (idx < end - 1 && (pat[idx] == '!' || pat[idx] == '^')) { negated = true; idx += 1; }
                let matched = false;
                while (idx < end - 1) : (idx += 1) {
                    const lo = pat[idx];
                    if (idx + 2 < end - 1 && pat[idx + 1] == '-') {
                        const hi = pat[idx + 2];
                        if (txt[t] >= lo && txt[t] <= hi) matched = true;
                        idx += 2;
                    } else if (txt[t] == lo) {
                        matched = true;
                    }
                }
                if (negated) matched = !matched;
                if (!matched || txt[t] == '/') return false;
                p = end;
                t += 1;
            } else {
                if (txt[t] != '[') return false;
                p += 1;
                t += 1;
            }
        } else if (ch == '\\' && p + 1 < pat.len) {
            if (txt[t] != pat[p + 1]) return false;
            p += 2;
            t += 1;
        } else {
            if (txt[t] != ch) return false;
            p += 1;
            t += 1;
        }
    }
    return t == txt.len;
}

pub fn parsePattern(arena: *ByteArena, negated: bool, dir: []const u8, text: []const u8): Pattern? {
    let cleaned = withoutExtglobs(text);
    const cleaned_slice = cleaned.slice();
    let segments = OwnedVec<[]const u8>.init();
    let i: usize = 0;
    while (i < cleaned_slice.len) {
        while (i < cleaned_slice.len && cleaned_slice[i] == '/') : (i += 1) {}
        const start = i;
        while (i < cleaned_slice.len && cleaned_slice[i] != '/') : (i += 1) {}
        if (i == start) break;
        const seg = cleaned_slice[start..i];
        if (std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            const sl = segments.slice();
            if (sl.len > 0 && !std.mem.eql(u8, sl[sl.len - 1], "..")) {
                * = segments.pop();
                continue;
            }
        }
        segments.push(seg);
    }

    let normalized = OwnedBytes.init();
    let s_idx: usize = 0;
    for (seg of segments.slice()) {
        if (s_idx > 0) normalized.push('/');
        normalized.appendSlice(seg);
        s_idx += 1;
    }

    // Unescape plain names here, because on Windows the walker treats `\` as a separator.
    let names = OwnedBytes.init();
    let rest = normalized.slice();
    while (true) {
        let slash_pos: usize? = null;
        let k: usize = 0;
        while (k < rest.len) : (k += 1) {
            if (rest[k] == '/') { slash_pos = k; break; }
        }
        const seg = if (sp := slash_pos) rest[0..sp] else rest;
        if (detectGlobSyntax(seg)) {
            if (abs := absoluteFrom(dir, names.slice())) {
                return Pattern{
                    negated: negated,
                    dir: arena.dup(abs.slice()),
                    below_kind: .Glob,
                    below: arena.dup(rest),
                };
            }
            return null;
        }
        const name_start = names.len();
        let b_idx: usize = 0;
        while (b_idx < seg.len) : (b_idx += 1) {
            if (seg[b_idx] == '\\' && b_idx + 1 < seg.len) {
                b_idx += 1;
                names.push(seg[b_idx]);
            } else {
                names.push(seg[b_idx]);
            }
        }
        if (sp := slash_pos) {
            names.push('/');
            rest = rest[sp + 1..];
        } else {
            const ns = names.slice();
            if (abs := absoluteFrom(dir, ns[0..name_start])) {
                return Pattern{
                    negated: negated,
                    dir: arena.dup(abs.slice()),
                    below_kind: .Name,
                    below: arena.dup(ns[name_start..]),
                };
            }
            return null;
        }
    }
}

pub fn isImportMetaGlob(exprs: []const Expr, expr_idx: u32): bool {
    if ((expr_idx as usize) >= exprs.len) return false;
    const dot = exprs[expr_idx as usize];
    if (dot.kind != .EDot || dot.optional_chain || !std.mem.eql(u8, dot.text, "glob")) return false;
    if (ti := dot.child_idx) {
        return (ti as usize) < exprs.len && exprs[ti as usize].kind == .EImportMeta;
    }
    return false;
}

/// Lets `Object.keys(import.meta.glob(...))` skip the imports. `call.target` must already be visited.
pub fn isObjectKeysCall(exprs: []const Expr, symbols: []const Symbol, call: Expr): bool {
    let ti: u32 = 0;
    if (c := call.child_idx) { ti = c; } else return false;
    if ((ti as usize) >= exprs.len) return false;
    const dot = exprs[ti as usize];
    if (dot.kind != .EDot || !std.mem.eql(u8, dot.text, "keys")) return false;
    let oi: u32 = 0;
    if (c := dot.child_idx) { oi = c; } else return false;
    if ((oi as usize) >= exprs.len || exprs[oi as usize].kind != .EIdentifier) return false;
    const idx = exprs[oi as usize].ref_val.innerIndex();
    if (idx >= symbols.len) return false;
    return symbols[idx].kind == .Unbound && std.mem.eql(u8, symbols[idx].original_name, "Object");
}

pub fn fmtIdentifier(out: *OwnedBytes, input: []const u8) {
    for (b of input) {
        if (isAsciiAlnum(b) || b == '_' || b == '$') {
            out.push(b);
        } else {
            out.push('_');
        }
    }
}

fn containsNodeModulesSegment(path: []const u8): bool {
    return std.mem.indexOf(u8, path, "/node_modules/") != null
        || std.mem.indexOf(u8, path, "\\node_modules\\") != null;
}

fn sortAndDedupStrings(items: *OwnedVec<[]const u8>) {
    let sl = items.sliceMut();
    let i: usize = 1;
    while (i < sl.len) : (i += 1) {
        const key = sl[i];
        let j = i;
        while (j > 0 && std.mem.order(u8, sl[j - 1], key) == .gt) : (j -= 1) { sl[j] = sl[j - 1]; }
        sl[j] = key;
    }
    if (sl.len <= 1) return;
    let write: usize = 1;
    let read: usize = 1;
    while (read < sl.len) : (read += 1) {
        if (!std.mem.eql(u8, sl[read], sl[write - 1])) {
            sl[write] = sl[read];
            write += 1;
        }
    }
    items.len_val = write;
}

pub struct OptionParseResult {
    name: []const u8 = "",
    key_loc: Loc = Loc{},
    value: Expr = Expr{},
    invalid: Invalid? = null,
}

pub struct OptionsResult {
    options: Options = Options{},
    invalid: Invalid? = null,
}

pub struct QueryResult {
    query: []const u8 = "",
    invalid: Invalid? = null,
}

pub struct ImportMetaGlobPass {
    mode: ImportMetaGlobModeKind = .Expand,
    use_kind: ImportMetaGlobUse = .None,
    macro_call_count: u32 = 0,
    is_bundling: bool = false,
    commonjs_at_runtime: bool = false,
    hot_module_reloading: bool = false,
    has_esm_export: bool = false,
    has_top_level_await: bool = false,
    source_path: []const u8 = "",
    source_is_file: bool = true,
    source_is_node_module: bool = false,
    top_level_dir: []const u8 = "/",
    resolve_dir: ([]const u8)? = null,
    arena: ByteArena = ByteArena.init(),
    recorded: OwnedVec<RecordedGlob> = OwnedVec<RecordedGlob>.init(),
    recorded_entries: OwnedVec<GlobEntry> = OwnedVec<GlobEntry>.init(),
    eager_import_records: OwnedVec<u32> = OwnedVec<u32>.init(),
    eager_call_expr_indices: OwnedVec<u32> = OwnedVec<u32>.init(),
    warnings_count: u32 = 0,

    static fn init(source_path: []const u8, top_level_dir: []const u8): ImportMetaGlobPass {
        return ImportMetaGlobPass{ source_path: source_path, top_level_dir: top_level_dir };
    }

    fn dependsOnMoreThanSource(): bool {
        return _.macro_call_count != 0
            || _.use_kind == .Called
            || _.use_kind == .ImportedEagerly
            || _.use_kind == .Expanded;
    }

    fn didParseImportMetaProperty(*_, prop_name: []const u8, tok: TokenKind) {
        if (std.mem.eql(u8, prop_name, "glob")
            && (tok == .TEquals || tok == .TQuestionQuestionEquals || tok == .TBarBarEquals || tok == .TAmpersandAmpersandEquals))
        {
            _.use_kind = .Assigned;
        }
    }

    /// Must run before `call` is visited, because afterwards `import.meta["glob"]()` looks the same.
    fn isImportMetaGlobCall(exprs: []const Expr, call: Expr): bool {
        if (_.mode == .LeaveAsWritten || _.use_kind == .Assigned || call.optional_chain) return false;
        if (ti := call.child_idx) return isImportMetaGlob(exprs, ti);
        return false;
    }

    fn noteWarning(*_) {
        if (!_.source_is_node_module) _.warnings_count += 1;
    }

    fn makeInvalid(*_, loc: Loc, msg: []const u8): Invalid {
        return Invalid{ loc: loc, message: _.arena.dup(msg) };
    }

    fn parseOption(*_, exprs: []const Expr, prop: ObjProp, object_loc: Loc): OptionParseResult {
        if (prop.kind != .Normal || prop.key_idx == null || prop.value_idx == null) {
            let err_loc = object_loc;
            if (ki := prop.key_idx) { if ((ki as usize) < exprs.len) err_loc = exprs[ki as usize].loc; }
            else if (vi := prop.value_idx) { if ((vi as usize) < exprs.len) err_loc = exprs[vi as usize].loc; }
            return OptionParseResult{ invalid: _.makeInvalid(err_loc, "Expected the options of \"import.meta.glob\" to be plain properties") };
        }
        const ki = prop.key_idx.?;
        const vi = prop.value_idx.?;
        if ((ki as usize) >= exprs.len || (vi as usize) >= exprs.len) {
            return OptionParseResult{ invalid: _.makeInvalid(object_loc, "Invalid option expression index") };
        }
        const key_e = exprs[ki as usize];
        if (key_e.kind != .EString) {
            const msg = _.arena.concat2("Expected the name of an \"import.meta.glob\" option to be a literal, but got ", key_e.tagName());
            return OptionParseResult{ invalid: Invalid{ loc: key_e.loc, message: msg } };
        }
        return OptionParseResult{
            name: _.arena.dup(key_e.text),
            key_loc: key_e.loc,
            value: literalFold(exprs, vi),
            invalid: null,
        };
    }

    fn parseQueryObject(*_, exprs: []const Expr, props: []const ObjProp, obj: Expr, loc: Loc): QueryResult {
        let out = OwnedBytes.init();
        let i: u32 = 0;
        while (i < obj.list_len) : (i += 1) {
            const pi = (obj.list_start + i) as usize;
            if (pi >= props.len) break;
            const parsed = _.parseOption(exprs, props[pi], loc);
            if (inv := parsed.invalid) return QueryResult{ invalid: inv };
            let text: []const u8 = "";
            if (parsed.value.kind == .EString) {
                text = parsed.value.text;
            } else if (parsed.value.kind == .EBoolean) {
                text = if (parsed.value.bool_val) "true" else "false";
            } else if (parsed.value.kind == .ENumber) {
                let buf: [64]u8 = undefined;
                const formatted = std.fmt.bufPrint(&buf, "{d}", .{parsed.value.num_val}) catch "";
                text = _.arena.dup(formatted);
            } else {
                const msg = _.arena.concat2(
                    "Expected a value of the \"import.meta.glob\" option \"query\" to be a string, number or boolean literal, but got ",
                    parsed.value.tagName(),
                );
                return QueryResult{ invalid: Invalid{ loc: parsed.value.loc, message: msg } };
            }
            if (!out.isEmpty()) out.push('&');
            appendQueryComponent(&out, parsed.name, .Key);
            if (text.len > 0) {
                out.push('=');
                appendQueryComponent(&out, text, .Value);
            }
        }
        return QueryResult{ query: _.arena.dup(out.slice()), invalid: null };
    }

    fn parseOptions(*_, exprs: []const Expr, props: []const ObjProp, arg_idx: u32): OptionsResult {
        if ((arg_idx as usize) >= exprs.len) return OptionsResult{};
        const arg = exprs[arg_idx as usize];
        if (arg.kind != .EObject) {
            const msg = _.arena.concat2("Expected the options of \"import.meta.glob\" to be an object literal, but got ", arg.tagName());
            return OptionsResult{ invalid: Invalid{ loc: arg.loc, message: msg } };
        }
        let opts = Options{};
        let as_opt: []const u8 = "";
        let i: u32 = 0;
        while (i < arg.list_len) : (i += 1) {
            const pi = (arg.list_start + i) as usize;
            if (pi >= props.len) break;
            const parsed = _.parseOption(exprs, props[pi], arg.loc);
            if (inv := parsed.invalid) return OptionsResult{ invalid: inv };
            const opt_name = parsed.name;
            const val = parsed.value;

            if (std.mem.eql(u8, opt_name, "eager")) {
                if (val.kind != .EBoolean) {
                    return OptionsResult{ invalid: _.makeInvalid(val.loc, "Expected the \"import.meta.glob\" option \"eager\" to be a boolean literal") };
                }
                opts.eager = val.bool_val;
            } else if (std.mem.eql(u8, opt_name, "exhaustive")) {
                if (val.kind != .EBoolean) {
                    return OptionsResult{ invalid: _.makeInvalid(val.loc, "Expected the \"import.meta.glob\" option \"exhaustive\" to be a boolean literal") };
                }
                opts.exhaustive = val.bool_val;
            } else if (std.mem.eql(u8, opt_name, "caseSensitive")) {
                if (val.kind != .EBoolean) {
                    return OptionsResult{ invalid: _.makeInvalid(val.loc, "Expected the \"import.meta.glob\" option \"caseSensitive\" to be a boolean literal") };
                }
                if (!val.bool_val) {
                    return OptionsResult{ invalid: _.makeInvalid(val.loc, "The \"import.meta.glob\" option \"caseSensitive: false\" is not supported") };
                }
            } else if (std.mem.eql(u8, opt_name, "import")) {
                if (val.kind != .EString) {
                    return OptionsResult{ invalid: _.makeInvalid(val.loc, "Expected the \"import.meta.glob\" option \"import\" to be a string literal") };
                }
                opts.import_name = _.arena.dup(val.text);
            } else if (std.mem.eql(u8, opt_name, "base")) {
                if (val.kind != .EString) {
                    return OptionsResult{ invalid: _.makeInvalid(val.loc, "Expected the \"import.meta.glob\" option \"base\" to be a string literal") };
                }
                opts.base = _.arena.dup(val.text);
                if (opts.base.len > 0 && !std.mem.startsWith(u8, opts.base, "/")
                    && !std.mem.startsWith(u8, opts.base, "./") && !std.mem.startsWith(u8, opts.base, "../"))
                {
                    return OptionsResult{ invalid: _.makeInvalid(val.loc, "Expected the \"import.meta.glob\" option \"base\" to start with \"/\", \"./\" or \"../\"") };
                }
                if (containsByte(opts.base, 0)) {
                    return OptionsResult{ invalid: _.makeInvalid(val.loc, "Expected the \"import.meta.glob\" option \"base\" without a null byte") };
                }
            } else if (std.mem.eql(u8, opt_name, "as")) {
                if (val.kind != .EString) {
                    return OptionsResult{ invalid: _.makeInvalid(val.loc, "Expected the \"import.meta.glob\" option \"as\" to be a string literal") };
                }
                as_opt = _.arena.dup(val.text);
            } else if (std.mem.eql(u8, opt_name, "query")) {
                if (val.kind == .EString) {
                    opts.query = _.arena.dup(val.text);
                } else if (val.kind == .EObject) {
                    const qr = _.parseQueryObject(exprs, props, val, val.loc);
                    if (inv := qr.invalid) return OptionsResult{ invalid: inv };
                    opts.query = qr.query;
                } else {
                    return OptionsResult{ invalid: _.makeInvalid(val.loc, "Expected the \"import.meta.glob\" option \"query\" to be a string or an object literal") };
                }
            } else {
                const msg = _.arena.concat3("Unknown \"import.meta.glob\" option \"", opt_name, "\"");
                return OptionsResult{ invalid: Invalid{ loc: parsed.key_loc, message: msg } };
            }
        }

        if (as_opt.len > 0) {
            if (opts.query.len > 0) {
                return OptionsResult{ invalid: _.makeInvalid(arg.loc, "The \"import.meta.glob\" options \"as\" and \"query\" cannot be used together") };
            }
            if (std.mem.eql(u8, as_opt, "raw") || std.mem.eql(u8, as_opt, "url")) {
                if (opts.import_name.len > 0 && !std.mem.eql(u8, opts.import_name, "default") && !std.mem.eql(u8, opts.import_name, "*")) {
                    return OptionsResult{ invalid: _.makeInvalid(arg.loc, "Expected the \"import.meta.glob\" option \"import\" to be \"default\" or \"*\" when \"as\" is \"raw\" or \"url\"") };
                }
                if (opts.import_name.len == 0) opts.import_name = "default";
            }
            opts.query = as_opt;
        }
        if (opts.query.len > 0 && opts.query[0] != '?') {
            opts.query = _.arena.concat2("?", opts.query);
        }
        if (std.mem.eql(u8, opts.import_name, "*")) opts.import_name = "";
        return OptionsResult{ options: opts, invalid: null };
    }

    /// Reads and validates the literal arguments of `import.meta.glob(...)` before the visit pass.
    fn readCall(*_, exprs: []const Expr, props: []const ObjProp, call: Expr, loc: Loc): ReadResult {
        if (call.list_len < 1 || call.list_len > 2 || (call.list_start as usize) >= exprs.len) {
            return ReadResult{ invalid: _.makeInvalid(loc, "\"import.meta.glob\" expects 1 or 2 arguments") };
        }
        let res = ReadResult{};
        const pat_arg = exprs[call.list_start as usize];
        if (pat_arg.kind == .EArray) {
            let i: u32 = 0;
            while (i < pat_arg.list_len) : (i += 1) {
                const idx = (pat_arg.list_start + i) as usize;
                if (idx >= exprs.len) break;
                const item = exprs[idx];
                if (item.kind == .EMissing) continue;
                if (item.kind != .EString) {
                    const msg = _.arena.concat2("Expected a glob pattern to be a string literal, but got ", item.tagName());
                    return ReadResult{ invalid: Invalid{ loc: item.loc, message: msg } };
                }
                if (containsByte(item.text, 0)) {
                    return ReadResult{ invalid: _.makeInvalid(item.loc, "Expected a glob pattern without a null byte") };
                }
                res.literals.globs.push(GlobLiteral{ pattern: _.arena.dup(item.text), loc: item.loc });
            }
        } else if (pat_arg.kind == .EString) {
            if (containsByte(pat_arg.text, 0)) {
                return ReadResult{ invalid: _.makeInvalid(pat_arg.loc, "Expected a glob pattern without a null byte") };
            }
            res.literals.globs.push(GlobLiteral{ pattern: _.arena.dup(pat_arg.text), loc: pat_arg.loc });
        } else if (pat_arg.kind != .EMissing) {
            const msg = _.arena.concat2("Expected a glob pattern to be a string literal, but got ", pat_arg.tagName());
            return ReadResult{ invalid: Invalid{ loc: pat_arg.loc, message: msg } };
        }

        if (call.list_len == 2) {
            const opt_res = _.parseOptions(exprs, props, call.list_start + 1);
            if (inv := opt_res.invalid) return ReadResult{ invalid: inv };
            res.literals.options = opt_res.options;
        }
        return move res;
    }

    /// Expands validated glob literals against `candidate_files` (absolute paths) into sorted `(key, import_path)` entries.
    fn expand(*_, literals: Literals, loc: Loc, candidate_files: []const []const u8): ExpandResult {
        const opts = literals.options;
        let import_type: ([]const u8)? = null;
        if (std.mem.eql(u8, opts.query, "?raw")) { import_type = "text"; }
        else if (std.mem.eql(u8, opts.query, "?url")) { import_type = "file"; }
        const query = if (import_type != null && _.is_bundling) "" else opts.query;

        const globs = literals.globs.slice();
        if (globs.len == 0) {
            let empty_res = ExpandResult{};
            empty_res.expansion.eager = opts.eager;
            empty_res.expansion.import_name = opts.import_name;
            empty_res.expansion.import_type = import_type;
            empty_res.expansion.path_loc = loc;
            return move empty_res;
        }
        let res = ExpandResult{};
        res.expansion.eager = opts.eager;
        res.expansion.import_name = opts.import_name;
        res.expansion.import_type = import_type;
        res.expansion.path_loc = globs[0].loc;

        // Trim any NUL terminator from top_level_dir.
        let root_len: usize = 0;
        while (root_len < _.top_level_dir.len && _.top_level_dir[root_len] != 0) : (root_len += 1) {}
        const root = _.top_level_dir[0..root_len];

        let importer_dir: ([]const u8)? = _.resolve_dir;
        if (importer_dir == null && _.source_is_file && _.source_path.len > 0 && isPathSep(_.source_path[0])) {
            importer_dir = pathDirname(_.source_path);
        }

        let is_relative = true;
        for (g of globs) {
            if (g.pattern.len == 0 || (g.pattern[0] != '.' && g.pattern[0] != '!')) {
                is_relative = false;
                break;
            }
        }
        if (importer_dir == null && opts.base.len == 0 && is_relative) {
            return ExpandResult{ invalid: _.makeInvalid(globs[0].loc, "Expected a glob pattern in a module that is not a file to start with \"/\"") };
        }

        let base_dir_buf = OwnedBytes.init();
        if (opts.base.len == 0) {
            base_dir_buf.appendSlice(importer_dir ?? root);
        } else if (opts.base[0] == '/') {
            if (abs := absoluteFrom(root, opts.base[1..])) {
                base_dir_buf.appendSlice(abs.slice());
            } else return ExpandResult{ invalid: _.makeInvalid(loc, "The \"import.meta.glob\" option \"base\" is too long") };
        } else {
            if (abs := absoluteFrom(importer_dir ?? root, opts.base)) {
                base_dir_buf.appendSlice(abs.slice());
            } else return ExpandResult{ invalid: _.makeInvalid(loc, "The \"import.meta.glob\" option \"base\" is too long") };
        }
        const base_dir = base_dir_buf.slice();

        let patterns = OwnedVec<Pattern>.init();
        patterns.reserve(globs.len);
        for (g of globs) {
            let negated = false;
            let raw_pat = g.pattern;
            if (raw_pat.len > 0 && raw_pat[0] == '!') { negated = true; raw_pat = raw_pat[1..]; }
            let parsed: Pattern? = null;
            if (std.mem.startsWith(u8, raw_pat, "/")) {
                parsed = parsePattern(&_.arena, negated, root, raw_pat[1..]);
            } else if (std.mem.startsWith(u8, raw_pat, "./") || std.mem.startsWith(u8, raw_pat, "../")) {
                parsed = parsePattern(&_.arena, negated, base_dir, raw_pat);
            } else if (std.mem.startsWith(u8, raw_pat, "**")) {
                if (negated) {
                    parsed = Pattern{ negated: true, dir: "", below_kind: .Glob, below: _.arena.dup(raw_pat) };
                } else {
                    parsed = parsePattern(&_.arena, false, root, raw_pat);
                }
            } else {
                const msg = _.arena.concat3("Expected a glob pattern to start with \"/\", \"./\", \"../\", \"**\" or a path alias, but got \"", raw_pat, "\"");
                return ExpandResult{ invalid: Invalid{ loc: g.loc, message: msg } };
            }
            if (p := parsed) {
                patterns.push(p);
            } else {
                return ExpandResult{ invalid: _.makeInvalid(g.loc, "The glob pattern is too long") };
            }
        }

        // Compute shared ancestor directory of all positive patterns to skip nested `node_modules`.
        let shared_dir: ([]const u8)? = null;
        for (pat of patterns.slice()) {
            if (pat.negated) continue;
            let shared = shared_dir ?? pat.dir;
            while (pathBelow(shared, pat.dir) == null) {
                shared = pathDirname(shared) ?? "";
                if (shared.len == 0) break;
            }
            shared_dir = shared;
        }
        const below_shared = if (sd := shared_dir) (if (sd.len > 0) sd.len - 1 else 0) else 0;

        // Match candidate files against positive & negative patterns.
        let matched = OwnedVec<[]const u8>.init();
        const pat_slice = patterns.slice();
        for (file of candidate_files) {
            if (std.mem.eql(u8, file, _.source_path)) continue;
            if (!opts.exhaustive && below_shared < file.len && containsNodeModulesSegment(file[below_shared..])) continue;
            let pos_hit = false;
            let neg_hit = false;
            for (pat of pat_slice) {
                if (pat.negated) {
                    if (pat.matches(file)) { neg_hit = true; break; }
                } else if (!pos_hit && pat.matches(file)) {
                    pos_hit = true;
                }
            }
            if (pos_hit && !neg_hit) matched.push(file);
        }
        sortAndDedupStrings(&matched);

        res.expansion.entries.reserve(matched.len());
        for (file of matched.slice()) {
            let imp_buf = OwnedBytes.init();
            if (imp_dir := importer_dir) {
                if (spec := specifierFrom(imp_dir, file)) { imp_buf.appendSlice(spec.slice()); }
                else return ExpandResult{ invalid: _.makeInvalid(globs[0].loc, "The path is too long") };
            } else {
                let px = withPosixSeparators(file);
                imp_buf.appendSlice(px.slice());
            }

            let key_buf = OwnedBytes.init();
            if (opts.base.len > 0) {
                if (spec := specifierFrom(base_dir, file)) { key_buf.appendSlice(spec.slice()); }
                else return ExpandResult{ invalid: _.makeInvalid(globs[0].loc, "The path is too long") };
            } else if (is_relative) {
                key_buf.appendSlice(imp_buf.slice());
            } else {
                if (spec := specifierFrom(root, file)) {
                    const s = spec.slice();
                    if (std.mem.startsWith(u8, s, "./")) { key_buf.appendSlice(s[1..]); }
                    else { key_buf.appendSlice(s); }
                } else return ExpandResult{ invalid: _.makeInvalid(globs[0].loc, "The path is too long") };
            }

            const imp_slice = imp_buf.slice();
            const key_slice = key_buf.slice();
            const rel_check = if (importer_dir != null) imp_slice else key_slice;
            if (isNotAnImportPath(imp_slice, rel_check, _.is_bundling)) {
                _.noteWarning();
                continue;
            }
            const stored_key = _.arena.dup(key_slice);
            const stored_path = if (query.len > 0) _.arena.concat2(imp_slice, query) else _.arena.dup(imp_slice);
            res.expansion.entries.push(GlobEntry{ key: stored_key, path: stored_path });
        }
        return move res;
    }

    fn recordExpansion(*_, loc: Loc, only_keys: bool, expand_res: ExpandResult) {
        if (_.mode != .ExpandAndRecord) return;
        if (inv := expand_res.invalid) {
            _.recorded.push(RecordedGlob{
                start: loc.start,
                is_ok: false,
                error_start: inv.loc.start,
                error_message: inv.message,
            });
            return;
        }
        const e_start = _.recorded_entries.len() as u32;
        for (entry of expand_res.expansion.entries.slice()) {
            _.recorded_entries.push(entry);
        }
        _.recorded.push(RecordedGlob{
            start: loc.start,
            is_ok: true,
            only_keys: only_keys,
            eager: expand_res.expansion.eager,
            import_name: expand_res.expansion.import_name,
            import_type: expand_res.expansion.import_type,
            entries_start: e_start,
            entries_len: expand_res.expansion.entries.len() as u32,
        });
    }

    /// Expands a visited `import.meta.glob(...)` call, updating `use_kind`, `recorded`, and `eager_call_expr_indices`.
    fn expandImportMetaGlob(
        *_,
        call_expr_idx: u32,
        loc: Loc,
        read_res: ReadResult,
        only_keys: bool,
        candidate_files: []const []const u8,
        import_records: *OwnedVec<ImportRecord>,
    ): ExpandResult {
        let expand_res = ExpandResult{};
        if (inv := read_res.invalid) {
            expand_res.invalid = inv;
        } else {
            expand_res = _.expand(read_res.literals, loc, candidate_files);
        }
        _.recordExpansion(loc, only_keys, expand_res);
        if (expand_res.invalid != null) {
            _.noteWarning();
            _.use_kind = _.use_kind.maxWith(.Called);
        } else {
            const has_imports = expand_res.expansion.eager && !only_keys && !expand_res.expansion.entries.isEmpty();
            _.use_kind = _.use_kind.maxWith(if (has_imports) .ImportedEagerly else .Expanded);

            if (has_imports) {
                for (entry of expand_res.expansion.entries.slice()) {
                    const rec_idx = import_records.len() as u32;
                    import_records.push(ImportRecord{
                        path: entry.path,
                        kind: .Stmt,
                        is_from_glob: true,
                        is_unused: false,
                        import_type_attr: expand_res.expansion.import_type,
                    });
                    _.eager_import_records.push(rec_idx);
                }
                if (_.commonjs_at_runtime && !_.has_esm_export && !_.has_top_level_await) {
                    _.eager_call_expr_indices.push(call_expr_idx);
                }
            }
        }
        return move expand_res;
    }

    /// Rejects `eager: true` globs when the file turns out to be CommonJS after the visit pass.
    fn rejectEagerImportMetaGlobs(*_, import_records: []ImportRecord): usize {
        for (rec_idx of _.eager_import_records.slice()) {
            if ((rec_idx as usize) < import_records.len) {
                import_records[rec_idx as usize].is_unused = true;
            }
        }
        _.eager_import_records.clear();
        const rejected_calls = _.eager_call_expr_indices.len();
        _.eager_call_expr_indices.clear();
        if (_.use_kind == .ImportedEagerly) _.use_kind = .Called;
        return rejected_calls;
    }

    /// Whether to emit `import.meta.glob = () => { throw new TypeError(...) }` so `typeof import.meta.glob === "function"`.
    fn needsGlobDefinition(): bool {
        return !_.is_bundling && (_.use_kind == .ImportedEagerly || _.use_kind == .Expanded);
    }

    /// Formats a deterministic identifier for static eager imports (`import_<path>` or `<path>_<name>`).
    fn formatStaticImportIdent(*_, path: []const u8, export_name: []const u8): []const u8 {
        let buf = OwnedBytes.init();
        if (export_name.len == 0) {
            buf.appendSlice("import_");
            fmtIdentifier(&buf, path);
        } else {
            fmtIdentifier(&buf, path);
            buf.push('_');
            fmtIdentifier(&buf, export_name);
        }
        return _.arena.dup(buf.slice());
    }
}
