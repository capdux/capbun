// Source: bun-v1.5.0 src/sema/bind/closed_module.rs | Eco: standalone
//! Extracts the ordered, deduplicated list of module specifiers for a closed TypeScript module.

pub type Atom = u32;
pub type StmtId = u32;
pub type ImportId = u32;
pub type ImportEqualsId = u32;
pub type ExportNamedId = u32;

pub const ATOM_NONE: Atom = 0;

pub enum ScriptKind: u8 {
    Js,
    Jsx,
    Ts,
    Tsx,
    Other,
}

pub enum FileKindTag: u8 {
    Code,
    Other,
}

pub enum ModuleNameTag: u8 {
    Ident,
    Other,
}

pub enum ImportEqualsTargetTag: u8 {
    Require,
    Entity,
}

pub enum StmtKindTag: u8 {
    Import,
    ImportEquals,
    ExportNamed,
    ExportStar,
    ExportAsNamespace,
    Other,
}

pub struct ClosedStmt {
    kind: StmtKindTag = .Other,
    spec: Atom = ATOM_NONE,
    import_equals_target: ImportEqualsTargetTag = .Entity,
}

pub struct SpecifierUse {
    pos: u32 = 0,
    spec: Atom = ATOM_NONE,
    is_dynamic: bool = false,
}

pub struct DynamicSpecEntry {
    pos: u32,
    spec: Atom,
}

/// Owned growable `Atom` list with RAII cleanup.
pub struct AtomList {
    ptr: [*]Atom! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): AtomList {
        return AtomList{};
    }

    fn len(): usize {
        return _.len_val;
    }

    fn slice(): []const Atom {
        if (_.cap_val == 0) {
            let empty: [0]Atom = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn push(*_, atom: Atom) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                if (_.cap_val == 0) {
                    const mem = std.heap.c_allocator.alloc(Atom, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            _.ptr[_.len_val] = atom;
        }
        _.len_val += 1;
    }

    fn retainUnique(*_) {
        if (_.len_val <= 1) return;
        let seen = AtomHashSet.initWithExpected(_.len_val);
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.len_val) : (read_idx += 1) {
            const atom = unsafe { _.ptr[read_idx] };
            if (seen.insert(atom)) {
                unsafe {
                    _.ptr[write_idx] = atom;
                }
                write_idx += 1;
            }
        }
        _.len_val = write_idx;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// Owned growable list of `(pos, spec)` pairs for dynamic specifier sorting.
struct DynamicSpecList {
    ptr: [*]DynamicSpecEntry! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): DynamicSpecList {
        return DynamicSpecList{};
    }

    fn push(*_, entry: DynamicSpecEntry) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                if (_.cap_val == 0) {
                    const mem = std.heap.c_allocator.alloc(DynamicSpecEntry, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            _.ptr[_.len_val] = entry;
        }
        _.len_val += 1;
    }

    /// Stable ascending sort by `pos` (mirrors `sort_by_u32(|it| it.0)`).
    fn sortByPos(*_) {
        if (_.len_val <= 1) return;
        let i: usize = 1;
        while (i < _.len_val) : (i += 1) {
            const key = unsafe { _.ptr[i] };
            let j: usize = i;
            while (j > 0) {
                const prev = unsafe { _.ptr[j - 1] };
                if (prev.pos <= key.pos) break;
                unsafe {
                    _.ptr[j] = prev;
                }
                j -= 1;
            }
            unsafe {
                _.ptr[j] = key;
            }
        }
    }

    fn get(index: usize): DynamicSpecEntry {
        return unsafe { _.ptr[index] };
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// Open-addressing hash set for `Atom` deduplication (empty sentinel = `ATOM_NONE` since only non-zero atoms are inserted).
struct AtomHashSet {
    slots: [*]Atom! = undefined,
    cap_val: usize = 0,
    len_val: usize = 0,

    static fn initWithExpected(expected: usize): AtomHashSet {
        let cap: usize = 16;
        const needed = expected * 2;
        while (cap < needed) {
            cap *= 2;
        }
        let mem_ptr: [*]Atom! = undefined;
        unsafe {
            let mem = std.heap.c_allocator.alloc(Atom, cap) catch @panic("OOM");
            let i: usize = 0;
            while (i < cap) : (i += 1) {
                mem[i] = ATOM_NONE;
            }
            mem_ptr = mem.ptr;
        }
        return AtomHashSet{
            slots: mem_ptr,
            cap_val: cap,
            len_val: 0,
        };
    }

    fn insert(*_, atom: Atom): bool {
        if (atom == ATOM_NONE) return false;
        const mask = _.cap_val - 1;
        let idx = (@as(usize, atom) *% 2654435761) & mask;
        while (true) {
            const cur = unsafe { _.slots[idx] };
            if (cur == ATOM_NONE) {
                unsafe {
                    _.slots[idx] = atom;
                }
                _.len_val += 1;
                return true;
            }
            if (cur == atom) {
                return false;
            }
            idx = (idx + 1) & mask;
        }
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.slots[0.._.cap_val]);
            }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// Standalone read-only view of `hir::File` for `specifiersOfClosedModule`.
pub struct ClosedModuleFileView {
    file_kind: FileKindTag = .Other,
    script_kind: ScriptKind = .Other,
    has_module_syntax: bool = false,
    modules: []const ModuleNameTag = [],
    body_stmts: []const StmtId = [],
    stmts: []const ClosedStmt = [],
    specifier_uses: []const SpecifierUse = [],
}

fn namesOtherFiles(kind: StmtKindTag): usize? {
    return switch (kind) {
        .Import, .ImportEquals, .ExportNamed => @as(usize, 1),
        .ExportStar, .ExportAsNamespace => null,
        .Other => @as(usize, 0),
    };
}

/// Returns ordered, deduplicated specifiers if `file` is a closed TypeScript module, else `null`.
pub fn specifiersOfClosedModule(file: ClosedModuleFileView): AtomList? {
    const is_typescript = file.file_kind == .Code && (file.script_kind == .Ts || file.script_kind == .Tsx);
    if (!is_typescript || !file.has_module_syntax) {
        return null;
    }
    for (mod_name of file.modules) {
        if (mod_name != .Ident) {
            return null;
        }
    }

    let specifiers = AtomList.init();
    let statement_count: usize = 0;
    for (stmt_id of file.body_stmts) {
        const stmt = file.stmts[stmt_id];
        let specifier: Atom = ATOM_NONE;
        switch (stmt.kind) {
            .Import => {
                specifier = stmt.spec;
            },
            .ImportEquals => {
                if (stmt.import_equals_target == .Require) {
                    specifier = stmt.spec;
                } else {
                    specifier = ATOM_NONE;
                }
            },
            .ExportNamed => {
                specifier = stmt.spec;
            },
            else => continue,
        }
        statement_count += 1;
        if (specifier != ATOM_NONE) {
            specifiers.push(specifier);
        }
    }

    let total_named: usize = 0;
    for (stmt of file.stmts) {
        if (count := namesOtherFiles(stmt.kind)) {
            total_named += count;
        } else {
            return null;
        }
    }
    if (total_named != statement_count) {
        return null;
    }

    let dynamic = DynamicSpecList.init();
    for (use_entry of file.specifier_uses) {
        if (use_entry.is_dynamic && use_entry.spec != ATOM_NONE) {
            dynamic.push(DynamicSpecEntry{
                pos: use_entry.pos,
                spec: use_entry.spec,
            });
        }
    }
    dynamic.sortByPos();

    let idx: usize = 0;
    while (idx < dynamic.len_val) : (idx += 1) {
        specifiers.push(dynamic.get(idx).spec);
    }

    specifiers.retainUnique();
    return move specifiers;
}
