// Source: bun-v1.5.0 src/aot/lower/scope/registries.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";

pub const BuiltinClass = builtins_id.BuiltinClass;
pub const SymbolId = u32;
pub const PatId = u32;

fn starts_as_primitive_or_function(hir: auto, bound: auto, name: PatId): bool {
    const declaration = switch (bound.pat_parent[name.idx()]) {
        .Var d => d,
        else => return false,
    };
    const written = hir.varDeclAt(declaration);
    if (written.init.is_none() || written.ty != null) {
        return false;
    }
    const is_prim_or_fn = switch (hir.exprAt(written.init).kind) {
        .Number, .String, .BigInt, .True, .False, .Fn => true,
        else => false,
    };
    if (!is_prim_or_fn || hir.patAt(name).kind != .Ident) {
        return false;
    }
    const statement = bound.var_stmt[declaration.idx()];
    switch (bound.parent_of_stmt(statement)) {
        .Stmt parent => switch (hir.stmtAt(parent).kind) {
            .ForIn fi => return fi.left != statement,
            .ForOf fo => return fo.left != statement,
            else => return true,
        },
        else => return true,
    }
}

pub fn holds_registry(queries: auto, symbol: SymbolId): bool {
    switch (queries.bound().binding_kind(symbol)) {
        .Var, .Let, .Const, .SimpleCatchParameter, .Parameter => {}
        .NoBinding,
        .Import,
        .TypeScriptContainer,
        .Class,
        .ClassInnerName,
        .Function,
        .FunctionName => return false,
    }
    const file = queries.file();
    const variable = queries.canonical_symbol(file, symbol);
    const declarations = queries.files().decls_of(variable);
    for (entry of declarations) {
        const declaring_file = entry.file;
        if (declaring_file.raw != file.raw) continue;
        const pattern = switch (entry.declaration) {
            .Var p => p,
            .Param p => p,
            .Require p => p,
            else => continue,
        };
        if (!queries.answers_only_what_is_known() &&
            starts_as_primitive_or_function(queries.hir(), queries.bound(), pattern))
        {
            continue;
        }
        const registry = @intFromEnum(BuiltinClass.FinalizationRegistry);
        const answer = queries.is_binding_of_builtin(pattern, registry) catch !queries.is_discarded();
        if (answer) return true;
    }
    return false;
}
