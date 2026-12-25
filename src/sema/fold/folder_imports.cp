// Source: bun-v1.5.0 src/sema/fold/folder_imports.rs | Eco: standalone
//! Tracks and constant-folds reads and member accesses of imported bindings during folder evaluation.

pub type Atom = u32;
pub type ExprId = u32;
pub type SymbolId = u32;
pub type ImportId = u32;

pub const ATOM_NONE: Atom = 0;
pub const KNOWN_DEFAULT: Atom = 1;
const MAX_SCANNED_CONSTANTS: usize = 16;

pub enum ImportPhase: u8 {
    Evaluation,
    Defer,
    Source,
}

pub enum BindingKind: u8 {
    Import,
    Other,
}

pub enum ConstantTag: u8 {
    None,
    Bool,
    Number,
    String,
}

pub struct Constant {
    tag: ConstantTag = .None,
    bits: u64 = 0,
}

pub enum Effects: u8 {
    None,
    DeadZoneCheck,
}

pub struct Folded {
    is_known: bool = false,
    value: Constant = Constant{},
    effects: Effects = .None,

    static fn unknown(): Folded {
        return Folded{};
    }

    static fn known(value: Constant, effects: Effects): Folded {
        return Folded{ is_known: true, value: value, effects: effects };
    }
}

pub struct ImportedName {
    import_id: ImportId = 0,
    export_name: Atom = ATOM_NONE,
    member: Atom = ATOM_NONE,

    fn eql(other: ImportedName): bool {
        return _.import_id == other.import_id
            && _.export_name == other.export_name
            && _.member == other.member;
    }

    fn hash(): usize {
        const a: u64 = (u64(_.import_id) << 32) | u64(_.export_name);
        const b: u64 = u64(_.member) *% 0x9e37_79b9_7f4a_7c15;
        return usize(((a ^ b) *% 0x517c_c1b7_2722_0a95) >> 16);
    }
}

pub struct ImportedConstant {
    name: ImportedName,
    value: Constant,
}

pub struct ImportedNameList {
    ptr: ([*]ImportedName!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn slice(): []const ImportedName {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]ImportedName = undefined;
        return empty[0..0];
    }

    fn push(*_, item: ImportedName) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                if (p := _.ptr) {
                    const mem = std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.alloc(ImportedName, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            if (_.ptr != null) {
                let p = _.ptr.?;
                p[_.len_val] = item;
            }
        }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

struct AnswerSlot {
    occupied: bool = false,
    key: ImportedName = ImportedName{},
    val: Constant? = null,
}

struct AnswerMap {
    ptr: ([*]AnswerSlot!)? = null,
    cap_val: usize = 0,
    len_val: usize = 0,

    fn grow(*_) {
        const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
        let mem = unsafe { std.heap.c_allocator.alloc(AnswerSlot, new_cap) catch @panic("OOM") };
        for (*s of mem) s.occupied = false;
        const mask = new_cap - 1;
        if (old := _.ptr) {
            let i: usize = 0;
            while (i < _.cap_val) : (i += 1) {
                const entry = unsafe { old[i] };
                if (!entry.occupied) continue;
                let pos = entry.key.hash() & mask;
                while (mem[pos].occupied) pos = (pos + 1) & mask;
                mem[pos] = entry;
            }
            unsafe { std.heap.c_allocator.free(old[0.._.cap_val]); }
        }
        _.ptr = mem.ptr;
        _.cap_val = new_cap;
    }

    fn lookup(key: ImportedName): AnswerSlot? {
        if (_.cap_val == 0) return null;
        if (p := _.ptr) {
            const mask = _.cap_val - 1;
            let pos = key.hash() & mask;
            while (true) {
                const entry = unsafe { p[pos] };
                if (!entry.occupied) return null;
                if (entry.key.eql(key)) return entry;
                pos = (pos + 1) & mask;
            }
        }
        return null;
    }

    fn putIfAbsent(*_, key: ImportedName, val: Constant?) {
        if (_.len_val * 2 >= _.cap_val) _.grow();
        if (_.ptr != null) {
            let p = _.ptr.?;
            const mask = _.cap_val - 1;
            let pos = key.hash() & mask;
            while (true) {
                const entry = unsafe { p[pos] };
                if (!entry.occupied) {
                    unsafe { p[pos] = AnswerSlot{ occupied: true, key: key, val: val }; }
                    _.len_val += 1;
                    return;
                }
                if (entry.key.eql(key)) return;
                pos = (pos + 1) & mask;
            }
        }
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

pub struct ImportedNames {
    asked_for: ImportedNameList = ImportedNameList{},
    answers: AnswerMap = AnswerMap{},
    given: AnswerMap = AnswerMap{},
    given_built: bool = false,
    holders: ImportedNameList = ImportedNameList{},
    holder_numbers: ([*]u32!)? = null,
    holder_numbers_len: usize = 0,

    fn intoAskedFor(move _): ImportedNameList {
        const out = ImportedNameList{
            ptr: _.asked_for.ptr,
            len_val: _.asked_for.len_val,
            cap_val: _.asked_for.cap_val,
        };
        _.asked_for.ptr = null;
        _.asked_for.len_val = 0;
        _.asked_for.cap_val = 0;
        return out;
    }

    fn noteHolder(*_, holder: ExprId, name: ImportedName, expr_count: usize) {
        if (_.holder_numbers == null && expr_count > 0) {
            const mem = unsafe { std.heap.c_allocator.alloc(u32, expr_count) catch @panic("OOM") };
            for (*n of mem) n.* = 0;
            _.holder_numbers = mem.ptr;
            _.holder_numbers_len = mem.len;
        }
        _.holders.push(name);
        const idx = usize(holder);
        if (idx < _.holder_numbers_len) {
            if (_.holder_numbers != null) {
                let p = _.holder_numbers.?;
                unsafe { p[idx] = u32(_.holders.len_val); }
            }
        }
    }

    fn findHolder(holder: ExprId): ImportedName? {
        const idx = usize(holder);
        if (idx >= _.holder_numbers_len) return null;
        if (p := _.holder_numbers) {
            const number = unsafe { p[idx] };
            if (number == 0) return null;
            const holders_slice = _.holders.slice();
            return holders_slice[usize(number - 1)];
        }
        return null;
    }

    ~init() {
        if (p := _.holder_numbers) {
            unsafe { std.heap.c_allocator.free(p[0.._.holder_numbers_len]); }
            _.holder_numbers = null;
            _.holder_numbers_len = 0;
        }
    }
}

pub enum ImportDeclKind: u8 {
    Spec,
    Default,
    Namespace,
    Other,
}

pub struct ImportDeclInfo {
    kind: ImportDeclKind = .Other,
    import_id: ImportId = 0,
    imported_atom: Atom = ATOM_NONE,
    spec_type_only: bool = false,
}

pub struct ImportStmtInfo {
    type_only: bool = false,
    phase: ImportPhase = .Evaluation,
}

pub const BindingKindFn = *const fn (*!?, SymbolId) BindingKind;
pub const SymbolDeclsFn = *const fn (*!?, SymbolId) []const ImportDeclInfo;
pub const ImportStmtFn = *const fn (*!?, ImportId) ImportStmtInfo;
pub const ExprPredFn = *const fn (*!?, ExprId) bool;
pub const SkipTypeAssertionsFn = *const fn (*!?, ExprId) ExprId;
pub const MarkFoldedFn = *const fn (*!?, ExprId);

pub struct FolderImportsHost {
    ctx: *!? = null,
    expr_count: usize = 0,
    imported_constants: []const ImportedConstant = [],
    binding_kind: BindingKindFn,
    symbol_decls: SymbolDeclsFn,
    import_stmt: ImportStmtFn,
    is_evaluated_ident: ExprPredFn,
    has_static_lookup: ExprPredFn,
    is_assignment_target: ExprPredFn,
    is_delete_operand: ExprPredFn,
    skip_type_assertions: SkipTypeAssertionsFn,
    mark_folded_by_build_alone: MarkFoldedFn,
}

pub struct FolderImports {
    host: FolderImportsHost,
    imported_names: ImportedNames = ImportedNames{},

    fn findImportedName(symbol: SymbolId): ImportedName? {
        if (_.host.binding_kind(_.host.ctx, symbol) != .Import) return null;
        const decls = _.host.symbol_decls(_.host.ctx, symbol);
        let found_import: ImportId = 0;
        let found_export: Atom = ATOM_NONE;
        let has_match = false;
        for (d of decls) {
            if (d.kind == .Spec) {
                if (!d.spec_type_only) {
                    found_import = d.import_id;
                    found_export = d.imported_atom;
                    has_match = true;
                    break;
                }
            } else if (d.kind == .Default) {
                found_import = d.import_id;
                found_export = KNOWN_DEFAULT;
                has_match = true;
                break;
            } else if (d.kind == .Namespace) {
                found_import = d.import_id;
                found_export = ATOM_NONE;
                has_match = true;
                break;
            }
        }
        if (!has_match) return null;
        const stmt = _.host.import_stmt(_.host.ctx, found_import);
        if (!stmt.type_only && stmt.phase == .Evaluation) {
            return ImportedName{
                import_id: found_import,
                export_name: found_export,
                member: ATOM_NONE,
            };
        }
        return null;
    }

    fn foldImportedName(*_, read: ExprId, name: ImportedName): Folded {
        let answer: Constant? = null;
        if (slot := _.imported_names.answers.lookup(name)) {
            answer = slot.val;
        } else {
            _.imported_names.asked_for.push(name);
            const given = _.host.imported_constants;
            if (given.len <= MAX_SCANNED_CONSTANTS) {
                for (c of given) {
                    if (c.name.eql(name)) {
                        answer = c.value;
                        break;
                    }
                }
            } else {
                if (!_.imported_names.given_built) {
                    for (c of given) {
                        _.imported_names.given.putIfAbsent(c.name, c.value);
                    }
                    _.imported_names.given_built = true;
                }
                if (gslot := _.imported_names.given.lookup(name)) {
                    answer = gslot.val;
                }
            }
            _.imported_names.answers.putIfAbsent(name, answer);
        }
        const value = answer ?? return Folded.unknown();
        _.host.mark_folded_by_build_alone(_.host.ctx, read);
        return Folded.known(value, .DeadZoneCheck);
    }

    fn foldImportRead(*_, ident: ExprId, symbol: SymbolId): Folded? {
        const name = _.findImportedName(symbol) ?? return null;
        if (!_.host.is_evaluated_ident(_.host.ctx, ident) || !_.host.has_static_lookup(_.host.ctx, ident)) {
            return null;
        }
        _.imported_names.noteHolder(ident, name, _.host.expr_count);
        if (name.export_name != ATOM_NONE && !_.host.is_assignment_target(_.host.ctx, ident)) {
            return _.foldImportedName(ident, name);
        }
        return null;
    }

    fn foldImportedMember(*_, access: ExprId, object: ExprId, member: Atom): Folded? {
        if (_.imported_names.holders.len_val == 0) return null;
        const obj = _.host.skip_type_assertions(_.host.ctx, object);
        const holder = _.imported_names.findHolder(obj) ?? return null;
        if (!_.host.is_assignment_target(_.host.ctx, access) && !_.host.is_delete_operand(_.host.ctx, access)) {
            const full = ImportedName{
                import_id: holder.import_id,
                export_name: holder.export_name,
                member: member,
            };
            return _.foldImportedName(access, full);
        }
        return null;
    }
}
