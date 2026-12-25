// Source: bun-v1.5.0 src/sema/program/late_parse.rs | Eco: standalone
//! On-demand leaf parsing, binding, and linking (`Options::parses_leaves_when_checked`).

pub type FileId = u32; pub type SymbolId = u32; pub type Atom = u32;
pub type SymFlags = u32; pub type Decl = u32; pub type AliasSymbolLinks = u64;
pub const NO_ALIAS: u32 = std.math.maxInt(u32);
pub struct Sym { file: FileId, id: SymbolId }
pub type OptSym = Sym?;
pub enum BindExtent: u8 { Unbound, Bound }
pub enum Phase: u8 { Loading, Linked }
pub enum TransientKind: u8 { Normal, Combined }

pub struct ModuleSymbolLinks { export_collisions: []const Atom = [], is_nested_collision: bool = false }
pub struct ModuleLinkEntry { id: SymbolId, links: ModuleSymbolLinks }
pub struct FileDecl { file: FileId, decl: Decl }
pub struct DeclEntry { sym: Sym, decls: []const FileDecl }
pub struct FailedLookup { file: FileId, identifier: Atom }
pub struct LateAlias { links: AliasSymbolLinks, flags: SymFlags? = null }
pub struct ResolvedAlias { sym: Sym, links: AliasSymbolLinks }
pub struct ResolvedFlag { sym: Sym, flags: SymFlags }
pub struct ResolvedModule { sym: Sym, links: ModuleSymbolLinks }
pub struct SpecMode { spec: Atom, mode: u8 }

pub struct LateLinks {
    aliases: []LateAlias = [],
    alias_of_symbol: []u32 = [],
    modules: []ModuleLinkEntry = [],
    decls: []DeclEntry = [],
    failed_lookups: []FailedLookup = [],
    owns_memory: bool = false,

    ~init() {
        if (!_.owns_memory) return;
        unsafe {
            if (_.aliases.len > 0) std.heap.c_allocator.free(_.aliases);
            if (_.alias_of_symbol.len > 0) std.heap.c_allocator.free(_.alias_of_symbol);
            if (_.modules.len > 0) std.heap.c_allocator.free(_.modules);
            if (_.decls.len > 0) std.heap.c_allocator.free(_.decls);
            if (_.failed_lookups.len > 0) std.heap.c_allocator.free(_.failed_lookups);
        }
        _.owns_memory = false;
    }
}

pub struct ResolvedLeaf {
    alias_links_in_order: []const ResolvedAlias = [],
    symbol_flags_in_order: []const ResolvedFlag = [],
    module_links: []const ResolvedModule = [],
    decls: []const DeclEntry = [],
    failed_lookups: []const FailedLookup = [],
}

pub struct OwnedSymList {
    items: []Sym = [],
    ~init() { if (_.items.len > 0) { unsafe { std.heap.c_allocator.free(_.items); } _.items = []; } }
}

pub const BoundExtentFn = *const fn (*!?, FileId) BindExtent;
pub const SymbolCountFn = *const fn (*!?, FileId) usize;
pub const LateLinksPtrFn = *const fn (*!?, FileId) *const LateLinks!;
pub const LateLinksMutFn = *const fn (*!?, FileId) *LateLinks!;
pub const ParseAndBindLeafFn = *const fn (*!?, *!?, FileId) bool;
pub const ResolveLeafFn = *const fn (*!?, FileId) ResolvedLeaf;
pub const FileSpecModesFn = *const fn (*!?, FileId) []const SpecMode;
pub const ModuleOfSpecFn = *const fn (*!?, FileId, Atom, u8) OptSym;
pub const ModuleValueFn = *const fn (*!?, Sym) Sym;
pub const ModuleLinksFn = *const fn (*!?, Sym) ModuleSymbolLinks;

fn lessModuleEntry(_: void, a: ModuleLinkEntry, b: ModuleLinkEntry): bool { return a.id < b.id; }
fn lessFailedLookup(_: void, a: FailedLookup, b: FailedLookup): bool { return a.identifier < b.identifier; }

pub struct LateParseFiles {
    ctx: *!? = null,
    parses_leaves_when_checked: bool = false,
    phase: Phase = .Linked,
    module_count: usize = 0,
    has_symbols_to_combine: bool = false,
    bound_extent_fn: BoundExtentFn,
    symbol_count_fn: SymbolCountFn,
    late_links_fn: LateLinksPtrFn,
    late_links_mut_fn: LateLinksMutFn,
    parse_and_bind_leaf_fn: ParseAndBindLeafFn,
    resolve_leaf_fn: ResolveLeafFn,
    file_imports_fn: FileSpecModesFn,
    file_exports_fn: FileSpecModesFn,
    module_of_spec_fn: ModuleOfSpecFn,
    module_value_fn: ModuleValueFn,
    module_links_fn: ModuleLinksFn,

    /// True if only the head of `file` is parsed.
    pub fn awaitsParse(file: FileId): bool {
        return _.parses_leaves_when_checked && _.bound_extent_fn(_.ctx, file) == .Unbound;
    }

    pub fn lateAlias(alias: Sym): LateAlias? {
        const links = unsafe { _.late_links_fn(_.ctx, alias.file).* };
        const sym_idx: usize = @intCast(alias.id);
        if (sym_idx >= links.alias_of_symbol.len) return null;
        const at = links.alias_of_symbol[sym_idx];
        if (at == NO_ALIAS || @as(usize, @intCast(at)) >= links.aliases.len) return null;
        return links.aliases[@as(usize, @intCast(at))];
    }

    pub fn lateModuleLinks(module: Sym): ModuleSymbolLinks? {
        const modules = unsafe { _.late_links_fn(_.ctx, module.file).modules };
        let lo: usize = 0; let hi: usize = modules.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (modules[mid].id == module.id) return modules[mid].links;
            if (modules[mid].id < module.id) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    pub fn lateDecls(sym: Sym): ([]const FileDecl)? {
        const decls = unsafe { _.late_links_fn(_.ctx, sym.file).decls };
        let lo: usize = 0; let hi: usize = decls.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (decls[mid].sym.id == sym.id) return decls[mid].decls;
            if (decls[mid].sym.id < sym.id) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    /// Parses, binds, and links `file` on demand (caller ensures exclusive access to `file`'s trees).
    pub fn parseLeaf(*_, host_ctx: *!?, file: FileId) {
        std.debug.assert(_.awaitsParse(file) && _.phase == .Linked);
        if (_.parse_and_bind_leaf_fn(_.ctx, host_ctx, file)) _.has_symbols_to_combine = true;
        let links = _.linkLeaf(file);
        unsafe { const dst = _.late_links_mut_fn(_.ctx, file); dst.* = move links; }
    }

    fn linkLeaf(file: FileId): LateLinks {
        const resolved = _.resolve_leaf_fn(_.ctx, file);
        const sym_len = _.symbol_count_fn(_.ctx, file);
        const empty_ctx: void = undefined;
        unsafe {
            let alias_of_symbol = std.heap.c_allocator.alloc(u32, sym_len) catch @panic("OOM");
            @memset(alias_of_symbol, NO_ALIAS);
            let alias_cnt: usize = 0; for (e of resolved.alias_links_in_order) if (e.sym.file == file) alias_cnt += 1;
            let aliases = std.heap.c_allocator.alloc(LateAlias, alias_cnt) catch @panic("OOM");
            let ai: usize = 0;
            for (e of resolved.alias_links_in_order) {
                if (e.sym.file == file) {
                    alias_of_symbol[@as(usize, @intCast(e.sym.id))] = @intCast(ai);
                    aliases[ai] = LateAlias{ links: e.links, flags: null }; ai += 1;
                }
            }
            for (e of resolved.symbol_flags_in_order) {
                if (e.sym.file == file) {
                    const idx = alias_of_symbol[@as(usize, @intCast(e.sym.id))];
                    if (idx != NO_ALIAS) aliases[@as(usize, @intCast(idx))].flags = e.flags;
                }
            }
            let mod_cnt: usize = 0; for (e of resolved.module_links) if (e.sym.file == file) mod_cnt += 1;
            let modules = std.heap.c_allocator.alloc(ModuleLinkEntry, mod_cnt) catch @panic("OOM");
            let mi: usize = 0;
            for (e of resolved.module_links) if (e.sym.file == file) { modules[mi] = ModuleLinkEntry{ id: e.sym.id, links: e.links }; mi += 1; }
            std.mem.sort(ModuleLinkEntry, modules, empty_ctx, lessModuleEntry);
            let fail_cnt: usize = 0; for (f of resolved.failed_lookups) if (f.file == file) fail_cnt += 1;
            let failed = std.heap.c_allocator.alloc(FailedLookup, fail_cnt) catch @panic("OOM");
            let fi: usize = 0;
            for (f of resolved.failed_lookups) if (f.file == file) { failed[fi] = f; fi += 1; }
            std.mem.sort(FailedLookup, failed, empty_ctx, lessFailedLookup);
            const decls_copy = std.heap.c_allocator.alloc(DeclEntry, resolved.decls.len) catch @panic("OOM");
            @memcpy(decls_copy, resolved.decls);
            return LateLinks{ aliases: aliases, alias_of_symbol: alias_of_symbol, modules: modules, decls: decls_copy, failed_lookups: failed, owns_memory: true };
        }
    }

    /// Parses leaf importers of export collisions eagerly and returns nested collision modules.
    pub fn parseImportersOfExportCollisions(*_, host_ctx: *!?): OwnedSymList {
        if (!_.parses_leaves_when_checked) return OwnedSymList{};
        unsafe {
            let cap: usize = 0; let len: usize = 0; let ptr: ([*]Sym!)? = null; let at: usize = 0;
            while (at < _.module_count) : (at += 1) {
                const file: FileId = @intCast(at);
                if (!_.awaitsParse(file) || !_.importsExportCollisions(file)) continue;
                _.parseLeaf(host_ctx, file);
                for (entry of _.late_links_fn(_.ctx, file).modules) {
                    if (entry.links.is_nested_collision) {
                        if (len == cap) {
                            const nc: usize = if (cap == 0) 8 else cap * 2;
                            const mem = if (p := ptr) std.heap.c_allocator.realloc(p[0..cap], nc) catch @panic("OOM")
                                else std.heap.c_allocator.alloc(Sym, nc) catch @panic("OOM");
                            ptr = mem.ptr;
                            cap = mem.len;
                        }
                        let dst = ptr.?;
                        dst[len] = Sym{ file: file, id: entry.id };
                        len += 1;
                    }
                }
            }
            if (p := ptr) {
                const out = std.heap.c_allocator.alloc(Sym, len) catch @panic("OOM");
                @memcpy(out, p[0..len]);
                std.heap.c_allocator.free(p[0..cap]);
                return OwnedSymList{ items: out };
            }
        }
        return OwnedSymList{};
    }

    fn hasCollisionSpec(file: FileId, items: []const SpecMode): bool {
        for (it of items) {
            if (mod := _.module_of_spec_fn(_.ctx, file, it.spec, it.mode)) {
                if (_.module_links_fn(_.ctx, mod).export_collisions.len > 0) return true;
                if (_.module_links_fn(_.ctx, _.module_value_fn(_.ctx, mod)).export_collisions.len > 0) return true;
            }
        }
        return false;
    }

    fn importsExportCollisions(file: FileId): bool {
        return _.hasCollisionSpec(file, _.file_imports_fn(_.ctx, file)) ||
            _.hasCollisionSpec(file, _.file_exports_fn(_.ctx, file));
    }
}
