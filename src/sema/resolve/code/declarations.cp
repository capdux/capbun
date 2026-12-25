// Source: bun-v1.5.0 src/sema/resolve/code/declarations.rs | Eco: standalone
//! Maps compiled JS output paths (`.js`/`.mjs`/`.cjs`) to their sibling or exports-mapped `.d.ts` declaration files.

pub struct DeclarationFolder {
    code: []const u8,
    declarations: []const u8,
}

pub struct SplitFileName {
    folder: []const u8,
    name: []const u8,
}

pub struct ExportsMapEntry {
    key: []const u8,
    targets: []const []const u8,
}

pub enum ExportsKind: u8 {
    Direct,
    Map,
}

pub struct ExportsView {
    kind: ExportsKind = .Direct,
    direct_targets: []const []const u8 = [],
    map_entries: []const ExportsMapEntry = [],

    fn rootTargets(): []const []const u8 {
        if (_.kind == .Map) {
            for (entry of _.map_entries) {
                if (std.mem.eql(u8, entry.key, ".")) {
                    return entry.targets;
                }
            }
        }
        return _.direct_targets;
    }
}

pub struct CodeManifestView {
    directory: []const u8 = "",
    exports: ExportsView? = null,
}

pub const IsFileFn = *const fn (*!?, []const u8) bool;
pub const NearestManifestFn = *const fn (*!?, []const u8) CodeManifestView?;
pub const KeepPathFn = *const fn (*!?, []const u8) []const u8;

/// Standalone host view for `declarationFileOf`.
pub struct DeclarationResolverView {
    ctx: *!? = null,
    is_file_fn: IsFileFn? = null,
    nearest_manifest_fn: NearestManifestFn? = null,
    keep_fn: KeepPathFn? = null,

    fn isFile(path: []const u8): bool {
        if (f := _.is_file_fn) return f(_.ctx, path);
        return false;
    }

    fn nearestCodeManifest(dir: []const u8): CodeManifestView? {
        if (f := _.nearest_manifest_fn) return f(_.ctx, dir);
        return null;
    }

    fn keep(path: []const u8): []const u8 {
        if (f := _.keep_fn) return f(_.ctx, path);
        return path;
    }
}

/// Owned temporary byte buffer with RAII cleanup.
struct ScratchBytes {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn concat2(a: []const u8, b: []const u8): ScratchBytes {
        const total = a.len + b.len;
        if (total == 0) return ScratchBytes{};
        let out_ptr: [*]u8! = undefined;
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, total) catch @panic("OOM");
            @memcpy(mem[0..a.len], a);
            @memcpy(mem[a.len..total], b);
            out_ptr = mem.ptr;
        }
        return ScratchBytes{
            ptr: out_ptr,
            len_val: total,
            cap_val: total,
        };
    }

    fn slice(): []const u8 {
        if (_.cap_val == 0) return "";
        return unsafe { _.ptr[0.._.len_val] };
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// Owned growable list of `DeclarationFolder` with RAII cleanup.
pub struct DeclarationFolderList {
    ptr: [*]DeclarationFolder! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): DeclarationFolderList {
        return DeclarationFolderList{};
    }

    fn len(): usize {
        return _.len_val;
    }

    fn get(index: usize): DeclarationFolder {
        return unsafe { _.ptr[index] };
    }

    fn push(*_, item: DeclarationFolder) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                if (_.cap_val == 0) {
                    const mem = std.heap.c_allocator.alloc(DeclarationFolder, new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                } else {
                    const mem = std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                    _.ptr = mem.ptr;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe {
            _.ptr[_.len_val] = item;
        }
        _.len_val += 1;
    }

    /// Stable descending sort by `folder.code.len` (mirrors `shared_sort_by_key(Reverse(folder.code.len()))`).
    fn sortByCodeLenDesc(*_) {
        if (_.len_val <= 1) return;
        let i: usize = 1;
        while (i < _.len_val) : (i += 1) {
            const key = unsafe { _.ptr[i] };
            let j: usize = i;
            while (j > 0) {
                const prev = unsafe { _.ptr[j - 1] };
                if (prev.code.len >= key.code.len) break;
                unsafe {
                    _.ptr[j] = prev;
                }
                j -= 1;
            }
            unsafe {
                _.ptr[j] = key;
            }
        }
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

fn stripSuffix(haystack: []const u8, suffix: []const u8): ([]const u8)? {
    if (haystack.len < suffix.len) return null;
    const start = haystack.len - suffix.len;
    if (!std.mem.eql(u8, haystack[start..], suffix)) return null;
    return haystack[0..start];
}

fn stripPrefix(haystack: []const u8, prefix: []const u8): ([]const u8)? {
    if (haystack.len < prefix.len) return null;
    if (!std.mem.eql(u8, haystack[0..prefix.len], prefix)) return null;
    return haystack[prefix.len..];
}

pub fn parentDirectory(path: []const u8): []const u8 {
    let i: usize = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') {
            if (i == 0) return path[0..1];
            return path[0..i];
        }
    }
    return "";
}

pub fn isDeclarationFileName(path: []const u8): bool {
    return stripSuffix(path, ".d.ts") != null
        || stripSuffix(path, ".d.mts") != null
        || stripSuffix(path, ".d.cts") != null;
}

pub fn splitFileName(path: []const u8): SplitFileName? {
    let slash_opt: usize? = null;
    let i: usize = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') {
            slash_opt = i;
            break;
        }
    }
    let slash: usize = 0;
    if (s := slash_opt) {
        slash = s;
    } else {
        return null;
    }
    const folder = path[0..slash + 1];
    const name = path[slash + 1..];
    let dot_opt: usize? = null;
    let j: usize = 0;
    while (j < name.len) : (j += 1) {
        if (name[j] == '.') {
            dot_opt = j;
            break;
        }
    }
    if (dot := dot_opt) {
        return SplitFileName{
            folder: folder,
            name: name[0..dot],
        };
    }
    return null;
}

pub fn findDeclarationFolders(exports: ExportsView): DeclarationFolderList {
    const targets = exports.rootTargets();

    let decl_target_opt: ([]const u8)? = null;
    for (target of targets) {
        if (isDeclarationFileName(target)) {
            decl_target_opt = target;
            break;
        }
    }
    let declaration: []const u8 = "";
    if (d := decl_target_opt) {
        declaration = d;
    } else {
        return DeclarationFolderList.init();
    }

    let decl_split = SplitFileName{ folder: "", name: "" };
    if (sp := splitFileName(declaration)) {
        decl_split = sp;
    } else {
        return DeclarationFolderList.init();
    }

    let result = DeclarationFolderList.init();
    for (target of targets) {
        if (isDeclarationFileName(target)) continue;
        if (code_split := splitFileName(target)) {
            if (std.mem.eql(u8, code_split.name, decl_split.name)
                && !std.mem.eql(u8, code_split.folder, decl_split.folder))
            {
                result.push(DeclarationFolder{
                    code: code_split.folder,
                    declarations: decl_split.folder,
                });
            }
        }
    }
    return move result;
}

const EXT_JS: [1][]const u8 = [".d.ts"];
const EXT_MJS: [2][]const u8 = [".d.mts", ".d.ts"];
const EXT_CJS: [2][]const u8 = [".d.cts", ".d.ts"];

fn findDeclarationCandidate(
    resolver: DeclarationResolverView,
    stem: []const u8,
    extensions: []const []const u8,
): ScratchBytes? {
    for (ext of extensions) {
        let candidate = ScratchBytes.concat2(stem, ext);
        if (resolver.isFile(candidate.slice())) {
            return move candidate;
        }
    }
    return null;
}

/// Resolves the `.d.ts`/`.d.mts`/`.d.cts` declaration file corresponding to a JS output `path`.
pub fn declarationFileOf(resolver: DeclarationResolverView, path: []const u8): ([]const u8)? {
    let stem: []const u8 = "";
    let extensions: []const []const u8 = [];
    if (s := stripSuffix(path, ".js")) {
        stem = s;
        extensions = EXT_JS[0..];
    } else if (s := stripSuffix(path, ".mjs")) {
        stem = s;
        extensions = EXT_MJS[0..];
    } else if (s := stripSuffix(path, ".cjs")) {
        stem = s;
        extensions = EXT_CJS[0..];
    } else {
        return null;
    }

    if (direct := findDeclarationCandidate(resolver, stem, extensions)) {
        return resolver.keep(direct.slice());
    }

    let manifest = CodeManifestView{};
    if (m := resolver.nearestCodeManifest(parentDirectory(path))) {
        manifest = m;
    } else {
        return null;
    }

    let relative_tail: []const u8 = "";
    if (rel := stripPrefix(stem, manifest.directory)) {
        relative_tail = rel;
    } else {
        return null;
    }

    let exports_view = ExportsView{};
    if (ex := manifest.exports) {
        exports_view = ex;
    } else {
        return null;
    }

    let relative = ScratchBytes.concat2(".", relative_tail);
    let folders = findDeclarationFolders(exports_view);
    folders.sortByCodeLenDesc();

    let idx: usize = 0;
    while (idx < folders.len()) : (idx += 1) {
        const folder = folders.get(idx);
        if (rest := stripPrefix(relative.slice(), folder.code)) {
            let declared_full = ScratchBytes.concat2(folder.declarations, rest);
            const full_slice = declared_full.slice();
            if (full_slice.len < 1) continue;
            const declared = full_slice[1..];
            let candidate_stem = ScratchBytes.concat2(manifest.directory, declared);
            if (found := findDeclarationCandidate(resolver, candidate_stem.slice(), extensions)) {
                return resolver.keep(found.slice());
            }
        }
    }
    return null;
}
