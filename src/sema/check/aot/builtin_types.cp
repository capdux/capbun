// Source: bun-v1.5.0 src/sema/check/aot/builtin_types.rs | Eco: standalone
//! Indexed lookup tables for AOT builtin type classes, static members, and call signatures.

pub type BuiltinClassIndex = u32;
pub type BuiltinValueIndex = u32;
pub type Atom = u32;
pub type FunctionRef = u64;

pub struct Sym {
    file: u32, id: u32,
    fn eql(other: Sym): bool { return _.file == other.file && _.id == other.id; }
    fn lessThan(other: Sym): bool { return _.file < other.file || (_.file == other.file && _.id < other.id); }
}

pub enum Denotation: u8 { view = 0, exact = 1 }
pub struct BuiltinTypePath { cls: BuiltinClassIndex, type_name: u32, module: ([]const u8)? = null, names: []const []const u8 = [], denotation: Denotation = .view }
pub struct BuiltinValuePath { value: BuiltinValueIndex, module: ([]const u8)? = null, names: []const []const u8 = [] }
pub struct BuiltinTypeClass { cls: BuiltinClassIndex, type_name: u32, denotation: Denotation }
pub struct SymClassEntry { sym: Sym, info: BuiltinTypeClass }
pub struct ClassSymEntry { cls: BuiltinClassIndex, sym: Sym }
pub struct StaticMemberEntry { name: Atom, classes: []const Sym }
pub struct CallSigEntry { sig: FunctionRef, value: BuiltinValueIndex }
pub union(enum) Claimants { none, named: Atom, any_claimant }

pub struct BuiltinResolveHooks {
    ctx: *!? = null,
    values_fn: *const fn (*!?) []const BuiltinValuePath,
    resolve_type_classes_fn: *const fn (*!?, *!?, []const BuiltinTypePath) []const SymClassEntry,
    collect_static_members_fn: *const fn (*!?, *!?) []const StaticMemberEntry,
    collect_program_subtypes_fn: *const fn (*!?, *!?, []const SymClassEntry) []const Sym,
    can_list_declarations_of_fn: *const fn (*!?, *!?) bool,
    find_claimants_fn: *const fn (*!?, *!?, FunctionRef) Claimants,
    group_methods_fn: *const fn (*!?, *!?, []const BuiltinValuePath) *!?,
    method_value_of_fn: *const fn (*!?, *!?, *!?, []const BuiltinValuePath, Atom, FunctionRef) BuiltinValueIndex?,
    collect_call_signatures_fn: *const fn (*!?, *!?, []const BuiltinValuePath) []const CallSigEntry,
}

pub struct BuiltinTypeSymbols {
    classes: []const SymClassEntry = [],
    types_by_class_ptr: ([*]ClassSymEntry)? = null, types_by_class_len: usize = 0,
    program_subtypes: []const Sym = [],
    exact_ptr: ([*]BuiltinClassIndex)? = null, exact_len: usize = 0, exact_cap: usize = 0,
    classes_by_static_member: []const StaticMemberEntry = [],
    methods_cache: *!? = null, call_sigs_cache: ([]const CallSigEntry)? = null,
    hooks: BuiltinResolveHooks,

    static fn compute(files: *!?, types: []const BuiltinTypePath, hooks: BuiltinResolveHooks): BuiltinTypeSymbols {
        const classes = hooks.resolve_type_classes_fn(hooks.ctx, files, types);
        let exact_count: usize = 0;
        for (p of types) { if (p.denotation == .exact) exact_count += 1; }
        let exact_ptr: ([*]BuiltinClassIndex)? = null;
        let exact_len: usize = 0;
        if (exact_count > 0) {
            unsafe {
                let mem = std.heap.c_allocator.alloc(BuiltinClassIndex, exact_count) catch @panic("OOM");
                exact_ptr = mem.ptr;
                for (p of types) { if (p.denotation == .exact) { mem[exact_len] = p.cls; exact_len += 1; } }
                sortU32(mem[0..exact_len]);
                exact_len = dedupU32(mem[0..exact_len]);
            }
        }
        let tbc_ptr: ([*]ClassSymEntry)? = null;
        if (classes.len > 0) {
            unsafe {
                let mem = std.heap.c_allocator.alloc(ClassSymEntry, classes.len) catch @panic("OOM");
                let i: usize = 0;
                while (i < classes.len) : (i += 1) mem[i] = ClassSymEntry{ cls: classes[i].info.cls, sym: classes[i].sym };
                sortClassSym(mem);
                tbc_ptr = mem.ptr;
            }
        }
        return BuiltinTypeSymbols{
            classes: classes, types_by_class_ptr: tbc_ptr, types_by_class_len: classes.len,
            program_subtypes: hooks.collect_program_subtypes_fn(hooks.ctx, files, classes),
            exact_ptr: exact_ptr, exact_len: exact_len, exact_cap: exact_count,
            classes_by_static_member: hooks.collect_static_members_fn(hooks.ctx, files), hooks: hooks,
        };
    }

    static fn canListDeclarationsOf(hooks: BuiltinResolveHooks, file: *!?): bool {
        return hooks.can_list_declarations_of_fn(hooks.ctx, file);
    }

    fn classOf(sym: Sym): BuiltinTypeClass? {
        for (entry of _.classes) { if (entry.sym.eql(sym)) return entry.info; }
        return null;
    }

    fn typesOf(cls: BuiltinClassIndex): []const ClassSymEntry {
        if (_.types_by_class_len == 0) { let empty: [0]ClassSymEntry = undefined; return empty[0..0]; }
        const entries = unsafe { _.types_by_class_ptr.?[0.._.types_by_class_len] };
        let lo: usize = 0; let hi: usize = entries.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (entries[mid].cls < cls) lo = mid + 1 else hi = mid;
        }
        let end = lo;
        while (end < entries.len && entries[end].cls == cls) : (end += 1) {}
        return entries[lo..end];
    }

    fn programSubtypes(): []const Sym { return _.program_subtypes; }

    fn classesWithStaticMember(name: Atom): []const Sym {
        for (entry of _.classes_by_static_member) { if (entry.name == name) return entry.classes; }
        let empty: [0]Sym = undefined;
        return empty[0..0];
    }

    fn hasExactType(cls: BuiltinClassIndex): bool {
        if (_.exact_len == 0) return false;
        const slice = unsafe { _.exact_ptr.?[0.._.exact_len] };
        let lo: usize = 0; let hi: usize = slice.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (slice[mid] < cls) lo = mid + 1 else if (slice[mid] > cls) hi = mid else return true;
        }
        return false;
    }

    fn valueOfCallSignature(*_, files: *!?, signature: FunctionRef): BuiltinValueIndex? {
        return switch (_.hooks.find_claimants_fn(_.hooks.ctx, files, signature)) {
            .none => null,
            .named name => blk: {
                const vals = _.hooks.values_fn(_.hooks.ctx);
                if (_.methods_cache == null) _.methods_cache = _.hooks.group_methods_fn(_.hooks.ctx, files, vals);
                break :blk _.hooks.method_value_of_fn(_.hooks.ctx, _.methods_cache, files, vals, name, signature);
            },
            .any_claimant => blk: {
                if (_.call_sigs_cache == null) _.call_sigs_cache = _.hooks.collect_call_signatures_fn(_.hooks.ctx, files, _.hooks.values_fn(_.hooks.ctx));
                if (sigs := _.call_sigs_cache) { for (entry of sigs) { if (entry.sig == signature) break :blk entry.value; } }
                break :blk null;
            },
        };
    }

    ~init() {
        if (_.types_by_class_len > 0) { if (p := _.types_by_class_ptr) unsafe { std.heap.c_allocator.free(p[0.._.types_by_class_len]); } }
        if (_.exact_cap > 0) { if (p := _.exact_ptr) unsafe { std.heap.c_allocator.free(p[0.._.exact_cap]); } }
        _.types_by_class_ptr = null; _.types_by_class_len = 0; _.exact_ptr = null; _.exact_len = 0; _.exact_cap = 0;
    }
}

fn sortU32(items: []BuiltinClassIndex) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && items[j - 1] > key) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}

fn dedupU32(items: []BuiltinClassIndex): usize {
    if (items.len == 0) return 0;
    let out: usize = 1; let i: usize = 1;
    while (i < items.len) : (i += 1) { if (items[i] != items[out - 1]) { items[out] = items[i]; out += 1; } }
    return out;
}

fn sortClassSym(items: []ClassSymEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && (items[j - 1].cls > key.cls || (items[j - 1].cls == key.cls && key.sym.lessThan(items[j - 1].sym)))) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
