// Source: bun-v1.5.0 src/sema/bind/runtime/duplicate_names.rs | Eco: standalone
//! Detects duplicate private class member names and duplicate module export names.

pub type Atom = u32;
pub type MemberId = u32;
pub type StmtId = u32;
pub type PatId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type EnumId = u32;
pub type ModuleId = u32;
pub type ImportEqualsId = u32;
pub type SymbolId = u32;

pub const ATOM_NONE: Atom = 0;
pub const ATOM_DEFAULT: Atom = 1;
pub const SYMBOL_NONE: SymbolId = 0xFFFF_FFFF;
pub const FLAG_STATIC: u32 = 1 << 0;
pub const FLAG_AMBIENT: u32 = 1 << 1;
pub const FLAG_EXPORT: u32 = 1 << 2;
pub const FLAG_DEFAULT: u32 = 1 << 3;
pub const RARE_NOTABLE_CLASS_MEMBER: u32 = 1 << 0;

pub enum MemberKind: u8 { Property, Method, Getter, Setter, Other }

pub union(enum) Decl {
    Member: MemberId,
    ExportSpec: u32,
    ExportStarAs: StmtId,
    ExportExpr: StmtId,
    Var: PatId,
    Fn: FnId,
    Class: ClassId,
    Enum: EnumId,
    Module: ModuleId,
    ImportEquals: ImportEqualsId,
}

pub struct EarlyRedeclaration { earlier: Decl, later: Decl }
pub struct MemberInfo { kind: MemberKind = .Other, flags: u32 = 0, private_name: Atom = ATOM_NONE, has_fn_body: bool = true, has_func: bool = false }
pub struct ClassInfo { flags: u32 = 0, has_scope: bool = true, members: []const MemberId = [] }
pub struct ExportSpecInfo { spec_id: u32, exported: Atom }
pub struct VarDeclInfo { flags: u32, pat: PatId }
pub struct PatName { pat: PatId, name: Atom }
struct PrivateEntry { name: Atom, first: MemberId, count: u32 }
struct ExportEntry { name: Atom, decl: Decl, symbol: SymbolId }

pub union(enum) StmtKind {
    ExportNamed: []const ExportSpecInfo,
    ExportStar: Atom,
    ExportDefault: void,
    Var: []const VarDeclInfo,
    Fn: FnId,
    Class: ClassId,
    Enum: EnumId,
    Module: ModuleId,
    ImportEquals: ImportEqualsId,
    Other: void,
}

pub struct RedeclList {
    ptr: ([*]EarlyRedeclaration!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn slice(): []const EarlyRedeclaration {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]EarlyRedeclaration = undefined;
        return empty[0..0];
    }
    fn push(*_, item: EarlyRedeclaration) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr)
                    std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else
                    std.heap.c_allocator.alloc(EarlyRedeclaration, nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub struct DuplicateContext {
    ctx: *!? = null,
    rare_syntax: u32 = 0,
    has_module_syntax: bool = false,
    classes: []const ClassInfo = [],
    members: []const MemberInfo = [],
    body: []const StmtId = [],
    stmt_kind: *const fn (*!?, StmtId) StmtKind,
    decl_name: *const fn (*!?, Decl) Atom,
    pat_names: *const fn (*!?, PatId) []const PatName,
    creates_binding: *const fn (*!?, Decl) bool,
    modifier_flags: *const fn (*!?, Decl) u32,
    declaration_symbol: *const fn (*!?, Decl) SymbolId,
}

fn is_accessor_pair(first: MemberInfo, second: MemberInfo): bool {
    const pair = (first.kind == .Getter && second.kind == .Setter) ||
        (first.kind == .Setter && second.kind == .Getter);
    return pair && ((first.flags & FLAG_STATIC) != 0) == ((second.flags & FLAG_STATIC) != 0);
}

fn is_signature(member: MemberInfo): bool { return member.has_func && !member.has_fn_body; }
fn decl_merges(decl: Decl): bool { return match (decl) { .Module _ => true, .Enum _ => true, else => false }; }

pub struct DuplicateNames {
    source: DuplicateContext,
    redeclarations: RedeclList = RedeclList{},

    fn check_private_names(*_) {
        if ((_.source.rare_syntax & RARE_NOTABLE_CLASS_MEMBER) == 0) return;
        let seen: [64]PrivateEntry = undefined;
        for (cls of _.source.classes) {
            if (!cls.has_scope || (cls.flags & FLAG_AMBIENT) != 0) continue;
            let seen_len: usize = 0;
            for (member_id of cls.members) {
                const mem = _.source.members[usize(member_id)];
                if (mem.private_name == ATOM_NONE || is_signature(mem)) continue;
                let found_idx: usize? = null;
                let i: usize = 0;
                while (i < seen_len) : (i += 1) if (seen[i].name == mem.private_name) { found_idx = i; break; }
                if (idx := found_idx) {
                    const first = seen[idx].first;
                    const count = seen[idx].count;
                    seen[idx].count = count + 1;
                    if (count > 1 || !is_accessor_pair(_.source.members[usize(first)], mem)) {
                        _.redeclarations.push(EarlyRedeclaration{ earlier: Decl{ Member: first }, later: Decl{ Member: member_id } });
                    }
                } else if (seen_len < seen.len) {
                    seen[seen_len] = PrivateEntry{ name: mem.private_name, first: member_id, count: 1 };
                    seen_len += 1;
                }
            }
        }
    }
    fn check_exported_names(*_) {
        if (!_.source.has_module_syntax) return;
        let entries: [256]ExportEntry = undefined;
        let entry_len: usize = 0;
        for (stmt of _.source.body) _.check_exported_statement(stmt, &entries, &entry_len);
    }
    fn check_exported_statement(*_, stmt: StmtId, entries: *[256]ExportEntry, entry_len: *usize) {
        const s = _.source;
        match (s.stmt_kind(s.ctx, stmt)) {
            .ExportNamed specs => {
                for (sp of specs) {
                    const decl = Decl{ ExportSpec: sp.spec_id };
                    if (s.creates_binding(s.ctx, decl)) _.check_exported_name(entries, entry_len, sp.exported, decl);
                }
            },
            .ExportStar alias => {
                const decl = Decl{ ExportStarAs: stmt };
                if (alias != ATOM_NONE && s.creates_binding(s.ctx, decl)) _.check_exported_name(entries, entry_len, alias, decl);
            },
            .ExportDefault => _.check_exported_name(entries, entry_len, ATOM_DEFAULT, Decl{ ExportExpr: stmt }),
            .Var list => {
                for (vd of list) if ((vd.flags & FLAG_EXPORT) != 0) _.check_exported_pattern(entries, entry_len, vd.pat);
            },
            .Fn f => _.check_exported_declaration(entries, entry_len, Decl{ Fn: f }, s.decl_name(s.ctx, Decl{ Fn: f })),
            .Class c => _.check_exported_declaration(entries, entry_len, Decl{ Class: c }, s.decl_name(s.ctx, Decl{ Class: c })),
            .Enum en => _.check_exported_declaration(entries, entry_len, Decl{ Enum: en }, s.decl_name(s.ctx, Decl{ Enum: en })),
            .Module m => {
                const name = s.decl_name(s.ctx, Decl{ Module: m });
                if (name != ATOM_NONE) _.check_exported_declaration(entries, entry_len, Decl{ Module: m }, name);
            },
            .ImportEquals ie => _.check_exported_declaration(entries, entry_len, Decl{ ImportEquals: ie }, s.decl_name(s.ctx, Decl{ ImportEquals: ie })),
            .Other => {},
        }
    }
    fn check_exported_pattern(*_, entries: *[256]ExportEntry, entry_len: *usize, pattern: PatId) {
        for (pn of _.source.pat_names(_.source.ctx, pattern)) {
            const decl = Decl{ Var: pn.pat };
            if (_.source.creates_binding(_.source.ctx, decl)) _.check_exported_name(entries, entry_len, pn.name, decl);
        }
    }
    fn check_exported_declaration(*_, entries: *[256]ExportEntry, entry_len: *usize, decl: Decl, name: Atom) {
        const flags = _.source.modifier_flags(_.source.ctx, decl);
        if ((flags & (FLAG_EXPORT | FLAG_DEFAULT)) != 0 && _.source.creates_binding(_.source.ctx, decl)) {
            _.check_exported_name(entries, entry_len, if ((flags & FLAG_DEFAULT) != 0) ATOM_DEFAULT else name, decl);
        }
    }
    fn check_exported_name(*_, entries: *[256]ExportEntry, entry_len: *usize, name: Atom, later: Decl) {
        if (name == ATOM_NONE) return;
        const symbol = _.source.declaration_symbol(_.source.ctx, later);
        let i: usize = 0;
        while (i < entry_len.*) : (i += 1) {
            if (entries.*[i].name == name) {
                const earlier = entries.*[i].decl;
                const earlier_sym = entries.*[i].symbol;
                const both_var = match (earlier) { .Var _ => match (later) { .Var _ => true, else => false }, else => false };
                const is_exported_twice = both_var || (name == ATOM_DEFAULT && !decl_merges(earlier) && !decl_merges(later));
                const class_or_fn_mod = match (earlier) {
                    .Class _ => match (later) { .Module _ => true, else => false },
                    .Fn _ => match (later) { .Module _ => true, else => false },
                    else => false,
                };
                const share_one_object = class_or_fn_mod || (decl_merges(earlier) && decl_merges(later));
                if (symbol == SYMBOL_NONE || (symbol != earlier_sym && !share_one_object) || is_exported_twice) {
                    _.redeclarations.push(EarlyRedeclaration{ earlier: earlier, later: later });
                }
                return;
            }
        }
        if (entry_len.* < entries.*.len) {
            entries.*[entry_len.*] = ExportEntry{ name: name, decl: later, symbol: symbol };
            entry_len.* += 1;
        }
    }
    ~init() { _.redeclarations.~init(); }
}

pub fn find_duplicate_names(source: DuplicateContext): RedeclList {
    let finder = DuplicateNames{ source: source };
    finder.check_private_names();
    finder.check_exported_names();
    const out = RedeclList{ ptr: finder.redeclarations.ptr, len_val: finder.redeclarations.len_val, cap_val: finder.redeclarations.cap_val };
    finder.redeclarations.ptr = null;
    finder.redeclarations.len_val = 0;
    finder.redeclarations.cap_val = 0;
    return out;
}
