// Source: bun-v1.5.0 src/aot/load/locked_builtin_defines.rs | Eco: decouple

pub type Atom = u32;
pub type BuiltinId = u16;
pub type Platforms = u8;

pub const PLATFORM_LINUX: Platforms = 1;
pub const PLATFORM_MACOS: Platforms = 2;
pub const PLATFORM_WINDOWS: Platforms = 4;

pub const BUILTIN_GLOBAL_THIS: BuiltinId = 0;
pub const BUILTIN_PROCESS: BuiltinId = 1;
pub const BUILTIN_FUNCTION_PROTOTYPE: BuiltinId = 2;

pub enum BuiltinKind: u8 { Function, Constructor, Namespace, Prototype, Constant, Value }
pub enum Mutability: u8 { AlwaysLocked, Configurable, Writable }
pub enum RuntimeValueKind: u8 { Function, Object, Symbol }
pub enum Constant { Boolean: bool, String: Atom }
pub enum DefineRoot { Global: Atom }
pub struct DefinePath { root: DefineRoot, members: []const Atom }
pub enum DefineValue { RuntimeValue: RuntimeValueKind, RuntimeConstant: Constant }
pub struct Define { path: DefinePath, value: DefineValue }

pub struct BuiltinTableEntry {
    id: BuiltinId,
    canonical: BuiltinId,
    name: []const u8,
    kind: BuiltinKind,
    mutability: Mutability,
    platforms: Platforms,
    is_callable: bool,
    is_symbol_name: bool,
    is_well_known_symbol: bool,
    members: []const BuiltinId,
}

pub struct BuiltinTable {
    entries: []const BuiltinTableEntry,

    fn entry(id: BuiltinId): BuiltinTableEntry { return _.entries[id]; }
    fn canonical_id(id: BuiltinId): BuiltinId { return _.entries[id].canonical; }
    fn is_callable(id: BuiltinId): bool { return _.entries[id].is_callable; }
    fn well_known_symbol(id: BuiltinId): bool { return _.entries[id].is_well_known_symbol; }
    fn exists_on(id: BuiltinId, platform: Platforms): bool { return (_.entries[id].platforms & platform) != 0; }
    fn members_of(id: BuiltinId): []const BuiltinId { return _.entries[id].members; }
    fn is_locked(id: BuiltinId): bool { return _.entries[id].mutability == .AlwaysLocked; }
}

pub struct AtomArena {
    allocator: std.mem.Allocator,
    slices: std.array_list.Managed(std.array_list.Managed(Atom)),

    static fn init(allocator: std.mem.Allocator): AtomArena {
        return AtomArena{
            allocator: allocator,
            slices: std.array_list.Managed(std.array_list.Managed(Atom)).init(allocator),
        };
    }

    ~init() {
        for (*buf of _.slices.items) {
            buf.deinit();
        }
        _.slices.deinit();
    }

    fn alloc_slice_copy(*_, items: []const Atom): ([]const Atom)! {
        let buf = std.array_list.Managed(Atom).init(_.allocator);
        errdefer buf.deinit();
        buf.appendSlice(items)?;
        const slice = buf.items;
        _.slices.append(buf)?;
        return slice;
    }
}

pub struct Interner {
    allocator: std.mem.Allocator,
    entries: std.array_list.Managed(std.array_list.Managed(u8)),
    map: std.StringHashMap(Atom),

    static fn init(allocator: std.mem.Allocator): Interner {
        return Interner{
            allocator: allocator,
            entries: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            map: std.StringHashMap(Atom).init(allocator),
        };
    }

    ~init() {
        for (*item of _.entries.items) {
            item.deinit();
        }
        _.entries.deinit();
        _.map.deinit();
    }

    fn intern(*_, text: []const u8): Atom! {
        if (existing := _.map.get(text)) {
            return existing;
        }
        const id: Atom = @intCast(_.entries.items.len);
        let buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        const key = buf.items;
        _.entries.append(buf)?;
        _.map.put(key, id)?;
        return id;
    }

    fn bytes(atom: Atom): []const u8 {
        return _.entries.items[atom].items;
    }
}

pub fn runtime_value_kind(tbl: *const BuiltinTable, object: BuiltinId): RuntimeValueKind? {
    if (tbl.is_callable(object)) {
        return .Function;
    }
    const kind = tbl.entry(object).kind;
    switch (kind) {
        .Namespace, .Prototype => return .Object,
        .Constant => {
            if (tbl.well_known_symbol(object)) {
                return .Symbol;
            }
            return null;
        },
        else => return null,
    }
}

struct LockedPathWalk {
    tbl: *const BuiltinTable,
    platform: Platforms,
    mem_arena: *AtomArena,
    atoms: *Interner,
    names: std.array_list.Managed(Atom),
    holders: std.array_list.Managed(BuiltinId),
    defines: std.array_list.Managed(Define),

    ~init() {
        _.names.deinit();
        _.holders.deinit();
        _.defines.deinit();
    }

    fn contains_holder(object: BuiltinId): bool {
        for (h of _.holders.items) {
            if (h == object) return true;
        }
        return false;
    }

    fn add_location(*_, location: BuiltinId)! {
        const object = _.tbl.canonical_id(location);
        const entry = _.tbl.entry(location);
        const kind = runtime_value_kind(_.tbl, object) ?? return;
        if (entry.mutability != .AlwaysLocked || entry.is_symbol_name || !_.tbl.exists_on(location, _.platform)) {
            return;
        }
        const name = _.atoms.intern(entry.name)?;
        _.names.append(name)?;
        const members = _.mem_arena.alloc_slice_copy(_.names.items[1..])?;
        _.defines.append(Define{
            path: DefinePath{
                root: DefineRoot{ Global: _.names.items[0] },
                members: members,
            },
            value: DefineValue{ RuntimeValue: kind },
        })?;
        if (!_.contains_holder(object)) {
            _.holders.append(object)?;
            for (member of _.tbl.members_of(object)) {
                _.add_location(member)?;
            }
            * = _.holders.pop();
        }
        * = _.names.pop();
    }
}

pub fn locked_builtin_defines(
    allocator: std.mem.Allocator,
    tbl: *const BuiltinTable,
    platform: Platforms,
    mem_arena: *AtomArena,
    atoms: *Interner,
): std.array_list.Managed(Define)! {
    let walk = LockedPathWalk{
        tbl: tbl,
        platform: platform,
        mem_arena: mem_arena,
        atoms: atoms,
        names: std.array_list.Managed(Atom).init(allocator),
        holders: std.array_list.Managed(BuiltinId).init(allocator),
        defines: std.array_list.Managed(Define).init(allocator),
    };
    for (global of tbl.members_of(BUILTIN_GLOBAL_THIS)) {
        walk.add_location(global)?;
    }
    walk.add_location(BUILTIN_GLOBAL_THIS)?;
    const out = walk.defines;
    walk.defines = std.array_list.Managed(Define).init(allocator);
    return out;
}

pub enum KnownValue { Object, True, Text: []const u8 }
pub struct RuntimeIdentityEntry { names: []const []const u8, known: KnownValue }

pub const PACKAGE_JSON_VERSION: []const u8 = "1.5.0";
pub const REPORTED_NODEJS_VERSION: []const u8 = "24.3.0";

const PATH_IS_BUN = [ "process", "isBun" ];
const PATH_VERSIONS = [ "process", "versions" ];
const PATH_VERSIONS_BUN = [ "process", "versions", "bun" ];
const PATH_VERSIONS_NODE = [ "process", "versions", "node" ];
const PATH_RELEASE = [ "process", "release" ];
const PATH_RELEASE_NAME = [ "process", "release", "name" ];

pub const RUNTIME_IDENTITY: [6]RuntimeIdentityEntry = [
    RuntimeIdentityEntry{ names: &PATH_IS_BUN, known: .True },
    RuntimeIdentityEntry{ names: &PATH_VERSIONS, known: .Object },
    RuntimeIdentityEntry{ names: &PATH_VERSIONS_BUN, known: KnownValue{ Text: PACKAGE_JSON_VERSION } },
    RuntimeIdentityEntry{ names: &PATH_VERSIONS_NODE, known: KnownValue{ Text: REPORTED_NODEJS_VERSION } },
    RuntimeIdentityEntry{ names: &PATH_RELEASE, known: .Object },
    RuntimeIdentityEntry{ names: &PATH_RELEASE_NAME, known: KnownValue{ Text: "node" } },
];

pub fn runtime_identity_defines(
    allocator: std.mem.Allocator,
    mem_arena: *AtomArena,
    atoms: *Interner,
): std.array_list.Managed(Define)! {
    const global_this = atoms.intern("globalThis")?;
    let defines = std.array_list.Managed(Define).init(allocator);
    errdefer defines.deinit();
    defines.ensureTotalCapacity(2 * RUNTIME_IDENTITY.len)?;
    let name_buf = std.array_list.Managed(Atom).init(allocator);
    defer name_buf.deinit();
    for (item of RUNTIME_IDENTITY) {
        name_buf.clearRetainingCapacity();
        for (part of item.names) {
            name_buf.append(atoms.intern(part)?)?;
        }
        const value: DefineValue = switch (item.known) {
            .Object => DefineValue{ RuntimeValue: .Object },
            .True => DefineValue{ RuntimeConstant: Constant{ Boolean: true } },
            .Text text => DefineValue{ RuntimeConstant: Constant{ String: atoms.intern(text)? } },
        };
        const direct_members = mem_arena.alloc_slice_copy(name_buf.items[1..])?;
        defines.append(Define{
            path: DefinePath{ root: DefineRoot{ Global: name_buf.items[0] }, members: direct_members },
            value: value,
        })?;
        const global_members = mem_arena.alloc_slice_copy(name_buf.items)?;
        defines.append(Define{
            path: DefinePath{ root: DefineRoot{ Global: global_this }, members: global_members },
            value: value,
        })?;
    }
    return defines;
}
