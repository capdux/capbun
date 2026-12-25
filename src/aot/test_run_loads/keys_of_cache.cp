// Source: bun-v1.5.0 src/aot/test_run_loads/keys_of_cache.rs | Eco: decouple

import load_names from "../load/contents/load_names.cp";

pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type SymbolId = u32;
pub type RuntimeModule = load_names.RuntimeModule;
pub const NODE_NONE: u32 = 0xFFFF_FFFF;

pub enum FileOfKeyTag: u8 { Site = 0, Path = 1 }
pub struct FileOfKey { tag: FileOfKeyTag = .Path, value: u32 = 0 }
pub enum WhyEveryFile: u8 { NamesPlugin = 0, LoadsFileUnderQuery = 1, TakesOutUnderUnknownKey = 2, HandsEntryOnUnderUnknownKey = 3, HandsTableOn = 4, StoresLoader = 5, ResetsModules = 6 }
pub enum KeyOfModuleCacheTag: u8 { Text = 0, Computed = 1 }
pub struct KeyOfModuleCache { tag: KeyOfModuleCacheTag = .Text, value: u32 = 0 }
pub enum TextOfRunTag: u8 { Text = 0, PathOfSite = 1, Dirname = 2, Concatenation = 3, Separator = 4 }
pub struct TextOfRunNode { tag: TextOfRunTag = .Separator, atom_or_site: u32 = 0, left: u32 = NODE_NONE, right: u32 = NODE_NONE }

pub struct TextOfRunArena {
    nodes: std.array_list.Managed(TextOfRunNode),
    static fn init(allocator: std.mem.Allocator): TextOfRunArena { return TextOfRunArena{ nodes: std.array_list.Managed(TextOfRunNode).init(allocator) }; }
    ~init() { _.nodes.deinit(); }
    fn push(*_, node: TextOfRunNode): u32! { const idx: u32 = @intCast(_.nodes.items.len); _.nodes.append(node)?; return idx; }
}

pub enum ExprKind: u8 { Other = 0, BinaryAdd = 1, BinaryAnd = 2, Call = 3, Index = 4, TypeAssertion = 5, Member = 6 }
pub enum StmtKind: u8 { Other = 0, If = 1 }
pub enum ParentKind: u8 { None = 0, Expr = 1, Stmt = 2 }
pub enum SpecKind: u8 { Unknown = 0, Constant = 1, Pattern = 2, OneOf = 3 }

pub struct HirExpr { kind: ExprKind = .Other, left: ExprId = NODE_NONE, right: ExprId = NODE_NONE, callee: ExprId = NODE_NONE, args: []const ExprId = "", member_obj: ExprId = NODE_NONE, member_name: Atom = 0, start_pos: u32 = 0 }
pub struct HirStmt { kind: StmtKind = .Other, test_expr: ExprId = NODE_NONE, yes_stmt: StmtId = NODE_NONE }
pub struct ParentRef { kind: ParentKind = .None, id: u32 = NODE_NONE }
pub struct SpecAlt { kind: SpecKind = .Unknown, prefix: Atom = 0, suffix: Atom = 0 }
pub struct ImportSiteInfo { is_require_resolve: bool = false, call_expr: ExprId = NODE_NONE, alternatives: []const SpecAlt = "", is_computed_all: bool = false }
pub struct KeyPair { start: Atom, end: Atom? }
pub struct StartOfKeyTakenOut { text_root: u32, at: u32 }
pub struct WhyAt { why: WhyEveryFile, at: u32 }

pub struct BoundView {
    expr_symbol: []const SymbolId = "", evaluated_ident: []const bool = "", stable_symbol: []const bool = "",
    symbol_init_expr: []const ExprId = "", expr_parent: []const ParentRef = "", stmt_parent: []const ParentRef = "",
    assignment_target: []const bool = "", path_export_name: []const Atom = "",

    fn binding(expr: ExprId): SymbolId? { return if (expr < _.expr_symbol.len && _.expr_symbol[expr] != NODE_NONE) _.expr_symbol[expr] else null; }
    fn isEvaluatedIdent(expr: ExprId): bool { return expr < _.evaluated_ident.len && _.evaluated_ident[expr]; }
    fn isStableBinding(sym: SymbolId): bool { return sym < _.stable_symbol.len && _.stable_symbol[sym]; }
    fn bindingInit(sym: SymbolId): ExprId? { return if (sym < _.symbol_init_expr.len && _.symbol_init_expr[sym] != NODE_NONE) _.symbol_init_expr[sym] else null; }
    fn parentOfExpr(expr: ExprId): ParentRef { return if (expr < _.expr_parent.len) _.expr_parent[expr] else ParentRef{}; }
    fn parentOfStmt(stmt: StmtId): ParentRef { return if (stmt < _.stmt_parent.len) _.stmt_parent[stmt] else ParentRef{}; }
    fn isAssignmentTarget(expr: ExprId): bool { return expr < _.assignment_target.len && _.assignment_target[expr]; }
    fn pathExport(expr: ExprId): Atom? { return if (expr < _.path_export_name.len && _.path_export_name[expr] != 0) _.path_export_name[expr] else null; }
}

pub struct AnalysisView {
    const_strings: []const Atom = "", import_sites: []const ImportSiteInfo = "", cache_key_alts: []const []const SpecAlt = "",
    fn constString(expr: ExprId): Atom? { return if (expr < _.const_strings.len && _.const_strings[expr] != 0) _.const_strings[expr] else null; }
    fn requireResolveSite(expr: ExprId): u32? {
        let idx: usize = 0;
        for (s of _.import_sites) {
            if (s.is_require_resolve && s.call_expr == expr) return @intCast(idx);
            idx += 1;
        }
        return null;
    }
    fn cacheKeyAlternatives(expr: ExprId): ([]const SpecAlt)? {
        return if (expr < _.cache_key_alts.len && _.cache_key_alts[expr].len > 0) _.cache_key_alts[expr] else null;
    }
}

pub struct AtomInterner {
    entries: []const []const u8 = "",
    fn bytes(atom: Atom): []const u8 { return if (atom < _.entries.len) _.entries[atom] else ""; }
}

pub struct FinishedFileView {
    exprs: []const HirExpr = "", stmts: []const HirStmt = "", bound: BoundView = BoundView{},
    analysis: AnalysisView = AnalysisView{}, atoms: AtomInterner = AtomInterner{},
    fn skipTypeAssertions(value: ExprId): ExprId {
        let cur = value;
        while (cur < _.exprs.len && _.exprs[cur].kind == .TypeAssertion) {
            const next = _.exprs[cur].left;
            if (next == cur || next == NODE_NONE) break;
            cur = next;
        }
        return cur;
    }
}

pub struct KeysCollector {
    files_taken_out: std.array_list.Managed(FileOfKey),
    parts_of_keys_taken_out: std.array_list.Managed(KeyPair),
    starts_of_keys_taken_out: std.array_list.Managed(StartOfKeyTakenOut),
    starts_of_keys_stored: std.array_list.Managed(KeyPair),
    text_arena: TextOfRunArena,
    takes_any_file_out: WhyAt? = null,
    stores_under_key_nobody_reads: bool = false,
    static fn init(allocator: std.mem.Allocator): KeysCollector {
        return KeysCollector{
            files_taken_out: std.array_list.Managed(FileOfKey).init(allocator),
            parts_of_keys_taken_out: std.array_list.Managed(KeyPair).init(allocator),
            starts_of_keys_taken_out: std.array_list.Managed(StartOfKeyTakenOut).init(allocator),
            starts_of_keys_stored: std.array_list.Managed(KeyPair).init(allocator),
            text_arena: TextOfRunArena.init(allocator),
        };
    }
    ~init() {
        _.files_taken_out.deinit();
        _.parts_of_keys_taken_out.deinit();
        _.starts_of_keys_taken_out.deinit();
        _.starts_of_keys_stored.deinit();
        _.text_arena.~init();
    }
}

fn containsSymbol(slice: []const SymbolId, sym: SymbolId): bool {
    for (s of slice) { if (s == sym) return true; }
    return false;
}

fn findFileOfKey(request: FinishedFileView, key: KeyOfModuleCache): FileOfKey? {
    if (key.tag == .Text) return FileOfKey{ tag: .Path, value: key.value };
    let cur = request.skipTypeAssertions(key.value);
    let followed: [32]SymbolId = undefined;
    let followed_len: usize = 0;
    while (true) {
        if (path := request.analysis.constString(cur)) return FileOfKey{ tag: .Path, value: path };
        if (site := request.analysis.requireResolveSite(cur)) return FileOfKey{ tag: .Site, value: site };
        const sym = request.bound.binding(cur) ?? return null;
        if (!request.bound.isEvaluatedIdent(cur) || !request.bound.isStableBinding(sym) ||
            containsSymbol(followed[0..followed_len], sym) || followed_len >= followed.len) return null;
        followed[followed_len] = sym;
        followed_len += 1;
        const init_expr = request.bound.bindingInit(sym) ?? return null;
        cur = request.skipTypeAssertions(init_expr);
    }
}

fn findTextOfRun(
    request: FinishedFileView,
    arena: *TextOfRunArena,
    expr: ExprId,
    led_here: []const SymbolId,
    depth: u32,
): (u32?)! {
    if (depth > 32) return null;
    let cur = request.skipTypeAssertions(expr);
    let followed: [64]SymbolId = undefined;
    let followed_len: usize = @min(led_here.len, followed.len);
    @memcpy(followed[0..followed_len], led_here[0..followed_len]);
    while (true) {
        if (fk := findFileOfKey(request, KeyOfModuleCache{ tag: .Computed, value: cur })) {
            return if (fk.tag == .Path)
                arena.push(TextOfRunNode{ tag: .Text, atom_or_site: fk.value })?
            else
                arena.push(TextOfRunNode{ tag: .PathOfSite, atom_or_site: fk.value })?;
        }
        if (cur < request.exprs.len) {
            const node = request.exprs[cur];
            if (node.kind == .BinaryAdd) {
                const l = (findTextOfRun(request, arena, node.left, followed[0..followed_len], depth + 1)?) ?? return null;
                const r = (findTextOfRun(request, arena, node.right, followed[0..followed_len], depth + 1)?) ?? return null;
                return arena.push(TextOfRunNode{ tag: .Concatenation, left: l, right: r })?;
            }
            if (node.kind == .Call && node.args.len == 1) {
                if (exp_name := request.bound.pathExport(node.callee)) {
                    if (std.mem.eql(u8, request.atoms.bytes(exp_name), "dirname")) {
                        const inner = (findTextOfRun(request, arena, node.args[0], followed[0..followed_len], depth + 1)?) ?? return null;
                        return arena.push(TextOfRunNode{ tag: .Dirname, left: inner })?;
                    }
                }
            }
            if (exp_name := request.bound.pathExport(cur)) {
                if (std.mem.eql(u8, request.atoms.bytes(exp_name), "sep")) {
                    return arena.push(TextOfRunNode{ tag: .Separator })?;
                }
            }
        }
        const sym = request.bound.binding(cur) ?? return null;
        if (!request.bound.isEvaluatedIdent(cur) || !request.bound.isStableBinding(sym) ||
            containsSymbol(followed[0..followed_len], sym) || followed_len >= followed.len) return null;
        followed[followed_len] = sym;
        followed_len += 1;
        const init_expr = request.bound.bindingInit(sym) ?? return null;
        cur = request.skipTypeAssertions(init_expr);
    }
}

fn findStartInTest(request: FinishedFileView, arena: *TextOfRunArena, test_expr: ExprId, name_sym: SymbolId): (u32?)! {
    let stack: [64]ExprId = undefined;
    let sp: usize = 1;
    stack[0] = test_expr;
    while (sp > 0) {
        sp -= 1;
        const conj = request.skipTypeAssertions(stack[sp]);
        if (conj >= request.exprs.len) continue;
        const node = request.exprs[conj];
        if (node.kind == .BinaryAnd && sp + 2 <= stack.len) {
            stack[sp] = node.right;
            stack[sp + 1] = node.left;
            sp += 2;
        } else if (node.kind == .Call && node.args.len == 1 && node.callee < request.exprs.len) {
            const callee = request.exprs[node.callee];
            if (callee.kind == .Member && std.mem.eql(u8, request.atoms.bytes(callee.member_name), "startsWith")) {
                if (b := request.bound.binding(request.skipTypeAssertions(callee.member_obj))) {
                    if (b == name_sym) {
                        const empty_syms: [0]SymbolId = undefined;
                        if (start := findTextOfRun(request, arena, node.args[0], empty_syms[0..0], 0)?) return start;
                    }
                }
            }
        }
    }
    return null;
}

fn findStartOfKey(request: FinishedFileView, arena: *TextOfRunArena, key: ExprId): (u32?)! {
    const name_sym = request.bound.binding(request.skipTypeAssertions(key)) ?? return null;
    if (!request.bound.isStableBinding(name_sym)) return null;
    let cur_expr = key;
    let cur_stmt: StmtId = NODE_NONE;
    while (true) {
        const p = request.bound.parentOfExpr(cur_expr);
        if (p.kind == .Expr && p.id != NODE_NONE) { cur_expr = p.id; }
        else if (p.kind == .Stmt && p.id != NODE_NONE) { cur_stmt = p.id; break; }
        else return null;
    }
    while (true) {
        const ps = request.bound.parentOfStmt(cur_stmt);
        if (ps.kind != .Stmt || ps.id == NODE_NONE || ps.id >= request.stmts.len) break;
        const st = request.stmts[ps.id];
        if (st.kind == .If && st.yes_stmt == cur_stmt) {
            if (start := findStartInTest(request, arena, st.test_expr, name_sym)?) return start;
        }
        cur_stmt = ps.id;
    }
    return null;
}

fn notePartsOfKey(request: FinishedFileView, key: ExprId, found: *KeysCollector): bool! {
    const alts = request.analysis.cacheKeyAlternatives(key) ?? return false;
    const start_len = found.parts_of_keys_taken_out.items.len;
    for (alt of alts) {
        if (alt.kind == .Constant) {
            found.parts_of_keys_taken_out.append(KeyPair{ start: alt.prefix, end: null })?;
        } else if (alt.kind == .Pattern && (request.atoms.bytes(alt.prefix).len > 0 || request.atoms.bytes(alt.suffix).len > 0)) {
            found.parts_of_keys_taken_out.append(KeyPair{ start: alt.prefix, end: alt.suffix })?;
        } else {
            found.parts_of_keys_taken_out.items.len = start_len;
            return false;
        }
    }
    return true;
}

fn isStoredUnder(request: FinishedFileView, key: ExprId): bool {
    const p = request.bound.parentOfExpr(key);
    if (p.kind != .Expr || p.id >= request.exprs.len) return false;
    const entry = request.exprs[p.id];
    if (entry.kind != .Index || entry.right != key) return false;
    let target = p.id;
    while (true) {
        const up = request.bound.parentOfExpr(target);
        if (up.kind == .Expr && up.id < request.exprs.len &&
            request.exprs[up.id].kind == .TypeAssertion && request.exprs[up.id].left == target) {
            target = up.id;
        } else break;
    }
    return request.bound.isAssignmentTarget(target);
}

fn appendStoredAlts(alts: []const SpecAlt, found: *KeysCollector)! {
    for (alt of alts) {
        if (alt.kind == .Constant) {
            found.starts_of_keys_stored.append(KeyPair{ start: alt.prefix, end: null })?;
        } else if (alt.kind == .Pattern) {
            found.starts_of_keys_stored.append(KeyPair{ start: alt.prefix, end: alt.suffix })?;
        } else {
            found.stores_under_key_nobody_reads = true;
        }
    }
}

pub fn lookAtKeys(
    request: FinishedFileView,
    keys_taken_out: []const KeyOfModuleCache,
    keys_handed_on: []const KeyOfModuleCache,
    found: *KeysCollector,
)! {
    const groups: [2][]const KeyOfModuleCache = [ keys_taken_out, keys_handed_on ];
    const whys: [2]WhyEveryFile = [ .TakesOutUnderUnknownKey, .HandsEntryOnUnderUnknownKey ];
    let gi: usize = 0;
    for (grp of groups) {
        const why_every = whys[gi];
        gi += 1;
        for (key of grp) {
            const file_opt = findFileOfKey(request, key);
            if (key.tag == .Text) {
                if (fk := file_opt) found.files_taken_out.append(fk)?;
                continue;
            }
            const written = key.value;
            let handled = false;
            if (fk := file_opt) {
                if (fk.tag == .Path || (fk.value < request.analysis.import_sites.len && !request.analysis.import_sites[fk.value].is_computed_all)) {
                    found.files_taken_out.append(fk)?;
                    handled = true;
                }
            }
            if (!handled) {
                const at = if (written < request.exprs.len) request.exprs[written].start_pos else 0;
                if (start := findStartOfKey(request, *found.text_arena, written)?) {
                    found.starts_of_keys_taken_out.append(StartOfKeyTakenOut{ text_root: start, at: at })?;
                } else if (!(notePartsOfKey(request, written, found)?)) {
                    if (found.takes_any_file_out == null) found.takes_any_file_out = WhyAt{ why: why_every, at: at };
                }
            }
            if (!isStoredUnder(request, written)) continue;
            if (fk := file_opt) {
                if (fk.tag == .Path) continue;
                if (fk.value < request.analysis.import_sites.len) {
                    appendStoredAlts(request.analysis.import_sites[fk.value].alternatives, found)?;
                }
            } else if (alts := request.analysis.cacheKeyAlternatives(written)) {
                appendStoredAlts(alts, found)?;
            } else {
                found.stores_under_key_nobody_reads = true;
            }
        }
    }
}

pub enum KeysStoredTag: u8 { Any = 0, Listed = 1 }
pub struct KeysStored { tag: KeysStoredTag = .Listed, listed: []const KeyPair = "" }

const KNOWN_BUILTIN_ALIASES: [30][]const u8 = [
    "bun", "bun:sqlite", "bun:ffi", "bun:test", "bun:jsc",
    "fs", "node:fs", "fs/promises", "node:fs/promises",
    "path", "node:path", "path/posix", "path/win32",
    "url", "node:url", "crypto", "node:crypto",
    "http", "https", "os", "process", "buffer",
    "events", "stream", "util", "module", "vm",
    "worker_threads", "child_process", "zlib",
];

fn runtimeModuleLessThan(_: void, a: RuntimeModule, b: RuntimeModule): bool { return a.registry_id() < b.registry_id(); }

pub fn findLibraryModulesThatEntriesMayAnswer(
    allocator: std.mem.Allocator,
    atoms: AtomInterner,
    keys: KeysStored,
): std.array_list.Managed(RuntimeModule)! {
    if (keys.tag == .Listed && keys.listed.len == 0) return std.array_list.Managed(RuntimeModule).init(allocator);
    let modules = std.array_list.Managed(RuntimeModule).init(allocator);
    for (name of KNOWN_BUILTIN_ALIASES) {
        let matched = keys.tag == .Any;
        if (!matched) {
            for (kp of keys.listed) {
                const start = atoms.bytes(kp.start);
                if (end_atom := kp.end) {
                    const eb = atoms.bytes(end_atom);
                    if (name.len >= start.len + eb.len && std.mem.startsWith(u8, name, start) && std.mem.endsWith(u8, name, eb)) {
                        matched = true;
                        break;
                    }
                } else if (std.mem.eql(u8, name, start)) {
                    matched = true;
                    break;
                }
            }
        }
        if (matched) {
            if (rm := RuntimeModule.by_specifier(name)) modules.append(rm)?;
        }
    }
    std.mem.sort(RuntimeModule, modules.items, {}, runtimeModuleLessThan);
    if (modules.items.len > 1) {
        let w: usize = 1;
        let r: usize = 1;
        while (r < modules.items.len) : (r += 1) {
            if (modules.items[r] != modules.items[w - 1]) { modules.items[w] = modules.items[r]; w += 1; }
        }
        modules.items.len = w;
    }
    return move modules;
}
