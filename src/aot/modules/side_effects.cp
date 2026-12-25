// Source: bun-v1.5.0 src/aot/modules/side_effects.rs | Eco: standalone

pub struct ListedSideEffects { directory: []const u8, entries: []const []const u8 }
pub union(enum) DeclaredSideEffects { Unspecified: void, None: void, Listed: ListedSideEffects }

pub fn isDeclaredFreeOfSideEffects(allocator: std.mem.Allocator, declared: DeclaredSideEffects, path: []const u8): bool! {
    return switch (declared) {
        .Unspecified => false,
        .None => true,
        .Listed listed => {
            if (!std.mem.startsWith(u8, path, listed.directory)) return false;
            for (entry of listed.entries) { if (names(allocator, listed.directory, entry, path)?) return false; }
            return true;
        },
    };
}

fn indexOfAny(haystack: []const u8, needles: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) { for (n of needles) { if (haystack[i] == n) return i; } }
    return null;
}

fn hasExtglobPrefix(entry: []const u8): bool {
    let i: usize = 0;
    while (i + 1 < entry.len) : (i += 1) {
        const c = entry[i];
        if ((c == '@' || c == '!' || c == '+' || c == '?' || c == '*') && entry[i + 1] == '(') return true;
    }
    return false;
}

fn isPattern(entry: []const u8): bool { return indexOfAny(entry, "*?[{") != null || hasExtglobPrefix(entry); }

fn replaceCharList(allocator: std.mem.Allocator, src: []const u8, from_b: u8, to_b: u8): (std.array_list.Managed(u8))! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(src.len)?;
    for (c of src) out.appendAssumeCapacity(if (c == from_b) to_b else c);
    return move out;
}

fn replaceCharInPlace(buf: []u8, from_b: u8, to_b: u8) {
    for (*b of buf) { if (b.* == from_b) b.* = to_b; }
}

fn joinUnrooted(allocator: std.mem.Allocator, directory: []const u8, relative: []const u8): (std.array_list.Managed(u8))! {
    let parts = std.array_list.Managed([]const u8).init(allocator);
    defer parts.deinit();
    const leading_slash = directory.len > 0 && directory[0] == '/';
    let dir_iter = std.mem.splitScalar(u8, directory, '/');
    while (seg := dir_iter.next()) {
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) { if (parts.items.len > 0) * = parts.pop(); } else parts.append(seg)?;
    }
    let rel_iter = std.mem.splitScalar(u8, relative, '/');
    while (seg := rel_iter.next()) {
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) { if (parts.items.len > 0) * = parts.pop(); } else parts.append(seg)?;
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (leading_slash) out.append('/')?;
    let idx: usize = 0;
    while (idx < parts.items.len) : (idx += 1) {
        if (idx > 0) out.append('/')?;
        out.appendSlice(parts.items[idx])?;
    }
    return move out;
}

fn matchGlobRec(pat: []const u8, pi: usize, txt: []const u8, ti: usize): bool {
    let p = pi;
    let t = ti;
    while (p < pat.len) {
        if (pat[p] == '\\' && p + 1 < pat.len) {
            if (t >= txt.len || txt[t] != pat[p + 1]) return false;
            p += 2; t += 1; continue;
        }
        if (pat[p] == '*') {
            if (p + 1 < pat.len && pat[p + 1] == '*') {
                let next_p = p + 2;
                if (next_p < pat.len && pat[next_p] == '/') next_p += 1;
                if (matchGlobRec(pat, next_p, txt, t)) return true;
                let k = t;
                while (k < txt.len) : (k += 1) {
                    if (txt[k] == '/' && matchGlobRec(pat, next_p, txt, k + 1)) return true;
                    if (matchGlobRec(pat, p + 2, txt, k + 1)) return true;
                }
                return false;
            }
            if (matchGlobRec(pat, p + 1, txt, t)) return true;
            let k = t;
            while (k < txt.len && txt[k] != '/') : (k += 1) {
                if (matchGlobRec(pat, p + 1, txt, k + 1)) return true;
            }
            return false;
        }
        if (pat[p] == '?') {
            if (t >= txt.len || txt[t] == '/') return false;
            p += 1; t += 1; continue;
        }
        if (pat[p] == '[') {
            if (t >= txt.len || txt[t] == '/') return false;
            let end_b = p + 1;
            while (end_b < pat.len && pat[end_b] != ']') : (end_b += 1) {}
            if (end_b >= pat.len) return false;
            let ok = false;
            let j = p + 1;
            while (j < end_b) : (j += 1) { if (pat[j] == txt[t]) { ok = true; break; } }
            if (!ok) return false;
            p = end_b + 1; t += 1; continue;
        }
        if (pat[p] == '{' || (pat[p] == '@' && p + 1 < pat.len && pat[p + 1] == '(')) {
            const is_ext = pat[p] == '@';
            const close_ch: u8 = if (is_ext) ')' else '}';
            const sep_ch: u8 = if (is_ext) '|' else ',';
            const start_off: usize = if (is_ext) p + 2 else p + 1;
            let end_g = start_off;
            while (end_g < pat.len && pat[end_g] != close_ch) : (end_g += 1) {}
            if (end_g >= pat.len) return false;
            let alt_start = start_off;
            let j = alt_start;
            while (j <= end_g) : (j += 1) {
                if (j == end_g || pat[j] == sep_ch) {
                    const alt = pat[alt_start..j];
                    if (t + alt.len <= txt.len && std.mem.eql(u8, txt[t..t + alt.len], alt)) {
                        if (matchGlobRec(pat, end_g + 1, txt, t + alt.len)) return true;
                    }
                    alt_start = j + 1;
                }
            }
            return false;
        }
        if (t >= txt.len || pat[p] != txt[t]) return false;
        p += 1; t += 1;
    }
    return t == txt.len;
}

pub fn names(allocator: std.mem.Allocator, directory: []const u8, entry: []const u8, path: []const u8): bool! {
    if (indexOfAny(entry, "/\\") == null) {
        let prefixed = std.array_list.Managed(u8).init(allocator);
        defer prefixed.deinit();
        prefixed.appendSlice("**/")?;
        prefixed.appendSlice(entry)?;
        return names(allocator, directory, prefixed.items, path);
    }
    if (isPattern(entry)) {
        let hidden = replaceCharList(allocator, entry, '\\', 1)?;
        defer hidden.deinit();
        let named = joinUnrooted(allocator, directory, hidden.items)?;
        defer named.deinit();
        replaceCharInPlace(named.items, 1, '\\');
        return matchGlobRec(named.items, 0, path, 0);
    }
    let normalized = replaceCharList(allocator, entry, '\\', '/')?;
    defer normalized.deinit();
    let joined = joinUnrooted(allocator, directory, normalized.items)?;
    defer joined.deinit();
    return std.mem.eql(u8, joined.items, path);
}
