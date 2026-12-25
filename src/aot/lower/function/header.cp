// Source: bun-v1.5.0 src/aot/lower/function/header.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import builtin_table from "../../builtins/table.cp";
import ir_declared from "../../ir/declared.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";

pub const BuiltinClass = builtin_id.BuiltinClass;
pub const FramesMark = builtin_table.FramesMark;
pub const DeclaredType = ir_declared.DeclaredType;
pub const Mapped = ir_declared.Mapped;
pub const PositionFlags = ir_declared.PositionFlags;
pub const Function = ir_generated.Function;
pub const FunctionFlags = ir_generated.FunctionFlags;
pub const FunctionKind = ir_generated.FunctionKind;
pub const FunctionSyntax = ir_generated.FunctionSyntax;
pub const SourceRange = ir_generated.SourceRange;
pub const FunctionId = ir_ids.FunctionId;
pub const StringId = ir_ids.StringId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const Primitives = ir_types.Primitives;
pub const TypeTable = ir_types.TypeTable;

pub const Atom = u32;
pub const ClassId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const ScopeId = u32;

pub struct FunctionRef {
    file: FileId,
    function: FnId,
}

pub struct EnclosingHeaderInfo {
    enclosing_runtime_function: FunctionId? = null,
    inherited_flags: FunctionFlags = FunctionFlags.empty(),
    inherited_syntax: FunctionSyntax = FunctionSyntax.empty(),
}

pub fn intern_own_name(file: auto, function: FnId): StringId {
    const func = file.hir.fnAt(function);
    const binding = switch (func.kind) {
        .Decl, .Expr => file.make_symbol_binding(file.bound.declared_symbol_fn(function)),
        else => file.make_free_binding(),
    };
    return file.intern_function_name(binding, func.name);
}

/// Whether the function has a name of its own, and shows it.
pub fn shows_own_name(file: auto, function: FnId): bool {
    const func = file.hir.fnAt(function);
    if (func.name == null) {
        return false;
    }
    const owner = file.bound.fn_owner(function);
    switch (owner) {
        .Expr value => {
            if (func.kind == .Expr) {
                const own_name = file.bound.declared_symbol_fn(function);
                return !file.leaves_out_own_name(value, file.make_symbol_binding(own_name));
            }
            return true;
        }
        else => return true,
    }
}

pub fn is_derived_constructor(file: auto, function: FnId, class_mod: auto): bool {
    const cls_opt = file.bound.function_class(function);
    if (file.hir.runtime_function_kind(function) != .Constructor) {
        return false;
    }
    if (cls := cls_opt) {
        return class_mod.is_derived_class(file.hir, cls);
    }
    return false;
}

fn find_enclosing_key(file: auto, key: FunctionKey): FunctionKey? {
    const bound = file.bound;
    let scope_opt: ScopeId? = null;
    switch (key) {
        .Source source => {
            if (file.inputs.modules.inner_module(file.file, source.function) != null) {
                return null;
            }
            const top = bound.fn_scope(source.function);
            scope_opt = bound.scope_parent(top);
        }
        .ImplicitConstructor cls => {
            scope_opt = bound.class_scope_of(cls.class);
        }
        .InstanceInitializer cls => {
            scope_opt = bound.class_scope_of(cls.class);
        }
        .StaticInitializer cls => {
            scope_opt = bound.class_scope_of(cls.class);
        }
        .AccessorGetter info => {
            if (cls_id := bound.member_class(info.member)) {
                scope_opt = bound.class_scope_of(cls_id);
            } else {
                return null;
            }
        }
        .AccessorSetter info => {
            if (cls_id := bound.member_class(info.member)) {
                scope_opt = bound.class_scope_of(cls_id);
            } else {
                return null;
            }
        }
        .PrivateNameTest info => {
            if (cls_id := bound.member_class(info.member)) {
                scope_opt = bound.class_scope_of(cls_id);
            } else {
                return null;
            }
        }
        else => return null,
    }

    while (scope := scope_opt) {
        const unit = bound.code_unit(scope);
        let initialized_class: ClassId = 0;
        switch (unit) {
            .File => return null,
            .Function => {
                const enclosing = file.scopes.function_key(unit);
                switch (enclosing) {
                    .StaticInitializer cls => {
                        initialized_class = cls.class;
                    }
                    .ModuleBody,
                    .WrappedModuleBody,
                    .FacadeBody,
                    .CheckBody,
                    .Instantiation,
                    .Source,
                    .Signature,
                    .ClassSignature,
                    .ImplicitConstructor,
                    .InstanceInitializer,
                    .AccessorGetter,
                    .AccessorSetter,
                    .PrivateNameTest,
                    .ModuleRequest,
                    .CopiedGetter,
                    .PrototypeMaker,
                    .ExportSetter,
                    => return enclosing,
                }
            }
            .FieldInitializer member => {
                if (cls_id := bound.member_class(member)) {
                    initialized_class = cls_id;
                } else {
                    return null;
                }
            }
        }
        scope_opt = bound.class_scope_of(initialized_class);
    }
    return null;
}

pub fn compute_function_kind(file: auto, function: FnId, class_mod: auto): FunctionKind {
    return switch (file.hir.runtime_function_kind(function)) {
        .Decl, .Expr => .Plain,
        .Arrow => .Arrow,
        .Method, .StaticBlock => .Method,
        .Getter => .Getter,
        .Setter => .Setter,
        .Constructor => if (is_derived_constructor(file, function, class_mod)) .DerivedConstructor else .BaseConstructor,
        else => .Plain,
    };
}

pub fn compute_rest_position(file: auto, position: DeclaredType): DeclaredType {
    const declared = file.fragment.types.without_primitives(position.ty, Primitives.NULLISH);
    const ty = if (is_array_type(file.fragment.types.get(declared))) declared else TypeTable.ARRAY;
    const flags = position.flags.without(PositionFlags.IS_EXPECTED);
    return DeclaredType.new(
        Mapped.checked(ty),
        null,
        flags.unionWith(PositionFlags.IS_FROM_COMPILER),
    );
}

pub fn find_end_of_function(file: auto, function: FnId): u32? {
    return end_of_function(file.hir, file.bound, function);
}

/// Where the file has the text of a function or of a class that may be in a copy.
pub fn written_range(file: auto, start: u32, end: u32): SourceRange {
    return SourceRange{
        start: file.hir.written_position(start),
        end: file.hir.written_position(end),
    };
}

pub fn compute_text_range(file: auto, function: FnId): SourceRange {
    if (end := find_end_of_function(file, function)) {
        return written_range(file, file.hir.fnAt(function).text_start, end);
    }
    return SourceRange.empty();
}

pub fn end_of_function(hir: auto, bound: auto, function: FnId): u32? {
    return switch (bound.fn_owner(function)) {
        .Expr expression => hir.exprAt(expression).end,
        .Stmt statement => hir.stmtAt(statement).loc.end,
        .Member member => hir.memberAt(member).loc.end,
        .Type, .None => null,
    };
}

fn inherit_enclosing_header(file: auto, key: FunctionKey): EnclosingHeaderInfo {
    const enclosing_opt = find_enclosing_key(file, key);
    if (enclosing := enclosing_opt) {
        if (!file.is_key_of_other_part(enclosing)) {
            const enclosing_id = file.reference_function(enclosing);
            const header = file.function_header(enclosing_id);
            const hidden = if (file.fragment.lists_functions_inside(enclosing_id))
                FunctionFlags.empty()
            else
                header.flags.intersect(FunctionFlags.IS_HIDDEN_IN_STACK_TRACES);
            const inherited_syntax = header.syntax.intersect(FunctionSyntax.IS_SHOWN_AS_NATIVE_CODE);
            return EnclosingHeaderInfo{
                enclosing_runtime_function: header.enclosing_runtime_function,
                inherited_flags: hidden,
                inherited_syntax: inherited_syntax,
            };
        }
    }
    return EnclosingHeaderInfo{};
}

pub fn create_header(
    file: auto,
    key: FunctionKey,
    kind: FunctionKind,
    position: u32,
): Function {
    const inherited = inherit_enclosing_header(file, key);
    let flags = file.scopes.entry_flags(key).unionWith(inherited.inherited_flags);
    if (file.is_checked()) {
        flags = flags.unionWith(FunctionFlags.IS_CHECKED);
    }
    return file.make_default_function(
        null,
        file.module_id(),
        file.hir.written_position(position),
        SourceRange.empty(),
        kind,
        file.source.function_role(),
        flags,
        0,
        inherited.inherited_syntax,
        inherited.enclosing_runtime_function,
        file.capture_positions(key),
        DeclaredType.untyped(),
    );
}

pub fn declare_source_function(
    file: auto,
    function: FnId,
    name: StringId?,
    class_mod: auto,
    gen_mod: auto,
): FunctionId {
    const source = FunctionRef{
        file: file.file,
        function: function,
    };
    const key = FunctionKey.makeSource(source);
    const id = file.declare_function_with_header(key, create_source_header(file, function, name, class_mod, gen_mod));
    if (!file.inputs.library_functions.is_left_out(source) && !file.is_of_other_part(function)) {
        * = file.constructor_function_layout(source);
    }
    return id;
}

/// A function that shows itself as `function` and captures nothing.
pub fn create_header_of_copy(
    file: auto,
    key: FunctionKey,
    function: FnId,
    name: StringId,
    class_mod: auto,
    gen_mod: auto,
): Function {
    let header = create_source_header(file, function, name, class_mod, gen_mod);
    header.captures = file.capture_positions(key);
    return header;
}

pub fn create_header_of_missing_function(
    file: auto,
    function: FnId,
    name: StringId?,
): Function {
    const flags = if (file.is_checked()) FunctionFlags.IS_CHECKED else FunctionFlags.empty();
    return file.make_missing_function(
        name,
        file.module_id(),
        file.hir.written_position(file.hir.fnAt(function).start),
        .Plain,
        file.source.function_role(),
        flags,
        DeclaredType.untyped(),
    );
}

pub fn declare_source_function_with(
    file: auto,
    function: FnId,
    class_mod: auto,
    gen_mod: auto,
    ctx: auto,
    adjust_header: auto,
): FunctionId {
    const source = FunctionRef{
        file: file.file,
        function: function,
    };
    const key = FunctionKey.makeSource(source);
    let header = create_source_header(file, function, null, class_mod, gen_mod);
    adjust_header(ctx, file, &header);
    const id = file.declare_function_with_header(key, header);
    if (!file.inputs.library_functions.is_left_out(source) && !file.is_of_other_part(function)) {
        * = file.constructor_function_layout(source);
    }
    return id;
}

pub fn create_source_header(
    file: auto,
    function: FnId,
    name: StringId?,
    class_mod: auto,
    gen_mod: auto,
): Function {
    const hir = file.hir;
    const func = hir.fnAt(function);
    const source = FunctionRef{
        file: file.file,
        function: function,
    };
    const key = FunctionKey.makeSource(source);
    const is_of_other_part = file.is_of_other_part(function);
    const kind = compute_function_kind(file, function, class_mod);
    const position = switch (kind) {
        .BaseConstructor, .DerivedConstructor => file.parameters_position(function),
        else => func.start,
    };
    let header = create_header(file, key, kind, position);

    if (mark := find_frames_mark(file, function)) {
        switch (mark) {
            .NativeCode => {
                header.syntax = header.syntax.unionWith(FunctionSyntax.IS_SHOWN_AS_NATIVE_CODE);
            }
            .Hidden => {
                header.flags = header.flags.unionWith(FunctionFlags.IS_HIDDEN_IN_STACK_TRACES);
            }
        }
    }

    if (header.enclosing_runtime_function != null || header.syntax.contains(FunctionSyntax.IS_SHOWN_AS_NATIVE_CODE)) {
        header.position = file.parameters_position(function);
    }

    header.flags = header.flags.unionWith(compute_source_flags(hir, function, gen_mod));
    const shows_name = shows_own_name(file, function);
    if (shows_name) {
        header.flags = header.flags.unionWith(FunctionFlags.HAS_EXPLICIT_NAME);
    }
    if (file.inputs.library_functions.is_left_out(source)) {
        header.flags = header.flags.without(gen_mod.coroutine_flags(hir, function));
    }

    if (given_name := name) {
        header.name = given_name;
    } else if (shows_name) {
        header.name = intern_own_name(file, function);
    } else if (func.flags.contains(.DEFAULT)) {
        header.flags = header.flags.unionWith(FunctionFlags.HAS_EXPLICIT_NAME);
        header.name = file.default_export_name();
    } else {
        header.name = null;
    }

    if (header.flags.contains(FunctionFlags.IS_ASYNC) && file.has_live_await(function)) {
        header.syntax = header.syntax.unionWith(FunctionSyntax.HAS_LIVE_AWAIT);
    }

    const wrapped = file.inputs.modules.wrapped();
    if (wrapped.runs_once_per_closure(source.file, function)) {
        header.syntax = header.syntax.unionWith(FunctionSyntax.RUNS_ONCE_PER_CLOSURE);
    }

    header.source_range = compute_text_range(file, function);
    const asked = file.find_originals_asked_for(function, header.source_range);
    if (asked.may_be_own) {
        header.syntax = header.syntax.unionWith(FunctionSyntax.MAY_IMPORT_OWN_ORIGINAL);
    }
    header.requested_originals = asked.names;

    let count: u32 = 0;
    const param_count = func.params.len();
    let idx: usize = 0;
    while (idx < param_count) : (idx += 1) {
        const param = hir.paramAt(func.params.at(idx));
        if (param.default != null || param.flags.contains(.REST)) {
            break;
        }
        count += 1;
    }
    header.length = count;

    if (!is_of_other_part) {
        add_positions(file, function, &header);
    }
    if (hir.runtime_function_kind(function) == .Constructor) {
        const cls_id = file.bound.function_class(function).?;
        file.finish_constructor_header(cls_id, name, &header);
    }
    return header;
}

pub fn add_positions(file: auto, function: FnId, header: *Function) {
    const declared = file.function_positions(function);
    const has_strict_this = header.flags.contains(FunctionFlags.HAS_THIS) && !header.flags.contains(FunctionFlags.IS_SLOPPY);
    if (has_strict_this) {
        header.this_type = declared.this;
    }
    header.parameters.cloneFrom(declared.parameters);
    if (header.flags.contains(FunctionFlags.HAS_REST_PARAMETER) && header.parameters.items.len > 0) {
        const last_idx = header.parameters.items.len - 1;
        header.parameters.items[last_idx] = compute_rest_position(file, header.parameters.items[last_idx]);
    }
    const key = FunctionKey.makeSource(FunctionRef{
        file: file.file,
        function: function,
    });
    const undeclared = file.scopes.undeclared_parameters(key);
    let i: u32 = 0;
    while (i < undeclared) : (i += 1) {
        header.parameters.append(DeclaredType.untyped());
    }
    header.results.clearRetainingCapacity();
    header.results.append(declared.result);
}

/// The header of a function that another part lowers has no positions until a call asks for them.
pub fn complete_header(file: auto, id: FunctionId) {
    switch (file.function_key(id)) {
        .Source source => {
            const function = source.function;
            if (file.is_of_other_part(function) && file.needs_positions_of_other_part(function)) {
                let header = file.function_header(id).clone();
                add_positions(file, function, &header);
                file.set_function_header(id, header);
            }
        }
        else => {},
    }
}

fn find_frames_mark(file: auto, function: FnId): FramesMark? {
    const hir = file.hir;
    if (file.source.dialect() != .Runtime) {
        return null;
    }
    switch (hir.fnAt(function).body) {
        .Block statements => {
            if (statements.len == 0) {
                return null;
            }
            const first_stmt = hir.stmtAt(hir.id_at(statements, 0));
            switch (first_stmt.kind) {
                .Expr first_expr => {
                    switch (hir.exprAt(first_expr).kind) {
                        .String text => return builtin_table.frames_mark_of(file.queries.atom_bytes(text)),
                        else => return null,
                    }
                }
                else => return null,
            }
        }
        else => return null,
    }
}

pub fn compute_source_flags(hir: auto, function: FnId, gen_mod: auto): FunctionFlags {
    const func = hir.fnAt(function);
    let flags = gen_mod.coroutine_flags(hir, function);
    if (!func.is_strict()) {
        flags = flags.unionWith(FunctionFlags.IS_SLOPPY);
    }
    if (func.params.len() > 0) {
        const last_param = hir.paramAt(func.params.at(func.params.len() - 1));
        if (last_param.flags.contains(.REST)) {
            flags = flags.unionWith(FunctionFlags.HAS_REST_PARAMETER);
        }
    }
    const has_written_this = switch (hir.runtime_function_kind(function)) {
        .Arrow, .Constructor => false,
        else => func.this_param != null,
    };
    if (has_written_this) {
        flags = flags.unionWith(FunctionFlags.HAS_THIS);
    }
    return flags;
}

pub fn is_array_type(ty: auto): bool {
    if (ty.classes.len != 1) {
        return false;
    }
    const part = ty.classes[0];
    return part.builtin_class == BuiltinClass.Array && ty.isOnlyClass(BuiltinClass.Array, part.contents);
}
