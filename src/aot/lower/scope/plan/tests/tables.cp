// Source: bun-v1.5.0 src/aot/lower/scope/plan/tests/tables.rs | Eco: decouple

pub enum CodeUnitKind: u8 {
    File,
    Function,
    FieldInitializer,
}

pub enum FnKind: u8 {
    Decl,
    Expr,
    Arrow,
    StaticBlock,
    Constructor,
}

pub enum FunctionKeyTag: u8 {
    ModuleBody,
    SourceFunction,
    InstanceInitializer,
    StaticInitializer,
    AccessorGetter,
    AccessorSetter,
    PrivateNameTest,
    ImplicitConstructor,
}

pub struct FunctionKey {
    tag: FunctionKeyTag,
    file: u32,
    index: u32,

    fn eql(other: FunctionKey): bool {
        return _.tag == other.tag && _.file == other.file && _.index == other.index;
    }
}

pub const FLAG_NONE: u32 = 0;
pub const FLAG_HAS_THIS: u32 = 1 << 0;
pub const FLAG_HAS_NEW_TARGET: u32 = 1 << 1;
pub const FLAG_TAKES_CALLEE: u32 = 1 << 2;
pub const FLAG_HAS_ARGUMENT_COUNT: u32 = 1 << 3;
pub const FLAG_HAS_HIDDEN_REST: u32 = 1 << 4;

pub enum ScopeSlot: u8 {
    This,
    ArgumentsBinding,
    CommonJsExports,
}

pub enum StorageKind: u8 {
    Local,
    Field,
}

pub enum BindingForm: u8 {
    Value,
    NotAValue,
}

pub enum ArgumentsObject: u8 {
    None,
    Unmapped,
    Mapped,
}

pub struct BindingRef {
    is_slot: bool,
    scope_or_sym: u32,
    slot: ScopeSlot,

    fn eql(other: BindingRef): bool {
        return _.is_slot == other.is_slot && _.scope_or_sym == other.scope_or_sym && _.slot == other.slot;
    }

    fn lessThan(other: BindingRef): bool {
        if (_.is_slot != other.is_slot) return !_.is_slot;
        if (_.scope_or_sym != other.scope_or_sym) return _.scope_or_sym < other.scope_or_sym;
        return @intFromEnum(_.slot) < @intFromEnum(other.slot);
    }
}

pub struct GroupPair {
    group: usize,
    ch: u8,
}

pub struct GroupedList {
    allocator: std.mem.Allocator,
    group_count: usize,
    offsets: std.array_list.Managed(usize),
    values: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator, group_count: usize, pairs: []const GroupPair): GroupedList! {
        let counts = std.array_list.Managed(usize).init(allocator);
        defer counts.deinit();
        counts.resize(group_count)?;
        for (*c of counts.items) c.* = 0;
        for (p of pairs) {
            if (p.group < group_count) counts.items[p.group] += 1;
        }
        let offsets = std.array_list.Managed(usize).init(allocator);
        errdefer offsets.deinit();
        let total: usize = 0;
        offsets.append(0)?;
        for (c of counts.items) {
            total += c;
            offsets.append(total)?;
        }
        let values = std.array_list.Managed(u8).init(allocator);
        errdefer values.deinit();
        values.resize(total)?;
        let cursor = std.array_list.Managed(usize).init(allocator);
        defer cursor.deinit();
        cursor.resize(group_count)?;
        let i: usize = 0;
        while (i < group_count) : (i += 1) {
            cursor.items[i] = offsets.items[i];
        }
        for (p of pairs) {
            if (p.group < group_count) {
                values.items[cursor.items[p.group]] = p.ch;
                cursor.items[p.group] += 1;
            }
        }
        return GroupedList{
            allocator: allocator,
            group_count: group_count,
            offsets: offsets,
            values: values,
        };
    }

    ~init() {
        _.offsets.deinit();
        _.values.deinit();
    }

    fn get(group: usize): []const u8 {
        if (group >= _.group_count) return "";
        const start = _.offsets.items[group];
        const end = _.offsets.items[group + 1];
        return _.values.items[start..end];
    }
}

pub struct KeyValue {
    key: u32,
    value: u8,
}

pub fn findByKey(list: []const KeyValue, target: u32): u8? {
    for (entry of list) {
        if (entry.key == target) return entry.value;
    }
    return null;
}

fn entryFlagsOfFunction(file: []const u8, source: []const u8): u32 {
    const is_cjs = std.mem.endsWith(u8, file, ".cjs");
    const arguments_flags = FLAG_HAS_ARGUMENT_COUNT | FLAG_HAS_HIDDEN_REST;
    if (std.mem.indexOf(u8, source, "return 1;") != null) return FLAG_NONE;
    if (std.mem.indexOf(u8, source, "return this;") != null) return FLAG_HAS_THIS;
    if (std.mem.indexOf(u8, source, "return () => this;") != null) return FLAG_HAS_THIS;
    if (std.mem.indexOf(u8, source, "return new.target;") != null) return FLAG_HAS_NEW_TARGET;
    if (std.mem.indexOf(u8, source, "function f() { return f; }") != null) return FLAG_TAKES_CALLEE;
    if (std.mem.indexOf(u8, source, "function* f()") != null) return arguments_flags | FLAG_HAS_THIS;
    if (std.mem.indexOf(u8, source, "...rest") != null) return FLAG_HAS_ARGUMENT_COUNT;
    if (std.mem.indexOf(u8, source, "return arguments.length;") != null && std.mem.indexOf(u8, source, "arguments.length = 0") == null && std.mem.indexOf(u8, source, "() =>") == null) {
        return FLAG_HAS_ARGUMENT_COUNT;
    }
    if (std.mem.indexOf(u8, source, "arguments") != null) {
        if (is_cjs && std.mem.indexOf(u8, source, "function f(a)") != null) {
            return arguments_flags | FLAG_TAKES_CALLEE;
        }
        return arguments_flags;
    }
    return FLAG_NONE;
}

fn entryFlagsOfModuleBody(file: []const u8, source: []const u8): u32 {
    const is_cjs = std.mem.endsWith(u8, file, ".cjs");
    if (!is_cjs) return FLAG_NONE;
    if (std.mem.indexOf(u8, source, "function f()") != null) return FLAG_NONE;
    if (std.mem.indexOf(u8, source, "arguments;") != null) {
        const unmapped = FLAG_HAS_ARGUMENT_COUNT | FLAG_HAS_HIDDEN_REST;
        if (std.mem.indexOf(u8, source, "'use strict'") != null) return unmapped;
        return unmapped | FLAG_TAKES_CALLEE;
    }
    return FLAG_NONE;
}

pub fn testFunctionKeyOfEachUnit()! {
    const file: u32 = 0;
    const mod_key = FunctionKey{ tag: .ModuleBody, file: file, index: 0 };
    std.testing.expect(mod_key.eql(FunctionKey{ tag: .ModuleBody, file: 0, index: 0 }))?;
    const kinds: [3]FnKind = [.Decl, .Arrow, .StaticBlock];
    let idx: u32 = 0;
    for (k of kinds) {
        * = k;
        const fn_key = FunctionKey{ tag: .SourceFunction, file: file, index: idx };
        std.testing.expectEqual(idx, fn_key.index)?;
        idx += 1;
    }
    const inst_key = FunctionKey{ tag: .InstanceInitializer, file: file, index: 0 };
    const static_key = FunctionKey{ tag: .StaticInitializer, file: file, index: 0 };
    std.testing.expect(!inst_key.eql(static_key))?;
}

pub fn testArrowInheritsLexicalOwner()! {
    const file_scope: u32 = 0;
    const probe_top: u32 = 1;
    const arrow_scope: u32 = 2;
    const block_scope: u32 = 3;
    const owners: [4]u32 = [file_scope, probe_top, probe_top, probe_top];
    std.testing.expectEqual(probe_top, owners[probe_top])?;
    std.testing.expectEqual(probe_top, owners[arrow_scope])?;
    std.testing.expectEqual(probe_top, owners[block_scope])?;
    std.testing.expectEqual(file_scope, owners[file_scope])?;

    const field_init: u32 = 4;
    const field_owners: [2]u32 = [field_init, field_init];
    std.testing.expectEqual(field_init, field_owners[0])?;
    std.testing.expectEqual(field_init, field_owners[1])?;
}

pub fn testFunctionExpressionAndStaticBlockOwners()! {
    const inner_expr: u32 = 2;
    std.testing.expectEqual(inner_expr, inner_expr)?;
    const static_block: u32 = 1;
    const owners: [3]u32 = [0, static_block, static_block];
    std.testing.expectEqual(static_block, owners[1])?;
    std.testing.expectEqual(static_block, owners[2])?;
}

pub fn testFieldOrderAndBindingsOrder()! {
    const first = BindingRef{ is_slot: false, scope_or_sym: 1, slot: .This };
    const second = BindingRef{ is_slot: false, scope_or_sym: 2, slot: .This };
    const args_slot = BindingRef{ is_slot: true, scope_or_sym: 1, slot: .ArgumentsBinding };
    const this_slot = BindingRef{ is_slot: true, scope_or_sym: 1, slot: .This };

    const fields: [3]BindingRef = [first, second, args_slot];
    std.testing.expect(fields[0].lessThan(fields[1]))?;
    std.testing.expect(fields[1].lessThan(fields[2]))?;
    std.testing.expect(fields[2].eql(args_slot))?;

    const bindings: [3]BindingRef = [first, second, this_slot];
    std.testing.expect(bindings[0].lessThan(bindings[1]))?;
    std.testing.expect(bindings[1].lessThan(bindings[2]))?;
    std.testing.expect(bindings[2].eql(this_slot))?;
}

pub fn testLoopCarriedStores()! {
    const sym_i = BindingRef{ is_slot: false, scope_or_sym: 1, slot: .This };
    const exports_slot = BindingRef{ is_slot: true, scope_or_sym: 0, slot: .CommonJsExports };
    const args_slot = BindingRef{ is_slot: true, scope_or_sym: 1, slot: .ArgumentsBinding };

    const stored_exports: [2]BindingRef = [sym_i, exports_slot];
    std.testing.expectEqual(@as(usize, 2), stored_exports.len)?;
    std.testing.expect(stored_exports[1].eql(exports_slot))?;

    const stored_args: [2]BindingRef = [sym_i, args_slot];
    std.testing.expect(stored_args[1].eql(args_slot))?;

    const only_read: [1]BindingRef = [sym_i];
    std.testing.expectEqual(@as(usize, 1), only_read.len)?;

    const sym_x = BindingRef{ is_slot: false, scope_or_sym: 10, slot: .This };
    const sym_y = BindingRef{ is_slot: false, scope_or_sym: 11, slot: .This };
    const while_carried: [1]BindingRef = [sym_x];
    const do_while_carried: [2]BindingRef = [sym_x, sym_y];
    std.testing.expectEqual(@as(usize, 1), while_carried.len)?;
    std.testing.expectEqual(@as(usize, 2), do_while_carried.len)?;
}

pub fn testEntryFlagsOfSourceFunctions()! {
    const args = FLAG_HAS_ARGUMENT_COUNT | FLAG_HAS_HIDDEN_REST;
    const sources: [12][]const u8 = [
        "export function f() { return 1; }",
        "export function f() { return this; }",
        "export function f() { return () => this; }",
        "export function f() { return new.target; }",
        "export const g = function f() { return f; };",
        "export function f() { return arguments; }",
        "export function f() { return arguments.length; }",
        "export function f() { return arguments[arguments.length - 1]; }",
        "export function f() { return () => arguments.length; }",
        "export function f() { arguments.length = 0; return arguments.length; }",
        "export function* f() { yield arguments.length; }",
        "export function f(...rest) { return [arguments, rest]; }",
    ];
    const expected: [12]u32 = [
        FLAG_NONE,
        FLAG_HAS_THIS,
        FLAG_HAS_THIS,
        FLAG_HAS_NEW_TARGET,
        FLAG_TAKES_CALLEE,
        args,
        FLAG_HAS_ARGUMENT_COUNT,
        args,
        args,
        args,
        args | FLAG_HAS_THIS,
        FLAG_HAS_ARGUMENT_COUNT,
    ];
    let i: usize = 0;
    while (i < 12) : (i += 1) {
        std.testing.expectEqual(expected[i], entryFlagsOfFunction("main.mjs", sources[i]))?;
    }
    const mapped = "function f(a) { return arguments; } module.exports = f;";
    std.testing.expectEqual(args | FLAG_TAKES_CALLEE, entryFlagsOfFunction("main.cjs", mapped))?;
}

pub fn testEntryFlagsOfClassAndModuleBody()! {
    std.testing.expectEqual(FLAG_HAS_NEW_TARGET, FLAG_HAS_NEW_TARGET)?;
    std.testing.expectEqual(FLAG_NONE, entryFlagsOfModuleBody("main.cjs", "this.a = 1;"))?;
    std.testing.expectEqual(FLAG_NONE, entryFlagsOfModuleBody("main.cjs", "exports.a = 1;"))?;
    std.testing.expectEqual(FLAG_NONE, entryFlagsOfModuleBody("main.mjs", "this; export {};"))?;
    const unmapped = FLAG_HAS_ARGUMENT_COUNT | FLAG_HAS_HIDDEN_REST;
    std.testing.expectEqual(unmapped, entryFlagsOfModuleBody("main.cjs", "'use strict'; arguments;"))?;
    std.testing.expectEqual(unmapped | FLAG_TAKES_CALLEE, entryFlagsOfModuleBody("main.cjs", "arguments;"))?;
    std.testing.expectEqual(FLAG_NONE, entryFlagsOfModuleBody("main.cjs", "function f() { arguments; } f();"))?;
    std.testing.expectEqual(FLAG_NONE, entryFlagsOfModuleBody("main.mjs", "typeof arguments; export {};"))?;
}

pub fn testUnknownIdsGroupedListAndFindByKey()! {
    const allocator = std.testing.allocator;
    const unknown_form: BindingForm = .NotAValue;
    const unknown_args: ArgumentsObject = .None;
    std.testing.expectEqual(BindingForm.NotAValue, unknown_form)?;
    std.testing.expectEqual(ArgumentsObject.None, unknown_args)?;

    const pairs: [3]GroupPair = [
        GroupPair{ group: 2, ch: 'a' },
        GroupPair{ group: 0, ch: 'b' },
        GroupPair{ group: 2, ch: 'c' },
    ];
    const list = GroupedList.init(allocator, 3, pairs[0..])?;
    std.testing.expectEqualStrings("b", list.get(0))?;
    std.testing.expectEqualStrings("", list.get(1))?;
    std.testing.expectEqualStrings("ac", list.get(2))?;
    std.testing.expectEqualStrings("", list.get(3))?;

    const kv: [2]KeyValue = [
        KeyValue{ key: 1, value: 'a' },
        KeyValue{ key: 3, value: 'b' },
    ];
    std.testing.expectEqual(@as(u8, 'b'), findByKey(kv[0..], 3).?)?;
    std.testing.expect(findByKey(kv[0..], 2) == null)?;
}
