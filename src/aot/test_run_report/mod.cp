// Source: bun-v1.5.0 src/aot/test_run_report/mod.rs | Eco: decouple

import statistics from "../statistics.cp";
import builtins_id from "../builtins/id.cp";

pub type BuiltinId = builtins_id.BuiltinId;

pub struct CountsOfScan {
    files_at_start: usize = 0,
    files_beside: usize = 0,
    milliseconds: u128 = 0,
    builtins: usize = 0,
    names_added: usize = 0,
    exports: usize = 0,
    modules: usize = 0,
    handed_on: usize = 0,
    mocks_any_module: bool = false,
    hands_on_any_module: bool = false,
    spies_on_objects_from_somewhere: bool = false,
    texts_left_out: usize = 0,
    files_read: usize = 0,
    runners: usize = 0,
    runners_beside_all: usize = 0,
    static fn default(): CountsOfScan { return CountsOfScan{}; }
}

pub enum FileLeavesOpenTag: u8 {
    MocksUnspelledModule = 0,
    HandsOnUnspelledModule = 1,
    LetsSpyOnGo = 2,
    MayStoreLoaderFunction = 3,
    SpiesUnderNamesFromOutside = 4,
    HoldsTextThatSpies = 5,
}

pub struct FileLeavesOpen {
    tag: FileLeavesOpenTag = .MocksUnspelledModule,
    texts_passed: usize = 0,
    loads_by_unknown_path: bool = false,
    static fn mocksUnspelledModule(): FileLeavesOpen { return FileLeavesOpen{ tag: .MocksUnspelledModule }; }
    static fn handsOnUnspelledModule(): FileLeavesOpen { return FileLeavesOpen{ tag: .HandsOnUnspelledModule }; }
    static fn letsSpyOnGo(): FileLeavesOpen { return FileLeavesOpen{ tag: .LetsSpyOnGo }; }
    static fn mayStoreLoaderFunction(): FileLeavesOpen { return FileLeavesOpen{ tag: .MayStoreLoaderFunction }; }
    static fn spiesUnderNamesFromOutside(texts_passed: usize): FileLeavesOpen {
        return FileLeavesOpen{ tag: .SpiesUnderNamesFromOutside, texts_passed: texts_passed };
    }
    static fn holdsTextThatSpies(loads_by_unknown_path: bool): FileLeavesOpen {
        return FileLeavesOpen{ tag: .HoldsTextThatSpies, loads_by_unknown_path: loads_by_unknown_path };
    }
}

pub struct CodeOutsideRun {
    files: usize = 0,
    parsed: usize = 0,
    import_what_is_sought: usize = 0,
    take_from_test_runner: usize = 0,
    static fn default(): CodeOutsideRun { return CodeOutsideRun{}; }
}

pub enum UnseenCodeCause: u8 {
    LoadsCodeByName = 0,
    LoadsModuleByName = 1,
    EvaluatesText = 2,
    ImportsUncompiledModule = 3,
    RunsUnseenCode = 4,
    OptionAdmitsCode = 5,
}

pub struct UnseenCodeRecord { cause: UnseenCodeCause }
pub struct EngineUnseenView { records: []const UnseenCodeRecord = "" }

fn say(line: []const u8) {
    std.debug.print("{s}\n", .{ line });
}

fn boolText(v: bool): []const u8 {
    return if (v) "true" else "false";
}

fn fmtBuf(allocator: std.mem.Allocator, comptime fmt: []const u8, args: auto): std.array_list.Managed(u8)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    buf.writer().print(fmt, args)?;
    return move buf;
}

pub fn lineOfTexts(allocator: std.mem.Allocator, counts: CountsOfScan): std.array_list.Managed(u8)! {
    return fmtBuf(
        allocator,
        "AOT test run | files that hold code as text which nothing near them can run {d} | of {d} files read {d} can run code that no build has seen, {d} of them beside every test file",
        .{ counts.texts_left_out, counts.files_read, counts.runners, counts.runners_beside_all },
    );
}

pub fn lineOfScan(allocator: std.mem.Allocator, counts: CountsOfScan): std.array_list.Managed(u8)! {
    return fmtBuf(
        allocator,
        "AOT test run | scan of {d} files and {d} beside them | {d} ms | sites: built-ins {d} | names added {d} | exports {d} | modules {d} | handed on {d} | mocks any module {s} | hands on any module {s} | spies on objects from somewhere {s}",
        .{
            counts.files_at_start,
            counts.files_beside,
            counts.milliseconds,
            counts.builtins,
            counts.names_added,
            counts.exports,
            counts.modules,
            counts.handed_on,
            boolText(counts.mocks_any_module),
            boolText(counts.hands_on_any_module),
            boolText(counts.spies_on_objects_from_somewhere),
        },
    );
}

pub fn sayScan(allocator: std.mem.Allocator, counts: CountsOfScan) {
    if (!statistics.logsStages()) return;
    if (l1 := lineOfTexts(allocator, counts) catch null) {
        let b1 = l1;
        defer b1.deinit();
        say(b1.items);
    }
    if (l2 := lineOfScan(allocator, counts) catch null) {
        let b2 = l2;
        defer b2.deinit();
        say(b2.items);
    }
}

pub fn lineOfWhatTestsReplace(
    allocator: std.mem.Allocator,
    variables: usize,
    files: usize,
    mocked: usize,
    any_name: bool,
    names: usize,
    any_module: bool,
): std.array_list.Managed(u8)! {
    return fmtBuf(
        allocator,
        "AOT test run | variables that tests may replace {d} in {d} files | modules that may be mocked {d} | a spy under any name {s} | names that spies on objects from somewhere spell {d} | such a spy may reach any module {s}",
        .{ variables, files, mocked, boolText(any_name), names, boolText(any_module) },
    );
}

pub fn sayWhatTestsReplace(
    allocator: std.mem.Allocator,
    variables: usize,
    files: usize,
    mocked: usize,
    any_name: bool,
    names: usize,
    any_module: bool,
) {
    if (!statistics.logsStages()) return;
    if (l := lineOfWhatTestsReplace(allocator, variables, files, mocked, any_name, names, any_module) catch null) {
        let b = l; defer b.deinit(); say(b.items);
    }
}

pub fn lineOfFilesThatMayRunAgain(allocator: std.mem.Allocator, count: usize): std.array_list.Managed(u8)! {
    return fmtBuf(allocator, "AOT modules | CommonJS files that may run again {d}", .{ count });
}

pub fn sayFilesThatMayRunAgain(allocator: std.mem.Allocator, count: usize) {
    if (!statistics.logsStages()) return;
    if (l := lineOfFilesThatMayRunAgain(allocator, count) catch null) { let b = l; defer b.deinit(); say(b.items); }
}

pub fn lineOfFilesTakenOutBehindFactories(allocator: std.mem.Allocator, count: usize): std.array_list.Managed(u8)! {
    return fmtBuf(allocator, "AOT test run | files that a factory in flight may take out {d}", .{ count });
}

pub fn sayFilesTakenOutBehindFactories(allocator: std.mem.Allocator, count: usize) {
    if (!statistics.logsStages()) return;
    if (l := lineOfFilesTakenOutBehindFactories(allocator, count) catch null) { let b = l; defer b.deinit(); say(b.items); }
}

pub fn lineOfEsPackagesThatMocksName(allocator: std.mem.Allocator, count: usize): std.array_list.Managed(u8)! {
    return fmtBuf(allocator, "AOT modules | ES packages that mocks name, which may run again {d}", .{ count });
}

pub fn sayEsPackagesThatMocksName(allocator: std.mem.Allocator, count: usize) {
    if (!statistics.logsStages()) return;
    if (l := lineOfEsPackagesThatMocksName(allocator, count) catch null) { let b = l; defer b.deinit(); say(b.items); }
}

pub fn lineOfReloadableFiles(
    allocator: std.mem.Allocator,
    es_modules: usize,
    commonjs_files: usize,
    compiled: usize,
): std.array_list.Managed(u8)! {
    return fmtBuf(
        allocator,
        "AOT modules | files that a module mock may load again: ES modules {d} | CommonJS files {d} | of {d} compiled files",
        .{ es_modules, commonjs_files, compiled },
    );
}

pub fn sayReloadableFiles(allocator: std.mem.Allocator, es_modules: usize, commonjs_files: usize, compiled: usize) {
    if (!statistics.logsStages()) return;
    if (l := lineOfReloadableFiles(allocator, es_modules, commonjs_files, compiled) catch null) { let b = l; defer b.deinit(); say(b.items); }
}

pub fn lineOfCodeOutsideRun(allocator: std.mem.Allocator, asked: usize, counts: CodeOutsideRun): std.array_list.Managed(u8)! {
    return fmtBuf(
        allocator,
        "AOT test run | files on disk that the run does not reach {d}, asked about {d} files of the run | parsed {d} | of those {d} take from the test runner | {d} take nothing from it and import what is sought",
        .{ counts.files, asked, counts.parsed, counts.take_from_test_runner, counts.import_what_is_sought },
    );
}

pub fn sayCodeOutsideRun(allocator: std.mem.Allocator, asked: usize, counts: CodeOutsideRun) {
    if (!statistics.logsStages()) return;
    if (l := lineOfCodeOutsideRun(allocator, asked, counts) catch null) { let b = l; defer b.deinit(); say(b.items); }
}

pub fn lineOfWhoseFiles(
    allocator: std.mem.Allocator,
    of_tests: usize,
    behind_helpers: usize,
    of_product: usize,
    of_neither: usize,
): std.array_list.Managed(u8)! {
    return fmtBuf(
        allocator,
        "AOT test run | files of the project and its packages: the tests' {d}, {d} of them imported by a file that takes nothing from the test runner | the product's {d} | neither's {d}",
        .{ of_tests, behind_helpers, of_product, of_neither },
    );
}

pub fn sayWhoseFiles(
    allocator: std.mem.Allocator,
    of_tests: usize,
    behind_helpers: usize,
    of_product: usize,
    of_neither: usize,
) {
    if (!statistics.logsStages()) return;
    if (l := lineOfWhoseFiles(allocator, of_tests, behind_helpers, of_product, of_neither) catch null) { let b = l; defer b.deinit(); say(b.items); }
}

pub fn lineOfLoadThatGoesOn(allocator: std.mem.Allocator, files_of_workers: usize): std.array_list.Managed(u8)! {
    return fmtBuf(allocator, "AOT load goes on | with {d} more files that Workers start from", .{ files_of_workers });
}

pub fn sayLoadGoesOn(allocator: std.mem.Allocator, files_of_workers: usize) {
    if (files_of_workers == 0 || !statistics.logsStages()) return;
    if (l := lineOfLoadThatGoesOn(allocator, files_of_workers) catch null) { let b = l; defer b.deinit(); say(b.items); }
}

pub fn lineOfEntriesThatMayAnswer(allocator: std.mem.Allocator, modules: usize): std.array_list.Managed(u8)! {
    return fmtBuf(allocator, "AOT test run | an entry in require.cache may answer require() of {d} modules of the library", .{ modules });
}

pub fn sayEntriesMayAnswer(allocator: std.mem.Allocator, modules: usize) {
    if (modules == 0 || !statistics.logsStages()) return;
    if (l := lineOfEntriesThatMayAnswer(allocator, modules) catch null) { let b = l; defer b.deinit(); say(b.items); }
}

pub fn lineOfWhyEveryFile(allocator: std.mem.Allocator, path: []const u8, why: []const u8): std.array_list.Managed(u8)! {
    return fmtBuf(allocator, "AOT test run | every file may load again: {s} {s}", .{ path, why });
}

pub fn sayWhyEveryFile(allocator: std.mem.Allocator, path: []const u8, why: []const u8) {
    if (!statistics.logsStages()) return;
    if (l := lineOfWhyEveryFile(allocator, path, why) catch null) { let b = l; defer b.deinit(); say(b.items); }
}

pub fn lineOfWhatFileReplaces(allocator: std.mem.Allocator, path: []const u8, members: []const BuiltinId): std.array_list.Managed(u8)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    buf.appendSlice("AOT test run | ")?;
    buf.appendSlice(path)?;
    buf.appendSlice(" replaces: ")?;
    let idx: usize = 0;
    for (m of members) {
        if (idx > 0) buf.append(' ')?;
        buf.appendSlice(@tagName(m))?;
        idx += 1;
    }
    return move buf;
}

pub fn sayWhatFileReplaces(allocator: std.mem.Allocator, path: []const u8, members: []const BuiltinId) {
    if (members.len == 0 || !statistics.logsStages()) return;
    if (l := lineOfWhatFileReplaces(allocator, path, members) catch null) { let b = l; defer b.deinit(); say(b.items); }
}

pub fn lineOfFileChangedOnDisk(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)! {
    return fmtBuf(
        allocator,
        "AOT test run | the run writes, moves or removes a file of its own, which is compared with the disk before it loads: {s}",
        .{ path },
    );
}

pub fn sayFileChangedOnDisk(allocator: std.mem.Allocator, path: []const u8) {
    if (!statistics.logsStages()) return;
    if (l := lineOfFileChangedOnDisk(allocator, path) catch null) { let b = l; defer b.deinit(); say(b.items); }
}

pub fn lineOfFileThatLeavesOpen(allocator: std.mem.Allocator, path: []const u8, what: FileLeavesOpen): std.array_list.Managed(u8)! {
    return switch (what.tag) {
        .MocksUnspelledModule => fmtBuf(allocator, "AOT test run | {s} mocks a module that it does not spell", .{ path }),
        .HandsOnUnspelledModule => fmtBuf(allocator, "AOT test run | {s} hands on a module that it does not spell", .{ path }),
        .LetsSpyOnGo => fmtBuf(allocator, "AOT test run | {s} lets spyOn go where nobody sees what it is called with", .{ path }),
        .MayStoreLoaderFunction => fmtBuf(allocator, "AOT test run | {s} stores a function that the loader calls, or hands on an object that takes one", .{ path }),
        .SpiesUnderNamesFromOutside => fmtBuf(
            allocator,
            "AOT test run | {s} spies on an object from somewhere under a name that it does not spell: {d} texts are passed to it",
            .{ path, what.texts_passed },
        ),
        .HoldsTextThatSpies => fmtBuf(
            allocator,
            "AOT test run | {s} holds code in a string that spies under a name that nobody reads | it loads by a path that nobody reads itself {s}",
            .{ path, boolText(what.loads_by_unknown_path) },
        ),
    };
}

pub fn sayFileLeavesOpen(allocator: std.mem.Allocator, path: []const u8, what: FileLeavesOpen) {
    if (!statistics.logsStages()) return;
    if (l := lineOfFileThatLeavesOpen(allocator, path, what) catch null) { let b = l; defer b.deinit(); say(b.items); }
}

pub fn lineOfPackageThatTakesFromTestRunner(
    allocator: std.mem.Allocator,
    path: []const u8,
    mocks_unspelled_module: bool,
    spies_under_unspelled_name: bool,
): std.array_list.Managed(u8)! {
    return fmtBuf(
        allocator,
        "AOT test run | a package takes from the test runner: {s} | mocks a module that it does not spell {s} | spies under a name that it does not spell {s}",
        .{ path, boolText(mocks_unspelled_module), boolText(spies_under_unspelled_name) },
    );
}

pub fn sayPackageTakesFromTestRunner(
    allocator: std.mem.Allocator,
    path: []const u8,
    mocks_unspelled_module: bool,
    spies_under_unspelled_name: bool,
) {
    if (!(mocks_unspelled_module || spies_under_unspelled_name) || !statistics.logsStages()) return;
    if (l := lineOfPackageThatTakesFromTestRunner(allocator, path, mocks_unspelled_module, spies_under_unspelled_name) catch null) {
        let b = l; defer b.deinit(); say(b.items);
    }
}

const CAUSES_OF_UNSEEN_CODE: [6]UnseenCodeCause = [
    .LoadsCodeByName, .LoadsModuleByName, .EvaluatesText, .ImportsUncompiledModule, .RunsUnseenCode, .OptionAdmitsCode,
];

pub fn lineOfCodeThatBuildDoesNotSee(allocator: std.mem.Allocator, records: [6]usize): std.array_list.Managed(u8)! {
    return fmtBuf(
        allocator,
        "AOT flow | code that the build does not see | loads code by name {d} | loads compiled files by name {d} | evaluates text {d} | imports uncompiled code {d} | runs unseen code {d} | an option admits code {d}",
        .{ records[0], records[1], records[2], records[3], records[4], records[5] },
    );
}

pub fn sayCodeThatBuildDoesNotSee(allocator: std.mem.Allocator, engine: EngineUnseenView) {
    if (!statistics.logsStages()) return;
    let counts: [6]usize = [ 0, 0, 0, 0, 0, 0 ];
    for (rec of engine.records) {
        let idx: usize = 0;
        for (cause of CAUSES_OF_UNSEEN_CODE) {
            if (rec.cause == cause) counts[idx] += 1;
            idx += 1;
        }
    }
    if (l := lineOfCodeThatBuildDoesNotSee(allocator, counts) catch null) { let b = l; defer b.deinit(); say(b.items); }
}
