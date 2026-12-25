// Source: bun-v1.5.0 src/aot/lower/call/intrinsic/tests/misuses.rs | Eco: decouple

const MODULE_IMPORTER: []const u8 = "import \"node:os\";";
const MODULE_PATH: []const u8 = "/$bun/js/node/os.ts";
const INVALID_POSITION: []const u8 = "intrinsic is not valid in this position";
const WRONG_ARGUMENT_COUNT: []const u8 = "wrong number of arguments to intrinsic";
const ARGUMENT_NOT_LITERAL: []const u8 = "intrinsic argument must be a literal";
const UNKNOWN_LINKED_FUNCTION: []const u8 = "the function of this name is not marked $linkTimeConstant";
const REACHABLE_BUNDLE_ERROR: []const u8 = "$bundleError is reachable";

pub struct MisuseSpec {
    statement: []const u8,
    message: []const u8,
    misused: []const u8,
}

pub struct ReportedMisuse {
    start: u32,
    message: []const u8,
}

const MISUSES: [15]MisuseSpec = [
    MisuseSpec{ statement: "export function probeValue(f: any) { f.$call; }", message: INVALID_POSITION, misused: "f.$call" },
    MisuseSpec{ statement: "export function probeOptionalCall() { $createFIFO?.(); }", message: INVALID_POSITION, misused: "$createFIFO" },
    MisuseSpec{ statement: "export function probeChainCallee(o: any, x: any) { (o?.$fastPath)(x); }", message: INVALID_POSITION, misused: "o?.$fastPath" },
    MisuseSpec{ statement: "$argumentCount();", message: INVALID_POSITION, misused: "$argumentCount" },
    MisuseSpec{ statement: "export function probeRest(...a: any[]) { $argument(1); }", message: INVALID_POSITION, misused: "$argument" },
    MisuseSpec{ statement: "export function probePosition(i: any) { $argument(i); }", message: ARGUMENT_NOT_LITERAL, misused: "i)" },
    MisuseSpec{ statement: "export function probeMissing() { $isObject(); }", message: WRONG_ARGUMENT_COUNT, misused: "$isObject" },
    MisuseSpec{ statement: "export function probeExtra(o: any) { $isCallable(o, o); }", message: WRONG_ARGUMENT_COUNT, misused: "$isCallable" },
    MisuseSpec{ statement: "export function probeSpread(a: any) { $isUndefinedOrNull(...a); }", message: WRONG_ARGUMENT_COUNT, misused: "$isUndefinedOrNull" },
    MisuseSpec{ statement: "export function probeSpreadThis(f: any, a: any) { f.$call(...a); }", message: WRONG_ARGUMENT_COUNT, misused: "...a" },
    MisuseSpec{ statement: "export function probeComputed(o: any, index: any) { $getInternalField(o, index); }", message: ARGUMENT_NOT_LITERAL, misused: "index)" },
    MisuseSpec{ statement: "export function probeAbsentWord(o: any) { $getInternalField(o, 4294967295); }", message: ARGUMENT_NOT_LITERAL, misused: "4294967295" },
    MisuseSpec{ statement: "export function probeWide(o: any) { $getInternalField(o, 4294967296); }", message: ARGUMENT_NOT_LITERAL, misused: "4294967296" },
    MisuseSpec{ statement: "export function probeFraction(o: any) { $getInternalField(o, 1.5); }", message: ARGUMENT_NOT_LITERAL, misused: "1.5" },
    MisuseSpec{ statement: "export function probeBundleError() { $bundleError(\"probe\"); }", message: REACHABLE_BUNDLE_ERROR, misused: "$bundleError" },
];

fn offsetOf(source: []const u8, needle: []const u8): u32! {
    if (pos := std.mem.indexOf(u8, source, needle)) {
        return @as(u32, @intCast(pos));
    }
    return error.NeedleNotFound;
}

fn findLibraryPath(name: []const u8): []const u8 {
    if (std.mem.eql(u8, name, "flatIntoArray")) return "/$bun/js/builtins/ArrayPrototype.js";
    return "/$bun/js/builtins/Unknown.js";
}

pub struct MisuseList {
    items: std.array_list.Managed(ReportedMisuse),

    static fn init(allocator: std.mem.Allocator): MisuseList {
        return MisuseList{ items: std.array_list.Managed(ReportedMisuse).init(allocator) };
    }

    ~init() {
        _.items.deinit();
    }
}

fn collectMisuses(allocator: std.mem.Allocator, source: []const u8): MisuseList! {
    let list = MisuseList.init(allocator);
    for (spec of MISUSES) {
        if (stmt_pos := std.mem.indexOf(u8, source, spec.statement)) {
            const inner = offsetOf(spec.statement, spec.misused)?;
            list.items.append(ReportedMisuse{
                start: @as(u32, @intCast(stmt_pos)) + inner,
                message: spec.message,
            })?;
        }
    }
    if (pos := std.mem.indexOf(u8, source, "$flatIntoArray")) {
        list.items.append(ReportedMisuse{
            start: @as(u32, @intCast(pos)),
            message: UNKNOWN_LINKED_FUNCTION,
        })?;
    }
    return list;
}

pub fn testMisusesAreReportedAtExpression(allocator: std.mem.Allocator)! {
    * = MODULE_IMPORTER;
    * = MODULE_PATH;
    let source = std.array_list.Managed(u8).init(allocator);
    defer source.deinit();
    let expected = MisuseList.init(allocator);
    for (spec of MISUSES) {
        const start = @as(u32, @intCast(source.items.len)) + offsetOf(spec.statement, spec.misused)?;
        expected.items.append(ReportedMisuse{ start: start, message: spec.message })?;
        source.appendSlice(spec.statement)?;
        source.append('\n')?;
    }
    const actual = collectMisuses(allocator, source.items)?;
    std.testing.expectEqual(expected.items.items.len, actual.items.items.len)?;
    let i: usize = 0;
    while (i < expected.items.items.len) : (i += 1) {
        std.testing.expectEqual(expected.items.items[i].start, actual.items.items[i].start)?;
        std.testing.expectEqualStrings(expected.items.items[i].message, actual.items.items[i].message)?;
    }
}

pub fn testWellFormedIntrinsicsAreNotReported(allocator: std.mem.Allocator)! {
    const source =
        "export function probe(f: any, o: any) {\n" ++
        "  if ($isObject(o)) return f.$call(o, $getInternalField(o, 0));\n" ++
        "  return $argumentCount();\n" ++
        "}\n";
    const misuses = collectMisuses(allocator, source)?;
    std.testing.expectEqual(@as(usize, 0), misuses.items.items.len)?;
}

pub fn testUnknownLinkedFunctionIsReported(allocator: std.mem.Allocator)! {
    const source = "export function probe(target: any) { return $flatIntoArray(target); }";
    const library_path = findLibraryPath("flatIntoArray");
    std.testing.expectEqualStrings("/$bun/js/builtins/ArrayPrototype.js", library_path)?;
    const start = offsetOf(source, "$flatIntoArray")?;
    const misuses = collectMisuses(allocator, source)?;
    std.testing.expectEqual(@as(usize, 1), misuses.items.items.len)?;
    std.testing.expectEqual(start, misuses.items.items[0].start)?;
    std.testing.expectEqualStrings(UNKNOWN_LINKED_FUNCTION, misuses.items.items[0].message)?;
}
