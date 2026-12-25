// Source: bun-v1.5.0 src/sema/program/code_order.rs | Eco: standalone
//! Registration, ordering, renumbering, and prefetch seeding for code files in a program.

pub type FileId = u32;
pub type Atom = u32;
pub type PackageId = u32;
pub type HostLoader = u32;
pub const DEFAULT_LOADER: HostLoader = 0;

pub enum FileRole: u8 { Checked, Inferred, TypesOnly }
pub enum CaseSensitivity: u8 { Sensitive, Insensitive }
pub enum ResolutionMode: u8 { None, Import, Require }
pub enum DepthStep: u8 { Level, Deeper, Package }

pub struct LoadKey { path: string, loader: HostLoader = DEFAULT_LOADER }
pub struct FilePath { text: string }
pub struct JsdImport { spec: Atom, mode: ResolutionMode, target: FileId }
pub struct PredictedFile { path: string, is_lib: bool }
pub struct ImportEdge { spec: Atom, mode: ResolutionMode, target: FileId }
pub struct SubTask { file: FileId, step: DepthStep, package: PackageId? }
pub struct QueuedTask { task: SubTask, package_depth: u32 }
pub struct UnreadFile { path: string, is_lib: bool }
pub struct Module { path: FilePath = FilePath{ text: "" }, imports: []ImportEdge = [], edges: []FileId = [] }
pub struct Loaded { module: Module = Module{}, imports: []const Resolution = [] }
pub struct LoadedCode { is_in_types_program: bool = false }
pub struct AnsweredPair { loaded: Loaded, code: LoadedCode }

pub struct Resolution {
    spec: Atom, mode: ResolutionMode, path: string,
    should_add_file: bool, is_importable: bool, unsupported_extension: u8?,
    increases_depth: bool, package_id: PackageId?,
}

pub struct FoundFile {
    path: FilePath, is_lib: bool = false, package: PackageId? = null,
    first: FileId = 0, is_read: bool = false, is_loaded: bool = false, named: FileId? = null,
}

pub struct GrowList<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,

    fn asSlice(): []const T {
        if (_.len == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return [];
    }

    fn asMutSlice(*_): []T {
        if (_.len == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return [];
    }

    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const next_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const buf = unsafe { std.heap.page_allocator.alloc(T, next_cap) catch unreachable };
            if (_.len > 0) {
                if (old := _.ptr) { unsafe { @memcpy(buf[0.._.len], old[0.._.len]); std.heap.page_allocator.free(old[0.._.cap]); } }
            }
            _.ptr = buf.ptr; _.cap = next_cap;
        }
        if (_.ptr != null) { let p = _.ptr.?; unsafe { p[_.len] = item; } _.len += 1; }
    }

    fn clear(*_) { _.len = 0; }

    ~init() {
        if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub struct Arena {
    allocator: std.mem.Allocator,
    fn copyBytes(*_, src: string): string { return if (src.len == 0) "" else unsafe { _.allocator.dupe(u8, src) catch unreachable }; }
    fn copySlice<T>(*_, src: []const T): []T { return if (src.len == 0) [] else unsafe { _.allocator.dupe(T, src) catch unreachable }; }
}

pub struct Found {
    files: GrowList<FoundFile> = GrowList<FoundFile>{},
    fn packageOfTask(target: FileId, pkg: PackageId?): PackageId? {
        if (pkg != null) return pkg;
        const fs = _.files.asSlice();
        return if (target < fs.len) fs[target].package else null;
    }
}

pub struct RootTables {
    modules: GrowList<Module?> = GrowList<Module?>{}, depths: GrowList<u32> = GrowList<u32>{},
    found: Found = Found{}, queued: GrowList<QueuedTask> = GrowList<QueuedTask>{}, root_tasks: GrowList<FileId?> = GrowList<FileId?>{},
}

pub struct CodeEntry {
    key: LoadKey, role: FileRole = .Checked, file: FileId? = null, package_depth: u32 = 0,
    loaded: Loaded? = null, code: LoadedCode? = null,
    jsdoc_imports: GrowList<JsdImport> = GrowList<JsdImport>{}, predicted_type_files: GrowList<PredictedFile> = GrowList<PredictedFile>{},

    fn hasCode(): bool { return switch (_.role) { .Checked, .Inferred => true, .TypesOnly => false }; }
    fn isTypesRoot(): bool { return switch (_.role) { .Checked, .TypesOnly => true, .Inferred => false }; }
}

pub struct CodeLoadContext {
    fn answerTypesQuestionInTypesProgram(arena: *Arena, key: LoadKey, move loaded: Loaded, move code: LoadedCode): AnsweredPair {
        * = arena; * = key;
        let next_code = move code; next_code.is_in_types_program = true;
        return AnsweredPair{ loaded: move loaded, code: move next_code };
    }
}

fn pathEqual(a: string, b: string, sensitivity: CaseSensitivity): bool {
    if (a.len != b.len) return false;
    if (sensitivity == .Sensitive) return std.mem.eql(u8, a, b);
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (std.ascii.toLower(a[i]) != std.ascii.toLower(b[i])) return false; }
    return true;
}

fn containsPath(list: []const string, path: string, sensitivity: CaseSensitivity): bool {
    for (p of list) { if (pathEqual(p, path, sensitivity)) return true; }
    return false;
}

pub struct Prefetch {
    seen_paths: GrowList<string> = GrowList<string>{}, unread: GrowList<UnreadFile?> = GrowList<UnreadFile?>{},
    unread_count: usize = 0, expects_seeds: bool = false, notified_reads: usize = 0,

    fn skipCodeFiles(*_, sensitivity: CaseSensitivity, registered: []const string, code_paths: []const string) {
        for (path of code_paths) {
            let found_idx: usize? = null;
            const seen = _.seen_paths.asSlice();
            let i: usize = 0;
            while (i < seen.len) : (i += 1) { if (std.mem.eql(u8, seen[i], path)) { found_idx = i; break; } }
            if (idx := found_idx) {
                let slots = _.unread.asMutSlice();
                if (idx < slots.len && slots[idx] != null) { slots[idx] = null; if (_.unread_count > 0) _.unread_count -= 1; }
            } else { _.seen_paths.push(path); _.unread.push(null); }
        }
        if (sensitivity == .Insensitive) {
            let slots = _.unread.asMutSlice();
            let i: usize = 0;
            while (i < slots.len) : (i += 1) {
                if (u := slots[i]) {
                    if (containsPath(registered, u.path, .Insensitive)) { slots[i] = null; if (_.unread_count > 0) _.unread_count -= 1; }
                }
            }
        }
    }

    fn addSeed(*_, path: string, is_lib: bool) {
        for (p of _.seen_paths.asSlice()) { if (std.mem.eql(u8, p, path)) return; }
        const before = _.unread.len;
        _.seen_paths.push(path); _.unread.push(UnreadFile{ path: path, is_lib: is_lib }); _.unread_count += 1;
        if (_.unread.len > before && _.expects_seeds) _.notified_reads += 1;
    }
}

pub struct CodeFiles {
    case_sensitivity: CaseSensitivity = .Sensitive,
    entries: GrowList<CodeEntry> = GrowList<CodeEntry>{},
    entry_of_file: GrowList<u32?> = GrowList<u32?>{},
    is_in_types_program: GrowList<bool> = GrowList<bool>{},

    fn addWithLoader(arena: *Arena, key: LoadKey, tables: *RootTables): FileId {
        const path = arena.copyBytes(key.path);
        const id: FileId = u32(tables.modules.len);
        tables.modules.push(null); tables.depths.push(std.math.maxInt(u32));
        tables.found.files.push(FoundFile{ path: FilePath{ text: path }, first: id, is_read: true, named: id });
        return id;
    }

    fn register(*_, arena: *Arena, ahead: *Prefetch, tables: *RootTables) {
        let index: usize = 0;
        while (index < _.entries.len) : (index += 1) {
            const key = _.entries.asSlice()[index].key;
            const id = _.addWithLoader(arena, key, tables);
            let entries_mut = _.entries.asMutSlice();
            let entry = &entries_mut[index];
            let files_mut = tables.found.files.asMutSlice();
            let file: FileId = id;
            if (entry.hasCode()) { const first = files_mut[id].first; files_mut[first].named = first; file = first; }
            entry.file = file;
            if (entry.isTypesRoot()) {
                tables.queued.push(QueuedTask{ task: SubTask{ file: file, step: .Level, package: null }, package_depth: entry.package_depth });
                tables.root_tasks.push(file); continue;
            }
            if (ld := entry.loaded) {
                for (res of ld.imports) {
                    if (!res.should_add_file || !res.is_importable || res.unsupported_extension != null) continue;
                    const target = _.addWithLoader(arena, LoadKey{ path: res.path, loader: DEFAULT_LOADER }, tables);
                    entry.jsdoc_imports.push(JsdImport{ spec: res.spec, mode: res.mode, target: target });
                    const step: DepthStep = if (res.increases_depth) .Deeper else .Level;
                    const pkg = tables.found.packageOfTask(target, res.package_id);
                    tables.queued.push(QueuedTask{ task: SubTask{ file: target, step: step, package: pkg }, package_depth: entry.package_depth });
                    tables.root_tasks.push(target);
                }
            }
        }
        _.indexEntries(tables.modules.len);
        _.seedTypeFiles(ahead, &tables.found);
    }

    fn takeLoaded(*_, file: FileId): Loaded? {
        const index = _.entryOf(file) ?? return null;
        let entries = _.entries.asMutSlice();
        const res = entries[index].loaded; entries[index].loaded = null;
        return res;
    }

    fn takeLoadedIntoTypesProgram(*_, build: CodeLoadContext, arena: *Arena, file: FileId): Loaded? {
        const loaded = _.takeLoaded(file) ?? return null;
        const index = _.entryOf(file) ?? return loaded;
        let entries = _.entries.asMutSlice();
        if (entries[index].isTypesRoot()) return loaded;
        const code = entries[index].code ?? return loaded;
        entries[index].code = null;
        const pair = build.answerTypesQuestionInTypesProgram(arena, entries[index].key, move loaded, move code);
        entries[index].code = pair.code;
        return pair.loaded;
    }

    static fn hasLoaded(code_files: *const CodeFiles, file: FileId): bool {
        const index = code_files.entryOf(file) ?? return false;
        return code_files.entries.asSlice()[index].loaded != null;
    }

    fn installRemainingFiles(*_, arena: *Arena, modules: []Module?, depths: []u32, found: *const Found, seen: []bool) {
        const found_files = found.files.asSlice();
        let entries = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < entries.len) : (i += 1) {
            const file = entries[i].file ?? continue;
            if (ld := entries[i].loaded) {
                entries[i].loaded = null;
                let mod = ld.module; mod.path = found_files[file].path;
                let edge_buf = GrowList<FileId>{}; let imp_buf = GrowList<ImportEdge>{};
                for (it of entries[i].jsdoc_imports.asSlice()) {
                    imp_buf.push(ImportEdge{ spec: it.spec, mode: it.mode, target: it.target });
                    edge_buf.push(it.target);
                }
                mod.imports = arena.copySlice<ImportEdge>(imp_buf.asSlice());
                mod.edges = arena.copySlice<FileId>(edge_buf.asSlice());
                modules[file] = mod;
            }
            if (entries[i].hasCode()) seen[file] = true;
            const first_idx = found_files[file].first;
            if (entries[i].package_depth < depths[first_idx]) depths[first_idx] = entries[i].package_depth;
        }
        _.is_in_types_program.clear();
        for (f of found_files) _.is_in_types_program.push(found_files[f.first].is_loaded);
    }

    fn renumber(*_, renumbered: []const FileId?) {
        let entries = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < entries.len) : (i += 1) {
            if (f := entries[i].file) entries[i].file = if (f < renumbered.len) renumbered[f] else null;
        }
        let file_count: usize = 0;
        for (opt of renumbered) { if (f := opt) { const next = usize(f) + 1; if (next > file_count) file_count = next; } }
        let next_flags = GrowList<bool>{};
        let k: usize = 0;
        while (k < file_count) : (k += 1) next_flags.push(false);
        const old_flags = _.is_in_types_program.asSlice();
        let flags_mut = next_flags.asMutSlice();
        let idx: usize = 0;
        while (idx < renumbered.len && idx < old_flags.len) : (idx += 1) {
            if (new_id := renumbered[idx]) { if (old_flags[idx]) flags_mut[new_id] = true; }
        }
        _.is_in_types_program = move next_flags;
        _.indexEntries(file_count);
    }

    fn entryOf(file: FileId): usize? {
        const table = _.entry_of_file.asSlice();
        if (file >= table.len) return null;
        if (idx := table[file]) return usize(idx);
        return null;
    }

    fn indexEntries(*_, file_count: usize) {
        _.entry_of_file.clear();
        let k: usize = 0;
        while (k < file_count) : (k += 1) _.entry_of_file.push(null);
        let table = _.entry_of_file.asMutSlice();
        const entries = _.entries.asSlice();
        let index: usize = 0;
        while (index < entries.len) : (index += 1) {
            if (file := entries[index].file) { if (file < table.len && table[file] == null) table[file] = u32(index); }
        }
    }

    fn seedTypeFiles(ahead: *Prefetch, found: *const Found) {
        let registered = GrowList<string>{}; let code_paths = GrowList<string>{};
        const entries = _.entries.asSlice(); const found_files = found.files.asSlice();
        for (entry of entries) {
            if (file := entry.file) {
                if (entry.hasCode() && entry.key.loader == DEFAULT_LOADER) {
                    code_paths.push(entry.key.path);
                    if (_.case_sensitivity == .Insensitive && file < found_files.len) registered.push(found_files[file].path.text);
                }
            }
        }
        ahead.skipCodeFiles(_.case_sensitivity, registered.asSlice(), code_paths.asSlice());
        const reg_slice = registered.asSlice();
        for (entry of entries) {
            if (!entry.hasCode()) ahead.addSeed(entry.key.path, false);
            for (pred of entry.predicted_type_files.asSlice()) {
                if (!(_.case_sensitivity == .Insensitive && containsPath(reg_slice, pred.path, .Insensitive))) ahead.addSeed(pred.path, pred.is_lib);
            }
        }
    }
}
