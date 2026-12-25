// Source: bun-v1.5.0 src/aot/load/plugin_modules.rs | Eco: decouple

pub const FILE_NAMESPACE: []const u8 = "file";
pub const DATABASE_NAMESPACE: []const u8 = "sqlite";
pub const ENTRY_TEXT_NAMESPACE: []const u8 = "entrytext";
pub const FOLDER_OF_DATABASE_NAMESPACE: []const u8 = "folder-of-database";
pub const HOST_ROOT: []const u8 = "/$bun/";
pub const VIRTUAL_DIRECTORY: []const u8 = "plugin/";
pub const ENCODED_EMPTY_SEGMENT: []const u8 = "%2f";

pub enum Loader: u8 { Js, Ts, Jsx, Tsx, Json, Sqlite, File, Binary, Text }
pub enum SourceOrigin: u8 { File, Plugin }
pub enum CodeImportKind: u8 { EntryPoint, Import, Require }
pub enum CodeImportForm: u8 { Normal, ResolveOnly, Dynamic, Guess }
pub enum ImportKind: u8 { EntryPointBuild, RequireResolve, Dynamic, Stmt, Require }
pub enum LogKind: u8 { Err, Warn, Info }

pub struct LogMessage {
    kind: LogKind,
    text: std.array_list.Managed(u8),

    ~init() { _.text.deinit(); }
}

pub struct Log {
    allocator: std.mem.Allocator,
    msgs: std.array_list.Managed(LogMessage),
    errors: usize = 0,
    warnings: usize = 0,

    static fn init(allocator: std.mem.Allocator): Log {
        return Log{
            allocator: allocator,
            msgs: std.array_list.Managed(LogMessage).init(allocator),
        };
    }

    ~init() {
        for (*m of _.msgs.items) m.~init();
        _.msgs.deinit();
    }
}

pub union(enum) PluginResolution {
    NotHandled: void,
    Path: std.array_list.Managed(u8),
    External: std.array_list.Managed(u8),

    fn clone(allocator: std.mem.Allocator): PluginResolution! {
        switch (_) {
            .NotHandled => return .NotHandled,
            .Path p => {
                let buf = std.array_list.Managed(u8).init(allocator);
                errdefer buf.deinit();
                buf.appendSlice(p.items)?;
                return PluginResolution{ Path: buf };
            }
            .External s => {
                let buf = std.array_list.Managed(u8).init(allocator);
                errdefer buf.deinit();
                buf.appendSlice(s.items)?;
                return PluginResolution{ External: buf };
            }
        }
    }

    ~init() {
        switch (_) {
            .NotHandled => {},
            .Path p => p.deinit(),
            .External s => s.deinit(),
        }
    }
}

pub union(enum) ModuleText {
    Text: std.array_list.Managed(u8),
    Deferred: void,
    Missing: void,
    Failed: void,

    ~init() {
        switch (_) {
            .Text t => t.deinit(),
            else => {},
        }
    }
}

pub struct DeferredTextEntry {
    path: std.array_list.Managed(u8),
    contents: std.array_list.Managed(u8),

    ~init() {
        _.path.deinit();
        _.contents.deinit();
    }
}

pub struct DeferredReads {
    texts: std.array_list.Managed(DeferredTextEntry),
    missing: std.array_list.Managed(std.array_list.Managed(u8)),
    still_deferred: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator): DeferredReads {
        return DeferredReads{
            texts: std.array_list.Managed(DeferredTextEntry).init(allocator),
            missing: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            still_deferred: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }

    ~init() {
        for (*t of _.texts.items) t.~init();
        _.texts.deinit();
        for (*m of _.missing.items) m.deinit();
        _.missing.deinit();
        for (*s of _.still_deferred.items) s.deinit();
        _.still_deferred.deinit();
    }
}

pub union(enum) StoredText {
    OnDisk: void,
    OfPlugin: std.array_list.Managed(u8),
    OfBuild: std.array_list.Managed(u8),

    ~init() {
        switch (_) {
            .OnDisk => {},
            .OfPlugin c => c.deinit(),
            .OfBuild c => c.deinit(),
        }
    }
}

pub struct StoredModule {
    loader: Loader,
    resolve_dir: std.array_list.Managed(u8)? = null,
    text: StoredText,

    static fn init_with(
        allocator: std.mem.Allocator,
        contents: []const u8,
        loader: Loader,
        origin: SourceOrigin,
        resolve_dir: ([]const u8)?,
    ): StoredModule! {
        let dir_copy: std.array_list.Managed(u8)? = null;
        if (rd := resolve_dir) {
            let buf = std.array_list.Managed(u8).init(allocator);
            errdefer buf.deinit();
            buf.appendSlice(rd)?;
            dir_copy = buf;
        }
        let stored_text: StoredText = .OnDisk;
        if (origin == .Plugin) {
            let buf = std.array_list.Managed(u8).init(allocator);
            errdefer buf.deinit();
            buf.appendSlice(contents)?;
            stored_text = StoredText{ OfPlugin: buf };
        }
        return StoredModule{
            loader: loader,
            resolve_dir: dir_copy,
            text: stored_text,
        };
    }

    ~init() {
        if (_.resolve_dir != null) _.resolve_dir.?.deinit();
        _.text.~init();
    }
}

pub union(enum) ModuleLoad {
    Loaded: StoredModule,
    DeferredPending: void,
    DeferredResolved: StoredModule,
    DeferredFailed: void,
    Missing: void,
    Failed: void,

    ~init() {
        switch (_) {
            .Loaded m => m.~init(),
            .DeferredResolved m => m.~init(),
            else => {},
        }
    }
}

pub struct DeferredModule {
    host_path: std.array_list.Managed(u8),
    namespace: std.array_list.Managed(u8),
    path: std.array_list.Managed(u8),
    is_still_deferred: bool = false,

    ~init() {
        _.host_path.deinit();
        _.namespace.deinit();
        _.path.deinit();
    }

    fn compare_name(ns: []const u8, p: []const u8): std.math.Order {
        const ord = std.mem.order(u8, _.namespace.items, ns);
        if (ord != .eq) return ord;
        return std.mem.order(u8, _.path.items, p);
    }
}

pub struct VirtualModuleName {
    namespace: std.array_list.Managed(u8),
    path: std.array_list.Managed(u8),

    ~init() {
        _.namespace.deinit();
        _.path.deinit();
    }
}

pub struct ModuleName {
    namespace: []const u8,
    path: []const u8,
}

pub struct EntryText {
    name: []const u8,
    contents: []const u8,
    loader: Loader,
}

pub struct FailedLoadEntry {
    path: std.array_list.Managed(u8),
    log: Log,

    ~init() {
        _.path.deinit();
        _.log.~init();
    }
}

pub struct StoredModuleEntry {
    key: std.array_list.Managed(u8),
    load: ModuleLoad,

    ~init() {
        _.key.deinit();
        _.load.~init();
    }
}

pub struct VirtualModuleEntry {
    key: std.array_list.Managed(u8),
    val: VirtualModuleName,

    ~init() {
        _.key.deinit();
        _.val.~init();
    }
}

pub struct LoadPluginFlagEntry {
    key: std.array_list.Managed(u8),
    has_plugin: bool,

    ~init() { _.key.deinit(); }
}

pub fn is_host_path(path: []const u8): bool {
    return std.mem.startsWith(u8, path, HOST_ROOT);
}

pub fn hex_digit_value(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    return null;
}

pub fn hex_byte_lower(byte: u8): [2]u8 {
    const digits = "0123456789abcdef";
    const hi = digits[usize(byte >> 4)];
    const lo = digits[usize(byte & 0x0F)];
    let pair: [2]u8 = [ hi, lo ];
    return pair;
}

pub fn parent_directory(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') return if (i == 0) "/" else path[0..i];
    }
    return ".";
}

pub fn import_kind(kind: CodeImportKind, form: CodeImportForm): ImportKind {
    if (kind == .EntryPoint) return .EntryPointBuild;
    if (form == .ResolveOnly) return .RequireResolve;
    if (form == .Dynamic) return .Dynamic;
    if (kind == .Import) return .Stmt;
    return .Require;
}

pub fn first_error_of(allocator: std.mem.Allocator, log: Log): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (m of log.msgs.items) {
        if (m.kind == .Err) {
            out.appendSlice(m.text.items)?;
            return out;
        }
    }
    return out;
}

pub fn warn_instead_of_errors(log: *Log) {
    for (*m of log.msgs.items) {
        if (m.kind == .Err) {
            m.kind = .Warn;
            if (log.errors > 0) log.errors -= 1;
            log.warnings += 1;
        }
    }
}

pub fn is_module_of_plugin(path: []const u8): bool {
    if (!std.mem.startsWith(u8, path, HOST_ROOT)) return false;
    const below_root = path[HOST_ROOT.len..];
    if (!std.mem.startsWith(u8, below_root, VIRTUAL_DIRECTORY)) return false;
    const below_plugins = below_root[VIRTUAL_DIRECTORY.len..];
    let sep: usize = 0;
    while (sep < below_plugins.len && below_plugins[sep] != '/') : (sep += 1) {}
    const ns = below_plugins[0..sep];
    return !std.mem.eql(u8, ns, ENTRY_TEXT_NAMESPACE) && !std.mem.eql(u8, ns, DATABASE_NAMESPACE);
}

pub fn append_encoded_segment(target: *std.array_list.Managed(u8), segment: []const u8)! {
    if (segment.len == 0) {
        target.appendSlice(ENCODED_EMPTY_SEGMENT)?;
        return;
    }
    const is_dot_segment = std.mem.eql(u8, segment, ".") || std.mem.eql(u8, segment, "..");
    for (byte of segment) {
        const is_plain = (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') ||
            byte == '.' || byte == '_' || byte == '-';
        if (is_plain && !is_dot_segment) {
            target.append(byte)?;
        } else {
            const pair = hex_byte_lower(byte);
            target.append('%')?;
            target.append(pair[0])?;
            target.append(pair[1])?;
        }
    }
}

pub fn create_virtual_path(allocator: std.mem.Allocator, namespace: []const u8, path: []const u8): std.array_list.Managed(u8)! {
    let virtual_path = std.array_list.Managed(u8).init(allocator);
    errdefer virtual_path.deinit();
    virtual_path.appendSlice(HOST_ROOT)?;
    virtual_path.appendSlice(VIRTUAL_DIRECTORY)?;
    append_encoded_segment(&virtual_path, namespace)?;
    let start: usize = 0;
    while (start <= path.len) {
        let end = start;
        while (end < path.len && path[end] != '/') : (end += 1) {}
        virtual_path.append('/')?;
        append_encoded_segment(&virtual_path, path[start..end])?;
        if (end >= path.len) break;
        start = end + 1;
    }
    return virtual_path;
}

pub fn path_given_by_plugin(allocator: std.mem.Allocator, virtual_path: []const u8): (std.array_list.Managed(u8)?)! {
    if (!std.mem.startsWith(u8, virtual_path, HOST_ROOT)) return null;
    const below_root = virtual_path[HOST_ROOT.len..];
    if (!std.mem.startsWith(u8, below_root, VIRTUAL_DIRECTORY)) return null;
    const below_plugins = below_root[VIRTUAL_DIRECTORY.len..];

    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let seg_index: usize = 0;
    let start: usize = 0;
    while (start <= below_plugins.len) {
        let end = start;
        while (end < below_plugins.len && below_plugins[end] != '/') : (end += 1) {}
        const seg = below_plugins[start..end];
        if (seg_index >= 1) {
            const rest = if (std.mem.eql(u8, seg, ENCODED_EMPTY_SEGMENT)) "" else seg;
            let i: usize = 0;
            while (i < rest.len) {
                if (rest[i] == '%' && i + 2 < rest.len) {
                    const hi = hex_digit_value(rest[i + 1]);
                    const lo = hex_digit_value(rest[i + 2]);
                    if (hi == null || lo == null) { out.deinit(); return null; }
                    out.append((hi.? << 4) | lo.?)?;
                    i += 3;
                } else {
                    out.append(rest[i])?;
                    i += 1;
                }
            }
            out.append('/')?;
        }
        seg_index += 1;
        if (end >= below_plugins.len) break;
        start = end + 1;
    }
    if (out.items.len > 0) * = out.pop();
    return out;
}

pub struct PluginModules {
    allocator: std.mem.Allocator,
    modules: std.array_list.Managed(StoredModuleEntry),
    virtual_modules: std.array_list.Managed(VirtualModuleEntry),
    paths_asked_for_load_plugin: std.array_list.Managed(LoadPluginFlagEntry),
    deferred: std.array_list.Managed(DeferredModule),
    holds_failures: bool = false,
    failed_loads: std.array_list.Managed(FailedLoadEntry),

    static fn init(allocator: std.mem.Allocator): PluginModules {
        return PluginModules{
            allocator: allocator,
            modules: std.array_list.Managed(StoredModuleEntry).init(allocator),
            virtual_modules: std.array_list.Managed(VirtualModuleEntry).init(allocator),
            paths_asked_for_load_plugin: std.array_list.Managed(LoadPluginFlagEntry).init(allocator),
            deferred: std.array_list.Managed(DeferredModule).init(allocator),
            failed_loads: std.array_list.Managed(FailedLoadEntry).init(allocator),
        };
    }

    ~init() {
        for (*m of _.modules.items) m.~init();
        _.modules.deinit();
        for (*v of _.virtual_modules.items) v.~init();
        _.virtual_modules.deinit();
        for (*p of _.paths_asked_for_load_plugin.items) p.~init();
        _.paths_asked_for_load_plugin.deinit();
        for (*d of _.deferred.items) d.~init();
        _.deferred.deinit();
        for (*f of _.failed_loads.items) f.~init();
        _.failed_loads.deinit();
    }

    fn hold_failures(*_) {
        _.holds_failures = true;
    }

    fn take_failed_loads(*_): std.array_list.Managed(FailedLoadEntry)! {
        let out = std.array_list.Managed(FailedLoadEntry).init(_.allocator);
        errdefer {
            for (*f of out.items) f.~init();
            out.deinit();
        }
        while (_.failed_loads.items.len > 0) {
            if (entry := _.failed_loads.pop()) out.append(move entry)?;
        }
        let i: usize = 1;
        while (i < out.items.len) : (i += 1) {
            let j = i;
            while (j > 0 && std.mem.order(u8, out.items[j - 1].path.items, out.items[j].path.items) == .gt) {
                const tmp = out.items[j - 1];
                out.items[j - 1] = out.items[j];
                out.items[j] = tmp;
                j -= 1;
            }
        }
        return out;
    }

    fn insert_module(*_, key: []const u8, move load: ModuleLoad)! {
        let existing_idx: usize? = null;
        let i: usize = 0;
        while (i < _.modules.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.modules.items[i].key.items, key)) {
                existing_idx = i;
                break;
            }
        }
        if (idx := existing_idx) {
            _.modules.items[idx].load.~init();
            _.modules.items[idx].load = move load;
        } else {
            let key_copy = std.array_list.Managed(u8).init(_.allocator);
            errdefer key_copy.deinit();
            key_copy.appendSlice(key)?;
            _.modules.append(StoredModuleEntry{ key: key_copy, load: move load })?;
        }
    }

    fn insert_virtual(*_, key: []const u8, ns: []const u8, p: []const u8)! {
        let key_copy = std.array_list.Managed(u8).init(_.allocator);
        errdefer key_copy.deinit();
        key_copy.appendSlice(key)?;
        let ns_copy = std.array_list.Managed(u8).init(_.allocator);
        errdefer ns_copy.deinit();
        ns_copy.appendSlice(ns)?;
        let p_copy = std.array_list.Managed(u8).init(_.allocator);
        errdefer p_copy.deinit();
        p_copy.appendSlice(p)?;
        _.virtual_modules.append(VirtualModuleEntry{
            key: key_copy,
            val: VirtualModuleName{ namespace: ns_copy, path: p_copy },
        })?;
    }

    fn add_database(*_, name: []const u8): std.array_list.Managed(u8)! {
        let vpath = create_virtual_path(_.allocator, DATABASE_NAMESPACE, name)?;
        errdefer vpath.deinit();
        let empty = std.array_list.Managed(u8).init(_.allocator);
        errdefer empty.deinit();
        const mod = StoredModule{
            loader: .Sqlite,
            resolve_dir: null,
            text: StoredText{ OfBuild: empty },
        };
        _.insert_module(vpath.items, ModuleLoad{ Loaded: mod })?;
        _.insert_virtual(vpath.items, DATABASE_NAMESPACE, name)?;
        return vpath;
    }

    fn add_folder_of_database(*_, importer: []const u8, name: []const u8): (std.array_list.Managed(u8)?)! {
        const vm_idx = _.find_virtual_idx(importer);
        if (vm_idx == null) return null;
        const vm = _.virtual_modules.items[vm_idx.?].val;
        if (!std.mem.eql(u8, vm.namespace.items, DATABASE_NAMESPACE) || !std.mem.eql(u8, vm.path.items, name)) {
            return null;
        }
        let vpath = create_virtual_path(_.allocator, FOLDER_OF_DATABASE_NAMESPACE, name)?;
        errdefer vpath.deinit();
        let code = std.array_list.Managed(u8).init(_.allocator);
        errdefer code.deinit();
        code.appendSlice("module.exports = process.cwd();\n")?;
        const mod = StoredModule{
            loader: .Js,
            resolve_dir: null,
            text: StoredText{ OfPlugin: code },
        };
        _.insert_module(vpath.items, ModuleLoad{ Loaded: mod })?;
        _.insert_virtual(vpath.items, FOLDER_OF_DATABASE_NAMESPACE, name)?;
        return vpath;
    }

    fn add_entry_text(*_, text: EntryText, levels: usize?): std.array_list.Managed(u8)! {
        let place = std.array_list.Managed(u8).init(_.allocator);
        defer place.deinit();
        if (lv := levels) {
            let tmp: [48]u8 = undefined;
            const prefix = std.fmt.bufPrint(tmp[0..], "levels-{d}/", .{lv}) catch "";
            place.appendSlice(prefix)?;
        }
        place.appendSlice(text.name)?;
        let vpath = create_virtual_path(_.allocator, ENTRY_TEXT_NAMESPACE, place.items)?;
        errdefer vpath.deinit();
        let contents_copy = std.array_list.Managed(u8).init(_.allocator);
        errdefer contents_copy.deinit();
        contents_copy.appendSlice(text.contents)?;
        const mod = StoredModule{
            loader: text.loader,
            resolve_dir: null,
            text: StoredText{ OfBuild: contents_copy },
        };
        _.insert_module(vpath.items, ModuleLoad{ Loaded: mod })?;
        _.insert_virtual(vpath.items, ENTRY_TEXT_NAMESPACE, text.name)?;
        return vpath;
    }

    fn find_virtual_idx(path: []const u8): usize? {
        if (!is_host_path(path)) return null;
        let i: usize = 0;
        while (i < _.virtual_modules.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.virtual_modules.items[i].key.items, path)) return i;
        }
        return null;
    }

    fn name_of_entry_text(path: []const u8): ([]const u8)? {
        if (idx := _.find_virtual_idx(path)) {
            if (std.mem.eql(u8, _.virtual_modules.items[idx].val.namespace.items, ENTRY_TEXT_NAMESPACE)) {
                return _.virtual_modules.items[idx].val.path.items;
            }
        }
        return null;
    }

    fn find_module_idx(path: []const u8): usize? {
        let i: usize = 0;
        while (i < _.modules.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.modules.items[i].key.items, path)) return i;
        }
        return null;
    }

    fn was_read(path: []const u8): bool {
        return _.find_module_idx(path) != null;
    }

    fn loader_of_entry_text(path: []const u8): Loader? {
        const vm_idx = _.find_virtual_idx(path);
        if (vm_idx == null) return null;
        if (!std.mem.eql(u8, _.virtual_modules.items[vm_idx.?].val.namespace.items, ENTRY_TEXT_NAMESPACE)) return null;
        const m_idx = _.find_module_idx(path);
        if (m_idx == null) return null;
        return switch (_.modules.items[m_idx.?].load) {
            .Loaded m => m.loader,
            .DeferredResolved m => m.loader,
            else => null,
        };
    }

    fn resolve_dir(path: []const u8): ([]const u8)? {
        const m_idx = _.find_module_idx(path);
        if (m_idx == null) return null;
        switch (_.modules.items[m_idx.?].load) {
            .Loaded m => {
                if (rd := m.resolve_dir) return rd.items;
                return null;
            }
            .DeferredResolved m => {
                if (rd := m.resolve_dir) return rd.items;
                return null;
            }
            else => return null,
        }
    }

    fn module_name(path: []const u8): ModuleName {
        if (idx := _.find_virtual_idx(path)) {
            return ModuleName{
                namespace: _.virtual_modules.items[idx].val.namespace.items,
                path: _.virtual_modules.items[idx].val.path.items,
            };
        }
        return ModuleName{ namespace: FILE_NAMESPACE, path: path };
    }

    fn provider_path(path: []const u8): []const u8 {
        return _.module_name(path).path;
    }

    fn directory_of_virtual_module(path: []const u8, working_directory: []const u8): ([]const u8)? {
        const vm_idx = _.find_virtual_idx(path);
        if (vm_idx == null) return null;
        const vm = _.virtual_modules.items[vm_idx.?].val;
        if (std.mem.eql(u8, vm.namespace.items, ENTRY_TEXT_NAMESPACE)) {
            return working_directory;
        }
        return parent_directory(vm.path.items);
    }
}
