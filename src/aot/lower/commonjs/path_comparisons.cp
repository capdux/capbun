// Source: bun-v1.5.0 src/aot/lower/commonjs/path_comparisons.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";

pub const ValueId = ir_ids.ValueId;
pub const ExprId = u32;
pub const SymbolId = u32;
pub const CallId = u32;

pub struct PathComparison { equality: ExprId, path: ExprId }
pub struct SymbolExprPair { symbol: SymbolId, expr: ExprId }

pub struct FileSpellingPair {
    in_executable: std.array_list.Managed(u8),
    at_build: std.array_list.Managed(u8),
    ~init() { _.in_executable.deinit(); _.at_build.deinit(); }
}

pub struct FileSpellingList {
    items: std.array_list.Managed(FileSpellingPair),
    ~init() {
        for (*item of _.items.items) item.~init();
        _.items.deinit();
    }
}

union(enum) UseOfPath { Compared: PathComparison, Kept: SymbolId, Part: ExprId }

fn keeps_path(name: []const u8): bool {
    return std.mem.eql(u8, name, "basename") || std.mem.eql(u8, name, "dirname")
        || std.mem.eql(u8, name, "fileURLToPath") || std.mem.eql(u8, name, "href")
        || std.mem.eql(u8, name, "join") || std.mem.eql(u8, name, "native")
        || std.mem.eql(u8, name, "normalize") || std.mem.eql(u8, name, "pathToFileURL")
        || std.mem.eql(u8, name, "pathname") || std.mem.eql(u8, name, "realpathSync")
        || std.mem.eql(u8, name, "replace") || std.mem.eql(u8, name, "resolve")
        || std.mem.eql(u8, name, "toString") || std.mem.eql(u8, name, "URL");
}

fn compare_path_comparison(_: void, a: PathComparison, b: PathComparison): bool {
    return if (a.equality != b.equality) a.equality < b.equality else a.path < b.path;
}

fn compare_symbol_expr(_: void, a: SymbolExprPair, b: SymbolExprPair): bool {
    return if (a.symbol != b.symbol) a.symbol < b.symbol else a.expr < b.expr;
}

fn bound_symbol(uses: []const SymbolExprPair, symbol: SymbolId, inclusive: bool): usize {
    let lo: usize = 0;
    let hi: usize = uses.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const go_right = if (inclusive) uses[mid].symbol <= symbol else uses[mid].symbol < symbol;
        if (go_right) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}

pub fn find_path_comparisons(allocator: std.mem.Allocator, file: auto): std.array_list.Managed(PathComparison)! {
    let paths = std.array_list.Managed(ExprId).init(allocator);
    defer paths.deinit();
    for (entry of file.bound.ident_bindings()) {
        const is_cjs_path = switch (entry.binding) {
            .CommonJs kind => switch (kind) { .Filename, .Dirname => true, else => false },
            else => false,
        };
        if (is_cjs_path && !file.decisions().is_dead_expr(entry.expr)) paths.append(entry.expr)?;
    }
    let comparisons = std.array_list.Managed(PathComparison).init(allocator);
    errdefer comparisons.deinit();
    let uses_opt: std.array_list.Managed(SymbolExprPair)? = null;
    defer { if (uses_opt != null) uses_opt.?.deinit(); }
    let seen = std.AutoHashMap(ExprId, void).init(allocator);
    defer seen.deinit();
    let kept = std.AutoHashMap(SymbolId, void).init(allocator);
    defer kept.deinit();

    while (paths.items.len > 0) {
        const path = paths.pop();
        if (found := find_use_of_path(file, path)) {
            switch (found) {
                .Compared comparison => comparisons.append(comparison)?,
                .Part whole => {
                    const gop = seen.getOrPut(whole)?;
                    if (!gop.found_existing) paths.append(whole)?;
                }
                .Kept symbol => {
                    const gop = kept.getOrPut(symbol)?;
                    if (!gop.found_existing) {
                        if (uses_opt == null) uses_opt = find_path_like_uses(allocator, file)?;
                        const uses = uses_opt.?.items;
                        let idx = bound_symbol(uses, symbol, false);
                        const end = bound_symbol(uses, symbol, true);
                        while (idx < end) : (idx += 1) paths.append(uses[idx].expr)?;
                    }
                }
            }
        }
    }
    if (comparisons.items.len > 1) {
        const empty_ctx: void = undefined;
        std.mem.sort(PathComparison, comparisons.items, empty_ctx, compare_path_comparison);
        let write_idx: usize = 1;
        let read_idx: usize = 1;
        while (read_idx < comparisons.items.len) : (read_idx += 1) {
            const prev = comparisons.items[write_idx - 1];
            const cur = comparisons.items[read_idx];
            if (cur.equality != prev.equality || cur.path != prev.path) {
                comparisons.items[write_idx] = cur;
                write_idx += 1;
            }
        }
        comparisons.shrinkRetainingCapacity(write_idx);
    }
    return comparisons;
}

fn find_path_like_uses(allocator: std.mem.Allocator, file: auto): std.array_list.Managed(SymbolExprPair)! {
    const hir = file.hir;
    const bound = file.bound;
    let uses = std.array_list.Managed(SymbolExprPair).init(allocator);
    errdefer uses.deinit();
    let expr_id: u32 = 0;
    while (expr_id < hir.exprs.len) : (expr_id += 1) {
        const is_ident = switch (hir.exprAt(expr_id).kind) { .Ident => true, else => false };
        if (!is_ident || find_use_of_path(file, expr_id) == null) continue;
        if (!bound.is_evaluated_ident(expr_id) || file.decisions().is_dead_expr(expr_id)) continue;
        switch (bound.binding(expr_id)) {
            .Symbol symbol => uses.append(SymbolExprPair{ symbol: symbol, expr: expr_id })?,
            .Arguments, .CommonJs, .Free => {}
        }
    }
    const empty_ctx: void = undefined;
    std.mem.sort(SymbolExprPair, uses.items, empty_ctx, compare_symbol_expr);
    return uses;
}

fn find_use_of_path(file: auto, path: ExprId): UseOfPath? {
    const hir = file.hir;
    const bound = file.bound;
    const parent = switch (bound.parent_of_expr(path)) {
        .Expr p => p,
        .VarInit declaration => return find_variable(file, .{ Var: hir.varDeclAt(declaration).pat }),
        .ParamDefault parameter => return find_variable(file, .{ Param: hir.paramAt(parameter).pat }),
        else => return null,
    };
    const is_path_too = switch (hir.exprAt(parent).kind) {
        .Binary info => switch (file.classify_operator(info.op)) {
            .Equality => {
                const other = if (info.left == path) info.right else info.left;
                if (may_be_path(file, other)) return UseOfPath{ Compared: PathComparison{ equality: parent, path: path } };
                return null;
            }
            .ControlFlow => !file.is_comma_op(info.op) || info.right == path,
            .Plain => file.is_add_op(info.op),
            .Ordering, .In => false,
        },
        .Assign info => {
            if (info.op != null) return null;
            const target = file.skip_type_syntax(info.target);
            const is_ident = switch (hir.exprAt(target).kind) { .Ident => true, else => false };
            if (!is_ident || info.value != path) return null;
            return switch (bound.binding(target)) {
                .Symbol symbol => UseOfPath{ Kept: symbol },
                .Arguments, .CommonJs, .Free => null,
            };
        }
        .Cond info => info.test_expr != path,
        .Dot info => keeps_path(file.queries.atom_bytes(info.name)),
        .Call call_id, .New call_id => hir.callAt(call_id).callee == path || calls_function_of_paths(file, call_id),
        .Template, .Await, .As, .Satisfies, .AsConst, .NonNull => true,
        else => false,
    };
    if (is_path_too) return UseOfPath{ Part: parent };
    return null;
}

fn find_variable(file: auto, declaration: auto): UseOfPath? {
    if (sym := file.bound.declared_symbol(declaration).some()) return UseOfPath{ Kept: sym };
    return null;
}

fn calls_function_of_paths(file: auto, call_id: CallId): bool {
    const hir = file.hir;
    let callee = file.skip_type_syntax(hir.callAt(call_id).callee);
    while (true) {
        switch (hir.exprAt(callee).kind) {
            .Binary info => {
                if (file.is_comma_op(info.op)) { callee = file.skip_type_syntax(info.right); continue; }
                break;
            }
            else => break,
        }
    }
    return switch (hir.exprAt(callee).kind) {
        .Ident name => keeps_path(file.queries.atom_bytes(name)),
        .Dot info => keeps_path(file.queries.atom_bytes(info.name)),
        else => false,
    };
}

fn may_be_path(file: auto, operand: ExprId): bool {
    return switch (file.hir.exprAt(file.skip_type_syntax(operand)).kind) {
        .Null, .True, .False, .Number, .String => false,
        .Unary info => switch (info.op) { .Typeof, .Void, .Not => false, else => true },
        else => true,
    };
}

pub fn find_path_comparison(file: auto, equality: ExprId): PathComparison? {
    const comparisons = file.modules.path_comparisons;
    let lo: usize = 0;
    let hi: usize = comparisons.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (comparisons[mid].equality < equality) { lo = mid + 1; }
        else if (comparisons[mid].equality > equality) { hi = mid; }
        else return comparisons[mid];
    }
    return null;
}

fn push_spelling_if_unique(allocator: std.mem.Allocator, spellings: *std.array_list.Managed(FileSpellingPair), in_exec: []const u8, at_build: []const u8)! {
    for (existing of spellings.items) {
        if (std.mem.eql(u8, existing.in_executable.items, in_exec) && std.mem.eql(u8, existing.at_build.items, at_build)) return;
    }
    let a = std.array_list.Managed(u8).init(allocator);
    errdefer a.deinit();
    a.appendSlice(in_exec)?;
    let b = std.array_list.Managed(u8).init(allocator);
    errdefer b.deinit();
    b.appendSlice(at_build)?;
    spellings.append(FileSpellingPair{ in_executable: move a, at_build: move b })?;
}

fn find_file_spellings(allocator: std.mem.Allocator, file: auto): FileSpellingList! {
    const sources = file.inputs.sources;
    const style = file.path_style_of_platform();
    let spellings = std.array_list.Managed(FileSpellingPair).init(allocator);
    errdefer { for (*item of spellings.items) item.~init(); spellings.deinit(); }
    let files = std.array_list.Managed(u32).init(allocator);
    defer files.deinit();
    for (entry of sources.entry_points()) files.append(entry.file)?;
    files.append(file.file)?;
    for (fid of files.items) {
        const src_opt = sources.source_path(fid);
        if (src_opt == null) continue;
        const at_build = src_opt.?;
        const in_exec = file.with_separators_of_host(sources.public_path(fid), style);
        push_spelling_if_unique(allocator, *spellings, in_exec, at_build)?;
        push_spelling_if_unique(allocator, *spellings, without_extension(in_exec), without_extension(at_build))?;
        push_spelling_if_unique(allocator, *spellings, file.directory_of_source(in_exec), file.directory_of_source(at_build))?;
        if (u1 := file.write_url_of_path(in_exec)) {
            if (u2 := file.write_url_of_path(at_build)) push_spelling_if_unique(allocator, *spellings, u1, u2)?;
        }
        if (u3 := file.write_url_of_path(without_extension(in_exec))) {
            if (u4 := file.write_url_of_path(without_extension(at_build))) push_spelling_if_unique(allocator, *spellings, u3, u4)?;
        }
    }
    return FileSpellingList{ items: move spellings };
}

pub fn without_extension(path: []const u8): []const u8 {
    let slash: usize = path.len;
    while (slash > 0) : (slash -= 1) {
        if (path[slash - 1] == '/' || path[slash - 1] == '\\') break;
    }
    let idx: usize = path.len;
    while (idx > slash) : (idx -= 1) {
        if (path[idx - 1] == '.') {
            return if (idx - 1 > slash) path[0..(idx - 1)] else path;
        }
    }
    return path;
}

pub fn lower_path_comparison(allocator: std.mem.Allocator, func: auto, comparison: PathComparison, op: auto, left: ExprId, right: ExprId): ValueId! {
    const left_val = func.lower_expression(left);
    const right_val = func.lower_expression(right);
    func.set_position(func.file.hir.exprAt(comparison.equality).pos);
    const cmp = func.emit_comparison(op, left_val, right_val);
    let test_val = cmp.test_val;
    const is_left = comparison.path == left;
    const path_val = if (is_left) left_val else right_val;
    const other_val = if (is_left) right_val else left_val;
    const spellings = find_file_spellings(allocator, func.file)?;
    for (pair of spellings.items.items) {
        const in_executable = func.emit_text(pair.in_executable.items);
        const at_build = func.emit_text(pair.at_build.items);
        const are_one_file = func.builder.bit_and(func.builder.strict_eq(path_val, at_build), func.builder.strict_eq(other_val, in_executable));
        test_val = func.builder.bit_or(test_val, are_one_file);
    }
    const bool_test = func.builder.to_boolean(test_val);
    return if (cmp.is_negated) func.builder.logical_not(bool_test) else bool_test;
}
