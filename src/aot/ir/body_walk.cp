// Source: bun-v1.5.0 src/aot/ir/body_walk.rs | Eco: standalone

import body from "./body.cp";
import gen from "./generated.cp";

pub const FieldWord = body.FieldWord;
pub const WELL_FORMED = body.WELL_FORMED;
pub const BlockHead = gen.BlockHead;
pub const Opcode = gen.Opcode;
pub const ParameterHead = gen.ParameterHead;
pub const TargetHead = gen.TargetHead;
pub const TerminatorHead = gen.TerminatorHead;
pub const TerminatorKind = gen.TerminatorKind;
pub const ValueHead = gen.ValueHead;

fn readWords(comptime N: usize, words: auto, at: usize): [N]u32 {
    let out: [N]u32 = undefined;
    let i: usize = 0;
    while (i < N) : (i += 1) {
        out[i] = words.get(at + i) ?? @panic(WELL_FORMED);
    }
    return out;
}

pub fn walkBody(words: auto, block_count: u32, visitor: auto) {
    let at: usize = 0;
    let i: u32 = 0;
    while (i < block_count) : (i += 1) {
        at = walkBlock(words, at, visitor);
    }
}

fn walkBlock(words: auto, start_at: usize, visitor: auto): usize {
    const head_words = readWords(BlockHead.WORDS, words, start_at);
    const head = BlockHead.fromWords(&head_words) ?? @panic(WELL_FORMED);
    let at = BlockHead.visitWords(words, start_at, visitor) ?? @panic(WELL_FORMED);
    let p: u32 = 0;
    while (p < head.parameter_count) : (p += 1) {
        at = ParameterHead.visitWords(words, at, visitor) ?? @panic(WELL_FORMED);
    }
    if (head.has_handler) {
        at = walkTarget(words, at, visitor);
    }
    let v: u32 = 0;
    while (v < head.value_count) : (v += 1) {
        at = walkValue(words, at, visitor);
    }
    return walkTerminator(words, at, visitor);
}

fn walkValue(words: auto, at: usize, visitor: auto): usize {
    const head = readWords(ValueHead.WORDS, words, at)[0];
    const marks = gen.WRITTEN_POSITION_FOLLOWS | gen.STANDS_IN_TAIL_POSITION | gen.WRITTEN_POSITION_IS_FOR_CALLERS;
    const raw_op: usize = @as(usize, head & ~marks);
    if (raw_op >= Opcode.ALL.len) @panic(WELL_FORMED);
    const opcode = Opcode.ALL[raw_op];
    const end = gen.visitValueFields(opcode, words, at + ValueHead.WORDS, visitor) ?? @panic(WELL_FORMED);
    const extra: usize = if ((head & gen.WRITTEN_POSITION_FOLLOWS) != 0) 1 else 0;
    return end + extra;
}

fn walkTerminator(words: auto, start_at: usize, visitor: auto): usize {
    const head = readWords(TerminatorHead.WORDS, words, start_at);
    const raw_kind: usize = @as(usize, head[0]);
    const target_count = head[2];
    if (raw_kind >= TerminatorKind.ALL.len) @panic(WELL_FORMED);
    const kind = TerminatorKind.ALL[raw_kind];
    const first_field = start_at + TerminatorHead.WORDS;
    let at = gen.visitTerminatorFields(kind, words, first_field, visitor) ?? @panic(WELL_FORMED);
    let t: u32 = 0;
    while (t < target_count) : (t += 1) {
        at = walkTarget(words, at, visitor);
    }
    return at;
}

fn walkTarget(words: auto, at: usize, visitor: auto): usize {
    const head = readWords(TargetHead.WORDS, words, at);
    return visitTargetArguments(&head, at, visitor);
}

fn visitTargetArguments(head_words: *const [TargetHead.WORDS]u32, at: usize, visitor: auto): usize {
    const head = TargetHead.fromWords(head_words) ?? @panic(WELL_FORMED);
    const first_argument = at + TargetHead.WORDS;
    const first_proof = first_argument + @as(usize, head.argument_count);
    let arg = first_argument;
    while (arg < first_proof) : (arg += 1) {
        visitor.visit(FieldWord.Operand, arg);
    }
    return first_proof + @as(usize, head.proof_count);
}
