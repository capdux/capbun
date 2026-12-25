// Source: bun-v1.5.0 src/aot/test_runs/files_of_run.rs | Eco: decouple

import texts_mod from "./texts.cp";
import report from "../test_run_report/mod.cp";
import changed_on_disk from "../test_run_loads/changed_on_disk.cp";

pub type Atom = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type FileId = u32;

pub const NODE_NONE: u32 = 0xFFFF_FFFF;
pub const BYTES_PARSED_IN_THE_FIRST_ROUND: usize = 16 << 20;
pub const LONGEST_EXTENSION: usize = 4;
pub const ROUNDS_OF_FIRST_GROUPS: u32 = 8;

pub enum WhoseFile: u8 {
    OfTests = 0,
    OfProduct = 1,
    OfNeither = 2,
}

pub fn cloneBytes(allocator: std.mem.Allocator, src: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    out.appendSlice(src)?;
    return move out;
}

pub fn isInNodeModules(path: []const u8): bool {
    return std.mem.indexOf(u8, path, "/node_modules/") != null ||
        std.mem.indexOf(u8, path, "\\node_modules\\") != null;
}

pub fn basename(path: []const u8): []const u8 {
    if (slash := std.mem.lastIndexOfScalar(u8, path, '/')) {
        return path[slash + 1 ..];
    }
    return path;
}

pub fn insidePath(allocator: std.mem.Allocator, folder: []const u8, name: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    out.appendSlice(folder)?;
    if (folder.len > 0 && folder[folder.len - 1] != '/') out.append('/')?;
    out.appendSlice(name)?;
    return move out;
}

pub fn isTestModuleSpecifier(spec: []const u8): bool {
    return std.mem.eql(u8, spec, "bun:test") ||
        std.mem.eql(u8, spec, "vitest") ||
        std.mem.eql(u8, spec, "@jest/globals") ||
        std.mem.eql(u8, spec, "node:test");
}

pub fn isRelativeSpecifier(text: []const u8): bool {
    return std.mem.startsWith(u8, text, "./") ||
        std.mem.startsWith(u8, text, "../") ||
        std.mem.eql(u8, text, ".") ||
        std.mem.eql(u8, text, "..");
}

pub struct InMemoryFile {
    path: []const u8 = "",
    content: []const u8 = "",
}

pub struct ModuleNode {
    file_name: []const u8 = "",
    edges: []const FileId = "",
    code_edges: []const FileId = "",
    is_compiled: bool = false,
    has_parsed_source: bool = false,
    takes_from_test_runner: bool = false,
    runs_unseen_code: bool = false,
    loads_what_it_is_told: bool = false,
    only_hands_names_on: bool = false,
    has_replaced_members: bool = false,
    has_opened_holders: bool = false,
}

pub struct RunFilesView {
    modules: []const ModuleNode = "",
    compiled_files: []const FileId = "",
    entry_points: []const FileId = "",
    working_directory: []const u8 = ".",
    paths_of_preloads: []const []const u8 = "",
    test_file_paths: []const []const u8 = "",
    in_memory_files: []const InMemoryFile = "",
    entry_point_count: usize = 0,
    only_tests_load_code_from_disk: bool = true,

    fn findByPath(path: []const u8): FileId? {
        let idx: usize = 0;
        for (m of _.modules) {
            if (std.mem.eql(u8, m.file_name, path)) return @intCast(idx);
            idx += 1;
        }
        return null;
    }

    fn isCompiled(file: FileId): bool {
        return file < _.modules.len && _.modules[file].is_compiled;
    }

    fn moduleName(file: FileId): []const u8 {
        return if (file < _.modules.len) _.modules[file].file_name else "";
    }
}

pub fn findFilesLoadedFrom(
    allocator: std.mem.Allocator,
    files: RunFilesView,
    first: []const FileId,
    stops: []const bool,
): std.array_list.Managed(bool)! {
    let is_reached = std.array_list.Managed(bool).init(allocator);
    is_reached.appendNTimes(false, files.modules.len)?;
    let pending = std.array_list.Managed(FileId).init(allocator);
    defer pending.deinit();
    for (f of first) {
        if (f < is_reached.items.len && !is_reached.items[f]) {
            is_reached.items[f] = true;
            pending.append(f)?;
        }
    }
    while (file := pending.pop()) {
        if (file >= files.modules.len) continue;
        for (loaded of files.modules[file].code_edges) {
            const stopped = loaded < stops.len && stops[loaded];
            if (!stopped && loaded < is_reached.items.len && !is_reached.items[loaded]) {
                is_reached.items[loaded] = true;
                pending.append(loaded)?;
            }
        }
    }
    return move is_reached;
}

pub struct ListedByRunner {
    test_files: std.array_list.Managed(FileId),
    preloads: std.array_list.Managed(FileId),

    static fn init(allocator: std.mem.Allocator): ListedByRunner {
        return ListedByRunner{
            test_files: std.array_list.Managed(FileId).init(allocator),
            preloads: std.array_list.Managed(FileId).init(allocator),
        };
    }

    ~init() {
        _.test_files.deinit();
        _.preloads.deinit();
    }
}

pub fn findFilesListedByRunner(
    allocator: std.mem.Allocator,
    files: RunFilesView,
): ListedByRunner! {
    let listed = ListedByRunner.init(allocator);
    let preload_ids = std.array_list.Managed(FileId).init(allocator);
    defer preload_ids.deinit();
    for (p of files.paths_of_preloads) {
        let joined = changed_on_disk.joinNormalizedPath(allocator, files.working_directory, p)?;
        defer joined.deinit();
        if (fid := files.findByPath(joined.items)) preload_ids.append(fid)?;
    }
    const take_n = @min(files.entry_points.len, files.entry_point_count);
    let i: usize = 0;
    while (i < take_n) : (i += 1) {
        const file = files.entry_points[i];
        let is_preload = false;
        for (pid of preload_ids.items) {
            if (pid == file) { is_preload = true; break; }
        }
        if (is_preload) {
            listed.preloads.append(file)?;
        } else {
            listed.test_files.append(file)?;
        }
    }
    return move listed;
}

fn readFileFromMemoryOrDisk(
    allocator: std.mem.Allocator,
    in_memory_files: []const InMemoryFile,
    path: []const u8,
): (std.array_list.Managed(u8)?)! {
    for (held of in_memory_files) {
        if (std.mem.eql(u8, held.path, path)) {
            return cloneBytes(allocator, held.content)?;
        }
    }
    const f = std.fs.openFileAbsolute(path, .{}) catch return null;
    defer f.close();
    const stat = f.stat() catch return null;
    if (stat.size > 64 * 1024 * 1024) return null;
    let buf = std.array_list.Managed(u8).init(allocator);
    let tmp: [4096]u8 = undefined;
    while (true) {
        const n = f.read(tmp[0..]) catch {
            buf.deinit();
            return null;
        };
        if (n == 0) break;
        buf.appendSlice(tmp[0..n])?;
    }
    return move buf;
}

fn containsStringSlice(list: []const std.array_list.Managed(u8), needle: []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, item.items, needle)) return true;
    }
    return false;
}

fn insertUniqueBytes(
    allocator: std.mem.Allocator,
    list: *std.array_list.Managed(std.array_list.Managed(u8)),
    value: []const u8,
): bool! {
    if (containsStringSlice(list.items, value)) return false;
    list.append(cloneBytes(allocator, value)?)?;
    return true;
}

pub struct Manifests {
    allocator: std.mem.Allocator,
    ways_into_project: std.array_list.Managed(std.array_list.Managed(u8)),
    packages_of_product: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator): Manifests {
        return Manifests{
            allocator: allocator,
            ways_into_project: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            packages_of_product: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }

    ~init() {
        for (*w of _.ways_into_project.items) w.deinit();
        _.ways_into_project.deinit();
        for (*p of _.packages_of_product.items) p.deinit();
        _.packages_of_product.deinit();
    }

    fn containsWay(path: []const u8): bool {
        return containsStringSlice(_.ways_into_project.items, path);
    }

    fn containsPackage(name: []const u8): bool {
        return containsStringSlice(_.packages_of_product.items, name);
    }

    fn parseJsonStringAt(text: []const u8, start_quote: usize, out: *std.array_list.Managed(u8)): usize? {
        if (start_quote >= text.len || text[start_quote] != '"') return null;
        out.clearRetainingCapacity();
        let i = start_quote + 1;
        while (i < text.len) : (i += 1) {
            const b = text[i];
            if (b == '\\' && i + 1 < text.len) {
                i += 1;
                out.append(text[i]) catch return null;
            } else if (b == '"') {
                return i + 1;
            } else {
                out.append(b) catch return null;
            }
        }
        return null;
    }

    fn skipJsonWs(text: []const u8, pos: usize): usize {
        let i = pos;
        while (i < text.len) : (i += 1) {
            const b = text[i];
            if (b != ' ' && b != '\t' && b != '\n' && b != '\r') break;
        }
        return i;
    }

    fn read(*_, folder: []const u8, text: []const u8)! {
        let ways = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        defer {
            for (*w of ways.items) w.deinit();
            ways.deinit();
        }
        let key_buf = std.array_list.Managed(u8).init(_.allocator);
        defer key_buf.deinit();
        let val_buf = std.array_list.Managed(u8).init(_.allocator);
        defer val_buf.deinit();

        let i: usize = 0;
        let depth: i32 = 0;
        let in_deps_depth: i32 = -1;
        let in_exports_depth: i32 = -1;
        let in_bin_depth: i32 = -1;

        while (i < text.len) {
            const b = text[i];
            if (b == '{') {
                depth += 1;
                i += 1;
                continue;
            }
            if (b == '}') {
                if (depth == in_deps_depth) in_deps_depth = -1;
                if (depth == in_exports_depth) in_exports_depth = -1;
                if (depth == in_bin_depth) in_bin_depth = -1;
                depth -= 1;
                i += 1;
                continue;
            }
            if (b != '"') {
                i += 1;
                continue;
            }
            const after_str_opt = _.parseJsonStringAt(text, i, *key_buf);
            if (after_str_opt == null) { i += 1; continue; }
            const after_str = after_str_opt.?;
            const after_ws = _.skipJsonWs(text, after_str);
            const is_key = after_ws < text.len && text[after_ws] == ':';
            if (!is_key) {
                if (in_exports_depth > 0 && depth >= in_exports_depth && std.mem.indexOfScalar(u8, key_buf.items, '*') == null) {
                    ways.append(cloneBytes(_.allocator, key_buf.items)?)?;
                }
                i = after_str;
                continue;
            }
            const val_start = _.skipJsonWs(text, after_ws + 1);
            if (depth == 1) {
                if (std.mem.eql(u8, key_buf.items, "main") || std.mem.eql(u8, key_buf.items, "module")) {
                    if (val_start < text.len && text[val_start] == '"') {
                        if (end_v := _.parseJsonStringAt(text, val_start, *val_buf)) {
                            ways.append(cloneBytes(_.allocator, val_buf.items)?)?;
                            i = end_v;
                            continue;
                        }
                    }
                } else if (std.mem.eql(u8, key_buf.items, "bin")) {
                    if (val_start < text.len && text[val_start] == '"') {
                        if (end_v := _.parseJsonStringAt(text, val_start, *val_buf)) {
                            ways.append(cloneBytes(_.allocator, val_buf.items)?)?;
                            i = end_v;
                            continue;
                        }
                    } else if (val_start < text.len && text[val_start] == '{') {
                        in_bin_depth = depth + 1;
                    }
                } else if (std.mem.eql(u8, key_buf.items, "exports")) {
                    if (val_start < text.len && text[val_start] == '"') {
                        if (end_v := _.parseJsonStringAt(text, val_start, *val_buf)) {
                            if (std.mem.indexOfScalar(u8, val_buf.items, '*') == null) {
                                ways.append(cloneBytes(_.allocator, val_buf.items)?)?;
                            }
                            i = end_v;
                            continue;
                        }
                    } else if (val_start < text.len && text[val_start] == '{') {
                        in_exports_depth = depth + 1;
                    }
                } else if (std.mem.eql(u8, key_buf.items, "dependencies") ||
                    std.mem.eql(u8, key_buf.items, "peerDependencies") ||
                    std.mem.eql(u8, key_buf.items, "optionalDependencies"))
                {
                    if (val_start < text.len && text[val_start] == '{') in_deps_depth = depth + 1;
                }
            } else if (depth == in_deps_depth) {
                * = insertUniqueBytes(_.allocator, *_.packages_of_product, key_buf.items)?;
            } else if (depth == in_bin_depth) {
                if (val_start < text.len && text[val_start] == '"') {
                    if (end_v := _.parseJsonStringAt(text, val_start, *val_buf)) {
                        ways.append(cloneBytes(_.allocator, val_buf.items)?)?;
                        i = end_v;
                        continue;
                    }
                }
            } else if (in_exports_depth > 0 && depth >= in_exports_depth) {
                if (val_start < text.len && text[val_start] == '"') {
                    if (end_v := _.parseJsonStringAt(text, val_start, *val_buf)) {
                        if (std.mem.indexOfScalar(u8, val_buf.items, '*') == null) {
                            ways.append(cloneBytes(_.allocator, val_buf.items)?)?;
                        }
                        i = end_v;
                        continue;
                    }
                }
            }
            i = after_ws + 1;
        }

        if (ways.items.len == 0) ways.append(cloneBytes(_.allocator, "index.js")?)?;
        for (w of ways.items) {
            const stripped = if (std.mem.startsWith(u8, w.items, "./")) w.items[2..] else w.items;
            let full = insidePath(_.allocator, folder, stripped)?;
            defer full.deinit();
            * = insertUniqueBytes(_.allocator, *_.ways_into_project, full.items)?;
        }
    }

    static fn aboveTestFiles(allocator: std.mem.Allocator, files: RunFilesView): Manifests! {
        let manifests = Manifests.init(allocator);
        let seen = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
        defer {
            for (*s of seen.items) s.deinit();
            seen.deinit();
        }
        for (tf of files.test_file_paths) {
            let full_tf = changed_on_disk.joinNormalizedPath(allocator, files.working_directory, tf)?;
            defer full_tf.deinit();
            let folder = changed_on_disk.parentDirectory(full_tf.items);
            while (true) {
                const inserted = insertUniqueBytes(allocator, *seen, folder)?;
                if (!inserted) break;
                let pkg_path = insidePath(allocator, folder, "package.json")?;
                defer pkg_path.deinit();
                if (txt_opt := readFileFromMemoryOrDisk(allocator, files.in_memory_files, pkg_path.items)?) {
                    let txt = txt_opt;
                    defer txt.deinit();
                    manifests.read(folder, txt.items)?;
                }
                const parent = changed_on_disk.parentDirectory(folder);
                if (std.mem.eql(u8, parent, folder)) break;
                folder = parent;
            }
        }
        return move manifests;
    }
}

pub fn packageOf(path: []const u8): []const u8 {
    const marker: []const u8 = "/node_modules/";
    const at = std.mem.lastIndexOf(u8, path, marker) ?? return "";
    const name = path[at + marker.len ..];
    let it = std.mem.splitScalar(u8, name, '/');
    const first_len = if (f := it.next()) f.len else 0;
    const length = if (std.mem.startsWith(u8, name, "@")) blk: {
        const second_len = if (s := it.next()) s.len else 0;
        break :blk first_len + 1 + second_len;
    } else first_len;
    const end = @min(at + marker.len + length, path.len);
    return path[0..end];
}

pub fn nameOfPackage(package: []const u8): []const u8 {
    const marker: []const u8 = "/node_modules/";
    if (at := std.mem.lastIndexOf(u8, package, marker)) {
        return package[at + marker.len ..];
    }
    return "";
}

pub struct FolderListing {
    files: std.array_list.Managed(std.array_list.Managed(u8)),
    folders: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator): FolderListing {
        return FolderListing{
            files: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            folders: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }

    ~init() {
        for (*f of _.files.items) f.deinit();
        _.files.deinit();
        for (*d of _.folders.items) d.deinit();
        _.folders.deinit();
    }
}

fn listFolder(allocator: std.mem.Allocator, path: []const u8): FolderListing! {
    let dir = std.fs.openDirAbsolute(path, .{ .iterate = true }) catch return FolderListing.init(allocator);
    defer dir.close();
    let found = FolderListing.init(allocator);
    let it = dir.iterate();
    while (true) {
        const entry_opt = it.next() catch break;
        const entry = entry_opt ?? break;
        if (entry.kind == .file) {
            found.files.append(cloneBytes(allocator, entry.name)?)?;
        } else if (entry.kind == .directory &&
            !std.mem.eql(u8, entry.name, "node_modules") &&
            !std.mem.startsWith(u8, entry.name, "."))
        {
            found.folders.append(cloneBytes(allocator, entry.name)?)?;
        }
    }
    return move found;
}

pub struct CodeOnDisk {
    root: []const u8 = "",
    in_memory_files: []const InMemoryFile = "",
    compiled_paths: []const []const u8 = "",
    ways_into_project: []const std.array_list.Managed(u8) = "",

    fn isCompiledPath(path: []const u8): bool {
        for (p of _.compiled_paths) {
            if (std.mem.eql(u8, p, path)) return true;
        }
        return false;
    }

    fn containsWay(path: []const u8): bool {
        return containsStringSlice(_.ways_into_project, path);
    }
}

fn bytesBufLessThan(_: void, a: std.array_list.Managed(u8), b: std.array_list.Managed(u8)): bool {
    return std.mem.order(u8, a.items, b.items) == .lt;
}

pub fn listCodeThatRunDoesNotReach(
    allocator: std.mem.Allocator,
    disk: CodeOnDisk,
): std.array_list.Managed(std.array_list.Managed(u8))! {
    let unread = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    let folders = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    defer {
        for (*f of folders.items) f.deinit();
        folders.deinit();
    }
    if (disk.root.len > 0) folders.append(cloneBytes(allocator, disk.root)?)?;
    while (folders.items.len > 0) {
        let next_folders = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
        for (folder of folders.items) {
            let listed = listFolder(allocator, folder.items)?;
            for (sub of listed.folders.items) next_folders.append(insidePath(allocator, folder.items, sub.items)?)?;
            for (nm of listed.files.items) unread.append(insidePath(allocator, folder.items, nm.items)?)?;
        }
        for (*f of folders.items) f.deinit();
        folders.clearRetainingCapacity();
        for (nf of next_folders.items) folders.append(cloneBytes(allocator, nf.items)?)?;
        for (*nf of next_folders.items) nf.deinit();
        next_folders.deinit();
    }
    for (held of disk.in_memory_files) {
        if (std.mem.startsWith(u8, held.path, disk.root) &&
            held.path.len > disk.root.len &&
            held.path[disk.root.len] == '/' &&
            !isInNodeModules(held.path))
        {
            unread.append(cloneBytes(allocator, held.path)?)?;
        }
    }
    let w: usize = 0;
    let r: usize = 0;
    while (r < unread.items.len) : (r += 1) {
        const p = unread.items[r].items;
        if (texts_mod.withoutExtension(p).len < p.len && !disk.isCompiledPath(p)) {
            if (w != r) unread.items[w] = unread.items[r];
            w += 1;
        } else {
            unread.items[r].deinit();
        }
    }
    unread.items.len = w;
    std.mem.sort(std.array_list.Managed(u8), unread.items, {}, bytesBufLessThan);
    if (unread.items.len > 1) {
        let dw: usize = 1;
        let dr: usize = 1;
        while (dr < unread.items.len) : (dr += 1) {
            if (!std.mem.eql(u8, unread.items[dr].items, unread.items[dw - 1].items)) {
                if (dw != dr) unread.items[dw] = unread.items[dr];
                dw += 1;
            } else {
                unread.items[dr].deinit();
            }
        }
        unread.items.len = dw;
    }
    return move unread;
}

pub fn listSpellings(
    allocator: std.mem.Allocator,
    file: []const u8,
): std.array_list.Managed(std.array_list.Managed(u8))! {
    const stem = texts_mod.withoutExtension(file);
    let spellings = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    spellings.append(cloneBytes(allocator, file)?)?;
    spellings.append(cloneBytes(allocator, stem)?)?;
    const ends: [4][]const u8 = [ ".js", ".jsx", ".mjs", ".cjs" ];
    for (end of ends) {
        let s = std.array_list.Managed(u8).init(allocator);
        s.appendSlice(stem)?;
        s.appendSlice(end)?;
        spellings.append(move s)?;
    }
    if (std.mem.endsWith(u8, stem, "/index")) {
        spellings.append(cloneBytes(allocator, stem[0 .. stem.len - 6])?)?;
    }
    return move spellings;
}

pub struct WrittenPath {
    path: std.array_list.Managed(u8),
    takes_for_itself: bool = true,
    ~init() { _.path.deinit(); }
}

pub struct Written {
    takes_from_test_runner: bool = false,
    paths: std.array_list.Managed(WrittenPath),

    static fn init(allocator: std.mem.Allocator): Written {
        return Written{
            takes_from_test_runner: false,
            paths: std.array_list.Managed(WrittenPath).init(allocator),
        };
    }

    ~init() {
        for (*p of _.paths.items) p.~init();
        _.paths.deinit();
    }
}

fn isIdentByte(b: u8): bool {
    return std.ascii.isAlphanumeric(b) || b == '_' || b == '$';
}

fn hasWholeWord(text: []const u8, word: []const u8): bool {
    let pos: usize = 0;
    while (pos <= text.len) {
        const found = std.mem.indexOf(u8, text[pos..], word) ?? return false;
        const start = pos + found;
        const end = start + word.len;
        const left_ok = start == 0 || !isIdentByte(text[start - 1]);
        const right_ok = end >= text.len || !isIdentByte(text[end]);
        if (left_ok && right_ok) return true;
        pos = start + 1;
    }
    return false;
}

fn readWhatFileWrites(allocator: std.mem.Allocator, path: []const u8, text: []const u8): Written! {
    if (std.mem.endsWith(u8, path, ".json") || std.mem.endsWith(u8, path, ".d.ts")) {
        return Written.init(allocator);
    }
    let written = Written.init(allocator);
    const runner_globals: [6][]const u8 = [ "test", "it", "describe", "expect", "beforeEach", "afterEach" ];
    const folder = changed_on_disk.parentDirectory(path);
    let str_buf = std.array_list.Managed(u8).init(allocator);
    defer str_buf.deinit();

    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b == '/' && i + 1 < text.len && text[i + 1] == '/') {
            while (i < text.len && text[i] != '\n') : (i += 1) {}
            continue;
        }
        if (b == '/' && i + 1 < text.len && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < text.len && !(text[i] == '*' && text[i + 1] == '/')) : (i += 1) {}
            if (i + 1 < text.len) i += 2;
            continue;
        }
        if (b == '"' || b == '\'' || b == '`') {
            const quote_ch = b;
            const before = text[0..i];
            i += 1;
            str_buf.clearRetainingCapacity();
            while (i < text.len && text[i] != quote_ch) : (i += 1) {
                if (text[i] == '\\' && i + 1 < text.len) {
                    i += 1;
                }
                str_buf.append(text[i])?;
            }
            if (i < text.len) i += 1;
            const lit = str_buf.items;
            if (isTestModuleSpecifier(lit)) {
                written.takes_from_test_runner = true;
            }
            if (isRelativeSpecifier(lit)) {
                let resolved = changed_on_disk.joinNormalizedPath(allocator, folder, lit)?;
                let is_reexport = false;
                if (nl := std.mem.lastIndexOfScalar(u8, before, '\n')) {
                    const line_prefix = before[nl + 1 ..];
                    if (std.mem.indexOf(u8, line_prefix, "export") != null &&
                        std.mem.indexOf(u8, line_prefix, "from") != null)
                    {
                        is_reexport = true;
                    }
                } else {
                    if (std.mem.indexOf(u8, before, "export") != null &&
                        std.mem.indexOf(u8, before, "from") != null)
                    {
                        is_reexport = true;
                    }
                }
                let exists = false;
                for (existing of written.paths.items) {
                    if (std.mem.eql(u8, existing.path.items, resolved.items)) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    written.paths.append(WrittenPath{ path: move resolved, takes_for_itself: !is_reexport })?;
                } else {
                    resolved.deinit();
                }
            }
            continue;
        }
        i += 1;
    }

    if (!written.takes_from_test_runner) {
        for (g of runner_globals) {
            if (hasWholeWord(text, g)) {
                let declared_local = false;
                let decl_pat = std.array_list.Managed(u8).init(allocator);
                defer decl_pat.deinit();
                decl_pat.appendSlice("const ")?;
                decl_pat.appendSlice(g)?;
                if (std.mem.indexOf(u8, text, decl_pat.items) != null) declared_local = true;
                decl_pat.clearRetainingCapacity();
                decl_pat.appendSlice("let ")?;
                decl_pat.appendSlice(g)?;
                if (std.mem.indexOf(u8, text, decl_pat.items) != null) declared_local = true;
                decl_pat.clearRetainingCapacity();
                decl_pat.appendSlice("function ")?;
                decl_pat.appendSlice(g)?;
                if (std.mem.indexOf(u8, text, decl_pat.items) != null) declared_local = true;
                if (!declared_local) {
                    written.takes_from_test_runner = true;
                    break;
                }
            }
        }
    }
    return move written;
}

pub fn findLastWord(file: []const u8): []const u8 {
    const word = texts_mod.withoutExtension(basename(file));
    if (std.mem.eql(u8, word, "index")) {
        return basename(changed_on_disk.parentDirectory(file));
    }
    return word;
}

pub struct WordIdEntry {
    word: []const u8,
    number: u32,
}

pub struct LastWords {
    entries: std.array_list.Managed(WordIdEntry),
    longest: usize = 0,

    static fn init(allocator: std.mem.Allocator): LastWords {
        return LastWords{
            entries: std.array_list.Managed(WordIdEntry).init(allocator),
            longest: 0,
        };
    }

    ~init() { _.entries.deinit(); }

    fn get(word: []const u8): u32? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.word, word)) return e.number;
        }
        return null;
    }

    fn getOrInsert(*_, word: []const u8): u32! {
        if (n := _.get(word)) return n;
        const id: u32 = @intCast(_.entries.items.len);
        _.entries.append(WordIdEntry{ word: word, number: id })?;
        if (word.len > _.longest) _.longest = word.len;
        return id;
    }
}

pub struct WordsWritten {
    numbers: std.array_list.Managed(u32),
    levels_of_index_files: std.array_list.Managed(u32),
    size_of_text: usize = 0,

    static fn init(allocator: std.mem.Allocator): WordsWritten {
        return WordsWritten{
            numbers: std.array_list.Managed(u32).init(allocator),
            levels_of_index_files: std.array_list.Managed(u32).init(allocator),
            size_of_text: 0,
        };
    }

    ~init() {
        _.numbers.deinit();
        _.levels_of_index_files.deinit();
    }
}

fn u32LessThan(_: void, a: u32, b: u32): bool { return a < b; }

fn isSplitDelim(b: u8): bool {
    return b == '/' || b == '"' || b == '\'' || b == '`';
}

pub fn findLastWordsWritten(
    allocator: std.mem.Allocator,
    text: []const u8,
    words: LastWords,
): WordsWritten! {
    let out = WordsWritten.init(allocator);
    out.size_of_text = text.len;
    let climbed: u32? = null;
    let start: usize = 0;
    while (start <= text.len) {
        let end = start;
        while (end < text.len && !isSplitDelim(text[end])) : (end += 1) {}
        const part = text[start..end];
        if (levels := climbed) {
            if (std.mem.eql(u8, texts_mod.withoutExtension(part), "index")) {
                out.levels_of_index_files.append(levels)?;
            }
        }
        if (std.mem.eql(u8, part, ".")) {
            climbed = climbed ?? 0;
        } else if (std.mem.eql(u8, part, "..")) {
            climbed = (climbed ?? 0) + 1;
        } else if (part.len != 0) {
            climbed = null;
        }
        if (levels := climbed) {
            if (end < text.len && text[end] != '/') {
                out.levels_of_index_files.append(levels)?;
            }
        }
        if (part.len <= words.longest + LONGEST_EXTENSION) {
            if (num := words.get(part)) out.numbers.append(num)?;
            const shorter = texts_mod.withoutExtension(part);
            if (shorter.len < part.len) {
                if (num := words.get(shorter)) out.numbers.append(num)?;
            }
        }
        if (end >= text.len) break;
        start = end + 1;
    }
    std.mem.sort(u32, out.numbers.items, {}, u32LessThan);
    if (out.numbers.items.len > 1) {
        let w: usize = 1;
        let r: usize = 1;
        while (r < out.numbers.items.len) : (r += 1) {
            if (out.numbers.items[r] != out.numbers.items[w - 1]) {
                out.numbers.items[w] = out.numbers.items[r];
                w += 1;
            }
        }
        out.numbers.items.len = w;
    }
    return move out;
}

pub struct ImporterEdge {
    imported: usize,
    takes_for_itself: bool,
}

pub struct PlaceOfImporter {
    imports: std.array_list.Managed(ImporterEdge),
    importers: std.array_list.Managed(usize),
    is_imported: bool = false,
    is_root: bool = false,
    is_taken: bool = false,
    is_explored: bool = false,
    leads_to_what_is_not_taken: bool = true,

    static fn init(allocator: std.mem.Allocator): PlaceOfImporter {
        return PlaceOfImporter{
            imports: std.array_list.Managed(ImporterEdge).init(allocator),
            importers: std.array_list.Managed(usize).init(allocator),
        };
    }

    ~init() {
        _.imports.deinit();
        _.importers.deinit();
    }
}

fn findImportersBelowRoots(
    allocator: std.mem.Allocator,
    places: []const PlaceOfImporter,
): std.array_list.Managed(usize?)! {
    let taken_by = std.array_list.Managed(usize?).init(allocator);
    taken_by.appendNTimes(null, places.len)?;
    let pending = std.array_list.Managed(usize).init(allocator);
    defer pending.deinit();
    let idx: usize = 0;
    for (p of places) {
        if (p.is_root) pending.append(idx)?;
        idx += 1;
    }
    while (importer := pending.pop()) {
        const place = places[importer];
        for (edge of place.imports.items) {
            if ((edge.takes_for_itself || place.is_imported) && taken_by.items[edge.imported] == null) {
                const through = if (!edge.takes_for_itself) taken_by.items[importer] else null;
                taken_by.items[edge.imported] = through ?? importer;
                pending.append(edge.imported)?;
            }
        }
    }
    return move taken_by;
}

pub struct ImportersGraph {
    allocator: std.mem.Allocator,
    asked: usize,
    asked_and_not_taken: usize,
    places: std.array_list.Managed(PlaceOfImporter),
    unexplored: std.array_list.Managed(usize),

    static fn init(allocator: std.mem.Allocator, asked: usize): ImportersGraph! {
        let made = ImportersGraph{
            allocator: allocator,
            asked: asked,
            asked_and_not_taken: asked,
            places: std.array_list.Managed(PlaceOfImporter).init(allocator),
            unexplored: std.array_list.Managed(usize).init(allocator),
        };
        let i: usize = 0;
        while (i < asked) : (i += 1) made.addPlace()?;
        return move made;
    }

    ~init() {
        for (*p of _.places.items) p.~init();
        _.places.deinit();
        _.unexplored.deinit();
    }

    fn addPlace(*_)! {
        _.unexplored.append(_.places.items.len)?;
        _.places.append(PlaceOfImporter.init(_.allocator))?;
    }

    fn isActive(place: usize): bool {
        return _.places.items[place].is_root || _.places.items[place].is_taken;
    }

    fn take(*_, place: usize)! {
        if (!_.places.items[place].is_taken) {
            _.places.items[place].is_taken = true;
            if (place < _.asked) _.asked_and_not_taken -= 1;
            _.takeImportsOf(place)?;
        }
    }

    fn takeImportsOf(*_, importer: usize)! {
        let pending = std.array_list.Managed(usize).init(_.allocator);
        defer pending.deinit();
        pending.append(importer)?;
        while (cur := pending.pop()) {
            let i: usize = 0;
            while (i < _.places.items[cur].imports.items.len) : (i += 1) {
                const edge = _.places.items[cur].imports.items[i];
                if ((edge.takes_for_itself || _.places.items[cur].is_imported) && !_.places.items[edge.imported].is_taken) {
                    _.places.items[edge.imported].is_taken = true;
                    if (edge.imported < _.asked) _.asked_and_not_taken -= 1;
                    pending.append(edge.imported)?;
                }
            }
        }
    }

    fn makeRoot(*_, place: usize)! {
        if (!_.places.items[place].is_root) {
            _.places.items[place].is_root = true;
            _.takeImportsOf(place)?;
        }
    }

    fn noteImported(*_, place: usize)! {
        if (!_.places.items[place].is_imported) {
            _.places.items[place].is_imported = true;
            if (_.isActive(place)) _.takeImportsOf(place)?;
        }
    }

    fn addImport(*_, importer: usize, imported: usize, takes_for_itself: bool)! {
        _.places.items[importer].imports.append(ImporterEdge{ imported: imported, takes_for_itself: takes_for_itself })?;
        const takes = takes_for_itself || _.places.items[importer].is_imported;
        _.places.items[imported].importers.append(importer)?;
        if (_.isActive(importer) && takes) _.take(imported)?;
        if (_.places.items[imported].leads_to_what_is_not_taken) _.noteLeadsToNotTaken(importer)?;
    }

    fn noteLeadsToNotTaken(*_, start: usize)! {
        let pending = std.array_list.Managed(usize).init(_.allocator);
        defer pending.deinit();
        pending.append(start)?;
        while (place := pending.pop()) {
            if (!_.places.items[place].leads_to_what_is_not_taken) {
                _.places.items[place].leads_to_what_is_not_taken = true;
                if (!_.places.items[place].is_explored) _.unexplored.append(place)?;
                pending.appendSlice(_.places.items[place].importers.items)?;
            }
        }
    }

    fn removeDeadEnds(*_)! {
        let is_found = std.array_list.Managed(bool).init(_.allocator);
        defer is_found.deinit();
        let pending = std.array_list.Managed(usize).init(_.allocator);
        defer pending.deinit();
        let idx: usize = 0;
        for (rec of _.places.items) {
            const flag = idx < _.asked && !rec.is_taken;
            is_found.append(flag)?;
            if (flag) pending.append(idx)?;
            idx += 1;
        }
        while (place := pending.pop()) {
            for (imp of _.places.items[place].importers.items) {
                if (!is_found.items[imp]) {
                    is_found.items[imp] = true;
                    pending.append(imp)?;
                }
            }
        }
        let w: usize = 0;
        for (p of _.unexplored.items) {
            if (is_found.items[p]) {
                _.unexplored.items[w] = p;
                w += 1;
            }
        }
        _.unexplored.items.len = w;
        let pi: usize = 0;
        for (*rec of _.places.items) {
            rec.leads_to_what_is_not_taken = is_found.items[pi];
            pi += 1;
        }
    }
}

struct SpellingImporters {
    spelling: std.array_list.Managed(u8),
    importers: std.array_list.Managed(ImporterEdge),

    static fn init(allocator: std.mem.Allocator, spelling: []const u8): SpellingImporters! {
        return SpellingImporters{
            spelling: cloneBytes(allocator, spelling)?,
            importers: std.array_list.Managed(ImporterEdge).init(allocator),
        };
    }

    ~init() {
        _.spelling.deinit();
        _.importers.deinit();
    }
}

struct IndexFolderWriters {
    path: std.array_list.Managed(u8),
    files: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator, path: []const u8): IndexFolderWriters! {
        return IndexFolderWriters{
            path: cloneBytes(allocator, path)?,
            files: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() {
        _.path.deinit();
        _.files.deinit();
    }
}

struct SizePlace {
    bytes: usize,
    place: usize,
}

fn sizePlaceLessThan(_: void, a: SizePlace, b: SizePlace): bool {
    return if (a.bytes != b.bytes) a.bytes < b.bytes else a.place < b.place;
}

struct FoundImportTriple {
    importer: usize,
    imported: usize,
    takes_for_itself: bool,
}

fn foundTripleLessThan(_: void, a: FoundImportTriple, b: FoundImportTriple): bool {
    if (a.importer != b.importer) return a.importer < b.importer;
    if (a.imported != b.imported) return a.imported < b.imported;
    return (!a.takes_for_itself) && b.takes_for_itself;
}

struct PlaceMapEntry {
    importer: usize,
    place: usize,
}

pub struct SingleRoundResult {
    importers: std.array_list.Managed(std.array_list.Managed(u8)?),
    counts: report.CodeOutsideRun,

    static fn init(allocator: std.mem.Allocator): SingleRoundResult {
        return SingleRoundResult{
            importers: std.array_list.Managed(std.array_list.Managed(u8)?).init(allocator),
            counts: report.CodeOutsideRun.default(),
        };
    }

    ~init() {
        for (*opt of _.importers.items) {
            if (opt.* != null) {
                let b = opt.*.?;
                b.deinit();
                opt.* = null;
            }
        }
        _.importers.deinit();
    }
}

fn notePathsWritten(
    allocator: std.mem.Allocator,
    table: *std.array_list.Managed(SpellingImporters),
    file: usize,
    written: Written,
)! {
    for (wp of written.paths.items) {
        let found_idx: usize? = null;
        let idx: usize = 0;
        for (entry of table.items) {
            if (std.mem.eql(u8, entry.spelling.items, wp.path.items)) {
                found_idx = idx;
                break;
            }
            idx += 1;
        }
        if (fi := found_idx) {
            table.items[fi].importers.append(ImporterEdge{ imported: file, takes_for_itself: wp.takes_for_itself })?;
        } else {
            let entry = SpellingImporters.init(allocator, wp.path.items)?;
            entry.importers.append(ImporterEdge{ imported: file, takes_for_itself: wp.takes_for_itself })?;
            table.append(move entry)?;
        }
    }
}

pub fn findImportersOutsideRunSingleBatch(
    allocator: std.mem.Allocator,
    disk: CodeOnDisk,
    asked: []const []const u8,
): SingleRoundResult! {
    let result = SingleRoundResult.init(allocator);
    let unread = listCodeThatRunDoesNotReach(allocator, disk)?;
    defer {
        for (*u of unread.items) u.deinit();
        unread.deinit();
    }
    let words = LastWords.init(allocator);
    for (f of asked) * = words.getOrInsert(findLastWord(f))?;
    for (u of unread.items) * = words.getOrInsert(findLastWord(u.items))?;

    let writers = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
    defer {
        for (*w of writers.items) w.deinit();
        writers.deinit();
    }
    let wi: usize = 0;
    while (wi < words.entries.items.len) : (wi += 1) {
        writers.append(std.array_list.Managed(u32).init(allocator))?;
    }
    let index_writers = std.array_list.Managed(IndexFolderWriters).init(allocator);
    defer {
        for (*iw of index_writers.items) iw.~init();
        index_writers.deinit();
    }
    let is_parsed = std.array_list.Managed(bool).init(allocator);
    defer is_parsed.deinit();
    is_parsed.appendNTimes(false, unread.items.len)?;
    let size_of_text = std.array_list.Managed(usize).init(allocator);
    defer size_of_text.deinit();
    size_of_text.appendNTimes(0, unread.items.len)?;
    let takes_runner = std.array_list.Managed(bool).init(allocator);
    defer takes_runner.deinit();
    takes_runner.appendNTimes(false, unread.items.len)?;
    let by_spelling = std.array_list.Managed(SpellingImporters).init(allocator);
    defer {
        for (*bs of by_spelling.items) bs.~init();
        by_spelling.deinit();
    }

    let u_idx: usize = 0;
    for (u of unread.items) {
        if (txt_opt := readFileFromMemoryOrDisk(allocator, disk.in_memory_files, u.items)?) {
            let txt = txt_opt;
            defer txt.deinit();
            let ww = findLastWordsWritten(allocator, txt.items, words)?;
            size_of_text.items[u_idx] = ww.size_of_text;
            for (num of ww.numbers.items) writers.items[num].append(@intCast(u_idx))?;
            for (levels of ww.levels_of_index_files.items) {
                let folder = changed_on_disk.parentDirectory(u.items);
                let step: u32 = 0;
                while (step < levels) : (step += 1) {
                    const parent = changed_on_disk.parentDirectory(folder);
                    if (std.mem.eql(u8, parent, folder)) break;
                    folder = parent;
                }
                let idx_path = insidePath(allocator, folder, "index")?;
                defer idx_path.deinit();
                let found_iw: usize? = null;
                let ii: usize = 0;
                for (iw of index_writers.items) {
                    if (std.mem.eql(u8, iw.path.items, idx_path.items)) { found_iw = ii; break; }
                    ii += 1;
                }
                if (fi := found_iw) {
                    index_writers.items[fi].files.append(@intCast(u_idx))?;
                } else {
                    let iw = IndexFolderWriters.init(allocator, idx_path.items)?;
                    iw.files.append(@intCast(u_idx))?;
                    index_writers.append(move iw)?;
                }
            }
        }
        u_idx += 1;
    }

    result.counts.files = unread.items.len;
    let sought = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    defer {
        for (*s of sought.items) s.deinit();
        sought.deinit();
    }
    for (a of asked) sought.append(cloneBytes(allocator, a)?)?;
    let graph = ImportersGraph.init(allocator, asked.len)?;
    let place_in_sought = std.array_list.Managed(PlaceMapEntry).init(allocator);
    defer place_in_sought.deinit();
    let bytes_per_round: usize = BYTES_PARSED_IN_THE_FIRST_ROUND;
    let left_at_last_look = asked.len;
    let work_since_last_look: usize = 0;

    while (true) {
        if (graph.asked_and_not_taken < left_at_last_look && work_since_last_look >= sought.items.len) {
            graph.removeDeadEnds()?;
            left_at_last_look = graph.asked_and_not_taken;
            work_since_last_look = 0;
        }
        if (graph.unexplored.items.len == 0 || unread.items.len == 0 || graph.asked_and_not_taken == 0) break;

        let round = std.array_list.Managed(usize).init(allocator);
        defer round.deinit();
        round.appendSlice(graph.unexplored.items)?;
        graph.unexplored.clearRetainingCapacity();

        let by_size = std.array_list.Managed(SizePlace).init(allocator);
        defer by_size.deinit();
        for (place of round.items) {
            let total_b: usize = 0;
            const file_p = sought.items[place].items;
            if (num := words.get(findLastWord(file_p))) {
                for (f of writers.items[num].items) {
                    if (!is_parsed.items[f]) total_b += size_of_text.items[f];
                }
            }
            const stem = texts_mod.withoutExtension(file_p);
            for (iw of index_writers.items) {
                if (std.mem.eql(u8, iw.path.items, stem)) {
                    for (f of iw.files.items) {
                        if (!is_parsed.items[f]) total_b += size_of_text.items[f];
                    }
                    break;
                }
            }
            by_size.append(SizePlace{ bytes: total_b, place: place })?;
        }
        std.mem.sort(SizePlace, by_size.items, {}, sizePlaceLessThan);

        let chosen = std.array_list.Managed(usize).init(allocator);
        defer chosen.deinit();
        let total: usize = 0;
        for (sp of by_size.items) {
            if (total == 0 || total + sp.bytes <= bytes_per_round) {
                chosen.append(sp.place)?;
                total += sp.bytes;
            } else break;
        }
        if (total > bytes_per_round / 2) bytes_per_round = bytes_per_round *| 2;

        for (place of round.items) {
            let is_chosen = false;
            for (c of chosen.items) { if (c == place) { is_chosen = true; break; } }
            if (!is_chosen) graph.unexplored.append(place)?;
        }

        let to_parse = std.array_list.Managed(u32).init(allocator);
        defer to_parse.deinit();
        for (place of chosen.items) {
            graph.places.items[place].is_explored = true;
            const file_p = sought.items[place].items;
            if (num := words.get(findLastWord(file_p))) {
                to_parse.appendSlice(writers.items[num].items)?;
                writers.items[num].clearRetainingCapacity();
            }
            const stem = texts_mod.withoutExtension(file_p);
            for (*iw of index_writers.items) {
                if (std.mem.eql(u8, iw.path.items, stem)) {
                    to_parse.appendSlice(iw.files.items)?;
                    iw.files.clearRetainingCapacity();
                    break;
                }
            }
        }
        std.mem.sort(u32, to_parse.items, {}, u32LessThan);
        let pw: usize = 0;
        for (f of to_parse.items) {
            if (!is_parsed.items[f]) {
                is_parsed.items[f] = true;
                to_parse.items[pw] = f;
                pw += 1;
            }
        }
        to_parse.items.len = pw;
        result.counts.parsed += to_parse.items.len;
        work_since_last_look += chosen.items.len;
        for (f of to_parse.items) {
            work_since_last_look += size_of_text.items[f];
            if (txt_opt := readFileFromMemoryOrDisk(allocator, disk.in_memory_files, unread.items[f].items)?) {
                let txt = txt_opt;
                defer txt.deinit();
                let wres = readWhatFileWrites(allocator, unread.items[f].items, txt.items)?;
                takes_runner.items[f] = wres.takes_from_test_runner;
                notePathsWritten(allocator, *by_spelling, f, wres)?;
            }
        }

        let found_triples = std.array_list.Managed(FoundImportTriple).init(allocator);
        defer found_triples.deinit();
        for (place of chosen.items) {
            let spellings = listSpellings(allocator, sought.items[place].items)?;
            defer {
                for (*s of spellings.items) s.deinit();
                spellings.deinit();
            }
            for (sp of spellings.items) {
                for (bs of by_spelling.items) {
                    if (std.mem.eql(u8, bs.spelling.items, sp.items)) {
                        for (imp_edge of bs.importers.items) {
                            found_triples.append(FoundImportTriple{
                                importer: imp_edge.imported,
                                imported: place,
                                takes_for_itself: imp_edge.takes_for_itself,
                            })?;
                        }
                        break;
                    }
                }
            }
        }
        std.mem.sort(FoundImportTriple, found_triples.items, {}, foundTripleLessThan);
        let ti: usize = 0;
        while (ti < found_triples.items.len) : (ti += 1) {
            const tr = found_triples.items[ti];
            if (ti + 1 < found_triples.items.len &&
                found_triples.items[ti + 1].importer == tr.importer &&
                found_triples.items[ti + 1].imported == tr.imported) continue;
            let mapped_place: usize? = null;
            for (pm of place_in_sought.items) {
                if (pm.importer == tr.importer) { mapped_place = pm.place; break; }
            }
            if (mapped_place != null && mapped_place.? == tr.imported) continue;
            graph.noteImported(tr.imported)?;
            if (takes_runner.items[tr.importer]) continue;
            let imp_place: usize = 0;
            if (mp := mapped_place) {
                imp_place = mp;
            } else {
                imp_place = sought.items.len;
                const p_slice = unread.items[tr.importer].items;
                sought.append(cloneBytes(allocator, p_slice)?)?;
                graph.addPlace()?;
                if (disk.containsWay(p_slice)) graph.makeRoot(imp_place)?;
                place_in_sought.append(PlaceMapEntry{ importer: tr.importer, place: imp_place })?;
            }
            graph.addImport(imp_place, tr.imported, tr.takes_for_itself)?;
        }
        for (place of chosen.items) {
            if (place >= asked.len && !graph.places.items[place].is_imported) {
                graph.makeRoot(place)?;
            }
        }
    }

    result.counts.import_what_is_sought = place_in_sought.items.len;
    for (tr of takes_runner.items) {
        if (tr) result.counts.take_from_test_runner += 1;
    }
    let taken_by = findImportersBelowRoots(allocator, graph.places.items)?;
    defer taken_by.deinit();
    let ai: usize = 0;
    while (ai < asked.len) : (ai += 1) {
        if (p := taken_by.items[ai]) {
            result.importers.append(cloneBytes(allocator, sought.items[p].items)?)?;
        } else {
            result.importers.append(null)?;
        }
    }
    report.sayCodeOutsideRun(allocator, asked.len, result.counts);
    return move result;
}

pub struct SccResult {
    group_of: std.array_list.Managed(u32),
    groups: std.array_list.Managed(std.array_list.Managed(u32)),

    static fn init(allocator: std.mem.Allocator): SccResult {
        return SccResult{
            group_of: std.array_list.Managed(u32).init(allocator),
            groups: std.array_list.Managed(std.array_list.Managed(u32)).init(allocator),
        };
    }

    ~init() {
        _.group_of.deinit();
        for (*g of _.groups.items) g.deinit();
        _.groups.deinit();
    }
}

fn computeSccs(
    allocator: std.mem.Allocator,
    edges: []const std.array_list.Managed(u32),
): SccResult! {
    const n = edges.len;
    let res = SccResult.init(allocator);
    res.group_of.appendNTimes(0, n)?;
    let index_arr = std.array_list.Managed(u32).init(allocator);
    defer index_arr.deinit();
    index_arr.appendNTimes(NODE_NONE, n)?;
    let lowlink = std.array_list.Managed(u32).init(allocator);
    defer lowlink.deinit();
    lowlink.appendNTimes(0, n)?;
    let on_stack = std.array_list.Managed(bool).init(allocator);
    defer on_stack.deinit();
    on_stack.appendNTimes(false, n)?;
    let tarjan_stack = std.array_list.Managed(u32).init(allocator);
    defer tarjan_stack.deinit();
    let call_node = std.array_list.Managed(u32).init(allocator);
    defer call_node.deinit();
    let call_edge = std.array_list.Managed(usize).init(allocator);
    defer call_edge.deinit();

    let next_index: u32 = 0;
    let start: usize = 0;
    while (start < n) : (start += 1) {
        if (index_arr.items[start] != NODE_NONE) continue;
        index_arr.items[start] = next_index;
        lowlink.items[start] = next_index;
        next_index += 1;
        tarjan_stack.append(@intCast(start))?;
        on_stack.items[start] = true;
        call_node.append(@intCast(start))?;
        call_edge.append(0)?;

        while (call_node.items.len > 0) {
            const top_i = call_node.items.len - 1;
            const v = call_node.items[top_i];
            const ei = call_edge.items[top_i];
            if (ei < edges[v].items.len) {
                call_edge.items[top_i] = ei + 1;
                const w = edges[v].items[ei];
                if (index_arr.items[w] == NODE_NONE) {
                    index_arr.items[w] = next_index;
                    lowlink.items[w] = next_index;
                    next_index += 1;
                    tarjan_stack.append(w)?;
                    on_stack.items[w] = true;
                    call_node.append(w)?;
                    call_edge.append(0)?;
                } else if (on_stack.items[w]) {
                    if (index_arr.items[w] < lowlink.items[v]) lowlink.items[v] = index_arr.items[w];
                }
            } else {
                * = call_node.pop();
                * = call_edge.pop();
                if (call_node.items.len > 0) {
                    const parent_v = call_node.items[call_node.items.len - 1];
                    if (lowlink.items[v] < lowlink.items[parent_v]) lowlink.items[parent_v] = lowlink.items[v];
                }
                if (lowlink.items[v] == index_arr.items[v]) {
                    const gid: u32 = @intCast(res.groups.items.len);
                    let grp = std.array_list.Managed(u32).init(allocator);
                    while (w := tarjan_stack.pop()) {
                        on_stack.items[w] = false;
                        res.group_of.items[w] = gid;
                        grp.append(w)?;
                        if (w == v) break;
                    }
                    res.groups.append(move grp)?;
                }
            }
        }
    }
    return move res;
}

struct FilesByImports {
    allocator: std.mem.Allocator,
    files: RunFilesView,
    referrers: std.array_list.Managed(std.array_list.Managed(FileId)),
    is_in_package: std.array_list.Managed(bool),
    is_of_tests: std.array_list.Managed(bool),
    manifests: Manifests,

    static fn init(allocator: std.mem.Allocator, files: RunFilesView, move manifests: Manifests): FilesByImports! {
        const count = files.modules.len;
        let referrers = std.array_list.Managed(std.array_list.Managed(FileId)).init(allocator);
        let i: usize = 0;
        while (i < count) : (i += 1) referrers.append(std.array_list.Managed(FileId).init(allocator))?;
        let is_in_package = std.array_list.Managed(bool).init(allocator);
        is_in_package.appendNTimes(false, count)?;
        let is_of_tests = std.array_list.Managed(bool).init(allocator);
        is_of_tests.appendNTimes(false, count)?;
        return FilesByImports{
            allocator: allocator,
            files: files,
            referrers: move referrers,
            is_in_package: move is_in_package,
            is_of_tests: move is_of_tests,
            manifests: move manifests,
        };
    }

    ~init() {
        for (*r of _.referrers.items) r.deinit();
        _.referrers.deinit();
        _.is_in_package.deinit();
        _.is_of_tests.deinit();
        _.manifests.~init();
    }

    fn findWaysIntoProduct(): std.array_list.Managed(FileId)! {
        const count = _.referrers.items.len;
        let is_entry = std.array_list.Managed(bool).init(_.allocator);
        defer is_entry.deinit();
        is_entry.appendNTimes(false, count)?;
        for (f of _.files.entry_points) {
            if (f < count) is_entry.items[f] = true;
        }
        let ways = std.array_list.Managed(FileId).init(_.allocator);
        let idx: usize = 0;
        while (idx < count) : (idx += 1) {
            if (_.is_in_package.items[idx] || _.is_of_tests.items[idx]) continue;
            const refs = _.referrers.items[idx].items;
            const is_taken = refs.len > 0 || is_entry.items[idx];
            let runs_in_pkg = false;
            for (r of refs) {
                if (r < count && _.is_in_package.items[r] && _.files.modules[r].has_parsed_source) {
                    runs_in_pkg = true;
                    break;
                }
            }
            const name = _.files.moduleName(@intCast(idx));
            if (!is_taken || _.manifests.containsWay(name) || runs_in_pkg) {
                ways.append(@intCast(idx))?;
            }
        }
        return move ways;
    }

    fn findFilesThatProductComesTo(stays: []const bool): std.array_list.Managed(bool)! {
        const count = _.referrers.items.len;
        let is_imported = std.array_list.Managed(bool).init(_.allocator);
        defer is_imported.deinit();
        is_imported.appendNTimes(false, count)?;
        for (f of _.files.entry_points) {
            if (f < count) is_imported.items[f] = true;
        }
        let idx: usize = 0;
        while (idx < count) : (idx += 1) {
            if (!_.files.modules[idx].has_parsed_source) continue;
            for (t of _.files.modules[idx].code_edges) {
                if (t != idx && t < count) is_imported.items[t] = true;
            }
        }
        let pending = std.array_list.Managed(usize).init(_.allocator);
        defer pending.deinit();
        let is_come_to = std.array_list.Managed(bool).init(_.allocator);
        is_come_to.appendNTimes(false, count)?;
        idx = 0;
        while (idx < count) : (idx += 1) {
            const begins = stays[idx] || _.is_in_package.items[idx] || !is_imported.items[idx];
            if (begins && !_.is_of_tests.items[idx] && _.files.modules[idx].has_parsed_source) {
                is_come_to.items[idx] = true;
                pending.append(idx)?;
            }
        }
        while (cur := pending.pop()) {
            for (t of _.files.modules[cur].code_edges) {
                if (t < count && !_.is_of_tests.items[t] && !is_come_to.items[t]) {
                    is_come_to.items[t] = true;
                    pending.append(t)?;
                }
            }
        }
        return move is_come_to;
    }

    fn chooseFilesToAskAbout(
        is_unanswered: []const bool,
        files_per_group: usize,
        extra_budget: usize,
    ): std.array_list.Managed(FileId)! {
        let unanswered = std.array_list.Managed(usize).init(_.allocator);
        defer unanswered.deinit();
        let node_of = std.array_list.Managed(u32?).init(_.allocator);
        defer node_of.deinit();
        node_of.appendNTimes(null, is_unanswered.len)?;
        let idx: usize = 0;
        while (idx < is_unanswered.len) : (idx += 1) {
            if (is_unanswered[idx]) {
                node_of.items[idx] = @intCast(unanswered.items.len);
                unanswered.append(idx)?;
            }
        }
        let edges = std.array_list.Managed(std.array_list.Managed(u32)).init(_.allocator);
        defer {
            for (*e of edges.items) e.deinit();
            edges.deinit();
        }
        for (u of unanswered.items) {
            let e = std.array_list.Managed(u32).init(_.allocator);
            for (t of _.files.modules[u].code_edges) {
                if (t < node_of.items.len) {
                    if (nid := node_of.items[t]) e.append(nid)?;
                }
            }
            edges.append(move e)?;
        }
        let scc = computeSccs(_.allocator, edges.items)?;
        let imp_by_grp = std.array_list.Managed(std.array_list.Managed(u32)).init(_.allocator);
        defer {
            for (*g of imp_by_grp.items) g.deinit();
            imp_by_grp.deinit();
        }
        let gi: usize = 0;
        while (gi < scc.groups.items.len) : (gi += 1) imp_by_grp.append(std.array_list.Managed(u32).init(_.allocator))?;
        let is_imp_by_other = std.array_list.Managed(bool).init(_.allocator);
        defer is_imp_by_other.deinit();
        is_imp_by_other.appendNTimes(false, scc.groups.items.len)?;
        let node_i: usize = 0;
        for (edge_list of edges.items) {
            const imp_g = scc.group_of.items[node_i];
            for (t of edge_list.items) {
                const tg = scc.group_of.items[t];
                if (tg != imp_g) {
                    is_imp_by_other.items[tg] = true;
                    imp_by_grp.items[imp_g].append(tg)?;
                }
            }
            node_i += 1;
        }
        let is_chosen = std.array_list.Managed(bool).init(_.allocator);
        defer is_chosen.deinit();
        let chosen = std.array_list.Managed(usize).init(_.allocator);
        defer chosen.deinit();
        gi = 0;
        while (gi < scc.groups.items.len) : (gi += 1) {
            const root_g = !is_imp_by_other.items[gi];
            is_chosen.append(root_g)?;
            if (root_g) chosen.append(gi)?;
        }
        let budget = extra_budget;
        let next: usize = 0;
        while (budget != 0 && next < chosen.items.len) : (next += 1) {
            const imp_g = chosen.items[next];
            for (tg of imp_by_grp.items[imp_g].items) {
                if (budget != 0 && !is_chosen.items[tg]) {
                    is_chosen.items[tg] = true;
                    const c = @min(scc.groups.items[tg].items.len, files_per_group);
                    budget = if (budget > c) budget - c else 0;
                    chosen.append(tg)?;
                }
            }
        }
        let out = std.array_list.Managed(FileId).init(_.allocator);
        for (g of chosen.items) {
            const take_n = @min(scc.groups.items[g].items.len, files_per_group);
            let k: usize = 0;
            while (k < take_n) : (k += 1) {
                out.append(@intCast(unanswered.items[scc.groups.items[g].items[k]]))?;
            }
        }
        return move out;
    }

    fn findFilesThatTestsAloneComeTo(stays: []const bool): std.array_list.Managed(FileId)! {
        const count = _.referrers.items.len;
        let others = std.array_list.Managed(u32).init(_.allocator);
        defer others.deinit();
        others.appendNTimes(0, count)?;
        let is_imported = std.array_list.Managed(bool).init(_.allocator);
        defer is_imported.deinit();
        is_imported.appendNTimes(false, count)?;
        for (f of _.files.entry_points) {
            if (f < count) is_imported.items[f] = true;
        }
        let dedup = std.array_list.Managed(FileId).init(_.allocator);
        defer dedup.deinit();
        let idx: usize = 0;
        while (idx < count) : (idx += 1) {
            if (!_.files.modules[idx].has_parsed_source) continue;
            dedup.clearRetainingCapacity();
            dedup.appendSlice(_.files.modules[idx].code_edges)?;
            std.mem.sort(FileId, dedup.items, {}, u32LessThan);
            let prev: FileId = NODE_NONE;
            for (t of dedup.items) {
                if (t == prev || t == idx || t >= count) continue;
                prev = t;
                is_imported.items[t] = true;
                if (!_.is_of_tests.items[idx]) others.items[t] += 1;
            }
        }
        let found = std.array_list.Managed(FileId).init(_.allocator);
        for (f of _.files.compiled_files) {
            const may_help = f < count && !_.is_in_package.items[f] && !_.is_of_tests.items[f] && !stays[f];
            if (may_help && is_imported.items[f] && others.items[f] == 0) found.append(f)?;
        }
        let next: usize = 0;
        while (next < found.items.len) : (next += 1) {
            const f = found.items[next];
            dedup.clearRetainingCapacity();
            dedup.appendSlice(_.files.modules[f].code_edges)?;
            std.mem.sort(FileId, dedup.items, {}, u32LessThan);
            let prev: FileId = NODE_NONE;
            for (t of dedup.items) {
                if (t == prev || t == f || t >= count) continue;
                prev = t;
                if (others.items[t] > 0) others.items[t] -= 1;
                const may_help = !_.is_in_package.items[t] && !_.is_of_tests.items[t] && !stays[t];
                if (others.items[t] == 0 && may_help && _.files.isCompiled(t)) found.append(t)?;
            }
        }
        return move found;
    }
}

fn asksForWhatTestsAreGiven(files: RunFilesView, file: FileId): bool {
    if (file >= files.modules.len || !files.modules[file].has_parsed_source) return true;
    const m = files.modules[file];
    return m.loads_what_it_is_told || m.runs_unseen_code || m.has_replaced_members || m.has_opened_holders;
}

pub struct ImporterPair {
    file: std.array_list.Managed(u8),
    importer: std.array_list.Managed(u8),
    ~init() { _.file.deinit(); _.importer.deinit(); }
}

pub struct WhoseFiles {
    whose: std.array_list.Managed(WhoseFile),
    rejects_uncompiled_code: std.array_list.Managed(bool),
    importers: std.array_list.Managed(ImporterPair),

    static fn init(allocator: std.mem.Allocator): WhoseFiles {
        return WhoseFiles{
            whose: std.array_list.Managed(WhoseFile).init(allocator),
            rejects_uncompiled_code: std.array_list.Managed(bool).init(allocator),
            importers: std.array_list.Managed(ImporterPair).init(allocator),
        };
    }

    ~init() {
        _.whose.deinit();
        _.rejects_uncompiled_code.deinit();
        for (*ip of _.importers.items) ip.~init();
        _.importers.deinit();
    }
}

pub fn findWhoseFiles(allocator: std.mem.Allocator, files: RunFilesView): WhoseFiles! {
    const count = files.modules.len;
    if (!files.only_tests_load_code_from_disk) {
        let wf = WhoseFiles.init(allocator);
        wf.whose.appendNTimes(.OfTests, count)?;
        wf.rejects_uncompiled_code.appendNTimes(false, count)?;
        return move wf;
    }
    let listed = findFilesListedByRunner(allocator, files)?;
    let manifests = Manifests.aboveTestFiles(allocator, files)?;
    let by_imports = FilesByImports.init(allocator, files, move manifests)?;
    let idx: usize = 0;
    while (idx < count) : (idx += 1) {
        const m = files.modules[idx];
        by_imports.is_in_package.items[idx] = isInNodeModules(m.file_name);
        for (t of m.edges) { if (t < count) by_imports.referrers.items[t].append(@intCast(idx))?; }
        for (t of m.code_edges) { if (t < count) by_imports.referrers.items[t].append(@intCast(idx))?; }
    }
    for (f of listed.test_files.items) { if (f < count) by_imports.is_of_tests.items[f] = true; }
    for (f of listed.preloads.items) { if (f < count) by_imports.is_of_tests.items[f] = true; }
    for (f of files.compiled_files) {
        if (f < count && !by_imports.is_in_package.items[f]) {
            if (!files.modules[f].has_parsed_source || files.modules[f].takes_from_test_runner) {
                by_imports.is_of_tests.items[f] = true;
            }
        }
    }
    let is_of_tests_by_itself = std.array_list.Managed(bool).init(allocator);
    defer is_of_tests_by_itself.deinit();
    is_of_tests_by_itself.appendSlice(by_imports.is_of_tests.items)?;
    let is_of_product_for_sure = std.array_list.Managed(bool).init(allocator);
    defer is_of_product_for_sure.deinit();
    is_of_product_for_sure.appendNTimes(false, count)?;
    let ways = by_imports.findWaysIntoProduct()?;
    defer ways.deinit();
    for (f of ways.items) is_of_product_for_sure.items[f] = true;
    let helpers = by_imports.findFilesThatTestsAloneComeTo(is_of_product_for_sure.items)?;
    defer helpers.deinit();
    let product_comes_to = by_imports.findFilesThatProductComesTo(is_of_product_for_sure.items)?;
    defer product_comes_to.deinit();

    let asked_of = std.array_list.Managed(FileId).init(allocator);
    defer asked_of.deinit();
    for (f of files.compiled_files) {
        if (f < count && !product_comes_to.items[f] && !by_imports.is_in_package.items[f] && !by_imports.is_of_tests.items[f]) {
            asked_of.append(f)?;
        }
    }

    let result = WhoseFiles.init(allocator);
    if (asked_of.items.len > 0) {
        let compiled_paths = std.array_list.Managed([]const u8).init(allocator);
        defer compiled_paths.deinit();
        for (f of files.compiled_files) compiled_paths.append(files.moduleName(f))?;
        const disk = CodeOnDisk{
            root: files.working_directory,
            in_memory_files: files.in_memory_files,
            compiled_paths: compiled_paths.items,
            ways_into_project: by_imports.manifests.ways_into_project.items,
        };
        let is_unanswered = std.array_list.Managed(bool).init(allocator);
        defer is_unanswered.deinit();
        is_unanswered.appendNTimes(false, count)?;
        for (f of asked_of.items) is_unanswered.items[f] = true;
        let first_ids = by_imports.chooseFilesToAskAbout(is_unanswered.items, 1, 0)?;
        defer first_ids.deinit();
        for (f of asked_of.items) {
            if (files.modules[f].loads_what_it_is_told) first_ids.append(f)?;
        }
        let first_names = std.array_list.Managed([]const u8).init(allocator);
        defer first_names.deinit();
        for (f of first_ids.items) first_names.append(files.moduleName(f))?;
        let batch = findImportersOutsideRunSingleBatch(allocator, disk, first_names.items)?;
        let is_any_taken = false;
        let bi: usize = 0;
        for (fid of first_ids.items) {
            if (bi < batch.importers.items.len) {
                if (imp_buf := batch.importers.items[bi]) {
                    is_of_product_for_sure.items[fid] = true;
                    is_any_taken = true;
                    if (files.modules[fid].loads_what_it_is_told) {
                        result.importers.append(ImporterPair{
                            file: cloneBytes(allocator, files.moduleName(fid))?,
                            importer: cloneBytes(allocator, imp_buf.items)?,
                        })?;
                    }
                }
            }
            bi += 1;
        }
        if (is_any_taken) {
            let new_pct = by_imports.findFilesThatProductComesTo(is_of_product_for_sure.items)?;
            product_comes_to.clearRetainingCapacity();
            product_comes_to.appendSlice(new_pct.items)?;
            new_pct.deinit();
            let new_helpers = by_imports.findFilesThatTestsAloneComeTo(is_of_product_for_sure.items)?;
            helpers.clearRetainingCapacity();
            helpers.appendSlice(new_helpers.items)?;
            new_helpers.deinit();
        }
    }

    let is_behind_helper = std.array_list.Managed(bool).init(allocator);
    defer is_behind_helper.deinit();
    is_behind_helper.appendNTimes(false, count)?;
    for (f of helpers.items) {
        let behind = false;
        for (r of by_imports.referrers.items[f].items) {
            if (!by_imports.is_of_tests.items[r] && files.modules[r].has_parsed_source &&
                (is_behind_helper.items[r] || !files.modules[r].only_hands_names_on))
            {
                behind = true;
                break;
            }
        }
        is_behind_helper.items[f] = behind;
    }
    let behind_helpers: usize = 0;
    for (f of helpers.items) {
        if (!is_behind_helper.items[f] || asksForWhatTestsAreGiven(files, f)) {
            if (is_behind_helper.items[f]) behind_helpers += 1;
            by_imports.is_of_tests.items[f] = true;
        }
    }

    let own = std.array_list.Managed(FileId).init(allocator);
    defer own.deinit();
    for (f of files.compiled_files) {
        if (f < count && !by_imports.is_of_tests.items[f] && !by_imports.is_in_package.items[f] && product_comes_to.items[f]) {
            own.append(f)?;
        }
    }
    let is_of_product = findFilesLoadedFrom(allocator, files, own.items, by_imports.is_of_tests.items)?;
    defer is_of_product.deinit();

    let first_pkg = std.array_list.Managed(FileId).init(allocator);
    defer first_pkg.deinit();
    for (f of files.compiled_files) {
        if (f >= count) continue;
        if (by_imports.is_in_package.items[f]) {
            if (by_imports.manifests.containsPackage(nameOfPackage(packageOf(files.moduleName(f))))) first_pkg.append(f)?;
        } else if (!is_of_tests_by_itself.items[f]) {
            first_pkg.append(f)?;
        }
    }
    let reached = findFilesLoadedFrom(allocator, files, first_pkg.items, is_of_tests_by_itself.items)?;
    defer reached.deinit();

    let pkgs_of_product = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    defer {
        for (*p of pkgs_of_product.items) p.deinit();
        pkgs_of_product.deinit();
    }
    idx = 0;
    while (idx < count) : (idx += 1) {
        if (reached.items[idx]) {
            * = insertUniqueBytes(allocator, *pkgs_of_product, packageOf(files.moduleName(@intCast(idx))))?;
        }
    }

    result.whose.appendNTimes(.OfNeither, count)?;
    result.rejects_uncompiled_code.appendNTimes(false, count)?;
    let count_tests: usize = 0;
    let count_product: usize = 0;
    let count_neither: usize = 0;
    for (f of files.compiled_files) {
        if (f >= count) continue;
        const side: WhoseFile = if (by_imports.is_of_tests.items[f]) .OfTests
            else if (is_of_product.items[f]) .OfProduct
            else .OfNeither;
        result.whose.items[f] = side;
        if (side == .OfTests) count_tests += 1
        else if (side == .OfProduct) count_product += 1
        else count_neither += 1;
        const loads_for_tests_alone = by_imports.is_in_package.items[f] &&
            !containsStringSlice(pkgs_of_product.items, packageOf(files.moduleName(f))) &&
            files.modules[f].loads_what_it_is_told;
        result.rejects_uncompiled_code.items[f] = !by_imports.is_of_tests.items[f] && !loads_for_tests_alone;
    }
    report.sayWhoseFiles(allocator, count_tests, behind_helpers, count_product, count_neither);
    return move result;
}

// --- Self-verification helpers corresponding to #[cfg(test)] mod tests ---

pub fn verifyAnExtensionIsOneOfEight(): bool {
    const cases: [10][2][]const u8 = [
        [ "a.ts", "a" ], [ "a.tsx", "a" ], [ "a.mjs", "a" ], [ "a.cts", "a" ], [ ".js", "" ],
        [ "a.json", "a.json" ], [ "a.d", "a.d" ], [ "ts", "ts" ], [ "", "" ], [ "a.test.js", "a.test" ],
    ];
    for (c of cases) { if (!std.mem.eql(u8, texts_mod.withoutExtension(c[0]), c[1])) return false; }
    return true;
}

fn spellsCheck(written: []const u8, file: []const u8): bool {
    if (std.mem.eql(u8, written, file)) return true;
    const stem = texts_mod.withoutExtension(file);
    if (std.mem.eql(u8, written, stem)) return true;
    if (std.mem.eql(u8, texts_mod.withoutExtension(written), stem)) {
        const ends: [4][]const u8 = [ ".js", ".jsx", ".mjs", ".cjs" ];
        for (e of ends) { if (std.mem.endsWith(u8, written, e)) return true; }
    }
    return std.mem.endsWith(u8, stem, "/index") && std.mem.eql(u8, stem[0 .. stem.len - 6], written);
}

pub fn verifySpellingsAreThePathsThatSpellTheFile(allocator: std.mem.Allocator): bool! {
    const stems: [4][]const u8 = [ "/a/b", "/a/b/index", "/a/c", "/a/b.d" ];
    const ends: [8][]const u8 = [ "", ".ts", ".tsx", ".js", ".jsx", ".mjs", ".cjs", ".json" ];
    let paths = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    defer {
        for (*p of paths.items) p.deinit();
        paths.deinit();
    }
    for (st of stems) {
        for (en of ends) {
            let p = std.array_list.Managed(u8).init(allocator);
            p.appendSlice(st)?;
            p.appendSlice(en)?;
            paths.append(move p)?;
        }
    }
    for (f of paths.items) {
        let spellings = listSpellings(allocator, f.items)?;
        defer {
            for (*s of spellings.items) s.deinit();
            spellings.deinit();
        }
        for (w of paths.items) {
            const listed = containsStringSlice(spellings.items, w.items);
            if (listed != spellsCheck(w.items, f.items)) return false;
        }
    }
    return true;
}

pub fn verifyTextWritesLastWords(allocator: std.mem.Allocator): bool! {
    let words = LastWords.init(allocator);
    * = words.getOrInsert("one")?;
    * = words.getOrInsert("two")?;
    * = words.getOrInsert("three")?;
    const text = "import \"./deep/one.js\"; require('../two'); `three.txt`; 'threethree.js'";
    let w1 = findLastWordsWritten(allocator, text, words)?;
    if (w1.numbers.items.len != 2 || w1.numbers.items[0] != 0 || w1.numbers.items[1] != 1) return false;
    * = words.getOrInsert("threethree")?;
    let w2 = findLastWordsWritten(allocator, text, words)?;
    return w2.numbers.items.len == 3 && w2.numbers.items[0] == 0 && w2.numbers.items[1] == 1 && w2.numbers.items[2] == 3;
}

pub fn verifyIndexFileLevels(allocator: std.mem.Allocator): bool! {
    const words = LastWords.init(allocator);
    let r1 = findLastWordsWritten(allocator, "import \"./index\";", words)?;
    if (r1.levels_of_index_files.items.len != 1 || r1.levels_of_index_files.items[0] != 0) return false;
    let r2 = findLastWordsWritten(allocator, "require('../index.js')", words)?;
    if (r2.levels_of_index_files.items.len != 1 || r2.levels_of_index_files.items[0] != 1) return false;
    let r3 = findLastWordsWritten(allocator, "import(`../../index.mjs`)", words)?;
    if (r3.levels_of_index_files.items.len != 1 || r3.levels_of_index_files.items[0] != 2) return false;
    let r4 = findLastWordsWritten(allocator, "import \"../lib/index\";", words)?;
    if (r4.levels_of_index_files.items.len != 0) return false;
    let r5 = findLastWordsWritten(allocator, "import \"index\"; list.index; \"./indexes\"", words)?;
    return r5.levels_of_index_files.items.len == 0;
}

pub fn verifyImportersOutsideRunFixture(allocator: std.mem.Allocator): bool! {
    const in_mem: [5]InMemoryFile = [
        InMemoryFile{ path: "/made-up/other/both.ts", content: "import \"./first\";\nimport \"./upper\";\n" },
        InMemoryFile{ path: "/made-up/other/first.ts", content: "import \"../support/left\";\n" },
        InMemoryFile{ path: "/made-up/other/lower.ts", content: "import \"../support/right\";\n" },
        InMemoryFile{ path: "/made-up/other/root.ts", content: "import \"../support/left\";\n" },
        InMemoryFile{ path: "/made-up/other/upper.ts", content: "import \"./lower\";\n" },
    ];
    const empty_paths: [0][]const u8 = undefined;
    const empty_ways: [0]std.array_list.Managed(u8) = undefined;
    const disk = CodeOnDisk{
        root: "/made-up",
        in_memory_files: in_mem[0..5],
        compiled_paths: empty_paths[0..0],
        ways_into_project: empty_ways[0..0],
    };
    const asked: [2][]const u8 = [ "/made-up/support/left.ts", "/made-up/support/right.ts" ];
    let res = findImportersOutsideRunSingleBatch(allocator, disk, asked[0..2])?;
    return res.importers.items.len == 2 && res.importers.items[0] != null && res.importers.items[1] != null;
}

pub fn verifyReadWhatFileWritesSamples(allocator: std.mem.Allocator): bool! {
    const samples: [12][]const u8 = [
        "import { test } from \"bun:test\";\nimport \"./first\";\ntest(\"one\", () => {});\n",
        "import \"./second\";\nexport function outer(x: number) { return x; }\n",
        "test(\"three\", () => {});\nrequire(\"./third\");\n",
        "const test = 1;\nexport { test };\nexport * from \"./fourth\";\n",
        "const start = \"./fi\";\nexport const fifth = require(start + \"fth\");\n",
        "export const name = \"../up/sixth\";\n",
        "describe(\"seven\", () => {});\n",
        "import { vi } from \"vitest\";\nexport const eighth = vi;\n",
        "let expect;\nexpect = 1;\nexport const ninth = () => import(\"./ninth\");\n",
        "export const of_v = 4, await_ = 2;\n",
        "export const bun_k = \"bun:test\", first = \"./first\";\n",
        "export function helper() { return expect; }\n",
    ];
    const expected: [12]bool = [ true, false, true, false, false, false, true, true, false, false, true, true ];
    let idx: usize = 0;
    for (s of samples) {
        let w = readWhatFileWrites(allocator, "/made-up/other/file.ts", s)?;
        if (w.takes_from_test_runner != expected[idx]) return false;
        idx += 1;
    }
    return true;
}
