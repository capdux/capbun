// Source: bun-v1.5.0 src/sema/program/code_barrels.rs | Eco: standalone
//! Lazy barrel-file import tracking, demand-driven site waking, and unused-site erasure.

pub type Atom = u32;
pub type SymbolId = u32;
pub type ExprId = u32;
pub type ImportId = u32;
pub type ImportEqualsId = u32;
pub type ExportId = u32;
pub type ExportSpecId = u32;
pub type StmtId = u32;
pub type FileId = u32;

pub const NOT_LOADED: u32 = 0xFFFF_FFFF;
pub const ATOM_NONE: Atom = 0;
pub const ATOM_DEFAULT: Atom = 1;
pub const ATOM_THEN: Atom = 2;

pub enum ImportPhase: u8 { Evaluation, Defer, Source }
pub enum ModuleFormat: u8 { Esm, CommonJs, Unknown }
pub enum DeclaredSideEffects: u8 { None, All, Listed }
pub enum UnOp: u8 { Delete, PreInc, PreDec, PostInc, PostDec, Plus, Minus, BitNot, Not, Typeof, Void }
pub enum FileReqTag: u8 { Unparsed, Waiting, Settled }
pub enum ResKind: u8 { FilePlain, FileHost, NotFound, HostModule, External, Erased, Computed }

pub struct VecList<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn mutSlice(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
        while (nc < needed) nc *= 2;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, item: T) {
        if (_.len_val == _.cap_val) _.reserve(1);
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        unsafe { if (p := _.ptr) return p[_.len_val]; }
        return null;
    }
    fn clear(*_) { _.len_val = 0; }
    fn extendSlice(*_, items: []const T) {
        if (items.len == 0) return;
        _.reserve(items.len);
        for (it of items) _.push(it);
    }
    ~init() {
        unsafe { if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; } }
    }
}

pub struct Asked {
    is_all: bool = false,
    names: VecList<Atom> = VecList<Atom>{},

    static fn all(): Asked { return Asked{ is_all: true }; }
    static fn emptyNames(): Asked { return Asked{ is_all: false }; }
    static fn fromNames(move names: VecList<Atom>): Asked { return Asked{ is_all: false, names: move names }; }
    fn clone(): Asked {
        if (_.is_all) return Asked.all();
        let copy = VecList<Atom>{};
        copy.extendSlice(_.names.slice());
        return Asked{ is_all: false, names: move copy };
    }
    ~init() { _.names.~init(); }
}

pub struct WaitingSite { site: u32 = 0, target: u32? = null }
pub struct ExportSiteEntry { name: Atom = ATOM_NONE, site: u32 = 0 }
pub struct BarrelShape {
    can_wait: VecList<WaitingSite> = VecList<WaitingSite>{},
    exports: VecList<ExportSiteEntry> = VecList<ExportSiteEntry>{},
    ~init() { _.can_wait.~init(); _.exports.~init(); }
}

pub struct ImportRequests {
    asked: VecList<Asked> = VecList<Asked>{},
    barrel: BarrelShape? = null,
    ~init() {
        for (*a of _.asked.mutSlice()) a.~init();
        _.asked.~init();
        if (_.barrel != null) { let b = _.barrel.?; b.~init(); _.barrel = null; }
    }
}

pub struct WaitingBarrel {
    sites: VecList<WaitingSite> = VecList<WaitingSite>{},
    is_waiting: VecList<bool> = VecList<bool>{},
    waiting_count: usize = 0,
    site_of_export: VecList<ExportSiteEntry> = VecList<ExportSiteEntry>{},
    asked: VecList<Asked> = VecList<Asked>{},

    static fn new(move shape: BarrelShape, move asked: VecList<Asked>): WaitingBarrel {
        const count = shape.can_wait.len();
        let waiting = VecList<bool>{};
        waiting.reserve(count);
        let i: usize = 0;
        while (i < count) : (i += 1) waiting.push(true);
        return WaitingBarrel{
            sites: move shape.can_wait, is_waiting: move waiting,
            waiting_count: count, site_of_export: move shape.exports, asked: move asked,
        };
    }

    fn wake(*_, index: usize, woken: *VecList<u32>) {
        let flags = _.is_waiting.mutSlice();
        if (flags[index]) {
            flags[index] = false;
            _.waiting_count -= 1;
            if (t := _.sites.slice()[index].target) woken.push(t);
        }
    }

    fn wakeForName(*_, name: Atom, woken: *VecList<u32>) {
        for (entry of _.site_of_export.slice()) {
            if (entry.name == name) { _.wake(usize(entry.site), woken); return; }
        }
    }

    fn wakeAll(*_, woken: *VecList<u32>) {
        let i: usize = 0;
        while (i < _.sites.len()) : (i += 1) _.wake(i, woken);
    }

    ~init() {
        _.sites.~init(); _.is_waiting.~init(); _.site_of_export.~init();
        for (*a of _.asked.mutSlice()) a.~init();
        _.asked.~init();
    }
}

pub struct FileRequests {
    tag: FileReqTag = .Unparsed,
    unparsed: Asked = Asked.emptyNames(),
    barrel: (*WaitingBarrel!)? = null,

    fn resetToUnparsed(*_, move asked: Asked) { _.clearPayload(); _.tag = .Unparsed; _.unparsed = move asked; }
    fn resetToSettled(*_) { _.clearPayload(); _.tag = .Settled; }
    fn setWaiting(*_, move wb: WaitingBarrel) {
        _.clearPayload();
        const ptr: *WaitingBarrel! = unsafe {
            const p = std.heap.c_allocator.create(WaitingBarrel) catch @panic("OOM");
            p.* = move wb;
            p
        };
        _.barrel = ptr;
        _.tag = .Waiting;
    }
    fn clearPayload(*_) {
        if (_.tag == .Unparsed) { _.unparsed.~init(); _.unparsed = Asked.emptyNames(); }
        else if (_.tag == .Waiting) {
            if (p := _.barrel) { unsafe { p.~init(); std.heap.c_allocator.destroy(p); } _.barrel = null; }
        }
    }
    ~init() { _.clearPayload(); }
}

pub struct PendingAsk { file: u32 = 0, asked: Asked = Asked.emptyNames(), ~init() { _.asked.~init(); } }
pub struct FileWaitingSites { file: u32 = 0, sites: VecList<WaitingSite> = VecList<WaitingSite>{}, ~init() { _.sites.~init(); } }
pub struct LoadCallback { ctx: *!? = null, load: *const fn (*!?, u32, u32) u32 }

pub struct BarrelRequests {
    files: VecList<FileRequests> = VecList<FileRequests>{},

    fn ensureFile(*_, file: u32): usize {
        const index = usize(file);
        while (_.files.len() <= index) _.files.push(FileRequests{});
        return index;
    }

    fn forgetParsedFile(*_, file: u32) {
        const idx = _.ensureFile(file);
        _.files.mutSlice()[idx].resetToUnparsed(Asked.all());
    }

    fn forgetFoldedFile(*_, file: u32) {
        const idx = _.ensureFile(file);
        let fs = _.files.mutSlice();
        if (fs[idx].tag == .Waiting) {
            if (bptr := fs[idx].barrel) {
                let awake = VecList<ExportSiteEntry>{};
                const exp_slice = unsafe { bptr.site_of_export.slice() };
                const wait_slice = unsafe { bptr.is_waiting.slice() };
                for (entry of exp_slice) { if (!wait_slice[usize(entry.site)]) awake.push(entry); }
                let aslice = awake.mutSlice();
                let i: usize = 1;
                while (i < aslice.len) : (i += 1) {
                    const key = aslice[i];
                    let j = i;
                    while (j > 0 && aslice[j - 1].site > key.site) { aslice[j] = aslice[j - 1]; j -= 1; }
                    aslice[j] = key;
                }
                let names = VecList<Atom>{};
                names.reserve(aslice.len);
                for (entry of aslice) names.push(entry.name);
                fs[idx].resetToUnparsed(Asked.fromNames(move names));
                return;
            }
        }
        fs[idx].resetToUnparsed(Asked.all());
    }

    fn addParsedFile(*_, file: u32, move requests: ImportRequests, cb: LoadCallback) {
        const idx = _.ensureFile(file);
        let fs = _.files.mutSlice();
        std.debug.assert(fs[idx].tag == .Unparsed);
        let asked_of_file = fs[idx].unparsed.clone();
        fs[idx].resetToSettled();

        let pending = VecList<PendingAsk>{};
        pending.reserve(requests.asked.len() + 1);
        if (requests.barrel == null) {
            let target: u32 = 0;
            for (a of requests.asked.slice()) {
                pending.push(PendingAsk{ file: cb.load(cb.ctx, file, target), asked: a.clone() });
                target += 1;
            }
            _.ask(*pending, cb);
            for (*p of pending.mutSlice()) p.~init();
            return;
        }
        let shape = requests.barrel.?;
        requests.barrel = null;
        const asked_len = requests.asked.len();
        let is_waiting = VecList<bool>{};
        is_waiting.reserve(asked_len);
        let wi: usize = 0;
        while (wi < asked_len) : (wi += 1) is_waiting.push(false);
        let iw = is_waiting.mutSlice();
        for (site of shape.can_wait.slice()) { if (t := site.target) iw[usize(t)] = true; }
        let ti: usize = 0;
        while (ti < asked_len) : (ti += 1) {
            if (!iw[ti]) {
                pending.push(PendingAsk{ file: cb.load(cb.ctx, file, u32(ti)), asked: requests.asked.slice()[ti].clone() });
            }
        }
        let asked_copy = VecList<Asked>{};
        asked_copy.reserve(asked_len);
        for (a of requests.asked.slice()) asked_copy.push(a.clone());
        const wb = WaitingBarrel.new(move shape, move asked_copy);
        _.files.mutSlice()[idx].setWaiting(move wb);
        pending.push(PendingAsk{ file: file, asked: move asked_of_file });
        _.ask(*pending, cb);
        for (*p of pending.mutSlice()) p.~init();
    }

    fn ask(*_, pending: *VecList<PendingAsk>, cb: LoadCallback) {
        let woken = VecList<u32>{};
        while (item := pending.pop()) {
            const idx = _.ensureFile(item.file);
            let fs = _.files.mutSlice();
            if (fs[idx].tag == .Settled) continue;
            if (fs[idx].tag == .Unparsed) {
                if (!fs[idx].unparsed.is_all) {
                    if (item.asked.is_all) { fs[idx].unparsed.~init(); fs[idx].unparsed = Asked.all(); }
                    else fs[idx].unparsed.names.extendSlice(item.asked.names.slice());
                }
                continue;
            }
            if (bptr := fs[idx].barrel) {
                woken.clear();
                if (item.asked.is_all) unsafe { bptr.wakeAll(*woken); }
                else {
                    for (name of item.asked.names.slice()) unsafe { bptr.wakeForName(name, *woken); }
                }
                for (target of woken.slice()) {
                    const loaded = cb.load(cb.ctx, item.file, target);
                    const a_clone = unsafe { bptr.asked.slice()[usize(target)].clone() };
                    pending.push(PendingAsk{ file: loaded, asked: move a_clone });
                }
                if (unsafe { bptr.waiting_count } == 0) fs[idx].resetToSettled();
            }
        }
    }

    fn collectWaiting(*_): VecList<FileWaitingSites> {
        let out = VecList<FileWaitingSites>{};
        let i: usize = 0;
        const fs = _.files.slice();
        while (i < fs.len) : (i += 1) {
            if (fs[i].tag == .Waiting) {
                if (bptr := fs[i].barrel) {
                    let ws = VecList<WaitingSite>{};
                    const sites = unsafe { bptr.sites.slice() };
                    const flags = unsafe { bptr.is_waiting.slice() };
                    let j: usize = 0;
                    while (j < sites.len) : (j += 1) { if (flags[j]) ws.push(sites[j]); }
                    out.push(FileWaitingSites{ file: u32(i), sites: move ws });
                }
            }
        }
        return out;
    }

    ~init() { for (*f of _.files.mutSlice()) f.~init(); _.files.~init(); }
}

pub struct SymbolSet {
    has: VecList<bool> = VecList<bool>{},
    static fn forCount(count: usize): SymbolSet {
        let h = VecList<bool>{};
        h.reserve(count);
        let i: usize = 0;
        while (i < count) : (i += 1) h.push(false);
        return SymbolSet{ has: move h };
    }
    fn set(*_, symbol: SymbolId, is_inside: bool) {
        const idx = usize(symbol);
        while (_.has.len() <= idx) _.has.push(false);
        let hs = _.has.mutSlice();
        hs[idx] = is_inside;
    }
    fn contains(symbol: SymbolId): bool {
        const idx = usize(symbol);
        return idx < _.has.len() && _.has.slice()[idx];
    }
    ~init() { _.has.~init(); }
}

pub struct BindingAtom { sym: SymbolId = 0, atom: Atom = ATOM_NONE }

pub struct ObjectReads {
    names: VecList<Atom> = VecList<Atom>{},
    names_of_bindings: VecList<BindingAtom> = VecList<BindingAtom>{},
    holders: VecList<SymbolId> = VecList<SymbolId>{},

    fn add(*_, other: ObjectReads) {
        _.names.extendSlice(other.names.slice());
        _.names_of_bindings.extendSlice(other.names_of_bindings.slice());
        _.holders.extendSlice(other.holders.slice());
    }
    ~init() { _.names.~init(); _.names_of_bindings.~init(); _.holders.~init(); }
}

pub struct SymAtomsEntry { sym: SymbolId = 0, atoms: VecList<Atom> = VecList<Atom>{}, ~init() { _.atoms.~init(); } }
pub struct HolderReadsEntry {
    sym: SymbolId = 0,
    reads: ObjectReads? = null,
    ~init() { if (_.reads != null) { let r = _.reads.?; r.~init(); _.reads = null; } }
}

pub struct ImportUses {
    members_read: VecList<SymAtomsEntry> = VecList<SymAtomsEntry>{},
    used_otherwise: SymbolSet = SymbolSet{},
    exported: SymbolSet = SymbolSet{},
    reads_of_sites: VecList<ObjectReads?> = VecList<ObjectReads?>{},
    holders: VecList<HolderReadsEntry> = VecList<HolderReadsEntry>{},
    mentioned: SymbolSet = SymbolSet{},

    fn addMemberRead(*_, sym: SymbolId, name: Atom) {
        for (*e of _.members_read.mutSlice()) { if (e.sym == sym) { e.atoms.push(name); return; } }
        let atoms = VecList<Atom>{};
        atoms.push(name);
        _.members_read.push(SymAtomsEntry{ sym: sym, atoms: move atoms });
    }
    fn getMembersRead(sym: SymbolId): ([]const Atom)? {
        for (e of _.members_read.slice()) { if (e.sym == sym) return e.atoms.slice(); }
        return null;
    }
    fn hasMembersRead(sym: SymbolId): bool { return _.getMembersRead(sym) != null; }
    fn findHolderIndex(sym: SymbolId): usize? {
        let i: usize = 0;
        const hs = _.holders.slice();
        while (i < hs.len) : (i += 1) { if (hs[i].sym == sym) return i; }
        return null;
    }
    fn ensureHolder(*_, sym: SymbolId): usize {
        if (idx := _.findHolderIndex(sym)) return idx;
        _.holders.push(HolderReadsEntry{ sym: sym, reads: ObjectReads{} });
        return _.holders.len() - 1;
    }
    ~init() {
        for (*e of _.members_read.mutSlice()) e.~init();
        _.members_read.~init(); _.used_otherwise.~init(); _.exported.~init();
        for (*r of _.reads_of_sites.mutSlice()) { if (r.* != null) { let inner = r.*.?; inner.~init(); r.* = null; } }
        _.reads_of_sites.~init();
        for (*h of _.holders.mutSlice()) h.~init();
        _.holders.~init(); _.mentioned.~init();
    }
}

pub struct MemberNames { module_exports: Atom = ATOM_NONE, all: Atom = ATOM_NONE, catch_atom: Atom = ATOM_NONE, finally_atom: Atom = ATOM_NONE }
pub union(enum) ImportSiteKind { Import: ImportId, ExportFrom: ExportId, ExportStar: StmtId, ImportCall: ExprId, Require: ExprId, ImportMetaRequire: ExprId, Other: void }
pub union(enum) ExportOrigin { DefinedHere: void, Site: ImportSiteKind, NoValue: void }
pub union(enum) Binding { Symbol: SymbolId, Other: void }
pub union(enum) Decl { ImportDefault: ImportId, ImportNamespace: ImportId, ImportSpec: u32, ExportSpec: ExportSpecId, ExportStarAs: StmtId, Var: u32, Fn: u32, Class: u32, Enum: u32, Module: u32, ImportEquals: ImportEqualsId, ExportExpr: u32, Other: void }
pub union(enum) ExprKind { Ident: Atom, AssignTarget: ExprId, UnaryOp: UnOp, Other: void }
pub struct ImportInfo { phase: ImportPhase = .Evaluation, default_atom: Atom = ATOM_NONE, namespace_atom: Atom = ATOM_NONE, type_only: bool = false, named_specs: []const u32 = [] }
pub struct ImportSpecInfo { import_id: ImportId = 0, type_only: bool = false, imported: Atom = ATOM_NONE }
pub struct ExportSpecInfo { export_id: ExportId = 0, type_only: bool = false, local: Atom = ATOM_NONE }
pub struct ExportInfo { type_only: bool = false, has_module_specifier: bool = false, items: []const ExportSpecId = [] }
pub struct SymBinding { sym: SymbolId = 0, imported: Atom? = null }
pub struct ExportTableEntry { name: Atom = ATOM_NONE, exported: SymbolId = 0 }

pub struct SummaryHost {
    ctx: *!? = null,
    symbol_count: *const fn (*!?) usize,
    expr_count: *const fn (*!?) u32,
    import_count: *const fn (*!?) u32,
    import_equals_count: *const fn (*!?) u32,
    export_spec_count: *const fn (*!?) u32,
    import_site_count: *const fn (*!?) usize,
    import_site_kind: *const fn (*!?, usize) ImportSiteKind,
    import_site_index: *const fn (*!?, ImportSiteKind) usize?,
    symbol_decls: *const fn (*!?, SymbolId) []const Decl,
    declared_symbol: *const fn (*!?, Decl) SymbolId,
    is_unused_import_symbol: *const fn (*!?, SymbolId) bool,
    has_runtime_value: *const fn (*!?, SymbolId) bool,
    parent_expr: *const fn (*!?, ExprId) ExprId?,
    expr_kind: *const fn (*!?, ExprId) ExprKind,
    is_evaluated_ident: *const fn (*!?, ExprId) bool,
    is_dead_expr: *const fn (*!?, ExprId) bool,
    expr_binding: *const fn (*!?, ExprId) Binding,
    find_member_read_from: *const fn (*!?, ExprId) Atom?,
    find_reads_of_site: *const fn (*!?, usize) ObjectReads?,
    find_reads_of_mention: *const fn (*!?, ExprId) ObjectReads?,
    import_info: *const fn (*!?, ImportId) ImportInfo,
    import_spec_info: *const fn (*!?, u32) ImportSpecInfo,
    export_spec_info: *const fn (*!?, ExportSpecId) ExportSpecInfo,
    export_info: *const fn (*!?, ExportId) ExportInfo,
    entity_root_binding: *const fn (*!?, ImportEqualsId) Binding,
    implicit_reference_bindings: *const fn (*!?) []const Binding,
    exported_binding: *const fn (*!?, ExportSpecId) Binding,
    exported_variable_exists: *const fn (*!?, Decl) bool,
    file_exports: *const fn (*!?) []const ExportTableEntry,
}

pub struct Summary {
    host: SummaryHost,
    names: MemberNames = MemberNames{},
    uses: ImportUses = ImportUses{},
    runs_all_that_is_loaded: bool = false,

    fn findImport(local: SymbolId): ImportId? {
        for (d of _.host.symbol_decls(_.host.ctx, local)) {
            const imp: ImportId = switch (d) {
                .ImportDefault i => i,
                .ImportNamespace i => i,
                .ImportSpec sp => _.host.import_spec_info(_.host.ctx, sp).import_id,
                else => continue,
            };
            if (_.host.declared_symbol(_.host.ctx, d) == local) return imp;
        }
        return null;
    }

    fn isImport(local: SymbolId, answers: []i8): bool {
        const idx = usize(local);
        if (idx < answers.len) {
            if (answers[idx] >= 0) return answers[idx] == 1;
            const res = _.findImport(local) != null;
            answers[idx] = if (res) 1 else 0;
            return res;
        }
        return _.findImport(local) != null;
    }

    fn hasValue(symbol: SymbolId): bool {
        return !_.host.is_unused_import_symbol(_.host.ctx, symbol) && _.host.has_runtime_value(_.host.ctx, symbol);
    }

    fn isOnlyRead(member: ExprId): bool {
        const p_opt = _.host.parent_expr(_.host.ctx, member);
        if (p_opt == null) return true;
        return switch (_.host.expr_kind(_.host.ctx, p_opt.?)) {
            .AssignTarget t => t != member,
            .UnaryOp op => switch (op) {
                .Delete => false, .PreInc => false, .PreDec => false, .PostInc => false, .PostDec => false,
                else => true,
            },
            else => true,
        };
    }

    fn collectUses(*_, is_every_import_followed: bool) {
        const sym_count = _.host.symbol_count(_.host.ctx);
        const site_count = _.host.import_site_count(_.host.ctx);
        let uses = ImportUses{};
        uses.used_otherwise = SymbolSet.forCount(sym_count);
        uses.exported = SymbolSet.forCount(sym_count);
        uses.reads_of_sites.reserve(site_count);
        let holders = VecList<SymbolId>{};
        let has_binding_reads = false;
        let si: usize = 0;
        while (si < site_count) : (si += 1) {
            const r_opt = _.host.find_reads_of_site(_.host.ctx, si);
            if (r := r_opt) {
                holders.extendSlice(r.holders.slice());
                if (!r.names_of_bindings.isEmpty()) has_binding_reads = true;
            }
            uses.reads_of_sites.push(r_opt);
        }
        const follows_bindings = !holders.isEmpty() || has_binding_reads;
        let has_ns_import = false;
        const icount = _.host.import_count(_.host.ctx);
        let ii: ImportId = 0;
        while (ii < icount) : (ii += 1) {
            const info = _.host.import_info(_.host.ctx, ii);
            if (info.namespace_atom != ATOM_NONE && !info.type_only) { has_ns_import = true; break; }
        }
        if (is_every_import_followed || follows_bindings || has_ns_import) {
            let is_first_pass = true;
            if (follows_bindings) uses.mentioned = SymbolSet.forCount(sym_count);
            let followed = SymbolSet.forCount(sym_count);
            let imports_known = VecList<i8>{};
            imports_known.reserve(sym_count);
            let ik: usize = 0;
            while (ik < sym_count) : (ik += 1) imports_known.push(-1);

            const ecount = _.host.expr_count(_.host.ctx);
            while (is_first_pass || !holders.isEmpty()) {
                for (h of holders.slice()) { * = uses.ensureHolder(h); followed.set(h, true); }
                let found = VecList<SymbolId>{};
                let mention: ExprId = 0;
                while (mention < ecount) : (mention += 1) {
                    const is_ident = switch (_.host.expr_kind(_.host.ctx, mention)) { .Ident _ => true, else => false };
                    if (!is_ident || !_.host.is_evaluated_ident(_.host.ctx, mention) || _.host.is_dead_expr(_.host.ctx, mention)) continue;
                    const sym = switch (_.host.expr_binding(_.host.ctx, mention)) { .Symbol s => s, .Other => continue };
                    if (is_first_pass && follows_bindings) uses.mentioned.set(sym, true);
                    if (followed.contains(sym)) {
                        const hidx = uses.ensureHolder(sym);
                        if (reads := _.host.find_reads_of_mention(_.host.ctx, mention)) {
                            found.extendSlice(reads.holders.slice());
                            let hs = uses.holders.mutSlice();
                            if (hs[hidx].reads != null) {
                                let cur_r = hs[hidx].reads.?;
                                cur_r.add(reads);
                                hs[hidx].reads = move cur_r;
                            }
                        } else {
                            let hs = uses.holders.mutSlice();
                            if (hs[hidx].reads != null) { let old_r = hs[hidx].reads.?; old_r.~init(); hs[hidx].reads = null; }
                        }
                    } else if (is_first_pass && _.isImport(sym, imports_known.mutSlice())) {
                        if (name := _.host.find_member_read_from(_.host.ctx, mention)) uses.addMemberRead(sym, name)
                        else uses.used_otherwise.set(sym, true);
                    }
                }
                for (h of holders.slice()) followed.set(h, false);
                holders.clear();
                for (f of found.slice()) { if (uses.findHolderIndex(f) == null) holders.push(f); }
                is_first_pass = false;
            }
            const ie_count = _.host.import_equals_count(_.host.ctx);
            let ie: ImportEqualsId = 0;
            while (ie < ie_count) : (ie += 1) {
                switch (_.host.entity_root_binding(_.host.ctx, ie)) { .Symbol s => uses.used_otherwise.set(s, true), .Other => {} }
            }
            for (imp_b of _.host.implicit_reference_bindings(_.host.ctx)) {
                switch (imp_b) { .Symbol s => uses.used_otherwise.set(s, true), .Other => {} }
            }
            const es_count = _.host.export_spec_count(_.host.ctx);
            let es: ExportSpecId = 0;
            while (es < es_count) : (es += 1) {
                const esp = _.host.export_spec_info(_.host.ctx, es);
                if (!_.host.export_info(_.host.ctx, esp.export_id).has_module_specifier) {
                    switch (_.host.exported_binding(_.host.ctx, es)) { .Symbol s => uses.exported.set(s, true), .Other => {} }
                }
            }
        }
        _.uses.~init();
        _.uses = move uses;
    }

    fn isEvaluated(symbol: SymbolId): bool {
        return _.uses.used_otherwise.contains(symbol) || _.uses.hasMembersRead(symbol);
    }

    fn bindingsOf(imp: ImportId): VecList<SymBinding> {
        const node = _.host.import_info(_.host.ctx, imp);
        let bindings = VecList<SymBinding>{};
        bindings.reserve(node.named_specs.len + 2);
        if (node.default_atom != ATOM_NONE) {
            const sym = _.host.declared_symbol(_.host.ctx, Decl{ ImportDefault: imp });
            if (_.hasValue(sym)) bindings.push(SymBinding{ sym: sym, imported: ATOM_DEFAULT });
        }
        if (node.namespace_atom != ATOM_NONE) {
            const sym = _.host.declared_symbol(_.host.ctx, Decl{ ImportNamespace: imp });
            if (_.hasValue(sym)) bindings.push(SymBinding{ sym: sym, imported: null });
        }
        for (sp of node.named_specs) {
            const info = _.host.import_spec_info(_.host.ctx, sp);
            if (!info.type_only) {
                const sym = _.host.declared_symbol(_.host.ctx, Decl{ ImportSpec: sp });
                if (_.hasValue(sym)) bindings.push(SymBinding{ sym: sym, imported: info.imported });
            }
        }
        return bindings;
    }

    fn findMembersRead(symbol: SymbolId): ([]const Atom)? {
        if (_.uses.used_otherwise.contains(symbol) || _.uses.exported.contains(symbol)) return null;
        if (ms := _.uses.getMembersRead(symbol)) return ms;
        let e: [0]Atom = undefined;
        return e[0..0];
    }

    fn askedByImport(imp: ImportId): Asked {
        const info = _.host.import_info(_.host.ctx, imp);
        const follows_members = info.phase == .Evaluation && !_.runs_all_that_is_loaded;
        const bindings = _.bindingsOf(imp);
        let names = VecList<Atom>{};
        names.reserve(bindings.len());
        for (b of bindings.slice()) {
            if (n := b.imported) { names.push(n); continue; }
            if (follows_members) {
                if (members := _.findMembersRead(b.sym)) { names.extendSlice(members); continue; }
            }
            return Asked.all();
        }
        return Asked.fromNames(move names);
    }

    fn addNamesRead(reads: ObjectReads, names: *VecList<Atom>, followed: *VecList<SymbolId>): bool {
        names.extendSlice(reads.names.slice());
        for (nb of reads.names_of_bindings.slice()) {
            if (_.uses.mentioned.contains(nb.sym) || _.uses.exported.contains(nb.sym) || _.uses.used_otherwise.contains(nb.sym)) {
                names.push(nb.atom);
            }
        }
        for (holder of reads.holders.slice()) {
            let already = false;
            for (f of followed.slice()) { if (f == holder) { already = true; break; } }
            if (already) continue;
            followed.push(holder);
            if (_.uses.exported.contains(holder) || _.uses.used_otherwise.contains(holder)) return false;
            if (hidx := _.uses.findHolderIndex(holder)) {
                const entry = _.uses.holders.slice()[hidx];
                if (hr := entry.reads) { if (!_.addNamesRead(hr, names, followed)) return false; }
                else return false;
            }
        }
        return true;
    }

    fn askedByCall(site: usize, read_by_call: Atom): Asked {
        const rs = _.uses.reads_of_sites.slice();
        if (site >= rs.len || rs[site] == null) return Asked.all();
        const reads = rs[site].?;
        let names = VecList<Atom>{};
        names.push(read_by_call);
        let followed = VecList<SymbolId>{};
        if (_.addNamesRead(reads, *names, *followed)) return Asked.fromNames(move names);
        return Asked.all();
    }

    fn askedBy(index: usize): Asked {
        return switch (_.host.import_site_kind(_.host.ctx, index)) {
            .Import imp => _.askedByImport(imp),
            .ExportFrom exp => {
                const info = _.host.export_info(_.host.ctx, exp);
                let names = VecList<Atom>{};
                for (sp of info.items) {
                    const item = _.host.export_spec_info(_.host.ctx, sp);
                    if (!item.type_only) names.push(item.local);
                }
                return Asked.fromNames(move names);
            },
            .ImportCall _ => _.askedByCall(index, ATOM_THEN),
            .Require _ => _.askedByCall(index, _.names.module_exports),
            .ImportMetaRequire _ => _.askedByCall(index, _.names.module_exports),
            else => Asked.all(),
        };
    }

    fn originOfSpecifier(specifier: ExportSpecId): ExportOrigin {
        const item = _.host.export_spec_info(_.host.ctx, specifier);
        const exp = _.host.export_info(_.host.ctx, item.export_id);
        if (item.type_only || exp.type_only) return ExportOrigin{ NoValue: {} };
        if (exp.has_module_specifier) return ExportOrigin{ Site: ImportSiteKind{ ExportFrom: item.export_id } };
        return switch (_.host.exported_binding(_.host.ctx, specifier)) {
            .Symbol local => {
                if (imp := _.findImport(local)) return ExportOrigin{ Site: ImportSiteKind{ Import: imp } };
                if (_.host.has_runtime_value(_.host.ctx, local)) return ExportOrigin{ DefinedHere: {} };
                return ExportOrigin{ NoValue: {} };
            },
            .Other => ExportOrigin{ NoValue: {} },
        };
    }

    fn originOfDeclaration(declaration: Decl): ExportOrigin {
        return switch (declaration) {
            .ExportSpec sp => _.originOfSpecifier(sp),
            .ExportStarAs st => ExportOrigin{ Site: ImportSiteKind{ ExportStar: st } },
            .Var _ => if (_.host.exported_variable_exists(_.host.ctx, declaration)) ExportOrigin{ DefinedHere: {} } else ExportOrigin{ NoValue: {} },
            .Fn _ => if (_.host.exported_variable_exists(_.host.ctx, declaration)) ExportOrigin{ DefinedHere: {} } else ExportOrigin{ NoValue: {} },
            .Class _ => if (_.host.exported_variable_exists(_.host.ctx, declaration)) ExportOrigin{ DefinedHere: {} } else ExportOrigin{ NoValue: {} },
            .Enum _ => if (_.host.exported_variable_exists(_.host.ctx, declaration)) ExportOrigin{ DefinedHere: {} } else ExportOrigin{ NoValue: {} },
            .Module _ => if (_.host.exported_variable_exists(_.host.ctx, declaration)) ExportOrigin{ DefinedHere: {} } else ExportOrigin{ NoValue: {} },
            .ImportEquals _ => if (_.host.exported_variable_exists(_.host.ctx, declaration)) ExportOrigin{ DefinedHere: {} } else ExportOrigin{ NoValue: {} },
            .ExportExpr _ => if (_.host.exported_variable_exists(_.host.ctx, declaration)) ExportOrigin{ DefinedHere: {} } else ExportOrigin{ NoValue: {} },
            else => ExportOrigin{ NoValue: {} },
        };
    }

    fn canWait(kind: ImportSiteKind): bool {
        return switch (kind) {
            .ExportFrom _ => true,
            .ExportStar _ => true,
            .Import imp => {
                if (_.host.import_info(_.host.ctx, imp).phase != .Evaluation) return false;
                const bindings = _.bindingsOf(imp);
                for (b of bindings.slice()) {
                    if (!_.uses.exported.contains(b.sym) || _.isEvaluated(b.sym)) return false;
                }
                return true;
            },
            else => false,
        };
    }

    fn findBarrelShape(waiting_sites: []const WaitingSite?): BarrelShape? {
        let shape = BarrelShape{};
        let place_state = VecList<i32>{};
        place_state.reserve(waiting_sites.len);
        let pi: usize = 0;
        while (pi < waiting_sites.len) : (pi += 1) place_state.push(-2);
        let ps = place_state.mutSlice();

        for (entry of _.host.file_exports(_.host.ctx)) {
            let origin: ImportSiteKind? = null;
            for (d of _.host.symbol_decls(_.host.ctx, entry.exported)) {
                switch (_.originOfDeclaration(d)) {
                    .DefinedHere => return null,
                    .Site kind => { if (origin == null) origin = kind; },
                    .NoValue => {},
                }
            }
            if (origin == null) continue;
            const orig = origin.?;
            const site_opt = _.host.import_site_index(_.host.ctx, orig);
            if (site_opt == null) return null;
            const site = site_opt.?;
            if (ps[site] == -2) {
                if (w := waiting_sites[site]) {
                    if (_.canWait(orig)) { shape.can_wait.push(w); ps[site] = i32(shape.can_wait.len() - 1); }
                    else ps[site] = -1;
                } else ps[site] = -1;
            }
            if (ps[site] >= 0) shape.exports.push(ExportSiteEntry{ name: entry.name, site: u32(ps[site]) });
        }
        if (shape.can_wait.isEmpty()) return null;
        return shape;
    }

    ~init() { _.uses.~init(); }
}

pub struct SiteResInfo { kind: ResKind = .Erased, file_count: usize = 0, all_free_of_side_effects: bool = true, any_found_with_side_effects: bool = false }
pub struct SummarizeInputs {
    target_count: usize = 0,
    has_eval_scopes: bool = false,
    side_effects: DeclaredSideEffects = .All,
    key_free_of_side_effects: bool = false,
    module_format: ModuleFormat = .Unknown,
    is_default_loader: bool = true,
    is_entry_point: bool = false,
    ignores_declared_side_effects: bool = false,
    names: MemberNames = MemberNames{},
    resolutions: []const SiteResInfo = [],
}

pub fn summarizeRequests(host: SummaryHost, inp: SummarizeInputs): ImportRequests {
    const site_count = host.import_site_count(host.ctx);
    if (site_count == 0 || inp.has_eval_scopes) {
        let all_asked = VecList<Asked>{};
        all_asked.reserve(inp.target_count);
        let i: usize = 0;
        while (i < inp.target_count) : (i += 1) all_asked.push(Asked.all());
        return ImportRequests{ asked: move all_asked, barrel: null };
    }
    const lists_se = inp.side_effects == .Listed;
    const no_se = inp.side_effects == .None || (lists_se && inp.key_free_of_side_effects);
    const may_be_barrel = no_se && inp.module_format == .Esm && inp.is_default_loader && !inp.is_entry_point;

    let summary = Summary{ host: host, names: inp.names, runs_all_that_is_loaded: inp.ignores_declared_side_effects };
    summary.collectUses(may_be_barrel);

    let asked = VecList<Asked>{};
    asked.reserve(inp.target_count);
    let waiting_sites = VecList<WaitingSite?>{};
    waiting_sites.reserve(site_count);

    let idx: usize = 0;
    while (idx < inp.resolutions.len) : (idx += 1) {
        const res = inp.resolutions[idx];
        const has_target = res.kind == .FilePlain || res.kind == .NotFound;
        const target: u32? = if (res.kind == .FilePlain) u32(asked.len()) else null;
        const may_wait = !may_be_barrel || !lists_se || res.all_free_of_side_effects;
        if (has_target && may_wait) waiting_sites.push(WaitingSite{ site: u32(idx), target: target })
        else waiting_sites.push(null);
        if (res.file_count > 0) {
            const asked_by_site = if (res.any_found_with_side_effects) Asked.all() else summary.askedBy(idx);
            let k: usize = 0;
            while (k < res.file_count) : (k += 1) asked.push(asked_by_site.clone());
        }
    }
    std.debug.assert(asked.len() <= inp.target_count);
    while (asked.len() < inp.target_count) asked.push(Asked.all());
    const barrel = if (may_be_barrel) summary.findBarrelShape(waiting_sites.slice()) else null;
    return ImportRequests{ asked: move asked, barrel: barrel };
}

pub struct LoadedCodeState {
    resolutions: VecList<SiteResInfo> = VecList<SiteResInfo>{},
    implied_is_file: VecList<bool> = VecList<bool>{},
    targets: VecList<u32> = VecList<u32>{},
    reindexed: bool = false,
    fn indexTargetsBySpecifier(*_) { _.reindexed = true; }
    ~init() { _.resolutions.~init(); _.implied_is_file.~init(); _.targets.~init(); }
}

pub fn eraseWaitingSites(code: *LoadedCodeState, loaded_targets: *VecList<u32>, waiting: []const WaitingSite) {
    std.debug.assert(code.targets.len() == loaded_targets.len());
    const lt = loaded_targets.slice();
    let res = code.resolutions.mutSlice();
    for (it of waiting) {
        if (t := it.target) std.debug.assert(lt[usize(t)] == NOT_LOADED);
        res[usize(it.site)].kind = .Erased;
    }
    retainLoadedTargets(code, loaded_targets);
}

pub fn eraseImportsNotFollowed(code: *LoadedCodeState, loaded_targets: *VecList<u32>) {
    std.debug.assert(code.targets.len() == loaded_targets.len());
    let lt = loaded_targets.mutSlice();
    let next_target: usize = 0;
    for (*res of code.resolutions.mutSlice()) {
        const end = next_target + res.file_count;
        let has_not_loaded = false;
        let i = next_target;
        while (i < end) : (i += 1) { if (lt[i] == NOT_LOADED) { has_not_loaded = true; break; } }
        if (has_not_loaded) {
            res.kind = .Erased;
            let j = next_target;
            while (j < end) : (j += 1) lt[j] = NOT_LOADED;
        }
        next_target = end;
    }
    let imp = code.implied_is_file.mutSlice();
    let iw: usize = 0;
    let ir: usize = 0;
    while (ir < imp.len) : (ir += 1) {
        const has_file = imp[ir];
        if (has_file) next_target += 1;
        if (!has_file || lt[next_target - 1] != NOT_LOADED) { imp[iw] = imp[ir]; iw += 1; }
    }
    code.implied_is_file.len_val = iw;
    std.debug.assert(next_target == loaded_targets.len());
    retainLoadedTargets(code, loaded_targets);
}

fn retainLoadedTargets(code: *LoadedCodeState, loaded_targets: *VecList<u32>) {
    let tslice = code.targets.mutSlice();
    let lslice = loaded_targets.mutSlice();
    let w: usize = 0;
    let r: usize = 0;
    while (r < lslice.len) : (r += 1) {
        if (lslice[r] != NOT_LOADED) { tslice[w] = tslice[r]; lslice[w] = lslice[r]; w += 1; }
    }
    code.targets.len_val = w;
    loaded_targets.len_val = w;
    code.indexTargetsBySpecifier();
}
