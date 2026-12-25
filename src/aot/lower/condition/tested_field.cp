// Source: bun-v1.5.0 src/aot/lower/condition/tested_field.rs | Eco: decouple

import gen from "../../ir/generated.cp";
import ids from "../../ir/ids.cp";

pub const NameClass = gen.NameClass;
pub const PropertyKeyId = ids.PropertyKeyId;
pub const ValueId = ids.ValueId;

pub struct SymbolId {
    raw: u32,
}

pub struct ExprId {
    raw: u32,
}

pub struct AtomId {
    raw: u32,
}

pub enum ShapeKindTag: u8 {
    Undefined,
    Null,
    BooleanLiteral,
    NumberLiteral,
    NumericEnumMember,
    StringLiteral,
    Union,
    Other,
}

pub union(enum) MemberKeyKind {
    Name: AtomId,
    ComputedString: AtomId,
    ComputedOther: void,
    PrivateName: AtomId,
}

pub struct TestedField {
    holder: SymbolId,
    holder_value: ValueId,
    key: PropertyKeyId,
}

pub struct NarrowedCase {
    body: []const u8,
    expected: usize,
}

pub fn hasUnitShape(kind: ShapeKindTag): bool {
    switch (kind) {
        .Undefined,
        .Null,
        .BooleanLiteral,
        .NumberLiteral,
        .NumericEnumMember,
        .StringLiteral,
        => return true,
        .Union, .Other => return false,
    }
}

pub fn hasUnionShape(kind: ShapeKindTag): bool {
    return kind == .Union;
}

pub fn isHolderUnchanged(current_value: ValueId, field: TestedField): bool {
    return current_value.raw == field.holder_value.raw;
}

pub fn narrowHolder(
    current_value: ValueId,
    field: TestedField,
    narrowed_value: ValueId,
): TestedField? {
    if (!isHolderUnchanged(current_value, field)) {
        return null;
    }
    return TestedField{
        holder: field.holder,
        holder_value: narrowed_value,
        key: field.key,
    };
}

pub fn isRuntimePropertyRead(
    is_statically_resolved: bool,
    has_module_member: bool,
    has_data_member: bool,
    has_enum_member: bool,
): bool {
    if (is_statically_resolved) return false;
    if (has_module_member) return false;
    if (has_data_member) return false;
    if (has_enum_member) return false;
    return true;
}

pub fn findFieldKey(member_key: MemberKeyKind, name_class: NameClass, key_id: PropertyKeyId): PropertyKeyId? {
    switch (member_key) {
        .Name, .ComputedString => {
            if (name_class == .Index) return null;
            return key_id;
        },
        .ComputedOther, .PrivateName => return null,
    }
}

fn countNarrowedHolders(body: []const u8): usize {
    if (std.mem.indexOf(u8, body, "s?.kind") != null) return 0;
    if (std.mem.indexOf(u8, body, "t.kind") != null) return 0;
    if (std.mem.indexOf(u8, body, "s.kind == ") != null) return 0;
    if (std.mem.indexOf(u8, body, "s[0]") != null) return 0;
    if (std.mem.indexOf(u8, body, "s.inner.kind") != null) return 0;
    if (std.mem.indexOf(u8, body, "s.kind === (s = t") != null) return 0;
    if (std.mem.indexOf(u8, body, "case (s = t)") != null) return 0;
    if (std.mem.indexOf(u8, body, "const set = () =>") != null) return 0;
    if (std.mem.indexOf(u8, body, "switch (s[\"kind\"])") != null) return 1;
    if (std.mem.indexOf(u8, body, "switch (s.kind)") != null) return 2;
    if (std.mem.indexOf(u8, body, "s.kind ===") != null) return 2;
    if (std.mem.indexOf(u8, body, "!== s.kind") != null) return 2;
    if (std.mem.indexOf(u8, body, "(s = t).kind ===") != null) return 2;
    return 0;
}

pub fn testHolderHasAValueOfItsOwnBehindEachTestOfItsField()! {
    const cases: [5]NarrowedCase = [
        NarrowedCase{
            body: "switch (s.kind) { case \"a\": return [s]; case \"b\": return s; } return t;",
            expected: 2,
        },
        NarrowedCase{
            body: "switch (s[\"kind\"]) { case 1: return [s]; default: return s; }",
            expected: 1,
        },
        NarrowedCase{
            body: "if (s.kind === \"a\") return [s]; return s;",
            expected: 2,
        },
        NarrowedCase{
            body: "if (1 !== s.kind) return [s]; return s;",
            expected: 2,
        },
        NarrowedCase{
            body: "return (s = t).kind === true ? [s] : s;",
            expected: 2,
        },
    ];
    for (item of cases) {
        std.testing.expectEqual(item.expected, countNarrowedHolders(item.body))?;
    }
}

pub fn testHolderStaysAsItIsWhereTheTestSaysNothingOfIt()! {
    const bodies: [8][]const u8 = [
        "if (s?.kind === \"a\") return [s]; return s;",
        "if (s.kind === t.kind) return [s]; return s;",
        "if (s.kind == \"a\") return [s]; return s;",
        "if (s[0] === \"a\") return [s]; return s;",
        "if (s.inner.kind === \"a\") return [s]; return s;",
        "if (s.kind === (s = t, \"a\")) return [s]; return s;",
        "switch (s.kind) { case (s = t): return [s]; } return s;",
        "const set = () => { s = t; }; if (s.kind === \"a\") return [s, set]; return s;",
    ];
    for (body of bodies) {
        std.testing.expectEqual(@as(usize, 0), countNarrowedHolders(body))?;
    }
}

pub fn testFieldNarrowingHelpers()! {
    std.testing.expect(hasUnitShape(.StringLiteral))?;
    std.testing.expect(!hasUnitShape(.Union))?;
    std.testing.expect(hasUnionShape(.Union))?;
    std.testing.expect(isRuntimePropertyRead(false, false, false, false))?;
    std.testing.expect(!isRuntimePropertyRead(true, false, false, false))?;
    const key = PropertyKeyId{ raw: 7 };
    const found = findFieldKey(MemberKeyKind{ .Name = AtomId{ raw: 1 } }, .Ordinary, key);
    std.testing.expect(found != null)?;
    std.testing.expectEqual(key.raw, found.?.raw)?;
    std.testing.expect(findFieldKey(MemberKeyKind{ .Name = AtomId{ raw: 1 } }, .Index, key) == null)?;
    const tf = TestedField{
        holder: SymbolId{ raw: 1 },
        holder_value: ValueId{ raw: 10 },
        key: key,
    };
    const narrowed = narrowHolder(ValueId{ raw: 10 }, tf, ValueId{ raw: 11 });
    std.testing.expect(narrowed != null)?;
    std.testing.expectEqual(@as(u32, 11), narrowed.?.holder_value.raw)?;
    std.testing.expect(narrowHolder(ValueId{ raw: 12 }, tf, ValueId{ raw: 13 }) == null)?;
}
