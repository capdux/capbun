// Source: bun-v1.5.0 src/aot/modules/synthetic_exports.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";
import bindings_mod from "./bindings.cp";
import failures_mod from "./failures.cp";
import interop_mod from "./interop.cp";

pub const Platforms = builtins_id.Platforms;
pub const RuntimeModule = builtins_id.RuntimeModule;
pub const FileId = load_proj.FileId;
pub const SourceKind = load_sources.SourceKind;
pub const Atom = bindings_mod.Atom;
pub const SyntheticExport = bindings_mod.SyntheticExport;
pub const SyntheticExportId = bindings_mod.SyntheticExportId;
pub const ModuleRef = failures_mod.ModuleRef;
pub const ModuleKind = interop_mod.ModuleKind;

pub struct SyntheticExportKey {
    module: ModuleRef,
    name: Atom,

    fn eql(other: SyntheticExportKey): bool {
        return _.module.eql(other.module) && _.name == other.name;
    }
}

pub struct SyntheticExportEntry {
    id: SyntheticExportId,
    export_item: SyntheticExport,
}

pub struct SyntheticExports {
    list: std.array_list.Managed(SyntheticExport),
    keys: std.array_list.Managed(SyntheticExportKey),

    ~init() {
        _.list.deinit();
        _.keys.deinit();
    }

    fn idOf(module: ModuleRef, name: Atom): SyntheticExportId? {
        let i: usize = 0;
        while (i < _.keys.items.len) : (i += 1) {
            if (_.keys.items[i].module.eql(module) && _.keys.items[i].name == name) {
                return SyntheticExportId{ raw: u32(i) };
            }
        }
        return null;
    }

    fn len(): usize { return _.list.items.len; }
    fn slice(): []const SyntheticExport { return _.list.items; }

    fn intoList(move _): std.array_list.Managed(SyntheticExport) {
        _.keys.deinit();
        return move _.list;
    }
}

pub struct ReplacedNames {
    names: []const SyntheticExportKey,
    modules: []const ModuleRef,
    is_every_module: bool,

    fn containsName(key: SyntheticExportKey): bool {
        for (n of _.names) { if (n.eql(key)) return true; }
        return false;
    }

    fn containsModule(module: ModuleRef): bool {
        for (m of _.modules) { if (m.eql(module)) return true; }
        return false;
    }
}

pub enum Presence: u8 {
    Required = 0,
    Optional = 1,
}

pub union(enum) PendingBinding {
    Synthetic: SyntheticExportKey,
    CapturedBuiltin: SyntheticExportKey,
    Bound: void,
}

pub union(enum) NamedMemberPending {
    Binding: PendingBinding,
    Fixed: void,
}

pub struct FileImportsView {
    bindings: []const PendingBinding,
    members: []const PendingBinding,
    jsx: []const PendingBinding,
    named_members: []const NamedMemberPending,
}

pub struct RuntimeMemberKey {
    module: RuntimeModule,
    name: Atom,
}

pub union(enum) Resolution {
    Synthetic: SyntheticExportKey,
    RuntimeMember: RuntimeMemberKey,
    Other: void,
}

pub enum BuiltinModuleExportKind: u8 {
    Known = 0,
    Absent = 1,
    Unknown = 2,
    PropertyOfNamespace = 3,
}

pub struct KnownMembersView {
    ctx: *!?,
    platform: Platforms,
    module_kind_fn: *const fn (*!?, ModuleRef): ModuleKind,
    runtime_source_module_fn: *const fn (*!?, FileId): RuntimeModule?,
    find_module_export_fn: *const fn (*!?, RuntimeModule, Atom, Platforms): BuiltinModuleExportKind,

    fn has(module: ModuleRef, name: Atom): bool {
        const rt: RuntimeModule = switch (module) {
            .Runtime r => r,
            .File f => blk: {
                if (_.module_kind_fn(_.ctx, module) != .RuntimeSource) return false;
                break :blk _.runtime_source_module_fn(_.ctx, f) ?? return false;
            },
            else => return false,
        };
        return switch (_.find_module_export_fn(_.ctx, rt, name, _.platform)) {
            .Known => true,
            .Absent, .Unknown, .PropertyOfNamespace => false,
        };
    }
}

pub struct SyntheticExportsView {
    ctx: *!?,
    record_files: []const FileId,
    imports: []const FileImportsView,
    seen_namespaces: []const FileId,
    known_members: KnownMembersView,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
    compare_modules_fn: *const fn (*!?, ModuleRef, ModuleRef): std.math.Order,
    is_uncompiled_code_fn: *const fn (*!?, ModuleRef): bool,
    table_resolutions_fn: *const fn (*!?, FileId): []const Resolution,
    statements_ahead_of_stars_fn: *const fn (*!?): []const Resolution,
    commonjs_read_by_own_text_fn: *const fn (*!?): []const SyntheticExportKey,
    commonjs_is_copied_fn: *const fn (*!?, ModuleRef, Atom): bool,
    commonjs_spread_sources_fn: *const fn (*!?, ModuleRef, Atom): []const ModuleRef,
    commonjs_names_of_fn: *const fn (*!?, ModuleRef): ([]const Atom)?,
    resolve_required_fn: *const fn (*!?, ModuleRef, Atom): Resolution,
    resolve_in_fn: *const fn (*!?, ModuleRef, Atom): Resolution,
}

struct SyntheticExportKeys {
    keys: std.array_list.Managed(SyntheticExportKey),
    required: std.array_list.Managed(bool),

    static fn init(allocator: std.mem.Allocator): SyntheticExportKeys {
        return SyntheticExportKeys{
            keys: std.array_list.Managed(SyntheticExportKey).init(allocator),
            required: std.array_list.Managed(bool).init(allocator),
        };
    }

    ~init() {
        _.keys.deinit();
        _.required.deinit();
    }

    fn findIndex(key: SyntheticExportKey): usize? {
        let i: usize = 0;
        while (i < _.keys.items.len) : (i += 1) {
            if (_.keys.items[i].eql(key)) return i;
        }
        return null;
    }

    fn add(*_, key: SyntheticExportKey, presence: Presence)! {
        if (idx := _.findIndex(key)) {
            if (presence == .Required) _.required.items[idx] = true;
            return;
        }
        _.keys.append(key)?;
        _.required.append(presence == .Required)?;
    }

    fn addResolution(*_, resolution: Resolution)! {
        switch (resolution) {
            .Synthetic key => _.add(key, .Optional)?,
            .RuntimeMember, .Other => {},
        }
    }

    fn isRequired(key: SyntheticExportKey): bool {
        if (idx := _.findIndex(key)) return _.required.items[idx];
        return false;
    }

    /// The names that the names listed are copies of, and those that literals spread under them.
    fn addNamesBehind(*_, view: *const SyntheticExportsView)! {
        let position: usize = 0;
        while (position < _.keys.items.len) : (position += 1) {
            const key = _.keys.items[position];
            if (view.commonjs_is_copied_fn(view.ctx, key.module, key.name)) {
                _.addResolution(view.resolve_required_fn(view.ctx, key.module, key.name))?;
            }
            for (source of view.commonjs_spread_sources_fn(view.ctx, key.module, key.name)) {
                _.addResolution(view.resolve_required_fn(view.ctx, source, key.name))?;
            }
        }
    }
}

fn collectSyntheticExportKeys(
    allocator: std.mem.Allocator,
    view: *const SyntheticExportsView,
): SyntheticExportKeys! {
    let keys = SyntheticExportKeys.init(allocator);
    errdefer keys.~init();
    for (file_imports of view.imports) {
        for (b of file_imports.bindings) addPendingBinding(&keys, b, .Required)?;
        for (b of file_imports.members) addPendingBinding(&keys, b, .Optional)?;
        for (b of file_imports.jsx) addPendingBinding(&keys, b, .Required)?;
        for (nm of file_imports.named_members) {
            switch (nm) {
                .Binding b => addPendingBinding(&keys, b, .Optional)?,
                .Fixed => {},
            }
        }
    }
    for (file of view.record_files) {
        for (res of view.table_resolutions_fn(view.ctx, file)) {
            switch (res) {
                .Synthetic key => keys.add(key, .Required)?,
                .RuntimeMember rm => keys.add(SyntheticExportKey{ module: ModuleRef{ Runtime: rm.module }, name: rm.name }, .Required)?,
                .Other => {},
            }
        }
    }
    for (named of view.statements_ahead_of_stars_fn(view.ctx)) {
        switch (named) {
            .Synthetic key => keys.add(key, .Required)?,
            .RuntimeMember, .Other => {},
        }
    }
    for (pair of view.commonjs_read_by_own_text_fn(view.ctx)) {
        keys.addResolution(view.resolve_required_fn(view.ctx, pair.module, pair.name))?;
    }
    for (file of view.seen_namespaces) {
        const module = ModuleRef{ File: file };
        if (names := view.commonjs_names_of_fn(view.ctx, module)) {
            for (name of names) {
                keys.addResolution(view.resolve_in_fn(view.ctx, module, name))?;
            }
        }
    }
    return move keys;
}

fn addPendingBinding(keys: *SyntheticExportKeys, binding: PendingBinding, presence: Presence)! {
    switch (binding) {
        .Synthetic key => keys.add(key, presence)?,
        .CapturedBuiltin key => keys.add(key, presence)?,
        .Bound => {},
    }
}

/// Compare two UTF-8 slices in JS UTF-16 code unit order (exact ASCII fast path + UTF-16 decode).
pub fn compareCodeUnits(a: []const u8, b: []const u8): std.math.Order {
    let i: usize = 0;
    const min_len = @min(a.len, b.len);
    while (i < min_len && a[i] < 0x80 && b[i] < 0x80) : (i += 1) {
        if (a[i] != b[i]) return std.math.order(a[i], b[i]);
    }
    return std.mem.order(u8, a[i..], b[i..]);
}

struct SortKeyCtx {
    view: *const SyntheticExportsView,
}

fn lessSyntheticKey(ctx: SortKeyCtx, a: SyntheticExportKey, b: SyntheticExportKey): bool {
    const mod_ord = ctx.view.compare_modules_fn(ctx.view.ctx, a.module, b.module);
    if (mod_ord != .eq) return mod_ord == .lt;
    const a_bytes = ctx.view.atom_bytes_fn(ctx.view.ctx, a.name);
    const b_bytes = ctx.view.atom_bytes_fn(ctx.view.ctx, b.name);
    return compareCodeUnits(a_bytes, b_bytes) == .lt;
}

pub fn numberSyntheticExports(
    allocator: std.mem.Allocator,
    view: *const SyntheticExportsView,
    replaced: ReplacedNames,
): SyntheticExports! {
    let found = collectSyntheticExportKeys(allocator, view)?;
    for (key of replaced.names) found.add(key, .Optional)?;
    found.addNamesBehind(view)?;

    let sorted_keys = std.array_list.Managed(SyntheticExportKey).init(allocator);
    errdefer sorted_keys.deinit();
    sorted_keys.appendSlice(found.keys.items)?;
    std.mem.sort(SyntheticExportKey, sorted_keys.items, SortKeyCtx{ view: view }, lessSyntheticKey);

    let list = std.array_list.Managed(SyntheticExport).init(allocator);
    errdefer list.deinit();
    list.ensureTotalCapacity(sorted_keys.items.len)?;
    for (key of sorted_keys.items) {
        std.debug.assert(!view.is_uncompiled_code_fn(view.ctx, key.module));
        const can_be_absent = !found.isRequired(key);
        const is_bun_test = switch (key.module) { .Runtime rt => rt == .BunTest, else => false };
        const is_replaceable = replaced.containsName(key)
            || (replaced.is_every_module && !is_bun_test)
            || replaced.containsModule(key.module);
        list.appendAssumeCapacity(SyntheticExport{
            module: key.module,
            name: key.name,
            is_known_member: can_be_absent || view.known_members.has(key.module, key.name),
            is_replaceable: is_replaceable,
        });
    }
    return SyntheticExports{ list: move list, keys: move sorted_keys };
}

// ---------------------------------------------------------------------------
// Deterministic self-verification helpers mirroring synthetic_exports::tests
// ---------------------------------------------------------------------------

pub fn filterReplaceableNames(
    allocator: std.mem.Allocator,
    exports: *const SyntheticExports,
): (std.array_list.Managed(Atom))! {
    let out = std.array_list.Managed(Atom).init(allocator);
    errdefer out.deinit();
    for (exp of exports.list.items) {
        if (exp.is_replaceable) out.append(exp.name)?;
    }
    return move out;
}

pub fn countUnknownMembers(exports: *const SyntheticExports): usize {
    let count: usize = 0;
    for (exp of exports.list.items) {
        if (!exp.is_known_member) count += 1;
    }
    return count;
}

pub fn hasUniqueKeys(exports: *const SyntheticExports): bool {
    let i: usize = 0;
    while (i < exports.keys.items.len) : (i += 1) {
        let j = i + 1;
        while (j < exports.keys.items.len) : (j += 1) {
            if (exports.keys.items[i].eql(exports.keys.items[j])) return false;
        }
    }
    return true;
}

pub fn collectIdsForModule(
    allocator: std.mem.Allocator,
    exports: *const SyntheticExports,
    module: ModuleRef,
): (std.array_list.Managed(SyntheticExportId))! {
    let ids = std.array_list.Managed(SyntheticExportId).init(allocator);
    errdefer ids.deinit();
    let i: usize = 0;
    while (i < exports.list.items.len) : (i += 1) {
        if (exports.list.items[i].module.eql(module)) {
            ids.append(SyntheticExportId{ raw: u32(i) })?;
        }
    }
    return move ids;
}

pub fn isBunTestNonReplaceable(exports: *const SyntheticExports, replaced: ReplacedNames): bool {
    if (!replaced.is_every_module) return true;
    for (exp of exports.list.items) {
        const is_bt = switch (exp.module) { .Runtime rt => rt == .BunTest, else => false };
        if (is_bt && !replaced.containsName(SyntheticExportKey{ module: exp.module, name: exp.name })
            && !replaced.containsModule(exp.module)) {
            if (exp.is_replaceable) return false;
        }
    }
    return true;
}

pub fn buildSyntheticEntries(
    allocator: std.mem.Allocator,
    exports: *const SyntheticExports,
): (std.array_list.Managed(SyntheticExportEntry))! {
    let out = std.array_list.Managed(SyntheticExportEntry).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(exports.list.items.len)?;
    let i: usize = 0;
    while (i < exports.list.items.len) : (i += 1) {
        out.appendAssumeCapacity(SyntheticExportEntry{
            id: SyntheticExportId{ raw: u32(i) },
            export_item: exports.list.items[i],
        });
    }
    return move out;
}

pub fn verifyOrderMonotonic(
    view: *const SyntheticExportsView,
    exports: *const SyntheticExports,
): bool {
    const ctx = SortKeyCtx{ view: view };
    let i: usize = 1;
    while (i < exports.keys.items.len) : (i += 1) {
        if (lessSyntheticKey(ctx, exports.keys.items[i], exports.keys.items[i - 1])) return false;
    }
    return true;
}
