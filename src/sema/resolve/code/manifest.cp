// Source: bun-v1.5.0 src/sema/resolve/code/manifest.rs | Eco: standalone
//! Package manifest (`package.json`) parsing, `exports` tree construction, caching, and side-effects queries.
pub const AOT_CONDITION: []const u8 = "bun-aot";
pub const MAX_EXPORTS_DEPTH: usize = 256;

pub enum DeclaredModuleType: u8 { Unknown, CommonJs, Esm, }

pub enum CodeImportKind: u8 { Import, Require, }

pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    static fn fromSlice(s: []const u8): ByteBuf {
        let b = ByteBuf{};
        b.appendSlice(s);
        return b;
    }

    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 16) 16 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }

    fn push(*_, b: u8) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = b; }
        _.len_val += 1;
    }

    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe { let p = _.ptr.?; @memcpy(p[_.len_val..(_.len_val + s.len)], s); }
        _.len_val += s.len;
    }

    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }

    fn isEmpty(): bool { return _.len_val == 0; }

    fn clear(*_) { _.len_val = 0; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub struct List<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }

    fn push(*_, val: T) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = val; }
        _.len_val += 1;
    }

    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }

    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }

    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }

    fn len(): usize { return _.len_val; }

    fn isEmpty(): bool { return _.len_val == 0; }

    fn clear(*_) { _.len_val = 0; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub struct RawBlock { ptr: [*]u8!, size: usize = 0, }

/// Owned bump arena holding parsed manifests, exports trees, and interned path slices.
pub struct ManifestArena {
    blocks: List<RawBlock> = List<RawBlock>{},

    fn allocBytes(*_, n: usize): []u8 {
        if (n == 0) { let empty: [0]u8 = undefined; return empty[0..0]; }
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, n) catch @panic("OOM");
            _.blocks.push(RawBlock{ ptr: mem.ptr, size: mem.len });
            return mem;
        }
    }

    fn keepSlice(*_, s: []const u8): []const u8 {
        if (s.len == 0) return "";
        const dst = _.allocBytes(s.len);
        unsafe { @memcpy(dst, s); }
        return dst;
    }

    fn allocEntries(*_, items: []const ExportsEntry): []const ExportsEntry {
        if (items.len == 0) { let empty: [0]ExportsEntry = undefined; return empty[0..0]; }
        unsafe {
            const byte_len = items.len * @sizeOf(ExportsEntry);
            const raw = std.heap.c_allocator.alignedAlloc(u8, @alignOf(ExportsEntry), byte_len) catch @panic("OOM");
            _.blocks.push(RawBlock{ ptr: raw.ptr, size: raw.len });
            let typed: [*]ExportsEntry! = @ptrCast(@alignCast(raw.ptr));
            let i: usize = 0;
            while (i < items.len) : (i += 1) { typed[i] = items[i]; }
            return typed[0..items.len];
        }
    }

    fn allocEntryPairs(*_, items: []const ExportsMapEntry): []const ExportsMapEntry {
        if (items.len == 0) { let empty: [0]ExportsMapEntry = undefined; return empty[0..0]; }
        unsafe {
            const byte_len = items.len * @sizeOf(ExportsMapEntry);
            const raw = std.heap.c_allocator.alignedAlloc(u8, @alignOf(ExportsMapEntry), byte_len) catch @panic("OOM");
            _.blocks.push(RawBlock{ ptr: raw.ptr, size: raw.len });
            let typed: [*]ExportsMapEntry! = @ptrCast(@alignCast(raw.ptr));
            let i: usize = 0;
            while (i < items.len) : (i += 1) { typed[i] = items[i]; }
            return typed[0..items.len];
        }
    }

    fn allocMap(*_, m: ExportsMap): *const ExportsMap! {
        unsafe {
            const raw = std.heap.c_allocator.alignedAlloc(u8, @alignOf(ExportsMap), @sizeOf(ExportsMap)) catch @panic("OOM");
            _.blocks.push(RawBlock{ ptr: raw.ptr, size: raw.len });
            const typed: *ExportsMap! = @ptrCast(@alignCast(raw.ptr));
            typed.* = m;
            return typed;
        }
    }

    fn allocManifest(*_, m: CodeManifest): *const CodeManifest! {
        unsafe {
            const raw = std.heap.c_allocator.alignedAlloc(u8, @alignOf(CodeManifest), @sizeOf(CodeManifest)) catch @panic("OOM");
            _.blocks.push(RawBlock{ ptr: raw.ptr, size: raw.len });
            const typed: *CodeManifest! = @ptrCast(@alignCast(raw.ptr));
            typed.* = m;
            return typed;
        }
    }

    fn allocSliceList(*_, items: []const []const u8): []const []const u8 {
        if (items.len == 0) { let empty: [0][]const u8 = undefined; return empty[0..0]; }
        unsafe {
            const byte_len = items.len * @sizeOf([]const u8);
            const raw = std.heap.c_allocator.alignedAlloc(u8, @alignOf([]const u8), byte_len) catch @panic("OOM");
            _.blocks.push(RawBlock{ ptr: raw.ptr, size: raw.len });
            let typed: [*][]const u8! = @ptrCast(@alignCast(raw.ptr));
            let i: usize = 0;
            while (i < items.len) : (i += 1) { typed[i] = items[i]; }
            return typed[0..items.len];
        }
    }
    ~init() {
        for (blk of _.blocks.slice()) {
            unsafe { std.heap.c_allocator.free(blk.ptr[0..blk.size]); }
        }
        _.blocks.~init();
    }
}

fn bytesEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}

fn bytesHasPrefix(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return bytesEql(s[0..prefix.len], prefix);
}

fn bytesHasSuffix(s: []const u8, suffix: []const u8): bool {
    if (s.len < suffix.len) return false;
    return bytesEql(s[(s.len - suffix.len)..s.len], suffix);
}

fn containsByte(s: []const u8, needle: u8): bool {
    for (b of s) { if (b == needle) return true; }
    return false;
}

fn indexOfByte(s: []const u8, needle: u8): usize? {
    let i: usize = 0;
    while (i < s.len) : (i += 1) { if (s[i] == needle) return i; }
    return null;
}

fn lastIndexOfByte(s: []const u8, needle: u8): usize? {
    let i = s.len;
    while (i > 0) { i -= 1; if (s[i] == needle) return i; }
    return null;
}

pub fn rootLength(path: []const u8): usize {
    if (path.len == 0) return 0;
    if (path[0] == '/') {
        if (path.len >= 3 && path[2] == ':' && ((path[1] >= 'A' && path[1] <= 'Z') || (path[1] >= 'a' && path[1] <= 'z'))) {
            if (path.len >= 4 && path[3] == '/') return 4;
            return 3;
        }
        return 1;
    }
    return 0;
}

pub fn withoutTrailingSlash(path: []const u8): []const u8 {
    const rlen = rootLength(path);
    let end = path.len;
    while (end > rlen && path[end - 1] == '/') { end -= 1; }
    return path[0..end];
}

pub fn parentDirectory(path: []const u8): []const u8 {
    const trimmed = withoutTrailingSlash(path);
    const rlen = rootLength(trimmed);
    if (trimmed.len <= rlen) return trimmed;
    if (slash := lastIndexOfByte(trimmed, '/')) {
        if (slash < rlen) return trimmed[0..rlen];
        if (slash == 0) return trimmed[0..1];
        return trimmed[0..slash];
    }
    return "";
}

pub fn basename(path: []const u8): []const u8 {
    const trimmed = withoutTrailingSlash(path);
    const rlen = rootLength(trimmed);
    if (trimmed.len <= rlen) return "";
    if (slash := lastIndexOfByte(trimmed, '/')) { return trimmed[(slash + 1)..trimmed.len]; }
    return trimmed;
}

pub fn inside(directory: []const u8, name: []const u8): ByteBuf {
    let out = ByteBuf.fromSlice(directory);
    if (out.len_val > 0) { const sl = out.slice(); if (sl[sl.len - 1] != '/') out.push('/'); }
    out.appendSlice(name);
    return out;
}

pub fn joinPath(base: []const u8, rel: []const u8): ByteBuf {
    let stripped = rel;
    if (bytesHasPrefix(stripped, "./")) { stripped = stripped[2..stripped.len]; }
    return inside(base, stripped);
}

pub fn isInNodeModules(path: []const u8): bool {
    let i: usize = 0;
    while (i < path.len) {
        while (i < path.len && path[i] == '/') i += 1;
        const start = i;
        while (i < path.len && path[i] != '/') i += 1;
        if (bytesEql(path[start..i], "node_modules")) return true;
    }
    return false;
}

pub fn normalizedForLookup(directory: []const u8): ByteBuf? {
    let needs_norm = false;
    let i: usize = 0;
    while (i < directory.len) : (i += 1) {
        if (directory[i] == '/' && i + 1 < directory.len && directory[i + 1] == '/') { needs_norm = true; break; }
        if (directory[i] == '.' && (i == 0 || directory[i - 1] == '/')) {
            if (i + 1 == directory.len || directory[i + 1] == '/') { needs_norm = true; break; }
            if (directory[i + 1] == '.' && (i + 2 == directory.len || directory[i + 2] == '/')) { needs_norm = true; break; }
        }
    }
    if (!needs_norm) return null;
    let parts = List<[]const u8>{};
    let pos: usize = 0;
    const is_abs = directory.len > 0 && directory[0] == '/';
    while (pos < directory.len) {
        while (pos < directory.len && directory[pos] == '/') pos += 1;
        const start = pos;
        while (pos < directory.len && directory[pos] != '/') pos += 1;
        const seg = directory[start..pos];
        if (seg.len == 0 || bytesEql(seg, ".")) continue;
        if (bytesEql(seg, "..")) {
            * = parts.pop();
        } else { parts.push(seg); }
    }
    let out = ByteBuf{};
    if (is_abs) out.push('/');
    let idx: usize = 0;
    for (seg of parts.slice()) { if (idx > 0) out.push('/'); out.appendSlice(seg); idx += 1; }
    return out;
}

/// Compare two pattern keys by Node.js package exports specificity (more specific comes first).
pub fn globLengthCompare(a: []const u8, b: []const u8): i32 {
    const a_star = indexOfByte(a, '*');
    const b_star = indexOfByte(b, '*');
    const a_base: usize = a_star ?? a.len;
    const b_base: usize = b_star ?? b.len;
    if (a_base != b_base) { return if (a_base > b_base) -1 else 1; }
    if (a.len != b.len) { return if (a.len > b.len) -1 else 1; }
    return 0;
}

pub struct AncestorIter {
    current: ([]const u8)? = null,
    static fn init(directory: []const u8): AncestorIter {
        if (directory.len == 0) return AncestorIter{ current: null };
        return AncestorIter{ current: withoutTrailingSlash(directory) };
    }

    fn next(*_): ([]const u8)? {
        if (cur := _.current) {
            const rlen = rootLength(cur);
            if (cur.len <= rlen) {
                _.current = null;
            } else {
                const parent = parentDirectory(cur);
                if (parent.len == cur.len) {
                    _.current = null;
                } else { _.current = parent; }
            }
            return cur;
        }
        return null;
    }
}

pub struct ExportsMapEntry { key: []const u8 = "", value: ExportsEntry = ExportsEntry.Invalid, }

pub struct ExportsMap { entries: []const ExportsMapEntry = [], expansion_keys: []const ExportsMapEntry = [], }

pub union(enum) ExportsEntry {
    Invalid,
    Null,
    Target: []const u8,
    Array: []const ExportsEntry,
    Map: *const ExportsMap!,

    fn targets(): List<[]const u8> {
        let out = List<[]const u8>{};
        let pending = List<ExportsEntry>{};
        pending.push(_);
        while (entry := pending.pop()) {
            switch (entry) {
                .Invalid => {}
                .Null => {}
                .Target t => out.push(t),
                .Array items => {
                    let i = items.len;
                    while (i > 0) { i -= 1; pending.push(items[i]); }
                }
                .Map map_ptr => {
                    const ents = unsafe { map_ptr.entries };
                    let i = ents.len;
                    while (i > 0) { i -= 1; pending.push(ents[i].value); }
                }
            }
        }
        return out;
    }
}

pub struct ListedSideEffects { directory: []const u8 = "", entries: []const []const u8 = [], }

pub union(enum) DeclaredSideEffects {
    Unspecified,
    None,
    Listed: ListedSideEffects,

    fn isUnspecified(): bool {
        return switch (_) { .Unspecified => true, else => false, };
    }

    fn isListed(): bool {
        return switch (_) { .Listed => true, else => false, };
    }
}

pub struct EnclosingPackage { directory: []const u8 = "", name: []const u8 = "", version: []const u8 = "", }

pub struct CodeManifest {
    directory: []const u8 = "",
    name: []const u8 = "",
    version: []const u8 = "",
    module_type: DeclaredModuleType = .Unknown,
    exports: ExportsEntry? = null,
    names_aot_condition: bool = false,
    module_field: []const u8 = "",
    side_effects: DeclaredSideEffects = DeclaredSideEffects.Unspecified,

    fn package(): EnclosingPackage? {
        if (_.name.len == 0 || _.version.len == 0) return null;
        return EnclosingPackage{ directory: _.directory, name: _.name, version: _.version, };
    }
}

pub struct FileSearch {
    directory: []const u8 = "",
    specifier: []const u8 = "",
    kind: CodeImportKind = .Import,
    prefers_module_field: bool = false,
}

pub struct FoundCodeFile {
    path: []const u8 = "",
    required: ([]const u8)? = null,
    links_followed: bool = false,
    has_side_effects: bool = false,
}

pub union(enum) FoundCode { File: FoundCodeFile, NotFound, }

/// Lightweight JSON AST for standalone `package.json` parsing.
pub struct JsonProp { key: []const u8 = "", value: *const JsonNode!, }

pub union(enum) JsonNode {
    Null,
    Bool: bool,
    Number: f64,
    String: []const u8,
    Array: []const JsonNode,
    Object: []const JsonProp,

    fn asStr(): ([]const u8)? {
        return switch (_) { .String s => s, else => null, };
    }

    fn isObject(): bool {
        return switch (_) { .Object => true, else => false, };
    }
}

pub fn getFirstJsonProp(node: JsonNode, key: []const u8): JsonNode? {
    switch (node) {
        .Object props => {
            for (prop of props) {
                if (bytesEql(prop.key, key)) {
                    return unsafe { prop.value.* };
                }
            }
            return null;
        }
        else => return null,
    }
}

pub fn nonEmptyStringProperty(node: JsonNode, key: []const u8): ([]const u8)? {
    if (prop := getFirstJsonProp(node, key)) {
        if (text := prop.asStr()) { if (text.len > 0) return text; }
    }
    return null;
}

pub fn buildExportsEntry(ar: *ManifestArena, node: JsonNode): ExportsEntry { return buildEntry(ar, node, 0); }

fn buildEntry(ar: *ManifestArena, node: JsonNode, depth: usize): ExportsEntry {
    if (depth >= MAX_EXPORTS_DEPTH) return ExportsEntry.Invalid;
    return switch (node) {
        .Null => ExportsEntry.Null,
        .Bool => ExportsEntry.Invalid,
        .Number => ExportsEntry.Invalid,
        .String target => ExportsEntry{ Target: ar.keepSlice(target) },
        .Array items => {
            let built = List<ExportsEntry>{};
            for (item of items) { built.push(buildEntry(ar, item, depth + 1)); }
            ExportsEntry{ Array: ar.allocEntries(built.slice()) }
        }
        .Object properties => buildMap(ar, properties, depth),
    };
}

fn sortExpansionKeys(keys: []ExportsMapEntry) {
    // Insertion sort preserves relative order for equal specificity (stable, matches index_sort).
    let i: usize = 1;
    while (i < keys.len) : (i += 1) {
        const cur = keys[i];
        let j = i;
        while (j > 0 && globLengthCompare(keys[j - 1].key, cur.key) > 0) { keys[j] = keys[j - 1]; j -= 1; }
        keys[j] = cur;
    }
}

fn buildMap(ar: *ManifestArena, properties: []const JsonProp, depth: usize): ExportsEntry {
    if (properties.len > 1) {
        const first_is_subpath = bytesHasPrefix(properties[0].key, ".");
        let i: usize = 1;
        while (i < properties.len) : (i += 1) {
            if (bytesHasPrefix(properties[i].key, ".") != first_is_subpath) { return ExportsEntry.Invalid; }
        }
    }
    let built_entries = List<ExportsMapEntry>{};
    for (prop of properties) {
        const val = unsafe { prop.value.* };
        built_entries.push(ExportsMapEntry{ key: ar.keepSlice(prop.key), value: buildEntry(ar, val, depth + 1), });
    }
    const entries = ar.allocEntryPairs(built_entries.slice());
    let expansion_keys = List<ExportsMapEntry>{};
    for (entry of entries) {
        if (bytesHasSuffix(entry.key, "/") || containsByte(entry.key, '*')) { expansion_keys.push(entry); }
    }
    sortExpansionKeys(expansion_keys.sliceMut());
    const map_ptr = ar.allocMap(ExportsMap{ entries: entries, expansion_keys: ar.allocEntryPairs(expansion_keys.slice()), });
    return ExportsEntry{ Map: map_ptr };
}

fn readSubpathTable(ar: *ManifestArena, node: JsonNode, key: []const u8): ExportsEntry? {
    const table_opt = getFirstJsonProp(node, key);
    if (table_opt == null) return null;
    const root = buildExportsEntry(ar, table_opt.?);
    switch (root) { .Null => return null, else => return root, }
}

pub fn readManifest(ar: *ManifestArena, directory: []const u8, node: JsonNode): CodeManifest? {
    if (!node.isObject()) return null;
    let module_type = DeclaredModuleType.Unknown;
    if (type_str := nonEmptyStringProperty(node, "type")) {
        if (bytesEql(type_str, "commonjs")) {
            module_type = .CommonJs;
        } else if (bytesEql(type_str, "module")) { module_type = .Esm; }
    }
    const exports_table = readSubpathTable(ar, node, "exports");
    const imports_table = readSubpathTable(ar, node, "imports");
    const name_str = nonEmptyStringProperty(node, "name") ?? "";
    const version_str = nonEmptyStringProperty(node, "version") ?? "";
    const module_str = nonEmptyStringProperty(node, "module") ?? "";
    let has_aot = false;
    if (ex := exports_table) { if (namesCondition(ex, AOT_CONDITION, 0)) has_aot = true; }
    if (!has_aot) {
        if (im := imports_table) { if (namesCondition(im, AOT_CONDITION, 0)) has_aot = true; }
    }
    return CodeManifest{
        directory: directory,
        name: ar.keepSlice(name_str),
        version: ar.keepSlice(version_str),
        module_type: module_type,
        exports: exports_table,
        names_aot_condition: has_aot,
        module_field: ar.keepSlice(module_str),
        side_effects: readSideEffects(ar, directory, node),
    };
}

fn namesCondition(entry: ExportsEntry, condition: []const u8, depth: usize): bool {
    if (depth >= MAX_EXPORTS_DEPTH) return false;
    return switch (entry) {
        .Invalid => false,
        .Null => false,
        .Target => false,
        .Array items => {
            for (item of items) { if (namesCondition(item, condition, depth + 1)) return true; }
            return false;
        }
        .Map map_ptr => {
            const ents = unsafe { map_ptr.entries };
            for (ent of ents) {
                if (bytesEql(ent.key, condition) || namesCondition(ent.value, condition, depth + 1)) { return true; }
            }
            return false;
        }
    };
}

fn readSideEffects(ar: *ManifestArena, directory: []const u8, node: JsonNode): DeclaredSideEffects {
    const field = getFirstJsonProp(node, "sideEffects");
    if (field == null) return DeclaredSideEffects.Unspecified;
    switch (field.?) {
        .Bool b => return if (!b) DeclaredSideEffects.None else DeclaredSideEffects.Unspecified,
        .Array items => {
            let entries = List<[]const u8>{};
            for (item of items) {
                if (s := item.asStr()) { entries.push(ar.keepSlice(s)); }
            }
            if (entries.isEmpty()) return DeclaredSideEffects.None;
            return DeclaredSideEffects{
                Listed: ListedSideEffects{ directory: directory, entries: ar.allocSliceList(entries.slice()), },
            };
        }
        else => return DeclaredSideEffects.Unspecified,
    }
}
pub type OptManifestPtr = (*const CodeManifest!)?;
pub type OptBytes = ([]const u8)?;

pub struct ManifestCacheEntry { directory: []const u8 = "", manifest: OptManifestPtr = null, }

pub struct AotDirCacheEntry { directory: []const u8 = "", aot_dir: OptBytes = null, }
pub const IsDirFn = *const fn (*const void!, []const u8) bool;
pub const IsFileFn = *const fn (*const void!, []const u8) bool;
pub const ReadTextFn = *const fn (*const void!, []const u8) OptBytes;
pub const NamesFileSideEffectFn = *const fn (*const void!, []const u8, []const u8, []const u8) bool;
pub const IsFoundWithSideEffectsFn = *const fn (*const void!, []const u8) bool;
pub const FindCodeFileFn = *const fn (*const void!, FileSearch) FoundCode;
pub const ModulePathFn = *const fn (*const void!, []const u8) []const u8;

pub struct ManifestHostView {
    ctx: *const void!,
    is_dir_fn: IsDirFn,
    is_file_fn: IsFileFn,
    read_text_fn: ReadTextFn,
    names_side_effect_fn: NamesFileSideEffectFn,
    is_found_side_effects_fn: IsFoundWithSideEffectsFn,
    find_code_file_fn: FindCodeFileFn,
    module_path_fn: ModulePathFn,
}

pub struct ManifestResolver {
    ar: ManifestArena = ManifestArena{},
    host: ManifestHostView,
    prefers_module_field: bool = false,
    manifests: List<ManifestCacheEntry> = List<ManifestCacheEntry>{},
    named_manifests: List<ManifestCacheEntry> = List<ManifestCacheEntry>{},
    aot_package_directories: List<AotDirCacheEntry> = List<AotDirCacheEntry>{},
    ~init() { _.manifests.~init(); _.named_manifests.~init(); _.aot_package_directories.~init(); _.ar.~init(); }

    fn lookupManifestCache(directory: []const u8): ((*const CodeManifest!)?)? {
        for (ent of _.manifests.slice()) { if (bytesEql(ent.directory, directory)) return ent.manifest; }
        return null;
    }

    fn lookupNamedCache(directory: []const u8): ((*const CodeManifest!)?)? {
        for (ent of _.named_manifests.slice()) { if (bytesEql(ent.directory, directory)) return ent.manifest; }
        return null;
    }

    fn lookupAotCache(directory: []const u8): (([]const u8)?)? {
        for (ent of _.aot_package_directories.slice()) { if (bytesEql(ent.directory, directory)) return ent.aot_dir; }
        return null;
    }

    fn codeManifest(*_, directory: []const u8): (*const CodeManifest!)? {
        const clean = withoutTrailingSlash(directory);
        if (known := _.lookupManifestCache(clean)) return known;
        if (norm := normalizedForLookup(clean)) { return _.codeManifest(norm.slice()); }
        const kept_dir = _.ar.keepSlice(clean);
        const parsed = _.readCodeManifest(kept_dir);
        _.manifests.push(ManifestCacheEntry{ directory: kept_dir, manifest: parsed });
        return parsed;
    }

    fn nearestCodeManifest(*_, directory: []const u8): (*const CodeManifest!)? {
        let it = AncestorIter.init(directory);
        while (ancestor := it.next()) { if (m := _.codeManifest(ancestor)) return m; }
        return null;
    }

    fn nearestNamedManifest(*_, directory: []const u8): (*const CodeManifest!)? {
        if (known := _.lookupNamedCache(directory)) return known;
        let nearest: OptManifestPtr = null;
        let it = AncestorIter.init(directory);
        while (ancestor := it.next()) {
            if (m := _.codeManifest(ancestor)) {
                const name_len = unsafe { m.name.len };
                if (name_len > 0) { nearest = m; break; }
            }
        }
        _.named_manifests.push(ManifestCacheEntry{ directory: _.ar.keepSlice(directory), manifest: nearest });
        return nearest;
    }

    fn moduleTypeManifest(*_, directory: []const u8): (*const CodeManifest!)? {
        const clean = withoutTrailingSlash(directory);
        if (clean.len == rootLength(clean) || !_.host.is_dir_fn(_.host.ctx, clean)) { return null; }
        if (m := _.codeManifest(clean)) return m;
        let it = AncestorIter.init(clean);
        * = it.next();
        while (ancestor := it.next()) {
            if (m := _.codeManifest(ancestor)) {
                const name_len = unsafe { m.name.len };
                if (name_len > 0) return m;
            }
        }
        return null;
    }

    fn enclosingPackage(*_, path: []const u8): EnclosingPackage? {
        if (!bytesHasPrefix(path, "/")) return null;
        let it = AncestorIter.init(parentDirectory(path));
        while (ancestor := it.next()) {
            if (m := _.codeManifest(ancestor)) {
                const pkg = unsafe { m.package() };
                if (p := pkg) return p;
            }
        }
        return null;
    }

    fn isInAotPackage(*_, path: []const u8): bool { return _.aotPackageDirectory(path) != null; }

    fn aotPackageDirectory(*_, path: []const u8): ([]const u8)? {
        if (!bytesHasPrefix(path, "/")) return null;
        const directory = parentDirectory(path);
        if (known := _.lookupAotCache(directory)) return known;
        const found = _.findAotPackageDirectory(directory);
        _.aot_package_directories.push(AotDirCacheEntry{ directory: _.ar.keepSlice(directory), aot_dir: found, });
        return found;
    }

    fn findAotPackageDirectory(*_, directory: []const u8): ([]const u8)? {
        let it = AncestorIter.init(directory);
        while (ancestor := it.next()) {
            if (bytesEql(basename(ancestor), "node_modules")) break;
            if (m := _.codeManifest(ancestor)) {
                const has_exp = unsafe { m.exports != null };
                const has_aot = unsafe { m.names_aot_condition };
                if (has_exp || has_aot) {
                    if (has_aot) return unsafe { m.directory };
                    return null;
                }
            }
        }
        return null;
    }

    fn isSamePackage(*_, importer: []const u8, path: []const u8): bool {
        if (!bytesHasPrefix(importer, "/")) return false;
        const manifest = _.nearestCodeManifest(parentDirectory(importer));
        if (manifest == null) return false;
        const m_ptr = manifest.?;
        const m_dir = unsafe { m_ptr.directory };
        if (!bytesHasPrefix(path, m_dir)) return false;
        const rel = path[m_dir.len..path.len];
        if (!bytesHasPrefix(rel, "/") || isInNodeModules(rel)) return false;
        if (other := _.nearestCodeManifest(parentDirectory(path))) { return m_ptr == other; }
        return false;
    }

    fn declaredSideEffects(*_, path: []const u8): DeclaredSideEffects {
        if (!bytesHasPrefix(path, "/")) return DeclaredSideEffects.Unspecified;
        const directory = parentDirectory(path);
        let declared = DeclaredSideEffects.Unspecified;
        if (m := _.nearestNamedManifest(directory)) {
            declared = unsafe { m.side_effects };
        }
        if (declared.isUnspecified()) return declared;
        // Check installed package root below node_modules
        let installed_package: OptBytes = null;
        if (isInNodeModules(path)) {
            let it = AncestorIter.init(directory);
            while (ancestor := it.next()) {
                if (bytesEql(basename(ancestor), "node_modules")) break;
                if (!bytesHasPrefix(basename(ancestor), "@")) { installed_package = ancestor; }
            }
        }
        if (pkg_dir := installed_package) {
            if (own_m := _.codeManifest(pkg_dir)) {
                const own_name_len = unsafe { own_m.name.len };
                const own_se = unsafe { own_m.side_effects };
                if (own_name_len > 0 && own_se.isUnspecified()) { return DeclaredSideEffects.Unspecified; }
            }
        }
        // Check if any manifest below node_modules lists main beside module
        let it1 = AncestorIter.init(directory);
        while (ancestor := it1.next()) {
            if (bytesEql(basename(ancestor), "node_modules")) break;
            if (m := _.codeManifest(ancestor)) {
                const main_path = _.findMainBesideModule(m, path);
                if (mp := main_path) {
                    const se = unsafe { m.side_effects };
                    if (_.listsFile(se, mp.slice())) { return DeclaredSideEffects.Unspecified; }
                }
            }
        }
        // Find first manifest below node_modules whose sideEffects list matches path
        let it2 = AncestorIter.init(directory);
        while (ancestor := it2.next()) {
            if (bytesEql(basename(ancestor), "node_modules")) break;
            if (m := _.codeManifest(ancestor)) {
                const se = unsafe { m.side_effects };
                if (_.listsFile(se, path)) return se;
            }
        }
        return declared;
    }

    fn isFreeOfSideEffects(*_, path: []const u8): bool {
        const declared = _.declaredSideEffects(path);
        return !declared.isUnspecified()
            && !_.listsFile(declared, path)
            && !_.host.is_found_side_effects_fn(_.host.ctx, path);
    }

    fn listsFile(declared: DeclaredSideEffects, file: []const u8): bool {
        switch (declared) {
            .Listed info => {
                for (entry of info.entries) {
                    if (_.host.names_side_effect_fn(_.host.ctx, info.directory, entry, file)) { return true; }
                }
                return false;
            }
            .Unspecified => return false,
            .None => return false,
        }
    }

    /// The file that "main" names in `manifest`, if an import of its directory takes `module` for "module".
    fn findMainBesideModule(manifest: *const CodeManifest!, module_path_arg: []const u8): ByteBuf? {
        const se = unsafe { manifest.side_effects };
        const mod_field = unsafe { manifest.module_field };
        const m_dir = unsafe { manifest.directory };
        if (!se.isListed() || mod_field.len == 0) return null;
        let named = joinPath(m_dir, mod_field);
        if (!bytesHasPrefix(module_path_arg, named.slice())) return null;
        const search = FileSearch{ directory: m_dir, specifier: ".", kind: .Import, prefers_module_field: _.prefers_module_field, };
        const found = _.host.find_code_file_fn(_.host.ctx, search);
        switch (found) {
            .File f => {
                const req = f.required;
                if (req == null) return null;
                const resolved_path = if (f.links_followed) f.path else _.host.module_path_fn(_.host.ctx, f.path);
                if (!bytesEql(resolved_path, module_path_arg)) return null;
                const req_path = if (f.links_followed) req.? else _.host.module_path_fn(_.host.ctx, req.?);
                return ByteBuf.fromSlice(req_path);
            }
            .NotFound => return null,
        }
    }

    fn readCodeManifest(*_, directory: []const u8): (*const CodeManifest!)? {
        let path_buf = inside(directory, "package.json");
        const path = path_buf.slice();
        if (!_.host.is_file_fn(_.host.ctx, path)) return null;
        const text = _.host.read_text_fn(_.host.ctx, path);
        if (text == null) return null;
        let parser = JsonParser.init(*_.ar, text.?);
        const parsed = parser.parseValue(0);
        if (parsed == null) return null;
        parser.skipWs();
        if (parser.pos != parser.src.len) return null;
        if (manifest := readManifest(*_.ar, directory, parsed.?)) { return _.ar.allocManifest(manifest); }
        return null;
    }
}

/// Minimal RFC 8259 JSON parser backed by `ManifestArena` for standalone manifest parsing.
pub struct JsonParser {
    ar: *ManifestArena!,
    src: []const u8 = "",
    pos: usize = 0,
    static fn init(ar: *ManifestArena, src: []const u8): JsonParser {
        return JsonParser{ ar: unsafe { &ar.* }, src: src, pos: 0 };
    }

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                _.pos += 1;
            } else { break; }
        }
    }

    fn parseValue(*_, depth: usize): JsonNode? {
        if (depth > MAX_EXPORTS_DEPTH + 16) return null;
        _.skipWs();
        if (_.pos >= _.src.len) return null;
        const c = _.src[_.pos];
        if (c == '"') {
            if (s := _.parseString()) return JsonNode{ String: s };
            return null;
        }
        if (c == '{') return _.parseObject(depth + 1);
        if (c == '[') return _.parseArray(depth + 1);
        if (c == 't' && bytesHasPrefix(_.src[_.pos.._.src.len], "true")) {
            _.pos += 4;
            return JsonNode{ Bool: true };
        }
        if (c == 'f' && bytesHasPrefix(_.src[_.pos.._.src.len], "false")) {
            _.pos += 5;
            return JsonNode{ Bool: false };
        }
        if (c == 'n' && bytesHasPrefix(_.src[_.pos.._.src.len], "null")) { _.pos += 4; return JsonNode.Null; }
        if (c == '-' || (c >= '0' && c <= '9')) { return _.parseNumber(); }
        return null;
    }

    fn parseString(*_): ([]const u8)? {
        if (_.pos >= _.src.len || _.src[_.pos] != '"') return null;
        _.pos += 1;
        const start = _.pos;
        let has_escape = false;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '"') {
                const raw = _.src[start.._.pos];
                _.pos += 1;
                if (!has_escape) return raw;
                let buf = ByteBuf{};
                let i: usize = 0;
                while (i < raw.len) : (i += 1) {
                    if (raw[i] == '\\' && i + 1 < raw.len) {
                        i += 1;
                        const esc = raw[i];
                        if (esc == 'n') buf.push('\n');
                        else if (esc == 'r') buf.push('\r');
                        else if (esc == 't') buf.push('\t');
                        else buf.push(esc);
                    } else { buf.push(raw[i]); }
                }
                return unsafe { _.ar.keepSlice(buf.slice()) };
            }
            if (c == '\\') { has_escape = true; _.pos += 2; continue; }
            _.pos += 1;
        }
        return null;
    }

    fn parseNumber(*_): JsonNode? {
        const start = _.pos;
        if (_.pos < _.src.len && _.src[_.pos] == '-') _.pos += 1;
        if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') return null;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') _.pos += 1;
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            _.pos += 1;
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') _.pos += 1;
        }
        if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
            _.pos += 1;
            if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) _.pos += 1;
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') _.pos += 1;
        }
        if (_.pos == start) return null;
        return JsonNode{ Number: 0.0 };
    }

    fn allocNode(*_, n: JsonNode): *const JsonNode! {
        unsafe {
            const raw = std.heap.c_allocator.alignedAlloc(u8, @alignOf(JsonNode), @sizeOf(JsonNode)) catch @panic("OOM");
            _.ar.blocks.push(RawBlock{ ptr: raw.ptr, size: raw.len });
            const typed: *JsonNode! = @ptrCast(@alignCast(raw.ptr));
            typed.* = n;
            return typed;
        }
    }

    fn allocNodes(*_, items: []const JsonNode): []const JsonNode {
        if (items.len == 0) { let empty: [0]JsonNode = undefined; return empty[0..0]; }
        unsafe {
            const byte_len = items.len * @sizeOf(JsonNode);
            const raw = std.heap.c_allocator.alignedAlloc(u8, @alignOf(JsonNode), byte_len) catch @panic("OOM");
            _.ar.blocks.push(RawBlock{ ptr: raw.ptr, size: raw.len });
            let typed: [*]JsonNode! = @ptrCast(@alignCast(raw.ptr));
            let i: usize = 0;
            while (i < items.len) : (i += 1) typed[i] = items[i];
            return typed[0..items.len];
        }
    }

    fn allocProps(*_, items: []const JsonProp): []const JsonProp {
        if (items.len == 0) { let empty: [0]JsonProp = undefined; return empty[0..0]; }
        unsafe {
            const byte_len = items.len * @sizeOf(JsonProp);
            const raw = std.heap.c_allocator.alignedAlloc(u8, @alignOf(JsonProp), byte_len) catch @panic("OOM");
            _.ar.blocks.push(RawBlock{ ptr: raw.ptr, size: raw.len });
            let typed: [*]JsonProp! = @ptrCast(@alignCast(raw.ptr));
            let i: usize = 0;
            while (i < items.len) : (i += 1) typed[i] = items[i];
            return typed[0..items.len];
        }
    }

    fn parseArray(*_, depth: usize): JsonNode? {
        _.pos += 1;
        let items = List<JsonNode>{};
        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == ']') {
            _.pos += 1;
            return JsonNode{ Array: _.allocNodes(items.slice()) };
        }
        while (_.pos < _.src.len) {
            const elem = _.parseValue(depth);
            if (elem == null) return null;
            items.push(elem.?);
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ',') { _.pos += 1; continue; }
            if (_.pos < _.src.len && _.src[_.pos] == ']') {
                _.pos += 1;
                return JsonNode{ Array: _.allocNodes(items.slice()) };
            }
            return null;
        }
        return null;
    }

    fn parseObject(*_, depth: usize): JsonNode? {
        _.pos += 1;
        let props = List<JsonProp>{};
        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == '}') {
            _.pos += 1;
            return JsonNode{ Object: _.allocProps(props.slice()) };
        }
        while (_.pos < _.src.len) {
            _.skipWs();
            const key = _.parseString();
            if (key == null) return null;
            _.skipWs();
            if (_.pos >= _.src.len || _.src[_.pos] != ':') return null;
            _.pos += 1;
            const val = _.parseValue(depth);
            if (val == null) return null;
            props.push(JsonProp{ key: key.?, value: _.allocNode(val.?) });
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ',') { _.pos += 1; continue; }
            if (_.pos < _.src.len && _.src[_.pos] == '}') {
                _.pos += 1;
                return JsonNode{ Object: _.allocProps(props.slice()) };
            }
            return null;
        }
        return null;
    }
}

/// Render an `ExportsEntry` into canonical debug representation (used by manifest tests).
pub fn renderExportsEntry(entry: ExportsEntry, out: *ByteBuf) {
    switch (entry) {
        .Invalid => out.appendSlice("invalid"),
        .Null => out.appendSlice("null"),
        .Target t => out.appendSlice(t),
        .Array items => {
            out.push('[');
            let i: usize = 0;
            for (item of items) { if (i > 0) out.appendSlice(", "); renderExportsEntry(item, out); i += 1; }
            out.push(']');
        }
        .Map map_ptr => {
            out.push('{');
            const ents = unsafe { map_ptr.entries };
            renderExportsEntries(ents, out);
            out.push('}');
        }
    }
}

pub fn renderExportsEntries(entries: []const ExportsMapEntry, out: *ByteBuf) {
    let i: usize = 0;
    for (ent of entries) {
        if (i > 0) out.appendSlice(", ");
        out.appendSlice(ent.key);
        out.appendSlice(": ");
        renderExportsEntry(ent.value, out);
        i += 1;
    }
}

pub fn firstChildEntry(entry: ExportsEntry): ExportsEntry? {
    return switch (entry) {
        .Array items => if (items.len > 0) items[0] else null,
        .Map map_ptr => {
            const ents = unsafe { map_ptr.entries };
            if (ents.len > 0) ents[0].value else null
        },
        .Invalid => null,
        .Null => null,
        .Target => null,
    };
}

pub struct InnermostResult { depth: usize = 0, entry: ExportsEntry = ExportsEntry.Invalid, }

pub fn innermostEntry(start: ExportsEntry): InnermostResult {
    let cur = start;
    let depth: usize = 0;
    while (child_entry := firstChildEntry(cur)) { cur = child_entry; depth += 1; }
    return InnermostResult{ depth: depth, entry: cur };
}

pub struct MemoryFileEntry { path: []const u8 = "", content: []const u8 = "", }

/// In-memory test host mirroring `MemoryHost` in `manifest.rs` tests.
pub struct MemoryManifestHost {
    files: List<MemoryFileEntry> = List<MemoryFileEntry>{},
    read_count: usize = 0,
    ~init() { _.files.~init(); }

    fn addFile(*_, path: []const u8, content: []const u8) {
        _.files.push(MemoryFileEntry{ path: path, content: content });
    }

    fn hasFile(path: []const u8): bool {
        for (f of _.files.slice()) { if (bytesEql(f.path, path)) return true; }
        return false;
    }

    fn hasDir(dir: []const u8): bool {
        const clean = withoutTrailingSlash(dir);
        for (f of _.files.slice()) {
            if (bytesEql(clean, "/")) {
                if (bytesHasPrefix(f.path, "/")) return true;
            } else if (bytesHasPrefix(f.path, clean) && f.path.len > clean.len && f.path[clean.len] == '/') { return true; }
        }
        return false;
    }

    fn readFile(path: []const u8): ([]const u8)? {
        for (f of _.files.slice()) { if (bytesEql(f.path, path)) return f.content; }
        return null;
    }
}

fn memHostIsDir(ctx: *const void!, dir: []const u8): bool {
    const host: *const MemoryManifestHost! = unsafe { @ptrCast(@alignCast(ctx)) };
    return unsafe { host.hasDir(dir) };
}

fn memHostIsFile(ctx: *const void!, path: []const u8): bool {
    const host: *const MemoryManifestHost! = unsafe { @ptrCast(@alignCast(ctx)) };
    return unsafe { host.hasFile(path) };
}

fn memHostReadText(ctx: *const void!, path: []const u8): OptBytes {
    const host: *const MemoryManifestHost! = unsafe { @ptrCast(@alignCast(ctx)) };
    return unsafe { host.readFile(path) };
}

fn memHostNamesSideEffect(ctx: *const void!, dir: []const u8, entry: []const u8, file: []const u8): bool {
    * = ctx;
    let joined = joinPath(dir, entry);
    return bytesEql(joined.slice(), file);
}

fn memHostIsFoundSideEffects(ctx: *const void!, path: []const u8): bool { * = ctx; * = path; return false; }

fn memHostFindCodeFile(ctx: *const void!, search: FileSearch): FoundCode { * = ctx; * = search; return FoundCode.NotFound; }

fn memHostModulePath(ctx: *const void!, path: []const u8): []const u8 { * = ctx; return path; }

pub fn makeMemoryHostView(host: *const MemoryManifestHost!): ManifestHostView {
    return ManifestHostView{
        ctx: unsafe { @ptrCast(host) },
        is_dir_fn: memHostIsDir,
        is_file_fn: memHostIsFile,
        read_text_fn: memHostReadText,
        names_side_effect_fn: memHostNamesSideEffect,
        is_found_side_effects_fn: memHostIsFoundSideEffects,
        find_code_file_fn: memHostFindCodeFile,
        module_path_fn: memHostModulePath,
    };
}

/// Self-check suite covering manifest parsing, exports tree rules, caching, and side effects.
pub fn runManifestSelfChecks(): bool {
    let ar = ManifestArena{};
    let p1 = JsonParser.init(*ar, "{\"name\": \"pkg\", \"type\": \"module\", \"version\": \"1.2.3\"}");
    const n1 = p1.parseValue(0);
    if (n1 == null) return false;
    const m1 = readManifest(*ar, "/p/x", n1.?);
    if (m1 == null) return false;
    if (!bytesEql(m1.?.name, "pkg")) return false;
    if (!bytesEql(m1.?.version, "1.2.3")) return false;
    if (m1.?.module_type != .Esm) return false;
    // Mixed subpath and condition keys are invalid
    let p2 = JsonParser.init(*ar, "{\".\": \"./a\", \"import\": \"./b\"}");
    const n2 = p2.parseValue(0);
    if (n2 == null) return false;
    const e2 = buildExportsEntry(*ar, n2.?);
    let out2 = ByteBuf{};
    renderExportsEntry(e2, *out2);
    if (!bytesEql(out2.slice(), "invalid")) return false;
    // Expansion keys sort by specificity
    let p3 = JsonParser.init(*ar, "{\"./a/*\": \"1\", \"./*\": \"2\", \"./a\": \"3\", \"./a/b/\": \"4\", \"./a/*.js\": \"5\"}");
    const n3 = p3.parseValue(0);
    if (n3 == null) return false;
    const e3 = buildExportsEntry(*ar, n3.?);
    switch (e3) {
        .Map mp => {
            let out3 = ByteBuf{};
            renderExportsEntries(unsafe { mp.expansion_keys }, *out3);
            if (!bytesEql(out3.slice(), "./a/b/: 4, ./a/*.js: 5, ./a/*: 1, ./*: 2")) return false;
        }
        else => return false,
    }
    // Targets list every leaf in source order
    let p4 = JsonParser.init(*ar, "{\"node\": {\"import\": \"./1\", \"require\": [\"./2\", {\"a\": \"./3\"}]}, \"b\": \"./4\"}");
    const n4 = p4.parseValue(0);
    if (n4 == null) return false;
    const e4 = buildExportsEntry(*ar, n4.?);
    let t4 = e4.targets();
    if (t4.len() != 4) return false;
    // Resolver caching & enclosing package & same-package checks
    let host = MemoryManifestHost{};
    host.addFile("/w/apps/web/package.json", "{\"name\": \"web\", \"version\": \"1.0.0\", \"sideEffects\": false}");
    host.addFile("/w/apps/web/src/main.js", "");
    host.addFile("/w/apps/web/nested/package.json", "{\"name\": \"nested\"}");
    host.addFile("/w/apps/web/nested/f.ts", "");
    let resolver = ManifestResolver{ host: makeMemoryHostView(unsafe { &host }) };
    if (!resolver.isSamePackage("/w/apps/web/src/main.js", "/w/apps/web/lib/f.ts")) return false;
    if (resolver.isSamePackage("/w/apps/web/src/main.js", "/w/apps/web/nested/f.ts")) return false;
    if (pkg := resolver.enclosingPackage("/w/apps/web/src/main.js")) {
        if (!bytesEql(pkg.name, "web") || !bytesEql(pkg.version, "1.0.0")) return false;
    } else { return false; }
    if (!resolver.isFreeOfSideEffects("/w/apps/web/src/main.js")) return false;
    return true;
}
