// Source: bun-v1.5.0 src/aot/compile/link_stage.rs | Eco: decouple

import table from "../builtins/table.cp";
import paths from "./paths.cp";
import stage_types from "./stage_types.cp";

pub const BuiltinId = table.BuiltinId;
pub const EntryPointPaths = paths.EntryPointPaths;
pub const FolderPaths = paths.FolderPaths;
pub const FileId = stage_types.FileId;
pub const ModuleId = stage_types.ModuleId;
pub const StringId = stage_types.StringId;

pub const Stage = stage_types.Stage;
pub const ProjectId = stage_types.ProjectId;
pub const Shape = stage_types.Shape;
pub enum NameClass { Normal, Index, CanonicalNumericString }
pub const ModuleKind = stage_types.ModuleKind;

pub const EXPLAIN_TEXT: u8 = stage_types.EXPLAIN_TEXT;
pub const EXPLAIN_JSON: u8 = stage_types.EXPLAIN_JSON;
pub const MODULE_FLAG_IS_LIBRARY: u32 = 1 << 0;
pub const MODULE_FLAG_MAY_BE_EVICTED: u32 = 1 << 1;

pub const ProgramFile = stage_types.ProgramFile;

pub struct AdjacentWasm {
    file: FileId,
    bytes: std.array_list.Managed(u8),

    ~init() {
        _.bytes.deinit();
    }
}

pub struct WebAssemblyModule {
    module: ModuleId,
    bytes: std.array_list.Managed(u8),

    ~init() {
        _.bytes.deinit();
    }
}

pub struct ReplaceableBuiltin {
    member: BuiltinId,
    stays_locked: bool,
}

pub struct BuiltinUsedAtStart {
    builtin: BuiltinId,
}

pub struct OpenedName {
    holder: BuiltinId,
    name: StringId,
}

pub struct SourceStamp {
    module: ModuleId,
    low: u32,
    high: u32,
}

pub struct ModuleRecord {
    path: StringId,
    flags: u32,
    kind: ModuleKind,
}

pub struct AddedNameEntry {
    holder: BuiltinId,
    name_bytes: []const u8,
    name_class: NameClass,
}

pub struct LinkModuleMeta {
    file: ProgramFile?,
    is_facade: bool,
    shape: Shape,
}

pub struct LinkStats {
    modules_with_names: usize,
    modules_with_value: usize,
    facades: usize,
}

pub struct LinkProgramState {
    modules: std.array_list.Managed(ModuleRecord),
    web_assembly_modules: std.array_list.Managed(WebAssemblyModule),
    replaceable_builtins: std.array_list.Managed(ReplaceableBuiltin),
    builtins_used_at_start: std.array_list.Managed(BuiltinUsedAtStart),
    opened_names: std.array_list.Managed(OpenedName),
    source_stamps: std.array_list.Managed(SourceStamp),
    strings: std.array_list.Managed([]const u8),

    static fn init(allocator: std.mem.Allocator): LinkProgramState {
        return LinkProgramState{
            modules: std.array_list.Managed(ModuleRecord).init(allocator),
            web_assembly_modules: std.array_list.Managed(WebAssemblyModule).init(allocator),
            replaceable_builtins: std.array_list.Managed(ReplaceableBuiltin).init(allocator),
            builtins_used_at_start: std.array_list.Managed(BuiltinUsedAtStart).init(allocator),
            opened_names: std.array_list.Managed(OpenedName).init(allocator),
            source_stamps: std.array_list.Managed(SourceStamp).init(allocator),
            strings: std.array_list.Managed([]const u8).init(allocator),
        };
    }

    ~init() {
        _.modules.deinit();
        for (*w of _.web_assembly_modules.items) w.~init();
        _.web_assembly_modules.deinit();
        _.replaceable_builtins.deinit();
        _.builtins_used_at_start.deinit();
        _.opened_names.deinit();
        _.source_stamps.deinit();
        _.strings.deinit();
    }

    fn intern_string(*_, bytes: []const u8): StringId! {
        let i: usize = 0;
        while (i < _.strings.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.strings.items[i], bytes)) return @intCast(i);
        }
        const id: StringId = @intCast(_.strings.items.len);
        _.strings.append(bytes)?;
        return id;
    }

    fn insert_replaceable_sorted(*_, member: BuiltinId, stays_locked: bool)! {
        const wire = member.to_wire();
        let lo: usize = 0;
        let hi: usize = _.replaceable_builtins.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.replaceable_builtins.items[mid].member.to_wire();
            if (cur == wire) return;
            if (cur < wire) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        _.replaceable_builtins.insert(lo, ReplaceableBuiltin{
            member: member,
            stays_locked: stays_locked,
        })?;
    }
}

pub struct LinkBuildOptions {
    explain_mask: u8,
    runs_tests: bool,
    runs_in_place: bool,
    lists_modules: bool,
    hands_code_over_beside_program: bool,
    stays_in_compiled_files: bool,
}

pub struct LinkLoadedContents {
    replaced_builtins: []const u32,
    fixed_builtins: []const BuiltinId,
    any_file_may_become_main_module: bool,
    method_that_hands_out_global_object_may_come_out: bool,
    gives_node_module_loader: bool,
    names_added_to_builtins: []const AddedNameEntry,
    base_used_at_start: []const BuiltinId,
}

pub struct LinkStageState {
    options: LinkBuildOptions,
    unreached_runtime_files: std.array_list.Managed(FileId),
    adjacent_web_assembly: std.array_list.Managed(AdjacentWasm),
    written_function_names: std.array_list.Managed(u8),
    stats: LinkStats,

    static fn init(allocator: std.mem.Allocator, options: LinkBuildOptions): LinkStageState {
        return LinkStageState{
            options: options,
            unreached_runtime_files: std.array_list.Managed(FileId).init(allocator),
            adjacent_web_assembly: std.array_list.Managed(AdjacentWasm).init(allocator),
            written_function_names: std.array_list.Managed(u8).init(allocator),
            stats: LinkStats{ modules_with_names: 0, modules_with_value: 0, facades: 0 },
        };
    }

    ~init() {
        _.unreached_runtime_files.deinit();
        for (*w of _.adjacent_web_assembly.items) w.~init();
        _.adjacent_web_assembly.deinit();
        _.written_function_names.deinit();
    }

    fn explains_causes(): bool {
        return (_.options.explain_mask & (EXPLAIN_TEXT | EXPLAIN_JSON)) != 0;
    }

    fn take_unreached_runtime_files(*_, allocator: std.mem.Allocator): (std.array_list.Managed(FileId))! {
        let out = std.array_list.Managed(FileId).init(allocator);
        errdefer out.deinit();
        out.appendSlice(_.unreached_runtime_files.items)?;
        _.unreached_runtime_files.clearRetainingCapacity();
        return out;
    }

    fn attach_adjacent_wasm(*_, program: *LinkProgramState, modules: []const LinkModuleMeta)! {
        for (*entry of _.adjacent_web_assembly.items) {
            let idx: usize = 0;
            while (idx < modules.len) : (idx += 1) {
                if (pf := modules[idx].file) {
                    if (pf.project == .Application && pf.file == entry.file) {
                        let copied = std.array_list.Managed(u8).init(entry.bytes.allocator);
                        errdefer copied.deinit();
                        copied.appendSlice(entry.bytes.items)?;
                        program.web_assembly_modules.append(WebAssemblyModule{
                            module: @intCast(idx),
                            bytes: move copied,
                        })?;
                        break;
                    }
                }
            }
            entry.~init();
        }
        _.adjacent_web_assembly.clearRetainingCapacity();
    }

    fn count_module_shapes(*_, modules: []const LinkModuleMeta) {
        let with_names: usize = 0;
        let with_value: usize = 0;
        let facades: usize = 0;
        for (m of modules) {
            if (m.is_facade) {
                facades += 1;
                continue;
            }
            if (m.file == null) continue;
            switch (m.shape) {
                .Names => with_names += 1,
                .Value => with_value += 1,
                .EsModule, .AsToday => {},
            }
        }
        _.stats.modules_with_names += with_names;
        _.stats.modules_with_value += with_value;
        _.stats.facades += facades;
    }

    fn populate_program_metadata(
        *_,
        program: *LinkProgramState,
        contents: *const LinkLoadedContents,
    )! {
        for (number of contents.replaced_builtins) {
            if (member := BuiltinId.from_wire(number)) {
                program.replaceable_builtins.append(ReplaceableBuiltin{
                    member: member,
                    stays_locked: false,
                })?;
            }
        }
        if (contents.any_file_may_become_main_module) {
            if (main_name := table.find_name("main")) {
                if (member := table.own_member(.Bun, main_name)) {
                    program.insert_replaceable_sorted(member, false)?;
                }
            }
        }
        if (_.options.runs_tests) {
            for (member of contents.fixed_builtins) {
                program.insert_replaceable_sorted(member, true)?;
            }
        }
        for (builtin_id of contents.base_used_at_start) {
            program.builtins_used_at_start.append(BuiltinUsedAtStart{ builtin: builtin_id })?;
        }
        if (contents.method_that_hands_out_global_object_may_come_out) {
            program.builtins_used_at_start.append(BuiltinUsedAtStart{ builtin: .GlobalThis })?;
        }
        if (_.options.runs_tests && contents.gives_node_module_loader) {
            program.builtins_used_at_start.append(BuiltinUsedAtStart{ builtin: .NodeModule })?;
        }
        for (entry of contents.names_added_to_builtins) {
            const name_id = program.intern_string(entry.name_bytes)?;
            if (entry.name_class != .Index && entry.name_class != .CanonicalNumericString) {
                program.opened_names.append(OpenedName{ holder: entry.holder, name: name_id })?;
            }
        }
    }

    fn collect_source_stamps(*_, program: *LinkProgramState)! {
        if (!_.options.runs_in_place) return;
        let idx: usize = 0;
        while (idx < program.modules.items.len) : (idx += 1) {
            const mod = program.modules.items[idx];
            if ((mod.flags & MODULE_FLAG_IS_LIBRARY) != 0) continue;
            if (!_.options.runs_tests && (mod.flags & MODULE_FLAG_MAY_BE_EVICTED) == 0) continue;
            const path = program.strings.items[mod.path];
            if (std.mem.indexOfScalar(u8, path, 0) != null) continue;
            let stat_res = stat_file_stamp(path);
            if (stat_res == null && mod.kind == .Data) {
                if (stripped := strip_form_suffix(path)) {
                    stat_res = stat_file_stamp(stripped);
                }
            }
            if (stamp := stat_res) {
                program.source_stamps.append(SourceStamp{
                    module: @intCast(idx),
                    low: @truncate(stamp),
                    high: @truncate(stamp >> 32),
                })?;
            }
        }
    }
}

fn strip_form_suffix(path: []const u8): ([]const u8)? {
    if (q := std.mem.indexOfScalar(u8, path, '?')) {
        return path[0..q];
    }
    return null;
}

fn stat_file_stamp(path: []const u8): u64? {
    const st = std.fs.cwd().statFile(path) catch return null;
    const mtime_ns: i128 = st.mtime;
    const sec: u64 = @intCast(@divFloor(mtime_ns, 1_000_000_000));
    const nsec: u64 = @intCast(@mod(mtime_ns, 1_000_000_000));
    const size: u64 = st.size;
    return (sec *% 0x9E37_79B9_7F4A_7C15) ^ (nsec *% 0xBF58_476D_1CE4_E5B9) ^ size;
}
