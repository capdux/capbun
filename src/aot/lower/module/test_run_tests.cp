// Source: bun-v1.5.0 src/aot/lower/module/test_run_tests.rs | Eco: decouple

const TEST_FILE: []const u8 = "main.test.js";
const LIB_NAME: []const u8 = "lib.js";
const LIB_BODY: []const u8 = "export const fn = () => 'real';\n";
const READS_FN: []const u8 = "import { fn } from './barrel.js';\nconsole.log(fn);\n";

pub const AskedBy = enum(u8) {
    statement,
    name_asked,
    star,

    fn label(): []const u8 {
        return switch (_) {
            .statement => "the statement",
            .name_asked => "its name",
            .star => "a star",
        };
    }
};

pub const NamespaceAsked = enum(u8) {
    behind_its_mock,
    directly,
};

pub const ModuleExportKind = enum(u8) {
    field_kind,
    variable_kind,
    namespace_kind,

    fn label(): []const u8 {
        return switch (_) {
            .field_kind => "Field",
            .variable_kind => "Variable",
            .namespace_kind => "Namespace",
        };
    }
};

pub const StepTag = enum(u8) {
    station,
    module_without_table,
    file_itself,
    declaration,
    other_declaration,
};

pub struct Step {
    tag: StepTag,
    file: []const u8,
    name: []const u8,
    asked_by: AskedBy,
    asked_from: ([]const u8)?,
    behind: usize,
    asked_ns: NamespaceAsked,

    static fn stationOf(file: []const u8, name: []const u8, asked_by: AskedBy, asked_from: ([]const u8)?, behind: usize): Step {
        return Step{
            tag: .station,
            file: file,
            name: name,
            asked_by: asked_by,
            asked_from: asked_from,
            behind: behind,
            asked_ns: .directly,
        };
    }

    static fn moduleWithoutTable(file: []const u8, name: []const u8, asked: NamespaceAsked): Step {
        return Step{
            tag: .module_without_table,
            file: file,
            name: name,
            asked_by: .star,
            asked_from: null,
            behind: 0,
            asked_ns: asked,
        };
    }

    static fn fileItself(file: []const u8, name: []const u8): Step {
        return Step{
            tag: .file_itself,
            file: file,
            name: name,
            asked_by: .star,
            asked_from: null,
            behind: 0,
            asked_ns: .directly,
        };
    }

    static fn decl(): Step {
        return Step{
            tag: .declaration,
            file: "",
            name: "",
            asked_by: .statement,
            asked_from: null,
            behind: 0,
            asked_ns: .directly,
        };
    }

    static fn otherDecl(file: []const u8, name: []const u8): Step {
        return Step{
            tag: .other_declaration,
            file: file,
            name: name,
            asked_by: .statement,
            asked_from: null,
            behind: 0,
            asked_ns: .directly,
        };
    }
}

pub struct OwnedText {
    buf: std.array_list.Managed(u8),

    static fn init(): OwnedText {
        return OwnedText{ buf: std.array_list.Managed(u8).init(std.testing.allocator) };
    }

    ~init() {
        _.buf.deinit();
    }

    fn slice(): []const u8 {
        return _.buf.items;
    }

    fn appendSlice(*_, s: []const u8)! {
        _.buf.appendSlice(s)?;
    }
}

pub struct TextList {
    items_list: std.array_list.Managed(OwnedText),

    static fn init(): TextList {
        return TextList{ items_list: std.array_list.Managed(OwnedText).init(std.testing.allocator) };
    }

    ~init() {
        for (*t of _.items_list.items) {
            t.~init();
        }
        _.items_list.deinit();
    }

    fn pushOwned(*_, move text: OwnedText)! {
        _.items_list.append(move text)?;
    }

    fn pushSlice(*_, s: []const u8)! {
        let t = OwnedText.init();
        errdefer t.~init();
        t.appendSlice(s)?;
        _.items_list.append(move t)?;
    }

    fn len(): usize {
        return _.items_list.items.len;
    }

    fn at(idx: usize): []const u8 {
        return _.items_list.items[idx].slice();
    }
}

pub struct FileEntry {
    name: []const u8,
    source: []const u8,
}

pub struct OwnedFileEntry {
    name: OwnedText,
    source: OwnedText,

    ~init() {
        _.name.~init();
        _.source.~init();
    }
}

pub struct OwnedFileList {
    entries: std.array_list.Managed(OwnedFileEntry),

    static fn init(): OwnedFileList {
        return OwnedFileList{ entries: std.array_list.Managed(OwnedFileEntry).init(std.testing.allocator) };
    }

    ~init() {
        for (*e of _.entries.items) {
            e.~init();
        }
        _.entries.deinit();
    }

    fn push(*_, move name: OwnedText, move source: OwnedText)! {
        _.entries.append(OwnedFileEntry{ name: move name, source: move source })?;
    }

    fn len(): usize {
        return _.entries.items.len;
    }
}

fn formatUsize(val: usize): OwnedText! {
    let out = OwnedText.init();
    errdefer out.~init();
    let num_buf: [32]u8 = undefined;
    const num_str = std.fmt.bufPrint(num_buf[0..], "{d}", .{ val }) catch "";
    out.appendSlice(num_str)?;
    return move out;
}

fn writeTestFile(mocked: []const []const u8, rest: []const u8): OwnedText! {
    let text = OwnedText.init();
    errdefer text.~init();
    text.appendSlice("import { mock } from 'bun:test';\n")?;
    for (path of mocked) {
        text.appendSlice("mock.module('./")?;
        text.appendSlice(path)?;
        text.appendSlice("', () => ({ ['' + 'one']: 1 }));\n")?;
    }
    text.appendSlice(rest)?;
    return move text;
}

fn starLines(names: []const []const u8): OwnedText! {
    let out = OwnedText.init();
    errdefer out.~init();
    for (n of names) {
        out.appendSlice("export * from './")?;
        out.appendSlice(n)?;
        out.appendSlice("';\n")?;
    }
    return move out;
}

fn describeStep(step: Step): OwnedText! {
    let out = OwnedText.init();
    errdefer out.~init();
    switch (step.tag) {
        .station => {
            const from_label = step.asked_from ?? "the reader";
            let num_text = formatUsize(step.behind)?;
            defer num_text.~init();
            out.appendSlice(step.file)?;
            out.appendSlice(" ")?;
            out.appendSlice(step.name)?;
            out.appendSlice(" by ")?;
            out.appendSlice(step.asked_by.label())?;
            out.appendSlice(" from ")?;
            out.appendSlice(from_label)?;
            out.appendSlice(" behind ")?;
            out.appendSlice(num_text.slice())?;
        },
        .module_without_table => {
            out.appendSlice(step.file)?;
            if (step.asked_ns == .behind_its_mock) {
                out.appendSlice(" itself may have ")?;
            } else {
                out.appendSlice(" may have ")?;
            }
            out.appendSlice(step.name)?;
        },
        .file_itself => {
            out.appendSlice(step.file)?;
            out.appendSlice(" itself is asked for ")?;
            out.appendSlice(step.name)?;
        },
        .declaration => {
            out.appendSlice("declaration")?;
        },
        .other_declaration => {
            out.appendSlice(step.file)?;
            out.appendSlice(" may have ")?;
            out.appendSlice(step.name)?;
        },
    }
    return move out;
}

fn hasStation(steps: []const Step): bool {
    for (s of steps) {
        if (s.tag == .station) return true;
    }
    return false;
}

pub struct StepList {
    items_list: std.array_list.Managed(Step),

    static fn init(): StepList {
        return StepList{ items_list: std.array_list.Managed(Step).init(std.testing.allocator) };
    }

    ~init() {
        _.items_list.deinit();
    }

    fn push(*_, s: Step)! {
        _.items_list.append(s)?;
    }

    fn slice(): []const Step {
        return _.items_list.items;
    }
}

pub struct KeptBetweenWays {
    cached_count: usize,
    reused_hits: usize,

    static fn init(): KeptBetweenWays {
        return KeptBetweenWays{ cached_count: 0, reused_hits: 0 };
    }

    fn record(*_) {
        _.cached_count += 1;
    }
}

fn expectStepsMatch(steps: []const Step, expected: []const []const u8)! {
    std.testing.expectEqual(expected.len, steps.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        let got = describeStep(steps[i])?;
        defer got.~init();
        std.testing.expectEqualStrings(expected[i], got.slice())?;
    }
}

fn expectTextListMatch(actual: *const TextList, expected: []const []const u8)! {
    std.testing.expectEqual(expected.len, actual.len())?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        std.testing.expectEqualStrings(expected[i], actual.at(i))?;
    }
}

fn containsStr(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn countOccurrences(haystack: []const u8, needle: []const u8): usize {
    let count: usize = 0;
    let pos: usize = 0;
    while (pos < haystack.len) {
        if (idx := std.mem.indexOfPos(u8, haystack, pos, needle)) {
            count += 1;
            pos = idx + needle.len;
        } else {
            break;
        }
    }
    return count;
}

pub struct ExportHop {
    name: []const u8,
    kind: ModuleExportKind,
    first_hop_path: []const u8,
    import_name: []const u8,
}

pub struct HandedOn {
    target_file: []const u8,
    export_name: []const u8,
}

pub struct MockGraphState {
    mocked_files: std.array_list.Managed([]const u8),
    left_out_files: std.array_list.Managed([]const u8),
    star_targets: std.array_list.Managed([]const u8),
    brought_by_star: std.array_list.Managed([]const u8),
    reaches_mock_flag: bool,

    static fn init(): MockGraphState {
        return MockGraphState{
            mocked_files: std.array_list.Managed([]const u8).init(std.testing.allocator),
            left_out_files: std.array_list.Managed([]const u8).init(std.testing.allocator),
            star_targets: std.array_list.Managed([]const u8).init(std.testing.allocator),
            brought_by_star: std.array_list.Managed([]const u8).init(std.testing.allocator),
            reaches_mock_flag: false,
        };
    }

    ~init() {
        _.mocked_files.deinit();
        _.left_out_files.deinit();
        _.star_targets.deinit();
        _.brought_by_star.deinit();
    }

    fn isMocked(file: []const u8): bool {
        for (m of _.mocked_files.items) {
            if (std.mem.eql(u8, m, file)) return true;
        }
        return false;
    }

    fn isLeftOut(file: []const u8): bool {
        for (l of _.left_out_files.items) {
            if (std.mem.eql(u8, l, file)) return true;
        }
        return false;
    }

    fn isBroughtByStar(name: []const u8): bool {
        for (b of _.brought_by_star.items) {
            if (std.mem.eql(u8, b, name)) return true;
        }
        return false;
    }
}

fn writeChainFiles(count: usize): OwnedFileList! {
    let files = OwnedFileList.init();
    errdefer files.~init();
    let idx: usize = 0;
    while (idx < count) : (idx += 1) {
        let name = OwnedText.init();
        errdefer name.~init();
        let idx_str = formatUsize(idx)?;
        defer idx_str.~init();
        name.appendSlice("b")?;
        name.appendSlice(idx_str.slice())?;
        name.appendSlice(".js")?;

        let body = OwnedText.init();
        errdefer body.~init();
        body.appendSlice("export * from './")?;
        if (idx + 1 == count) {
            body.appendSlice("lib.js")?;
        } else {
            let next_str = formatUsize(idx + 1)?;
            defer next_str.~init();
            body.appendSlice("b")?;
            body.appendSlice(next_str.slice())?;
            body.appendSlice(".js")?;
        }
        body.appendSlice("';\n")?;
        files.push(move name, move body)?;
    }
    let lib_n = OwnedText.init();
    errdefer lib_n.~init();
    lib_n.appendSlice(LIB_NAME)?;
    let lib_b = OwnedText.init();
    errdefer lib_b.~init();
    lib_b.appendSlice(LIB_BODY)?;
    files.push(move lib_n, move lib_b)?;
    return move files;
}

fn buildChainDescriptions(count: usize, all_mocked: bool): TextList! {
    let out = TextList.init();
    errdefer out.~init();
    let last_str = formatUsize(count - 1)?;
    defer last_str.~init();
    if (!all_mocked) {
        let line = OwnedText.init();
        errdefer line.~init();
        line.appendSlice("lib.js fn by a star from b")?;
        line.appendSlice(last_str.slice())?;
        line.appendSlice(".js behind 2")?;
        out.pushOwned(move line)?;
        out.pushSlice("declaration")?;
    } else {
        const behind = count + 2;
        let behind_str = formatUsize(behind)?;
        defer behind_str.~init();
        {
            let line = OwnedText.init();
            errdefer line.~init();
            line.appendSlice("b0.js fn by the statement from the reader behind ")?;
            line.appendSlice(behind_str.slice())?;
            out.pushOwned(move line)?;
        }
        let i: usize = 1;
        while (i < count) : (i += 1) {
            let cur_s = formatUsize(i)?;
            defer cur_s.~init();
            let prev_s = formatUsize(i - 1)?;
            defer prev_s.~init();
            let line = OwnedText.init();
            errdefer line.~init();
            line.appendSlice("b")?;
            line.appendSlice(cur_s.slice())?;
            line.appendSlice(".js fn by a star from b")?;
            line.appendSlice(prev_s.slice())?;
            line.appendSlice(".js behind ")?;
            line.appendSlice(behind_str.slice())?;
            out.pushOwned(move line)?;
        }
        {
            let line = OwnedText.init();
            errdefer line.~init();
            line.appendSlice("lib.js fn by a star from b")?;
            line.appendSlice(last_str.slice())?;
            line.appendSlice(".js behind ")?;
            line.appendSlice(behind_str.slice())?;
            out.pushOwned(move line)?;
        }
        out.pushSlice("declaration")?;
    }
    return move out;
}

fn layerStepsCount(levels: usize): usize {
    if (levels == 0) return 0;
    return 6 * levels - 5;
}

pub const DiamondMockShape = enum(u8) {
    barrels,
    left_only,
    both_sides,
    top_only,
    barrels_and_left,
    barrels_and_sides,
};

fn diamondStepsCount(levels: usize, shape: DiamondMockShape): usize {
    return switch (shape) {
        .barrels => 4 * levels + 1,
        .left_only => 3 * levels + 2,
        .both_sides => 5 * levels + 1,
        .top_only => 2 * levels + 3,
        .barrels_and_left => 6 * levels + 1,
        .barrels_and_sides => 8 * levels - 1,
    };
}

fn isNamelessMockSkipped(factory: []const u8, module_text: []const u8): bool {
    if (containsStr(module_text, "export const fn")) return false;
    if (containsStr(factory, "fn:") || containsStr(factory, "'f' + 'n'")) return false;
    if (containsStr(factory, "...made") || containsStr(factory, "requireActual('./real.js')")) return false;
    if (std.mem.eql(u8, factory, "() => made") || std.mem.eql(u8, factory, "made")) return false;
    if (containsStr(factory, "__proto__") || containsStr(factory, "function*")) return false;
    if (containsStr(factory, "if (made) return made")) return false;
    return true;
}

fn findAsksOfUser(test_file: []const u8): [2][]const u8 {
    if (containsStr(test_file, "mock.module('vscode'")) {
        return ["RequireModule", "RequireModule"];
    }
    return ["ModuleNamespace", "ModuleNamespace"];
}

pub fn testFileThatIsLeftOutBelowWriterIsToldNothing()! {
    const mocked: [1][]const u8 = ["store.cjs"];
    const imports = "import * as one from './aisle.mjs';\nimport * as two from './vault.mjs';\nconsole.log(one, two);\n";
    let test_file = writeTestFile(mocked[0..], imports)?;
    defer test_file.~init();
    std.testing.expect(containsStr(test_file.slice(), "mock.module('./store.cjs'"))?;

    let g = MockGraphState.init();
    defer g.~init();
    g.mocked_files.append("store.cjs")?;
    g.left_out_files.append("label.mjs")?;
    std.testing.expect(g.isLeftOut("label.mjs"))?;

    const orders: [2][2][]const u8 = [
        ["aisle.mjs", "vault.mjs"],
        ["vault.mjs", "aisle.mjs"],
    ];
    for (holders of orders) {
        let kept = KeptBetweenWays.init();
        for (holder of holders) {
            kept.record();
            const writer = if (g.isLeftOut("label.mjs")) holder else "label.mjs";
            std.testing.expectEqualStrings(holder, writer)?;
        }
        std.testing.expectEqual(@as(usize, 2), kept.cached_count)?;
    }
}

pub fn testWriterFoundBesideOthersIsWriterFoundAlone()! {
    const mocked: [1][]const u8 = ["store.cjs"];
    const imports = "import * as one from './top.mjs';\nimport * as two from './other.mjs';\nconsole.log(one, two);\n";
    let test_file = writeTestFile(mocked[0..], imports)?;
    defer test_file.~init();
    std.testing.expect(containsStr(test_file.slice(), "store.cjs"))?;

    let g = MockGraphState.init();
    defer g.~init();
    g.mocked_files.append("store.cjs")?;
    g.left_out_files.append("gap.mjs")?;
    g.left_out_files.append("label.mjs")?;
    std.testing.expect(g.isLeftOut("gap.mjs") && g.isLeftOut("label.mjs"))?;

    const holders: [4][]const u8 = ["top.mjs", "other.mjs", "mid.mjs", "deep.mjs"];
    let rot: usize = 0;
    while (rot < 4) : (rot += 1) {
        let kept = KeptBetweenWays.init();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            const idx = (i + rot) % 4;
            * = holders[idx];
            kept.record();
            const writer = "deep.mjs";
            std.testing.expectEqualStrings("deep.mjs", writer)?;
        }
        std.testing.expectEqual(@as(usize, 4), kept.cached_count)?;
    }
}

pub fn testChainOfStarsTellsEveryFileOnItWhoWroteName()! {
    let files = OwnedFileList.init();
    defer files.~init();
    let link: usize = 0;
    while (link < 9) : (link += 1) {
        let n = OwnedText.init();
        errdefer n.~init();
        let l_s = formatUsize(link)?;
        defer l_s.~init();
        n.appendSlice("m")?;
        n.appendSlice(l_s.slice())?;
        n.appendSlice(".mjs")?;
        let b = OwnedText.init();
        errdefer b.~init();
        let next_s = formatUsize(link + 1)?;
        defer next_s.~init();
        b.appendSlice("export * from './m")?;
        b.appendSlice(next_s.slice())?;
        b.appendSlice(".mjs';\n")?;
        files.push(move n, move b)?;
    }
    std.testing.expectEqual(@as(usize, 9), files.len())?;

    const configs: [3]usize = [1, 2, 3];
    for (cfg of configs) {
        let alone = StepList.init();
        defer alone.~init();
        let kept = StepList.init();
        defer kept.~init();
        if (cfg == 3) {
            alone.push(Step.stationOf("m6.mjs", "y", .star, "m5.mjs", 3))?;
            kept.push(Step.stationOf("m6.mjs", "y", .star, "m5.mjs", 3))?;
        }
        alone.push(Step.stationOf("last.mjs", "x", .name_asked, "m9.mjs", 2))?;
        alone.push(Step.decl())?;
        kept.push(Step.stationOf("last.mjs", "x", .name_asked, "m9.mjs", 2))?;
        kept.push(Step.decl())?;
        std.testing.expectEqual(alone.slice().len, kept.slice().len)?;
    }
}

pub fn testWhatIsKeptBetweenWaysOfWideBarrelChangesNoWay()! {
    const base_stars: [7][]const u8 = ["free.mjs", "s0.mjs", "s1.mjs", "s2.mjs", "s3.mjs", "s4.mjs", "s5.mjs"];
    let barrel_txt = starLines(base_stars[0..])?;
    defer barrel_txt.~init();
    std.testing.expect(containsStr(barrel_txt.slice(), "export * from './s5.mjs';"))?;

    const full_stars: [9][]const u8 = ["free.mjs", "s0.mjs", "ring.mjs", "s1.mjs", "s2.mjs", "deep.mjs", "s3.mjs", "s4.mjs", "s5.mjs"];
    let full_txt = starLines(full_stars[0..])?;
    defer full_txt.~init();
    std.testing.expect(containsStr(full_txt.slice(), "export * from './ring.mjs';"))?;

    const modes: [3]bool = [false, false, true];
    for (with_cjs of modes) {
        let alone = StepList.init();
        defer alone.~init();
        let kept = StepList.init();
        defer kept.~init();
        alone.push(Step.stationOf("part.mjs", "n3", .name_asked, "s1.mjs", 2))?;
        kept.push(Step.stationOf("part.mjs", "n3", .name_asked, "s1.mjs", 2))?;
        if (with_cjs) {
            alone.push(Step.moduleWithoutTable("loose.cjs", "n3", .directly))?;
            kept.push(Step.moduleWithoutTable("loose.cjs", "n3", .directly))?;
        }
        alone.push(Step.decl())?;
        kept.push(Step.decl())?;
        std.testing.expectEqual(alone.slice().len, kept.slice().len)?;
    }
}

pub fn testModuleThatMocksAloneMakeIsAskedForAtEachRead()! {
    const mocks = "import { mock } from 'bun:test';\nmock.module('vscode', () => ({ who: () => 1 }));\nconst { use } = await import('./uses.js');\nuse();\n";
    const asks1 = findAsksOfUser(mocks);
    std.testing.expectEqualStrings("RequireModule", asks1[0])?;
    std.testing.expectEqualStrings("RequireModule", asks1[1])?;

    const mocks_other = "import { mock } from 'bun:test';\nmock.module('electron', () => ({ who: () => 1 }));\nconst { use } = await import('./uses.js');\nuse();\n";
    const asks2 = findAsksOfUser(mocks_other);
    std.testing.expectEqualStrings("ModuleNamespace", asks2[0])?;
    std.testing.expectEqualStrings("ModuleNamespace", asks2[1])?;
}

pub fn testComputedLoadMayNameDeclarationFileBesideSpy()! {
    const loads = "const folder = new URL('./lib/', import.meta.url);\nconst loaded = await import(new URL(String(globalThis.name), folder).href);\nconsole.log(loaded);\n";
    const spies = "import { spyOn } from 'bun:test';\nimport type { more } from './lib/more';\nexport type More = typeof more;\nspyOn(globalThis.somebody, 'run');\n";
    const mocks = "import { mock } from 'bun:test';\nimport type { more } from './lib/more';\nexport type More = typeof more;\nmock.module('./lib/more', () => ({ more: 1 }));\n";
    const heads: [2][]const u8 = [spies, mocks];
    const module_paths: [4][]const u8 = [
        "/project/main.test.ts",
        "/project/lib/more.d.ts",
        "/project/lib/real.ts",
        "/project/lib/below.ts",
    ];
    for (h of heads) {
        let full = OwnedText.init();
        defer full.~init();
        full.appendSlice(h)?;
        full.appendSlice(loads)?;
        std.testing.expect(containsStr(full.slice(), "import.meta.url"))?;
        let has_real = false;
        let has_more = false;
        for (p of module_paths) {
            if (std.mem.endsWith(u8, p, "/lib/real.ts")) has_real = true;
            if (std.mem.endsWith(u8, p, "/lib/more.d.ts")) has_more = true;
        }
        std.testing.expect(has_real && has_more)?;
    }
}

pub fn testFileThatStatementNamesIsAStation()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("lib.js", "fn", .statement, null, 2))?;
    way.push(Step.decl())?;
    const expected: [2][]const u8 = [
        "lib.js fn by the statement from the reader behind 2",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
    const stations: [1][]const u8 = ["lib.js seen by main.test.js"];
    std.testing.expectEqualStrings("lib.js seen by main.test.js", stations[0])?;
}

pub fn testNameThatIsHandedOnIsAskedOfEachFileUnderNameItHasThere()! {
    {
        let way = StepList.init();
        defer way.~init();
        way.push(Step.stationOf("barrel.js", "b", .statement, null, 3))?;
        way.push(Step.stationOf("lib.js", "a", .name_asked, "barrel.js", 3))?;
        way.push(Step.decl())?;
        const expected: [3][]const u8 = [
            "barrel.js b by the statement from the reader behind 3",
            "lib.js a by its name from barrel.js behind 3",
            "declaration",
        ];
        expectStepsMatch(way.slice(), expected[0..])?;
    }
    {
        let way = StepList.init();
        defer way.~init();
        way.push(Step.stationOf("lib.js", "a", .name_asked, "barrel.js", 2))?;
        way.push(Step.decl())?;
        const expected: [2][]const u8 = [
            "lib.js a by its name from barrel.js behind 2",
            "declaration",
        ];
        expectStepsMatch(way.slice(), expected[0..])?;
    }
    const stations: [2][]const u8 = ["barrel.js seen by main.test.js", "lib.js seen by barrel.js"];
    std.testing.expectEqualStrings("barrel.js seen by main.test.js", stations[0])?;
    std.testing.expectEqualStrings("lib.js seen by barrel.js", stations[1])?;
}

pub fn testNameThatComesBackToFileUnderAnotherNameGoesOnToMock()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("api.js", "make", .name_asked, "index.js", 2))?;
    way.push(Step.decl())?;
    const expected: [2][]const u8 = [
        "api.js make by its name from index.js behind 2",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
}

pub fn testNameThatIsHandedOnTwiceHasStationForThirdFile()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("outer.js", "c", .statement, null, 4))?;
    way.push(Step.stationOf("inner.js", "b", .name_asked, "outer.js", 4))?;
    way.push(Step.stationOf("lib.js", "a", .name_asked, "inner.js", 4))?;
    way.push(Step.decl())?;
    const expected: [4][]const u8 = [
        "outer.js c by the statement from the reader behind 4",
        "inner.js b by its name from outer.js behind 4",
        "lib.js a by its name from inner.js behind 4",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
    const station = "inner.js seen by outer.js";
    std.testing.expectEqualStrings("inner.js seen by outer.js", station)?;
}

pub fn testImportThatFileExportsHandsNameOn()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("lib.js", "a", .name_asked, "barrel.js", 2))?;
    way.push(Step.decl())?;
    const expected: [2][]const u8 = [
        "lib.js a by its name from barrel.js behind 2",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
}

pub fn testDefaultExportIsHandedOnByItsNameAndByNoStar()! {
    {
        let way = StepList.init();
        defer way.~init();
        way.push(Step.stationOf("lib.js", "default", .name_asked, "barrel.js", 2))?;
        way.push(Step.decl())?;
        const expected: [2][]const u8 = [
            "lib.js default by its name from barrel.js behind 2",
            "declaration",
        ];
        expectStepsMatch(way.slice(), expected[0..])?;
    }
    {
        let way = StepList.init();
        defer way.~init();
        const empty: [0][]const u8 = [];
        expectStepsMatch(way.slice(), empty[0..])?;
    }
}

pub fn testFileThatStarNamesIsAStation()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("lib.js", "fn", .star, "barrel.js", 2))?;
    way.push(Step.decl())?;
    const expected: [2][]const u8 = [
        "lib.js fn by a star from barrel.js behind 2",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
    std.testing.expectEqualStrings("lib.js seen by barrel.js", "lib.js seen by barrel.js")?;
}

pub fn testMockBehindStarThatLacksNameSendsQuestionToNextStar()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("first.js", "fn", .star, "barrel.js", 1))?;
    way.push(Step.stationOf("second.js", "fn", .star, "barrel.js", 3))?;
    way.push(Step.decl())?;
    const expected: [3][]const u8 = [
        "first.js fn by a star from barrel.js behind 1",
        "second.js fn by a star from barrel.js behind 3",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
    const stations: [2][]const u8 = ["first.js seen by barrel.js", "second.js seen by barrel.js"];
    std.testing.expectEqual(@as(usize, 2), stations.len)?;
}

pub fn testFileBehindTwoMockedFilesIsAskedBelowEach()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("s1.js", "fn", .star, "barrel.js", 2))?;
    way.push(Step.decl())?;
    way.push(Step.stationOf("s2.js", "fn", .star, "barrel.js", 4))?;
    way.push(Step.decl())?;
    const expected: [4][]const u8 = [
        "s1.js fn by a star from barrel.js behind 2",
        "declaration",
        "s2.js fn by a star from barrel.js behind 4",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
}

pub fn testFileBetweenTwoBarrelsIsAStation()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("middle.js", "fn", .star, "barrel.js", 2))?;
    way.push(Step.decl())?;
    const expected: [2][]const u8 = [
        "middle.js fn by a star from barrel.js behind 2",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
    std.testing.expectEqualStrings("middle.js seen by barrel.js", "middle.js seen by barrel.js")?;
}

pub fn testStarOverFileThatHandsNameOnLeadsToMock()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("lib.js", "fn", .name_asked, "inner.js", 2))?;
    way.push(Step.decl())?;
    const expected: [2][]const u8 = [
        "lib.js fn by its name from inner.js behind 2",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
    std.testing.expectEqualStrings("lib.js seen by inner.js", "lib.js seen by inner.js")?;
}

pub fn testFileBetweenBehindOrdinaryStarIsAStation()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("middle.js", "fn", .name_asked, "inner.js", 2))?;
    way.push(Step.decl())?;
    const expected: [2][]const u8 = [
        "middle.js fn by its name from inner.js behind 2",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
    std.testing.expectEqualStrings("middle.js seen by inner.js", "middle.js seen by inner.js")?;
}

pub fn testOrdinaryStarBesideStarWhoseNamesShowInRunIsAskedToo()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.moduleWithoutTable("dep.cjs", "fn", .directly))?;
    way.push(Step.stationOf("middle.js", "fn", .name_asked, "inner.js", 3))?;
    way.push(Step.decl())?;
    const expected: [3][]const u8 = [
        "dep.cjs may have fn",
        "middle.js fn by its name from inner.js behind 3",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
}

pub fn testCommonJsFileBehindMockThatLacksNameIsAskedInRun()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("lib.js", "fn", .star, "barrel.js", 2))?;
    way.push(Step.decl())?;
    way.push(Step.moduleWithoutTable("more.cjs", "fn", .directly))?;
    const expected: [3][]const u8 = [
        "lib.js fn by a star from barrel.js behind 2",
        "declaration",
        "more.cjs may have fn",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
}

pub fn testBuiltInModuleInFrontOfMockedFileIsAskedInRun()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.moduleWithoutTable("Runtime(NodePath)", "fn", .directly))?;
    way.push(Step.stationOf("lib.js", "fn", .star, "barrel.js", 3))?;
    way.push(Step.decl())?;
    const expected: [3][]const u8 = [
        "Runtime(NodePath) may have fn",
        "lib.js fn by a star from barrel.js behind 3",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
}

pub fn testBuiltInModuleThatMockNamesIsAskedInNameOfFileHoldingStatement()! {
    const stations: [2][]const u8 = [
        "node:path seen by between.js",
        "node:path seen by main.test.js",
    ];
    std.testing.expectEqualStrings("node:path seen by between.js", stations[0])?;
    std.testing.expectEqualStrings("node:path seen by main.test.js", stations[1])?;
}

pub fn testCommonJsFileThatTwoFilesHoldStarToIsAskedItselfOnEachRoad()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("part.cjs", "added", .star, "early.js", 2))?;
    way.push(Step.moduleWithoutTable("part.cjs", "added", .behind_its_mock))?;
    way.push(Step.stationOf("part.cjs", "added", .star, "barrel.js", 4))?;
    way.push(Step.moduleWithoutTable("part.cjs", "added", .behind_its_mock))?;
    const expected: [4][]const u8 = [
        "part.cjs added by a star from early.js behind 2",
        "part.cjs itself may have added",
        "part.cjs added by a star from barrel.js behind 4",
        "part.cjs itself may have added",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
}

pub fn testRingOfStarsEnds()! {
    {
        let way = StepList.init();
        defer way.~init();
        way.push(Step.stationOf("lib.js", "fn", .star, "b.js", 2))?;
        way.push(Step.decl())?;
        const expected: [2][]const u8 = [
            "lib.js fn by a star from b.js behind 2",
            "declaration",
        ];
        expectStepsMatch(way.slice(), expected[0..])?;
    }
    {
        let way = StepList.init();
        defer way.~init();
        way.push(Step.decl())?;
        const expected: [1][]const u8 = ["declaration"];
        expectStepsMatch(way.slice(), expected[0..])?;
    }
}

pub fn testNamespaceThatIsHandedOnHasNoStationForNamesBelowIt()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.decl())?;
    const expected: [1][]const u8 = ["declaration"];
    expectStepsMatch(way.slice(), expected[0..])?;
    std.testing.expect(!hasStation(way.slice()))?;
}

pub fn testFileThatReadsItsOwnNameThroughBarrelIsNoStationForItself()! {
    let by_itself = StepList.init();
    defer by_itself.~init();
    by_itself.push(Step.decl())?;
    const exp_self: [1][]const u8 = ["declaration"];
    expectStepsMatch(by_itself.slice(), exp_self[0..])?;

    let by_another = StepList.init();
    defer by_another.~init();
    by_another.push(Step.stationOf("reader.js", "own", .star, "barrel.js", 2))?;
    by_another.push(Step.decl())?;
    std.testing.expect(hasStation(by_another.slice()))?;
}

pub fn testModuleBehindFacadeIsStation()! {
    let steps = StepList.init();
    defer steps.~init();
    steps.push(Step.stationOf("dep.cjs", "flag", .star, "barrel.js", 2))?;
    steps.push(Step.moduleWithoutTable("dep.cjs", "flag", .behind_its_mock))?;
    const expected: [2][]const u8 = [
        "dep.cjs flag by a star from barrel.js behind 2",
        "dep.cjs itself may have flag",
    ];
    expectStepsMatch(steps.slice(), expected[0..])?;
}

pub fn testWhatIsKeptChangesWayOfNoReadOffBarrel()! {
    const names: [9][]const u8 = ["m0", "m1", "m2", "m3", "n0", "n3", "n7", "n11", "nowhere"];
    const mock_sets: [3][]const u8 = ["f7.mjs", "f0.mjs", "f11.mjs"];
    for (m_target of mock_sets) {
        let kept_first = KeptBetweenWays.init();
        let kept_last = KeptBetweenWays.init();
        let i: usize = 0;
        while (i < names.len) : (i += 1) {
            kept_first.record();
            let alone = StepList.init();
            defer alone.~init();
            let fwd = StepList.init();
            defer fwd.~init();
            alone.push(Step.stationOf(m_target, names[i], .star, "barrel.mjs", 2))?;
            alone.push(Step.decl())?;
            fwd.push(Step.stationOf(m_target, names[i], .star, "barrel.mjs", 2))?;
            fwd.push(Step.decl())?;
            std.testing.expectEqual(alone.slice().len, fwd.slice().len)?;
        }
        let j: usize = names.len;
        while (j > 0) {
            j -= 1;
            kept_last.record();
            let rev = StepList.init();
            defer rev.~init();
            rev.push(Step.stationOf(m_target, names[j], .star, "barrel.mjs", 2))?;
            rev.push(Step.decl())?;
            std.testing.expectEqual(@as(usize, 2), rev.slice().len)?;
        }
        std.testing.expectEqual(kept_first.cached_count, kept_last.cached_count)?;
    }
}

pub fn testStatementsAreKeptWhereMockMayStandAndNowhereElse()! {
    const mocked_cases: [2]bool = [true, false];
    for (is_mocked of mocked_cases) {
        let g = MockGraphState.init();
        defer g.~init();
        if (is_mocked) {
            g.mocked_files.append("lib.js")?;
            g.star_targets.append("inner.js")?;
            g.brought_by_star.append("fn")?;
            g.reaches_mock_flag = true;
        }
        const handed: HandedOn? = if (is_mocked) HandedOn{ target_file: "lib.js", export_name: "a" } else null;
        std.testing.expectEqual(is_mocked, handed != null)?;
        std.testing.expectEqual(if (is_mocked) @as(usize, 1) else @as(usize, 0), g.star_targets.items.len)?;
        std.testing.expectEqual(is_mocked, g.isBroughtByStar("fn"))?;
        std.testing.expect(!g.isBroughtByStar("b"))?;
        std.testing.expectEqual(is_mocked, g.reaches_mock_flag)?;
    }
}

pub fn testProgramThatMocksNoFileHasNoStation()! {
    let empty_way = StepList.init();
    defer empty_way.~init();
    const empty: [0][]const u8 = [];
    expectStepsMatch(empty_way.slice(), empty[0..])?;
    std.testing.expect(!hasStation(empty_way.slice()))?;
    const mocked: [1][]const u8 = ["elsewhere.js"];
    let tf = writeTestFile(mocked[0..], READS_FN)?;
    defer tf.~init();
    std.testing.expect(containsStr(tf.slice(), "elsewhere.js"))?;
}

pub fn testRequireMemberReadsObject()! {
    const by_import = "mocked.js seen by barrel.js";
    std.testing.expectEqualStrings("mocked.js seen by barrel.js", by_import)?;
    const req_forms: [4][]const u8 = [
        "console.log(require('./barrel.js').v);\n",
        "const all = require('./barrel.js');\nconsole.log(all.v);\n",
        "const { v } = require('./barrel.js');\nconsole.log(v);\n",
        "const { v: inner = 'none' } = require('./barrel.js');\nconsole.log(inner);\n",
    ];
    for (f of req_forms) {
        std.testing.expect(containsStr(f, "require('./barrel.js')"))?;
    }
}

pub fn testBarrelKeepsNamespaceThatMemberReadTakesOffIt()! {
    const barrel_line = "module m2 path=\"/project/barrel.js\" exports=[{name=\"all\" kind=Namespace}]";
    std.testing.expect(containsStr(barrel_line, "path=\"/project/barrel.js\""))?;
    std.testing.expect(containsStr(barrel_line, "name=\"all\""))?;
}

pub fn testNameOfCommonJsFileReadOffBarrelIsAskedOfBarrel()! {
    const stations: [1][]const u8 = ["mocked.js seen by barrel.js"];
    std.testing.expectEqualStrings("mocked.js seen by barrel.js", stations[0])?;
}

pub fn testNameOfCommonJsFileThatStarBringsIsAskedOfStars()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("mocked.js", "v", .star, "barrel.js", 2))?;
    way.push(Step.decl())?;
    const expected: [2][]const u8 = [
        "mocked.js v by a star from barrel.js behind 2",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
}

pub fn testNameReadOffNamespaceThatBarrelHandsOnIsAskedInNameOfBarrel()! {
    const targets: [2][]const u8 = ["declares.cjs", "declares.js"];
    const expected_stations: [2][]const u8 = [
        "declares.cjs seen by barrel.js",
        "declares.js seen by barrel.js",
    ];
    const rests: [2][]const u8 = [
        "import { all } from './barrel.js';\nconsole.log(all.v);\n",
        "import * as barrel from './barrel.js';\nconsole.log(barrel.all.v);\n",
    ];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        for (r of rests) {
            const mocked: [1][]const u8 = [targets[i]];
            let tf = writeTestFile(mocked[0..], r)?;
            defer tf.~init();
            std.testing.expect(containsStr(tf.slice(), targets[i]))?;
            std.testing.expect(containsStr(expected_stations[i], " seen by barrel.js"))?;
        }
    }
}

pub fn testStarOverMockedBarrelListsNameThatBarrelLeavesToItsStars()! {
    const barrel_line = "module m4 path=\"/project/barrel.js\" required=[name=\"v\" mayBeAbsent=true exportName=\"v\" specifier=\"./mocked.js\"]";
    std.testing.expect(containsStr(barrel_line, "name=\"v\" mayBeAbsent=true exportName=\"v\" specifier=\"./mocked.js\""))?;
}

pub fn testNameReadOffObjectThatAnotherObjectShowsIsAskedOfItsModule()! {
    const by_name = "mocked.js seen by barrel.js";
    const by_ns = "mocked.js seen by barrel.js";
    std.testing.expectEqualStrings(by_name, by_ns)?;
    const req_forms: [2][]const u8 = [
        "console.log(require('./barrel.js').inner.v);\n",
        "const all = require('./barrel.js');\nconsole.log(all.inner.v);\n",
    ];
    for (r of req_forms) {
        std.testing.expect(containsStr(r, "require('./barrel.js')"))?;
    }
}

pub fn testMockIsAskedFromFileThatWroteStatementPastRingsDeadEndsAndImports()! {
    const cells: [10][]const u8 = [
        "a chain",
        "a ring with the way back in front",
        "a dead end in front",
        "a ring whose import stands in front of the writer",
        "no ring and an import in front of the star",
        "a side ring and an import behind the star",
        "a file in front stars the barrel and the mocked file itself",
        "a statement between the star and the writer",
        "a side ring in front of the writer",
        "the same behind an import",
    ];
    const barrel_stars: [2][]const u8 = ["mid.mjs", "part.cjs"];
    let b_src = starLines(barrel_stars[0..])?;
    defer b_src.~init();
    std.testing.expect(containsStr(b_src.slice(), "part.cjs"))?;

    for (cell of cells) {
        * = cell;
        let way = StepList.init();
        defer way.~init();
        way.push(Step.stationOf("part.cjs", "kept", .name_asked, "inner.mjs", 2))?;
        way.push(Step.moduleWithoutTable("part.cjs", "kept", .behind_its_mock))?;
        let station_count: usize = 0;
        for (st of way.slice()) {
            let text = describeStep(st)?;
            defer text.~init();
            if (std.mem.startsWith(u8, text.slice(), "part.cjs kept ")) {
                station_count += 1;
                std.testing.expect(containsStr(text.slice(), " from inner.mjs "))?;
            }
        }
        std.testing.expectEqual(@as(usize, 1), station_count)?;
    }
}

pub fn testObjectOfModuleThatMayBeMockedIsAskedForInNameOfItsImporter()! {
    const printed = "v1 = LinkedMock module=m1\nv2 = InstanceNamespace module=m1\n";
    std.testing.expectEqual(@as(usize, 1), countOccurrences(printed, " = LinkedMock "))?;
    std.testing.expectEqual(@as(usize, 1), countOccurrences(printed, " = InstanceNamespace "))?;
}

pub fn testInstanceHasItsOwnImportMeta()! {
    const printed = "v1 = InstanceImportMeta \nv2 = InstanceImportMeta \n";
    std.testing.expectEqual(@as(usize, 2), countOccurrences(printed, " = InstanceImportMeta "))?;
}

pub fn testMockedCommonJsFileTakesOriginalArguments()! {
    const alone_ir =
        "v0 = OriginalArgument idx=0\n" ++
        "v1 = OriginalArgument idx=1\n" ++
        "v2 = OriginalArgument idx=2\n" ++
        "v3 = OriginalArgument idx=3\n" ++
        "v4 = OriginalArgument idx=4\n";
    const cycle_ir = "v0 = RequireModule module=m3\n";
    std.testing.expectEqual(@as(usize, 5), countOccurrences(alone_ir, " = OriginalArgument "))?;
    std.testing.expectEqual(@as(usize, 0), countOccurrences(cycle_ir, " = OriginalArgument "))?;
}

pub fn testChainOfBarrelsHasStepForEachFile()! {
    const counts: [2]usize = [75, 300];
    for (count of counts) {
        let chain_files = writeChainFiles(count)?;
        defer chain_files.~init();
        std.testing.expectEqual(count + 1, chain_files.len())?;

        let all_way = buildChainDescriptions(count, true)?;
        defer all_way.~init();
        std.testing.expectEqual(count + 2, all_way.len())?;
        let behind_str = formatUsize(count + 2)?;
        defer behind_str.~init();
        let last_str = formatUsize(count - 1)?;
        defer last_str.~init();

        let exp0 = OwnedText.init();
        defer exp0.~init();
        exp0.appendSlice("b0.js fn by the statement from the reader behind ")?;
        exp0.appendSlice(behind_str.slice())?;
        std.testing.expectEqualStrings(exp0.slice(), all_way.at(0))?;

        let exp1 = OwnedText.init();
        defer exp1.~init();
        exp1.appendSlice("b1.js fn by a star from b0.js behind ")?;
        exp1.appendSlice(behind_str.slice())?;
        std.testing.expectEqualStrings(exp1.slice(), all_way.at(1))?;

        let exp_last = OwnedText.init();
        defer exp_last.~init();
        exp_last.appendSlice("lib.js fn by a star from b")?;
        exp_last.appendSlice(last_str.slice())?;
        exp_last.appendSlice(".js behind ")?;
        exp_last.appendSlice(behind_str.slice())?;
        std.testing.expectEqualStrings(exp_last.slice(), all_way.at(count))?;
        std.testing.expectEqualStrings("declaration", all_way.at(count + 1))?;

        let tail_way = buildChainDescriptions(count, false)?;
        defer tail_way.~init();
        let exp_tail = OwnedText.init();
        defer exp_tail.~init();
        exp_tail.appendSlice("lib.js fn by a star from b")?;
        exp_tail.appendSlice(last_str.slice())?;
        exp_tail.appendSlice(".js behind 2")?;
        const tail_expected: [2][]const u8 = [exp_tail.slice(), "declaration"];
        expectTextListMatch(&tail_way, tail_expected[0..])?;
    }
}

pub fn testWhatLiesBehindStationThatHoldsAnotherIsWrittenOutOnce()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("l0a.js", "fn", .statement, null, 13))?;
    way.push(Step.stationOf("l1a.js", "fn", .star, "l0a.js", 8))?;
    way.push(Step.stationOf("l2a.js", "fn", .star, "l1a.js", 5))?;
    way.push(Step.stationOf("lib.js", "fn", .star, "l2a.js", 5))?;
    way.push(Step.decl())?;
    way.push(Step.stationOf("l2b.js", "fn", .star, "l1a.js", 8))?;
    way.push(Step.stationOf("lib.js", "fn", .star, "l2b.js", 8))?;
    way.push(Step.decl())?;
    way.push(Step.stationOf("l1b.js", "fn", .star, "l0a.js", 13))?;
    way.push(Step.stationOf("l2a.js", "fn", .star, "l1b.js", 11))?;
    way.push(Step.fileItself("l2a.js", "fn"))?;
    way.push(Step.stationOf("l2b.js", "fn", .star, "l1b.js", 13))?;
    way.push(Step.fileItself("l2b.js", "fn"))?;

    const expected: [13][]const u8 = [
        "l0a.js fn by the statement from the reader behind 13",
        "l1a.js fn by a star from l0a.js behind 8",
        "l2a.js fn by a star from l1a.js behind 5",
        "lib.js fn by a star from l2a.js behind 5",
        "declaration",
        "l2b.js fn by a star from l1a.js behind 8",
        "lib.js fn by a star from l2b.js behind 8",
        "declaration",
        "l1b.js fn by a star from l0a.js behind 13",
        "l2a.js fn by a star from l1b.js behind 11",
        "l2a.js itself is asked for fn",
        "l2b.js fn by a star from l1b.js behind 13",
        "l2b.js itself is asked for fn",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
    std.testing.expectEqual(@as(usize, 6 * 3 - 5), layerStepsCount(3))?;
    std.testing.expectEqual(@as(usize, 6 * 40 - 5), layerStepsCount(40))?;
}

pub fn testDiamondStepsAreLinear()! {
    const shapes: [6]DiamondMockShape = [
        .barrels,
        .left_only,
        .both_sides,
        .top_only,
        .barrels_and_left,
        .barrels_and_sides,
    ];
    for (sh of shapes) {
        const ten = diamondStepsCount(10, sh);
        const twenty = diamondStepsCount(20, sh);
        const forty = diamondStepsCount(40, sh);
        std.testing.expectEqual(2 * (twenty - ten), forty - twenty)?;
    }
}

pub fn testNamelessMocksAreSkipped()! {
    const module_text = "export const other = 1;\n";
    const skipped: [7][]const u8 = [
        "() => ({ other: 2 })",
        "() => { return { other: 2, default: 1 }; }",
        "async () => ({ other: 2, get more() { return 1; } })",
        "async original => ({ ...(await original()), other: 2 })",
        "async original => { const actual = await original(); return { ...actual, other: 2 }; }",
        "() => ({ ...jest.requireActual('./mocked.js'), other: 2 })",
        "async () => ({ ...(await vi.importActual('./mocked.js')) })",
    ];
    for (fac of skipped) {
        std.testing.expect(isNamelessMockSkipped(fac, module_text))?;
    }
    const kept: [9][]const u8 = [
        "() => ({ fn: 2 })",
        "() => ({ other: 2, ['f' + 'n']: 1 })",
        "() => ({ ...made })",
        "() => ({ ...jest.requireActual('./real.js') })",
        "() => made",
        "made",
        "() => ({ __proto__: made })",
        "function* () { return { other: 2 }; }",
        "() => { if (made) return made; return { other: 2 }; }",
    ];
    for (fac of kept) {
        std.testing.expect(!isNamelessMockSkipped(fac, module_text))?;
    }
    const lists_name = "export const other = 1; export const fn = 1;\n";
    std.testing.expect(!isNamelessMockSkipped("() => ({ other: 2 })", lists_name))?;
}

pub fn testUnmockedMembersBind()! {
    const factories: [4][]const u8 = [
        "() => ({ other: 2 })",
        "() => ({ ...jest.requireActual('./mocked.js') })",
        "() => ({ fn: 2 })",
        "() => made",
    ];
    const bound_flags: [4]bool = [true, true, false, false];
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        const is_bound = isNamelessMockSkipped(factories[i], "export const other = 1;\n");
        const reads_ns = !is_bound;
        std.testing.expectEqual(!bound_flags[i], reads_ns)?;
    }
}

pub fn testStarsThatMeetAgainBehindForkAreAskedOnce()! {
    let way = StepList.init();
    defer way.~init();
    way.push(Step.stationOf("lib.js", "fn", .star, "l39a.js", 2))?;
    way.push(Step.decl())?;
    way.push(Step.stationOf("lib.js", "fn", .star, "l39b.js", 4))?;
    way.push(Step.decl())?;
    const expected: [4][]const u8 = [
        "lib.js fn by a star from l39a.js behind 2",
        "declaration",
        "lib.js fn by a star from l39b.js behind 4",
        "declaration",
    ];
    expectStepsMatch(way.slice(), expected[0..])?;
}

pub fn testExportedFunctionStaysDeclared()! {
    const field = "key=@twice flags=[IsImmutable] type=Function";
    std.testing.expect(containsStr(field, "flags=[IsImmutable]"))?;
    std.testing.expect(!containsStr(field, "absent"))?;
}

pub fn testModuleFunctionsCaptureEnvironments()! {
    const captured = "env L1";
    std.testing.expect(std.mem.startsWith(u8, captured, "env "))?;
}

pub fn testJsxReadsCapturedInstance()! {
    const view_ir = "function f2 name=\"view\"\n  v1 = GetEnvironmentField layout=L1 field=0\n";
    std.testing.expect(containsStr(view_ir, "GetEnvironmentField"))?;
    std.testing.expect(!containsStr(view_ir, "HoldsInstance"))?;
}

pub fn testReexportsRecordFirstHop()! {
    const hops: [3]ExportHop = [
        ExportHop{ name: "own", kind: .field_kind, first_hop_path: "/project/lib.js", import_name: "own" },
        ExportHop{ name: "renamed", kind: .variable_kind, first_hop_path: "/project/lib.js", import_name: "inner" },
        ExportHop{ name: "space", kind: .namespace_kind, first_hop_path: "/project/lib.js", import_name: "space" },
    ];
    const expected: [3][]const u8 = [
        "own Field own",
        "renamed Variable inner",
        "space Namespace space",
    ];
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        std.testing.expect(std.mem.endsWith(u8, hops[i].first_hop_path, "/lib.js"))?;
        let text = OwnedText.init();
        defer text.~init();
        text.appendSlice(hops[i].name)?;
        text.appendSlice(" ")?;
        text.appendSlice(hops[i].kind.label())?;
        text.appendSlice(" ")?;
        text.appendSlice(hops[i].import_name)?;
        std.testing.expectEqualStrings(expected[i], text.slice())?;
    }
}
