// Source: bun-v1.5.0 src/aot/lower/module/library.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_ids from "../../ir/ids.cp";
import ir_generated from "../../ir/generated.cp";

pub const RuntimeFunction = builtin_id.RuntimeFunction;
pub const StringId = ir_ids.StringId;
pub const FunctionFlags = ir_generated.FunctionFlags;
pub const FunctionKind = ir_generated.FunctionKind;
pub const FunctionRole = ir_generated.FunctionRole;
pub const FunctionVisibility = ir_generated.FunctionVisibility;
pub const Atom = u32;
pub const ExportId = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const StmtId = u32;
pub const VarDeclId = u32;

pub union(enum) Directive {
    Visibility: FunctionVisibility,
    OverriddenName: Atom,
    LinkTimeConstant,
    AlwaysInline,
    Getter,
    Constructor,
    NakedConstructor,
}

pub enum LibraryFunctionForm {
    Method,
    Constructor,
    NakedConstructor,
}

pub union(enum) LibraryStatement {
    Erased,
    Directive: Directive,
    Function: FnId,
    TopLevelCode,
}

pub struct PendingDirectives {
    visibility: FunctionVisibility? = null,
    overridden_name: Atom? = null,
    is_getter: bool = false,
    form: LibraryFunctionForm = LibraryFunctionForm.Method,
    is_link_time_constant: bool = false,
    is_always_inlined: bool = false,

    static fn empty(): PendingDirectives {
        return PendingDirectives{};
    }

    fn add(*_, directive: Directive) {
        switch (directive) {
            .Visibility visibility => _.visibility = visibility,
            .OverriddenName name => _.overridden_name = name,
            .LinkTimeConstant => _.is_link_time_constant = true,
            .AlwaysInline => _.is_always_inlined = true,
            .Getter => _.is_getter = true,
            .Constructor => _.form = LibraryFunctionForm.Constructor,
            .NakedConstructor => _.form = LibraryFunctionForm.NakedConstructor,
        }
    }

    fn compute_visibility(is_async: bool): FunctionVisibility {
        if (vis := _.visibility) {
            return vis;
        }
        if (_.is_link_time_constant || is_async) {
            return FunctionVisibility.Private;
        }
        return FunctionVisibility.Public;
    }

    fn take(*_): PendingDirectives {
        const snapshot = _.*;
        _.* = PendingDirectives.empty();
        return snapshot;
    }
}

pub union(enum) LibraryItem {
    Function: LibraryFunctionItem,
    TopLevelCode: StmtId,
}

pub struct LibraryFunctionItem {
    function: FnId,
    directives: PendingDirectives,
}

pub struct LibraryFunctionSpan {
    function: FnId,
    start: u32,
    end: u32,
}

pub fn declare_library_functions(
    allocator: std.mem.Allocator,
    file: auto,
    fn_mod: auto,
    builtin_table: auto,
)! {
    let items = collect_library_items(
        allocator,
        file.hir,
        file.compiled.analysis,
        file.builtins,
        file.queries.files().atoms,
    )?;
    defer items.deinit();

    for (item of items.items) {
        switch (item) {
            .Function entry => {
                if (!file.inputs.library_functions.is_left_out_fn(file.file, entry.function)) {
                    declare_library_function(
                        allocator,
                        file,
                        entry.function,
                        entry.directives,
                        fn_mod,
                        builtin_table,
                    )?;
                }
            }
            .TopLevelCode statement => {
                const span = file.span_of_stmt(statement);
                file.diagnostics.report_library_file_has_top_level_code(span);
            }
        }
    }
}

pub fn collect_library_functions(
    allocator: std.mem.Allocator,
    hir: auto,
    analysis: auto,
    atoms: auto,
    builtins: auto,
): std.array_list.Managed(LibraryFunctionSpan)! {
    let result = std.array_list.Managed(LibraryFunctionSpan).init(allocator);
    errdefer result.deinit();
    for (statement of hir.ids(hir.body)) {
        if (analysis.decisions.is_dead_stmt(statement)) {
            continue;
        }
        switch (classify_library_statement(hir, analysis, builtins, atoms, statement)) {
            .Function function => {
                const loc = hir.stmtAt(statement).loc;
                result.append(LibraryFunctionSpan{
                    function: function,
                    start: loc.pos,
                    end: loc.end,
                })?;
            }
            else => {}
        }
    }
    return result;
}

pub fn collect_link_time_constant_functions(
    allocator: std.mem.Allocator,
    files: auto,
    file: FileId,
    builtins: auto,
): std.array_list.Managed(FnId)! {
    let items = collect_library_items(
        allocator,
        files.hir(file),
        files.analysis(file),
        builtins,
        files.atoms,
    )?;
    defer items.deinit();

    let result = std.array_list.Managed(FnId).init(allocator);
    errdefer result.deinit();
    for (item of items.items) {
        switch (item) {
            .Function entry => {
                if (entry.directives.is_link_time_constant) {
                    result.append(entry.function)?;
                }
            }
            .TopLevelCode => {}
        }
    }
    return result;
}

fn find_runtime_function(file: auto, function: FnId, builtin_table: auto): RuntimeFunction? {
    const func = file.hir.fnAt(function);
    if (!func.flags.is_export() || !file.hir.is_some_atom(func.name)) {
        return null;
    }
    const export_name = file.queries.atom_bytes(func.name);
    const id_opt = file.inputs.sources.runtime_function(file.file, export_name);
    if (id_opt == null) return null;
    const id = id_opt.?;
    const info_opt = builtin_table.runtime_function(id);
    if (info_opt == null) return null;
    if (info_opt.?.platforms.contains(file.inputs.options.platform)) {
        return id;
    }
    return null;
}

fn intern_directive_name(
    allocator: std.mem.Allocator,
    file: auto,
    function: FnId,
    pending: PendingDirectives,
): (StringId?)! {
    if (pending.is_getter) {
        const name = file.queries.atom_bytes(file.hir.fnAt(function).name);
        let getter_name = std.array_list.Managed(u8).init(allocator);
        defer getter_name.deinit();
        getter_name.appendSlice("get ")?;
        getter_name.appendSlice(name)?;
        return file.intern_bytes(getter_name.items);
    }
    if (overridden := pending.overridden_name) {
        return file.intern_atom(overridden);
    }
    return null;
}

pub fn library_function_form(
    allocator: std.mem.Allocator,
    file: auto,
    function: FnId,
    builtin_table: auto,
): (LibraryFunctionForm?)! {
    if (!file.source.is_runtime_functions()) {
        return null;
    }
    if (find_runtime_function(file, function, builtin_table) == null) {
        return null;
    }
    let items = collect_library_items(
        allocator,
        file.hir,
        file.compiled.analysis,
        file.builtins,
        file.queries.files().atoms,
    )?;
    defer items.deinit();

    for (item of items.items) {
        switch (item) {
            .Function entry => {
                if (entry.function == function) {
                    return entry.directives.form;
                }
            }
            .TopLevelCode => {}
        }
    }
    return null;
}

pub fn adjust_header(
    allocator: std.mem.Allocator,
    file: auto,
    header: auto,
    function: FnId,
    runtime_function: RuntimeFunction?,
    pending: PendingDirectives,
    builtin_table: auto,
)! {
    if (runtime_function == null) {
        header.add_flags(FunctionFlags.IS_HIDDEN_IN_STACK_TRACES);
        return;
    }
    const id = runtime_function.?;
    header.enclosing_runtime_function = id;
    if (pending.is_always_inlined) {
        header.add_flags(FunctionFlags.IS_ALWAYS_INLINED);
    }
    const is_async = header.has_flag(FunctionFlags.IS_ASYNC);
    switch (pending.compute_visibility(is_async)) {
        .Public => {}
        .Private, .PrivateRecursive => {
            header.add_flags(FunctionFlags.IS_HIDDEN_IN_STACK_TRACES);
        }
    }
    switch (pending.form) {
        .Method => header.kind = FunctionKind.Method,
        .Constructor => {}
        .NakedConstructor => {
            header.kind = FunctionKind.BaseConstructor;
            header.remove_flags(FunctionFlags.HAS_THIS);
            header.add_flags(FunctionFlags.HAS_NEW_TARGET | FunctionFlags.IS_NAKED_CONSTRUCTOR);
            header.set_untyped_this();
            header.set_single_compiler_object_result();
        }
    }
    const directive_name = intern_directive_name(allocator, file, function, pending)?;
    if (name := directive_name) {
        header.name = name;
        header.add_flags(FunctionFlags.HAS_EXPLICIT_NAME);
    }
    if (info := builtin_table.runtime_function(id)) {
        switch (info.role) {
            .Model => header.role = FunctionRole.Model,
            .HostBuiltin => {
                if (directive_name == null) {
                    header.name = null;
                    header.remove_flags(FunctionFlags.HAS_EXPLICIT_NAME);
                }
            }
            else => {}
        }
    }
}

fn declare_library_function(
    allocator: std.mem.Allocator,
    file: auto,
    function: FnId,
    pending: PendingDirectives,
    fn_mod: auto,
    builtin_table: auto,
)! {
    const runtime_function = find_runtime_function(file, function, builtin_table);
    const id = fn_mod.declare_source_function(file, function);
    adjust_header(
        allocator,
        file,
        file.function_header_mut(id),
        function,
        runtime_function,
        pending,
        builtin_table,
    )?;
    if (rf := runtime_function) {
        const is_async = file.function_header(id).has_flag(FunctionFlags.IS_ASYNC);
        file.fragment.add_runtime_function_entry(rf, id, pending.compute_visibility(is_async));
    }
}

pub fn parse_visibility(text: []const u8): FunctionVisibility? {
    if (std.mem.eql(u8, text, "Public")) return FunctionVisibility.Public;
    if (std.mem.eql(u8, text, "Private")) return FunctionVisibility.Private;
    if (std.mem.eql(u8, text, "PrivateRecursive")) return FunctionVisibility.PrivateRecursive;
    return null;
}

fn collect_library_items(
    allocator: std.mem.Allocator,
    hir: auto,
    analysis: auto,
    builtins: auto,
    atoms: auto,
): std.array_list.Managed(LibraryItem)! {
    let items = std.array_list.Managed(LibraryItem).init(allocator);
    errdefer items.deinit();
    let pending = PendingDirectives.empty();
    for (statement of hir.ids(hir.body)) {
        if (analysis.decisions.is_dead_stmt(statement)) {
            continue;
        }
        switch (classify_library_statement(hir, analysis, builtins, atoms, statement)) {
            .Erased => {}
            .Directive directive => pending.add(directive),
            .Function function => {
                const directives = pending.take();
                items.append(LibraryItem{
                    Function: LibraryFunctionItem{
                        function: function,
                        directives: directives,
                    },
                })?;
            }
            .TopLevelCode => {
                items.append(LibraryItem{ TopLevelCode: statement })?;
            }
        }
    }
    return items;
}

fn classify_library_statement(
    hir: auto,
    analysis: auto,
    builtins: auto,
    atoms: auto,
    statement: StmtId,
): LibraryStatement {
    const is_erased = switch (hir.stmtAt(statement).kind) {
        .Fn function => blk: {
            const func = hir.fnAt(function);
            if (hir.fn_has_body(func) && !func.flags.is_ambient()) {
                return LibraryStatement{ Function: function };
            }
            break :blk true;
        },
        .Expr expression => {
            if (directive := find_directive(hir, builtins, atoms, expression)) {
                return LibraryStatement{ Directive: directive };
            }
            return LibraryStatement.TopLevelCode;
        },
        .Empty, .Directive, .Interface, .TypeAlias => true,
        .Import imp => !analysis.has_import_site_import(imp),
        .ImportEquals decl_id => blk: {
            const flags = hir.importEqualsAt(decl_id).flags;
            break :blk flags.is_ambient() || flags.is_type_only();
        },
        .ExportNamed export_id => is_type_only_export(hir, analysis, export_id),
        .ExportStar => !analysis.has_import_site_export_star(statement),
        .Var declarations => blk: {
            let all_erased = true;
            let iter = declarations.iter();
            while (decl_id := iter.next()) {
                if (!declares_nothing_at_run_time(hir, analysis, decl_id)) {
                    all_erased = false;
                    break;
                }
            }
            break :blk all_erased;
        },
        .Class cls => hir.classAt(cls).flags.is_ambient(),
        .Enum decl_id => blk: {
            const flags = hir.enumAt(decl_id).flags;
            break :blk flags.is_ambient() || flags.is_const();
        },
        .Module decl_id => hir.moduleAt(decl_id).flags.is_ambient(),
        else => false,
    };
    if (is_erased) {
        return LibraryStatement.Erased;
    }
    return LibraryStatement.TopLevelCode;
}

fn declares_nothing_at_run_time(hir: auto, analysis: auto, declaration: VarDeclId): bool {
    const node = hir.varDeclAt(declaration);
    if (node.flags.is_ambient()) {
        return true;
    }
    const is_ident_pat = switch (hir.patAt(node.pat).kind) {
        .Ident => true,
        else => false,
    };
    const is_named_const = node.kind == .Const && is_ident_pat;
    return switch (analysis.decisions.constant(hir, node.init)) {
        .Constant => is_named_const,
        else => false,
    };
}

fn is_type_only_export(hir: auto, analysis: auto, export_id: ExportId): bool {
    if (analysis.has_import_site_export_from(export_id)) {
        return false;
    }
    const clause = hir.exportAt(export_id);
    if (clause.type_only) return true;
    let iter = clause.items.iter();
    while (spec := iter.next()) {
        if (!hir.exportSpecAt(spec).type_only) {
            return false;
        }
    }
    return true;
}

fn find_directive(hir: auto, builtins: auto, atoms: auto, expression: ExprId): Directive? {
    let target_expr = expression;
    let text_opt: Atom? = null;
    switch (hir.exprAt(expression).kind) {
        .Assign assign => {
            if (assign.op == null) {
                switch (hir.exprAt(assign.value).kind) {
                    .String text => {
                        target_expr = assign.target;
                        text_opt = text;
                    }
                    else => return null,
                }
            }
        }
        else => {}
    }
    const kind_opt = builtins.directive_of_expr(target_expr);
    if (kind_opt == null) return null;
    return switch (kind_opt.?) {
        .Visibility => if (text := text_opt) blk: {
            if (vis := parse_visibility(atoms.bytes(text))) {
                break :blk Directive{ Visibility: vis };
            }
            break :blk null;
        } else null,
        .OverriddenName => if (text := text_opt) Directive{ OverriddenName: text } else null,
        .LinkTimeConstant => if (text_opt == null) Directive.LinkTimeConstant else null,
        .AlwaysInline => if (text_opt == null) Directive.AlwaysInline else null,
        .Getter => if (text_opt == null) Directive.Getter else null,
        .Constructor => if (text_opt == null) Directive.Constructor else null,
        .NakedConstructor => if (text_opt == null) Directive.NakedConstructor else null,
    };
}
