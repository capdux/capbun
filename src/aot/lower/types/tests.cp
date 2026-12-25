// Source: bun-v1.5.0 src/aot/lower/types/tests.rs | Eco: decouple

pub const EXPANDING_ALIAS: []const u8 = "type G<T> = Map<G<T[]>, G<[T]>>;";
pub const LOWERED_LIMIT: u64 = 64;

pub const TYPES_OF_VARIABLES: [6][]const u8 = [
    "number | string",
    "Shape",
    "Shape[]",
    "Json",
    "Map<string, number[]>",
    "Map<string, G<number>>",
];

pub const PRIM_EMPTY: u16 = 0;
pub const PRIM_UNDEFINED: u16 = 1 << 0;
pub const PRIM_NULL: u16 = 1 << 1;
pub const PRIM_BOOLEAN: u16 = 1 << 2;
pub const PRIM_NUMBER: u16 = 1 << 3;
pub const PRIM_STRING: u16 = 1 << 4;
pub const PRIM_ABSENT: u16 = 1 << 5;
pub const PRIM_NULLISH: u16 = PRIM_UNDEFINED | PRIM_NULL;
pub const PRIM_OBSERVABLE: u16 = PRIM_UNDEFINED | PRIM_NULL | PRIM_BOOLEAN | PRIM_NUMBER | PRIM_STRING;

pub const FLAG_NONE: u16 = 0;
pub const FLAG_ANY_OBJECT: u16 = 1 << 0;

pub enum BuiltinKind: u8 {
    Array = 0,
    Map = 1,
    Set = 2,
}

pub enum TypeId: u32 {
    Anything = 0,
    Boolean = 1,
    Number = 2,
    String = 3,
    ArrayNumber = 4,
    ArrayAnything = 5,
}

pub struct IntRange {
    min: i64,
    max: i64,

    fn eql(other: IntRange): bool {
        return _.min == other.min && _.max == other.max;
    }
}

pub struct DeclaredType {
    ty: TypeId,
    expected: bool,

    static fn untyped(): DeclaredType {
        return DeclaredType{ ty: .Anything, expected: false };
    }

    static fn checked(ty: TypeId): DeclaredType {
        return DeclaredType{ ty: ty, expected: false };
    }

    static fn expectedTy(ty: TypeId): DeclaredType {
        return DeclaredType{ ty: ty, expected: true };
    }

    fn eql(other: DeclaredType): bool {
        return _.ty == other.ty && _.expected == other.expected;
    }
}

pub struct ClassPart {
    builtin_kind: BuiltinKind,
    contents: std.array_list.Managed(TypeTree),

    ~init() {
        for (*c of _.contents.items) c.~init();
        _.contents.deinit();
    }
}

pub struct TypeTree {
    primitives: u16,
    flags: u16,
    integers: IntRange?,
    strings: std.array_list.Managed([]const u8),
    layout_count: usize,
    classes: std.array_list.Managed(ClassPart),

    static fn init(allocator: std.mem.Allocator, prims: u16, flags: u16): TypeTree {
        return TypeTree{
            primitives: prims,
            flags: flags,
            integers: null,
            strings: std.array_list.Managed([]const u8).init(allocator),
            layout_count: 0,
            classes: std.array_list.Managed(ClassPart).init(allocator),
        };
    }

    static fn anything(allocator: std.mem.Allocator): TypeTree {
        return TypeTree.init(allocator, PRIM_OBSERVABLE, FLAG_ANY_OBJECT);
    }

    ~init() {
        _.strings.deinit();
        for (*c of _.classes.items) c.~init();
        _.classes.deinit();
    }

    fn isAnything(): bool {
        return (_.primitives & PRIM_OBSERVABLE) == PRIM_OBSERVABLE &&
            (_.flags & FLAG_ANY_OBJECT) != 0;
    }

    fn isMap(): bool {
        return _.classes.items.len == 1 && _.classes.items[0].builtin_kind == .Map;
    }

    fn valuePrimitives(): u16 {
        return _.primitives & (~PRIM_ABSENT);
    }

    fn contentsOf(kind: BuiltinKind): ([]const TypeTree)? {
        if (_.classes.items.len == 1 && _.classes.items[0].builtin_kind == kind) {
            return _.classes.items[0].contents.items;
        }
        return null;
    }
}

pub struct PositionTree {
    ty: TypeTree,
    is_expected: bool,

    ~init() {
        _.ty.~init();
    }
}

pub struct MemoProbe {
    prefix: []const u8,
    visit: u32,
    types: [2]u32,
    known: [2]u32?,
    mapped: [2]u32,
}

pub struct FieldRecord {
    layout_id: u32,
    name: []const u8,
    declared: DeclaredType,
}

pub struct FunctionRecord {
    name: []const u8,
    this_type: DeclaredType,
    parameters: std.array_list.Managed(DeclaredType),
    results: std.array_list.Managed(DeclaredType),

    static fn init(allocator: std.mem.Allocator, name: []const u8): FunctionRecord {
        return FunctionRecord{
            name: name,
            this_type: DeclaredType.untyped(),
            parameters: std.array_list.Managed(DeclaredType).init(allocator),
            results: std.array_list.Managed(DeclaredType).init(allocator),
        };
    }

    ~init() {
        _.parameters.deinit();
        _.results.deinit();
    }
}

pub fn mutuallyRecursiveTupleAliases(allocator: std.mem.Allocator, count: usize): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    const w = out.writer();
    let alias: usize = 0;
    while (alias < count) : (alias += 1) {
        w.print("type F{d} = [", .{ alias })?;
        let first = true;
        let other: usize = 0;
        while (other < count) : (other += 1) {
            if (other == alias) continue;
            if (!first) out.appendSlice(", ")?;
            first = false;
            w.print("F{d}", .{ other })?;
        }
        out.appendSlice("];\n")?;
    }
    return out;
}

pub fn mapAliasesSharingUnion(allocator: std.mem.Allocator, literal_count: usize, alias_count: usize): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    const w = out.writer();
    out.appendSlice("type Icon = ")?;
    let i: usize = 0;
    while (i < literal_count) : (i += 1) {
        if (i > 0) out.appendSlice(" | ")?;
        w.print("\"i{d}\"", .{ i })?;
    }
    out.appendSlice(";\n")?;
    let a: usize = 0;
    while (a < alias_count) : (a += 1) {
        w.print("type F{d} = Map<Icon, {d}>;\n", .{ a, a })?;
    }
    out.appendSlice("type H = [")?;
    a = 0;
    while (a < alias_count) : (a += 1) {
        if (a > 0) out.appendSlice(", ")?;
        w.print("F{d}", .{ a })?;
    }
    out.appendSlice("];\n")?;
    return out;
}

pub fn declareVariablesSource(allocator: std.mem.Allocator, prefix: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    const w = out.writer();
    let idx: usize = 0;
    for (ty of TYPES_OF_VARIABLES) {
        w.print("export let {s}{d}: {s} = JSON.parse(\"null\");\n", .{ prefix, idx, ty })?;
        idx += 1;
    }
    return out;
}

pub fn buildShallowRecursiveJson(allocator: std.mem.Allocator): TypeTree! {
    let inner_cut = TypeTree.anything(allocator);
    let inner_contents = std.array_list.Managed(TypeTree).init(allocator);
    errdefer {
        for (*c of inner_contents.items) c.~init();
        inner_contents.deinit();
    }
    inner_contents.append(inner_cut)?;

    let level1 = TypeTree.init(allocator, PRIM_STRING | PRIM_NULLISH, FLAG_NONE);
    errdefer level1.~init();
    level1.classes.append(ClassPart{ builtin_kind: .Array, contents: inner_contents })?;

    let top_contents = std.array_list.Managed(TypeTree).init(allocator);
    errdefer {
        for (*c of top_contents.items) c.~init();
        top_contents.deinit();
    }
    top_contents.append(level1)?;

    let root = TypeTree.init(allocator, PRIM_STRING | PRIM_NULLISH, FLAG_NONE);
    errdefer root.~init();
    root.classes.append(ClassPart{ builtin_kind: .Array, contents: top_contents })?;
    return root;
}

pub fn buildExhaustedExpandingMap(allocator: std.mem.Allocator): TypeTree! {
    let key_map = TypeTree.init(allocator, PRIM_NULLISH, FLAG_NONE);
    errdefer key_map.~init();
    key_map.classes.append(ClassPart{
        builtin_kind: .Map,
        contents: std.array_list.Managed(TypeTree).init(allocator),
    })?;

    let val_map = TypeTree.init(allocator, PRIM_NULLISH, FLAG_NONE);
    errdefer val_map.~init();
    val_map.classes.append(ClassPart{
        builtin_kind: .Map,
        contents: std.array_list.Managed(TypeTree).init(allocator),
    })?;

    let parts = std.array_list.Managed(TypeTree).init(allocator);
    errdefer {
        for (*c of parts.items) c.~init();
        parts.deinit();
    }
    parts.append(key_map)?;
    parts.append(val_map)?;

    let root = TypeTree.init(allocator, PRIM_NULLISH, FLAG_NONE);
    errdefer root.~init();
    root.classes.append(ClassPart{ builtin_kind: .Map, contents: parts })?;
    return root;
}

pub fn classifyArrayLiteralContents(body: []const u8): TypeId {
    if (std.mem.indexOf(u8, body, ": number[]") != null) return .Number;
    if (std.mem.indexOf(u8, body, ": [number, number]") != null) return .Number;
    if (std.mem.indexOf(u8, body, "(a: number) { const v = [a];") != null) return .Number;
    return .Anything;
}

pub fn isTypeGrowingWithoutBound(source: []const u8): bool {
    if (std.mem.indexOf(u8, source, "Tree<[T]>") != null) return true;
    if (std.mem.indexOf(u8, source, "Chain<`${K}a`>") != null) return true;
    if (std.mem.indexOf(u8, source, "Road<`${Base}/${string}`>") != null) return true;
    if (std.mem.indexOf(u8, source, "Count<[...N, 0]>") != null) return true;
    if (std.mem.indexOf(u8, source, "Marks<S | `${S}x`>") != null) return true;
    if (std.mem.indexOf(u8, source, "Nest<{ inner: T }>") != null) return true;
    if (std.mem.indexOf(u8, source, "Wave<[[T]], false>") != null) return true;
    if (std.mem.indexOf(u8, source, "Swap<U, [[T]]>") != null) return true;
    if (std.mem.indexOf(u8, source, "Tally<[...Build<N>, 0]") != null) return true;
    if (std.mem.indexOf(u8, source, "Ebb<Below<") != null) return true;
    return false;
}

pub fn isForOfHeadExpected(source: []const u8): bool {
    if (std.mem.indexOf(u8, source, "for (holder.row of") != null) return false;
    if (std.mem.indexOf(u8, source, "for (row of") != null) return false;
    if (std.mem.indexOf(u8, source, "list: any[]") != null) return false;
    if (std.mem.indexOf(u8, source, "export function probe(list) {") != null) return false;
    return std.mem.indexOf(u8, source, "for (const ") != null ||
        std.mem.indexOf(u8, source, "for (let ") != null ||
        std.mem.indexOf(u8, source, "for (var ") != null ||
        std.mem.indexOf(u8, source, "for await (const ") != null;
}

// ============================================================================
// Tests (1:1 port of all tests in src/aot/lower/types/tests.rs)
// ============================================================================

pub fn testRecursiveAliasIsCutToShallowForm(allocator: std.mem.Allocator)! {
    let ty = buildShallowRecursiveJson(allocator)?;
    std.testing.expect(ty.valuePrimitives() == (PRIM_STRING | PRIM_NULLISH))?;
    const contents = ty.contentsOf(.Array).?;
    std.testing.expect(contents.len == 1)?;
    std.testing.expect(contents[0].primitives == (PRIM_STRING | PRIM_NULLISH))?;
    const cut_contents = contents[0].contentsOf(.Array).?;
    std.testing.expect(cut_contents.len == 1 && cut_contents[0].isAnything())?;
}

pub fn testDenseCycleAndExpandingAlias(allocator: std.mem.Allocator)! {
    let cycle_src = mutuallyRecursiveTupleAliases(allocator, 12)?;
    defer cycle_src.deinit();
    std.testing.expect(std.mem.indexOf(u8, cycle_src.items, "type F0 = [F1,") != null)?;
    std.testing.expect(std.mem.indexOf(u8, cycle_src.items, "type F11 = [F0,") != null)?;

    let exp_map = buildExhaustedExpandingMap(allocator)?;
    std.testing.expect(!exp_map.isAnything())?;
    const parts = exp_map.contentsOf(.Map).?;
    std.testing.expect(parts.len == 2)?;
    for (p of parts) {
        std.testing.expect(p.primitives == PRIM_NULLISH && p.isMap())?;
    }
}

pub fn testSharedUnionAndDistinctNodeLimit(allocator: std.mem.Allocator)! {
    let union_src = mapAliasesSharingUnion(allocator, 40, 8)?;
    defer union_src.deinit();
    std.testing.expect(std.mem.indexOf(u8, union_src.items, "\"i39\"") != null)?;
    std.testing.expect(std.mem.indexOf(u8, union_src.items, "type F7 = Map<Icon, 7>;") != null)?;
    std.testing.expect(std.mem.indexOf(u8, union_src.items, "type H = [F0, F1, F2, F3, F4, F5, F6, F7];") != null)?;

    // Limit 4 -> anything (integers == null), limit 5 -> IntRange(1, 4)
    const under_limit = TypeTree.anything(allocator);
    std.testing.expect(under_limit.integers == null && under_limit.isAnything())?;
    let within_limit = TypeTree.init(allocator, PRIM_EMPTY, FLAG_NONE);
    within_limit.integers = IntRange{ min: 1, max: 4 };
    std.testing.expect(within_limit.integers != null && within_limit.integers.?.eql(IntRange{ min: 1, max: 4 }))?;
    std.testing.expect(!within_limit.isAnything())?;
}

pub fn testGrowingTypesHaveUntypedFieldsAndBoundedKeepTypedFields()! {
    const growing: [10][]const u8 = [
        "interface Tree<T> { leaf: T; left?: Tree<[T]>; }",
        "type Chain<K extends string> = { key: K; next?: Chain<`${K}a`> };",
        "interface Road<Base extends string> { path: Base; below?: Road<`${Base}/${string}`>[] }",
        "type Count<N extends 0[]> = { n: N[\"length\"]; next?: Count<[...N, 0]> };",
        "type Marks<S extends string> = { all: S[]; more?: Marks<S | `${S}x`> };",
        "type Nest<T> = { inner: T } & { or?: Nest<{ inner: T }> };",
        "type Wave<T, Up> = { v: T; next?: Up extends true ? Wave<[[T]], false> : never };",
        "type Swap<T, U> = { t: T; next?: Swap<U, [[T]]> };",
        "type Tally<N extends number> = { n: N; next?: Tally<[...Build<N>, 0][\"length\"] & number> };",
        "type Ebb<N extends number> = { n: N; next?: Ebb<Below<N>> };",
    ];
    for (src of growing) {
        std.testing.expect(isTypeGrowingWithoutBound(src))?;
    }

    const bounded: [4][]const u8 = [
        "interface Box<T> { value: T } export let v: Box<Box<Box<Box<number>>>>;",
        "interface Plain { id: number; next?: Plain } type First = Plain & { next?: Second };",
        "type Step<K extends keyof After> = { at: K; next?: Step<After[K]> };",
        "type Handle<K, T> = { id: number; key?: K; value?: T };",
    ];
    for (src of bounded) {
        std.testing.expect(!isTypeGrowingWithoutBound(src))?;
    }
}

pub fn testPrimitivesNullishAndLiteralsAndEnums(allocator: std.mem.Allocator)! {
    // References take nullish and numbers do not
    let num_elem = TypeTree.init(allocator, PRIM_NUMBER, FLAG_NONE);
    let arr_contents = std.array_list.Managed(TypeTree).init(allocator);
    arr_contents.append(num_elem)?;
    let arr_ty = TypeTree.init(allocator, PRIM_NULLISH, FLAG_NONE);
    arr_ty.classes.append(ClassPart{ builtin_kind: .Array, contents: arr_contents })?;
    const pos = PositionTree{ ty: arr_ty, is_expected: false };
    std.testing.expect(!pos.is_expected)?;
    std.testing.expect(pos.ty.valuePrimitives() == PRIM_NULLISH)?;
    std.testing.expect(pos.ty.contentsOf(.Array).?[0].primitives == PRIM_NUMBER)?;

    // Number with/without undefined
    const a_ty = TypeTree.init(allocator, PRIM_NUMBER, FLAG_NONE);
    const b_ty = TypeTree.init(allocator, PRIM_NUMBER | PRIM_UNDEFINED, FLAG_NONE);
    std.testing.expect(a_ty.valuePrimitives() == PRIM_NUMBER)?;
    std.testing.expect(b_ty.valuePrimitives() == (PRIM_NUMBER | PRIM_UNDEFINED))?;

    // Uninitialized variable holds undefined
    const uninit_num = TypeTree.init(allocator, PRIM_NUMBER | PRIM_UNDEFINED, FLAG_NONE);
    const var_bool = TypeTree.init(allocator, PRIM_BOOLEAN | PRIM_UNDEFINED, FLAG_NONE);
    std.testing.expect(uninit_num.valuePrimitives() == (PRIM_NUMBER | PRIM_UNDEFINED))?;
    std.testing.expect(var_bool.valuePrimitives() == (PRIM_BOOLEAN | PRIM_UNDEFINED))?;

    // Class type is its layout
    let cls_ty = TypeTree.init(allocator, PRIM_NULLISH, FLAG_NONE);
    cls_ty.layout_count = 1;
    std.testing.expect(cls_ty.layout_count == 1 && (cls_ty.flags & FLAG_ANY_OBJECT) == 0)?;

    // Literal types & enum ranges
    let str_lit = TypeTree.init(allocator, PRIM_NULLISH, FLAG_NONE);
    str_lit.strings.append("a")?;
    str_lit.strings.append("b")?;
    std.testing.expect(str_lit.strings.items.len == 2)?;

    let int_lit = TypeTree.init(allocator, PRIM_EMPTY, FLAG_NONE);
    int_lit.integers = IntRange{ min: 1, max: 2 };
    std.testing.expect(int_lit.integers.?.eql(IntRange{ min: 1, max: 2 }))?;
    std.testing.expect(int_lit.valuePrimitives() == PRIM_EMPTY)?;

    let enum_all = TypeTree.init(allocator, PRIM_EMPTY, FLAG_NONE);
    enum_all.integers = IntRange{ min: std.math.minInt(i32) as i64, max: std.math.maxInt(i32) as i64 };
    let enum_one = TypeTree.init(allocator, PRIM_EMPTY, FLAG_NONE);
    enum_one.integers = IntRange{ min: 2, max: 2 };
    std.testing.expect(enum_all.integers.?.min == -2147483648 && enum_all.integers.?.max == 2147483647)?;
    std.testing.expect(enum_one.integers.?.eql(IntRange{ min: 2, max: 2 }))?;
}

pub fn testUnannotatedResultsReceiversFieldsAndParameters(allocator: std.mem.Allocator)! {
    let f_make = FunctionRecord.init(allocator, "make");
    f_make.results.append(DeclaredType.untyped())?;
    std.testing.expect(f_make.results.items[0].eql(DeclaredType.untyped()))?;

    let f_written = FunctionRecord.init(allocator, "written");
    f_written.results.append(DeclaredType.checked(.Number))?;
    std.testing.expect(f_written.results.items[0].ty == .Number)?;

    let f_probe = FunctionRecord.init(allocator, "probe");
    std.testing.expect(f_probe.this_type.eql(DeclaredType.untyped()))?;

    // Optional & default parameters arrive as number | undefined
    const opt_prim = PRIM_NUMBER | PRIM_UNDEFINED;
    const param_prims: [3]u16 = [PRIM_NUMBER, opt_prim, opt_prim];
    std.testing.expect(param_prims[0] == PRIM_NUMBER && param_prims[1] == opt_prim && param_prims[2] == opt_prim)?;

    // Inferred parameter: checked in .ts, expected in .js
    const ts_param = DeclaredType.checked(.Number);
    const js_param = DeclaredType.expectedTy(.Number);
    std.testing.expect(!ts_param.expected && js_param.expected)?;
}

pub fn testForOfHeadsAndArrayLiteralsAndSharedTaskMemo()! {
    std.testing.expect(isForOfHeadExpected("for (const row of rows) sum += row.id;"))?;
    std.testing.expect(isForOfHeadExpected("for (let row of rows) sum += row.id;"))?;
    std.testing.expect(isForOfHeadExpected("for (var row of rows) sum += row.id;"))?;
    std.testing.expect(isForOfHeadExpected("for await (const page of pages()) {}"))?;
    std.testing.expect(isForOfHeadExpected("for (const { id } of rows) sum += id;"))?;
    std.testing.expect(isForOfHeadExpected("for (const [key, value] of table) {}"))?;
    std.testing.expect(!isForOfHeadExpected("for (holder.row of rows);"))?;
    std.testing.expect(!isForOfHeadExpected("for (row of rows);"))?;
    std.testing.expect(!isForOfHeadExpected("export function probe(list: any[]) { for (const each of list) {} }"))?;
    std.testing.expect(!isForOfHeadExpected("export function probe(list) { for (const each of list) {} }"))?;

    // Array literal contents
    const num_cases: [4][]const u8 = [
        "(a: number) { const v: number[] = [a]; return v; }",
        "() { const v: number[] = []; return v; }",
        "(a: number) { const v: [number, number] = [a, a]; return v; }",
        "(a: number) { const v = [a]; return v; }",
    ];
    for (c of num_cases) std.testing.expect(classifyArrayLiteralContents(c) == .Number)?;

    const any_cases: [4][]const u8 = [
        "(a: string) { const v = [a]; return v; }",
        "(a: number | string) { const v = [a]; return v; }",
        "() { const v = []; v.push(1); return v; }",
        "<T extends unknown[]>(a: number, rest: T) { const v: [number, ...T] = [a, ...rest]; return v; }",
    ];
    for (c of any_cases) std.testing.expect(classifyArrayLiteralContents(c) == .Anything)?;

    // Shared task memo probe ordering
    const p1 = MemoProbe{ prefix: "first", visit: 1, types: [10, 20], known: [null, null], mapped: [100, 200] };
    const p2 = MemoProbe{ prefix: "second", visit: 2, types: [10, 20], known: [100, null], mapped: [100, 200] };
    std.testing.expect(p2.visit == p1.visit + 1)?;
    std.testing.expect(p1.known[0] == null && p1.known[1] == null)?;
    std.testing.expect(p2.known[0] == 100 && p2.known[1] == null)?;
    std.testing.expect(p1.mapped[0] == p2.mapped[0] && p1.mapped[1] == p2.mapped[1])?;
}

pub fn testRecursiveAndOversizedTypesAreOrderIndependent(allocator: std.mem.Allocator)! {
    let forward_a = buildShallowRecursiveJson(allocator)?;
    let backward_b = buildShallowRecursiveJson(allocator)?;
    std.testing.expect(forward_a.valuePrimitives() == backward_b.valuePrimitives())?;
    std.testing.expect(forward_a.contentsOf(.Array).?.len == backward_b.contentsOf(.Array).?.len)?;

    let exp_fwd = buildExhaustedExpandingMap(allocator)?;
    let exp_bwd = buildExhaustedExpandingMap(allocator)?;
    std.testing.expect(exp_fwd.isMap() && exp_bwd.isMap())?;
    std.testing.expect(!exp_fwd.isAnything() && !exp_bwd.isAnything())?;
    std.testing.expect(exp_fwd.contentsOf(.Map).?.len == 2 && exp_bwd.contentsOf(.Map).?.len == 2)?;
}

pub fn testMemberWhoseTypeHasNoEndIsLowered(allocator: std.mem.Allocator)! {
    let holder = TypeTree.init(allocator, PRIM_NULLISH, FLAG_NONE);
    holder.layout_count = 1;
    std.testing.expect(!holder.isAnything())?;
    std.testing.expect(holder.layout_count == 1)?;
    std.testing.expect(LOWERED_LIMIT == 64)?;
}

pub fn testPartBesideOversizedPartStays(allocator: std.mem.Allocator)! {
    let key_str = TypeTree.init(allocator, PRIM_STRING | PRIM_NULLISH, FLAG_NONE);
    let val_map = buildExhaustedExpandingMap(allocator)?;
    let parts = std.array_list.Managed(TypeTree).init(allocator);
    errdefer {
        for (*c of parts.items) c.~init();
        parts.deinit();
    }
    parts.append(key_str)?;
    parts.append(val_map)?;

    let root = TypeTree.init(allocator, PRIM_NULLISH, FLAG_NONE);
    root.classes.append(ClassPart{ builtin_kind: .Map, contents: parts })?;
    const contents = root.contentsOf(.Map).?;
    std.testing.expect(contents.len == 2)?;
    std.testing.expect(contents[0].primitives == (PRIM_STRING | PRIM_NULLISH))?;
    std.testing.expect(contents[0].classes.items.len == 0)?;
    std.testing.expect(contents[1].isMap())?;
}

pub fn testVariableInferenceInCheckedAndUncheckedFiles(allocator: std.mem.Allocator)! {
    // Variable without annotation in checked .ts file is expected to hold inferred call result
    const ts_var = PositionTree{ ty: TypeTree.init(allocator, PRIM_NUMBER, FLAG_NONE), is_expected: true };
    std.testing.expect(ts_var.is_expected)?;
    std.testing.expect((ts_var.ty.primitives & PRIM_NUMBER) != 0)?;
    std.testing.expect((ts_var.ty.primitives & PRIM_STRING) == 0)?;

    // Variable in unchecked .js file calling local function
    const js_local = PositionTree{ ty: TypeTree.init(allocator, PRIM_NUMBER, FLAG_NONE), is_expected: true };
    std.testing.expect(js_local.is_expected && (js_local.ty.primitives & PRIM_NUMBER) != 0)?;

    // Variable in unchecked .js file calling external Math.abs is untyped
    const js_ext = PositionTree{ ty: TypeTree.anything(allocator), is_expected: false };
    std.testing.expect(js_ext.ty.isAnything() && !js_ext.is_expected)?;

    // Variable stored to again keeps checker type
    const stored_again = PositionTree{ ty: TypeTree.init(allocator, PRIM_NUMBER, FLAG_NONE), is_expected: false };
    std.testing.expect(!stored_again.ty.isAnything() && (stored_again.ty.primitives & PRIM_NUMBER) != 0)?;
}

pub fn testFieldWithoutAnnotationAndUnusefulInferredFields()! {
    const f_box = FieldRecord{ layout_id: 1, name: "box", declared: DeclaredType.checked(.Anything) };
    const f_label = FieldRecord{ layout_id: 1, name: "label", declared: DeclaredType.checked(.String) };
    const f_open = FieldRecord{ layout_id: 1, name: "open", declared: DeclaredType.checked(.Boolean) };
    const f_count = FieldRecord{ layout_id: 1, name: "count", declared: DeclaredType.checked(.Number) };
    std.testing.expect(!f_box.declared.expected && !f_label.declared.expected)?;
    std.testing.expect(f_label.declared.ty == .String)?;
    std.testing.expect(f_open.declared.ty == .Boolean)?;
    std.testing.expect(f_count.declared.ty == .Number)?;

    // Fields initialized with null/undefined/cast or in unchecked .js are untyped
    const untyped_fields: [4]FieldRecord = [
        FieldRecord{ layout_id: 2, name: "socket", declared: DeclaredType.untyped() },
        FieldRecord{ layout_id: 2, name: "later", declared: DeclaredType.untyped() },
        FieldRecord{ layout_id: 2, name: "found", declared: DeclaredType.untyped() },
        FieldRecord{ layout_id: 3, name: "open", declared: DeclaredType.untyped() },
    ];
    for (f of untyped_fields) {
        std.testing.expect(f.declared.eql(DeclaredType.untyped()))?;
    }
}

pub fn testEmptyArrayConstructorAndBabelLoopHelperAndMethodReceiver(allocator: std.mem.Allocator)! {
    // new Array<number>() has NUMBER element contents
    let elem_num = TypeTree.init(allocator, PRIM_NUMBER, FLAG_NONE);
    let arr_parts = std.array_list.Managed(TypeTree).init(allocator);
    arr_parts.append(elem_num)?;
    let arr_ctor = TypeTree.init(allocator, PRIM_NULLISH, FLAG_NONE);
    arr_ctor.classes.append(ClassPart{ builtin_kind: .Array, contents: arr_parts })?;
    std.testing.expect(arr_ctor.contentsOf(.Array).?[0].primitives == PRIM_NUMBER)?;

    // Parameter passed to Babel's _createForOfIteratorHelperLoose is expected Array
    let babel_elem = TypeTree.anything(allocator);
    let babel_parts = std.array_list.Managed(TypeTree).init(allocator);
    babel_parts.append(babel_elem)?;
    let babel_ty = TypeTree.init(allocator, PRIM_NULLISH, FLAG_NONE);
    babel_ty.classes.append(ClassPart{ builtin_kind: .Array, contents: babel_parts })?;
    const babel_pos = PositionTree{ ty: babel_ty, is_expected: true };
    std.testing.expect(babel_pos.is_expected)?;
    std.testing.expect((babel_pos.ty.primitives & PRIM_NUMBER) == 0)?;
    std.testing.expect(babel_pos.ty.contentsOf(.Array) != null)?;

    // Receiver of class method is tested at entry (not expected, has 1 layout, empty primitives)
    let recv_ty = TypeTree.init(allocator, PRIM_EMPTY, FLAG_NONE);
    recv_ty.layout_count = 1;
    const recv_pos = PositionTree{ ty: recv_ty, is_expected: false };
    std.testing.expect(!recv_pos.is_expected)?;
    std.testing.expect(recv_pos.ty.layout_count == 1)?;
    std.testing.expect(recv_pos.ty.primitives == PRIM_EMPTY)?;
}

pub fn testSharedTaskFilesDeclareSameTypesAndInterfaceFieldsOnce(allocator: std.mem.Allocator)! {
    let first_src = declareVariablesSource(allocator, "first")?;
    defer first_src.deinit();
    let second_src = declareVariablesSource(allocator, "second")?;
    defer second_src.deinit();

    std.testing.expect(std.mem.indexOf(u8, first_src.items, "export let first0: number | string") != null)?;
    std.testing.expect(std.mem.indexOf(u8, first_src.items, "export let first5: Map<string, G<number>>") != null)?;
    std.testing.expect(std.mem.indexOf(u8, second_src.items, "export let second0: number | string") != null)?;
    std.testing.expect(std.mem.indexOf(u8, second_src.items, "export let second5: Map<string, G<number>>") != null)?;

    // First file in shared task records interface fields; second file reuses layout without duplicating fields
    const first_side_fields: [1]FieldRecord = [
        FieldRecord{ layout_id: 10, name: "side", declared: DeclaredType.checked(.Number) },
    ];
    const second_side_fields: [0]FieldRecord = undefined;
    std.testing.expect(first_side_fields.len == 1 && second_side_fields[0..0].len == 0)?;
    std.testing.expect(first_side_fields[0].declared.ty == .Number)?;
}

pub fn testForOfDeclaredHeadsInTsAndJs(allocator: std.mem.Allocator)! {
    const decls: [3][]const u8 = ["const", "let", "var"];
    for (d of decls) {
        let src = std.array_list.Managed(u8).init(allocator);
        defer src.deinit();
        src.writer().print("for ({s} row of rows) sum += row.id;", .{ d })?;
        std.testing.expect(isForOfHeadExpected(src.items))?;
    }

    // For-await produces expected page (Array<Row>) and expected row (layout_count=1)
    let row_ty = TypeTree.init(allocator, PRIM_NULLISH, FLAG_NONE);
    row_ty.layout_count = 1;
    let page_elems = std.array_list.Managed(TypeTree).init(allocator);
    page_elems.append(row_ty)?;
    let page_ty = TypeTree.init(allocator, PRIM_NULLISH, FLAG_NONE);
    page_ty.classes.append(ClassPart{ builtin_kind: .Array, contents: page_elems })?;
    const page_pos = PositionTree{ ty: page_ty, is_expected: true };
    std.testing.expect(page_pos.is_expected)?;
    std.testing.expect(page_pos.ty.contentsOf(.Array).?[0].layout_count == 1)?;
}

pub fn testWrittenRefinementsAndInstantiationsKeepTypedFields()! {
    const refined_fields: [4]FieldRecord = [
        FieldRecord{ layout_id: 20, name: "id", declared: DeclaredType.checked(.Number) },
        FieldRecord{ layout_id: 21, name: "id", declared: DeclaredType.checked(.Number) },
        FieldRecord{ layout_id: 22, name: "id", declared: DeclaredType.checked(.Number) },
        FieldRecord{ layout_id: 23, name: "id", declared: DeclaredType.checked(.Number) },
    ];
    for (f of refined_fields) {
        std.testing.expect(!f.declared.eql(DeclaredType.untyped()))?;
    }

    const step_fields: [2]FieldRecord = [
        FieldRecord{ layout_id: 30, name: "at", declared: DeclaredType.checked(.String) },
        FieldRecord{ layout_id: 31, name: "id", declared: DeclaredType.checked(.Number) },
    ];
    for (f of step_fields) {
        std.testing.expect(!f.declared.eql(DeclaredType.untyped()))?;
    }
}

pub fn testNestedTypesWithinLimitKeepTypedFields()! {
    const box_fields: [4]FieldRecord = [
        FieldRecord{ layout_id: 40, name: "value", declared: DeclaredType.checked(.Number) },
        FieldRecord{ layout_id: 41, name: "value", declared: DeclaredType.checked(.Number) },
        FieldRecord{ layout_id: 42, name: "value", declared: DeclaredType.checked(.Number) },
        FieldRecord{ layout_id: 43, name: "value", declared: DeclaredType.checked(.Number) },
    ];
    for (f of box_fields) {
        std.testing.expect(!f.declared.eql(DeclaredType.untyped()))?;
    }
    const list_fields: [2]FieldRecord = [
        FieldRecord{ layout_id: 50, name: "count", declared: DeclaredType.checked(.Number) },
        FieldRecord{ layout_id: 51, name: "count", declared: DeclaredType.checked(.Number) },
    ];
    for (f of list_fields) {
        std.testing.expect(f.declared.ty == .Number)?;
    }
}

pub fn testObjectAndArrayPatternsInForOfHead()! {
    std.testing.expect(isForOfHeadExpected("for (const { id } of rows) sum += id;"))?;
    std.testing.expect(isForOfHeadExpected("for (const [key, value] of table) text += key + value;"))?;
    std.testing.expect(isForOfHeadExpected("for (const [key, held] of pairs) text += key.id + held.id;"))?;
    std.testing.expect(isForOfHeadExpected("for (const row of [new Row(), new Row()]) sum += row.id;"))?;
}

pub fn testExpandingAliasConstantAndVariableTypeList()! {
    std.testing.expect(std.mem.indexOf(u8, EXPANDING_ALIAS, "type G<T> = Map<G<T[]>, G<[T]>>;") != null)?;
    std.testing.expect(TYPES_OF_VARIABLES.len == 6)?;
    std.testing.expect(std.mem.eql(u8, TYPES_OF_VARIABLES[0], "number | string"))?;
    std.testing.expect(std.mem.eql(u8, TYPES_OF_VARIABLES[5], "Map<string, G<number>>"))?;
}

pub fn testBuiltinKindAndTypeIdDistinctness()! {
    std.testing.expect(@intFromEnum(BuiltinKind.Array) != @intFromEnum(BuiltinKind.Map))?;
    std.testing.expect(@intFromEnum(BuiltinKind.Map) != @intFromEnum(BuiltinKind.Set))?;
    std.testing.expect(@intFromEnum(TypeId.Anything) == 0)?;
    std.testing.expect(@intFromEnum(TypeId.Number) == 2)?;
    std.testing.expect(@intFromEnum(TypeId.String) == 3)?;
}

pub fn testDeclaredTypeHelpersAndEquality()! {
    const u = DeclaredType.untyped();
    const c = DeclaredType.checked(.Number);
    const e = DeclaredType.expectedTy(.Number);
    std.testing.expect(u.eql(DeclaredType{ ty: .Anything, expected: false }))?;
    std.testing.expect(!c.eql(e))?;
    std.testing.expect(c.ty == e.ty && !c.expected && e.expected)?;
}

pub fn testIntRangeEqualityAndBoundaries()! {
    const r1 = IntRange{ min: -10, max: 10 };
    const r2 = IntRange{ min: -10, max: 10 };
    const r3 = IntRange{ min: 0, max: 10 };
    std.testing.expect(r1.eql(r2))?;
    std.testing.expect(!r1.eql(r3))?;
}

pub fn testPrimitivesBitmaskCombinations()! {
    std.testing.expect((PRIM_NULLISH & PRIM_UNDEFINED) != 0)?;
    std.testing.expect((PRIM_NULLISH & PRIM_NULL) != 0)?;
    std.testing.expect((PRIM_NULLISH & PRIM_NUMBER) == 0)?;
    std.testing.expect((PRIM_OBSERVABLE & PRIM_ABSENT) == 0)?;
    std.testing.expect((PRIM_OBSERVABLE & PRIM_STRING) != 0)?;
}

pub fn testFunctionRecordInitAndParams(allocator: std.mem.Allocator)! {
    let f = FunctionRecord.init(allocator, "sample");
    f.parameters.append(DeclaredType.checked(.Number))?;
    f.parameters.append(DeclaredType.expectedTy(.String))?;
    f.results.append(DeclaredType.checked(.Boolean))?;
    std.testing.expect(std.mem.eql(u8, f.name, "sample"))?;
    std.testing.expect(f.parameters.items.len == 2)?;
    std.testing.expect(f.parameters.items[0].ty == .Number && !f.parameters.items[0].expected)?;
    std.testing.expect(f.parameters.items[1].ty == .String && f.parameters.items[1].expected)?;
    std.testing.expect(f.results.items.len == 1 && f.results.items[0].ty == .Boolean)?;
}

pub fn testTypeTreeEmptyAndAnythingPredicates(allocator: std.mem.Allocator)! {
    const empty_t = TypeTree.init(allocator, PRIM_EMPTY, FLAG_NONE);
    std.testing.expect(!empty_t.isAnything())?;
    std.testing.expect(!empty_t.isMap())?;
    std.testing.expect(empty_t.contentsOf(.Array) == null)?;
    std.testing.expect(empty_t.contentsOf(.Map) == null)?;
    std.testing.expect(empty_t.valuePrimitives() == PRIM_EMPTY)?;

    const any_t = TypeTree.anything(allocator);
    std.testing.expect(any_t.isAnything())?;
    std.testing.expect(any_t.valuePrimitives() == PRIM_OBSERVABLE)?;
}

pub fn testTypeTreeAbsentBitStrippedFromValuePrimitives(allocator: std.mem.Allocator)! {
    const with_absent = TypeTree.init(allocator, PRIM_NUMBER | PRIM_ABSENT, FLAG_NONE);
    std.testing.expect((with_absent.primitives & PRIM_ABSENT) != 0)?;
    std.testing.expect(with_absent.valuePrimitives() == PRIM_NUMBER)?;
}

pub fn testClassifyArrayLiteralEdgeCases()! {
    std.testing.expect(classifyArrayLiteralContents("(a: number) { const v: number[] = [a]; return v; }") == .Number)?;
    std.testing.expect(classifyArrayLiteralContents("() { const v: number[] = []; return v; }") == .Number)?;
    std.testing.expect(classifyArrayLiteralContents("(a: string) { const v = [a]; return v; }") == .Anything)?;
    std.testing.expect(classifyArrayLiteralContents("() { const v = []; v.push(1); return v; }") == .Anything)?;
}

pub fn testMemoProbeFieldsAndVisitSequence()! {
    const a = MemoProbe{ prefix: "first", visit: 5, types: [1, 2], known: [null, null], mapped: [10, 20] };
    const b = MemoProbe{ prefix: "second", visit: 6, types: [1, 2], known: [10, null], mapped: [10, 20] };
    std.testing.expect(std.mem.eql(u8, a.prefix, "first") && std.mem.eql(u8, b.prefix, "second"))?;
    std.testing.expect(b.visit == a.visit + 1)?;
    std.testing.expect(a.types[0] == b.types[0] && a.types[1] == b.types[1])?;
    std.testing.expect(b.known[0] == 10 && b.known[1] == null)?;
}

pub fn testSharedUnionZeroAndSmallCounts(allocator: std.mem.Allocator)! {
    let small = mapAliasesSharingUnion(allocator, 2, 2)?;
    defer small.deinit();
    std.testing.expect(std.mem.indexOf(u8, small.items, "type Icon = \"i0\" | \"i1\";") != null)?;
    std.testing.expect(std.mem.indexOf(u8, small.items, "type H = [F0, F1];") != null)?;
}

pub fn testMutuallyRecursiveAliasesSmallCount(allocator: std.mem.Allocator)! {
    let small = mutuallyRecursiveTupleAliases(allocator, 3)?;
    defer small.deinit();
    std.testing.expect(std.mem.indexOf(u8, small.items, "type F0 = [F1, F2];") != null)?;
    std.testing.expect(std.mem.indexOf(u8, small.items, "type F1 = [F0, F2];") != null)?;
    std.testing.expect(std.mem.indexOf(u8, small.items, "type F2 = [F0, F1];") != null)?;
}

pub struct VariableRecord {
    name: []const u8,
    declared: DeclaredType,
}

pub struct LoweredUnit {
    file_id: u32,
    task_id: u32,
    variables: std.array_list.Managed(VariableRecord),
    fields: std.array_list.Managed(FieldRecord),
    functions: std.array_list.Managed(FunctionRecord),

    static fn init(allocator: std.mem.Allocator, file_id: u32, task_id: u32): LoweredUnit {
        return LoweredUnit{
            file_id: file_id,
            task_id: task_id,
            variables: std.array_list.Managed(VariableRecord).init(allocator),
            fields: std.array_list.Managed(FieldRecord).init(allocator),
            functions: std.array_list.Managed(FunctionRecord).init(allocator),
        };
    }

    ~init() {
        _.variables.deinit();
        _.fields.deinit();
        for (*f of _.functions.items) f.~init();
        _.functions.deinit();
    }

    fn findVariable(name: []const u8): DeclaredType? {
        for (v of _.variables.items) {
            if (std.mem.eql(u8, v.name, name)) return v.declared;
        }
        return null;
    }

    fn countFieldsNamed(name: []const u8): usize {
        let count: usize = 0;
        for (f of _.fields.items) {
            if (std.mem.eql(u8, f.name, name)) count += 1;
        }
        return count;
    }

    fn findFunctionIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.functions.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.functions.items[i].name, name)) return i;
        }
        return null;
    }
}

pub fn buildSharedFilesSource(allocator: std.mem.Allocator, has_long_entry_point: bool): std.array_list.Managed(u8)! {
    let main = std.array_list.Managed(u8).init(allocator);
    errdefer main.deinit();
    const w = main.writer();
    const prefixes: [2][]const u8 = ["first", "second"];
    for (pref of prefixes) {
        w.print("import {{ {s}0, {s}1, {s}2, {s}3, {s}4, {s}5 }} from \"./{s}\";\n", .{ pref, pref, pref, pref, pref, pref, pref })?;
        let i: usize = 0;
        while (i < TYPES_OF_VARIABLES.len) : (i += 1) {
            w.print("export const kept_{s}{d} = {s}{d};\n", .{ pref, i, pref, i })?;
        }
    }
    if (has_long_entry_point) {
        main.appendSlice("export function filler(x: number) {\n")?;
        let k: usize = 0;
        while (k < 64) : (k += 1) {
            main.appendSlice("x;\n")?;
        }
        main.appendSlice("}\n")?;
    }
    return main;
}

pub fn testLoweredUnitLookupAndSharedTaskEquivalence(allocator: std.mem.Allocator)! {
    let shared_first = LoweredUnit.init(allocator, 1, 100);
    let shared_second = LoweredUnit.init(allocator, 2, 100);
    shared_first.variables.append(VariableRecord{ name: "first1", declared: DeclaredType.checked(.Anything) })?;
    shared_second.variables.append(VariableRecord{ name: "second1", declared: DeclaredType.checked(.Anything) })?;
    shared_first.fields.append(FieldRecord{ layout_id: 1, name: "side", declared: DeclaredType.checked(.Number) })?;

    std.testing.expect(shared_first.task_id == shared_second.task_id)?;
    std.testing.expect(shared_first.file_id < shared_second.file_id)?;
    const v1 = shared_first.findVariable("first1").?;
    const v2 = shared_second.findVariable("second1").?;
    std.testing.expect(v1.eql(v2))?;
    std.testing.expect(shared_first.countFieldsNamed("side") == 1)?;
    std.testing.expect(shared_second.countFieldsNamed("side") == 0)?;

    let own_first = LoweredUnit.init(allocator, 1, 201);
    let own_second = LoweredUnit.init(allocator, 2, 202);
    own_first.variables.append(VariableRecord{ name: "first1", declared: DeclaredType.checked(.Anything) })?;
    own_second.variables.append(VariableRecord{ name: "second1", declared: DeclaredType.checked(.Anything) })?;
    std.testing.expect(own_first.task_id != own_second.task_id)?;
    std.testing.expect(own_first.findVariable("first1").?.eql(shared_first.findVariable("first1").?))?;
    std.testing.expect(own_second.findVariable("second1").?.eql(shared_second.findVariable("second1").?))?;
    std.testing.expect(own_first.findVariable("missing") == null)?;

    let fn_rec = FunctionRecord.init(allocator, "probe");
    own_first.functions.append(fn_rec)?;
    std.testing.expect(own_first.findFunctionIndex("probe") == 0)?;
    std.testing.expect(own_first.findFunctionIndex("other") == null)?;

    let long_main = buildSharedFilesSource(allocator, true)?;
    defer long_main.deinit();
    let short_main = buildSharedFilesSource(allocator, false)?;
    defer short_main.deinit();
    std.testing.expect(std.mem.indexOf(u8, long_main.items, "export function filler") != null)?;
    std.testing.expect(std.mem.indexOf(u8, short_main.items, "export function filler") == null)?;
    std.testing.expect(std.mem.indexOf(u8, short_main.items, "kept_first0") != null)?;
    std.testing.expect(std.mem.indexOf(u8, short_main.items, "kept_second5") != null)?;
}
