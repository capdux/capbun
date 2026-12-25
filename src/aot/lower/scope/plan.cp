// Source: bun-v1.5.0 src/aot/lower/scope/plan.rs | Eco: decouple

import ir_keys from "../ir/keys.cp";

pub const VariableKey = ir_keys.VariableKey;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const FileId = u32;
pub const WalkedFunctionId = u32;
pub const MODULE_BODY_FN: WalkedFunctionId = 0;

pub struct Instances {
    is_entered_once: std.array_list.Managed(bool),
    imports: std.array_list.Managed(SymbolId),
    ~init() { _.is_entered_once.deinit(); _.imports.deinit(); }
}

pub struct LoopUpdateEntry { scope: ScopeId, expr: ExprId }

pub struct PlanContext {
    file_scope: ScopeId,
    scope_functions: std.array_list.Managed(WalkedFunctionId?),
    module_bodies: std.array_list.Managed(WalkedFunctionId),
    is_module_level_scope: std.array_list.Managed(bool),
    loop_updates: std.array_list.Managed(LoopUpdateEntry),
    holders_without_value: std.array_list.Managed(SymbolId),
    instances: Instances?,

    ~init() {
        _.scope_functions.deinit();
        _.module_bodies.deinit();
        _.is_module_level_scope.deinit();
        _.loop_updates.deinit();
        _.holders_without_value.deinit();
        if (_.instances != null) _.instances.?.~init();
    }

    fn is_top_of_unit(bound: auto, scope: usize, function: FnId): bool { return bound.fns[@as(usize, function)].scope == @as(ScopeId, @intCast(scope)); }
    fn is_top_of_module_body(bound: auto, scope: ScopeId): bool {
        if (scope == _.file_scope) return true;
        return switch (bound.code_unit(scope)) {
            .Function fn_id => _.is_module_level_scope.items[@as(usize, scope)] && _.is_top_of_unit(bound, @as(usize, scope), fn_id),
            else => false,
        };
    }
    fn is_entered_once_per_instance(scope: ScopeId): bool { return if (inst := _.instances) inst.is_entered_once.items[@as(usize, scope)] else false; }
    fn declaring_scope(bound: auto, symbol: SymbolId): ScopeId { return bound.symbol_scope(symbol).some() ?? _.file_scope; }
    fn scope_of(bound: auto, binding: auto): ScopeId { return switch (binding) { .Symbol sym => _.declaring_scope(bound, sym), .Slot s => s.scope }; }
    fn storage_scope(bound: auto, binding: auto): ScopeId { const s = _.scope_of(bound, binding); return if (_.is_entered_once_per_instance(s)) _.file_scope else s; }
    fn owner_of(bound: auto, binding: auto): WalkedFunctionId? { return _.scope_functions.items[@as(usize, _.scope_of(bound, binding))]; }
    fn find_instance_field(input: auto, symbol: SymbolId): u32? {
        if (_.instances == null) return null;
        if (layout := input.modules.instance_layout(input.file)) return layout.field_of_export(symbol);
        return null;
    }
    fn is_read_through_instance(imp: SymbolId): bool {
        if (inst := _.instances) return binary_search_u32(inst.imports.items, imp);
        return false;
    }
    fn is_holder_without_value(binding: auto): bool { return binding.is_listed_in(_.holders_without_value.items); }
}

fn has_link_or_word(modules: auto, reader: FileId, module_ref: auto): bool {
    switch (module_ref) {
        .File f => return modules.has_instances(f) || modules.holds_mock_in_variable(f),
        .Runtime => return modules.is_named_by_mock(module_ref),
        .External => {
            return modules.is_absent_module(module_ref)
                || modules.is_found_by_loader_for_test_file(module_ref, reader);
        }
        else => return false,
    }
}

fn reaches_mock(modules: auto, module_ref: auto): bool {
    switch (module_ref) {
        .File f => return modules.reaches_mock(f),
        else => return false,
    }
}

pub fn is_read_through_instance_binding(
    modules: auto,
    reader: FileId,
    binding: auto,
    named_opt: auto,
): bool {
    switch (binding) {
        .Variable v => {
            if (has_link_or_word(modules, reader, modules.file_ref(v.file))) {
                return true;
            }
        }
        .Synthetic exp => {
            if (has_link_or_word(modules, reader, modules.synthetic_export(exp).module)) {
                return true;
            }
        }
        .Namespace ns => {
            if (has_link_or_word(modules, reader, ns.module)) {
                return true;
            }
        }
        .NamespaceRead ns => {
            if (has_link_or_word(modules, reader, ns.module)) {
                return true;
            }
        }
        .Exports exp => {
            if (has_link_or_word(modules, reader, exp.module)) {
                return true;
            }
        }
        else => {}
    }
    if (named := named_opt) {
        return has_link_or_word(modules, reader, named) || reaches_mock(modules, named);
    }
    return false;
}

pub fn find_instance_imports(
    allocator: std.mem.Allocator,
    input: auto,
): std.array_list.Managed(SymbolId)! {
    const modules = input.modules;
    const file = input.file;
    let out = std.array_list.Managed(SymbolId).init(allocator);
    errdefer out.deinit();

    for (entry of modules.import_bindings(file)) {
        const symbol = entry[0];
        const binding = entry[1];
        const decls = input.bound.symbol(symbol).decls;
        let named_opt = modules.no_module_ref();
        if (decls.len == 1) {
            let import_id_opt: u32? = null;
            switch (decls[0]) {
                .ImportSpec spec => import_id_opt = input.hir.importSpecAt(spec).import_id,
                .ImportDefault imp => import_id_opt = imp,
                .ImportNamespace imp => import_id_opt = imp,
                else => {}
            }
            if (imp_id := import_id_opt) {
                named_opt = modules.find_import_site_module(file, imp_id);
            }
        }
        if (is_read_through_instance_binding(modules, file, binding, named_opt)) {
            out.append(symbol)?;
        }
    }
    return out;
}

pub fn is_instance_jsx_import(input: auto, imp: auto): bool {
    const modules = input.modules;
    const file = input.file;
    if (!modules.has_instances(file)) {
        return false;
    }
    const named_opt = modules.find_jsx_site_module(file, imp);
    for (entry of modules.jsx_bindings(file)) {
        if (entry[0] == imp) {
            if (is_read_through_instance_binding(modules, file, entry[1], named_opt)) {
                return true;
            }
        }
    }
    return false;
}

pub fn build_context(
    allocator: std.mem.Allocator,
    input: auto,
    walk: auto,
    loop_updates_mod: auto,
): PlanContext! {
    const bound = input.bound;
    const count = bound.scopes.len;
    let scope_functions = std.array_list.Managed(WalkedFunctionId?).init(allocator);
    errdefer scope_functions.deinit();
    scope_functions.ensureTotalCapacity(count)?;

    let is_module_level_scope = std.array_list.Managed(bool).init(allocator);
    errdefer is_module_level_scope.deinit();
    is_module_level_scope.ensureTotalCapacity(count)?;

    let module_bodies = find_module_bodies(allocator, walk)?;
    errdefer module_bodies.deinit();
    let loop_updates = loop_updates_mod.collect_loop_updates(allocator, input.hir, bound, walk)?;
    errdefer loop_updates.deinit();
    let holders_without_value = collect_holders_without_value(allocator, input)?;
    errdefer holders_without_value.deinit();

    let instances: Instances? = null;
    if (input.modules.has_instances(input.file)) {
        let imports = find_instance_imports(allocator, input)?;
        errdefer imports.deinit();
        let entered = std.array_list.Managed(bool).init(allocator);
        errdefer entered.deinit();
        entered.ensureTotalCapacity(count)?;
        instances = Instances{
            is_entered_once: entered,
            imports: imports,
        };
    }

    let has_module_variables = false;
    switch (input.modules.kind(input.file)) {
        .SourceText => has_module_variables = !input.modules.may_be_reevaluated(input.file),
        .Data, .RuntimeSource => has_module_variables = true,
        .CommonJs => has_module_variables = input.modules.runs_body_once_file(input.file),
        .Runtime, .External => has_module_variables = false,
    }

    let index: usize = 0;
    while (index < count) : (index += 1) {
        const scope = bound.scopes[index];
        const unit = bound.code_unit(@as(ScopeId, @intCast(index)));
        let scope_fn: WalkedFunctionId? = null;
        switch (unit) {
            .File => scope_fn = MODULE_BODY_FN,
            .Function fn_id => scope_fn = walk.function_of_fn[@as(usize, fn_id)],
            .FieldInitializer member => scope_fn = walk.find_function_of_field(member),
        }
        scope_functions.append(scope_fn)?;

        const parent_opt = scope.parent.some();
        const is_parent_at_module_level = if (p := parent_opt) is_module_level_scope.items[@as(usize, p)] else has_module_variables;
        const is_repeated = walk.is_repeated_scope[index];
        const is_entered_once = unit == .File && !is_repeated;

        let is_at_module_level = false;
        switch (unit) {
            .File => is_at_module_level = is_parent_at_module_level,
            .Function callback => {
                if (is_body_of_inner_module(walk, callback)) {
                    const is_top = bound.fns[@as(usize, callback)].scope == @as(ScopeId, @intCast(index));
                    if (is_top) {
                        is_at_module_level = has_module_variables
                            && input.modules.runs_body_once_inner(input.file, callback);
                    } else {
                        is_at_module_level = is_parent_at_module_level;
                    }
                }
            }
            .FieldInitializer => {}
        }
        is_module_level_scope.append(is_at_module_level && !is_repeated)?;
        if (instances != null) {
            let is_parent_entered = true;
            if (p := parent_opt) {
                is_parent_entered = instances.?.is_entered_once.items[@as(usize, p)];
            }
            instances.?.is_entered_once.append(is_parent_entered && is_entered_once)?;
        }
    }

    return PlanContext{
        file_scope: bound.scope_of_file(input.hir),
        scope_functions: scope_functions,
        module_bodies: module_bodies,
        is_module_level_scope: is_module_level_scope,
        loop_updates: loop_updates,
        holders_without_value: holders_without_value,
        instances: instances,
    };
}

fn is_body_of_inner_module(walk: auto, function: FnId): bool {
    if (walked := walk.function_of_fn[@as(usize, function)]) {
        return walked != MODULE_BODY_FN && walk.functions[@as(usize, walked)].creator == null;
    }
    return false;
}

fn find_module_bodies(
    allocator: std.mem.Allocator,
    walk: auto,
): std.array_list.Managed(WalkedFunctionId)! {
    let bodies = std.array_list.Managed(WalkedFunctionId).init(allocator);
    errdefer bodies.deinit();
    bodies.ensureTotalCapacity(walk.functions.len)?;
    let id: u32 = 0;
    for (func of walk.functions) {
        if (creator := func.creator) {
            bodies.append(bodies.items[@as(usize, creator)])?;
        } else {
            bodies.append(id)?;
        }
        id += 1;
    }
    return bodies;
}

fn collect_holders_without_value(
    allocator: std.mem.Allocator,
    input: auto,
): std.array_list.Managed(SymbolId)! {
    let symbols = std.array_list.Managed(SymbolId).init(allocator);
    errdefer symbols.deinit();
    for (holder of input.modules.holders(input.file)) {
        if (!holder.is_needed_as_value) {
            symbols.append(holder.symbol)?;
        }
    }
    const empty_ctx: void = undefined;
    std.mem.sort(SymbolId, symbols.items, empty_ctx, less_u32);
    if (symbols.items.len > 1) {
        let w: usize = 1;
        let r: usize = 1;
        while (r < symbols.items.len) : (r += 1) {
            if (symbols.items[r] != symbols.items[w - 1]) {
                symbols.items[w] = symbols.items[r];
                w += 1;
            }
        }
        symbols.shrinkRetainingCapacity(w);
    }
    return symbols;
}

fn less_u32(_ctx: void, a: u32, b: u32): bool {
    * = _ctx;
    return a < b;
}

fn binary_search_u32(slice: []const u32, target: u32): bool {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] < target) {
            lo = mid + 1;
        } else if (slice[mid] > target) {
            hi = mid;
        } else {
            return true;
        }
    }
    return false;
}

pub fn analyze(
    allocator: std.mem.Allocator,
    input: auto,
    mods: auto,
): @TypeOf(mods.tables.empty_analysis())! {
    let lexical_owners = mods.lexical_owners.compute_lexical_owners(allocator, input.hir, input.bound)?;
    let walk = mods.walk.walk_file(allocator, input, lexical_owners.items)?;
    let context = build_context(allocator, input, walk, mods.loop_updates)?;
    let arguments_objects = mods.forms.compute_arguments_objects(allocator, context)?;
    let forms = mods.forms.compute_forms(allocator, context, arguments_objects, mods.commonjs)?;
    let uses = mods.forms.normalize_uses(allocator, context, forms.items, arguments_objects, mods.lexical_owners)?;
    let sharing = mods.sharing.compute_sharing(allocator, context, forms.items, uses)?;
    let captures = mods.captures.compute_captures(allocator, walk.functions, sharing, uses, input.max_captures)?;
    let placements = mods.storage.place_bindings(allocator, context, forms.items, sharing, captures);
    return mods.tables.build_analysis(
        allocator,
        context,
        lexical_owners,
        arguments_objects,
        forms,
        placements,
        sharing,
        captures,
    );
}
