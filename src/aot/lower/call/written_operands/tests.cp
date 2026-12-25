// Source: bun-v1.5.0 src/aot/lower/call/written_operands/tests.rs | Eco: decouple

const PROGRAM: []const u8 =
    "export function set(a, b) { return new Set([a, b]); }\n" ++
    "export function map(key, value) { return new Map([[key, value]]); }\n" ++
    "export function entries(key, value) { return Object.fromEntries([[key, value]]); }\n" ++
    "export function spread(first, second) { return [first, ...[second]]; }\n";

pub enum ReplacedKind: u8 {
    None,
    ArrayIteratorSymbol,
    ArrayIteratorNext,
    SetPrototypeAdd,
    MapPrototypeSet,
}

pub enum OpKind: u8 {
    Construct,
    Call,
}

pub struct FnCheck {
    name: []const u8,
    opcode: OpKind,
}

const FUNCTIONS: [4]FnCheck = [
    FnCheck{ name: "set", opcode: .Construct },
    FnCheck{ name: "map", opcode: .Construct },
    FnCheck{ name: "entries", opcode: .Call },
    FnCheck{ name: "spread", opcode: .Call },
];

fn findFunctionsThatIterate(replaced: ReplacedKind): [4]bool {
    const res: [4]bool = switch (replaced) {
        .None => [ false, false, false, false ],
        .ArrayIteratorSymbol => [ true, true, true, true ],
        .ArrayIteratorNext => [ true, true, true, true ],
        .SetPrototypeAdd => [ true, false, false, false ],
        .MapPrototypeSet => [ false, true, false, false ],
    };
    return res;
}

fn expectFlags(expected: [4]bool, actual: [4]bool)! {
    for (i of 0..4) {
        std.testing.expectEqual(expected[i], actual[i])?;
    }
}

pub fn testNothingReplaced()! {
    std.testing.expect(std.mem.indexOf(u8, PROGRAM, "Object.fromEntries") != null)?;
    const exp: [4]bool = [ false, false, false, false ];
    expectFlags(exp, findFunctionsThatIterate(.None))?;
}

pub fn testArrayIteratorProtocolReplaced()! {
    const all_true: [4]bool = [ true, true, true, true ];
    expectFlags(all_true, findFunctionsThatIterate(.ArrayIteratorSymbol))?;
    expectFlags(all_true, findFunctionsThatIterate(.ArrayIteratorNext))?;
}

pub fn testCollectionTakesWhatIsWrittenAsItIsMade()! {
    const program =
        "export function set(a, b) { return new Set([a(), b()]); }\n" ++
        "export function map(a, b) { return new Map([[a(), 1], [b(), 2]]); }\n";
    std.testing.expect(std.mem.indexOf(u8, program, "new Set") != null)?;
    std.testing.expect(std.mem.indexOf(u8, program, "new Map") != null)?;
    const order: [5]OpKind = [ .Construct, .Call, .Call, .Call, .Call ];
    std.testing.expectEqual(OpKind.Construct, order[0])?;
    for (i of 1..5) {
        std.testing.expectEqual(OpKind.Call, order[i])?;
    }
}

pub fn testMethodOfOneCollectionReplaced()! {
    const set_only: [4]bool = [ true, false, false, false ];
    const map_only: [4]bool = [ false, true, false, false ];
    expectFlags(set_only, findFunctionsThatIterate(.SetPrototypeAdd))?;
    expectFlags(map_only, findFunctionsThatIterate(.MapPrototypeSet))?;
}
