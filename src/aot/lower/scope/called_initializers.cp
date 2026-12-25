// Source: bun-v1.5.0 src/aot/lower/scope/called_initializers.rs | Eco: decouple

pub const SymbolId = u32;
pub const FnId = u32;

pub fn find_function_that_initializes(hir: auto, bound: auto, symbol: SymbolId): FnId? {
    const decl_opt = bound.initializing_declaration(symbol);
    if (decl_opt == null) return null;
    const decl = decl_opt.?;
    const name = switch (decl) {
        .Var n => n,
        else => return null,
    };
    const declaration = switch (bound.pat_parent[name.idx()]) {
        .Var d => d,
        else => return null,
    };
    switch (bound.variable_kind(hir, declaration)) {
        .Const, .Let => {}
        else => return null,
    }
    switch (bound.code_unit(bound.symbol_scope(symbol))) {
        .Function => {}
        else => return null,
    }
    switch (bound.parent_of_stmt(bound.var_stmt[declaration.idx()])) {
        .Stmt parent => switch (hir.stmtAt(parent).kind) {
            .For, .ForIn, .ForOf => return null,
            else => {}
        },
        else => {}
    }
    const init_opt = hir.varDeclAt(declaration).init.some();
    if (init_opt == null) return null;
    const init_expr = init_opt.?;
    const initializer = hir.skip_type_assertions(init_expr);
    const function = switch (hir.exprAt(initializer).kind) {
        .Fn f => f,
        else => return null,
    };
    const written = hir.fnAt(function);
    const has_no_name_of_its_own = switch (written.kind) {
        .Arrow => true,
        .Expr => written.name == null,
        else => false,
    };
    if (!has_no_name_of_its_own || !written.is_strict() || written.body == .None) return null;
    if (written.flags.contains(.ASYNC) || written.flags.contains(.GENERATOR)) return null;
    return function;
}
