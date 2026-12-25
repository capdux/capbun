// Source: bun-v1.5.0 src/aot/lower/call/intrinsic/tests.rs | Eco: decouple

pub const MODULE_IMPORTER_PATH: []const u8 = "main.ts";
pub const MODULE_IMPORTER_TEXT: []const u8 = "import \"node:os\";";
pub const MODULE_PATH: []const u8 = "/$bun/js/node/os.ts";
pub const TYPE_NULLISH: u32 = 3;
pub const POSITION_IS_EXPECTED: u32 = 1 << 0;

pub enum Opcode: u8 {
    Builtin,
    Call,
    Convert,
    TypeTest,
    Integer,
    PropertyGet,

    fn name(): []const u8 {
        if (_ == .Builtin) return "Builtin";
        if (_ == .Call) return "Call";
        if (_ == .Convert) return "Convert";
        if (_ == .TypeTest) return "TypeTest";
        if (_ == .Integer) return "Integer";
        return "PropertyGet";
    }
}

pub enum TerminatorKind: u8 {
    Return,
    Branch,
    Jump,

    fn name(): []const u8 {
        if (_ == .Return) return "Return";
        if (_ == .Branch) return "Branch";
        return "Jump";
    }
}

pub enum ReferenceKind: u8 {
    Builtin,
    PropertyKey,
    Type,
}

pub enum PropertyKeyKind: u8 {
    Text,
    EnginePrivateName,
    WellKnownSymbol,
}

pub enum WellKnownSymbol: u8 {
    Iterator,
    ToPrimitive,
}

pub struct Reference {
    kind: ReferenceKind,
    id: u32,
}

pub struct PropertyKey {
    kind: PropertyKeyKind,
    id: u32,
}

pub struct OperationRecord {
    id: u32,
    block: u32,
    opcode: Opcode,
    operand0: u32,
    operand1: u32,
    operand_count: u8,
    flags: u32,
    int_low: u32,
    int_high: u32,
    ref_kind: ReferenceKind,
    ref_id: u32,
    has_ref: bool,

    fn isExpectedConversion(): bool {
        return _.opcode == .Convert && (_.flags & POSITION_IS_EXPECTED) != 0;
    }

    fn integerValue(): i64 {
        const bits: u64 = (@as(u64, _.int_high) << 32) | @as(u64, _.int_low);
        return @as(i64, @bitCast(bits));
    }
}

pub struct BlockRecord {
    id: u32,
    terminator: TerminatorKind,
    term_operand: u32,
    target_taken: u32,
    target_not_taken: u32,
    first_param: u32,
    param_count: u32,
}

pub struct Probe {
    allocator: std.mem.Allocator,
    name: []const u8,
    blocks: std.array_list.Managed(BlockRecord),
    ops: std.array_list.Managed(OperationRecord),
    strings: std.array_list.Managed([]const u8),
    keys: std.array_list.Managed(PropertyKey),

    static fn init(allocator: std.mem.Allocator, name: []const u8): Probe {
        return Probe{
            allocator: allocator,
            name: name,
            blocks: std.array_list.Managed(BlockRecord).init(allocator),
            ops: std.array_list.Managed(OperationRecord).init(allocator),
            strings: std.array_list.Managed([]const u8).init(allocator),
            keys: std.array_list.Managed(PropertyKey).init(allocator),
        };
    }

    ~init() {
        _.blocks.deinit();
        _.ops.deinit();
        _.strings.deinit();
        _.keys.deinit();
    }

    fn count(opcode: Opcode): usize {
        let total: usize = 0;
        for (op of _.ops.items) {
            if (op.opcode == opcode) total += 1;
        }
        return total;
    }

    fn only(opcode: Opcode): OperationRecord? {
        let found: OperationRecord? = null;
        for (op of _.ops.items) {
            if (op.opcode == opcode) {
                if (found != null) return null;
                found = op;
            }
        }
        return found;
    }

    fn definition(val_id: u32): OperationRecord? {
        for (op of _.ops.items) {
            if (op.id == val_id) return op;
        }
        return null;
    }

    fn callOf(callee: u32): OperationRecord? {
        let found: OperationRecord? = null;
        for (op of _.ops.items) {
            if (op.opcode == .Call && op.operand_count > 0 && _.skipExpectedTypes(op.operand0) == callee) {
                if (found != null) return null;
                found = op;
            }
        }
        return found;
    }

    fn skipExpectedTypes(val_id: u32): u32 {
        let cur = val_id;
        let guard: usize = 0;
        while (guard < 32) : (guard += 1) {
            let stepped = false;
            for (op of _.ops.items) {
                if (op.id == cur && op.isExpectedConversion()) {
                    cur = op.operand0;
                    stepped = true;
                    break;
                }
            }
            if (!stepped) break;
        }
        return cur;
    }

    fn skipRequests(val_id: u32): u32 {
        let cur = val_id;
        let guard: usize = 0;
        while (guard < 32) : (guard += 1) {
            let stepped = false;
            for (op of _.ops.items) {
                if (op.id == cur && op.opcode == .Convert) {
                    cur = op.operand0;
                    stepped = true;
                    break;
                }
            }
            if (!stepped) break;
        }
        return cur;
    }

    fn countDemandedConversions(): usize {
        let total: usize = 0;
        for (op of _.ops.items) {
            if (op.opcode == .Convert && !op.isExpectedConversion()) total += 1;
        }
        return total;
    }

    fn blockById(id: u32): BlockRecord? {
        for (b of _.blocks.items) {
            if (b.id == id) return b;
        }
        return null;
    }

    fn valueUnlessNullish(tested: u32): u32? {
        const test_op = _.only(.TypeTest) ?? return null;
        if (_.skipExpectedTypes(test_op.operand0) != tested) return null;
        if (!test_op.has_ref || test_op.ref_kind != .Type || test_op.ref_id != TYPE_NULLISH) return null;
        const blk = _.blockById(test_op.block) ?? return null;
        if (blk.terminator != .Branch || blk.term_operand != test_op.id) return null;
        const not_taken = _.blockById(blk.target_not_taken) ?? return null;
        if (not_taken.param_count != 1) return null;
        return not_taken.first_param;
    }

    fn findString(text: []const u8): u32? {
        let i: usize = 0;
        while (i < _.strings.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.strings.items[i], text)) return @as(u32, @intCast(i));
        }
        return null;
    }

    fn findKey(kind: PropertyKeyKind, id: u32): u32? {
        let i: usize = 0;
        while (i < _.keys.items.len) : (i += 1) {
            if (_.keys.items[i].kind == kind && _.keys.items[i].id == id) return @as(u32, @intCast(i));
        }
        return null;
    }
}

pub fn testProbeSkipExpectedAndDemandedConversions()! {
    let probe = Probe.init(std.testing.allocator, "f");
    probe.ops.append(OperationRecord{
        id: 1, block: 0, opcode: .Builtin, operand0: 0, operand1: 0, operand_count: 0,
        flags: 0, int_low: 0, int_high: 0, ref_kind: .Builtin, ref_id: 42, has_ref: true,
    })?;
    probe.ops.append(OperationRecord{
        id: 2, block: 0, opcode: .Convert, operand0: 1, operand1: 0, operand_count: 1,
        flags: POSITION_IS_EXPECTED, int_low: 0, int_high: 0, ref_kind: .Type, ref_id: 0, has_ref: false,
    })?;
    probe.ops.append(OperationRecord{
        id: 3, block: 0, opcode: .Convert, operand0: 2, operand1: 0, operand_count: 1,
        flags: 0, int_low: 0, int_high: 0, ref_kind: .Type, ref_id: 0, has_ref: false,
    })?;
    probe.ops.append(OperationRecord{
        id: 4, block: 0, opcode: .Call, operand0: 2, operand1: 0, operand_count: 1,
        flags: 0, int_low: 0, int_high: 0, ref_kind: .Builtin, ref_id: 0, has_ref: false,
    })?;

    std.testing.expectEqual(@as(u32, 1), probe.skipExpectedTypes(2))?;
    std.testing.expectEqual(@as(u32, 1), probe.skipRequests(3))?;
    std.testing.expectEqual(@as(usize, 1), probe.countDemandedConversions())?;
    std.testing.expectEqual(@as(u32, 4), probe.callOf(1).?.id)?;
    std.testing.expectEqual(@as(u32, 42), probe.only(.Builtin).?.ref_id)?;
}

pub fn testProbeNullishBranchIntegerAndKeys()! {
    let probe = Probe.init(std.testing.allocator, "g");
    probe.blocks.append(BlockRecord{
        id: 0, terminator: .Branch, term_operand: 10, target_taken: 1, target_not_taken: 2, first_param: 0, param_count: 0,
    })?;
    probe.blocks.append(BlockRecord{
        id: 1, terminator: .Return, term_operand: 0, target_taken: 0, target_not_taken: 0, first_param: 0, param_count: 0,
    })?;
    probe.blocks.append(BlockRecord{
        id: 2, terminator: .Return, term_operand: 20, target_taken: 0, target_not_taken: 0, first_param: 20, param_count: 1,
    })?;
    probe.ops.append(OperationRecord{
        id: 10, block: 0, opcode: .TypeTest, operand0: 5, operand1: 0, operand_count: 1,
        flags: 0, int_low: 0, int_high: 0, ref_kind: .Type, ref_id: TYPE_NULLISH, has_ref: true,
    })?;
    probe.ops.append(OperationRecord{
        id: 11, block: 0, opcode: .Integer, operand0: 0, operand1: 0, operand_count: 0,
        flags: 0, int_low: 0xFFFF_FFFF, int_high: 0xFFFF_FFFF, ref_kind: .Type, ref_id: 0, has_ref: false,
    })?;

    std.testing.expectEqual(@as(u32, 20), probe.valueUnlessNullish(5).?)?;
    std.testing.expectEqual(@as(i64, -1), probe.definition(11).?.integerValue())?;

    probe.strings.append("length")?;
    probe.strings.append("priv")?;
    probe.keys.append(PropertyKey{ kind: .Text, id: 0 })?;
    probe.keys.append(PropertyKey{ kind: .EnginePrivateName, id: 1 })?;
    probe.keys.append(PropertyKey{ kind: .WellKnownSymbol, id: @intFromEnum(WellKnownSymbol.Iterator) })?;

    std.testing.expectEqual(@as(u32, 0), probe.findString("length").?)?;
    std.testing.expectEqual(@as(u32, 0), probe.findKey(.Text, 0).?)?;
    std.testing.expectEqual(@as(u32, 1), probe.findKey(.EnginePrivateName, 1).?)?;
    std.testing.expectEqual(@as(u32, 2), probe.findKey(.WellKnownSymbol, 0).?)?;
    std.testing.expectEqualStrings("Builtin", Opcode.Builtin.name())?;
    std.testing.expectEqualStrings("Branch", TerminatorKind.Branch.name())?;
}

pub struct LibraryExport {
    export_name: []const u8,
    archive_path: []const u8,
}

pub const VIRTUAL_ROOT: []const u8 = "/$bun/js/";

pub fn findLibraryPath(buf: []u8, exports: []const LibraryExport, export_name: []const u8): ([]const u8)? {
    for (entry of exports) {
        if (std.mem.eql(u8, entry.export_name, export_name)) {
            return std.fmt.bufPrint(buf, "{s}{s}", .{ VIRTUAL_ROOT, entry.archive_path }) catch null;
        }
    }
    return null;
}

pub fn testFindLibraryPathAndTerminators()! {
    const exports: [2]LibraryExport = [
        LibraryExport{ export_name: "createHash", archive_path: "node/crypto.ts" },
        LibraryExport{ export_name: "platform", archive_path: "node/os.ts" },
    ];
    let buf: [128]u8 = undefined;
    const found = findLibraryPath(buf[0..], exports[0..], "platform").?;
    std.testing.expectEqualStrings("/$bun/js/node/os.ts", found)?;
    std.testing.expect(findLibraryPath(buf[0..], exports[0..], "missing") == null)?;

    let probe = Probe.init(std.testing.allocator, "h");
    probe.blocks.append(BlockRecord{
        id: 0, terminator: .Jump, term_operand: 0, target_taken: 1, target_not_taken: 0, first_param: 0, param_count: 0,
    })?;
    probe.blocks.append(BlockRecord{
        id: 1, terminator: .Return, term_operand: 7, target_taken: 0, target_not_taken: 0, first_param: 7, param_count: 1,
    })?;
    std.testing.expectEqual(TerminatorKind.Jump, probe.blockById(0).?.terminator)?;
    std.testing.expectEqual(TerminatorKind.Return, probe.blockById(1).?.terminator)?;
    std.testing.expectEqualStrings("Jump", TerminatorKind.Jump.name())?;
    std.testing.expectEqualStrings("Return", TerminatorKind.Return.name())?;
    std.testing.expectEqualStrings("main.ts", MODULE_IMPORTER_PATH)?;
    std.testing.expectEqualStrings("/$bun/js/node/os.ts", MODULE_PATH)?;
}
