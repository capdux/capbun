// Source: bun-v1.5.0 src/aot/ir/body_decode.rs | Eco: standalone

import body_mod from "./body.cp";
import body_walk from "./body_walk.cp";
import gen from "./generated.cp";
import ids from "./ids.cp";
import references from "./references.cp";
import types from "./types.cp";

pub const BlockView = body_mod.BlockView;
pub const StreamError = body_mod.StreamError;
pub const TargetView = body_mod.TargetView;
pub const TerminatorView = body_mod.TerminatorView;
pub const ValueView = body_mod.ValueView;
pub const Body = body_mod.Body;
pub const FieldWord = body_mod.FieldWord;
pub const WELL_FORMED = body_mod.WELL_FORMED;

pub const BlockHead = gen.BlockHead;
pub const BlockRole = gen.BlockRole;
pub const InternalErrorKind = gen.InternalErrorKind;
pub const Opcode = gen.Opcode;
pub const ParameterHead = gen.ParameterHead;
pub const STANDS_IN_TAIL_POSITION = gen.STANDS_IN_TAIL_POSITION;
pub const TargetHead = gen.TargetHead;
pub const TerminatorHead = gen.TerminatorHead;
pub const TerminatorKind = gen.TerminatorKind;
pub const ValueHead = gen.ValueHead;
pub const WRITTEN_POSITION_FOLLOWS = gen.WRITTEN_POSITION_FOLLOWS;
pub const WRITTEN_POSITION_IS_FOR_CALLERS = gen.WRITTEN_POSITION_IS_FOR_CALLERS;
pub const ABSENT_WORD = ids.ABSENT_WORD;
pub const BlockId = ids.BlockId;
pub const PropertyKeyId = ids.PropertyKeyId;
pub const TypeId = ids.TypeId;
pub const ValueId = ids.ValueId;
pub const ReferenceKind = references.ReferenceKind;
pub const TypeTable = types.TypeTable;

pub struct BlockDecodePair {
    block: BlockView,
    rest: []const u32,
}

pub union(enum) ReadBlockResult {
    Ok: BlockDecodePair,
    Err: StreamError,
}

pub struct ValueDecodePair {
    value: ValueView,
    rest: []const u32,
}

pub union(enum) ReadValueResult {
    Ok: ValueDecodePair,
    Err: InternalErrorKind,
}

pub struct TerminatorDecodePair {
    terminator: TerminatorView,
    rest: []const u32,
}

pub union(enum) ReadTerminatorResult {
    Ok: TerminatorDecodePair,
    Err: InternalErrorKind,
}

pub struct TargetDecodePair {
    target: TargetView,
    rest: []const u32,
}

pub union(enum) ReadTargetResult {
    Ok: TargetDecodePair,
    Err: InternalErrorKind,
}

pub struct SliceSplit {
    left: []const u32,
    right: []const u32,
}

fn splitAtChecked(words: []const u32, length: usize): SliceSplit? {
    if (length > words.len) return null;
    return SliceSplit{
        left: words[0..length],
        right: words[length..],
    };
}

fn consumedWords(words: []const u32, unread: []const u32): []const u32 {
    return words[0..(words.len - unread.len)];
}

pub fn valueIdRangeEnd(first: u32, count: u32): u32? {
    const result = @addWithOverflow(first, count);
    if (result[1] != 0) return null;
    const end = result[0];
    if (end == ABSENT_WORD) return null;
    return end;
}

fn streamFail(kind: InternalErrorKind, id: BlockId, value: ValueId?): StreamError {
    return StreamError{
        kind: kind,
        block: id,
        value: value,
    };
}

fn noopFieldVisitor(field: FieldWord, at: usize) {
    * = field;
    * = at;
}

pub fn readBlock(words: []const u32, id: BlockId, first_parameter: u32): ReadBlockResult {
    const out_of_bounds = streamFail(.ListOutOfBounds, id, null);
    const head_split = splitAtChecked(words, BlockHead.WORDS);
    if (head_split == null) return ReadBlockResult{ Err: out_of_bounds };
    const hs = head_split.?;
    const head_opt = BlockHead.fromWords(hs.left);
    if (head_opt == null) return ReadBlockResult{ Err: streamFail(.UnknownEnumerator, id, null) };
    const head = head_opt.?;
    const param_split = splitAtChecked(hs.right, @as(usize, head.parameter_count));
    if (param_split == null) return ReadBlockResult{ Err: out_of_bounds };
    const ps = param_split.?;
    const parameter_types = ps.left;
    const after_params = ps.right;

    const first_value_opt = valueIdRangeEnd(first_parameter, head.parameter_count);
    if (first_value_opt == null) return ReadBlockResult{ Err: out_of_bounds };
    const first_value = first_value_opt.?;
    const end_opt = valueIdRangeEnd(first_value, head.value_count);
    if (end_opt == null) return ReadBlockResult{ Err: out_of_bounds };
    const end = end_opt.?;

    let values_and_rest: []const u32 = after_params;
    if (head.has_handler) {
        switch (readTarget(after_params)) {
            .Ok pair => {
                values_and_rest = pair.rest;
            },
            .Err kind => return ReadBlockResult{ Err: streamFail(kind, id, null) },
        }
    }
    const handler = consumedWords(after_params, values_and_rest);

    let rest: []const u32 = values_and_rest;
    let cur: u32 = first_value;
    while (cur < end) : (cur += 1) {
        const value_id = ValueId.fromWord(cur);
        switch (readValue(rest, value_id)) {
            .Ok pair => {
                rest = pair.rest;
            },
            .Err kind => return ReadBlockResult{ Err: streamFail(kind, id, value_id) },
        }
    }
    const values = consumedWords(values_and_rest, rest);

    const next_block = switch (readTerminator(rest)) {
        .Ok pair => pair.rest,
        .Err kind => return ReadBlockResult{ Err: streamFail(kind, id, null) },
    };
    const block = BlockView{
        id: id,
        first_parameter: ValueId.fromWord(first_parameter),
        role: head.role,
        frequency: head.frequency,
        subject: head.subject,
        parameter_types: parameter_types,
        handler: handler,
        value_count: head.value_count,
        values: values,
        terminator: consumedWords(rest, next_block),
    };
    return ReadBlockResult{
        Ok: BlockDecodePair{ block: block, rest: next_block },
    };
}

pub fn readValue(words: []const u32, id: ValueId): ReadValueResult {
    const head_split = splitAtChecked(words, ValueHead.WORDS);
    if (head_split == null) return ReadValueResult{ Err: .ListOutOfBounds };
    const hs = head_split.?;
    const head_opt = ValueHead.fromWords(hs.left);
    if (head_opt == null) return ReadValueResult{ Err: .IdOutOfRange };
    const head = head_opt.?;
    const marks = WRITTEN_POSITION_FOLLOWS | STANDS_IN_TAIL_POSITION | WRITTEN_POSITION_IS_FOR_CALLERS;
    const opcode_opt = Opcode.fromWire(head.opcode & ~marks);
    if (opcode_opt == null) return ReadValueResult{ Err: .UnknownEnumerator };
    const opcode = opcode_opt.?;
    const length_opt = gen.visitValueFields(opcode, hs.right, 0, noopFieldVisitor);
    if (length_opt == null) return ReadValueResult{ Err: .ListOutOfBounds };
    const field_split = splitAtChecked(hs.right, length_opt.?);
    if (field_split == null) return ReadValueResult{ Err: .ListOutOfBounds };
    const fs = field_split.?;
    const written_length: usize = if ((head.opcode & WRITTEN_POSITION_FOLLOWS) != 0) 1 else 0;
    const pos_split = splitAtChecked(fs.right, written_length);
    if (pos_split == null) return ReadValueResult{ Err: .ListOutOfBounds };
    const ps = pos_split.?;
    const second_pos: u32? = if (ps.left.len > 0) ps.left[0] else null;
    const value = ValueView{
        id: id,
        opcode: opcode,
        position: head.position,
        second_position: second_pos,
        fields: fs.left,
    };
    return ReadValueResult{
        Ok: ValueDecodePair{ value: value, rest: ps.right },
    };
}

pub fn readTerminator(words: []const u32): ReadTerminatorResult {
    const head_split = splitAtChecked(words, TerminatorHead.WORDS);
    if (head_split == null) return ReadTerminatorResult{ Err: .ListOutOfBounds };
    const hs = head_split.?;
    const head_opt = TerminatorHead.fromWords(hs.left);
    if (head_opt == null) return ReadTerminatorResult{ Err: .IdOutOfRange };
    const head = head_opt.?;
    const kind_opt = TerminatorKind.fromWire(head.kind);
    if (kind_opt == null) return ReadTerminatorResult{ Err: .UnknownEnumerator };
    const kind = kind_opt.?;
    const length_opt = gen.visitTerminatorFields(kind, hs.right, 0, noopFieldVisitor);
    if (length_opt == null) return ReadTerminatorResult{ Err: .ListOutOfBounds };
    const field_split = splitAtChecked(hs.right, length_opt.?);
    if (field_split == null) return ReadTerminatorResult{ Err: .ListOutOfBounds };
    const fs = field_split.?;
    let rest: []const u32 = fs.right;
    let idx: u32 = 0;
    while (idx < head.target_count) : (idx += 1) {
        switch (readTarget(rest)) {
            .Ok pair => {
                rest = pair.rest;
            },
            .Err k => return ReadTerminatorResult{ Err: k },
        }
    }
    const terminator = TerminatorView{
        kind: kind,
        position: head.position,
        fields: fs.left,
        target_count: head.target_count,
        targets: consumedWords(fs.right, rest),
    };
    return ReadTerminatorResult{
        Ok: TerminatorDecodePair{ terminator: terminator, rest: rest },
    };
}

pub fn readTarget(words: []const u32): ReadTargetResult {
    const head_split = splitAtChecked(words, TargetHead.WORDS);
    if (head_split == null) return ReadTargetResult{ Err: .ListOutOfBounds };
    const hs = head_split.?;
    const head_opt = TargetHead.fromWords(hs.left);
    if (head_opt == null) return ReadTargetResult{ Err: .IdOutOfRange };
    const head = head_opt.?;
    const arg_split = splitAtChecked(hs.right, @as(usize, head.argument_count));
    if (arg_split == null) return ReadTargetResult{ Err: .ListOutOfBounds };
    const as_pair = arg_split.?;
    const proof_split = splitAtChecked(as_pair.right, @as(usize, head.proof_count));
    if (proof_split == null) return ReadTargetResult{ Err: .ListOutOfBounds };
    const ps_pair = proof_split.?;
    for (arg of as_pair.left) {
        if (arg == ABSENT_WORD) return ReadTargetResult{ Err: .IdOutOfRange };
    }
    const target = TargetView{
        block: head.block,
        arguments: as_pair.left,
        proofs: ps_pair.left,
    };
    return ReadTargetResult{
        Ok: TargetDecodePair{ target: target, rest: ps_pair.right },
    };
}

pub struct RecordedVisit {
    field: FieldWord,
    at: usize,

    fn eql(other: RecordedVisit): bool {
        return _.field.eql(other.field) && _.at == other.at;
    }
}

pub struct TestStream {
    words: std.array_list.Managed(u32),
    expected_visits: std.array_list.Managed(RecordedVisit),

    static fn init(allocator: std.mem.Allocator): TestStream {
        return TestStream{
            words: std.array_list.Managed(u32).init(allocator),
            expected_visits: std.array_list.Managed(RecordedVisit).init(allocator),
        };
    }

    ~init() {
        _.expected_visits.deinit();
        _.words.deinit();
    }

    fn expectVisit(*_, field: FieldWord, offset: usize)! {
        _.expected_visits.append(RecordedVisit{
            field: field,
            at: _.words.items.len + offset,
        })?;
    }

    fn pushVisited(*_, field: FieldWord, word: u32)! {
        _.expectVisit(field, 0)?;
        _.words.append(word)?;
    }

    fn pushBlockHead(*_, allocator: std.mem.Allocator, head: BlockHead)! {
        let head_words = std.array_list.Managed(u32).init(allocator);
        defer head_words.deinit();
        head.appendTo(&head_words)?;
        if (head.subject != null) {
            let without_subject = head;
            without_subject.subject = null;
            let other_words = std.array_list.Managed(u32).init(allocator);
            defer other_words.deinit();
            without_subject.appendTo(&other_words)?;
            const offset = changedWordIndex(head_words.items, other_words.items);
            _.expectVisit(.Operand, offset)?;
        }
        _.words.appendSlice(head_words.items)?;
    }

    fn pushParameter(*_, ty: TypeId?)! {
        if (ty != null) {
            _.expectVisit(FieldWord{ Reference: .Type }, 0)?;
        }
        const ph = ParameterHead{ ty: ty };
        ph.appendTo(&_.words)?;
    }

    fn pushTarget(*_, block: u32, arguments: []const u32, proofs: []const u32)! {
        const head = TargetHead{
            block: BlockId.fromWord(block),
            argument_count: @intCast(arguments.len),
            proof_count: @intCast(proofs.len),
        };
        head.appendTo(&_.words)?;
        for (argument of arguments) {
            _.pushVisited(.Operand, argument)?;
        }
        _.words.appendSlice(proofs)?;
    }

    fn pushValueHead(*_, opcode: Opcode)! {
        const head = ValueHead{
            opcode: opcode.toWire(),
            position: null,
        };
        head.appendTo(&_.words)?;
    }

    fn pushTerminatorHead(*_, kind: TerminatorKind, target_count: u32)! {
        const head = TerminatorHead{
            kind: kind.toWire(),
            position: null,
            target_count: target_count,
        };
        head.appendTo(&_.words)?;
    }
}

pub fn changedWordIndex(before: []const u32, after: []const u32): usize {
    std.debug.assert(before.len == after.len);
    let found: usize? = null;
    let at: usize = 0;
    while (at < before.len) : (at += 1) {
        if (before[at] != after[at]) {
            std.debug.assert(found == null);
            found = at;
        }
    }
    return found ?? @panic("a word differs");
}

pub fn visitsOf(allocator: std.mem.Allocator, words: []const u32, block_count: u32): (std.array_list.Managed(RecordedVisit))! {
    const Collector = struct {
        list: std.array_list.Managed(RecordedVisit),
        fn onField(st: *@This(), field: FieldWord, at: usize) {
            st.list.append(RecordedVisit{ field: field, at: at }) catch @panic("oom");
        }
    };
    let collector = Collector{ list: std.array_list.Managed(RecordedVisit).init(allocator) };
    body_walk.walkBody(words, block_count, &collector, Collector.onField);
    return move collector.list;
}

fn targetHead(block: u32, argument_count: u32, proof_count: u32): TargetHead {
    return TargetHead{
        block: BlockId.fromWord(block),
        argument_count: argument_count,
        proof_count: proof_count,
    };
}

fn valueWords(allocator: std.mem.Allocator, opcode: u32, fields: []const u32): (std.array_list.Managed(u32))! {
    let words = std.array_list.Managed(u32).init(allocator);
    errdefer words.deinit();
    const head = ValueHead{ opcode: opcode, position: null };
    head.appendTo(&words)?;
    words.appendSlice(fields)?;
    return move words;
}

fn terminatorWords(allocator: std.mem.Allocator, kind: u32, fields: []const u32, target_count: u32): (std.array_list.Managed(u32))! {
    let words = std.array_list.Managed(u32).init(allocator);
    errdefer words.deinit();
    const head = TerminatorHead{ kind: kind, position: null, target_count: target_count };
    head.appendTo(&words)?;
    words.appendSlice(fields)?;
    return move words;
}

fn targetWords(allocator: std.mem.Allocator, head: TargetHead, arguments_and_proofs: []const u32): (std.array_list.Managed(u32))! {
    let words = std.array_list.Managed(u32).init(allocator);
    errdefer words.deinit();
    head.appendTo(&words)?;
    words.appendSlice(arguments_and_proofs)?;
    return move words;
}

const EMPTY_U32: [0]u32 = undefined;

fn emptyBlock(allocator: std.mem.Allocator, head: BlockHead): (std.array_list.Managed(u32))! {
    let words = std.array_list.Managed(u32).init(allocator);
    errdefer words.deinit();
    head.appendTo(&words)?;
    let term = terminatorWords(allocator, TerminatorKind.Unreachable.toWire(), EMPTY_U32[0..0], 0)?;
    defer term.deinit();
    words.appendSlice(term.items)?;
    return move words;
}

fn blockWithValue(allocator: std.mem.Allocator, opcode: u32, fields: []const u32): (std.array_list.Managed(u32))! {
    let words = std.array_list.Managed(u32).init(allocator);
    errdefer words.deinit();
    let head = BlockHead.default();
    head.value_count = 1;
    head.appendTo(&words)?;
    let val = valueWords(allocator, opcode, fields)?;
    defer val.deinit();
    words.appendSlice(val.items)?;
    let term = terminatorWords(allocator, TerminatorKind.Unreachable.toWire(), EMPTY_U32[0..0], 0)?;
    defer term.deinit();
    words.appendSlice(term.items)?;
    return move words;
}

fn blockWithTerminator(allocator: std.mem.Allocator, kind: u32, fields: []const u32, target_count: u32): (std.array_list.Managed(u32))! {
    let words = std.array_list.Managed(u32).init(allocator);
    errdefer words.deinit();
    BlockHead.default().appendTo(&words)?;
    let term = terminatorWords(allocator, kind, fields, target_count)?;
    defer term.deinit();
    words.appendSlice(term.items)?;
    return move words;
}

fn blockWithJump(allocator: std.mem.Allocator, target: TargetHead, arguments_and_proofs: []const u32): (std.array_list.Managed(u32))! {
    let words = blockWithTerminator(allocator, TerminatorKind.Jump.toWire(), EMPTY_U32[0..0], 1)?;
    errdefer words.deinit();
    let tw = targetWords(allocator, target, arguments_and_proofs)?;
    defer tw.deinit();
    words.appendSlice(tw.items)?;
    return move words;
}

pub fn buildGuardedTestStream(allocator: std.mem.Allocator): (TestStream)! {
    const single_zero: [1]u32 = [ 0 ];
    let with_parameter = BlockHead.default();
    with_parameter.parameter_count = 1;
    let stream = TestStream.init(allocator);
    errdefer stream.~init();

    stream.pushBlockHead(allocator, with_parameter)?;
    stream.pushParameter(TypeTable.ANYTHING)?;
    stream.pushTerminatorHead(.Jump, 1)?;
    stream.pushTarget(1, EMPTY_U32[0..0], EMPTY_U32[0..0])?;

    let b1 = BlockHead.default();
    b1.value_count = 1;
    b1.has_handler = true;
    stream.pushBlockHead(allocator, b1)?;
    stream.pushTarget(4, &single_zero, EMPTY_U32[0..0])?;
    stream.pushValueHead(.PropGet)?;
    stream.words.append(0)?;
    stream.pushVisited(.Operand, 0)?;
    stream.pushVisited(FieldWord{ Reference: .PropertyKey }, 7)?;
    stream.pushTerminatorHead(.Branch, 2)?;
    stream.pushVisited(.Operand, 1)?;
    stream.pushTarget(2, EMPTY_U32[0..0], &single_zero)?;
    stream.pushTarget(3, EMPTY_U32[0..0], EMPTY_U32[0..0])?;

    stream.pushBlockHead(allocator, with_parameter)?;
    stream.pushParameter(null)?;
    stream.pushTerminatorHead(.Return, 0)?;
    stream.pushVisited(.Operand, 2)?;

    stream.pushBlockHead(allocator, BlockHead.default())?;
    stream.pushTerminatorHead(.Return, 0)?;
    stream.words.append(ABSENT_WORD)?;

    let b4 = with_parameter;
    b4.role = .IterationCleanup;
    b4.subject = ValueId.fromWord(0);
    stream.pushBlockHead(allocator, b4)?;
    stream.pushParameter(TypeTable.ANYTHING)?;
    stream.pushTerminatorHead(.Unreachable, 0)?;
    return move stream;
}

pub fn checkTestCode(code: std.array_list.Managed(u32), block_count: u32, value_count: u32): body_mod.StreamCheckResult {
    const body = Body{
        code: code,
        block_count: block_count,
        value_count: value_count,
    };
    return body_mod.checkBodyStream(body);
}

pub fn assertPrefixesOutOfBounds(allocator: std.mem.Allocator, body: Body)! {
    std.debug.assert(body_mod.checkBodyStream(body).isOk());
    let length: usize = 0;
    while (length < body.code.items.len) : (length += 1) {
        let prefix = std.array_list.Managed(u32).init(allocator);
        defer prefix.deinit();
        prefix.appendSlice(body.code.items[0..length])?;
        const res = checkTestCode(prefix, body.block_count, body.value_count);
        switch (res) {
            .Ok => @panic("expected ListOutOfBounds"),
            .Err stream_err => std.debug.assert(stream_err.kind == .ListOutOfBounds),
        }
    }
}

pub fn runBodyDecodeSelfTests(allocator: std.mem.Allocator)! {
    const u32_max = std.math.maxInt(u32);
    std.debug.assert(valueIdRangeEnd(u32_max - 2, 1) == u32_max - 1);
    std.debug.assert(valueIdRangeEnd(u32_max - 1, 1) == null);
    std.debug.assert(valueIdRangeEnd(u32_max, 1) == null);

    let stream = buildGuardedTestStream(allocator)?;
    defer stream.~init();
    const guarded = Body{
        code: stream.words,
        block_count: 5,
        value_count: 4,
    };
    assertPrefixesOutOfBounds(allocator, guarded)?;

    let visits = visitsOf(allocator, guarded.code.items, guarded.block_count)?;
    defer visits.deinit();
    std.debug.assert(visits.items.len == stream.expected_visits.items.len);
    let idx: usize = 0;
    while (idx < visits.items.len) : (idx += 1) {
        std.debug.assert(visits.items[idx].eql(stream.expected_visits.items[idx]));
    }

    const absent_args: [2]u32 = [ 0, ABSENT_WORD ];
    let absent_arg = blockWithJump(allocator, targetHead(0, 2, 0), &absent_args)?;
    defer absent_arg.deinit();
    switch (checkTestCode(absent_arg, 1, 0)) {
        .Ok => @panic("expected IdOutOfRange"),
        .Err stream_err => std.debug.assert(stream_err.kind == .IdOutOfRange),
    }

    let unknown_op = blockWithValue(allocator, @as(u32, Opcode.COUNT), EMPTY_U32[0..0])?;
    defer unknown_op.deinit();
    switch (checkTestCode(unknown_op, 1, 1)) {
        .Ok => @panic("expected UnknownEnumerator"),
        .Err stream_err => std.debug.assert(stream_err.kind == .UnknownEnumerator),
    }

    let empty_blk = emptyBlock(allocator, BlockHead.default())?;
    defer empty_blk.deinit();
    switch (readBlock(empty_blk.items, BlockId.fromWord(0), 0)) {
        .Ok pair => std.debug.assert(pair.block.handlerView() == null),
        .Err => @panic(WELL_FORMED),
    }

    const proof_input: [5]u32 = [ 5, 6, 7, ABSENT_WORD, 9 ];
    let proofs_words = targetWords(allocator, targetHead(2, 2, 2), &proof_input)?;
    defer proofs_words.deinit();
    switch (readTarget(proofs_words.items)) {
        .Ok pair => {
            std.debug.assert(pair.target.block.toWord() == 2);
            std.debug.assert(pair.target.proofs.len == 2);
            std.debug.assert(pair.rest.len == 1 && pair.rest[0] == 9);
        },
        .Err => @panic(WELL_FORMED),
    }
}
