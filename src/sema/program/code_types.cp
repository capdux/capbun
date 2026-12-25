// Source: bun-v1.5.0 src/sema/program/code_types.rs | Eco: standalone
//! Type-program integration, own-declaration resolution, and code-to-types answering.

pub type Atom = u32;
pub type HostLoader = u32;
pub type PackageId = u32;
pub type OptionsId = u32;
pub const DEFAULT_LOADER: HostLoader = 0;
pub const OWN_DECLARATION_ATOM: Atom = 1;
pub const NOT_NUMBERED: u32 = std.math.maxInt(u32);

pub enum FileRole: u8 { Checked, Inferred, TypesOnly }
pub enum ResolutionMode: u8 { None, Import, Require }
pub enum CodeImportKind: u8 { Import, Require }
pub enum ModuleDetection: u8 { Auto, Legacy, Force }
pub enum CaseSensitivity: u8 { Sensitive, Insensitive }

pub struct LoadKey { path: string, loader: HostLoader = DEFAULT_LOADER }
pub struct HostPayload { tag: u32 = 0 }
pub struct ParseOptions { module_detection: ModuleDetection = .Auto, reads_as_bun_run: bool = false }
pub struct Options { id: OptionsId = 0, parse: ParseOptions = ParseOptions{}, referenced_options: []const OptionsId = [] }
pub struct NameEntry { specifier: Atom, mode: ResolutionMode, use_kind: u8 }
pub struct TypesAnswer { specifier: Atom, mode: ResolutionMode, target_idx: u32 }
pub struct SpecifierTarget { specifier: Atom, kind: CodeImportKind, target_idx: u32 }
pub struct ReferenceEntry { path: string, is_lib: bool }
pub struct PredictedTypeFile { path: string, is_lib: bool }
pub struct Parse { hir_id: u32 = 0, bound_id: u32 = 0, is_shared: bool = false }
pub struct CodeTarget { key: LoadKey, has_loader_attribute: bool = false }
pub struct AnalyzedFlags { is_aot_source: bool = false }
pub struct TypesQuestion { resolver: Resolver, from: string, project: Options? = null }
pub struct ResolvedTarget { resolver: Resolver, from: string }
pub struct AnsweredCode { loaded: Loaded, code: LoadedCode, payload: HostPayload? }
pub struct AnsweredTypesProgram { loaded: Loaded, code: LoadedCode }
pub struct ParsedCodeFile { parse: Parse, specifies_esm: bool, code: LoadedCode, payload: HostPayload? = null }

pub struct Resolution {
    spec: Atom, mode: ResolutionMode, path: string, number: u32 = NOT_NUMBERED,
    should_add_file: bool = true, increases_depth: bool = false, package_id: PackageId? = null,
    is_importable: bool = true, unsupported_extension: u8? = null,
}

pub struct GrowVec<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,

    fn asSlice(): []const T {
        if (_.len == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return [];
    }

    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const next_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const buf = unsafe { std.heap.page_allocator.alloc(T, next_cap) catch unreachable };
            if (_.len > 0) {
                if (old := _.ptr) {
                    unsafe { @memcpy(buf[0.._.len], old[0.._.len]); std.heap.page_allocator.free(old[0.._.cap]); }
                }
            }
            _.ptr = buf.ptr; _.cap = next_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = item; }
            _.len += 1;
        }
    }

    fn clear(*_) { _.len = 0; }

    ~init() {
        if (_.cap > 0) { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub struct Module {
    file_name: string = "", role: FileRole = .Inferred, specifies_esm: bool = false,
    redirect_for_resolution: Options? = null, hir_id: u32 = 0, bound_id: u32 = 0,
}

pub struct Loaded {
    module: Module = Module{},
    imports: GrowVec<Resolution> = GrowVec<Resolution>{},
    references: []const ReferenceEntry = [],
}

pub struct LoadedCode {
    analyzed: AnalyzedFlags = AnalyzedFlags{}, is_in_types_program: bool = false,
    targets: []const CodeTarget = [], targets_by_specifier: []const SpecifierTarget = [],
    types_answers: GrowVec<TypesAnswer> = GrowVec<TypesAnswer>{},

    fn findTarget(specifier: Atom, mode: ResolutionMode): u32? {
        const matching: CodeImportKind = if (mode == .Require) .Require else .Import;
        const other: CodeImportKind = if (mode == .Require) .Import else .Require;
        for (entry of _.targets_by_specifier) {
            if (entry.specifier == specifier && entry.kind == matching) return entry.target_idx;
        }
        for (entry of _.targets_by_specifier) {
            if (entry.specifier == specifier && entry.kind == other) return entry.target_idx;
        }
        return null;
    }

    fn answerTypesFromCode(*_, role: FileRole, names: []const NameEntry): bool {
        if (role != .Inferred || _.is_in_types_program) return false;
        let seen = GrowVec<TypesAnswer>{};
        for (entry of names) {
            if (target := _.findTarget(entry.specifier, entry.mode)) {
                let dup = false;
                for (prev of seen.asSlice()) {
                    if (prev.specifier == entry.specifier && prev.mode == entry.mode) { dup = true; break; }
                }
                if (!dup) {
                    const ans = TypesAnswer{ specifier: entry.specifier, mode: entry.mode, target_idx: target };
                    seen.push(ans); _.types_answers.push(ans);
                }
            }
        }
        return true;
    }

    fn answerTypesFromDataLoader(*_, host: CodeHost, specifier: Atom, mode: ResolutionMode): bool {
        const index = _.findTarget(specifier, mode) ?? return false;
        const key = _.targets[index].key;
        if (key.loader == DEFAULT_LOADER || host.loadsAsCode(key.path, key.loader)) return false;
        _.types_answers.push(TypesAnswer{ specifier: specifier, mode: mode, target_idx: index });
        return true;
    }

    fn answerTypesFromNamedLoader(*_, specifier: Atom, mode: ResolutionMode) {
        const index = _.findTarget(specifier, mode) ?? return;
        if (_.targets[index].has_loader_attribute) {
            _.types_answers.push(TypesAnswer{ specifier: specifier, mode: mode, target_idx: index });
        }
    }

    fn programPath(host: Host, specifier: Atom, mode: ResolutionMode, found: string): string {
        const index = _.findTarget(specifier, mode) ?? return found;
        const target = _.targets[index];
        return if (isSameFile(host, found, target)) target.key.path else found;
    }
}

pub struct CodeHost {
    typed_override_loader: HostLoader? = null,
    fn loaderOfCodeInPlaceOfTypedFile(path: string): HostLoader? { * = path; return _.typed_override_loader; }
    fn loadsAsCode(path: string, loader: HostLoader): bool { * = path; return loader == DEFAULT_LOADER; }
}

pub struct Host {
    case_sensitivity: CaseSensitivity = .Sensitive,
    fn realpath(path: string): string { return path; }
}

pub struct Resolver {
    opts: Options = Options{}, decl_override: string? = null,
    fn options(): Options { return _.opts; }
    fn declarationFileOf(path: string): string? { * = path; return _.decl_override; }
    fn redirectForResolution(file_name: string): ResolvedTarget { return ResolvedTarget{ resolver: _, from: file_name }; }
}

pub struct ProjectResolvers {
    fn resolverFor(program: Resolver, options: Options): Resolver {
        return Resolver{ opts: options, decl_override: program.decl_override };
    }
}

pub struct Projects {
    default_governing: Options? = null,
    fn governing(path: string): Options? { * = path; return _.default_governing; }
    fn governingAotSource(path: string): Options? { * = path; return _.default_governing; }
    fn governingCheckedCode(path: string): Options? { * = path; return _.default_governing; }
    fn governingCode(path: string): Options? { * = path; return _.default_governing; }
}

pub fn isDeclarationFileName(path: string): bool {
    return std.mem.endsWith(u8, path, ".d.ts") || std.mem.endsWith(u8, path, ".d.mts") || std.mem.endsWith(u8, path, ".d.cts");
}

pub struct CodeLoadContext {
    host: CodeHost = CodeHost{}, resolver: Resolver = Resolver{}, options: Options = Options{},
    projects: Projects = Projects{}, project_resolvers: ProjectResolvers = ProjectResolvers{},

    fn answerTypesQuestion(key: LoadKey, move parsed: ParsedCodeFile): AnsweredCode {
        let loaded = Loaded{
            module: Module{
                file_name: key.path, role: .Inferred, specifies_esm: parsed.specifies_esm,
                hir_id: parsed.parse.hir_id, bound_id: parsed.parse.bound_id,
            },
        };
        if (decl := _.findOwnDeclaration(key, &loaded)) loaded.imports.push(decl);
        return AnsweredCode{ loaded: move loaded, code: move parsed.code, payload: parsed.payload };
    }

    fn answerTypesQuestionInTypesProgram(key: LoadKey, move loaded: Loaded, move code: LoadedCode): AnsweredTypesProgram {
        const mod = loaded.module;
        const parse = Parse{ hir_id: mod.hir_id, bound_id: mod.bound_id, is_shared: false };
        let next_code = move code;
        next_code.types_answers.clear();
        next_code.is_in_types_program = true;
        const parsed = ParsedCodeFile{ parse: parse, specifies_esm: mod.specifies_esm, code: move next_code, payload: null };
        const answered = _.answerTypesQuestion(key, move parsed);
        return AnsweredTypesProgram{ loaded: move answered.loaded, code: move answered.code };
    }

    fn findOwnDeclaration(key: LoadKey, loaded: *const Loaded): Resolution? {
        if (loaded.module.role != .Inferred) return null;
        let path: string = "";
        if (key.loader == DEFAULT_LOADER) {
            path = _.resolver.declarationFileOf(key.path) ?? return null;
        } else if (_.isInPlaceOfTypedFile(key)) {
            path = key.path;
        } else { return null; }
        return Resolution{ spec: OWN_DECLARATION_ATOM, mode: .None, path: path };
    }

    fn isInPlaceOfTypedFile(key: LoadKey): bool {
        if (key.loader == DEFAULT_LOADER) return false;
        if (ldr := _.host.loaderOfCodeInPlaceOfTypedFile(key.path)) return ldr == key.loader;
        return false;
    }

    fn typesFileParseOptions(path: string): ParseOptions {
        if (isDeclarationFileName(path)) {
            let opts = _.options.parse; opts.reads_as_bun_run = true; return opts;
        }
        const project = _.projects.governing(path) ?? _.options;
        let opts = project.parse; opts.module_detection = .Force; opts.reads_as_bun_run = true;
        return opts;
    }

    fn typesQuestion(role: FileRole, path: string, code: *const LoadedCode?, current: TypesQuestion): TypesQuestion {
        if (current.project != null || role == .TypesOnly) return current;
        let governing: Options? = null;
        if (c := code) {
            if (c.analyzed.is_aot_source) { governing = _.projects.governingAotSource(path); }
            else if (role == .Checked) { governing = _.projects.governingCheckedCode(path); }
            else { governing = _.projects.governingCode(path); }
        } else { governing = _.projects.governing(path); }
        if (opts := governing) {
            return TypesQuestion{ resolver: _.project_resolvers.resolverFor(_.resolver, opts), from: path, project: opts };
        }
        return current;
    }

    static fn resolverOfModule(build: *const CodeLoadContext?, program: Resolver, module: Module): ResolvedTarget {
        if (b := build) return resolverOfGovernedModule(b.project_resolvers, program, module);
        return program.redirectForResolution(module.file_name);
    }
}

pub fn resolverOfGovernedModule(project_resolvers: ProjectResolvers, program: Resolver, module: Module): ResolvedTarget {
    const base = program.redirectForResolution(module.file_name);
    if (opts := module.redirect_for_resolution) {
        if (referencedProjectOptions(program.options(), base.resolver) == null) {
            return ResolvedTarget{ resolver: project_resolvers.resolverFor(program, opts), from: base.from };
        }
    }
    return base;
}

fn isJavaScriptFile(path: string): bool {
    return std.mem.endsWith(u8, path, ".js") || std.mem.endsWith(u8, path, ".mjs")
        || std.mem.endsWith(u8, path, ".cjs") || std.mem.endsWith(u8, path, ".jsx");
}

pub fn predictedTypeFiles(loaded: *const Loaded): GrowVec<PredictedTypeFile> {
    let out = GrowVec<PredictedTypeFile>{};
    for (r of loaded.references) out.push(PredictedTypeFile{ path: r.path, is_lib: r.is_lib });
    for (it of loaded.imports.asSlice()) {
        if (!it.should_add_file || it.unsupported_extension != null) continue;
        if (std.mem.indexOf(u8, it.path, "/node_modules/") != null && isJavaScriptFile(it.path)) continue;
        out.push(PredictedTypeFile{ path: it.path, is_lib: false });
    }
    return out;
}

fn referencedProjectOptions(program_options: Options, resolver: Resolver): OptionsId? {
    const target_id = resolver.options().id;
    for (ref_id of program_options.referenced_options) { if (ref_id == target_id) return ref_id; }
    return null;
}

fn isSamePath(a: string, b: string, sensitivity: CaseSensitivity): bool {
    if (a.len != b.len) return false;
    if (sensitivity == .Sensitive) return std.mem.eql(u8, a, b);
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (std.ascii.toLower(a[i]) != std.ascii.toLower(b[i])) return false; }
    return true;
}

fn isSameFile(host: Host, found: string, target: CodeTarget): bool {
    if (target.key.loader != DEFAULT_LOADER) return false;
    const code_file = target.key.path;
    if (std.mem.eql(u8, code_file, found)) return true;
    return isSamePath(host.realpath(found), host.realpath(code_file), host.case_sensitivity);
}
