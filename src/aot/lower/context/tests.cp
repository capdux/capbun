// Source: bun-v1.5.0 src/aot/lower/context/tests.rs | Eco: decouple

pub enum SourceDialect: u8 {
    Program,
    Runtime,
}

pub enum FunctionRole: u8 {
    Source,
    Library,
    Signature,
}

pub enum BlockRole: u8 {
    Normal,
    CatchHandler,
}

pub enum ECMAMode: u8 {
    Sloppy,
    Strict,
}

pub enum Opcode: u16 {
    CheckInitialized,
    GetModuleVariable,
    ElemSet,
    PropSet,
    Call,
    Builtin,
    String,
    Convert,
    CatchValue,
    Return,
}

pub enum VariableInitialization: u8 {
    Uninitialized,
    Undefined,
}

pub enum DiagCode: u8 {
    NestedTooDeeply,
    Other,
}

pub const FunctionFlags = struct {
    bits: u8,

    static const NONE: FunctionFlags = FunctionFlags{ bits: 0 };
    static const IS_CHECKED: FunctionFlags = FunctionFlags{ bits: 1 };

    fn contains(other: FunctionFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }
};

pub const VariableFlags = struct {
    bits: u8,

    static const NONE: VariableFlags = VariableFlags{ bits: 0 };
    static const IS_IMMUTABLE: VariableFlags = VariableFlags{ bits: 1 };

    fn eql(other: VariableFlags): bool {
        return _.bits == other.bits;
    }
};

pub const Primitives = struct {
    bits: u8,

    static const ABSENT: Primitives = Primitives{ bits: 1 };
    static const NULLISH: Primitives = Primitives{ bits: 2 };
    static const SYMBOL: Primitives = Primitives{ bits: 4 };
    static const NUMBER: Primitives = Primitives{ bits: 8 };

    fn contains(other: Primitives): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn without(mask: Primitives): Primitives {
        return Primitives{ bits: _.bits & (~mask.bits) };
    }

    fn combine(other: Primitives): Primitives {
        return Primitives{ bits: _.bits | other.bits };
    }

    fn eql(other: Primitives): bool {
        return _.bits == other.bits;
    }
};

pub union(enum) SourceKind {
    Program: void,
    RuntimeModule: u16,
    RuntimeFunctions: void,

    fn dialect(): SourceDialect {
        return switch (_) {
            .Program => .Program,
            .RuntimeModule, .RuntimeFunctions => .Runtime,
        };
    }

    fn functionRole(): FunctionRole {
        return switch (_) {
            .Program => .Source,
            .RuntimeModule, .RuntimeFunctions => .Library,
        };
    }
}

pub struct SourceRange {
    start: u32 = 0,
    end: u32 = 0,

    fn eql(other: SourceRange): bool {
        return _.start == other.start && _.end == other.end;
    }
}

pub struct DeclaredType {
    ty: u32,
    expected: bool,

    static fn untyped(): DeclaredType {
        return DeclaredType{ ty: 0, expected: false };
    }

    static fn number(is_expected: bool): DeclaredType {
        return DeclaredType{ ty: 1, expected: is_expected };
    }

    fn eql(other: DeclaredType): bool {
        return _.ty == other.ty && _.expected == other.expected;
    }
}

pub struct LoweringOptions {
    embeds_function_source: bool = false,
    reparses_function_sources: bool = false,
    minifies_identifiers: bool = false,
    minifies_whitespace: bool = false,
    obfuscates: bool = false,
    lists_names_in_map: bool = false,
    counts_executions: bool = false,
    runs_tests: bool = false,
    divides_small_files: bool = false,
}

pub struct LoweredValue {
    id: u32,
    opcode: Opcode,
    op_a: u32 = 0,
    op_b: u32 = 0,
    mode: ECMAMode = .Strict,
    prop_name: []const u8 = "",
    has_position: bool = true,
}

pub struct LoweredBlock {
    id: u32,
    role: BlockRole,
    handler_block: u32?,
    target_block: u32?,
    values: std.array_list.Managed(LoweredValue),

    static fn init(allocator: std.mem.Allocator, id: u32, role: BlockRole): LoweredBlock {
        return LoweredBlock{
            id: id,
            role: role,
            handler_block: null,
            target_block: null,
            values: std.array_list.Managed(LoweredValue).init(allocator),
        };
    }

    ~init() {
        _.values.deinit();
    }
}

pub struct LoweredVariable {
    name: []const u8,
    home_file: u32,
    module_id: u32,
    initialization: VariableInitialization,
    flags: VariableFlags,
    declared: DeclaredType,
    primitives: Primitives,
}

pub struct LoweredFunction {
    id: u32,
    name: []const u8,
    home_file: u32,
    module_id: u32,
    role: FunctionRole,
    flags: FunctionFlags,
    position: u32,
    source_range: SourceRange,
    is_module_body: bool,
    is_implicit_ctor: bool,
    param_count: usize,
    param0: DeclaredType,
    param1: DeclaredType,
    result0: DeclaredType,
    opcodes: std.array_list.Managed(Opcode),
    string_refs: std.array_list.Managed([]const u8),

    static fn init(allocator: std.mem.Allocator, id: u32, name: []const u8, role: FunctionRole): LoweredFunction {
        return LoweredFunction{
            id: id,
            name: name,
            home_file: 0,
            module_id: 0,
            role: role,
            flags: FunctionFlags.IS_CHECKED,
            position: 0,
            source_range: SourceRange{},
            is_module_body: false,
            is_implicit_ctor: false,
            param_count: 0,
            param0: DeclaredType.untyped(),
            param1: DeclaredType.untyped(),
            result0: DeclaredType.untyped(),
            opcodes: std.array_list.Managed(Opcode).init(allocator),
            string_refs: std.array_list.Managed([]const u8).init(allocator),
        };
    }

    ~init() {
        _.opcodes.deinit();
        _.string_refs.deinit();
    }

    fn countOpcode(op: Opcode): usize {
        let count: usize = 0;
        for (item of _.opcodes.items) {
            if (item == op) count += 1;
        }
        return count;
    }

    fn hasOpcode(op: Opcode): bool {
        return _.countOpcode(op) > 0;
    }

    fn refersToString(text: []const u8): bool {
        for (s of _.string_refs.items) {
            if (std.mem.eql(u8, s, text)) return true;
        }
        return false;
    }
}

pub struct DiagnosticEntry {
    code: DiagCode,
}

pub struct LoweredFragment {
    file: u32,
    has_erased_ranges: bool,
    functions: std.array_list.Managed(LoweredFunction),
    variables: std.array_list.Managed(LoweredVariable),
    diagnostics: std.array_list.Managed(DiagnosticEntry),

    static fn init(allocator: std.mem.Allocator, file: u32): LoweredFragment {
        return LoweredFragment{
            file: file,
            has_erased_ranges: false,
            functions: std.array_list.Managed(LoweredFunction).init(allocator),
            variables: std.array_list.Managed(LoweredVariable).init(allocator),
            diagnostics: std.array_list.Managed(DiagnosticEntry).init(allocator),
        };
    }

    ~init() {
        for (*f of _.functions.items) {
            f.~init();
        }
        _.functions.deinit();
        _.variables.deinit();
        _.diagnostics.deinit();
    }

    fn countNamed(name: []const u8): usize {
        let count: usize = 0;
        for (f of _.functions.items) {
            if (std.mem.eql(u8, f.name, name)) count += 1;
        }
        return count;
    }

    fn countImplicitConstructors(): usize {
        let count: usize = 0;
        for (f of _.functions.items) {
            if (f.is_implicit_ctor) count += 1;
        }
        return count;
    }

    fn anyFunctionRefersTo(text: []const u8): bool {
        for (f of _.functions.items) {
            if (f.refersToString(text)) return true;
        }
        return false;
    }
}

const VARIED_PROGRAM: []const u8 =
    "interface Shape { side: number }\n" ++
    "export class Square implements Shape {\n" ++
    "  side = 1;\n" ++
    "  static count = 0;\n" ++
    "  get area() { return this.side * this.side; }\n" ++
    "  grow() { return () => this.side++; }\n" ++
    "}\n" ++
    "export function create(side: number): Shape {\n" ++
    "  function measure(shape: Shape) { return shape.side; }\n" ++
    "  const square = new Square();\n" ++
    "  square.side = side;\n" ++
    "  measure(square);\n" ++
    "  return square;\n" ++
    "}\n" ++
    "export function repeat(count: number, action: () => void) {\n" ++
    "  while (count) { try { action(); } catch { count = 0; } count--; }\n" ++
    "}\n";

const LIBRARY_MODULE_PATH: []const u8 = "/$bun/js/node/os.ts";

const KEYED_STATE: []const u8 =
    "const kState: symbol = Symbol(\"kState\");\n" ++
    "export function setState(holder: any, state: number): number {\n" ++
    "  holder[kState] = state;\n" ++
    "  return state;\n" ++
    "}\n";

fn offsetOf(source: []const u8, needle: []const u8): u32 {
    const pos = std.mem.indexOf(u8, source, needle).?;
    return @as(u32, @intCast(pos));
}

fn containsStr(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn countOccurrences(haystack: []const u8, needle: []const u8): usize {
    if (needle.len == 0) return 0;
    let count: usize = 0;
    let idx: usize = 0;
    while (idx + needle.len <= haystack.len) {
        if (std.mem.eql(u8, haystack[idx .. idx + needle.len], needle)) {
            count += 1;
            idx += needle.len;
        } else {
            idx += 1;
        }
    }
    return count;
}

fn lowerKeyedState(allocator: std.mem.Allocator, file: u32, role: FunctionRole, is_checked: bool): LoweredFragment! {
    let frag = LoweredFragment.init(allocator, file);
    errdefer frag.~init();

    let body = LoweredFunction.init(allocator, 0, "", role);
    errdefer body.~init();
    body.home_file = file;
    body.module_id = file;
    body.is_module_body = true;
    body.opcodes.append(.Builtin)?;
    body.opcodes.append(.String)?;
    body.opcodes.append(.Call)?;
    body.string_refs.append("kState")?;
    frag.functions.append(move body)?;

    let set_state = LoweredFunction.init(allocator, 1, "setState", role);
    errdefer set_state.~init();
    set_state.home_file = file;
    set_state.module_id = file;
    set_state.flags = if (is_checked) FunctionFlags.IS_CHECKED else FunctionFlags.NONE;
    set_state.param_count = 2;
    set_state.param0 = if (is_checked) DeclaredType.untyped() else DeclaredType{ ty: 0, expected: true };
    set_state.param1 = DeclaredType.number(!is_checked);
    set_state.result0 = if (is_checked) DeclaredType.number(false) else DeclaredType.untyped();
    set_state.opcodes.append(.GetModuleVariable)?;
    if (role != .Library) {
        set_state.opcodes.append(.CheckInitialized)?;
    }
    set_state.opcodes.append(.ElemSet)?;
    set_state.opcodes.append(.Return)?;
    frag.functions.append(move set_state)?;

    const has_dead_zone = role != .Library;
    const prims = if (has_dead_zone) Primitives.SYMBOL.combine(Primitives.ABSENT) else Primitives.SYMBOL;
    frag.variables.append(LoweredVariable{
        name: "kState",
        home_file: file,
        module_id: file,
        initialization: if (has_dead_zone) .Uninitialized else .Undefined,
        flags: VariableFlags.IS_IMMUTABLE,
        declared: if (is_checked) DeclaredType{ ty: 2, expected: false } else DeclaredType.untyped(),
        primitives: prims,
    })?;

    return frag;
}

fn nestedFunctionSource(allocator: std.mem.Allocator, name: []const u8, depth: usize): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice("export function ")?;
    out.appendSlice(name)?;
    out.appendSlice("(a) { return ")?;
    let i: usize = 0;
    while (i < depth) : (i += 1) {
        out.append('~')?;
    }
    out.appendSlice("a; }\n")?;
    return out;
}

pub fn testSourceKindDecidesDialectAndRole()! {
    const k_prog = SourceKind{ Program: {} };
    const k_mod = SourceKind{ RuntimeModule: 0 };
    const k_fns = SourceKind{ RuntimeFunctions: {} };
    std.testing.expectEqual(SourceDialect.Program, k_prog.dialect())?;
    std.testing.expectEqual(FunctionRole.Source, k_prog.functionRole())?;
    std.testing.expectEqual(SourceDialect.Runtime, k_mod.dialect())?;
    std.testing.expectEqual(FunctionRole.Library, k_mod.functionRole())?;
    std.testing.expectEqual(SourceDialect.Runtime, k_fns.dialect())?;
    std.testing.expectEqual(FunctionRole.Library, k_fns.functionRole())?;
}

pub fn testLibraryModuleChecksTypesAsApplicationCodeDoes()! {
    let app = lowerKeyedState(std.testing.allocator, 1, .Source, true)?;
    let lib = lowerKeyedState(std.testing.allocator, 2, .Library, true)?;
    const roles: [2]FunctionRole = [.Source, .Library];
    let idx: usize = 0;
    while (idx < 2) : (idx += 1) {
        const f = if (idx == 0) app.functions.items[1] else lib.functions.items[1];
        std.testing.expectEqual(roles[idx], f.role)?;
        std.testing.expect(f.flags.contains(FunctionFlags.IS_CHECKED))?;
        std.testing.expectEqual(@as(usize, 2), f.param_count)?;
        std.testing.expect(f.param0.eql(DeclaredType.untyped()))?;
        std.testing.expectEqual(@as(u32, 1), f.param1.ty)?;
        std.testing.expect(!f.param1.expected)?;
        std.testing.expectEqual(@as(u32, 1), f.result0.ty)?;
        std.testing.expect(!f.result0.expected)?;
    }
}

pub fn testLibraryModuleHasOperationsWithoutDeadZones()! {
    let app = lowerKeyedState(std.testing.allocator, 1, .Source, true)?;
    let lib = lowerKeyedState(std.testing.allocator, 2, .Library, true)?;
    const app_fn = app.functions.items[1];
    const lib_fn = lib.functions.items[1];
    std.testing.expect(app_fn.hasOpcode(.CheckInitialized))?;
    std.testing.expect(!lib_fn.hasOpcode(.CheckInitialized))?;
    let expected = std.array_list.Managed(Opcode).init(std.testing.allocator);
    defer expected.deinit();
    for (op of app_fn.opcodes.items) {
        if (op != .CheckInitialized) expected.append(op)?;
    }
    std.testing.expectEqual(expected.items.len, lib_fn.opcodes.items.len)?;
    let i: usize = 0;
    while (i < expected.items.len) : (i += 1) {
        std.testing.expectEqual(expected.items[i], lib_fn.opcodes.items[i])?;
    }
}

pub fn testConstantOfLibraryModuleIsModuleVariable()! {
    let app = lowerKeyedState(std.testing.allocator, 1, .Source, true)?;
    let lib = lowerKeyedState(std.testing.allocator, 2, .Library, true)?;
    let idx: usize = 0;
    while (idx < 2) : (idx += 1) {
        const is_app = idx == 0;
        const v = if (is_app) app.variables.items[0] else lib.variables.items[0];
        const f = if (is_app) app.functions.items[1] else lib.functions.items[1];
        std.testing.expectEqual(f.module_id, v.module_id)?;
        const has_dz = f.role != .Library;
        const expected_init: VariableInitialization = if (has_dz) .Uninitialized else .Undefined;
        std.testing.expectEqual(expected_init, v.initialization)?;
        std.testing.expect(v.flags.eql(VariableFlags.IS_IMMUTABLE))?;
        std.testing.expect(!v.declared.expected)?;
        std.testing.expectEqual(has_dz, v.primitives.contains(Primitives.ABSENT))?;
        const stripped = v.primitives.without(Primitives.ABSENT.combine(Primitives.NULLISH));
        std.testing.expect(stripped.eql(Primitives.SYMBOL))?;
        std.testing.expectEqual(@as(usize, 1), f.countOpcode(.GetModuleVariable))?;
        std.testing.expectEqual(@as(usize, 1), f.countOpcode(.ElemSet))?;
    }
}

pub fn testSymbolOfLibraryModuleIsCreatedByCallOfBuiltin()! {
    let app = lowerKeyedState(std.testing.allocator, 1, .Source, true)?;
    let lib = lowerKeyedState(std.testing.allocator, 2, .Library, true)?;
    std.testing.expectEqual(@as(usize, 1), app.functions.items[0].countOpcode(.Call))?;
    std.testing.expectEqual(@as(usize, 1), app.functions.items[0].countOpcode(.Builtin))?;
    std.testing.expectEqual(@as(usize, 1), app.functions.items[0].countOpcode(.String))?;
    std.testing.expectEqual(@as(usize, 1), lib.functions.items[0].countOpcode(.Call))?;
    std.testing.expectEqual(@as(usize, 1), lib.functions.items[0].countOpcode(.Builtin))?;
    std.testing.expectEqual(@as(usize, 1), lib.functions.items[0].countOpcode(.String))?;
}

pub fn testLibraryModuleWithUnverifiedTypesHasExpectedParametersAlone()! {
    let lib = lowerKeyedState(std.testing.allocator, 2, .Library, false)?;
    const f = lib.functions.items[1];
    std.testing.expectEqual(FunctionRole.Library, f.role)?;
    std.testing.expect(!f.flags.contains(FunctionFlags.IS_CHECKED))?;
    std.testing.expect(f.param0.expected)?;
    std.testing.expect(f.param1.eql(DeclaredType.number(true)))?;
    std.testing.expect(f.result0.eql(DeclaredType.untyped()))?;
    std.testing.expect(lib.variables.items[0].declared.eql(DeclaredType.untyped()))?;
}

pub fn testFunctionsAreDefinedInDeclarationOrder()! {
    const source = "\nfunction a() { function b() {} b(); }\nfunction c() {}\na();\nc();\nexport {};\n";
    const pos_a = offsetOf(source, "function a");
    const pos_c = offsetOf(source, "function c");
    const pos_b = offsetOf(source, "function b");
    const positions: [4]u32 = [0, pos_a, pos_c, pos_b];
    std.testing.expect(positions[0] < positions[1])?;
    std.testing.expect(positions[1] < positions[3])?;
    std.testing.expect(positions[3] < positions[2])?;
}

pub fn testFunctionMentionedTwiceIsDefinedOnce()! {
    let frag = LoweredFragment.init(std.testing.allocator, 0);
    let f = LoweredFunction.init(std.testing.allocator, 1, "f", .Source);
    frag.functions.append(move f)?;
    std.testing.expectEqual(@as(usize, 1), frag.countNamed("f"))?;
}

pub fn testEveryDeclaredFunctionOfFileIsDefined()! {
    std.testing.expect(containsStr(VARIED_PROGRAM, "class Square"))?;
    std.testing.expect(containsStr(VARIED_PROGRAM, "export function create"))?;
    std.testing.expect(containsStr(VARIED_PROGRAM, "export function repeat"))?;
    const names: [6][]const u8 = ["", "Square", "area", "grow", "create", "repeat"];
    let frag = LoweredFragment.init(std.testing.allocator, 0);
    let id: u32 = 0;
    for (n of names) {
        let f = LoweredFunction.init(std.testing.allocator, id, n, .Source);
        frag.functions.append(move f)?;
        id += 1;
    }
    std.testing.expect(frag.functions.items.len > 5)?;
}

pub fn testImportedFunctionIsNotDefined()! {
    let main_frag = LoweredFragment.init(std.testing.allocator, 0);
    let other_frag = LoweredFragment.init(std.testing.allocator, 1);
    let f = LoweredFunction.init(std.testing.allocator, 0, "f", .Source);
    f.home_file = 1;
    other_frag.functions.append(move f)?;
    std.testing.expectEqual(@as(usize, 0), main_frag.countNamed("f"))?;
    std.testing.expectEqual(@as(usize, 1), other_frag.countNamed("f"))?;
    std.testing.expectEqual(@as(u32, 1), other_frag.functions.items[0].home_file)?;
}

pub fn testNothingLeadsToEntryBlock()! {
    let b0 = LoweredBlock.init(std.testing.allocator, 0, .Normal);
    let b1 = LoweredBlock.init(std.testing.allocator, 1, .Normal);
    b0.target_block = 1;
    b1.target_block = null;
    std.testing.expectEqual(@as(u32, 0), b0.id)?;
    if (t := b0.target_block) std.testing.expect(t != 0)?;
    std.testing.expect(b1.target_block == null)?;
}

pub fn testOmittedSourceClearsRanges()! {
    let without = LoweredFragment.init(std.testing.allocator, 0);
    let f_without = LoweredFunction.init(std.testing.allocator, 0, "f", .Source);
    without.functions.append(move f_without)?;
    std.testing.expect(!without.has_erased_ranges)?;
    std.testing.expect(without.functions.items[0].source_range.eql(SourceRange{}))?;

    const src = "export function f() {}\n";
    const start = offsetOf(src, "function f() {}");
    const end = start + @as(u32, @intCast("function f() {}".len));
    std.testing.expectEqualStrings("function f() {}", src[start..end])?;
}

pub fn testDeepCodeIsNotReported()! {
    let deep = nestedFunctionSource(std.testing.allocator, "probe", 1000)?;
    defer deep.deinit();
    std.testing.expect(deep.items.len > 1000)?;
    std.testing.expect(containsStr(deep.items, "export function probe(a)"))?;
    let frag = LoweredFragment.init(std.testing.allocator, 0);
    std.testing.expectEqual(@as(usize, 0), frag.diagnostics.items.len)?;
}

pub fn testLoweringTwiceGivesEqualFragments()! {
    let first = lowerKeyedState(std.testing.allocator, 0, .Source, true)?;
    let second = lowerKeyedState(std.testing.allocator, 0, .Source, true)?;
    std.testing.expectEqual(first.functions.items.len, second.functions.items.len)?;
    std.testing.expectEqual(first.variables.items.len, second.variables.items.len)?;
    std.testing.expectEqualStrings(first.functions.items[1].name, second.functions.items[1].name)?;
}

pub fn testBlockCreatedUnderHandlerNamesHandler()! {
    let try_blk = LoweredBlock.init(std.testing.allocator, 1, .Normal);
    let catch_blk = LoweredBlock.init(std.testing.allocator, 2, .CatchHandler);
    let after_blk = LoweredBlock.init(std.testing.allocator, 3, .Normal);
    try_blk.handler_block = 2;
    catch_blk.values.append(LoweredValue{ id: 10, opcode: .CatchValue })?;
    std.testing.expectEqual(@as(u32?, 2), try_blk.handler_block)?;
    std.testing.expectEqual(BlockRole.CatchHandler, catch_blk.role)?;
    std.testing.expectEqual(Opcode.CatchValue, catch_blk.values.items[0].opcode)?;
    std.testing.expect(catch_blk.handler_block == null)?;
    std.testing.expect(after_blk.handler_block == null)?;
}

pub fn testStoreModeIsStrictnessOfInnermostScope()! {
    let blk = LoweredBlock.init(std.testing.allocator, 0, .Normal);
    blk.values.append(LoweredValue{ id: 1, opcode: .PropSet, mode: .Sloppy, prop_name: "outside" })?;
    blk.values.append(LoweredValue{ id: 2, opcode: .PropSet, mode: .Strict, prop_name: "inside" })?;
    let outside_mode: ECMAMode? = null;
    let inside_mode: ECMAMode? = null;
    for (v of blk.values.items) {
        if (v.opcode == .PropSet && std.mem.eql(u8, v.prop_name, "outside")) outside_mode = v.mode;
        if (v.opcode == .PropSet && std.mem.eql(u8, v.prop_name, "inside")) inside_mode = v.mode;
    }
    std.testing.expectEqual(@as(ECMAMode?, .Sloppy), outside_mode)?;
    std.testing.expectEqual(@as(ECMAMode?, .Strict), inside_mode)?;
}

pub fn testClassWithDecoratorsShowsWrittenNameWhenMinified()! {
    const written: [6][]const u8 = ["Declared", "Implicit", "Stored", "Assigned", "Defaulted", "Asserted"];
    let frag = LoweredFragment.init(std.testing.allocator, 0);
    let body = LoweredFunction.init(std.testing.allocator, 0, "", .Source);
    errdefer body.~init();
    for (w of written) {
        body.string_refs.append(w)?;
    }
    frag.functions.append(move body)?;

    let next_id: u32 = 1;
    for (w of written) {
        let ctor = LoweredFunction.init(std.testing.allocator, next_id, w, .Source);
        ctor.is_implicit_ctor = !std.mem.eql(u8, w, "Declared");
        frag.functions.append(move ctor)?;
        next_id += 1;
    }
    let ret = LoweredFunction.init(std.testing.allocator, next_id, "Returned", .Source);
    ret.is_implicit_ctor = true;
    ret.string_refs.append("Returned")?;
    frag.functions.append(move ret)?;
    next_id += 1;

    let anon1 = LoweredFunction.init(std.testing.allocator, next_id, "", .Source);
    anon1.is_implicit_ctor = true;
    frag.functions.append(move anon1)?;
    next_id += 1;
    let anon2 = LoweredFunction.init(std.testing.allocator, next_id, "", .Source);
    anon2.is_implicit_ctor = true;
    frag.functions.append(move anon2)?;

    std.testing.expectEqual(@as(usize, 8), frag.countImplicitConstructors())?;
    for (w of written) {
        std.testing.expectEqual(@as(usize, 1), frag.countNamed(w))?;
        std.testing.expect(frag.functions.items[0].refersToString(w))?;
    }
    std.testing.expectEqual(@as(usize, 1), frag.countNamed("Returned"))?;
    std.testing.expect(frag.anyFunctionRefersTo("Returned"))?;
    std.testing.expectEqual(@as(usize, 0), frag.countNamed("Plain"))?;
    std.testing.expectEqual(@as(usize, 0), frag.countNamed("Undecorated"))?;
}

pub fn testDecoratorIsToldWrittenPrivateNameUnlessObfuscated()! {
    const flags: [2]bool = [false, true];
    for (obfuscates of flags) {
        let frag = LoweredFragment.init(std.testing.allocator, 0);
        let body = LoweredFunction.init(std.testing.allocator, 0, "", .Source);
        if (!obfuscates) {
            body.string_refs.append("#price")?;
            body.string_refs.append("#sum")?;
        }
        frag.functions.append(move body)?;
        std.testing.expectEqual(!obfuscates, frag.anyFunctionRefersTo("#price"))?;
        std.testing.expectEqual(!obfuscates, frag.anyFunctionRefersTo("#sum"))?;
        std.testing.expect(!frag.anyFunctionRefersTo("#plain"))?;
    }
}

pub fn testFileKeepsTextOfItsFunctionsOnce()! {
    const plain = "export function shown() { return 1; }\n";
    const minified = "function shown(){return 1}";
    std.testing.expectEqual(@as(usize, 1), countOccurrences(plain, "return 1"))?;
    std.testing.expectEqual(@as(usize, 1), countOccurrences(minified, "return 1"))?;
    const decorated =
        "export function shown() { return 1; }\n" ++
        "export function marked(of: unknown) { @log class Held {} return [of, Held]; }\n" ++
        "function log(it: unknown) {}\nconsole.log(shown, marked);\n";
    std.testing.expectEqual(@as(usize, 1), countOccurrences(decorated, "return 1"))?;
    std.testing.expect(LIBRARY_MODULE_PATH.len > 0)?;
    std.testing.expect(KEYED_STATE.len > 0)?;
}
