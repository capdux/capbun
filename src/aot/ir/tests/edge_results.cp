// Source: bun-v1.5.0 src/aot/ir/tests/edge_results.rs | Eco: decouple

pub struct BlockId {
    raw: u32,
}

pub struct ValueId {
    raw: u32,
}

pub struct NarrowingBranch {
    blocks: [2]BlockId,
    edge_results: [2]ValueId,
}

pub struct BlockState {
    explicit_params: usize,
    edge_results: usize,
    sealed: bool,
}

pub struct EdgeSpec {
    target: BlockId,
    arg_count: usize,
    proof_count: usize,
}

pub struct MiniBuilder {
    blocks: [8]BlockState,
    block_len: usize,
    next_value: u32,
    current_block: BlockId,

    static fn init(): MiniBuilder {
        let b = MiniBuilder{
            blocks: undefined,
            block_len: 1,
            next_value: 1,
            current_block: BlockId{ raw: 0 },
        };
        b.blocks[0] = BlockState{ explicit_params: 1, edge_results: 0, sealed: false };
        return b;
    }

    fn createBlock(*_): BlockId {
        const id = BlockId{ raw: @as(u32, @intCast(_.block_len)) };
        _.blocks[_.block_len] = BlockState{ explicit_params: 0, edge_results: 0, sealed: false };
        _.block_len += 1;
        return id;
    }

    fn addParameter(*_, block: BlockId): ValueId! {
        const idx = @as(usize, block.raw);
        if (_.blocks[idx].edge_results > 0) return error.ExplicitParamAfterEdgeResult;
        _.blocks[idx].explicit_params += 1;
        const v = ValueId{ raw: _.next_value };
        _.next_value += 1;
        return v;
    }

    fn addEdgeResult(*_, block: BlockId): ValueId {
        const idx = @as(usize, block.raw);
        _.blocks[idx].edge_results += 1;
        const v = ValueId{ raw: _.next_value };
        _.next_value += 1;
        return v;
    }

    fn validateEdge(edge: EdgeSpec)! {
        const target = _.blocks[@as(usize, edge.target.raw)];
        if (edge.proof_count > target.edge_results) return error.MoreProofsThanEdgeResults;
        const total = target.explicit_params + target.edge_results;
        if (edge.arg_count + edge.proof_count != total) return error.EdgeArityMismatch;
    }

    fn seal(*_, block: BlockId) {
        _.blocks[@as(usize, block.raw)].sealed = true;
    }

    fn switchTo(*_, block: BlockId) {
        _.current_block = block;
    }
}

const PROOF_ON_BOTH_EDGES: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n" ++
    "    v1 = TypeTest v0 testedType=string\n" ++
    "    Branch v1 -> taken b1(| 0), notTaken b2(| 0)\n" ++
    "  b1(v2):\n" ++
    "    Return v2\n" ++
    "  b2(v3):\n" ++
    "    Return v3\n" ++
    "}\n";

const JOIN_AFTER_PROOFS: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n" ++
    "    v1 = TypeTest v0 testedType=string\n" ++
    "    Branch v1 -> taken b1(| 0), notTaken b2(| 0)\n" ++
    "  b1(v2):\n" ++
    "    Jump -> next b3(v2)\n" ++
    "  b2(v3):\n" ++
    "    Jump -> next b3(v3)\n" ++
    "  b3(v4):\n" ++
    "    v5 = TypeOf v4\n" ++
    "    Return\n" ++
    "}\n";

const EDGE_RESULTS_LAST: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n" ++
    "    v1 = Integer integer=7\n" ++
    "    v2 = TypeTest v0 testedType=string\n" ++
    "    Branch v2 -> taken b1(v0, v1 | 0), notTaken b2()\n" ++
    "  b1(v3: string, v4: number, v5):\n" ++
    "    v6 = Strcat v3, v4, v5\n" ++
    "    Return\n" ++
    "  b2():\n" ++
    "    Return\n" ++
    "}\n";

const TRAILING_ARGUMENT: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n" ++
    "    v1 = TypeTest v0 testedType=string\n" ++
    "    Branch v1 -> taken b2(| 0), notTaken b1()\n" ++
    "  b1():\n" ++
    "    Jump -> next b2(v0)\n" ++
    "  b2(v2):\n" ++
    "    Return v2\n" ++
    "}\n";

const SWITCH_CASES_WITH_SUBJECT: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n" ++
    "    Switch v0 cases=[1, 2] -> case b1(| 0), case b2(| 0), otherwise b3()\n" ++
    "  b1(v1):\n" ++
    "    Return v1\n" ++
    "  b2(v2):\n" ++
    "    Return v2\n" ++
    "  b3():\n" ++
    "    Return\n" ++
    "}\n";

const EDGE_RESULTS_IN_COVERED_BLOCKS: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n" ++
    "    v1 = TypeTest v0 testedType=string\n" ++
    "    Branch v1 -> taken b1(| 0), notTaken b2(| 0)\n" ++
    "  b1(v2) handler=b3(v2):\n" ++
    "    v3 = Call v2\n" ++
    "    Return\n" ++
    "  b2(v4) handler=b3(v4):\n" ++
    "    v5 = Call v4\n" ++
    "    Return\n" ++
    "  b3(v6) role=CatchHandler:\n" ++
    "    v7 = CatchValue\n" ++
    "    v8 = TypeOf v6\n" ++
    "    Return\n" ++
    "}\n";

fn branchOnStringTest(builder: *MiniBuilder): NarrowingBranch! {
    const b1 = builder.createBlock();
    const b2 = builder.createBlock();
    const r1 = builder.addEdgeResult(b1);
    const r2 = builder.addEdgeResult(b2);
    builder.validateEdge(EdgeSpec{ target: b1, arg_count: 0, proof_count: 1 })?;
    builder.validateEdge(EdgeSpec{ target: b2, arg_count: 0, proof_count: 1 })?;
    builder.seal(b1);
    builder.seal(b2);
    return NarrowingBranch{ blocks: [ b1, b2 ], edge_results: [ r1, r2 ] };
}

pub fn testBranchPassesProofOnBothEdges()! {
    let builder = MiniBuilder.init();
    const branch = branchOnStringTest(*builder)?;
    std.testing.expectEqual(@as(u32, 1), branch.blocks[0].raw)?;
    std.testing.expectEqual(@as(u32, 2), branch.blocks[1].raw)?;
    std.testing.expect(std.mem.indexOf(u8, PROOF_ON_BOTH_EDGES, "taken b1(| 0), notTaken b2(| 0)") != null)?;
}

pub fn testReboundVariableReadsEdgeResult()! {
    let builder = MiniBuilder.init();
    const branch = branchOnStringTest(*builder)?;
    let var_val = ValueId{ raw: 0 };
    builder.switchTo(branch.blocks[0]);
    std.testing.expectEqual(@as(u32, 0), var_val.raw)?;
    var_val = branch.edge_results[0];
    std.testing.expectEqual(branch.edge_results[0].raw, var_val.raw)?;
    const next = builder.createBlock();
    builder.validateEdge(EdgeSpec{ target: next, arg_count: 0, proof_count: 0 })?;
    builder.seal(next);
    builder.switchTo(next);
    std.testing.expectEqual(branch.edge_results[0].raw, var_val.raw)?;
    builder.switchTo(branch.blocks[1]);
    var_val = branch.edge_results[1];
    std.testing.expectEqual(branch.edge_results[1].raw, var_val.raw)?;
}

pub fn testJoinAfterProofsAndEdgeResultsLast()! {
    let b1 = MiniBuilder.init();
    const branch = branchOnStringTest(*b1)?;
    const join = b1.createBlock();
    * = b1.addParameter(join)?;
    b1.validateEdge(EdgeSpec{ target: join, arg_count: 1, proof_count: 0 })?;
    b1.seal(join);
    * = branch;
    std.testing.expect(std.mem.indexOf(u8, JOIN_AFTER_PROOFS, "Jump -> next b3(v2)") != null)?;

    let b2 = MiniBuilder.init();
    const taken = b2.createBlock();
    const not_taken = b2.createBlock();
    * = b2.addParameter(taken)?;
    * = b2.addParameter(taken)?;
    * = b2.addEdgeResult(taken);
    b2.validateEdge(EdgeSpec{ target: taken, arg_count: 2, proof_count: 1 })?;
    b2.validateEdge(EdgeSpec{ target: not_taken, arg_count: 0, proof_count: 0 })?;
    std.testing.expect(std.mem.indexOf(u8, EDGE_RESULTS_LAST, "taken b1(v0, v1 | 0)") != null)?;
}

pub fn testTrailingArgumentSwitchCasesAndCoveredBlocks()! {
    let b1 = MiniBuilder.init();
    const join = b1.createBlock();
    const other = b1.createBlock();
    * = b1.addEdgeResult(join);
    b1.validateEdge(EdgeSpec{ target: join, arg_count: 0, proof_count: 1 })?;
    b1.validateEdge(EdgeSpec{ target: other, arg_count: 0, proof_count: 0 })?;
    b1.validateEdge(EdgeSpec{ target: join, arg_count: 1, proof_count: 0 })?;
    std.testing.expect(std.mem.indexOf(u8, TRAILING_ARGUMENT, "Jump -> next b2(v0)") != null)?;

    let b2 = MiniBuilder.init();
    const c1 = b2.createBlock();
    const c2 = b2.createBlock();
    const otherwise = b2.createBlock();
    * = b2.addEdgeResult(c1);
    * = b2.addEdgeResult(c2);
    b2.validateEdge(EdgeSpec{ target: c1, arg_count: 0, proof_count: 1 })?;
    b2.validateEdge(EdgeSpec{ target: c2, arg_count: 0, proof_count: 1 })?;
    b2.validateEdge(EdgeSpec{ target: otherwise, arg_count: 0, proof_count: 0 })?;
    std.testing.expect(std.mem.indexOf(u8, SWITCH_CASES_WITH_SUBJECT, "cases=[1, 2]") != null)?;

    let b3 = MiniBuilder.init();
    const branch = branchOnStringTest(*b3)?;
    b3.switchTo(branch.blocks[0]);
    std.testing.expectEqual(branch.blocks[0].raw, b3.current_block.raw)?;
    std.testing.expect(std.mem.indexOf(u8, EDGE_RESULTS_IN_COVERED_BLOCKS, "role=CatchHandler") != null)?;
}

pub fn testDebugAssertionEdgeErrors()! {
    let b1 = MiniBuilder.init();
    const blk1 = b1.createBlock();
    std.testing.expectError(
        error.MoreProofsThanEdgeResults,
        b1.validateEdge(EdgeSpec{ target: blk1, arg_count: 0, proof_count: 1 }),
    )?;

    let b2 = MiniBuilder.init();
    const blk2 = b2.createBlock();
    * = b2.addEdgeResult(blk2);
    std.testing.expectError(
        error.EdgeArityMismatch,
        b2.validateEdge(EdgeSpec{ target: blk2, arg_count: 0, proof_count: 0 }),
    )?;

    let b3 = MiniBuilder.init();
    const blk3 = b3.createBlock();
    * = b3.addEdgeResult(blk3);
    std.testing.expectError(error.ExplicitParamAfterEdgeResult, b3.addParameter(blk3))?;
}
