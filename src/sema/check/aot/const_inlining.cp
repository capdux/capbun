// Source: bun-v1.5.0 src/sema/check/aot/const_inlining.rs | Eco: standalone
//! Tracks statements in a scope's leading const-local prefix for AOT constant inlining.

pub type StmtId = u32;
pub type Atom = u32;
pub const KNOWN_BUN_BUNDLE: Atom = 1;
pub const FLAG_AMBIENT: u32 = 1;

pub struct IdRange { start: u32 = 0, len: u32 = 0 }
pub enum VarKind: u8 { Var, Let, Const }
pub enum ParentKind: u8 { None, File, Module, FnBody, Stmt, Other }
pub struct ParentRef { kind: ParentKind = .None, id: u32 = 0 }
pub enum StmtKind: u8 {
    Empty, Debugger, Directive, Interface, TypeAlias, ExportAsNamespace, Enum, ImportEquals,
    Var, Fn, Class, Module, Import, ExportNamed, ExportStar, Block, Switch, Other,
}
pub struct VarDeclInfo { kind: VarKind = .Const, has_init: bool = false, flags: u32 = 0, is_ident_pat: bool = false }
pub struct StmtInfo {
    kind: StmtKind = .Other, payload_start: u32 = 0, payload_len: u32 = 0, flags: u32 = 0,
    spec: Atom = 0, type_only: bool = false, has_module_specifier: bool = false, has_body: bool = false,
}
pub struct HirFile {
    body: IdRange = IdRange{}, stmts: []const StmtInfo = [], id_pool: []const StmtId = [],
    var_decls: []const VarDeclInfo = [], module_bodies: []const IdRange = [],
    fn_block_bodies: []const IdRange = [], switch_cases: []const IdRange = [],
    fn ids(list: IdRange): []const StmtId { return _.id_pool[list.start..(list.start + list.len)]; }
}

pub const ParentOfStmtFn = *const fn (*const void!, StmtId) ParentRef;
pub const MakesNsObjFn = *const fn (*const void!, u32) bool;
pub struct BoundView { ctx: *const void!, parent_of_stmt: ParentOfStmtFn, makes_namespace_object: MakesNsObjFn }
pub struct PrefixEntry { stmt: StmtId = 0, in_prefix: bool = false }

pub struct ConstLocalPrefixes {
    ptr: ([*]PrefixEntry)? = null, len_val: usize = 0, cap_val: usize = 0,

    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }

    fn lookup(stmt: StmtId): bool? {
        if (_.len_val == 0) return null;
        if (p := _.ptr) { for (e of unsafe { p[0.._.len_val] }) { if (e.stmt == stmt) return e.in_prefix; } }
        return null;
    }

    fn put(*_, stmt: StmtId, val: bool) {
        if (_.len_val > 0) {
            if (p := _.ptr) {
                let entries = unsafe { p[0.._.len_val] };
                let i: usize = 0;
                while (i < entries.len) : (i += 1) { if (entries[i].stmt == stmt) { entries[i].in_prefix = val; return; } }
            }
        }
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe {
                const mem = std.heap.c_allocator.alloc(PrefixEntry, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old := _.ptr) {
                        std.mem.copyForwards(PrefixEntry, mem[0.._.len_val], old[0.._.len_val]);
                        std.heap.c_allocator.free(old[0.._.cap_val]);
                    }
                }
                _.ptr = mem.ptr; _.cap_val = new_cap;
            }
        }
        if (p := _.ptr) { let slot = unsafe { p[0.._.cap_val] }; slot[_.len_val] = PrefixEntry{ stmt: stmt, in_prefix: val }; }
        _.len_val += 1;
    }

    fn contains(*_, hir: HirFile, bound: BoundView, statement: StmtId): bool {
        if (cached := _.lookup(statement)) return cached;
        const parent = bound.parent_of_stmt(bound.ctx, statement);
        let is_in_prefix = !(parent.kind == .File && hasExportFrom(hir));
        let lists_buf: [16]IdRange = undefined;
        const count = scopeStatementLists(hir, parent, lists_buf[0..]);
        let li: usize = 0;
        while (li < count) : (li += 1) {
            for (visited of hir.ids(lists_buf[li])) {
                is_in_prefix = is_in_prefix && !endsConstLocalPrefix(hir, bound, visited);
                _.put(visited, is_in_prefix);
            }
        }
        if (found := _.lookup(statement)) return found;
        _.put(statement, false);
        return false;
    }
}

fn scopeStatementLists(hir: HirFile, parent: ParentRef, out: []IdRange): usize {
    if (out.len == 0) return 0;
    return switch (parent.kind) {
        .File => blk: { out[0] = hir.body; break :blk 1; },
        .Module => blk: { out[0] = hir.module_bodies[parent.id]; break :blk 1; },
        .FnBody => blk: {
            const b = hir.fn_block_bodies[parent.id];
            if (b.len == 0) break :blk 0;
            out[0] = b; break :blk 1;
        },
        .Stmt => blk: {
            const st = hir.stmts[parent.id];
            if (st.kind == .Block) { out[0] = IdRange{ start: st.payload_start, len: st.payload_len }; break :blk 1; }
            if (st.kind == .Switch) {
                let n: usize = 0;
                for (c of hir.switch_cases[st.payload_start..(st.payload_start + st.payload_len)]) {
                    if (n < out.len) { out[n] = c; n += 1; }
                }
                break :blk n;
            }
            break :blk 0;
        },
        .None, .Other => 0,
    };
}

fn endsConstLocalPrefix(hir: HirFile, bound: BoundView, statement: StmtId): bool {
    const st = hir.stmts[statement];
    return switch (st.kind) {
        .Empty, .Debugger, .Directive, .Interface, .TypeAlias, .ExportAsNamespace, .Enum, .ImportEquals => false,
        .Var => blk: {
            for (d of hir.var_decls[st.payload_start..(st.payload_start + st.payload_len)]) {
                if (d.kind != .Const && d.has_init && (d.flags & FLAG_AMBIENT) == 0 && d.is_ident_pat) break :blk true;
            }
            break :blk false;
        },
        .Fn => st.has_body && (st.flags & FLAG_AMBIENT) == 0,
        .Class => (st.flags & FLAG_AMBIENT) == 0,
        .Module => bound.makes_namespace_object(bound.ctx, st.payload_start),
        .Import => !st.type_only && st.spec != KNOWN_BUN_BUNDLE,
        .ExportNamed, .ExportStar => !st.type_only,
        else => true,
    };
}

fn hasExportFrom(hir: HirFile): bool {
    for (s of hir.ids(hir.body)) {
        const st = hir.stmts[s];
        if (st.kind == .ExportNamed && st.has_module_specifier && !st.type_only) return true;
    }
    return false;
}
