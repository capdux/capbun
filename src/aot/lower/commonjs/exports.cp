// Source: bun-v1.5.0 src/aot/lower/commonjs/exports.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const NullishAccess = ir_generated.NullishAccess;
pub const BlockId = ir_ids.BlockId;
pub const ModuleId = ir_ids.ModuleId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const TypeId = ir_ids.TypeId;
pub const ValueId = ir_ids.ValueId;
pub const VariableId = ir_ids.VariableId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const VariableKey = ir_keys.VariableKey;
pub const TypeTable = ir_types.TypeTable;

pub const Atom = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const ScopeId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const SyntheticExportId = u32;

pub struct ExportHolder {
    value: ValueId,
    member: Atom?,
}

pub struct ModuleMemberPair {
    value: ValueId,
    base: ValueId,
}

pub struct ExportsStorePair {
    module_ref: u64,
    value: ExprId,
}

pub struct PlainStorePair {
    target: ExprId,
    value: ExprId,
}

pub struct ExportStoreItem {
    export_id: SyntheticExportId,
    value: ValueId,
}

pub struct CopiedSpreadItem {
    place: usize,
    required: ExprId,
}

pub struct AskedExport {
    file: FileId,
    name: Atom,
}

pub struct ExportStoreList {
    items: std.array_list.Managed(ExportStoreItem),
    static fn init(allocator: std.mem.Allocator): ExportStoreList {
        return ExportStoreList{
            items: std.array_list.Managed(ExportStoreItem).init(allocator),
        };
    }
    ~init() { _.items.deinit(); }
}

pub struct CopiedSpreadList {
    items: std.array_list.Managed(CopiedSpreadItem),
    static fn init(allocator: std.mem.Allocator): CopiedSpreadList {
        return CopiedSpreadList{
            items: std.array_list.Managed(CopiedSpreadItem).init(allocator),
        };
    }
    ~init() { _.items.deinit(); }
}

pub fn ensure_exports_variable(file: auto, module_ref: auto): VariableId? {
    const key: VariableKey = switch (module_ref) {
        .File file_id => VariableKey.makeModuleExports(file_id),
        .Inner inner => VariableKey.makeInnerModuleExports(inner.file, inner.callback),
        else => return null,
    };
    return file.ensure_variable(key);
}

pub fn ensure_whole_exports_variable(file: auto, module_ref: auto): VariableId? {
    return switch (file.inputs.modules.shape(module_ref)) {
        .Value, .AsToday => ensure_exports_variable(file, module_ref),
        .EsModule, .Names => null,
    };
}

fn top_scope_of(file: auto, key: FunctionKey): ScopeId? {
    const bound = file.bound;
    return switch (key) {
        .Source source => bound.fns[source.function].scope,
        .ImplicitConstructor, .InstanceInitializer, .StaticInitializer => |cls| bound.class_scope[cls.cls],
        .AccessorGetter, .AccessorSetter, .PrivateNameTest => |acc| blk: {
            if (cls := bound.member_class(acc.member)) { break :blk bound.class_scope[cls]; }
            break :blk null;
        },
        else => null,
    };
}

fn reads_exports_from_module_object(file: auto, module_ref: auto): bool {
    const modules = file.inputs.modules;
    return switch (module_ref) {
        .Inner inner => blk: {
            if (info := modules.wrapped().of_callback(inner.file, inner.callback)) {
                break :blk info.module_variable != null;
            }
            break :blk false;
        },
        else => modules.commonjs().uses_module_object(module_ref),
    };
}

pub fn find_view(file: auto, expression: ExprId, comptime ViewT: type): ViewT? {
    const modules = file.inputs.modules;
    const expr = file.hir.exprAt(expression);
    switch (expr.kind) {
        .Ident => {
            switch (file.bound.binding(expression)) {
                .Symbol symbol => return modules.holder(file.file, symbol),
                .CommonJs, .Arguments, .Free => return null,
            }
        }
        .Call => {
            if (site := modules.site(file.file, expression)) {
                switch (site) {
                    .Evaluate ev => {
                        return switch (modules.shape(ev.target)) {
                            .EsModule => modules.makeNamespaceView(ev.target),
                            .Names, .Value, .AsToday => modules.makeExportsView(ev.target),
                        };
                    }
                    .AsToday => return null,
                }
            }
            return null;
        }
        else => return null,
    }
}

pub fn is_literal_of_bodies(file: auto, expression: ExprId): bool {
    const wrapped = file.inputs.modules.wrapped();
    return wrapped.is_literal_of_bodies(file.file, expression);
}

pub fn inner_parameters(file: auto, callback: FnId): [2](SymbolId?) {
    if (inner := file.inputs.modules.wrapped().of_callback(file.file, callback)) {
        const res: [2](SymbolId?) = [ inner.exports_parameter, inner.module_parameter ];
        return res;
    }
    const empty: [2](SymbolId?) = [ null, null ];
    return empty;
}

fn names_symbol(file: auto, name: ExprId, symbol_opt: SymbolId?): bool {
    const expr = file.hir.exprAt(name);
    switch (expr.kind) {
        .Ident => {
            if (symbol := symbol_opt) { return file.bound.binding_is_symbol(name, symbol); }
            return false;
        }
        else => return false,
    }
}

fn find_described_value(file: auto, descriptor: ExprId, mods: auto): ExprId? {
    const written_opt = mods.written_descriptor_read(file.hir, file.decisions(), descriptor);
    if (written := written_opt) {
        switch (written.part) {
            .Data data => return data.value,
            .Accessor => return null,
        }
    }
    return null;
}

pub fn passes_namespace_to(file: auto, access: ExprId): bool {
    if (binding := file.inputs.modules.member_binding(file.file, access)) {
        switch (binding) {
            .Variable called => return file.inputs.modules.is_given_namespace(called),
            else => return true,
        }
    }
    return false;
}

pub fn is_awaited_import(file: auto, expression: ExprId): bool {
    const inner = file.skip_type_syntax(expression);
    return switch (file.hir.exprAt(inner).kind) {
        .Await => true,
        else => false,
    };
}

pub fn find_destructured_module(file: auto, source_expr: ExprId, comptime ModRefT: type): ModRefT? {
    const source = file.skip_type_syntax(source_expr);
    const modules = file.inputs.modules;
    switch (file.hir.exprAt(source).kind) {
        .Ident => return modules.module_of_destructured_holder(file.file, source),
        .Call => {
            if (site := modules.site(file.file, source)) {
                switch (site) {
                    .Evaluate ev => {
                        if (!modules.is_site_read_as_value(file.file, source)) { return ev.target; }
                        return null;
                    }
                    .AsToday => return null,
                }
            }
            return null;
        }
        else => return null,
    }
}

pub fn current_module(lowering: auto, comptime ModRefT: type): ModRefT {
    const file = lowering.file;
    const modules = file.inputs.modules;
    const own_file = modules.makeFileModuleRef(file.file);
    if (modules.inner_modules(file.file).len == 0) { return own_file; }
    switch (lowering.key) {
        .ModuleRequest req => {
            if (requester := modules.find_requester(file.file, req.call)) { return requester; }
            return own_file;
        }
        else => {},
    }
    let next = top_scope_of(file, lowering.key);
    while (scope := next) {
        switch (file.bound.code_unit(scope)) {
            .Function func_id => {
                if (inner := modules.inner_module(file.file, func_id)) { return inner; }
            }
            else => {},
        }
        next = file.bound.runtime_parent_scope(file.hir, scope);
    }
    return own_file;
}

pub fn current_module_id(lowering: auto, comptime ModRefT: type): ModuleId {
    const module_ref = current_module(lowering, ModRefT);
    return lowering.file.fragment.declare_module(module_ref);
}

pub fn drops_returned_value(lowering: auto): bool {
    switch (lowering.key) {
        .ModuleBody => return lowering.file.body_form() == .Plain,
        else => return is_module_body(lowering),
    }
}

pub fn is_module_body(lowering: auto): bool {
    const file = lowering.file;
    switch (lowering.key) {
        .ModuleBody => return true,
        .Source source => { return file.inputs.modules.inner_module(file.file, source.function) != null; }
        else => return false,
    }
}

pub fn get_own_exports(lowering: auto): ValueId {
    const own_file = lowering.file.inputs.modules.makeFileModuleRef(lowering.file.file);
    const variable = ensure_exports_variable(lowering.file, own_file).?;
    return lowering.builder.get_module_variable(variable);
}

pub fn read_imported_name(lowering: auto, module_ref: auto, name: Atom, mods: auto): ValueId? {
    const modules = lowering.file.inputs.modules;
    if (name == mods.known.default) {
        const marker = modules.marker_for_imports(module_ref);
        if (marker == null || marker.? != .Present) { return emit_module_value(lowering, module_ref, mods); }
    }
    return read_named_export(lowering, module_ref, name, mods);
}

pub fn read_name_at_link(lowering: auto, module_ref: auto, name: Atom, mods: auto): ValueId? {
    const modules = lowering.file.inputs.modules;
    const marker = modules.marker(module_ref);
    const is_module_value = name == mods.known.default && (marker == null || marker.? != .Present);
    const returned = modules.commonjs().member_behind_getter(module_ref, name);
    let bound_symbol_opt = mods.none_symbol_ref();
    if (!is_module_value) {
        if (member := returned) {
            switch (member) {
                .Binding sym => { bound_symbol_opt = sym; }
                else => {},
            }
        }
    }
    if (bound_symbol_opt == null) {
        const value_opt = read_imported_name(lowering, module_ref, name, mods);
        if (value := value_opt) {
            const import_marker = modules.marker_for_imports(module_ref);
            const may_be_missing = name == mods.known.default
                && import_marker != null
                && import_marker.? == .Present
                && !modules.commonjs().has_names(module_ref);
            if (may_be_missing) { return put_module_in_place_of_missing_default(lowering, module_ref, value, mods); }
            return value;
        }
        return null;
    }
    const symbol = bound_symbol_opt.?;
    const value: ValueId = if (symbol.file == lowering.file.file)
        lowering.get_stored(mods.make_symbol_binding_ref(symbol.id))
    else blk: {
        const variable = lowering.file.ensure_variable(VariableKey.makeSymbol(symbol));
        break :blk lowering.builder.get_module_variable(variable);
    };
    const result = lowering.builder.create_variable(null);
    const join = lowering.create_block();
    const split = lowering.split_on_type(value, TypeTable.ABSENT);
    lowering.builder.switch_to(split.taken);
    const undef = lowering.builder.@"undefined"();
    lowering.builder.write_variable(result, undef);
    lowering.jump(join);
    lowering.builder.switch_to(split.not_taken);
    lowering.builder.write_variable(result, split.not_taken_value);
    lowering.jump(join);
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

/// Where another file has deleted the `default` of a file with `__esModule`, an import of it is the exports.
fn put_module_in_place_of_missing_default(lowering: auto, module_ref: auto, value: ValueId, mods: auto): ValueId {
    const result = lowering.builder.create_variable(null);
    const join = lowering.create_block();
    const split = lowering.split_on_type(value, TypeTable.UNDEFINED);
    lowering.builder.switch_to(split.not_taken);
    lowering.builder.write_variable(result, split.not_taken_value);
    lowering.jump(join);
    lowering.builder.switch_to(split.taken);
    const undef = lowering.builder.@"undefined"();
    lowering.builder.write_variable(result, undef);
    if (object := emit_module_value(lowering, module_ref, mods)) {
        const is_object = lowering.builder.type_test(object, TypeTable.OBJECT);
        lowering.go_on_if(is_object, true, join);
        const default_name = lowering.file.intern_atom(mods.known.default);
        const name_val = lowering.builder.string(default_name);
        const has_name = lowering.emit_own_property_test(object, name_val);
        lowering.go_on_if(has_name, false, join);
        lowering.builder.write_variable(result, object);
    }
    lowering.jump(join);
    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

pub fn read_named_export(lowering: auto, module_ref: auto, name: Atom, mods: auto): ValueId? {
    const modules = lowering.file.inputs.modules;
    const member_opt = modules.member_named(module_ref, name);
    if (member_opt == null) {
        const binding_opt = modules.binding_of_member_named(module_ref, name);
        if (binding := binding_opt) {
            const asked: AskedExport? = switch (module_ref) {
                .File file_id => AskedExport{ file: file_id, name: name },
                else => null,
            };
            const interned = lowering.file.intern_atom(name);
            return mods.module.emit_binding_asked_by_call(lowering, binding, interned, asked);
        }
        return null;
    }
    const member = member_opt.?;
    switch (member) {
        .Undefined => return null,
        .Binding symbol => {
            const reaches_mock = switch (module_ref) {
                .File file_id => modules.reaches_mock(file_id),
                else => false,
            };
            if (symbol.file != lowering.file.file && reaches_mock) {
                const files = lowering.file.queries.files();
                const declared_atom = files.bound(symbol.file).symbol(symbol.id).name;
                const declared = lowering.file.intern_atom(declared_atom);
                const asked: AskedExport? = switch (module_ref) {
                    .File file_id => AskedExport{ file: file_id, name: name },
                    else => null,
                };
                const binding = mods.make_import_binding_variable(symbol);
                return mods.module.emit_binding_asked_by_call(lowering, binding, declared, asked);
            }
        }
        else => {},
    }
    if (val := emit_member_read(lowering, member)) { return val; }
    if (object := emit_module_value(lowering, module_ref, mods)) { return lowering.emit_named_read(object, name); }
    return null;
}

fn is_stored_for(lowering: auto, holder: SymbolId, mods: auto): bool {
    const binding = mods.make_symbol_binding_ref(holder);
    if (lowering.scopes.find_local(binding) != null) { return true; }
    const captures = lowering.file.scopes.captures(lowering.key);
    if (mods.captures_contains_value(captures, binding)) { return true; }
    if (placement := lowering.file.scopes.placement(binding)) {
        return switch (placement.storage) {
            .Field, .Variable, .Instance => true,
            .Local => false,
        };
    }
    return false;
}

pub fn lower_root(lowering: auto, access: ExprId, mods: auto): ExportHolder? {
    const hir = lowering.file.hir;
    let root = access;
    let first_key = mods.none_member_key();
    while (pair := hir.member_key(root)) {
        root = lowering.file.skip_type_syntax(pair.object);
        first_key = pair.key;
    }
    const root_expr = hir.exprAt(root);
    switch (root_expr.kind) {
        .Call, .Await => {
            lowering.lower_expression_for_effect(root);
            return null;
        }
        .Ident => {},
        else => return null,
    }
    const holder: SymbolId = switch (lowering.file.bound.binding(root)) {
        .Symbol sym => sym,
        else => return null,
    };
    const is_read = if (lowering.file.inputs.modules.holder(lowering.file.file, holder) != null)
        is_stored_for(lowering, holder, mods)
    else
        lowering.file.scopes.form(holder) == .Stored && !is_inner_parameter(lowering, holder, mods);
    if (!is_read) { return null; }
    lowering.set_position(root_expr.pos);
    const value = lowering.lower_identifier(root);
    switch (lowering.file.bound.initial_state(holder)) {
        .Undefined => {
            let member_atom: Atom? = null;
            if (key := first_key) {
                switch (key) {
                    .Name name_atom => { member_atom = lowering.file.intern_atom(name_atom); }
                    else => {},
                }
            }
            return ExportHolder{ value: value, member: member_atom };
        }
        .Uninitialized, .Initialized => return null,
    }
}

pub fn test_holder(lowering: auto, holder_opt: ExportHolder?, access: NullishAccess) {
    if (holder := holder_opt) { lowering.builder.require_object_coercible(holder.value, access, holder.member); }
}

fn check_holder(lowering: auto, access: ExprId, holder_opt: ExportHolder?) {
    if (holder_opt != null) {
        lowering.report_at_member(access);
        test_holder(lowering, holder_opt, NullishAccess.Read);
    }
}

pub fn check_member_root(lowering: auto, access: ExprId, mods: auto) {
    const holder = lower_root(lowering, access, mods);
    check_holder(lowering, access, holder);
}

pub fn lower_export_member(lowering: auto, access: ExprId, mods: auto): ValueId? {
    const member_opt = lowering.file.inputs.modules.member(lowering.file.file, access);
    if (member_opt == null) return null;
    const member = member_opt.?;
    if (member == .OnObject) {
        if (behind := lower_member_behind_getters(lowering, access, mods)) { return behind.value; }
    }
    let namespace_opt = mods.none_module_ref();
    if (member == .OnObject) {
        if (view := find_receiver_view(lowering, access, mods, mods.View)) {
            switch (view) {
                .Namespace mod_ref => { namespace_opt = mod_ref; }
                .Exports => return null,
            }
        } else { return null; }
    }
    const position = lowering.file.hir.exprAt(access).pos;
    const holder = lower_root(lowering, access, mods);
    check_holder(lowering, access, holder);
    lowering.set_position(position);
    if (ns_mod := namespace_opt) {
        if (pair := lowering.file.hir.member_key(access)) {
            const object = emit_evaluated_namespace(lowering, ns_mod);
            const name = lowering.lower_member_key(pair.key);
            return mods.member.emit_member_read(lowering, access, object, name);
        }
        return null;
    }
    return emit_member_read(lowering, member);
}

fn has_module_variable(lowering: auto, symbol: SymbolId, mods: auto): bool {
    const binding = mods.make_symbol_binding_ref(symbol);
    if (placement := lowering.file.scopes.placement(binding)) {
        return switch (placement.storage) {
            .Variable => true,
            else => false,
        };
    }
    return false;
}

/// `barrel.f`, where the exports have the getter `() => a.f` for good, and the exports. The getter throws while its
/// variable `a` is unset: the read as written throws the same error there.
pub fn lower_member_behind_getters(lowering: auto, access: ExprId, mods: auto): ModuleMemberPair? {
    const own_file = lowering.file.file;
    const found_opt = lowering.file.inputs.modules.member_behind_getters(own_file, access);
    if (found_opt == null) return null;
    const found = found_opt.?;
    const access_expr = lowering.file.hir.exprAt(access);
    const is_outside_chain = switch (access_expr.kind) {
        .Dot dot => dot.chain == .No,
        .Index idx => idx.chain == .No,
        else => false,
    };
    if (!is_outside_chain) return null;
    let all_holders_in_vars = true;
    for (holder of found.holders) {
        if (!has_module_variable(lowering, holder.id, mods)) {
            all_holders_in_vars = false;
            break;
        }
    }
    if (!all_holders_in_vars) return null;
    switch (found.member) {
        .Binding sym => {
            if (sym.file == own_file && !has_module_variable(lowering, sym.id, mods)) { return null; }
        }
        else => {},
    }
    const pair_opt = lowering.file.hir.member_key(access);
    if (pair_opt == null) return null;
    const object = lowering.file.skip_type_syntax(pair_opt.?.object);
    let may_be_undefined = false;
    switch (lowering.file.hir.exprAt(object).kind) {
        .Ident => {
            may_be_undefined = switch (lowering.file.bound.binding(object)) {
                .Symbol holder => lowering.file.bound.initial_state(holder) == .Undefined,
                .CommonJs, .Arguments, .Free => true,
            };
        }
        else => {},
    }
    const operands = mods.member.lower_member_operands(lowering, access, null);
    const base = operands.base;
    const property = operands.property;
    lowering.set_position(access_expr.pos);
    if (!may_be_undefined && found.holders.len == 0) {
        if (val := emit_member_read(lowering, found.member)) {
            return ModuleMemberPair{ value: val, base: base };
        }
        return null;
    }
    const as_written = lowering.create_unlikely_block();
    if (may_be_undefined) { leave_if_unset(lowering, base, TypeTable.UNDEFINED, as_written); }
    for (holder of found.holders) {
        const variable = lowering.file.ensure_variable(VariableKey.makeSymbol(holder));
        const held = lowering.builder.get_module_variable(variable);
        const unset: TypeId = switch (lowering.file.bound.initial_state(holder.id)) {
            .Undefined => TypeTable.UNDEFINED,
            .Uninitialized, .Initialized => TypeTable.ABSENT,
        };
        leave_if_unset(lowering, held, unset, as_written);
    }
    const value_opt = emit_member_read(lowering, found.member);
    if (value_opt == null) return null;
    const value = value_opt.?;
    const done = lowering.create_block();
    lowering.jump(done);
    lowering.continue_in(as_written);
    const thrown = mods.member.emit_member_read(lowering, access, base, property);
    lowering.builder.throw(thrown);
    lowering.continue_in(done);
    return ModuleMemberPair{ value: value, base: base };
}

fn leave_if_unset(lowering: auto, value: ValueId, unset: TypeId, exit: BlockId) {
    const split = lowering.split_on_type(value, unset);
    lowering.builder.switch_to(split.taken);
    lowering.jump(exit);
    lowering.builder.switch_to(split.not_taken);
}

fn emit_evaluated_namespace(lowering: auto, module_ref: auto): ValueId {
    return lowering.emit_namespace_asked_by_name(module_ref);
}

fn find_receiver_view(lowering: auto, access: ExprId, mods: auto, comptime ViewT: type): ViewT? {
    const file = lowering.file;
    const pair_opt = file.hir.member_key(access);
    if (pair_opt == null) return null;
    const object = file.skip_type_syntax(pair_opt.?.object);
    if (view := find_view(file, object, ViewT)) { return view; }
    if (exp_mod := find_exports_mention(lowering, object, mods, mods.ModuleRef)) {
        return file.inputs.modules.makeExportsView(exp_mod);
    }
    return null;
}

pub fn lower_export_receiver(lowering: auto, access: ExprId, mods: auto): ValueId {
    let receiver: ValueId? = null;
    if (view := find_receiver_view(lowering, access, mods, mods.View)) {
        switch (view) {
            .Namespace mod_ref => {
                if (!lowering.file.inputs.modules.is_left_out(mod_ref)) {
                    receiver = emit_evaluated_namespace(lowering, mod_ref);
                }
            }
            .Exports mod_ref => { receiver = emit_module_value(lowering, mod_ref, mods); }
        }
    } else { receiver = lower_object_that_stands_for_no_module(lowering, access); }
    if (val := receiver) return val;
    return lowering.builder.@"undefined"();
}

fn lower_object_that_stands_for_no_module(lowering: auto, access: ExprId): ValueId? {
    const file = lowering.file;
    const member_opt = file.inputs.modules.member(file.file, access);
    if (member_opt == null) return null;
    const bound_sym = switch (member_opt.?) {
        .Binding sym => sym,
        else => return null,
    };
    const pair_opt = file.hir.member_key(access);
    if (pair_opt == null) return null;
    const object = file.skip_type_syntax(pair_opt.?.object);
    switch (file.hir.exprAt(object).kind) {
        .Ident => {},
        else => return null,
    }
    const symbol: SymbolId = switch (file.bound.binding(object)) {
        .Symbol sym => sym,
        else => return null,
    };
    if (bound_sym.file != file.file || file.scopes.form(symbol) != .Stored) { return null; }
    return lowering.lower_identifier(object);
}

fn is_inner_parameter(lowering: auto, symbol: SymbolId, mods: auto): bool {
    const cur = current_module(lowering, mods.ModuleRef);
    switch (cur) {
        .Inner inner => {
            const params = inner_parameters(lowering.file, inner.callback);
            if (p0 := params[0]) { if (p0 == symbol) return true; }
            if (p1 := params[1]) { if (p1 == symbol) return true; }
            return false;
        }
        else => return false,
    }
}

fn find_module_exports_access(lowering: auto, access: ExprId, mods: auto, comptime ModRefT: type): ModRefT? {
    const file = lowering.file;
    const pair_opt = file.hir.member_key(access);
    if (pair_opt == null) return null;
    const pair = pair_opt.?;
    const is_named_exports = switch (pair.key) {
        .Name atom => atom == mods.known.exports,
        else => false,
    };
    const is_in_plain_body = file.body_form() == .Plain;
    if (!is_named_exports && !is_in_plain_body) { return null; }
    const cur = current_module(lowering, ModRefT);
    switch (cur) {
        .Inner inner => {
            const object = file.skip_type_syntax(pair.object);
            const params = inner_parameters(file, inner.callback);
            if (is_named_exports && names_symbol(file, object, params[1])) { return cur; }
            return null;
        }
        .File => {
            if (is_in_plain_body && !lowering.is_function_of_file_that_runs_again()) {
                if (resolved := file.builtins.of_pure_expr(access)) {
                    switch (resolved) {
                        .Builtin path => {
                            if (path.id == BuiltinId.ModuleObjectExports) { return cur; }
                        }
                        else => {},
                    }
                }
            }
            return null;
        }
        else => return null,
    }
}

fn find_exports_mention(lowering: auto, expression: ExprId, mods: auto, comptime ModRefT: type): ModRefT? {
    const file = lowering.file;
    if (mod_ref := find_module_exports_access(lowering, expression, mods, ModRefT)) { return mod_ref; }
    const cur = current_module(lowering, ModRefT);
    const kind = file.hir.exprAt(expression).kind;
    let is_mention = false;
    switch (cur) {
        .Inner inner => {
            switch (kind) {
                .Ident => {
                    const params = inner_parameters(file, inner.callback);
                    is_mention = names_symbol(file, expression, params[0]);
                }
                else => {},
            }
        }
        .File => {
            switch (kind) {
                .Ident => {
                    const is_cjs_exports = switch (file.bound.binding(expression)) {
                        .CommonJs v => v == .Exports,
                        else => false,
                    };
                    const builtin_opt = file.builtins.builtin_of_expression(expression);
                    const is_builtin_exports = builtin_opt != null && builtin_opt.? == BuiltinId.ModuleObjectExports;
                    is_mention = file.body_form() == .Plain && (is_cjs_exports || is_builtin_exports);
                }
                .This => { is_mention = file.body_form() == .Plain && lowering.is_this_of_module(); }
                else => {},
            }
        }
        else => {},
    }
    if (is_mention) return cur;
    return null;
}

pub fn try_lower_mention(lowering: auto, expression: ExprId, mods: auto): ValueId? {
    if (val := lowering.try_lower_module_field(expression)) { return val; }
    const expr_opt = lowering.file.hir.getExpr(expression);
    if (expr_opt == null) return null;
    const kind = expr_opt.?.kind;
    const is_member = switch (kind) {
        .Dot, .Index => true,
        else => false,
    };
    if (is_member) {
        if (mod_ref := find_module_exports_access(lowering, expression, mods, mods.ModuleRef)) {
            if (val := emit_module_value(lowering, mod_ref, mods)) { return val; }
            return lowering.builder.boolean(true);
        }
    }
    const is_ident = switch (kind) {
        .Ident => true,
        else => false,
    };
    if (!is_ident || lowering.file.body_form() != .Plain) { return null; }
    switch (lowering.file.bound.binding(expression)) {
        .CommonJs variable => return lowering.get_commonjs_variable(variable),
        .Symbol, .Arguments, .Free => return null,
    }
}

fn lower_module_exports_reference(lowering: auto, access: ExprId, mods: auto, comptime RefT: type): RefT? {
    const mod_opt = find_module_exports_access(lowering, access, mods, mods.ModuleRef);
    if (mod_opt == null) return null;
    const mod_ref = mod_opt.?;
    if (reads_exports_from_module_object(lowering.file, mod_ref)) { return null; }
    const holder: ExportHolder? = null;
    if (variable := ensure_whole_exports_variable(lowering.file, mod_ref)) {
        return mods.make_module_variable_reference(variable, holder);
    }
    return mods.make_discarded_reference(holder);
}

pub fn try_lower_exports_deletion(lowering: auto, access: ExprId, mods: auto): ValueId? {
    const mod_opt = find_module_exports_access(lowering, access, mods, mods.ModuleRef);
    if (mod_opt == null) return null;
    const mod_ref = mod_opt.?;
    if (reads_exports_from_module_object(lowering.file, mod_ref)) { return null; }
    const variable_opt = ensure_whole_exports_variable(lowering.file, mod_ref);
    if (variable_opt == null) return null;
    const undef = lowering.builder.@"undefined"();
    lowering.builder.put_module_variable(variable_opt.?, undef);
    return lowering.builder.boolean(true);
}

pub fn try_lower_export_definition(lowering: auto, call: ExprId, mods: auto): ValueId? {
    const hir = lowering.file.hir;
    const call_expr = hir.exprAt(call);
    const site = switch (call_expr.kind) {
        .Call s => s,
        else => return null,
    };
    const arguments = hir.callAt(site).args;
    if (arguments.len != 3) { return null; }
    const member_opt = find_bound_member(lowering.file, call, mods.Member);
    if (member_opt == null) return null;
    const member = member_opt.?;
    const described = find_described_value(lowering.file, hir.id_at(arguments, 2), mods);
    const is_lowered_here = switch (member) {
        .Variable => described != null,
        .Undefined, .Marker => true,
        else => false,
    };
    if (is_lowered_here) {
        const callee = lowering.file.skip_type_syntax(hir.callAt(site).callee);
        lowering.lower_read_of_locked_path(callee);
    }
    switch (member) {
        .Variable export_id => {
            if (desc := described) {
                const key = mods.make_constant_property_name(lowering.file.name_key(mods.known.value));
                const value = lowering.lower_named_evaluation(desc, key);
                lowering.set_position(call_expr.pos);
                const var_key = VariableKey.makeSyntheticExport(export_id);
                const variable = lowering.file.ensure_variable(var_key);
                lowering.builder.put_module_variable(variable, value);
            } else { return null; }
        }
        .Undefined, .Marker => {
            if (desc := described) { lower_unread_value(lowering, desc, mods.known.value, mods); }
        }
        .Copy, .Binding, .OnObject => return null,
    }
    return lowering.builder.boolean(true);
}

fn lower_unread_value(lowering: auto, value: ExprId, key: Atom, mods: auto) {
    const inner = lowering.file.skip_type_syntax(value);
    switch (lowering.file.hir.exprAt(inner).kind) {
        .Class => {
            if (!lowering.file.decisions().is_truthy_without_effects(value)) {
                const prop_key = mods.make_constant_property_name(lowering.file.name_key(key));
                * = lowering.lower_named_evaluation(value, prop_key);
                return;
            }
            lowering.lower_taken_value_for_effect(value);
        }
        else => lowering.lower_taken_value_for_effect(value),
    }
}

fn find_exports_store(lowering: auto, expression: ExprId, mods: auto, comptime StoreT: type): StoreT? {
    const file = lowering.file;
    const first_opt = find_plain_store(file, expression);
    if (first_opt == null) return null;
    const first = first_opt.?;
    if (mod_ref := find_module_exports_access(lowering, first.target, mods, mods.ModuleRef)) {
        return mods.some_exports_store(mod_ref, first.value);
    }
    const inner_opt = find_plain_store(file, first.value);
    if (inner_opt == null) return null;
    const inner = inner_opt.?;
    const mod_opt = find_module_exports_access(lowering, inner.target, mods, mods.ModuleRef);
    if (mod_opt == null) return null;
    const mod_ref = mod_opt.?;
    const is_ident = switch (file.hir.exprAt(first.target).kind) {
        .Ident => true,
        else => false,
    };
    if (is_ident) {
        if (mention := find_exports_mention(lowering, first.target, mods, mods.ModuleRef)) {
            if (mods.module_ref_eql(mention, mod_ref)) { return mods.some_exports_store(mod_ref, inner.value); }
        }
    }
    return null;
}

pub fn try_lower_export_assignment(allocator: std.mem.Allocator, lowering: auto, literal: ExprId, mods: auto): bool! {
    const own_file = lowering.file.inputs.modules.makeFileModuleRef(lowering.file.file);
    return try_lower_exported_literal(allocator, lowering, own_file, literal, mods);
}

fn try_lower_exported_literal(allocator: std.mem.Allocator, lowering: auto, module_ref: auto, literal_expr: ExprId, mods: auto): bool! {
    const hir = lowering.file.hir;
    switch (lowering.file.inputs.modules.shape(module_ref)) {
        .Names => {},
        .Value, .EsModule, .AsToday => return false,
    }
    let literal = lowering.file.skip_type_syntax(literal_expr);
    if (named := mods.find_literal_exported_under_name(hir, lowering.file.bound, literal)) { literal = named.written; }
    let parts = mods.find_parts_of_object(allocator, hir, lowering.file.builtins, literal)?;
    defer parts.deinit();
    return try_lower_exported_parts(allocator, lowering, module_ref, literal, parts.items, mods);
}

fn is_object_literal(hir: auto, part: ExprId): bool {
    return switch (hir.exprAt(part).kind) {
        .Object => true,
        else => false,
    };
}

fn try_lower_exported_parts(
    allocator: std.mem.Allocator,
    lowering: auto,
    module_ref: auto,
    written_at: ExprId,
    parts: []const ExprId,
    mods: auto,
): bool! {
    const hir = lowering.file.hir;
    const commonjs = lowering.file.inputs.modules.commonjs();
    const of_file = lowering.file.file;
    if (parts.len == 0) return false;
    for (part of parts) {
        if (!is_object_literal(hir, part)) {
            if (commonjs.find_names_of_spread(of_file, part) == null) { return false; }
        }
    }
    for (part of parts) {
        switch (hir.exprAt(part).kind) {
            .Object properties => {
                for (prop_id of properties) {
                    const prop = hir.propAt(prop_id);
                    if (prop.kind == .Spread) {
                        const required = hir.skip_type_assertions(prop.value);
                        if (commonjs.find_names_of_spread(of_file, required) == null) { return false; }
                    } else {
                        const is_name = switch (hir.runtime_property_key(prop_id)) {
                            .Name => true,
                            else => false,
                        };
                        const is_plain_kind = prop.kind == .Init || prop.kind == .Shorthand || prop.kind == .Method;
                        if (!is_name || !is_plain_kind) { return false; }
                    }
                }
            }
            else => {},
        }
    }
    let stores = ExportStoreList.init(allocator);
    // Object.assign() copies what its arguments are behind the last of them.
    let copied = CopiedSpreadList.init(allocator);
    for (part of parts) {
        switch (hir.exprAt(part).kind) {
            .Object properties => {
                for (prop_id of properties) {
                    const property = hir.propAt(prop_id);
                    lowering.set_position(property.pos);
                    const required = hir.skip_type_assertions(property.value);
                    if (property.kind == .Spread && commonjs.find_names_of_spread(of_file, required) != null) {
                        if (hir.isCall(required)) { lowering.lower_expression_for_effect(required); }
                        read_names_of_spread(lowering, module_ref, required, *stores.items)?;
                        continue;
                    }
                    const name: Atom = switch (hir.runtime_property_key(prop_id)) {
                        .Name n => n,
                        else => unreachable,
                    };
                    const member_opt = lowering.file.inputs.modules.member_named(module_ref, name);
                    let export_id_opt: SyntheticExportId? = null;
                    if (member := member_opt) {
                        switch (member) {
                            .Variable eid => { export_id_opt = eid; }
                            else => {},
                        }
                    }
                    if (export_id_opt == null) {
                        if (property.kind != .Method) { lower_unread_value(lowering, property.value, name, mods); }
                        continue;
                    }
                    const export_id = export_id_opt.?;
                    const key = mods.make_constant_property_name(lowering.file.name_key(name));
                    let value: ValueId = undefined;
                    if (property.kind == .Method) {
                        switch (hir.exprAt(property.value).kind) {
                            .Fn method => {
                                value = lowering.lower_function_expression(method, mods.property_name_to_fn_name(key));
                            }
                            else => { value = lowering.lower_named_evaluation(property.value, key); }
                        }
                    } else { value = lowering.lower_named_evaluation(property.value, key); }
                    stores.items.append(ExportStoreItem{ export_id: export_id, value: value })?;
                }
            }
            else => {
                lowering.set_position(hir.exprAt(part).pos);
                if (hir.isCall(part)) { lowering.lower_expression_for_effect(part); }
                copied.items.append(CopiedSpreadItem{ place: stores.items.items.len, required: part })?;
            }
        }
    }
    let added: usize = 0;
    let behind = ExportStoreList.init(allocator);
    for (item of copied.items.items) {
        const place = item.place + added;
        behind.items.clearRetainingCapacity();
        if (place < stores.items.items.len) {
            behind.items.appendSlice(stores.items.items[place..])?;
            stores.items.shrinkRetainingCapacity(place);
        }
        read_names_of_spread(lowering, module_ref, item.required, *stores.items)?;
        added += stores.items.items.len - place;
        stores.items.appendSlice(behind.items.items)?;
    }
    let seen = std.AutoHashMap(SyntheticExportId, void).init(allocator);
    defer seen.deinit();
    let kept = ExportStoreList.init(allocator);
    let idx: usize = stores.items.items.len;
    while (idx > 0) {
        idx -= 1;
        const entry = stores.items.items[idx];
        const gop = seen.getOrPut(entry.export_id)?;
        if (!gop.found_existing) { kept.items.append(entry)?; }
    }
    lowering.set_position(hir.exprAt(written_at).pos);
    let out_idx: usize = kept.items.items.len;
    while (out_idx > 0) {
        out_idx -= 1;
        const entry = kept.items.items[out_idx];
        const var_key = VariableKey.makeSyntheticExport(entry.export_id);
        const variable = lowering.file.ensure_variable(var_key);
        lowering.builder.put_module_variable(variable, entry.value);
    }
    return true;
}

fn read_names_of_spread(
    lowering: auto,
    module_ref: auto,
    required: ExprId,
    stores: *std.array_list.Managed(ExportStoreItem),
)! {
    const modules = lowering.file.inputs.modules;
    const commonjs = modules.commonjs();
    const spread_opt = commonjs.find_names_of_spread(lowering.file.file, required);
    if (spread_opt == null) return;
    const spread = spread_opt.?;
    for (name of spread.names) {
        if (member := modules.member_named(module_ref, name)) {
            switch (member) {
                .Variable export_id => {
                    const src_member = commonjs.member_named(spread.source, name).?;
                    const value = emit_member_read(lowering, src_member).?;
                    stores.append(ExportStoreItem{ export_id: export_id, value: value })?;
                }
                else => {},
            }
        }
    }
}

pub fn try_lower_exports_statement(allocator: std.mem.Allocator, lowering: auto, expression: ExprId, mods: auto): bool! {
    const of_file = lowering.file.file;
    const hir = lowering.file.hir;
    const call = lowering.file.skip_type_syntax(expression);
    if (lowering.file.inputs.modules.commonjs().is_assignment_to_exports(of_file, call)) {
        let arguments = mods.find_arguments_of_assign(allocator, hir, lowering.file.builtins, call)?;
        defer arguments.deinit();
        const own_file = lowering.file.inputs.modules.makeFileModuleRef(of_file);
        if (arguments.items.len <= 1) return false;
        return try_lower_exported_parts(allocator, lowering, own_file, call, arguments.items[1..], mods);
    }
    if (store := find_exports_store(lowering, expression, mods, mods.ExportsStore)) {
        return try_lower_exported_literal(allocator, lowering, store.module_ref, store.value, mods);
    }
    return false;
}

pub fn emit_module_value(lowering: auto, module_ref: auto, mods: auto): ValueId? {
    const shape = lowering.file.inputs.modules.shape(module_ref);
    switch (shape) {
        .EsModule => {
            switch (module_ref) {
                .Inner => return lowering.builder.@"undefined"(),
                else => return emit_evaluated_namespace(lowering, module_ref),
            }
        }
        .Value, .AsToday => {
            if (reads_exports_from_module_object(lowering.file, module_ref)) {
                let object: ValueId = undefined;
                switch (module_ref) {
                    .Inner => {
                        const variable_opt = ensure_exports_variable(lowering.file, module_ref);
                        if (variable_opt == null) return null;
                        object = lowering.builder.get_module_variable(variable_opt.?);
                    }
                    else => {
                        const mod_id = lowering.file.fragment.declare_module(module_ref);
                        object = lowering.builder.module_builtin(BuiltinId.ModuleObject, mod_id);
                    }
                }
                return lowering.emit_named_read(object, mods.known.exports);
            }
            const variable_opt = ensure_exports_variable(lowering.file, module_ref);
            if (variable_opt == null) return null;
            return lowering.builder.get_module_variable(variable_opt.?);
        }
        .Names => return null,
    }
}

pub fn emit_member_read(lowering: auto, member: auto): ValueId? {
    switch (member) {
        .Variable export_id => {
            const key = VariableKey.makeSyntheticExport(export_id);
            const variable = lowering.file.ensure_variable(key);
            return lowering.builder.get_module_variable(variable);
        }
        .Copy export_id => {
            const name_atom = lowering.file.inputs.modules.synthetic_export(export_id).name;
            const name = lowering.file.intern_atom(name_atom);
            return lowering.emit_variable_read(VariableKey.makeCopy(export_id), name);
        }
        .Binding symbol => {
            const files = lowering.file.queries.files();
            const name_atom = files.bound(symbol.file).symbol(symbol.id).name;
            if (symbol.file == lowering.file.file) { return lowering.get_symbol_binding(symbol.id, name_atom); }
            const name = lowering.file.intern_name_of_variable(symbol, name_atom);
            return lowering.emit_exported_variable_read(symbol, name, null);
        }
        .Undefined => return lowering.builder.@"undefined"(),
        .Marker marker => {
            return switch (marker) {
                .Absent => lowering.builder.@"undefined"(),
                .Present => lowering.builder.boolean(true),
            };
        }
        .OnObject => return null,
    }
}

fn find_bound_member(file: auto, access: ExprId, comptime MemberT: type): MemberT? {
    const member_opt = file.inputs.modules.member(file.file, access);
    if (member := member_opt) {
        if (member == .OnObject) return null;
        return member;
    }
    return null;
}

pub fn lower_export_reference(lowering: auto, access: ExprId, mods: auto, comptime RefT: type): RefT? {
    const file = lowering.file;
    const member_opt = file.inputs.modules.member(file.file, access);
    if (member_opt == null) { return lower_module_exports_reference(lowering, access, mods, RefT); }
    const member = member_opt.?;
    let export_id_opt: SyntheticExportId? = null;
    switch (member) {
        .OnObject => return lower_module_exports_reference(lowering, access, mods, RefT),
        .Variable eid => { export_id_opt = eid; }
        .Undefined, .Marker => { export_id_opt = null; }
        .Copy, .Binding => {
            std.debug.assert(false);
            export_id_opt = null;
        }
    }
    const holder = lower_root(lowering, access, mods);
    if (export_id := export_id_opt) {
        const key = VariableKey.makeSyntheticExport(export_id);
        const variable = lowering.file.ensure_variable(key);
        return mods.make_module_variable_reference(variable, holder);
    }
    return mods.make_discarded_reference(holder);
}

fn find_plain_store(file: auto, expression: ExprId): PlainStorePair? {
    const inner = file.skip_type_syntax(expression);
    switch (file.hir.exprAt(inner).kind) {
        .Assign assign => {
            if (assign.op == null) {
                return PlainStorePair{
                    target: file.skip_type_syntax(assign.target),
                    value: assign.value,
                };
            }
            return null;
        }
        else => return null,
    }
}

pub fn is_erased(file: auto, statement: StmtId): bool {
    const modules = file.inputs.modules;
    return modules.erased(file.file, statement)
        || modules.commonjs().is_evaluated_at_store(file.file, statement);
}
