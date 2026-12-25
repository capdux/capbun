// Source: bun-v1.5.0 src/aot/lower/switch/tests.rs | Eco: decouple

pub enum SwitchConstTag: u8 { Undefined, Null, Boolean, Number, String, BigInt }
pub struct SwitchConst { tag: SwitchConstTag, bool_val: bool = false, num_val: f64 = 0.0, atom_val: u32 = 0 }
pub enum CaseKeyTag: u8 { Integer, String, Other }
pub struct CaseKey { tag: CaseKeyTag, int_val: i64 = 0, atom_val: u32 = 0, num_val: f64 = 0.0 }
pub struct CaseEntry { key: i64, block: usize }
pub struct IntPair { number: f64, integer: i64 }

const MAX_TRACKED: f64 = 4611686018427387392.0;

fn classifyConstant(c: SwitchConst): CaseKey {
    if (c.tag == .String) return CaseKey{ tag: .String, atom_val: c.atom_val };
    if (c.tag == .Number) {
        const n = c.num_val;
        if (!std.math.isNan(n) && !std.math.isInf(n) && @trunc(n) == n && n >= -MAX_TRACKED && n <= MAX_TRACKED) {
            return CaseKey{ tag: .Integer, int_val: @as(i64, @intFromFloat(n)) };
        }
        return CaseKey{ tag: .Other, num_val: n };
    }
    return CaseKey{ tag: .Other };
}

fn addCase(cases: *std.array_list.Managed(CaseEntry), seen: *std.AutoHashMap(i64, void), key: i64, block: usize)! {
    if (seen.contains(key)) return;
    seen.put(key, undefined)?;
    cases.append(CaseEntry{ key: key, block: block })?;
}

pub fn testIntegralNumbersInTrackedRangeAreIntegers()! {
    const integers: [8]IntPair = [
        IntPair{ number: 0.0, integer: 0 },
        IntPair{ number: -0.0, integer: 0 },
        IntPair{ number: 1.0, integer: 1 },
        IntPair{ number: -1.0, integer: -1 },
        IntPair{ number: 4294967296.0, integer: 4294967296 },
        IntPair{ number: 9007199254740992.0, integer: 9007199254740992 },
        IntPair{ number: 4611686018427387392.0, integer: 4611686018427387392 },
        IntPair{ number: -4611686018427387392.0, integer: -4611686018427387392 },
    ];
    for (pair of integers) {
        const res = classifyConstant(SwitchConst{ tag: .Number, num_val: pair.number });
        std.testing.expectEqual(CaseKeyTag.Integer, res.tag)?;
        std.testing.expectEqual(pair.integer, res.int_val)?;
    }
}

pub fn testOtherNumbersAreOther()! {
    const numbers: [6]f64 = [
        4611686018427387904.0,
        -4611686018427387904.0,
        std.math.inf(f64),
        -std.math.inf(f64),
        1.5,
        -0.5,
    ];
    for (n of numbers) {
        std.testing.expectEqual(CaseKeyTag.Other, classifyConstant(SwitchConst{ tag: .Number, num_val: n }).tag)?;
    }
    const nan_res = classifyConstant(SwitchConst{ tag: .Number, num_val: std.math.nan(f64) });
    std.testing.expect(nan_res.tag == .Other && std.math.isNan(nan_res.num_val))?;
}

pub fn testStringsAndOtherPrimitives()! {
    const str_res = classifyConstant(SwitchConst{ tag: .String, atom_val: 7 });
    std.testing.expect(str_res.tag == .String && str_res.atom_val == 7)?;
    const prims: [5]SwitchConst = [
        SwitchConst{ tag: .Undefined },
        SwitchConst{ tag: .Null },
        SwitchConst{ tag: .Boolean, bool_val: true },
        SwitchConst{ tag: .Boolean, bool_val: false },
        SwitchConst{ tag: .BigInt, atom_val: 3 },
    ];
    for (p of prims) {
        std.testing.expectEqual(CaseKeyTag.Other, classifyConstant(p).tag)?;
    }
}

pub fn testFirstCaseWinsAndSourceOrder(allocator: std.mem.Allocator)! {
    let cases = std.array_list.Managed(CaseEntry).init(allocator);
    defer cases.deinit();
    let seen = std.AutoHashMap(i64, void).init(allocator);
    defer seen.deinit();
    addCase(*cases, *seen, 1, 0)?;
    addCase(*cases, *seen, 2, 1)?;
    addCase(*cases, *seen, 1, 2)?;
    std.testing.expectEqual(@as(usize, 2), cases.items.len)?;
    std.testing.expectEqual(@as(usize, 0), cases.items[0].block)?;
    let ordered = std.array_list.Managed(CaseEntry).init(allocator);
    defer ordered.deinit();
    let seen2 = std.AutoHashMap(i64, void).init(allocator);
    defer seen2.deinit();
    const keys: [3]i64 = [ 9, 3, 7 ];
    for (i of 0..keys.len) {
        addCase(*ordered, *seen2, keys[i], i)?;
    }
    for (i of 0..keys.len) {
        std.testing.expectEqual(keys[i], ordered.items[i].key)?;
    }
}
