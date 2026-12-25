// Source: bun-v1.5.0 src/aot/lower/function_types.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import ir_declared from "../ir/declared.cp";
import ir_gen from "../ir/generated.cp";

pub const FunctionId = ir_ids.FunctionId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const DeclaredType = ir_declared.DeclaredType;
pub const FunctionFlags = ir_gen.FunctionFlags;
pub const FunctionKind = ir_gen.FunctionKind;
pub const FunctionRole = ir_gen.FunctionRole;
pub const FunctionSyntax = ir_gen.FunctionSyntax;
pub const SourceRange = ir_gen.SourceRange;

pub const SignatureId = u32;
pub const FileId = u32;
pub const ClassId = u32;
pub const FnId = u32;

pub struct ClassRef { file: FileId, cls: ClassId }
pub struct FunctionRef { file: FileId, function: FnId }
pub const FunctionTypes = std.array_list.Managed(FunctionId);

pub struct FunctionTypeState {
    declared: std.array_list.Managed(FunctionId),
    classes: std.AutoHashMap(ClassRef, FunctionId),
    asked_for: FunctionTypes?,

    static fn init(allocator: std.mem.Allocator): FunctionTypeState {
        return FunctionTypeState{
            declared: std.array_list.Managed(FunctionId).init(allocator),
            classes: std.AutoHashMap(ClassRef, FunctionId).init(allocator),
            asked_for: null,
        };
    }

    ~init() {
        _.declared.deinit();
        _.classes.deinit();
        if (_.asked_for != null) {
            _.asked_for.?.deinit();
            _.asked_for = null;
        }
    }

    fn begin_list(*_, allocator: std.mem.Allocator) {
        if (_.asked_for != null) _.asked_for.?.deinit();
        _.asked_for = FunctionTypes.init(allocator);
    }

    fn take_list(*_): FunctionTypes? {
        const list = _.asked_for;
        _.asked_for = null;
        return list;
    }

    fn record_asked(*_, function_type: FunctionId)! {
        if (_.asked_for != null) _.asked_for.?.append(function_type)?;
    }

    fn add_declared(*_, function_type: FunctionId): bool! {
        let lo: usize = 0;
        let hi: usize = _.declared.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.declared.items[mid];
            if (cur == function_type) return false;
            if (cur < function_type) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        _.declared.insert(lo, function_type)?;
        return true;
    }
}

pub fn begin_list_of_function_types(file: auto, allocator: std.mem.Allocator) {
    file.types.function_types.begin_list(allocator);
}

pub fn take_list_of_function_types(file: auto): FunctionTypes? {
    return file.types.function_types.take_list();
}

fn list_function_type(file: auto, function_type: FunctionId): FunctionId! {
    file.types.function_types.record_asked(function_type)?;
    return function_type;
}

pub fn find_function_type(file: auto, signatures: []const SignatureId): (FunctionId?)! {
    const decl_opt = file.queries.declaration_of_signatures(signatures);
    if (decl_opt == null) return null;
    const function_type = declare_signature(file, decl_opt.?)?;
    return list_function_type(file, function_type)?;
}

pub fn find_class_function_type(file: auto, cls: ClassRef, class_mod: auto): FunctionId! {
    const function_type = declare_class_function_type(file, cls, class_mod)?;
    return list_function_type(file, function_type)?;
}

pub fn declare_function_type_again(file: auto, function_type: FunctionId)! {
    const key = file.function_key(function_type);
    switch (key) {
        .Signature decl => {
            * = declare_signature(file, decl)?;
        }
        else => {
            * = file.reference_function(key);
            * = file.types.function_types.add_declared(function_type)?;
        }
    }
}

fn declare_class_function_type(file: auto, cls: ClassRef, class_mod: auto): FunctionId! {
    if (existing := file.types.function_types.classes.get(cls)) {
        return existing;
    }
    let function_type: FunctionId = undefined;
    if (ctor := find_explicit_constructor(file, cls, class_mod)) {
        function_type = declare_signature(file, ctor)?;
    } else {
        function_type = file.reference_function(FunctionKey{ ClassSignature: cls });
        * = file.types.function_types.add_declared(function_type)?;
    }
    file.types.function_types.classes.put(cls, function_type)?;
    return function_type;
}

fn declare_signature(file: auto, declaration: FunctionRef): FunctionId! {
    const function_type = file.reference_function(FunctionKey{ Signature: declaration });
    if (file.types.function_types.add_declared(function_type)?) {
        if (impl_ref := file.queries.overload_implementation(declaration)) {
            const impl_fn = file.reference_function(FunctionKey{ Source: impl_ref });
            file.fragment.add_function_type_edge(impl_fn, function_type);
        }
    }
    return function_type;
}

pub fn define_signatures(file: auto) {
    let declared = file.types.function_types.declared.items;
    let i: usize = 1;
    while (i < declared.len) : (i += 1) {
        const cur = declared[i];
        const cur_key = file.function_key(cur);
        let j: usize = i;
        while (j > 0 && file.compare_function_keys(file.function_key(declared[j - 1]), cur_key) > 0) {
            declared[j] = declared[j - 1];
            j -= 1;
        }
        declared[j] = cur;
    }
    const signature = file.make_signature_function();
    for (function_type of declared) {
        file.fragment.define_function(function_type, signature);
    }
    file.types.function_types.declared.clearRetainingCapacity();
}

pub fn find_explicit_constructor(file: auto, cls: ClassRef, class_mod: auto): FunctionRef? {
    const hir = file.queries.files().hir(cls.file);
    for (member of class_mod.runtime_members(hir, cls.cls)) {
        if (hir.runtime_member_kind(member) == .Constructor) {
            return FunctionRef{ file: cls.file, function: hir.memberAt(member).func };
        }
    }
    return null;
}
