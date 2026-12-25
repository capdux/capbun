// Source: bun-v1.5.0 src/bundler/aot/page_bundles.rs | Eco: decouple
//! HTML page bundling, synthetic entry generation, manifest matching, and client asset filtering.

import ism from "../input_source_map.cp";
import mf from "./metafile.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;
pub type ModuleInput = mf.ModuleInput;

pub const ENTRY_NAMESPACE: []const u8 = "bun-aot-page";
pub const ENTRY_FILE_NAME: []const u8 = "page-entry.js";
pub const NO_OUTPUT_FILE: u32 = std.math.maxInt(u32);

pub err PageBundleError { Failed, BuildFailed }

pub enum PageOutputKind: u8 {
    EntryPoint = 0, Chunk = 1, Asset = 2, Sourcemap = 3, Bytecode = 4, PrelinkedModuleGraph = 5,
}
pub enum PageSide: u8 { Server = 0, Client = 1 }
pub enum PageLoader: u8 { Js = 0, Html = 1, Css = 2, File = 3, Other = 4 }

pub struct PageOutputFile {
    dest_path: OwnedBytes = OwnedBytes.init(),
    output_kind: PageOutputKind = .Chunk,
    side: PageSide? = null,
    source_map_index: u32 = NO_OUTPUT_FILE,
    bytecode_index: u32 = NO_OUTPUT_FILE,
    module_info_index: u32 = NO_OUTPUT_FILE,

    static fn make(name: []const u8, kind: PageOutputKind, side: PageSide?, sm_idx: u32): PageOutputFile {
        return PageOutputFile{
            dest_path: OwnedBytes.fromSlice(name),
            output_kind: kind, side: side, source_map_index: sm_idx,
            bytecode_index: NO_OUTPUT_FILE, module_info_index: NO_OUTPUT_FILE,
        };
    }

    fn clone(): PageOutputFile {
        return PageOutputFile{
            dest_path: OwnedBytes.fromSlice(_.dest_path.slice()),
            output_kind: _.output_kind, side: _.side,
            source_map_index: _.source_map_index,
            bytecode_index: _.bytecode_index,
            module_info_index: _.module_info_index,
        };
    }

    ~init() { _.dest_path.~init(); }
}

pub struct PageOutputs {
    manifests: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    output_files: OwnedList<PageOutputFile> = OwnedList<PageOutputFile>.init(),
    inputs: OwnedList<ModuleInput> = OwnedList<ModuleInput>.init(),

    static fn init(): PageOutputs { return PageOutputs{}; }

    ~init() {
        for (*m of _.manifests.sliceMut()) { m.~init(); }
        _.manifests.~init();
        for (*f of _.output_files.sliceMut()) { f.~init(); }
        _.output_files.~init();
        for (*inp of _.inputs.sliceMut()) { inp.~init(); }
        _.inputs.~init();
    }
}

pub struct PageLog {
    errors: usize = 0,
    messages: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),

    fn addError(*_, msg: []const u8) {
        _.errors += 1;
        _.messages.append(OwnedBytes.fromSlice(msg));
    }

    fn hasErrors(): bool { return _.errors > 0; }

    fn appendTo(*_, dst: *PageLog) {
        for (m of _.messages.slice()) { dst.addError(m.slice()); }
    }

    ~init() {
        for (*m of _.messages.sliceMut()) { m.~init(); }
        _.messages.~init();
    }
}

pub struct EmbeddedPages {
    output_files: OwnedList<PageOutputFile> = OwnedList<PageOutputFile>.init(),
    inputs: OwnedList<ModuleInput> = OwnedList<ModuleInput>.init(),

    static fn init(): EmbeddedPages { return EmbeddedPages{}; }

    fn embedPageOutputs(*_, move files: OwnedList<PageOutputFile>, move page_inputs: OwnedList<ModuleInput>) {
        for (f of files.slice()) { _.output_files.append(f.clone()); }
        for (*f of files.sliceMut()) { f.~init(); }
        files.~init();
        for (*inp of page_inputs.sliceMut()) {
            _.inputs.append(inp.cloneMetadataOnly());
            inp.~init();
        }
        page_inputs.~init();
    }

    ~init() {
        for (*f of _.output_files.sliceMut()) { f.~init(); }
        _.output_files.~init();
        for (*inp of _.inputs.sliceMut()) { inp.~init(); }
        _.inputs.~init();
    }
}

pub struct PageTranspilerOptions {
    type_check: bool = false,
    metafile: bool = false,
    metafile_json_path: OwnedBytes = OwnedBytes.init(),
    metafile_markdown_path: OwnedBytes = OwnedBytes.init(),
    bytecode: bool = false,
    output_dir: OwnedBytes = OwnedBytes.init(),
    compile_executable: bool = false,
    public_path: OwnedBytes = OwnedBytes.init(),
    banner: OwnedBytes = OwnedBytes.init(),
    footer: OwnedBytes = OwnedBytes.init(),

    ~init() {
        _.metafile_json_path.~init(); _.metafile_markdown_path.~init();
        _.output_dir.~init(); _.public_path.~init(); _.banner.~init(); _.footer.~init();
    }
}

pub fn configurePageTranspiler(opts: *PageTranspilerOptions, module_prefix: []const u8) {
    opts.type_check = false;
    opts.metafile = false;
    opts.metafile_json_path.~init();
    opts.metafile_json_path = OwnedBytes.init();
    opts.metafile_markdown_path.~init();
    opts.metafile_markdown_path = OwnedBytes.init();
    opts.bytecode = false;
    opts.output_dir.~init();
    opts.output_dir = OwnedBytes.init();
    opts.compile_executable = true;
    opts.public_path.~init();
    opts.public_path = OwnedBytes.fromSlice(module_prefix);
    opts.banner.~init();
    opts.banner = OwnedBytes.init();
    opts.footer.~init();
    opts.footer = OwnedBytes.init();
}

pub struct LoaderMapping {
    extension: []const u8 = "",
    loader: PageLoader = .Other,
}

fn loaderForPath(path: []const u8, overrides: []const LoaderMapping): PageLoader? {
    for (ov of overrides) {
        if (ov.extension.len > 0 && std.mem.endsWith(u8, path, ov.extension)) return ov.loader;
    }
    if (std.mem.endsWith(u8, path, ".html") || std.mem.endsWith(u8, path, ".htm")) return .Html;
    return null;
}

fn pathBasenameLen(path: []const u8): usize {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') return path.len - (i + 1);
    }
    return path.len;
}

pub struct EntrySource {
    path: OwnedBytes = OwnedBytes.init(),
    namespace: []const u8 = ENTRY_NAMESPACE,
    contents: OwnedBytes = OwnedBytes.init(),

    ~init() { _.path.~init(); _.contents.~init(); }
}

pub fn createEntrySource(pages: []const []const u8, loader_overrides: []const LoaderMapping): EntrySource {
    let text = OwnedBytes.init();
    let num_buf: [32]u8 = undefined;
    let i: usize = 0;
    while (i < pages.len) : (i += 1) {
        text.appendSlice("import page");
        const idx_s = std.fmt.bufPrint(num_buf[0..], "{d}", .{ i }) catch "0";
        text.appendSlice(idx_s);
        text.appendSlice(" from ");
        mf.pushJsonString(*text, pages[i]);
        const ld = loaderForPath(pages[i], loader_overrides);
        if (ld == null || ld.? != .Html) {
            text.appendSlice(" with { type: \"html\" }");
        }
        text.appendSlice(";\n");
    }
    text.appendSlice("export default [");
    let j: usize = 0;
    while (j < pages.len) : (j += 1) {
        if (j > 0) text.appendSlice(", ");
        text.appendSlice("page");
        const idx_s = std.fmt.bufPrint(num_buf[0..], "{d}", .{ j }) catch "0";
        text.appendSlice(idx_s);
    }
    text.appendSlice("];\n");

    let entry_path = OwnedBytes.init();
    if (pages.len > 0) {
        const first = pages[0];
        const dir_len = first.len - pathBasenameLen(first);
        entry_path.appendSlice(first[0..dir_len]);
    }
    entry_path.appendSlice(ENTRY_FILE_NAME);
    return EntrySource{ path: move entry_path, namespace: ENTRY_NAMESPACE, contents: move text };
}

pub fn compareSourcePaths(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        const ca = if (a[i] == '\\') '/' else a[i];
        const cb = if (b[i] == '\\') '/' else b[i];
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

struct PagePos {
    path: []const u8 = "",
    pos: usize = 0,
}

fn sortPagePositions(items: []PagePos) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j = i;
        while (j > 0 && compareSourcePaths(items[j - 1].path, items[j].path) > 0) : (j -= 1) {
            const tmp = items[j - 1];
            items[j - 1] = items[j];
            items[j] = tmp;
        }
    }
}

fn findPagePosition(sorted: []const PagePos, target: []const u8): usize? {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cmp = compareSourcePaths(sorted[mid].path, target);
        if (cmp == 0) return sorted[mid].pos;
        if (cmp < 0) lo = mid + 1 else hi = mid;
    }
    return null;
}

pub fn reportPageCount(log: *PageLog, bundled_count: usize, requested_count: usize): PageBundleError {
    let buf: [128]u8 = undefined;
    const msg = std.fmt.bufPrint(buf[0..], "{d} pages were bundled, {d} were asked for", .{ bundled_count, requested_count }) catch "page count mismatch";
    log.addError(msg);
    return error.BuildFailed;
}

pub const WriteManifestFn = *const fn (*!?, u32, *OwnedBytes) bool;

pub fn writePageManifests(
    html_import_paths: []const []const u8,
    pages: []const []const u8,
    manifest_ctx: *!?,
    write_manifest: WriteManifestFn,
    log: *PageLog,
): OwnedList<OwnedBytes>!PageBundleError {
    if (html_import_paths.len != pages.len) {
        return reportPageCount(log, html_import_paths.len, pages.len);
    }
    let positions = OwnedList<PagePos>.init();
    let i: usize = 0;
    while (i < pages.len) : (i += 1) {
        positions.append(PagePos{ path: pages[i], pos: i });
    }
    sortPagePositions(positions.sliceMut());

    let manifests = OwnedList<OwnedBytes>.init();
    let present = OwnedList<bool>.init();
    let k: usize = 0;
    while (k < pages.len) : (k += 1) {
        manifests.append(OwnedBytes.init());
        present.append(false);
    }

    let idx: usize = 0;
    while (idx < html_import_paths.len) : (idx += 1) {
        if (slot := findPagePosition(positions.slice(), html_import_paths[idx])) {
            let m = OwnedBytes.init();
            if (!write_manifest(manifest_ctx, @as(u32, @intCast(idx)), *m)) {
                return error.BuildFailed;
            }
            manifests.sliceMut()[slot].~init();
            manifests.sliceMut()[slot] = move m;
            present.sliceMut()[slot] = true;
        }
    }

    let bundled_count: usize = 0;
    for (ok of present.slice()) { if (ok) bundled_count += 1; }
    if (bundled_count != pages.len) {
        for (*m of manifests.sliceMut()) { m.~init(); }
        manifests.~init();
        return reportPageCount(log, bundled_count, pages.len);
    }
    return move manifests;
}

pub fn isClientOutput(file: PageOutputFile): bool {
    switch (file.output_kind) {
        .Chunk, .EntryPoint, .Asset => {
            if (s := file.side) return s != .Server;
            return true;
        },
        else => return false,
    }
}

pub fn collectClientFiles(move outputs: OwnedList<PageOutputFile>): OwnedList<PageOutputFile> {
    const items = outputs.slice();
    let is_client = OwnedList<bool>.init();
    let is_kept = OwnedList<bool>.init();
    for (f of items) {
        const c = isClientOutput(f);
        is_client.append(c);
        is_kept.append(c);
    }
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (is_client.slice()[i] && items[i].source_map_index != NO_OUTPUT_FILE) {
            const sm_idx: usize = @as(usize, @intCast(items[i].source_map_index));
            if (sm_idx < items.len) is_kept.sliceMut()[sm_idx] = true;
        }
    }

    let new_positions = OwnedList<u32?>.init();
    let next_pos: u32 = 0;
    for (kept of is_kept.slice()) {
        if (kept) {
            new_positions.append(next_pos);
            next_pos += 1;
        } else {
            new_positions.append(null);
        }
    }

    let kept_files = OwnedList<PageOutputFile>.init();
    let j: usize = 0;
    while (j < items.len) : (j += 1) {
        if (!is_kept.slice()[j]) continue;
        let copy = items[j].clone();
        if (copy.source_map_index != NO_OUTPUT_FILE) {
            const old_idx: usize = @as(usize, @intCast(copy.source_map_index));
            copy.source_map_index = if (old_idx < new_positions.len()) (new_positions.slice()[old_idx] ?? NO_OUTPUT_FILE) else NO_OUTPUT_FILE;
        }
        copy.bytecode_index = NO_OUTPUT_FILE;
        copy.module_info_index = NO_OUTPUT_FILE;
        kept_files.append(move copy);
    }
    for (*f of outputs.sliceMut()) { f.~init(); }
    outputs.~init();
    return move kept_files;
}

pub const RunPageBundleFn = *const fn (*!?, EntrySource, []const []const u8, bool, *PageLog, *PageOutputs) bool;

pub struct PageBundleHooks {
    ctx: *!? = null,
    module_prefix: []const u8 = "",
    wants_metafile: bool = false,
    loader_overrides: []const LoaderMapping = [],
    run_bundle: RunPageBundleFn? = null,
}

pub fn bundlePages(
    hooks: PageBundleHooks, embedded: *EmbeddedPages, pages: []const []const u8, log: *PageLog,
): OwnedList<OwnedBytes>!PageBundleError {
    if (pages.len == 0) return OwnedList<OwnedBytes>.init();
    let page_log = PageLog{};
    let outputs = PageOutputs.init();
    const entry = createEntrySource(pages, hooks.loader_overrides);
    let ok = false;
    if (runner := hooks.run_bundle) {
        ok = runner(hooks.ctx, entry, pages, hooks.wants_metafile, *page_log, *outputs);
    }
    const has_page_errors = page_log.hasErrors();
    page_log.appendTo(log);
    if (!ok) {
        if (!has_page_errors) log.addError("BuildFailed while bundling HTML imports");
        return error.Failed;
    }
    let manifests = OwnedList<OwnedBytes>.init();
    for (m of outputs.manifests.slice()) { manifests.append(OwnedBytes.fromSlice(m.slice())); }
    let files_copy = OwnedList<PageOutputFile>.init();
    for (f of outputs.output_files.slice()) { files_copy.append(f.clone()); }
    let inputs_copy = OwnedList<ModuleInput>.init();
    for (inp of outputs.inputs.slice()) { inputs_copy.append(inp.cloneMetadataOnly()); }
    embedded.embedPageOutputs(collectClientFiles(move files_copy), move inputs_copy);
    return move manifests;
}

pub fn verifyPageBundles(): bool {
    let list = OwnedList<PageOutputFile>.init();
    list.append(PageOutputFile.make("server.js", .EntryPoint, .Server, 1));
    list.append(PageOutputFile.make("server.map", .Sourcemap, .Server, NO_OUTPUT_FILE));
    list.append(PageOutputFile.make("client.js", .Chunk, .Client, 3));
    list.append(PageOutputFile.make("client.map", .Sourcemap, .Client, NO_OUTPUT_FILE));
    list.append(PageOutputFile.make("logo.svg", .Asset, null, NO_OUTPUT_FILE));
    list.append(PageOutputFile.make("graph", .PrelinkedModuleGraph, null, NO_OUTPUT_FILE));
    const kept = collectClientFiles(move list);
    if (kept.len() != 3) return false;
    if (!std.mem.eql(u8, kept.slice()[0].dest_path.slice(), "client.js")) return false;
    if (kept.slice()[0].source_map_index != 1) return false;
    if (kept.slice()[2].source_map_index != NO_OUTPUT_FILE) return false;

    let list2 = OwnedList<PageOutputFile>.init();
    let chunk = PageOutputFile.make("client.js", .Chunk, .Client, NO_OUTPUT_FILE);
    chunk.bytecode_index = 4;
    chunk.module_info_index = 5;
    list2.append(move chunk);
    const kept2 = collectClientFiles(move list2);
    if (kept2.slice()[0].bytecode_index != NO_OUTPUT_FILE || kept2.slice()[0].module_info_index != NO_OUTPUT_FILE) return false;

    let list3 = OwnedList<PageOutputFile>.init();
    list3.append(PageOutputFile.make("orphan.map", .Sourcemap, .Client, NO_OUTPUT_FILE));
    list3.append(PageOutputFile.make("client.js", .Chunk, .Client, NO_OUTPUT_FILE));
    const kept3 = collectClientFiles(move list3);
    if (kept3.len() != 1) return false;

    const p1 = ["/p/a \"b\".html"];
    const no_ov: [0]LoaderMapping = undefined;
    const src1 = createEntrySource(p1[0..], no_ov[0..0]);
    if (!std.mem.eql(u8, src1.namespace, ENTRY_NAMESPACE)) return false;
    if (std.mem.indexOf(u8, src1.contents.slice(), "\"/p/a \\\"b\\\".html\"") == null) return false;

    const p2 = ["/q/b.html", "/p/a.html"];
    const src2 = createEntrySource(p2[0..], no_ov[0..0]);
    if (!std.mem.eql(u8, src2.path.slice(), "/q/page-entry.js")) return false;

    let embedded = EmbeddedPages.init();
    let log = PageLog{};
    const no_pages: [0][]const u8 = undefined;
    const empty_m = bundlePages(PageBundleHooks{}, *embedded, no_pages[0..0], *log) catch return false;
    if (empty_m.len() != 0 || log.hasErrors() || embedded.output_files.len() != 0) return false;
    return true;
}
