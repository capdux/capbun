// Source: bun-v1.5.0 src/aot/load/known_evaluations/strings.rs | Eco: decouple

pub struct Pattern { literal: std.array_list.Managed(u8), is_global: bool, ~init() { _.literal.deinit(); } }
pub struct CharacterPattern { characters: std.array_list.Managed(u8), is_captured: bool, is_global: bool, ~init() { _.characters.deinit(); } }
pub union(enum) Matcher {
    Start: std.array_list.Managed(u8), End: std.array_list.Managed(u8), Blanks: void, Characters: CharacterPattern,
    ~init() { switch (_) { .Start lit => lit.deinit(), .End lit => lit.deinit(), .Characters pat => pat.~init(), .Blanks => {} } }
}
pub union(enum) EvalValue {
    Undefined: void, Boolean: bool, Number: f64, Str: std.array_list.Managed(u8),
    ~init() { switch (_) { .Str buf => buf.deinit(), else => {} } }
    static fn from_bytes(allocator: std.mem.Allocator, bytes: []const u8): EvalValue! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(bytes)?;
        return EvalValue{ Str: buf };
    }
    fn as_number(): f64? { return switch (_) { .Number n => n, .Boolean b => if (b) 1.0 else 0.0, else => null }; }
    fn as_string(): ([]const u8)? { return switch (_) { .Str buf => buf.items, else => null }; }
    fn to_text(allocator: std.mem.Allocator): (std.array_list.Managed(u8)?)! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        switch (_) {
            .Str s => { buf.appendSlice(s.items)?; return buf; },
            .Boolean b => { buf.appendSlice(if (b) "true" else "false")?; return buf; },
            .Undefined => { buf.appendSlice("undefined")?; return buf; },
            .Number n => {
                let tmp: [64]u8 = undefined;
                const formatted = std.fmt.bufPrint(tmp[0..], "{d}", .{n}) catch return null;
                buf.appendSlice(formatted)?;
                return buf;
            },
        }
    }
}

fn is_ascii_punct(b: u8): bool { return (b >= '!' && b <= '/') || (b >= ':' && b <= '@') || (b >= '[' && b <= '`') || (b >= '{' && b <= '~'); }
fn is_ascii_graphic(b: u8): bool { return b >= 0x21 && b <= 0x7E; }
fn is_ascii_bytes(bytes: []const u8): bool { for (b of bytes) { if (b >= 0x80) return false; } return true; }
fn has_prefix(slice: []const u8, prefix: []const u8): bool { return std.mem.startsWith(u8, slice, prefix); }
fn has_suffix(slice: []const u8, suffix: []const u8): bool { return std.mem.endsWith(u8, slice, suffix); }
fn strip_prefix(slice: []const u8, prefix: []const u8): ([]const u8)? { return if (has_prefix(slice, prefix)) slice[prefix.len..] else null; }
fn strip_suffix(slice: []const u8, suffix: []const u8): ([]const u8)? { return if (has_suffix(slice, suffix)) slice[0..slice.len - suffix.len] else null; }
fn index_of(haystack: []const u8, needle: []const u8): usize? { return std.mem.indexOf(u8, haystack, needle); }
fn index_of_char(haystack: []const u8, ch: u8): usize? { return std.mem.indexOfScalar(u8, haystack, ch); }
fn contains_byte(slice: []const u8, ch: u8): bool { return std.mem.indexOfScalar(u8, slice, ch) != null; }

pub fn parse_pattern(allocator: std.mem.Allocator, source: []const u8, flags: []const u8): (Pattern?)! {
    let is_global = false;
    if (std.mem.eql(u8, flags, "g")) { is_global = true; } else if (flags.len != 0) { return null; }
    let literal = std.array_list.Managed(u8).init(allocator);
    errdefer literal.deinit();
    let i: usize = 0;
    while (i < source.len) {
        const b = source[i];
        i += 1;
        if (b == '\\') {
            if (i >= source.len) { literal.deinit(); return null; }
            const escaped = source[i];
            i += 1;
            if (is_ascii_punct(escaped)) { literal.append(escaped)?; } else { literal.deinit(); return null; }
        } else if (b == '^' || b == '$' || b == '.' || b == '*' || b == '+' || b == '?' || b == '(' || b == ')' || b == '[' || b == '{' || b == '|') {
            literal.deinit();
            return null;
        } else {
            literal.append(b)?;
        }
    }
    if (literal.items.len == 0) { literal.deinit(); return null; }
    return Pattern{ literal: literal, is_global: is_global };
}

fn parse_character_pattern(allocator: std.mem.Allocator, source: []const u8, flags: []const u8): (CharacterPattern?)! {
    let is_global = false;
    if (std.mem.eql(u8, flags, "g")) { is_global = true; } else if (flags.len != 0) { return null; }
    let set_slice: ([]const u8)? = null;
    if (s1 := strip_prefix(source, "[")) { if (s2 := strip_suffix(s1, "]")) { if (!has_prefix(s2, "^")) set_slice = s2; } }
    let group_slice: ([]const u8)? = null;
    if (g1 := strip_prefix(source, "(")) { if (g2 := strip_suffix(g1, ")")) { if (!has_prefix(g2, "?")) group_slice = g2; } }
    let rest: []const u8 = source;
    if (s := set_slice) { rest = s; } else if (g := group_slice) { rest = g; }
    let characters = std.array_list.Managed(u8).init(allocator);
    errdefer characters.deinit();
    while (true) {
        if (rest.len == 0) { characters.deinit(); return null; }
        let ch: u8 = 0;
        let length: usize = 0;
        if (rest.len >= 2 && rest[0] == '\\' && is_ascii_punct(rest[1])) {
            ch = rest[1];
            length = 2;
        } else {
            const c0 = rest[0];
            if (c0 == '\\' || c0 == '[' || c0 == ']' || c0 == '(' || c0 == ')' || c0 == '|' || c0 == '-') { characters.deinit(); return null; }
            if (set_slice == null && (c0 == '^' || c0 == '$' || c0 == '.' || c0 == '*' || c0 == '+' || c0 == '?' || c0 == '{' || c0 == '}')) { characters.deinit(); return null; }
            if (is_ascii_graphic(c0) || c0 == ' ') { ch = c0; length = 1; } else { characters.deinit(); return null; }
        }
        characters.append(ch)?;
        rest = rest[length..];
        if (rest.len == 0) break;
        if (set_slice == null) {
            if (after := strip_prefix(rest, "|")) { rest = after; } else { characters.deinit(); return null; }
        }
    }
    return CharacterPattern{ characters: characters, is_captured: group_slice != null, is_global: is_global };
}

pub fn replace_characters(allocator: std.mem.Allocator, text: []const u8, pattern: *const CharacterPattern, replacement: []const u8): (std.array_list.Managed(u8)?)! {
    let replaced = std.array_list.Managed(u8).init(allocator);
    errdefer replaced.deinit();
    replaced.ensureTotalCapacity(text.len)?;
    let is_done = false;
    for (b of text) {
        if (is_done || !contains_byte(pattern.characters.items, b)) { replaced.append(b)?; continue; }
        const matched_arr: [1]u8 = [b];
        const matched: []const u8 = matched_arr[0..];
        let rest = replacement;
        if (pattern.is_captured) {
            while (at := index_of(rest, "$1")) {
                const is_other = has_suffix(rest[0..at], "$");
                const next_is_digit = (at + 2 < rest.len) && std.ascii.isDigit(rest[at + 2]);
                if (is_other || next_is_digit) { replaced.deinit(); return null; }
                const seg_opt = expand_replacement(allocator, rest[0..at], matched)?;
                if (seg := seg_opt) { defer seg.deinit(); replaced.appendSlice(seg.items)?; } else { replaced.deinit(); return null; }
                replaced.append(b)?;
                rest = rest[at + 2..];
            }
        }
        const tail_opt = expand_replacement(allocator, rest, matched)?;
        if (tail := tail_opt) { defer tail.deinit(); replaced.appendSlice(tail.items)?; } else { replaced.deinit(); return null; }
        is_done = !pattern.is_global;
    }
    return replaced;
}

pub fn parse_matcher(allocator: std.mem.Allocator, source: []const u8, flags: []const u8): (Matcher?)! {
    const cp_opt = parse_character_pattern(allocator, source, flags)?;
    if (pat := cp_opt) return Matcher{ Characters: pat };
    if (flags.len != 0) return null;
    if (std.mem.eql(u8, source, "\\s+")) return Matcher{ Blanks: {} };
    if (rest := strip_prefix(source, "^")) {
        const p_opt = parse_pattern(allocator, rest, "")?;
        if (p := p_opt) return Matcher{ Start: p.literal };
        return null;
    }
    if (rest := strip_suffix(source, "$")) {
        const p_opt = parse_pattern(allocator, rest, "")?;
        if (p := p_opt) return Matcher{ End: p.literal };
    }
    return null;
}

pub fn is_match(text: []const u8, matcher: *const Matcher): bool? {
    return switch (matcher.*) {
        .Start lit => has_prefix(text, lit.items),
        .End lit => has_suffix(text, lit.items),
        .Blanks => blk: {
            if (!is_ascii_bytes(text)) break :blk null;
            for (b of text) { if (is_blank(b)) break :blk true; }
            break :blk false;
        },
        .Characters pat => blk: {
            if (pat.is_global) break :blk null;
            for (b of text) { if (contains_byte(pat.characters.items, b)) break :blk true; }
            break :blk false;
        },
    };
}

pub fn split_at_blanks(allocator: std.mem.Allocator, text: []const u8): (std.array_list.Managed(EvalValue)?)! {
    if (text.len == 0 || !is_ascii_bytes(text)) return null;
    let parts = std.array_list.Managed(EvalValue).init(allocator);
    errdefer { for (*p of parts.items) p.~init(); parts.deinit(); }
    let rest = text;
    while (true) {
        let found: usize? = null;
        let idx: usize = 0;
        while (idx < rest.len) : (idx += 1) { if (is_blank(rest[idx])) { found = idx; break; } }
        if (at := found) {
            parts.append(EvalValue.from_bytes(allocator, rest[0..at])?)?;
            rest = trim_start(rest[at..]);
        } else break;
    }
    parts.append(EvalValue.from_bytes(allocator, rest)?)?;
    return parts;
}

pub fn find_matches(allocator: std.mem.Allocator, text: []const u8, literal: []const u8, is_global: bool): std.array_list.Managed(usize)! {
    let found = std.array_list.Managed(usize).init(allocator);
    errdefer found.deinit();
    let offset: usize = 0;
    while (literal.len != 0) {
        if (at := index_of(text[offset..], literal)) {
            found.append(offset + at)?;
            offset += at + literal.len;
            if (!is_global) break;
        } else break;
    }
    return found;
}

pub fn expand_replacement(allocator: std.mem.Allocator, replacement: []const u8, matched: []const u8): (std.array_list.Managed(u8)?)! {
    let expanded = std.array_list.Managed(u8).init(allocator);
    errdefer expanded.deinit();
    expanded.ensureTotalCapacity(replacement.len)?;
    let rest = replacement;
    while (at := index_of_char(rest, '$')) {
        expanded.appendSlice(rest[0..at])?;
        if (at + 1 < rest.len) {
            const next = rest[at + 1];
            if (next == '$') { expanded.append('$')?; }
            else if (next == '&') { expanded.appendSlice(matched)?; }
            else if (next == '`' || next == '\'' || next == '<' || (next >= '0' && next <= '9')) { expanded.deinit(); return null; }
            else { expanded.append('$')?; rest = rest[at + 1..]; continue; }
            rest = rest[at + 2..];
        } else { expanded.append('$')?; rest = rest[at + 1..]; }
    }
    expanded.appendSlice(rest)?;
    return expanded;
}

pub fn split(allocator: std.mem.Allocator, text: []const u8, separator: []const u8): (std.array_list.Managed(EvalValue)?)! {
    let parts = std.array_list.Managed(EvalValue).init(allocator);
    errdefer { for (*p of parts.items) p.~init(); parts.deinit(); }
    if (separator.len == 0) {
        if (!is_ascii_bytes(text)) { parts.deinit(); return null; }
        let i: usize = 0;
        while (i < text.len) : (i += 1) parts.append(EvalValue.from_bytes(allocator, text[i..i + 1])?)?;
        return parts;
    }
    let matches = find_matches(allocator, text, separator, true)?;
    defer matches.deinit();
    let offset: usize = 0;
    for (at of matches.items) {
        parts.append(EvalValue.from_bytes(allocator, text[offset..at])?)?;
        offset = at + separator.len;
    }
    parts.append(EvalValue.from_bytes(allocator, text[offset..])?)?;
    return parts;
}

fn clamp(index: (*const EvalValue)?, length: usize, default_val: usize, counts_from_end: bool): usize? {
    let number: f64 = 0.0;
    if (val := index) {
        switch (val.*) {
            .Undefined => return default_val,
            else => { if (n := val.as_number()) { number = n; } else return null; },
        }
    } else return default_val;
    number = if (std.math.isNan(number)) 0.0 else @trunc(number);
    const len_f = @as(f64, @floatFromInt(length));
    if (number < 0.0 && counts_from_end) number += len_f;
    return @as(usize, @intFromFloat(@min(@max(number, 0.0), len_f)));
}

pub fn call_method(allocator: std.mem.Allocator, text: []const u8, name: []const u8, args: []const EvalValue): (EvalValue?)! {
    const is_ascii = is_ascii_bytes(text);
    const first: (*const EvalValue)? = if (args.len > 0) &args[0] else null;
    const second: (*const EvalValue)? = if (args.len > 1) &args[1] else null;
    if (std.mem.eql(u8, name, "toString") || std.mem.eql(u8, name, "valueOf")) return EvalValue.from_bytes(allocator, text)?;
    if (std.mem.eql(u8, name, "concat")) {
        let joined = std.array_list.Managed(u8).init(allocator);
        errdefer joined.deinit();
        joined.appendSlice(text)?;
        for (arg of args) {
            const t_opt = arg.to_text(allocator)?;
            if (t := t_opt) { defer t.deinit(); joined.appendSlice(t.items)?; } else { joined.deinit(); return null; }
        }
        if (!is_ascii_bytes(joined.items)) { joined.deinit(); return null; }
        return EvalValue{ Str: joined };
    }
    if (!is_ascii) return null;
    if (std.mem.eql(u8, name, "toUpperCase")) {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        for (b of text) out.append(std.ascii.toUpper(b))?;
        return EvalValue{ Str: out };
    }
    if (std.mem.eql(u8, name, "toLowerCase")) {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        for (b of text) out.append(std.ascii.toLower(b))?;
        return EvalValue{ Str: out };
    }
    if (std.mem.eql(u8, name, "trim")) return EvalValue.from_bytes(allocator, trim_start(trim_end(text)))?;
    if (std.mem.eql(u8, name, "trimStart") || std.mem.eql(u8, name, "trimLeft")) return EvalValue.from_bytes(allocator, trim_start(text))?;
    if (std.mem.eql(u8, name, "trimEnd") || std.mem.eql(u8, name, "trimRight")) return EvalValue.from_bytes(allocator, trim_end(text))?;
    if (std.mem.eql(u8, name, "slice")) {
        let s: usize = 0; let e: usize = 0;
        if (v := clamp(first, text.len, 0, true)) { s = v; } else return null;
        if (v := clamp(second, text.len, text.len, true)) { e = v; } else return null;
        return EvalValue.from_bytes(allocator, text[s..@max(e, s)])?;
    }
    if (std.mem.eql(u8, name, "substring")) {
        let s: usize = 0; let e: usize = 0;
        if (v := clamp(first, text.len, 0, false)) { s = v; } else return null;
        if (v := clamp(second, text.len, text.len, false)) { e = v; } else return null;
        return EvalValue.from_bytes(allocator, text[@min(s, e)..@max(s, e)])?;
    }
    if (std.mem.eql(u8, name, "substr")) {
        let s: usize = 0; let l: usize = 0;
        if (v := clamp(first, text.len, 0, true)) { s = v; } else return null;
        if (v := clamp(second, text.len - s, text.len - s, false)) { l = v; } else return null;
        return EvalValue.from_bytes(allocator, text[s..s + l])?;
    }
    if (std.mem.eql(u8, name, "charAt")) {
        let idx_f: f64 = 0.0;
        if (f := first) { if (n := f.as_number()) idx_f = n else return null; }
        if (idx_f < 0.0 || idx_f != @trunc(idx_f)) return null;
        const idx = @as(usize, @intFromFloat(idx_f));
        return EvalValue.from_bytes(allocator, if (idx < text.len) text[idx..idx + 1] else "")?;
    }
    if (std.mem.eql(u8, name, "repeat")) {
        let count: f64 = 0.0;
        if (f := first) { if (n := f.as_number()) count = n else return null; } else return null;
        if (count < 0.0 || count != @trunc(count) || count >= 1024.0) return null;
        const n = @as(usize, @intFromFloat(count));
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < n) : (i += 1) out.appendSlice(text)?;
        return EvalValue{ Str: out };
    }
    if (args.len == 1) {
        let arg_str: []const u8 = "";
        if (s := args[0].as_string()) { arg_str = s; } else return null;
        if (std.mem.eql(u8, name, "indexOf")) {
            if (at := find_substr(text, arg_str)) return EvalValue{ Number: @as(f64, @floatFromInt(at)) };
            return EvalValue{ Number: -1.0 };
        }
        if (std.mem.eql(u8, name, "includes")) return EvalValue{ Boolean: find_substr(text, arg_str) != null };
        if (std.mem.eql(u8, name, "startsWith")) return EvalValue{ Boolean: has_prefix(text, arg_str) };
        if (std.mem.eql(u8, name, "endsWith")) return EvalValue{ Boolean: has_suffix(text, arg_str) };
    }
    return null;
}

fn find_substr(text: []const u8, searched: []const u8): usize? { return if (searched.len == 0) 0 else index_of(text, searched); }
fn is_blank(b: u8): bool { return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0B || b == 0x0C; }
fn trim_start(text: []const u8): []const u8 { let i: usize = 0; while (i < text.len && is_blank(text[i])) : (i += 1) {} return text[i..]; }
fn trim_end(text: []const u8): []const u8 { let e = text.len; while (e > 0 && is_blank(text[e - 1])) : (e -= 1) {} return text[0..e]; }
