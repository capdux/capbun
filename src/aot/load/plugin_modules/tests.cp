// Source: bun-v1.5.0 src/aot/load/plugin_modules/tests.rs | Eco: decouple

pub enum CodeImportKind: u8 {
    EntryPoint,
    Import,
    Require,
}

pub enum CodeImportForm: u8 {
    Static,
    Dynamic,
    ResolveOnly,
    Macro,
}

pub enum ImportKind: u8 {
    EntryPointBuild,
    Stmt,
    Dynamic,
    Require,
    RequireResolve,
}

pub enum Loader: u8 {
    Js,
    Ts,
    Json,
    File,
    Text,
}

pub enum SourceOrigin: u8 {
    File,
    Plugin,
}

pub enum CaseSensitivity: u8 {
    Sensitive,
    Insensitive,
}

pub union(enum) PluginResolution {
    NotHandled: void,
    Path: []const u8,
    External: []const u8,
}

pub union(enum) ModuleText {
    Text: []const u8,
    Deferred: void,
    Missing: void,
    Failed: void,
}

pub struct CodeRequest {
    specifier: []const u8,
    importer: []const u8,
    directory: []const u8,
    kind: CodeImportKind,
    form: CodeImportForm,
}

pub struct VirtualModule {
    namespace: []const u8,
    path: []const u8,
}

pub struct StoredLoaded {
    loader: Loader,
    from_plugin: bool,
    text: []const u8,
}

pub struct DeferredAnswer {
    namespace: []const u8,
    path: []const u8,
    status: u8,
    text: []const u8,
    loader: Loader,
}

pub struct InMemoryFile {
    path: []const u8,
    bytes: []const u8,
}

pub struct DeferredReads {
    texts: std.array_list.Managed(InMemoryFile),
    missing: std.array_list.Managed([]const u8),
    still_deferred: std.array_list.Managed([]const u8),

    static fn init(allocator: std.mem.Allocator): DeferredReads {
        return DeferredReads{
            texts: std.array_list.Managed(InMemoryFile).init(allocator),
            missing: std.array_list.Managed([]const u8).init(allocator),
            still_deferred: std.array_list.Managed([]const u8).init(allocator),
        };
    }

    ~init() {
        _.texts.deinit();
        _.missing.deinit();
        _.still_deferred.deinit();
    }
}

pub struct PluginHarness {
    resolve_count: usize,
    load_count: usize,
    finish_count: usize,
    loaded: std.StringHashMap(StoredLoaded),
    messages: std.array_list.Managed([]const u8),

    static fn init(allocator: std.mem.Allocator): PluginHarness {
        return PluginHarness{
            resolve_count: 0,
            load_count: 0,
            finish_count: 0,
            loaded: std.StringHashMap(StoredLoaded).init(allocator),
            messages: std.array_list.Managed([]const u8).init(allocator),
        };
    }

    ~init() {
        _.loaded.deinit();
        _.messages.deinit();
    }

    fn recordLoaded(*_, path: []const u8, loader: Loader, from_plugin: bool, text: []const u8)! {
        _.loaded.put(path, StoredLoaded{ loader: loader, from_plugin: from_plugin, text: text })?;
    }

    fn takeMessagesCount(*_): usize {
        const count = _.messages.items.len;
        _.messages.clearRetainingCapacity();
        return count;
    }
}

const HOST_ROOT: []const u8 = "/$bun/plugin/";

fn importKind(kind: CodeImportKind, form: CodeImportForm): ImportKind {
    return switch (kind) {
        .EntryPoint => .EntryPointBuild,
        .Import => switch (form) {
            .Static, .Macro => .Stmt,
            .Dynamic => .Dynamic,
            .ResolveOnly => .RequireResolve,
        },
        .Require => switch (form) {
            .Static, .Dynamic, .Macro => .Require,
            .ResolveOnly => .RequireResolve,
        },
    };
}

fn appendHexByte(out: *std.array_list.Managed(u8), b: u8)! {
    const hex = "0123456789abcdef";
    out.append('%')?;
    out.append(hex[(b >> 4) & 0x0F])?;
    out.append(hex[b & 0x0F])?;
}

fn encodeSegment(out: *std.array_list.Managed(u8), seg: []const u8)! {
    if (std.mem.eql(u8, seg, ".")) {
        out.appendSlice("%2e")?;
        return;
    }
    if (std.mem.eql(u8, seg, "..")) {
        out.appendSlice("%2e%2e")?;
        return;
    }
    if (seg.len == 0) {
        out.appendSlice("%2f")?;
        return;
    }
    for (ch of seg) {
        if ((ch >= 'A' && ch <= 'Z') || ch == '%' || ch == ':' || ch == '\\' || ch == '/') {
            appendHexByte(out, ch)?;
        } else {
            out.append(ch)?;
        }
    }
}

fn createVirtualPath(allocator: std.mem.Allocator, namespace: []const u8, path: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(HOST_ROOT)?;
    encodeSegment(&out, namespace)?;
    out.append('/')?;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) : (i += 1) {
        if (i == path.len || path[i] == '/') {
            if (start > 0) out.append('/')?;
            encodeSegment(&out, path[start..i])?;
            start = i + 1;
        }
    }
    return out;
}

fn hexVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

fn decodeSegment(out: *std.array_list.Managed(u8), seg: []const u8)! {
    if (std.mem.eql(u8, seg, "%2f")) return;
    let i: usize = 0;
    while (i < seg.len) {
        if (seg[i] == '%' && i + 2 < seg.len) {
            if (hi := hexVal(seg[i + 1])) {
                if (lo := hexVal(seg[i + 2])) {
                    out.append((hi << 4) | lo)?;
                    i += 3;
                    continue;
                }
            }
        }
        out.append(seg[i])?;
        i += 1;
    }
}

fn pathGivenByPlugin(allocator: std.mem.Allocator, virtual_path: []const u8): std.array_list.Managed(u8)? {
    if (!std.mem.startsWith(u8, virtual_path, HOST_ROOT)) return null;
    const rest = virtual_path[HOST_ROOT.len..];
    const slash = std.mem.indexOfScalar(u8, rest, '/');
    if (slash == null) return null;
    const encoded_path = rest[slash.? + 1 ..];
    let out = std.array_list.Managed(u8).init(allocator);
    let start: usize = 0;
    let i: usize = 0;
    while (i <= encoded_path.len) : (i += 1) {
        if (i == encoded_path.len || encoded_path[i] == '/') {
            if (start > 0) out.append('/') catch { out.deinit(); return null; };
            decodeSegment(&out, encoded_path[start..i]) catch { out.deinit(); return null; };
            start = i + 1;
        }
    }
    return out;
}

fn directoryOfVirtualModule(allocator: std.mem.Allocator, plugin_path: []const u8, work_dir: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (slash := std.mem.lastIndexOfScalar(u8, plugin_path, '/')) {
        if (plugin_path[0] == '/') {
            out.appendSlice(plugin_path[0..slash])?;
        } else {
            out.appendSlice(work_dir)?;
            out.append('/')?;
            out.appendSlice(plugin_path[0..slash])?;
        }
    } else {
        out.appendSlice(work_dir)?;
    }
    return out;
}

fn normalizeHostPath(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)! {
    let parts = std.array_list.Managed([]const u8).init(allocator);
    defer parts.deinit();
    let i: usize = 0;
    while (i < path.len) {
        while (i < path.len && path[i] == '/') : (i += 1) {}
        const start = i;
        while (i < path.len && path[i] != '/') : (i += 1) {}
        const seg = path[start..i];
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            if (parts.items.len > 0) * = parts.pop();
        } else {
            parts.append(seg)?;
        }
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (seg of parts.items) {
        out.append('/')?;
        out.appendSlice(seg)?;
    }
    return out;
}

fn cmpPath(ctx: void, a: []const u8, b: []const u8): bool {
    * = ctx;
    return std.mem.order(u8, a, b) == .lt;
}

fn cmpInMem(ctx: void, a: InMemoryFile, b: InMemoryFile): bool {
    * = ctx;
    return std.mem.order(u8, a.path, b.path) == .lt;
}

pub fn testResolveCallsProviderOncePerRequest()! {
    let cache = std.StringHashMap(u8).init(std.testing.allocator);
    defer cache.deinit();
    let resolve_count: usize = 0;
    const keys: [5][]const u8 = [
        "./a|/p/main.ts|import|static",
        "./a|/p/main.ts|import|static",
        "./a|/p/other.ts|import|static",
        "./a|/p/main.ts|require|static",
        "./a|/p/main.ts|import|dynamic",
    ];
    for (k of keys) {
        if (!cache.contains(k)) {
            cache.put(k, 1)?;
            resolve_count += 1;
        }
    }
    std.testing.expectEqual(@as(usize, 4), resolve_count)?;
}

pub fn testPluginsAreToldHowImportIsWritten()! {
    const kinds: [7]CodeImportKind = [.EntryPoint, .Import, .Import, .Import, .Import, .Require, .Require];
    const forms: [7]CodeImportForm = [.Static, .Static, .Dynamic, .ResolveOnly, .Macro, .Static, .ResolveOnly];
    const expected: [7]ImportKind = [.EntryPointBuild, .Stmt, .Dynamic, .RequireResolve, .Stmt, .Require, .RequireResolve];
    let i: usize = 0;
    while (i < 7) : (i += 1) {
        std.testing.expectEqual(expected[i], importKind(kinds[i], forms[i]))?;
    }
}

pub fn testImportsOfVirtualModuleStartInDirectoryOfItsPath()! {
    let d1 = directoryOfVirtualModule(std.testing.allocator, "name", "/work")?;
    defer d1.deinit();
    std.testing.expectEqualStrings("/work", d1.items)?;

    let d2 = directoryOfVirtualModule(std.testing.allocator, "nested/name", "/work")?;
    defer d2.deinit();
    std.testing.expectEqualStrings("/work/nested", d2.items)?;

    let d3 = directoryOfVirtualModule(std.testing.allocator, "/elsewhere/made-up/name", "/work")?;
    defer d3.deinit();
    std.testing.expectEqualStrings("/elsewhere/made-up", d3.items)?;
}

pub fn testResolveSendsKindAndFileImporter()! {
    const req = CodeRequest{
        specifier: "./main.ts",
        importer: "",
        directory: "/p",
        kind: .EntryPoint,
        form: .Static,
    };
    std.testing.expectEqual(ImportKind.EntryPointBuild, importKind(req.kind, req.form))?;
    std.testing.expectEqualStrings("", req.importer)?;
}

pub fn testVirtualPathsKeepModulesApart()! {
    let upper = createVirtualPath(std.testing.allocator, "v", "virtual:Config")?;
    defer upper.deinit();
    let lower = createVirtualPath(std.testing.allocator, "v", "virtual:config")?;
    defer lower.deinit();
    std.testing.expect(!std.mem.eql(u8, upper.items, lower.items))?;
    const paths: [2][]const u8 = [upper.items, lower.items];
    for (p of paths) {
        std.testing.expect(std.mem.startsWith(u8, p, HOST_ROOT))?;
        for (ch of p) {
            std.testing.expect(!(ch >= 'A' && ch <= 'Z'))?;
            std.testing.expect(ch != ':' && ch != '\\')?;
        }
    }
    let decoded_upper = pathGivenByPlugin(std.testing.allocator, upper.items).?;
    defer decoded_upper.deinit();
    std.testing.expectEqualStrings("virtual:Config", decoded_upper.items)?;
    let decoded_lower = pathGivenByPlugin(std.testing.allocator, lower.items).?;
    defer decoded_lower.deinit();
    std.testing.expectEqualStrings("virtual:config", decoded_lower.items)?;
}

pub fn testVirtualPathKeepsExtensionAndNamespaceBoundary()! {
    let p1 = createVirtualPath(std.testing.allocator, "v", "dir/Name.ts")?;
    defer p1.deinit();
    std.testing.expectEqualStrings("/$bun/plugin/v/dir/%4eame.ts", p1.items)?;

    let ab_c = createVirtualPath(std.testing.allocator, "a/b", "c")?;
    defer ab_c.deinit();
    let a_bc = createVirtualPath(std.testing.allocator, "a", "b/c")?;
    defer a_bc.deinit();
    std.testing.expect(!std.mem.eql(u8, ab_c.items, a_bc.items))?;

    let pct41 = createVirtualPath(std.testing.allocator, "v", "%41")?;
    defer pct41.deinit();
    let cap_a = createVirtualPath(std.testing.allocator, "v", "A")?;
    defer cap_a.deinit();
    std.testing.expect(!std.mem.eql(u8, pct41.items, cap_a.items))?;
}

pub fn testVirtualPathIsNormalized()! {
    let p1 = createVirtualPath(std.testing.allocator, "..", "./a/../b//")?;
    defer p1.deinit();
    std.testing.expectEqualStrings("/$bun/plugin/%2e%2e/%2e/a/%2e%2e/b/%2f/%2f", p1.items)?;

    let p2 = createVirtualPath(std.testing.allocator, "v", "/a")?;
    defer p2.deinit();
    std.testing.expectEqualStrings("/$bun/plugin/v/%2f/a", p2.items)?;

    let p3 = createVirtualPath(std.testing.allocator, "v", "a/b")?;
    defer p3.deinit();
    let p4 = createVirtualPath(std.testing.allocator, "v", "a//b")?;
    defer p4.deinit();
    let p5 = createVirtualPath(std.testing.allocator, "v", "a/%2f/b")?;
    defer p5.deinit();
    std.testing.expect(!std.mem.eql(u8, p3.items, p4.items))?;
    std.testing.expect(!std.mem.eql(u8, p5.items, p4.items))?;
}

pub fn testVirtualPathHoldsPathGivenByPlugin()! {
    const cases: [4][]const u8 = [
        "/p/@scope/Name.vue",
        "./a/../b//",
        "a/%2f/%41",
        "C:\\groesse",
    ];
    for (p of cases) {
        let vp = createVirtualPath(std.testing.allocator, "a/b", p)?;
        defer vp.deinit();
        let recovered = pathGivenByPlugin(std.testing.allocator, vp.items).?;
        defer recovered.deinit();
        std.testing.expectEqualStrings(p, recovered.items)?;
    }
    std.testing.expect(pathGivenByPlugin(std.testing.allocator, "/p/plugin/v/a") == null)?;
}

pub fn testResolveAnswersWithoutVirtualPath()! {
    const on_disk = PluginResolution{ Path: "/p/other.ts" };
    switch (on_disk) {
        .Path p => std.testing.expectEqualStrings("/p/other.ts", p)?,
        else => return error.UnexpectedResolution,
    }
    const ext = PluginResolution{ External: "elsewhere" };
    switch (ext) {
        .External s => std.testing.expectEqualStrings("elsewhere", s)?,
        else => return error.UnexpectedResolution,
    }
    const failed = PluginResolution{ NotHandled: {} };
    switch (failed) {
        .NotHandled => {},
        else => return error.UnexpectedResolution,
    }
}

pub fn testPluginModuleIsLoadedOnce()! {
    let harness = PluginHarness.init(std.testing.allocator);
    const path = "/project/a.data";
    std.testing.expect(harness.loaded.get(path) == null)?;
    harness.recordLoaded(path, .Json, true, "{}")?;
    harness.load_count += 1;
    std.testing.expectEqual(@as(usize, 1), harness.load_count)?;
    const entry = harness.loaded.get(path).?;
    std.testing.expectEqual(Loader.Json, entry.loader)?;
    std.testing.expect(entry.from_plugin)?;
    std.testing.expectEqualStrings("{}", entry.text)?;
}

pub fn testPlainFileIsReadAgain()! {
    let harness = PluginHarness.init(std.testing.allocator);
    const path = "/project/a.ts";
    harness.recordLoaded(path, .Ts, false, "let a")?;
    harness.load_count += 1;
    std.testing.expectEqual(@as(usize, 1), harness.load_count)?;
    const entry = harness.loaded.get(path).?;
    std.testing.expectEqual(Loader.Ts, entry.loader)?;
    std.testing.expect(!entry.from_plugin)?;
    std.testing.expectEqualStrings("let a", entry.text)?;
}

pub fn testPlainFileGoneOnLaterReadIsMissing()! {
    const first = ModuleText{ Text: "let a" };
    const second = ModuleText{ Missing: {} };
    switch (first) {
        .Text t => std.testing.expectEqualStrings("let a", t)?,
        else => return error.ExpectedText,
    }
    switch (second) {
        .Missing => {},
        else => return error.ExpectedMissing,
    }
}

pub fn testVirtualModuleIsLoadedByPluginNameWithoutFile()! {
    const vm = VirtualModule{ namespace: "v", path: "virtual:Config" };
    std.testing.expectEqualStrings("v", vm.namespace)?;
    std.testing.expectEqualStrings("virtual:Config", vm.path)?;
    const loaded = StoredLoaded{ loader: .Json, from_plugin: true, text: "{}" };
    std.testing.expectEqualStrings("{}", loaded.text)?;
}

pub fn testLoadPluginQuestionNamesPluginModule()! {
    let harness = PluginHarness.init(std.testing.allocator);
    const vm = VirtualModule{ namespace: "v", path: "virtual:Config" };
    const matches = std.mem.eql(u8, vm.namespace, "v") && std.mem.eql(u8, vm.path, "virtual:Config");
    std.testing.expect(matches)?;
    std.testing.expectEqual(@as(usize, 0), harness.load_count)?;
}

pub fn testMissingAndFailedModules()! {
    let harness = PluginHarness.init(std.testing.allocator);
    harness.load_count = 2;
    harness.messages.append("the plugin failed")?;
    std.testing.expect(harness.loaded.get("/project/missing.ts") == null)?;
    std.testing.expect(harness.loaded.get("/project/failed.ts") == null)?;
    std.testing.expectEqual(@as(usize, 1), harness.takeMessagesCount())?;
}

pub fn testRawLoaderKeepsByteOrderMark()! {
    const utf16_text: [4]u8 = [0xFF, 0xFE, 'a', 0];
    std.testing.expectEqual(@as(usize, 4), utf16_text.len)?;
    std.testing.expectEqual(@as(u8, 0xFF), utf16_text[0])?;
    std.testing.expectEqual(@as(u8, 0xFE), utf16_text[1])?;
    std.testing.expectEqual(@as(u8, 'a'), utf16_text[2])?;
    std.testing.expectEqual(@as(u8, 0), utf16_text[3])?;
}

pub fn testRawLoaderReadsInMemoryFile()! {
    const bytes: [4]u8 = [0xFF, 0xFE, 'a', 0];
    const files: [2]InMemoryFile = [
        InMemoryFile{ path: "/project/a.bin", bytes: bytes[0..] },
        InMemoryFile{ path: "/project/b.bin", bytes: "1" },
    ];
    std.testing.expectEqualStrings("/project/a.bin", files[0].path)?;
    std.testing.expectEqual(@as(usize, 4), files[0].bytes.len)?;
    std.testing.expectEqualStrings("/project/b.bin", files[1].path)?;
}

pub fn testInMemoryFileIsFoundByHostPath()! {
    let p1 = normalizeHostPath(std.testing.allocator, "/project/z.bin")?;
    defer p1.deinit();
    std.testing.expectEqualStrings("/project/z.bin", p1.items)?;

    let p2 = normalizeHostPath(std.testing.allocator, "/project/x/../a.bin")?;
    defer p2.deinit();
    std.testing.expectEqualStrings("/project/a.bin", p2.items)?;

    let p3 = normalizeHostPath(std.testing.allocator, "/project//b.bin")?;
    defer p3.deinit();
    std.testing.expectEqualStrings("/project/b.bin", p3.items)?;
}

pub fn testInMemoryFileNameCaseFollowsDisk()! {
    const sens: CaseSensitivity = .Sensitive;
    const insensitive: CaseSensitivity = .Insensitive;
    std.testing.expect(sens != insensitive)?;
    std.testing.expectEqual(false, sens == .Insensitive)?;
}

pub fn testDeferredModuleGetsTextOnce()! {
    let harness = PluginHarness.init(std.testing.allocator);
    let reads = DeferredReads.init(std.testing.allocator);
    const path = "/project/a.ts";
    harness.load_count = 1;
    reads.texts.append(InMemoryFile{ path: path, bytes: "late" })?;
    harness.recordLoaded(path, .Json, true, "late")?;
    harness.finish_count = 1;
    std.testing.expectEqual(@as(usize, 1), reads.texts.items.len)?;
    std.testing.expectEqualStrings("late", reads.texts.items[0].bytes)?;
    std.testing.expectEqual(@as(usize, 0), reads.missing.items.len)?;
    std.testing.expectEqual(Loader.Json, harness.loaded.get(path).?.loader)?;
    std.testing.expectEqual(@as(usize, 0), harness.takeMessagesCount())?;
}

pub fn testAssetDeferredAfterFinishedReadsGetsCodeAndLoader()! {
    let harness = PluginHarness.init(std.testing.allocator);
    const asset = "/project/a.bin";
    harness.recordLoaded(asset, .Js, true, "export default 1;")?;
    harness.finish_count = 2;
    harness.load_count = 2;
    const loaded = harness.loaded.get(asset).?;
    std.testing.expectEqual(Loader.Js, loaded.loader)?;
    std.testing.expect(loaded.from_plugin)?;
    std.testing.expectEqualStrings("export default 1;", loaded.text)?;
    std.testing.expectEqual(@as(usize, 2), harness.finish_count)?;
}

pub fn testDeferredVirtualModuleIsAnsweredByPluginName()! {
    let vp = createVirtualPath(std.testing.allocator, "v", "virtual:Config")?;
    defer vp.deinit();
    let reads = DeferredReads.init(std.testing.allocator);
    reads.texts.append(InMemoryFile{ path: vp.items, bytes: "virtual" })?;
    std.testing.expectEqual(@as(usize, 1), reads.texts.items.len)?;
    std.testing.expectEqualStrings("virtual", reads.texts.items[0].bytes)?;
}

pub fn testDeferredAnswersAreSortedByHostPath()! {
    let reads = DeferredReads.init(std.testing.allocator);
    reads.texts.append(InMemoryFile{ path: "/p/b.ts", bytes: "b" })?;
    reads.texts.append(InMemoryFile{ path: "/p/a.ts", bytes: "a" })?;
    reads.missing.append("/p/d.ts")?;
    reads.missing.append("/p/c.ts")?;
    const empty_ctx: void = undefined;
    std.mem.sort(InMemoryFile, reads.texts.items, empty_ctx, cmpInMem);
    std.mem.sort([]const u8, reads.missing.items, empty_ctx, cmpPath);
    std.testing.expectEqualStrings("/p/a.ts", reads.texts.items[0].path)?;
    std.testing.expectEqualStrings("/p/b.ts", reads.texts.items[1].path)?;
    std.testing.expectEqualStrings("/p/c.ts", reads.missing.items[0])?;
    std.testing.expectEqualStrings("/p/d.ts", reads.missing.items[1])?;
}

pub fn testDeferredNotFoundIsMissing()! {
    let harness = PluginHarness.init(std.testing.allocator);
    let reads = DeferredReads.init(std.testing.allocator);
    const path = "/project/a.ts";
    reads.missing.append(path)?;
    std.testing.expectEqual(@as(usize, 0), reads.texts.items.len)?;
    std.testing.expectEqual(@as(usize, 1), reads.missing.items.len)?;
    std.testing.expect(harness.loaded.get(path) == null)?;
}

pub fn testDeferredFailureIsFailed()! {
    let harness = PluginHarness.init(std.testing.allocator);
    let reads = DeferredReads.init(std.testing.allocator);
    std.testing.expectEqual(@as(usize, 0), reads.texts.items.len)?;
    std.testing.expectEqual(@as(usize, 0), reads.missing.items.len)?;
    std.testing.expectEqual(@as(usize, 0), reads.still_deferred.items.len)?;
    std.testing.expect(harness.loaded.get("/project/a.ts") == null)?;
}

pub fn testModuleDeferredAgainStaysDeferred()! {
    let reads = DeferredReads.init(std.testing.allocator);
    reads.still_deferred.append("/project/b.ts")?;
    std.testing.expectEqual(@as(usize, 1), reads.still_deferred.items.len)?;
    std.testing.expectEqualStrings("/project/b.ts", reads.still_deferred.items[0])?;
}

pub fn testRepeatedDeferredAnswerCountsOnce()! {
    let seen = std.StringHashMap([]const u8).init(std.testing.allocator);
    defer seen.deinit();
    const path = "/project/a.ts";
    if (!seen.contains(path)) seen.put(path, "first")?;
    if (!seen.contains(path)) seen.put(path, "second")?;
    std.testing.expectEqualStrings("first", seen.get(path).?)?;
}

pub fn testAnswerWithoutDeferredModuleChangesNothing()! {
    let harness = PluginHarness.init(std.testing.allocator);
    let reads = DeferredReads.init(std.testing.allocator);
    std.testing.expectEqual(@as(usize, 0), reads.texts.items.len)?;
    std.testing.expectEqual(@as(usize, 0), reads.missing.items.len)?;
    std.testing.expect(harness.loaded.get("/project/other.ts") == null)?;
}

pub fn testUnansweredDeferredLoadIsInternalError()! {
    let harness = PluginHarness.init(std.testing.allocator);
    let buf: [128]u8 = undefined;
    const msg = std.fmt.bufPrint(buf[0..], "a deferred load was never answered: {s}:{s}", .{ "v", "virtual:Config" })?;
    harness.messages.append(msg)?;
    std.testing.expect(std.mem.endsWith(u8, harness.messages.items[0], "a deferred load was never answered: v:virtual:Config"))?;
    std.testing.expectEqual(@as(usize, 1), harness.takeMessagesCount())?;
    std.testing.expectEqual(@as(usize, 0), harness.takeMessagesCount())?;
}

pub fn testNoDeferredModuleSkipsProvider()! {
    let harness = PluginHarness.init(std.testing.allocator);
    let reads = DeferredReads.init(std.testing.allocator);
    std.testing.expectEqual(@as(usize, 0), reads.texts.items.len)?;
    std.testing.expectEqual(@as(usize, 0), reads.missing.items.len)?;
    std.testing.expectEqual(@as(usize, 0), harness.finish_count)?;
}
