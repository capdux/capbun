// Source: bun-v1.5.0 src/sema/program/projects.rs | Eco: standalone
//! Multi-project tsconfig/package governance, solution project lookup, lenient options, and program equivalence.

pub type FileId = u32; pub type OptionsId = u32; pub type SolutionId = u32;
pub type OptBytes = ([]const u8)?; pub type OptLoadedProject = LoadedProject?;
pub type OptConfigAnswer = ConfigAnswer?; pub type OptOptionsId = OptionsId?;
pub const OPTIONS_NONE: OptionsId = 0xFFFF_FFFF; pub const FILE_NONE: FileId = 0xFFFF_FFFF;

pub enum CaseSensitivity: u8 { Sensitive, Insensitive }
pub enum ConfigErrorKind: u8 { Unreadable, Other }
pub union(enum) ConfigAnswer { Program, Project: OptionsId, Solution: SolutionId, Unreadable }
pub union(enum) Governing { EveryFile: OptionsId, FileByFile: SolutionId }

pub struct Options {
    strict_null_checks: bool = false, no_implicit_any: bool = false, specifies_no_implicit_any: bool = false,
    no_implicit_this: bool = false, strict_function_types: bool = false, strict_bind_call_apply: bool = false,
    strict_builtin_iterator_return: bool = false, strict_property_initialization: bool = false,
    use_unknown_in_catch_variables: bool = false, exact_optional_property_types: bool = false,
    no_unchecked_indexed_access: bool = false, no_property_access_from_index_signature: bool = false,
    no_implicit_returns: bool = false, no_implicit_override: bool = false,
    no_fallthrough_cases_in_switch: bool = false, no_unused_locals: bool = false,
    no_unused_parameters: bool = false, no_unchecked_side_effect_imports: bool = false,
    isolated_modules: bool = false, isolated_modules_reported: bool = false,
    verbatim_module_syntax: bool = false, erasable_syntax_only: bool = false,
    isolated_declarations: bool = false, rewrite_relative_import_extensions: bool = false,
    forbids_synthetic_default_imports: bool = false,
    allow_unreachable_code: bool? = null, allow_unused_labels: bool? = null,
    allow_umd_global_access: bool = false, allow_importing_ts_extensions: bool = false,
    allow_js: bool = false, max_node_module_js_depth: u32 = 0,
    resolve_json_module: bool = false, allow_arbitrary_extensions: bool = false,
    specifies_lib: bool = false, no_lib: bool = false,
    has_config_file: bool = false, has_types_list: bool = false,
    config_path: []const u8 = "", base_dir: []const u8 = "", paths_base_dir: []const u8 = "",
    current_directory: []const u8 = "", lib_dir: []const u8 = "",
    libs: []const u32 = [], custom_conditions_count: u32 = 0,
}

pub struct ReferencedProject { files: []const []const u8 = [], options: OptionsId = OPTIONS_NONE }

pub struct Solution {
    projects: []const ReferencedProject = [],

    fn governing(path: []const u8, cs: CaseSensitivity): OptionsId? {
        for (proj of _.projects) {
            for (f of proj.files) {
                if (pathsEqual(f, path, cs)) return if (proj.options != OPTIONS_NONE) proj.options else null;
            }
        }
        return null;
    }
}

pub struct LoadedProject {
    options: Options = Options{}, has_unreadable_error: bool = false,
    has_references: bool = false, only_has_references: bool = false,
    files: []const []const u8 = [], config_path: []const u8 = "",
}

pub struct CodeLoadContext {
    ctx: *!? = null, program_options_id: OptionsId = 0, program_options: Options = Options{},
    case_sensitivity: CaseSensitivity = .Sensitive, custom_conditions_count: u32 = 0, transpiles_by_cwd: bool = false,
    is_under_tsconfig_override_fn: *const fn (*!?, []const u8) bool,
    find_package_with_opts_fn: *const fn (*!?, []const u8) OptBytes,
    find_config_fn: *const fn (*!?, []const u8) OptBytes,
    load_for_aot_package_fn: *const fn (*!?, []const u8) Options,
    load_options_for_build_fn: *const fn (*!?, []const u8) OptLoadedProject,
    load_for_build_fn: *const fn (*!?, []const u8) OptLoadedProject,
    load_referenced_projects_fn: *const fn (*!?, []const u8) []const LoadedProject,
    node_module_end_fn: *const fn ([]const u8) usize?,
}

pub struct DirGoverningEntry { dir: []const u8 = "", gov: Governing = Governing{ EveryFile: OPTIONS_NONE } }
pub struct ConfigAnswerEntry { path: []const u8 = "", answer: ConfigAnswer = .Unreadable }
pub struct DirAotEntry { dir: []const u8 = "", answer: OptConfigAnswer = null }
pub struct PackageLenientEntry { pkg_dir: []const u8 = "", options: OptionsId = OPTIONS_NONE }

pub struct Projects {
    options_pool: ([*]Options)? = null, options_len: usize = 0, options_cap: usize = 0,
    solutions_pool: ([*]Solution)? = null, solutions_len: usize = 0, solutions_cap: usize = 0,
    by_dir_ptr: ([*]DirGoverningEntry)? = null, by_dir_len: usize = 0, by_dir_cap: usize = 0,
    by_cfg_ptr: ([*]ConfigAnswerEntry)? = null, by_cfg_len: usize = 0, by_cfg_cap: usize = 0,
    aot_dir_ptr: ([*]DirAotEntry)? = null, aot_dir_len: usize = 0, aot_dir_cap: usize = 0,
    lenient_ptr: ([*]PackageLenientEntry)? = null, lenient_len: usize = 0, lenient_cap: usize = 0,
    lenient_template: Options? = null,
    naming_types: [64]OptionsId = [0; 64], naming_types_len: usize = 0,
    listing_files: [64]OptionsId = [0; 64], listing_files_len: usize = 0,

    ~init() {
        unsafe {
            if (p := _.options_pool) std.heap.page_allocator.free(p[0.._.options_cap]);
            if (p := _.solutions_pool) std.heap.page_allocator.free(p[0.._.solutions_cap]);
            if (p := _.by_dir_ptr) std.heap.page_allocator.free(p[0.._.by_dir_cap]);
            if (p := _.by_cfg_ptr) std.heap.page_allocator.free(p[0.._.by_cfg_cap]);
            if (p := _.aot_dir_ptr) std.heap.page_allocator.free(p[0.._.aot_dir_cap]);
            if (p := _.lenient_ptr) std.heap.page_allocator.free(p[0.._.lenient_cap]);
        }
        _.options_pool = null; _.solutions_pool = null; _.by_dir_ptr = null;
        _.by_cfg_ptr = null; _.aot_dir_ptr = null; _.lenient_ptr = null;
    }

    fn keepOptions(*_, opts: Options): OptionsId {
        if (_.options_len == _.options_cap) {
            const nc: usize = if (_.options_cap == 0) 16 else _.options_cap * 2;
            let s = (unsafe { std.heap.page_allocator.alloc(Options, nc) }) catch return OPTIONS_NONE;
            if (old := _.options_pool) {
                let i: usize = 0; while (i < _.options_len) : (i += 1) s[i] = unsafe { old[i] };
                unsafe { std.heap.page_allocator.free(old[0.._.options_cap]); }
            }
            _.options_pool = s.ptr; _.options_cap = nc;
        }
        const id: OptionsId = @intCast(_.options_len);
        if (_.options_pool != null) { let p = _.options_pool.?; unsafe { p[_.options_len] = opts; } }
        _.options_len += 1;
        return id;
    }

    fn getOptions(id: OptionsId): Options? {
        if (id == OPTIONS_NONE) return null;
        const idx: usize = @intCast(id);
        if (idx >= _.options_len) return null;
        if (p := _.options_pool) return unsafe { p[idx] };
        return null;
    }

    fn keepSolution(*_, sol: Solution): SolutionId {
        if (_.solutions_len == _.solutions_cap) {
            const nc: usize = if (_.solutions_cap == 0) 8 else _.solutions_cap * 2;
            let s = (unsafe { std.heap.page_allocator.alloc(Solution, nc) }) catch return 0;
            if (old := _.solutions_pool) {
                let i: usize = 0; while (i < _.solutions_len) : (i += 1) s[i] = unsafe { old[i] };
                unsafe { std.heap.page_allocator.free(old[0.._.solutions_cap]); }
            }
            _.solutions_pool = s.ptr; _.solutions_cap = nc;
        }
        const id: SolutionId = @intCast(_.solutions_len);
        if (_.solutions_pool != null) { let p = _.solutions_pool.?; unsafe { p[_.solutions_len] = sol; } }
        _.solutions_len += 1;
        return id;
    }

    fn noteOption(*_, list: *[64]OptionsId, list_len: *usize, id: OptionsId) {
        let i: usize = 0;
        while (i < list_len.*) : (i += 1) if (list.*[i] == id) return;
        if (list_len.* < 64) {
            list.*[list_len.*] = id;
            list_len.* += 1;
        }
    }

    fn noteTypes(*_, id: OptionsId): OptionsId {
        if (proj := _.getOptions(id)) {
            if (proj.has_types_list && proj.config_path.len > 0) {
                _.noteOption(&_.naming_types, &_.naming_types_len, id);
            }
        }
        return id;
    }

    fn governingCode(*_, context: CodeLoadContext, path: []const u8): OptionsId? {
        const found = _.governing(context, path);
        if (id := found) return _.noteTypes(id);
        return null;
    }

    fn governingCheckedCode(*_, context: CodeLoadContext, path: []const u8): OptionsId? {
        const found = _.governingCode(context, path);
        if (found == null) return null;
        const id = found.?;
        if (proj := _.getOptions(id)) {
            const pkg = installedPackageDirectory(context, parentDirectory(path));
            if (proj.config_path.len > 0 && pkg == null && makeTheSameProgram(context.program_options, proj)) {
                _.noteOption(&_.listing_files, &_.listing_files_len, id);
            }
        }
        return id;
    }

    fn governingAotSource(*_, context: CodeLoadContext, path: []const u8): OptionsId? {
        const dir = parentDirectory(path);
        let stated: OptConfigAnswer = null;
        let cached = false;
        if (p := _.aot_dir_ptr) {
            let i: usize = 0;
            while (i < _.aot_dir_len) : (i += 1) {
                const entry = unsafe { p[i] };
                if (bytesEql(entry.dir, dir)) { stated = entry.answer; cached = true; break; }
            }
        }
        if (!cached) {
            stated = _.findPackageOptions(context, dir);
            _.insertAotDir(dir, stated);
        }
        if (ans := stated) {
            return switch (ans) {
                .Program => null,
                .Project opts => _.noteTypes(opts),
                else => _.governingCode(context, path),
            };
        }
        return _.governingCode(context, path);
    }

    fn findPackageOptions(*_, context: CodeLoadContext, directory: []const u8): ConfigAnswer? {
        if (context.is_under_tsconfig_override_fn(context.ctx, directory)) return null;
        const manifest_opt = context.find_package_with_opts_fn(context.ctx, directory);
        if (manifest_opt == null) return null;
        const manifest = manifest_opt.?;
        if (known := _.lookupByConfig(manifest)) return known;
        let answer: ConfigAnswer = .Program;
        if (!pathsEqual(manifest, context.program_options.config_path, context.case_sensitivity)) {
            let opts = governingOptions(context, context.load_for_aot_package_fn(context.ctx, manifest));
            if (!opts.specifies_lib && !opts.no_lib) {
                opts.libs = context.program_options.libs;
                opts.no_lib = context.program_options.no_lib;
            }
            answer = ConfigAnswer{ Project: _.keepOptions(opts) };
        }
        _.insertByConfig(manifest, answer);
        return answer;
    }

    fn governing(*_, context: CodeLoadContext, path: []const u8): OptionsId? {
        const dir = parentDirectory(path);
        let nearest = Governing{ EveryFile: OPTIONS_NONE };
        let cached = false;
        if (p := _.by_dir_ptr) {
            let i: usize = 0;
            while (i < _.by_dir_len) : (i += 1) {
                const entry = unsafe { p[i] };
                if (bytesEql(entry.dir, dir)) { nearest = entry.gov; cached = true; break; }
            }
        }
        if (!cached) {
            nearest = _.findProject(context, dir);
            _.insertByDir(dir, nearest);
        }
        return switch (nearest) {
            .EveryFile id => if (id != OPTIONS_NONE) id else null,
            .FileByFile sol_id => {
                if (p := _.solutions_pool) {
                    const idx: usize = @intCast(sol_id);
                    if (idx < _.solutions_len) return (unsafe { p[idx] }).governing(path, context.case_sensitivity);
                }
                return null;
            },
        };
    }

    fn findProject(*_, context: CodeLoadContext, directory: []const u8): Governing {
        if (context.is_under_tsconfig_override_fn(context.ctx, directory)) {
            return Governing{ EveryFile: OPTIONS_NONE };
        }
        if (cfg_path := context.find_config_fn(context.ctx, directory)) {
            const ans = _.load(context, cfg_path);
            return switch (ans) {
                .Program => Governing{ EveryFile: OPTIONS_NONE },
                .Project id => Governing{ EveryFile: id },
                .Solution sid => Governing{ FileByFile: sid },
                .Unreadable => {
                    const pkg = installedPackageDirectory(context, directory);
                    return Governing{ EveryFile: if (pd := pkg) _.lenient(context.program_options, pd) else OPTIONS_NONE };
                },
            };
        }
        const pkg = installedPackageDirectory(context, directory);
        return Governing{ EveryFile: if (pd := pkg) _.lenient(context.program_options, pd) else OPTIONS_NONE };
    }

    fn load(*_, context: CodeLoadContext, config_path: []const u8): ConfigAnswer {
        if (known := _.lookupByConfig(config_path)) return known;
        const ans = _.readOptions(context, config_path);
        _.insertByConfig(config_path, ans);
        return ans;
    }

    fn readOptions(*_, context: CodeLoadContext, config_path: []const u8): ConfigAnswer {
        if (pathsEqual(config_path, context.program_options.config_path, context.case_sensitivity)) return .Program;
        const loaded_opt = context.load_options_for_build_fn(context.ctx, config_path);
        if (loaded_opt == null) return .Unreadable;
        const loaded = loaded_opt.?;
        if (loaded.has_unreadable_error) return .Unreadable;
        if (loaded.has_references) {
            if (sol := _.readSolution(context, config_path)) return ConfigAnswer{ Solution: _.keepSolution(sol) };
        }
        return ConfigAnswer{ Project: _.keepOptions(governingOptions(context, loaded.options)) };
    }

    fn readSolution(*_, context: CodeLoadContext, config_path: []const u8): Solution? {
        const nearest_opt = context.load_for_build_fn(context.ctx, config_path);
        if (nearest_opt == null) return null;
        if (!nearest_opt.?.only_has_references) return null;
        const refs = context.load_referenced_projects_fn(context.ctx, config_path);
        let out = (unsafe { std.heap.page_allocator.alloc(ReferencedProject, refs.len) }) catch return null;
        let out_len: usize = 0;
        for (proj of refs) {
            const is_prog = pathsEqual(proj.config_path, context.program_options.config_path, context.case_sensitivity);
            let opt_id: OptionsId = OPTIONS_NONE;
            if (!is_prog) {
                const stated_opt = context.load_options_for_build_fn(context.ctx, proj.config_path);
                if (stated_opt == null) continue;
                opt_id = _.keepOptions(governingOptions(context, stated_opt.?.options));
            }
            out[out_len] = ReferencedProject{ files: proj.files, options: opt_id };
            out_len += 1;
        }
        return Solution{ projects: out[0..out_len] };
    }

    fn lenient(*_, program: Options, package_directory: []const u8): OptionsId {
        if (p := _.lenient_ptr) {
            let i: usize = 0;
            while (i < _.lenient_len) : (i += 1) {
                const entry = unsafe { p[i] };
                if (bytesEql(entry.pkg_dir, package_directory)) return entry.options;
            }
        }
        if (_.lenient_template == null) _.lenient_template = lenientOptions(program, "");
        const id = _.keepOptions(lenientOptions(_.lenient_template.?, package_directory));
        _.insertLenient(package_directory, id);
        return id;
    }

    fn lookupByConfig(path: []const u8): ConfigAnswer? {
        if (p := _.by_cfg_ptr) {
            let i: usize = 0;
            while (i < _.by_cfg_len) : (i += 1) {
                const entry = unsafe { p[i] };
                if (bytesEql(entry.path, path)) return entry.answer;
            }
        }
        return null;
    }

    fn insertByConfig(*_, path: []const u8, ans: ConfigAnswer) {
        if (_.by_cfg_len == _.by_cfg_cap) {
            const nc: usize = if (_.by_cfg_cap == 0) 16 else _.by_cfg_cap * 2;
            let s = (unsafe { std.heap.page_allocator.alloc(ConfigAnswerEntry, nc) }) catch return;
            if (old := _.by_cfg_ptr) {
                let i: usize = 0; while (i < _.by_cfg_len) : (i += 1) s[i] = unsafe { old[i] };
                unsafe { std.heap.page_allocator.free(old[0.._.by_cfg_cap]); }
            }
            _.by_cfg_ptr = s.ptr; _.by_cfg_cap = nc;
        }
        if (_.by_cfg_ptr != null) { let p = _.by_cfg_ptr.?; unsafe { p[_.by_cfg_len] = ConfigAnswerEntry{ path: path, answer: ans }; } }
        _.by_cfg_len += 1;
    }

    fn insertByDir(*_, dir: []const u8, gov: Governing) {
        if (_.by_dir_len == _.by_dir_cap) {
            const nc: usize = if (_.by_dir_cap == 0) 16 else _.by_dir_cap * 2;
            let s = (unsafe { std.heap.page_allocator.alloc(DirGoverningEntry, nc) }) catch return;
            if (old := _.by_dir_ptr) {
                let i: usize = 0; while (i < _.by_dir_len) : (i += 1) s[i] = unsafe { old[i] };
                unsafe { std.heap.page_allocator.free(old[0.._.by_dir_cap]); }
            }
            _.by_dir_ptr = s.ptr; _.by_dir_cap = nc;
        }
        if (_.by_dir_ptr != null) { let p = _.by_dir_ptr.?; unsafe { p[_.by_dir_len] = DirGoverningEntry{ dir: dir, gov: gov }; } }
        _.by_dir_len += 1;
    }

    fn insertAotDir(*_, dir: []const u8, ans: OptConfigAnswer) {
        if (_.aot_dir_len == _.aot_dir_cap) {
            const nc: usize = if (_.aot_dir_cap == 0) 16 else _.aot_dir_cap * 2;
            let s = (unsafe { std.heap.page_allocator.alloc(DirAotEntry, nc) }) catch return;
            if (old := _.aot_dir_ptr) {
                let i: usize = 0; while (i < _.aot_dir_len) : (i += 1) s[i] = unsafe { old[i] };
                unsafe { std.heap.page_allocator.free(old[0.._.aot_dir_cap]); }
            }
            _.aot_dir_ptr = s.ptr; _.aot_dir_cap = nc;
        }
        if (_.aot_dir_ptr != null) { let p = _.aot_dir_ptr.?; unsafe { p[_.aot_dir_len] = DirAotEntry{ dir: dir, answer: ans }; } }
        _.aot_dir_len += 1;
    }

    fn insertLenient(*_, pkg_dir: []const u8, id: OptionsId) {
        if (_.lenient_len == _.lenient_cap) {
            const nc: usize = if (_.lenient_cap == 0) 16 else _.lenient_cap * 2;
            let s = (unsafe { std.heap.page_allocator.alloc(PackageLenientEntry, nc) }) catch return;
            if (old := _.lenient_ptr) {
                let i: usize = 0; while (i < _.lenient_len) : (i += 1) s[i] = unsafe { old[i] };
                unsafe { std.heap.page_allocator.free(old[0.._.lenient_cap]); }
            }
            _.lenient_ptr = s.ptr; _.lenient_cap = nc;
        }
        if (_.lenient_ptr != null) { let p = _.lenient_ptr.?; unsafe { p[_.lenient_len] = PackageLenientEntry{ pkg_dir: pkg_dir, options: id }; } }
        _.lenient_len += 1;
    }
}

pub fn governingOptions(context: CodeLoadContext, project: Options): Options {
    let options = project;
    options.current_directory = context.program_options.current_directory;
    options.lib_dir = context.program_options.lib_dir;
    options.custom_conditions_count += context.custom_conditions_count;
    return options;
}

pub fn installedPackageDirectory(context: CodeLoadContext, directory: []const u8): ([]const u8)? {
    const end_opt = context.node_module_end_fn(directory);
    if (end_opt == null) return null;
    const end = end_opt.?;
    const clamped = if (end < directory.len) end else directory.len;
    return directory[0..clamped];
}

pub fn lenientOptions(program: Options, package_directory: []const u8): Options {
    let opts = program;
    opts.strict_null_checks = false; opts.no_implicit_any = false; opts.specifies_no_implicit_any = false;
    opts.no_implicit_this = false; opts.strict_function_types = false; opts.strict_bind_call_apply = false;
    opts.strict_builtin_iterator_return = false; opts.strict_property_initialization = false;
    opts.use_unknown_in_catch_variables = false; opts.exact_optional_property_types = false;
    opts.no_unchecked_indexed_access = false; opts.no_property_access_from_index_signature = false;
    opts.no_implicit_returns = false; opts.no_implicit_override = false; opts.no_fallthrough_cases_in_switch = false;
    opts.no_unused_locals = false; opts.no_unused_parameters = false; opts.no_unchecked_side_effect_imports = false;
    opts.isolated_modules = false; opts.isolated_modules_reported = false; opts.verbatim_module_syntax = false;
    opts.erasable_syntax_only = false; opts.isolated_declarations = false;
    opts.rewrite_relative_import_extensions = false; opts.forbids_synthetic_default_imports = false;
    opts.allow_unreachable_code = true; opts.allow_unused_labels = true;
    opts.allow_umd_global_access = true; opts.allow_importing_ts_extensions = true;
    opts.base_dir = package_directory; opts.paths_base_dir = package_directory;
    opts.config_path = ""; opts.has_config_file = false;
    return opts;
}

pub fn makeTheSameProgram(a: Options, b: Options): bool {
    return a.strict_null_checks == b.strict_null_checks
        && a.strict_function_types == b.strict_function_types
        && a.strict_bind_call_apply == b.strict_bind_call_apply
        && a.strict_builtin_iterator_return == b.strict_builtin_iterator_return
        && a.exact_optional_property_types == b.exact_optional_property_types
        && a.allow_js == b.allow_js
        && a.max_node_module_js_depth == b.max_node_module_js_depth
        && a.resolve_json_module == b.resolve_json_module
        && a.allow_arbitrary_extensions == b.allow_arbitrary_extensions
        && libsSubset(b.libs, a.libs) && libsSubset(a.libs, b.libs);
}

pub struct FilesView {
    ctx: *!? = null,
    is_compile_build: bool = false,
    options: Options = Options{},
    options_id: OptionsId = 0,
    compiler_options_for_file_fn: *const fn (*!?, FileId) Options,
    compiler_options_id_for_file_fn: *const fn (*!?, FileId) OptionsId,

    fn moduleOptions(file: FileId): Options {
        return if (_.is_compile_build) _.compiler_options_for_file_fn(_.ctx, file) else _.options;
    }

    fn matchesOwnProjectChecks(file: FileId): bool {
        if (!_.needsAnotherProgram(file)) return true;
        const prog = _.options;
        const proj = _.moduleOptions(file);
        return prog.strict_null_checks == proj.strict_null_checks
            && prog.strict_function_types == proj.strict_function_types
            && prog.strict_bind_call_apply == proj.strict_bind_call_apply
            && prog.strict_builtin_iterator_return == proj.strict_builtin_iterator_return
            && prog.exact_optional_property_types == proj.exact_optional_property_types
            && libsSubset(proj.libs, prog.libs);
    }

    fn needsAnotherProgram(file: FileId): bool {
        const proj_id = if (_.is_compile_build) _.compiler_options_id_for_file_fn(_.ctx, file) else _.options_id;
        if (proj_id == _.options_id) return false;
        const proj = _.moduleOptions(file);
        return proj.has_config_file && !makeTheSameProgram(_.options, proj);
    }

    fn usageOptions(importer: FileId?): Options {
        if (f := importer) return _.moduleOptions(f);
        return _.options;
    }
}

fn libsSubset(sub: []const u32, sup: []const u32): bool {
    for (lib of sub) {
        let found = false;
        for (other of sup) if (other == lib) { found = true; break; }
        if (!found) return false;
    }
    return true;
}
fn parentDirectory(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) { i -= 1; if (path[i] == '/' || path[i] == '\\') return path[0..i]; }
    return "";
}
fn bytesEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) if (a[i] != b[i]) return false;
    return true;
}
fn pathsEqual(a: []const u8, b: []const u8, cs: CaseSensitivity): bool {
    if (cs == .Sensitive) return bytesEql(a, b);
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const ca = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}
