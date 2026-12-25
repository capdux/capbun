// Source: bun-v1.5.0 src/aot/lower/positions/functions.rs | Eco: decouple

import ir_declared from "../../ir/declared.cp";
import ir_ids from "../../ir/ids.cp";
import ir_types from "../../ir/types.cp";

pub const DeclaredType = ir_declared.DeclaredType;
pub const Mapped = ir_declared.Mapped;
pub const PositionFlags = ir_declared.PositionFlags;
pub const LayoutId = ir_ids.LayoutId;
pub const TypeId = ir_ids.TypeId;
pub const TypeTable = ir_types.TypeTable;

pub const Atom = u32;
pub const CheckerTypeId = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const SymbolId = u32;

pub struct ClassRef {
    file: FileId,
    cls: ClassId,
}

pub struct FunctionRef {
    file: FileId,
    function: FnId,
}

pub struct ClassMemberPair {
    cls: ClassId,
    member: MemberId,
}

pub struct FunctionPositions {
    this_type: DeclaredType,
    parameters: std.array_list.Managed(DeclaredType),
    result: DeclaredType,
    returned: DeclaredType,
    yielded: DeclaredType,

    ~init() {
        _.parameters.deinit();
    }
}

pub union(enum) ClassDeclaration {
    Class: ClassRef,
    Function: FunctionRef,
}

pub fn compute_function_positions(
    allocator: std.mem.Allocator,
    file: auto,
    function: FnId,
    contents_mod: auto,
): FunctionPositions! {
    const func = file.hir.fnAt(function);
    const source = FunctionRef{
        file: file.file,
        function: function,
    };
    const untyped = DeclaredType.untyped();
    if (file.inputs.library_functions.is_left_out(source)) {
        let params = std.array_list.Managed(DeclaredType).init(allocator);
        errdefer params.deinit();
        let i: usize = 0;
        while (i < func.params.len()) : (i += 1) {
            params.append(untyped)?;
        }
        return FunctionPositions{ this_type: untyped, parameters: params, result: untyped, returned: untyped, yielded: untyped };
    }

    const shape = file.queries.function_signature(source);
    const parameters = compute_parameter_positions(allocator, file, function, shape)?;
    errdefer parameters.deinit();
    const this_type = compute_this_position(file, source, shape);

    let positions = FunctionPositions{
        this_type: this_type,
        parameters: parameters,
        result: untyped,
        returned: untyped,
        yielded: untyped,
    };
    if (shape.result.written.written() == null) {
        return positions;
    }

    positions.result = file.create_position(shape.result);
    const is_async = func.flags.contains(.ASYNC);
    const is_generator = func.flags.contains(.GENERATOR);
    if (!is_async && !is_generator) {
        positions.returned = positions.result;
    } else if (is_async && !is_generator) {
        positions.returned = create_awaited_position(file, shape.result);
    } else {
        const contents = get_contents_types(file, shape.result, .Element, contents_mod);
        positions.yielded = file.create_position(contents);
    }
    return positions;
}

pub fn class_this_type(file: auto, cls_ref: ClassRef, member_opt: MemberId?): DeclaredType {
    const hir = file.queries.files().hir(cls_ref.file);
    let is_receiver_known = true;
    let is_static = false;
    if (member_id := member_opt) {
        const member = hir.memberAt(member_id);
        is_receiver_known = has_known_receiver(member);
        is_static = is_static_member(member);
    }
    if (is_static) {
        if (is_receiver_known) {
            return DeclaredType.from_compiler(TypeTable.FUNCTION);
        }
        return expect_type(TypeTable.FUNCTION);
    }
    const layout = file.class_layout(cls_ref);
    const instance = file.fragment.types.intern_layout(layout);
    if (member_id := member_opt) {
        if (!is_receiver_known) {
            const member = hir.memberAt(member_id);
            const is_written_here = cls_ref.file == file.file && member.func != null;
            const is_tested = is_written_here && is_receiver_tested(file, member.func.?);
            return create_receiver_position(file, instance, is_tested);
        }
    }
    return create_receiver_position(file, instance, true);
}

fn compute_parameter_positions(
    allocator: std.mem.Allocator,
    file: auto,
    function: FnId,
    shape: auto,
): std.array_list.Managed(DeclaredType)! {
    const parameters = file.hir.fnAt(function).params;
    let positions = std.array_list.Managed(DeclaredType).init(allocator);
    errdefer positions.deinit();
    let index: usize = 0;
    while (index < parameters.len()) : (index += 1) {
        if (index >= shape.parameters.len) {
            positions.append(DeclaredType.untyped())?;
            continue;
        }
        const entry = shape.parameters[index];
        let position = file.create_position(entry.types);
        if (!file.is_checked()) {
            note_declared_records(allocator, file, function, u32(index), entry.types)?;
            if (position.is_expected() && file.queries.is_handed_instance(parameters.at(index))) {
                position = position.inferred();
            }
        }
        positions.append(if (entry.is_optional) file.add_undefined(position) else position)?;
    }
    return positions;
}

fn note_declared_records(
    allocator: std.mem.Allocator,
    file: auto,
    function: FnId,
    parameter: u32,
    types: auto,
)! {
    let open = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer open.deinit();
    if (w := types.written.written()) open.append(w)?;
    if (c := types.checked_ok()) open.append(c)?;
    while (open.items.len > 0) {
        const ty = open.pop();
        if (shape := file.queries.type_shape_ok(ty)) {
            switch (shape.kind) {
                .Union members => {
                    for (m of members) open.append(m)?;
                }
                .Object => file.note_declared_record(function, parameter, ty),
                else => {},
            }
        }
    }
}

pub fn find_class_member(file: auto, function: FnId): ClassMemberPair? {
    switch (file.bound.fn_owner(function)) {
        .Member member => {
            if (cls_id := file.bound.member_class(member)) {
                return ClassMemberPair{
                    cls: cls_id,
                    member: member,
                };
            }
            return null;
        }
        .None, .Expr, .Stmt, .Type => return null,
    }
}

pub fn find_layout_of_plain_receiver(file: auto, function: FnId): LayoutId? {
    const file_id = file.file;
    if (pair := find_class_member(file, function)) {
        const decl = ClassDeclaration.Class(ClassRef{ file: file_id, cls: pair.cls });
        if (makes_plain_objects(file, decl)) {
            return find_layout_of_receiver(file, function);
        }
        return null;
    }
    const source = FunctionRef{ file: file_id, function: function };
    let constructor_opt = find_constructor_whose_prototype_holds(file, function);
    if (constructor_opt == null) {
        constructor_opt = file.queries.find_constructor_of_prototype_function(source);
    }
    const constructor = constructor_opt ?? return null;
    let fn_id: FnId = 0;
    switch (file.bound.binding_initializer(file.hir, constructor)) {
        .Function f => fn_id = f,
        .Expression value => {
            switch (file.hir.exprAt(value).kind) {
                .Fn f => fn_id = f,
                else => return null,
            }
        }
        else => return null,
    }
    const ctor_ref = FunctionRef{ file: file_id, function: fn_id };
    if (makes_plain_objects(file, ClassDeclaration.Function(ctor_ref))) {
        return file.constructor_function_layout(ctor_ref);
    }
    return null;
}

/// Whether its objects have no more than properties: no private names, and no built-in class above.
pub fn makes_plain_objects(file: auto, initial_decl: ClassDeclaration): bool {
    let current = initial_decl;
    let depth: u32 = 0;
    while (depth < 16) : (depth += 1) {
        switch (current) {
            .Function func_ref => {
                if (parent := file.queries.constructor_function_parent(func_ref)) {
                    switch (parent) {
                        .Declared above => current = above,
                        .Library => return false,
                    }
                } else {
                    return true;
                }
            }
            .Class cls_ref => {
                const hir = file.queries.files().hir(cls_ref.file);
                const cls_node = hir.classAt(cls_ref.cls);
                let i: usize = 0;
                while (i < cls_node.members.len()) : (i += 1) {
                    const m = cls_node.members.at(i);
                    switch (hir.runtime_member_key(m)) {
                        .Private => return false,
                        else => {},
                    }
                }
                if (cls_node.extends_expr == null) {
                    return true;
                }
                if (cls_ref.file != file.file) {
                    return false;
                }
                if (above := file.find_base_class(cls_ref)) {
                    current = ClassDeclaration.Class(above);
                } else {
                    return false;
                }
            }
        }
    }
    return false;
}

fn is_receiver_tested(file: auto, function: FnId): bool {
    const scope = file.bound.fn_scope(function);
    const this_ref = file.make_this_binding_ref(scope);
    const placement_opt = file.scopes.placement(this_ref);
    if (file.is_checked()) {
        return true;
    }
    if (placement := placement_opt) {
        return placement.is_shared;
    }
    return false;
}

fn create_receiver_position(file: auto, receiver: TypeId, is_tested: bool): DeclaredType {
    * = file;
    if (!is_tested) {
        return expect_type(receiver);
    }
    return DeclaredType.new(Mapped.checked(receiver), null, PositionFlags.empty());
}

fn get_contents_types(file: auto, types: auto, slot: auto, contents_mod: auto): @TypeOf(types) {
    const written = switch (types.written) {
        .Written ty => if (c := contents_mod.find_contents_type(file, ty, slot))
            types.make_written(c)
        else
            types.make_unwritten(),
        .Unwritten, .GaveUp => types.written,
    };
    const checked = if (ty := types.checked_ok())
        if (c := contents_mod.find_contents_type(file, ty, slot))
            types.make_checked_ok(c)
        else
            types.make_checked_unresolved()
    else
        types.checked;
    return types.with_written_and_checked(written, checked);
}

fn create_awaited_position(file: auto, types: auto): DeclaredType {
    const written = switch (types.written) {
        .Written ty => file.queries.awaited_written_type(ty),
        .Unwritten, .GaveUp => types.written,
    };
    const checked = file.queries.awaited_checked_type(types.checked);
    const awaited = types.with_written_and_checked(written, checked);
    let source = file.choose_source(awaited) ?? return DeclaredType.untyped();
    source.mapped.ty = file.fragment.types.unionTypes(source.mapped.ty, TypeTable.OBJECT);
    return file.finish_position(source, PositionFlags.empty());
}

fn compute_this_position(file: auto, source: FunctionRef, shape: auto): DeclaredType {
    const func = file.hir.fnAt(source.function);
    if (func.this_param != null) {
        if (file.queries.is_prototype_object_used(source)) {
            if (layout := file.constructor_function_layout(source)) {
                const instance = file.fragment.types.intern_layout(layout);
                const is_tested = is_receiver_tested(file, source.function);
                return create_receiver_position(file, instance, is_tested);
            }
        }
        return file.create_position(shape.this_type);
    }
    if (pair := find_class_member(file, source.function)) {
        const cls_ref = ClassRef{ file: file.file, cls: pair.cls };
        return class_this_type(file, cls_ref, pair.member);
    }
    if (layout := find_layout_whose_prototype_holds(file, source.function)) {
        return expect_type(file.fragment.types.intern_layout(layout));
    }
    if (constructor := file.queries.find_constructor_of_prototype_function(source)) {
        if (layout := find_allocated_layout(file, constructor)) {
            return expect_type(file.fragment.types.intern_layout(layout));
        }
    }
    if (layout := file.constructor_function_layout(source)) {
        if (file.queries.stores_into_instances_or_prototype_object(source)) {
            const instance = file.fragment.types.intern_layout(layout);
            const is_tested = is_receiver_tested(file, source.function);
            return create_receiver_position(file, instance, is_tested);
        }
    }
    if (layout := find_layout_of_passed_receiver(file, source)) {
        return expect_type(file.fragment.types.intern_layout(layout));
    }
    return DeclaredType.untyped();
}

fn find_layout_of_passed_receiver(file: auto, source: FunctionRef): LayoutId? {
    const hir = file.hir;
    const owner = file.bound.fn_owner(source.function);
    const kind = hir.fnAt(source.function).kind;
    let name: Atom? = null;
    if (kind == .Expr) {
        switch (owner) {
            .Expr written => name = find_name_stored_under(file, written),
            else => {},
        }
    } else if (kind != .Decl) {
        return null;
    }

    let found: LayoutId? = null;
    for (caller of file.queries.functions_passing_receiver(source, name)) {
        const layout = find_layout_of_receiver(file, caller) ?? return null;
        if (prev := found) {
            if (prev != layout) {
                return null;
            }
        }
        found = layout;
    }
    return found;
}

/// `name` of `object.name = function`.
fn find_name_stored_under(file: auto, function: ExprId): Atom? {
    const assignment = switch (file.bound.parent_of_expr(function)) {
        .Expr a => a,
        else => return null,
    };
    switch (file.hir.exprAt(assignment).kind) {
        .Assign assign => {
            if (assign.op != null || assign.value != function) {
                return null;
            }
            if (key := file.hir.member_key(assign.target)) {
                switch (key.member_key) {
                    .Name name => return name,
                    else => return null,
                }
            }
            return null;
        }
        else => return null,
    }
}

fn find_layout_of_receiver(file: auto, function: FnId): LayoutId? {
    if (pair := find_class_member(file, function)) {
        if (is_static_member(file.hir.memberAt(pair.member))) {
            return null;
        }
        return file.own_class_layout(pair.cls);
    }
    if (layout := find_layout_whose_prototype_holds(file, function)) {
        return layout;
    }
    const source = FunctionRef{ file: file.file, function: function };
    const constructor = file.queries.find_constructor_of_prototype_function(source) ?? return null;
    return find_allocated_layout(file, constructor);
}

fn find_layout_whose_prototype_holds(file: auto, function: FnId): LayoutId? {
    const constructor = find_constructor_whose_prototype_holds(file, function) ?? return null;
    return find_allocated_layout(file, constructor);
}

fn find_constructor_whose_prototype_holds(file: auto, function: FnId): SymbolId? {
    const hir = file.hir;
    const bound = file.bound;
    if (hir.fnAt(function).kind != .Expr) {
        return null;
    }
    let owner = switch (bound.fn_owner(function)) {
        .Expr e => e,
        else => return null,
    };
    while (true) {
        const statement = switch (bound.parent_of_expr(owner)) {
            .Stmt s => s,
            else => break,
        };
        switch (hir.stmtAt(statement).kind) {
            .Return => {},
            else => return null,
        }
        const around = switch (bound.code_unit(bound.scope_of_stmt(statement))) {
            .Function f => f,
            else => return null,
        };
        if (!bound.has_immediately_invoked_function_expression(hir, around)) {
            return null;
        }
        const written = switch (bound.fn_owner(around)) {
            .Expr e => e,
            else => return null,
        };
        const call = switch (bound.parent_of_expr(written)) {
            .Expr c => c,
            else => return null,
        };
        owner = call;
    }

    const assignment = switch (bound.parent_of_expr(owner)) {
        .Expr a => a,
        else => return null,
    };
    const assign = switch (hir.exprAt(assignment).kind) {
        .Assign a => a,
        else => return null,
    };
    if (assign.op != null || assign.value != owner) {
        return null;
    }
    const prototype = switch (hir.exprAt(assign.target).kind) {
        .Dot d => d.obj,
        else => return null,
    };
    const proto_dot = switch (hir.exprAt(prototype).kind) {
        .Dot d => d,
        else => return null,
    };
    if (proto_dot.name != file.known_prototype_atom()) {
        return null;
    }
    switch (hir.exprAt(proto_dot.obj).kind) {
        .Ident => {},
        else => return null,
    }
    return switch (bound.binding(proto_dot.obj)) {
        .Symbol symbol => symbol,
        else => null,
    };
}

fn find_allocated_layout(file: auto, constructor: SymbolId): LayoutId? {
    const hir = file.hir;
    const bound = file.bound;
    let fn_id: FnId = 0;
    switch (bound.binding_initializer(hir, constructor)) {
        .Class cls_id => return file.own_class_layout(cls_id),
        .Function f => fn_id = f,
        .Expression initializer => {
            switch (hir.exprAt(initializer).kind) {
                .Fn f => fn_id = f,
                .Ident => {
                    const cls_ref = file.queries.only_class_stored_in_variable(initializer) ?? return null;
                    return file.class_layout(cls_ref);
                }
                else => return null,
            }
        }
        else => return null,
    }
    return file.constructor_function_layout(FunctionRef{
        file: file.file,
        function: fn_id,
    });
}

pub fn is_static_member(member: auto): bool {
    return member.kind == .StaticBlock || member.flags.contains(.STATIC);
}

pub fn has_known_receiver(member: auto): bool {
    return switch (member.kind) {
        .Property, .StaticBlock => true,
        .Constructor => !member.flags.contains(.STATIC),
        else => false,
    };
}

fn expect_type(ty: TypeId): DeclaredType {
    return DeclaredType.new(Mapped.expected(ty), null, PositionFlags.empty());
}
