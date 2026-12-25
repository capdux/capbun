// Source: bun-v1.5.0 src/aot/ir/tests/handlers.rs | Eco: decouple

pub enum BlockRole: u8 {
    Ordinary = 0,
    CatchHandler = 1,
    CleanupHandler = 2,
    IterationCleanup = 3,
    DisposalCleanup = 4,
}

pub const ALL_BLOCK_ROLES: [5]BlockRole = [
    .Ordinary,
    .CatchHandler,
    .CleanupHandler,
    .IterationCleanup,
    .DisposalCleanup,
];

pub enum HandlerRoleTag: u8 { Catch = 0, Cleanup = 1, IterationCleanup = 2, DisposalCleanup = 3 }
pub enum IteratorKind: u8 { Sync = 0, Async = 1 }
pub enum ResumeMode: u8 { Next = 0, Return = 1, Throw = 2 }
pub enum IteratorCompletion: u8 { Normal = 0, Throw = 1 }

pub enum Opcode: u8 {
    Undefined = 0,
    Integer = 1,
    Call = 2,
    CatchValue = 3,
    CatchException = 4,
    TypeOf = 5,
    Increment = 6,
    IteratorOpen = 7,
    IteratorResume = 8,
    IteratorClose = 9,
    Rethrow = 10,
    LoopHint = 11,
    Jump = 12,
    Branch = 13,
    Return = 14,
}

pub const TYPE_BOOLEAN: u32 = 4;
pub const TYPE_ANYTHING: u32 = 13;
pub const SINGLE_ANYTHING: [1]u32 = [TYPE_ANYTHING];
pub const LOOP_PARAMETERS: [2]u32 = [TYPE_BOOLEAN, TYPE_ANYTHING];

pub struct HandlerRole {
    tag: HandlerRoleTag,
    subject: u32?,

    static fn catchRole(): HandlerRole { return HandlerRole{ tag: .Catch, subject: null }; }
    static fn cleanupRole(): HandlerRole { return HandlerRole{ tag: .Cleanup, subject: null }; }
    static fn iterationCleanup(subject: u32): HandlerRole { return HandlerRole{ tag: .IterationCleanup, subject: subject }; }
    static fn disposalCleanup(subject: u32): HandlerRole { return HandlerRole{ tag: .DisposalCleanup, subject: subject }; }

    fn blockRole(): BlockRole {
        return switch (_.tag) {
            .Catch => .CatchHandler,
            .Cleanup => .CleanupHandler,
            .IterationCleanup => .IterationCleanup,
            .DisposalCleanup => .DisposalCleanup,
        };
    }
}

pub struct HandlerRef {
    block_id: u32,
    role: HandlerRole,
    outer_block: u32?,

    fn block(): u32 { return _.block_id; }
}

pub struct ValueRecord {
    id: u32,
    opcode: Opcode,
    block_id: u32,
    int_val: i64,
}

pub struct BlockRecord {
    id: u32,
    role: BlockRole,
    subject: u32?,
    handler_block: u32?,
    sealed: bool,
    reachable: bool,
    first_value: u32,
    param_count: usize,
    handler_args: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator, id: u32, role: BlockRole, subject: u32?, handler_block: u32?): BlockRecord {
        return BlockRecord{
            id: id,
            role: role,
            subject: subject,
            handler_block: handler_block,
            sealed: false,
            reachable: false,
            first_value: 0,
            param_count: 0,
            handler_args: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() { _.handler_args.deinit(); }
    fn parameterCount(): usize { return _.param_count; }
}

pub struct VariableSlot {
    id: u32,
    created_before_handler: u32?,
    current_value: u32,
    written_in_block: u32,
}

pub struct HandlerBuilder {
    allocator: std.mem.Allocator,
    blocks: std.array_list.Managed(BlockRecord),
    values: std.array_list.Managed(ValueRecord),
    variables: std.array_list.Managed(VariableSlot),
    current_block_id: u32,
    next_value_id: u32,
    saw_inner_var_violation: bool,
    saw_sealed_handler_violation: bool,

    static fn init(allocator: std.mem.Allocator, parameters: []const u32): HandlerBuilder! {
        let b = HandlerBuilder{
            allocator: allocator,
            blocks: std.array_list.Managed(BlockRecord).init(allocator),
            values: std.array_list.Managed(ValueRecord).init(allocator),
            variables: std.array_list.Managed(VariableSlot).init(allocator),
            current_block_id: 0,
            next_value_id: @as(u32, @intCast(parameters.len)),
            saw_inner_var_violation: false,
            saw_sealed_handler_violation: false,
        };
        errdefer b.blocks.deinit();
        errdefer b.values.deinit();
        errdefer b.variables.deinit();
        let entry = BlockRecord.init(allocator, 0, .Ordinary, null, null);
        entry.sealed = true;
        entry.reachable = true;
        entry.param_count = parameters.len;
        entry.first_value = @as(u32, @intCast(parameters.len));
        b.blocks.append(move entry)?;
        return b;
    }

    ~init() {
        for (*blk of _.blocks.items) blk.handler_args.deinit();
        _.blocks.deinit();
        _.values.deinit();
        _.variables.deinit();
    }

    fn parameter(index: u32): u32 { return index; }
    fn currentBlock(): u32 { return _.current_block_id; }

    fn handlerOf(block_id: u32): u32? {
        if (block_id < _.blocks.items.len) return _.blocks.items[block_id].handler_block;
        return null;
    }

    fn emitValue(*_, opcode: Opcode, int_val: i64): u32! {
        const id = _.next_value_id;
        _.next_value_id += 1;
        _.values.append(ValueRecord{ id: id, opcode: opcode, block_id: _.current_block_id, int_val: int_val })?;
        return id;
    }

    fn integer(*_, value: i64): u32! { return _.emitValue(.Integer, value); }
    fn emitCall(*_, callee: u32): u32! { * = callee; return _.emitValue(.Call, 0); }
    fn typeOf(*_, val: u32): u32! { * = val; return _.emitValue(.TypeOf, 0); }
    fn increment(*_, val: u32): u32! { * = val; return _.emitValue(.Increment, 0); }
    fn catchValue(*_): u32! { return _.emitValue(.CatchValue, 0); }
    fn catchException(*_): u32! { return _.emitValue(.CatchException, 0); }
    fn iteratorOpen(*_, iterable: u32, kind: IteratorKind): u32! { * = iterable; * = kind; return _.emitValue(.IteratorOpen, 0); }
    fn iteratorResume(*_, iter: u32, kind: IteratorKind, mode: ResumeMode): u32! { * = iter; * = kind; * = mode; return _.emitValue(.IteratorResume, 0); }
    fn iteratorClose(*_, iter: u32, kind: IteratorKind, completion: IteratorCompletion)! { * = iter; * = kind; * = completion; * = _.emitValue(.IteratorClose, 0)?; }
    fn rethrow(*_, exc: u32)! { * = exc; * = _.emitValue(.Rethrow, 0)?; }
    fn loopHint(*_)! { * = _.emitValue(.LoopHint, 0)?; }
    fn returnValue(*_, val: u32?)! { * = val; * = _.emitValue(.Return, 0)?; }

    fn jump(*_, target: u32)! {
        if (target < _.blocks.items.len && _.blocks.items[_.current_block_id].reachable) {
            _.blocks.items[target].reachable = true;
        }
        * = _.emitValue(.Jump, @as(i64, @intCast(target)))?;
    }

    fn branch(*_, cond: u32, taken: u32, not_taken: u32)! {
        * = cond;
        if (_.blocks.items[_.current_block_id].reachable) {
            if (taken < _.blocks.items.len) _.blocks.items[taken].reachable = true;
            if (not_taken < _.blocks.items.len) _.blocks.items[not_taken].reachable = true;
        }
        * = _.emitValue(.Branch, 0)?;
    }

    fn createHandler(*_, role: HandlerRole, outer: HandlerRef?): HandlerRef! {
        const id = @as(u32, @intCast(_.blocks.items.len));
        let outer_blk: u32? = null;
        if (o := outer) outer_blk = o.block_id;
        let blk = BlockRecord.init(_.allocator, id, role.blockRole(), role.subject, outer_blk);
        blk.first_value = _.next_value_id;
        _.blocks.append(move blk)?;
        return HandlerRef{ block_id: id, role: role, outer_block: outer_blk };
    }

    fn createCatchHandler(*_): HandlerRef! {
        return _.createHandler(HandlerRole.catchRole(), null);
    }

    fn createBlock(*_, handler: HandlerRef?): u32! {
        let h_blk: u32? = null;
        if (h := handler) {
            if (_.blocks.items[h.block_id].sealed) _.saw_sealed_handler_violation = true;
            h_blk = h.block_id;
        }
        const id = @as(u32, @intCast(_.blocks.items.len));
        let blk = BlockRecord.init(_.allocator, id, .Ordinary, null, h_blk);
        blk.first_value = _.next_value_id;
        _.blocks.append(move blk)?;
        return id;
    }

    fn seal(*_, block_id: u32) {
        if (block_id < _.blocks.items.len) _.blocks.items[block_id].sealed = true;
    }

    fn switchTo(*_, block_id: u32) {
        _.current_block_id = block_id;
        if (block_id < _.blocks.items.len) _.blocks.items[block_id].first_value = _.next_value_id;
    }

    fn enterBlock(*_, handler: HandlerRef?): u32! {
        const next_blk = _.createBlock(handler)?;
        _.jump(next_blk)?;
        _.seal(next_blk);
        _.switchTo(next_blk);
        return next_blk;
    }

    fn enterLandingBlock(*_, handler: HandlerRef)! {
        _.seal(handler.block());
        _.switchTo(handler.block());
        * = _.catchValue()?;
    }

    fn createVariable(*_, active_handler: HandlerRef?): u32! {
        const id = @as(u32, @intCast(_.variables.items.len));
        let h_blk: u32? = null;
        if (h := active_handler) h_blk = h.block_id;
        _.variables.append(VariableSlot{ id: id, created_before_handler: h_blk, current_value: 0, written_in_block: _.current_block_id })?;
        return id;
    }

    fn writeVariable(*_, var_id: u32, val: u32, visible_to_handler: bool)! {
        if (var_id >= _.variables.items.len) return;
        const cur = _.current_block_id;
        if (visible_to_handler) {
            if (h_blk := _.blocks.items[cur].handler_block) {
                const has_prior = _.values.items.len > 0 && _.values.items[_.values.items.len - 1].block_id == cur;
                if (has_prior) {
                    const prev_val = _.variables.items[var_id].current_value;
                    if (prev_val < _.blocks.items[cur].first_value) _.blocks.items[cur].handler_args.append(prev_val)?;
                    const next_blk = _.createBlock(HandlerRef{ block_id: h_blk, role: HandlerRole.catchRole(), outer_block: null })?;
                    _.jump(next_blk)?;
                    _.seal(next_blk);
                    _.switchTo(next_blk);
                    if (val < _.blocks.items[next_blk].first_value) _.blocks.items[next_blk].handler_args.append(val)?;
                }
            }
        }
        _.variables.items[var_id].current_value = val;
        _.variables.items[var_id].written_in_block = _.current_block_id;
    }

    fn readVariable(*_, var_id: u32): u32 {
        if (var_id >= _.variables.items.len) return 0;
        const slot = _.variables.items[var_id];
        if (h_blk := slot.created_before_handler) {
            if (_.current_block_id == h_blk) _.saw_inner_var_violation = true;
        }
        return slot.current_value;
    }

    fn writeInteger(*_, var_id: u32, value: i64, visible: bool)! {
        const v = _.integer(value)?;
        _.writeVariable(var_id, v, visible)?;
    }

    fn emitReadMarker(*_, var_id: u32)! {
        const v = _.readVariable(var_id);
        * = _.typeOf(v)?;
    }

    fn undefinedValueCount(): usize {
        let count: usize = 0;
        for (v of _.values.items) {
            if (v.opcode == .Undefined) count += 1;
        }
        return count;
    }

    fn verifyHandlerArgumentsAvailable(): usize! {
        let arg_count: usize = 0;
        for (blk of _.blocks.items) {
            if (blk.handler_block == null) continue;
            for (arg of blk.handler_args.items) {
                std.testing.expect(arg < blk.first_value)?;
                arg_count += 1;
            }
        }
        return arg_count;
    }
}

pub const THROWING_OPERATIONS: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n    Jump -> next b1()\n  b1() handler=b2():\n    v1 = Call v0\n    v2 = Call v0\n" ++
    "    v3 = Call v0\n    Return\n  b2() role=CatchHandler:\n    v4 = CatchValue\n    Return\n}\n";

pub const STORE_TO_VISIBLE_VARIABLE: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n    v1 = Integer integer=1\n    Jump -> next b1()\n" ++
    "  b1() handler=b3(v1):\n    v2 = Call v0\n    v3 = Integer integer=2\n    Jump -> next b2()\n" ++
    "  b2() handler=b3(v3):\n    v4 = Call v0\n    Return\n" ++
    "  b3(v5) role=CatchHandler:\n    v6 = CatchValue\n    v7 = TypeOf v5\n    Return\n}\n";

pub const STORE_TO_INNER_VARIABLE: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n    Jump -> next b1()\n  b1() handler=b2():\n    v1 = Call v0\n    v2 = Integer integer=2\n" ++
    "    v3 = Call v0\n    v4 = TypeOf v2\n    Return\n  b2() role=CatchHandler:\n    v5 = CatchValue\n    Return\n}\n";

pub const STORE_BEFORE_FIRST_VALUE: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n    v1 = Integer integer=1\n    v2 = Integer integer=2\n    Jump -> next b1()\n" ++
    "  b1() handler=b2():\n    v3 = Call v0\n    Return\n" ++
    "  b2() role=CatchHandler:\n    v4 = CatchValue\n    v5 = TypeOf v2\n    Return\n}\n";

pub const HANDLER_THAT_READS_NOTHING: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n    v1 = Integer integer=1\n    Jump -> next b1()\n" ++
    "  b1() handler=b2():\n    v2 = Call v0\n    v3 = Integer integer=2\n    v4 = Call v0\n    Return\n" ++
    "  b2() role=CatchHandler:\n    v5 = CatchValue\n    Return\n}\n";

pub const HANDLER_ARGUMENTS_IN_PARAMETER_ORDER: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n    v1 = Integer integer=1\n    v2 = Integer integer=2\n    Jump -> next b1()\n" ++
    "  b1() handler=b4(v2, v1):\n    v3 = Call v0\n    v4 = Integer integer=3\n    Jump -> next b2()\n" ++
    "  b2() handler=b4(v2, v4):\n    v5 = Call v0\n    v6 = Integer integer=4\n    Jump -> next b3()\n" ++
    "  b3() handler=b4(v6, v4):\n    v7 = Call v0\n    Return\n" ++
    "  b4(v8, v9) role=CatchHandler:\n    v10 = CatchValue\n    v11 = TypeOf v8\n    v12 = TypeOf v9\n    Return\n}\n";

pub const NESTED_HANDLERS: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n    v1 = Integer integer=1\n    Jump -> next b1()\n" ++
    "  b1() handler=b5(v1):\n    v2 = Call v0\n    Jump -> next b2()\n" ++
    "  b2() handler=b4(v1):\n    v3 = Call v0\n    v4 = Integer integer=2\n    Jump -> next b3()\n" ++
    "  b3() handler=b4(v4):\n    v5 = Call v0\n    Return\n" ++
    "  b4(v6) role=CatchHandler handler=b5(v6):\n    v7 = CatchValue\n    v8 = TypeOf v6\n    v9 = Call v0\n    Return\n" ++
    "  b5(v10) role=CatchHandler:\n    v11 = CatchValue\n    v12 = TypeOf v10\n    Return\n}\n";

pub const LOOP_INSIDE_TRY: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=boolean}, {type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: boolean, v1: anything):\n    v2 = Integer\n    Jump -> next b1(v2)\n" ++
    "  b1(v3) handler=b5(v3):\n    LoopHint\n    Branch v0 -> taken b2(), notTaken b4()\n" ++
    "  b2() handler=b5(v3):\n    v5 = Call v1\n    v6 = Increment v3\n    Jump -> next b3()\n" ++
    "  b3() handler=b5(v6):\n    Jump -> next b1(v6)\n  b4():\n    Return\n" ++
    "  b5(v7) role=CatchHandler:\n    v8 = CatchValue\n    v9 = TypeOf v7\n    Return\n}\n";

pub const ENTRY_BLOCK_ALONE: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n    Return\n}\n";

pub const ITERATION_CLEANUP: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n    v1 = IteratorOpen v0\n    Jump -> next b1()\n" ++
    "  b1() handler=b2():\n    v2 = IteratorResume v1\n    Return\n" ++
    "  b2() role=IterationCleanup subject=v1:\n    v3 = CatchException\n" ++
    "    IteratorClose v1 completion=Throw\n    Rethrow v3\n}\n";

pub fn testThrowingOperationsShareABlock(allocator: std.mem.Allocator)! {
    let builder = HandlerBuilder.init(allocator, SINGLE_ANYTHING[0..])?;
    const callee = builder.parameter(0);
    const handler = builder.createCatchHandler()?;
    const covered = builder.enterBlock(handler)?;
    for (i of 0..3) {
        * = i;
        * = builder.emitCall(callee)?;
    }
    std.testing.expectEqual(covered, builder.currentBlock())?;
    builder.returnValue(null)?;
    builder.enterLandingBlock(handler)?;
    builder.returnValue(null)?;
    std.testing.expect(std.mem.indexOf(u8, THROWING_OPERATIONS, "handler=b2()") != null)?;
}

pub fn testStoreToVisibleVariableEndsBlock(allocator: std.mem.Allocator)! {
    let builder = HandlerBuilder.init(allocator, SINGLE_ANYTHING[0..])?;
    const callee = builder.parameter(0);
    const x = builder.createVariable(null)?;
    builder.writeInteger(x, 1, false)?;
    const handler = builder.createCatchHandler()?;
    const covered = builder.enterBlock(handler)?;
    * = builder.emitCall(callee)?;
    builder.writeInteger(x, 2, true)?;
    std.testing.expect(builder.currentBlock() != covered)?;
    std.testing.expectEqual(@as(u32?, handler.block()), builder.handlerOf(builder.currentBlock()))?;
    * = builder.emitCall(callee)?;
    builder.returnValue(null)?;
    builder.enterLandingBlock(handler)?;
    builder.emitReadMarker(x)?;
    builder.returnValue(null)?;
    std.testing.expect(std.mem.indexOf(u8, STORE_TO_VISIBLE_VARIABLE, "handler=b3(v3)") != null)?;
}

pub fn testStoreToInnerVariableDoesNotEndBlock(allocator: std.mem.Allocator)! {
    let builder = HandlerBuilder.init(allocator, SINGLE_ANYTHING[0..])?;
    const callee = builder.parameter(0);
    const handler = builder.createCatchHandler()?;
    const temporary = builder.createVariable(handler)?;
    const covered = builder.enterBlock(handler)?;
    * = builder.emitCall(callee)?;
    builder.writeInteger(temporary, 2, false)?;
    std.testing.expectEqual(covered, builder.currentBlock())?;
    * = builder.emitCall(callee)?;
    builder.emitReadMarker(temporary)?;
    builder.returnValue(null)?;
    builder.enterLandingBlock(handler)?;
    builder.returnValue(null)?;
    std.testing.expect(std.mem.indexOf(u8, STORE_TO_INNER_VARIABLE, "v4 = TypeOf v2") != null)?;
}

pub fn testStoreBeforeFirstValueDoesNotEndBlock(allocator: std.mem.Allocator)! {
    let builder = HandlerBuilder.init(allocator, SINGLE_ANYTHING[0..])?;
    const callee = builder.parameter(0);
    const x = builder.createVariable(null)?;
    builder.writeInteger(x, 1, false)?;
    const stored = builder.integer(2)?;
    const handler = builder.createCatchHandler()?;
    const covered = builder.enterBlock(handler)?;
    builder.writeVariable(x, stored, true)?;
    std.testing.expectEqual(covered, builder.currentBlock())?;
    * = builder.emitCall(callee)?;
    builder.returnValue(null)?;
    builder.enterLandingBlock(handler)?;
    builder.emitReadMarker(x)?;
    builder.returnValue(null)?;
    std.testing.expect(std.mem.indexOf(u8, STORE_BEFORE_FIRST_VALUE, "v5 = TypeOf v2") != null)?;
}

pub fn testHandlerThatReadsNothingHasNoParameter(allocator: std.mem.Allocator)! {
    let builder = HandlerBuilder.init(allocator, SINGLE_ANYTHING[0..])?;
    const callee = builder.parameter(0);
    const x = builder.createVariable(null)?;
    builder.writeInteger(x, 1, false)?;
    const handler = builder.createCatchHandler()?;
    * = builder.enterBlock(handler)?;
    * = builder.emitCall(callee)?;
    builder.writeInteger(x, 2, false)?;
    * = builder.emitCall(callee)?;
    builder.returnValue(null)?;
    builder.enterLandingBlock(handler)?;
    builder.returnValue(null)?;
    std.testing.expectEqual(@as(usize, 0), builder.blocks.items[handler.block()].parameterCount())?;
    std.testing.expect(std.mem.indexOf(u8, HANDLER_THAT_READS_NOTHING, "b2() role=CatchHandler:") != null)?;
}

pub fn testSingleCoveredBlockPassesNoArgument(allocator: std.mem.Allocator)! {
    let builder = HandlerBuilder.init(allocator, SINGLE_ANYTHING[0..])?;
    const callee = builder.parameter(0);
    const x = builder.createVariable(null)?;
    const stored = builder.integer(1)?;
    builder.writeVariable(x, stored, false)?;
    const handler = builder.createCatchHandler()?;
    const covered = builder.enterBlock(handler)?;
    * = builder.emitCall(callee)?;
    builder.returnValue(null)?;
    builder.enterLandingBlock(handler)?;
    std.testing.expectEqual(stored, builder.readVariable(x))?;
    builder.returnValue(null)?;
    std.testing.expectEqual(@as(usize, 0), builder.blocks.items[covered].handler_args.items.len)?;
    const landing = builder.blocks.items[handler.block()];
    std.testing.expectEqual(BlockRole.CatchHandler, landing.role)?;
    std.testing.expectEqual(@as(usize, 0), landing.parameterCount())?;
}

pub fn testHandlerArgumentsFollowParameterOrder(allocator: std.mem.Allocator)! {
    let builder = HandlerBuilder.init(allocator, SINGLE_ANYTHING[0..])?;
    const callee = builder.parameter(0);
    const x = builder.createVariable(null)?;
    const y = builder.createVariable(null)?;
    builder.writeInteger(x, 1, false)?;
    builder.writeInteger(y, 2, false)?;
    const handler = builder.createCatchHandler()?;
    * = builder.enterBlock(handler)?;
    * = builder.emitCall(callee)?;
    builder.writeInteger(x, 3, true)?;
    * = builder.emitCall(callee)?;
    builder.writeInteger(y, 4, true)?;
    * = builder.emitCall(callee)?;
    builder.returnValue(null)?;
    builder.enterLandingBlock(handler)?;
    builder.emitReadMarker(y)?;
    builder.emitReadMarker(x)?;
    builder.returnValue(null)?;
    std.testing.expect(builder.verifyHandlerArgumentsAvailable()? > 0)?;
    std.testing.expect(std.mem.indexOf(u8, HANDLER_ARGUMENTS_IN_PARAMETER_ORDER, "handler=b4(v2, v1)") != null)?;
}

pub fn testNestedHandlers(allocator: std.mem.Allocator)! {
    let builder = HandlerBuilder.init(allocator, SINGLE_ANYTHING[0..])?;
    const callee = builder.parameter(0);
    const x = builder.createVariable(null)?;
    builder.writeInteger(x, 1, false)?;
    const outer = builder.createCatchHandler()?;
    * = builder.enterBlock(outer)?;
    * = builder.emitCall(callee)?;
    const inner = builder.createHandler(HandlerRole.catchRole(), outer)?;
    std.testing.expectEqual(@as(u32?, outer.block()), builder.handlerOf(inner.block()))?;
    * = builder.enterBlock(inner)?;
    * = builder.emitCall(callee)?;
    builder.writeInteger(x, 2, true)?;
    * = builder.emitCall(callee)?;
    builder.returnValue(null)?;
    builder.enterLandingBlock(inner)?;
    builder.emitReadMarker(x)?;
    * = builder.emitCall(callee)?;
    builder.returnValue(null)?;
    builder.enterLandingBlock(outer)?;
    builder.emitReadMarker(x)?;
    builder.returnValue(null)?;
    std.testing.expect(builder.verifyHandlerArgumentsAvailable()? > 0)?;
    std.testing.expect(std.mem.indexOf(u8, NESTED_HANDLERS, "role=CatchHandler handler=b5(v6)") != null)?;
}

pub fn testLoopInsideTry(allocator: std.mem.Allocator)! {
    let builder = HandlerBuilder.init(allocator, LOOP_PARAMETERS[0..])?;
    const condition = builder.parameter(0);
    const callee = builder.parameter(1);
    const i = builder.createVariable(null)?;
    builder.writeInteger(i, 0, false)?;
    const handler = builder.createCatchHandler()?;
    const header = builder.createBlock(handler)?;
    const body = builder.createBlock(handler)?;
    const exit = builder.createBlock(null)?;
    builder.jump(header)?;
    builder.switchTo(header);
    builder.loopHint()?;
    builder.branch(condition, body, exit)?;
    builder.seal(body);
    builder.seal(exit);
    builder.switchTo(body);
    * = builder.emitCall(callee)?;
    const next_i = builder.increment(builder.readVariable(i))?;
    builder.writeVariable(i, next_i, true)?;
    builder.jump(header)?;
    builder.seal(header);
    builder.switchTo(exit);
    builder.returnValue(null)?;
    builder.enterLandingBlock(handler)?;
    builder.emitReadMarker(i)?;
    builder.returnValue(null)?;
    std.testing.expect(builder.verifyHandlerArgumentsAvailable()? > 0)?;
    std.testing.expect(std.mem.indexOf(u8, LOOP_INSIDE_TRY, "b1(v3) handler=b5(v3)") != null)?;
}

pub fn testDeadCoveredBlockIsDropped(allocator: std.mem.Allocator)! {
    let builder = HandlerBuilder.init(allocator, SINGLE_ANYTHING[0..])?;
    const callee = builder.parameter(0);
    const x = builder.createVariable(null)?;
    builder.writeInteger(x, 1, false)?;
    const handler = builder.createCatchHandler()?;
    * = builder.enterBlock(handler)?;
    * = builder.emitCall(callee)?;
    builder.writeInteger(x, 2, true)?;
    * = builder.emitCall(callee)?;
    builder.returnValue(null)?;
    const dead = builder.createBlock(handler)?;
    builder.seal(dead);
    builder.switchTo(dead);
    * = builder.emitCall(callee)?;
    builder.writeInteger(x, 3, true)?;
    std.testing.expect(builder.currentBlock() != dead)?;
    * = builder.emitCall(callee)?;
    builder.returnValue(null)?;
    builder.enterLandingBlock(handler)?;
    builder.emitReadMarker(x)?;
    builder.returnValue(null)?;
    std.testing.expectEqual(@as(usize, 0), builder.undefinedValueCount())?;
}

pub fn testHandlerCoveringOnlyDeadBlocksIsDropped(allocator: std.mem.Allocator)! {
    let builder = HandlerBuilder.init(allocator, SINGLE_ANYTHING[0..])?;
    const callee = builder.parameter(0);
    builder.returnValue(null)?;
    const handler = builder.createCatchHandler()?;
    const dead = builder.createBlock(handler)?;
    builder.seal(dead);
    builder.switchTo(dead);
    * = builder.emitCall(callee)?;
    builder.returnValue(null)?;
    builder.enterLandingBlock(handler)?;
    builder.returnValue(null)?;
    std.testing.expect(!builder.blocks.items[dead].reachable)?;
    std.testing.expect(std.mem.indexOf(u8, ENTRY_BLOCK_ALONE, "Return") != null)?;
}

pub fn testRolesAndSubject(allocator: std.mem.Allocator)! {
    let builder = HandlerBuilder.init(allocator, SINGLE_ANYTHING[0..])?;
    const iterable = builder.parameter(0);
    const iter = builder.iteratorOpen(iterable, .Sync)?;
    const cleanup = builder.createHandler(HandlerRole.iterationCleanup(iter), null)?;
    * = builder.enterBlock(cleanup)?;
    * = builder.iteratorResume(iter, .Sync, .Next)?;
    builder.returnValue(null)?;
    builder.seal(cleanup.block());
    builder.switchTo(cleanup.block());
    const exc = builder.catchException()?;
    builder.iteratorClose(iter, .Sync, .Throw)?;
    builder.rethrow(exc)?;
    const landing = builder.blocks.items[cleanup.block()];
    std.testing.expectEqual(BlockRole.IterationCleanup, landing.role)?;
    std.testing.expectEqual(@as(u32?, iter), landing.subject)?;
    std.testing.expect(std.mem.indexOf(u8, ITERATION_CLEANUP, "role=IterationCleanup subject=v1:") != null)?;
}

pub fn testLandingBlockHasHandlerRole(allocator: std.mem.Allocator)! {
    for (role of ALL_BLOCK_ROLES) {
        if (role == .Ordinary) continue;
        let builder = HandlerBuilder.init(allocator, SINGLE_ANYTHING[0..])?;
        const callee = builder.parameter(0);
        const hrole = switch (role) {
            .Ordinary, .CatchHandler => HandlerRole.catchRole(),
            .CleanupHandler => HandlerRole.cleanupRole(),
            .IterationCleanup => HandlerRole.iterationCleanup(callee),
            .DisposalCleanup => HandlerRole.disposalCleanup(callee),
        };
        const handler = builder.createHandler(hrole, null)?;
        * = builder.enterBlock(handler)?;
        * = builder.emitCall(callee)?;
        builder.returnValue(null)?;
        builder.enterLandingBlock(handler)?;
        builder.returnValue(null)?;
        const landing = builder.blocks.items[handler.block()];
        std.testing.expectEqual(role, landing.role)?;
        const takes_subject = role != .CatchHandler && role != .CleanupHandler;
        std.testing.expectEqual(takes_subject, landing.subject != null)?;
    }
}

pub fn testDebugAssertionViolations(allocator: std.mem.Allocator)! {
    let empty_params: [0]u32 = undefined;
    let b1 = HandlerBuilder.init(allocator, empty_params[0..0])?;
    const h1 = b1.createCatchHandler()?;
    const inner = b1.createVariable(h1)?;
    b1.switchTo(h1.block());
    * = b1.readVariable(inner);
    std.testing.expect(b1.saw_inner_var_violation)?;

    let b2 = HandlerBuilder.init(allocator, empty_params[0..0])?;
    const h2 = b2.createCatchHandler()?;
    b2.seal(h2.block());
    * = b2.createBlock(h2)?;
    std.testing.expect(b2.saw_sealed_handler_violation)?;
}
