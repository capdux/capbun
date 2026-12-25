// Source: bun-v1.5.0 src/sema/driver/incremental/affected.rs | Eco: standalone
//! Incremental invalidation: computes which files a change can affect and which files a check needs to inspect.

pub type Name = u64;

pub const NO_FILE: u32 = 0xFFFF_FFFF;
pub const NO_PART: u32 = 0xFFFF_FFFF;
pub const EVERYTHING: Name = 1;
pub const GLOBAL: Name = 2;
pub const STAR: Name = 3;
pub const MEMBERS: Name = 4;

pub const DECLARES_GLOBALS: u32 = 1 << 0;
pub const HAS_INCLUDE_PROBLEMS: u32 = 1 << 1;
pub const IS_CHECKED: u32 = 1 << 2;
pub const IS_PENDING: u32 = 1 << 3;
pub const SEARCHES_PROGRAM: u32 = 1 << 4;
pub const SHARES_ERRORS: u32 = 1 << 5;

pub enum Detail: u8 { Parts, Imports, Opaque }
pub struct Use { from_part: u32, to_part: u32 }
pub struct ImportItem { specifier: Name, name: Name, part: u32 }
pub struct ExportItem { name: Name, part: u32 }
pub struct Edge { specifier: Name, mode: u8, target: u32 }

pub struct Surface {
    detail: Detail = .Parts,
    frame: u64 = 0,
    names: u64 = 0,
    aliases: u64 = 0,
    parts: []const u64 = [],
    uses: []const Use = [],
    imports: []const ImportItem = [],
    calls: []const ImportItem = [],
    exports: []const ExportItem = [],
    exported_aliases: []const u32 = [],
    ignoring_this: []const Name = [],
}

pub struct FileFacts {
    format: u8 = 0,
    text_hash: u64 = 0,
    links: u64 = 0,
    reported_once: u32 = 0,
    first_importer: u32 = NO_FILE,
}

pub struct FileResults {
    encounters_len: usize = 0,
    related: []const u64 = [],
    has_diagnostics: bool = false,
}

pub struct File {
    path: string = "",
    flags: u32 = 0,
    facts: FileFacts = .{},
    results: FileResults = .{},
    edges: []const Edge = [],
    redirects: []const u32 = [],
    surface_data: Surface = .{},

    fn has(flag: u32): bool { return (_.flags & flag) != 0; }
    fn hasDiagnostics(): bool { return _.results.has_diagnostics; }
    fn surface(): Surface { return _.surface_data; }
}

pub struct Buf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    ~init() { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; return []; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; return []; }
    fn push(*_, val: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            let buf = (unsafe { std.heap.page_allocator.alloc(T, nc) }) catch return;
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) buf[i] = unsafe { old[i] };
                unsafe { std.heap.page_allocator.free(old[0.._.cap]); }
            }
            _.ptr = buf.ptr; _.cap = nc;
        }
        if (_.ptr != null) { let p = _.ptr.?; unsafe { p[_.len] = val; } _.len += 1; }
    }
    fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        if (p := _.ptr) return unsafe { p[_.len] };
        return null;
    }
    fn fill(*_, count: usize, val: T) { let i: usize = 0; while (i < count) : (i += 1) _.push(val); }
    fn extendSlice(*_, items: []const T) { for (it of items) _.push(it); }
}

pub fn hashOfU64(val: u64): u64 {
    let x = val ^ (val >> 30);
    x *%= 0xbf58_476d_1ce4_e5b9;
    x ^= x >> 27;
    x *%= 0x94d0_49bb_1331_11eb;
    return x ^ (x >> 31);
}

pub fn hashOfBytes(bytes: string): u64 {
    let h: u64 = 0xcbf2_9ce4_8422_2325;
    for (b of bytes) { h ^= b; h *%= 0x0100_0000_01b3; }
    return h;
}

fn useLessThan(_: void, a: Use, b: Use): bool { return if (a.from_part != b.from_part) a.from_part < b.from_part else a.to_part < b.to_part; }
fn nameLessThan(_: void, a: Name, b: Name): bool { return a < b; }
fn importPartLessThan(_: void, a: ImportItem, b: ImportItem): bool { return a.part < b.part; }

fn binarySearchName(list: []const Name, key: Name): bool {
    let lo: usize = 0;
    let hi: usize = list.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (list[mid] < key) lo = mid + 1 else if (list[mid] > key) hi = mid else return true;
    }
    return false;
}

fn containsU64(list: []const u64, key: u64): bool {
    for (v of list) { if (v == key) return true; }
    return false;
}

fn withKeyImports(list: []const ImportItem, key: Name): []const ImportItem {
    let lo: usize = 0; let hi: usize = list.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (list[m].specifier < key) lo = m + 1 else hi = m; }
    const s = lo; hi = list.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (list[m].specifier == key) lo = m + 1 else hi = m; }
    return list[s..lo];
}

fn withPartImports(list: []const ImportItem, part: u32): []const ImportItem {
    let lo: usize = 0; let hi: usize = list.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (list[m].part < part) lo = m + 1 else hi = m; }
    const s = lo; hi = list.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (list[m].part == part) lo = m + 1 else hi = m; }
    return list[s..lo];
}

fn withKeyExports(list: []const ExportItem, key: Name): []const ExportItem {
    let lo: usize = 0; let hi: usize = list.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (list[m].name < key) lo = m + 1 else hi = m; }
    const s = lo; hi = list.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (list[m].name == key) lo = m + 1 else hi = m; }
    return list[s..lo];
}

fn withKeyEdges(list: []const Edge, key: Name): []const Edge {
    let lo: usize = 0; let hi: usize = list.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (list[m].specifier < key) lo = m + 1 else hi = m; }
    const s = lo; hi = list.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (list[m].specifier == key) lo = m + 1 else hi = m; }
    return list[s..lo];
}

fn withFromUses(list: []const Use, from_part: u32): []const Use {
    let lo: usize = 0; let hi: usize = list.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (list[m].from_part < from_part) lo = m + 1 else hi = m; }
    const s = lo; hi = list.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (list[m].from_part == from_part) lo = m + 1 else hi = m; }
    return list[s..lo];
}

fn markReachable(users: []const Use, is_changed: []bool) {
    let stack: Buf<u32> = .{};
    let idx: usize = 0;
    while (idx < is_changed.len) : (idx += 1) { if (is_changed[idx]) stack.push(@intCast(idx)); }
    while (cur := stack.pop()) {
        for (u of withFromUses(users, cur)) {
            if (u.to_part < is_changed.len && !is_changed[u.to_part]) {
                is_changed[u.to_part] = true;
                stack.push(u.to_part);
            }
        }
    }
}

struct Change {
    is_total: bool = false,
    exports: Buf<Name> = .{},
    has_other_names: bool = false,
    ignoring_this: Buf<Name> = .{},

    fn clone(): Change {
        let out = Change{ is_total: _.is_total, has_other_names: _.has_other_names };
        out.exports.extendSlice(_.exports.slice());
        out.ignoring_this.extendSlice(_.ignoring_this.slice());
        return move out;
    }

    fn isEmpty(): bool {
        return !_.is_total && _.exports.len == 0 && !_.has_other_names && _.ignoring_this.len == 0;
    }

    fn eql(other: *const Change): bool {
        return _.is_total == other.is_total
            && _.has_other_names == other.has_other_names
            && std.mem.eql(Name, _.exports.slice(), other.exports.slice())
            && std.mem.eql(Name, _.ignoring_this.slice(), other.ignoring_this.slice());
    }

    fn reaches(imported: Name): bool {
        if (_.is_total) return true;
        if (imported == EVERYTHING || imported == STAR) return _.exports.len > 0;
        return binarySearchName(_.exports.slice(), imported);
    }
}

struct Reached {
    surface: Surface,
    users: Buf<Use> = .{},
    is_changed: Buf<bool> = .{},

    static fn init(file: *const File): Reached {
        const surf = file.surface();
        let out = Reached{ surface: surf };
        for (u of surf.uses) out.users.push(Use{ from_part: u.to_part, to_part: u.from_part });
        const empty_ctx: void = undefined;
        std.mem.sort(Use, out.users.sliceMut(), empty_ctx, useLessThan);
        out.is_changed.fill(surf.parts.len, false);
        return move out;
    }

    fn compareWith(*_, old: *const Surface, change: *Change) {
        const new_s = _.surface;
        let old_used: Buf<u64> = .{};
        old_used.fill(old.parts.len, 0);
        let ou = old_used.sliceMut();
        for (u of old.uses) {
            if (u.from_part < ou.len && u.to_part < old.parts.len) ou[u.from_part] ^= hashOfU64(old.parts[u.to_part]);
        }
        let new_used: Buf<u64> = .{};
        new_used.fill(new_s.parts.len, 0);
        let nu = new_used.sliceMut();
        for (u of new_s.uses) {
            if (u.from_part < nu.len && u.to_part < new_s.parts.len) nu[u.from_part] ^= hashOfU64(new_s.parts[u.to_part]);
        }
        let is_in_order = true;
        let last_old: usize = 0;
        let has_last = false;
        let ch = _.is_changed.sliceMut();
        let pi: usize = 0;
        while (pi < new_s.parts.len) : (pi += 1) {
            let same_opt: usize? = null;
            let oi: usize = 0;
            while (oi < old.parts.len) : (oi += 1) {
                if (old.parts[oi] == new_s.parts[pi]) same_opt = oi;
            }
            if (same := same_opt) {
                ch[pi] = ou[same] != nu[pi];
                if (has_last && same < last_old) is_in_order = false;
                last_old = same;
                has_last = true;
            } else {
                ch[pi] = true;
            }
        }
        if (!is_in_order || new_s.detail != .Parts || new_s.frame != old.frame) change.is_total = true;
        change.has_other_names = new_s.names != old.names;

        for (ex of new_s.exports) {
            const ph: u64 = if (ex.part < new_s.parts.len) new_s.parts[ex.part] else 0;
            let matched = false;
            for (oex of old.exports) {
                const oph: u64 = if (oex.part < old.parts.len) old.parts[oex.part] else 0;
                if (oex.name == ex.name && oph == ph) { matched = true; break; }
            }
            if (!matched) change.exports.push(ex.name);
        }
        for (oex of old.exports) {
            const oph: u64 = if (oex.part < old.parts.len) old.parts[oex.part] else 0;
            let matched = false;
            for (ex of new_s.exports) {
                const ph: u64 = if (ex.part < new_s.parts.len) new_s.parts[ex.part] else 0;
                if (ex.name == oex.name && ph == oph) { matched = true; break; }
            }
            if (!matched) change.exports.push(oex.name);
        }
    }

    fn importChange(*_, specifier: Name, theirs: *const Change, target_change: *Change): bool {
        const is_implied = specifier == EVERYTHING || _.surface.detail == .Opaque;
        let is_used = theirs.is_total || (is_implied && theirs.reaches(EVERYTHING));
        let ch = _.is_changed.sliceMut();
        for (imp of withKeyImports(_.surface.imports, specifier)) {
            const reached = theirs.reaches(imp.name);
            if (reached) is_used = true;
            if (imp.name == STAR) {
                if (theirs.is_total) target_change.is_total = true;
                target_change.exports.extendSlice(theirs.exports.slice());
            } else if (reached && imp.part != NO_PART && imp.part < ch.len) {
                ch[imp.part] = true;
            }
        }
        for (call of withKeyImports(_.surface.calls, specifier)) {
            const reached = theirs.reaches(EVERYTHING) && !binarySearchName(theirs.ignoring_this.slice(), call.name);
            if (reached) is_used = true;
            if (reached && call.part != NO_PART && call.part < ch.len) ch[call.part] = true;
        }
        if (is_used && (is_implied || _.surface.detail != .Parts)) target_change.is_total = true;
        return is_used;
    }

    fn findsImportsIn(specifier: Name, module: *const Surface): bool {
        const imports = withKeyImports(_.surface.imports, specifier);
        if (imports.len == 0) return false;
        for (imp of imports) { if (withKeyExports(module.exports, imp.name).len == 0) return false; }
        return true;
    }

    fn spread(*_, change: *Change) {
        let ch = _.is_changed.sliceMut();
        markReachable(_.users.slice(), ch);
        for (ex of _.surface.exports) {
            if (ex.part < ch.len && ch[ex.part]) change.exports.push(ex.name);
        }
        const empty_ctx: void = undefined;
        std.mem.sort(Name, change.exports.sliceMut(), empty_ctx, nameLessThan);
        let ex_mut = change.exports.sliceMut();
        if (ex_mut.len > 1) {
            let w: usize = 1;
            let r: usize = 1;
            while (r < ex_mut.len) : (r += 1) {
                if (ex_mut[r] != ex_mut[w - 1]) { ex_mut[w] = ex_mut[r]; w += 1; }
            }
            change.exports.len = w;
        }
        if (binarySearchName(change.exports.slice(), STAR)) change.is_total = true;
        if (change.exports.len > 0) {
            change.ignoring_this.len = 0;
            change.ignoring_this.extendSlice(_.surface.ignoring_this);
        }
    }
}

fn edgesEqualForSpecifier(new_edges: []const Edge, old_edges: []const Edge, in_old: []const u32, spec: Name): bool {
    const now = withKeyEdges(new_edges, spec);
    const then = withKeyEdges(old_edges, spec);
    if (now.len != then.len) return false;
    let i: usize = 0;
    while (i < now.len) : (i += 1) {
        const mapped = if (now[i].target < in_old.len) in_old[now[i].target] else NO_FILE;
        if (now[i].specifier != then[i].specifier || now[i].mode != then[i].mode || mapped != then[i].target) return false;
    }
    return true;
}

fn allEdgesEqual(new_edges: []const Edge, old_edges: []const Edge, in_old: []const u32): bool {
    if (new_edges.len != old_edges.len) return false;
    let i: usize = 0;
    while (i < new_edges.len) : (i += 1) {
        const mapped = if (new_edges[i].target < in_old.len) in_old[new_edges[i].target] else NO_FILE;
        if (new_edges[i].specifier != old_edges[i].specifier || new_edges[i].mode != old_edges[i].mode || mapped != old_edges[i].target) return false;
    }
    return true;
}

/// Returns affected file mask by index in `new_files`, or `null` if all files are affected.
pub fn affectedFiles(old: []const File, new_files: []const File, in_old: []const u32, has_other_inputs: bool): Buf<bool>? {
    let oi: usize = 0; let ni: usize = 0;
    while (true) {
        while (oi < old.len && !old[oi].has(DECLARES_GLOBALS)) oi += 1;
        while (ni < new_files.len && !new_files[ni].has(DECLARES_GLOBALS)) ni += 1;
        if (oi == old.len && ni == new_files.len) break;
        if (oi == old.len || ni == new_files.len || in_old[ni] != @as(u32, @intCast(oi))) return null;
        oi += 1; ni += 1;
    }
    let old_rep: usize = 0; let new_rep: usize = 0;
    for (f of old) { if (f.facts.reported_once != 0 || f.results.encounters_len > 0) old_rep += 1; }
    for (f of new_files) { if (f.facts.reported_once != 0 || f.results.encounters_len > 0) new_rep += 1; }
    if (new_rep < old_rep) return null;

    let prev_old: u32 = 0; let has_prev = false;
    for (id of in_old) {
        if (id == NO_FILE) continue;
        if (has_prev && id < prev_old) return null;
        prev_old = id; has_prev = true;
    }

    let same_id = in_old.len == old.len;
    if (same_id) {
        let k: usize = 0;
        while (k < in_old.len) : (k += 1) { if (in_old[k] != @as(u32, @intCast(k))) { same_id = false; break; } }
    }
    let has_other_structure = has_other_inputs || !same_id;
    let edited: Buf<u64> = .{};
    let is_affected: Buf<bool> = .{};
    is_affected.fill(new_files.len, false);
    let aff = is_affected.sliceMut();

    let changes: Buf<Change> = .{};
    let reached: Buf<Reached?> = .{};
    let idx: usize = 0;
    while (idx < new_files.len) : (idx += 1) { changes.push(Change{}); reached.push(null); }
    defer {
        for (*c of changes.sliceMut()) { c.exports.~init(); c.ignoring_this.~init(); }
        for (*r of reached.sliceMut()) { if (r.* != null) { r.*.?.users.~init(); r.*.?.is_changed.~init(); r.* = null; } }
    }

    let ch_list = changes.sliceMut();
    let r_list = reached.sliceMut();
    let total = Change{ is_total: true };
    idx = 0;
    while (idx < new_files.len) : (idx += 1) {
        const file = &new_files[idx];
        const old_idx = in_old[idx];
        if (old_idx == NO_FILE || old_idx >= old.len) { aff[idx] = true; continue; }
        const before = &old[old_idx];
        ch_list[idx].is_total = file.facts.format != before.facts.format;
        if (file.facts.text_hash != before.facts.text_hash) {
            const old_surf = before.surface();
            r_list[idx] = Reached.init(file);
            r_list[idx].?.compareWith(&old_surf, &ch_list[idx]);
            if (r_list[idx].?.surface.aliases != old_surf.aliases) has_other_structure = true;
            edited.push(hashOfBytes(file.path));
        }
        if (!allEdgesEqual(file.edges, before.edges, in_old)) {
            has_other_structure = true;
            if (r_list[idx] == null) r_list[idx] = Reached.init(file);
            for (e of file.edges) {
                if (!edgesEqualForSpecifier(file.edges, before.edges, in_old, e.specifier)) {
                    * = r_list[idx].?.importChange(e.specifier, &total, &ch_list[idx]);
                }
            }
            for (e of before.edges) {
                if (!edgesEqualForSpecifier(file.edges, before.edges, in_old, e.specifier)) {
                    * = r_list[idx].?.importChange(e.specifier, &total, &ch_list[idx]);
                }
            }
        }
        if (r_list[idx] != null) r_list[idx].?.spread(&ch_list[idx]);
        if (file.facts.links != before.facts.links) has_other_structure = true;
        aff[idx] = r_list[idx] != null || ch_list[idx].is_total || file.facts.links != before.facts.links
            || file.has(IS_CHECKED) != before.has(IS_CHECKED)
            || file.has(HAS_INCLUDE_PROBLEMS) != before.has(HAS_INCLUDE_PROBLEMS)
            || before.has(IS_PENDING);
    }

    idx = 0;
    while (idx < new_files.len) : (idx += 1) {
        if (new_files[idx].has(DECLARES_GLOBALS) && ch_list[idx].reaches(GLOBAL)) return null;
    }

    let changed_at: Buf<usize> = .{};
    let visited_at: Buf<usize> = .{};
    visited_at.fill(new_files.len, 0);
    let clock: usize = 0;
    idx = 0;
    while (idx < new_files.len) : (idx += 1) {
        const v: usize = if (!ch_list[idx].isEmpty()) 1 else 0;
        changed_at.push(v);
        if (v > clock) clock = v;
    }
    let ca = changed_at.sliceMut();
    let va = visited_at.sliceMut();
    let swept_at: usize = 0;
    while (swept_at != clock) {
        swept_at = clock;
        idx = 0;
        while (idx < new_files.len) : (idx += 1) {
            const since = va[idx];
            va[idx] = clock;
            const file = &new_files[idx];
            let has_news = false;
            for (e of file.edges) { if (e.target < ca.len && ca[e.target] > since) { has_news = true; break; } }
            if (!has_news) continue;
            if (r_list[idx] == null) r_list[idx] = Reached.init(file);
            let next_change = ch_list[idx].clone();
            for (e of file.edges) {
                if (e.target >= ca.len || ca[e.target] <= since) continue;
                if (r_list[idx].?.importChange(e.specifier, &ch_list[e.target], &next_change)) aff[idx] = true;
                if (file.hasDiagnostics()) {
                    const found = if (r_list[e.target] != null) r_list[idx].?.findsImportsIn(e.specifier, &r_list[e.target].?.surface) else false;
                    if (!found) aff[idx] = true;
                }
            }
            r_list[idx].?.spread(&next_change);
            if (file.has(DECLARES_GLOBALS) && next_change.reaches(GLOBAL)) return null;
            if (!next_change.eql(&ch_list[idx])) {
                clock += 1;
                ch_list[idx].exports.~init();
                ch_list[idx].ignoring_this.~init();
                ch_list[idx] = move next_change;
                ca[idx] = clock;
            }
        }
    }

    idx = 0;
    while (idx < new_files.len) : (idx += 1) {
        if (has_other_structure && new_files[idx].has(SEARCHES_PROGRAM | HAS_INCLUDE_PROBLEMS)) { aff[idx] = true; continue; }
        for (rel of new_files[idx].results.related) { if (containsU64(edited.slice(), rel)) { aff[idx] = true; break; } }
    }
    let old_share: usize = 0; let new_share: usize = 0; let any_share_aff = false;
    for (f of old) { if (f.has(SHARES_ERRORS)) old_share += 1; }
    idx = 0;
    while (idx < new_files.len) : (idx += 1) {
        if (new_files[idx].has(SHARES_ERRORS)) { new_share += 1; if (aff[idx]) any_share_aff = true; }
    }
    if (new_share < old_share || any_share_aff) {
        idx = 0;
        while (idx < new_files.len) : (idx += 1) { if (new_files[idx].has(SHARES_ERRORS)) aff[idx] = true; }
    }
    return move is_affected;
}

pub enum Need: u8 {
    Nothing = 0, Name = 1, Place = 2, Imports = 3, Globals = 4, Exports = 5, All = 6,
    fn rank(): u8 { return @intFromEnum(_); }
}

union(enum) Demand {
    FileNeed: Need, Export: Name, Call: Name, Part: u32,
    fn need(): Need { return switch (_) { .FileNeed n => n, .Export, .Call => .Exports, .Part => .Globals }; }
}

struct PendingDemand { index: u32, demand: Demand }

struct Seen {
    surface: Surface,
    imports_by_part: Buf<ImportItem> = .{},
    calls_by_part: Buf<ImportItem> = .{},
    is_seen: Buf<bool> = .{},
    exports: Buf<Name> = .{},

    static fn init(file: *const File): Seen {
        const surf = file.surface();
        let out = Seen{ surface: surf };
        out.imports_by_part.extendSlice(surf.imports);
        out.calls_by_part.extendSlice(surf.calls);
        const empty_ctx: void = undefined;
        std.mem.sort(ImportItem, out.imports_by_part.sliceMut(), empty_ctx, importPartLessThan);
        std.mem.sort(ImportItem, out.calls_by_part.sliceMut(), empty_ctx, importPartLessThan);
        out.is_seen.fill(surf.parts.len, false);
        return move out;
    }

    static fn pushModuleEdges(file: *const File, spec: Name, d: Demand, pending: *Buf<PendingDemand>) {
        for (e of withKeyEdges(file.edges, spec)) pending.push(PendingDemand{ index: e.target, demand: d });
    }

    fn pushStarReexports(*_, file: *const File, d: Demand, pending: *Buf<PendingDemand>) {
        for (st of withKeyExports(_.surface.exports, STAR)) {
            for (imp of withPartImports(_.imports_by_part.slice(), st.part)) {
                Seen.pushModuleEdges(file, imp.specifier, d, pending);
            }
        }
    }

    fn follow(*_, file: *const File, index: u32, before: Need, demand: Demand, pending: *Buf<PendingDemand>) {
        const surf = _.surface;
        const everything = Demand{ Export: EVERYTHING };
        if (before.rank() < Need.Globals.rank()) {
            const is_all = switch (demand) { .FileNeed n => n == .All, else => false };
            const has_names = surf.detail == .Parts || (surf.detail == .Imports && is_all);
            for (e of file.edges) {
                if (!has_names || e.specifier == EVERYTHING) pending.push(PendingDemand{ index: e.target, demand: everything });
            }
            for (ex of withKeyExports(surf.exports, GLOBAL)) pending.push(PendingDemand{ index: index, demand: Demand{ Part: ex.part } });
        }
        if (before.rank() < Need.Exports.rank() && demand.need().rank() >= Need.Exports.rank()) {
            for (p of surf.exported_aliases) pending.push(PendingDemand{ index: index, demand: Demand{ Part: p } });
            _.pushStarReexports(file, Demand{ FileNeed: .Exports }, pending);
        }
        switch (demand) {
            .FileNeed n => {
                if (n == .All) {
                    for (e of file.edges) pending.push(PendingDemand{ index: e.target, demand: Demand{ FileNeed: .Exports } });
                    for (imp of surf.imports) Seen.pushModuleEdges(file, imp.specifier, Demand{ Export: imp.name }, pending);
                }
            },
            .Call name => {
                if (!binarySearchName(surf.ignoring_this, name)) pending.push(PendingDemand{ index: index, demand: everything });
            },
            .Export name => {
                if (name == EVERYTHING || name == STAR || name == MEMBERS) {
                    if (!containsU64(_.exports.slice(), EVERYTHING)) {
                        _.exports.push(EVERYTHING);
                        for (ex of surf.exports) pending.push(PendingDemand{ index: index, demand: Demand{ Part: ex.part } });
                    }
                } else {
                    for (ex of withKeyExports(surf.exports, name)) pending.push(PendingDemand{ index: index, demand: Demand{ Part: ex.part } });
                    if (withKeyExports(surf.exports, STAR).len > 0 && !containsU64(_.exports.slice(), name)) {
                        _.exports.push(name);
                        _.pushStarReexports(file, demand, pending);
                    }
                }
            },
            .Part at => {
                let seen_m = _.is_seen.sliceMut();
                if (at < seen_m.len && !seen_m[at]) {
                    seen_m[at] = true;
                    for (u of withFromUses(surf.uses, at)) pending.push(PendingDemand{ index: index, demand: Demand{ Part: u.to_part } });
                    for (imp of withPartImports(_.imports_by_part.slice(), at)) Seen.pushModuleEdges(file, imp.specifier, Demand{ Export: imp.name }, pending);
                    for (call of withPartImports(_.calls_by_part.slice(), at)) Seen.pushModuleEdges(file, call.specifier, Demand{ Call: call.name }, pending);
                }
            },
        }
    }
}

pub fn computeNeeds(files: []const File, is_affected: []const bool, can_be_referenced: *const fn (usize) bool): Buf<Need> {
    let out: Buf<Need> = .{};
    out.fill(files.len, .Nothing);
    let needs_m = out.sliceMut();
    let seen: Buf<Seen?> = .{};
    let i: usize = 0;
    while (i < files.len) : (i += 1) seen.push(null);
    defer {
        for (*s of seen.sliceMut()) {
            if (s.* != null) {
                s.*.?.imports_by_part.~init();
                s.*.?.calls_by_part.~init();
                s.*.?.is_seen.~init();
                s.*.?.exports.~init();
                s.* = null;
            }
        }
    }
    let seen_m = seen.sliceMut();
    let pending: Buf<PendingDemand> = .{};
    i = 0;
    while (i < files.len) : (i += 1) {
        const idx: u32 = @intCast(i);
        if (files[i].has(DECLARES_GLOBALS)) pending.push(PendingDemand{ index: idx, demand: Demand{ FileNeed: .Globals } });
        if (i < is_affected.len && is_affected[i]) pending.push(PendingDemand{ index: idx, demand: Demand{ FileNeed: .All } });
    }
    while (item := pending.pop()) {
        const at: usize = item.index;
        if (at >= files.len) continue;
        const need = item.demand.need();
        const file = &files[at];
        const before = needs_m[at];
        if (need.rank() > before.rank()) needs_m[at] = need;
        if (before.rank() < Need.Place.rank() && Need.Place.rank() <= need.rank()) {
            const imp_need: Need = if (can_be_referenced(at)) .Place else .Imports;
            pending.push(PendingDemand{ index: file.facts.first_importer, demand: Demand{ FileNeed: imp_need } });
        }
        if (before.rank() < Need.Imports.rank() && Need.Imports.rank() <= need.rank()) {
            for (r of file.redirects) pending.push(PendingDemand{ index: r, demand: Demand{ FileNeed: .Imports } });
            for (e of file.edges) pending.push(PendingDemand{ index: e.target, demand: Demand{ FileNeed: .Name } });
        }
        if (need.rank() >= Need.Globals.rank()) {
            if (seen_m[at] == null) seen_m[at] = Seen.init(file);
            seen_m[at].?.follow(file, item.index, before, item.demand, &pending);
        }
    }
    let checked_needed: usize = 0;
    let last_unneeded: usize? = null;
    i = 0;
    while (i < files.len) : (i += 1) {
        if (!files[i].has(IS_CHECKED)) continue;
        if (needs_m[i] != .Nothing) checked_needed += 1 else last_unneeded = i;
    }
    if (checked_needed == 1) {
        if (another := last_unneeded) needs_m[another] = .Name;
    }
    return move out;
}
