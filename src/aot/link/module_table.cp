// Source: bun-v1.5.0 src/aot/link/module_table.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import builtins_table from "../builtins/table.cp";
import load_proj from "../load/project.cp";
import pkeys from "./program_keys.cp";
import state from "./state.cp";
import tables_mod from "./tables.cp";
import unit_mod from "./unit.cp";

pub const RuntimeModule = builtins_id.RuntimeModule;
pub const ModuleFlags = builtins_table.ModuleFlags;
pub const FileId = load_proj.FileId;
pub const PerProject = load_proj.PerProject;
pub const ProgramFile = load_proj.ProgramFile;
pub const ProjectId = load_proj.ProjectId;
pub const AtomInterner = pkeys.AtomInterner;
pub const KeyContext = pkeys.KeyContext;
pub const ModuleRef = pkeys.ModuleRef;
pub const ProgramModule = pkeys.ProgramModule;
pub const ModuleTable = state.ModuleTable;
pub const LinkTables = tables_mod.LinkTables;
pub const LinkUnit = unit_mod.LinkUnit;

pub struct ModuleRequestTarget {
    target: ModuleRef,
}

pub struct ProjectModuleLookup {
    ctx: *!?,
    record_files: []const FileId,
    other_modules: []const ModuleRef,
    runtime_named_modules: []const RuntimeModule,
    key_context: KeyContext,
    has_record_fn: *const fn (*!?, FileId): bool,
    is_unit_optional_fn: *const fn (*!?, ProgramFile): bool,
    requests_of_fn: *const fn (*!?, ModuleRef): []const ModuleRequestTarget,

    fn hasRecord(file: FileId): bool {
        return _.has_record_fn(_.ctx, file);
    }

    fn isUnitOptional(file: ProgramFile): bool {
        return _.is_unit_optional_fn(_.ctx, file);
    }

    fn requestsOf(requester: ModuleRef): []const ModuleRequestTarget {
        return _.requests_of_fn(_.ctx, requester);
    }
}

struct ModuleSortCtx {
    atoms: AtomInterner,
}

fn moduleLessThan(ctx: ModuleSortCtx, a: ProgramModule, b: ProgramModule): bool {
    return pkeys.compareProgramModules(a, b, ctx.atoms) == .lt;
}

pub fn findUnit(units: []const LinkUnit, module: ProgramModule): u32? {
    const target_file = module.file() ?? return null;
    let lo: usize = 0;
    let hi: usize = units.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ord = units[mid].file.order(target_file);
        if (ord == .lt) {
            lo = mid + 1;
        } else if (ord == .gt) {
            hi = mid;
        } else {
            return @as(u32, @intCast(mid));
        }
    }
    return null;
}

fn addNamedModule(
    projects: *const PerProject(ProjectModuleLookup),
    modules: *std.array_list.Managed(ProgramModule),
    known_modules: *std.AutoHashMap(ProgramModule, void),
    module: ProgramModule,
)! {
    switch (module) {
        .File f => {
            const has_record = projects.get(f.project).hasRecord(f.file);
            std.debug.assert(has_record);
        },
        else => {
            const gop = known_modules.getOrPut(module)?;
            if (!gop.found_existing) {
                modules.append(module)?;
            }
        },
    }
}

fn addRequestedRecords(
    projects: *const PerProject(ProjectModuleLookup),
    modules: *std.array_list.Managed(ProgramModule),
    known_modules: *std.AutoHashMap(ProgramModule, void),
)! {
    let visited: usize = 0;
    while (visited < modules.items.len) {
        const module = modules.items[visited];
        visited += 1;
        const own = module.inOwnProject() ?? continue;
        const proj = projects.get(own.project);
        const context = proj.key_context;
        for (req of proj.requestsOf(own.module)) {
            const target = context.module(req.target);
            switch (target) {
                .Inner, .Facade, .Check => {
                    const gop = known_modules.getOrPut(target)?;
                    if (!gop.found_existing) {
                        modules.append(target)?;
                    }
                },
                .File, .Runtime, .External => {},
            }
        }
    }
}

pub fn collectModules(
    allocator: std.mem.Allocator,
    projects: *const PerProject(ProjectModuleLookup),
    units: []const LinkUnit,
    tables: []const LinkTables,
    atoms: AtomInterner,
): ModuleTable! {
    let table = ModuleTable.init(allocator);
    errdefer table.~init();

    for (project of ProjectId.ALL) {
        const proj = projects.get(project);
        for (file_id of proj.record_files) {
            const pf = ProgramFile{ project: project, file: file_id };
            const mod = ProgramModule{ File: pf };
            if (!proj.isUnitOptional(pf) || findUnit(units, mod) != null) {
                table.modules.append(mod)?;
            }
        }
    }

    let known_modules = std.AutoHashMap(ProgramModule, void).init(allocator);
    defer known_modules.deinit();

    for (project of ProjectId.ALL) {
        const proj = projects.get(project);
        const context = proj.key_context;
        for (other of proj.other_modules) {
            addNamedModule(projects, &table.modules, &known_modules, context.module(other))?;
        }
        for (rt_mod of proj.runtime_named_modules) {
            const data = builtins_table.moduleData(rt_mod);
            if ((data.flags & ModuleFlags.HAS_SOURCE) == 0) {
                addNamedModule(projects, &table.modules, &known_modules, ProgramModule{ Runtime: rt_mod })?;
            }
        }
    }

    for (named of tables) {
        const count = @min(named.modules.items.len, @as(usize, named.lengths.modules));
        for (mod of named.modules.items[0..count]) {
            addNamedModule(projects, &table.modules, &known_modules, mod)?;
        }
    }

    addRequestedRecords(projects, &table.modules, &known_modules)?;

    std.mem.sort(ProgramModule, table.modules.items, ModuleSortCtx{ atoms: atoms }, moduleLessThan);
    std.debug.assert(table.modules.items.len <= std.math.maxInt(u32));

    let idx: usize = 0;
    while (idx < table.modules.items.len) : (idx += 1) {
        table.index_by_module.put(table.modules.items[idx], @as(u32, @intCast(idx)))?;
    }
    return move table;
}

pub fn countOfModule(table: *const ModuleTable, target: ProgramModule): usize {
    let count: usize = 0;
    for (listed of table.modules.items) {
        if (listed.eql(target)) count += 1;
    }
    return count;
}

pub fn isSortedByProgramOrder(table: *const ModuleTable, atoms: AtomInterner): bool {
    const mods = table.modules.items;
    if (mods.len <= 1) return true;
    let i: usize = 1;
    while (i < mods.len) : (i += 1) {
        if (pkeys.compareProgramModules(mods[i - 1], mods[i], atoms) == .gt) {
            return false;
        }
    }
    return true;
}

pub fn collectFileModules(
    allocator: std.mem.Allocator,
    table: *const ModuleTable,
): (std.array_list.Managed(ProgramFile))! {
    let files = std.array_list.Managed(ProgramFile).init(allocator);
    errdefer files.deinit();
    for (mod of table.modules.items) {
        switch (mod) {
            .File f => files.append(f)?,
            else => break,
        }
    }
    return move files;
}

pub fn verifyTableIndexConsistency(table: *const ModuleTable): bool {
    let i: usize = 0;
    while (i < table.modules.items.len) : (i += 1) {
        if (table.indexOf(table.modules.items[i]) != @as(u32, @intCast(i))) {
            return false;
        }
    }
    return true;
}

pub fn collectUniqueRuntimeModules(
    allocator: std.mem.Allocator,
    table: *const ModuleTable,
): (std.array_list.Managed(RuntimeModule))! {
    let out = std.array_list.Managed(RuntimeModule).init(allocator);
    errdefer out.deinit();
    for (mod of table.modules.items) {
        switch (mod) {
            .Runtime rt => out.append(rt)?,
            else => {},
        }
    }
    return move out;
}

pub fn collectExternalModuleCount(table: *const ModuleTable): usize {
    let count: usize = 0;
    for (mod of table.modules.items) {
        switch (mod) {
            .External => count += 1,
            else => {},
        }
    }
    return count;
}

pub fn findFirstRecordOfFile(table: *const ModuleTable, file: ProgramFile): u32? {
    const mod = ProgramModule{ File: file };
    return table.index_by_module.get(mod);
}

pub fn countRecordsOfFile(table: *const ModuleTable, file: ProgramFile): usize {
    let count: usize = 0;
    for (mod of table.modules.items) {
        if (f := mod.file()) {
            if (f.eql(file)) count += 1;
        }
    }
    return count;
}
