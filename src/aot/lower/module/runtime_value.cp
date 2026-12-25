// Source: bun-v1.5.0 src/aot/lower/module/runtime_value.rs | Eco: decouple

pub const Atom = u32;
pub const StmtId = u32;
pub const ExportSpecId = u32;
pub const SymbolId = u32;
pub const PropertyKeyId = u32;
pub const ValueId = u32;

pub union(enum) Binding { Symbol: SymbolId, Arguments: u32, CommonJs: u32, Free: void }
pub struct NamedExport { exported: Atom, local: Atom, binding: Binding }
pub struct AliasExport { local: Atom, binding: Binding }
pub struct MemberSpec { key: PropertyKeyId, is_field: bool }

pub union(enum) ModuleValue {
    DefaultExpression: StmtId,
    DefaultDeclaration: Binding,
    NamedExports: std.array_list.Managed(NamedExport),
    Nothing: void,

    ~init() {
        switch (_.*) {
            .NamedExports => _.NamedExports.deinit(),
            else => {}
        }
    }
}

pub union(enum) ExportedValue {
    Expression: StmtId,
    Declaration: Binding,
    Alias: AliasExport,
}

pub fn compare_code_units(a: []const u8, b: []const u8): std.math.Order {
    return std.mem.order(u8, a, b);
}

fn sort_named_exports(exports: []NamedExport, atoms: auto) {
    let i: usize = 1;
    while (i < exports.len) : (i += 1) {
        const key = exports[i];
        const key_bytes = atoms.bytes(key.exported);
        let j: usize = i;
        while (j > 0) {
            if (compare_code_units(atoms.bytes(exports[j - 1].exported), key_bytes) != .gt) break;
            exports[j] = exports[j - 1];
            j -= 1;
        }
        exports[j] = key;
    }
}

pub fn find_module_value(allocator: std.mem.Allocator, file: auto, known_default: Atom): ModuleValue! {
    const hir = file.hir;
    const bound = file.bound;
    const atoms = file.queries.files().atoms;
    let named = std.array_list.Managed(NamedExport).init(allocator);
    errdefer named.deinit();

    for (entry of bound.table(bound.symbol(bound.file_symbol).exports)) {
        const exported = entry.exported;
        let found: ExportedValue? = null;
        for (declaration of bound.symbol(entry.symbol).decls) {
            if (val := find_declared_value(hir, bound, declaration)) {
                found = val;
                break;
            }
        }
        const value = found ?? continue;
        let local: Atom = exported;
        let binding: Binding = Binding{ Free: undefined };
        switch (value) {
            .Expression statement => {
                named.deinit();
                return ModuleValue{ DefaultExpression: statement };
            }
            .Declaration decl_binding => {
                if (exported == known_default) {
                    named.deinit();
                    return ModuleValue{ DefaultDeclaration: decl_binding };
                }
                local = exported;
                binding = decl_binding;
            }
            .Alias alias_info => {
                local = alias_info.local;
                binding = alias_info.binding;
            }
        }
        named.append(NamedExport{ exported: exported, local: local, binding: binding })?;
    }
    if (named.items.len == 0) {
        named.deinit();
        return ModuleValue{ Nothing: undefined };
    }
    sort_named_exports(named.items, atoms);
    return ModuleValue{ NamedExports: move named };
}

fn find_declared_value(hir: auto, bound: auto, declaration: auto): ExportedValue? {
    switch (declaration) {
        .ExportExpr statement => {
            switch (hir.stmtAt(statement).kind) {
                .ExportDefault => {
                    if (bound.exports_value(statement)) return ExportedValue{ Expression: statement };
                    return null;
                }
                else => return null,
            }
        }
        .ExportSpec specifier => return find_aliased_binding(hir, bound, specifier),
        .Var, .Fn, .Class, .Enum, .Module, .ImportEquals => {
            const sym = bound.declared_symbol(declaration);
            if (sym.is_some() && bound.has_runtime_value(sym)) {
                return ExportedValue{ Declaration: Binding{ Symbol: sym } };
            }
            return null;
        }
        else => return null,
    }
}

fn find_aliased_binding(hir: auto, bound: auto, specifier: ExportSpecId): ExportedValue? {
    const item = hir.exportSpecAt(specifier);
    const clause = hir.exportClauseAt(item.export_clause);
    if (clause.has_module_specifier || clause.type_only || item.type_only) return null;
    switch (bound.exported_binding(specifier)) {
        .Symbol sym => return ExportedValue{
            Alias: AliasExport{ local: item.local, binding: Binding{ Symbol: sym } },
        },
        .Arguments, .CommonJs, .Free => return null,
    }
}

pub fn emit_module_value(
    allocator: std.mem.Allocator,
    lowering: auto,
    value: *const ModuleValue,
    known_default: Atom,
    object_mod: auto,
): ValueId! {
    switch (value.*) {
        .Nothing => return lowering.builder.undefined_val(),
        .DefaultExpression statement => {
            const sym = lowering.file.bound.declared_export_expr_symbol(statement);
            return lowering.get_binding(Binding{ Symbol: sym }, known_default);
        }
        .DefaultDeclaration binding => return lowering.get_binding(binding, known_default),
        .NamedExports exports => return emit_named_exports(allocator, lowering, exports.items, object_mod),
    }
}

fn emit_named_exports(
    allocator: std.mem.Allocator,
    lowering: auto,
    exports: []const NamedExport,
    object_mod: auto,
): ValueId! {
    let members = std.array_list.Managed(MemberSpec).init(allocator);
    defer members.deinit();
    for (export_item of exports) {
        members.append(MemberSpec{ key: lowering.file.name_key(export_item.exported), is_field: true })?;
    }
    const layout = lowering.file.untyped_layout(members.items);
    let created = lowering.begin_object(layout);
    let idx: usize = 0;
    while (idx < exports.len) : (idx += 1) {
        const export_item = exports[idx];
        const val = lowering.get_binding(export_item.binding, export_item.local);
        lowering.add_property(&created, members.items[idx].key, val, null);
    }
    return object_mod.finish_object(lowering, move created);
}
