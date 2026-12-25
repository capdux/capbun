// Source: bun-v1.5.0 src/aot/test_run_loads/changed_on_disk.rs | Eco: decouple

pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type FileId = u32;
pub const NODE_NONE: u32 = 0xFFFF_FFFF;

pub enum NodeDataKind: u8 { None = 0, Expr = 1, Stmt = 2 }
pub enum ImportSiteKind: u8 { Other = 0, Import = 1, ExportFrom = 2, ExportStar = 3, ImportEquals = 4, Call = 5 }
pub enum SpecifierKind: u8 { Unknown = 0, Constant = 1, Pattern = 2, OneOf = 3 }

pub struct NodeData { kind: NodeDataKind = .None, id: u32 = NODE_NONE }
pub struct ImportSpecifier { kind: SpecifierKind = .Unknown, atom_a: Atom = 0, atom_b: Atom = 0 }
pub struct ImportSite { kind: ImportSiteKind = .Other, specifier_node: ExprId = NODE_NONE, call_node: ExprId = NODE_NONE, stmt_node: StmtId = NODE_NONE, alternatives: []const ImportSpecifier = "" }
pub struct ChangedPathSite { operand: ExprId = NODE_NONE, starts_at_own_folder: bool = false, reaches_below: bool = false, alternatives: []const ImportSpecifier = "" }
pub struct SpelledQuery { text: Atom, at: u32 }

pub struct FileAnalysis {
    import_sites: []const ImportSite = "", paths_of_changed_files: []const ChangedPathSite = "", dead_exprs: []const bool = "",
    fn isDeadExpr(expr: ExprId): bool { return expr < _.dead_exprs.len && _.dead_exprs[expr]; }
}
pub struct HirView {
    expr_starts: []const u32 = "", stmt_starts: []const u32 = "",
    fn rangeStart(node: NodeData): u32 {
        return switch (node.kind) {
            .Expr => if (node.id < _.expr_starts.len) _.expr_starts[node.id] else 0,
            .Stmt => if (node.id < _.stmt_starts.len) _.stmt_starts[node.id] else 0,
            .None => 0,
        };
    }
}
pub struct AtomTable {
    entries: []const []const u8 = "",
    fn bytes(atom: Atom): []const u8 { return if (atom < _.entries.len) _.entries[atom] else ""; }
}
pub struct FinishedFile { hir: HirView = HirView{}, analysis: FileAnalysis = FileAnalysis{}, atoms: AtomTable = AtomTable{} }
pub struct ModuleEntry { file_name: []const u8 = "", analysis: FileAnalysis = FileAnalysis{} }
pub struct FilesView {
    atoms: AtomTable = AtomTable{}, modules: []const ModuleEntry = "", compiled_files: []const FileId = "",
    fn findByPath(path: []const u8): FileId? {
        let idx: usize = 0;
        for (m of _.modules) { if (std.mem.eql(u8, m.file_name, path)) return @intCast(idx); idx += 1; }
        return null;
    }
    fn moduleName(file: FileId): []const u8 { return if (file < _.modules.len) _.modules[file].file_name else ""; }
}
pub struct FilesNamedWithQueries {
    spelled: std.array_list.Managed(SpelledQuery), unspelled_at: u32? = null,
    static fn init(allocator: std.mem.Allocator): FilesNamedWithQueries { return FilesNamedWithQueries{ spelled: std.array_list.Managed(SpelledQuery).init(allocator), unspelled_at: null }; }
    ~init() { _.spelled.deinit(); }
}
fn nodeOfSite(site: ImportSite): NodeData {
    if (site.specifier_node != NODE_NONE) return NodeData{ kind: .Expr, id: site.specifier_node };
    if (site.call_node != NODE_NONE) return NodeData{ kind: .Expr, id: site.call_node };
    return switch (site.kind) { .Import, .ExportFrom, .ExportStar, .ImportEquals => NodeData{ kind: .Stmt, id: site.stmt_node }, else => NodeData{} };
}
pub fn namesFileWithQuery(allocator: std.mem.Allocator, request: FinishedFile): FilesNamedWithQueries! {
    let found = FilesNamedWithQueries.init(allocator);
    for (site of request.analysis.import_sites) {
        if (site.call_node != NODE_NONE && request.analysis.isDeadExpr(site.call_node)) continue;
        for (alt of site.alternatives) {
            let has_text = false; let text_atom: Atom = 0;
            if (alt.kind == .Constant && std.mem.indexOfScalar(u8, request.atoms.bytes(alt.atom_a), '?') != null) { has_text = true; text_atom = alt.atom_a; }
            else if (alt.kind == .Pattern && std.mem.indexOfScalar(u8, request.atoms.bytes(alt.atom_a), '?') != null) { has_text = true; text_atom = alt.atom_a; }
            else if (alt.kind == .Pattern && std.mem.indexOfScalar(u8, request.atoms.bytes(alt.atom_b), '?') != null) { has_text = false; }
            else continue;
            const at = request.hir.rangeStart(nodeOfSite(site));
            if (has_text) found.spelled.append(SpelledQuery{ text: text_atom, at: at })?
            else if (prev := found.unspelled_at) found.unspelled_at = @min(prev, at)
            else found.unspelled_at = at;
        }
    }
    return move found;
}

pub fn parentDirectory(path: []const u8): []const u8 {
    if (slash := std.mem.lastIndexOfScalar(u8, path, '/')) return if (slash == 0) "/" else path[0..slash];
    return ".";
}

pub fn joinNormalizedPath(allocator: std.mem.Allocator, folder: []const u8, rel: []const u8): std.array_list.Managed(u8)! {
    let parts = std.array_list.Managed([]const u8).init(allocator);
    defer parts.deinit();
    const is_abs = (rel.len > 0 && rel[0] == '/') || (folder.len > 0 && folder[0] == '/');
    if (rel.len == 0 || rel[0] != '/') {
        let it = std.mem.splitScalar(u8, folder, '/');
        while (seg := it.next()) {
            if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
            if (std.mem.eql(u8, seg, "..")) { if (parts.items.len > 0) * = parts.pop(); } else parts.append(seg)?;
        }
    }
    let it2 = std.mem.splitScalar(u8, rel, '/');
    while (seg := it2.next()) {
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) { if (parts.items.len > 0) * = parts.pop(); } else parts.append(seg)?;
    }
    let out = std.array_list.Managed(u8).init(allocator);
    if (is_abs) out.append('/')?;
    let idx: usize = 0;
    for (seg of parts.items) {
        if (idx > 0) out.append('/')?;
        out.appendSlice(seg)?;
        idx += 1;
    }
    if (out.items.len == 0) out.append('.')?;
    return move out;
}

pub struct SplitPathQuery {
    whole: std.array_list.Managed(u8),
    query: []const u8,
    ~init() { _.whole.deinit(); }
}

fn splitWholePathFromQuery(
    allocator: std.mem.Allocator,
    files: FilesView,
    importer: FileId,
    text_atom: Atom,
): (SplitPathQuery?)! {
    const text = files.atoms.bytes(text_atom);
    const qpos = std.mem.indexOfScalar(u8, text, '?') ?? return null;
    const path = text[0..qpos];
    const query = text[qpos..];
    const is_path_like = (path.len >= 1 && path[0] == '/') || std.mem.startsWith(u8, path, "./") || std.mem.startsWith(u8, path, "../");
    if (!is_path_like) return null;
    let whole = joinNormalizedPath(allocator, parentDirectory(files.moduleName(importer)), path)?;
    return SplitPathQuery{ whole: move whole, query: query };
}

fn tryWithEnd(allocator: std.mem.Allocator, files: FilesView, stem: []const u8, end: []const u8): (FileId?)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    defer buf.deinit();
    buf.appendSlice(stem)?;
    buf.appendSlice(end)?;
    return files.findByPath(buf.items);
}

pub fn findFileInFrontOfQuery(allocator: std.mem.Allocator, files: FilesView, importer: FileId, text_atom: Atom): (FileId?)! {
    const split_opt = splitWholePathFromQuery(allocator, files, importer, text_atom)?;
    const split = split_opt ?? return null;
    if (f := files.findByPath(split.whole.items)) return f;
    if (std.mem.endsWith(u8, split.whole.items, ".js")) {
        const stem = split.whole.items[0 .. split.whole.items.len - 3];
        const ends: [3][]const u8 = [ ".ts", ".tsx", ".jsx" ];
        for (e of ends) { if (f := tryWithEnd(allocator, files, stem, e)?) return f; }
        return null;
    }
    if (std.mem.endsWith(u8, split.whole.items, ".jsx")) return tryWithEnd(allocator, files, split.whole.items[0 .. split.whole.items.len - 4], ".tsx");
    if (std.mem.endsWith(u8, split.whole.items, ".mjs")) return tryWithEnd(allocator, files, split.whole.items[0 .. split.whole.items.len - 4], ".mts");
    if (std.mem.endsWith(u8, split.whole.items, ".cjs")) return tryWithEnd(allocator, files, split.whole.items[0 .. split.whole.items.len - 4], ".cts");
    const all_ends: [8][]const u8 = [ ".ts", ".tsx", ".mts", ".cts", ".js", ".jsx", ".mjs", ".cjs" ];
    for (e of all_ends) { if (f := tryWithEnd(allocator, files, split.whole.items, e)?) return f; }
    let idx_stem = std.array_list.Managed(u8).init(allocator);
    defer idx_stem.deinit();
    idx_stem.appendSlice(split.whole.items)?; idx_stem.appendSlice("/index")?;
    for (e of all_ends) { if (f := tryWithEnd(allocator, files, idx_stem.items, e)?) return f; }
    return null;
}

pub fn addPathsWithQuery(allocator: std.mem.Allocator, files: FilesView, importer: FileId, text_atom: Atom, paths: *std.array_list.Managed(std.array_list.Managed(u8)))! {
    const split_opt = splitWholePathFromQuery(allocator, files, importer, text_atom)?;
    const split = split_opt ?? return;
    if (f := findFileInFrontOfQuery(allocator, files, importer, text_atom)?) {
        let joined = std.array_list.Managed(u8).init(allocator);
        joined.appendSlice(files.moduleName(f))?; joined.appendSlice(split.query)?;
        paths.append(move joined)?;
    }
    let direct = std.array_list.Managed(u8).init(allocator);
    direct.appendSlice(split.whole.items)?; direct.appendSlice(split.query)?;
    paths.append(move direct)?;
}

pub struct ChangedPaths { start: std.array_list.Managed(u8), end: std.array_list.Managed(u8), ~init() { _.start.deinit(); _.end.deinit(); } }
fn changedPathsLessThan(_: void, a: ChangedPaths, b: ChangedPaths): bool {
    const ord = std.mem.order(u8, a.start.items, b.start.items);
    return if (ord != .eq) ord == .lt else std.mem.order(u8, a.end.items, b.end.items) == .lt;
}

pub fn writeWholeStart(allocator: std.mem.Allocator, folder: []const u8, start: []const u8): std.array_list.Managed(u8)! {
    let head: []const u8 = "."; let name: []const u8 = start;
    if (slash := std.mem.lastIndexOfScalar(u8, start, '/')) { head = start[0..@max(slash, 1)]; name = start[slash + 1 ..]; }
    let whole = joinNormalizedPath(allocator, folder, head)?;
    if (!std.mem.endsWith(u8, whole.items, "/")) whole.append('/')?;
    whole.appendSlice(name)?;
    return move whole;
}

pub struct NamedFile { name: []const u8, file: FileId }
fn namedFileLessThan(_: void, a: NamedFile, b: NamedFile): bool {
    const ord = std.mem.order(u8, a.name, b.name);
    return if (ord != .eq) ord == .lt else a.file < b.file;
}
fn fileIdLessThan(_: void, a: FileId, b: FileId): bool { return a < b; }

fn partitionByName(names: []const NamedFile, prefix: []const u8): usize {
    let lo: usize = 0; let hi: usize = names.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (std.mem.order(u8, names[mid].name, prefix) == .lt) lo = mid + 1 else hi = mid;
    }
    return lo;
}

pub struct ChangedOnDisk {
    allocator: std.mem.Allocator,
    whole_paths: std.array_list.Managed(std.array_list.Managed(u8)),
    paths_in_part: std.array_list.Managed(ChangedPaths),
    static fn init(allocator: std.mem.Allocator): ChangedOnDisk {
        return ChangedOnDisk{
            allocator: allocator,
            whole_paths: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            paths_in_part: std.array_list.Managed(ChangedPaths).init(allocator),
        };
    }
    ~init() {
        for (*p of _.whole_paths.items) p.deinit();
        _.whole_paths.deinit();
        for (*cp of _.paths_in_part.items) cp.~init();
        _.paths_in_part.deinit();
    }

    fn lookAtChangedPaths(*_, files: FilesView, working_directory: []const u8, file: FileId)! {
        if (file >= files.modules.len) return;
        const analysis = files.modules[file].analysis;
        for (changed of analysis.paths_of_changed_files) {
            if (analysis.isDeadExpr(changed.operand)) continue;
            const folder = if (changed.starts_at_own_folder) parentDirectory(files.moduleName(file)) else working_directory;
            for (alt of changed.alternatives) {
                if (alt.kind == .Constant) {
                    const text = files.atoms.bytes(alt.atom_a);
                    if (text.len == 0) continue;
                    let whole = joinNormalizedPath(_.allocator, folder, text)?;
                    if (changed.reaches_below) {
                        let start = std.array_list.Managed(u8).init(_.allocator);
                        start.appendSlice(whole.items)?;
                        if (!std.mem.endsWith(u8, start.items, "/")) start.append('/')?;
                        let empty_end = std.array_list.Managed(u8).init(_.allocator);
                        _.paths_in_part.append(ChangedPaths{ start: move start, end: move empty_end })?;
                    }
                    _.whole_paths.append(move whole)?;
                } else if (alt.kind == .Pattern) {
                    let start = writeWholeStart(_.allocator, folder, files.atoms.bytes(alt.atom_a))?;
                    let end = std.array_list.Managed(u8).init(_.allocator);
                    if (!changed.reaches_below) end.appendSlice(files.atoms.bytes(alt.atom_b))?;
                    _.paths_in_part.append(ChangedPaths{ start: move start, end: move end })?;
                }
            }
        }
    }

    fn findFiles(*_, files: FilesView): std.array_list.Managed(FileId)! {
        let at_paths = std.array_list.Managed(FileId).init(_.allocator);
        defer at_paths.deinit();
        for (p of _.whole_paths.items) { if (f := files.findByPath(p.items)) at_paths.append(f)?; }
        if (at_paths.items.len == 0 && _.paths_in_part.items.len == 0) return std.array_list.Managed(FileId).init(_.allocator);
        std.mem.sort(ChangedPaths, _.paths_in_part.items, {}, changedPathsLessThan);
        let names = std.array_list.Managed(NamedFile).init(_.allocator);
        defer names.deinit();
        for (f of files.compiled_files) names.append(NamedFile{ name: files.moduleName(f), file: f })?;
        std.mem.sort(NamedFile, names.items, {}, namedFileLessThan);
        let found = std.array_list.Managed(FileId).init(_.allocator);
        for (f of at_paths.items) {
            const p = files.moduleName(f);
            let idx = partitionByName(names.items, p);
            while (idx < names.items.len && std.mem.eql(u8, names.items[idx].name, p)) : (idx += 1) found.append(names.items[idx].file)?;
        }
        for (cp of _.paths_in_part.items) {
            let idx = partitionByName(names.items, cp.start.items);
            while (idx < names.items.len && std.mem.startsWith(u8, names.items[idx].name, cp.start.items)) : (idx += 1) {
                const nm = names.items[idx].name;
                if (nm.len >= cp.start.items.len + cp.end.items.len && std.mem.endsWith(u8, nm, cp.end.items)) found.append(names.items[idx].file)?;
            }
        }
        std.mem.sort(FileId, found.items, {}, fileIdLessThan);
        if (found.items.len > 1) {
            let w: usize = 1; let r: usize = 1;
            while (r < found.items.len) : (r += 1) { if (found.items[r] != found.items[w - 1]) { found.items[w] = found.items[r]; w += 1; } }
            found.items.len = w;
        }
        return move found;
    }
}
