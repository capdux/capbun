// Source: bun-v1.5.0 src/aot/load/fold_inputs.rs | Eco: decouple

pub type Atom = u32;
pub type Platforms = u32;

pub const PLATFORM_LINUX: Platforms = 1 << 0;
pub const PLATFORM_DARWIN: Platforms = 1 << 1;
pub const PLATFORM_WINDOWS: Platforms = 1 << 2;

pub const MAX_FOLDED_STRING_BYTES: usize = 65536;
const MAX_FOLDED_PATTERN_BYTES: usize = 1 << 20;

pub const ATOM_UNDEFINED: Atom = 1;
pub const ATOM_NAN: Atom = 2;
pub const ATOM_INFINITY: Atom = 3;

pub const HOT_RELOADING_CALLS: [8][]const u8 = [
    "accept",
    "decline",
    "dispose",
    "prune",
    "invalidate",
    "on",
    "off",
    "send",
];

pub struct ProgramFacts {
    can_load_code_at_run_time: bool = false,
    can_load_addons_at_run_time: bool = false,
    can_be_cluster_worker: bool = false,
    can_replace_builtins: bool = false,
    can_replace_builtin_functions: bool = false,
    can_replace_prototype_functions: bool = false,
    process_reaches_code_on_its_prototypes: bool = false,
    warnings_load_events: bool = false,
    can_load_node_path: bool = false,
    takes_first_texts: bool = false,
}

pub const NO_FACTS: ProgramFacts = ProgramFacts{};

pub struct OwnedBytes {
    buf: std.array_list.Managed(u8),

    static fn copy_from(allocator: std.mem.Allocator, src: []const u8): OwnedBytes! {
        let b = std.array_list.Managed(u8).init(allocator);
        errdefer b.deinit();
        b.appendSlice(src)?;
        return OwnedBytes{ buf: b };
    }

    fn slice(): []const u8 { return _.buf.items; }
    ~init() { _.buf.deinit(); }
}

pub struct AtomInterner {
    entries: std.array_list.Managed(OwnedBytes),

    static fn init(allocator: std.mem.Allocator): AtomInterner! {
        let interner = AtomInterner{ entries: std.array_list.Managed(OwnedBytes).init(allocator) };
        errdefer interner.~init();
        interner.entries.append(OwnedBytes.copy_from(allocator, "")?)?;
        interner.entries.append(OwnedBytes.copy_from(allocator, "undefined")?)?;
        interner.entries.append(OwnedBytes.copy_from(allocator, "NaN")?)?;
        interner.entries.append(OwnedBytes.copy_from(allocator, "Infinity")?)?;
        return interner;
    }

    ~init() {
        for (*e of _.entries.items) { e.~init(); }
        _.entries.deinit();
    }

    fn bytes(atom: Atom): []const u8 {
        const idx: usize = atom;
        if (idx < _.entries.items.len) return _.entries.items[idx].slice();
        return "";
    }

    fn intern(*_, text: []const u8): Atom! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].slice(), text)) return @intCast(i);
        }
        const id: Atom = @intCast(_.entries.items.len);
        _.entries.append(OwnedBytes.copy_from(_.entries.allocator, text)?)?;
        return id;
    }
}

pub enum RuntimeValueKind: u8 { Object, Function, String, Symbol, Other }

pub union(enum) Constant {
    Undefined: void,
    Null: void,
    Boolean: bool,
    Number: f64,
    String: Atom,

    fn eql(other: Constant): bool {
        switch (_) {
            .Undefined => return other == .Undefined,
            .Null => return other == .Null,
            .Boolean a => {
                switch (other) { .Boolean b => return a == b, else => return false }
            },
            .Number a => {
                switch (other) {
                    .Number b => return (std.math.isNan(a) && std.math.isNan(b)) || a == b,
                    else => return false,
                }
            },
            .String a => {
                switch (other) { .String b => return a == b, else => return false }
            },
        }
    }
}

pub union(enum) DataValue {
    Undefined: void,
    Null: void,
    Boolean: bool,
    Number: f64,
    String: Atom,
    BigInt: Atom,
    Array: u32,
    Object: u32,
    Temporal: u32,
}

pub union(enum) DefineRoot {
    Global: Atom,
    ImportMeta: void,

    fn eql(other: DefineRoot): bool {
        switch (_) {
            .Global a => {
                switch (other) { .Global b => return a == b, else => return false }
            },
            .ImportMeta => return other == .ImportMeta,
        }
    }
}

pub struct DefinePath {
    root: DefineRoot,
    members: std.array_list.Managed(Atom),

    static fn init(allocator: std.mem.Allocator, root: DefineRoot): DefinePath {
        return DefinePath{
            root: root,
            members: std.array_list.Managed(Atom).init(allocator),
        };
    }

    fn clone(allocator: std.mem.Allocator): DefinePath! {
        let out = DefinePath.init(allocator, _.root);
        errdefer out.~init();
        out.members.appendSlice(_.members.items)?;
        return out;
    }

    fn eql(other: *const DefinePath): bool {
        if (!_.root.eql(other.root) || _.members.items.len != other.members.items.len) return false;
        let i: usize = 0;
        while (i < _.members.items.len) : (i += 1) {
            if (_.members.items[i] != other.members.items[i]) return false;
        }
        return true;
    }

    ~init() { _.members.deinit(); }
}

pub union(enum) DefineValue {
    Constant: Constant,
    RuntimeConstant: Constant,
    RuntimeValue: RuntimeValueKind,
    Data: DataValue,
    GlobalPath: Atom,
}

pub struct Define {
    path: DefinePath,
    value: DefineValue,

    fn clone(allocator: std.mem.Allocator): Define! {
        return Define{
            path: _.path.clone(allocator)?,
            value: _.value,
        };
    }

    ~init() { _.path.~init(); }
}

pub struct ManifestDefine {
    name: []const u8,
    json_text: []const u8,
}

pub struct Manifest {
    defines: []const ManifestDefine = "",
}

pub struct LoadMessages {
    internal_errors: std.array_list.Managed(OwnedBytes),

    static fn init(allocator: std.mem.Allocator): LoadMessages {
        return LoadMessages{ internal_errors: std.array_list.Managed(OwnedBytes).init(allocator) };
    }

    fn report_internal_error(*_, msg: []const u8)! {
        _.internal_errors.append(OwnedBytes.copy_from(_.internal_errors.allocator, msg)?)?;
    }

    fn has_internal_errors(): bool {
        return _.internal_errors.items.len > 0;
    }

    ~init() {
        for (*e of _.internal_errors.items) { e.~init(); }
        _.internal_errors.deinit();
    }
}

pub struct FoldOptions {
    defines: std.array_list.Managed(Define),
    user_defined: std.array_list.Managed(DefinePath),
    dropped_calls: std.array_list.Managed(DefinePath),
    minifies_syntax: bool,
    max_string_bytes: usize,
    max_pattern_bytes: usize,
    checks_pure_reads: bool,

    static fn init(allocator: std.mem.Allocator): FoldOptions {
        return FoldOptions{
            defines: std.array_list.Managed(Define).init(allocator),
            user_defined: std.array_list.Managed(DefinePath).init(allocator),
            dropped_calls: std.array_list.Managed(DefinePath).init(allocator),
            minifies_syntax: false,
            max_string_bytes: MAX_FOLDED_STRING_BYTES,
            max_pattern_bytes: MAX_FOLDED_PATTERN_BYTES,
            checks_pure_reads: false,
        };
    }

    ~init() {
        for (*d of _.defines.items) { d.~init(); }
        _.defines.deinit();
        for (*u of _.user_defined.items) { u.~init(); }
        _.user_defined.deinit();
        for (*c of _.dropped_calls.items) { c.~init(); }
        _.dropped_calls.deinit();
    }
}

pub struct FoldInputs {
    options: FoldOptions,
    runs_in_place: bool,

    static fn init(move options: FoldOptions): FoldInputs {
        return FoldInputs{ options: options, runs_in_place: false };
    }

    fn set_runs_in_place(*_) {
        _.runs_in_place = true;
    }

    ~init() { _.options.~init(); }
}

const PURE_GLOBAL_IDENTIFIERS: [18][]const u8 = [
    "Object", "Array", "Function", "String", "Number", "Boolean",
    "Symbol", "BigInt", "Math", "Date", "RegExp", "Error",
    "Map", "Set", "WeakMap", "WeakSet", "Promise", "Reflect",
];

fn is_pure_global_identifier(name: []const u8): bool {
    for (g of PURE_GLOBAL_IDENTIFIERS) {
        if (std.mem.eql(u8, g, name)) return true;
    }
    return false;
}

pub fn is_read_left_out_where_unused(path: []const []const u8): bool {
    if (path.len == 0) return false;
    if (path.len == 1) return is_pure_global_identifier(path[0]);
    if (path.len == 2) {
        if (std.mem.eql(u8, path[0], "Object")
            && (std.mem.eql(u8, path[1], "assign")
                || std.mem.eql(u8, path[1], "keys")
                || std.mem.eql(u8, path[1], "values")
                || std.mem.eql(u8, path[1], "entries")
                || std.mem.eql(u8, path[1], "create")
                || std.mem.eql(u8, path[1], "freeze")
                || std.mem.eql(u8, path[1], "defineProperty")
                || std.mem.eql(u8, path[1], "getPrototypeOf")
                || std.mem.eql(u8, path[1], "setPrototypeOf")))
        {
            return true;
        }
        if (std.mem.eql(u8, path[0], "Array")
            && (std.mem.eql(u8, path[1], "isArray") || std.mem.eql(u8, path[1], "from")))
        {
            return true;
        }
        if (std.mem.eql(u8, path[0], "Symbol")
            && (std.mem.eql(u8, path[1], "iterator")
                || std.mem.eql(u8, path[1], "asyncIterator")
                || std.mem.eql(u8, path[1], "toStringTag")))
        {
            return true;
        }
        if (std.mem.eql(u8, path[0], "Math")
            && (std.mem.eql(u8, path[1], "floor")
                || std.mem.eql(u8, path[1], "ceil")
                || std.mem.eql(u8, path[1], "round")
                || std.mem.eql(u8, path[1], "abs")
                || std.mem.eql(u8, path[1], "min")
                || std.mem.eql(u8, path[1], "max")))
        {
            return true;
        }
    }
    return false;
}

pub fn path_below_hot(
    allocator: std.mem.Allocator,
    name: []const u8,
    atoms: *AtomInterner,
): DefinePath! {
    let p = DefinePath.init(allocator, .ImportMeta);
    errdefer p.~init();
    p.members.append(atoms.intern("hot")?)?;
    p.members.append(atoms.intern(name)?)?;
    return p;
}

fn defines_without_hot_reloading(
    allocator: std.mem.Allocator,
    atoms: *AtomInterner,
): std.array_list.Managed(Define)! {
    let defines = std.array_list.Managed(Define).init(allocator);
    errdefer {
        for (*d of defines.items) { d.~init(); }
        defines.deinit();
    }
    for (name of HOT_RELOADING_CALLS) {
        let p = path_below_hot(allocator, name, atoms)?;
        defines.append(Define{ path: p, value: DefineValue{ Constant: .Undefined } })?;
    }
    let data_path = path_below_hot(allocator, "data", atoms)?;
    defines.append(Define{ path: data_path, value: DefineValue{ Data: DataValue{ Object: 0 } } })?;
    return defines;
}

pub fn create_application_fold_inputs(
    allocator: std.mem.Allocator,
    provided: *const FoldOptions,
    atoms: *AtomInterner,
    platform: Platforms,
    runs_in_place: bool,
): FoldInputs! {
    let held_in_every_run = if (runs_in_place)
        std.array_list.Managed(Define).init(allocator)
    else
        collect_defines_held_in_every_run(allocator, platform, atoms)?;
    errdefer {
        for (*d of held_in_every_run.items) { d.~init(); }
        held_in_every_run.deinit();
    }

    let defines = defines_without_hot_reloading(allocator, atoms)?;
    defer {
        for (*d of defines.items) { d.~init(); }
        defines.deinit();
    }

    let replaced_by_bun_run = std.array_list.Managed(DefinePath).init(allocator);
    errdefer {
        for (*u of replaced_by_bun_run.items) { u.~init(); }
        replaced_by_bun_run.deinit();
    }
    for (d of defines.items) {
        replaced_by_bun_run.append(d.path.clone(allocator)?)?;
    }
    for (d of provided.defines.items) {
        defines.append(d.clone(allocator)?)?;
    }
    for (u of provided.user_defined.items) {
        replaced_by_bun_run.append(u.clone(allocator)?)?;
    }

    let dropped_calls = std.array_list.Managed(DefinePath).init(allocator);
    errdefer {
        for (*c of dropped_calls.items) { c.~init(); }
        dropped_calls.deinit();
    }
    for (c of provided.dropped_calls.items) {
        dropped_calls.append(c.clone(allocator)?)?;
    }
    for (name of HOT_RELOADING_CALLS) {
        dropped_calls.append(path_below_hot(allocator, name, atoms)?)?;
    }

    let merged_defines = after_constant_globals(allocator, defines.items, move held_in_every_run)?;
    let options = FoldOptions{
        defines: merged_defines,
        user_defined: replaced_by_bun_run,
        dropped_calls: dropped_calls,
        minifies_syntax: provided.minifies_syntax,
        max_string_bytes: MAX_FOLDED_STRING_BYTES,
        max_pattern_bytes: MAX_FOLDED_PATTERN_BYTES,
        checks_pure_reads: true,
    };
    let inputs = FoldInputs.init(move options);
    if (runs_in_place) { inputs.set_runs_in_place(); }
    return inputs;
}

fn append_fact_define(
    allocator: std.mem.Allocator,
    defines: *std.array_list.Managed(Define),
    atoms: *AtomInterner,
    name: []const u8,
    holds: bool,
)! {
    let p = define_path(allocator, name, atoms)?;
    defines.append(Define{ path: p, value: DefineValue{ Constant: Constant{ Boolean: holds } } })?;
}

pub fn create_runtime_fold_inputs(
    allocator: std.mem.Allocator,
    manifest: *const Manifest,
    atoms: *AtomInterner,
    messages: *LoadMessages,
    platform: Platforms,
    facts: ProgramFacts,
): FoldInputs! {
    let defines = runtime_defines(allocator, manifest, atoms, messages)?;
    defer {
        for (*d of defines.items) { d.~init(); }
        defines.deinit();
    }
    append_fact_define(allocator, &defines, atoms, "CAN_LOAD_CODE_AT_RUN_TIME", facts.can_load_code_at_run_time)?;
    append_fact_define(allocator, &defines, atoms, "CAN_LOAD_ADDONS_AT_RUN_TIME", facts.can_load_addons_at_run_time)?;
    append_fact_define(allocator, &defines, atoms, "CAN_BE_CLUSTER_WORKER", facts.can_be_cluster_worker)?;
    append_fact_define(allocator, &defines, atoms, "CAN_REPLACE_BUILT_INS", facts.can_replace_builtins)?;
    append_fact_define(allocator, &defines, atoms, "CAN_REPLACE_BUILT_IN_FUNCTIONS", facts.can_replace_builtin_functions)?;
    append_fact_define(allocator, &defines, atoms, "CAN_REPLACE_PROTOTYPE_FUNCTIONS", facts.can_replace_prototype_functions)?;
    append_fact_define(allocator, &defines, atoms, "PROCESS_REACHES_CODE_ON_ITS_PROTOTYPES", facts.process_reaches_code_on_its_prototypes)?;
    append_fact_define(allocator, &defines, atoms, "WARNINGS_LOAD_NODE_EVENTS", facts.warnings_load_events)?;
    append_fact_define(allocator, &defines, atoms, "CAN_LOAD_NODE_PATH", facts.can_load_node_path)?;
    append_fact_define(allocator, &defines, atoms, "IS_COMPILED_AHEAD_OF_TIME", !facts.takes_first_texts)?;

    let held_in_every_run = collect_defines_held_in_every_run(allocator, platform, atoms)?;
    let merged = after_constant_globals(allocator, defines.items, move held_in_every_run)?;
    let options = FoldOptions{
        defines: merged,
        user_defined: std.array_list.Managed(DefinePath).init(allocator),
        dropped_calls: std.array_list.Managed(DefinePath).init(allocator),
        minifies_syntax: true,
        max_string_bytes: MAX_FOLDED_STRING_BYTES,
        max_pattern_bytes: MAX_FOLDED_PATTERN_BYTES,
        checks_pure_reads: false,
    };
    return FoldInputs.init(move options);
}

fn append_runtime_value_define(
    allocator: std.mem.Allocator,
    out: *std.array_list.Managed(Define),
    atoms: *AtomInterner,
    dotted_name: []const u8,
    kind: RuntimeValueKind,
)! {
    let p = define_path(allocator, dotted_name, atoms)?;
    out.append(Define{ path: p, value: DefineValue{ RuntimeValue: kind } })?;
}

fn append_runtime_const_define(
    allocator: std.mem.Allocator,
    out: *std.array_list.Managed(Define),
    atoms: *AtomInterner,
    dotted_name: []const u8,
    val: Constant,
)! {
    let p = define_path(allocator, dotted_name, atoms)?;
    out.append(Define{ path: p, value: DefineValue{ RuntimeConstant: val } })?;
}

pub fn collect_defines_held_in_every_run(
    allocator: std.mem.Allocator,
    platform: Platforms,
    atoms: *AtomInterner,
): std.array_list.Managed(Define)! {
    let out = std.array_list.Managed(Define).init(allocator);
    errdefer {
        for (*d of out.items) { d.~init(); }
        out.deinit();
    }
    // Locked builtins
    append_runtime_value_define(allocator, &out, atoms, "Object", .Function)?;
    append_runtime_value_define(allocator, &out, atoms, "Object.assign", .Function)?;
    append_runtime_value_define(allocator, &out, atoms, "Object.keys", .Function)?;
    append_runtime_value_define(allocator, &out, atoms, "Object.setPrototypeOf", .Function)?;
    append_runtime_value_define(allocator, &out, atoms, "Array", .Function)?;
    append_runtime_value_define(allocator, &out, atoms, "Array.from", .Function)?;
    append_runtime_value_define(allocator, &out, atoms, "Array.prototype.includes", .Function)?;
    append_runtime_value_define(allocator, &out, atoms, "Symbol", .Function)?;
    append_runtime_value_define(allocator, &out, atoms, "Symbol.iterator", .Symbol)?;
    append_runtime_value_define(allocator, &out, atoms, "Reflect", .Object)?;
    append_runtime_value_define(allocator, &out, atoms, "globalThis.Map", .Function)?;

    // Runtime identity defines
    append_runtime_value_define(allocator, &out, atoms, "Bun", .Object)?;
    append_runtime_value_define(allocator, &out, atoms, "globalThis.Bun", .Object)?;
    append_runtime_value_define(allocator, &out, atoms, "process", .Object)?;
    append_runtime_value_define(allocator, &out, atoms, "globalThis.process", .Object)?;
    append_runtime_const_define(allocator, &out, atoms, "process.isBun", Constant{ Boolean: true })?;
    append_runtime_value_define(allocator, &out, atoms, "process.versions", .Object)?;
    append_runtime_value_define(allocator, &out, atoms, "process.versions.bun", .String)?;
    append_runtime_value_define(allocator, &out, atoms, "process.versions.node", .String)?;
    append_runtime_value_define(allocator, &out, atoms, "process.release", .Object)?;
    const node_atom = atoms.intern("node")?;
    append_runtime_const_define(allocator, &out, atoms, "process.release.name", Constant{ String: node_atom })?;

    const plat_str = if ((platform & PLATFORM_WINDOWS) != 0)
        "win32"
    else if ((platform & PLATFORM_DARWIN) != 0)
        "darwin"
    else
        "linux";
    const plat_atom = atoms.intern(plat_str)?;
    append_runtime_const_define(allocator, &out, atoms, "process.platform", Constant{ String: plat_atom })?;
    return out;
}

pub fn after_constant_globals(
    allocator: std.mem.Allocator,
    defines: []const Define,
    move held_in_every_run: std.array_list.Managed(Define),
): std.array_list.Managed(Define)! {
    let held_list = held_in_every_run;
    defer {
        for (*d of held_list.items) { d.~init(); }
        held_list.deinit();
    }

    let all = std.array_list.Managed(Define).init(allocator);
    errdefer {
        for (*d of all.items) { d.~init(); }
        all.deinit();
    }

    // Constant globals: undefined, NaN, Infinity
    all.append(Define{
        path: DefinePath.init(allocator, DefineRoot{ Global: ATOM_UNDEFINED }),
        value: DefineValue{ Constant: .Undefined },
    })?;
    all.append(Define{
        path: DefinePath.init(allocator, DefineRoot{ Global: ATOM_NAN }),
        value: DefineValue{ Constant: Constant{ Number: std.math.nan(f64) } },
    })?;
    all.append(Define{
        path: DefinePath.init(allocator, DefineRoot{ Global: ATOM_INFINITY }),
        value: DefineValue{ Constant: Constant{ Number: std.math.inf(f64) } },
    })?;

    for (d of defines) {
        all.append(d.clone(allocator)?)?;
    }

    for (held of held_list.items) {
        let keep = true;
        for (define of defines) {
            if (is_at_or_under(&held.path, &define.path) && !is_same_constant(&define, &held)) {
                keep = false;
                break;
            }
        }
        if (keep) {
            all.append(held.clone(allocator)?)?;
        }
    }
    return all;
}

pub fn is_at_or_under(path: *const DefinePath, holder: *const DefinePath): bool {
    if (!path.root.eql(holder.root)) return false;
    if (path.members.items.len < holder.members.items.len) return false;
    let i: usize = 0;
    while (i < holder.members.items.len) : (i += 1) {
        if (path.members.items[i] != holder.members.items[i]) return false;
    }
    return true;
}

pub fn is_same_constant(define: *const Define, held: *const Define): bool {
    if (!define.path.eql(&held.path)) return false;
    switch (define.value) {
        .Constant defined => {
            switch (held.value) {
                .RuntimeConstant h => return defined.eql(h),
                else => return false,
            }
        },
        else => return false,
    }
}

pub fn runtime_defines(
    allocator: std.mem.Allocator,
    manifest: *const Manifest,
    atoms: *AtomInterner,
    messages: *LoadMessages,
): std.array_list.Managed(Define)! {
    let defines = std.array_list.Managed(Define).init(allocator);
    errdefer {
        for (*d of defines.items) { d.~init(); }
        defines.deinit();
    }
    for (entry of manifest.defines) {
        const parsed_opt = parse_json_define_value(entry.json_text, atoms)?;
        if (dv := parsed_opt) {
            if (val := define_value(dv)) {
                let p = define_path(allocator, entry.name, atoms)?;
                defines.append(Define{ path: p, value: val })?;
                continue;
            }
        }
        let msg = std.array_list.Managed(u8).init(allocator);
        defer msg.deinit();
        msg.appendSlice("runtime define ")?;
        msg.appendSlice(entry.name)?;
        msg.appendSlice(" is not valid JSON")?;
        messages.report_internal_error(msg.items)?;
    }
    return defines;
}

pub fn define_path(
    allocator: std.mem.Allocator,
    name: []const u8,
    atoms: *AtomInterner,
): DefinePath! {
    let pos: usize = 0;
    let first_end: usize = name.len;
    let has_dot = false;
    if (dot := std.mem.indexOfScalar(u8, name, '.')) {
        first_end = dot;
        has_dot = true;
    }
    const root_atom = atoms.intern(name[0..first_end])?;
    let p = DefinePath.init(allocator, DefineRoot{ Global: root_atom });
    errdefer p.~init();
    if (!has_dot) return p;
    pos = first_end + 1;
    while (pos <= name.len) {
        const rest = name[pos..];
        let seg_end: usize = rest.len;
        let more = false;
        if (dot := std.mem.indexOfScalar(u8, rest, '.')) {
            seg_end = dot;
            more = true;
        }
        p.members.append(atoms.intern(rest[0..seg_end])?)?;
        if (!more) break;
        pos += seg_end + 1;
    }
    return p;
}

pub fn define_value(value: DataValue): DefineValue? {
    switch (value) {
        .Null => return DefineValue{ Constant: .Null },
        .Boolean b => return DefineValue{ Constant: Constant{ Boolean: b } },
        .Number n => return DefineValue{ Constant: Constant{ Number: n } },
        .String s => return DefineValue{ Constant: Constant{ String: s } },
        .Array, .Object => return DefineValue{ Data: value },
        .Undefined, .BigInt, .Temporal => return null,
    }
}

fn trim_ws(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\n' || s[start] == '\r')) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\n' || s[end - 1] == '\r')) : (end -= 1) {}
    return s[start..end];
}

fn parse_json_define_value(json_text: []const u8, atoms: *AtomInterner): (DataValue?)! {
    const s = trim_ws(json_text);
    if (s.len == 0) return null;
    if (std.mem.eql(u8, s, "null")) return .Null;
    if (std.mem.eql(u8, s, "true")) return DataValue{ Boolean: true };
    if (std.mem.eql(u8, s, "false")) return DataValue{ Boolean: false };
    if (s.len >= 2 && s[0] == '"' && s[s.len - 1] == '"') {
        const atom = atoms.intern(s[1..s.len - 1])?;
        return DataValue{ String: atom };
    }
    if (s.len >= 2 && s[0] == '[' && s[s.len - 1] == ']') {
        return DataValue{ Array: @intCast(s.len) };
    }
    if (s.len >= 2 && s[0] == '{' && s[s.len - 1] == '}') {
        return DataValue{ Object: @intCast(s.len) };
    }
    const parsed_num = std.fmt.parseFloat(f64, s) catch return null;
    return DataValue{ Number: parsed_num };
}

/// Lookup helper mirroring tests: returns the last define value matching `target_path`.
pub fn last_value_at(defines: []const Define, target_path: *const DefinePath): DefineValue? {
    let i: usize = defines.len;
    while (i > 0) {
        i -= 1;
        if (defines[i].path.eql(target_path)) return defines[i].value;
    }
    return null;
}

/// Count defines under a given global root atom.
pub fn count_defines_under_root(defines: []const Define, root: Atom): usize {
    let count: usize = 0;
    const expected = DefineRoot{ Global: root };
    for (d of defines) {
        if (d.path.root.eql(expected)) { count += 1; }
    }
    return count;
}

/// Verification helper mirroring fold_inputs.rs unit tests.
pub fn verify_runtime_defines_json(allocator: std.mem.Allocator): bool! {
    let atoms = AtomInterner.init(allocator)?;
    let messages = LoadMessages.init(allocator);
    const entries: [5]ManifestDefine = [
        ManifestDefine{ name: "process.platform", json_text: "\"linux\"" },
        ManifestDefine{ name: "IS_BUN_DEVELOPMENT", json_text: "true" },
        ManifestDefine{ name: "NOTHING", json_text: "null" },
        ManifestDefine{ name: "COUNT", json_text: "-2" },
        ManifestDefine{ name: "$Labels", json_text: "[\"a\"]" },
    ];
    const manifest = Manifest{ defines: entries[0..5] };
    let defs = runtime_defines(allocator, &manifest, &atoms, &messages)?;
    defer {
        for (*d of defs.items) { d.~init(); }
        defs.deinit();
    }
    return !messages.has_internal_errors() && defs.items.len == 5;
}

pub fn verify_invalid_runtime_define_reports_error(allocator: std.mem.Allocator): bool! {
    let atoms = AtomInterner.init(allocator)?;
    let messages = LoadMessages.init(allocator);
    const entries: [2]ManifestDefine = [
        ManifestDefine{ name: "BROKEN", json_text: "__intrinsic__x" },
        ManifestDefine{ name: "VALID", json_text: "false" },
    ];
    const manifest = Manifest{ defines: entries[0..2] };
    let defs = runtime_defines(allocator, &manifest, &atoms, &messages)?;
    defer {
        for (*d of defs.items) { d.~init(); }
        defs.deinit();
    }
    return messages.has_internal_errors() && defs.items.len == 1;
}

pub fn verify_define_hides_locked_paths(allocator: std.mem.Allocator): bool! {
    let atoms = AtomInterner.init(allocator)?;
    const obj_atom = atoms.intern("Object")?;
    const arr_atom = atoms.intern("Array")?;
    const mine_atom = atoms.intern("Mine")?;

    let renamed = std.array_list.Managed(Define).init(allocator);
    defer {
        for (*d of renamed.items) { d.~init(); }
        renamed.deinit();
    }
    renamed.append(Define{
        path: DefinePath.init(allocator, DefineRoot{ Global: obj_atom }),
        value: DefineValue{ GlobalPath: mine_atom },
    })?;

    let held = collect_defines_held_in_every_run(allocator, PLATFORM_LINUX, &atoms)?;
    let merged = after_constant_globals(allocator, renamed.items, move held)?;
    defer {
        for (*d of merged.items) { d.~init(); }
        merged.deinit();
    }
    return count_defines_under_root(merged.items, obj_atom) == 1
        && count_defines_under_root(merged.items, arr_atom) > 1;
}

pub fn verify_hot_reloading_disabled(allocator: std.mem.Allocator): bool! {
    let atoms = AtomInterner.init(allocator)?;
    let provided = FoldOptions.init(allocator);
    let inputs = create_application_fold_inputs(allocator, &provided, &atoms, PLATFORM_LINUX, false)?;
    for (call_name of HOT_RELOADING_CALLS) {
        let target = path_below_hot(allocator, call_name, &atoms)?;
        let found_define = last_value_at(inputs.options.defines.items, &target) != null;
        let found_dropped = false;
        let di: usize = 0;
        while (di < inputs.options.dropped_calls.items.len) : (di += 1) {
            if (inputs.options.dropped_calls.items[di].eql(&target)) {
                found_dropped = true;
                break;
            }
        }
        if (!found_define || !found_dropped) return false;
    }
    return inputs.options.max_string_bytes == MAX_FOLDED_STRING_BYTES
        && inputs.options.max_pattern_bytes == MAX_FOLDED_PATTERN_BYTES
        && !inputs.runs_in_place;
}

pub fn verify_runs_in_place_omits_held_defines(allocator: std.mem.Allocator): bool! {
    let atoms = AtomInterner.init(allocator)?;
    let provided = FoldOptions.init(allocator);
    let in_place = create_application_fold_inputs(allocator, &provided, &atoms, PLATFORM_LINUX, true)?;
    let bundled = create_application_fold_inputs(allocator, &provided, &atoms, PLATFORM_LINUX, false)?;
    const bun_atom = atoms.intern("Bun")?;
    const in_place_bun = count_defines_under_root(in_place.options.defines.items, bun_atom);
    const bundled_bun = count_defines_under_root(bundled.options.defines.items, bun_atom);
    return in_place.runs_in_place && !bundled.runs_in_place && in_place_bun == 0 && bundled_bun > 0;
}

pub fn verify_runtime_fact_defines_present(allocator: std.mem.Allocator): bool! {
    let atoms = AtomInterner.init(allocator)?;
    let messages = LoadMessages.init(allocator);
    const manifest = Manifest{};
    let facts = NO_FACTS;
    facts.can_load_code_at_run_time = true;
    facts.can_replace_builtins = true;
    facts.takes_first_texts = true;
    let inputs = create_runtime_fold_inputs(allocator, &manifest, &atoms, &messages, PLATFORM_LINUX, facts)?;
    if (messages.has_internal_errors()) return false;
    if (!inputs.options.minifies_syntax) return false;
    let p_code = define_path(allocator, "CAN_LOAD_CODE_AT_RUN_TIME", &atoms)?;
    let p_aot = define_path(allocator, "IS_COMPILED_AHEAD_OF_TIME", &atoms)?;
    const v_code = last_value_at(inputs.options.defines.items, &p_code);
    const v_aot = last_value_at(inputs.options.defines.items, &p_aot);
    if (v_code == null || v_aot == null) return false;
    let code_ok = false;
    switch (v_code.?) {
        .Constant c => { code_ok = c.eql(Constant{ Boolean: true }); },
        else => {},
    }
    let aot_ok = false;
    switch (v_aot.?) {
        .Constant c => { aot_ok = c.eql(Constant{ Boolean: false }); },
        else => {},
    }
    return code_ok && aot_ok;
}

pub fn verify_pure_reads(): bool {
    const p1: [1][]const u8 = ["Object"];
    const p2: [2][]const u8 = ["Object", "assign"];
    const p3: [2][]const u8 = ["Math", "floor"];
    const p4: [2][]const u8 = ["console", "log"];
    return is_read_left_out_where_unused(p1[0..1])
        && is_read_left_out_where_unused(p2[0..2])
        && is_read_left_out_where_unused(p3[0..2])
        && !is_read_left_out_where_unused(p4[0..2]);
}
