// Source: bun-v1.5.0 src/glob/matcher.rs | Eco: standalone
import * as bun from "bun";

/// The platform whose separators the path uses (bun-v1.5.0).
pub enum PathStyle {
    /// Only `/`.
    posix,
    /// `/` and `\`.
    windows,

    static fn platform(): PathStyle {
        if (comptime bun.Environment.isWindows) return PathStyle.windows;
        return PathStyle.posix;
    }
}

struct Brace {
    open_brace_idx: u32,
    branch_idx: u32,
    close_brace_idx: u32,
}
const BraceStack = bun.BoundedArray(Brace, 10);

/// Upper bound on brace-branch alternatives explored per `match` call. Sequential
/// brace groups multiply (`{a,b}{c,d}` = 4 alternatives), so without a cap an
/// adversarial pattern of ten sequential 10-way groups would explore 10^10
/// alternatives. Patterns that exceed this budget fail to match.
const BRACE_BRANCH_BUDGET: u32 = 10_000;

enum MatchResult {
    no_match,
    match,

    negate_no_match,
    negate_match,

    fn matches(): bool {
        return _ == MatchResult.match || _ == MatchResult.negate_match;
    }
}

struct State {
    path_index: u32 = 0,
    glob_index: u32 = 0,

    wildcard: Wildcard = Wildcard{},
    globstar: Wildcard = Wildcard{},

    brace_depth: u32 = 0,

    inline fn backtrack(*_) {
        _.path_index = _.wildcard.path_index;
        _.glob_index = _.wildcard.glob_index;
        _.brace_depth = _.wildcard.brace_depth;
    }

    inline fn skipToSeparator(*_, path: []const u8, is_end_invalid: bool, style: PathStyle) {
        if (_.path_index == path.len) {
            _.wildcard.path_index += 1;
            _.globstar = _.wildcard;
            return;
        }

        let path_index = _.path_index;
        while (path_index < path.len && !isSeparator(path[path_index], style)) {
            path_index += 1;
        }

        if (is_end_invalid || path_index != path.len) {
            path_index += 1;
        }

        _.wildcard.path_index = path_index;
        _.globstar = _.wildcard;
    }
}

struct Wildcard {
    glob_index: u32 = 0,
    path_index: u32 = 0,
    brace_depth: u32 = 0,
}

pub fn match(glob: []const u8, path: []const u8): MatchResult {
    return matchWithStyle(glob, path, PathStyle.platform());
}

pub fn matchWithStyle(glob: []const u8, path: []const u8, style: PathStyle): MatchResult {
    let glob_start: u32 = 0;
    let negated = false;
    while (glob_start < glob.len && glob[glob_start] == '!') {
        if (glob_start + 1 < glob.len && glob[glob_start + 1] == '(') break;
        negated = !negated;
        glob_start += 1;
    }

    const matched = if (needsExtended(glob, glob_start, style))
        extMatch(glob[glob_start..], path, style)
    else blk: {
        let state = State{ glob_index: glob_start };
        let brace_stack = BraceStack.init(0) catch unreachable;
        let brace_budget: u32 = BRACE_BRANCH_BUDGET;
        break :blk globMatchImpl(&state, glob, glob_start, path, &brace_stack, &brace_budget, style);
    };

    if (negated) {
        return if (matched) MatchResult.negate_no_match else MatchResult.negate_match;
    } else {
        return if (matched) MatchResult.match else MatchResult.no_match;
    }
}

inline fn globMatchImpl(state: *State, glob: []const u8, glob_start: u32, path: []const u8, brace_stack: *BraceStack, brace_budget: *u32, style: PathStyle): bool {
    while (state.glob_index < glob.len || state.path_index < path.len) {
        if (state.glob_index < glob.len) fallthrough: {
            const char = glob[state.glob_index];
            to_else: {
                switch (char) {
                    '*' => {
                        const is_globstar =
                            state.glob_index + 1 < glob.len && glob[state.glob_index + 1] == '*';
                        if (is_globstar) {
                            skipGlobstars(glob, &state.glob_index);
                        }

                        state.wildcard.glob_index = state.glob_index;
                        state.wildcard.path_index = state.path_index + if (state.path_index < path.len) runeLenAt(path, state.path_index) else 1;
                        state.wildcard.brace_depth = state.brace_depth;

                        let in_globstar = false;
                        if (is_globstar) {
                            state.glob_index += 2;

                            const is_end_invalid = state.glob_index < glob.len;

                            if (is_end_invalid && state.path_index == path.len && glob.len - state.glob_index == 2 && isSeparator(glob[state.glob_index], style) && glob[state.glob_index + 1] == '*') {
                                continue;
                            }

                            if ((state.glob_index -| glob_start < 3 || glob[state.glob_index - 3] == '/') && (!is_end_invalid || glob[state.glob_index] == '/')) {
                                if (is_end_invalid) {
                                    state.glob_index += 1;
                                }

                                state.skipToSeparator(path, is_end_invalid, style);
                                in_globstar = true;
                            }
                        } else {
                            state.glob_index += 1;
                        }

                        if (!in_globstar && state.path_index < path.len && isSeparator(path[state.path_index], style)) {
                            state.wildcard = state.globstar;
                        }

                        continue;
                    },
                    '?' => {
                        if (state.path_index < path.len) {
                            if (!isSeparator(path[state.path_index], style)) {
                                state.glob_index += 1;
                                state.path_index += runeLenAt(path, state.path_index);
                                continue;
                            }
                            break :fallthrough;
                        } else break :to_else;
                    },
                    '[' => {
                        if (state.path_index < path.len) {
                            state.glob_index += 1;

                            let negated = false;
                            if (state.glob_index < glob.len && (glob[state.glob_index] == '^' || glob[state.glob_index] == '!')) {
                                negated = true;
                                state.glob_index += 1;
                            }

                            let first = true;
                            let is_match = false;

                            const decoded = decodeRuneAt(path, state.path_index);
                            const len = decoded.len;
                            const rune = decoded.cp;

                            while (state.glob_index < glob.len && (first || glob[state.glob_index] != ']')) {
                                let low: u32 = glob[state.glob_index];
                                let low_len: u8 = 1;
                                if (!getUnicode(&low, &low_len, glob, &state.glob_index)) {
                                    return false;
                                }

                                state.glob_index += low_len;

                                const high = if (state.glob_index + 1 < glob.len && glob[state.glob_index] == '-' && glob[state.glob_index + 1] != ']') blk: {
                                    state.glob_index += 1;

                                    let high: u32 = glob[state.glob_index];
                                    let high_len: u8 = 1;
                                    if (!getUnicode(&high, &high_len, glob, &state.glob_index)) {
                                        return false;
                                    }

                                    state.glob_index += high_len;
                                    break :blk high;
                                } else low;

                                if (low <= rune && rune <= high) {
                                    is_match = true;
                                }

                                first = false;
                            }

                            if (state.glob_index >= glob.len) {
                                return false;
                            }

                            state.glob_index += 1;
                            if (is_match != negated) {
                                state.path_index += len;
                                continue;
                            }
                            break :fallthrough;
                        } else break :to_else;
                    },
                    '{' => {
                        let reentered = false;
                        for (brace of brace_stack.slice()) {
                            if (brace.open_brace_idx == state.glob_index) {
                                state.glob_index = brace.branch_idx;
                                state.brace_depth += 1;
                                reentered = true;
                                break;
                            }
                        }
                        if (reentered) continue;
                        return matchBrace(state, glob, path, brace_stack, brace_budget, style);
                    },
                    ',' => {
                        if (state.brace_depth > 0) {
                            skipBranch(state, brace_stack);
                            continue;
                        } else break :to_else;
                    },
                    '}' => {
                        if (state.brace_depth > 0) {
                            skipBranch(state, brace_stack);
                            continue;
                        } else break :to_else;
                    },
                    else => break :to_else,
                }
            }
            if (state.path_index < path.len) {
                let cc: u8 = char;
                if (!unescape(&cc, glob, &state.glob_index)) {
                    return false;
                }
                const cc_len = bun.strings.wtf8ByteSequenceLength(cc);

                const is_match = if (cc == '/')
                    isSeparator(path[state.path_index], style)
                else if (cc_len > 1)
                    state.path_index + cc_len <= path.len && state.glob_index + cc_len <= glob.len && std.mem.eql(u8, path[state.path_index..][0..cc_len], glob[state.glob_index..][0..cc_len])
                else
                    path[state.path_index] == cc;

                if (is_match) {
                    state.glob_index += cc_len;
                    state.path_index += cc_len;

                    if (cc == '/') {
                        state.wildcard = state.globstar;
                    }

                    continue;
                }
            }
        }

        if (state.wildcard.path_index > 0 && state.wildcard.path_index <= path.len) {
            state.backtrack();
            continue;
        }

        return false;
    }

    return true;
}

fn isExtPrefix(c: u8): bool {
    return c == '@' || c == '?' || c == '+' || c == '*' || c == '!';
}

fn findClassClose(s: []const u8, open: u32): u32? {
    let i = open + 1;
    if (i < s.len && (s[i] == '!' || s[i] == '^')) i += 1;
    let first = true;
    while (i < s.len) {
        const c = s[i];
        if (c == 0x5C) {
            i += 2;
            first = false;
            continue;
        }
        if (c == ']' && !first) return i;
        first = false;
        i += 1;
    }
    return null;
}

fn matchBrace(state: *State, glob: []const u8, path: []const u8, brace_stack: *BraceStack, brace_budget: *u32, style: PathStyle): bool {
    const open_brace_index = state.glob_index;
    let close_idx: u32 = 0;
    let found_close = false;
    {
        let brace_depth: u32 = 0;
        let in_brackets = false;
        let i = open_brace_index;
        while (i < glob.len) {
            switch (glob[i]) {
                '{' => { if (!in_brackets) brace_depth += 1; },
                '}' => {
                    if (!in_brackets) {
                        brace_depth -= 1;
                        if (brace_depth == 0) { close_idx = i; found_close = true; break; }
                    }
                },
                '[' => { if (!in_brackets) in_brackets = true; },
                ']' => in_brackets = false,
                0x5C => i += 1,
                else => {},
            }
            i += 1;
        }
    }
    if (!found_close) return false;
    if (brace_budget.* == 0) return false;

    let brace_depth: u32 = 0;
    let in_brackets = false;
    let branch_index = open_brace_index + 1;
    while (state.glob_index <= close_idx) {
        switch (glob[state.glob_index]) {
            '{' => { if (!in_brackets) brace_depth += 1; },
            '}' => {
                if (!in_brackets) {
                    brace_depth -= 1;
                    if (brace_depth == 0) {
                        if (matchBraceBranch(state, glob, path, open_brace_index, branch_index, close_idx, brace_stack, brace_budget, style)) return true;
                        break;
                    }
                }
            },
            ',' => {
                if (!in_brackets && brace_depth == 1) {
                    if (brace_budget.* == 0) return false;
                    if (matchBraceBranch(state, glob, path, open_brace_index, branch_index, close_idx, brace_stack, brace_budget, style)) return true;
                    branch_index = state.glob_index + 1;
                }
            },
            '[' => { if (!in_brackets) in_brackets = true; },
            ']' => in_brackets = false,
            0x5C => state.glob_index += 1,
            else => {},
        }
        state.glob_index += 1;
    }
    return false;
}

fn matchBraceBranch(state: *State, glob: []const u8, path: []const u8, open_brace_index: u32, branch_index: u32, close_brace_index: u32, brace_stack: *BraceStack, brace_budget: *u32, style: PathStyle): bool {
    if (brace_budget.* == 0) return false;
    brace_budget.* -= 1;
    brace_stack.append(Brace{ open_brace_idx: open_brace_index, branch_idx: branch_index, close_brace_idx: close_brace_index }) catch return false;
    let branch_state = state.*;
    branch_state.glob_index = branch_index;
    branch_state.brace_depth = state.brace_depth + 1;
    const matched = globMatchImpl(&branch_state, glob, branch_index, path, brace_stack, brace_budget, style);
    * = brace_stack.pop();
    return matched;
}

fn skipBranch(state: *State, brace_stack: *BraceStack) {
    state.brace_depth -= 1;
    const slice = brace_stack.slice();
    let idx = slice.len;
    while (idx > 0) {
        idx -= 1;
        const b = slice[idx];
        if (b.branch_idx <= state.glob_index && state.glob_index <= b.close_brace_idx) {
            state.glob_index = b.close_brace_idx + 1;
            return;
        }
    }
    state.glob_index += 1;
}

fn needsExtended(glob: []const u8, start: u32, style: PathStyle): bool {
    let i = start;
    let brace_depth: u32 = 0;
    let brace_count: u32 = 0;
    let saw_star = false;
    while (i < glob.len) {
        const c = glob[i];
        if (c == 0x5C) {
            i += 2;
            continue;
        }
        if (c == '*') {
            saw_star = true;
        }
        if (c == '{') {
            brace_depth += 1;
            brace_count += 1;
            if (brace_depth > 8 || brace_count > 16) return true;
            if (close := findGroupClose(glob, i, '{', '}')) {
                if (close + 2 < glob.len && glob[close + 1] == '*' && glob[close + 2] == '*') return true;
                const inner = glob[i + 1 .. close];
                if (parseBraceSeq(inner) != null) return true;
                if (std.mem.indexOf(u8, inner, "**") != null) return true;
                if (std.mem.indexOf(u8, inner, "[!") != null) return true;
                if (std.mem.indexOf(u8, inner, "[^") != null) return true;
                i += 1;
                continue;
            }
            return true;
        }
        if (c == '}' && brace_depth > 0) {
            brace_depth -= 1;
            i += 1;
            continue;
        }
        if (c == '[') {
            if (close := findClassClose(glob, i)) {
                const inner = glob[i + 1 .. close];
                if (saw_star && (matchClassInner(inner, "/", 0) != null || (style == PathStyle.windows && matchClassInner(inner, "\\", 0) != null))) return true;
                i = close + 1;
                continue;
            }
            return true;
        }
        if (isExtPrefix(c) && i + 1 < glob.len && glob[i + 1] == '(') return true;
        i += 1;
    }
    return false;
}

enum ExtOp: u8 {
    lit,
    any_char,
    star,
    globstar,
    char_class,
    group_or,
    group_opt,
    group_star,
    group_plus,
    group_neg,
    brace_seq,
    jump,
    end,
}

struct ExtNode {
    op: ExtOp,
    a: u32 = 0,
    b: u32 = 0,
    next: u32 = 0,
    alt_start: u32 = 0,
    alt_len: u32 = 0,
}

enum GlobFollow: u8 {
    none,
    slash,
    non_slash,
}

struct BraceSeqSpec {
    is_alpha: bool,
    start: i64,
    end: i64,
    step: u64,
    pad: u8,
}

fn parseIntStrict(s: []const u8): i64? {
    if (s.len == 0) return null;
    let i: usize = 0;
    let neg = false;
    if (s[0] == '-') {
        neg = true;
        i = 1;
        if (i >= s.len) return null;
    }
    if (neg && s[i] == '0' && i + 1 == s.len) return null;
    let val: i64 = 0;
    while (i < s.len) {
        const d = s[i];
        if (d < '0' || d > '9') return null;
        if (val > 9_000_000_000_000) return null;
        val = val * 10 + @as(i64, d - '0');
        i += 1;
    }
    return if (neg) -val else val;
}

fn parseBraceSeq(inner: []const u8): BraceSeqSpec? {
    if (inner.len < 4) return null;
    // Reject escapes and commas.
    let dot_idx: usize? = null;
    let i: usize = 0;
    while (i < inner.len) {
        if (inner[i] == 0x5C || inner[i] == ',') return null;
        if (dot_idx == null && i + 1 < inner.len && inner[i] == '.' && inner[i + 1] == '.') {
            dot_idx = i;
        }
        i += 1;
    }
    const d1 = dot_idx ?? return null;
    const s_part = inner[0..d1];
    const rest = inner[d1 + 2 ..];
    let e_part = rest;
    let step_part: []const u8 = "";
    if (d2 := std.mem.indexOf(u8, rest, "..")) {
        e_part = rest[0..d2];
        step_part = rest[d2 + 2 ..];
        if (step_part.len == 0) return null;
    }
    if (s_part.len == 0 || e_part.len == 0) return null;
    let step: u64 = 1;
    if (step_part.len > 0) {
        const sv = parseIntStrict(step_part) ?? return null;
        if (sv <= 0) return null;
        step = @intCast(sv);
    }
    // Alpha sequence: single ASCII letter to single ASCII letter.
    if (s_part.len == 1 && e_part.len == 1 && std.ascii.isAlphabetic(s_part[0]) && std.ascii.isAlphabetic(e_part[0])) {
        if (std.ascii.isUpper(s_part[0]) != std.ascii.isUpper(e_part[0])) return null;
        return BraceSeqSpec{ is_alpha: true, start: s_part[0], end: e_part[0], step: step, pad: 0 };
    }
    const start_v = parseIntStrict(s_part) ?? return null;
    const end_v = parseIntStrict(e_part) ?? return null;
    let pad: u8 = 0;
    const s_digits = if (s_part[0] == '-') s_part[1..] else s_part;
    const e_digits = if (e_part[0] == '-') e_part[1..] else e_part;
    if ((s_digits.len > 1 && s_digits[0] == '0') || (e_digits.len > 1 && e_digits[0] == '0')) {
        const w = @max(s_part.len, e_part.len);
        pad = @intCast(@min(w, 255));
    }
    return BraceSeqSpec{ is_alpha: false, start: start_v, end: end_v, step: step, pad: pad };
}

fn matchBraceSeqToken(spec: BraceSeqSpec, path: []const u8, p: u32, q: u32): bool {
    const tok = path[p..q];
    if (tok.len == 0) return false;
    if (spec.is_alpha) {
        if (tok.len != 1) return false;
        const c: i64 = @as(i64, tok[0]);
        const lo = @min(spec.start, spec.end);
        const hi = @max(spec.start, spec.end);
        if (c < lo || c > hi) return false;
        const diff: u64 = @intCast(if (c >= spec.start) c - spec.start else spec.start - c);
        return diff % spec.step == 0;
    }
    if (tok.len == 2 && tok[0] == '-' && tok[1] == '0') return false;
    const digits = if (tok[0] == '-') tok[1..] else tok;
    if (digits.len == 0) return false;
    if (spec.pad > 0) {
        if (tok.len < spec.pad) return false;
        if (digits[0] == '0' && tok.len != spec.pad) return false;
    } else if (digits.len > 1 && digits[0] == '0') {
        return false;
    }
    const v = parseIntStrict(tok) ?? return false;
    const lo = @min(spec.start, spec.end);
    const hi = @max(spec.start, spec.end);
    if (v < lo || v > hi) return false;
    const diff: u64 = @intCast(if (v >= spec.start) v - spec.start else spec.start - v);
    return diff % spec.step == 0;
}

fn findGroupClose(s: []const u8, open: u32, open_ch: u8, close_ch: u8): u32? {
    let i = open + 1;
    let depth: u32 = 1;
    while (i < s.len) {
        const c = s[i];
        if (c == 0x5C) {
            i += 2;
            continue;
        }
        if (c == '[') {
            if (cls_end := findClassClose(s, i)) {
                i = cls_end + 1;
                continue;
            }
        }
        if (c == open_ch) {
            depth += 1;
        } else if (c == close_ch) {
            depth -= 1;
            if (depth == 0) return i;
        }
        i += 1;
    }
    return null;
}

fn findExtClose(s: []const u8, open: u32): u32? {
    let i = open + 1;
    let depth: u32 = 1;
    while (i < s.len) {
        const c = s[i];
        if (c == 0x5C) {
            i += 2;
            continue;
        }
        if (c == '[') {
            if (cls_end := findClassClose(s, i)) {
                i = cls_end + 1;
                continue;
            }
        }
        if (isExtPrefix(c) && i + 1 < s.len && s[i + 1] == '(') {
            depth += 1;
            i += 2;
            continue;
        }
        if (c == ')') {
            depth -= 1;
            if (depth == 0) return i;
        }
        i += 1;
    }
    return null;
}

struct ExtCompiler {
    glob: []const u8,
    nodes: std.array_list.Managed(ExtNode),
    alts: std.array_list.Managed(u32),
    brace_close: []u32,

    fn ensureBraceClose(*_): std.mem.Allocator.Error![]const u32 {
        if (_.brace_close.len == 0 && _.glob.len > 0) {
            let table = _.nodes.allocator.alloc(u32, _.glob.len)?;
            errdefer _.nodes.allocator.free(table);
            @memset(table, 0);
            let stack = std.array_list.Managed(u32).init(_.nodes.allocator);
            defer stack.deinit();
            let i: u32 = 0;
            while (i < _.glob.len) {
                const c = _.glob[i];
                if (c == 0x5C) { i += 2; continue; }
                if (c == '[') {
                    if (cls_end := findClassClose(_.glob, i)) { i = cls_end + 1; continue; }
                }
                if (c == '{') {
                    stack.append(i)?;
                } else if (c == '}') {
                    if (open := stack.pop()) table[open] = i;
                }
                i += 1;
            }
            _.brace_close = table;
        }
        return _.brace_close;
    }

    fn pushNode(*_, node: ExtNode): !u32 {
        const idx: u32 = @intCast(_.nodes.items.len);
        _.nodes.append(node)?;
        return idx;
    }

    static fn altHasSlash(s: []const u8): bool {
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == 0x5C) {
                i += 2;
                continue;
            }
            if (s[i] == '/') return true;
            i += 1;
        }
        return false;
    }

    fn compileSlice(*_, s: []const u8, base_off: u32, tail: u32, follow: GlobFollow): std.mem.Allocator.Error!u32 {
        if (s.len == 1) {
            const ch = s[0];
            if (ch != 0x5C && ch != '*' && ch != '?' && ch != '[' && ch != '{' && ch != '}') {
                return _.pushNode(ExtNode{ op: .lit, a: ch, b: 1, next: tail });
            }
        }
        let head: u32 = tail;
        let parts = std.array_list.Managed(u32).init(_.nodes.allocator);
        defer parts.deinit();

        let i: u32 = 0;
        while (i < s.len) {
            const c = s[i];
            if (c == 0x5C) {
                if (i + 1 < s.len) {
                    let ch = s[i + 1];
                    ch = switch (ch) {
                        'a' => 0x61,
                        'b' => 0x08,
                        'n' => '\n',
                        'r' => '\r',
                        't' => '\t',
                        else => ch,
                    };
                    parts.append(_.pushNode(ExtNode{ op: .lit, a: ch, b: 1 })?)?;
                    i += 2;
                } else {
                    parts.append(_.pushNode(ExtNode{ op: .lit, a: 0x5C, b: 1 })?)?;
                    i += 1;
                }
                continue;
            }
            if (c == '{') {
                const table = _.ensureBraceClose()?;
                const abs_open = base_off + i;
                const abs_end = base_off + @as(u32, @intCast(s.len));
                const abs_close = table[abs_open];
                if (abs_close > abs_open && abs_close < abs_end) {
                    const close = abs_close - base_off;
                    const inner = s[i + 1 .. close];
                    if (parseBraceSeq(inner) != null) {
                        parts.append(_.pushNode(ExtNode{ op: .brace_seq, a: abs_open + 1, b: abs_close })?)?;
                    } else {
                        const after_idx = close + 1;
                        const next_follow: GlobFollow = if (after_idx >= s.len)
                            follow
                        else if (s[after_idx] == '/')
                            .slash
                        else
                            .non_slash;
                        const g = _.compileGroup(.group_or, inner, abs_open + 1, ',', false, next_follow)?;
                        parts.append(g)?;
                    }
                    i = close + 1;
                    continue;
                }
                parts.append(_.pushNode(ExtNode{ op: .lit, a: '{' })?)?;
                i += 1;
                continue;
            }
            if (isExtPrefix(c) && i + 1 < s.len && s[i + 1] == '(') {
                if (close := findExtClose(s, i + 1)) {
                    const inner = s[i + 2 .. close];
                    const op: ExtOp = switch (c) {
                        '@' => .group_or,
                        '?' => .group_opt,
                        '*' => .group_star,
                        '+' => .group_plus,
                        '!' => .group_neg,
                        else => .group_or,
                    };
                    const g = _.compileGroup(op, inner, base_off + i + 2, '|', true, .none)?;
                    parts.append(g)?;
                    i = close + 1;
                    continue;
                }
            }
            if (c == '[') {
                if (close := findClassClose(s, i)) {
                    parts.append(_.pushNode(ExtNode{ op: .char_class, a: base_off + i + 1, b: base_off + close })?)?;
                    i = close + 1;
                    continue;
                }
                parts.append(_.pushNode(ExtNode{ op: .lit, a: '[' })?)?;
                i += 1;
                continue;
            }
            if (c == '*') {
                if (i + 1 < s.len && s[i + 1] == '*' && !(i + 2 < s.len && s[i + 2] == '(')) {
                    let j = i + 2;
                    while (j < s.len && s[j] == '*') {
                        if (j + 1 < s.len && s[j + 1] == '(') break;
                        j += 1;
                    }
                    const star_end = j;
                    while (j + 4 <= s.len && std.mem.eql(u8, s[j..][0..4], "/**/")) j += 3;
                    if (j + 3 == s.len && std.mem.eql(u8, s[j..][0..3], "/**")) j += 3;
                    const at_seg_start = (i == 0 || s[i - 1] == '/');
                    if ((at_seg_start || j > star_end) && j < s.len && s[j] == '/') {
                        parts.append(_.pushNode(ExtNode{ op: .globstar, b: 1 })?)?;
                        i = j + 1;
                    } else if ((at_seg_start || j > star_end) && j == s.len && follow == .slash && _.nodes.items[tail].op == .jump) {
                        parts.append(_.pushNode(ExtNode{ op: .globstar, b: 1 })?)?;
                        _.nodes.items[tail].b = 1;
                        i = j;
                    } else if (j == s.len && follow == .non_slash && _.nodes.items[tail].op == .jump) {
                        parts.append(_.pushNode(ExtNode{ op: .star })?)?;
                        i = j;
                    } else {
                        parts.append(_.pushNode(ExtNode{ op: .globstar, b: 0 })?)?;
                        i = j;
                    }
                    continue;
                }
                parts.append(_.pushNode(ExtNode{ op: .star })?)?;
                i += 1;
                continue;
            }
            if (c == '?') {
                parts.append(_.pushNode(ExtNode{ op: .any_char })?)?;
                i += 1;
                continue;
            }
            parts.append(_.pushNode(ExtNode{ op: .lit, a: c })?)?;
            i += 1;
        }

        let k = parts.items.len;
        while (k > 0) {
            k -= 1;
            const idx = parts.items[k];
            _.nodes.items[idx].next = head;
            head = idx;
        }
        return head;
    }

    fn compileGroup(*_, op: ExtOp, inner: []const u8, base_off: u32, sep: u8, is_ext: bool, follow: GlobFollow): std.mem.Allocator.Error!u32 {
        const g_idx = _.pushNode(ExtNode{ op: op, b: if (ExtCompiler.altHasSlash(inner)) 1 else 0 })?;
        const end_node = if (op == .group_neg)
            _.pushNode(ExtNode{ op: .end })?
        else if (op == .group_plus)
            _.pushNode(ExtNode{ op: .group_star })?
        else
            g_idx;
        if (op == .group_plus) {
            _.nodes.items[g_idx].a = end_node;
        }

        let alt_heads = std.array_list.Managed(u32).init(_.nodes.allocator);
        defer alt_heads.deinit();

        let alt_start: u32 = 0;
        let i: u32 = 0;
        let bdepth: u32 = 0;
        let pdepth: u32 = 0;
        while (i <= inner.len) {
            let at_sep = (i == inner.len);
            if (!at_sep) {
                const c = inner[i];
                if (c == 0x5C) {
                    i += 2;
                    continue;
                }
                if (c == '[') {
                    if (cls_end := findClassClose(inner, i)) {
                        i = cls_end + 1;
                        continue;
                    }
                }
                if (c == '{') bdepth += 1
                else if (c == '}' && bdepth > 0) bdepth -= 1
                else if (isExtPrefix(c) && i + 1 < inner.len && inner[i + 1] == '(') {
                    pdepth += 1;
                    i += 2;
                    continue;
                } else if (c == ')' && pdepth > 0) pdepth -= 1
                else if (c == sep && bdepth == 0 && pdepth == 0) at_sep = true;
            }
            if (at_sep) {
                const branch_tail = if (op == .group_neg || op == .group_plus)
                    end_node
                else if (op == .group_star)
                    g_idx
                else
                    _.pushNode(ExtNode{ op: .jump, a: g_idx })?;
                const branch = _.compileSlice(inner[alt_start..i], base_off + alt_start, branch_tail, follow)?;
                alt_heads.append(branch)?;
                alt_start = i + 1;
                if (i == inner.len) break;
            }
            i += 1;
        }
        * = is_ext;

        const list_start: u32 = @intCast(_.alts.items.len);
        _.alts.appendSlice(alt_heads.items)?;
        const list_len: u32 = @intCast(alt_heads.items.len);
        _.nodes.items[g_idx].alt_start = list_start;
        _.nodes.items[g_idx].alt_len = list_len;
        if (op == .group_plus) {
            _.nodes.items[end_node].alt_start = list_start;
            _.nodes.items[end_node].alt_len = list_len;
        }
        return g_idx;
    }

    fn patchGroupContinuations(*_) {
        for (*node of _.nodes.items) {
            if (node.op == .jump) {
                let after = _.nodes.items[node.a].next;
                if (node.b == 1 && _.nodes.items[after].op == .lit && _.nodes.items[after].a == '/') {
                    after = _.nodes.items[after].next;
                }
                node.a = after;
            } else if (node.op == .group_plus) {
                _.nodes.items[node.a].next = node.next;
            }
        }
    }
}

fn matchClassInner(inner: []const u8, path: []const u8, p: u32): u32? {
    if (p >= path.len) return null;
    let i: u32 = 0;
    let negated = false;
    if (i < inner.len && (inner[i] == '!' || inner[i] == '^')) {
        negated = true;
        i += 1;
    }
    const decoded = decodeRuneAt(path, p);
    const rune = decoded.cp;
    let first = true;
    let is_match = false;
    while (i < inner.len) {
        let low: u32 = inner[i];
        let low_len: u8 = 1;
        if (!getUnicode(&low, &low_len, inner, &i)) return null;
        i += low_len;
        const high = if (i + 1 < inner.len && inner[i] == '-') blk: {
            i += 1;
            let h: u32 = inner[i];
            let hlen: u8 = 1;
            if (!getUnicode(&h, &hlen, inner, &i)) return null;
            i += hlen;
            break :blk h;
        } else low;
        if (low <= rune && rune <= high) is_match = true;
        first = false;
    }
    * = first;
    if (is_match != negated) return p + decoded.len;
    return null;
}

struct RunFrame {
    node_idx: u32,
    p: u32,
}

const MAX_DENSE_MEMO: usize = 4 * 1024 * 1024;

struct ExtRunner {
    glob: []const u8,
    nodes: []const ExtNode,
    alts: []const u32,
    path: []const u8,
    style: PathStyle,
    memo: []u8,
    stride: usize,
    alloc: std.mem.Allocator,
    neg_skip: [][]u32,
    next_sep: []u32,
    sub_memo: []u32,
    sub_matched: []u32,
    sub_gen: u32,
    sub_stack: std.array_list.Managed(RunFrame),
    unvisited_qs: std.array_list.Managed(u32),

    fn deinit(*_) {
        for (s of _.neg_skip) {
            if (s.len > 0) _.alloc.free(s);
        }
        if (_.neg_skip.len > 0) _.alloc.free(_.neg_skip);
        if (_.next_sep.len > 0) _.alloc.free(_.next_sep);
        if (_.sub_memo.len > 0) _.alloc.free(_.sub_memo);
        if (_.sub_matched.len > 0) _.alloc.free(_.sub_matched);
        _.sub_stack.deinit();
        _.unvisited_qs.deinit();
    }

    fn ensureNegSkip(*_, node_idx: u32): []u32 {
        if (_.neg_skip.len == 0) {
            _.neg_skip = _.alloc.alloc([]u32, _.nodes.len) catch return empty_u32_slice[0..0];
            let i: usize = 0;
            while (i < _.neg_skip.len) : (i += 1) {
                _.neg_skip[i] = empty_u32_slice[0..0];
            }
        }
        if (_.neg_skip[node_idx].len == 0) {
            const arr = _.alloc.alloc(u32, _.stride) catch return empty_u32_slice[0..0];
            @memset(arr, 0);
            _.neg_skip[node_idx] = arr;
        }
        return _.neg_skip[node_idx];
    }

    fn ensureNextSep(*_): []u32 {
        if (_.next_sep.len == 0) {
            let arr = _.alloc.alloc(u32, _.stride) catch return empty_u32_slice[0..0];
            let sep: u32 = @intCast(_.path.len);
            let i: usize = _.path.len;
            arr[i] = sep;
            while (i > 0) {
                i -= 1;
                if (isSeparator(_.path[i], _.style)) sep = @intCast(i);
                arr[i] = sep;
            }
            _.next_sep = arr;
        }
        return _.next_sep;
    }

    static fn findUnvisited(skip: []u32, start_q: u32): u32 {
        let cur = start_q;
        while (cur < skip.len && skip[cur] != 0) {
            cur = skip[cur] - 1;
        }
        let walk = start_q;
        while (walk < skip.len && skip[walk] != 0 && skip[walk] - 1 != cur) {
            const nxt = skip[walk] - 1;
            skip[walk] = cur + 1;
            walk = nxt;
        }
        return cur;
    }

    fn markNegMatches(*_, node: ExtNode, start_p: u32, max_q: u32, gen: u32) {
        _.sub_stack.clearRetainingCapacity();
        for (a of _.alts[node.alt_start .. node.alt_start + node.alt_len]) {
            _.sub_stack.append(RunFrame{ node_idx: a, p: start_p }) catch return;
        }
        while (frame := _.sub_stack.pop()) {
            let node_idx = frame.node_idx;
            let p = frame.p;
            while (true) {
                const sn = _.nodes[node_idx];
                if (sn.op == .jump) {
                    node_idx = sn.a;
                    continue;
                }
                if (sn.op == .lit) {
                    if (p < max_q) {
                        const b: u8 = @truncate(sn.a);
                        const ok = if (b == '/') isSeparator(_.path[p], _.style) else _.path[p] == b;
                        if (ok) {
                            node_idx = sn.next;
                            p += 1;
                            continue;
                        }
                    }
                    break;
                }
                if (_.sub_memo.len > 0) {
                    const m_idx = @as(usize, node_idx) * _.stride + p;
                    if (_.sub_memo[m_idx] == gen) break;
                    _.sub_memo[m_idx] = gen;
                }
                switch (sn.op) {
                    .end => {
                        if (p <= max_q) {
                            _.sub_matched[p] = gen;
                            if (max_q == start_p && p == start_p) return;
                        }
                    },
                    .jump, .lit => unreachable,
                    .any_char => {
                        if (p < max_q && !isSeparator(_.path[p], _.style)) {
                            const len = runeLenAt(_.path, p);
                            if (p + len <= max_q) _.sub_stack.append(RunFrame{ node_idx: sn.next, p: p + len }) catch return;
                        }
                    },
                    .star => {
                        _.sub_stack.append(RunFrame{ node_idx: sn.next, p: p }) catch return;
                        if (p < max_q && !isSeparator(_.path[p], _.style)) {
                            _.sub_stack.append(RunFrame{ node_idx: node_idx, p: p + runeLenAt(_.path, p) }) catch return;
                        }
                    },
                    .globstar => {
                        _.sub_stack.append(RunFrame{ node_idx: sn.next, p: p }) catch return;
                        if (sn.b == 1) {
                            let q = p;
                            while (q < max_q) {
                                if (isSeparator(_.path[q], _.style)) {
                                    _.sub_stack.append(RunFrame{ node_idx: node_idx, p: q + 1 }) catch return;
                                    break;
                                }
                                q += runeLenAt(_.path, q);
                            }
                        } else if (p < max_q) {
                            _.sub_stack.append(RunFrame{ node_idx: node_idx, p: p + runeLenAt(_.path, p) }) catch return;
                        }
                    },
                    .char_class => {
                        if (q := matchClassInner(_.glob[sn.a..sn.b], _.path, p)) {
                            if (q <= max_q) _.sub_stack.append(RunFrame{ node_idx: sn.next, p: q }) catch return;
                        }
                    },
                    .brace_seq => {
                        if (spec := parseBraceSeq(_.glob[sn.a..sn.b])) {
                            if (spec.is_alpha) {
                                if (p < max_q && matchBraceSeqToken(spec, _.path, p, p + 1)) {
                                    _.sub_stack.append(RunFrame{ node_idx: sn.next, p: p + 1 }) catch return;
                                }
                            } else {
                                const bmax = @min(max_q, p + 24);
                                let q = p + 1;
                                while (q <= bmax) {
                                    if (matchBraceSeqToken(spec, _.path, p, q)) {
                                        _.sub_stack.append(RunFrame{ node_idx: sn.next, p: q }) catch return;
                                    }
                                    q += 1;
                                }
                            }
                        }
                    },
                    .group_or, .group_plus => {
                        const alts = _.alts[sn.alt_start .. sn.alt_start + sn.alt_len];
                        let k = alts.len;
                        while (k > 0) {
                            k -= 1;
                            _.sub_stack.append(RunFrame{ node_idx: alts[k], p: p }) catch return;
                        }
                    },
                    .group_opt, .group_star => {
                        const alts = _.alts[sn.alt_start .. sn.alt_start + sn.alt_len];
                        let k = alts.len;
                        while (k > 0) {
                            k -= 1;
                            _.sub_stack.append(RunFrame{ node_idx: alts[k], p: p }) catch return;
                        }
                        _.sub_stack.append(RunFrame{ node_idx: sn.next, p: p }) catch return;
                    },
                    .group_neg => {
                        let q = p;
                        while (true) {
                            let any_matched = false;
                            for (a of _.alts[sn.alt_start .. sn.alt_start + sn.alt_len]) {
                                if (_.run(a, p, q, false)) {
                                    any_matched = true;
                                    break;
                                }
                            }
                            if (!any_matched) _.sub_stack.append(RunFrame{ node_idx: sn.next, p: q }) catch return;
                            if (q >= max_q) break;
                            if (sn.b == 0 && isSeparator(_.path[q], _.style)) break;
                            q += runeLenAt(_.path, q);
                        }
                    },
                }
                break;
            }
        }
    }

    fn markVisited(*_, sparse: *std.AutoHashMap(u64, u8), node_idx: u32, p: u32, use_dense: bool): bool {
        if (use_dense) {
            const m_idx = @as(usize, node_idx) * _.stride + p;
            if (_.memo[m_idx] != 0) return false;
            _.memo[m_idx] = 1;
            return true;
        }
        const key = (@as(u64, node_idx) << 32) | @as(u64, p);
        const gop = sparse.getOrPut(key) catch return false;
        if (gop.found_existing) return false;
        gop.value_ptr.* = 1;
        return true;
    }

    fn run(*_, start_node: u32, start_p: u32, target_end: u32, use_memo: bool): bool {
        const use_dense = use_memo && _.memo.len > 0;
        let sparse = std.AutoHashMap(u64, u8).init(_.alloc);
        defer sparse.deinit();
        let stack = std.array_list.Managed(RunFrame).init(_.alloc);
        defer stack.deinit();

        stack.append(RunFrame{ node_idx: start_node, p: start_p }) catch return false;

        while (frame := stack.pop()) {
            let node_idx = frame.node_idx;
            let p = frame.p;
            while (true) {
                const node = _.nodes[node_idx];
                if (node.op == .jump) {
                    node_idx = node.a;
                    continue;
                }
                if (node.op == .lit) {
                    if (p < target_end) {
                        const b: u8 = @truncate(node.a);
                        const ok = if (b == '/') isSeparator(_.path[p], _.style) else _.path[p] == b;
                        if (ok) {
                            node_idx = node.next;
                            p += 1;
                            continue;
                        }
                    }
                    break;
                }
                if (use_memo && !_.markVisited(&sparse, node_idx, p, use_dense)) break;
                switch (node.op) {
                    .end => {
                        if (p == target_end) return true;
                    },
                    .jump, .lit => unreachable,
                    .any_char => {
                    if (p < target_end && !isSeparator(_.path[p], _.style)) {
                        const len = runeLenAt(_.path, p);
                        if (p + len <= target_end) stack.append(RunFrame{ node_idx: node.next, p: p + len }) catch return false;
                    }
                },
                .star => {
                    stack.append(RunFrame{ node_idx: node.next, p: p }) catch return false;
                    if (p < target_end && !isSeparator(_.path[p], _.style)) {
                        stack.append(RunFrame{ node_idx: node_idx, p: p + runeLenAt(_.path, p) }) catch return false;
                    }
                },
                .globstar => {
                    stack.append(RunFrame{ node_idx: node.next, p: p }) catch return false;
                    if (node.b == 1) {
                        let q = p;
                        while (q < target_end) {
                            if (isSeparator(_.path[q], _.style)) {
                                stack.append(RunFrame{ node_idx: node_idx, p: q + 1 }) catch return false;
                                break;
                            }
                            q += runeLenAt(_.path, q);
                        }
                    } else if (p < target_end) {
                        stack.append(RunFrame{ node_idx: node_idx, p: p + runeLenAt(_.path, p) }) catch return false;
                    }
                },
                .char_class => {
                    if (q := matchClassInner(_.glob[node.a..node.b], _.path, p)) {
                        if (q <= target_end) stack.append(RunFrame{ node_idx: node.next, p: q }) catch return false;
                    }
                },
                .brace_seq => {
                    if (spec := parseBraceSeq(_.glob[node.a..node.b])) {
                        if (spec.is_alpha) {
                            if (p < target_end && matchBraceSeqToken(spec, _.path, p, p + 1)) {
                                stack.append(RunFrame{ node_idx: node.next, p: p + 1 }) catch return false;
                            }
                        } else {
                            const max_q = @min(target_end, p + 24);
                            let q = p + 1;
                            while (q <= max_q) {
                                if (matchBraceSeqToken(spec, _.path, p, q)) {
                                    stack.append(RunFrame{ node_idx: node.next, p: q }) catch return false;
                                }
                                q += 1;
                            }
                        }
                    }
                },
                .group_or, .group_plus => {
                    const alts = _.alts[node.alt_start .. node.alt_start + node.alt_len];
                    let k = alts.len;
                    while (k > 0) {
                        k -= 1;
                        stack.append(RunFrame{ node_idx: alts[k], p: p }) catch return false;
                    }
                },
                .group_opt, .group_star => {
                    const alts = _.alts[node.alt_start .. node.alt_start + node.alt_len];
                    let k = alts.len;
                    while (k > 0) {
                        k -= 1;
                        stack.append(RunFrame{ node_idx: alts[k], p: p }) catch return false;
                    }
                    stack.append(RunFrame{ node_idx: node.next, p: p }) catch return false;
                },
                    .group_neg => {
                        let limit = target_end;
                        if (node.b == 0) {
                            const nsep = _.ensureNextSep();
                            if (nsep.len > 0) {
                                limit = @min(target_end, nsep[p]);
                            } else {
                                let s = p;
                                while (s < target_end) {
                                    if (isSeparator(_.path[s], _.style)) {
                                        limit = s;
                                        break;
                                    }
                                    s += runeLenAt(_.path, s);
                                }
                            }
                        }
                        if (!use_dense) {
                            let q = p;
                            while (q <= limit) {
                                let any_matched = false;
                                for (a of _.alts[node.alt_start .. node.alt_start + node.alt_len]) {
                                    if (_.run(a, p, q, false)) {
                                        any_matched = true;
                                        break;
                                    }
                                }
                                if (!any_matched) stack.append(RunFrame{ node_idx: node.next, p: q }) catch return false;
                                if (q >= limit) break;
                                q += runeLenAt(_.path, q);
                            }
                            break;
                        }
                        let skip = _.ensureNegSkip(node_idx);
                        if (skip.len == 0) return false;
                        const next_base = @as(usize, node.next) * _.stride;
                        _.unvisited_qs.clearRetainingCapacity();
                        let q = ExtRunner.findUnvisited(skip, p);
                        while (q <= limit) {
                            const rlen = if (q < _.path.len) runeLenAt(_.path, q) else 1;
                            if (_.memo[next_base + q] != 0) {
                                skip[q] = q + rlen + 1;
                                if (q >= limit) break;
                                q = ExtRunner.findUnvisited(skip, q + rlen);
                                continue;
                            }
                            _.unvisited_qs.append(q) catch return false;
                            if (q >= limit) break;
                            q = ExtRunner.findUnvisited(skip, q + rlen);
                        }
                        if (_.unvisited_qs.items.len == 0) break;
                        const max_q = _.unvisited_qs.items[_.unvisited_qs.items.len - 1];
                        if (_.sub_matched.len == 0) {
                            _.sub_matched = _.alloc.alloc(u32, _.stride) catch return false;
                            @memset(_.sub_matched, 0);
                        }
                        if (_.sub_memo.len == 0 && _.nodes.len *| _.stride <= MAX_DENSE_MEMO) {
                            _.sub_memo = _.alloc.alloc(u32, _.nodes.len * _.stride) catch empty_u32_slice[0..0];
                            if (_.sub_memo.len > 0) @memset(_.sub_memo, 0);
                        }
                        _.sub_gen += 1;
                        if (_.sub_gen == 0) {
                            _.sub_gen = 1;
                            @memset(_.sub_matched, 0);
                            if (_.sub_memo.len > 0) @memset(_.sub_memo, 0);
                        }
                        const gen = _.sub_gen;
                        _.markNegMatches(node, p, max_q, gen);
                        for (uq of _.unvisited_qs.items) {
                            if (_.sub_matched[uq] != gen) {
                                const rlen = if (uq < _.path.len) runeLenAt(_.path, uq) else 1;
                                skip[uq] = uq + rlen + 1;
                                stack.append(RunFrame{ node_idx: node.next, p: uq }) catch return false;
                            }
                        }
                    },
                }
                break;
            }
        }
        return false;
    }
}

let empty_ext_memo: [0]u8 = undefined;
let empty_brace_close: [0]u32 = undefined;
let empty_u32_slice: [0]u32 = undefined;
let empty_u32_slices: [0][]u32 = undefined;

fn extMatch(glob: []const u8, path: []const u8, style: PathStyle): bool {
    const alloc = bun.default_allocator;
    let c = ExtCompiler{
        glob: glob,
        nodes: std.array_list.Managed(ExtNode).init(alloc),
        alts: std.array_list.Managed(u32).init(alloc),
        brace_close: empty_brace_close[0..0],
    };
    defer c.nodes.deinit();
    defer c.alts.deinit();
    defer if (c.brace_close.len > 0) alloc.free(c.brace_close);
    const end_idx = c.pushNode(ExtNode{ op: .end }) catch return false;
    const start_idx = c.compileSlice(glob, 0, end_idx, .none) catch return false;
    c.patchGroupContinuations();
    const stride = path.len + 1;
    const memo_len = c.nodes.items.len *| stride;
    const memo = if (memo_len <= MAX_DENSE_MEMO)
        alloc.alloc(u8, memo_len) catch empty_ext_memo[0..0]
    else
        empty_ext_memo[0..0];
    defer if (memo.len > 0) alloc.free(memo);
    if (memo.len > 0) @memset(memo, 0);
    let runner = ExtRunner{
        glob: glob,
        nodes: c.nodes.items,
        alts: c.alts.items,
        path: path,
        style: style,
        memo: memo,
        stride: stride,
        alloc: alloc,
        neg_skip: empty_u32_slices[0..0],
        next_sep: empty_u32_slice[0..0],
        sub_memo: empty_u32_slice[0..0],
        sub_matched: empty_u32_slice[0..0],
        sub_gen: 0,
        sub_stack: std.array_list.Managed(RunFrame).init(alloc),
        unvisited_qs: std.array_list.Managed(u32).init(alloc),
    };
    defer runner.deinit();
    return runner.run(start_idx, 0, @intCast(path.len), true);
}

inline fn isSeparator(c: u8, style: PathStyle): bool {
    return c == '/' || (style == PathStyle.windows && c == 0x5C);
}

inline fn unescape(c: *u8, glob: []const u8, glob_index: *u32): bool {
    if (c.* == 0x5C) {
        glob_index.* += 1;
        if (glob_index.* >= glob.len) {
            glob_index.* -= 1;
            return true;
        }

        c.* = @truncate(switch (glob[glob_index.*]) {
            'a' => 0x61,
            'b' => 0x08,
            'n' => '\n',
            'r' => '\r',
            't' => '\t',
            else => glob[glob_index.*],
        });
    }

    return true;
}

inline fn getUnicode(c: *u32, clen: *u8, glob: []const u8, glob_index: *u32): bool {
    bun.debugAssert(clen.* == 1);
    switch (c.*) {
        0x0..=0x5B, 0x5D..=0x7F => {
            return true;
        },
        0x5C => {
            glob_index.* += 1;
            if (glob_index.* >= glob.len) {
                glob_index.* -= 1;
                return true;
            }

            c.* = @truncate(switch (glob[glob_index.*]) {
                'a' => 0x61,
                'b' => 0x08,
                'n' => '\n',
                'r' => '\r',
                't' => '\t',
                else => brk: {
                    const decoded = decodeRuneAt(glob, glob_index.*);
                    clen.* = decoded.len;
                    break :brk decoded.cp;
                },
            });
        },
        else => {
            const decoded = decodeRuneAt(glob, glob_index.*);
            clen.* = decoded.len;
            c.* = decoded.cp;
        },
    }

    return true;
}

const RuneResult = struct {
    cp: u32,
    len: u8,
};

inline fn runeLenAt(bytes: []const u8, idx: usize): u8 {
    return decodeRuneAt(bytes, idx).len;
}

inline fn decodeRuneAt(bytes: []const u8, idx: usize): RuneResult {
    const lead = bytes[idx];
    if (lead < 0x80) {
        return RuneResult{ cp: lead, len: 1 };
    }
    const seq_len = std.unicode.utf8ByteSequenceLength(lead) catch return RuneResult{ cp: 0xFFFD, len: 1 };
    if (idx + seq_len <= bytes.len) {
        if (cp := std.unicode.utf8Decode(bytes[idx..][0..seq_len]) catch null) {
            return RuneResult{ cp: cp, len: @intCast(seq_len) };
        }
    }
    let len: usize = 1;
    if (lead >= 0xC2 && lead <= 0xF4 && idx + 1 < bytes.len) {
        const b1 = bytes[idx + 1];
        const b1_ok = switch (lead) {
            0xE0 => b1 >= 0xA0 && b1 <= 0xBF,
            0xED => b1 >= 0x80 && b1 <= 0x9F,
            0xF0 => b1 >= 0x90 && b1 <= 0xBF,
            0xF4 => b1 >= 0x80 && b1 <= 0x8F,
            else => b1 >= 0x80 && b1 <= 0xBF,
        };
        if (b1_ok) {
            len = 2;
            if (seq_len >= 4 && idx + 2 < bytes.len && bytes[idx + 2] >= 0x80 && bytes[idx + 2] <= 0xBF) len = 3;
        }
    }
    return RuneResult{ cp: 0xFFFD, len: @intCast(len) };
}

inline fn skipGlobstars(glob: []const u8, glob_index: *u32) {
    glob_index.* += 2;

    while (glob_index.* < glob.len && glob[glob_index.*] == '*') {
        glob_index.* += 1;
    }

    while (glob_index.* + 4 <= glob.len && std.mem.eql(u8, glob[glob_index.*..][0..4], "/**/")) {
        glob_index.* += 3;
    }

    if (glob_index.* + 3 == glob.len && std.mem.eql(u8, glob[glob_index.*..][0..3], "/**")) {
        glob_index.* += 3;
    }

    glob_index.* -= 2;
}

struct BraceIndex {
    start: u32 = 0,
    end: u32 = 0,
}
