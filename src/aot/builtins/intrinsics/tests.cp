// Source: bun-v1.5.0 src/aot/builtins/intrinsics/tests.rs | Eco: decouple

import intrinsics from "../intrinsics.cp";
import table from "../table.cp";
import ir from "../../ir/mod.cp";

pub const BuiltinNames = intrinsics.BuiltinNames;
pub const Atom = intrinsics.Atom;
pub const Intrinsic = intrinsics.Intrinsic;
pub const IntrinsicPosition = intrinsics.IntrinsicPosition;
pub const NativeCallKind = intrinsics.NativeCallKind;
pub const WellKnownSymbol = intrinsics.WellKnownSymbol;
pub const Conversion = table.Conversion;
pub const ErrorKind = table.ErrorKind;
pub const BuiltinId = table.BuiltinId;
pub const Opcode = ir.Opcode;

pub struct AbsentCase {
    spelling: []const u8,
    position: IntrinsicPosition,
}

pub struct NativeKindCase {
    spelling: []const u8,
    kind: NativeCallKind,
}

pub struct Spellings {
    names: *const BuiltinNames,
    allocator: std.mem.Allocator,
    interned: std.StringHashMap(Atom),
    next_atom: u32,

    static fn init(allocator: std.mem.Allocator, names: *const BuiltinNames): Spellings {
        return Spellings{
            names: names,
            allocator: allocator,
            interned: std.StringHashMap(Atom).init(allocator),
            next_atom: 1,
        };
    }

    ~init() {
        _.interned.deinit();
    }

    fn intern(*_, spelling: []const u8): Atom! {
        if (existing := _.interned.get(spelling)) {
            return existing;
        }
        const atom = Atom{ raw: _.next_atom };
        _.next_atom += 1;
        _.interned.put(spelling, atom)?;
        return atom;
    }

    fn intrinsic(*_, spelling: []const u8, position: IntrinsicPosition): Intrinsic?! {
        const atom = _.intern(spelling)?;
        return intrinsics.find_intrinsic(_.names, atom, position);
    }

    fn symbolKey(*_, spelling: []const u8): WellKnownSymbol?! {
        const atom = _.intern(spelling)?;
        return intrinsics.find_symbol_key(_.names, atom);
    }

    fn nativeCallKind(*_, spelling: []const u8): NativeCallKind?! {
        const atom = _.intern(spelling)?;
        return intrinsics.find_native_call_kind(_.names, atom);
    }
}

fn assertAbsent(spellings: *Spellings, absent: []const AbsentCase)! {
    for (item of absent) {
        const found = spellings.intrinsic(item.spelling, item.position)?;
        std.testing.expect(found == null)?;
    }
}

pub fn testResolvesPrivateSpellingsByPosition(allocator: std.mem.Allocator, names: *const BuiltinNames)! {
    let spellings = Spellings.init(allocator, names);
    const to_len = spellings.intrinsic("$toLength", .Call)?;
    std.testing.expect(to_len != null)?;
    const is_obj = spellings.intrinsic("$isObject", .Call)?;
    std.testing.expect(is_obj != null)?;
    const is_call = spellings.intrinsic("$isCallable", .Call)?;
    std.testing.expect(is_call != null)?;
    const call_m = spellings.intrinsic("$call", .Member)?;
    std.testing.expect(call_m != null)?;
    const call_ni = spellings.intrinsic("$callNoInline", .Call)?;
    std.testing.expect(call_ni != null)?;
    const cpp = spellings.nativeCallKind("$cpp")?;
    std.testing.expectEqual(@as(NativeCallKind?, .Cpp), cpp)?;
}

pub fn testRejectsOtherPositionsAndSpellings(allocator: std.mem.Allocator, names: *const BuiltinNames)! {
    let spellings = Spellings.init(allocator, names);
    const absent: [5]AbsentCase = [
        AbsentCase{ spelling: "$isObject", position: .Member },
        AbsentCase{ spelling: "$isObject", position: .Value },
        AbsentCase{ spelling: "isObject", position: .Call },
        AbsentCase{ spelling: "$$isObject", position: .Call },
        AbsentCase{ spelling: "$notAnIntrinsic", position: .Call },
    ];
    assertAbsent(&spellings, absent[0..])?;
    std.testing.expect(spellings.nativeCallKind("$isObject")? == null)?;
    std.testing.expect(spellings.nativeCallKind("cpp")? == null)?;
}

pub fn testPositionSelectsEntry(allocator: std.mem.Allocator, names: *const BuiltinNames)! {
    let spellings = Spellings.init(allocator, names);
    const as_call = spellings.intrinsic("$isArray", .Call)?;
    const as_val = spellings.intrinsic("$isArray", .Value)?;
    std.testing.expect(as_call != null)?;
    std.testing.expect(as_val != null)?;
}

pub fn testConversionsAndThrows(allocator: std.mem.Allocator, names: *const BuiltinNames)! {
    let spellings = Spellings.init(allocator, names);
    const cases: [7]AbsentCase = [
        AbsentCase{ spelling: "$toNumber", position: .Call },
        AbsentCase{ spelling: "$throwTypeError", position: .Call },
        AbsentCase{ spelling: "$throwRangeError", position: .Call },
        AbsentCase{ spelling: "$ifAbruptCloseIterator", position: .Call },
        AbsentCase{ spelling: "$iteratorGenericClose", position: .Call },
        AbsentCase{ spelling: "$iteratorGenericNext", position: .Call },
        AbsentCase{ spelling: "$undefined", position: .Value },
    ];
    for (item of cases) {
        std.testing.expect(spellings.intrinsic(item.spelling, item.position)? != null)?;
    }
    const absent: [2]AbsentCase = [
        AbsentCase{ spelling: "$toNumber", position: .Value },
        AbsentCase{ spelling: "$undefined", position: .Call },
    ];
    assertAbsent(&spellings, absent[0..])?;
}

pub fn testSymbolKeys(allocator: std.mem.Allocator, names: *const BuiltinNames)! {
    let spellings = Spellings.init(allocator, names);
    std.testing.expectEqual(@as(WellKnownSymbol?, .Iterator), spellings.symbolKey("$$iterator")?)?;
    std.testing.expectEqual(@as(WellKnownSymbol?, .AsyncIterator), spellings.symbolKey("$$asyncIterator")?)?;
    std.testing.expect(spellings.symbolKey("$iterator")? == null)?;
    std.testing.expect(spellings.symbolKey("iterator")? == null)?;
    std.testing.expect(spellings.symbolKey("$$call")? == null)?;
    const absent: [2]AbsentCase = [
        AbsentCase{ spelling: "$iterator", position: .Member },
        AbsentCase{ spelling: "$$iterator", position: .Member },
    ];
    assertAbsent(&spellings, absent[0..])?;
}

pub fn testNativeCallIsNoIntrinsic(allocator: std.mem.Allocator, names: *const BuiltinNames)! {
    let spellings = Spellings.init(allocator, names);
    const absent: [1]AbsentCase = [ AbsentCase{ spelling: "$cpp", position: .Call } ];
    assertAbsent(&spellings, absent[0..])?;
    let native_call_count: usize = 0;
    let buf: [128]u8 = undefined;
    for (bname of table.intrinsic_names()) {
        if (found := table.intrinsic_of(bname, .Call)) {
            switch (found) {
                .NativeCall kind => {
                    native_call_count += 1;
                    const spelling = std.fmt.bufPrint(buf[0..], "${s}", .{ table.text_of_name(bname) })?;
                    const atom = spellings.intern(spelling)?;
                    std.testing.expectEqual(@as(NativeCallKind?, kind), intrinsics.find_native_call_kind(names, atom))?;
                    std.testing.expect(intrinsics.find_intrinsic(names, atom, .Call) == null)?;
                },
                else => {},
            }
        }
    }
    std.testing.expectEqual(@as(usize, 5), native_call_count)?;
}

pub fn testNativeCallKinds(allocator: std.mem.Allocator, names: *const BuiltinNames)! {
    let spellings = Spellings.init(allocator, names);
    const kinds: [4]NativeKindCase = [
        NativeKindCase{ spelling: "$cpp", kind: .Cpp },
        NativeKindCase{ spelling: "$rust", kind: .Rust },
        NativeKindCase{ spelling: "$newCppFunction", kind: .NewCppFunction },
        NativeKindCase{ spelling: "$newRustFunction", kind: .NewRustFunction },
    ];
    for (item of kinds) {
        const found = spellings.nativeCallKind(item.spelling)?;
        std.testing.expectEqual(@as(NativeCallKind?, item.kind), found)?;
    }
}
