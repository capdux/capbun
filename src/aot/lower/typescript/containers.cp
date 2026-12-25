// Source: bun-v1.5.0 src/aot/lower/typescript/containers.rs | Eco: decouple

pub const Atom = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const ModuleId = u32;
pub const ValueId = u32;

pub struct Container {
    binding: SymbolId,
    merged: SymbolId,
    name: Atom,
    is_single_declaration: bool,
    ends_dead_zone: bool,
}

pub fn find_container(allocator: std.mem.Allocator, lowering: auto, declaration: auto, name: Atom): Container! {
    const bound = lowering.file.bound;
    const binding = bound.declared_symbol(declaration);
    const has_dead_zone = bound.binding_kind(binding) == .TypeScriptContainer
        && bound.initial_state(binding) == .Uninitialized;
    const locals = bound.scopes[bound.symbol_scope(binding).idx()].locals;
    const local = bound.lookup(locals, name) ?? binding;
    const declarations = bound.symbol(local).decls;
    const first = bound.first_container_declaration(lowering.file.hir, local);
    const exported = bound.exported_value(binding);
    const is_exported = bound.is_exported_by_container(declaration);
    const merged = if (is_exported) exported else binding;

    const is_stored_by_code = (bound.stores_to(binding).len > 0)
        || bound.is_visible_to_eval(binding)
        || (bound.stores_to(merged).len > 0)
        || bound.is_visible_to_eval(merged);
    const inside_two_tables = is_inside_name_with_two_tables(allocator, lowering, bound.symbol_scope(binding))?;
    let first_matches = false;
    if (f := first) first_matches = f.eql(declaration);

    return Container{
        binding: binding,
        merged: merged,
        name: name,
        is_single_declaration: declarations.len == 1
            && !bound.has_refused_declarations(local)
            && bound.symbol(exported).decls.len == 1
            && !is_stored_by_code
            && !inside_two_tables
            && !(is_exported && is_member_of_container(lowering, exported)),
        ends_dead_zone: has_dead_zone && first_matches,
    };
}

fn is_member_of_container(lowering: auto, member: SymbolId): bool {
    const bound = lowering.file.bound;
    const outer = bound.symbol(member).parent;
    return outer.is_some() && outer != bound.file_symbol;
}

fn is_inside_name_with_two_tables(allocator: std.mem.Allocator, lowering: auto, start_scope: ScopeId): bool! {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    let cur: ScopeId? = start_scope.some();
    while (scope_id := cur) {
        const scope_data = bound.scopes[scope_id.idx()];
        switch (scope_data.kind) {
            .Module outer => {
                switch (hir.moduleAt(outer).name) {
                    .Ident name => {
                        if (binding := bound.declared_module_symbol(outer).some()) {
                            if (has_two_tables(allocator, lowering, binding, name)?) return true;
                        }
                    }
                    else => {}
                }
            }
            else => {}
        }
        cur = scope_data.parent.some();
    }
    return false;
}

fn has_two_tables(allocator: std.mem.Allocator, lowering: auto, binding: SymbolId, name: Atom): bool! {
    const known = &lowering.file.namespaces_with_two_tables;
    if (cached := known.get(binding)) return cached;
    const bound = lowering.file.bound;
    const locals = bound.scopes[bound.symbol_scope(binding).idx()].locals;
    const local = bound.lookup(locals, name) ?? binding;
    const exported = bound.exported_value(binding);
    let has_two = false;
    if (local != exported) {
        let listed = std.AutoHashMap(u64, void).init(allocator);
        defer listed.deinit();
        for (decl of bound.symbol(exported).decls) listed.put(decl.key(), undefined)?;
        for (decl of bound.symbol(local).decls) {
            if (!listed.contains(decl.key())) { has_two = true; break; }
        }
    }
    known.put(binding, has_two)?;
    return has_two;
}

pub fn produces_code(lowering: auto, declaration: auto): bool {
    return lowering.file.bound.makes_container_object(lowering.file.hir, declaration);
}

pub fn has_single_declaration(container: Container): bool {
    return container.is_single_declaration;
}

pub fn initialize_container(lowering: auto, container: Container, created: ValueId, scope_mod: auto) {
    if (container.merged != container.binding) {
        scope_mod.initialize_symbol_binding(lowering, container.merged, container.name, created);
    }
    scope_mod.initialize_symbol_binding(lowering, container.binding, container.name, created);
}

pub fn ensure_container(lowering: auto, container: Container, scope_mod: auto, object_mod: auto): ValueId {
    if (has_single_declaration(container)) {
        const created = allocate_container(lowering, container, object_mod);
        initialize_container(lowering, container, created, scope_mod);
        return created;
    }
    if (container.ends_dead_zone && container.merged == container.binding) {
        const undef = lowering.builder.undefined_val();
        scope_mod.initialize_symbol_binding(lowering, container.merged, container.name, undef);
    }
    const current = lowering.get_symbol_binding(container.merged, container.name);
    const join = lowering.create_block();
    const obj = lowering.builder.add_parameter(join, null);
    const split = lowering.split_on_truthiness(current);

    lowering.builder.switch_to(split.taken);
    const taken_args: [1]ValueId = [split.taken_value];
    lowering.jump_with(join, taken_args[0..]);

    lowering.builder.switch_to(split.not_taken);
    const created = allocate_container(lowering, container, object_mod);
    scope_mod.set_symbol_binding(lowering, container.merged, container.name, created);
    const created_args: [1]ValueId = [created];
    lowering.jump_with(join, created_args[0..]);

    lowering.continue_in(join);
    if (container.merged != container.binding) {
        if (container.ends_dead_zone) {
            scope_mod.initialize_symbol_binding(lowering, container.binding, container.name, obj);
        } else {
            scope_mod.set_symbol_binding(lowering, container.binding, container.name, obj);
        }
    }
    return obj;
}

pub fn lower_namespace(
    allocator: std.mem.Allocator,
    lowering: auto,
    declaration: ModuleId,
    scope_mod: auto,
    object_mod: auto,
)! {
    const bound = lowering.file.bound;
    const data = lowering.file.hir.moduleAt(declaration);
    let name: Atom = 0;
    switch (data.name) {
        .Ident ident_name => {
            if (!bound.makes_namespace_object(lowering.file.hir, declaration)) return;
            name = ident_name;
        }
        .String, .Global => { return; }
    }
    const container = find_container(allocator, lowering, bound.module_decl(declaration), name)?;
    const obj = ensure_container(lowering, container, scope_mod, object_mod);
    const scope_id = bound.module_scope[declaration.idx()];
    lowering.enter_container_scope(scope_id, obj);
    lowering.lower_statements(data.body);
    lowering.leave_scope(scope_id);
}

fn allocate_container(lowering: auto, container: Container, object_mod: auto): ValueId {
    const layout = lowering.file.container_layout(container.merged);
    const builder = lowering.begin_object(layout);
    return object_mod.finish_object(lowering, builder);
}
