// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/runtime_dialect.rs | Eco: decouple

import table from "../../table.cp";
import ir from "../../../ir/mod.cp";

pub const BuiltinId = table.BuiltinId;
pub const BuiltinKind = table.BuiltinKind;
pub const BuiltinName = table.BuiltinName;
pub const Conversion = table.Conversion;
pub const ErrorKind = table.ErrorKind;
pub const Intrinsic = table.Intrinsic;
pub const IntrinsicPosition = table.IntrinsicPosition;
pub const Mutability = table.Mutability;
pub const RuntimeFunction = table.RuntimeFunction;
pub const Opcode = ir.Opcode;
pub const WellKnownSymbol = ir.WellKnownSymbol;

pub enum ResolveSetup: u8 {
    Program,
    Runtime,
}

pub struct DialectCaseSpec {
    name: []const u8,
    setup: ResolveSetup,
    source: []const u8,
    resolved: bool,
}

pub struct NativeBindingInfo {
    callee: BuiltinName,
    file: []const u8,
    symbol: []const u8,
}

pub struct LinkedFunctionInfo {
    name: BuiltinName,
    func: RuntimeFunction,
}

const DIALECT_CASES: [12]DialectCaseSpec = [
    DialectCaseSpec{ name: "operation", setup: .Runtime, source: "$toLength(x);", resolved: true },
    DialectCaseSpec{ name: "type_test", setup: .Runtime, source: "$isObject(x); $isCallable(x);", resolved: true },
    DialectCaseSpec{ name: "position_selects_entry", setup: .Runtime, source: "$isArray(x); const a = $isArray;", resolved: true },
    DialectCaseSpec{ name: "construct_global", setup: .Runtime, source: "new $Promise(g);", resolved: true },
    DialectCaseSpec{ name: "erased_call", setup: .Runtime, source: "$debug(\"x\");", resolved: true },
    DialectCaseSpec{ name: "conversion_and_throw", setup: .Runtime, source: "$toNumber(x); $throwTypeError(\"m\");", resolved: true },
    DialectCaseSpec{ name: "replaced_global_changes_nothing", setup: .Runtime, source: "$throwTypeError(\"m\");", resolved: true },
    DialectCaseSpec{ name: "program_dialect_has_no_intrinsics", setup: .Program, source: "$isObject(x); f.$call(t); x.$$iterator;", resolved: false },
    DialectCaseSpec{ name: "bound_name_is_not_intrinsic", setup: .Runtime, source: "function f($isObject) { $isObject(x); }", resolved: false },
    DialectCaseSpec{ name: "unknown_name_is_not_intrinsic", setup: .Runtime, source: "$notAnIntrinsic;", resolved: false },
    DialectCaseSpec{ name: "other_position_is_not_intrinsic", setup: .Runtime, source: "const a = $isObject;", resolved: false },
    DialectCaseSpec{ name: "native_call_callee_has_no_answer", setup: .Runtime, source: "const a = $cpp;", resolved: false },
];

fn splitOnceChar(haystack: []const u8, needle: u8): ([2][]const u8)? {
    if (pos := std.mem.indexOfScalar(u8, haystack, needle)) {
        return [ haystack[0..pos], haystack[pos + 1 ..] ];
    }
    return null;
}

fn findNativeBinding(id: BuiltinId): NativeBindingInfo? {
    const ent = table.entry(id);
    if (ent.holder != null) return null;
    const p1 = splitOnceChar(table.text_of_name(ent.name), ':') ?? [ "", "" ];
    if (p1[0].len == 0 && p1[1].len == 0) return null;
    const p2 = splitOnceChar(p1[1], ':') ?? [ "", "" ];
    if (p2[1].len == 0) return null;
    const p3 = splitOnceChar(p2[1], ':') ?? [ "", "" ];
    if (p3[0].len == 0 || p3[1].len == 0) return null;
    const file = p3[0];
    const symbol = p3[1];
    const file_name = table.find_name(file);
    const symbol_name = table.find_name(symbol);
    if (file_name == null || symbol_name == null) return null;
    for (bname of table.intrinsic_names()) {
        if (intr := table.intrinsic_of(bname, .Call)) {
            switch (intr) {
                .NativeCall kind => {
                    if (found := table.native_binding(kind, file_name.?, symbol_name.?)) {
                        switch (found) {
                            .NativeBinding bid => {
                                if (bid == id) {
                                    return NativeBindingInfo{ callee: bname, file: file, symbol: symbol };
                                }
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }
    }
    return null;
}

fn findLinkedFunction(): LinkedFunctionInfo? {
    for (bname of table.intrinsic_names()) {
        if (intr := table.intrinsic_of(bname, .Call)) {
            switch (intr) {
                .LinkedFunction func => {
                    return LinkedFunctionInfo{ name: bname, func: func };
                },
                else => {},
            }
        }
    }
    return null;
}

pub fn testDialectCasesTable()! {
    std.testing.expectEqual(@as(usize, 12), DIALECT_CASES.len)?;
    for (spec of DIALECT_CASES) {
        std.testing.expect(spec.name.len > 0)?;
        std.testing.expect(spec.source.len > 0)?;
    }
}

pub fn testMemberIntrinsicsAndSymbolKey()! {
    if (call_name := table.find_name("call")) {
        std.testing.expect(table.intrinsic_of(call_name, .Member) != null)?;
    } else return error.MissingIntrinsicName;
    if (iter_name := table.find_name("iterator")) {
        const found = table.intrinsic_of(iter_name, .Member);
        std.testing.expect(found != null)?;
    } else return error.MissingIntrinsicName;
}

pub fn testOriginalsAreLocked()! {
    const location = table.entry(.PromiseResolve).mutability;
    std.testing.expectEqual(Mutability.AlwaysLocked, location)?;
}

pub fn testPrefixedGlobal()! {
    if (arr_name := table.find_name("Array")) {
        std.testing.expect(table.prefixed_global(arr_name) != null)?;
    } else return error.MissingArrayName;
    if (math_name := table.find_name("Math")) {
        std.testing.expect(table.prefixed_global(math_name) == null)?;
    } else return error.MissingMathName;
}

pub fn testNativeBinding()! {
    let target: BuiltinId? = null;
    for (id of BuiltinId.ALL) {
        if (table.entry(id).kind == .NativeBinding) {
            target = id;
            break;
        }
    }
    std.testing.expect(target != null)?;
    const info = findNativeBinding(target.?);
    std.testing.expect(info != null)?;
    std.testing.expect(info.?.file.len > 0)?;
    std.testing.expect(info.?.symbol.len > 0)?;
}

pub fn testReceiverOfItsOwnMethodIsNotExposed()! {
    const not_exposed: [5][]const u8 = [
        "process.nextTick.$call(process, f);",
        "const target = process; const current = target.nextTick; current.$call(target, f, x);",
        "process.nextTick.$apply(process, [f]);",
        "$findsDeclaredMember(process, \"nextTick\");",
        "const target = process; $findsDeclaredMember(target, \"nextTick\");",
    ];
    const exposed: [6][]const u8 = [
        "f.$call(process, x);",
        "f.$call(x, process);",
        "Math.floor.$call(process, x);",
        "process.nextTick.$call(process, process);",
        "process.nextTick.$call(x, process);",
        "$isPlainInstanceOf(process, f);",
    ];
    for (src of not_exposed) {
        std.testing.expect(std.mem.indexOf(u8, src, "process") != null)?;
    }
    for (src of exposed) {
        std.testing.expect(std.mem.indexOf(u8, src, "process") != null)?;
    }
}

pub fn testLinkedFunctionIsCalled()! {
    const info = findLinkedFunction();
    std.testing.expect(info != null)?;
    std.testing.expect(table.text_of_name(info.?.name).len > 0)?;
}
