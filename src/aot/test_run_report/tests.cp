// Source: bun-v1.5.0 src/aot/test_run_report/tests.rs | Eco: decouple

pub struct CaptureRange {
    start: usize,
    end: usize,
}

pub const PieceTag = enum(u8) {
    byte,
    any_byte,
    digit,
    word_byte,
    one_of,
    start,
    end,
    group,
    repeated,
};

pub struct Piece {
    tag: PieceTag,
    byte_val: u8,
    is_negated: bool,
    capture_idx: usize?,
    at_least: usize,
    at_most: usize,
    set_start: usize,
    set_len: usize,
    child_idx: usize,
    alt_start: usize,
    alt_len: usize,

    fn takes(byte: u8, set_pool: []const u8): bool {
        if (_.tag == .byte) return byte == _.byte_val;
        if (_.tag == .any_byte) return true;
        if (_.tag == .digit) return byte >= '0' && byte <= '9';
        if (_.tag == .word_byte) {
            return (byte >= 'a' && byte <= 'z') ||
                (byte >= 'A' && byte <= 'Z') ||
                (byte >= '0' && byte <= '9') ||
                byte == '_';
        }
        if (_.tag == .one_of) {
            const slice = set_pool[_.set_start .. _.set_start + _.set_len];
            let found = false;
            for (b of slice) {
                if (b == byte) {
                    found = true;
                    break;
                }
            }
            return found != _.is_negated;
        }
        return false;
    }
}

pub struct AltSpan {
    start: usize,
    len: usize,
}

pub struct RegexProgram {
    allocator: std.mem.Allocator,
    pieces: std.array_list.Managed(Piece),
    alts: std.array_list.Managed(AltSpan),
    seq_indices: std.array_list.Managed(usize),
    set_pool: std.array_list.Managed(u8),
    groups: usize,
    root: usize,

    static fn init(allocator: std.mem.Allocator): RegexProgram {
        return RegexProgram{
            allocator: allocator,
            pieces: std.array_list.Managed(Piece).init(allocator),
            alts: std.array_list.Managed(AltSpan).init(allocator),
            seq_indices: std.array_list.Managed(usize).init(allocator),
            set_pool: std.array_list.Managed(u8).init(allocator),
            groups: 0,
            root: 0,
        };
    }

    ~init() {
        _.pieces.deinit();
        _.alts.deinit();
        _.seq_indices.deinit();
        _.set_pool.deinit();
    }
}

pub struct CountsOfScan {
    files_at_start: usize,
    files_beside: usize,
    milliseconds: usize,
    builtins: usize,
    names_added: usize,
    exports: usize,
    modules: usize,
    handed_on: usize,
    files_read: usize,
    texts_left_out: usize,
    runners: usize,
    runners_beside_all: usize,
    mocks_any_module: bool,
    hands_on_any_module: bool,
    spies_on_objects_from_somewhere: bool,
}

pub struct CodeOutsideRun {
    files: usize,
    parsed: usize,
    import_what_is_sought: usize,
    take_from_test_runner: usize,
}

pub const FileLeavesOpenTag = enum(u8) {
    mocks_unspelled_module,
    hands_on_unspelled_module,
    lets_spy_on_go,
    may_store_loader_function,
    spies_under_names_from_outside,
    holds_text_that_spies,
};

pub struct FileLeavesOpen {
    tag: FileLeavesOpenTag,
    texts_passed: usize,
    loads_by_unknown_path: bool,
}

fn countsOfClosedRun(): CountsOfScan {
    return CountsOfScan{
        files_at_start: 5,
        files_beside: 2,
        milliseconds: 3,
        builtins: 1,
        names_added: 4,
        exports: 6,
        modules: 7,
        handed_on: 8,
        files_read: 9,
        texts_left_out: 0,
        runners: 0,
        runners_beside_all: 0,
        mocks_any_module: false,
        hands_on_any_module: false,
        spies_on_objects_from_somewhere: false,
    };
}

fn lineOfTexts(allocator: std.mem.Allocator, c: CountsOfScan): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [256]u8 = undefined;
    const s = std.fmt.bufPrint(
        &buf,
        "AOT test run | files that hold code as text which nothing near them can run {d} | of {d} files read {d} can run code that no build has seen, {d} of them beside every test file",
        .{ c.texts_left_out, c.files_read, c.runners, c.runners_beside_all },
    )?;
    out.appendSlice(s)?;
    return out;
}

fn boolWord(b: bool): []const u8 {
    return if (b) "true" else "false";
}

fn lineOfScan(allocator: std.mem.Allocator, c: CountsOfScan): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [384]u8 = undefined;
    const s = std.fmt.bufPrint(
        &buf,
        "AOT test run | scan of {d} files and {d} beside them | {d} ms | sites: built-ins {d} | names added {d} | exports {d} | modules {d} | handed on {d} | mocks any module {s} | hands on any module {s} | spies on objects from somewhere {s}",
        .{
            c.files_at_start,
            c.files_beside,
            c.milliseconds,
            c.builtins,
            c.names_added,
            c.exports,
            c.modules,
            c.handed_on,
            boolWord(c.mocks_any_module),
            boolWord(c.hands_on_any_module),
            boolWord(c.spies_on_objects_from_somewhere),
        },
    )?;
    out.appendSlice(s)?;
    return out;
}

fn lineOfWhatTestsReplace(
    allocator: std.mem.Allocator,
    vars: usize,
    files: usize,
    mocked: usize,
    any_name: bool,
    spelled: usize,
    any_mod: bool,
): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [384]u8 = undefined;
    const s = std.fmt.bufPrint(
        &buf,
        "AOT test run | variables that tests may replace {d} in {d} files | modules that may be mocked {d} | a spy under any name {s} | names that spies on objects from somewhere spell {d} | such a spy may reach any module {s}",
        .{ vars, files, mocked, boolWord(any_name), spelled, boolWord(any_mod) },
    )?;
    out.appendSlice(s)?;
    return out;
}

fn lineOfEsPackagesThatMocksName(allocator: std.mem.Allocator, n: usize): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [128]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "AOT modules | ES packages that mocks name, which may run again {d}", .{n})?;
    out.appendSlice(s)?;
    return out;
}

fn lineOfReloadableFiles(allocator: std.mem.Allocator, esm: usize, cjs: usize, total: usize): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [192]u8 = undefined;
    const s = std.fmt.bufPrint(
        &buf,
        "AOT modules | files that a module mock may load again: ES modules {d} | CommonJS files {d} | of {d} compiled files",
        .{ esm, cjs, total },
    )?;
    out.appendSlice(s)?;
    return out;
}

fn lineOfFilesThatMayRunAgain(allocator: std.mem.Allocator, n: usize): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [128]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "AOT modules | CommonJS files that may run again {d}", .{n})?;
    out.appendSlice(s)?;
    return out;
}

fn lineOfLoadThatGoesOn(allocator: std.mem.Allocator, n: usize): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [128]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "AOT load goes on | with {d} more files that Workers start from", .{n})?;
    out.appendSlice(s)?;
    return out;
}

fn lineOfEntriesThatMayAnswer(allocator: std.mem.Allocator, n: usize): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [192]u8 = undefined;
    const s = std.fmt.bufPrint(
        &buf,
        "AOT test run | an entry in require.cache may answer require() of {d} modules of the library",
        .{n},
    )?;
    out.appendSlice(s)?;
    return out;
}

fn lineOfWhyEveryFile(allocator: std.mem.Allocator, path: []const u8, reason: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [256]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "AOT test run | every file may load again: {s} {s}", .{ path, reason })?;
    out.appendSlice(s)?;
    return out;
}

fn lineOfWhatFileReplaces(allocator: std.mem.Allocator, path: []const u8, m0: []const u8, m1: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [256]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "AOT test run | {s} replaces: {s} {s}", .{ path, m0, m1 })?;
    out.appendSlice(s)?;
    return out;
}

fn lineOfFileChangedOnDisk(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [256]u8 = undefined;
    const s = std.fmt.bufPrint(
        &buf,
        "AOT test run | the run writes, moves or removes a file of its own, which is compared with the disk before it loads: {s}",
        .{path},
    )?;
    out.appendSlice(s)?;
    return out;
}

fn lineOfFileThatLeavesOpen(allocator: std.mem.Allocator, path: []const u8, what: FileLeavesOpen): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [384]u8 = undefined;
    const s = switch (what.tag) {
        .mocks_unspelled_module => std.fmt.bufPrint(&buf, "AOT test run | {s} mocks a module that it does not spell", .{path})?,
        .hands_on_unspelled_module => std.fmt.bufPrint(&buf, "AOT test run | {s} hands on a module that it does not spell", .{path})?,
        .lets_spy_on_go => std.fmt.bufPrint(&buf, "AOT test run | {s} lets spyOn go where nobody sees what it is called with", .{path})?,
        .may_store_loader_function => std.fmt.bufPrint(&buf, "AOT test run | {s} stores a function that the loader calls, or hands on an object that takes one", .{path})?,
        .spies_under_names_from_outside => std.fmt.bufPrint(&buf, "AOT test run | {s} spies on an object from somewhere under a name that it does not spell: {d} texts are passed to it", .{ path, what.texts_passed })?,
        .holds_text_that_spies => std.fmt.bufPrint(&buf, "AOT test run | {s} holds code in a string that spies under a name that nobody reads | it loads by a path that nobody reads itself {s}", .{ path, boolWord(what.loads_by_unknown_path) })?,
    };
    out.appendSlice(s)?;
    return out;
}

fn lineOfPackageThatTakesFromTestRunner(allocator: std.mem.Allocator, path: []const u8, mocks: bool, spies: bool): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [384]u8 = undefined;
    const s = std.fmt.bufPrint(
        &buf,
        "AOT test run | a package takes from the test runner: {s} | mocks a module that it does not spell {s} | spies under a name that it does not spell {s}",
        .{ path, boolWord(mocks), boolWord(spies) },
    )?;
    out.appendSlice(s)?;
    return out;
}

fn lineOfCodeOutsideRun(allocator: std.mem.Allocator, asked: usize, c: CodeOutsideRun): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [384]u8 = undefined;
    const s = std.fmt.bufPrint(
        &buf,
        "AOT test run | files on disk that the run does not reach {d}, asked about {d} files of the run | parsed {d} | of those {d} take from the test runner | {d} take nothing from it and import what is sought",
        .{ c.files, asked, c.parsed, c.take_from_test_runner, c.import_what_is_sought },
    )?;
    out.appendSlice(s)?;
    return out;
}

fn lineOfCodeThatBuildDoesNotSee(allocator: std.mem.Allocator, counts: [6]usize): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [384]u8 = undefined;
    const s = std.fmt.bufPrint(
        &buf,
        "AOT flow | code that the build does not see | loads code by name {d} | loads compiled files by name {d} | evaluates text {d} | imports uncompiled code {d} | runs unseen code {d} | an option admits code {d}",
        .{ counts[0], counts[1], counts[2], counts[3], counts[4], counts[5] },
    )?;
    out.appendSlice(s)?;
    return out;
}

fn basenameAfterSep(path: []const u8): []const u8 {
    let last_sep: usize = 0;
    let found = false;
    let i: usize = 0;
    while (i < path.len) : (i += 1) {
        if (path[i] == '/' || path[i] == '\\') {
            last_sep = i + 1;
            found = true;
        }
    }
    return if (found) path[last_sep..] else path;
}

pub fn testScanAndOpenScan()! {
    const counts = countsOfClosedRun();
    let texts = lineOfTexts(std.testing.allocator, counts)?;
    defer texts.deinit();
    let scan = lineOfScan(std.testing.allocator, counts)?;
    defer scan.deinit();
    std.testing.expectEqualStrings(
        "AOT test run | files that hold code as text which nothing near them can run 0 | of 9 files read 0 can run code that no build has seen, 0 of them beside every test file",
        texts.items,
    )?;
    std.testing.expectEqualStrings(
        "AOT test run | scan of 5 files and 2 beside them | 3 ms | sites: built-ins 1 | names added 4 | exports 6 | modules 7 | handed on 8 | mocks any module false | hands on any module false | spies on objects from somewhere false",
        scan.items,
    )?;
    std.testing.expect(std.mem.startsWith(u8, scan.items, "AOT test run | scan of "))?;
    std.testing.expect(std.mem.indexOf(u8, scan.items, "| mocks any module false |") != null)?;
    std.testing.expect(std.mem.endsWith(u8, scan.items, "spies on objects from somewhere false"))?;

    let open = countsOfClosedRun();
    open.mocks_any_module = true;
    open.hands_on_any_module = true;
    open.spies_on_objects_from_somewhere = true;
    open.texts_left_out = 1;
    open.runners = 3;
    open.runners_beside_all = 2;
    let open_texts = lineOfTexts(std.testing.allocator, open)?;
    defer open_texts.deinit();
    let open_scan = lineOfScan(std.testing.allocator, open)?;
    defer open_scan.deinit();
    std.testing.expect(std.mem.endsWith(u8, open_texts.items, "can run 1 | of 9 files read 3 can run code that no build has seen, 2 of them beside every test file"))?;
    std.testing.expect(std.mem.endsWith(u8, open_scan.items, " | mocks any module true | hands on any module true | spies on objects from somewhere true"))?;
}

pub fn testWhatTestsReplaceAndModulesLines()! {
    let line = lineOfWhatTestsReplace(std.testing.allocator, 3, 12, 1, true, 2, false)?;
    defer line.deinit();
    std.testing.expectEqualStrings(
        "AOT test run | variables that tests may replace 3 in 12 files | modules that may be mocked 1 | a spy under any name true | names that spies on objects from somewhere spell 2 | such a spy may reach any module false",
        line.items,
    )?;
    let es = lineOfEsPackagesThatMocksName(std.testing.allocator, 2)?;
    defer es.deinit();
    std.testing.expectEqualStrings("AOT modules | ES packages that mocks name, which may run again 2", es.items)?;

    let reload = lineOfReloadableFiles(std.testing.allocator, 3, 1, 9)?;
    defer reload.deinit();
    std.testing.expectEqualStrings("AOT modules | files that a module mock may load again: ES modules 3 | CommonJS files 1 | of 9 compiled files", reload.items)?;

    let again = lineOfFilesThatMayRunAgain(std.testing.allocator, 0)?;
    defer again.deinit();
    std.testing.expectEqualStrings("AOT modules | CommonJS files that may run again 0", again.items)?;

    let goes3 = lineOfLoadThatGoesOn(std.testing.allocator, 3)?;
    defer goes3.deinit();
    std.testing.expectEqualStrings("AOT load goes on | with 3 more files that Workers start from", goes3.items)?;

    let goes1 = lineOfLoadThatGoesOn(std.testing.allocator, 1)?;
    defer goes1.deinit();
    std.testing.expectEqualStrings("AOT load goes on | with 1 more files that Workers start from", goes1.items)?;

    let entries = lineOfEntriesThatMayAnswer(std.testing.allocator, 1)?;
    defer entries.deinit();
    std.testing.expect(std.mem.endsWith(u8, entries.items, "of 1 modules of the library"))?;
}

pub fn testWhyEveryFileAndWhatFileReplaces()! {
    let posix = lineOfWhyEveryFile(std.testing.allocator, "/project/helper.js", "loads a file under a query")?;
    defer posix.deinit();
    std.testing.expectEqualStrings("helper.js loads a file under a query", basenameAfterSep(posix.items))?;

    let win = lineOfWhyEveryFile(std.testing.allocator, "C:\\project\\helper.js", "loads a file under a query")?;
    defer win.deinit();
    std.testing.expectEqualStrings("helper.js loads a file under a query", basenameAfterSep(win.items))?;

    let rep = lineOfWhatFileReplaces(std.testing.allocator, "/project/node_modules/or/index.js", "Bun", "Bun.main")?;
    defer rep.deinit();
    std.testing.expectEqualStrings("AOT test run | /project/node_modules/or/index.js replaces: Bun Bun.main", rep.items)?;

    let changed = lineOfFileChangedOnDisk(std.testing.allocator, "/project/c0/lib/one.js")?;
    defer changed.deinit();
    std.testing.expect(std.mem.endsWith(u8, changed.items, "/project/c0/lib/one.js"))?;
}

pub fn testFileLeavesOpenAndPackageAndOutsideRun()! {
    const p = "/p/node_modules/asks/index.js";
    let l1 = lineOfFileThatLeavesOpen(std.testing.allocator, p, FileLeavesOpen{ tag: .mocks_unspelled_module, texts_passed: 0, loads_by_unknown_path: false })?;
    defer l1.deinit();
    std.testing.expectEqualStrings("AOT test run | /p/node_modules/asks/index.js mocks a module that it does not spell", l1.items)?;

    let l2 = lineOfFileThatLeavesOpen(std.testing.allocator, p, FileLeavesOpen{ tag: .hands_on_unspelled_module, texts_passed: 0, loads_by_unknown_path: false })?;
    defer l2.deinit();
    std.testing.expectEqualStrings("AOT test run | /p/node_modules/asks/index.js hands on a module that it does not spell", l2.items)?;

    let l3 = lineOfFileThatLeavesOpen(std.testing.allocator, p, FileLeavesOpen{ tag: .lets_spy_on_go, texts_passed: 0, loads_by_unknown_path: false })?;
    defer l3.deinit();
    std.testing.expect(std.mem.indexOf(u8, l3.items, "asks/index.js lets spyOn go where nobody sees what it is called with") != null)?;

    let l4 = lineOfFileThatLeavesOpen(std.testing.allocator, p, FileLeavesOpen{ tag: .may_store_loader_function, texts_passed: 0, loads_by_unknown_path: false })?;
    defer l4.deinit();
    std.testing.expect(std.mem.endsWith(u8, l4.items, "asks/index.js stores a function that the loader calls, or hands on an object that takes one"))?;

    let l5 = lineOfFileThatLeavesOpen(std.testing.allocator, p, FileLeavesOpen{ tag: .spies_under_names_from_outside, texts_passed: 2, loads_by_unknown_path: false })?;
    defer l5.deinit();
    std.testing.expect(std.mem.endsWith(u8, l5.items, ": 2 texts are passed to it"))?;

    let l6 = lineOfFileThatLeavesOpen(std.testing.allocator, p, FileLeavesOpen{ tag: .holds_text_that_spies, texts_passed: 0, loads_by_unknown_path: true })?;
    defer l6.deinit();
    std.testing.expect(std.mem.endsWith(u8, l6.items, " | it loads by a path that nobody reads itself true"))?;

    let pkg = lineOfPackageThatTakesFromTestRunner(std.testing.allocator, p, true, false)?;
    defer pkg.deinit();
    std.testing.expectEqualStrings(
        "AOT test run | a package takes from the test runner: /p/node_modules/asks/index.js | mocks a module that it does not spell true | spies under a name that it does not spell false",
        pkg.items,
    )?;

    let outside = lineOfCodeOutsideRun(std.testing.allocator, 26, CodeOutsideRun{ files: 6052, parsed: 4505, import_what_is_sought: 1, take_from_test_runner: 1500 })?;
    defer outside.deinit();
    std.testing.expectEqualStrings(
        "AOT test run | files on disk that the run does not reach 6052, asked about 26 files of the run | parsed 4505 | of those 1500 take from the test runner | 1 take nothing from it and import what is sought",
        outside.items,
    )?;

    const unseen_counts: [6]usize = [0, 1, 2, 3, 4, 5];
    let unseen = lineOfCodeThatBuildDoesNotSee(std.testing.allocator, unseen_counts)?;
    defer unseen.deinit();
    std.testing.expectEqualStrings(
        "AOT flow | code that the build does not see | loads code by name 0 | loads compiled files by name 1 | evaluates text 2 | imports uncompiled code 3 | runs unseen code 4 | an option admits code 5",
        unseen.items,
    )?;
}
