// Source: bun-v1.5.0 src/bundler/aot/output.rs | Eco: decouple
//! Entry point naming, embedded asset reconciliation, and final AOT output assembly.

import ism from "../input_source_map.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;

pub const INVALID_SOURCE_MAP_INDEX: u32 = std.math.maxInt(u32);
const UP_PREFIX: []const u8 = "_.._/";

pub enum OperatingSystem: u8 { Linux = 0, MacOS = 1, Windows = 2, Other = 3 }
pub enum OutputKind: u8 { EntryPoint = 0, Asset = 1, Chunk = 2, SourceMap = 3, Bytecode = 4 }
pub enum Side: u8 { Server = 0, Client = 1 }
pub enum Loader: u8 { Js = 0, Jsx = 1, Ts = 2, Tsx = 3, Css = 4, File = 5, Other = 6 }

fn isPathSep(ch: u8): bool {
    return ch == '/' || ch == '\\';
}

pub fn toPortableInPlace(buf: []u8) {
    let i: usize = 0;
    while (i < buf.len) : (i += 1) {
        if (buf[i] == '\\') buf[i] = '/';
    }
}

pub fn withoutLeadingDotSlash(path: []const u8): []const u8 {
    let cur = path;
    while (std.mem.startsWith(u8, cur, "./")) {
        cur = cur[2..];
    }
    return cur;
}

/// Converts leading `../` segments into `_.._/` segments used inside compiled executables.
pub fn spellFoldersAboveRoot(path: []const u8): OwnedBytes {
    let level: usize = 0;
    let rest = path;
    while (std.mem.startsWith(u8, rest, "../")) {
        level += 1;
        rest = rest[3..];
    }
    if (std.mem.eql(u8, rest, "..")) {
        level += 1;
        rest = "";
    }
    let out = OwnedBytes.init();
    let i: usize = 0;
    while (i < level) : (i += 1) { out.appendSlice(UP_PREFIX); }
    out.appendSlice(rest);
    return move out;
}

/// Translates a `public_path` outside `module_prefix` (for example `/$bunfs/_.._/_.._/x.mjs`) into
/// its plain executable source name relative to the root.
pub fn nameInPlainExecutable(module_prefix: []const u8, levels_above_root: usize, public_path: []const u8): OwnedBytes? {
    if (levels_above_root == 0 || !std.mem.endsWith(u8, module_prefix, "root/")) return null;
    const base_prefix = module_prefix[0..module_prefix.len - 5];
    if (!std.mem.startsWith(u8, public_path, base_prefix)) return null;
    let rest = public_path[base_prefix.len..];
    let markers: usize = 0;
    while (std.mem.startsWith(u8, rest, UP_PREFIX)) {
        markers += 1;
        rest = rest[UP_PREFIX.len..];
    }
    if (markers == 0 || markers > levels_above_root) return null;
    const needed = levels_above_root - markers + 1;
    let out = OwnedBytes.init();
    let i: usize = 0;
    while (i < needed) : (i += 1) { out.appendSlice(UP_PREFIX); }
    out.appendSlice(rest);
    return move out;
}

pub struct OutputFileEntry {
    dest_path: OwnedBytes = OwnedBytes.init(),
    src_path: OwnedBytes = OwnedBytes.init(),
    value: OwnedBytes = OwnedBytes.init(),
    loader: Loader = .Js,
    input_loader: Loader = .Js,
    size: usize = 0,
    size_without_sourcemap: usize = 0,
    output_kind: OutputKind = .EntryPoint,
    side: Side? = .Server,
    entry_point_index: u32? = null,
    source_map_index: u32 = INVALID_SOURCE_MAP_INDEX,
    is_executable: bool = false,
    ~init() { _.dest_path.~init(); _.src_path.~init(); _.value.~init(); }
}

pub struct AotEntryPoint {
    source_path: OwnedBytes = OwnedBytes.init(),
    module_path: OwnedBytes = OwnedBytes.init(),

    /// The path of an entry point has host separators (`C:\a\b.ts`). That of an embedded file uses `/`.
    fn isSourceOf(embedded: OutputFileEntry, host: OperatingSystem): bool {
        const is_win = host == .Windows;
        const entry = _.source_path.slice();
        const copy = embedded.src_path.slice();
        if (entry.len != copy.len) return false;
        let i: usize = 0;
        while (i < entry.len) : (i += 1) {
            const left = entry[i];
            const right = copy[i];
            if (left != right && !(is_win && isPathSep(left) && isPathSep(right))) return false;
        }
        return true;
    }

    ~init() { _.source_path.~init(); _.module_path.~init(); }
}

pub struct EntryPointPaths {
    public_path: OwnedBytes = OwnedBytes.init(),
    source_path: OwnedBytes = OwnedBytes.init(),
    ~init() { _.public_path.~init(); _.source_path.~init(); }
}

pub struct NameMapping {
    source_name: OwnedBytes = OwnedBytes.init(),
    embedded_name: []const u8 = "",
    ~init() { _.source_name.~init(); }
}

fn findMapping(mappings: []const NameMapping, key: []const u8): ([]const u8)? {
    for (m of mappings) {
        if (std.mem.eql(u8, m.source_name.slice(), key)) return m.embedded_name;
    }
    return null;
}

fn containsOwnedName(list: []const OwnedBytes, target: []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, item.slice(), target)) return true;
    }
    return false;
}

/// Entry point `i` is shown as `shown[i]` (source path) and embedded under `embedded[i]`.
pub struct EntryPointNames {
    module_prefix: []const u8 = "",
    levels_above_root: usize = 0,
    shown: []const []const u8 = [],
    embedded: []const []const u8 = [],

    /// `embedded[i]` indexed by the `_.._/` source name that `bun build --compile` assigns to `shown[i]`.
    fn embeddedBySourceName(): OwnedList<NameMapping> {
        let names = OwnedList<NameMapping>.init();
        const count = @min(_.shown.len, _.embedded.len);
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const source_name = spellFoldersAboveRoot(_.shown[i]);
            if (findMapping(names.slice(), source_name.slice()) == null) {
                names.append(NameMapping{
                    source_name: move source_name,
                    embedded_name: _.embedded[i],
                });
            }
        }
        return move names;
    }

    /// Maps a `public_path` into its plain-executable source name if it lies inside or above root.
    fn sourceName(public_path: []const u8): OwnedBytes? {
        if (std.mem.startsWith(u8, public_path, _.module_prefix)) {
            return OwnedBytes.fromSlice(public_path[_.module_prefix.len..]);
        }
        return nameInPlainExecutable(_.module_prefix, _.levels_above_root, public_path);
    }

    /// Resolves the output file name for `public_path`, falling back to `public_path` for in-place builds.
    fn fileName(mappings: []const NameMapping, public_path: []const u8): OwnedBytes {
        const shown_opt = _.sourceName(public_path);
        if (shown_opt == null) return OwnedBytes.fromSlice(public_path);
        const shown = shown_opt.?;
        if (emb := findMapping(mappings, shown.slice())) {
            return OwnedBytes.fromSlice(emb);
        }
        return move shown;
    }

    /// The name of each entry point's file, avoiding collisions with another entry point's source name.
    fn fileNames(public_paths: []const OwnedBytes): OwnedList<OwnedBytes> {
        let source_names = OwnedList<OwnedBytes>.init();
        for (p of public_paths) {
            const sn = _.sourceName(p.slice());
            if (v := sn) {
                source_names.append(move v);
            } else {
                source_names.append(OwnedBytes.fromSlice(p.slice()));
            }
        }
        const mappings = _.embeddedBySourceName();
        let out = OwnedList<OwnedBytes>.init();
        let idx: usize = 0;
        for (p of public_paths) {
            const own_name = source_names.slice()[idx].slice();
            let chosen = _.fileName(mappings.slice(), p.slice());
            if (!std.mem.eql(u8, chosen.slice(), own_name) && containsOwnedName(source_names.slice(), chosen.slice())) {
                out.append(OwnedBytes.fromSlice(own_name));
            } else {
                out.append(move chosen);
            }
            idx += 1;
        }
        return move out;
    }
}

pub fn createEntryFile(dest_path: []const u8, source_path: []const u8, index: u32): OutputFileEntry {
    return OutputFileEntry{
        dest_path: OwnedBytes.fromSlice(dest_path),
        src_path: OwnedBytes.fromSlice(source_path),
        value: OwnedBytes.init(),
        loader: .Js,
        input_loader: .Js,
        size: 0,
        size_without_sourcemap: 0,
        output_kind: .EntryPoint,
        side: .Server,
        entry_point_index: index,
        source_map_index: INVALID_SOURCE_MAP_INDEX,
        is_executable: false,
    };
}

pub struct CollectOutputResult {
    output_files: OwnedList<OutputFileEntry> = OwnedList<OutputFileEntry>.init(),
    entry_points: OwnedList<AotEntryPoint> = OwnedList<AotEntryPoint>.init(),
    ~init() { _.output_files.~init(); _.entry_points.~init(); }
}

fn isEmbeddedCopyOf(file: OutputFileEntry, module_prefix: []const u8, dest_path: []const u8): bool {
    if (module_prefix.len == 0) return false;
    if (file.output_kind != .Asset || file.entry_point_index != null) return false;
    const p = withoutLeadingDotSlash(file.dest_path.slice());
    if (std.mem.eql(u8, p, dest_path)) return true;
    if (std.mem.startsWith(u8, p, "../")) {
        const spelled = spellFoldersAboveRoot(p);
        return std.mem.eql(u8, spelled.slice(), dest_path);
    }
    return false;
}

pub fn collectOutputFiles(
    move entry_paths: OwnedList<EntryPointPaths>,
    names: EntryPointNames,
    move embedded: OwnedList<OutputFileEntry>,
): CollectOutputResult {
    let entries = move entry_paths;
    let emb_list = move embedded;
    let output_files = OwnedList<OutputFileEntry>.init();
    let entry_points = OwnedList<AotEntryPoint>.init();
    output_files.reserve(entries.len() + emb_list.len());
    entry_points.reserve(entries.len());

    const emb_mut = emb_list.sliceMut();
    let eidx: usize = 0;
    while (eidx < emb_mut.len) : (eidx += 1) {
        emb_mut[eidx].entry_point_index = null;
    }

    // The files of an executable are named with forward slashes on every host.
    let graph_paths = OwnedList<OwnedBytes>.init();
    for (ep of entries.slice()) {
        let gp = OwnedBytes.fromSlice(ep.public_path.slice());
        if (!gp.isEmpty()) {
            const gp_mut = unsafe { gp.ptr[0..gp.len_val] };
            toPortableInPlace(gp_mut);
        }
        graph_paths.append(move gp);
    }
    const file_names = names.fileNames(graph_paths.slice());
    const entry_slice = entries.sliceMut();
    const fn_slice = file_names.slice();
    let idx: usize = 0;
    while (idx < entry_slice.len) : (idx += 1) {
        const dest_path = fn_slice[idx].slice();
        let matched = false;
        let j: usize = 0;
        while (j < emb_mut.len) : (j += 1) {
            if (isEmbeddedCopyOf(emb_mut[j], names.module_prefix, dest_path)) {
                emb_mut[j].entry_point_index = @intCast(idx);
                matched = true;
                break;
            }
        }
        if (!matched) {
            output_files.append(createEntryFile(dest_path, entry_slice[idx].source_path.slice(), @intCast(idx)));
        }
        entry_points.append(AotEntryPoint{
            source_path: OwnedBytes.fromSlice(entry_slice[idx].source_path.slice()),
            module_path: OwnedBytes.fromSlice(entry_slice[idx].public_path.slice()),
        });
    }

    const entry_count = output_files.len();
    let k: usize = 0;
    while (k < emb_mut.len) : (k += 1) {
        let file = OutputFileEntry{
            dest_path: OwnedBytes.fromSlice(emb_mut[k].dest_path.slice()),
            src_path: OwnedBytes.fromSlice(emb_mut[k].src_path.slice()),
            value: OwnedBytes.fromSlice(emb_mut[k].value.slice()),
            loader: emb_mut[k].loader,
            input_loader: emb_mut[k].input_loader,
            size: emb_mut[k].size,
            size_without_sourcemap: emb_mut[k].size_without_sourcemap,
            output_kind: emb_mut[k].output_kind,
            side: emb_mut[k].side,
            entry_point_index: emb_mut[k].entry_point_index,
            source_map_index: emb_mut[k].source_map_index,
            is_executable: emb_mut[k].is_executable,
        };
        if (file.source_map_index != INVALID_SOURCE_MAP_INDEX) {
            file.source_map_index += @as(u32, @intCast(entry_count));
        }
        // In place, an embedded entry point shares a name with its file: swap payload into the first entry.
        const out_mut = output_files.sliceMut();
        let m: usize = 0;
        while (m < entry_count) : (m += 1) {
            if (std.mem.eql(u8, out_mut[m].dest_path.slice(), file.dest_path.slice())) {
                const tmp_val = OwnedBytes.fromSlice(out_mut[m].value.slice());
                out_mut[m].value.~init();
                out_mut[m].value = move file.value;
                file.value = move tmp_val;

                const tmp_loader = out_mut[m].loader;
                out_mut[m].loader = file.loader;
                file.loader = tmp_loader;

                const tmp_size = out_mut[m].size;
                out_mut[m].size = file.size;
                file.size = tmp_size;

                const tmp_sws = out_mut[m].size_without_sourcemap;
                out_mut[m].size_without_sourcemap = file.size_without_sourcemap;
                file.size_without_sourcemap = tmp_sws;
                break;
            }
        }
        output_files.append(move file);
    }

    return CollectOutputResult{
        output_files: move output_files,
        entry_points: move entry_points,
    };
}

pub struct BuiltinAddedName {
    index: u32 = 0,
    name: OwnedBytes = OwnedBytes.init(),
    ~init() { _.name.~init(); }
}

pub struct ImporterEdge {
    importer: OwnedBytes = OwnedBytes.init(),
    imported: OwnedBytes = OwnedBytes.init(),
    ~init() { _.importer.~init(); _.imported.~init(); }
}

pub struct CompilationResult {
    entry_paths: OwnedList<EntryPointPaths> = OwnedList<EntryPointPaths>.init(),
    root_folders_spelled: OwnedBytes = OwnedBytes.init(),
    levels_above_root: usize = 0,
    holds_source_paths: bool = false,
    names_plugin: bool = false,
    starts_workers_from_unseen_code: bool = false,
    names_added_to_builtins: OwnedList<BuiltinAddedName> = OwnedList<BuiltinAddedName>.init(),
    importers: OwnedList<ImporterEdge> = OwnedList<ImporterEdge>.init(),
    has_modules: bool = false,
    ~init() {
        _.entry_paths.~init();
        _.root_folders_spelled.~init();
        _.names_added_to_builtins.~init();
        _.importers.~init();
    }
}

pub struct FinishedOutput {
    output_files: OwnedList<OutputFileEntry> = OwnedList<OutputFileEntry>.init(),
    entry_points: OwnedList<AotEntryPoint> = OwnedList<AotEntryPoint>.init(),
    root_folders_spelled: OwnedBytes = OwnedBytes.init(),
    levels_above_root: usize = 0,
    holds_source_paths: bool = false,
    names_plugin: bool = false,
    starts_workers_from_unseen_code: bool = false,
    names_added_to_builtins: OwnedList<BuiltinAddedName> = OwnedList<BuiltinAddedName>.init(),
    importers: OwnedList<ImporterEdge> = OwnedList<ImporterEdge>.init(),
    has_modules: bool = false,
    ~init() {
        _.output_files.~init();
        _.entry_points.~init();
        _.root_folders_spelled.~init();
        _.names_added_to_builtins.~init();
        _.importers.~init();
    }
}

pub fn finishBuild(
    move compilation: CompilationResult,
    names_of_entry_points: EntryPointNames,
    move embedded: OwnedList<OutputFileEntry>,
): FinishedOutput {
    let comp = move compilation;
    let collected = collectOutputFiles(move comp.entry_paths, names_of_entry_points, move embedded);
    return FinishedOutput{
        output_files: move collected.output_files,
        entry_points: move collected.entry_points,
        root_folders_spelled: move comp.root_folders_spelled,
        levels_above_root: comp.levels_above_root,
        holds_source_paths: comp.holds_source_paths,
        names_plugin: comp.names_plugin,
        starts_workers_from_unseen_code: comp.starts_workers_from_unseen_code,
        names_added_to_builtins: move comp.names_added_to_builtins,
        importers: move comp.importers,
        has_modules: comp.has_modules,
    };
}

/// Self-check covering entry point naming, collision avoidance, above-root paths, and Windows separators.
pub fn verifyOutput(): bool {
    const shown: [2][]const u8 = [ "a.ts", "../lib/b.mjs" ];
    const emb: [2][]const u8 = [ "app", "_.._/lib/b.js" ];
    const names = EntryPointNames{
        module_prefix: "/$bunfs/root/",
        levels_above_root: 2,
        shown: shown[0..2],
        embedded: emb[0..2],
    };
    const mappings = names.embeddedBySourceName();
    const f1 = names.fileName(mappings.slice(), "/$bunfs/root/a.ts");
    const f2 = names.fileName(mappings.slice(), "/$bunfs/_.._/_.._/lib/b.mjs");
    const f3 = names.fileName(mappings.slice(), "/project/a.ts");
    if (!std.mem.eql(u8, f1.slice(), "app")) return false;
    if (!std.mem.eql(u8, f2.slice(), "_.._/lib/b.js")) return false;
    if (!std.mem.eql(u8, f3.slice(), "/project/a.ts")) return false;

    const ep = AotEntryPoint{
        source_path: OwnedBytes.fromSlice("C:\\project\\worker.js"),
        module_path: OwnedBytes.init(),
    };
    const copy = createEntryFile("worker-1a2b.js", "C:/project/worker.js", 0);
    if (!ep.isSourceOf(copy, .Windows)) return false;
    if (ep.isSourceOf(copy, .Linux)) return false;
    return true;
}
