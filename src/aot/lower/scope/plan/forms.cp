// Source: bun-v1.5.0 src/aot/lower/scope/plan/forms.rs | Eco: decouple

import ir_keys from "../../ir/keys.cp";

pub const FunctionKey = ir_keys.FunctionKey;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const WalkedFunctionId = u32;
pub const MODULE_BODY_FN: WalkedFunctionId = 0;

pub enum ArgumentsObject { None, Mapped, Unmapped }
pub struct ArgumentsObjects {
    file: ArgumentsObject,
    functions: std.array_list.Managed(ArgumentsObject),
    fields: std.array_list.Managed(MemberId),
    static fn init(allocator: std.mem.Allocator, fn_count: usize): ArgumentsObjects! {
        let functions = std.array_list.Managed(ArgumentsObject).init(allocator);
        errdefer functions.deinit();
        functions.appendNTimes(.None, fn_count)?;
        return ArgumentsObjects{ file: .None, functions: functions, fields: std.array_list.Managed(MemberId).init(allocator) };
    }
    ~init() { _.functions.deinit(); _.fields.deinit(); }
}

pub struct UseEntry { user: WalkedFunctionId, binding: u64 }
pub struct EvalUseEntry { function: WalkedFunctionId, binding: u64, time: u32 }
pub struct RefPair { user: WalkedFunctionId, target: WalkedFunctionId }
pub struct NormalizedUses {
    uses: std.array_list.Managed(UseEntry),
    eval_uses: std.array_list.Managed(EvalUseEntry),
    references: std.array_list.Managed(RefPair),
    entry_captures: std.array_list.Managed(UseEntry),
    ~init() { _.uses.deinit(); _.eval_uses.deinit(); _.references.deinit(); _.entry_captures.deinit(); }
}

pub fn compute_arguments_objects(allocator: std.mem.Allocator, context: auto): ArgumentsObjects! {
    const hir = context.input.hir;
    const bound = context.input.bound;
    let objects = ArgumentsObjects.init(allocator, hir.fns.len)?;
    errdefer objects.~init();
    for (entry of context.walk.uses) {
        if (!entry.binding.is_arguments_slot()) continue;
        const unit = bound.code_unit(entry.binding.slot_scope());
        const created: ArgumentsObject = if (hir.has_mapped_arguments(unit)) .Mapped else .Unmapped;
        switch (unit) {
            .File => objects.file = created,
            .Function fn_id => objects.functions.items[@as(usize, fn_id)] = created,
            .FieldInitializer member => objects.fields.append(member)?,
        }
    }
    sort_unique_u32(*objects.fields);
    return objects;
}

pub fn compute_forms(allocator: std.mem.Allocator, context: auto, arguments_objects: ArgumentsObjects, commonjs_mod: auto): std.array_list.Managed(@TypeOf(context.stored_form()))! {
    const hir = context.input.hir;
    const bound = context.input.bound;
    let forms = std.array_list.Managed(@TypeOf(context.stored_form())).init(allocator);
    errdefer forms.deinit();
    let sym_idx: u32 = 0;
    while (sym_idx < @as(u32, @intCast(bound.symbols.len))) : (sym_idx += 1) forms.append(compute_form(context, sym_idx, bound.binding_kind(sym_idx)))?;
    let fn_idx: u32 = 0;
    for (object of arguments_objects.functions.items) {
        if (object == .Mapped) {
            const unit = context.function_code_unit(fn_idx);
            let param_idx: u32 = 0;
            for (parameter of hir.fnAt(fn_idx).params.iter()) {
                const symbol = bound.declared_param_symbol(hir.paramAt(parameter).pat);
                if (bound.binding_kind(symbol) == .Parameter && bound.is_mapped_argument(hir, symbol, context.input.names_lie_on_object_prototype)) {
                    forms.items[@as(usize, symbol)] = context.mapped_argument_form(unit, param_idx);
                }
                param_idx += 1;
            }
        }
        fn_idx += 1;
    }
    if (arguments_objects.file == .Mapped) {
        for (pair of bound.runtime.redeclared_commonjs_variables()) {
            forms.items[@as(usize, pair[0])] = context.mapped_argument_form(context.file_code_unit(), commonjs_mod.wrapper_parameter_index(pair[1]));
        }
    }
    return forms;
}

pub fn normalize_uses(allocator: std.mem.Allocator, context: auto, forms: auto, arguments_objects: ArgumentsObjects, lexical_mod: auto): NormalizedUses! {
    const bound = context.input.bound;
    const walk = context.walk;
    const has_mapped_wrapper_parameters = arguments_objects.file == .Mapped;
    let uses = std.array_list.Managed(UseEntry).init(allocator);
    errdefer uses.deinit();
    uses.ensureTotalCapacity(walk.uses.len)?;
    let entry_captures = std.array_list.Managed(UseEntry).init(allocator);
    errdefer entry_captures.deinit();
    let is_in_order = true;

    for (entry of walk.uses) {
        const user = entry.user;
        const used = entry.binding;
        let is_kept = true;
        switch (used) {
            .Symbol sym => is_kept = forms[@as(usize, sym)] == .Stored && context.find_instance_field(sym) == null,
            .Slot s => { if (s.is_commonjs()) is_kept = !has_mapped_wrapper_parameters; }
        }
        let binding = used;
        if (!is_kept) {
            const norm_opt = normalize_one(context, forms, has_mapped_wrapper_parameters, user, used, lexical_mod);
            if (norm_opt == null) continue;
            binding = norm_opt.?;
            is_in_order = false;
        }
        if (binding.is_home_object_slot()) {
            if (function := context.scope_functions[@as(usize, binding.slot_scope())]) {
                entry_captures.append(UseEntry{ user: function, binding: binding.encode() })?;
            }
        }
        uses.append(UseEntry{ user: user, binding: binding.encode() })?;
    }

    let fn_idx: usize = 0;
    for (walked_opt of walk.function_of_fn) {
        if (arguments_objects.functions.items[fn_idx] == .Mapped) {
            if (walked := walked_opt) {
                uses.append(UseEntry{ user: walked, binding: context.callee_slot(bound.fns[fn_idx].scope).encode() })?;
                is_in_order = false;
            }
        }
        fn_idx += 1;
    }
    if (has_mapped_wrapper_parameters) {
        uses.append(UseEntry{ user: MODULE_BODY_FN, binding: context.callee_slot(context.file_scope).encode() })?;
        is_in_order = false;
    }

    let eval_uses = std.array_list.Managed(EvalUseEntry).init(allocator);
    errdefer eval_uses.deinit();
    for (eu of walk.eval_uses) {
        if (binding := normalize_one(context, forms, has_mapped_wrapper_parameters, eu.function, eu.binding, lexical_mod)) {
            eval_uses.append(EvalUseEntry{ function: eu.function, binding: binding.encode(), time: eu.time })?;
        }
    }
    sort_unique_eval_uses(*eval_uses);

    if (walk.evals_under_names_of_file.len > 0) {
        if (first_eval := bound.runtime.first_eval_scope()) {
            let variables = std.array_list.Managed(SymbolId).init(allocator);
            defer variables.deinit();
            let others = std.array_list.Managed(SymbolId).init(allocator);
            defer others.deinit();
            for (symbol of bound.ids(first_eval.names_of_file())) {
                if (forms[@as(usize, symbol)] == .Stored && context.is_module_level_scope[@as(usize, context.declaring_scope(symbol))]) {
                    variables.append(symbol)?;
                } else {
                    others.append(symbol)?;
                }
            }
            let is_body_met = std.array_list.Managed(bool).init(allocator);
            defer is_body_met.deinit();
            is_body_met.appendNTimes(false, walk.functions.len)?;
            let uses_of_names = std.array_list.Managed(UseEntry).init(allocator);
            defer uses_of_names.deinit();
            let eval_uses_of_names = std.array_list.Managed(EvalUseEntry).init(allocator);
            defer eval_uses_of_names.deinit();

            for (pair of walk.evals_under_names_of_file) {
                const function = pair[0];
                const time = pair[1];
                const body = context.module_bodies[@as(usize, function)];
                const already_met = is_body_met.items[@as(usize, body)];
                is_body_met.items[@as(usize, body)] = true;
                if (!already_met) {
                    for (symbol of variables.items) {
                        if (binding := normalize_one(context, forms, has_mapped_wrapper_parameters, function, context.symbol_ref(symbol), lexical_mod)) {
                            const enc = binding.encode();
                            uses_of_names.append(UseEntry{ user: function, binding: enc })?;
                            eval_uses_of_names.append(EvalUseEntry{ function: function, binding: enc, time: time })?;
                        }
                    }
                }
                for (symbol of others.items) {
                    if (binding := normalize_one(context, forms, has_mapped_wrapper_parameters, function, context.symbol_ref(symbol), lexical_mod)) {
                        const enc = binding.encode();
                        uses_of_names.append(UseEntry{ user: function, binding: enc })?;
                        eval_uses_of_names.append(EvalUseEntry{ function: function, binding: enc, time: time })?;
                    }
                }
            }
            sort_unique_eval_uses(*eval_uses_of_names);
            let merged_eval = merge_unique_eval_uses(allocator, eval_uses.items, eval_uses_of_names.items)?;
            eval_uses.deinit();
            eval_uses = merged_eval;
            if (is_in_order) {
                sort_unique_uses(*uses_of_names);
                let merged_uses = merge_unique_uses(allocator, uses.items, uses_of_names.items)?;
                uses.deinit();
                uses = merged_uses;
            } else {
                uses.appendSlice(uses_of_names.items)?;
            }
        }
    }
    if (!is_in_order) sort_unique_uses(*uses);

    let references = std.array_list.Managed(RefPair).init(allocator);
    errdefer references.deinit();
    for (ref_pair of walk.function_references) {
        if (walked := walk.function_of_fn[@as(usize, ref_pair[1])]) {
            if (walked != ref_pair[0]) references.append(RefPair{ user: ref_pair[0], target: walked })?;
        }
    }
    sort_unique_refs(*references);
    sort_unique_uses(*entry_captures);
    return NormalizedUses{ uses: uses, eval_uses: eval_uses, references: references, entry_captures: entry_captures };
}

fn normalize_one(context: auto, forms: auto, has_mapped_wrapper_parameters: bool, user: WalkedFunctionId, binding: auto, lexical_mod: auto): (@TypeOf(binding))? {
    switch (binding) {
        .Slot s => return if (has_mapped_wrapper_parameters && s.is_commonjs()) context.arguments_slot(s.scope) else normalize_binding(context, forms, user, binding, lexical_mod),
        .Symbol => return normalize_binding(context, forms, user, binding, lexical_mod),
    }
}

fn compute_form(context: auto, symbol: SymbolId, kind: auto): @TypeOf(context.stored_form()) {
    const input = context.input;
    const bound = input.bound;
    if (kind == .NoBinding) {
        if (container := find_container(context, symbol)) {
            if (bound.has_runtime_value(container) && bound.symbol_has_var_decl(symbol)) return context.container_member_form(container);
        }
        return context.not_a_value_form();
    }
    if (kind == .Import) return if (input.modules.import_binding(input.file, symbol) == .Unused) context.not_a_value_form() else context.import_form();
    if (container := find_container(context, symbol)) return context.container_member_form(container);
    if (kind == .FunctionName) return context.callee_form(bound.find_own_fn_decl(symbol).?);
    return context.stored_form();
}

fn find_container(context: auto, symbol: SymbolId): SymbolId? {
    const bound = context.input.bound;
    if (parent := bound.symbol(symbol).parent.some()) { if (parent != bound.file_symbol) return parent; }
    return null;
}

fn top_scope(context: auto, function: WalkedFunctionId): ScopeId {
    const bound = context.input.bound;
    switch (context.walk.functions[@as(usize, function)].key) {
        .ModuleBody => return context.file_scope,
        .Source src => return bound.fns[@as(usize, src.function)].scope,
        .ImplicitConstructor cls, .InstanceInitializer cls, .StaticInitializer cls => return bound.class_scope[@as(usize, cls.class_id)],
        .AccessorGetter acc => return bound.class_scope[@as(usize, bound.member_class(acc.member).?)],
        .AccessorSetter acc => return bound.class_scope[@as(usize, bound.member_class(acc.member).?)],
        .PrivateNameTest acc => return bound.class_scope[@as(usize, bound.member_class(acc.member).?)],
        else => unreachable,
    }
}

fn normalize_binding(context: auto, forms: auto, user: WalkedFunctionId, binding: auto, lexical_mod: auto): (@TypeOf(binding))? {
    const bound = context.input.bound;
    const walk = context.walk;
    let symbol: SymbolId = 0;
    switch (binding) {
        .Symbol sym => symbol = sym,
        .Slot => return binding,
    }
    while (true) {
        switch (forms[@as(usize, symbol)]) {
            .ContainerMember cm => symbol = lexical_mod.find_container_binding(bound, top_scope(context, user), cm.container),
            .Import => return if (context.is_read_through_instance(symbol)) context.instance_slot() else null,
            .NotAValue => return null,
            .Callee cal => {
                const walked_opt = walk.function_of_fn[@as(usize, cal.function)];
                if (walked_opt == null) return null;
                if (creator := walk.functions[@as(usize, walked_opt.?)].creator) { if (creator == user) return null; }
                return context.callee_slot(bound.fns[@as(usize, cal.function)].scope);
            }
            .MappedArgument ma => return context.arguments_slot(bound.top_scope(context.input.hir, ma.unit)),
            .Stored => return if (context.find_instance_field(symbol) != null) context.instance_slot() else context.symbol_ref(symbol),
        }
    }
}

fn less_u32(_ctx: void, a: u32, b: u32): bool { * = _ctx; return a < b; }
fn less_use(_ctx: void, a: UseEntry, b: UseEntry): bool { * = _ctx; return if (a.user != b.user) a.user < b.user else a.binding < b.binding; }
fn less_eval_use(_ctx: void, a: EvalUseEntry, b: EvalUseEntry): bool {
    * = _ctx;
    if (a.function != b.function) return a.function < b.function;
    return if (a.binding != b.binding) a.binding < b.binding else a.time < b.time;
}
fn less_ref(_ctx: void, a: RefPair, b: RefPair): bool { * = _ctx; return if (a.user != b.user) a.user < b.user else a.target < b.target; }

fn sort_unique_u32(list: *std.array_list.Managed(u32)) {
    const ctx: void = undefined;
    std.mem.sort(u32, list.items, ctx, less_u32);
    if (list.items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) { if (list.items[r] != list.items[w - 1]) { list.items[w] = list.items[r]; w += 1; } }
    list.shrinkRetainingCapacity(w);
}

fn sort_unique_uses(list: *std.array_list.Managed(UseEntry)) {
    const ctx: void = undefined;
    std.mem.sort(UseEntry, list.items, ctx, less_use);
    if (list.items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (list.items[r].user != list.items[w - 1].user || list.items[r].binding != list.items[w - 1].binding) { list.items[w] = list.items[r]; w += 1; }
    }
    list.shrinkRetainingCapacity(w);
}

fn sort_unique_eval_uses(list: *std.array_list.Managed(EvalUseEntry)) {
    const ctx: void = undefined;
    std.mem.sort(EvalUseEntry, list.items, ctx, less_eval_use);
    if (list.items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        const p = list.items[w - 1];
        const c = list.items[r];
        if (c.function != p.function || c.binding != p.binding || c.time != p.time) { list.items[w] = c; w += 1; }
    }
    list.shrinkRetainingCapacity(w);
}

fn sort_unique_refs(list: *std.array_list.Managed(RefPair)) {
    const ctx: void = undefined;
    std.mem.sort(RefPair, list.items, ctx, less_ref);
    if (list.items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (list.items[r].user != list.items[w - 1].user || list.items[r].target != list.items[w - 1].target) { list.items[w] = list.items[r]; w += 1; }
    }
    list.shrinkRetainingCapacity(w);
}

fn merge_unique_uses(allocator: std.mem.Allocator, a: []const UseEntry, b: []const UseEntry): std.array_list.Managed(UseEntry)! {
    let out = std.array_list.Managed(UseEntry).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(a.len + b.len)?;
    let i: usize = 0;
    let j: usize = 0;
    while (i < a.len && j < b.len) {
        if (less_use(undefined, a[i], b[j])) { out.append(a[i])?; i += 1; }
        else if (less_use(undefined, b[j], a[i])) { out.append(b[j])?; j += 1; }
        else { out.append(a[i])?; i += 1; j += 1; }
    }
    out.appendSlice(a[i..])?;
    out.appendSlice(b[j..])?;
    return out;
}

fn merge_unique_eval_uses(allocator: std.mem.Allocator, a: []const EvalUseEntry, b: []const EvalUseEntry): std.array_list.Managed(EvalUseEntry)! {
    let out = std.array_list.Managed(EvalUseEntry).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(a.len + b.len)?;
    let i: usize = 0;
    let j: usize = 0;
    while (i < a.len && j < b.len) {
        if (less_eval_use(undefined, a[i], b[j])) { out.append(a[i])?; i += 1; }
        else if (less_eval_use(undefined, b[j], a[i])) { out.append(b[j])?; j += 1; }
        else { out.append(a[i])?; i += 1; j += 1; }
    }
    out.appendSlice(a[i..])?;
    out.appendSlice(b[j..])?;
    return out;
}
