// Source: bun-v1.5.0 src/aot/lower/quoted_source/functions.rs | Eco: decouple

import ir_generated from "../../ir/generated.cp";

pub const SourceRange = ir_generated.SourceRange;

pub const Atom = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const PatId = u32;
pub const PropId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const VarDeclId = u32;

pub const ATOM_NONE: Atom = std.math.maxInt(u32);
pub const EXPR_NONE: ExprId = std.math.maxInt(u32);
pub const STMT_NONE: StmtId = std.math.maxInt(u32);

pub struct PrintedFunction {
    start_in_file: u32,
    start: u32,
    end: u32,
}

pub struct ByteRange {
    start: u32,
    end: u32,
}

pub struct ReplacedTextSlice {
    start: u32,
    end: u32,
    text: []const u8,
}

pub struct MemberInitFound {
    symbol: SymbolId,
    member: ExprId,
}

/// What `toString()` returns for the functions and classes of a file: the text that Bun prints for them.
pub struct PrintedFunctions {
    text: std.array_list.Managed(u8),
    functions: std.array_list.Managed(PrintedFunction),
    /// Where the file has code that does nothing, which is not printed.
    left_out: std.array_list.Managed(ByteRange),
    /// Where the file has statements that are printed inside braces that it lacks.
    put_in_braces: std.array_list.Managed(ByteRange),

    static fn init(allocator: std.mem.Allocator): PrintedFunctions {
        return PrintedFunctions{
            text: std.array_list.Managed(u8).init(allocator),
            functions: std.array_list.Managed(PrintedFunction).init(allocator),
            left_out: std.array_list.Managed(ByteRange).init(allocator),
            put_in_braces: std.array_list.Managed(ByteRange).init(allocator),
        };
    }

    ~init() {
        _.text.deinit();
        _.functions.deinit();
        _.left_out.deinit();
        _.put_in_braces.deinit();
    }

    /// Finds where the function that is written at `written` in the file is printed.
    fn find(written: SourceRange): SourceRange? {
        if (written.start >= written.end) return null;
        const idx_opt = binary_search_printed_function(_.functions.items, written.start);
        if (idx_opt == null) return null;
        const func = _.functions.items[idx_opt.?];
        return SourceRange{ start: func.start, end: func.end };
    }
}

/// The state of a printer that prints whole functions.
pub struct WholeFunctions {
    printed: std.array_list.Managed(PrintedFunction),
    functions_around: usize,
    is_in_async_generator: bool,
    end_of_statement: usize,
    left_out: std.array_list.Managed(ByteRange),
    put_in_braces: std.array_list.Managed(ByteRange),
    /// Sorted by their starts.
    replaced: []const ReplacedTextSlice,
    replaced_count: usize,
    enum_member_values: std.AutoHashMap(ExprId, u64),

    static fn init(allocator: std.mem.Allocator): WholeFunctions {
        let empty_replaced: [0]ReplacedTextSlice = undefined;
        return WholeFunctions{
            printed: std.array_list.Managed(PrintedFunction).init(allocator),
            functions_around: 0,
            is_in_async_generator: false,
            end_of_statement: 0,
            left_out: std.array_list.Managed(ByteRange).init(allocator),
            put_in_braces: std.array_list.Managed(ByteRange).init(allocator),
            replaced: empty_replaced[0..0],
            replaced_count: 0,
            enum_member_values: std.AutoHashMap(ExprId, u64).init(allocator),
        };
    }

    ~init() {
        _.printed.deinit();
        _.left_out.deinit();
        _.put_in_braces.deinit();
        _.enum_member_values.deinit();
    }
}

pub struct OpenFunction {
    start_in_file: u32,
    start: usize,
    gaps: u32,
    replaced_count: usize,
    printed_count: usize,
}

pub enum StatementList {
    Block,
    Case,
    FunctionBody,
}

fn binary_search_printed_function(items: []const PrintedFunction, target_start: u32): usize? {
    let low: usize = 0;
    let high: usize = items.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const cur = items[mid].start_in_file;
        if (cur == target_start) return mid;
        if (cur < target_start) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return null;
}

fn binary_search_replaced(replaced: []const ReplacedTextSlice, start: u32, end: u32): usize? {
    let low: usize = 0;
    let high: usize = replaced.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const part = replaced[mid];
        if (part.start == start && part.end == end) return mid;
        if (part.start < start || (part.start == start && part.end < end)) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return null;
}

fn partition_point_replaced_start(replaced: []const ReplacedTextSlice, limit: u32): usize {
    let low: usize = 0;
    let high: usize = replaced.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        if (replaced[mid].start < limit) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

fn partition_point_u32(values: []const u32, limit: u32): usize {
    let low: usize = 0;
    let high: usize = values.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        if (values[mid] < limit) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

fn is_ascii_whitespace(byte: u8): bool {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r' || byte == 0x0C;
}

fn trim_ascii_start(bytes: []const u8): []const u8 {
    let idx: usize = 0;
    while (idx < bytes.len && is_ascii_whitespace(bytes[idx])) : (idx += 1) {}
    return bytes[idx..];
}

fn is_all_ascii_digits(bytes: []const u8): bool {
    for (byte of bytes) {
        if (byte < '0' || byte > '9') return false;
    }
    return true;
}

fn sort_printed_functions_by_start(items: []PrintedFunction) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key_item = items[i];
        let j = i;
        while (j > 0 && items[j - 1].start_in_file > key_item.start_in_file) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key_item;
    }
}

pub fn find_replaced_text(printer: auto, start: u32, end: u32): ([]const u8)? {
    const replaced = printer.whole.replaced;
    const found_opt = binary_search_replaced(replaced, start, end);
    if (found_opt == null) return null;
    const part = replaced[found_opt.?];
    printer.whole.replaced_count += 1;
    return part.text;
}

pub fn is_left_out(printer: auto, start: u32, end: u32): bool {
    const replaced = printer.whole.replaced;
    const found_opt = binary_search_replaced(replaced, start, end);
    if (found_opt == null) return false;
    return replaced[found_opt.?].text.len == 0;
}

pub fn skip_replaced_texts(printer: auto, start: u32, end: u32) {
    const replaced = printer.whole.replaced;
    let idx = partition_point_replaced_start(replaced, start);
    while (idx < replaced.len && replaced[idx].start < end) : (idx += 1) {
        if (replaced[idx].end <= end) printer.whole.replaced_count += 1;
    }
}

/// For an expression that Bun prints as a constant.
pub fn skip_replaced_texts_of(printer: auto, expression: ExprId, mods: auto) {
    if (printer.whole.replaced.len > 0) {
        const hir = printer.file.hir;
        skip_replaced_texts(
            printer,
            mods.hir.start_of(hir, expression),
            mods.hir.end_of_expr(hir, expression),
        );
    }
}

/// For an expression that Bun prints as one of its operands. Returns true if the operand would be a reference there.
pub fn skip_replaced_texts_beside(printer: auto, operand: ExprId, expression: ExprId, mods: auto): bool {
    if (printer.whole.replaced.len == 0) return false;
    const hir = printer.file.hir;
    const operand_start = mods.hir.start_of(hir, operand);
    const operand_end = mods.hir.end_of_expr(hir, operand);
    const expr_start = mods.hir.start_of(hir, expression);
    const expr_end = mods.hir.end_of_expr(hir, expression);

    const replaced = printer.whole.replaced;
    const behind = partition_point_replaced_start(replaced, operand_start);
    skip_replaced_texts(printer, expr_start, operand_start);
    skip_replaced_texts(printer, operand_end, expr_end);

    let idx = behind;
    while (idx > 0) {
        idx -= 1;
        const part = replaced[idx];
        if (part.start < expr_start) break;
        if (part.end == operand_start && std.mem.eql(u8, part.text, "0, ")) return true;
    }
    return false;
}

pub fn reference_as_value(printer: auto, reference: ExprId)! {
    printer.text.appendSlice("(0,")?;
    printer.expression_comma_default(reference)?;
    printer.text.append(')')?;
}

/// Finds what Bun leaves of a branch that never runs: the declaration of its variables.
pub fn find_rest_of_dead_branch(printer: auto, branch: StmtId): ([]const u8)? {
    const hir = printer.file.hir;
    const stmt = hir.stmtAt(branch);
    const end = stmt.loc.end - 1;
    let start = stmt.start;
    switch (stmt.kind) { .Block => start = stmt.start + 1, else => {} }
    if (!is_left_out(printer, start, end)) return null;
    skip_replaced_texts(printer, start, end);
    const replaced = printer.whole.replaced;
    if (found := binary_search_replaced(replaced, start, start)) return replaced[found].text;
    return "";
}

pub fn open_function(printer: auto, start_in_file: u32): OpenFunction {
    printer.whole.functions_around += 1;
    return OpenFunction{
        start_in_file: start_in_file,
        start: printer.text.items.len,
        gaps: printer.gaps,
        replaced_count: printer.whole.replaced_count,
        printed_count: printer.whole.printed.items.len,
    };
}

/// A function inside another keeps its text as written if the outer one does, so the executable holds the text once.
pub fn close_function(printer: auto, open: OpenFunction, end_in_file: u32?)! {
    printer.whole.functions_around -= 1;
    // The space in front of the function's first word was printed with that word.
    const is_behind_space = open.start < printer.text.items.len && printer.text.items[open.start] == ' ';
    const space_offset: u32 = if (is_behind_space) 1 else 0;
    printer.whole.printed.append(PrintedFunction{
        start_in_file: open.start_in_file,
        start: @as(u32, @intCast(open.start)) + space_offset,
        end: @intCast(printer.text.items.len),
    })?;
    if (printer.whole.functions_around > 0) return;
    let is_printed = false;
    if (end := end_in_file) {
        const replaced = printer.whole.replaced;
        const first = partition_point_replaced_start(replaced, open.start_in_file);
        const count = partition_point_replaced_start(replaced[first..], end);
        is_printed = printer.gaps == open.gaps && (printer.whole.replaced_count - open.replaced_count) == count;
    }
    if (!is_printed) printer.whole.printed.shrinkRetainingCapacity(open.printed_count);
}

pub fn end_of_statement(printer: auto)! {
    printer.text.append(';')?;
    printer.whole.end_of_statement = printer.text.items.len;
}

/// Bun leaves out the last semicolon before a brace.
pub fn closing_brace(printer: auto)! {
    const end = printer.whole.end_of_statement;
    printer.whole.end_of_statement = 0;
    if (printer.text.items.len == end && printer.text.items.len > 0) * = printer.text.pop();
    printer.text.append('}')?;
}

pub fn print_name(printer: auto, name: Atom, mods: auto)! {
    printer.space_before_name()?;
    const written = mods.test_runner_names.written_name_of_local(printer.file.queries.atom_bytes(name));
    mods.quoted_source.append_printed_name(written, &printer.text)?;
}

pub fn is_printed_statement(printer: auto, statement: StmtId): bool {
    const hir = printer.file.hir;
    switch (hir.stmtAt(statement).kind) { .Empty => return false, else => return !hir.is_erased_statement(statement), }
}

/// The parser splits `a(), b();` into two statements.
pub fn find_comma_operand(printer: auto, before: StmtId, statement: StmtId, mods: auto): ExprId? {
    const hir = printer.file.hir;
    let first: ExprId = EXPR_NONE;
    switch (hir.stmtAt(before).kind) { .Expr e => first = e, else => return null, }
    let second: ExprId = EXPR_NONE;
    switch (hir.stmtAt(statement).kind) { .Expr e => second = e, else => return null, }
    const end_pos: usize = @intCast(mods.hir.end_of_expr(hir, first));
    const start_pos: usize = @intCast(mods.hir.start_of(hir, second));
    if (end_pos > start_pos || start_pos > hir.text.len) return null;
    const trimmed = trim_ascii_start(hir.text[end_pos..start_pos]);
    if (trimmed.len > 0 && trimmed[0] == ',') return second;
    return null;
}

pub fn print_statements(allocator: std.mem.Allocator, printer: auto, stmts_list: auto, list_kind: StatementList, mods: auto)! {
    let before: StmtId? = null;
    let ends_with_expression = false;
    let iter = printer.file.hir.ids(stmts_list);
    while (stmt_id := iter.next()) {
        const is_printed_before = list_kind == StatementList.Block && find_block_function(printer, stmt_id) != null;
        if (!is_printed_statement(printer, stmt_id) || is_printed_before) continue;
        let operand: ExprId? = null;
        if (prev := before) operand = find_comma_operand(printer, prev, stmt_id, mods);
        before = stmt_id;
        if (operand != null && ends_with_expression && !does_nothing(printer, operand.?)) {
            if (printer.text.items.len > 0) * = printer.text.pop();
            printer.text.append(',')?;
            print_lowest(printer, operand.?)?;
            end_of_statement(printer)?;
        } else {
            const start_len = printer.text.items.len;
            print_statement(allocator, printer, stmt_id, mods)?;
            let is_expression = false;
            switch (printer.file.hir.stmtAt(stmt_id).kind) { .Expr => is_expression = true, else => {} }
            const prints_nothing = printer.text.items.len == start_len;
            if (prints_nothing) {
                ends_with_expression = ends_with_expression && operand != null;
            } else {
                ends_with_expression = is_expression;
            }
        }
    }
}

/// Bun leaves out an operand like this where nothing uses its value.
pub fn does_nothing(printer: auto, expression: ExprId): bool {
    const hir = printer.file.hir;
    const expr = printer.file.skip_to_written_expression(expression);
    if (printer.constant_of(expr) != null || printer.whole.enum_member_values.contains(expr)) return true;
    switch (hir.exprAt(expr).kind) {
        .This, .Regex, .Fn => return true,
        .Ident => {
            if (binding := printer.file.bound.static_binding(expr)) {
                switch (binding) { .Symbol => return true, else => return false, }
            }
            return false;
        }
        .Binary bin => {
            if (bin.op == .Comma) return does_nothing(printer, bin.left) && does_nothing(printer, bin.right);
            if (printed_op := printer.find_printed_operand(bin.op, bin.left)) {
                switch (printed_op) { .Left => return true, else => return false, }
            }
            return false;
        }
        else => return false,
    }
}

pub fn leave_out(printer: auto, expression: ExprId, mods: auto)! {
    const hir = printer.file.hir;
    printer.whole.left_out.append(ByteRange{ start: mods.hir.start_of(hir, expression), end: mods.hir.end_of_expr(hir, expression) })?;
}

/// Prints the operands of commas that do something.
pub fn unused_operands(allocator: std.mem.Allocator, printer: auto, list: ExprId, level: auto, mods: auto)! {
    const hir = printer.file.hir;
    let operands = std.array_list.Managed(ExprId).init(allocator);
    defer operands.deinit();

    let first = list;
    while (true) {
        switch (hir.exprAt(first).kind) {
            .Binary bin => {
                if (bin.op != .Comma) break;
                operands.append(bin.right)?;
                first = printer.file.skip_to_written_expression(bin.left);
            }
            else => break,
        }
    }
    operands.append(first)?;

    // Reverse in-place
    let lo: usize = 0;
    let hi = operands.items.len;
    while (lo + 1 < hi) {
        hi -= 1;
        const tmp = operands.items[lo];
        operands.items[lo] = operands.items[hi];
        operands.items[hi] = tmp;
        lo += 1;
    }

    let printed = std.array_list.Managed(ExprId).init(allocator);
    defer printed.deinit();
    for (op_expr of operands.items) {
        if (does_nothing(printer, op_expr)) {
            leave_out(printer, op_expr, mods)?;
            skip_replaced_texts_of(printer, op_expr, mods);
        } else {
            printed.append(op_expr)?;
        }
    }

    if (printed.items.len == 0) {
        printer.number(0.0, level)?;
        return;
    }
    if (printed.items.len == 1) {
        unused_expression(allocator, printer, printed.items[0], level, mods)?;
        return;
    }

    const wraps = level.ge_comma();
    if (wraps) printer.text.append('(')?;
    let idx: usize = 0;
    for (op_expr of printed.items) {
        comma_between(printer, idx)?;
        unused_expression(allocator, printer, op_expr, level.comma(), mods)?;
        idx += 1;
    }
    if (wraps) printer.text.append(')')?;
}

pub fn unused_expression(allocator: std.mem.Allocator, printer: auto, expression: ExprId, level: auto, mods: auto)! {
    const hir = printer.file.hir;
    const written = printer.file.skip_to_written_expression(expression);
    let test_expr: ExprId = EXPR_NONE;
    let branches_id: u32 = 0;
    switch (hir.exprAt(written).kind) {
        .Cond cond => {
            test_expr = simplify_test(printer, cond.test_expr, mods);
            branches_id = cond.branches;
        }
        .Unary unary => {
            if (unary.op == .Void || unary.op == .Not) {
                unused_expression(allocator, printer, unary.operand, level, mods)?;
                return;
            }
            printer.expression_default(expression, level)?;
            return;
        }
        .Binary bin => {
            if (bin.op == .Comma) {
                unused_operands(allocator, printer, written, level, mods)?;
                return;
            }
            printer.expression_default(expression, level)?;
            return;
        }
        else => {
            printer.expression_default(expression, level)?;
            return;
        }
    }

    const branches = hir.branches(branches_id);
    const yes_idle = does_nothing(printer, branches.yes);
    const no_idle = does_nothing(printer, branches.no);
    if (yes_idle == no_idle) {
        printer.expression_default(expression, level)?;
        return;
    }

    const own = if (yes_idle) level.logical_or() else level.logical_and();
    const sign: []const u8 = if (yes_idle) "||" else "&&";
    const operand = if (yes_idle) branches.no else branches.yes;
    const left_out_expr = if (yes_idle) branches.yes else branches.no;

    leave_out(printer, left_out_expr, mods)?;
    if (level.ge(own)) printer.text.append('(')?;
    printer.expression_default(test_expr, own.below())?;
    printer.few_characters(sign)?;
    unused_expression(allocator, printer, operand, own, mods)?;
    if (level.ge(own)) printer.text.append(')')?;
}

pub fn is_undefined(printer: auto, expression: ExprId): bool {
    const expr = printer.file.skip_to_written_expression(expression);
    if (c := printer.constant_of(expr)) return c == .Undefined;
    return false;
}

pub fn find_block_function(printer: auto, statement: StmtId): FnId? {
    const hir = printer.file.hir;
    switch (hir.stmtAt(statement).kind) {
        .Fn func => {
            if (!is_printed_statement(printer, statement)) return null;
            const flags = hir.fnAt(func).flags;
            if (!flags.isAsync() && !flags.isGenerator()) return func;
            return null;
        }
        else => return null,
    }
}

/// Bun prints a function that a block declares as `let name = function() {}` at the start of the block.
pub fn block_functions(allocator: std.mem.Allocator, printer: auto, stmts_list: auto, mods: auto)! {
    const hir = printer.file.hir;
    let count: usize = 0;
    let iter = hir.ids(stmts_list);
    while (statement := iter.next()) {
        const func_opt = find_block_function(printer, statement);
        if (func_opt == null) continue;
        const func = func_opt.?;
        if (!hir.fnAt(func).is_strict()) printer.gaps += 1;
        if (count == 0) {
            printer.word("let")?;
        } else {
            printer.text.append(',')?;
        }
        print_name(printer, hir.fnAt(func).name, mods)?;
        printer.text.append('=')?;
        print_function(allocator, printer, func, false, printer.default_around(), mods)?;
        count += 1;
    }
    if (count > 0) end_of_statement(printer)?;
}

pub fn print_block(allocator: std.mem.Allocator, printer: auto, stmts_list: auto, mods: auto)! {
    print_braces(allocator, printer, stmts_list, StatementList.Block, mods)?;
}

pub fn print_braces(allocator: std.mem.Allocator, printer: auto, stmts_list: auto, list_kind: StatementList, mods: auto)! {
    printer.text.append('{')?;
    if (list_kind == StatementList.Block) block_functions(allocator, printer, stmts_list, mods)?;
    print_statements(allocator, printer, stmts_list, list_kind, mods)?;
    closing_brace(printer)?;
}

pub fn block_of_statement(allocator: std.mem.Allocator, printer: auto, statement: StmtId, mods: auto)! {
    switch (printer.file.hir.stmtAt(statement).kind) {
        .Block stmts_list => print_block(allocator, printer, stmts_list, mods)?,
        else => printer.gaps += 1,
    }
}

/// The statement under an `if`, a loop or a label.
pub fn print_body(allocator: std.mem.Allocator, printer: auto, statement: StmtId, mods: auto)! {
    const start_len = printer.text.items.len;
    print_statement(allocator, printer, statement, mods)?;
    if (printer.text.items.len == start_len) {
        printer.text.append(';')?;
    }
}

pub fn print_lowest(printer: auto, expression: ExprId)! {
    printer.expression_lowest_default(expression)?;
}

fn check_truthy_constant(printer: auto, operand: ExprId, mods: auto): bool? {
    const c_opt = printer.constant_of(printer.file.skip_type_syntax(operand));
    if (c_opt == null) return null;
    return mods.quoted_source.is_truthy(c_opt.?, printer.file.queries);
}

/// Bun prints `while (!!a)` as `while (a)`.
pub fn simplify_test(printer: auto, initial_test: ExprId, mods: auto): ExprId {
    const hir = printer.file.hir;
    let cur = initial_test;
    while (true) {
        cur = printer.file.skip_to_written_expression(cur);
        switch (hir.exprAt(cur).kind) {
            .Unary unary => {
                if (unary.op != .Not) return cur;
                const inner = printer.file.skip_to_written_expression(unary.operand);
                switch (hir.exprAt(inner).kind) {
                    .Unary inner_unary => {
                        if (inner_unary.op == .Not) {
                            cur = inner_unary.operand;
                            continue;
                        }
                        return cur;
                    }
                    else => return cur,
                }
            }
            .Binary bin => {
                if (bin.op == .And) {
                    const truthy = check_truthy_constant(printer, bin.right, mods);
                    if (truthy != null && truthy.?) {
                        cur = bin.left;
                        continue;
                    }
                } else if (bin.op == .Or) {
                    const truthy = check_truthy_constant(printer, bin.right, mods);
                    if (truthy != null && !truthy.?) {
                        cur = bin.left;
                        continue;
                    }
                }
                return cur;
            }
            else => return cur,
        }
    }
}

pub fn print_head(printer: auto, word_bytes: []const u8, expression: ExprId)! {
    printer.word(word_bytes)?;
    printer.text.append('(')?;
    print_lowest(printer, expression)?;
    printer.text.append(')')?;
}

pub fn print_test(printer: auto, word_bytes: []const u8, test_expr: ExprId, mods: auto)! {
    print_head(printer, word_bytes, simplify_test(printer, test_expr, mods))?;
}

pub fn print_declaration(printer: auto, decl_id: VarDeclId, forbids_in: bool)! {
    const decl = printer.file.hir.varDeclAt(decl_id);
    printer.pattern(decl.pat)?;
    if (decl.init != EXPR_NONE) {
        printer.text.append('=')?;
        printer.expression_comma_forbidding_in(decl.init, forbids_in)?;
    }
}

pub fn print_declarations(allocator: std.mem.Allocator, printer: auto, statement: StmtId, forbids_in: bool)! {
    const hir = printer.file.hir;
    let decl_range = hir.emptyVarDeclRange();
    switch (hir.stmtAt(statement).kind) { .Var r => decl_range = r, else => unreachable, }
    let decls = std.array_list.Managed(VarDeclId).init(allocator);
    defer decls.deinit();
    let d_id = decl_range.start;
    while (d_id < decl_range.end) : (d_id += 1) {
        decls.append(d_id)?;
    }

    let index: usize = 0;
    while (index < decls.items.len) {
        const decl_id = decls.items[index];
        if (index > 0) {
            printer.text.append(',')?;
        } else {
            switch (hir.varDeclAt(decl_id).kind) {
                .Var => printer.word("var")?,
                .Let => printer.word("let")?,
                .Const => printer.word("const")?,
                .Using => printer.word("using")?,
                .AwaitUsing => printer.word("await using")?,
            }
        }
        const count = count_destructured_members(printer, decls.items[index..]);
        if (count > 1) {
            destructured_members(printer, decls.items[index..index + count])?;
            index += count;
        } else {
            print_declaration(printer, decl_id, forbids_in)?;
            index += 1;
        }
    }
}

/// `name = object.member`
pub fn find_member_initializer(printer: auto, decl_id: VarDeclId): MemberInitFound? {
    const hir = printer.file.hir;
    const bound = printer.file.bound;
    const decl = hir.varDeclAt(decl_id);
    switch (hir.patAt(decl.pat).kind) { .Ident => {} else => return null, }
    if (decl.kind == .Using || decl.kind == .AwaitUsing || decl.init == EXPR_NONE) return null;
    const member = printer.file.skip_type_syntax(decl.init);
    let obj_expr: ExprId = EXPR_NONE;
    switch (hir.exprAt(member).kind) {
        .Dot dot => {
            if (dot.chain != .No) return null;
            obj_expr = dot.obj;
        }
        else => return null,
    }
    const obj = printer.file.skip_type_syntax(obj_expr);
    switch (hir.exprAt(obj).kind) { .Ident => {} else => return null, }
    let symbol: SymbolId = 0;
    switch (bound.binding(obj)) { .Symbol s => symbol = s, else => return null, }
    const is_plain = bound.private_name_of_reference(member) == null
        && !hir.is_written_in_brackets(member)
        && printer.constant_of(member) == null
        && bound.is_stable_binding(symbol)
        && bound.dynamic_lookup_scope_expr(obj) == null;
    if (!is_plain) return null;
    return MemberInitFound{ symbol: symbol, member: member };
}

/// Bun prints `a = o.a, b = o.b` as `{ a, b } = o`.
pub fn count_destructured_members(printer: auto, declarations: []const VarDeclId): usize {
    let of_object: SymbolId? = null;
    let count: usize = 0;
    for (decl_id of declarations) {
        const found_opt = find_member_initializer(printer, decl_id);
        if (found_opt == null) break;
        const obj_sym = found_opt.?.symbol;
        if (of_object == null) {
            of_object = obj_sym;
        } else if (of_object.? != obj_sym) {
            break;
        }
        count += 1;
    }
    return count;
}

pub fn destructured_members(printer: auto, declarations: []const VarDeclId)! {
    const hir = printer.file.hir;
    let obj_expr: ExprId? = null;
    printer.text.append('{')?;
    let idx: usize = 0;
    for (decl_id of declarations) {
        const found = find_member_initializer(printer, decl_id).?;
        let dot_obj: ExprId = EXPR_NONE;
        let key: Atom = ATOM_NONE;
        switch (hir.exprAt(found.member).kind) {
            .Dot dot => {
                dot_obj = dot.obj;
                key = dot.name;
            }
            else => unreachable,
        }
        if (obj_expr == null) obj_expr = dot_obj;
        comma_between(printer, idx)?;
        const pat = hir.varDeclAt(decl_id).pat;
        let is_same_name = false;
        switch (hir.patAt(pat).kind) { .Ident n => is_same_name = n == key, else => {} }
        if (!is_same_name) {
            printer.key_identifier(printer.file.queries.atom_bytes(key))?;
            printer.text.append(':')?;
        }
        printer.pattern(pat)?;
        idx += 1;
    }
    printer.few_characters("}=")?;
    if (obj := obj_expr) printer.expression_comma_default(obj)?;
}

pub fn head_of_loop(allocator: std.mem.Allocator, printer: auto, statement: StmtId)! {
    switch (printer.file.hir.stmtAt(statement).kind) {
        .Var => print_declarations(allocator, printer, statement, true)?,
        .Expr expression => printer.expression_lowest_forbidding_in(expression, true)?,
        .Empty => {}
        else => printer.gaps += 1,
    }
}

pub fn find_else(printer: auto, statement: StmtId): StmtId? {
    const hir = printer.file.hir;
    let yes: StmtId = STMT_NONE;
    let no: StmtId = STMT_NONE;
    switch (hir.stmtAt(statement).kind) {
        .If if_stmt => {
            yes = if_stmt.yes;
            no = if_stmt.no;
        }
        else => return null,
    }
    if (no == STMT_NONE) return null;
    let is_empty = false;
    switch (hir.stmtAt(no).kind) {
        .Block stmts => is_empty = stmts.len() == 0,
        .Empty => is_empty = true,
        else => {}
    }
    if (!is_empty && !is_left_out(printer, hir.stmtAt(yes).loc.end, hir.stmtAt(no).loc.end)) return no;
    return null;
}

pub fn needs_braces_before_else(printer: auto, initial_stmt: StmtId): bool {
    const hir = printer.file.hir;
    let cur = initial_stmt;
    while (true) {
        switch (hir.stmtAt(cur).kind) {
            .If => {
                if (no := find_else(printer, cur)) {
                    cur = no;
                } else {
                    return true;
                }
            }
            .For for_s => cur = for_s.body,
            .ForIn fi_s => cur = fi_s.body,
            .ForOf fo_s => cur = fo_s.body,
            .While w_s => cur = w_s.body,
            .With wi_s => cur = wi_s.body,
            .Labeled l_s => cur = l_s.body,
            else => return false,
        }
    }
}

pub fn print_condition(allocator: std.mem.Allocator, printer: auto, statement: StmtId, mods: auto)! {
    const hir = printer.file.hir;
    let test_expr: ExprId = EXPR_NONE;
    let yes: StmtId = STMT_NONE;
    let no: StmtId = STMT_NONE;
    switch (hir.stmtAt(statement).kind) {
        .If if_stmt => {
            test_expr = if_stmt.test_expr;
            yes = if_stmt.yes;
            no = if_stmt.no;
        }
        else => unreachable,
    }
    print_head(printer, "if", test_expr)?;
    const otherwise = find_else(printer, statement);
    if (otherwise == null && no != STMT_NONE) {
        skip_replaced_texts(printer, hir.stmtAt(yes).loc.end, hir.stmtAt(no).loc.end);
    }
    const rest_yes = find_rest_of_dead_branch(printer, yes);
    switch (hir.stmtAt(yes).kind) {
        .Block stmts => {
            if (rest := rest_yes) {
                dead_branch_block(printer, rest)?;
            } else {
                print_block(allocator, printer, stmts, mods)?;
            }
        }
        else => {
            if (rest := rest_yes) {
                dead_branch_statement(printer, rest)?;
            } else if (needs_braces_before_else(printer, yes)) {
                const yes_stmt = hir.stmtAt(yes);
                printer.whole.put_in_braces.append(ByteRange{ start: yes_stmt.start, end: yes_stmt.loc.end })?;
                printer.text.append('{')?;
                print_body(allocator, printer, yes, mods)?;
                closing_brace(printer)?;
            } else {
                print_body(allocator, printer, yes, mods)?;
            }
        }
    }
    if (otherwise == null) return;
    const alt = otherwise.?;
    printer.word("else")?;
    const rest_alt = find_rest_of_dead_branch(printer, alt);
    if (rest := rest_alt) {
        switch (hir.stmtAt(alt).kind) {
            .Block => dead_branch_block(printer, rest)?,
            else => dead_branch_statement(printer, rest)?,
        }
    } else {
        print_body(allocator, printer, alt, mods)?;
    }
}

pub fn dead_branch_block(printer: auto, rest: []const u8)! {
    printer.text.append('{')?;
    if (rest.len > 0) dead_branch_statement(printer, rest)?;
    closing_brace(printer)?;
}

pub fn dead_branch_statement(printer: auto, rest: []const u8)! {
    if (rest.len == 0) {
        printer.text.append(';')?;
        return;
    }
    printer.print_bytes(rest)?;
    if (printer.text.items.len > 0 && printer.text.items[printer.text.items.len - 1] == ';') * = printer.text.pop();
    end_of_statement(printer)?;
}

pub fn print_cases(allocator: std.mem.Allocator, printer: auto, statement: StmtId, mods: auto)! {
    const hir = printer.file.hir;
    let expr: ExprId = EXPR_NONE;
    let cases_range = hir.emptyCaseRange();
    switch (hir.stmtAt(statement).kind) {
        .Switch sw => {
            expr = sw.expr;
            cases_range = sw.cases;
        }
        else => unreachable,
    }
    print_head(printer, "switch", expr)?;
    printer.text.append('{')?;
    let case_id = cases_range.start;
    while (case_id < cases_range.end) : (case_id += 1) {
        const cur_case = hir.caseAt(case_id);
        if (cur_case.test_expr != EXPR_NONE) {
            printer.word("case")?;
            printer.expression_logical_and_default(cur_case.test_expr)?;
        } else {
            printer.word("default")?;
        }
        printer.text.append(':')?;
        let first_printed: StmtId? = null;
        let printed_count: usize = 0;
        let it = hir.ids(cur_case.body);
        while (s := it.next()) {
            if (is_printed_statement(printer, s)) {
                if (first_printed == null) first_printed = s;
                printed_count += 1;
            }
        }
        let handled_single_block = false;
        if (printed_count == 1 && first_printed != null) {
            switch (hir.stmtAt(first_printed.?).kind) {
                .Block stmts => {
                    print_block(allocator, printer, stmts, mods)?;
                    handled_single_block = true;
                }
                else => {}
            }
        }
        if (!handled_single_block) {
            let check_it = hir.ids(cur_case.body);
            while (s := check_it.next()) {
                if (func := find_block_function(printer, s)) {
                    if (!hir.fnAt(func).is_strict()) {
                        printer.gaps += 1;
                        break;
                    }
                }
            }
            print_statements(allocator, printer, cur_case.body, StatementList.Case, mods)?;
        }
    }
    closing_brace(printer)?;
}

pub fn print_jump(printer: auto, word_bytes: []const u8, label: Atom, mods: auto)! {
    printer.word(word_bytes)?;
    if (label != ATOM_NONE) print_name(printer, label, mods)?;
    end_of_statement(printer)?;
}

pub fn print_statement(allocator: std.mem.Allocator, printer: auto, statement: StmtId, mods: auto)! {
    const hir = printer.file.hir;
    const written = hir.stmtAt(statement);
    if (text := find_replaced_text(printer, written.start, written.loc.end)) {
        // A statement that the bundler leaves out.
        if (!std.mem.eql(u8, text, ";")) printer.gaps += 1;
        return;
    }
    switch (written.kind) {
        .Expr expression => {
            if (does_nothing(printer, expression)) {
                leave_out(printer, expression, mods)?;
                skip_replaced_texts(printer, written.start, written.loc.end);
                return;
            }
            printer.start_of_statement = printer.text.items.len;
            unused_expression(allocator, printer, expression, printer.level_lowest(), mods)?;
            end_of_statement(printer)?;
        }
        .Empty => printer.text.append(';')?,
        .Debugger => {
            printer.word("debugger")?;
            end_of_statement(printer)?;
        }
        .Directive dir => {
            const literal = hir.skip_type_assertions(dir.expr);
            let is_plain = false;
            switch (hir.exprAt(literal).kind) { .String text => is_plain = text == dir.raw, else => {} }
            if (is_plain) {
                print_lowest(printer, literal)?;
            } else {
                // With an escape, it is not the directive that it would be without.
                const lit_node = hir.exprAt(literal);
                const start_pos: usize = @intCast(lit_node.pos);
                const end_pos: usize = @intCast(lit_node.end);
                printer.text.appendSlice(hir.text[start_pos..end_pos])?;
            }
            end_of_statement(printer)?;
        }
        .Var => {
            print_declarations(allocator, printer, statement, false)?;
            end_of_statement(printer)?;
        }
        .Fn func => print_function(allocator, printer, func, true, printer.default_around(), mods)?,
        .Class cls => print_class(allocator, printer, cls, written.loc.end, mods)?,
        .Return value => {
            printer.word("return")?;
            if (value != EXPR_NONE && (printer.whole.is_in_async_generator || !is_undefined(printer, value))) {
                print_lowest(printer, value)?;
            }
            end_of_statement(printer)?;
        }
        .If => print_condition(allocator, printer, statement, mods)?,
        .For for_s => {
            printer.word("for(")?;
            if (for_s.init != STMT_NONE) head_of_loop(allocator, printer, for_s.init)?;
            printer.text.append(';')?;
            if (for_s.test_expr != EXPR_NONE) {
                const simplified = simplify_test(printer, for_s.test_expr, mods);
                let is_const_true = false;
                if (c := printer.constant_of(simplified)) {
                    const truthy = mods.quoted_source.is_truthy(c, printer.file.queries);
                    if (truthy != null && truthy.?) is_const_true = true;
                }
                if (!is_const_true) print_lowest(printer, simplified)?;
            }
            printer.text.append(';')?;
            if (for_s.update != EXPR_NONE) print_lowest(printer, for_s.update)?;
            printer.text.append(')')?;
            print_body(allocator, printer, for_s.body, mods)?;
        }
        .ForIn fi_s => {
            printer.word("for(")?;
            head_of_loop(allocator, printer, fi_s.left)?;
            printer.word("in")?;
            print_lowest(printer, fi_s.expr)?;
            printer.text.append(')')?;
            print_body(allocator, printer, fi_s.body, mods)?;
        }
        .ForOf fo_s => {
            printer.word(if (fo_s.is_await) "for await(" else "for(")?;
            const start_len = printer.text.items.len;
            head_of_loop(allocator, printer, fo_s.left)?;
            // `for (async of` begins an arrow function.
            if (!fo_s.is_await && std.mem.eql(u8, printer.text.items[start_len..], "async")) {
                printer.text.insert(start_len, '(')?;
                printer.text.append(')')?;
            }
            printer.word("of")?;
            printer.expression_comma_default(fo_s.expr)?;
            printer.text.append(')')?;
            print_body(allocator, printer, fo_s.body, mods)?;
        }
        .While w_s => {
            print_test(printer, "while", w_s.test_expr, mods)?;
            print_body(allocator, printer, w_s.body, mods)?;
        }
        .With wi_s => {
            print_head(printer, "with", wi_s.object)?;
            print_body(allocator, printer, wi_s.body, mods)?;
        }
        .DoWhile dw_s => {
            printer.word("do")?;
            print_body(allocator, printer, dw_s.body, mods)?;
            print_test(printer, "while", dw_s.test_expr, mods)?;
            end_of_statement(printer)?;
        }
        .Block stmts => print_block(allocator, printer, stmts, mods)?,
        .Switch => print_cases(allocator, printer, statement, mods)?,
        .Try try_s => {
            printer.word("try")?;
            block_of_statement(allocator, printer, try_s.block, mods)?;
            if (try_s.handler != STMT_NONE) {
                printer.word("catch")?;
                if (try_s.param != EXPR_NONE) {
                    printer.text.append('(')?;
                    printer.pattern(hir.paramAt(try_s.param).pat)?;
                    printer.text.append(')')?;
                }
                block_of_statement(allocator, printer, try_s.handler, mods)?;
            }
            if (try_s.finalizer != STMT_NONE) {
                printer.word("finally")?;
                block_of_statement(allocator, printer, try_s.finalizer, mods)?;
            }
        }
        .Throw value => {
            printer.word("throw")?;
            print_lowest(printer, value)?;
            end_of_statement(printer)?;
        }
        .Break label => print_jump(printer, "break", label, mods)?,
        .Continue label => print_jump(printer, "continue", label, mods)?,
        .Labeled l_s => {
            print_name(printer, l_s.label, mods)?;
            printer.text.append(':')?;
            print_body(allocator, printer, l_s.body, mods)?;
        }
        .ExportDefault value => printer.expression_comma_default(value)?,
        .ExportAssign value => printer.expression_comma_default(value)?,
        .Interface,
        .TypeAlias,
        .Enum,
        .Module,
        .Import,
        .ImportEquals,
        .ExportNamed,
        .ExportStar,
        .ExportAsNamespace => printer.gaps += 1,
    }
}

pub fn method_modifiers(printer: auto, flags: auto)! {
    if (flags.isAsync()) printer.word("async")?;
    if (flags.isGenerator()) printer.text.append('*')?;
}

pub fn body_of_function(allocator: std.mem.Allocator, printer: auto, func: FnId, stmts: auto, mods: auto)! {
    const flags = printer.file.hir.fnAt(func).flags;
    const is_async_gen = flags.isAsync() && flags.isGenerator();
    const prev = printer.whole.is_in_async_generator;
    printer.whole.is_in_async_generator = is_async_gen;
    print_braces(allocator, printer, stmts, StatementList.FunctionBody, mods)?;
    printer.whole.is_in_async_generator = prev;
}

pub fn parameters_and_block(allocator: std.mem.Allocator, printer: auto, func: FnId, mods: auto)! {
    const written = printer.file.hir.fnAt(func);
    printer.parameters(func)?;
    switch (written.body) {
        .Block stmts => body_of_function(allocator, printer, func, stmts, mods)?,
        .Expr, .None => printer.gaps += 1,
    }
}

pub fn print_function(
    allocator: std.mem.Allocator,
    printer: auto,
    func: FnId,
    has_name: bool,
    around_arrow_body: auto,
    mods: auto,
)! {
    const written = printer.file.hir.fnAt(func);
    const open = open_function(printer, written.text_start);
    if (written.flags.isAsync()) printer.word("async")?;
    if (written.kind == .Arrow) {
        switch (written.body) {
            .Expr body_expr => {
                if (is_undefined(printer, body_expr)) {
                    printer.parameters(func)?;
                    printer.few_characters("=>{")?;
                    printer.word("return")?;
                    end_of_statement(printer)?;
                    closing_brace(printer)?;
                } else {
                    printer.parameters(func)?;
                    printer.few_characters("=>")?;
                    printer.start_of_arrow_body = printer.text.items.len;
                    printer.expression_comma(body_expr, around_arrow_body)?;
                }
            }
            .Block stmts => {
                printer.parameters(func)?;
                printer.few_characters("=>")?;
                body_of_function(allocator, printer, func, stmts, mods)?;
            }
            .None => printer.gaps += 1,
        }
    } else {
        printer.word("function")?;
        if (written.flags.isGenerator()) printer.text.append('*')?;
        if (has_name && written.name != ATOM_NONE) print_name(printer, written.name, mods)?;
        parameters_and_block(allocator, printer, func, mods)?;
    }
    close_function(printer, open, printer.file.find_end_of_function(func))?;
}

pub fn print_property_key(printer: auto, key: auto, name_kind: auto)! {
    switch (key) {
        .Name name => {
            const bytes = printer.file.queries.atom_bytes(name);
            if (name_kind == .NumericLiteral) printer.space_before_name()?;
            printer.key(bytes, name_kind)?;
        }
        .Computed comp_key => {
            printer.text.append('[')?;
            printer.expression_comma_default(comp_key)?;
            printer.text.append(']')?;
        }
        .Private, .None => printer.gaps += 1,
    }
}

pub fn print_member_key(printer: auto, member: MemberId, mods: auto)! {
    const hir = printer.file.hir;
    const key_info = hir.key_of_member(member);
    switch (key_info.key) {
        .Private => {
            const found_opt = printer.file.find_private_name_in_text(member);
            if (found_opt == null) {
                printer.gaps += 1;
                return;
            }
            const found = found_opt.?;
            if (replaced := find_replaced_text(printer, found.start, found.end)) {
                mods.quoted_source.append_printed_name(replaced, &printer.text)?;
            } else {
                mods.quoted_source.append_printed_name(found.written, &printer.text)?;
            }
        }
        else => print_property_key(printer, key_info.key, key_info.name_kind)?,
    }
}

pub fn is_printed_member(printer: auto, member_id: MemberId): bool {
    const hir = printer.file.hir;
    const member = hir.memberAt(member_id);
    const is_type = member.flags.isAmbient() || member.flags.isAbstract();
    switch (member.kind) {
        .Property => return !is_type,
        .Method, .Getter, .Setter, .Constructor => {
            if (is_type) return false;
            switch (hir.fnAt(member.func).body) { .None => return false, else => return true, }
        }
        .StaticBlock => return true,
        .CallSignature, .ConstructSignature, .IndexSignature => return false,
    }
}

pub fn print_member(allocator: std.mem.Allocator, printer: auto, id: MemberId, mods: auto)! {
    const hir = printer.file.hir;
    const member = hir.memberAt(id);
    if (member.kind == .StaticBlock) {
        const open = open_function(printer, hir.fnAt(member.func).text_start);
        printer.word("static")?;
        switch (hir.fnAt(member.func).body) {
            .Block stmts => print_braces(allocator, printer, stmts, StatementList.FunctionBody, mods)?,
            .Expr, .None => printer.gaps += 1,
        }
        close_function(printer, open, printer.file.find_end_of_function(member.func))?;
        return;
    }
    if (member.flags.isStatic()) printer.word("static")?;
    if (member.kind == .Property) {
        if (member.flags.isAccessor()) printer.word("accessor")?;
        print_member_key(printer, id, mods)?;
        if (member.init != EXPR_NONE) {
            printer.text.append('=')?;
            printer.expression_comma_default(member.init)?;
        }
        end_of_statement(printer)?;
        return;
    }
    const written = hir.fnAt(member.func);
    const open = open_function(printer, written.text_start);
    switch (member.kind) {
        .Getter => printer.word("get")?,
        .Setter => printer.word("set")?,
        else => {}
    }
    method_modifiers(printer, written.flags)?;
    if (member.kind == .Constructor) {
        printer.word("constructor")?;
    } else {
        print_member_key(printer, id, mods)?;
    }
    let param_props = mods.hir.parameter_properties(hir, member.func);
    if (param_props.next() != null) {
        constructor_with_properties(allocator, printer, member.func, mods)?;
    } else {
        parameters_and_block(allocator, printer, member.func, mods)?;
    }
    close_function(printer, open, printer.file.find_end_of_function(member.func))?;
}

pub fn property_assignments(printer: auto, constructor: FnId, mods: auto)! {
    const hir = printer.file.hir;
    let params = mods.hir.parameter_properties(hir, constructor);
    while (parameter := params.next()) {
        const pat = hir.paramAt(parameter).pat;
        switch (hir.patAt(pat).kind) {
            .Ident name => {
                printer.word("this.")?;
                print_name(printer, name, mods)?;
                printer.text.append('=')?;
                printer.pattern(pat)?;
                end_of_statement(printer)?;
            }
            else => {}
        }
    }
}

/// The parameters that declare properties, as in `constructor(private name: string) {}`, are stored after the call of `super`.
pub fn constructor_with_properties(allocator: std.mem.Allocator, printer: auto, constructor: FnId, mods: auto)! {
    const hir = printer.file.hir;
    printer.parameters(constructor)?;
    printer.text.append('{')?;
    const super_call = mods.hir.find_super_call_statement(hir, constructor);
    if (super_call == null) property_assignments(printer, constructor, mods)?;
    let stmts = hir.emptyStmtList();
    switch (hir.fnAt(constructor).body) { .Block s => stmts = s, else => unreachable, }
    let iter = hir.ids(stmts);
    while (stmt_id := iter.next()) {
        if (is_printed_statement(printer, stmt_id)) print_statement(allocator, printer, stmt_id, mods)?;
        if (super_call != null && super_call.? == stmt_id) property_assignments(printer, constructor, mods)?;
    }
    closing_brace(printer)?;
}

pub fn print_class(allocator: std.mem.Allocator, printer: auto, cls: ClassId, end_pos: u32?, mods: auto)! {
    const hir = printer.file.hir;
    const written = hir.classAt(cls);
    const open = open_function(printer, written.text_start);
    printer.word("class")?;
    if (written.name != ATOM_NONE) print_name(printer, written.name, mods)?;
    if (written.extends_expr != EXPR_NONE) {
        printer.word("extends")?;
        printer.expression_postfix_default(written.extends_expr)?;
    }
    printer.text.append('{')?;
    if (ctor_member := mods.hir.find_runtime_constructor(hir, cls)) {
        const ctor_fn = hir.memberAt(ctor_member).func;
        let params = mods.hir.parameter_properties(hir, ctor_fn);
        while (parameter := params.next()) {
            const pat = hir.paramAt(parameter).pat;
            switch (hir.patAt(pat).kind) {
                .Ident name => {
                    print_name(printer, name, mods)?;
                    end_of_statement(printer)?;
                }
                else => {}
            }
        }
    }
    let mem_id = written.members.start;
    while (mem_id < written.members.end) : (mem_id += 1) {
        if (is_printed_member(printer, mem_id)) print_member(allocator, printer, mem_id, mods)?;
    }
    closing_brace(printer)?;
    close_function(printer, open, end_pos)?;
}

pub fn comma_between(printer: auto, index: usize)! {
    if (index > 0) printer.text.append(',')?;
}

pub fn print_array(printer: auto, items: auto)! {
    const hir = printer.file.hir;
    const total = items.len();
    printer.text.append('[')?;
    let idx: usize = 0;
    let iter = hir.ids(items);
    while (item := iter.next()) {
        comma_between(printer, idx)?;
        printer.expression_comma_default(item)?;
        if (idx + 1 == total) {
            switch (hir.exprAt(item).kind) { .Missing => printer.text.append(',')?, else => {} }
        }
        idx += 1;
    }
    printer.text.append(']')?;
}

pub fn print_method(allocator: std.mem.Allocator, printer: auto, property_id: PropId, mods: auto)! {
    const hir = printer.file.hir;
    const property = hir.propAt(property_id);
    let func: FnId = 0;
    switch (hir.exprAt(property.value).kind) {
        .Fn f => func = f,
        else => {
            printer.gaps += 1;
            return;
        }
    }
    const written = hir.fnAt(func);
    const open = open_function(printer, written.text_start);
    switch (property.kind) {
        .Getter => printer.word("get")?,
        .Setter => printer.word("set")?,
        else => {}
    }
    method_modifiers(printer, written.flags)?;
    print_property_key(printer, property.key, property.name_kind)?;
    parameters_and_block(allocator, printer, func, mods)?;
    close_function(printer, open, printer.file.find_end_of_function(func))?;
}

pub fn print_object(allocator: std.mem.Allocator, printer: auto, props_range: auto, mods: auto)! {
    const hir = printer.file.hir;
    printer.text.append('{')?;
    let idx: usize = 0;
    let prop_id = props_range.start;
    while (prop_id < props_range.end) : (prop_id += 1) {
        comma_between(printer, idx)?;
        switch (hir.propAt(prop_id).kind) {
            .Method, .Getter, .Setter => print_method(allocator, printer, prop_id, mods)?,
            .Init, .Shorthand, .Spread => printer.property(prop_id)?,
        }
        idx += 1;
    }
    printer.text.append('}')?;
}

/// `text` is made to stand among the written parentheses and spaces, which are not printed.
pub fn replaced_expression(printer: auto, text: []const u8, level: auto)! {
    let wraps = false;
    if (text.len > 0) {
        if (text[0] == '{') {
            wraps = printer.brace_would_open_block();
        } else if (text[0] == '-') {
            wraps = level.ge_prefix();
        }
    }
    if (wraps) printer.text.append('(')?;
    printer.space_before_name()?;
    if (text.len > 0 && text[0] == '-'
        && printer.text.items.len > 0
        && printer.text.items[printer.text.items.len - 1] == '-')
    {
        printer.text.append(' ')?;
    }
    printer.text.appendSlice(text)?;
    if (is_all_ascii_digits(text)) printer.end_of_number = printer.text.items.len;
    if (wraps) printer.text.append(')')?;
}

/// Returns false if the expression is printed as in a quoted text.
pub fn expression_of_function(
    allocator: std.mem.Allocator,
    printer: auto,
    expression: ExprId,
    level: auto,
    around: auto,
    mods: auto,
): bool! {
    const hir = printer.file.hir;
    const expr_node = hir.exprAt(expression);
    const start = expr_node.pos;
    const end = expr_node.end;
    if (raw_val := printer.whole.enum_member_values.get(expression)) {
        skip_replaced_texts_of(printer, expression, mods);
        printer.constant_raw(raw_val, level)?;
        return true;
    }
    if (text := find_replaced_text(printer, start, end)) {
        replaced_expression(printer, text, level)?;
        return true;
    }
    let wraps = false;
    switch (expr_node.kind) {
        .Fn func => {
            if (hir.fnAt(func).kind == .Arrow) {
                wraps = level.ge_assign();
            } else {
                wraps = printer.text.items.len == printer.start_of_statement;
            }
        }
        .Class => wraps = printer.text.items.len == printer.start_of_statement,
        .Object => wraps = printer.brace_would_open_block(),
        .Array => wraps = false,
        .Jsx => wraps = level.ge_postfix(),
        .ImportCall imp => {
            switch (imp.phase) {
                .Evaluation => printer.word("import(")?,
                .Defer => printer.word("import.defer(")?,
                .Source => printer.word("import.source(")?,
            }
            printer.list(hir.ids(imp.args))?;
            printer.text.append(')')?;
            return true;
        }
        else => return false,
    }
    if (wraps) printer.text.append('(')?;
    switch (expr_node.kind) {
        .Fn func => {
            const inner_around = around.forbidding_in_if(around.forbids_in() && !wraps);
            print_function(allocator, printer, func, true, inner_around, mods)?;
        }
        .Class cls => print_class(allocator, printer, cls, end, mods)?,
        .Object properties => print_object(allocator, printer, properties, mods)?,
        .Array items => print_array(printer, items)?,
        .Jsx jsx => printer.jsx(jsx)?,
        else => unreachable,
    }
    if (wraps) printer.text.append(')')?;
    return true;
}

pub fn pattern_of_function(printer: auto, pattern: PatId, mods: auto)! {
    const hir = printer.file.hir;
    const written = hir.patAt(pattern);
    switch (written.kind) {
        .Missing => {}
        .Ident name => print_name(printer, name, mods)?,
        .Array elements => {
            const elem_len = elements.end - elements.start;
            printer.text.append('[')?;
            let idx: usize = 0;
            let elem_id = elements.start;
            while (elem_id < elements.end) : (elem_id += 1) {
                const element = hir.arrayPatElemAt(elem_id);
                comma_between(printer, idx)?;
                if (element.is_rest) printer.few_characters("...")?;
                pattern_of_function(printer, element.pat, mods)?;
                printer.default_of_pattern(element.default_expr)?;
                if (idx + 1 == elem_len) {
                    switch (hir.patAt(element.pat).kind) { .Missing => printer.text.append(',')?, else => {} }
                }
                idx += 1;
            }
            printer.text.append(']')?;
        }
        .Object properties => {
            printer.text.append('{')?;
            let idx: usize = 0;
            let prop_id = properties.start;
            while (prop_id < properties.end) : (prop_id += 1) {
                const property = hir.objectPatPropAt(prop_id);
                comma_between(printer, idx)?;
                if (property.is_rest) {
                    printer.few_characters("...")?;
                } else {
                    const value_kind = hir.patAt(property.value).kind;
                    const kind = printer.name_kind_in_pattern(property.key, property.name_kind);
                    let is_shorthand = false;
                    if (kind == .Identifier) {
                        switch (property.key) {
                            .Name key_name => {
                                switch (value_kind) {
                                    .Ident pat_name => is_shorthand = key_name == pat_name,
                                    else => {}
                                }
                            }
                            else => {}
                        }
                    }
                    if (!is_shorthand) {
                        print_property_key(printer, property.key, kind)?;
                        printer.text.append(':')?;
                    }
                }
                pattern_of_function(printer, property.value, mods)?;
                printer.default_of_pattern(property.default_expr)?;
                idx += 1;
            }
            printer.text.append('}')?;
        }
    }
}

/// `starts` and `replaced` are sorted by where they are in the file.
pub fn print_functions(
    allocator: std.mem.Allocator,
    file: auto,
    starts: []const u32,
    replaced: []const ReplacedTextSlice,
    enum_member_values: std.AutoHashMap(ExprId, u64),
    mods: auto,
): PrintedFunctions! {
    const hir = file.hir;
    let printer = mods.quoted_source.printer_of_functions(allocator, file);
    defer printer.~init();

    printer.whole.replaced = replaced;
    printer.whole.enum_member_values.deinit();
    printer.whole.enum_member_values = enum_member_values;

    let iter = hir.ids(hir.body);
    while (statement := iter.next()) {
        const range = hir.stmtAt(statement);
        const next = partition_point_u32(starts, range.start);
        if (next >= starts.len || starts[next] >= range.loc.end) continue;
        const saved_len = printer.text.items.len;
        const saved_printed = printer.whole.printed.items.len;
        print_statement(allocator, &printer, statement, mods)?;
        if (printer.whole.printed.items.len == saved_printed) {
            printer.text.shrinkRetainingCapacity(saved_len);
            printer.whole.end_of_statement = 0;
        }
    }

    let out = PrintedFunctions.init(allocator);
    errdefer out.~init();
    out.text.appendSlice(printer.text.items)?;
    out.functions.appendSlice(printer.whole.printed.items)?;
    sort_printed_functions_by_start(out.functions.items);
    out.left_out.appendSlice(printer.whole.left_out.items)?;
    out.put_in_braces.appendSlice(printer.whole.put_in_braces.items)?;
    return out;
}
