// Source: bun-v1.5.0 src/sema/resolve/code/config.rs | Eco: standalone
//! tsconfig.json / jsconfig.json resolution, `extends` inheritance, JSX settings,
//! path alias matching, and AOT package transpile settings.

pub type Atom = u32;
pub const ATOM_NONE: Atom = 0;
pub const MAX_EXTENDED_CONFIGS: usize = 64;

pub enum JsxRuntime: u8 { Automatic, Classic }
pub union(enum) JsxRuntimePragma { Classic: void, Automatic: bool? }

pub struct JsxPragmas {
    runtime: JsxRuntimePragma? = null,
    factory: Atom = ATOM_NONE,
    fragment_factory: Atom = ATOM_NONE,
    import_source: Atom = ATOM_NONE,
    fn isDefault(): bool {
        return _.runtime == null && _.factory == ATOM_NONE && _.fragment_factory == ATOM_NONE && _.import_source == ATOM_NONE;
    }
}

pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,

    static fn fromSlice(src: []const u8): ByteBuf {
        if (src.len == 0) return ByteBuf{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, src.len) catch @panic("OOM");
            std.mem.copyForwards(u8, mem, src);
            return ByteBuf{ ptr: mem.ptr, len_val: mem.len, cap_val: mem.len };
        }
    }

    static fn concat2(a: []const u8, b: []const u8): ByteBuf {
        const total = a.len + b.len;
        if (total == 0) return ByteBuf{};
        unsafe {
            let mem = std.heap.c_allocator.alloc(u8, total) catch @panic("OOM");
            if (a.len > 0) std.mem.copyForwards(u8, mem[0..a.len], a);
            if (b.len > 0) std.mem.copyForwards(u8, mem[a.len..total], b);
            return ByteBuf{ ptr: mem.ptr, len_val: total, cap_val: total };
        }
    }

    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return ""; }
    fn clone(): ByteBuf { return ByteBuf.fromSlice(_.slice()); }

    fn extendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        const needed = _.len_val + data.len;
        if (needed > _.cap_val) {
            let nc: usize = if (_.cap_val == 0) 32 else _.cap_val * 2;
            while (nc < needed) nc *= 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { std.mem.copyForwards(u8, _.ptr.?[_.len_val..needed], data); }
        _.len_val = needed;
    }

    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct RawBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return ""; }
}

pub struct ByteBufVec {
    ptr: ([*]RawBuf!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn len(): usize { return _.len_val; }
    fn get(index: usize): []const u8 { if (index >= _.len_val) return ""; if (p := _.ptr) return unsafe { p[index].slice() }; return ""; }
    fn pushSlice(*_, src: []const u8) { let buf = ByteBuf.fromSlice(src); _.pushOwned(move buf); }

    fn pushOwned(*_, move buf: ByteBuf) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(RawBuf, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        let b = move buf;
        const entry = RawBuf{ ptr: b.ptr, len_val: b.len_val, cap_val: b.cap_val };
        b.ptr = null; b.len_val = 0; b.cap_val = 0;
        unsafe { _.ptr.?[_.len_val] = entry; } _.len_val += 1;
    }

    fn clone(): ByteBufVec {
        let out = ByteBufVec{};
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) out.pushSlice(_.get(i));
        return out;
    }

    fn containsSlice(target: []const u8): bool {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) { if (std.mem.eql(u8, _.get(i), target)) return true; }
        return false;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                const item = unsafe { p[i] };
                if (item.cap_val > 0) { if (ip := item.ptr) { unsafe { std.heap.c_allocator.free(ip[0..item.cap_val]); } } }
            }
            if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct JsxSettings {
    runtime: JsxRuntime = .Automatic,
    is_development: bool = true,
    factory: ByteBufVec = ByteBufVec{},
    fragment: ByteBufVec = ByteBufVec{},
    import_source: ByteBuf = ByteBuf{},

    static fn defaultSettings(): JsxSettings {
        let factory = ByteBufVec{}; factory.pushSlice("React"); factory.pushSlice("createElement");
        let fragment = ByteBufVec{}; fragment.pushSlice("React"); fragment.pushSlice("Fragment");
        return JsxSettings{ runtime: .Automatic, is_development: true, factory: move factory, fragment: move fragment, import_source: ByteBuf.fromSlice("react") };
    }

    fn clone(): JsxSettings {
        return JsxSettings{ runtime: _.runtime, is_development: _.is_development, factory: _.factory.clone(), fragment: _.fragment.clone(), import_source: _.import_source.clone() };
    }

    fn runtimeSpecifier(): ByteBuf {
        const subpath: []const u8 = if (_.is_development) "/jsx-dev-runtime" else "/jsx-runtime";
        return ByteBuf.concat2(_.import_source.slice(), subpath);
    }

    fn withPragmas(pragmas: JsxPragmas, atoms_ctx: *const void!, atoms_bytes: *const fn (*const void!, Atom) []const u8): JsxSettings? {
        if (pragmas.isDefault()) return null;
        let fields = JsxFields{};
        if (rt := pragmas.runtime) {
            switch (rt) {
                .Classic => { fields.runtime = .Classic; },
                .Automatic => |dev| { fields.runtime = .Automatic; fields.is_development = dev; },
            }
        }
        if (pragmas.factory != ATOM_NONE) fields.factory = splitMembers(atoms_bytes(atoms_ctx, pragmas.factory));
        if (pragmas.fragment_factory != ATOM_NONE) fields.fragment = splitMembers(atoms_bytes(atoms_ctx, pragmas.fragment_factory));
        if (pragmas.import_source != ATOM_NONE) fields.import_source = ByteBuf.fromSlice(atoms_bytes(atoms_ctx, pragmas.import_source));
        return fields.applyTo(_);
    }

    ~init() { _.factory.~init(); _.fragment.~init(); _.import_source.~init(); }
}

pub struct JsxStated {
    runtime: bool = false, factory: bool = false, fragment: bool = false, import_source: bool = false,

    fn isDefault(): bool { return !_.runtime && !_.factory && !_.fragment && !_.import_source; }

    fn leaveOutOf(written: *JsxFields) {
        if (_.runtime) written.runtime = null;
        if (_.factory) { if (f := written.factory) { let o = move f; * = o; } written.factory = null; }
        if (_.fragment) { if (f := written.fragment) { let o = move f; * = o; } written.fragment = null; }
        if (_.import_source) { if (s := written.import_source) { let o = move s; * = o; } written.import_source = null; }
    }
}

pub struct TranspileSettings {
    jsx: JsxSettings = JsxSettings{},
    experimental_decorators: bool = false,
    emits_decorator_metadata: bool = false,
    use_define_for_class_fields: bool? = null,
    bun_run_assigns_class_fields: bool = false,
    ~init() { _.jsx.~init(); }
}

pub struct PathEntry { key: []const u8 = "", substitutions: []const []const u8 = [] }
pub struct BelowName { written: []const u8 = "", directory: []const u8 = "" }
pub union(enum) ConfiguredName { Whole: []const u8, Below: BelowName }

pub struct ConfiguredNameVec {
    ptr: ([*]ConfiguredName!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const ConfiguredName { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]ConfiguredName = undefined; return e[0..0]; }
    fn push(*_, item: ConfiguredName) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(ConfiguredName, nc) catch @panic("OOM");
                _.ptr = m.ptr; _.cap_val = m.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct CodeConfig {
    base_url: ([]const u8)? = null,
    paths: []const PathEntry = [],
    paths_directory: []const u8 = "",
    settings: *const TranspileSettings!,

    fn canMatchPrefix(prefix: []const u8): bool {
        for (entry of _.paths) { if (canMatch(entry.key, prefix)) return true; }
        return false;
    }

    fn findNamesThatBeginWith(prefix: []const u8): ConfiguredNameVec? {
        let names = ConfiguredNameVec{};
        for (entry of _.paths) {
            if (!canMatch(entry.key, prefix)) continue;
            if (written := stripSuffix(entry.key, "*")) {
                for (sub of entry.substitutions) {
                    const dir_opt = stripSuffix(sub, "/*");
                    if (dir_opt == null) return null;
                    if (below := makeBelowName(prefix, written, dir_opt.?, _.paths_directory)) {
                        names.push(below);
                    } else return null;
                }
            } else {
                if (std.mem.indexOfScalar(u8, entry.key, '*') != null) return null;
                names.push(ConfiguredName{ Whole: entry.key });
            }
        }
        if (base_url := _.base_url) {
            if (below := makeBelowName(prefix, "", base_url, base_url)) { names.push(below); } else return null;
        }
        return names;
    }
}

fn makeBelowName(prefix: []const u8, written: []const u8, directory: []const u8, start: []const u8): ConfiguredName? {
    const rem_opt = stripPrefix(prefix, written);
    const remaining: []const u8 = if (rem_opt != null) rem_opt.? else "";
    const head = splitAfterLastSlash(remaining);
    const root = joinUnrooted(directory, head);
    const trimmed = withoutTrailingSlash(root.slice());
    if (isInside(start, trimmed)) return null;
    return ConfiguredName{ Below: BelowName{ written: written, directory: directory } };
}

pub fn canMatch(key: []const u8, prefix: []const u8): bool {
    if (star := std.mem.indexOfScalar(u8, key, '*')) {
        const key_prefix = key[0..star];
        return hasPrefix(key_prefix, prefix) || hasPrefix(prefix, key_prefix);
    }
    return hasPrefix(key, prefix);
}

pub struct JsxFields {
    runtime: JsxRuntime? = null,
    is_development: bool? = null,
    factory: ByteBufVec? = null,
    fragment: ByteBufVec? = null,
    import_source: ByteBuf? = null,

    fn inherit(*_, move parent: JsxFields) {
        let p = move parent;
        if (_.runtime == null) _.runtime = p.runtime;
        if (_.is_development == null) _.is_development = p.is_development;
        if (_.factory == null) { _.factory = move p.factory; p.factory = null; }
        if (_.fragment == null) { _.fragment = move p.fragment; p.fragment = null; }
        if (_.import_source == null) { _.import_source = move p.import_source; p.import_source = null; }
    }

    fn applyTo(base: JsxSettings): JsxSettings {
        let factory = if (_.factory != null) _.factory.?.clone() else base.factory.clone();
        let fragment = if (_.fragment != null) _.fragment.?.clone() else base.fragment.clone();
        let import_source = if (_.import_source != null) _.import_source.?.clone() else base.import_source.clone();
        return JsxSettings{
            runtime: if (_.runtime != null) _.runtime.? else base.runtime,
            is_development: if (_.is_development != null) _.is_development.? else base.is_development,
            factory: move factory, fragment: move fragment, import_source: move import_source,
        };
    }

    ~init() {
        if (f := _.factory) { let o = move f; * = o; }
        if (f := _.fragment) { let o = move f; * = o; }
        if (s := _.import_source) { let o = move s; * = o; }
        _.factory = null; _.fragment = null; _.import_source = null;
    }
}

pub struct ParsedConfig {
    extends_path: ByteBuf? = null,
    base_url: ByteBuf? = null,
    paths_directory: ByteBuf = ByteBuf{},
    jsx: JsxFields = JsxFields{},
    emits_decorator_metadata: bool? = null,
    experimental_decorators: bool? = null,
    use_define_for_class_fields: bool? = null,
    has_compiler_options: bool = false,
    has_paths: bool = false,

    fn inherit(*_, move parent: ParsedConfig) {
        let p = move parent;
        _.extends_path = move p.extends_path;
        p.extends_path = null;
        if (_.base_url == null) { _.base_url = move p.base_url; p.base_url = null; }
        if (!_.has_paths) {
            _.has_paths = p.has_paths;
            _.paths_directory = move p.paths_directory;
            p.paths_directory = ByteBuf{};
        }
        let p_jsx = move p.jsx;
        p.jsx = JsxFields{};
        _.jsx.inherit(move p_jsx);
        if (_.emits_decorator_metadata == null) _.emits_decorator_metadata = p.emits_decorator_metadata;
        if (_.experimental_decorators == null) _.experimental_decorators = p.experimental_decorators;
        if (_.use_define_for_class_fields == null) _.use_define_for_class_fields = p.use_define_for_class_fields;
    }

    ~init() {
        if (e := _.extends_path) { let o = move e; * = o; }
        if (b := _.base_url) { let o = move b; * = o; }
        _.extends_path = null; _.base_url = null;
        _.paths_directory.~init(); _.jsx.~init();
    }
}

pub struct JsxEmitResult { runtime: JsxRuntime = .Automatic, is_development: bool? = null }

pub fn parseJsxEmit(name: []const u8): JsxEmitResult? {
    let lower: [32]u8 = undefined;
    if (name.len > 32) return null;
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        const c = name[i];
        lower[i] = if (c >= 'A' && c <= 'Z') c + 32 else c;
    }
    const s = lower[0..name.len];
    if (std.mem.eql(u8, s, "classic") || std.mem.eql(u8, s, "react")) return JsxEmitResult{ runtime: .Classic, is_development: null };
    if (std.mem.eql(u8, s, "automatic")) return JsxEmitResult{ runtime: .Automatic, is_development: null };
    if (std.mem.eql(u8, s, "react-jsx")) return JsxEmitResult{ runtime: .Automatic, is_development: false };
    if (std.mem.eql(u8, s, "react-jsxdev")) return JsxEmitResult{ runtime: .Automatic, is_development: true };
    return null;
}

pub fn splitMembers(text: []const u8): ByteBufVec? {
    let members = ByteBufVec{};
    let start: usize = 0;
    let i: usize = 0;
    while (i <= text.len) : (i += 1) {
        if (i == text.len || text[i] == '.') {
            if (i > start) members.pushSlice(text[start..i]);
            start = i + 1;
        }
    }
    if (members.len() == 0) return null;
    return members;
}

pub fn replaceConfigDir(text: []const u8, config_dir: []const u8): ByteBuf {
    const dir = insidePath(config_dir, "");
    const step1 = replaceAllBytes(text, "${configDir}/", dir.slice());
    return replaceAllBytes(step1.slice(), "${configDir}", dir.slice());
}

pub fn isValidPattern(text: []const u8): bool {
    let count: usize = 0;
    for (b of text) { if (b == '*') count += 1; if (count > 1) return false; }
    return true;
}

pub fn isRelativeOrRooted(text: []const u8): bool {
    if (pathIsRelative(text)) return true;
    if (text.len >= 3 && (text[0] == '/' || text[0] == '\\')) return true;
    if (text.len >= 3 && isAsciiAlpha(text[0]) && text[1] == ':' && (text[2] == '/' || text[2] == '\\')) return true;
    return false;
}

pub fn pathIsRelative(text: []const u8): bool {
    if (std.mem.eql(u8, text, ".") || std.mem.eql(u8, text, "..")) return true;
    if (hasPrefix(text, "./") || hasPrefix(text, "../")) return true;
    if (hasPrefix(text, ".\\") || hasPrefix(text, "..\\")) return true;
    return false;
}

pub type OptParsedConfig = ParsedConfig?;
pub type OptByteSlice = ([]const u8)?;

pub const IsFileFn = *const fn (*!?, []const u8) bool;
pub const IsDirFn = *const fn (*!?, []const u8) bool;
pub const ReadConfigFn = *const fn (*!?, []const u8) OptParsedConfig;
pub const KeepSettingsFn = *const fn (*!?, TranspileSettings) *const TranspileSettings!;
pub const BuildCodeConfigFn = *const fn (*!?, ParsedConfig, *const TranspileSettings!) *const CodeConfig!;
pub const IsGivenInMemoryFn = *const fn (*!?, []const u8) bool;
pub const DirOfFn = *const fn (*!?, []const u8) []const u8;
pub const AotPkgDirFn = *const fn (*!?, []const u8) OptByteSlice;
pub const ContainsPathFn = *const fn (*!?, []const u8, []const u8) bool;
pub const IsJsFileFn = *const fn (*!?, []const u8) bool;

pub struct ConfigResolver {
    ctx: *!? = null,
    working_directory: []const u8 = "",
    tsconfig_override: ([]const u8)? = null,
    transpiles_by_working_dir: bool = false,
    forced_jsx_development: bool? = null,
    jsx_stated: JsxStated = JsxStated{},
    base_jsx: JsxSettings = JsxSettings{},
    cached_override: (*const CodeConfig!)? = null,
    has_cached_override: bool = false,
    cached_working_dir: (*const CodeConfig!)? = null,
    has_cached_working_dir: bool = false,
    cached_default_settings: (*const TranspileSettings!)? = null,
    cached_is_dev: bool? = null,
    cached_assigns_fields: bool? = null,
    project_configs: ByteBufVec = ByteBufVec{},
    has_project_configs: bool = false,
    is_file: IsFileFn, is_dir: IsDirFn, read_config_fn: ReadConfigFn, keep_settings: KeepSettingsFn,
    build_code_config: BuildCodeConfigFn, is_given_in_memory: IsGivenInMemoryFn, directory_of: DirOfFn,
    aot_package_dir: AotPkgDirFn, contains_path: ContainsPathFn, is_js_file: IsJsFileFn,

    fn isUnderTsconfigOverride(): bool { return _.tsconfig_override != null; }
    fn transpilesByWorkingDirectory(): bool { return _.transpiles_by_working_dir; }

    fn enclosingCodeConfig(*_, directory: []const u8): (*const CodeConfig!)? {
        if (!_.isUnderTsconfigOverride()) return _.nearestCodeConfig(directory);
        if (!_.has_cached_override) {
            _.has_cached_override = true;
            if (ov := _.overridePath()) _.cached_override = _.loadConfig(ov.slice());
        }
        return _.cached_override;
    }

    fn transpileSettings(*_, path: []const u8): *const TranspileSettings! {
        return _.transpileSettingsAs(path, _.is_js_file(_.ctx, path));
    }

    fn transpileSettingsAs(*_, path: []const u8, is_javascript: bool): *const TranspileSettings! {
        if (_.isAotSourceOfDependency(path, is_javascript)) return _.aotPackageSettings(parentDirectory(path));
        return _.configuredTranspileSettings(path);
    }

    fn configuredTranspileSettings(*_, path: []const u8): *const TranspileSettings! {
        let cfg: (*const CodeConfig!)? = null;
        if (_.transpilesByWorkingDirectory()) {
            cfg = _.codeConfigInWorkingDirectory();
        } else if (_.is_given_in_memory(_.ctx, path) && !_.isUnderTsconfigOverride()) {
            cfg = null;
        } else {
            cfg = _.enclosingCodeConfig(_.directory_of(_.ctx, path));
        }
        if (c := cfg) return unsafe { c.settings };
        if (d := _.cached_default_settings) return d;
        const empty_cfg = ParsedConfig{};
        _.cached_default_settings = _.createSettings(empty_cfg);
        return _.cached_default_settings.?;
    }

    fn codeConfigInWorkingDirectory(*_): (*const CodeConfig!)? {
        if (!_.has_cached_working_dir) {
            _.has_cached_working_dir = true;
            const has_file = _.findConfigFile(_.working_directory) != null;
            if (_.isUnderTsconfigOverride() || has_file) _.cached_working_dir = _.enclosingCodeConfig(_.working_directory);
        }
        return _.cached_working_dir;
    }

    fn isAotSourceOfDependency(path: []const u8, is_javascript: bool): bool {
        if (is_javascript) return false;
        if (pkg := _.aot_package_dir(_.ctx, path)) return !_.contains_path(_.ctx, pkg, _.working_directory);
        return false;
    }

    fn aotPackageSettings(*_, directory: []const u8): *const TranspileSettings! {
        let stated = ParsedConfig{};
        let cur_len = directory.len;
        while (cur_len > 0) {
            const cur = directory[0..cur_len];
            if (std.mem.eql(u8, basename(cur), "node_modules")) break;
            const pkg_path = insidePath(cur, "package.json");
            if (_.is_file(_.ctx, pkg_path.slice())) {
                if (cfg := _.read_config_fn(_.ctx, pkg_path.slice())) {
                    if (cfg.has_compiler_options) { stated = move cfg; break; }
                }
            }
            const next_len = parentDirectoryLen(cur);
            if (next_len == cur_len) break;
            cur_len = next_len;
        }
        let is_dev = _.base_jsx.is_development;
        if (f := _.forced_jsx_development) { is_dev = f; }
        else if (d := stated.jsx.is_development) { is_dev = d; }
        const default_jsx = JsxSettings.defaultSettings();
        let jsx = stated.jsx.applyTo(default_jsx);
        jsx.is_development = is_dev;
        const settings = TranspileSettings{
            jsx: move jsx,
            experimental_decorators: stated.experimental_decorators == true,
            emits_decorator_metadata: stated.emits_decorator_metadata == true,
            use_define_for_class_fields: stated.use_define_for_class_fields,
            bun_run_assigns_class_fields: _.bunRunAssignsClassFields(),
        };
        return _.keep_settings(_.ctx, move settings);
    }

    fn nearestCodeConfig(*_, directory: []const u8): (*const CodeConfig!)? {
        let cur_len = directory.len;
        while (cur_len > 0) {
            const cur = directory[0..cur_len];
            if (path := _.findConfigFile(cur)) return _.loadConfig(path.slice());
            const next_len = parentDirectoryLen(cur);
            if (next_len == cur_len) break;
            cur_len = next_len;
        }
        return null;
    }

    fn findConfigFile(directory: []const u8): ByteBuf? {
        if (!hasPrefix(directory, "/")) return null;
        const ts_path = insidePath(directory, "tsconfig.json");
        if (_.is_file(_.ctx, ts_path.slice())) return ts_path;
        const js_path = insidePath(directory, "jsconfig.json");
        if (_.is_file(_.ctx, js_path.slice())) return js_path;
        return null;
    }

    fn overridePath(): ByteBuf? {
        if (_.tsconfig_override == null) return null;
        const path = _.tsconfig_override.?;
        if (_.is_dir(_.ctx, path)) return insidePath(path, "tsconfig.json");
        return ByteBuf.fromSlice(path);
    }

    fn loadConfig(*_, path: []const u8): (*const CodeConfig!)? {
        const merged_opt = _.loadMerged(path);
        if (merged_opt == null) return null;
        const merged = move merged_opt.?;
        const settings = _.createSettings(merged);
        return _.build_code_config(_.ctx, move merged, settings);
    }

    fn ensureProjectConfigFiles(*_) {
        if (_.has_project_configs) return;
        _.has_project_configs = true;
        if (_.jsx_stated.isDefault() || _.tsconfig_override != null) return;
        let next: ByteBuf? = null;
        let cur_len = _.working_directory.len;
        while (cur_len > 0) {
            const cur = _.working_directory[0..cur_len];
            if (found := _.findConfigFile(cur)) { next = move found; break; }
            const next_len = parentDirectoryLen(cur);
            if (next_len == cur_len) break;
            cur_len = next_len;
        }
        while (_.project_configs.len() < MAX_EXTENDED_CONFIGS) {
            if (next == null) break;
            const path = move next.?;
            next = null;
            if (cfg := _.read_config_fn(_.ctx, path.slice())) { next = move cfg.extends_path; }
            _.project_configs.pushOwned(move path);
        }
    }

    fn loadMerged(*_, path: []const u8): ParsedConfig? {
        const first_opt = _.readToMerge(path);
        if (first_opt == null) return null;
        let merged = move first_opt.?;
        let config_count: usize = 1;
        while (true) {
            if (merged.extends_path == null) break;
            const ext_path = move merged.extends_path.?;
            merged.extends_path = null;
            const parent_opt = _.readToMerge(ext_path.slice());
            if (parent_opt == null) break;
            if (config_count == MAX_EXTENDED_CONFIGS) return null;
            config_count += 1;
            merged.inherit(move parent_opt.?);
        }
        return merged;
    }

    fn readToMerge(*_, path: []const u8): ParsedConfig? {
        const cfg_opt = _.read_config_fn(_.ctx, path);
        if (cfg_opt == null) return null;
        let cfg = move cfg_opt.?;
        _.ensureProjectConfigFiles();
        if (_.project_configs.containsSlice(path)) _.jsx_stated.leaveOutOf(*cfg.jsx);
        return cfg;
    }

    fn createSettings(*_, config: ParsedConfig): *const TranspileSettings! {
        let jsx = config.jsx.applyTo(_.base_jsx);
        jsx.is_development = _.isJsxDevelopment();
        const settings = TranspileSettings{
            jsx: move jsx,
            experimental_decorators: config.experimental_decorators == true,
            emits_decorator_metadata: config.emits_decorator_metadata == true,
            use_define_for_class_fields: config.use_define_for_class_fields,
            bun_run_assigns_class_fields: _.bunRunAssignsClassFields(),
        };
        return _.keep_settings(_.ctx, move settings);
    }

    fn loadConfigThatBunRunTakes(*_): ParsedConfig? {
        if (ov := _.overridePath()) return _.loadMerged(ov.slice());
        if (wd := _.findConfigFile(_.working_directory)) return _.loadMerged(wd.slice());
        return null;
    }

    fn bunRunAssignsClassFields(*_): bool {
        if (v := _.cached_assigns_fields) return v;
        let result = false;
        if (taken := _.loadConfigThatBunRunTakes()) result = taken.use_define_for_class_fields == false;
        _.cached_assigns_fields = result;
        return result;
    }

    fn isJsxDevelopment(*_): bool {
        if (v := _.cached_is_dev) return v;
        let result = _.base_jsx.is_development;
        if (forced := _.forced_jsx_development) { result = forced; }
        else if (taken := _.loadConfigThatBunRunTakes()) {
            if (written := taken.jsx.is_development) result = written;
        }
        _.cached_is_dev = result;
        return result;
    }

    ~init() { _.base_jsx.~init(); _.project_configs.~init(); }
}

fn hasPrefix(haystack: []const u8, needle: []const u8): bool {
    return haystack.len >= needle.len && std.mem.eql(u8, haystack[0..needle.len], needle);
}

fn stripPrefix(haystack: []const u8, needle: []const u8): ([]const u8)? {
    if (!hasPrefix(haystack, needle)) return null;
    return haystack[needle.len..];
}

fn stripSuffix(haystack: []const u8, needle: []const u8): ([]const u8)? {
    if (haystack.len < needle.len) return null;
    if (!std.mem.eql(u8, haystack[(haystack.len - needle.len)..], needle)) return null;
    return haystack[0..(haystack.len - needle.len)];
}

fn isAsciiAlpha(b: u8): bool { return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z'); }

fn parentDirectoryLen(path: []const u8): usize {
    let end = path.len;
    while (end > 1 && path[end - 1] == '/') end -= 1;
    let i = end;
    while (i > 0) { i -= 1; if (path[i] == '/') return if (i == 0) 1 else i; }
    return 0;
}

fn parentDirectory(path: []const u8): []const u8 {
    return path[0..parentDirectoryLen(path)];
}

fn basename(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && path[end - 1] == '/') end -= 1;
    let i = end;
    while (i > 0) { i -= 1; if (path[i] == '/') return path[(i + 1)..end]; }
    return path[0..end];
}

fn insidePath(dir: []const u8, name: []const u8): ByteBuf {
    let out = ByteBuf.fromSlice(dir);
    if (dir.len == 0 || dir[dir.len - 1] != '/') out.extendSlice("/");
    out.extendSlice(name);
    return out;
}

fn withoutTrailingSlash(path: []const u8): []const u8 {
    if (path.len > 1 && path[path.len - 1] == '/') return path[0..(path.len - 1)];
    return path;
}

fn splitAfterLastSlash(text: []const u8): []const u8 {
    let i = text.len;
    while (i > 0) { i -= 1; if (text[i] == '/') return text[0..(i + 1)]; }
    return "";
}

fn joinUnrooted(dir: []const u8, sub: []const u8): ByteBuf {
    if (sub.len == 0) return ByteBuf.fromSlice(dir);
    return insidePath(dir, sub);
}

fn isInside(outer: []const u8, inner: []const u8): bool {
    if (!hasPrefix(inner, outer)) return false;
    if (inner.len == outer.len) return true;
    return (outer.len > 0 && outer[outer.len - 1] == '/') || inner[outer.len] == '/';
}

fn replaceAllBytes(text: []const u8, needle: []const u8, replacement: []const u8): ByteBuf {
    if (needle.len == 0) return ByteBuf.fromSlice(text);
    let out = ByteBuf{};
    let pos: usize = 0;
    while (pos < text.len) {
        if (pos + needle.len <= text.len && std.mem.eql(u8, text[pos..(pos + needle.len)], needle)) {
            out.extendSlice(replacement);
            pos += needle.len;
        } else {
            out.extendSlice(text[pos..(pos + 1)]);
            pos += 1;
        }
    }
    return out;
}
