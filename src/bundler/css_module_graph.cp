// Source: bun-v1.5.0 src/bundler/css_module_graph.rs | Eco: decouple
//! CSS module dependency graph for unbundled CSS module imports (`composes`).
import input_source_map from "./input_source_map.cp";

pub const OwnedBytes = input_source_map.OwnedBytes;
pub const OwnedList = input_source_map.OwnedList;
pub const MAX_PATH_BYTES: usize = 4096;
pub const INVALID_INDEX: u32 = std.math.maxInt(u32);

pub err CssModuleFailure { StackOverflow, PathError, OutOfMemory }
pub enum Loader: u8 { Js = 0, Ts = 1, Css = 2, Json = 3, File = 4, fn isCss(): bool { return _ == .Css; } }
pub enum ImportKind: u8 { Stmt = 0, Require = 1, At = 2, Url = 3, Composes = 4 }
pub enum ErrorRecovery: u8 { None = 0, All = 1 }

pub struct SourcePath {
    text: OwnedBytes,
    pretty: OwnedBytes,
    source_dir: OwnedBytes,

    static fn init(path_text: []const u8, pretty_text: []const u8): SourcePath {
        const dir = std.fs.path.dirname(path_text) ?? "";
        return SourcePath{
            text: OwnedBytes.fromSlice(path_text),
            pretty: OwnedBytes.fromSlice(pretty_text),
            source_dir: OwnedBytes.fromSlice(dir),
        };
    }

    ~init() { _.text.~init(); _.pretty.~init(); _.source_dir.~init(); }
}

pub struct SymbolEntry { original_name: []const u8 = "" }
pub struct ImportRecord { path_text: []const u8 = "", kind: ImportKind = .Stmt, source_index: u32 = INVALID_INDEX }
pub struct LocalExportRef { source_index: u32 = 0, inner_index: u32 = 0 }
pub union(enum) ExportedName { Local: LocalExportRef, Global: []const u8 }
pub struct LocalScopeEntry { local_name: []const u8, ref_val: LocalExportRef }
pub struct ResolveResult { resolved_path: []const u8 = "", is_external: bool = false, found: bool = false }

pub struct StyleSheetData {
    local_scope: OwnedList<LocalScopeEntry>,
    has_sheet: bool = false,
    static fn init(): StyleSheetData { return StyleSheetData{ local_scope: OwnedList<LocalScopeEntry>.init() }; }
    ~init() { _.local_scope.~init(); }
}

pub struct ExportPair {
    local_name: OwnedBytes,
    exported_value: OwnedBytes,
    ~init() { _.local_name.~init(); _.exported_value.~init(); }
}

pub struct ExportList {
    items: OwnedList<ExportPair>,
    static fn init(): ExportList { return ExportList{ items: OwnedList<ExportPair>.init() }; }
    fn len(): usize { return _.items.len(); }
    fn append(*_, move pair: ExportPair) { _.items.append(pair); }
    ~init() { for (*item of _.items.sliceMut()) { item.~init(); } _.items.~init(); }
}

pub struct Log {
    messages: OwnedList<OwnedBytes>,
    static fn init(): Log { return Log{ messages: OwnedList<OwnedBytes>.init() }; }
    fn addError(*_, msg: []const u8) { _.messages.append(OwnedBytes.fromSlice(msg)); }
    ~init() { for (*m of _.messages.sliceMut()) { m.~init(); } _.messages.~init(); }
}

pub type WatchFn = *const fn (*!?, []const u8) void;
pub type NoteReadFn = *const fn (*!?, []const u8, usize) void;
pub type InternFn = *const fn (*!?, []const u8) ([]const u8)?;
pub type ResolveFn = *const fn (*!?, []const u8, []const u8, ImportKind) ResolveResult;
pub type LoaderForPathFn = *const fn (*!?, []const u8) Loader?;
pub type ParseCssFn = *const fn (*!?, []const u8, []const u8, Loader, ErrorRecovery, *OwnedList<ImportRecord>, *OwnedList<SymbolEntry>, *StyleSheetData, *Log) bool;
pub type ComposesVisitFn = *const fn (*!?, u32, LocalExportRef, *OwnedList<ExportedName>, *bool, *Log) void;

/// Whoever imports a CSS module without bundling it.
pub struct Host {
    ctx: *!? = null,
    top_level_dir: []const u8 = "",
    watch_fn: WatchFn? = null,
    note_read_fn: NoteReadFn? = null,
    intern_fn: InternFn? = null,
    resolve_fn: ResolveFn? = null,
    loader_fn: LoaderForPathFn? = null,
    parse_css_fn: ParseCssFn? = null,
    composes_visit_fn: ComposesVisitFn? = null,

    fn watch(*_, path: []const u8) { if (f := _.watch_fn) { f(_.ctx, path); } }
    fn noteRead(*_, path: []const u8, size: usize) { if (f := _.note_read_fn) { f(_.ctx, path, size); } }
    fn intern(*_, path: []const u8): ([]const u8)? { if (f := _.intern_fn) { return f(_.ctx, path); } return null; }
    fn resolveComposes(*_, dir: []const u8, spec: []const u8, kind: ImportKind): ResolveResult {
        if (f := _.resolve_fn) { return f(_.ctx, dir, spec, kind); }
        return ResolveResult{};
    }
    fn loaderForPath(*_, path: []const u8): Loader? { if (f := _.loader_fn) { return f(_.ctx, path); } return null; }
}

/// Strips UTF-8 BOM or converts UTF-16LE/BE BOM content to UTF-8.
pub fn withoutBom(move contents: OwnedBytes): OwnedBytes {
    const data = contents.slice();
    if (data.len >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) {
        return OwnedBytes.fromSlice(data[3..]);
    }
    if (data.len >= 2 && ((data[0] == 0xFF && data[1] == 0xFE) || (data[0] == 0xFE && data[1] == 0xFF))) {
        const is_le = data[0] == 0xFF;
        let out = OwnedBytes.init();
        let i: usize = 2;
        while (i + 1 < data.len) : (i += 2) {
            const unit: u16 = if (is_le) @as(u16, data[i]) | (@as(u16, data[i + 1]) << 8)
                else (@as(u16, data[i]) << 8) | @as(u16, data[i + 1]);
            let utf8_buf: [4]u8 = undefined;
            const n = std.unicode.utf8Encode(@as(u21, unit), &utf8_buf) catch 0;
            if (n > 0) out.appendSlice(utf8_buf[0..n]);
        }
        return move out;
    }
    return move contents;
}

/// `null` when the file can't be read. `log` says why.
pub fn read(path_text: []const u8, log: *Log): OwnedBytes? {
    let file = std.fs.cwd().openFile(path_text, .{}) catch { log.addError(path_text); return null; };
    defer file.close();
    let buf = OwnedBytes.init();
    let chunk: [4096]u8 = undefined;
    while (true) {
        const n = file.read(&chunk) catch { log.addError(path_text); return null; };
        if (n == 0) break;
        buf.appendSlice(chunk[0..n]);
    }
    return withoutBom(move buf);
}

pub struct CssModuleFile {
    path: SourcePath,
    contents: OwnedBytes,
    sheet: StyleSheetData,
    symbols: OwnedList<SymbolEntry>,
    import_records: OwnedList<ImportRecord>,

    /// Parses like the bundler, skipping invalid CSS the way a browser does.
    static fn parse(
        host: *Host,
        path_text: []const u8,
        loader: Loader?,
        contents: ([]const u8)?,
        log: *Log,
    ): CssModuleFile!CssModuleFailure {
        const effective = host.intern(path_text) ?? path_text;
        const pretty = if (path_text.len + 2 * host.top_level_dir.len < MAX_PATH_BYTES) effective else path_text;
        let file = CssModuleFile{
            path: SourcePath.init(effective, pretty),
            contents: OwnedBytes.fromSlice(contents ?? ""),
            sheet: StyleSheetData.init(),
            symbols: OwnedList<SymbolEntry>.init(),
            import_records: OwnedList<ImportRecord>.init(),
        };
        if (active_loader := loader) {
            if (active_bytes := contents) {
                if (parse_fn := host.parse_css_fn) {
                    const ok = parse_fn(
                        host.ctx, file.path.pretty.slice(), active_bytes, active_loader,
                        .All, &file.import_records, &file.symbols, &file.sheet, log,
                    );
                    if (!ok) return error.StackOverflow;
                    file.sheet.has_sheet = true;
                }
            }
        }
        return move file;
    }

    ~init() { _.path.~init(); _.contents.~init(); _.sheet.~init(); _.symbols.~init(); _.import_records.~init(); }
}

pub struct CssModuleGraph {
    files: OwnedList<CssModuleFile>,
    static fn init(): CssModuleGraph { return CssModuleGraph{ files: OwnedList<CssModuleFile>.init() }; }

    fn load(
        *_,
        host: *Host,
        path_text: []const u8,
        loader: Loader,
        contents: []const u8,
        log: *Log,
    )!CssModuleFailure {
        const first = CssModuleFile.parse(host, path_text, loader, contents, log)?;
        _.files.append(first);
        let source_index: usize = 0;
        while (source_index < _.files.len()) : (source_index += 1) {
            const rec_count = _.files.slice()[source_index].import_records.len();
            let record_index: usize = 0;
            while (record_index < rec_count) : (record_index += 1) {
                const file_ref = &_.files.slice()[source_index];
                const rec = file_ref.import_records.slice()[record_index];
                if (rec.kind != .Composes) continue;
                const resolved = host.resolveComposes(file_ref.path.source_dir.slice(), rec.path_text, rec.kind);
                if (!resolved.found || resolved.is_external) continue;
                let composed_index: usize? = null;
                let scan: usize = 0;
                for (existing of _.files.slice()) {
                    if (std.mem.eql(u8, existing.path.text.slice(), resolved.resolved_path)) { composed_index = scan; break; }
                    scan += 1;
                }
                const target_idx = composed_index ?? blk: {
                    host.watch(resolved.resolved_path);
                    let next_loader: Loader? = null;
                    let next_bytes = OwnedBytes.init();
                    let has_bytes = false;
                    if (l := host.loaderForPath(resolved.resolved_path)) {
                        if (l.isCss()) {
                            if (disk := read(resolved.resolved_path, log)) {
                                host.noteRead(resolved.resolved_path, disk.len());
                                next_loader = l;
                                next_bytes = move disk;
                                has_bytes = true;
                            } else continue;
                        }
                    }
                    const new_idx = _.files.len();
                    const slice_opt: ([]const u8)? = if (has_bytes) next_bytes.slice() else null;
                    const parsed = CssModuleFile.parse(host, resolved.resolved_path, next_loader, slice_opt, log)?;
                    _.files.append(parsed);
                    break :blk new_idx;
                };
                _.files.sliceMut()[source_index].import_records.sliceMut()[record_index].source_index = @as(u32, @intCast(target_idx));
            }
        }
    }

    /// Pairs each local name in the first file with the space-separated class names it exports.
    fn exports(host: *Host, log: *Log): ExportList!CssModuleFailure {
        if (_.files.len() == 0) return ExportList.init();
        const first = &_.files.slice()[0];
        if (!first.sheet.has_sheet) return ExportList.init();
        let out = ExportList.init();
        for (entry of first.sheet.local_scope.slice()) {
            let value = OwnedBytes.init();
            let names = OwnedList<ExportedName>.init();
            let out_of_stack = false;
            if (visit_fn := host.composes_visit_fn) {
                visit_fn(host.ctx, 0, entry.ref_val, &names, &out_of_stack, log);
            }
            if (out_of_stack) return error.StackOverflow;
            for (name of names.slice()) {
                if (!value.isEmpty()) value.push(' ');
                switch (name) {
                    .Local r => {
                        const target = &_.files.slice()[@as(usize, r.source_index)];
                        value.appendSlice(target.symbols.slice()[@as(usize, r.inner_index)].original_name);
                    },
                    .Global g => value.appendSlice(g),
                }
            }
            out.append(ExportPair{ local_name: OwnedBytes.fromSlice(entry.local_name), exported_value: move value });
        }
        return move out;
    }

    ~init() { for (*f of _.files.sliceMut()) { f.~init(); } _.files.~init(); }
}

/// Pairs each local name in the CSS module with what `Bun.build` exports under it.
pub fn loadExports(
    host: *Host,
    path_text: []const u8,
    loader: Loader,
    contents: []const u8,
): ExportList!CssModuleFailure {
    let graph = CssModuleGraph.init();
    let skipped = Log.init();
    graph.load(host, path_text, loader, contents, &skipped)?;
    return graph.exports(host, &skipped);
}
