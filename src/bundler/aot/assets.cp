// Source: bun-v1.5.0 src/bundler/aot/assets.rs | Eco: decouple
//! Embedded asset naming, deduplication, collision detection, and output collection for AOT builds.

import ism from "../input_source_map.cp";
import aot_paths from "./paths.cp";
import db_log from "./database_log.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;

pub const FILE_NAMESPACE: []const u8 = "file";
pub const DEFAULT_ASSET_NAMING: []const u8 = "./[name]-[hash].[ext]";
pub const NO_INDEX: u32 = 0xFFFF_FFFF;

pub err AssetError { Failed }

pub enum Loader: u8 {
    Js = 0,
    Jsx = 1,
    Ts = 2,
    Tsx = 3,
    Css = 4,
    Json = 5,
    File = 6,
    Wasm = 7,
    Napi = 8,
    Sqlite = 9,
    SqliteEmbedded = 10,
    Html = 11,
}

pub enum OutputKind: u8 {
    Chunk = 0,
    EntryPoint = 1,
    Asset = 2,
    Bytecode = 3,
    SourceMap = 4,
}

pub enum Side: u8 { Client = 0, Server = 1 }

pub enum AssetPlaceholderField: u8 { Name = 0, Dir = 1, Ext = 2, Hash = 3, Target = 4 }

pub struct BuildContext {
    bundle_ptr: *!? = null,
    module_prefix: OwnedBytes = OwnedBytes.init(),
    working_directory: OwnedBytes = OwnedBytes.init(),
    root_dir: OwnedBytes = OwnedBytes.init(),
    asset_naming: OwnedBytes = OwnedBytes.init(),

    static fn init(
        bundle_ptr: *!?,
        module_prefix: []const u8,
        working_directory: []const u8,
        root_dir: []const u8,
        asset_naming: []const u8,
    ): BuildContext {
        return BuildContext{
            bundle_ptr: bundle_ptr,
            module_prefix: OwnedBytes.fromSlice(module_prefix),
            working_directory: OwnedBytes.fromSlice(working_directory),
            root_dir: OwnedBytes.fromSlice(root_dir),
            asset_naming: OwnedBytes.fromSlice(asset_naming),
        };
    }

    ~init() {
        _.module_prefix.~init();
        _.working_directory.~init();
        _.root_dir.~init();
        _.asset_naming.~init();
    }
}

pub struct SourceFile {
    namespace: []const u8 = FILE_NAMESPACE,
    path: []const u8 = "",
    contents: []const u8 = "",
    loader: Loader = .File,
}

pub struct ModuleInput {
    path: OwnedBytes = OwnedBytes.init(),
    bytes: usize = 0,

    static fn fromPath(path: []const u8, bytes: usize): ModuleInput {
        return ModuleInput{ path: OwnedBytes.fromSlice(path), bytes: bytes };
    }

    ~init() { _.path.~init(); }
}

pub struct OutputFile {
    value: OwnedBytes = OwnedBytes.init(),
    dest_path: OwnedBytes = OwnedBytes.init(),
    src_path: OwnedBytes = OwnedBytes.init(),
    size: usize = 0,
    input_loader: Loader = .File,
    loader: Loader = .File,
    output_kind: OutputKind = .Asset,
    hash: u64? = null,
    side: Side? = .Client,
    source_map_index: u32 = NO_INDEX,
    bytecode_index: u32 = NO_INDEX,
    module_info_index: u32 = NO_INDEX,
    prelinked_module_index: u32 = NO_INDEX,
    load_order: u32 = NO_INDEX,
    loads_at_startup: bool = false,
    bytecode_entry_offset: u32 = 0,
    includes_database_log: bool = false,
    plugin_module: OwnedBytes? = null,

    static fn create(
        dest_path: []const u8,
        src_path: []const u8,
        bytes: []const u8,
        loader: Loader,
        source_map_index: u32,
        hash: u64?,
    ): OutputFile {
        return OutputFile{
            value: OwnedBytes.fromSlice(bytes),
            dest_path: OwnedBytes.fromSlice(dest_path),
            src_path: OwnedBytes.fromSlice(src_path),
            size: bytes.len,
            input_loader: .File,
            loader: loader,
            output_kind: .Asset,
            hash: hash,
            side: .Client,
            source_map_index: source_map_index,
        };
    }

    fn cloneFile(): OutputFile {
        let pm: OwnedBytes? = null;
        if (p := _.plugin_module) {
            pm = OwnedBytes.fromSlice(p.slice());
        }
        return OutputFile{
            value: OwnedBytes.fromSlice(_.value.slice()),
            dest_path: OwnedBytes.fromSlice(_.dest_path.slice()),
            src_path: OwnedBytes.fromSlice(_.src_path.slice()),
            size: _.size,
            input_loader: _.input_loader,
            loader: _.loader,
            output_kind: _.output_kind,
            hash: _.hash,
            side: _.side,
            source_map_index: _.source_map_index,
            bytecode_index: _.bytecode_index,
            module_info_index: _.module_info_index,
            prelinked_module_index: _.prelinked_module_index,
            load_order: _.load_order,
            loads_at_startup: _.loads_at_startup,
            bytecode_entry_offset: _.bytecode_entry_offset,
            includes_database_log: _.includes_database_log,
            plugin_module: move pm,
        };
    }

    ~init() {
        _.value.~init();
        _.dest_path.~init();
        _.src_path.~init();
        if (_.plugin_module != null) {
            let pm = _.plugin_module.?;
            pm.~init();
            _.plugin_module = null;
        }
    }
}

pub struct AssetLog {
    errors: usize = 0,
    messages: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),

    static fn init(): AssetLog {
        return AssetLog{ errors: 0, messages: OwnedList<OwnedBytes>.init() };
    }

    fn addError(*_, msg: []const u8) {
        _.errors += 1;
        _.messages.append(OwnedBytes.fromSlice(msg));
    }

    fn addLongPath(*_, kind: []const u8, path: []const u8) {
        let msg = OwnedBytes.fromSlice("the ");
        msg.appendSlice(kind);
        msg.appendSlice(" \"");
        msg.appendSlice(path);
        msg.appendSlice("\" is too long");
        _.errors += 1;
        _.messages.append(move msg);
    }

    fn addCollision(*_, dest: []const u8, first_src: []const u8, second_src: []const u8) {
        let msg = OwnedBytes.fromSlice("TS100054: Embedded file name collision at \"");
        msg.appendSlice(dest);
        msg.appendSlice("\" between \"");
        msg.appendSlice(first_src);
        msg.appendSlice("\" and \"");
        msg.appendSlice(second_src);
        msg.push('"');
        _.errors += 1;
        _.messages.append(move msg);
    }

    ~init() {
        for (*m of _.messages.sliceMut()) { m.~init(); }
        _.messages.~init();
    }
}

pub struct AssetPathTemplate {
    data: OwnedBytes = OwnedBytes.fromSlice(DEFAULT_ASSET_NAMING),
    name: OwnedBytes = OwnedBytes.init(),
    dir: OwnedBytes = OwnedBytes.init(),
    ext: OwnedBytes = OwnedBytes.init(),
    hash_hex: OwnedBytes = OwnedBytes.init(),
    target: OwnedBytes = OwnedBytes.fromSlice("bun"),

    static fn init(naming: []const u8): AssetPathTemplate {
        return AssetPathTemplate{
            data: OwnedBytes.fromSlice(if (naming.len > 0) naming else DEFAULT_ASSET_NAMING),
            name: OwnedBytes.init(),
            dir: OwnedBytes.init(),
            ext: OwnedBytes.init(),
            hash_hex: OwnedBytes.init(),
            target: OwnedBytes.fromSlice("bun"),
        };
    }

    fn needs(field: AssetPlaceholderField): bool {
        const needle: []const u8 = switch (field) {
            .Name => "[name]",
            .Dir => "[dir]",
            .Ext => "[ext]",
            .Hash => "[hash]",
            .Target => "[target]",
        };
        return std.mem.indexOf(u8, _.data.slice(), needle) != null;
    }

    fn replaceBackslashes(*_) {
        replaceBackslashWithUnderscore(*_.name);
        replaceBackslashWithUnderscore(*_.dir);
        replaceBackslashWithUnderscore(*_.ext);
    }

    fn render(): OwnedBytes {
        let out = OwnedBytes.init();
        const src = _.data.slice();
        let i: usize = 0;
        while (i < src.len) {
            if (std.mem.startsWith(u8, src[i..], "[dir]")) {
                out.appendSlice(_.dir.slice());
                i += 5;
            } else if (std.mem.startsWith(u8, src[i..], "[name]")) {
                out.appendSlice(_.name.slice());
                i += 6;
            } else if (std.mem.startsWith(u8, src[i..], "[ext]")) {
                out.appendSlice(_.ext.slice());
                i += 5;
            } else if (std.mem.startsWith(u8, src[i..], "[hash]")) {
                out.appendSlice(_.hash_hex.slice());
                i += 6;
            } else if (std.mem.startsWith(u8, src[i..], "[target]")) {
                out.appendSlice(_.target.slice());
                i += 8;
            } else {
                out.push(src[i]);
                i += 1;
            }
        }
        return move out;
    }

    ~init() {
        _.data.~init();
        _.name.~init();
        _.dir.~init();
        _.ext.~init();
        _.hash_hex.~init();
        _.target.~init();
    }
}

pub struct EmbeddedFileResult {
    output: OutputFile = OutputFile{},
    path: OwnedBytes = OwnedBytes.init(),
    ~init() { _.output.~init(); _.path.~init(); }
}

pub struct EmbeddedFiles {
    mutex: std.Thread.Mutex = std.Thread.Mutex{},
    files: OwnedList<OutputFile> = OwnedList<OutputFile>.init(),
    inputs_of_pages: OwnedList<ModuleInput> = OwnedList<ModuleInput>.init(),

    static fn init(): EmbeddedFiles {
        return EmbeddedFiles{
            mutex: std.Thread.Mutex{},
            files: OwnedList<OutputFile>.init(),
            inputs_of_pages: OwnedList<ModuleInput>.init(),
        };
    }

    fn embedFile(*_, context: BuildContext, file: SourceFile, log: *AssetLog): OwnedBytes!AssetError {
        let created = createEmbeddedFile(context, file, log)?;
        _.mutex.lock();
        defer _.mutex.unlock();
        _.files.append(created.output.cloneFile());
        return OwnedBytes.fromSlice(created.path.slice());
    }

    fn setContents(*_, context: BuildContext, file: SourceFile, log: *AssetLog)!AssetError {
        let created = createEmbeddedFile(context, file, log)?;
        _.mutex.lock();
        defer _.mutex.unlock();
        let replaced = false;
        for (*it of _.files.sliceMut()) {
            if (it.loader == file.loader && std.mem.eql(u8, it.src_path.slice(), file.path) && it.value.isEmpty()) {
                it.~init();
                it.* = created.output.cloneFile();
                replaced = true;
                break;
            }
        }
        if (!replaced) {
            _.files.append(created.output.cloneFile());
        }
    }

    /// A build bundles its pages once.
    fn embedPageOutputs(*_, move page_files: OwnedList<OutputFile>, move inputs: OwnedList<ModuleInput>) {
        _.mutex.lock();
        defer _.mutex.unlock();
        for (*old_in of _.inputs_of_pages.sliceMut()) { old_in.~init(); }
        _.inputs_of_pages.~init();
        _.inputs_of_pages = move inputs;

        const base_len: u32 = @intCast(_.files.len());
        for (*f of page_files.sliceMut()) {
            if (f.source_map_index != NO_INDEX) {
                f.source_map_index += base_len;
            }
            _.files.append(f.cloneFile());
            f.~init();
        }
    }

    fn embedOutputs(*_, move extra: OwnedList<OutputFile>) {
        _.mutex.lock();
        defer _.mutex.unlock();
        for (*f of extra.sliceMut()) {
            _.files.append(f.cloneFile());
            f.~init();
        }
    }

    fn checkNames(*_, log: *AssetLog)!AssetError {
        _.mutex.lock();
        defer _.mutex.unlock();
        const count = _.files.len();
        let order = computeNameOrder(_.files.slice());
        let final_indices = OwnedList<u32>.init();
        let k: usize = 0;
        while (k < count) : (k += 1) { final_indices.append(NO_INDEX); }
        let retained = retainDistinctNames(_.files.slice(), order.slice(), final_indices.sliceMut(), log)?;
        let finished = finishRetainedFiles(_.files.slice(), retained.slice(), final_indices.slice());
        for (*old_f of _.files.sliceMut()) { old_f.~init(); }
        _.files.~init();
        _.files = move finished;
    }

    fn takeInputsOfPages(*_): OwnedList<ModuleInput> {
        _.mutex.lock();
        defer _.mutex.unlock();
        let out = OwnedList<ModuleInput>.init();
        for (*it of _.inputs_of_pages.sliceMut()) {
            out.append(ModuleInput.fromPath(it.path.slice(), it.bytes));
            it.~init();
        }
        _.inputs_of_pages.~init();
        _.inputs_of_pages = OwnedList<ModuleInput>.init();
        return move out;
    }

    fn intoOutputFiles(*_): OwnedList<OutputFile> {
        _.mutex.lock();
        defer _.mutex.unlock();
        let out = OwnedList<OutputFile>.init();
        for (*it of _.files.sliceMut()) {
            out.append(it.cloneFile());
            it.~init();
        }
        _.files.~init();
        _.files = OwnedList<OutputFile>.init();
        return move out;
    }

    ~init() {
        for (*f of _.files.sliceMut()) { f.~init(); }
        _.files.~init();
        for (*i of _.inputs_of_pages.sliceMut()) { i.~init(); }
        _.inputs_of_pages.~init();
    }
}

pub fn contentHash64(data: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of data) {
        h ^= @as(u64, b);
        h *%= 0x100000001b3;
    }
    return h;
}

pub fn formatHash8(hash: u64): OwnedBytes {
    const hex = "0123456789abcdef";
    let out = OwnedBytes.init();
    let shift: u6 = 60;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        const nibble: usize = @intCast((hash >> shift) & 0xF);
        out.push(hex[nibble]);
        if (shift >= 4) shift -= 4;
    }
    return move out;
}

pub fn assetPathsIgnoreContents(context: BuildContext): bool {
    let tmpl = AssetPathTemplate.init(context.asset_naming.slice());
    return context.module_prefix.isEmpty() || !tmpl.needs(.Hash);
}

fn createEmbeddedFile(context: BuildContext, file: SourceFile, log: *AssetLog): EmbeddedFileResult!AssetError {
    let with_log = db_log.readDatabaseWithLog(file.path, file.contents);
    const active_bytes = if (wl := with_log) wl.slice() else file.contents;
    const active_file = SourceFile{
        namespace: file.namespace,
        path: file.path,
        contents: active_bytes,
        loader: file.loader,
    };
    const hash = contentHash64(active_file.contents);
    let tmpl_opt = createEmbeddedTemplate(context, active_file, hash);
    if (tmpl_opt == null) {
        log.addLongPath("embedded file", active_file.path);
        if (with_log != null) {
            let wl_drop = move with_log.?;
            wl_drop.~init();
        }
        return error.Failed;
    }
    let tmpl = move tmpl_opt.?;
    const runs_in_place = context.module_prefix.isEmpty();
    let dest_path = if (runs_in_place) posixPath(active_file.path) else nameUnderRoot(context, active_file, tmpl);
    let spelled = spellFoldersAboveRoot(dest_path.slice());
    let out_path = if (runs_in_place) OwnedBytes.fromSlice(active_file.path)
        else embeddedPath(context.module_prefix.slice(), spelled.slice());
    let output = OutputFile.create(
        dest_path.slice(),
        active_file.path,
        active_file.contents,
        active_file.loader,
        NO_INDEX,
        hash,
    );
    output.includes_database_log = with_log != null;
    if (!std.mem.eql(u8, active_file.namespace, FILE_NAMESPACE)) {
        let pm = OwnedBytes.fromSlice(active_file.namespace);
        pm.push(':');
        pm.appendSlice(active_file.path);
        output.plugin_module = move pm;
    }
    if (with_log != null) {
        let wl_drop = move with_log.?;
        wl_drop.~init();
    }
    return EmbeddedFileResult{ output: move output, path: move out_path };
}

pub fn embeddedName(context: BuildContext, file: SourceFile, content_hash: u64): OwnedBytes? {
    let tmpl_opt = createEmbeddedTemplate(context, file, content_hash);
    if (tmpl_opt == null) return null;
    let tmpl = move tmpl_opt.?;
    return nameUnderRoot(context, file, tmpl);
}

pub fn embeddedPath(module_prefix: []const u8, dest_path: []const u8): OwnedBytes {
    let out = OwnedBytes.fromSlice(module_prefix);
    const trimmed = if (dest_path.len >= 2 && dest_path[0] == '.' && (dest_path[1] == '/' || dest_path[1] == '\\'))
        dest_path[2..] else dest_path;
    out.appendSlice(trimmed);
    return move out;
}

fn createEmbeddedTemplate(context: BuildContext, file: SourceFile, content_hash: u64): AssetPathTemplate? {
    let tmpl = AssetPathTemplate.init(context.asset_naming.slice());
    let rel_opt = aot_paths.relativePath(context.working_directory.slice(), context.root_dir.slice(), file.path);
    if (rel_opt == null) return null;
    let rel = move rel_opt.?;
    const rel_s = rel.slice();
    const parts = splitPathParts(rel_s);
    tmpl.name.~init();
    tmpl.name = OwnedBytes.fromSlice(parts.stem);
    tmpl.dir.~init();
    tmpl.dir = OwnedBytes.fromSlice(parts.dir);
    tmpl.ext.~init();
    const clean_ext = if (parts.ext.len > 0 && parts.ext[0] == '.') parts.ext[1..] else parts.ext;
    tmpl.ext = OwnedBytes.fromSlice(clean_ext);
    tmpl.replaceBackslashes();
    if (tmpl.needs(.Hash)) {
        tmpl.hash_hex.~init();
        tmpl.hash_hex = formatHash8(content_hash);
    }
    return move tmpl;
}

pub fn isSharedLibraryName(path: []const u8): bool {
    const base = sliceBasename(path);
    if (std.mem.endsWith(u8, base, ".dylib") || std.mem.endsWith(u8, base, ".dll") || std.mem.endsWith(u8, base, ".so")) {
        return true;
    }
    return std.mem.indexOf(u8, base, ".so.") != null;
}

/// A native addon may load libraries by a path relative to itself, so it keeps its path from the root directory.
fn keepsPathUnderRoot(file: SourceFile, tmpl: AssetPathTemplate): bool {
    if (file.loader == .Napi) return true;
    if (!std.mem.eql(u8, tmpl.data.slice(), DEFAULT_ASSET_NAMING)) return false;
    if (!isSharedLibraryName(file.path)) return false;
    let posix = posixPath(file.path);
    return std.mem.indexOf(u8, posix.slice(), "/node_modules/") != null;
}

fn nameUnderRoot(context: BuildContext, file: SourceFile, tmpl: AssetPathTemplate): OwnedBytes {
    if (keepsPathUnderRoot(file, tmpl)) {
        if (rel := aot_paths.relativePath(context.working_directory.slice(), context.root_dir.slice(), file.path)) {
            const rs = rel.slice();
            const is_abs = rs.len > 0 && (rs[0] == '/' || rs[0] == '\\');
            if (!is_abs) return posixPath(rs);
        }
    }
    return printEmbeddedName(tmpl);
}

/// Replaces leading `..` segments with `_.._` so path normalization stays inside the executable.
pub fn spellFoldersAboveRoot(path: []const u8): OwnedBytes {
    let levels: usize = 0;
    let pos: usize = 0;
    while (pos < path.len) {
        if (std.mem.startsWith(u8, path[pos..], "../")) {
            levels += 1;
            pos += 3;
        } else if (std.mem.eql(u8, path[pos..], "..")) {
            levels += 1;
            pos += 2;
            break;
        } else {
            break;
        }
    }
    let out = OwnedBytes.init();
    let k: usize = 0;
    while (k < levels) : (k += 1) {
        out.appendSlice("_.._/");
    }
    if (pos < path.len) out.appendSlice(path[pos..]);
    return move out;
}

pub fn posixPath(path: []const u8): OwnedBytes {
    let out = OwnedBytes.fromSlice(path);
    if (out.len() > 0) {
        for (*b of unsafe { out.ptr[0..out.len_val] }) {
            if (b.* == '\\') b.* = '/';
        }
    }
    return move out;
}

fn printEmbeddedName(tmpl: AssetPathTemplate): OwnedBytes {
    let name = tmpl.render();
    if (name.len() > 0) {
        for (*b of unsafe { name.ptr[0..name.len_val] }) {
            if (b.* == '\\') b.* = '/';
        }
    }
    return move name;
}

fn isRuntimeRequireLoader(loader: Loader): bool {
    return loader == .Napi || loader == .Sqlite || loader == .SqliteEmbedded;
}

fn compareOutputFiles(left: OutputFile, right: OutputFile): std.math.Order {
    const dest_ord = std.mem.order(u8, left.dest_path.slice(), right.dest_path.slice());
    if (dest_ord != .eq) return dest_ord;
    const l_prio: u8 = if (isRuntimeRequireLoader(left.loader)) 0 else 1;
    const r_prio: u8 = if (isRuntimeRequireLoader(right.loader)) 0 else 1;
    if (l_prio != r_prio) return if (l_prio < r_prio) .lt else .gt;
    const l_tag: u8 = @intFromEnum(left.loader);
    const r_tag: u8 = @intFromEnum(right.loader);
    if (l_tag != r_tag) return if (l_tag < r_tag) .lt else .gt;
    return std.mem.order(u8, left.src_path.slice(), right.src_path.slice());
}

fn computeNameOrder(files: []const OutputFile): OwnedList<u32> {
    let order = OwnedList<u32>.init();
    let i: usize = 0;
    while (i < files.len) : (i += 1) {
        order.append(@intCast(i));
    }
    let slice = order.sliceMut();
    let k: usize = 1;
    while (k < slice.len) : (k += 1) {
        let j = k;
        while (j > 0 && compareOutputFiles(files[slice[j]], files[slice[j - 1]]) == .lt) : (j -= 1) {
            const tmp = slice[j - 1];
            slice[j - 1] = slice[j];
            slice[j] = tmp;
        }
    }
    return move order;
}

fn retainDistinctNames(
    files: []const OutputFile,
    order: []const u32,
    final_indices: []u32,
    log: *AssetLog,
): OwnedList<u32>!AssetError {
    let retained = OwnedList<u32>.init();
    let has_collision = false;
    for (idx of order) {
        const file = files[idx];
        const rlen = retained.len();
        if (rlen > 0) {
            const last_idx = retained.slice()[rlen - 1];
            const last = files[last_idx];
            if (std.mem.eql(u8, last.dest_path.slice(), file.dest_path.slice())) {
                if (std.mem.eql(u8, last.src_path.slice(), file.src_path.slice())) {
                    if (last.value.isEmpty()) {
                        retained.sliceMut()[rlen - 1] = idx;
                    }
                } else if (!std.mem.eql(u8, last.value.slice(), file.value.slice())) {
                    has_collision = true;
                    log.addCollision(file.dest_path.slice(), last.src_path.slice(), file.src_path.slice());
                }
                final_indices[idx] = @intCast(rlen - 1);
                continue;
            }
        }
        final_indices[idx] = @intCast(rlen);
        retained.append(idx);
    }
    if (has_collision) return error.Failed;
    return move retained;
}

fn finishRetainedFiles(
    files: []const OutputFile,
    retained: []const u32,
    final_indices: []const u32,
): OwnedList<OutputFile> {
    let out = OwnedList<OutputFile>.init();
    for (idx of retained) {
        let file = files[idx].cloneFile();
        if (file.source_map_index != NO_INDEX && file.source_map_index < final_indices.len) {
            file.source_map_index = final_indices[file.source_map_index];
        }
        file.bytecode_index = NO_INDEX;
        file.module_info_index = NO_INDEX;
        file.prelinked_module_index = NO_INDEX;
        file.load_order = NO_INDEX;
        file.loads_at_startup = false;
        file.bytecode_entry_offset = 0;
        out.append(move file);
    }
    return move out;
}

struct SplitPath {
    dir: []const u8 = "",
    stem: []const u8 = "",
    ext: []const u8 = "",
}

fn sliceBasename(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) : (i -= 1) {
        if (path[i - 1] == '/' || path[i - 1] == '\\') return path[i..];
    }
    return path;
}

fn splitPathParts(path: []const u8): SplitPath {
    let slash_idx: usize? = null;
    let i = path.len;
    while (i > 0) : (i -= 1) {
        if (path[i - 1] == '/' || path[i - 1] == '\\') {
            slash_idx = i - 1;
            break;
        }
    }
    const dir = if (s := slash_idx) path[0..s] else "";
    const base = if (s := slash_idx) path[s + 1..] else path;
    let dot_idx: usize? = null;
    let j = base.len;
    while (j > 0) : (j -= 1) {
        if (base[j - 1] == '.') {
            if (j > 1) dot_idx = j - 1;
            break;
        }
    }
    const stem = if (d := dot_idx) base[0..d] else base;
    const ext = if (d := dot_idx) base[d..] else "";
    return SplitPath{ dir: dir, stem: stem, ext: ext };
}

fn replaceBackslashWithUnderscore(buf: *OwnedBytes) {
    if (buf.len() == 0) return;
    for (*b of unsafe { buf.ptr[0..buf.len_val] }) {
        if (b.* == '\\') b.* = '_';
    }
}

/// Self-check covering default asset naming, addon/library path retention, deduplication, and collisions.
pub fn runSelfCheck(): bool {
    let ctx = BuildContext.init(null, "/$bunfs/root/", "/p", "/p", "");
    const img = SourceFile{ namespace: FILE_NAMESPACE, path: "/p/img/a.png", contents: "image", loader: .File };
    if (name := embeddedName(ctx, img, contentHash64(img.contents))) {
        if (!std.mem.startsWith(u8, name.slice(), "./a-") || !std.mem.endsWith(u8, name.slice(), ".png")) return false;
    } else {
        return false;
    }

    let addon_ctx = BuildContext.init(null, "/$bunfs/root/", "/p", "/p/src", "");
    const addon = SourceFile{ namespace: FILE_NAMESPACE, path: "/p/node_modules/a/a.node", contents: "addon", loader: .Napi };
    if (aname := embeddedName(addon_ctx, addon, contentHash64(addon.contents))) {
        if (!std.mem.eql(u8, aname.slice(), "../node_modules/a/a.node")) return false;
    } else {
        return false;
    }

    let spelled = spellFoldersAboveRoot("../node_modules/a/a.node");
    if (!std.mem.eql(u8, spelled.slice(), "_.._/node_modules/a/a.node")) return false;

    let ep = embeddedPath("/$bunfs/root/", "./a.png");
    if (!std.mem.eql(u8, ep.slice(), "/$bunfs/root/a.png")) return false;

    let embedded = EmbeddedFiles.init();
    let log = AssetLog.init();
    let batch = OwnedList<OutputFile>.init();
    batch.append(OutputFile.create("a.js", "/a.js", "a", .File, 1, null));
    batch.append(OutputFile.create("shared.map", "/shared", "map", .File, NO_INDEX, null));
    batch.append(OutputFile.create("b.js", "/b.js", "b", .File, 3, null));
    batch.append(OutputFile.create("shared.map", "/shared", "map", .File, NO_INDEX, null));
    embedded.embedOutputs(move batch);
    embedded.checkNames(*log) catch return false;
    let out = embedded.intoOutputFiles();
    const ok = out.len() == 3 && out.slice()[0].source_map_index == 2 && out.slice()[1].source_map_index == 2;
    for (*f of out.sliceMut()) { f.~init(); }
    return ok && log.errors == 0;
}
