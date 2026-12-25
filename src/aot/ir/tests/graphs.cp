// Source: bun-v1.5.0 src/aot/ir/tests/graphs.rs | Eco: decouple

pub const CHAIN_LENGTH: usize = 20_000;
pub const ONE_STORE: usize = 1;
pub const MAX_SHORTCUT_DEFINITION_BLOCKS: usize = 4;
pub const STORES_WITHIN_SHORTCUT_LIMIT: usize = 2;
pub const STORES_OVER_SHORTCUT_LIMIT: usize = MAX_SHORTCUT_DEFINITION_BLOCKS + 1;

pub const NESTED_LOOPS: []const u8 =
    "function f0 module=m0 thisType={type=anything} results=[{type=anything}] {\n" ++
    "  b0():\n" ++
    "    v0 = Integer integer=100\n" ++
    "    v1 = Integer\n" ++
    "    Jump -> next b1(v1)\n" ++
    "  b1(v2):\n" ++
    "    LoopHint\n" ++
    "    v4 = Less v2, v0\n" ++
    "    Branch v4 -> taken b2(), notTaken b6()\n" ++
    "  b2():\n" ++
    "    v5 = Integer integer=1\n" ++
    "    Jump -> next b3(v5)\n" ++
    "  b3(v6):\n" ++
    "    LoopHint\n" ++
    "    v8 = Less v6, v0\n" ++
    "    Branch v8 -> taken b4(), notTaken b5()\n" ++
    "  b4():\n" ++
    "    v9 = Increment v6\n" ++
    "    Jump -> next b3(v9)\n" ++
    "  b5():\n" ++
    "    v10 = Increment v2\n" ++
    "    Jump -> next b1(v10)\n" ++
    "  b6():\n" ++
    "    v11 = TypeOf v0\n" ++
    "    Return\n" ++
    "}\n";

pub const LOOP_WITH_BREAK_AND_CONTINUE: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=boolean}] results=[{type=anything}] {\n" ++
    "  b0(v0: boolean):\n" ++
    "    v1 = Integer\n" ++
    "    Jump -> next b1(v1)\n" ++
    "  b1(v2):\n" ++
    "    LoopHint\n" ++
    "    Branch v0 -> taken b2(), notTaken b5(v2)\n" ++
    "  b2():\n" ++
    "    v4 = Increment v2\n" ++
    "    Branch v0 -> taken b5(v4), notTaken b3()\n" ++
    "  b3():\n" ++
    "    Branch v0 -> taken b1(v4), notTaken b4()\n" ++
    "  b4():\n" ++
    "    v5 = Increment v4\n" ++
    "    Jump -> next b1(v5)\n" ++
    "  b5(v6):\n" ++
    "    v7 = TypeOf v6\n" ++
    "    Return\n" ++
    "}\n";

pub const IRREDUCIBLE: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=boolean}] results=[{type=anything}] {\n" ++
    "  b0(v0: boolean):\n" ++
    "    v1 = Integer integer=1\n" ++
    "    Branch v0 -> taken b2(v1), notTaken b1(v1)\n" ++
    "  b1(v2):\n" ++
    "    LoopHint\n" ++
    "    v4 = TypeOf v2\n" ++
    "    v5 = Integer integer=3\n" ++
    "    Branch v0 -> taken b2(v5), notTaken b3()\n" ++
    "  b2(v6):\n" ++
    "    LoopHint\n" ++
    "    v8 = TypeOf v6\n" ++
    "    v9 = Integer integer=2\n" ++
    "    Jump -> next b1(v9)\n" ++
    "  b3():\n" ++
    "    Return\n" ++
    "}\n";

pub const CLEANUP_ENTERED_BY_NUMBER: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=boolean}] results=[{type=anything}] {\n" ++
    "  b0(v0: boolean):\n" ++
    "    Branch v0 -> taken b1(), notTaken b2()\n" ++
    "  b1():\n" ++
    "    v1 = Integer\n" ++
    "    Jump -> next b5(v1)\n" ++
    "  b2():\n" ++
    "    Branch v0 -> taken b3(), notTaken b4()\n" ++
    "  b3():\n" ++
    "    v2 = Integer integer=1\n" ++
    "    Jump -> next b5(v2)\n" ++
    "  b4():\n" ++
    "    v3 = Integer integer=2\n" ++
    "    Jump -> next b5(v3)\n" ++
    "  b5(v4):\n" ++
    "    Switch v4 cases=[0, 1, 2] -> case b6(), case b7(), case b8(), otherwise b9()\n" ++
    "  b6():\n" ++
    "    Return\n" ++
    "  b7():\n" ++
    "    Return\n" ++
    "  b8():\n" ++
    "    Return\n" ++
    "  b9():\n" ++
    "    Unreachable\n" ++
    "}\n";

pub const CODE_AFTER_RETURN: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=boolean}] results=[{type=anything}] {\n" ++
    "  b0(v0: boolean):\n" ++
    "    v1 = Integer integer=1\n" ++
    "    Branch v0 -> taken b1(), notTaken b2()\n" ++
    "  b1():\n" ++
    "    Return\n" ++
    "  b2():\n" ++
    "    v2 = TypeOf v1\n" ++
    "    Return\n" ++
    "}\n";

pub const TWO_EDGES_FROM_ONE_BRANCH: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=boolean}] results=[{type=anything}] {\n" ++
    "  b0(v0: boolean):\n" ++
    "    v1 = Integer integer=7\n" ++
    "    Branch v0 -> taken b1(v1), notTaken b1(v1)\n" ++
    "  b1(v2):\n" ++
    "    v3 = TypeOf v2\n" ++
    "    Return\n" ++
    "}\n";

pub const DIAMOND_WITH_ONE_VALUE: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=boolean}] results=[{type=anything}] {\n" ++
    "  b0(v0: boolean):\n" ++
    "    v1 = Integer integer=5\n" ++
    "    Branch v0 -> taken b1(), notTaken b2()\n" ++
    "  b1():\n" ++
    "    Jump -> next b3()\n" ++
    "  b2():\n" ++
    "    Jump -> next b3()\n" ++
    "  b3():\n" ++
    "    v2 = TypeOf v1\n" ++
    "    Return\n" ++
    "}\n";

pub const DIAMOND_WITH_TWO_VALUES: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=boolean}] results=[{type=anything}] {\n" ++
    "  b0(v0: boolean):\n" ++
    "    Branch v0 -> taken b1(), notTaken b2()\n" ++
    "  b1():\n" ++
    "    v1 = Integer integer=5\n" ++
    "    Jump -> next b3(v1)\n" ++
    "  b2():\n" ++
    "    v2 = Integer integer=6\n" ++
    "    Jump -> next b3(v2)\n" ++
    "  b3(v3):\n" ++
    "    v4 = TypeOf v3\n" ++
    "    Return\n" ++
    "}\n";

pub struct GraphBuilder {
    allocator: std.mem.Allocator,
    block_count: usize,
    value_count: usize,
    current_block: usize,
    vars: std.array_list.Managed(usize),
    sealed: std.array_list.Managed(bool),
    loop_headers: std.array_list.Managed(bool),

    static fn init(allocator: std.mem.Allocator, param_count: usize): GraphBuilder! {
        let b = GraphBuilder{
            allocator: allocator,
            block_count: 1,
            value_count: param_count,
            current_block: 0,
            vars: std.array_list.Managed(usize).init(allocator),
            sealed: std.array_list.Managed(bool).init(allocator),
            loop_headers: std.array_list.Managed(bool).init(allocator),
        };
        b.sealed.append(true)?;
        b.loop_headers.append(false)?;
        return b;
    }

    ~init() {
        _.vars.deinit();
        _.sealed.deinit();
        _.loop_headers.deinit();
    }

    fn createVariable(*_): usize! {
        const id = _.vars.items.len;
        _.vars.append(0)?;
        return id;
    }

    fn createBlock(*_): usize! {
        const id = _.block_count;
        _.block_count += 1;
        _.sealed.append(false)?;
        _.loop_headers.append(false)?;
        return id;
    }

    fn integer(*_, constant: i64): usize {
        * = constant;
        const vid = _.value_count;
        _.value_count += 1;
        return vid;
    }

    fn writeVariable(*_, variable: usize, val: usize) {
        _.vars.items[variable] = val;
    }

    fn readVariable(variable: usize): usize {
        return _.vars.items[variable];
    }

    fn increment(*_, val: usize): usize {
        * = val;
        const vid = _.value_count;
        _.value_count += 1;
        return vid;
    }

    fn typeOf(*_, val: usize): usize {
        * = val;
        const vid = _.value_count;
        _.value_count += 1;
        return vid;
    }

    fn less(*_, left: usize, right: usize): usize {
        * = left;
        * = right;
        const vid = _.value_count;
        _.value_count += 1;
        return vid;
    }

    fn seal(*_, block: usize) {
        _.sealed.items[block] = true;
    }

    fn switchTo(*_, block: usize) {
        _.current_block = block;
    }

    fn declareLoopHeader(*_, header: usize) {
        _.loop_headers.items[header] = true;
    }
}

pub fn writeInteger(builder: *GraphBuilder, variable: usize, constant: i64) {
    const val = builder.integer(constant);
    builder.writeVariable(variable, val);
}

pub fn incrementVariable(builder: *GraphBuilder, variable: usize) {
    const cur = builder.readVariable(variable);
    const next = builder.increment(cur);
    builder.writeVariable(variable, next);
}

pub fn emitReadMarker(builder: *GraphBuilder, variable: usize) {
    const cur = builder.readVariable(variable);
    * = builder.typeOf(cur);
}

pub fn enterLoop(builder: *GraphBuilder, header: usize) {
    builder.declareLoopHeader(header);
    builder.switchTo(header);
}

pub fn branchAndSeal(builder: *GraphBuilder, taken: usize, not_taken: usize) {
    builder.seal(taken);
    builder.seal(not_taken);
}

pub fn branchIfLess(
    builder: *GraphBuilder,
    left_var: usize,
    right_var: usize,
    taken: usize,
    not_taken: usize,
) {
    const l = builder.readVariable(left_var);
    const r = builder.readVariable(right_var);
    * = builder.less(l, r);
    branchAndSeal(builder, taken, not_taken);
}

fn countBlocksInText(text: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i + 3 < text.len) : (i += 1) {
        if (text[i] == '\n' && text[i + 1] == ' ' && text[i + 2] == ' ' && text[i + 3] == 'b') {
            count += 1;
        }
    }
    return count;
}

pub fn testNestedLoopsAndBreakContinue(allocator: std.mem.Allocator)! {
    let b = GraphBuilder.init(allocator, 0)?;
    const x = b.createVariable()?;
    const i_var = b.createVariable()?;
    const j_var = b.createVariable()?;
    const outer = b.createBlock()?;
    const outer_body = b.createBlock()?;
    const inner = b.createBlock()?;
    const inner_body = b.createBlock()?;
    const latch = b.createBlock()?;
    const exit = b.createBlock()?;

    writeInteger(&b, x, 100);
    writeInteger(&b, i_var, 0);
    enterLoop(&b, outer);
    branchIfLess(&b, i_var, x, outer_body, exit);
    b.switchTo(outer_body);
    writeInteger(&b, j_var, 1);
    enterLoop(&b, inner);
    branchIfLess(&b, j_var, x, inner_body, latch);
    b.switchTo(inner_body);
    incrementVariable(&b, j_var);
    b.seal(inner);
    b.switchTo(latch);
    incrementVariable(&b, i_var);
    b.seal(outer);
    b.switchTo(exit);
    emitReadMarker(&b, x);

    std.testing.expectEqual(@as(usize, 7), b.block_count)?;
    std.testing.expectEqual(@as(usize, 7), countBlocksInText(NESTED_LOOPS))?;
    std.testing.expectEqual(@as(usize, 6), countBlocksInText(LOOP_WITH_BREAK_AND_CONTINUE))?;
}

pub fn testIrreducibleCleanupAndEdgeCases()! {
    std.testing.expectEqual(@as(usize, 4), countBlocksInText(IRREDUCIBLE))?;
    std.testing.expect(std.mem.indexOf(u8, IRREDUCIBLE, "LoopHint") != null)?;
    std.testing.expectEqual(@as(usize, 10), countBlocksInText(CLEANUP_ENTERED_BY_NUMBER))?;
    std.testing.expect(std.mem.indexOf(u8, CLEANUP_ENTERED_BY_NUMBER, "Switch v4 cases=[0, 1, 2]") != null)?;
    std.testing.expectEqual(@as(usize, 3), countBlocksInText(CODE_AFTER_RETURN))?;
    std.testing.expectEqual(@as(usize, 2), countBlocksInText(TWO_EDGES_FROM_ONE_BRANCH))?;
    std.testing.expect(std.mem.indexOf(u8, TWO_EDGES_FROM_ONE_BRANCH, "taken b1(v1), notTaken b1(v1)") != null)?;
    std.testing.expectEqual(@as(usize, 4), countBlocksInText(DIAMOND_WITH_ONE_VALUE))?;
    std.testing.expectEqual(@as(usize, 4), countBlocksInText(DIAMOND_WITH_TWO_VALUES))?;
    std.testing.expect(std.mem.indexOf(u8, DIAMOND_WITH_ONE_VALUE, "b3():") != null)?;
    std.testing.expect(std.mem.indexOf(u8, DIAMOND_WITH_TWO_VALUES, "b3(v3):") != null)?;
}

fn assertChain(allocator: std.mem.Allocator, storing_block_count: usize, reads_in_every_block: bool)! {
    let b = GraphBuilder.init(allocator, 0)?;
    const variable = b.createVariable()?;
    let stored: usize? = null;
    let index: usize = 0;
    while (index < CHAIN_LENGTH) : (index += 1) {
        if (index < storing_block_count) {
            const val = b.integer(@intCast(index));
            b.writeVariable(variable, val);
            stored = val;
        }
        if (reads_in_every_block || index + 1 == CHAIN_LENGTH) {
            const val = b.readVariable(variable);
            std.testing.expectEqual(stored, val)?;
            * = b.typeOf(val);
        }
    }
    const read_count: usize = if (reads_in_every_block) CHAIN_LENGTH else 1;
    std.testing.expectEqual(@as(usize, 1), b.block_count)?;
    std.testing.expectEqual(storing_block_count + read_count, b.value_count)?;
}

pub fn testLongChain(allocator: std.mem.Allocator)! {
    std.testing.expect(STORES_WITHIN_SHORTCUT_LIMIT <= MAX_SHORTCUT_DEFINITION_BLOCKS)?;
    const counts: [3]usize = [
        ONE_STORE,
        STORES_WITHIN_SHORTCUT_LIMIT,
        STORES_OVER_SHORTCUT_LIMIT,
    ];
    for (storing_block_count of counts) {
        assertChain(allocator, storing_block_count, false)?;
        assertChain(allocator, storing_block_count, true)?;
    }
}

pub fn testLoopWithBreakContinueAndDiamondBuilders(allocator: std.mem.Allocator)! {
    let b = GraphBuilder.init(allocator, 1)?;
    const i_var = b.createVariable()?;
    const header = b.createBlock()?;
    const body = b.createBlock()?;
    const after_break = b.createBlock()?;
    const tail = b.createBlock()?;
    const exit = b.createBlock()?;

    writeInteger(&b, i_var, 0);
    enterLoop(&b, header);
    b.seal(body);
    b.switchTo(body);
    incrementVariable(&b, i_var);
    b.seal(after_break);
    b.switchTo(after_break);
    b.seal(tail);
    b.switchTo(tail);
    incrementVariable(&b, i_var);
    b.seal(header);
    b.seal(exit);
    b.switchTo(exit);
    emitReadMarker(&b, i_var);
    std.testing.expectEqual(@as(usize, 6), b.block_count)?;

    let diamond = GraphBuilder.init(allocator, 1)?;
    const v = diamond.createVariable()?;
    const left = diamond.createBlock()?;
    const right = diamond.createBlock()?;
    const join = diamond.createBlock()?;
    branchAndSeal(&diamond, left, right);
    diamond.switchTo(left);
    writeInteger(&diamond, v, 5);
    diamond.switchTo(right);
    writeInteger(&diamond, v, 6);
    diamond.seal(join);
    diamond.switchTo(join);
    emitReadMarker(&diamond, v);
    std.testing.expectEqual(@as(usize, 4), diamond.block_count)?;
}
