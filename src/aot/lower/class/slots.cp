// Source: bun-v1.5.0 src/aot/lower/class/slots.rs | Eco: decouple

import ir_declared from "../../ir/declared.cp";
import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";

pub const HomeObjectKind = ir_gen.HomeObjectKind;
pub const Variable = ir_gen.Variable;
pub const VariableFlags = ir_gen.VariableFlags;
pub const VariableInitialization = ir_gen.VariableInitialization;
pub const ClassSlot = ir_keys.ClassSlot;
pub const PrivateStatePart = ir_keys.PrivateStatePart;
pub const VariableKey = ir_keys.VariableKey;
pub const DeclaredType = ir_declared.DeclaredType;
pub const OpaqueKind = ir_types.OpaqueKind;
pub const Type = ir_types.Type;
pub const ValueId = ir_ids.ValueId;
pub const VariableId = ir_ids.VariableId;
pub const ClassId = u32;
pub const MemberId = u32;
pub const SymbolId = u32;

pub struct EnclosingMember {
    class_id: ClassId,
    member: MemberId,
}

pub struct ClassHome {
    kind: HomeObjectKind,
    object: ValueId,
}

pub fn get_class_slot(lowering: auto, class_id: ClassId, slot: ClassSlot): ValueId {
    const class_scope = lowering.file.bound.class_scope[class_id];
    return lowering.get_slot(class_scope, .{ Class: slot });
}

pub fn set_class_slot(lowering: auto, class_id: ClassId, slot: ClassSlot, value: ValueId) {
    const class_scope = lowering.file.bound.class_scope[class_id];
    lowering.set_slot(class_scope, .{ Class: slot }, value);
}

pub fn get_private_state_slot(
    lowering: auto,
    state: SymbolId,
    part: PrivateStatePart,
): ValueId {
    const variable = private_state_variable(lowering.file, state, part);
    return lowering.builder.get_module_variable(variable);
}

pub fn set_private_state_slot(
    lowering: auto,
    state: SymbolId,
    part: PrivateStatePart,
    value: ValueId,
) {
    const variable = private_state_variable(lowering.file, state, part);
    lowering.builder.put_module_variable(variable, value);
}

pub fn find_enclosing_member(lowering: auto): EnclosingMember? {
    const bound = lowering.file.bound;
    const innermost = lowering.innermost_scope();
    const owner = lowering.file.scopes.lexical_owner(innermost);
    const member: MemberId = switch (bound.code_unit(owner)) {
        .Function function => switch (bound.fns[function].owner) {
            .Member m => m,
            .None, .Expr, .Stmt, .Type => return null,
        },
        .FieldInitializer m => m,
        .File => return null,
    };
    const class_id = bound.member_class(member) ?? return null;
    return EnclosingMember{ class_id: class_id, member: member };
}

pub fn get_class_home(lowering: auto): ClassHome {
    const enclosing_opt = find_enclosing_member(lowering);
    if (enclosing_opt == null) {
        std.debug.assert(false);
        return ClassHome{ kind: HomeObjectKind.Object, object: lowering.builder.@"undefined"() };
    }
    const enclosing = enclosing_opt.?;
    const class_object = get_class_slot(lowering, enclosing.class_id, ClassSlot.ClassObject);
    const node = lowering.file.hir.memberAt(enclosing.member);
    if (node.flags.contains(.STATIC) || node.kind == .StaticBlock) {
        return ClassHome{ kind: HomeObjectKind.Object, object: class_object };
    }
    return ClassHome{ kind: HomeObjectKind.ClassPrototype, object: class_object };
}

fn private_state_variable(
    file: auto,
    state: SymbolId,
    part: PrivateStatePart,
): VariableId {
    return file.ensure_variable(VariableKey{
        PrivateState: .{
            state: .{ file: file.file, id: state },
            part: part,
        },
    });
}

pub fn create_private_state_variable(
    file: auto,
    part: PrivateStatePart,
): Variable {
    let declared: DeclaredType = undefined;
    let initialization: VariableInitialization = undefined;
    switch (part) {
        .Collection => {
            declared = DeclaredType.untyped();
            initialization = VariableInitialization.Undefined;
        }
        .Token => {
            const token = file.fragment.types.intern(Type.opaque(OpaqueKind.ClassToken));
            declared = DeclaredType.from_compiler(token);
            initialization = VariableInitialization.Uninitialized;
        }
    }
    return Variable{
        name: null,
        module: file.module_id(),
        declared: declared,
        initialization: initialization,
        function: null,
        owner: null,
        flags: VariableFlags.default(),
        place: null,
    };
}
