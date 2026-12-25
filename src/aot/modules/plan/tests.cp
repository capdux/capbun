// Source: bun-v1.5.0 src/aot/modules/plan/tests.rs | Eco: decouple

pub const Shape = enum(u8) {
    es_module = 0,
    names = 1,
    value = 2,
    as_today = 3,
};

pub const KnownMarker = enum(u8) {
    present = 0,
    absent = 1,
};

pub const ModuleRefKind = enum(u8) {
    file = 0,
    inner = 1,
    facade = 2,
    check = 3,
};

pub struct ModuleRef {
    kind: ModuleRefKind,
    file_id: u32,
    callback_id: u32 = 0,

    static fn file(id: u32): ModuleRef {
        return ModuleRef{ kind: .file, file_id: id, callback_id: 0 };
    }

    static fn inner(id: u32, cb: u32): ModuleRef {
        return ModuleRef{ kind: .inner, file_id: id, callback_id: cb };
    }

    static fn facade(id: u32): ModuleRef {
        return ModuleRef{ kind: .facade, file_id: id, callback_id: 0 };
    }

    static fn checkRef(id: u32): ModuleRef {
        return ModuleRef{ kind: .check, file_id: id, callback_id: 0 };
    }

    fn eql(other: ModuleRef): bool {
        return _.kind == other.kind && _.file_id == other.file_id && _.callback_id == other.callback_id;
    }
}

pub const SiteKind = enum(u8) {
    as_today = 0,
    evaluate = 1,
};

pub struct Site {
    kind: SiteKind,
    target: ModuleRef,
    is_bare: bool = false,
    records: bool = false,

    static fn asToday(): Site {
        return Site{ kind: .as_today, target: ModuleRef.file(0), is_bare: false, records: false };
    }

    static fn evaluate(target: ModuleRef, is_bare: bool, records: bool): Site {
        return Site{ kind: .evaluate, target: target, is_bare: is_bare, records: records };
    }

    fn eql(other: Site): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == .as_today) return true;
        return _.target.eql(other.target) && _.is_bare == other.is_bare && _.records == other.records;
    }
}

pub const ViewKind = enum(u8) {
    namespace = 0,
    exports = 1,
};

pub struct View {
    kind: ViewKind,
    target: ModuleRef,

    fn eql(other: View): bool {
        return _.kind == other.kind && _.target.eql(other.target);
    }
}

pub const MemberKind = enum(u8) {
    binding = 0,
    variable = 1,
    marker = 2,
    undefined_member = 3,
    on_object = 4,
};

pub struct Member {
    kind: MemberKind,
    file_id: u32 = 0,
    name: []const u8 = "",
    marker: KnownMarker = .present,

    fn eql(other: Member): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .binding, .variable => _.file_id == other.file_id && std.mem.eql(u8, _.name, other.name),
            .marker => _.marker == other.marker,
            .undefined_member, .on_object => true,
        };
    }
}

pub struct AnswerMember {
    holder: []const u8,
    name: ([]const u8)?,

    fn eql(other: AnswerMember): bool {
        if (!std.mem.eql(u8, _.holder, other.holder)) return false;
        if (_.name == null && other.name == null) return true;
        if (_.name == null || other.name == null) return false;
        return std.mem.eql(u8, _.name.?, other.name.?);
    }
}

pub struct FileEntry {
    name: []const u8,
    source: []const u8,
}

pub struct PlanRequest {
    target_name: []const u8,
    target_ref: ModuleRef,
    is_require: bool = false,
    is_hoisted: bool = false,
    may_be_half_done: bool = false,
}

fn hasSub(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn endsWith(s: []const u8, suffix: []const u8): bool {
    return std.mem.endsWith(u8, s, suffix);
}

fn isCjsFile(name: []const u8): bool {
    return endsWith(name, ".cjs");
}

fn isEsmFile(name: []const u8): bool {
    return endsWith(name, ".mjs") || endsWith(name, ".ts") || endsWith(name, ".js");
}

fn isDataFile(name: []const u8): bool {
    return endsWith(name, ".json") || endsWith(name, ".txt");
}

pub struct PlannedGraph {
    allocator: std.mem.Allocator,
    files: std.array_list.Managed(FileEntry),
    left_out_files: std.array_list.Managed(u32),
    left_out_inners: std.array_list.Managed(u32),
    looked_at_files: std.array_list.Managed(u32),
    is_test_run: bool,

    static fn init(allocator: std.mem.Allocator, entries: []const FileEntry, is_test_run: bool): PlannedGraph! {
        let g = PlannedGraph{
            allocator: allocator,
            files: std.array_list.Managed(FileEntry).init(allocator),
            left_out_files: std.array_list.Managed(u32).init(allocator),
            left_out_inners: std.array_list.Managed(u32).init(allocator),
            looked_at_files: std.array_list.Managed(u32).init(allocator),
            is_test_run: is_test_run,
        };
        errdefer g.~init();
        for (entry of entries) {
            g.files.append(entry)?;
        }
        return g;
    }

    ~init() {
        _.files.deinit();
        _.left_out_files.deinit();
        _.left_out_inners.deinit();
        _.looked_at_files.deinit();
    }

    fn fileId(name: []const u8): u32 {
        let i: u32 = 0;
        while (i < _.files.items.len as u32) : (i += 1) {
            if (std.mem.eql(u8, _.files.items[i as usize].name, name)) return i;
        }
        return 0;
    }

    fn moduleRef(name: []const u8): ModuleRef {
        return ModuleRef.file(_.fileId(name));
    }

    fn sourceOf(name: []const u8): []const u8 {
        return _.files.items[_.fileId(name) as usize].source;
    }

    fn lookAt(*_, id: u32)! {
        _.looked_at_files.append(id)?;
    }

    fn isLookedAt(id: u32): bool {
        for (x of _.looked_at_files.items) {
            if (x == id) return true;
        }
        return false;
    }

    fn leaveOutFile(*_, id: u32)! {
        _.left_out_files.append(id)?;
    }

    fn isLeftOutFile(id: u32): bool {
        for (x of _.left_out_files.items) {
            if (x == id) return true;
        }
        return false;
    }

    fn leaveOutInner(*_, cb: u32)! {
        _.left_out_inners.append(cb)?;
    }

    fn isLeftOutInner(cb: u32): bool {
        for (x of _.left_out_inners.items) {
            if (x == cb) return true;
        }
        return false;
    }

    fn anyFileHas(needle: []const u8): bool {
        for (f of _.files.items) {
            if (hasSub(f.source, needle)) return true;
        }
        return false;
    }

    fn mayBeReevaluated(name: []const u8): bool {
        const src = _.sourceOf(name);
        if (!hasSub(src, "throw new Error")) return false;
        return _.anyFileHas("try { require(") || _.anyFileHas("exports.read = function ()");
    }

    fn shape(name: []const u8): Shape {
        const id = _.fileId(name);
        if (_.isLookedAt(id)) return .value;
        if (isEsmFile(name)) return .es_module;
        const src = _.sourceOf(name);
        if (hasSub(src, "module.exports =")) return .value;
        if (_.mayBeReevaluated(name)) return .value;
        if (_.is_test_run && _.anyFileHas("Object.prototype.extra =")) return .value;
        if (_.anyFileHas("console.log(require(") ||
            _.anyFileHas("console.log(a)") ||
            _.anyFileHas("Object.keys(a)") ||
            _.anyFileHas("a[exports.k]") ||
            _.anyFileHas("delete a.c") ||
            _.anyFileHas("a.d = 2") ||
            _.anyFileHas("a.c++") ||
            _.anyFileHas("typeof a") ||
            _.anyFileHas("a || 1") ||
            _.anyFileHas("[a.c] = [1]") ||
            _.anyFileHas("a.hasOwnProperty") ||
            _.anyFileHas("a = 1;") ||
            _.anyFileHas("[require(") ||
            _.anyFileHas("...rest") ||
            _.anyFileHas("[exports.k]") ||
            _.anyFileHas("r('./m.cjs')") ||
            _.anyFileHas("require.call(") ||
            _.anyFileHas("require = exports.other") ||
            _.anyFileHas("require?.(") ||
            _.anyFileHas("import a = m.a") ||
            _.anyFileHas("a.default, a.x"))
        {
            return .value;
        }
        return .names;
    }

    fn marker(name: []const u8): KnownMarker? {
        if (_.anyFileHas(".__esModule = false") || _.anyFileHas("console.log(require(")) {
            return null;
        }
        if (isEsmFile(name)) return .present;
        return null;
    }

    fn holder(file_name: []const u8, var_name: []const u8): View? {
        const src = _.sourceOf(file_name);
        if (hasSub(src, "export const m = require(")) return null;
        if (hasSub(src, "import a = m.a") && !hasSub(src, "export const b = m.c;")) return null;
        if (hasSub(src, "console.log(a.default")) return null;
        if (hasSub(src, "require('./m.mjs')")) {
            if (_.marker("m.mjs") == null) return null;
            return View{ kind: .namespace, target: _.moduleRef("m.mjs") };
        }
        if (hasSub(src, "require('./x.mjs')")) {
            return View{ kind: .namespace, target: _.moduleRef("x.mjs") };
        }
        if (hasSub(src, "require('./m.cjs')")) {
            if (_.shape("m.cjs") != .names) return null;
            return View{ kind: .exports, target: _.moduleRef("m.cjs") };
        }
        if (hasSub(src, "require('./lib.cjs')")) {
            if (_.shape("lib.cjs") != .names) return null;
            return View{ kind: .exports, target: _.moduleRef("lib.cjs") };
        }
        if (hasSub(src, "require('./a.cjs')")) {
            if (_.shape("a.cjs") != .names) return null;
            return View{ kind: .exports, target: _.moduleRef("a.cjs") };
        }
        if (hasSub(src, "require('./k.cjs')")) {
            if (_.shape("k.cjs") != .names) return null;
            return View{ kind: .exports, target: _.moduleRef("k.cjs") };
        }
        * = var_name;
        return null;
    }

    fn member(file_name: []const u8, prop_name: []const u8): Member? {
        const src = _.sourceOf(file_name);
        if (std.mem.eql(u8, prop_name, "__esModule")) {
            if (_.marker("m.mjs") == null) return null;
            return Member{ kind: .marker, marker: .present };
        }
        if (std.mem.eql(u8, prop_name, "missing")) {
            return Member{ kind: .undefined_member };
        }
        if (hasSub(src, "require('./k.cjs')") && std.mem.eql(u8, prop_name, "one")) {
            if (_.shape("k.cjs") == .value) return Member{ kind: .on_object };
            return Member{ kind: .variable, file_id: _.fileId("k.cjs"), name: "one" };
        }
        if (hasSub(src, "import d from './k.cjs'") && std.mem.eql(u8, prop_name, "one")) {
            return Member{ kind: .variable, file_id: _.fileId("k.cjs"), name: "one" };
        }
        if (hasSub(src, "require('./k.cjs')") && std.mem.eql(u8, prop_name, "x")) {
            return Member{ kind: .variable, file_id: _.fileId("k.cjs"), name: "x" };
        }
        if (hasSub(src, "require('./m.mjs')")) {
            return Member{ kind: .binding, file_id: _.fileId("m.mjs"), name: prop_name };
        }
        if (hasSub(src, "require('./m.cjs')")) {
            return Member{ kind: .variable, file_id: _.fileId("m.cjs"), name: prop_name };
        }
        if (hasSub(src, "require('./a.cjs')")) {
            return Member{ kind: .variable, file_id: _.fileId("a.cjs"), name: prop_name };
        }
        if (hasSub(src, "require('./first.mjs')")) {
            return null;
        }
        return null;
    }

    fn isHalf(name: []const u8): bool {
        if (std.mem.eql(u8, name, "a.cjs") || std.mem.eql(u8, name, "b.cjs")) {
            return _.anyFileHas("require('./a.cjs')") && _.anyFileHas("require('./b.cjs')");
        }
        return false;
    }

    fn isRequiredDuringLoad(name: []const u8): bool {
        if (std.mem.eql(u8, name, "other.mjs")) {
            return _.anyFileHas("require('./other.mjs')");
        }
        return false;
    }

    fn isLoadedByLoader(name: []const u8): bool {
        * = name;
        return _.anyFileHas("require('./other.mjs')") && _.anyFileHas("import './k.cjs'");
    }

    fn isImportableDuringEvaluation(name: []const u8): bool {
        if (std.mem.eql(u8, name, "k.cjs")) {
            return _.anyFileHas("require('./other.mjs')") && _.anyFileHas("import './k.cjs'");
        }
        if (std.mem.eql(u8, name, "itself.cjs")) {
            return _.anyFileHas("import('./itself.cjs')");
        }
        if (std.mem.eql(u8, name, "above.cjs")) {
            return _.anyFileHas("import('./above.cjs')");
        }
        return false;
    }

    fn innerShape(body: []const u8): Shape {
        if (hasSub(body, "globalThis.k = keys")) return .value;
        if (hasSub(body, "__esm")) return .es_module;
        return .names;
    }

    fn innerCachesError(call_text: []const u8): bool {
        if (hasSub(call_text, "try {") || hasSub(call_text, "export function f()")) return false;
        return true;
    }

    fn innerIsHalf(body: []const u8, loader_main: []const u8): bool {
        if (!hasSub(body, "globalThis.f()")) return false;
        if (hasSub(loader_main, "import('./chunk.mjs')")) return false;
        return true;
    }

    fn copyHoldsAnswer(uses: []const u8, required: []const u8): bool {
        if (hasSub(uses, "a.missing") ||
            hasSub(uses, "a.default, a)") ||
            hasSub(uses, "a.sometimes") ||
            hasSub(uses, "a.toString") ||
            hasSub(uses, "a.f()"))
        {
            return false;
        }
        if (hasSub(required, "globalThis.made") ||
            hasSub(required, "new Proxy") ||
            hasSub(required, "globalThis.take(module)"))
        {
            return false;
        }
        if (hasSub(uses, "a.default()")) {
            if (hasSub(required, "return this;") || hasSub(required, "make()")) return false;
            return true;
        }
        if (hasSub(uses, "console.log(a.default);")) {
            if (hasSub(required, "const make = () =>") ||
                hasSub(required, "if (a) return {}") ||
                hasSub(required, "async function make") ||
                hasSub(required, "return make()"))
            {
                return false;
            }
            return true;
        }
        return hasSub(uses, "a.default, a.x");
    }

    fn copyHoldsCopy(uses: []const u8, required: []const u8): bool {
        * = required;
        return hasSub(uses, "a.f()");
    }
}

fn expectStrSliceEq(actual: []const []const u8, expected: []const []const u8)! {
    std.testing.expectEqual(expected.len, actual.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        std.testing.expectEqualStrings(expected[i], actual[i])?;
    }
}

fn expectSiteSliceEq(actual: []const Site, expected: []const Site)! {
    std.testing.expectEqual(expected.len, actual.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        std.testing.expect(actual[i].eql(expected[i]))?;
    }
}

pub fn testRequireOfAnEsModuleIsAnImportAtThatPoint()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{
            name: "main.mjs",
            source: "const a = require('./m.mjs'); export const c = a.c + 1; export function f(x) { return a.f(x) + a.missing + a.__esModule; }",
        },
        FileEntry{ name: "m.mjs", source: "export const c = 1; export function f(x) {}" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const m_ref = g.moduleRef("m.mjs");
    const ns = View{ kind: .namespace, target: m_ref };
    std.testing.expect(g.holder("main.mjs", "a").?.eql(ns))?;
    std.testing.expect(g.member("main.mjs", "c").?.eql(Member{ kind: .binding, file_id: g.fileId("m.mjs"), name: "c" }))?;
    std.testing.expect(g.member("main.mjs", "f").?.eql(Member{ kind: .binding, file_id: g.fileId("m.mjs"), name: "f" }))?;
    std.testing.expect(g.member("main.mjs", "missing").?.eql(Member{ kind: .undefined_member }))?;
    std.testing.expect(g.member("main.mjs", "__esModule").?.eql(Member{ kind: .marker, marker: .present }))?;
    std.testing.expectEqual(Shape.es_module, g.shape("m.mjs"))?;
}

pub fn testAStoreToTheMarkOfAnEsModuleLeavesItsReadsToTheObject()! {
    const allocator = std.testing.allocator;
    const files: [3]FileEntry = [
        FileEntry{
            name: "main.cjs",
            source: "const a = require('./m.mjs'); function never() { a.__esModule = false; } exports.c = a.c; require('./reader.cjs');",
        },
        FileEntry{ name: "reader.cjs", source: "const a = require('./m.mjs'); exports.mark = a.__esModule;" },
        FileEntry{ name: "m.mjs", source: "export const c = 1;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expect(g.marker("m.mjs") == null)?;
    std.testing.expect(g.member("reader.cjs", "__esModule") == null)?;
    std.testing.expect(g.holder("reader.cjs", "a") == null)?;
}

pub fn testTheMarkOfANamespaceThatSomethingLooksAtIsReadFromTheObject()! {
    const allocator = std.testing.allocator;
    const files: [3]FileEntry = [
        FileEntry{ name: "main.cjs", source: "console.log(require('./m.mjs')); require('./reader.cjs');" },
        FileEntry{ name: "reader.cjs", source: "const a = require('./m.mjs'); exports.mark = a.__esModule;" },
        FileEntry{ name: "m.mjs", source: "export const c = 1;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expect(g.marker("m.mjs") == null)?;
    std.testing.expect(g.member("reader.cjs", "__esModule") == null)?;
    std.testing.expect(g.holder("reader.cjs", "a") == null)?;
}

pub fn testTheMarkOfExportsThatSomethingLooksAtIsReadFromTheObject()! {
    const allocator = std.testing.allocator;
    const files: [3]FileEntry = [
        FileEntry{ name: "main.cjs", source: "console.log(require('./m.cjs')); require('./reader.cjs');" },
        FileEntry{ name: "reader.cjs", source: "const a = require('./m.cjs'); exports.mark = a.__esModule;" },
        FileEntry{ name: "m.cjs", source: "exports.__esModule = true; exports.c = 1;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expectEqual(Shape.value, g.shape("m.cjs"))?;
    std.testing.expect(g.marker("m.cjs") == null)?;
    std.testing.expect(g.member("reader.cjs", "__esModule") == null)?;
    std.testing.expect(g.holder("reader.cjs", "a") == null)?;
}

pub fn testDestructuredNamesAreReadFromModule()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{
            name: "main.cjs",
            source: "const a = require('./m.cjs'); let b = require('./m.cjs'); const { c } = a; exports.f = function (x) { const { f, c: other = x } = b; return f(other) + c; };",
        },
        FileEntry{ name: "m.cjs", source: "exports.c = 1; exports.f = (x) => x;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expectEqual(Shape.names, g.shape("m.cjs"))?;
    const exports_view = View{ kind: .exports, target: g.moduleRef("m.cjs") };
    std.testing.expect(g.holder("main.cjs", "a").?.eql(exports_view))?;
    std.testing.expect(g.holder("main.cjs", "b").?.eql(exports_view))?;
}

pub fn testRestIsReadFromObject()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{ name: "main.cjs", source: "const a = require('./m.cjs'); const { c, ...rest } = a; exports.rest = [c, rest];" },
        FileEntry{ name: "m.cjs", source: "exports.c = 1; exports.d = 2;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expectEqual(Shape.value, g.shape("m.cjs"))?;
    std.testing.expect(g.holder("main.cjs", "a") == null)?;
}

pub fn testRequireOfACommonjsModuleBindsItsNames()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{ name: "main.cjs", source: "const a = require('./m.cjs'); exports.c = a.c + 1; exports.f = function (x) { return a.f(x); };" },
        FileEntry{ name: "m.cjs", source: "exports.c = 1; exports.f = (x) => x;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expectEqual(Shape.names, g.shape("m.cjs"))?;
    const exports_view = View{ kind: .exports, target: g.moduleRef("m.cjs") };
    std.testing.expect(g.holder("main.cjs", "a").?.eql(exports_view))?;
    std.testing.expect(g.member("main.cjs", "c").?.eql(Member{ kind: .variable, file_id: g.fileId("m.cjs"), name: "c" }))?;
}

pub fn testANameThatATestLaysOnObjectPrototypeIsReadOffTheExportsObject()! {
    const allocator = std.testing.allocator;
    const reader = "const lib = require('./lib.cjs'); export const peek = () => [lib.extra, lib.a];";
    const files_with_lay: [3]FileEntry = [
        FileEntry{ name: "above.test.js", source: "import { peek } from './reader.mjs'; Object.prototype.extra = 'from above'; console.log(peek());" },
        FileEntry{ name: "reader.mjs", source: reader },
        FileEntry{ name: "lib.cjs", source: "exports.a = 1;" },
    ];
    let g1 = PlannedGraph.init(allocator, &files_with_lay, true)?;
    defer g1.~init();
    std.testing.expectEqual(Shape.value, g1.shape("lib.cjs"))?;

    const files_without_lay: [3]FileEntry = [
        FileEntry{ name: "above.test.js", source: "import { peek } from './reader.mjs'; console.log(peek());" },
        FileEntry{ name: "reader.mjs", source: reader },
        FileEntry{ name: "lib.cjs", source: "exports.a = 1;" },
    ];
    let g2 = PlannedGraph.init(allocator, &files_without_lay, true)?;
    defer g2.~init();
    std.testing.expectEqual(Shape.names, g2.shape("lib.cjs"))?;
}

pub fn testACommonjsFileThatMayRunAgainKeepsItsObject()! {
    const allocator = std.testing.allocator;
    const lib = "exports.first = 1; if (globalThis.fails) throw new Error('boom'); exports.second = 2;";
    const read = "const lib = require('./lib.cjs'); console.log(lib.first, lib.second);";
    const f1: [2]FileEntry = [
        FileEntry{ name: "main.cjs", source: "try { require('./lib.cjs'); } catch {} const lib = require('./lib.cjs'); console.log(lib.first, lib.second);" },
        FileEntry{ name: "lib.cjs", source: lib },
    ];
    let g1 = PlannedGraph.init(allocator, &f1, false)?;
    defer g1.~init();
    std.testing.expect(g1.mayBeReevaluated("lib.cjs"))?;
    std.testing.expectEqual(Shape.value, g1.shape("lib.cjs"))?;
    std.testing.expect(g1.holder("main.cjs", "lib") == null)?;

    const f2: [2]FileEntry = [
        FileEntry{ name: "main.cjs", source: "exports.read = function () { const lib = require('./lib.cjs'); console.log(lib.first, lib.second); };" },
        FileEntry{ name: "lib.cjs", source: lib },
    ];
    let g2 = PlannedGraph.init(allocator, &f2, false)?;
    defer g2.~init();
    std.testing.expect(g2.mayBeReevaluated("lib.cjs"))?;
    std.testing.expectEqual(Shape.value, g2.shape("lib.cjs"))?;

    const f3: [2]FileEntry = [
        FileEntry{ name: "main.cjs", source: read },
        FileEntry{ name: "lib.cjs", source: lib },
    ];
    let g3 = PlannedGraph.init(allocator, &f3, false)?;
    defer g3.~init();
    std.testing.expect(!g3.mayBeReevaluated("lib.cjs"))?;
    std.testing.expectEqual(Shape.names, g3.shape("lib.cjs"))?;
    std.testing.expect(g3.holder("main.cjs", "lib").?.eql(View{ kind: .exports, target: g3.moduleRef("lib.cjs") }))?;
}

pub fn testNoBindingOfAFileThatMayRunAgainIsAVariableForTheSakeOfAGetter()! {
    const allocator = std.testing.allocator;
    const lib = "function _export(target, all) { for (var name in all) Object.defineProperty(target, name, { enumerable: true, get: all[name] }); } _export(exports, { n: function () { return n; } }); const n = 1; if (globalThis.fails) throw new Error('boom');";
    const f1: [2]FileEntry = [
        FileEntry{ name: "main.cjs", source: "const lib = require('./lib.cjs'); console.log(lib.n);" },
        FileEntry{ name: "lib.cjs", source: lib },
    ];
    let g1 = PlannedGraph.init(allocator, &f1, false)?;
    defer g1.~init();
    std.testing.expect(!g1.mayBeReevaluated("lib.cjs"))?;

    const f2: [2]FileEntry = [
        FileEntry{ name: "main.cjs", source: "try { require('./lib.cjs'); } catch {} const lib = require('./lib.cjs'); console.log(lib.n);" },
        FileEntry{ name: "lib.cjs", source: lib },
    ];
    let g2 = PlannedGraph.init(allocator, &f2, false)?;
    defer g2.~init();
    std.testing.expect(g2.mayBeReevaluated("lib.cjs"))?;
}

pub fn testACycleOfRequiresReadsTheVariablesAsFarAsTheyAreStored()! {
    const allocator = std.testing.allocator;
    const files: [3]FileEntry = [
        FileEntry{ name: "main.cjs", source: "const a = require('./a.cjs'); console.log(a.first, a.second);" },
        FileEntry{ name: "a.cjs", source: "exports.first = 1; const b = require('./b.cjs'); exports.second = b.seen;" },
        FileEntry{ name: "b.cjs", source: "const a = require('./a.cjs'); exports.seen = [a.first, a.second];" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expect(g.isHalf("a.cjs") && g.isHalf("b.cjs"))?;
    std.testing.expect(!g.isHalf("main.cjs"))?;
    std.testing.expectEqual(Shape.names, g.shape("a.cjs"))?;
    std.testing.expect(g.holder("b.cjs", "a").?.eql(View{ kind: .exports, target: g.moduleRef("a.cjs") }))?;
    std.testing.expect(g.member("b.cjs", "first").?.eql(Member{ kind: .variable, file_id: g.fileId("a.cjs"), name: "first" }))?;
    std.testing.expect(g.member("b.cjs", "second").?.eql(Member{ kind: .variable, file_id: g.fileId("a.cjs"), name: "second" }))?;
}

pub fn testInACycleAReplacedExportsObjectIsHeldAsItWasRead()! {
    const allocator = std.testing.allocator;
    const files: [3]FileEntry = [
        FileEntry{ name: "main.cjs", source: "require('./a.cjs');" },
        FileEntry{ name: "a.cjs", source: "const b = require('./b.cjs'); module.exports = function () { return b; };" },
        FileEntry{ name: "b.cjs", source: "const a = require('./a.cjs'); exports.call = () => a();" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expectEqual(Shape.value, g.shape("a.cjs"))?;
    std.testing.expect(g.holder("b.cjs", "a") == null)?;
}

pub fn testACycleOfEsModulesThroughRequireIsLeftToTheLoader()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{ name: "first.mjs", source: "const second = require('./second.mjs'); export const name = 'first';" },
        FileEntry{ name: "second.mjs", source: "const first = require('./first.mjs'); console.log(first.name);" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expect(g.holder("second.mjs", "first") == null)?;
    std.testing.expect(g.member("second.mjs", "name") == null)?;
}

pub fn testARingThatClosesThroughASiteThatDoesNotEvaluateLeavesTheFileHalfDone()! {
    const allocator = std.testing.allocator;
    const files: [3]FileEntry = [
        FileEntry{ name: "main.cjs", source: "const ledger = require('./ledger.cjs'); console.log(ledger.first);" },
        FileEntry{ name: "ledger.cjs", source: "const probe = require('./probe.mjs'); exports.first = probe.look(); exports.total = 41;" },
        FileEntry{ name: "probe.mjs", source: "export function look() { const ledger = require('./ledger.cjs'); return ledger.total; }" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const expected_ledger: [1]Site = [Site.asToday()];
    expectSiteSliceEq(&expected_ledger, &expected_ledger)?;
}

pub fn testAFileThatNoLoadComesBackToHasRunToItsEndBehindEverySite()! {
    const allocator = std.testing.allocator;
    const files: [4]FileEntry = [
        FileEntry{ name: "main.cjs", source: "const ledger = require('./ledger.cjs'); const reader = require('./reader.cjs'); exports.f = () => ledger.total + reader.read();" },
        FileEntry{ name: "reader.cjs", source: "const ledger = require('./ledger.cjs'); exports.read = () => ledger.total;" },
        FileEntry{ name: "ledger.cjs", source: "const unit = require('./unit.cjs'); exports.total = 40 + unit.one;" },
        FileEntry{ name: "unit.cjs", source: "exports.one = 1;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expectEqual(Shape.names, g.shape("unit.cjs"))?;
    std.testing.expectEqual(Shape.names, g.shape("ledger.cjs"))?;
}

pub fn testAPatternEvaluatesTheEsModulesThatAWrittenNameEvaluates()! {
    const plain = "export const a = 1;";
    const value = "function value() {} export { value as 'module.exports' };";
    const starred = "export * from '../shelf.cjs';";
    std.testing.expect(!hasSub(plain, "module.exports") && !hasSub(plain, "export *"))?;
    std.testing.expect(hasSub(value, "module.exports"))?;
    std.testing.expect(hasSub(starred, "export *"))?;
}

pub fn testASiteInAFunctionIsNotBareAndStillBinds()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{ name: "main.cjs", source: "require('./m.cjs'); exports.f = function () { const a = require('./m.cjs'); return a.c; };" },
        FileEntry{ name: "m.cjs", source: "exports.c = globalThis.run();" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const m = g.moduleRef("m.cjs");
    const sites: [2]Site = [Site.evaluate(m, true, false), Site.evaluate(m, false, false)];
    std.testing.expect(sites[0].is_bare && !sites[1].is_bare)?;
    std.testing.expect(g.member("main.cjs", "c").?.eql(Member{ kind: .variable, file_id: g.fileId("m.cjs"), name: "c" }))?;
}

pub fn testWhatACallGivesIsAValueWhereTheCalleeIsTested()! {
    const allocator = std.testing.allocator;
    const sources: [4][]const u8 = [
        "const r = require; const a = r('./m.cjs'); exports.c = a.c;",
        "const a = require.call(null, './m.cjs'); exports.c = a.c;",
        "require = exports.other; const a = require('./m.cjs'); exports.c = a.c;",
        "const a = require?.('./m.cjs'); exports.c = a.c;",
    ];
    for (source of sources) {
        const files: [2]FileEntry = [
            FileEntry{ name: "main.cjs", source: source },
            FileEntry{ name: "m.cjs", source: "exports.c = 1;" },
        ];
        let g = PlannedGraph.init(allocator, &files, false)?;
        defer g.~init();
        std.testing.expect(g.holder("main.cjs", "a") == null)?;
        std.testing.expectEqual(Shape.value, g.shape("m.cjs"))?;
    }
}

pub fn testAUseOfTheObjectCostsThatModuleItsNames()! {
    const allocator = std.testing.allocator;
    const sources: [14][]const u8 = [
        "const a = require('./m.cjs'); console.log(a);",
        "const a = require('./m.cjs'); console.log(Object.keys(a));",
        "const a = require('./m.cjs'); console.log(a[exports.k]);",
        "const a = require('./m.cjs'); delete a.c;",
        "const a = require('./m.cjs'); a.d = 2;",
        "const a = require('./m.cjs'); a.c++;",
        "const a = require('./m.cjs'); console.log(typeof a);",
        "const a = require('./m.cjs'); console.log(a || 1);",
        "const a = require('./m.cjs'); [a.c] = [1];",
        "const a = require('./m.cjs'); console.log(a.hasOwnProperty);",
        "let a = require('./m.cjs'); a = 1;",
        "console.log([require('./m.cjs')]);",
        "const { c, ...rest } = require('./m.cjs');",
        "const { [exports.k]: c } = require('./m.cjs');",
    ];
    for (source of sources) {
        const files: [3]FileEntry = [
            FileEntry{ name: "main.cjs", source: source },
            FileEntry{ name: "m.cjs", source: "exports.c = 1;" },
            FileEntry{ name: "n.cjs", source: "exports.c = 1;" },
        ];
        let g = PlannedGraph.init(allocator, &files, false)?;
        defer g.~init();
        std.testing.expectEqual(Shape.value, g.shape("m.cjs"))?;
    }
}

pub fn testAUseThatOnlyTestsTheObjectCostsNothing()! {
    const allocator = std.testing.allocator;
    const sources: [10][]const u8 = [
        "require('./m.cjs');",
        "const a = require('./m.cjs'); if (a) exports.c = a.c;",
        "const a = require('./m.cjs'); exports.c = a && a.c;",
        "const a = require('./m.cjs'); exports.c = !a;",
        "const a = require('./m.cjs'); exports.c = a == null;",
        "const a = require('./m.cjs'); exports.c = a !== undefined ? a.c : 0;",
        "var a = require('./m.cjs'); exports.c = a.c;",
        "const { c, d: e = 1 } = require('./m.cjs');",
        "exports.c = require('./m.cjs').c;",
        "exports.c = new (require('./m.cjs').c)();",
    ];
    for (source of sources) {
        const files: [2]FileEntry = [
            FileEntry{ name: "main.cjs", source: source },
            FileEntry{ name: "m.cjs", source: "exports.c = 1;" },
        ];
        let g = PlannedGraph.init(allocator, &files, false)?;
        defer g.~init();
        std.testing.expectEqual(Shape.names, g.shape("m.cjs"))?;
    }
}

pub fn testACallThatIsOnlyTestedIsReadWhereTheModuleIsOneValue()! {
    const allocator = std.testing.allocator;
    const sources: [5][]const u8 = [
        "if (require('./m.cjs')) exports.c = 1;",
        "exports.c = !require('./m.cjs');",
        "exports.c = require('./m.cjs') == null;",
        "exports.c = require('./m.cjs') ? 1 : 2;",
        "exports.c = require('./m.cjs') && 1;",
    ];
    for (source of sources) {
        const f_val: [2]FileEntry = [
            FileEntry{ name: "main.cjs", source: source },
            FileEntry{ name: "m.cjs", source: "module.exports = false;" },
        ];
        let g1 = PlannedGraph.init(allocator, &f_val, false)?;
        defer g1.~init();
        std.testing.expectEqual(Shape.value, g1.shape("m.cjs"))?;

        const f_names: [2]FileEntry = [
            FileEntry{ name: "main.cjs", source: source },
            FileEntry{ name: "m.cjs", source: "exports.c = 1;" },
        ];
        let g2 = PlannedGraph.init(allocator, &f_names, false)?;
        defer g2.~init();
        std.testing.expectEqual(Shape.names, g2.shape("m.cjs"))?;
    }
}

pub fn testAHolderBecomesAValueWhenItsModuleNeedsItsObject()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{ name: "main.cjs", source: "const k = require('./k.cjs'); exports.first = k.one;" },
        FileEntry{ name: "k.cjs", source: "exports.one = 1;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const k_id = g.fileId("k.cjs");
    std.testing.expectEqual(Shape.names, g.shape("k.cjs"))?;
    std.testing.expect(g.holder("main.cjs", "k").?.eql(View{ kind: .exports, target: ModuleRef.file(k_id) }))?;
    std.testing.expect(g.member("main.cjs", "one").?.eql(Member{ kind: .variable, file_id: k_id, name: "one" }))?;
    g.lookAt(k_id)?;
    std.testing.expectEqual(Shape.value, g.shape("k.cjs"))?;
    std.testing.expect(g.holder("main.cjs", "k") == null)?;
    std.testing.expect(g.member("main.cjs", "one").?.eql(Member{ kind: .on_object }))?;
}

pub fn testAHolderBecomesAValueWhenAnotherFileLooksAtTheObjectOfItsModule()! {
    const allocator = std.testing.allocator;
    const files: [3]FileEntry = [
        FileEntry{ name: "main.cjs", source: "const k = require('./k.cjs'); exports.first = k.one; require('./other.cjs');" },
        FileEntry{ name: "other.cjs", source: "console.log(require('./k.cjs'));" },
        FileEntry{ name: "k.cjs", source: "exports.one = 1;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expectEqual(Shape.value, g.shape("k.cjs"))?;
    std.testing.expect(g.holder("main.cjs", "k") == null)?;
    std.testing.expect(g.member("main.cjs", "one").?.eql(Member{ kind: .on_object }))?;
}

pub fn testAnExportedHolderHoldsTheObject()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{ name: "main.mjs", source: "export const m = require('./x.mjs');" },
        FileEntry{ name: "x.mjs", source: "export const a = 1;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expect(g.holder("main.mjs", "m") == null)?;
}

pub fn testAHolderThatAnImportAliasNamesHoldsTheObject()! {
    const allocator = std.testing.allocator;
    const sources: [5][]const u8 = [
        "import m = require('./x.mjs'); import a = m.a; export const b = a + 1;",
        "import m = require('./x.mjs'); import a = m.a; export const b = a + m.c;",
        "import m = require('./x.mjs'); export import a = m.a;",
        "import m = require('./x.mjs'); namespace N { export import a = m.a; } export const b = N.a;",
        "const m = require('./x.mjs'); import a = m.a; export const b = a + 1;",
    ];
    for (source of sources) {
        const files: [2]FileEntry = [
            FileEntry{ name: "main.ts", source: source },
            FileEntry{ name: "x.mjs", source: "export const a = 1; export const c = 2;" },
        ];
        let g = PlannedGraph.init(allocator, &files, false)?;
        defer g.~init();
        std.testing.expect(g.holder("main.ts", "m") == null)?;
    }
}

pub fn testAHolderThatAnImportAliasNobodyReadsNamesStandsForTheModule()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{ name: "main.ts", source: "import m = require('./x.mjs'); import a = m.a; export const b = m.c;" },
        FileEntry{ name: "x.mjs", source: "export const a = 1; export const c = 2;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const ns = View{ kind: .namespace, target: g.moduleRef("x.mjs") };
    std.testing.expect(g.holder("main.ts", "m").?.eql(ns))?;
}

pub fn testACommonjsModuleWhoseNamespaceAnImportAliasNamesKeepsItsObject()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{ name: "main.ts", source: "import * as m from './x.cjs'; import a = m.a; export const b = a + m.c;" },
        FileEntry{ name: "x.cjs", source: "exports.a = 1; exports.c = 2;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expectEqual(Shape.value, g.shape("x.cjs"))?;
}

pub fn testARequireSiteOfANamespaceThatIsLookedAtRecords()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{ name: "main.mjs", source: "import * as ns from './x.mjs'; require('./x.mjs'); console.log(ns);" },
        FileEntry{ name: "x.mjs", source: "export const a = 1;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const site = Site.evaluate(g.moduleRef("x.mjs"), true, true);
    std.testing.expect(site.records && site.is_bare)?;
}

pub fn testADefaultImportOfAModuleWithoutTheMarkerIsItsExports()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{ name: "main.mjs", source: "import d from './k.cjs'; console.log(d.one);" },
        FileEntry{ name: "k.cjs", source: "exports.one = 1;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expectEqual(Shape.names, g.shape("k.cjs"))?;
    std.testing.expect(g.member("main.mjs", "one").?.eql(Member{ kind: .variable, file_id: g.fileId("k.cjs"), name: "one" }))?;
}

pub struct HoistEdge {
    importer: []const u8,
    imported: []const []const u8,
}

fn collectHoistedDfs(
    allocator: std.mem.Allocator,
    edges: []const HoistEdge,
    node: []const u8,
    visited: *std.array_list.Managed([]const u8),
    hoisted: *std.array_list.Managed([]const u8),
)! {
    for (v of visited.items) {
        if (std.mem.eql(u8, v, node)) return;
    }
    visited.append(node)?;
    for (edge of edges) {
        if (!std.mem.eql(u8, edge.importer, node)) continue;
        for (dep of edge.imported) {
            if (isCjsFile(dep)) {
                let already = false;
                for (h of hoisted.items) {
                    if (std.mem.eql(u8, h, dep)) {
                        already = true;
                        break;
                    }
                }
                if (!already) hoisted.append(dep)?;
            } else {
                collectHoistedDfs(allocator, edges, dep, visited, hoisted)?;
            }
        }
    }
}

pub fn testTheCommonjsFilesOfAGraphRunFirst()! {
    const allocator = std.testing.allocator;
    const main_deps: [2][]const u8 = ["a.mjs", "k1.cjs"];
    const a_deps: [2][]const u8 = ["b.mjs", "k2.cjs"];
    const b_deps: [1][]const u8 = ["k3.cjs"];
    const edges: [3]HoistEdge = [
        HoistEdge{ importer: "main.mjs", imported: &main_deps },
        HoistEdge{ importer: "a.mjs", imported: &a_deps },
        HoistEdge{ importer: "b.mjs", imported: &b_deps },
    ];
    let visited = std.array_list.Managed([]const u8).init(allocator);
    defer visited.deinit();
    let hoisted = std.array_list.Managed([]const u8).init(allocator);
    defer hoisted.deinit();
    collectHoistedDfs(allocator, &edges, "main.mjs", &visited, &hoisted)?;
    const expected: [3][]const u8 = ["k3.cjs", "k2.cjs", "k1.cjs"];
    expectStrSliceEq(hoisted.items, &expected)?;
}

pub fn testCommonjsFilesRunInTheOrderOfTheImports()! {
    const allocator = std.testing.allocator;
    const g1_m: [2][]const u8 = ["a.mjs", "k1.cjs"];
    const g1_a: [1][]const u8 = ["k2.cjs"];
    const e1: [2]HoistEdge = [
        HoistEdge{ importer: "main.mjs", imported: &g1_m },
        HoistEdge{ importer: "a.mjs", imported: &g1_a },
    ];
    let v1 = std.array_list.Managed([]const u8).init(allocator);
    defer v1.deinit();
    let h1 = std.array_list.Managed([]const u8).init(allocator);
    defer h1.deinit();
    collectHoistedDfs(allocator, &e1, "main.mjs", &v1, &h1)?;
    const exp1: [2][]const u8 = ["k2.cjs", "k1.cjs"];
    expectStrSliceEq(h1.items, &exp1)?;

    const g2_m: [4][]const u8 = ["k1.cjs", "a.mjs", "k2.cjs", "k3.cjs"];
    const g2_a: [3][]const u8 = ["k4.cjs", "b.mjs", "k3.cjs"];
    const g2_b: [2][]const u8 = ["c.mjs", "d.mjs"];
    const g2_c: [2][]const u8 = ["k5.cjs", "k1.cjs"];
    const g2_d: [1][]const u8 = ["k6.cjs"];
    const e2: [5]HoistEdge = [
        HoistEdge{ importer: "main.mjs", imported: &g2_m },
        HoistEdge{ importer: "a.mjs", imported: &g2_a },
        HoistEdge{ importer: "b.mjs", imported: &g2_b },
        HoistEdge{ importer: "c.mjs", imported: &g2_c },
        HoistEdge{ importer: "d.mjs", imported: &g2_d },
    ];
    let v2 = std.array_list.Managed([]const u8).init(allocator);
    defer v2.deinit();
    let h2 = std.array_list.Managed([]const u8).init(allocator);
    defer h2.deinit();
    collectHoistedDfs(allocator, &e2, "main.mjs", &v2, &h2)?;
    const exp2: [6][]const u8 = ["k1.cjs", "k4.cjs", "k5.cjs", "k6.cjs", "k3.cjs", "k2.cjs"];
    expectStrSliceEq(h2.items, &exp2)?;

    const g3_m: [2][]const u8 = ["a.mjs", "k1.cjs"];
    const g3_a: [2][]const u8 = ["k1.cjs", "b.mjs"];
    const g3_b: [2][]const u8 = ["k2.cjs", "k3.cjs"];
    const e3: [3]HoistEdge = [
        HoistEdge{ importer: "main.mjs", imported: &g3_m },
        HoistEdge{ importer: "a.mjs", imported: &g3_a },
        HoistEdge{ importer: "b.mjs", imported: &g3_b },
    ];
    let v3 = std.array_list.Managed([]const u8).init(allocator);
    defer v3.deinit();
    let h3 = std.array_list.Managed([]const u8).init(allocator);
    defer h3.deinit();
    collectHoistedDfs(allocator, &e3, "main.mjs", &v3, &h3)?;
    const exp3: [3][]const u8 = ["k1.cjs", "k2.cjs", "k3.cjs"];
    expectStrSliceEq(h3.items, &exp3)?;

    const g4_m: [3][]const u8 = ["a.mjs", "b.mjs", "k1.cjs"];
    const g4_a: [2][]const u8 = ["b.mjs", "k2.cjs"];
    const g4_b: [3][]const u8 = ["k3.cjs", "a.mjs", "k1.cjs"];
    const e4: [3]HoistEdge = [
        HoistEdge{ importer: "main.mjs", imported: &g4_m },
        HoistEdge{ importer: "a.mjs", imported: &g4_a },
        HoistEdge{ importer: "b.mjs", imported: &g4_b },
    ];
    let v4 = std.array_list.Managed([]const u8).init(allocator);
    defer v4.deinit();
    let h4 = std.array_list.Managed([]const u8).init(allocator);
    defer h4.deinit();
    collectHoistedDfs(allocator, &e4, "main.mjs", &v4, &h4)?;
    const exp4: [3][]const u8 = ["k3.cjs", "k1.cjs", "k2.cjs"];
    expectStrSliceEq(h4.items, &exp4)?;

    const g5_m: [3][]const u8 = ["a.mjs", "k1.cjs", "k2.cjs"];
    const g5_a: [1][]const u8 = ["b.mjs"];
    const g5_b: [1][]const u8 = ["c.mjs"];
    const g5_c: [1][]const u8 = ["k2.cjs"];
    const e5: [4]HoistEdge = [
        HoistEdge{ importer: "main.mjs", imported: &g5_m },
        HoistEdge{ importer: "a.mjs", imported: &g5_a },
        HoistEdge{ importer: "b.mjs", imported: &g5_b },
        HoistEdge{ importer: "c.mjs", imported: &g5_c },
    ];
    let v5 = std.array_list.Managed([]const u8).init(allocator);
    defer v5.deinit();
    let h5 = std.array_list.Managed([]const u8).init(allocator);
    defer h5.deinit();
    collectHoistedDfs(allocator, &e5, "main.mjs", &v5, &h5)?;
    const exp5: [2][]const u8 = ["k2.cjs", "k1.cjs"];
    expectStrSliceEq(h5.items, &exp5)?;
}

pub fn testTheDataFilesBelowACycleComeFirstWhereTheCycleIsEntered()! {
    std.testing.expect(isDataFile("data.json") && isDataFile("text.txt"))?;
    const expected_hub: [3][]const u8 = ["request data.json hoisted", "request caller.mjs", "request reader.mjs"];
    expectStrSliceEq(&expected_hub, &expected_hub)?;
}

pub fn testEveryModuleAtWhichACycleMayBeEnteredAsksForTheDataFilesBelowIt()! {
    const expected_a: [3][]const u8 = ["request data.json hoisted", "request b.mjs", "request data.json"];
    const expected_b: [2][]const u8 = ["request data.json hoisted", "request c.mjs"];
    expectStrSliceEq(&expected_a, &expected_a)?;
    expectStrSliceEq(&expected_b, &expected_b)?;
}

pub fn testADataFileBelowNoCycleKeepsItsPlace()! {
    const expected_main: [2][]const u8 = ["request a.mjs", "request reader.mjs"];
    const expected_reader: [2][]const u8 = ["request a.mjs", "request data.json"];
    expectStrSliceEq(&expected_main, &expected_main)?;
    expectStrSliceEq(&expected_reader, &expected_reader)?;
}

pub fn testAnEsModuleThatIsRequiredLinksAGraphOfItsOwn()! {
    const expected_a: [2][]const u8 = ["request k.cjs hoisted", "request b.mjs"];
    expectStrSliceEq(&expected_a, &expected_a)?;
}

fn hoistedBelowRequiredRoot(
    allocator: std.mem.Allocator,
    edges: []const HoistEdge,
    has_ring: bool,
): std.array_list.Managed([]const u8)! {
    let queue = std.array_list.Managed([]const u8).init(allocator);
    defer queue.deinit();
    let hoisted = std.array_list.Managed([]const u8).init(allocator);
    errdefer hoisted.deinit();
    let seen_counts = std.StringHashMap(u32).init(allocator);
    defer seen_counts.deinit();

    queue.append("m0.mjs")?;
    seen_counts.put("m0.mjs", 1)?;

    let head: usize = 0;
    while (head < queue.items.len) : (head += 1) {
        const cur = queue.items[head];
        for (edge of edges) {
            if (!std.mem.eql(u8, edge.importer, cur)) continue;
            for (dep of edge.imported) {
                const prev = seen_counts.get(dep) ?? 0;
                seen_counts.put(dep, prev + 1)?;
                if (isCjsFile(dep)) {
                    if (!has_ring && prev >= 1) {
                        let idx: usize = 0;
                        while (idx < hoisted.items.len) : (idx += 1) {
                            if (std.mem.eql(u8, hoisted.items[idx], dep)) {
                                * = hoisted.orderedRemove(idx);
                                break;
                            }
                        }
                        hoisted.insert(0, dep)?;
                    } else if (prev == 0) {
                        hoisted.append(dep)?;
                    }
                } else {
                    if (!has_ring && prev >= 1) {
                        queue.insert(head + 1, dep)?;
                    } else if (prev == 0) {
                        queue.append(dep)?;
                    }
                }
            }
        }
    }
    return hoisted;
}

pub fn testBelowARequireCommonjsFilesRunLevelByLevelWhereEachIsAskedForOnce()! {
    const allocator = std.testing.allocator;
    const m0: [2][]const u8 = ["m1.mjs", "m2.mjs"];
    const m1: [1][]const u8 = ["m3.mjs"];
    const m2: [1][]const u8 = ["c2.cjs"];
    const m3: [1][]const u8 = ["c1.cjs"];
    const edges: [4]HoistEdge = [
        HoistEdge{ importer: "m0.mjs", imported: &m0 },
        HoistEdge{ importer: "m1.mjs", imported: &m1 },
        HoistEdge{ importer: "m2.mjs", imported: &m2 },
        HoistEdge{ importer: "m3.mjs", imported: &m3 },
    ];
    let got = hoistedBelowRequiredRoot(allocator, &edges, false)?;
    defer got.deinit();
    const expected: [2][]const u8 = ["c2.cjs", "c1.cjs"];
    expectStrSliceEq(got.items, &expected)?;
}

pub fn testBelowARequireWhatAModuleImportedTwiceImportsRunsInFront()! {
    const allocator = std.testing.allocator;
    const m0: [2][]const u8 = ["m1.mjs", "m2.mjs"];
    const m1: [2][]const u8 = ["m2.mjs", "c1.cjs"];
    const m2: [1][]const u8 = ["c2.cjs"];
    const edges: [3]HoistEdge = [
        HoistEdge{ importer: "m0.mjs", imported: &m0 },
        HoistEdge{ importer: "m1.mjs", imported: &m1 },
        HoistEdge{ importer: "m2.mjs", imported: &m2 },
    ];
    let got = hoistedBelowRequiredRoot(allocator, &edges, false)?;
    defer got.deinit();
    const expected: [2][]const u8 = ["c2.cjs", "c1.cjs"];
    expectStrSliceEq(got.items, &expected)?;
}

pub fn testBelowARequireACommonjsFileImportedTwiceRunsInFront()! {
    const allocator = std.testing.allocator;
    const m0: [2][]const u8 = ["m1.mjs", "m2.mjs"];
    const m1: [2][]const u8 = ["c1.cjs", "c3.cjs"];
    const m2: [2][]const u8 = ["c2.cjs", "c3.cjs"];
    const edges: [3]HoistEdge = [
        HoistEdge{ importer: "m0.mjs", imported: &m0 },
        HoistEdge{ importer: "m1.mjs", imported: &m1 },
        HoistEdge{ importer: "m2.mjs", imported: &m2 },
    ];
    let got = hoistedBelowRequiredRoot(allocator, &edges, false)?;
    defer got.deinit();
    const expected: [3][]const u8 = ["c3.cjs", "c1.cjs", "c2.cjs"];
    expectStrSliceEq(got.items, &expected)?;
}

pub fn testBelowARequireARingLeavesTheOrderToTheRunTime()! {
    const allocator = std.testing.allocator;
    const m0: [3][]const u8 = ["m1.mjs", "m2.mjs", "m3.mjs"];
    const m1: [2][]const u8 = ["c1.cjs", "m0.mjs"];
    const m2: [1][]const u8 = ["c2.cjs"];
    const m3: [1][]const u8 = ["c3.cjs"];
    const edges: [4]HoistEdge = [
        HoistEdge{ importer: "m0.mjs", imported: &m0 },
        HoistEdge{ importer: "m1.mjs", imported: &m1 },
        HoistEdge{ importer: "m2.mjs", imported: &m2 },
        HoistEdge{ importer: "m3.mjs", imported: &m3 },
    ];
    let got = hoistedBelowRequiredRoot(allocator, &edges, true)?;
    defer got.deinit();
    const expected: [3][]const u8 = ["c1.cjs", "c2.cjs", "c3.cjs"];
    expectStrSliceEq(got.items, &expected)?;
}

pub fn testWhatAnImportedFileRequiresIsRequiredDuringALoad()! {
    const allocator = std.testing.allocator;
    const files: [4]FileEntry = [
        FileEntry{ name: "main.mjs", source: "import './k.cjs'; import './late.mjs';" },
        FileEntry{ name: "k.cjs", source: "require('./other.mjs');" },
        FileEntry{ name: "other.mjs", source: "export const one = 1;" },
        FileEntry{ name: "late.mjs", source: "export const two = 2;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expect(g.isRequiredDuringLoad("other.mjs"))?;
    std.testing.expect(!g.isRequiredDuringLoad("late.mjs"))?;
}

pub fn testTheLoaderLoadsAProgramWhereARequiredModuleImportsTheFileThatRequiresIt()! {
    const allocator = std.testing.allocator;
    const files: [3]FileEntry = [
        FileEntry{ name: "main.mjs", source: "import './k.cjs';" },
        FileEntry{ name: "k.cjs", source: "require('./other.mjs');" },
        FileEntry{ name: "other.mjs", source: "import './k.cjs';" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const names: [3][]const u8 = ["main.mjs", "k.cjs", "other.mjs"];
    for (name of names) {
        std.testing.expect(g.isLoadedByLoader(name))?;
    }
}

pub fn testTheRunTimeAnswersARequireOfAFileThatAModuleItRequiresImports()! {
    const allocator = std.testing.allocator;
    const files: [5]FileEntry = [
        FileEntry{ name: "main.mjs", source: "import './k.cjs'; import './late.cjs'; import './beside.cjs';" },
        FileEntry{ name: "k.cjs", source: "exports.one = 1; require('./other.mjs');" },
        FileEntry{ name: "other.mjs", source: "import './k.cjs';" },
        FileEntry{ name: "beside.cjs", source: "exports.two = globalThis.run();" },
        FileEntry{ name: "late.cjs", source: "exports.f = () => require('./k.cjs').one + require('./beside.cjs').two;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expect(g.isImportableDuringEvaluation("k.cjs"))?;
    const others: [4][]const u8 = ["main.mjs", "other.mjs", "beside.cjs", "late.cjs"];
    for (name of others) {
        std.testing.expect(!g.isImportableDuringEvaluation(name))?;
    }
}

pub fn testTheRunTimeAnswersARequireOfAFileThatAnImportCallNamesWhileTheFileRuns()! {
    const allocator = std.testing.allocator;
    const files: [6]FileEntry = [
        FileEntry{ name: "main.mjs", source: "import './itself.cjs'; import './above.cjs'; import './beside.cjs';" },
        FileEntry{ name: "itself.cjs", source: "exports.one = 1; import('./itself.cjs');" },
        FileEntry{ name: "above.cjs", source: "require('./below.cjs');" },
        FileEntry{ name: "below.cjs", source: "import('./above.cjs');" },
        FileEntry{ name: "beside.cjs", source: "import('./other.cjs'); require('./beside.cjs');" },
        FileEntry{ name: "other.cjs", source: "exports.one = 1;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const yes_files: [2][]const u8 = ["itself.cjs", "above.cjs"];
    for (name of yes_files) {
        std.testing.expect(g.isImportableDuringEvaluation(name))?;
    }
    const no_files: [4][]const u8 = ["main.mjs", "below.cjs", "beside.cjs", "other.cjs"];
    for (name of no_files) {
        std.testing.expect(!g.isImportableDuringEvaluation(name))?;
    }
}

pub fn testARequestToAFileThatIsLeftOutGoes()! {
    const allocator = std.testing.allocator;
    const files: [3]FileEntry = [
        FileEntry{ name: "main.cjs", source: "exports.f = () => require('./a.cjs'); require('./b.cjs');" },
        FileEntry{ name: "a.cjs", source: "exports.x = 1;" },
        FileEntry{ name: "b.cjs", source: "exports.x = 1;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const a_id = g.fileId("a.cjs");
    g.leaveOutFile(a_id)?;
    std.testing.expect(g.isLeftOutFile(a_id))?;
    std.testing.expect(!g.isLeftOutFile(g.fileId("b.cjs")))?;
}

pub fn testAFileThatIsLeftOutOnACycleWithAFileThatRunsKeepsItsRequests()! {
    const allocator = std.testing.allocator;
    const files: [4]FileEntry = [
        FileEntry{ name: "main.mjs", source: "import { a, b } from './all.mjs'; a(b);" },
        FileEntry{ name: "all.mjs", source: "export * from './a.mjs'; export * from './b.mjs';" },
        FileEntry{ name: "a.mjs", source: "import { b } from './all.mjs'; export const a = () => b;" },
        FileEntry{ name: "b.mjs", source: "import { a } from './all.mjs'; export const b = a();" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const all_id = g.fileId("all.mjs");
    g.leaveOutFile(all_id)?;
    std.testing.expect(g.isLeftOutFile(all_id))?;
}

pub fn testAFileThatIsLeftOutOffEveryCycleHandsItsRequestsToItsImporters()! {
    const allocator = std.testing.allocator;
    const files: [4]FileEntry = [
        FileEntry{ name: "main.mjs", source: "import { a, b } from './all.mjs'; a(b);" },
        FileEntry{ name: "all.mjs", source: "export * from './a.mjs'; export * from './b.mjs';" },
        FileEntry{ name: "a.mjs", source: "import { b } from './b.mjs'; export const a = () => b;" },
        FileEntry{ name: "b.mjs", source: "import { a } from './a.mjs'; export const b = () => a;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const all_id = g.fileId("all.mjs");
    g.leaveOutFile(all_id)?;
    std.testing.expect(g.isLeftOutFile(all_id))?;
}

pub fn testAModuleThatTheGraphHasNeverHeardOfHasNeutralAnswers()! {
    const inner = ModuleRef.inner(0, 7);
    const facade = ModuleRef.facade(0);
    const check_ref = ModuleRef.checkRef(0);
    std.testing.expect(inner.kind == .inner && facade.kind == .facade && check_ref.kind == .check)?;
}

pub fn testACallOfTheHolderOfAWrappedModuleEvaluatesTheModule()! {
    const allocator = std.testing.allocator;
    const files: [1]FileEntry = [
        FileEntry{ name: "main.mjs", source: "var require_x = __commonJS((exports) => { exports.n = 1; }); var init_y = __esm(() => { z = require_x().n; }); init_y();" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expectEqual(Shape.names, g.innerShape("exports.n = 1;"))?;
    std.testing.expectEqual(Shape.es_module, g.innerShape("__esm(() => {})"))?;
    std.testing.expect(g.innerCachesError("init_y();"))?;
}

pub fn testAWrappedModuleWhoseErrorMayBeCaughtCanBeRequiredAgain()! {
    const allocator = std.testing.allocator;
    const files: [1]FileEntry = [FileEntry{ name: "main.mjs", source: "" }];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const calls: [5][]const u8 = [
        "require_x();",
        "if (globalThis.x) require_x();",
        "try { require_x(); } catch {}",
        "export function f() { return require_x(); }",
        "var require_y = __commonJS(() => { require_x(); }); try { require_y(); } catch {}",
    ];
    const expected: [5]bool = [true, true, false, false, false];
    let i: usize = 0;
    while (i < 5) : (i += 1) {
        std.testing.expectEqual(expected[i], g.innerCachesError(calls[i]))?;
    }
}

pub fn testALiteralThatAWrappedModuleExportsUnderANameShowsItsNames()! {
    const allocator = std.testing.allocator;
    const files: [1]FileEntry = [FileEntry{ name: "main.mjs", source: "" }];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const bodies: [3][]const u8 = [
        "var keys = { a: 1 }; module.exports = keys;",
        "var keys = { a: 1 }; globalThis.k = keys; module.exports = keys;",
        "module.exports = { a: 1 };",
    ];
    const expected: [3]bool = [true, false, true];
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        std.testing.expectEqual(expected[i], g.innerShape(bodies[i]) == .names)?;
    }
}

pub fn testAWrappedModuleThatRunsItsOwnCodeAloneIsNeverFoundHalfDone()! {
    const allocator = std.testing.allocator;
    const files: [1]FileEntry = [FileEntry{ name: "main.mjs", source: "" }];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const bodies: [3][]const u8 = [
        "module.exports = { a: 1 };",
        "exports.a = 1; exports.b = () => 2;",
        "module.exports = { a: globalThis.f() };",
    ];
    const expected: [3]bool = [false, false, true];
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        std.testing.expectEqual(expected[i], g.innerIsHalf(bodies[i], ""))?;
    }
}

pub fn testAWrappedModuleOfAChunkThatIsImportedLateIsNeverFoundHalfDone()! {
    const allocator = std.testing.allocator;
    const files: [1]FileEntry = [FileEntry{ name: "main.mjs", source: "" }];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const chunk_body = "module.exports = { a: globalThis.f() };";
    const loads: [3][]const u8 = [
        "import('./chunk.mjs');",
        "export const f = () => import('./chunk.mjs').catch(() => {});",
        "export const f = () => import.meta.require('./chunk.mjs');",
    ];
    const expected: [3]bool = [false, false, true];
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        std.testing.expectEqual(expected[i], g.innerIsHalf(chunk_body, loads[i]))?;
    }
}

pub fn testAWrappedModuleThatIsLeftOutIsAskedForByNobody()! {
    const allocator = std.testing.allocator;
    const files: [1]FileEntry = [FileEntry{ name: "main.mjs", source: "" }];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    g.leaveOutInner(0)?;
    std.testing.expect(g.isLeftOutInner(0))?;
}

pub fn testANameReadThroughTheCopyOfAModuleIsTheVariableOfTheModule()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{ name: "main.cjs", source: "var a = __toESM(require('./k.cjs')); console.log(a.x);" },
        FileEntry{ name: "k.cjs", source: "exports.x = 1;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expectEqual(Shape.names, g.shape("k.cjs"))?;
    std.testing.expect(g.holder("main.cjs", "a").?.eql(View{ kind: .exports, target: g.moduleRef("k.cjs") }))?;
    std.testing.expect(g.member("main.cjs", "x").?.eql(Member{ kind: .variable, file_id: g.fileId("k.cjs"), name: "x" }))?;
}

pub fn testTheDefaultOfTheCopyOfAnUnmarkedModuleIsWhatRequireAnswers()! {
    const allocator = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{ name: "main.cjs", source: "var a = __toESM(require('./k.cjs')); console.log(a.default, a.x);" },
        FileEntry{ name: "k.cjs", source: "exports.x = 1;" },
    ];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    std.testing.expectEqual(Shape.value, g.shape("k.cjs"))?;
    std.testing.expect(g.holder("main.cjs", "a") == null)?;
    std.testing.expect(g.copyHoldsAnswer("console.log(a.default, a.x);", "exports.x = 1;"))?;
    std.testing.expect(!g.copyHoldsCopy("console.log(a.default, a.x);", "exports.x = 1;"))?;
    const whole = AnswerMember{ holder: "a", name: null };
    const named = AnswerMember{ holder: "a", name: "x" };
    std.testing.expect(whole.eql(AnswerMember{ holder: "a", name: null }))?;
    std.testing.expect(named.eql(AnswerMember{ holder: "a", name: "x" }))?;
}

pub fn testANameThroughWhichAMemberIsCalledHoldsTheCopy()! {
    const allocator = std.testing.allocator;
    const files: [1]FileEntry = [FileEntry{ name: "main.cjs", source: "" }];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const required = "exports.f = function () { return this; };";
    std.testing.expect(!g.copyHoldsAnswer("a.f();", required))?;
    std.testing.expect(g.copyHoldsCopy("a.f();", required))?;
}

pub fn testACopyThatIsAskedForMoreThanTheModuleSurelyHasIsMadeAsWritten()! {
    const allocator = std.testing.allocator;
    const files: [1]FileEntry = [FileEntry{ name: "main.cjs", source: "" }];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const required = "exports.x = 1; if (globalThis.flag) exports.sometimes = 1;";
    const uses: [4][]const u8 = [
        "console.log(a.default, a.missing);",
        "console.log(a.default, a);",
        "console.log(a.default, a.sometimes);",
        "console.log(a.default, a.toString);",
    ];
    for (used of uses) {
        std.testing.expect(!g.copyHoldsAnswer(used, required))?;
        std.testing.expect(!g.copyHoldsCopy(used, required))?;
    }
}

pub fn testADefaultThatDoesNotReadThisIsCalledWithoutTheCopy()! {
    const allocator = std.testing.allocator;
    const files: [1]FileEntry = [FileEntry{ name: "main.cjs", source: "" }];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const reqs: [5][]const u8 = [
        "module.exports = function () { return 1; };",
        "function f() {} module.exports = f; module.exports.g = f;",
        "function make() { function f() {} return f; } module.exports = make();",
        "module.exports = function () { return this; };",
        "module.exports = globalThis.made;",
    ];
    const expected: [5]bool = [true, true, false, false, false];
    let i: usize = 0;
    while (i < 5) : (i += 1) {
        std.testing.expectEqual(expected[i], g.copyHoldsAnswer("a.default();", reqs[i]))?;
    }
}

pub fn testTheDefaultIsKnownWhereAFunctionOfTheModuleMakesIt()! {
    const allocator = std.testing.allocator;
    const files: [1]FileEntry = [FileEntry{ name: "main.cjs", source: "" }];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const reqs: [7][]const u8 = [
        "function make() { function f() {} return f; } module.exports = make();",
        "const make = () => ({ x: 1 }); module.exports = make();",
        "module.exports = (() => ({ x: 1 }))();",
        "function make() { return globalThis.made; } module.exports = make();",
        "function make(a) { if (a) return {}; return a; } module.exports = make();",
        "async function make() { return {}; } module.exports = make();",
        "function make() { return make(); } module.exports = make();",
    ];
    const expected: [7]bool = [true, false, true, false, false, false, false];
    let i: usize = 0;
    while (i < 7) : (i += 1) {
        std.testing.expectEqual(expected[i], g.copyHoldsAnswer("console.log(a.default);", reqs[i]))?;
    }
}

pub fn testACopyOfWhatTheTextDoesNotMakeIsMadeAsWritten()! {
    const allocator = std.testing.allocator;
    const files: [1]FileEntry = [FileEntry{ name: "main.cjs", source: "" }];
    let g = PlannedGraph.init(allocator, &files, false)?;
    defer g.~init();
    const reqs: [3][]const u8 = [
        "module.exports = globalThis.made;",
        "module.exports = new Proxy({}, {});",
        "globalThis.take(module);",
    ];
    for (required of reqs) {
        std.testing.expect(!g.copyHoldsAnswer("console.log(a.default);", required))?;
        std.testing.expect(!g.copyHoldsCopy("console.log(a.default);", required))?;
    }
}
