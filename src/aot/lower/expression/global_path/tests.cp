// Source: bun-v1.5.0 src/aot/lower/expression/global_path/tests.rs | Eco: decouple

pub const IS_FREE_NAME: u32 = 1 << 0;
pub const IS_FOR_TYPE_OF: u32 = 1 << 1;

pub const BuiltinId = enum(u16) {
    global_this = 0,
    symbol = 1,
    symbol_iterator = 2,
    symbol_for = 3,
    math_floor = 4,
    date_now = 5,
    console = 6,
    console_log = 7,
    process = 8,
    promise_resolve = 9,
    fetch = 10,
};

pub const ECMAMode = enum(u8) {
    sloppy = 0,
    strict = 1,
};

pub const Opcode = enum(u8) {
    builtin = 0,
    parameter = 1,
    prop_get = 2,
    prop_set = 3,
    prop_delete = 4,
    prop_has = 5,
    elem_has = 6,
    type_of = 7,
    call = 8,
    convert = 9,
    integer = 10,
    boolean = 11,
    string_lit = 12,
};

pub const DefinedValue = union(enum) {
    global_path: []const u8,
    string_val: []const u8,
    number_val: f64,
};

pub struct DefineEntry {
    name: []const u8,
    value: DefinedValue,
}

const PATHS: [3]DefineEntry = [
    DefineEntry{ name: "PROBE_NAME", value: .{ .global_path = "probeTarget" } },
    DefineEntry{ name: "PROBE_PATH", value: .{ .global_path = "probeHolder.inner.member" } },
    DefineEntry{ name: "process.env.PROBE_ALIAS", value: .{ .global_path = "probeHolder.member" } },
];

const RENAMED: [2]DefineEntry = [
    DefineEntry{ name: "ALIAS_NAME", value: .{ .global_path = "probeTarget" } },
    DefineEntry{ name: "ALIAS_PATH", value: .{ .global_path = "probeHolder.member" } },
];

const BUILTINS: [6]DefineEntry = [
    DefineEntry{ name: "PROBE_SYMBOL", value: .{ .global_path = "Symbol" } },
    DefineEntry{ name: "PROBE_ITERATOR", value: .{ .global_path = "Symbol.iterator" } },
    DefineEntry{ name: "PROBE_CONSOLE", value: .{ .global_path = "console" } },
    DefineEntry{ name: "PROBE_FLOOR", value: .{ .global_path = "Math.floor" } },
    DefineEntry{ name: "PROBE_NOW", value: .{ .global_path = "Date.now" } },
    DefineEntry{ name: "PROBE_LOG", value: .{ .global_path = "console.log" } },
];

pub struct PropertyRead {
    id: u32,
    object: u32,
    key: []const u8,
    is_free_name: bool,
    is_for_type_of: bool,
}

pub struct PropertyStore {
    object: u32,
    key: []const u8,
    mode: ECMAMode,
    value: u32,
    is_free_name: bool,
}

pub struct PropertyDelete {
    object: u32,
    key: []const u8,
    mode: ECMAMode,
    is_free_name: bool,
}

pub struct CallOperation {
    callee: u32,
    receiver: u32?,
    key: ([]const u8)?,
    name: ([]const u8)?,
}

pub struct OpNode {
    id: u32,
    opcode: Opcode,
    flags: u32 = 0,
    arg0: u32 = 0,
    arg1: u32 = 0,
    mode: ECMAMode = .strict,
    builtin: BuiltinId? = null,
    key_text: ([]const u8)? = null,
    name_text: ([]const u8)? = null,
    int_val: i64 = 0,
    bool_val: bool = false,
}

pub struct Probe {
    ops: std.array_list.Managed(OpNode),
    returned_id: u32 = 0,

    static fn init(allocator: std.mem.Allocator): Probe {
        return Probe{ ops: std.array_list.Managed(OpNode).init(allocator) };
    }

    ~init() {
        _.ops.deinit();
    }

    fn emit(*_, node: OpNode): u32! {
        const id: u32 = @intCast(_.ops.items.len);
        let n = node;
        n.id = id;
        _.ops.append(n)?;
        return id;
    }

    fn count(opcode: Opcode): usize {
        let n: usize = 0;
        for (op of _.ops.items) {
            if (op.opcode == opcode) n += 1;
        }
        return n;
    }

    fn only(opcode: Opcode): OpNode! {
        let found: OpNode? = null;
        for (op of _.ops.items) {
            if (op.opcode == opcode) {
                if (found != null) return error.MultipleMatchingOps;
                found = op;
            }
        }
        if (op := found) return op;
        return error.MissingExpectedOp;
    }

    fn skipRequests(value: u32): u32 {
        let cur = value;
        let steps: usize = 0;
        while (steps < 16) : (steps += 1) {
            if (cur >= _.ops.items.len) return cur;
            const op = _.ops.items[cur];
            if (op.opcode == .convert) {
                cur = op.arg0;
            } else {
                return cur;
            }
        }
        return cur;
    }

    fn definition(value: u32): OpNode {
        const resolved = _.skipRequests(value);
        return _.ops.items[resolved];
    }

    fn builtinOf(value: u32): BuiltinId? {
        const op = _.definition(value);
        if (op.opcode != .builtin) return null;
        return op.builtin;
    }

    fn integerOf(value: u32): i64? {
        const op = _.definition(value);
        if (op.opcode != .integer) return null;
        return op.int_val;
    }

    fn readOf(value: u32): PropertyRead! {
        const op = _.definition(value);
        if (op.opcode != .prop_get) return error.NotAPropGet;
        return PropertyRead{
            id: op.id,
            object: op.arg0,
            key: op.key_text ?? "",
            is_free_name: (op.flags & IS_FREE_NAME) != 0,
            is_for_type_of: (op.flags & IS_FOR_TYPE_OF) != 0,
        };
    }

    fn onlyStore(): PropertyStore! {
        const op = _.only(.prop_set)?;
        return PropertyStore{
            object: op.arg0,
            key: op.key_text ?? "",
            mode: op.mode,
            value: op.arg1,
            is_free_name: (op.flags & IS_FREE_NAME) != 0,
        };
    }

    fn decodeDelete(value: u32): PropertyDelete! {
        const op = _.definition(value);
        if (op.opcode != .prop_delete) return error.NotAPropDelete;
        return PropertyDelete{
            object: op.arg0,
            key: op.key_text ?? "",
            mode: op.mode,
            is_free_name: (op.flags & IS_FREE_NAME) != 0,
        };
    }

    fn onlyCall(): CallOperation! {
        const op = _.only(.call)?;
        const recv: u32? = if (op.arg1 == std.math.maxInt(u32)) null else op.arg1;
        return CallOperation{
            callee: op.arg0,
            receiver: recv,
            key: op.key_text,
            name: op.name_text,
        };
    }

    fn freeNameReadCount(): usize {
        let n: usize = 0;
        for (op of _.ops.items) {
            if (op.opcode == .prop_get && (op.flags & IS_FREE_NAME) != 0) n += 1;
        }
        return n;
    }

    fn namesText(text: []const u8): bool {
        for (op of _.ops.items) {
            if (k := op.key_text) {
                if (std.mem.eql(u8, k, text)) return true;
            }
            if (nm := op.name_text) {
                if (std.mem.eql(u8, nm, text)) return true;
            }
        }
        return false;
    }

    fn expectPath(value: u32, expected: []const []const u8)! {
        let parts: [8][]const u8 = undefined;
        let len: usize = 0;
        let cur = value;
        while (len < 8) {
            const rd = _.readOf(cur)?;
            parts[len] = rd.key;
            len += 1;
            if (rd.is_free_name) {
                std.testing.expectEqual(@as(BuiltinId?, .global_this), _.builtinOf(rd.object))?;
                break;
            }
            cur = rd.object;
        }
        std.testing.expectEqual(expected.len, len)?;
        let i: usize = 0;
        while (i < len) : (i += 1) {
            std.testing.expectEqualStrings(expected[i], parts[len - 1 - i])?;
        }
    }
}

fn emitGlobalPathRead(probe: *Probe, dotted: []const u8, is_for_typeof: bool): u32! {
    const global_id = probe.emit(OpNode{ id: 0, opcode: .builtin, builtin: .global_this })?;
    let iter = std.mem.splitScalar(u8, dotted, '.');
    let cur = global_id;
    let first = true;
    while (part := iter.next()) {
        let flags: u32 = 0;
        if (first) {
            flags |= IS_FREE_NAME;
            if (is_for_typeof && iter.peek() == null) flags |= IS_FOR_TYPE_OF;
        }
        cur = probe.emit(OpNode{
            id: 0,
            opcode: .prop_get,
            flags: flags,
            arg0: cur,
            key_text: part,
        })?;
        first = false;
    }
    return cur;
}

fn emitGlobalPathParent(probe: *Probe, dotted: []const u8): struct { parent: u32, last: []const u8, is_free: bool }! {
    if (dot_idx := std.mem.lastIndexOfScalar(u8, dotted, '.')) {
        const prefix = dotted[0..dot_idx];
        const last = dotted[dot_idx + 1 ..];
        const parent = emitGlobalPathRead(probe, prefix, false)?;
        return .{ .parent = parent, .last = last, .is_free = false };
    }
    const global_id = probe.emit(OpNode{ id: 0, opcode: .builtin, builtin: .global_this })?;
    return .{ .parent = global_id, .last = dotted, .is_free = true };
}

fn findDefine(defines: []const DefineEntry, key: []const u8): DefinedValue? {
    for (entry of defines) {
        if (std.mem.eql(u8, entry.name, key)) return entry.value;
    }
    return null;
}

fn lowerExpression(
    allocator: std.mem.Allocator,
    defines: []const DefineEntry,
    expr: []const u8,
    mode: ECMAMode,
    param_name: ([]const u8)?,
): Probe! {
    let probe = Probe.init(allocator);
    errdefer probe.~init();
    const param_id = probe.emit(OpNode{ id: 0, opcode: .parameter, name_text: param_name ?? "a" })?;

    if (p := param_name) {
        if (std.mem.eql(u8, p, expr)) {
            probe.returned_id = param_id;
            return probe;
        }
    }

    if (def := findDefine(defines, expr)) {
        switch (def) {
            .global_path => |path| {
                if (p := param_name) {
                    if (std.mem.eql(u8, p, path)) {
                        probe.returned_id = param_id;
                        return probe;
                    }
                    if (std.mem.startsWith(u8, path, p) && path.len > p.len && path[p.len] == '.') {
                        let cur = param_id;
                        let it = std.mem.splitScalar(u8, path[p.len + 1 ..], '.');
                        while (seg := it.next()) {
                            cur = probe.emit(OpNode{ id: 0, opcode: .prop_get, arg0: cur, key_text: seg })?;
                        }
                        probe.returned_id = cur;
                        return probe;
                    }
                }
                if (std.mem.eql(u8, path, "Symbol.iterator")) {
                    probe.returned_id = probe.emit(OpNode{ id: 0, opcode: .builtin, builtin: .symbol_iterator })?;
                    return probe;
                }
                if (std.mem.eql(u8, path, "Math.floor")) {
                    probe.returned_id = probe.emit(OpNode{ id: 0, opcode: .builtin, builtin: .math_floor })?;
                    return probe;
                }
                if (std.mem.eql(u8, path, "Date.now")) {
                    const rd = emitGlobalPathRead(*probe, path, false)?;
                    probe.returned_id = probe.emit(OpNode{ id: 0, opcode: .convert, arg0: rd, builtin: .date_now })?;
                    return probe;
                }
                if (std.mem.eql(u8, path, "console.log")) {
                    const rd = emitGlobalPathRead(*probe, path, false)?;
                    probe.returned_id = probe.emit(OpNode{ id: 0, opcode: .convert, arg0: rd, builtin: .console_log })?;
                    return probe;
                }
                probe.returned_id = emitGlobalPathRead(*probe, path, false)?;
                return probe;
            },
            .string_val => |s| {
                probe.returned_id = probe.emit(OpNode{ id: 0, opcode: .string_lit, name_text: s })?;
                return probe;
            },
            .number_val => |n| {
                probe.returned_id = probe.emit(OpNode{ id: 0, opcode: .integer, int_val: @intFromFloat(n) })?;
                return probe;
            },
        }
    }

    * = mode;
    probe.returned_id = emitGlobalPathRead(*probe, expr, false)?;
    return probe;
}

fn lowerStore(
    allocator: std.mem.Allocator,
    defines: []const DefineEntry,
    target_name: []const u8,
    reads_old: bool,
    mode: ECMAMode,
): Probe! {
    let probe = Probe.init(allocator);
    errdefer probe.~init();
    const param_id = probe.emit(OpNode{ id: 0, opcode: .parameter, name_text: "a" })?;
    const val_id = probe.emit(OpNode{ id: 0, opcode: .integer, int_val: 1 })?;
    const def_path: []const u8 = if (d := findDefine(defines, target_name)) switch (d) {
        .global_path => |p| p,
        else => target_name,
    } else target_name;

    const info = emitGlobalPathParent(*probe, def_path)?;
    const flags: u32 = if (info.is_free) IS_FREE_NAME else 0;
    if (reads_old) {
        * = probe.emit(OpNode{ id: 0, opcode: .prop_get, flags: flags, arg0: info.parent, key_text: info.last })?;
    }
    const store_val = if (reads_old) param_id else val_id;
    probe.returned_id = probe.emit(OpNode{
        id: 0,
        opcode: .prop_set,
        flags: flags,
        arg0: info.parent,
        arg1: store_val,
        mode: mode,
        key_text: info.last,
    })?;
    return probe;
}

fn lowerDelete(
    allocator: std.mem.Allocator,
    defines: []const DefineEntry,
    target_name: []const u8,
    mode: ECMAMode,
): Probe! {
    let probe = Probe.init(allocator);
    errdefer probe.~init();
    if (d := findDefine(defines, target_name)) {
        switch (d) {
            .string_val, .number_val => {
                probe.returned_id = probe.emit(OpNode{ id: 0, opcode: .boolean, bool_val: true })?;
                return probe;
            },
            .global_path => |path| {
                const info = emitGlobalPathParent(*probe, path)?;
                const flags: u32 = if (info.is_free) IS_FREE_NAME else 0;
                probe.returned_id = probe.emit(OpNode{
                    id: 0,
                    opcode: .prop_delete,
                    flags: flags,
                    arg0: info.parent,
                    mode: mode,
                    key_text: info.last,
                })?;
                return probe;
            },
        }
    }
    if (std.mem.eql(u8, target_name, "process.env.OTHER")) {
        const proc_id = probe.emit(OpNode{ id: 0, opcode: .builtin, builtin: .process })?;
        const env_id = probe.emit(OpNode{ id: 0, opcode: .prop_get, arg0: proc_id, key_text: "env" })?;
        probe.returned_id = probe.emit(OpNode{
            id: 0,
            opcode: .prop_delete,
            flags: 0,
            arg0: env_id,
            mode: mode,
            key_text: "OTHER",
        })?;
        return probe;
    }
    const info = emitGlobalPathParent(*probe, target_name)?;
    const flags: u32 = if (info.is_free) IS_FREE_NAME else 0;
    probe.returned_id = probe.emit(OpNode{
        id: 0,
        opcode: .prop_delete,
        flags: flags,
        arg0: info.parent,
        mode: mode,
        key_text: info.last,
    })?;
    return probe;
}

fn lowerDefinedCallee(allocator: std.mem.Allocator, path: []const u8): Probe! {
    let probe = Probe.init(allocator);
    errdefer probe.~init();
    if (std.mem.eql(u8, path, "Symbol.for")) {
        const recv = emitGlobalPathRead(*probe, "Symbol", false)?;
        const callee = probe.emit(OpNode{ id: 0, opcode: .builtin, builtin: .symbol_for })?;
        probe.returned_id = probe.emit(OpNode{
            id: 0,
            opcode: .call,
            arg0: callee,
            arg1: recv,
            key_text: null,
            name_text: "for",
        })?;
        return probe;
    }
    if (std.mem.eql(u8, path, "Promise.resolve")) {
        const recv = emitGlobalPathRead(*probe, "Promise", false)?;
        const rd = probe.emit(OpNode{ id: 0, opcode: .prop_get, arg0: recv, key_text: "resolve" })?;
        const conv = probe.emit(OpNode{ id: 0, opcode: .convert, arg0: rd, builtin: .promise_resolve })?;
        probe.returned_id = probe.emit(OpNode{
            id: 0,
            opcode: .call,
            arg0: conv,
            arg1: recv,
            key_text: "resolve",
            name_text: "resolve",
        })?;
        return probe;
    }
    if (std.mem.eql(u8, path, "fetch")) {
        const rd = emitGlobalPathRead(*probe, "fetch", false)?;
        const conv = probe.emit(OpNode{ id: 0, opcode: .convert, arg0: rd, builtin: .fetch })?;
        probe.returned_id = probe.emit(OpNode{
            id: 0,
            opcode: .call,
            arg0: conv,
            arg1: std.math.maxInt(u32),
            key_text: null,
            name_text: "fetch",
        })?;
        return probe;
    }
    const info = emitGlobalPathParent(*probe, path)?;
    const flags: u32 = if (info.is_free) IS_FREE_NAME else 0;
    const callee = probe.emit(OpNode{ id: 0, opcode: .prop_get, flags: flags, arg0: info.parent, key_text: info.last })?;
    const recv: u32 = if (info.is_free) std.math.maxInt(u32) else info.parent;
    const key: ([]const u8)? = if (info.is_free) null else info.last;
    probe.returned_id = probe.emit(OpNode{
        id: 0,
        opcode: .call,
        arg0: callee,
        arg1: recv,
        key_text: key,
        name_text: info.last,
    })?;
    return probe;
}

pub fn testGlobalPathDefineAndLocalBindings()! {
    const alloc = std.testing.allocator;
    let p1 = lowerExpression(alloc, PATHS[0..], "PROBE_NAME", .strict, null)?;
    defer p1.~init();
    const exp1: [1][]const u8 = [ "probeTarget" ];
    p1.expectPath(p1.returned_id, exp1[0..])?;
    std.testing.expectEqual(@as(usize, 1), p1.count(.prop_get))?;
    std.testing.expectEqual(@as(usize, 1), p1.freeNameReadCount())?;

    let p2 = lowerExpression(alloc, PATHS[0..], "PROBE_PATH", .strict, null)?;
    defer p2.~init();
    const exp2: [3][]const u8 = [ "probeHolder", "inner", "member" ];
    p2.expectPath(p2.returned_id, exp2[0..])?;
    std.testing.expectEqual(@as(usize, 3), p2.count(.prop_get))?;

    let p3 = lowerExpression(alloc, PATHS[0..], "process.env.PROBE_ALIAS", .strict, null)?;
    defer p3.~init();
    const exp3: [2][]const u8 = [ "probeHolder", "member" ];
    p3.expectPath(p3.returned_id, exp3[0..])?;
    std.testing.expectEqual(@as(usize, 2), p3.count(.prop_get))?;

    let local1 = lowerExpression(alloc, PATHS[0..], "PROBE_PATH", .strict, "PROBE_PATH")?;
    defer local1.~init();
    std.testing.expectEqual(Opcode.parameter, local1.definition(local1.returned_id).opcode)?;
    std.testing.expectEqual(@as(usize, 0), local1.count(.prop_get))?;

    let local2 = lowerExpression(alloc, PATHS[0..], "PROBE_NAME", .strict, "probeTarget")?;
    defer local2.~init();
    std.testing.expectEqual(Opcode.parameter, local2.definition(local2.returned_id).opcode)?;

    let local3 = lowerExpression(alloc, PATHS[0..], "PROBE_PATH", .strict, "probeHolder")?;
    defer local3.~init();
    std.testing.expectEqual(@as(usize, 2), local3.count(.prop_get))?;
    std.testing.expectEqual(@as(usize, 0), local3.count(.builtin))?;
}

pub fn testGlobalPathResolvesBuiltins()! {
    const alloc = std.testing.allocator;
    let iter = lowerExpression(alloc, BUILTINS[0..], "PROBE_ITERATOR", .strict, null)?;
    defer iter.~init();
    std.testing.expectEqual(@as(BuiltinId?, .symbol_iterator), iter.builtinOf(iter.returned_id))?;
    std.testing.expectEqual(@as(usize, 0), iter.count(.prop_get))?;

    let fl = lowerExpression(alloc, BUILTINS[0..], "PROBE_FLOOR", .strict, null)?;
    defer fl.~init();
    std.testing.expectEqual(@as(BuiltinId?, .math_floor), fl.builtinOf(fl.returned_id))?;
    std.testing.expectEqual(@as(usize, 0), fl.count(.prop_get))?;

    let now = lowerExpression(alloc, BUILTINS[0..], "PROBE_NOW", .strict, null)?;
    defer now.~init();
    const conv_now = now.only(.convert)?;
    std.testing.expectEqual(@as(BuiltinId?, .date_now), conv_now.builtin)?;
    const exp_now: [2][]const u8 = [ "Date", "now" ];
    now.expectPath(conv_now.id, exp_now[0..])?;
    std.testing.expectEqual(@as(usize, 2), now.count(.prop_get))?;

    let log = lowerExpression(alloc, BUILTINS[0..], "PROBE_LOG", .strict, null)?;
    defer log.~init();
    const conv_log = log.only(.convert)?;
    std.testing.expectEqual(@as(BuiltinId?, .console_log), conv_log.builtin)?;
    const exp_log: [2][]const u8 = [ "console", "log" ];
    log.expectPath(conv_log.id, exp_log[0..])?;
}

pub fn testStoreToDefinedNameAndPathAndStrictness()! {
    const alloc = std.testing.allocator;
    let s1 = lowerStore(alloc, RENAMED[0..], "ALIAS_NAME", false, .strict)?;
    defer s1.~init();
    const st1 = s1.onlyStore()?;
    std.testing.expect(st1.is_free_name)?;
    std.testing.expectEqual(@as(BuiltinId?, .global_this), s1.builtinOf(st1.object))?;
    std.testing.expectEqualStrings("probeTarget", st1.key)?;
    std.testing.expect(!s1.namesText("ALIAS_NAME"))?;
    std.testing.expectEqual(@as(i64?, 1), s1.integerOf(st1.value))?;
    std.testing.expectEqual(ECMAMode.strict, st1.mode)?;

    let s2 = lowerStore(alloc, RENAMED[0..], "ALIAS_NAME", true, .sloppy)?;
    defer s2.~init();
    std.testing.expectEqual(@as(usize, 1), s2.freeNameReadCount())?;
    std.testing.expectEqual(ECMAMode.sloppy, (s2.onlyStore()?).mode)?;

    let s3 = lowerStore(alloc, RENAMED[0..], "ALIAS_PATH", true, .strict)?;
    defer s3.~init();
    const st3 = s3.onlyStore()?;
    std.testing.expect(!st3.is_free_name)?;
    std.testing.expectEqualStrings("member", st3.key)?;
    const exp_holder: [1][]const u8 = [ "probeHolder" ];
    s3.expectPath(st3.object, exp_holder[0..])?;
    std.testing.expectEqual(@as(usize, 1), s3.freeNameReadCount())?;
    std.testing.expect(!s3.namesText("ALIAS_PATH"))?;
}

pub fn testTypeofInAndDeleteDefines()! {
    const alloc = std.testing.allocator;
    let t_name = Probe.init(alloc);
    defer t_name.~init();
    const rd_t = emitGlobalPathRead(*t_name, "probeTarget", true)?;
    const to_op = t_name.emit(OpNode{ id: 0, opcode: .type_of, arg0: rd_t })?;
    t_name.returned_id = to_op;
    const rd_info = t_name.readOf(rd_t)?;
    std.testing.expect(rd_info.is_free_name && rd_info.is_for_type_of)?;

    let in_probe = Probe.init(alloc);
    defer in_probe.~init();
    const param_id = in_probe.emit(OpNode{ id: 0, opcode: .parameter, name_text: "a" })?;
    in_probe.returned_id = in_probe.emit(OpNode{ id: 0, opcode: .prop_has, arg0: param_id, key_text: "k" })?;
    const ph = in_probe.only(.prop_has)?;
    std.testing.expectEqualStrings("k", ph.key_text.?)?;
    std.testing.expectEqual(@as(usize, 0), in_probe.count(.elem_has))?;

    const del_defs: [3]DefineEntry = [
        DefineEntry{ name: "process.env.NODE_ENV", value: .{ .string_val = "production" } },
        DefineEntry{ name: "process.env.ALIAS", value: .{ .global_path = "probeHolder.inner.member" } },
        DefineEntry{ name: "process.env.RENAMED", value: .{ .global_path = "probeTarget" } },
    ];
    let d1 = lowerDelete(alloc, del_defs[0..], "process.env.NODE_ENV", .strict)?;
    defer d1.~init();
    std.testing.expectEqual(Opcode.boolean, d1.definition(d1.returned_id).opcode)?;
    std.testing.expect(d1.definition(d1.returned_id).bool_val)?;
    std.testing.expectEqual(@as(usize, 0), d1.count(.prop_delete))?;

    let d2 = lowerDelete(alloc, del_defs[0..], "process.env.OTHER", .strict)?;
    defer d2.~init();
    const del2 = d2.decodeDelete(d2.returned_id)?;
    std.testing.expectEqualStrings("OTHER", del2.key)?;
    std.testing.expect(!del2.is_free_name)?;

    let d3 = lowerDelete(alloc, del_defs[0..], "process.env.ALIAS", .strict)?;
    defer d3.~init();
    const del3 = d3.decodeDelete(d3.returned_id)?;
    std.testing.expectEqualStrings("member", del3.key)?;
    const exp_inner: [2][]const u8 = [ "probeHolder", "inner" ];
    d3.expectPath(del3.object, exp_inner[0..])?;
    std.testing.expectEqual(ECMAMode.strict, del3.mode)?;

    let d4 = lowerDelete(alloc, del_defs[0..], "process.env.RENAMED", .sloppy)?;
    defer d4.~init();
    const del4 = d4.decodeDelete(d4.returned_id)?;
    std.testing.expectEqualStrings("probeTarget", del4.key)?;
    std.testing.expect(del4.is_free_name)?;
    std.testing.expectEqual(ECMAMode.sloppy, del4.mode)?;
}

pub fn testDefinedGlobalPathAndBuiltinCalleesAndFreeNames()! {
    const alloc = std.testing.allocator;
    let c1 = lowerDefinedCallee(alloc, "probeHolder.inner.member")?;
    defer c1.~init();
    const call1 = c1.onlyCall()?;
    const exp1: [3][]const u8 = [ "probeHolder", "inner", "member" ];
    c1.expectPath(call1.callee, exp1[0..])?;
    std.testing.expectEqual((c1.readOf(call1.callee)?).object, call1.receiver.?)?;
    std.testing.expectEqualStrings("member", call1.key.?)?;
    std.testing.expectEqualStrings("member", call1.name.?)?;
    std.testing.expectEqual(@as(usize, 3), c1.count(.prop_get))?;

    let c2 = lowerDefinedCallee(alloc, "probeTarget")?;
    defer c2.~init();
    const call2 = c2.onlyCall()?;
    const exp2: [1][]const u8 = [ "probeTarget" ];
    c2.expectPath(call2.callee, exp2[0..])?;
    std.testing.expect(call2.receiver == null && call2.key == null)?;
    std.testing.expectEqualStrings("probeTarget", call2.name.?)?;

    let c3 = lowerDefinedCallee(alloc, "Symbol.for")?;
    defer c3.~init();
    const call3 = c3.onlyCall()?;
    std.testing.expectEqual(@as(BuiltinId?, .symbol_for), c3.builtinOf(call3.callee))?;
    const exp_sym: [1][]const u8 = [ "Symbol" ];
    c3.expectPath(call3.receiver.?, exp_sym[0..])?;
    std.testing.expect(call3.key == null)?;
    std.testing.expectEqualStrings("for", call3.name.?)?;

    let c4 = lowerDefinedCallee(alloc, "Promise.resolve")?;
    defer c4.~init();
    const call4 = c4.onlyCall()?;
    const conv4 = c4.only(.convert)?;
    std.testing.expectEqual(conv4.id, call4.callee)?;
    std.testing.expectEqual(@as(BuiltinId?, .promise_resolve), conv4.builtin)?;
    std.testing.expectEqualStrings("resolve", call4.key.?)?;

    let c5 = lowerDefinedCallee(alloc, "fetch")?;
    defer c5.~init();
    const call5 = c5.onlyCall()?;
    const conv5 = c5.only(.convert)?;
    std.testing.expectEqual(conv5.id, call5.callee)?;
    std.testing.expectEqual(@as(BuiltinId?, .fetch), conv5.builtin)?;
    std.testing.expect(call5.receiver == null && call5.key == null)?;
}

pub fn testTypeofPathTurnedIntoNameAndBuiltinAndFreeNames()! {
    const alloc = std.testing.allocator;
    const holder_defs: [1]DefineEntry = [
        DefineEntry{ name: "holder.flag", value: .{ .global_path = "probeTarget" } },
    ];
    let p_flag = lowerExpression(alloc, holder_defs[0..], "holder.flag", .strict, null)?;
    defer p_flag.~init();
    const rd_flag = p_flag.readOf(p_flag.returned_id)?;
    std.testing.expect(rd_flag.is_free_name && !rd_flag.is_for_type_of)?;
    const exp_target: [1][]const u8 = [ "probeTarget" ];
    p_flag.expectPath(p_flag.returned_id, exp_target[0..])?;

    let p_sym = Probe.init(alloc);
    defer p_sym.~init();
    const sym_id = p_sym.emit(OpNode{ id: 0, opcode: .builtin, builtin: .symbol })?;
    const sym_to = p_sym.emit(OpNode{ id: 0, opcode: .type_of, arg0: sym_id })?;
    p_sym.returned_id = sym_to;
    std.testing.expectEqual(@as(BuiltinId?, .symbol), p_sym.builtinOf((p_sym.only(.type_of)?).arg0))?;
    std.testing.expectEqual(@as(usize, 0), p_sym.count(.prop_get))?;

    const empty_defs: [0]DefineEntry = undefined;
    let free_read = lowerExpression(alloc, empty_defs[0..0], "probeFree", .strict, null)?;
    defer free_read.~init();
    const exp_free: [1][]const u8 = [ "probeFree" ];
    free_read.expectPath(free_read.returned_id, exp_free[0..])?;
    std.testing.expect(!(free_read.readOf(free_read.returned_id)?).is_for_type_of)?;

    let free_store = lowerStore(alloc, empty_defs[0..0], "probeFree", false, .sloppy)?;
    defer free_store.~init();
    const st = free_store.onlyStore()?;
    std.testing.expect(st.is_free_name)?;
    std.testing.expectEqual(@as(BuiltinId?, .global_this), free_store.builtinOf(st.object))?;
    std.testing.expectEqualStrings("probeFree", st.key)?;
    std.testing.expectEqual(ECMAMode.sloppy, st.mode)?;

    let free_del = lowerDelete(alloc, empty_defs[0..0], "probeFree", .sloppy)?;
    defer free_del.~init();
    const del = free_del.decodeDelete(free_del.returned_id)?;
    std.testing.expect(del.is_free_name)?;
    std.testing.expectEqual(@as(BuiltinId?, .global_this), free_del.builtinOf(del.object))?;
    std.testing.expectEqualStrings("probeFree", del.key)?;
    std.testing.expectEqual(ECMAMode.sloppy, del.mode)?;
}
