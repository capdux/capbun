// Source: bun-v1.5.0 src/aot/lower/function/text_of_heads.rs | Eco: decouple

import text_jsx from "./text_of_jsx.cp";

pub const ReplacedText = text_jsx.ReplacedText;
pub const ReplacedList = text_jsx.ReplacedList;
pub const ExprId = u32;
pub const PatId = u32;

pub struct SpanPair { start: u32, end: u32 }
enum Kind { Word, Expression, Open, Close, OpenBrace, CloseBrace, Comma, Colon, Equals, Arrow, Dots, Star }
struct Token { start: u32, end: u32, kind: Kind }

fn sort_span_pairs(items: []SpanPair) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && (items[j - 1].start > key.start || (items[j - 1].start == key.start && items[j - 1].end > key.end))) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}

fn merge_ranges_of(allocator: std.mem.Allocator, replaced: []const ReplacedText): std.array_list.Managed(SpanPair)! {
    let others = std.array_list.Managed(SpanPair).init(allocator);
    defer others.deinit();
    others.ensureTotalCapacity(replaced.len)?;
    for (it of replaced) {
        others.append(SpanPair{ start: it.start, end: it.end })?;
    }
    sort_span_pairs(others.items);
    let merged = std.array_list.Managed(SpanPair).init(allocator);
    errdefer merged.deinit();
    merged.ensureTotalCapacity(others.items.len)?;
    for (pair of others.items) {
        if (merged.items.len > 0 && pair.start <= merged.items[merged.items.len - 1].end) {
            const last = merged.items[merged.items.len - 1].end;
            merged.items[merged.items.len - 1].end = if (pair.end > last) pair.end else last;
        } else {
            merged.append(pair)?;
        }
    }
    return merged;
}

fn partition_point_end_le(items: []const SpanPair, target: u32): usize {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid].end <= target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}

fn partition_point_end_lt(items: []const SpanPair, target: u32): usize {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid].end < target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}

pub fn find_text_of_heads(
    allocator: std.mem.Allocator,
    hir: auto,
    types: []const SpanPair,
    replaced: []const ReplacedText,
): ReplacedList! {
    let removed = std.array_list.Managed(SpanPair).init(allocator);
    defer removed.deinit();
    removed.ensureTotalCapacity(types.len)?;
    for (pair of types) {
        if (removed.items.len > 0 && pair.start <= removed.items[removed.items.len - 1].end) {
            const last = removed.items[removed.items.len - 1].end;
            removed.items[removed.items.len - 1].end = if (pair.end > last) pair.end else last;
        } else {
            removed.append(pair)?;
        }
    }
    let taken = merge_ranges_of(allocator, replaced)?;
    defer taken.deinit();
    let found = ReplacedList.init(allocator);
    errdefer found.~init();
    let head = Head.init(allocator, hir.text, removed.items);
    defer head.~init();
    let fn_idx: usize = 0;
    for (function of hir.fns) {
        const cur_idx = fn_idx;
        fn_idx += 1;
        const has_no_body = switch (function.body) {
            .None => true,
            else => false,
        };
        if (has_no_body
            || function.kind == .StaticBlock
            || function.flags.is_reparsed()
            || is_written_by_loader(hir, cur_idx))
        {
            continue;
        }
        head.clear_parts();
        if (!head.lay(hir, function)?) {
            continue;
        }
        let meets_other_text = false;
        for (part of head.parts.items.items) {
            const next = partition_point_end_le(taken.items, part.start);
            const first_behind = if (part.end > part.start) part.end else part.start;
            if (next < taken.items.len) {
                const other = taken.items[next];
                const overlaps = if (part.start == part.end)
                    other.start < part.start
                else
                    other.start < first_behind;
                if (overlaps) {
                    meets_other_text = true;
                    break;
                }
            }
        }
        if (!meets_other_text) {
            for (*part of head.parts.items.items) {
                let copy = std.array_list.Managed(u8).init(allocator);
                errdefer copy.deinit();
                copy.appendSlice(part.text.items)?;
                found.push(part.start, part.end, move copy)?;
            }
        }
    }
    return found;
}

fn is_written_by_loader(hir: auto, index: usize): bool {
    for (it of hir.functions_written_by_loader) {
        if (@as(usize, it.function) == index) return true;
    }
    return false;
}

fn is_name_or_member_of_name(hir: auto, start_expr: ExprId): bool {
    let expression = start_expr;
    while (true) {
        switch (hir.exprAt(expression).kind) {
            .Ident => return true,
            .This => return true,
            .Dot d => {
                if (d.chain == .No && !hir.is_parenthesized(d.obj)) {
                    expression = d.obj;
                } else {
                    return false;
                }
            }
            .Index idx => {
                if (idx.chain == .No && !hir.is_parenthesized(idx.obj)) {
                    expression = idx.obj;
                } else {
                    return false;
                }
            }
            else => return false,
        }
    }
}

fn joins_words(text: []const u8, at_opt: usize?): bool {
    if (at := at_opt) {
        if (at < text.len) {
            const byte = text[at];
            return is_part_of_word(byte) || byte == '>';
        }
    }
    return false;
}

pub fn find_parentheses_left_by_types(
    allocator: std.mem.Allocator,
    hir: auto,
    replaced: []const ReplacedText,
): ReplacedList! {
    let taken = merge_ranges_of(allocator, replaced)?;
    defer taken.deinit();
    let found = ReplacedList.init(allocator);
    errdefer found.~init();
    let pairs = std.array_list.Managed(SpanPair).init(allocator);
    defer pairs.deinit();
    let expr_idx: u32 = 0;
    for (expression of hir.exprs) {
        const cur_id: ExprId = expr_idx;
        expr_idx += 1;
        let operand: ExprId = switch (expression.kind) {
            .As a => a.expr,
            .Satisfies s => s.expr,
            .AsConst e => e,
            .NonNull e => e,
            else => continue,
        };
        const around = hir.parentheses_around(cur_id);
        if (around.len == 0) continue;
        const outermost = around[around.len - 1];
        pairs.clearRetainingCapacity();
        for (p of around) pairs.append(SpanPair{ start: p.start, end: p.end })?;
        for (p of hir.parentheses_around(operand)) pairs.append(SpanPair{ start: p.start, end: p.end })?;
        while (true) {
            const next_op: ExprId? = switch (hir.exprAt(operand).kind) {
                .As a => a.expr,
                .Satisfies s => s.expr,
                .AsConst e => e,
                .NonNull e => e,
                else => null,
            };
            if (next_op == null) break;
            operand = next_op.?;
            for (p of hir.parentheses_around(operand)) pairs.append(SpanPair{ start: p.start, end: p.end })?;
        }
        if (!is_name_or_member_of_name(hir, operand)) continue;
        const next = partition_point_end_lt(taken.items, outermost.start);
        if (next < taken.items.len && taken.items[next].start <= outermost.end) continue;
        const inside = hir.text[@as(usize, outermost.start)..@as(usize, outermost.end)];
        if (std.mem.indexOf(u8, inside, "\n") != null
            || std.mem.indexOf(u8, inside, "\r") != null
            || std.mem.indexOf(u8, inside, "\xe2\x80\xa8") != null
            || std.mem.indexOf(u8, inside, "\xe2\x80\xa9") != null)
        {
            continue;
        }
        const behind = hir.text[@as(usize, outermost.end)..];
        let spaces: usize = 0;
        while (spaces < behind.len && is_space(behind[spaces])) : (spaces += 1) {}
        if (spaces >= behind.len) continue;
        const ch = behind[spaces];
        if (ch != '.' && ch != '?') continue;
        let name_pos: usize = spaces + 1;
        if (ch == '?') {
            if (spaces + 1 >= behind.len || behind[spaces + 1] != '.') continue;
            name_pos = spaces + 2;
        }
        if (name_pos >= behind.len || !is_part_of_word(behind[name_pos])) continue;
        for (pair of pairs.items) {
            const before_idx: usize? = if (pair.start > 0) @as(usize, pair.start) - 1 else null;
            const before = joins_words(hir.text, before_idx);
            const after = joins_words(hir.text, @as(usize, pair.end));
            push_paren_replacement(*found, allocator, pair.start, before)?;
            push_paren_replacement(*found, allocator, pair.end - 1, after)?;
        }
    }
    return found;
}

fn push_paren_replacement(found: *ReplacedList, allocator: std.mem.Allocator, at: u32, is_kept_apart: bool)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    errdefer buf.deinit();
    if (is_kept_apart) buf.append(' ')?;
    found.push(at, at + 1, move buf)?;
}

fn is_space(byte: u8): bool {
    return byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n' || byte == 0x0b || byte == 0x0c;
}

fn is_part_of_word(byte: u8): bool {
    const is_alnum = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9');
    return is_alnum || byte == '_' || byte == '$' || byte == '#' || byte == '\\' || byte >= 0x80;
}

struct Head {
    allocator: std.mem.Allocator,
    text: []const u8,
    types: []const SpanPair,
    first_type: usize,
    asked_at: usize,
    passed_types: usize,
    expressions: std.array_list.Managed(SpanPair),
    tokens: std.array_list.Managed(Token),
    parts: ReplacedList,

    static fn init(allocator: std.mem.Allocator, text: []const u8, types: []const SpanPair): Head {
        return Head{
            allocator: allocator, text: text, types: types,
            first_type: 0, asked_at: 0, passed_types: 0,
            expressions: std.array_list.Managed(SpanPair).init(allocator),
            tokens: std.array_list.Managed(Token).init(allocator),
            parts: ReplacedList.init(allocator),
        };
    }

    ~init() { _.expressions.deinit(); _.tokens.deinit(); _.parts.~init(); }
    fn clear_parts(*_) { for (*item of _.parts.items.items) item.~init(); _.parts.items.clearRetainingCapacity(); }

    fn removes(*_, at: usize): bool {
        const start_idx = if (_.asked_at <= at) _.passed_types else _.first_type;
        let next = start_idx;
        while (next < _.types.len && @as(usize, _.types[next].end) <= at) : (next += 1) {}
        _.asked_at = at;
        _.passed_types = next;
        return next < _.types.len && @as(usize, _.types[next].start) <= at;
    }

    fn add_expression(*_, hir: auto, expression: ExprId)! {
        if (expression.is_some()) {
            _.expressions.append(SpanPair{
                start: hir.start_of(expression),
                end: hir.end_of_expr(expression),
            })?;
        }
    }

    fn add_pattern(*_, hir: auto, pattern: PatId)! {
        const pat_opt = pattern.some();
        if (pat_opt == null) return;
        const pat = pat_opt.?;
        switch (hir.patAt(pat).kind) {
            .Object properties => {
                for (property of hir.pat_props_slice(properties)) {
                    switch (property.key) {
                        .Computed key => _.add_expression(hir, key)?,
                        else => {}
                    }
                    _.add_pattern(hir, property.value)?;
                    _.add_expression(hir, property.default)?;
                }
            }
            .Array elements => {
                for (element of hir.pat_elems_slice(elements)) {
                    _.add_pattern(hir, element.pat)?;
                    _.add_expression(hir, element.default)?;
                }
            }
            .Ident => {}
            .Missing => {}
        }
    }

    fn skip_comment(at: usize): usize? {
        if (at + 1 >= _.text.len) return null;
        const next_byte = _.text[at + 1];
        if (next_byte == '/') {
            const rest = _.text[at..];
            const len = std.mem.indexOfAny(u8, rest, "\n\r") ?? rest.len;
            return at + len;
        }
        if (next_byte == '*') {
            const rest = _.text[at + 2..];
            const found = std.mem.indexOf(u8, rest, "*/");
            if (found == null) return null;
            return at + 2 + found.? + 2;
        }
        return null;
    }

    fn skip_trivia(*_, start_at: usize): usize? {
        let at = start_at;
        while (true) {
            if (at >= _.text.len) return null;
            const byte = _.text[at];
            if (_.removes(at) || is_space(byte)) {
                at += 1;
            } else if (byte == '/') {
                if (end_pos := _.skip_comment(at)) {
                    at = end_pos;
                } else {
                    return at;
                }
            } else {
                return at;
            }
        }
    }

    fn take_token(*_, at: usize, next_expression: *usize): Token? {
        while (next_expression.* < _.expressions.items.len && @as(usize, _.expressions.items[next_expression.*].start) < at) {
            next_expression.* += 1;
        }
        if (next_expression.* < _.expressions.items.len) {
            const expr_span = _.expressions.items[next_expression.*];
            if (@as(usize, expr_span.start) == at) {
                if (expr_span.start < expr_span.end) {
                    return Token{ start: expr_span.start, end: expr_span.end, kind: .Expression };
                }
                return null;
            }
        }
        const text = _.text;
        let kind: Kind = .Word;
        let length: usize = 1;
        const b = text[at];
        if (b == '(' || b == '[') {
            kind = .Open;
        } else if (b == ')' || b == ']') {
            kind = .Close;
        } else if (b == '{') {
            kind = .OpenBrace;
        } else if (b == '}') {
            kind = .CloseBrace;
        } else if (b == ',') {
            kind = .Comma;
        } else if (b == ':') {
            kind = .Colon;
        } else if (b == '*') {
            kind = .Star;
        } else if (b == '=') {
            if (at + 1 < text.len && text[at + 1] == '>') {
                kind = .Arrow;
                length = 2;
            } else {
                kind = .Equals;
            }
        } else if (b == '.' && at + 3 <= text.len && std.mem.eql(u8, text[at..at + 3], "...")) {
            kind = .Dots;
            length = 3;
        } else if (b == '"' || b == '\'') {
            let end = at + 1;
            while (true) {
                if (end >= text.len) return null;
                if (text[end] == b) break;
                end += if (text[end] == '\\') 2 else 1;
            }
            kind = .Word;
            length = end + 1 - at;
        } else if (is_part_of_word(b)) {
            const rest = text[at..];
            let word_len: usize = 0;
            while (word_len < rest.len && is_part_of_word(rest[word_len])) : (word_len += 1) {}
            if (std.mem.indexOfScalar(u8, rest[0..word_len], '\\') != null) {
                return null;
            }
            kind = .Word;
            length = word_len;
        } else {
            return null;
        }
        let inside = at;
        while (inside < at + length) : (inside += 1) {
            if (_.removes(inside)) return null;
        }
        return Token{
            start: @as(u32, @intCast(at)),
            end: @as(u32, @intCast(at + length)),
            kind: kind,
        };
    }

    fn leave_out(*_, start: usize, end: usize)! {
        const empty = std.array_list.Managed(u8).init(_.allocator);
        _.parts.push(@as(u32, @intCast(start)), @as(u32, @intCast(end)), move empty)?;
    }

    fn lay_gap(*_, start_from: usize, to: usize, has_space: bool)! {
        const text = _.text;
        let is_written = !has_space;
        let removes_some = false;
        let at = start_from;
        while (at < to) {
            if (_.removes(at)) {
                removes_some = true;
                at += 1;
                continue;
            }
            let end = at;
            while (end < to && !_.removes(end)) : (end += 1) {}
            if (is_written) {
                _.leave_out(at, end)?;
            } else if (text[at] == ' ') {
                if (at + 1 < end) _.leave_out(at + 1, end)?;
            } else {
                let sp = std.array_list.Managed(u8).init(_.allocator);
                errdefer sp.deinit();
                sp.append(' ')?;
                _.parts.push(@as(u32, @intCast(at)), @as(u32, @intCast(end)), move sp)?;
            }
            is_written = true;
            at = end;
        }
        if (is_written) return;
        let buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer buf.deinit();
        if (!removes_some) {
            buf.append(' ')?;
            _.parts.push(@as(u32, @intCast(to)), @as(u32, @intCast(to)), move buf)?;
        } else {
            buf.append(text[start_from - 1])?;
            buf.append(' ')?;
            _.parts.push(@as(u32, @intCast(start_from - 1)), @as(u32, @intCast(start_from)), move buf)?;
        }
    }

    fn lay(*_, hir: auto, function: auto): bool! {
        const is_arrow = function.kind == .Arrow;
        const is_async = function.flags.is_async();
        const start = @as(usize, function.text_start);
        const anchor = @as(usize, function.anchor);
        if (start > anchor || anchor >= _.text.len) return false;
        _.first_type = partition_point_end_le(_.types, function.text_start);
        _.asked_at = 0;
        _.passed_types = _.first_type;
        _.expressions.clearRetainingCapacity();
        for (parameter of hir.params_slice(function.params)) {
            _.add_pattern(hir, parameter.pat)?;
            _.add_expression(hir, parameter.default)?;
        }
        sort_span_pairs(_.expressions.items);
        _.tokens.clearRetainingCapacity();
        let next_expression: usize = 0;
        let depth: u32 = 0;
        const at_opt = _.skip_trivia(start);
        if (at_opt == null || at_opt.? != start) return false;
        let at = at_opt.?;
        if (!is_arrow && std.mem.indexOfScalar(u8, _.text[start..anchor], '[') != null) {
            at = anchor;
        }
        let body: usize = 0;
        while (true) {
            const tok_opt = _.take_token(at, *next_expression);
            if (tok_opt == null) return false;
            const token = tok_opt.?;
            const in_front_of_params = !is_arrow && @as(usize, token.start) < anchor;
            if (!in_front_of_params) {
                if (token.kind == .Open || token.kind == .OpenBrace) {
                    depth += 1;
                } else if (token.kind == .Close || token.kind == .CloseBrace) {
                    if (depth == 0) return false;
                    depth -= 1;
                }
            } else if (token.kind != .Word && token.kind != .Star) {
                return false;
            }
            _.tokens.append(token)?;
            const next_at = _.skip_trivia(@as(usize, token.end));
            if (next_at == null) return false;
            at = next_at.?;
            const ends_head = if (is_arrow)
                token.kind == .Arrow && @as(usize, token.start) == anchor
            else
                token.kind == .Close && depth == 0;
            if (ends_head) {
                body = at;
                break;
            }
            if (is_arrow && @as(usize, token.start) > anchor) return false;
        }
        if (depth != 0 || (!is_arrow && _.text[body] != '{')) return false;

        let kept = std.array_list.Managed(bool).init(_.allocator);
        defer kept.deinit();
        kept.ensureTotalCapacity(_.tokens.items.len)?;
        let ti: usize = 0;
        while (ti < _.tokens.items.len) : (ti += 1) {
            let keep = true;
            if (_.tokens.items[ti].kind == .Comma) {
                if (ti + 1 < _.tokens.items.len) {
                    const next_tok = _.tokens.items[ti + 1];
                    const next_ch = _.text[@as(usize, next_tok.start)];
                    if ((next_tok.kind == .Close && next_ch == ')') || next_tok.kind == .CloseBrace) {
                        keep = false;
                    } else if (next_tok.kind == .Close) {
                        keep = ti > 0 && (_.tokens.items[ti - 1].kind == .Comma || _.tokens.items[ti - 1].kind == .Open);
                    }
                }
            }
            kept.append(keep)?;
        }
        const name_idx: usize = if (is_async) 1 else 0;
        const has_bare_param = is_arrow
            && name_idx < _.tokens.items.len
            && _.tokens.items[name_idx].kind == .Word
            && name_idx + 1 < _.tokens.items.len
            && _.tokens.items[name_idx + 1].kind == .Arrow;
        if (is_arrow && !has_bare_param) {
            if (name_idx >= _.tokens.items.len || _.tokens.items[name_idx].kind != .Open) {
                return false;
            }
        }
        if (has_bare_param) {
            const p_start = _.tokens.items[name_idx].start;
            const p_end = _.tokens.items[name_idx].end;
            let wrapped = std.array_list.Managed(u8).init(_.allocator);
            errdefer wrapped.deinit();
            wrapped.append('(')?;
            wrapped.appendSlice(_.text[@as(usize, p_start)..@as(usize, p_end)])?;
            wrapped.append(')')?;
            _.parts.push(p_start, p_end, move wrapped)?;
        }
        let last: usize? = null;
        let idx: usize = 0;
        while (idx < _.tokens.items.len) : (idx += 1) {
            if (!kept.items[idx]) continue;
            if (before := last) {
                const left = _.tokens.items[before];
                const right = _.tokens.items[idx];
                const has_space = needs_space_between(left.kind, right.kind, is_arrow, before);
                let gap_start = @as(usize, left.end);
                let dropped = before + 1;
                while (dropped < idx) : (dropped += 1) {
                    const drop_start = @as(usize, _.tokens.items[dropped].start);
                    const drop_end = @as(usize, _.tokens.items[dropped].end);
                    _.lay_gap(gap_start, drop_start, false)?;
                    _.leave_out(drop_start, drop_end)?;
                    gap_start = drop_end;
                }
                _.lay_gap(gap_start, @as(usize, right.start), has_space)?;
            }
            last = idx;
        }
        if (last == null) return false;
        const tail_end = @as(usize, _.tokens.items[last.?].end);
        _.lay_gap(tail_end, body, true)?;
        return true;
    }
}

fn needs_space_between(left: Kind, right: Kind, is_arrow: bool, before: usize): bool {
    if (right == .Comma || left == .Open || right == .Close) return false;
    if (left == .OpenBrace && right == .CloseBrace) return false;
    if (left == .Comma || left == .OpenBrace || right == .CloseBrace) return true;
    if (right == .Colon || left == .Dots) return false;
    if (left == .Colon || left == .Equals || left == .Arrow) return true;
    if (right == .Equals || right == .Arrow) return true;
    if (left == .Word && right == .Word) return true;
    if (left == .Word && right == .Open) return is_arrow;
    if (left == .Star && right == .Open) return true;
    if (left == .Star) return before != 0;
    return false;
}
