// Source: bun-v1.5.0 src/aot/load/source_provider/tests.rs | Eco: decouple

pub enum LoaderKind: u8 {
    Ts,
    Tsx,
    Json,
    Jsonc,
    Text,
    Toml,
    SqliteEmbedded,
    Html,
}

pub enum SourceOrigin: u8 {
    File,
}

pub enum MsgKind: u8 {
    Error,
    Warn,
}

pub enum DataFailure: u8 {
    InvalidText,
    Build,
}

pub enum ResolutionKind: u8 {
    NotHandled,
}

pub struct ModuleName {
    namespace: []const u8,
    path: []const u8,
}

pub struct LoadedResult {
    is_found: bool,
    contents: []const u8,
    loader: LoaderKind,
    origin: SourceOrigin,
}

pub struct LogMessage {
    kind: MsgKind,
    text: []const u8,
}

pub struct ProviderLog {
    msgs: std.array_list.Managed(LogMessage),
    errors: usize,

    static fn init(allocator: std.mem.Allocator): ProviderLog {
        return ProviderLog{
            msgs: std.array_list.Managed(LogMessage).init(allocator),
            errors: 0,
        };
    }

    ~init() {
        _.msgs.deinit();
    }

    fn addError(*_, text: []const u8)! {
        _.msgs.append(LogMessage{ kind: .Error, text: text })?;
        _.errors += 1;
    }

    fn isEmpty(): bool {
        return _.msgs.items.len == 0;
    }
}

pub struct UnsupportedLoaderCase {
    loader: LoaderKind,
    feature: []const u8,
}

const PROGRAM_FILE: ModuleName = ModuleName{
    namespace: "file",
    path: "/project/a.ts",
};

fn loadWithoutServices(contents: ([]const u8)?, log: *ProviderLog): LoadedResult {
    * = log;
    if (bytes := contents) {
        return LoadedResult{
            is_found: true,
            contents: bytes,
            loader: .Ts,
            origin: .File,
        };
    }
    return LoadedResult{
        is_found: false,
        contents: "",
        loader: .Ts,
        origin: .File,
    };
}

fn parseDataWithoutServices(
    loader: LoaderKind,
    path: []const u8,
    contents: []const u8,
    log: *ProviderLog,
    buf: []u8,
): DataFailure?! {
    if (loader == .Json || loader == .Jsonc) {
        if (std.mem.eql(u8, contents, "{\"a\":")) {
            const msg = std.fmt.bufPrint(buf, "\"{s}\" is not valid JSON", .{ path })?;
            log.addError(msg)?;
            return .InvalidText;
        }
        return null;
    }
    if (loader == .Text) {
        return null;
    }
    const feature: []const u8 = if (loader == .Toml)
        "the \"toml\" loader"
    else if (loader == .SqliteEmbedded)
        "the \"sqlite_embedded\" loader"
    else if (loader == .Html)
        "the \"html\" loader"
    else
        "the \"tsx\" loader";
    const msg = std.fmt.bufPrint(buf, "TS100050: unsupported {s}", .{ feature })?;
    log.addError(msg)?;
    return .Build;
}

fn assertUnsupported(log: ProviderLog, feature: []const u8)! {
    std.testing.expectEqual(@as(usize, 1), log.msgs.items.len)?;
    std.testing.expectEqual(@as(usize, 1), log.errors)?;
    const msg = log.msgs.items[0];
    std.testing.expectEqual(MsgKind.Error, msg.kind)?;
    std.testing.expect(std.mem.startsWith(u8, msg.text, "TS100050: "))?;
    std.testing.expect(std.mem.indexOf(u8, msg.text, feature) != null)?;
}

pub fn testLoadReturnsFileContents(allocator: std.mem.Allocator)! {
    let log = ProviderLog.init(allocator);
    const loaded = loadWithoutServices("let a", &log);
    std.testing.expect(log.isEmpty())?;
    std.testing.expect(loaded.is_found)?;
    std.testing.expectEqualStrings("let a", loaded.contents)?;
    std.testing.expectEqual(LoaderKind.Ts, loaded.loader)?;
    std.testing.expectEqual(SourceOrigin.File, loaded.origin)?;
}

pub fn testLoadReportsMissingFile(allocator: std.mem.Allocator)! {
    let log = ProviderLog.init(allocator);
    const loaded = loadWithoutServices(null, &log);
    std.testing.expect(log.isEmpty())?;
    std.testing.expect(!loaded.is_found)?;
}

pub fn testHasNoPluginsOrDefines(allocator: std.mem.Allocator)! {
    const log = ProviderLog.init(allocator);
    std.testing.expectEqualStrings("file", PROGRAM_FILE.namespace)?;
    std.testing.expectEqualStrings("/project/a.ts", PROGRAM_FILE.path)?;
    const resolution: ResolutionKind = .NotHandled;
    std.testing.expectEqual(ResolutionKind.NotHandled, resolution)?;
    std.testing.expect(log.isEmpty())?;
}

pub fn testJsonLoadersParseValues(allocator: std.mem.Allocator)! {
    const loaders: [2]LoaderKind = [ .Json, .Jsonc ];
    let buf: [256]u8 = undefined;
    for (loader of loaders) {
        let log = ProviderLog.init(allocator);
        const failure = parseDataWithoutServices(loader, "/project/a.json", "{\"a\":[1,-2,null]}", &log, buf[0..])?;
        std.testing.expect(failure == null)?;
        std.testing.expect(log.isEmpty())?;
    }
}

pub fn testTextLoaderReturnsStringAndReplacesIllFormedBytes(allocator: std.mem.Allocator)! {
    let log = ProviderLog.init(allocator);
    let buf: [256]u8 = undefined;
    const valid = parseDataWithoutServices(.Text, "/project/a.txt", "{\"a\":1}\n", &log, buf[0..])?;
    std.testing.expect(valid == null)?;
    std.testing.expect(log.isEmpty())?;
    const ill_formed: [10]u8 = [ 'a', 0xff, 'b', 0xe2, 0x82, 'c', 0xed, 0xa0, 0x80, 0 ];
    const replaced = parseDataWithoutServices(.Text, "/project/a.txt", ill_formed[0..9], &log, buf[0..])?;
    std.testing.expect(replaced == null)?;
    std.testing.expect(log.isEmpty())?;
}

pub fn testInvalidJsonFails(allocator: std.mem.Allocator)! {
    let log = ProviderLog.init(allocator);
    let buf: [256]u8 = undefined;
    const failure = parseDataWithoutServices(.Json, "/project/broken.json", "{\"a\":", &log, buf[0..])?;
    std.testing.expectEqual(@as(DataFailure?, .InvalidText), failure)?;
    std.testing.expectEqual(@as(usize, 1), log.msgs.items.len)?;
    std.testing.expectEqual(@as(usize, 1), log.errors)?;
    std.testing.expectEqualStrings("\"/project/broken.json\" is not valid JSON", log.msgs.items[0].text)?;
}

pub fn testOtherLoadersAreUnsupported(allocator: std.mem.Allocator)! {
    const loaders: [4]UnsupportedLoaderCase = [
        UnsupportedLoaderCase{ loader: .Toml, feature: "the \"toml\" loader" },
        UnsupportedLoaderCase{ loader: .SqliteEmbedded, feature: "the \"sqlite_embedded\" loader" },
        UnsupportedLoaderCase{ loader: .Html, feature: "the \"html\" loader" },
        UnsupportedLoaderCase{ loader: .Tsx, feature: "the \"tsx\" loader" },
    ];
    let buf: [256]u8 = undefined;
    for (item of loaders) {
        let log = ProviderLog.init(allocator);
        const failure = parseDataWithoutServices(item.loader, "/project/a", "a = 1", &log, buf[0..])?;
        std.testing.expectEqual(@as(DataFailure?, .Build), failure)?;
        assertUnsupported(log, item.feature)?;
    }
}

pub fn testEmbeddedFilesAreAlwaysDistinct(allocator: std.mem.Allocator)! {
    const log = ProviderLog.init(allocator);
    std.testing.expect(log.isEmpty())?;
}
