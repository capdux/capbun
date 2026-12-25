// Source: bun-v1.5.0 src/sema/import_sites/exported_paths.rs | Eco: standalone
//! Collects module-relative paths exported from a file up to `DEEPEST_OBJECT` nesting depth.

pub const Atom = u32;
pub const SymbolId = u32;
pub const ExprId = u32;
pub const PropId = u32;

pub const DEEPEST_OBJECT: usize = 4;
pub const KNOWN_EXPORT_EQUALS: Atom = 1;

pub struct ExportedPath {
    members: Atom,
    path: Atom,
}

pub struct ExportedPathVec {
    ptr: ([*]ExportedPath)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ExportedPathVec {
        return ExportedPathVec{};
    }

    fn len(): usize {
        return _.len_val;
    }

    fn slice(): []const ExportedPath {
        if (_.len_val == 0) {
            let empty: [0]ExportedPath = undefined;
            return empty[0..0];
        }
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        let empty: [0]ExportedPath = undefined;
        return empty[0..0];
    }

    fn push(*_, item: ExportedPath) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(ExportedPath, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe {
            _.ptr.?[_.len_val] = item;
        }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            if (p := _.ptr) {
                unsafe {
                    std.heap.c_allocator.free(p[0.._.cap_val]);
                }
            }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub struct ByteBuf {
    ptr: ([*]u8)? = null,
    len_val: usize = 0,

    static fn initEmpty(): ByteBuf {
        return ByteBuf{};
    }

    static fn fromSlice(src: []const u8): ByteBuf {
        if (src.len == 0) return ByteBuf{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, src.len) catch @panic("OOM");
            std.mem.copyForwards(u8, mem, src);
            return ByteBuf{ ptr: mem.ptr, len_val: mem.len };
        }
    }

    static fn concatWithNul(a: []const u8, b: []const u8): ByteBuf {
        const total = a.len + 1 + b.len;
        unsafe {
            let mem = std.heap.c_allocator.alloc(u8, total) catch @panic("OOM");
            if (a.len > 0) std.mem.copyForwards(u8, mem[0..a.len], a);
            mem[a.len] = 0;
            if (b.len > 0) std.mem.copyForwards(u8, mem[(a.len + 1)..total], b);
            return ByteBuf{ ptr: mem.ptr, len_val: total };
        }
    }

    fn slice(): []const u8 {
        if (_.len_val == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        return "";
    }

    ~init() {
        if (_.len_val > 0) {
            if (p := _.ptr) {
                unsafe {
                    std.heap.c_allocator.free(p[0.._.len_val]);
                }
            }
        }
        _.ptr = null;
        _.len_val = 0;
    }
}

pub struct ExportEntry {
    name: Atom,
    symbol: SymbolId,
}

pub union(enum) Decl {
    module_exports: ExprId,
    other,
}

pub struct SymbolInfo {
    decls: []const Decl,
}

pub struct PropRange {
    start: u32,
    len: u32,
}

pub enum PropKind: u8 {
    init_prop,
    shorthand,
    other,
}

pub union(enum) PropKey {
    name: Atom,
    other,
}

pub struct PropNode {
    kind: PropKind,
    runtime_key: PropKey,
    value: ExprId,
}

pub union(enum) ExprKind {
    assign_plain: ExprId,
    object: PropRange,
    other,
}

pub struct ExprNode {
    kind: ExprKind,
}

pub const AtomBytesFn = *const fn (*const void!, Atom) []const u8;
pub const AtomInternFn = *const fn (*const void!, []const u8) Atom;
pub type OptExprId = ExprId?;
pub const FindExportValueFn = *const fn (*const void!, SymbolId) OptExprId;
pub const FollowBindingsFn = *const fn (*const void!, ExprId, ExprId) ExprId;
pub const MayLeadFn = *const fn (*const void!, ExprId) bool;
pub const FindRelativeReadsFn = *const fn (*const void!, ExprId) []const Atom;

pub struct ScanInputs {
    ctx: *const void!,
    may_name_own_path: bool,
    file_exports: []const ExportEntry,
    symbols: []const SymbolInfo,
    exprs: []const ExprNode,
    props: []const PropNode,
    atom_bytes_fn: AtomBytesFn,
    atom_intern_fn: AtomInternFn,
    find_value_of_export_fn: FindExportValueFn,
    follow_bindings_fn: FollowBindingsFn,
    may_lead_to_own_folder_fn: MayLeadFn,
}

pub struct TextsOfFile {
    ctx: *const void!,
    inputs: ScanInputs,
    find_reads_fn: FindRelativeReadsFn,

    fn findExportedPaths(): ExportedPathVec {
        let found = ExportedPathVec.init();
        if (_.inputs.may_name_own_path) {
            collectExportedPaths(_.inputs, _, &found);
        }
        return move found;
    }
}

fn collectExportedPaths(
    inputs: ScanInputs,
    texts: TextsOfFile,
    found: *ExportedPathVec,
) {
    for (entry of inputs.file_exports) {
        let value_opt = inputs.find_value_of_export_fn(inputs.ctx, entry.symbol);
        if (value_opt == null) {
            value_opt = findModuleExportsValue(inputs, entry.symbol);
        }
        let value: ExprId = 0;
        if (v := value_opt) {
            value = v;
        } else {
            continue;
        }
        let members = if (entry.name == KNOWN_EXPORT_EQUALS)
            ByteBuf.initEmpty()
        else
            ByteBuf.fromSlice(inputs.atom_bytes_fn(inputs.ctx, entry.name));
        collectPathsIn(inputs, texts, value, members.slice(), DEEPEST_OBJECT, found);
    }
}

fn findModuleExportsValue(inputs: ScanInputs, export_sym: SymbolId): ExprId? {
    for (decl of inputs.symbols[export_sym].decls) {
        switch (decl) {
            .module_exports assignment => {
                switch (inputs.exprs[assignment].kind) {
                    .assign_plain val => return val,
                    else => {},
                }
            },
            .other => {},
        }
    }
    return null;
}

fn collectPathsIn(
    inputs: ScanInputs,
    texts: TextsOfFile,
    value: ExprId,
    members: []const u8,
    steps_left: usize,
    found: *ExportedPathVec,
) {
    const written = inputs.follow_bindings_fn(inputs.ctx, value, value);
    let props_range = PropRange{ start: 0, len: 0 };
    switch (inputs.exprs[written].kind) {
        .object range => {
            props_range = range;
        },
        else => {
            if (inputs.may_lead_to_own_folder_fn(inputs.ctx, value)) {
                const paths = texts.find_reads_fn(texts.ctx, value);
                const members_atom = inputs.atom_intern_fn(inputs.ctx, members);
                for (p of paths) {
                    found.push(ExportedPath{ members: members_atom, path: p });
                }
            }
            return;
        },
    }
    if (steps_left == 0) return;
    const next_steps = steps_left - 1;
    const start: usize = props_range.start;
    const end: usize = start + props_range.len;
    let i = start;
    while (i < end) : (i += 1) {
        const prop = inputs.props[i];
        if (prop.kind == .init_prop || prop.kind == .shorthand) {
            switch (prop.runtime_key) {
                .name name_atom => {
                    let next_members = writeMembers(members, inputs.atom_bytes_fn(inputs.ctx, name_atom));
                    collectPathsIn(inputs, texts, prop.value, next_members.slice(), next_steps, found);
                },
                .other => {},
            }
        }
    }
}

fn writeMembers(members: []const u8, name: []const u8): ByteBuf {
    if (members.len == 0) {
        return ByteBuf.fromSlice(name);
    }
    return ByteBuf.concatWithNul(members, name);
}
