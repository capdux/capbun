// Source: bun-v1.5.0 src/aot/lower/scope/testing.rs | Eco: decouple

pub const BindingKind = enum(u8) { no_binding, class_inner_name, local_let, local_const, local_var, param, function_decl };
pub const FnKind = enum(u8) { function, arrow, method, constructor };
pub const PatKind = union(enum) { ident: u32, missing, object: u32, array: u32 };
pub const ExprKind = union(enum) { ident: u32, other };
pub const StmtKind = enum(u8) { expr, while_stmt, with_stmt, block, return_stmt };
pub const SourceDialect = enum(u8) { standard, runtime };

pub struct PatInfo { kind: PatKind, end: u32 }
pub struct ExprInfo { kind: ExprKind, end: u32 }
pub struct FnInfo { name: u32?, name_pos: u32, kind: FnKind, start: u32 }
pub struct ClassInfo { name: u32?, name_pos: u32 }
pub struct StmtInfo { kind: StmtKind }
pub struct SymbolInfo { name: u32, kind: BindingKind, scope: u32 }
pub struct BoundFn { scope: u32 }
pub struct FunctionRef { file: u32, function: u32 }
pub const FunctionKey = union(enum) { source: FunctionRef };

pub struct HirFile {
    text: []const u8,
    pats: []const PatInfo,
    exprs: []const ExprInfo,
    fns: []const FnInfo,
    classes: []const ClassInfo,
    stmts: []const StmtInfo,
}

pub struct BoundFile {
    file_scope: u32,
    symbols: []const SymbolInfo,
    fns: []const BoundFn,
    container_params: []const u32,

    fn symbolInfo(id: u32): SymbolInfo { return _.symbols[@as(usize, id)]; }
    fn bindingKind(id: u32): BindingKind { return _.symbols[@as(usize, id)].kind; }
    fn symbolScope(id: u32): u32 { return _.symbols[@as(usize, id)].scope; }

    fn containerParameter(scope: u32): u32 {
        if (@as(usize, scope) < _.container_params.len) return _.container_params[@as(usize, scope)];
        return std.math.maxInt(u32);
    }
}

pub struct ScopeInput {
    file: u32,
    hir: *const HirFile,
    bound: *const BoundFile,
    dialect: SourceDialect,
    max_captures: u32,
    names_lie_on_object_prototype: bool,
    runs_again: bool,
    is_test_run: bool,
}

pub struct ScopeWalk {
    scope_count: usize,
    lexical_owner_count: usize,
}

pub struct ScopeAnalysis {
    file: u32,
    runs_again: bool,
    is_test_run: bool,
    symbol_count: usize,
}

pub fn walkScopes(input: *const ScopeInput): ScopeWalk {
    return ScopeWalk{
        scope_count: input.bound.fns.len + 1,
        lexical_owner_count: input.hir.fns.len,
    };
}

pub fn analyzeScopes(input: *const ScopeInput): ScopeAnalysis {
    return ScopeAnalysis{
        file: input.file,
        runs_again: input.runs_again,
        is_test_run: input.is_test_run,
        symbol_count: input.bound.symbols.len,
    };
}

pub fn isValueBinding(kind: BindingKind): bool {
    return switch (kind) {
        .no_binding, .class_inner_name => false,
        else => true,
    };
}

fn isNamePart(byte: u8): bool {
    return std.ascii.isAlphanumeric(byte) || byte == '_' || byte == '$';
}

fn endsAt(text: []const u8, end: u32, needle: []const u8): bool {
    const pos = @as(usize, end);
    if (pos > text.len || pos < needle.len) return false;
    if (!std.mem.endsWith(u8, text[0..pos], needle)) return false;
    const before_len = pos - needle.len;
    if (before_len > 0 && isNamePart(text[before_len - 1])) return false;
    return true;
}

fn startsAt(text: []const u8, start: u32, needle: []const u8): bool {
    const pos = @as(usize, start);
    if (pos >= text.len || text.len - pos < needle.len) return false;
    if (!std.mem.startsWith(u8, text[pos..], needle)) return false;
    const after_pos = pos + needle.len;
    if (after_pos < text.len && isNamePart(text[after_pos])) return false;
    return true;
}

pub fn findAtom(hir: *const HirFile, text: []const u8): u32! {
    for (pat of hir.pats) {
        switch (pat.kind) {
            .ident atom => {
                if (endsAt(hir.text, pat.end, text)) return atom;
            },
            else => {},
        }
    }
    for (expr of hir.exprs) {
        switch (expr.kind) {
            .ident atom => {
                if (endsAt(hir.text, expr.end, text)) return atom;
            },
            .other => {},
        }
    }
    for (func of hir.fns) {
        if (atom := func.name) {
            if (startsAt(hir.text, func.name_pos, text)) return atom;
        }
    }
    for (cls of hir.classes) {
        if (atom := cls.name) {
            if (startsAt(hir.text, cls.name_pos, text)) return atom;
        }
    }
    return error.AtomNotFound;
}

pub fn symbolNamed(hir: *const HirFile, bound: *const BoundFile, text: []const u8): u32! {
    const target = findAtom(hir, text)?;
    let found: u32? = null;
    let count: usize = 0;
    let i: u32 = 0;
    while (i < @as(u32, @intCast(bound.symbols.len))) : (i += 1) {
        const info = bound.symbolInfo(i);
        const scope = bound.symbolScope(i);
        if (info.name == target &&
            isValueBinding(bound.bindingKind(i)) &&
            bound.containerParameter(scope) != i)
        {
            found = i;
            count += 1;
        }
    }
    std.testing.expectEqual(@as(usize, 1), count)?;
    return found.?;
}

pub fn functionNamed(hir: *const HirFile, text: []const u8): u32! {
    const target = findAtom(hir, text)?;
    let found: u32? = null;
    let count: usize = 0;
    let i: u32 = 0;
    while (i < @as(u32, @intCast(hir.fns.len))) : (i += 1) {
        if (name := hir.fns[i].name) {
            if (name == target) {
                found = i;
                count += 1;
            }
        }
    }
    std.testing.expectEqual(@as(usize, 1), count)?;
    return found.?;
}

pub fn functionsOfKind(
    allocator: std.mem.Allocator,
    hir: *const HirFile,
    kind: FnKind,
): std.array_list.Managed(u32)! {
    let out = std.array_list.Managed(u32).init(allocator);
    errdefer out.deinit();
    let i: u32 = 0;
    while (i < @as(u32, @intCast(hir.fns.len))) : (i += 1) {
        if (hir.fns[i].kind == kind) out.append(i)?;
    }
    let a: usize = 0;
    while (a < out.items.len) : (a += 1) {
        let b = a + 1;
        while (b < out.items.len) : (b += 1) {
            if (hir.fns[out.items[b]].start < hir.fns[out.items[a]].start) {
                const tmp = out.items[a];
                out.items[a] = out.items[b];
                out.items[b] = tmp;
            }
        }
    }
    return out;
}

pub fn onlyFunction(allocator: std.mem.Allocator, hir: *const HirFile, kind: FnKind): u32! {
    let list = functionsOfKind(allocator, hir, kind)?;
    defer list.deinit();
    std.testing.expectEqual(@as(usize, 1), list.items.len)?;
    return list.items[0];
}

pub fn firstStatement(hir: *const HirFile, wanted: StmtKind): u32! {
    let i: u32 = 0;
    while (i < @as(u32, @intCast(hir.stmts.len))) : (i += 1) {
        if (hir.stmts[i].kind == wanted) return i;
    }
    return error.StatementNotFound;
}

pub fn fileScope(bound: *const BoundFile): u32 {
    return bound.file_scope;
}

pub fn topScope(bound: *const BoundFile, function: u32): u32 {
    return bound.fns[@as(usize, function)].scope;
}

pub fn sourceKey(file: u32, function: u32): FunctionKey {
    return FunctionKey{ source: FunctionRef{ file: file, function: function } };
}
