// Source: bun-v1.5.0 src/aot/lower/class/accessors.rs | Eco: decouple

import ir_declared from "../../ir/declared.cp";
import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import load_proj from "../../load/project.cp";

pub const FunctionFlags = ir_gen.FunctionFlags;
pub const FunctionKind = ir_gen.FunctionKind;
pub const MethodKind = ir_gen.MethodKind;
pub const DeclaredType = ir_declared.DeclaredType;
pub const FunctionId = ir_ids.FunctionId;
pub const StringId = ir_ids.StringId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const FileId = load_proj.FileId;
pub const MemberId = u32;

pub enum AccessorFunction {
    Getter,
    Setter,
    PrivateNameTest,
}

pub fn declare_accessor_function(
    file: auto,
    member: MemberId,
    function: AccessorFunction,
): FunctionId {
    const key = get_function_key(file.file, member, function);
    if (existing := file.find_declared_function(key)) {
        return existing;
    }
    const position = file.hir.memberAt(member).name_pos;
    const kind: FunctionKind = switch (function) {
        .Getter => FunctionKind.Getter,
        .Setter => FunctionKind.Setter,
        .PrivateNameTest => FunctionKind.Method,
    };
    let header = file.create_function_header(key, kind, position);
    header.flags |= FunctionFlags.HAS_THIS;
    header.name = find_function_name(file, member);
    switch (function) {
        .Setter => {
            header.push_parameter(DeclaredType.untyped());
            header.length = 1;
        }
        .Getter, .PrivateNameTest => {}
    }
    return file.insert_declared_function(key, header);
}

pub fn lower_accessor_function(
    file: auto,
    function: FunctionId,
    member: MemberId,
    kind: MethodKind,
) {
    const position = file.hir.memberAt(member).name_pos;
    let lowering = file.begin_function_lowering(function);
    lowering.count_accessor_function(member, kind);
    const this_val = lowering.builder.this_value().?;
    lowering.set_position(position);
    const result = switch (kind) {
        .Getter => if (stored := find_member_storage(lowering.file, member))
            lowering.emit_stored_read(stored, this_val)
        else blk: {
            std.debug.assert(false);
            break :blk lowering.builder.@"undefined"();
        },
        .Setter => blk: {
            const value = lowering.builder.parameter(0);
            if (stored := find_member_storage(lowering.file, member)) {
                lowering.emit_stored_write(stored, this_val, value, null);
            } else {
                std.debug.assert(false);
            }
            break :blk lowering.builder.@"undefined"();
        },
        .Method => blk: {
            std.debug.assert(false);
            break :blk lowering.builder.@"undefined"();
        },
    };
    lowering.emit_return(result, null);
    lowering.finish();
}

pub fn lower_private_name_test(
    file: auto,
    function: FunctionId,
    member: MemberId,
) {
    const position = file.hir.memberAt(member).name_pos;
    const name = file.bound.private_name_of_member(member).?;
    let lowering = file.begin_function_lowering(function);
    const this_val = lowering.builder.this_value().?;
    lowering.set_position(position);
    const result = lowering.emit_name_test(this_val, name);
    lowering.emit_return(result, null);
    lowering.finish();
}

fn find_member_storage(file: auto, member: MemberId): @TypeOf(file.resolve_accessor_storage(member))? {
    if (file.is_auto_accessor(member)) {
        return file.resolve_accessor_storage(member);
    }
    const name = file.bound.private_name_of_member(member) ?? return null;
    return switch (file.bound.private_name(name).members) {
        .Field field => file.stored_value_of_name(file.resolve_private_name(name), field),
        else => null,
    };
}

fn get_function_key(file: FileId, member: MemberId, function: AccessorFunction): FunctionKey {
    return switch (function) {
        .Getter => FunctionKey{ AccessorGetter: .{ file: file, member: member } },
        .Setter => FunctionKey{ AccessorSetter: .{ file: file, member: member } },
        .PrivateNameTest => FunctionKey{ PrivateNameTest: .{ file: file, member: member } },
    };
}

fn find_function_name(file: auto, member: MemberId): StringId? {
    return switch (file.hir.runtime_member_key(member)) {
        .Name name => file.intern_atom(name),
        .Private name => file.intern_private_name_of_member(file.file, member, name),
        .Computed => null,
        .None => {
            std.debug.assert(false);
            return null;
        }
    };
}
