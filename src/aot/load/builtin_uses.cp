// Source: bun-v1.5.0 src/aot/load/builtin_uses.rs | Eco: decouple

import builtins_mod from "../builtins/mod.cp";
import resolve_mod from "../builtins/resolve.cp";
import table from "../builtins/table.cp";

pub const BuiltinNames = builtins_mod.BuiltinNames; pub const Platforms = builtins_mod.Platforms;
pub const RuntimeFunction = builtins_mod.RuntimeFunction; pub const RuntimeModule = builtins_mod.RuntimeModule;
pub const RuntimeUses = builtins_mod.RuntimeUses; pub const ModuleFlags = table.ModuleFlags;
pub const ImportSiteKind = resolve_mod.ImportSiteKind; pub const ImportTargetEntry = resolve_mod.ImportTargetEntry;
pub const ImportTargets = resolve_mod.ImportTargets; pub const LanguageMembers = resolve_mod.LanguageMembers;
pub const ResolveInput = resolve_mod.ResolveInput; pub const ResolvedBuiltins = resolve_mod.ResolvedBuiltins;
pub const SourceDialect = resolve_mod.SourceDialect;

pub const REACT_DECLARATIONS_PATH: []const u8 = "/$bun/types/react-compiler.d.ts";
pub struct HostModuleId { raw: u16 = 0 }
pub struct ModuleSourceResolution { path: std.array_list.Managed(u8), id: HostModuleId }

pub union(enum) HostResolution {
    Module: HostModuleId, Path: std.array_list.Managed(u8), ModuleSource: ModuleSourceResolution, Other: void,
    ~init() { switch (_) { .Path p => p.deinit(), .ModuleSource ms => ms.path.deinit(), else => {} } }
}

pub union(enum) SiteResolutionKind { HostModule: HostModuleId, FileHostModule: HostModuleId?, ExternalBunHostValue: void, Other: void }
pub struct ImportSiteRecord { kind: ImportSiteKind }

pub struct FinishedFileInput {
    path: []const u8, hir: *const resolve_mod.HirFile, bound: *const resolve_mod.Bound,
    decisions: *const resolve_mod.Decisions, atoms: *const resolve_mod.Interner,
    module_format: resolve_mod.ModuleFormat, import_sites: []const ImportSiteRecord, resolutions: []const SiteResolutionKind,
}

pub struct ParsedSource {
    builtins: ResolvedBuiltins,
    library_modules_named_in_text_left_to_run_time: std.array_list.Managed(RuntimeModule),
    ~init() { _.builtins.~init(); _.library_modules_named_in_text_left_to_run_time.deinit(); }
}

pub struct RuntimeModulesView {
    fn declarations_of_module(allocator: std.mem.Allocator, path: []const u8): (std.array_list.Managed(u8)?)! { * = allocator; * = path; return null; }
    fn function_file_path(allocator: std.mem.Allocator, func: RuntimeFunction): (std.array_list.Managed(u8)?)! { * = allocator; * = func; return null; }
    fn module_resolution(id: HostModuleId): HostResolution { return HostResolution{ Module: id }; }
}

pub struct BuiltinUseInput {
    names: *const BuiltinNames, platform: Platforms, replaced: []const u32,
    runs_tests: bool, language_members: LanguageMembers,
}

fn clone_bytes(allocator: std.mem.Allocator, bytes: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator); errdefer out.deinit();
    out.appendSlice(bytes)?; return out;
}

pub fn finish_application_file(
    allocator: std.mem.Allocator, input: *const BuiltinUseInput, needs_react_declarations: bool,
    request: *const FinishedFileInput, source: *ParsedSource,
): std.array_list.Managed(HostResolution)! {
    source.library_modules_named_in_text_left_to_run_time.clearRetainingCapacity();
    let resolved = resolve_builtins(allocator, input, request, .Program)?; errdefer resolved.~init();
    let module_ids = collect_host_module_ids(allocator, resolved.loaded_modules())?; defer module_ids.deinit();
    let answers = std.array_list.Managed(HostResolution).init(allocator);
    errdefer { for (*a of answers.items) a.~init(); answers.deinit(); }
    for (id of module_ids.items) answers.append(HostResolution{ Module: id })?;
    for (text of resolved.evaluated_texts_slice()) {
        for (part_atom of text.texts) {
            let it = std.mem.tokenizeAny(u8, request.atoms.bytes(part_atom), "\"'`");
            while (segment := it.next()) {
                if (mod := table.module_by_specifier(segment)) {
                    source.library_modules_named_in_text_left_to_run_time.append(mod)?;
                }
            }
        }
    }
    if (needs_react_declarations) {
        const react_path = clone_bytes(allocator, REACT_DECLARATIONS_PATH)?;
        answers.append(HostResolution{ Path: move react_path })?;
    }
    source.builtins.~init(); source.builtins = move resolved;
    return answers;
}

pub fn is_module_with_source(resolution: *const HostResolution): bool {
    const mod_opt: RuntimeModule? = switch (resolution.*) { .Module id => RuntimeModule.from_registry_id(id.raw), else => null };
    if (mod := mod_opt) return (table.module_data(mod).flags.bits & ModuleFlags.HAS_SOURCE.bits) != 0;
    return false;
}

pub fn asks_for_what_unseen_code_finds(request: *const FinishedFileInput, source: *ParsedSource): bool {
    const uses = source.builtins.active_uses();
    if (uses.lets_in_what_nobody_names || uses.has_module_of_host()) return true;
    for (res of request.resolutions) {
        if (mod := target_module(res)) {
            if ((table.module_data(mod).flags.bits & ModuleFlags.HAS_SOURCE.bits) != 0) return true;
        }
    }
    return false;
}

pub fn finish_runtime_file(
    allocator: std.mem.Allocator, input: *const BuiltinUseInput, runtime_modules: *const RuntimeModulesView,
    request: *const FinishedFileInput, source: *ParsedSource,
): std.array_list.Managed(HostResolution)! {
    let resolved = resolve_builtins(allocator, input, request, .Runtime)?; errdefer resolved.~init();
    let of_receivers = RuntimeUses.of_exposed(allocator, &resolved.active_uses().receivers, input.platform)?;
    defer of_receivers.~init();
    let answers = collect_implied_answers(
        allocator, runtime_modules, resolved.loaded_modules(), of_receivers.modules.items,
        resolved.called_functions(), of_receivers.functions.items, request.path,
    )?;
    errdefer { for (*a of answers.items) a.~init(); answers.deinit(); }
    if (decl_path := runtime_modules.declarations_of_module(allocator, request.path)?) {
        answers.append(HostResolution{ Path: move decl_path })?;
    }
    source.builtins.~init(); source.builtins = move resolved;
    return answers;
}

fn resolve_builtins(allocator: std.mem.Allocator, input: *const BuiltinUseInput, request: *const FinishedFileInput, dialect: SourceDialect): ResolvedBuiltins! {
    let target_entries = collect_import_targets(allocator, request.import_sites, request.resolutions)?; defer target_entries.deinit();
    let targets = ImportTargets.new(allocator, target_entries.items)?; defer targets.~init();
    const resolve_input = ResolveInput{
        hir: request.hir, bound: request.bound, decisions: request.decisions, atoms: request.atoms,
        module_format: request.module_format, targets: &targets, names: input.names, platform: input.platform,
        dialect: dialect, replaced: input.replaced, runs_tests: input.runs_tests, language_members: input.language_members,
    };
    return resolve_mod.resolve_file(allocator, &resolve_input);
}

fn collect_import_targets(allocator: std.mem.Allocator, sites: []const ImportSiteRecord, resolutions: []const SiteResolutionKind): std.array_list.Managed(ImportTargetEntry)! {
    let targets = std.array_list.Managed(ImportTargetEntry).init(allocator); errdefer targets.deinit();
    let idx: usize = 0;
    while (idx < sites.len && idx < resolutions.len) : (idx += 1) {
        targets.append(ImportTargetEntry{ kind: sites[idx].kind, module: target_module(resolutions[idx]) })?;
    }
    return targets;
}

fn target_module(resolution: SiteResolutionKind): RuntimeModule? {
    const id: HostModuleId = switch (resolution) {
        .HostModule m => m, .FileHostModule opt => opt ?? return null,
        .ExternalBunHostValue => return .Bun, .Other => return null,
    };
    return RuntimeModule.from_registry_id(id.raw);
}

fn host_id_less(_ctx: void, a: HostModuleId, b: HostModuleId): bool { * = _ctx; return a.raw < b.raw; }

fn collect_host_module_ids(allocator: std.mem.Allocator, modules: []const RuntimeModule): std.array_list.Managed(HostModuleId)! {
    let ids = std.array_list.Managed(HostModuleId).init(allocator); errdefer ids.deinit();
    for (m of modules) ids.append(HostModuleId{ raw: m.registry_id() })?;
    const sort_ctx: void = undefined;
    std.mem.sort(HostModuleId, ids.items, sort_ctx, host_id_less);
    if (ids.items.len > 1) {
        let w: usize = 1; let r: usize = 1;
        while (r < ids.items.len) : (r += 1) {
            if (ids.items[r].raw != ids.items[w - 1].raw) { ids.items[w] = ids.items[r]; w += 1; }
        }
        ids.items.len = w;
    }
    return ids;
}

fn collect_implied_answers(
    allocator: std.mem.Allocator, runtime_modules: *const RuntimeModulesView,
    modules_a: []const RuntimeModule, modules_b: []const RuntimeModule,
    funcs_a: []const RuntimeFunction, funcs_b: []const RuntimeFunction, own_path: []const u8,
): std.array_list.Managed(HostResolution)! {
    let all_mods = std.array_list.Managed(RuntimeModule).init(allocator); defer all_mods.deinit();
    all_mods.appendSlice(modules_a)?; all_mods.appendSlice(modules_b)?;
    let ids = collect_host_module_ids(allocator, all_mods.items)?; defer ids.deinit();
    let answers = std.array_list.Managed(HostResolution).init(allocator);
    errdefer { for (*a of answers.items) a.~init(); answers.deinit(); }
    for (id of ids.items) {
        let res = runtime_modules.module_resolution(id);
        if (ap := answer_path(&res)) { if (std.mem.eql(u8, ap, own_path)) { res.~init(); continue; } }
        answers.append(move res)?;
    }
    const func_lists: [2][]const RuntimeFunction = [ funcs_a, funcs_b ];
    for (flist of func_lists) {
        for (func of flist) {
            if (fpath := runtime_modules.function_file_path(allocator, func)?) {
                if (std.mem.eql(u8, fpath.items, own_path)) { fpath.deinit(); continue; }
                answers.append(HostResolution{ Path: move fpath })?;
            }
        }
    }
    return answers;
}

fn answer_path(answer: *const HostResolution): ([]const u8)? {
    return switch (answer.*) { .Path p => p.items, .ModuleSource ms => ms.path.items, else => null };
}
