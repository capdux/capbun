// Source: bun-v1.5.0 src/aot/lower/layouts/containers.rs | Eco: decouple
import builtins_id from "../../builtins/id.cp";
import ir_declared from "../../ir/declared.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import own_fields_mod from "./own_fields.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const DeclaredType = ir_declared.DeclaredType;
pub const Field = ir_generated.Field;
pub const FieldForm = ir_generated.FieldForm;
pub const Layout = ir_generated.Layout;
pub const LayoutKind = ir_generated.LayoutKind;
pub const LimitId = ir_generated.LimitId;
pub const PositionFlags = ir_generated.PositionFlags;
pub const LayoutId = ir_ids.LayoutId;
pub const LayoutKey = ir_keys.LayoutKey;
pub const OwnFields = own_fields_mod.OwnFields;

pub const Atom = u32;
pub const CheckerTypeId = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;

pub struct Sym {
    file: FileId,
    id: SymbolId,
}

pub struct TextRange {
    pos: u32,
    end: u32,
}

pub struct CreatedName {
    name: Atom,
    form: FieldForm,
}

pub struct ModuleNameOffset {
    module: FileId,
    offset: u32,
}

pub struct NamesCreatedOnExports {
    modules: std.array_list.Managed(ModuleNameOffset),
    names: std.array_list.Managed(CreatedName),
    static fn init(allocator: std.mem.Allocator): NamesCreatedOnExports {
        return NamesCreatedOnExports{
            modules: std.array_list.Managed(ModuleNameOffset).init(allocator),
            names: std.array_list.Managed(CreatedName).init(allocator),
        };
    }
    ~init() {
        _.modules.deinit();
        _.names.deinit();
    }
    static fn collect(allocator: std.mem.Allocator, files: auto, modules: auto, inputs: auto, known_export_equals: Atom): NamesCreatedOnExports! {
        let created = NamesCreatedOnExports.init(allocator);
        errdefer created.~init();
        let file_idx: u32 = 0;
        const total: u32 = @intCast(inputs.len);
        while (file_idx < total) : (file_idx += 1) {
            if (!may_have_exports_layout(files, modules, file_idx)) continue;
            if (text := module_text_of_module(files, inputs, file_idx)) {
                let module_names = list_created_names(allocator, &text, known_export_equals)?;
                defer module_names.deinit();
                if (module_names.items.len > 0) {
                    const start_offset: u32 = @intCast(created.names.items.len);
                    created.modules.append(ModuleNameOffset{ module: file_idx, offset: start_offset })?;
                    for (entry of module_names.items) {
                        created.names.append(entry)?;
                    }
                }
            }
        }
        return created;
    }
    fn of(module: FileId): []const CreatedName {
        const idx_opt = find_module_offset(_.modules.items, module);
        if (idx_opt == null) {
            let empty: [0]CreatedName = undefined;
            return empty[0..0];
        }
        const at = idx_opt.?;
        const start: usize = @intCast(_.modules.items[at].offset);
        const end: usize = if (at + 1 < _.modules.items.len)
            @intCast(_.modules.items[at + 1].offset)
        else
            _.names.items.len;
        return _.names.items[start..end];
    }
}

fn find_module_offset(entries: []const ModuleNameOffset, module: FileId): usize? {
    let low: usize = 0;
    let high: usize = entries.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const cur = entries[mid].module;
        if (cur == module) return mid;
        if (cur < module) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return null;
}

pub fn may_have_exports_layout(files: auto, modules: auto, module: FileId): bool {
    if (!modules.has_record(module) || modules.kind(module) != .CommonJs || modules.is_library(module)) return false;
    switch (modules.shape(.{ .File = module })) {
        .Value, .AsToday => return !files.bound(module).file_uses_arguments(),
        .EsModule, .Names => return false,
    }
}

pub fn find_container_position(file: auto, symbol: Sym): u32 {
    const hir = file.hir;
    const declarations = file.queries.files().decls_of(symbol);
    for (entry of declarations) {
        if (entry.file != file.file) continue;
        switch (entry.decl) {
            .Enum decl_id => return hir.enumAt(decl_id).name_pos,
            .Module decl_id => return hir.moduleAt(decl_id).name_pos,
            .Fn func_id => return hir.fnAt(func_id).name_pos,
            .Class cls_id => return hir.classAt(cls_id).name_pos,
            else => {}
        }
    }
    return 0;
}

pub fn container_layout(file: auto, container: SymbolId): LayoutId {
    const symbol = file.queries.canonical_symbol(file.file, container);
    return file.fragment.declare_layout(LayoutKey{ Container: symbol });
}

pub fn is_file_symbol(file: auto, symbol: Sym): bool {
    return file.queries.files().bound(symbol.file).file_symbol == symbol.id;
}

pub fn module_exports_layout(file: auto, module: FileId, layouts_mod: auto): LayoutId? {
    const files = file.queries.files();
    if (!may_have_exports_layout(files, file.inputs.modules, module)) return null;
    const file_symbol = files.bound(module).file_symbol.some() ?? return null;
    const symbol = file.queries.canonical_symbol(module, file_symbol);
    if (symbol.file != module || symbol.id != file_symbol) return null;
    const layout = file.fragment.declare_layout(LayoutKey{ Container: symbol });
    const has_fields = layouts_mod.own_fields(file, layout).as_slice().len > 0;
    return if (has_fields) layout else null;
}

pub fn find_module_of_type(file: auto, ty: CheckerTypeId): FileId? {
    switch (file.queries.object_origin(ty)) {
        .Symbol symbol => {
            if (is_file_symbol(file, symbol)) return symbol.file;
            return null;
        }
        else => return null,
    }
}

pub fn is_type_of_module(file: auto, ty: CheckerTypeId): bool {
    return find_module_of_type(file, ty) != null;
}

pub fn module_type_layout(file: auto, ty: CheckerTypeId, layouts_mod: auto): LayoutId? {
    const module = find_module_of_type(file, ty) ?? return null;
    return module_exports_layout(file, module, layouts_mod);
}

pub fn reads_this_of_body(file: auto, module_mod: auto): bool {
    const analysis = &file.compiled.analysis;
    if (file.scopes.placement_slot(module_mod.file_scope(file), .This) == null) return false;
    return !analysis.has_esm_syntax || analysis.jsx_imports.contains(.JsxDev);
}

pub fn names_exports_without_expression(file: auto): bool {
    const analysis = &file.compiled.analysis;
    const bindings = analysis.bindings_read_without_expression(file.hir, file.bound);
    for (binding of bindings) {
        switch (binding) {
            .CommonJs variable => { if (variable == .Exports || variable == .Module) return true; }
            else => {}
        }
    }
    return false;
}

pub fn begins_with_exports_object(allocator: std.mem.Allocator, file: auto, module_mod: auto): bool! {
    const own_module = .{ .File = file.file };
    const modules = file.inputs.modules;
    if (modules.keeps_module_object(own_module)
        || reads_this_of_body(file, module_mod)
        || names_exports_without_expression(file))
    {
        return true;
    }
    const text = ModuleTextView{
        hir: file.hir,
        bound: file.bound,
        decisions: file.decisions(),
        builtins: file.builtins,
        is_this_exports: !file.compiled.analysis.has_esm_syntax,
    };
    const replaces_first = replaces_exports_first(allocator, &text)?;
    if (!replaces_first) return true;
    return modules.half(own_module) && !replaces_exports_at_once(&text);
}

pub fn compute_exports_fields(allocator: std.mem.Allocator, file: auto, module: FileId, object_types_mod: auto): OwnFields! {
    const created = file.inputs.names_created_on_exports;
    const limit = file.inputs.limits.get(.FieldsInKeyOrder);
    let fields = OwnFields.init(allocator);
    errdefer fields.~init();
    for (entry of created.of(module)) {
        const key = file.atom_key(entry.name);
        if (!object_types_mod.can_be_field(file, key)) continue;
        if (@as(u64, fields.as_slice().len) >= limit) break;
        const cls_type = file.expect_class_exported_as(module, entry.name);
        const declared = cls_type ?? DeclaredType.untyped();
        let field = Field.default();
        field.key = key;
        field.declared = declared;
        field.form = entry.form;
        fields.add(field)?;
    }
    fields.finish();
    return fields;
}

pub fn compute_container_fields(allocator: std.mem.Allocator, file: auto, symbol: Sym, object_types_mod: auto): OwnFields! {
    if (is_file_symbol(file, symbol)) return compute_exports_fields(allocator, file, symbol.file, object_types_mod);
    if (symbol.file != file.file) return OwnFields.init(allocator);
    const bound = file.bound;
    const limit = file.inputs.limits.get(.FieldsInKeyOrder);
    let fields = OwnFields.init(allocator);
    errdefer fields.~init();
    const raw_names = bound.table(bound.symbol(symbol.id).exports);
    const ordered_names = bound.move_inner_assignments_first(file.hir, raw_names);
    for (entry of ordered_names) {
        const sym_info = bound.symbol(entry.export_id);
        let is_private_static = false;
        let is_enum_member = false;
        for (decl of sym_info.decls) {
            switch (decl) {
                .Member member => { if (bound.private_name_of_member(member) != null) is_private_static = true; }
                .EnumMember => is_enum_member = true,
                else => {}
            }
        }
        if (is_private_static || !bound.has_runtime_value(entry.export_id)) continue;
        const key = file.name_key(entry.name);
        if (!object_types_mod.can_be_field(file, key)) continue;
        if (@as(u64, fields.as_slice().len) >= limit) break;
        let declared = if (is_enum_member)
            DeclaredType.untyped()
        else
            file.binding_position(entry.export_id);
        if (declared.flags.contains(.IS_FROM_COMPILER)) declared.flags.insert(.IS_EXPECTED);
        let field = Field.default();
        field.key = key;
        field.declared = declared;
        fields.add(field)?;
    }
    fields.finish();
    return fields;
}

pub fn define_container_layout(file: auto, layout: LayoutId, symbol: Sym, layouts_mod: auto) {
    std.debug.assert(symbol.file == file.file);
    const name = file.bound.symbol(symbol.id).name;
    const is_module_exports = is_file_symbol(file, symbol);
    const kind: LayoutKind = if (is_module_exports) .Record else .Container;
    let definition = Layout.default();
    definition.kind = kind;
    if (name != null && !is_module_exports) {
        definition.name = file.intern_binding_name(.{ .Symbol = symbol.id }, name.?);
    }
    definition.module = file.module_id();
    definition.position = find_container_position(file, symbol);
    definition.fields = layouts_mod.own_fields(file, layout).as_slice();
    file.fragment.note_allocation(layout);
    for (field of definition.fields) {
        if (key := field.key) file.fragment.note_write(key);
    }
    file.fragment.define_layout(layout, definition);
}

pub union(enum) CodeUnit {
    File,
    Function: FnId,
    FieldInitializer: u32,
}

pub union(enum) FoldedConstant {
    Undefined,
    Null,
    Boolean: bool,
    Number: f64,
    String: Atom,
    BigInt: Atom,
}

pub struct ModuleTextView {
    hir: *!,
    bound: *!,
    decisions: *!,
    builtins: *!,
    is_this_exports: bool,
}

fn module_text_of_module(files: auto, inputs: auto, module: FileId): ModuleTextView? {
    const compiled = files.compiled(module) ?? return null;
    const file_inputs = inputs[module] ?? return null;
    return ModuleTextView{
        hir: files.hir(module),
        bound: files.bound(module),
        decisions: &compiled.analysis.decisions,
        builtins: file_inputs.builtins,
        is_this_exports: !compiled.analysis.has_esm_syntax,
    };
}

pub struct AssignmentInfo {
    node: ExprId,
    is_plain: bool,
    value: ExprId,
}

pub struct Creation {
    name: Atom,
    form: FieldForm?,
    is_deferred: bool,
    end: u32,
    start: u32,
}

pub struct PlainStore {
    target: ExprId,
    value: ExprId,
}

pub struct Replacement {
    module_name: ExprId,
    exports_name: ExprId?,
    value: ExprId,
    start: u32,
    end: u32,
}

pub enum ThroughKind: u8 {
    ArrowOnly,
    CalledWhereWritten,
    AnyFunction,
}

fn find_code_unit(text: auto, expression: ExprId): CodeUnit? {
    const bound = text.bound;
    let cur = expression;
    while (true) {
        let statement: StmtId = 0;
        switch (bound.parent_of_expr(cur)) {
            .Expr parent => {
                cur = parent;
                continue;
            }
            .Prop property => {
                cur = bound.prop_owner[property];
                continue;
            }
            .PropKey property => {
                cur = bound.prop_owner[property];
                continue;
            }
            .MethodKey property => {
                cur = bound.prop_owner[property];
                continue;
            }
            .Stmt stmt => statement = stmt,
            .VarInit decl_id => statement = bound.var_stmt[decl_id],
            .File => return .File,
            .FnBody func_id => return .{ .Function = func_id },
            .ParamDefault param_id => return .{ .Function = bound.param_fn[param_id] },
            .MemberInit member_id => return .{ .FieldInitializer = member_id },
            else => return null,
        }
        const scope = bound.scope_of_stmt(statement);
        if (scope.is_some()) return bound.code_unit(scope);
        return null;
    }
}

fn find_enclosing_unit(text: auto, function: FnId): CodeUnit {
    const bound = text.bound;
    let next = bound.fns[function].scope.some();
    while (scope := next) {
        const unit = bound.code_unit(scope);
        if (!unit.isFunction(function)) return unit;
        next = bound.runtime_parent_scope(text.hir, scope).some();
    }
    return .File;
}

fn is_in_body_through(text: auto, expression: ExprId, through: ThroughKind, outermost_out: *FnId?): bool {
    const unit_opt = find_code_unit(text, expression);
    if (unit_opt == null) return false;
    let unit = unit_opt.?;
    while (true) {
        switch (unit) {
            .Function func_id => {
                switch (through) {
                    .ArrowOnly => { if (text.hir.fnAt(func_id).kind != .Arrow) return false; }
                    .CalledWhereWritten => { if (!is_called_where_written(text, func_id)) return false; }
                    .AnyFunction => outermost_out.* = func_id,
                }
                unit = find_enclosing_unit(text, func_id);
            }
            .File => return true,
            .FieldInitializer => return false,
        }
    }
}

fn reads_this_of_file(text: auto, this_expr: ExprId): bool {
    let dummy: FnId? = null;
    return is_in_body_through(text, this_expr, .ArrowOnly, &dummy);
}

fn is_called_where_written(text: auto, function: FnId): bool {
    const hir = text.hir;
    const flags = hir.fnAt(function).flags;
    if (flags.contains(.ASYNC) || flags.contains(.GENERATOR)) return false;
    return text.bound.get_immediately_invoked_function_expression(hir, function) != null;
}

fn names_exports_object(text: auto, expression: ExprId): bool {
    if (builtin := text.builtins.builtin_of_expression(expression)) return builtin == .ModuleObjectExports;
    return false;
}

fn is_exports_object(text: auto, expression_raw: ExprId): bool {
    const expression = text.hir.skip_type_assertions(expression_raw);
    if (text.hir.exprAt(expression).kind == .This) return text.is_this_exports && reads_this_of_file(text, expression);
    return names_exports_object(text, expression);
}

fn find_assignment(text: auto, target_raw: ExprId): AssignmentInfo? {
    const target = text.bound.outermost_type_assertion(text.hir, target_raw);
    switch (text.bound.parent_of_expr(target)) {
        .Expr parent => {
            if (parent >= text.hir.exprs.len) return null;
            switch (text.hir.exprAt(parent).kind) {
                .Assign assign => {
                    if (assign.target == target) {
                        return AssignmentInfo{ node: parent, is_plain: assign.op == null, value: assign.value };
                    }
                    return null;
                }
                else => return null,
            }
        }
        else => return null,
    }
}

fn find_constant(text: auto, expression_raw: ExprId): FoldedConstant? {
    const expression = text.hir.skip_type_assertions(expression_raw);
    switch (text.decisions.constant(text.hir, expression)) {
        .Constant constant => return constant,
        .ConstantOutsideDeadZone, .Unknown => return null,
    }
}

fn find_constant_name(text: auto, key: ExprId): Atom? {
    const constant = find_constant(text, key) ?? return null;
    switch (constant) {
        .String name => return name,
        else => return null,
    }
}

fn find_defined_form(text: auto, descriptor: ExprId): FieldForm? {
    const written = text.hir.read_written_descriptor(text.decisions, descriptor) ?? return null;
    let form = FieldForm.default();
    switch (written.part) {
        .Accessor => return FieldForm.default(),
        .Data data => { if (data.is_writable != true) form = FieldForm.IS_READ_ONLY; }
    }
    if (written.is_enumerable != true) form.insert(.IS_NOT_ENUMERABLE);
    if (written.is_configurable != true) form.insert(.IS_NOT_CONFIGURABLE);
    return form;
}

fn create_creation(text: auto, name: Atom, form: FieldForm?, node: ExprId): Creation {
    let dummy: FnId? = null;
    const in_body = is_in_body_through(text, node, .CalledWhereWritten, &dummy);
    const expr = text.hir.exprAt(node);
    return Creation{
        name: name,
        form: form,
        is_deferred: !in_body,
        end: expr.end,
        start: expr.pos,
    };
}

fn find_definition(text: auto, expression: ExprId, call: auto): Creation? {
    const hir = text.hir;
    if (call.args.len != 3) return null;
    const callee_expr = hir.skip_type_assertions(call.callee);
    const callee = text.builtins.builtin_of_expression(callee_expr) ?? return null;
    const defines_property = (callee == .ObjectDefineProperty || callee == .ReflectDefineProperty);
    if (!defines_property || !is_exports_object(text, hir.id_at(call.args, 0))) return null;
    const name = find_constant_name(text, hir.id_at(call.args, 1)) ?? return null;
    const form = find_defined_form(text, hir.id_at(call.args, 2));
    return create_creation(text, name, form, expression);
}

fn has_export_assignment(bound: auto, known_export_equals: Atom): bool {
    const exports = bound.symbol(bound.file_symbol).exports;
    const assigned = bound.lookup(exports, known_export_equals) ?? return false;
    for (decl of bound.symbol(assigned).decls) {
        switch (decl) {
            .ExportExpr => return true,
            else => {}
        }
    }
    return false;
}

fn stores_object_variable(text: auto): bool {
    for (store of text.bound.runtime.unbound_name_stores()) {
        switch (text.bound.binding(store.target)) {
            .CommonJs variable => {
                if (variable == .Exports || variable == .Module) {
                    if (!text.decisions.is_dead_expr(store.target)) return true;
                }
            }
            else => {}
        }
    }
    return false;
}

fn collect_creations(allocator: std.mem.Allocator, text: auto, known_export_equals: Atom): (std.array_list.Managed(Creation)?)! {
    const hir = text.hir;
    const bound = text.bound;
    if (has_export_assignment(bound, known_export_equals) || stores_object_variable(text)) return null;
    let creations = std.array_list.Managed(Creation).init(allocator);
    errdefer creations.deinit();
    const total: u32 = @intCast(hir.exprs.len);
    let expression: ExprId = 0;
    while (expression < total) : (expression += 1) {
        switch (hir.exprAt(expression).kind) {
            .Call call_id => {
                if (created := find_definition(text, expression, hir.callAt(call_id))) creations.append(created)?;
                continue;
            }
            else => {}
        }
        const member_opt = hir.member_key(expression);
        if (member_opt == null) continue;
        const member = member_opt.?;
        if (!bound.is_stored_to(hir, expression) || text.decisions.is_dead_expr(expression)) continue;
        const assignment = find_assignment(text, expression);
        if (names_exports_object(text, expression)) {
            let keeps_object = false;
            if (asgn := assignment) keeps_object = asgn.is_plain && is_exports_object(text, asgn.value);
            if (!keeps_object) {
                creations.deinit();
                return null;
            }
            continue;
        }
        if (!is_exports_object(text, member.object)) continue;
        const name_opt: Atom? = switch (member.key) {
            .Name name => name,
            .Computed computed => find_constant_name(text, computed),
            .PrivateName => null,
        };
        if (name_opt == null) continue;
        const node = if (asgn := assignment) asgn.node else expression;
        creations.append(create_creation(text, name_opt.?, FieldForm.default(), node))?;
    }
    return creations;
}

fn creation_less_than(a: Creation, b: Creation): bool {
    if (a.is_deferred != b.is_deferred) return !a.is_deferred;
    if (a.end != b.end) return a.end < b.end;
    return a.start > b.start;
}

fn sort_creations(items: []Creation) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const cur = items[i];
        let j: usize = i;
        while (j > 0 && creation_less_than(cur, items[j - 1])) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = cur;
    }
}

fn list_created_names(allocator: std.mem.Allocator, text: auto, known_export_equals: Atom): std.array_list.Managed(CreatedName)! {
    let out = std.array_list.Managed(CreatedName).init(allocator);
    errdefer out.deinit();
    const maybe_creations = collect_creations(allocator, text, known_export_equals)?;
    if (maybe_creations == null) return out;
    let creations = maybe_creations.?;
    defer creations.deinit();
    sort_creations(creations.items);
    let seen = std.AutoHashMap(Atom, void).init(allocator);
    defer seen.deinit();
    for (entry of creations.items) {
        if (seen.contains(entry.name)) continue;
        seen.put(entry.name, undefined)?;
        if (form := entry.form) {
            out.append(CreatedName{ name: entry.name, form: form })?;
        }
    }
    return out;
}

fn find_plain_store(text: auto, expression: ExprId): PlainStore? {
    const hir = text.hir;
    const skipped = hir.skip_type_assertions(expression);
    switch (hir.exprAt(skipped).kind) {
        .Assign assign => {
            if (assign.op == null) {
                return PlainStore{ target: hir.skip_type_assertions(assign.target), value: assign.value };
            }
            return null;
        }
        else => return null,
    }
}

fn find_module_name(text: auto, access: ExprId): ExprId? {
    const member = text.hir.member_key(access) ?? return null;
    if (!names_exports_object(text, access)) return null;
    return text.hir.skip_type_assertions(member.object);
}

fn find_first_statement_that_runs(text: auto, initial_stmt: StmtId): StmtId {
    const hir = text.hir;
    const decisions = text.decisions;
    let statement = initial_stmt;
    while (true) {
        switch (hir.stmtAt(statement).kind) {
            .Block statements => {
                const ids = hir.ids(statements);
                if (ids.len > 0) {
                    statement = ids[0];
                } else {
                    return statement;
                }
            }
            .If if_stmt => {
                if (if_stmt.no.is_some() && decisions.is_dead_stmt(if_stmt.no)) {
                    statement = if_stmt.yes;
                } else if (if_stmt.no.is_some() && decisions.is_dead_stmt(if_stmt.yes)) {
                    statement = if_stmt.no;
                } else {
                    return statement;
                }
            }
            else => return statement,
        }
    }
}

fn find_replacement(text: auto, raw_statement: StmtId): Replacement? {
    const hir = text.hir;
    const statement = find_first_statement_that_runs(text, raw_statement);
    let expression: ExprId = 0;
    switch (hir.stmtAt(statement).kind) {
        .Expr expr => expression = expr,
        .Var declarations => {
            if (declarations.len == 0) return null;
            const first = hir.varDeclAt(declarations.at(0));
            switch (hir.patAt(first.pat).kind) {
                .Ident => {}
                else => return null,
            }
            const init_expr = first.init.some() ?? return null;
            expression = init_expr;
        }
        else => return null,
    }
    if (text.decisions.is_dead_stmt(statement)) return null;
    while (true) {
        const skipped = hir.skip_type_assertions(expression);
        switch (hir.exprAt(skipped).kind) {
            .Binary bin => {
                if (bin.op == .Comma) {
                    expression = bin.left;
                    continue;
                }
                break;
            }
            else => break,
        }
    }
    const store = find_plain_store(text, expression) ?? return null;
    let module_name: ExprId = 0;
    let exports_name: ExprId? = null;
    let final_value: ExprId = store.value;
    if (found_module := find_module_name(text, store.target)) {
        module_name = found_module;
    } else {
        switch (hir.exprAt(store.target).kind) {
            .Ident => { if (!text.bound.binding(store.target).isCommonJs(.Exports)) return null; }
            else => return null,
        }
        const inner = find_plain_store(text, store.value) ?? return null;
        module_name = find_module_name(text, inner.target) ?? return null;
        exports_name = store.target;
        final_value = inner.value;
    }
    const expr_node = hir.exprAt(expression);
    return Replacement{
        module_name: module_name,
        exports_name: exports_name,
        value: final_value,
        start: expr_node.pos,
        end: expr_node.end,
    };
}

fn partition_point_end_le(ranges: []const TextRange, position: u32): usize {
    let low: usize = 0;
    let high: usize = ranges.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        if (ranges[mid].end <= position) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

fn is_evaluated_behind(text: auto, replacement: *const Replacement, evaluated_ahead: []const TextRange, mention: ExprId): bool {
    const hir = text.hir;
    const position = hir.exprAt(mention).pos;
    if (position >= replacement.end) {
        const next = partition_point_end_le(evaluated_ahead, position);
        if (next < evaluated_ahead.len && evaluated_ahead[next].pos <= position) return false;
        let outermost: FnId? = null;
        const in_body = is_in_body_through(text, mention, .AnyFunction, &outermost);
        if (!in_body) return false;
        if (func_id := outermost) return hir.fnAt(func_id).kind != .Decl;
        return true;
    }
    const value = hir.skip_type_assertions(replacement.value);
    if (position < replacement.start) return false;
    switch (hir.exprAt(value).kind) {
        .Fn => return true,
        else => return false,
    }
}

/// Whether no other code runs and nothing can throw until `module.exports` holds its last value.
fn replaces_exports_at_once(text: auto): bool {
    const hir = text.hir;
    for (statement of hir.ids(hir.body)) {
        if (replacement := find_replacement(text, statement)) return is_inert_value(text, replacement.value, replacement.start);
        if (!is_inert_statement(text, statement)) return false;
    }
    return false;
}

fn is_inert_statement(text: auto, statement: StmtId): bool {
    const hir = text.hir;
    if (text.decisions.is_dead_stmt(statement)) return true;
    switch (hir.stmtAt(statement).kind) {
        .Empty, .Directive, .Fn => return true,
        .Class cls_id => return is_inert_class(hir, cls_id),
        .Var declarations => {
            let idx: u32 = 0;
            while (idx < declarations.len) : (idx += 1) {
                const decl = hir.varDeclAt(declarations.at(idx));
                if (decl.kind != .Var && decl.kind != .Let && decl.kind != .Const) return false;
                switch (hir.patAt(decl.pat).kind) {
                    .Ident => {}
                    else => return false,
                }
                if (decl.init.is_some()) {
                    const init_pos = hir.exprAt(decl.init).pos;
                    if (!is_inert_value(text, decl.init, init_pos)) return false;
                }
            }
            return true;
        }
        else => return false,
    }
}

fn is_inert_class(hir: auto, cls_id: ClassId): bool {
    const cls = hir.classAt(cls_id);
    if (cls.extends.is_some() || hir.decorators.len > 0) return false;
    let idx: u32 = 0;
    while (idx < cls.members.len) : (idx += 1) {
        const member = hir.memberAt(cls.members.at(idx));
        const is_named = switch (member.key) {
            .Name => true,
            else => false,
        };
        const is_static = member.flags.contains(.STATIC);
        switch (member.kind) {
            .Method, .Getter, .Setter => { if (!is_named) return false; }
            .Constructor => {}
            .Property => { if (!is_named || is_static) return false; }
            else => return false,
        }
    }
    return true;
}

/// A value whose evaluation at a place of the file's own straight line runs nothing and cannot fail.
fn is_inert_value(text: auto, value_raw: ExprId, place: u32): bool {
    const hir = text.hir;
    const bound = text.bound;
    const value = hir.skip_type_assertions(value_raw);
    switch (hir.exprAt(value).kind) {
        .Fn, .Null, .True, .False, .Number, .String => return true,
        .Class cls_id => return is_inert_class(hir, cls_id),
        .Ident => {
            switch (bound.binding(value)) {
                .Symbol symbol => {
                    switch (bound.binding_initializer(hir, symbol)) {
                        .Function => return true,
                        .Class cls_id => return hir.classAt(cls_id).start < place,
                        .Expression init_expr => return hir.exprAt(init_expr).end <= place,
                        else => return false,
                    }
                }
                else => return false,
            }
        }
        .Object properties => {
            let idx: u32 = 0;
            while (idx < properties.len) : (idx += 1) {
                const property = hir.propAt(properties.at(idx));
                const is_named = switch (property.key) {
                    .Name => true,
                    else => false,
                };
                switch (property.kind) {
                    .Init, .Shorthand => { if (!is_named || !is_inert_value(text, property.value, place)) return false; }
                    .Method, .Getter, .Setter => { if (!is_named) return false; }
                    .Spread => return false,
                }
            }
            return true;
        }
        else => return false,
    }
}

fn sort_text_ranges_by_pos(items: []TextRange) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const cur = items[i];
        let j: usize = i;
        while (j > 0 && cur.pos < items[j - 1].pos) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = cur;
    }
}

fn replaces_exports_first(allocator: std.mem.Allocator, text: auto): bool! {
    const hir = text.hir;
    const bound = text.bound;
    let statements_in_front: usize = 0;
    let found_replacement: Replacement? = null;
    const body_ids = hir.ids(hir.body);
    let idx: usize = 0;
    while (idx < body_ids.len) : (idx += 1) {
        if (rep := find_replacement(text, body_ids[idx])) {
            statements_in_front = idx;
            found_replacement = rep;
            break;
        }
    }
    if (found_replacement == null) return false;
    const replacement = found_replacement.?;
    const total_stmts: u32 = @intCast(hir.stmts.len);
    let stmt_id: StmtId = 0;
    while (stmt_id < total_stmts) : (stmt_id += 1) {
        const stmt = hir.stmtAt(stmt_id);
        switch (stmt.kind) {
            .Return => {
                if (stmt.loc.pos < replacement.start && !text.decisions.is_dead_stmt(stmt_id)) {
                    const scope = bound.scope_of_stmt(stmt_id);
                    if (scope.is_none() || bound.code_unit(scope).isFile()) return false;
                }
            }
            else => {}
        }
    }
    let evaluated_ahead = std.array_list.Managed(TextRange).init(allocator);
    defer evaluated_ahead.deinit();
    idx = 0;
    while (idx < body_ids.len) : (idx += 1) {
        const stmt = body_ids[idx];
        if (idx < statements_in_front || hir.is_moved_to_file_start(stmt)) {
            const loc = hir.stmtAt(stmt).loc;
            if (loc.pos >= replacement.end) {
                evaluated_ahead.append(TextRange{ pos: loc.pos, end: loc.end })?;
            }
        }
    }
    sort_text_ranges_by_pos(evaluated_ahead.items);
    for (entry of bound.ident_bindings()) {
        const mention = entry.mention;
        switch (entry.binding) {
            .CommonJs variable => {
                let names_replaced_value = false;
                switch (variable) {
                    .Exports => names_replaced_value = (replacement.exports_name != null),
                    .Module => {
                        switch (bound.parent_of_expr(mention)) {
                            .Expr access => { if (member := hir.member_key(access)) names_replaced_value = (member.object == mention); }
                            else => {}
                        }
                    }
                    .Require, .Filename, .Dirname => continue,
                }
                let matches_exports = false;
                if (exp_name := replacement.exports_name) matches_exports = (exp_name == mention);
                if (text.decisions.is_dead_expr(mention)
                    || mention == replacement.module_name
                    || matches_exports)
                {
                    continue;
                }
                if (!names_replaced_value
                    || !is_evaluated_behind(text, &replacement, evaluated_ahead.items, mention))
                {
                    return false;
                }
            }
            else => {}
        }
    }
    return true;
}
