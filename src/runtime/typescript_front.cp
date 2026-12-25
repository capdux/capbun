// Source: bun-v1.5.0 src/runtime/typescript_front.rs | Eco: decouple

//! Many lint plugins load TypeScript, 9 MB of code, to read a few of its enums and to have
//! the rest at hand for a project with types. They get a module that has the same exports,
//! knows the enums, and loads the real one for anything else.

import builtin from "builtin";

pub err FrontError {
    AllocError,
}

pub @c {
    fn Bun__TsFront__allocBytes(cap: usize): ([*]u8!)?;
    fn Bun__TsFront__freeBytes(ptr: ([*]u8!)?, cap: usize);
    fn Bun__TsFront__allocEntries(cap: usize): ([*]EnumEntry!)?;
    fn Bun__TsFront__freeEntries(ptr: ([*]EnumEntry!)?, cap: usize);
}

/// Owned byte buffer deterministically released in `~init()`.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn ensureCap(*_, needed: usize): void!FrontError {
        if (needed <= _.cap) {
            return;
        }
        let new_cap: usize = if (_.cap == 0) 128 else _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const mem = unsafe { Bun__TsFront__allocBytes(new_cap) };
        if (mem == null) {
            return error.AllocError;
        }
        let dst = mem.?;
        if (_.ptr != null && _.len > 0) {
            const src = _.ptr.?;
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                unsafe { dst[i] = src[i]; }
            }
        }
        if (_.ptr != null) {
            unsafe { Bun__TsFront__freeBytes(_.ptr, _.cap); }
        }
        _.ptr = dst;
        _.cap = new_cap;
    }

    fn pushSlice(*_, s: []const u8): void!FrontError {
        if (s.len == 0) {
            return;
        }
        _.ensureCap(_.len + s.len)?;
        let dst = _.ptr.?;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            unsafe { dst[_.len + i] = s[i]; }
        }
        _.len += s.len;
    }

    fn pushByte(*_, b: u8): void!FrontError {
        _.ensureCap(_.len + 1)?;
        let dst = _.ptr.?;
        unsafe { dst[_.len] = b; }
        _.len += 1;
    }

    fn pop(*_) {
        if (_.len > 0) {
            _.len -= 1;
        }
    }

    fn asSlice(): []const u8 {
        if (_.ptr == null || _.len == 0) {
            return "";
        }
        return unsafe { _.ptr.?[0.._.len] };
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            const c = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            unsafe { Bun__TsFront__freeBytes(p, c); }
        }
    }
}

/// Pair of `(enum_name, enum_iife_fn_source)` borrowed from the input TypeScript source.
pub struct EnumEntry {
    name: []const u8 = "",
    body: []const u8 = "",
}

/// Owned sortable list of `EnumEntry`, deterministically freed in `~init()`.
struct EnumList {
    ptr: ([*]EnumEntry!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn push(*_, entry: EnumEntry): void!FrontError {
        if (_.len + 1 > _.cap) {
            const new_cap: usize = if (_.cap == 0) 32 else _.cap * 2;
            const mem = unsafe { Bun__TsFront__allocEntries(new_cap) };
            if (mem == null) {
                return error.AllocError;
            }
            let dst = mem.?;
            if (_.ptr != null && _.len > 0) {
                const src = _.ptr.?;
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    unsafe { dst[i] = src[i]; }
                }
            }
            if (_.ptr != null) {
                unsafe { Bun__TsFront__freeEntries(_.ptr, _.cap); }
            }
            _.ptr = dst;
            _.cap = new_cap;
        }
        let dst = _.ptr.?;
        unsafe { dst[_.len] = entry; }
        _.len += 1;
    }

    /// Sort entries in-place by `name` (insertion sort; stable and O(n) on mostly-sorted source).
    fn sortByName(*_) {
        if (_.ptr == null || _.len < 2) {
            return;
        }
        let items = _.ptr.?;
        let i: usize = 1;
        while (i < _.len) : (i += 1) {
            const key = unsafe { items[i] };
            let j: usize = i;
            while (j > 0) {
                const prev = unsafe { items[j - 1] };
                if (cmpBytes(prev.name, key.name) <= 0) {
                    break;
                }
                unsafe { items[j] = prev; }
                j -= 1;
            }
            unsafe { items[j] = key; }
        }
    }

    fn findBody(name: []const u8): ([]const u8)? {
        if (_.ptr == null || _.len == 0) {
            return null;
        }
        const items = _.ptr.?;
        let lo: usize = 0;
        let hi: usize = _.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = unsafe { items[mid] };
            const ord = cmpBytes(cur.name, name);
            if (ord == 0) {
                return cur.body;
            } else if (ord < 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            const c = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            unsafe { Bun__TsFront__freeEntries(p, c); }
        }
    }
}

fn cmpBytes(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

fn eqBytes(a: []const u8, b: []const u8): bool {
    return cmpBytes(a, b) == 0;
}

fn hasPrefix(text: []const u8, prefix: []const u8): bool {
    if (text.len < prefix.len) return false;
    return eqBytes(text[0..prefix.len], prefix);
}

fn hasSuffix(text: []const u8, suffix: []const u8): bool {
    if (text.len < suffix.len) return false;
    return eqBytes(text[text.len - suffix.len .. text.len], suffix);
}

fn stripPrefix(text: []const u8, prefix: []const u8): ([]const u8)? {
    if (!hasPrefix(text, prefix)) return null;
    return text[prefix.len..text.len];
}

fn stripSuffix(text: []const u8, suffix: []const u8): ([]const u8)? {
    if (!hasSuffix(text, suffix)) return null;
    return text[0 .. text.len - suffix.len];
}

fn indexOfBytes(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (haystack.len < needle.len) return null;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        if (eqBytes(haystack[i .. i + needle.len], needle)) {
            return i;
        }
    }
    return null;
}

fn lastIndexOfByte(haystack: []const u8, needle: u8): usize? {
    let i: usize = haystack.len;
    while (i > 0) {
        i -= 1;
        if (haystack[i] == needle) return i;
    }
    return null;
}

fn indexOfAnyByte(haystack: []const u8, chars: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        const b = haystack[i];
        let j: usize = 0;
        while (j < chars.len) : (j += 1) {
            if (b == chars[j]) return i;
        }
    }
    return null;
}

pub fn isTypescript(path: []const u8): bool {
    if (hasSuffix(path, "/node_modules/typescript/lib/typescript.js")) {
        return true;
    }
    if (builtin.os.tag == .windows) {
        return hasSuffix(path, "\\node_modules\\typescript\\lib\\typescript.js");
    }
    return false;
}

fn between(text: []const u8, start: []const u8, end: []const u8): ([]const u8)? {
    const s_idx = indexOfBytes(text, start);
    if (s_idx == null) return null;
    const rest = text[s_idx.? + start.len .. text.len];
    const e_idx = indexOfBytes(rest, end);
    if (e_idx == null) return null;
    return rest[0..e_idx.?];
}

fn isAsciiAlnumOrUnderscore(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z')
        || (b >= '0' && b <= '9') || b == '_';
}

fn isWord(text: []const u8): bool {
    if (text.len == 0) return false;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        if (!isAsciiAlnumOrUnderscore(text[i])) return false;
    }
    return true;
}

fn isPlainString(text: []const u8): bool {
    if (text.len < 2 || text[0] != '"' || text[text.len - 1] != '"') {
        return false;
    }
    const inner = text[1 .. text.len - 1];
    return indexOfAnyByte(inner, "\"\\\r\n") == null;
}

fn openParamIndex(text: []const u8, parameter: []const u8): usize? {
    const after_param = stripPrefix(text, parameter);
    if (after_param == null) return null;
    if (stripPrefix(after_param.?, "[") == null) return null;
    return parameter.len + 1;
}

/// `E[E["a"] = 1 /* b */] = "a";` or `E["a"] = "b";`
fn isMember(line: []const u8, parameter: []const u8): bool {
    const after_indent = stripPrefix(line, "  ");
    if (after_indent == null) return false;
    const stripped = stripSuffix(after_indent.?, ";");
    if (stripped == null) return false;
    const outer = openParamIndex(stripped.?, parameter);
    if (outer == null) return false;
    let rest = stripped.?[outer.?..stripped.?.len];
    const inner = openParamIndex(rest, parameter);
    if (inner != null) {
        rest = rest[inner.?..rest.len];
    }
    const at = indexOfBytes(rest, "] = ");
    if (at == null) return false;
    const name = rest[0..at.?];
    let value = rest[at.? + 4 .. rest.len];
    if (inner != null) {
        const v1 = stripSuffix(value, name);
        if (v1 == null) return false;
        const v2 = stripSuffix(v1.?, "] = ");
        if (v2 == null) return false;
        value = v2.?;
    }
    if (before_end := stripSuffix(value, " */")) {
        const c_at = indexOfBytes(before_end, " /* ");
        if (c_at == null) return false;
        const comment = before_end[c_at.? + 4 .. before_end.len];
        let pos: usize = 0;
        while (true) {
            const sub = comment[pos..comment.len];
            if (dot := indexOfBytes(sub, ".")) {
                if (!isWord(sub[0..dot])) return false;
                pos += dot + 1;
            } else {
                if (!isWord(sub)) return false;
                break;
            }
        }
        value = value[0..c_at.?];
    }
    const digits = stripPrefix(value, "-") ?? value;
    let is_number = digits.len > 0;
    let i: usize = 0;
    while (i < digits.len) : (i += 1) {
        if (digits[i] < '0' || digits[i] > '9') {
            is_number = false;
            break;
        }
    }
    return isPlainString(name) && (is_number || isPlainString(value));
}

fn isReturnLine(line: []const u8, parameter: []const u8): bool {
    const after_prefix = stripPrefix(line, "  return ");
    if (after_prefix == null) return false;
    const after_param = stripPrefix(after_prefix.?, parameter);
    if (after_param == null) return false;
    return eqBytes(after_param.?, ";");
}

/// Each enum of nothing but literals with the function that fills it.
fn collectEnums(text: []const u8): EnumList!FrontError {
    const MIDDLE: []const u8 = " = /* @__PURE__ */ ((";
    let found = EnumList{};
    let rest = text;
    while (at := indexOfBytes(rest, MIDDLE)) {
        const before = rest[0..at];
        const nl_opt = lastIndexOfByte(before, '\n');
        const line_start: usize = if (nl_opt != null) nl_opt.? + 1 else 0;
        const maybe_name = stripPrefix(rest[line_start..at], "var ");
        rest = rest[at + MIDDLE.len - 1 .. rest.len];

        if (name := maybe_name) {
            if (!isWord(name)) continue;
            const end_opt = indexOfBytes(rest, "\n})(");
            if (end_opt == null) continue;
            const end = end_opt.?;
            const after_name = stripPrefix(rest[end + 4 .. rest.len], name);
            if (after_name == null) continue;
            if (stripPrefix(after_name.?, " || {});\n") == null) continue;

            const body_lines = rest[0..end];
            const first_nl = indexOfBytes(body_lines, "\n");
            const first_line = if (first_nl != null) body_lines[0..first_nl.?] else body_lines;
            const p1 = stripPrefix(first_line, "(");
            if (p1 == null) continue;
            const param_opt = stripSuffix(p1.?, ") => {");
            if (param_opt == null) continue;
            const parameter = param_opt.?;
            if (!isWord(parameter)) continue;

            let all_ok = true;
            if (first_nl != null) {
                let pos: usize = first_nl.? + 1;
                while (pos <= body_lines.len) {
                    const rem = body_lines[pos..body_lines.len];
                    if (nl_idx := indexOfBytes(rem, "\n")) {
                        const ln = rem[0..nl_idx];
                        if (!isReturnLine(ln, parameter) && !isMember(ln, parameter)) {
                            all_ok = false;
                            break;
                        }
                        pos += nl_idx + 1;
                    } else {
                        if (!isReturnLine(rem, parameter) && !isMember(rem, parameter)) {
                            all_ok = false;
                        }
                        break;
                    }
                }
            }
            if (all_ok) {
                found.push(EnumEntry{
                    name: name,
                    body: rest[0 .. end + 2],
                })?;
            }
        }
    }
    found.sortByName();
    return move found;
}

/// The code of that module. `text`: `typescript.js`, as it is since version 5.5.
pub fn frontOf(text: []const u8): (OwnedBytes?)!FrontError {
    const exports_opt = between(
        text,
        "\nvar typescript_exports = {};\n__export(typescript_exports, {\n",
        "\n});\nmodule.exports = __toCommonJS(typescript_exports);\n",
    );
    if (exports_opt == null) return null;
    if (indexOfBytes(text, "\nvar __toCommonJS = (mod) => (__copyProps, mod);") == null) {
        return null;
    }
    const exports = exports_opt.?;
    const found_enums = collectEnums(text)?;
    let names = OwnedBytes{};
    let known = OwnedBytes{};

    let pos: usize = 0;
    while (pos <= exports.len) {
        const rem = exports[pos..exports.len];
        const nl_opt = indexOfBytes(rem, "\n");
        const raw_line = if (nl_opt != null) rem[0..nl_opt.?] else rem;

        const after_indent = stripPrefix(raw_line, "  ");
        if (after_indent == null) return null;
        const line = stripSuffix(after_indent.?, ",") ?? after_indent.?;
        const at = indexOfBytes(line, ": () => ");
        if (at == null) return null;
        const name = line[0..at.?];
        const local = line[at.? + 8 .. line.len];
        if (!isWord(name) || !isWord(local)) {
            return null;
        }
        names.pushSlice(name)?;
        names.pushByte(' ')?;

        if (body := found_enums.findBody(local)) {
            known.pushSlice(name)?;
            known.pushSlice(": ")?;
            known.pushSlice(body)?;
            known.pushSlice(",\n")?;
        } else if (eqBytes(local, "version") || eqBytes(local, "versionMajorMinor")) {
            let needle = OwnedBytes{};
            needle.pushSlice("\nvar ")?;
            needle.pushSlice(local)?;
            needle.pushSlice(" = ")?;
            const val_opt = between(text, needle.asSlice(), ";\n");
            if (val_opt == null || !isPlainString(val_opt.?)) {
                return null;
            }
            known.pushSlice(name)?;
            known.pushSlice(": () => ")?;
            known.pushSlice(val_opt.?)?;
            known.pushSlice(",\n")?;
        }

        if (nl_opt == null) break;
        pos += nl_opt.? + 1;
    }

    names.pop();
    let out = OwnedBytes{};
    out.pushSlice("module.exports = $Bun_lazy.front(require, __filename, \"")?;
    out.pushSlice(names.asSlice())?;
    out.pushSlice("\", {\n")?;
    out.pushSlice(known.asSlice())?;
    out.pushSlice("});\n")?;
    return move out;
}
