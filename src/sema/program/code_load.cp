// Source: bun-v1.5.0 src/sema/program/code_load.rs | Eco: standalone
//! Code loading context, entry point tracking, and per-file compilation tables.

pub type FileId = u32;
pub type Atom = u32;
pub type ExprId = u32;
pub type HostLoader = u16;
pub type HostModuleId = u32;

pub const DEFAULT_LOADER: HostLoader = 0;

pub enum CaseSensitivity: u8 { Sensitive, Insensitive }
pub enum CodeImportKind: u8 { EntryPoint, ImportStmt, RequireCall, DynamicImport }
pub enum SharedTypeSite: u8 { Call, Statement, CodeExport }
pub enum JsxMode: u8 { Preserve, Classic, Automatic }
pub enum DeclaredModuleType: u8 { Unspecified, CommonJs, Module }
pub enum ResolutionMode: u8 { Import, Require }
pub enum FileRole: u8 { Root, Imported, Library, Code }

pub struct NamingLoad {
    id: u32 = 0,
    can_be_left_out: bool = false,
    fn mayBeLeftOut(): bool { return _.can_be_left_out; }
    fn eql(other: NamingLoad): bool { return _.id == other.id && _.can_be_left_out == other.can_be_left_out; }
}

pub struct LoadKey { path: []const u8, loader: HostLoader = DEFAULT_LOADER }
pub struct CodeFile { path: []const u8, loader: HostLoader = DEFAULT_LOADER }

pub struct CodeTarget {
    key: LoadKey,
    host_module: HostModuleId? = null,
    required: ([]const u8)? = null,
    increases_depth: bool = false,
    has_loader_attribute: bool = false,
    is_linked_by_bundler: bool = false,
    is_loaded_with_importer: bool = false,
    shared_type: SharedTypeSite? = null,
    is_name_followed: bool = false,
    is_module_of_phase: bool = false,

    static fn ofPath(path: []const u8, loader: HostLoader): CodeTarget {
        return CodeTarget{ key: LoadKey{ path: path, loader: loader } };
    }
}

pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,
    static fn fromSlice(src: []const u8): ByteBuf {
        if (src.len == 0) return ByteBuf{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, src.len) catch @panic("OOM");
            @memcpy(mem, src);
            return ByteBuf{ ptr: mem.ptr, len_val: mem.len, cap_val: mem.len };
        }
    }
    static fn normalizePath(src: []const u8, cs: CaseSensitivity): ByteBuf {
        if (src.len == 0) return ByteBuf{};
        unsafe {
            let mem = std.heap.c_allocator.alloc(u8, src.len) catch @panic("OOM");
            let i: usize = 0;
            while (i < src.len) : (i += 1) {
                const b = src[i];
                mem[i] = if (cs == .Insensitive && b >= 'A' && b <= 'Z') b + 32 else b;
            }
            return ByteBuf{ ptr: mem.ptr, len_val: mem.len, cap_val: mem.len };
        }
    }
    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

fn bytesEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}

fn bytesLess(a: []const u8, b: []const u8): bool {
    const n = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { if (a[i] != b[i]) return a[i] < b[i]; }
    return a.len < b.len;
}

pub struct OwnedKey {
    path: ByteBuf,
    loader: HostLoader,
    fn matches(norm_path: []const u8, loader: HostLoader): bool {
        return _.loader == loader && bytesEql(_.path.slice(), norm_path);
    }
    ~init() { _.path.~init(); }
}

pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn grow(*_) {
        const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, item: T) {
        if (_.len_val == _.cap_val) _.grow();
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    fn removeAt(*_, idx: usize): T {
        const removed = unsafe { _.ptr.?[idx] };
        let i = idx;
        while (i + 1 < _.len_val) : (i += 1) unsafe { let p = _.ptr.?; p[i] = p[i + 1]; }
        _.len_val -= 1;
        return removed;
    }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct KeySet {
    items: List<OwnedKey> = List<OwnedKey>{},

    fn contains(norm_path: []const u8, loader: HostLoader): bool {
        if (p := _.items.ptr) {
            let i: usize = 0;
            while (i < _.items.len_val) : (i += 1) {
                if (unsafe { p[i].matches(norm_path, loader) }) return true;
            }
        }
        return false;
    }
    fn hasPath(norm_path: []const u8): bool {
        if (p := _.items.ptr) {
            let i: usize = 0;
            while (i < _.items.len_val) : (i += 1) {
                if (bytesEql(unsafe { p[i].path.slice() }, norm_path)) return true;
            }
        }
        return false;
    }
    fn insert(*_, norm_path: []const u8, loader: HostLoader): bool {
        if (_.contains(norm_path, loader)) return false;
        if (_.items.len_val == _.items.cap_val) _.items.grow();
        unsafe {
            let p = _.items.ptr.?;
            p[_.items.len_val] = OwnedKey{ path: ByteBuf.fromSlice(norm_path), loader: loader };
        }
        _.items.len_val += 1;
        return true;
    }
    fn remove(*_, norm_path: []const u8, loader: HostLoader): bool {
        if (_.items.ptr != null) {
            let i: usize = 0;
            while (i < _.items.len_val) : (i += 1) {
                if (unsafe { _.items.ptr.?[i].matches(norm_path, loader) }) {
                    unsafe {
                        let p = _.items.ptr.?;
                        p[i].~init();
                        if (i + 1 < _.items.len_val) p[i] = p[_.items.len_val - 1];
                    }
                    _.items.len_val -= 1;
                    return true;
                }
            }
        }
        return false;
    }
    ~init() {
        if (_.items.ptr != null) {
            let i: usize = 0;
            while (i < _.items.len_val) : (i += 1) unsafe { let p = _.items.ptr.?; p[i].~init(); }
        }
        _.items.~init();
    }
}

pub struct PathList {
    items: List<ByteBuf> = List<ByteBuf>{},

    fn contains(path: []const u8): bool {
        if (p := _.items.ptr) {
            let i: usize = 0;
            while (i < _.items.len_val) : (i += 1) {
                if (bytesEql(unsafe { p[i].slice() }, path)) return true;
            }
        }
        return false;
    }
    fn push(*_, path: []const u8) {
        if (_.items.len_val == _.items.cap_val) _.items.grow();
        unsafe { let p = _.items.ptr.?; p[_.items.len_val] = ByteBuf.fromSlice(path); }
        _.items.len_val += 1;
    }
    fn insertUnique(*_, path: []const u8): bool {
        if (_.contains(path)) return false;
        _.push(path);
        return true;
    }
    fn remove(*_, path: []const u8): bool {
        if (_.items.ptr != null) {
            let i: usize = 0;
            while (i < _.items.len_val) : (i += 1) {
                if (bytesEql(unsafe { _.items.ptr.?[i].slice() }, path)) {
                    unsafe {
                        let p = _.items.ptr.?;
                        p[i].~init();
                        if (i + 1 < _.items.len_val) p[i] = p[_.items.len_val - 1];
                    }
                    _.items.len_val -= 1;
                    return true;
                }
            }
        }
        return false;
    }
    fn clear(*_) {
        if (_.items.ptr != null) {
            let i: usize = 0;
            while (i < _.items.len_val) : (i += 1) unsafe { let p = _.items.ptr.?; p[i].~init(); }
        }
        _.items.len_val = 0;
    }
    ~init() {
        _.clear();
        _.items.~init();
    }
}

pub struct NamingEntry {
    key: OwnedKey,
    loads: List<NamingLoad?> = List<NamingLoad?>{},

    fn pushLoad(*_, load: NamingLoad?): bool {
        if (p := _.loads.ptr) {
            let i: usize = 0;
            while (i < _.loads.len_val) : (i += 1) {
                if (optNamingEql(unsafe { p[i] }, load)) return false;
            }
        }
        _.loads.push(load);
        return true;
    }
    fn retainNonGuesses(*_) {
        if (_.loads.ptr != null) {
            let write_idx: usize = 0;
            let i: usize = 0;
            while (i < _.loads.len_val) : (i += 1) {
                const cur = unsafe { _.loads.ptr.?[i] };
                let drop_it = false;
                if (ld := cur) drop_it = ld.mayBeLeftOut();
                if (!drop_it) {
                    unsafe { let p = _.loads.ptr.?; p[write_idx] = cur; }
                    write_idx += 1;
                }
            }
            _.loads.len_val = write_idx;
        }
    }
    ~init() { _.key.~init(); _.loads.~init(); }
}

fn optNamingEql(a: NamingLoad?, b: NamingLoad?): bool {
    if (av := a) {
        if (bv := b) return av.eql(bv);
        return false;
    }
    return b == null;
}

pub struct UnknownReqEntry {
    requirer: ByteBuf,
    files: List<CodeFile> = List<CodeFile>{},

    fn insertSorted(*_, file: CodeFile) {
        if (_.files.len_val == _.files.cap_val) _.files.grow();
        let place: usize = 0;
        if (_.files.ptr != null) {
            while (place < _.files.len_val && bytesLess(unsafe { _.files.ptr.?[place].path }, file.path)) : (place += 1) {}
            let i = _.files.len_val;
            while (i > place) : (i -= 1) unsafe { let p = _.files.ptr.?; p[i] = p[i - 1]; }
            unsafe { let p = _.files.ptr.?; p[place] = file; }
        }
        _.files.len_val += 1;
    }
    fn slice(): []const CodeFile { return _.files.slice(); }
    ~init() { _.requirer.~init(); _.files.~init(); }
}

pub type OptHostLoader = HostLoader?;
pub type OptPathSlice = ([]const u8)?;

pub struct CodeHostVTable {
    loader_of_fn: *const fn (*!?, []const u8, CodeImportKind) HostLoader,
    keep_path_fn: *const fn (*!?, []const u8) []const u8,
    case_sensitivity_fn: *const fn (*!?) CaseSensitivity,
    note_guesses_left_out_fn: *const fn (*!?, OptPathSlice) void,
    loader_of_module_form_fn: *const fn (*!?, []const u8) OptHostLoader,
    add_project_links_fn: *const fn (*!?) void,
}

pub struct CompileInputs {
    entry_points: []const []const u8 = [],
    entry_points_that_run_first: []const []const u8 = [],
    has_finder: bool = false,
}

pub struct CodeLoadContext {
    host_ctx: *!? = null, vt: CodeHostVTable, case_sensitivity: CaseSensitivity = .Sensitive,
    written_entry_points: List<CodeTarget> = List<CodeTarget>{}, keys_of_entry_points: KeySet = KeySet{},
    found_entry_points: List<CodeTarget> = List<CodeTarget>{}, keys_of_found_entry_points: KeySet = KeySet{},
    entry_points_left_out: KeySet = KeySet{}, guesses_order: PathList = PathList{}, guesses_set: PathList = PathList{},
    are_guesses_out: bool = false, entry_points_that_run_first: PathList = PathList{},
    files_with_module_form: PathList = PathList{}, has_module_forms: bool = false,
    naming: List<NamingEntry> = List<NamingEntry>{}, unknown_reqs: List<UnknownReqEntry> = List<UnknownReqEntry>{},

    static fn create(host_ctx: *!?, vt: CodeHostVTable, inputs: CompileInputs): CodeLoadContext {
        const cs = vt.case_sensitivity_fn(host_ctx);
        let ctx = CodeLoadContext{ host_ctx: host_ctx, vt: vt, case_sensitivity: cs };
        for (path of inputs.entry_points) {
            const kept = vt.keep_path_fn(host_ctx, path);
            const loader = vt.loader_of_fn(host_ctx, path, .EntryPoint);
            const target = CodeTarget.ofPath(kept, loader);
            ctx.written_entry_points.push(target);
            const norm = ByteBuf.normalizePath(target.key.path, cs);
            * = ctx.keys_of_entry_points.insert(norm.slice(), target.key.loader);
        }
        for (path of inputs.entry_points_that_run_first) {
            const norm = ByteBuf.normalizePath(path, cs);
            * = ctx.entry_points_that_run_first.insertUnique(norm.slice());
        }
        return ctx;
    }

    pub fn finish(move _) { _.vt.add_project_links_fn(_.host_ctx); }
    pub fn entryPointCount(): usize { return _.written_entry_points.len_val + _.found_entry_points.len_val; }

    pub fn entryPoints(): List<CodeTarget> {
        let out = List<CodeTarget>{};
        for (t of _.written_entry_points.slice()) out.push(t);
        for (t of _.found_entry_points.slice()) out.push(t);
        return out;
    }

    pub fn isEntryPoint(key: LoadKey): bool {
        const norm = ByteBuf.normalizePath(key.path, _.case_sensitivity);
        return _.keys_of_entry_points.contains(norm.slice(), key.loader) || _.keys_of_found_entry_points.contains(norm.slice(), key.loader);
    }
    pub fn isEntryPointByAnotherLoader(key: LoadKey): bool {
        if (key.loader == DEFAULT_LOADER) return false;
        const norm = ByteBuf.normalizePath(key.path, _.case_sensitivity);
        return _.keys_of_entry_points.hasPath(norm.slice()) || _.keys_of_found_entry_points.hasPath(norm.slice());
    }
    pub fn addEntryPoint(*_, path: []const u8): CodeTarget? {
        const target = CodeTarget.ofPath(_.vt.keep_path_fn(_.host_ctx, path), _.vt.loader_of_fn(_.host_ctx, path, .EntryPoint));
        if (_.isEntryPoint(target.key) || _.isLeftOut(target.key)) return null;
        const norm = ByteBuf.normalizePath(target.key.path, _.case_sensitivity);
        * = _.keys_of_found_entry_points.insert(norm.slice(), target.key.loader);
        _.found_entry_points.push(target);
        return target;
    }
    fn isLeftOut(key: LoadKey): bool {
        const norm = ByteBuf.normalizePath(key.path, _.case_sensitivity);
        return _.entry_points_left_out.contains(norm.slice(), key.loader);
    }
    pub fn holdBackGuess(*_, path: []const u8) {
        if (_.are_guesses_out) { _.leaveOutGuessThatNeverEntered(path); return; }
        const norm = ByteBuf.normalizePath(path, _.case_sensitivity);
        if (_.guesses_set.insertUnique(norm.slice())) _.guesses_order.push(path);
    }
    pub fn letNoGuessIn(*_, file_deciding_kind: OptPathSlice) {
        _.are_guesses_out = true;
        _.vt.note_guesses_left_out_fn(_.host_ctx, file_deciding_kind);
        if (_.naming.ptr != null) { let i: usize = 0; while (i < _.naming.len_val) : (i += 1) unsafe { let p = _.naming.ptr.?; p[i].retainNonGuesses(); } }
        const held = _.takeGuessesHeldBack();
        if (p := held.items.ptr) { let i: usize = 0; while (i < held.items.len_val) : (i += 1) _.leaveOutGuessThatNeverEntered(unsafe { p[i].slice() }); }
    }
    pub fn holdsBackGuesses(): bool { return _.guesses_set.items.len_val > 0; }

    pub fn takeGuessesHeldBack(*_): PathList {
        let out = PathList{};
        if (p := _.guesses_order.items.ptr) {
            let i: usize = 0;
            while (i < _.guesses_order.items.len_val) : (i += 1) {
                const raw = unsafe { p[i].slice() };
                const norm = ByteBuf.normalizePath(raw, _.case_sensitivity);
                if (_.guesses_set.remove(norm.slice())) out.push(raw);
            }
        }
        _.guesses_order.clear();
        _.guesses_set.clear();
        return out;
    }

    fn leaveOutGuessThatNeverEntered(*_, path: []const u8) {
        const loader = _.vt.loader_of_fn(_.host_ctx, path, .EntryPoint);
        const norm = ByteBuf.normalizePath(path, _.case_sensitivity);
        * = _.entry_points_left_out.insert(norm.slice(), loader);
    }

    pub fn bringBackEntryPoint(*_, path: []const u8): CodeTarget? {
        const loader = _.vt.loader_of_fn(_.host_ctx, path, .EntryPoint);
        const norm = ByteBuf.normalizePath(path, _.case_sensitivity);
        const was_held_back = _.guesses_set.remove(norm.slice());
        const was_left_out = _.entry_points_left_out.remove(norm.slice(), loader);
        if (was_held_back || was_left_out) return _.addEntryPoint(path);
        return null;
    }

    pub fn leaveOutFoundEntryPoints(*_, keys: []const LoadKey): bool {
        for (k of keys) {
            const norm = ByteBuf.normalizePath(k.path, _.case_sensitivity);
            * = _.entry_points_left_out.insert(norm.slice(), k.loader);
        }
        const prev_count = _.found_entry_points.len_val;
        let i: usize = 0;
        while (i < _.found_entry_points.len_val) {
            const item = unsafe { _.found_entry_points.ptr.?[i] };
            const norm = ByteBuf.normalizePath(item.key.path, _.case_sensitivity);
            if (_.entry_points_left_out.contains(norm.slice(), item.key.loader)) {
                * = _.found_entry_points.removeAt(i);
                * = _.keys_of_found_entry_points.remove(norm.slice(), item.key.loader);
            } else {
                i += 1;
            }
        }
        return _.found_entry_points.len_val != prev_count;
    }

    pub fn dropFoundEntryPoint(*_, path: []const u8): CodeTarget? {
        let i: usize = 0;
        while (i < _.found_entry_points.len_val) : (i += 1) {
            const item = unsafe { _.found_entry_points.ptr.?[i] };
            if (bytesEql(item.key.path, path)) {
                const dropped = _.found_entry_points.removeAt(i);
                const norm = ByteBuf.normalizePath(dropped.key.path, _.case_sensitivity);
                * = _.keys_of_found_entry_points.remove(norm.slice(), dropped.key.loader);
                return dropped;
            }
        }
        return null;
    }

    pub fn noteLoadThatNames(*_, path: []const u8, load: NamingLoad?): bool {
        if (ld := load) { if (ld.mayBeLeftOut() && _.are_guesses_out) return false; }
        const loader = _.vt.loader_of_fn(_.host_ctx, path, .EntryPoint);
        const norm = ByteBuf.normalizePath(path, _.case_sensitivity);
        if (_.naming.ptr != null) {
            let i: usize = 0;
            while (i < _.naming.len_val) : (i += 1) {
                if (unsafe { _.naming.ptr.?[i].key.matches(norm.slice(), loader) }) {
                    return unsafe { let p = _.naming.ptr.?; p[i].pushLoad(load) };
                }
            }
        }
        if (_.naming.len_val == _.naming.cap_val) _.naming.grow();
        unsafe {
            let p = _.naming.ptr.?;
            p[_.naming.len_val] = NamingEntry{ key: OwnedKey{ path: ByteBuf.fromSlice(norm.slice()), loader: loader } };
            const idx = _.naming.len_val;
            _.naming.len_val += 1;
            return p[idx].pushLoad(load);
        }
    }

    pub fn isMereGuess(key: LoadKey): bool {
        const norm = ByteBuf.normalizePath(key.path, _.case_sensitivity);
        if (_.keys_of_entry_points.contains(norm.slice(), key.loader)) return false;
        if (p := _.naming.ptr) {
            let i: usize = 0;
            while (i < _.naming.len_val) : (i += 1) {
                if (unsafe { p[i].key.matches(norm.slice(), key.loader) }) {
                    const count = unsafe { p[i].loads.len_val };
                    if (count == 0) return false;
                    let j: usize = 0;
                    while (j < count) : (j += 1) {
                        const ld = unsafe { p[i].loads.ptr.?[j] };
                        if (v := ld) { if (!v.mayBeLeftOut()) return false; } else return false;
                    }
                    return true;
                }
            }
        }
        return false;
    }

    pub fn loaderOfModuleForm(path: []const u8): HostLoader? {
        if (!_.has_module_forms) return null;
        const norm = ByteBuf.normalizePath(path, _.case_sensitivity);
        if (!_.files_with_module_form.contains(norm.slice())) return null;
        return _.vt.loader_of_module_form_fn(_.host_ctx, norm.slice());
    }

    pub fn addModuleForm(*_, path: []const u8): bool {
        const norm = ByteBuf.normalizePath(path, _.case_sensitivity);
        _.has_module_forms = true;
        return _.files_with_module_form.insertUnique(norm.slice());
    }

    pub fn noteFileRequiredByUnknownName(*_, requirer: []const u8, file: CodeFile) {
        if (_.unknown_reqs.ptr != null) {
            let i: usize = 0;
            while (i < _.unknown_reqs.len_val) : (i += 1) {
                if (bytesEql(unsafe { _.unknown_reqs.ptr.?[i].requirer.slice() }, requirer)) {
                    unsafe { let p = _.unknown_reqs.ptr.?; p[i].insertSorted(file); }
                    return;
                }
            }
        }
        if (_.unknown_reqs.len_val == _.unknown_reqs.cap_val) _.unknown_reqs.grow();
        unsafe {
            let p = _.unknown_reqs.ptr.?;
            p[_.unknown_reqs.len_val] = UnknownReqEntry{ requirer: ByteBuf.fromSlice(requirer) };
            const idx = _.unknown_reqs.len_val;
            _.unknown_reqs.len_val += 1;
            p[idx].insertSorted(file);
        }
    }

    pub fn filesRequiredByUnknownNamesIn(requirer: []const u8): []const CodeFile {
        let empty: [0]CodeFile = undefined;
        if (!_.has_module_forms) return empty[0..0];
        if (p := _.unknown_reqs.ptr) {
            let i: usize = 0;
            while (i < _.unknown_reqs.len_val) : (i += 1) {
                if (bytesEql(unsafe { p[i].requirer.slice() }, requirer)) return unsafe { p[i].slice() };
            }
        }
        return empty[0..0];
    }

    pub fn runsFirst(key: LoadKey): bool {
        const norm = ByteBuf.normalizePath(key.path, _.case_sensitivity);
        return _.entry_points_that_run_first.contains(norm.slice());
    }

    ~init() {
        _.written_entry_points.~init(); _.keys_of_entry_points.~init(); _.found_entry_points.~init();
        _.keys_of_found_entry_points.~init(); _.entry_points_left_out.~init(); _.guesses_order.~init();
        _.guesses_set.~init(); _.entry_points_that_run_first.~init(); _.files_with_module_form.~init();
        if (_.naming.ptr != null) { let i: usize = 0; while (i < _.naming.len_val) : (i += 1) unsafe { let p = _.naming.ptr.?; p[i].~init(); } }
        _.naming.~init();
        if (_.unknown_reqs.ptr != null) { let i: usize = 0; while (i < _.unknown_reqs.len_val) : (i += 1) unsafe { let p = _.unknown_reqs.ptr.?; p[i].~init(); } }
        _.unknown_reqs.~init();
    }
}

pub struct Analyzed { jsx_mode: JsxMode = .Preserve, declared_module_type: DeclaredModuleType = .Unspecified, type_where_imported: DeclaredModuleType = .Unspecified, runs_inside_require: bool = false, is_package_type_module: bool = false, is_aot_source: bool = false, import_meta_main: bool? = null }
pub struct CodeEntry { key: LoadKey, host_module: HostModuleId? = null, role: FileRole = .Code, package_depth: u32 = 0, file: FileId? = null }
pub struct TypesQuestion { from_path: []const u8, has_project: bool = false }
