// Source: bun-v1.5.0 src/aot/lower/module/throwing.rs | Eco: decouple

pub const ClassId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const FunctionId = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const ValueId = u32;

pub fn lower_file_that_throws(
    comptime LoweredFile: type,
    allocator: std.mem.Allocator,
    inputs: auto,
    checker: auto,
    file_id: FileId,
    message: []const u8,
    tables_mod: auto,
    lower_mod: auto,
): LoweredFile? {
    let task_state = tables_mod.take_task_state(checker);
    let lowered_opt = lower_mod.lower_throwing_with_queries(
        allocator,
        inputs,
        checker,
        file_id,
        &task_state,
        message,
    );
    tables_mod.put_back_task_state(checker, move task_state);
    if (lowered_opt != null) {
        lowered_opt.?.fragment.module.data = null;
        lowered_opt.?.fragment.module.throws_at_load = true;
    }
    return lowered_opt;
}

pub fn lower_function_of_throwing_file(
    allocator: std.mem.Allocator,
    file: auto,
    func_id: FunctionId,
    message: []const u8,
    module_mod: auto,
    fn_mod: auto,
    imports_mod: auto,
    ft_mod: auto,
    layouts_mod: auto,
)! {
    switch (file.function_key(func_id)) {
        .ModuleBody => {
            declare_what_other_files_may_name(allocator, file, module_mod, fn_mod, imports_mod, ft_mod, layouts_mod)?;
            lower_function_that_throws(file, func_id, message);
        }
        .FacadeBody => file.lower_facade_body(func_id),
        .CheckBody => file.lower_check_body(func_id),
        .Instantiation => {
            if (file.inputs.modules.has_instances(file.file)) {
                file.lower_empty_instance_allocation(func_id);
            } else {
                const lowering = file.begin_function_lowering(func_id);
                module_mod.finish_body(move lowering, null);
            }
        }
        .WrappedModuleBody, .Source, .ImplicitConstructor, .InstanceInitializer, .StaticInitializer,
        .AccessorGetter, .AccessorSetter, .PrivateNameTest, .ModuleRequest, .CopiedGetter,
        .PrototypeMaker, .ExportSetter, => lower_function_that_throws(file, func_id, message),
        .Signature, .ClassSignature => unreachable,
    }
}

fn lower_function_that_throws(file: auto, func_id: FunctionId, message: []const u8) {
    const msg_id = file.intern_bytes(message);
    let lowering = file.begin_function_lowering(func_id);
    lowering.emit_coroutine_start();
    const ctor = lowering.emit_builtin_itself(.SyntaxError);
    const args: [1]ValueId = [lowering.builder.string(msg_id)];
    const err_val = lowering.emit_construct_values(ctor, args[0..], null);
    lowering.builder.throw_val(err_val);
    lowering.finish();
}

fn declare_what_other_files_may_name(
    allocator: std.mem.Allocator,
    file: auto,
    module_mod: auto,
    fn_mod: auto,
    imports_mod: auto,
    ft_mod: auto,
    layouts_mod: auto,
)! {
    let is_declared = std.array_list.Managed(bool).init(allocator);
    defer is_declared.deinit();
    is_declared.appendNTimes(false, file.hir.fns.len)?;
    declare_written_functions(allocator, file, is_declared.items, fn_mod)?;
    declare_constructors(allocator, file, is_declared.items, fn_mod, ft_mod, layouts_mod)?;
    define_variables_that_other_files_read(allocator, file, module_mod, imports_mod)?;
    name_exported_containers(file);
}

fn is_live_function(file: auto, func_id: FnId): bool {
    if (!file.bound.fns[func_id.idx()].scope.is_some()) return false;
    switch (file.hir.fnAt(func_id).body) {
        .None => return false,
        else => {}
    }
    return !file.decisions().is_dead_function(func_id);
}

fn find_function_around(file: auto, start_scope: ScopeId): FnId? {
    const bound = file.bound;
    let cur_scope = start_scope;
    while (true) {
        switch (bound.code_unit(cur_scope)) {
            .File => return null,
            .Function enclosing => return enclosing,
            .FieldInitializer member => {
                const cls_opt = bound.member_class(member);
                if (cls_opt == null) return null;
                cur_scope = bound.class_scope[cls_opt.?.idx()];
            }
        }
    }
}

fn declare_with_enclosing_functions(
    allocator: std.mem.Allocator,
    file: auto,
    is_declared: []bool,
    innermost: FnId?,
    fn_mod: auto,
)! {
    const bound = file.bound;
    let innermost_first = std.array_list.Managed(FnId).init(allocator);
    defer innermost_first.deinit();

    let next = innermost;
    while (func_id := next) {
        if (is_declared[func_id.idx()]) break;
        is_declared[func_id.idx()] = true;
        innermost_first.append(func_id)?;
        const top = bound.fns[func_id.idx()].scope;
        next = find_function_around(file, bound.scopes[top.idx()].parent);
    }

    let idx = innermost_first.items.len;
    while (idx > 0) {
        idx -= 1;
        * = fn_mod.declare_source_function(file, innermost_first.items[idx], null);
    }
}

fn declare_written_functions(allocator: std.mem.Allocator, file: auto, is_declared: []bool, fn_mod: auto)! {
    const total: u32 = @intCast(is_declared.len);
    let func_id: FnId = 0;
    while (func_id < total) : (func_id += 1) {
        if (is_live_function(file, func_id)) {
            declare_with_enclosing_functions(allocator, file, is_declared, func_id, fn_mod)?;
        }
    }
}

fn is_dead_class(file: auto, cls_id: ClassId): bool {
    const decisions = file.decisions();
    switch (file.bound.class_owner[cls_id.idx()]) {
        .Expr expr_id => return decisions.is_dead_expr(expr_id),
        .Stmt stmt_id => return decisions.is_dead_stmt(stmt_id),
    }
}

fn declare_constructors(
    allocator: std.mem.Allocator,
    file: auto,
    is_declared: []bool,
    fn_mod: auto,
    ft_mod: auto,
    layouts_mod: auto,
)! {
    const hir = file.hir;
    const bound = file.bound;
    const total: u32 = @intCast(hir.classes.len);
    let cls_id: ClassId = 0;
    while (cls_id < total) : (cls_id += 1) {
        const is_ambient = hir.classAt(cls_id).flags.contains(.AMBIENT);
        const scope_id = bound.class_scope[cls_id.idx()];
        if (is_ambient || scope_id.is_none() || is_dead_class(file, cls_id)) continue;
        const reference = file.own_class(cls_id);
        if (written := ft_mod.find_explicit_constructor(file, reference)) {
            declare_with_enclosing_functions(allocator, file, is_declared, written.function, fn_mod)?;
            continue;
        }
        declare_with_enclosing_functions(allocator, file, is_declared, find_function_around(file, scope_id), fn_mod)?;
        file.declare_implicit_constructor(cls_id, reference, layouts_mod.class_position(hir.classAt(cls_id)), fn_mod);
    }
}

fn define_variables_that_other_files_read(allocator: std.mem.Allocator, file: auto, module_mod: auto, imports_mod: auto)! {
    const modules = file.inputs.modules;
    const own_file = file.file;
    if (imports_mod.holds_mock_in_variable(modules, own_file)) file.ensure_mock_variable(own_file);
    if (modules.kind(own_file) != .CommonJs) return;
    switch (modules.shape(file.file_module_ref(own_file))) {
        .Value, .AsToday => {
            file.ensure_module_exports_variable(own_file);
            file.module_exports_layout(own_file);
        }
        .EsModule, .Names => {}
    }
    const raw_bindings = file.scopes.bindings(module_mod.file_scope(file));
    let bindings = std.array_list.Managed(@TypeOf(raw_bindings[0])).init(allocator);
    defer bindings.deinit();
    bindings.appendSlice(raw_bindings)?;

    for (binding of bindings.items) {
        switch (binding) {
            .Symbol id => {
                if (modules.commonjs().is_exported_binding(own_file, id)) file.ensure_symbol_variable(own_file, id);
            }
            else => {}
        }
    }
}

fn makes_container(file: auto, sym: SymbolId): bool {
    const hir = file.hir;
    const bound = file.bound;
    for (declaration of bound.symbol(sym).decls) {
        if (bound.makes_container_object(hir, declaration)) return true;
    }
    return false;
}

fn name_exported_containers(file: auto) {
    for (export_item of file.inputs.modules.exports(file.file)) {
        switch (export_item.binding) {
            .Variable sym => {
                if (sym.file == file.file && makes_container(file, sym.id)) * = file.container_layout(sym.id);
            }
            else => {}
        }
    }
}
