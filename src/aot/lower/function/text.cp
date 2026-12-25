// Source: bun-v1.5.0 src/aot/lower/function/text.rs | Eco: decouple

import ir_gen from "../../ir/generated.cp";
import ir_keys from "../../ir/keys.cp";
import text_jsx from "./text_of_jsx.cp";

pub const ModuleKind = ir_gen.ModuleKind;
pub const SourceRange = ir_gen.SourceRange;
pub const FunctionKey = ir_keys.FunctionKey;
pub const ReplacedText = text_jsx.ReplacedText;
pub const ReplacedList = text_jsx.ReplacedList;

pub const ExprId = u32;
pub const FnId = u32;
pub const StmtId = u32;
pub const Atom = u32;

pub struct RangePair { start: u32, end: u32 }
pub struct FirstByteEntry { expr: ExprId, first: u8 }
pub struct PrintedFunctionPair { written: SourceRange, printed: SourceRange }
pub struct LoaderWrittenEntry { function: FnId, range: SourceRange }

pub struct EndsOfTexts {
    starts_of_arrows_without_braces: std.array_list.Managed(u32),
    static fn init(allocator: std.mem.Allocator, hir: auto): EndsOfTexts! {
        let starts = std.array_list.Managed(u32).init(allocator);
        errdefer starts.deinit();
        for (func of hir.fns) {
            switch (func.body) { .Expr => starts.append(func.text_start)?, else => {} }
        }
        sort_unique_u32(*starts);
        return EndsOfTexts{ starts_of_arrows_without_braces: starts };
    }
    ~init() { _.starts_of_arrows_without_braces.deinit(); }
    fn contains(start: u32): bool {
        let lo: usize = 0;
        let hi: usize = _.starts_of_arrows_without_braces.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.starts_of_arrows_without_braces.items[mid];
            if (cur == start) return true;
            if (cur < start) { lo = mid + 1; } else { hi = mid; }
        }
        return false;
    }
    fn map(ranges: auto, start: u32, end: u32): u32 {
        return if (_.contains(start)) ranges.map_end(end) else ranges.map_offset(end);
    }
}

fn is_left_out_of_text(file: auto, expression: ExprId): bool {
    const may_be_left_out = switch (file.hir.exprAt(expression).kind) {
        .Call => false, .Assign => false, .Await => false, .New => false, else => true,
    };
    return may_be_left_out && file.reads_only_what_bun_run_leaves_out(expression, true);
}

fn find_operands_left_out(allocator: std.mem.Allocator, file: auto, list: ExprId): std.array_list.Managed(RangePair)! {
    const hir = file.hir;
    const decisions = file.decisions();
    let found = std.array_list.Managed(RangePair).init(allocator);
    errdefer found.deinit();
    let waiting = std.array_list.Managed(ExprId).init(allocator);
    defer waiting.deinit();
    waiting.append(list)?;
    while (waiting.items.len > 0) {
        const operand = waiting.pop().?;
        const expr = hir.exprAt(operand);
        switch (expr.kind) {
            .Binary bin => {
                if (bin.op == .Comma) {
                    waiting.append(bin.left)?;
                    waiting.append(bin.right)?;
                    continue;
                }
            }
            else => {}
        }
        const is_written_in_place = switch (decisions.decision(operand)) { .Constant => true, .Data => true, else => false };
        if (!is_written_in_place && is_left_out_of_text(file, operand)) {
            found.append(RangePair{ start: expr.pos, end: expr.end })?;
        }
    }
    return found;
}

fn push_slice_replacement(replaced: *ReplacedList, allocator: std.mem.Allocator, start: u32, end: u32, bytes: []const u8)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    errdefer buf.deinit();
    buf.appendSlice(bytes)?;
    replaced.push(start, end, move buf)?;
}

pub fn finish_function_sources(
    allocator: std.mem.Allocator,
    file: auto,
    heads_mod: auto,
    read_back_mod: auto,
    bundling_mod: auto,
): (@TypeOf(file.packed_type_ranges_type()))! {
    const hir = file.hir;
    const atoms = file.queries.files().atoms;
    const is_of_program = file.inputs.sources.kind(file.file) == .Program;
    const stands_as_written = is_of_program && hir.find_transpiled_mark(hir.text) != null;
    const written = file.values_written_in_place.take();
    const minifies = file.inputs.options.minifies_whitespace;
    let replaced = ReplacedList.init(allocator);
    defer replaced.~init();
    let values_first_in_text = std.array_list.Managed(FirstByteEntry).init(allocator);
    defer values_first_in_text.deinit();
    if (!stands_as_written) {
        for (entry of written) {
            const expression = entry.expr;
            const expr = hir.exprAt(expression);
            const start = expr.pos;
            const end = expr.end;
            if (start >= end || @as(usize, end) > hir.text.len) continue;
            const followed_by_dot = @as(usize, end) < hir.text.len && hir.text[@as(usize, end)] == '.';
            let text_buf = std.array_list.Managed(u8).init(allocator);
            errdefer text_buf.deinit();
            let valid = true;
            switch (entry.value) {
                .Number num => {
                    let printed_num = print_number(allocator, num, followed_by_dot, atoms)?;
                    defer printed_num.deinit();
                    text_buf.appendSlice(printed_num.items)?;
                }
                .String text_atom => {
                    let printed_str = print_string(allocator, atoms.bytes(text_atom))?;
                    defer printed_str.deinit();
                    text_buf.appendSlice(printed_str.items)?;
                }
                else => valid = false,
            }
            if (!valid) {
                text_buf.deinit();
                continue;
            }
            if (text_buf.items.len > 0 && (text_buf.items[0] == '(' || text_buf.items[0] == '"')) {
                values_first_in_text.append(FirstByteEntry{ expr: expression, first: text_buf.items[0] })?;
            }
            replaced.push(start, end, move text_buf)?;
        }
    }
    file.append_private_names_in_text(*replaced)?;
    const has_enum_in_function = file.enums_written_as_code.len != 0;
    file.append_enums_written_as_code(*replaced)?;
    for (item of hir.texts_written_by_loader) {
        push_slice_replacement(*replaced, allocator, item.start, item.end, atoms.bytes(item.text))?;
    }
    if (has_enum_in_function || hir.modules.len != 0) {
        add_names_of_containers(allocator, file, *replaced)?;
    }
    let written_for_jsx = text_jsx.find_text_written_for_jsx(allocator, hir, atoms, file.compiled.jsx_mode, file.compiled.jsx, file.text_mod)?;
    defer written_for_jsx.~init();
    let stretches_of_jsx = std.array_list.Managed(RangePair).init(allocator);
    defer stretches_of_jsx.deinit();
    for (*part of written_for_jsx.items.items) {
        stretches_of_jsx.append(RangePair{ start: part.start, end: part.end })?;
        let copy = std.array_list.Managed(u8).init(allocator);
        errdefer copy.deinit();
        copy.appendSlice(part.text.items)?;
        replaced.push(part.start, part.end, move copy)?;
    }
    let not_evaluated = std.array_list.Managed(RangePair).init(allocator);
    defer not_evaluated.deinit();
    let left_out = std.array_list.Managed(RangePair).init(allocator);
    defer left_out.deinit();
    if (hir.legacy_decorators) {
        for (dec_entry of hir.decorators) {
            const decorator = dec_entry.decorator;
            const name_pos = @as(usize, hir.start_of(decorator));
            const sign = @as(u32, @intCast(hir.skip_trivia_back(hir.text, name_pos))) - 1;
            const end_pos = hir.end_of_expr(decorator);
            not_evaluated.append(RangePair{ start: sign, end: end_pos })?;
            push_slice_replacement(*replaced, allocator, sign, end_pos, "")?;
        }
    }
    if (!stands_as_written) {
        let stmt_idx: u32 = 0;
        for (statement of hir.stmts) {
            const id: StmtId = stmt_idx;
            stmt_idx += 1;
            const expression: ExprId = switch (statement.kind) {
                .Expr e => e,
                else => continue,
            };
            const expr_left_out = is_left_out_of_text(file, expression);
            const is_list = switch (hir.exprAt(expression).kind) {
                .Binary bin => bin.op == .Comma,
                else => false,
            };
            if (!expr_left_out && !is_list) continue;
            const is_head_of_loop = switch (file.bound.parent_of_stmt(id)) {
                .Stmt above => switch (hir.stmtAt(above).kind) {
                    .For f => f.init == id,
                    .ForIn f => f.left == id,
                    .ForOf f => f.left == id,
                    else => false,
                },
                else => false,
            };
            if (is_head_of_loop) continue;
            if (!expr_left_out) {
                let operands = find_operands_left_out(allocator, file, expression)?;
                defer operands.deinit();
                for (op_range of operands.items) {
                    const repl_bytes: []const u8 = if (follows_keyword(hir, op_range.start)) " 0" else "0";
                    push_slice_replacement(*replaced, allocator, op_range.start, op_range.end, repl_bytes)?;
                    left_out.append(op_range)?;
                    not_evaluated.append(op_range)?;
                }
                continue;
            }
            left_out.append(RangePair{ start: statement.start, end: statement.loc.end })?;
            not_evaluated.append(RangePair{ start: statement.start, end: statement.loc.end })?;
            let in_front: StmtId? = null;
            switch (file.bound.parent_of_stmt(id)) {
                .FnBody func_id => {
                    switch (hir.fnAt(func_id).body) {
                        .Block stmts => {
                            for (it of hir.ids(stmts)) {
                                if (it == id) break;
                                if (!hir.is_erased_statement(it)) {
                                    in_front = it;
                                }
                            }
                        }
                        else => {}
                    }
                }
                else => {}
            }
            let ends_directive = false;
            if (prev := in_front) {
                const prev_stmt = hir.stmtAt(prev);
                const last = @as(usize, prev_stmt.loc.end) -% 1;
                const is_dir = switch (prev_stmt.kind) {
                    .Directive => true,
                    else => false,
                };
                if (is_dir && (last >= hir.text.len || hir.text[last] != ';')) {
                    ends_directive = true;
                }
            }
            const semi_bytes: []const u8 = if (ends_directive) ";;" else ";";
            push_slice_replacement(*replaced, allocator, statement.start, statement.loc.end, semi_bytes)?;
        }
    }
    const this_of_file: []const u8 = if (file.inputs.modules.kind(file.file) == .CommonJs && !file.compiled.analysis.has_esm_syntax)
        "exports"
    else
        "undefined";
    if (!stands_as_written) {
        for (this_expr of file.list_this_of_file(hir)) {
            const expr = hir.exprAt(this_expr);
            push_slice_replacement(*replaced, allocator, expr.pos, expr.end, this_of_file)?;
        }
    }
    const decisions = file.decisions();
    sort_dedup_first_bytes(*values_first_in_text);
    if (!stands_as_written) {
        bundling_mod.append_text_replaced_by_bundling(
            allocator, hir, file.bound, decisions, atoms, values_first_in_text.items,
            file.counts_executions(), file.may_hide_constant(hir.known_undefined()), *replaced,
        )?;
    }
    remove_parts_inside(allocator, *replaced, left_out.items)?;
    const written_end = hir.written_text_end();
    retain_before_end(*replaced, written_end);
    const reparses = file.inputs.options.reparses_function_sources;
    const printed_opt = if (is_of_program && !stands_as_written && minifies)
        print_functions_of_file(allocator, file, replaced.items.items, stretches_of_jsx.items, written)?
    else null;
    if (printed := printed_opt) {
        let functions = use_printed_functions(allocator, file, printed)?;
        defer functions.deinit();
        if (!reparses) return file.packed_type_ranges_of_text(printed.text);
        const ranges = run_layout_and_changes(
            allocator, file, hir, *replaced, is_of_program && !stands_as_written,
            written_end, reparses, stretches_of_jsx.items, not_evaluated.items, heads_mod, read_back_mod,
        )?;
        if (changes := ranges.changes) {
            read_back_printed_functions(file, ranges.ranges, printed, functions.items, stretches_of_jsx.items, changes, read_back_mod);
        }
        return file.packed_type_ranges_of_text(printed.text);
    }
    const layout = run_layout_and_changes(
        allocator, file, hir, *replaced, is_of_program && !stands_as_written,
        written_end, reparses, stretches_of_jsx.items, not_evaluated.items, heads_mod, read_back_mod,
    )?;
    if (!layout.ranges.is_empty() || reparses) {
        let texts = std.array_list.Managed(RangePair).init(allocator);
        defer texts.deinit();
        let ends = EndsOfTexts.init(allocator, hir)?;
        defer ends.~init();
        let loader_entries = std.array_list.Managed(LoaderWrittenEntry).init(allocator);
        defer loader_entries.deinit();
        if (file.inputs.options.embeds_function_source) {
            for (lw of hir.functions_written_by_loader) {
                const text_item = hir.texts_written_by_loader[@as(usize, lw.text)];
                const start = if (text_item.start < text_item.end)
                    layout.ranges.map_start(text_item.start)
                else
                    layout.ranges.map_end(text_item.end) - @as(u32, @intCast(atoms.bytes(text_item.text).len));
                loader_entries.append(LoaderWrittenEntry{
                    function: lw.function,
                    range: SourceRange{ start: start + lw.start_in_text, end: start + lw.end_in_text },
                })?;
            }
        }
        file.map_function_source_ranges(loader_entries.items, layout.ranges, ends, *texts)?;
        if (changes := layout.changes) {
            reparse_function_sources(file, layout.ranges, texts.items, changes, read_back_mod);
        }
    }
    return layout.ranges.pack();
}

fn run_layout_and_changes(
    allocator: std.mem.Allocator, file: auto, hir: auto, replaced: *ReplacedList,
    is_printed_by_bun: bool, written_end: u32, reparses: bool,
    stretches_of_jsx: []const RangePair, not_evaluated: []const RangePair,
    heads_mod: auto, read_back_mod: auto,
): (@TypeOf(file.layout_result_type()))! {
    const lays_heads = file.inputs.options.embeds_function_source && is_printed_by_bun;
    return file.find_type_ranges_beside_what_is_laid(
        allocator, hir, replaced, lays_heads, written_end, reparses,
        stretches_of_jsx, not_evaluated, heads_mod, read_back_mod,
    );
}

fn use_printed_functions(allocator: std.mem.Allocator, file: auto, printed: auto): std.array_list.Managed(PrintedFunctionPair)! {
    let functions = std.array_list.Managed(PrintedFunctionPair).init(allocator);
    errdefer functions.deinit();
    file.collect_printed_function_ranges(printed, *functions)?;
    return functions;
}

fn print_functions_of_file(
    allocator: std.mem.Allocator, file: auto, replaced: []const ReplacedText,
    stretches_of_jsx: []const RangePair, enum_member_values: auto,
): (@TypeOf(file.print_functions_return_type()))?! {
    const hir = file.hir;
    if (!file.inputs.options.embeds_function_source || hir.decorators.len != 0 || hir.copied_factories.len != 0
        || hir.known_evaluations.len != 0 || hir.texts_written_by_loader.len != 0 || hir.functions_written_by_loader.len != 0)
    {
        return null;
    }
    let texts = std.array_list.Managed(SourceRange).init(allocator);
    defer texts.deinit();
    file.collect_nonempty_function_source_ranges(*texts)?;
    if (texts.items.len == 0) return null;
    let starts = std.array_list.Managed(u32).init(allocator);
    defer starts.deinit();
    for (t of texts.items) starts.append(t.start)?;
    sort_u32_slice(starts.items);
    let filtered = std.array_list.Managed(usize).init(allocator);
    defer filtered.deinit();
    let idx: usize = 0;
    for (part of replaced) {
        if (!is_printed_anyway(part, stretches_of_jsx)) filtered.append(idx)?;
        idx += 1;
    }
    const printed = file.print_functions(starts.items, replaced, filtered.items, enum_member_values);
    for (t of texts.items) { if (printed.find(t) == null) return null; }
    return printed;
}

fn is_printed_anyway(part: ReplacedText, stretches_of_jsx: []const RangePair): bool {
    if (part.start == part.end) {
        const b = part.text.items;
        if (std.mem.eql(u8, b, ";") || std.mem.eql(u8, b, ";;") || std.mem.eql(u8, b, "(") || std.mem.eql(u8, b, ")") || std.mem.eql(u8, b, " ")) return true;
    }
    for (jsx_range of stretches_of_jsx) {
        if (jsx_range.start == part.start && jsx_range.end == part.end) return true;
    }
    return false;
}

fn read_back_printed_functions(
    file: auto, ranges: auto, printed: auto, functions: []const PrintedFunctionPair,
    stretches_of_jsx: []const RangePair, changes: auto, read_back_mod: auto,
) {
    const atoms = file.queries.files().atoms;
    const path = file.inputs.sources.diagnostic_path(file.file);
    const diff_opt = read_back_mod.find_difference_in_printed_functions(
        file.hir, atoms, ranges, printed, functions, stretches_of_jsx, changes, path, *file.function_sources_reparsed,
    );
    if (difference := diff_opt) file.report_reparse_mismatch(difference.start, difference.end, difference.message);
}

fn reparse_function_sources(file: auto, ranges: auto, texts: []const RangePair, changes: auto, read_back_mod: auto) {
    const atoms = file.queries.files().atoms;
    const path = file.inputs.sources.diagnostic_path(file.file);
    const diff_opt = read_back_mod.find_difference_in_kept_texts(
        file.hir, atoms, ranges, texts, changes, path, *file.function_sources_reparsed,
    );
    if (difference := diff_opt) file.report_reparse_mismatch(difference.start, difference.end, difference.message);
}

fn add_names_of_containers(allocator: std.mem.Allocator, file: auto, replaced: *ReplacedList)! {
    const hir = file.hir;
    const bound = file.bound;
    const atoms = file.queries.files().atoms;
    let index: u32 = 0;
    for (expression of hir.exprs) {
        const identifier: ExprId = index;
        index += 1;
        const name: Atom = switch (expression.kind) {
            .Ident n => n,
            else => continue,
        };
        const container_opt = file.find_member_container(identifier);
        if (container_opt == null) continue;
        const container_bytes = atoms.bytes(bound.symbol(container_opt.?).name);
        const name_bytes = atoms.bytes(name);
        const is_shorthand = switch (bound.parent_of_expr(identifier)) {
            .Prop property => hir.propAt(property).kind == .Shorthand,
            else => false,
        };
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        if (is_shorthand) {
            buf.appendSlice(name_bytes)?;
            buf.appendSlice(": ")?;
            buf.appendSlice(container_bytes)?;
            buf.append('.')?;
            buf.appendSlice(name_bytes)?;
        } else {
            buf.appendSlice(container_bytes)?;
            buf.append('.')?;
            buf.appendSlice(name_bytes)?;
        }
        replaced.push(expression.pos, expression.end, move buf)?;
    }
}

fn remove_parts_inside(
    allocator: std.mem.Allocator,
    replaced: *ReplacedList,
    left_out_in: []const RangePair,
)! {
    let left_out = std.array_list.Managed(RangePair).init(allocator);
    defer left_out.deinit();
    left_out.appendSlice(left_out_in)?;
    sort_left_out(left_out.items);
    let outermost = std.array_list.Managed(RangePair).init(allocator);
    defer outermost.deinit();
    outermost.ensureTotalCapacity(left_out.items.len)?;
    for (range of left_out.items) {
        if (outermost.items.len == 0 || outermost.items[outermost.items.len - 1].end < range.end) {
            outermost.append(range)?;
        }
    }
    let write_idx: usize = 0;
    let read_idx: usize = 0;
    while (read_idx < replaced.items.items.len) : (read_idx += 1) {
        const part = replaced.items.items[read_idx];
        let keep = true;
        const next = partition_point_ranges(outermost.items, part.start);
        if (next > 0) {
            const outer = outermost.items[next - 1];
            const is_written_for_stretch = part.start == outer.start && part.end == outer.end;
            const stands_behind = part.start >= outer.end && !std.mem.eql(u8, part.text.items, ")");
            keep = is_written_for_stretch || stands_behind || part.end > outer.end;
        }
        if (keep) {
            if (write_idx != read_idx) {
                replaced.items.items[write_idx] = part;
            }
            write_idx += 1;
        } else {
            replaced.items.items[read_idx].~init();
        }
    }
    replaced.items.items.len = write_idx;
}

fn retain_before_end(replaced: *ReplacedList, written_end: u32) {
    let w: usize = 0;
    let r: usize = 0;
    while (r < replaced.items.items.len) : (r += 1) {
        if (replaced.items.items[r].start <= written_end) {
            if (w != r) replaced.items.items[w] = replaced.items.items[r];
            w += 1;
        } else {
            replaced.items.items[r].~init();
        }
    }
    replaced.items.items.len = w;
}

pub fn follows_keyword(hir: auto, start: u32): bool {
    const prev = @as(usize, start) -% 1;
    return prev < hir.text.len && hir.text[prev] >= 'a' && hir.text[prev] <= 'z';
}

pub fn print_number(allocator: std.mem.Allocator, number: f64, is_followed_by_dot: bool, atoms: auto): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (std.math.isNan(number)) { out.appendSlice("(0/0)")?; return out; }
    const finite = std.math.isFinite(number);
    const neg = std.math.signbit(number);
    let digits = std.array_list.Managed(u8).init(allocator);
    defer digits.deinit();
    if (finite) { atoms.write_number_to_string(@abs(number), *digits)?; } else { digits.appendSlice("1/0")?; }
    if (neg) {
        out.appendSlice("(-")?; out.appendSlice(digits.items)?; out.append(')')?;
    } else if (!finite) {
        out.append('(')?; out.appendSlice(digits.items)?; out.append(')')?;
    } else if (is_followed_by_dot) {
        out.appendSlice(digits.items)?; out.append(' ')?;
    } else {
        out.appendSlice(digits.items)?;
    }
    return out;
}

pub fn print_string(allocator: std.mem.Allocator, text: []const u8): std.array_list.Managed(u8)! {
    let printed = std.array_list.Managed(u8).init(allocator);
    errdefer printed.deinit();
    printed.append('"')?;
    let i: usize = 0;
    while (i < text.len) {
        const b0 = text[i];
        if (b0 < 0x80) {
            write_utf16_unit(*printed, @as(u16, b0))?;
            i += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(b0) catch 1;
        if (i + seq_len <= text.len) {
            const cp = std.unicode.utf8Decode(text[i..i + seq_len]) catch {
                write_utf16_unit(*printed, @as(u16, b0))?;
                i += 1;
                continue;
            };
            if (cp <= 0xFFFF) {
                write_utf16_unit(*printed, @as(u16, @intCast(cp)))?;
            } else {
                const adj = cp - 0x10000;
                write_utf16_unit(*printed, @as(u16, @intCast(0xD800 + (adj >> 10))))?;
                write_utf16_unit(*printed, @as(u16, @intCast(0xDC00 + (adj & 0x3FF))))?;
            }
            i += seq_len;
        } else {
            write_utf16_unit(*printed, @as(u16, b0))?;
            i += 1;
        }
    }
    printed.append('"')?;
    return printed;
}

fn write_utf16_unit(out: *std.array_list.Managed(u8), unit: u16)! {
    if (unit == 0x22 || unit == 0x5C) {
        out.append('\\')?;
        out.append(@as(u8, @intCast(unit)))?;
    } else if (unit >= 0x20 && unit <= 0x7E) {
        out.append(@as(u8, @intCast(unit)))?;
    } else {
        const hex = "0123456789ABCDEF";
        const esc: [6]u8 = [ '\\', 'u', hex[@as(usize, (unit >> 12) & 0xF)], hex[@as(usize, (unit >> 8) & 0xF)], hex[@as(usize, (unit >> 4) & 0xF)], hex[@as(usize, unit & 0xF)] ];
        out.appendSlice(&esc)?;
    }
}

fn sort_u32_slice(items: []u32) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1] > key) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
fn sort_unique_u32(list: *std.array_list.Managed(u32)) {
    sort_u32_slice(list.items);
    if (list.items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) { if (list.items[r] != list.items[w - 1]) { list.items[w] = list.items[r]; w += 1; } }
    list.items.len = w;
}
fn sort_left_out(items: []RangePair) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && (items[j - 1].start > key.start || (items[j - 1].start == key.start && items[j - 1].end < key.end))) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
fn sort_dedup_first_bytes(list: *std.array_list.Managed(FirstByteEntry)) {
    let i: usize = 1;
    while (i < list.items.len) : (i += 1) {
        const key = list.items[i];
        let j = i;
        while (j > 0 && (list.items[j - 1].expr > key.expr || (list.items[j - 1].expr == key.expr && list.items[j - 1].first > key.first))) : (j -= 1) list.items[j] = list.items[j - 1];
        list.items[j] = key;
    }
    if (list.items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (list.items[r].expr != list.items[w - 1].expr || list.items[r].first != list.items[w - 1].first) { list.items[w] = list.items[r]; w += 1; }
    }
    list.items.len = w;
}
fn partition_point_ranges(items: []const RangePair, start: u32): usize {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) { const mid = lo + (hi - lo) / 2; if (items[mid].start <= start) { lo = mid + 1; } else { hi = mid; } }
    return lo;
}
