// Source: bun-v1.5.0 src/sema/driver/incremental/ahead.rs | Eco: standalone
//! Infers imported declaration types ahead of time on idle worker threads.

pub type Name = u32;
pub type FileId = u32;
pub type Sym = u32;
pub const EVERYTHING: Name = 0;
pub const STAR: Name = 1;
pub const IS_CHECKED: u32 = 1;
pub const SYM_NONE: Sym = 0xFFFF_FFFF;

pub struct Part { file: u32 = 0, part: u32 = 0 }
pub struct Edge { specifier: Name = 0, target: u32 = 0 }
pub struct ImportEntry { part: u32 = 0, specifier: Name = 0, name: Name = 0 }
pub struct ExportEntry { name: Name = 0, part: u32 = 0 }
pub struct UseEntry { src: u32 = 0, dst: u32 = 0 }
pub struct InferredEntry { part: u32 = 0, name: Name = 0 }
pub struct FoundDecl { height: u32 = 0, file: u32 = 0, name: Name = 0 }
struct PartHeight { key: u64 = 0, height: u32 = 0 }
struct PendingItem { part: Part = Part{}, deps_start: u32 = 0, deps_len: u32 = 0, has_deps: bool = false }
pub struct Surface {
    imports: []const ImportEntry = [], exports: []const ExportEntry = [],
    uses: []const UseEntry = [], inferred: []const InferredEntry = [],
}
pub struct FileNode {
    flags: u32 = 0, edges: []const Edge = [], surface: Surface = Surface{},
    fn has(flag: u32): bool { return (_.flags & flag) != 0; }
}

pub struct OwnedBuf<T> {
    ptr: ([*]T)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const T {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn push(*_, item: T) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe {
                const mem = std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
                if (_.len_val > 0) { if (old := _.ptr) { std.mem.copyForwards(T, mem[0.._.len_val], old[0.._.len_val]); std.heap.c_allocator.free(old[0.._.cap_val]); } }
                _.ptr = mem.ptr; _.cap_val = nc;
            }
        }
        if (p := _.ptr) { let s = unsafe { p[0.._.cap_val] }; s[_.len_val] = item; }
        _.len_val += 1;
    }
    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        if (p := _.ptr) return unsafe { p[_.len_val] };
        return null;
    }
    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub type SymList = OwnedBuf<Sym>;
pub const IsTooLateFn = *const fn (*const void!) bool;
pub const LookupSymFn = *const fn (*const void!, FileId, Name) Sym;

fn partKey(p: Part): u64 { return ((p.file as u64) << 32) | (p.part as u64); }
fn findHeight(table: []const PartHeight, key: u64): u32? {
    for (e of table) { if (e.key == key) return e.height; }
    return null;
}
fn setHeight(heights: *OwnedBuf<PartHeight>, key: u64, h: u32) {
    if (heights.len_val > 0) {
        if (p := heights.ptr) {
            let items = unsafe { p[0..heights.len_val] };
            let i: usize = 0;
            while (i < items.len) : (i += 1) { if (items[i].key == key) { items[i].height = h; return; } }
        }
    }
    heights.push(PartHeight{ key: key, height: h });
}
fn addImported(files: []const FileNode, root: u32, imp: ImportEntry, out: *OwnedBuf<Part>) {
    let pending = OwnedBuf<u32>{};
    let with_stars = OwnedBuf<u32>{};
    for (e of files[root].edges) { if (e.specifier == imp.specifier && files[e.target].has(IS_CHECKED)) pending.push(e.target); }
    while (f := pending.pop()) {
        const surf = files[f].surface;
        let matched = false;
        for (ex of surf.exports) {
            if (imp.name == EVERYTHING || imp.name == STAR || ex.name == imp.name) { out.push(Part{ file: f, part: ex.part }); matched = true; }
        }
        if (matched) return;
        let has_star = false;
        for (ex of surf.exports) { if (ex.name == STAR) { has_star = true; break; } }
        let seen = false;
        for (x of with_stars.slice()) { if (x == f) { seen = true; break; } }
        if (has_star && !seen) {
            with_stars.push(f);
            for (si of surf.imports) {
                if (si.name != STAR) continue;
                for (e of files[f].edges) { if (e.specifier == si.specifier && files[e.target].has(IS_CHECKED)) pending.push(e.target); }
            }
        }
    }
}
fn lessFound(_: void, a: FoundDecl, b: FoundDecl): bool {
    if (a.height != b.height) return a.height < b.height;
    return if (a.file != b.file) a.file < b.file else a.name < b.name;
}

/// Declarations with inferred types reachable from affected files, ordered bottom-up.
pub fn declarationsToInfer(
    files: []const FileNode, is_affected: []const bool, index_of: []const u32,
    ctx: *const void!, is_too_late: IsTooLateFn, lookup_sym: LookupSymFn,
): SymList? {
    let heights = OwnedBuf<PartHeight>{}; let found = OwnedBuf<FoundDecl>{};
    let pending = OwnedBuf<PendingItem>{}; let deps_pool = OwnedBuf<Part>{}; let imported = OwnedBuf<Part>{};
    let root: u32 = 0;
    while (root < files.len) : (root += 1) {
        if (!is_affected[root]) continue;
        imported.len_val = 0;
        for (imp of files[root].surface.imports) addImported(files, root, imp, *imported);
        for (p of imported.slice()) pending.push(PendingItem{ part: p });
        while (item := pending.pop()) {
            if (is_too_late(ctx)) return null;
            if (item.has_deps) {
                let below: u32 = 0;
                for (u of deps_pool.slice()[item.deps_start..(item.deps_start + item.deps_len)]) {
                    if (h := findHeight(heights.slice(), partKey(u))) { if (h > below) below = h; }
                }
                let has_inf = false;
                for (inf of files[item.part.file].surface.inferred) { if (inf.part == item.part.part) { has_inf = true; break; } }
                const height = below + (if (has_inf) @as(u32, 1) else @as(u32, 0));
                for (inf of files[item.part.file].surface.inferred) {
                    if (inf.part == item.part.part) found.push(FoundDecl{ height: height, file: item.part.file, name: inf.name });
                }
                setHeight(*heights, partKey(item.part), height);
            } else if (!is_affected[item.part.file] && findHeight(heights.slice(), partKey(item.part)) == null) {
                setHeight(*heights, partKey(item.part), 0);
                const start: u32 = @intCast(deps_pool.len_val);
                const surf = files[item.part.file].surface;
                for (u of surf.uses) { if (u.src == item.part.part) deps_pool.push(Part{ file: item.part.file, part: u.dst }); }
                for (imp of surf.imports) { if (imp.part == item.part.part) addImported(files, item.part.file, imp, *deps_pool); }
                const dlen: u32 = @intCast(deps_pool.len_val - start);
                pending.push(PendingItem{ part: item.part, deps_start: start, deps_len: dlen, has_deps: true });
                for (u of deps_pool.slice()[start..(start + dlen)]) pending.push(PendingItem{ part: u });
            }
        }
    }
    if (found.len_val > 1) { if (fp := found.ptr) { const ec: void = undefined; unsafe { std.mem.sort(FoundDecl, fp[0..found.len_val], ec, lessFound); } } }
    let syms = SymList{};
    for (f of found.slice()) {
        let idx: usize = 0;
        while (idx < index_of.len) : (idx += 1) {
            if (index_of[idx] == f.file) {
                const sym = lookup_sym(ctx, @intCast(idx), f.name);
                if (sym != SYM_NONE) syms.push(sym);
                break;
            }
        }
    }
    return move syms;
}
