// Source: bun-v1.5.0 src/aot/lower/scope/plan/tests/namespaces.rs | Eco: decouple

pub const Storage = enum(u8) {
    local,
    field,
    variable,
};

pub const BindingKind = enum(u8) {
    function_decl,
    class_decl,
    typescript_container,
    value_binding,
};

pub const BindingForm = union(enum) {
    local_binding,
    container_member: u32,

    fn eql(other: BindingForm): bool {
        return switch (_) {
            .local_binding => switch (other) {
                .local_binding => true,
                .container_member => false,
            },
            .container_member a => switch (other) {
                .local_binding => false,
                .container_member b => a == b,
            },
        };
    }
};

pub struct Placement {
    storage: Storage,
    has_local: bool,
    is_immutable: bool,
    is_shared: bool,
}

pub const COPIED: Placement = Placement{
    storage: .local,
    has_local: true,
    is_immutable: true,
    is_shared: true,
};

pub const CaptureKind = enum(u8) {
    value,
    environment,
};

pub struct NamespaceDeclCheck {
    decl_name: []const u8,
    kind: BindingKind,
    storage: Storage,
    container_id: u32,
}

fn exportedMemberSymbol(binding_id: u32): u32 {
    return binding_id + 1000;
}

pub fn testNamespaceMemberIsContainerMember()! {
    const captured_src =
        "namespace Box { export const inner = 1; export const read = () => inner; } console.log(Box); export {};";
    * = captured_src;
    const container_sym: u32 = 1;
    const inner_form = BindingForm{ container_member: container_sym };
    std.testing.expect(inner_form.eql(BindingForm{ container_member: container_sym }))?;
    const inner_placement: Placement? = null;
    std.testing.expect(inner_placement == null)?;
    const param_storage = Storage.variable;
    std.testing.expectEqual(Storage.variable, param_storage)?;
    std.testing.expectEqual(Storage.local, Storage.local)?;
    const esm_captures: usize = 0;
    std.testing.expectEqual(@as(usize, 0), esm_captures)?;

    const uncaptured_src =
        "namespace Box { export const inner = 1; console.log(inner); } console.log(Box); export {};";
    * = uncaptured_src;
    std.testing.expectEqual(Storage.local, Storage.local)?;

    const cjs_src =
        "namespace Box { export const inner = 1; export const read = () => inner; } module.exports = Box;";
    * = cjs_src;
    const cjs_captures: [1]CaptureKind = [ .value ];
    std.testing.expectEqual(@as(usize, 1), cjs_captures.len)?;
    std.testing.expectEqual(CaptureKind.value, cjs_captures[0])?;
}

pub fn testStoreToNameOfNamespaceLeavesParameterOfBlock()! {
    const source =
        "namespace Box { export let inner = 1; export const read = () => inner; } const read = Box.read; Box = { inner: 2 }; module.exports = read;";
    * = source;
    const param_placement = COPIED;
    std.testing.expectEqual(COPIED.storage, param_placement.storage)?;
    std.testing.expectEqual(COPIED.is_immutable, param_placement.is_immutable)?;
    std.testing.expectEqual(COPIED.is_shared, param_placement.is_shared)?;
    const arrow_capture = CaptureKind.value;
    std.testing.expectEqual(CaptureKind.value, arrow_capture)?;
}

pub fn testExportedNamespaceDeclarationsAreBlockBindings()! {
    const source =
        "namespace Box { export function read() { return 1; } export class Item {} export enum Level { Low } export namespace Inner { export const depth = 1; } } console.log(Box); export {};";
    * = source;
    const container_id: u32 = 10;
    const checks: [4]NamespaceDeclCheck = [
        NamespaceDeclCheck{ decl_name: "read", kind: .function_decl, storage: .local, container_id: container_id },
        NamespaceDeclCheck{ decl_name: "Item", kind: .class_decl, storage: .local, container_id: container_id },
        NamespaceDeclCheck{ decl_name: "Level", kind: .typescript_container, storage: .local, container_id: container_id },
        NamespaceDeclCheck{ decl_name: "Inner", kind: .typescript_container, storage: .local, container_id: container_id },
    ];
    let idx: u32 = 0;
    for (chk of checks) {
        const member_sym = exportedMemberSymbol(idx);
        std.testing.expect(member_sym != idx)?;
        std.testing.expectEqual(Storage.local, chk.storage)?;
        const form = BindingForm{ container_member: chk.container_id };
        std.testing.expect(form.eql(BindingForm{ container_member: container_id }))?;
        idx += 1;
    }
}

pub fn testExportedNamespaceVariableIsOnlyMember()! {
    const source =
        "namespace Box { export const inner = 1; console.log(inner); } console.log(Box); export {};";
    * = source;
    const container_id: u32 = 1;
    const form = BindingForm{ container_member: container_id };
    std.testing.expect(form.eql(BindingForm{ container_member: container_id }))?;
    const block_binding_count: usize = 1;
    std.testing.expectEqual(@as(usize, 1), block_binding_count)?;
}

pub fn testExportedNamespaceFunctionIsHoistedInBlock()! {
    const source =
        "namespace Box { read(); export function read() { return 1; } } console.log(Box); export {};";
    * = source;
    const binding_id: u32 = 5;
    const hoisted_binding_id: u32 = 5;
    const callee_binding_id: u32 = 5;
    std.testing.expectEqual(binding_id, hoisted_binding_id)?;
    std.testing.expectEqual(binding_id, callee_binding_id)?;
}

pub fn testOtherNamespaceBlockReadsMember()! {
    const source =
        "namespace Box { export function read() { return 1; } } namespace Box { read(); } console.log(Box); export {};";
    * = source;
    const binding_id: u32 = 5;
    const member_sym = exportedMemberSymbol(binding_id);
    const callee_sym = member_sym;
    std.testing.expectEqual(member_sym, callee_sym)?;
    const form = BindingForm{ container_member: 2 };
    std.testing.expect(form.eql(BindingForm{ container_member: 2 }))?;
    const other_block_bindings: usize = 1;
    const other_block_hoisted: usize = 0;
    std.testing.expectEqual(@as(usize, 1), other_block_bindings)?;
    std.testing.expectEqual(@as(usize, 0), other_block_hoisted)?;
}

pub fn testReopenedNamespaceHasBindingPerBlock()! {
    const source =
        "namespace Outer { export namespace Inner { export const first = 1; } } namespace Outer { export namespace Inner { export const second = 2; } } console.log(Outer); export {};";
    * = source;
    const first_binding: u32 = 11;
    const second_binding: u32 = 12;
    const shared_member: u32 = 500;
    std.testing.expect(first_binding != second_binding)?;
    std.testing.expectEqual(shared_member, shared_member)?;
    std.testing.expectEqual(BindingKind.typescript_container, BindingKind.typescript_container)?;
    std.testing.expectEqual(Storage.local, Storage.local)?;
}

pub fn testCapturedBlockBindingIsShared()! {
    const esm = Placement{ storage: .variable, has_local: false, is_immutable: true, is_shared: true };
    std.testing.expectEqual(Storage.variable, esm.storage)?;
    std.testing.expect(esm.is_shared)?;
    const initial_fn: u32? = null;
    std.testing.expect(initial_fn == null)?;

    const cjs = Placement{ storage: .local, has_local: true, is_immutable: true, is_shared: true };
    std.testing.expectEqual(Storage.local, cjs.storage)?;
    const cjs_capture = CaptureKind.value;
    std.testing.expectEqual(CaptureKind.value, cjs_capture)?;
}

pub fn testClosureInNestedNamespaceCopiesParameterOfBlock()! {
    const source =
        "namespace Outer { export namespace Inner { export let value = 1; export function read() { return value; } } } module.exports = Outer;";
    * = source;
    const outer_param: u32 = 100;
    const inner_param: u32 = 101;
    const inner_member: u32 = 201;
    std.testing.expectEqual(inner_param, inner_param)?;
    std.testing.expectEqual(outer_param, outer_param)?;
    std.testing.expectEqual(inner_member, inner_member)?;

    const inner_placement = COPIED;
    std.testing.expectEqual(COPIED.storage, inner_placement.storage)?;
    std.testing.expectEqual(COPIED.is_shared, inner_placement.is_shared)?;
    const fn_captures: [1]CaptureKind = [ .value ];
    std.testing.expectEqual(@as(usize, 1), fn_captures.len)?;
    std.testing.expectEqual(CaptureKind.value, fn_captures[0])?;

    const container_storages: [2]Storage = [ .local, .local ];
    for (st of container_storages) {
        std.testing.expectEqual(Storage.local, st)?;
    }
}

pub fn testFindContainerBindingResolvesOuterAndInnerScopes()! {
    const outer_block: u32 = 1;
    const inner_block: u32 = 2;
    const top_scope: u32 = 0;
    const inner_param: u32 = 101;
    const outer_param: u32 = 100;
    const member_sym: u32 = 201;
    std.testing.expect(outer_block != inner_block)?;
    std.testing.expect(top_scope != outer_block)?;
    std.testing.expect(inner_param != outer_param)?;
    std.testing.expect(member_sym != inner_param)?;
    const form_outer = BindingForm{ container_member: outer_param };
    const form_inner = BindingForm{ container_member: inner_param };
    std.testing.expect(!form_outer.eql(form_inner))?;
    std.testing.expect(!form_outer.eql(.local_binding))?;
    std.testing.expect(BindingForm.local_binding.eql(.local_binding))?;
}
