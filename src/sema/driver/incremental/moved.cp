// Source: bun-v1.5.0 src/sema/driver/incremental/moved.rs | Eco: standalone
//! Reuses incremental state saved in a checkout at another path.

pub const FileId = u32;

pub struct FileFacts {
    format: u32 = 0,
    links: u64 = 0,
}

pub struct SavedFile {
    path_ptr: ([*]u8)? = null,
    path_len: usize = 0,
    path_owned: bool = false,
    facts: FileFacts = FileFacts{},
    has_diagnostics: bool = false,

    fn pathSlice(): []const u8 {
        if (_.path_len == 0) return "";
        if (p := _.path_ptr) {
            return unsafe { p[0.._.path_len] };
        }
        return "";
    }

    fn isPathEmpty(): bool {
        return _.path_len == 0;
    }

    fn withoutPath(): SavedFile {
        return SavedFile{
            path_ptr: null,
            path_len: 0,
            path_owned: false,
            facts: _.facts,
            has_diagnostics: _.has_diagnostics,
        };
    }

    fn setOwnedPath(*_, src: []const u8) {
        _.releaseOwnedPath();
        if (src.len == 0) return;
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, src.len) catch @panic("OOM");
            std.mem.copyForwards(u8, mem, src);
            _.path_ptr = mem.ptr;
            _.path_len = mem.len;
            _.path_owned = true;
        }
    }

    fn releaseOwnedPath(*_) {
        if (_.path_owned && _.path_len > 0) {
            if (p := _.path_ptr) {
                unsafe {
                    std.heap.c_allocator.free(p[0.._.path_len]);
                }
            }
        }
        _.path_ptr = null;
        _.path_len = 0;
        _.path_owned = false;
    }
}

pub struct MovedFiles {
    ptr: ([*]SavedFile)? = null,
    len_val: usize = 0,

    static fn initFromOld(old: []const SavedFile): MovedFiles {
        if (old.len == 0) return MovedFiles{};
        unsafe {
            let mem = std.heap.c_allocator.alloc(SavedFile, old.len) catch @panic("OOM");
            let i: usize = 0;
            while (i < old.len) : (i += 1) {
                mem[i] = old[i].withoutPath();
            }
            return MovedFiles{ ptr: mem.ptr, len_val: mem.len };
        }
    }

    fn len(): usize {
        return _.len_val;
    }

    fn atMut(*_, idx: usize): *SavedFile! {
        const p = _.ptr.?;
        return unsafe { &p[idx] };
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe {
                    p[i].releaseOwnedPath();
                }
            }
            unsafe {
                std.heap.c_allocator.free(p[0.._.len_val]);
            }
        }
        _.ptr = null;
        _.len_val = 0;
    }
}

pub struct OwnedPath {
    ptr: ([*]u8)? = null,
    len_val: usize = 0,

    static fn concat(a: []const u8, b: []const u8): OwnedPath {
        const total = a.len + b.len;
        if (total == 0) return OwnedPath{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, total) catch @panic("OOM");
            if (a.len > 0) std.mem.copyForwards(u8, mem[0..a.len], a);
            if (b.len > 0) std.mem.copyForwards(u8, mem[a.len..total], b);
            return OwnedPath{ ptr: mem.ptr, len_val: total };
        }
    }

    fn slice(): []const u8 {
        if (_.len_val == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        return "";
    }

    ~init() {
        if (_.len_val > 0) {
            if (p := _.ptr) {
                unsafe {
                    std.heap.c_allocator.free(p[0.._.len_val]);
                }
            }
        }
        _.ptr = null;
        _.len_val = 0;
    }
}

pub struct PathPair {
    from_path: []const u8,
    to_path: []const u8,
}

pub struct LoadedModule {
    file_name: []const u8,
    is_lib: bool,
    resolution: FileFacts,
}

pub const HashDisputedFn = *const fn (*const void!, []const u8, []const u8, []const SavedFile) u64;
pub const ResolutionWithPathsFn = *const fn (*const void!, FileId, []const u8, []const u8, []const SavedFile) FileFacts;
pub const IsBundledFn = *const fn ([]const u8) bool;

pub struct LoadedFiles {
    ctx: *const void!,
    modules: []const LoadedModule,
    hash_disputed_fn: HashDisputedFn,
    resolution_with_paths_fn: ResolutionWithPathsFn,
    is_bundled_fn: IsBundledFn,
}

pub struct MovedState {
    files: []const SavedFile,
    config_path: []const u8,
    disputed: u64,
}

pub fn isInPackage(path: []const u8): bool {
    return std.mem.indexOf(u8, path, "/node_modules/") != null;
}

/// `/a/repo/app` and `/b/app` become `/a/repo` and `/b`.
pub fn withoutCommonEnd(from_in: []const u8, to_in: []const u8): PathPair {
    let from_path = from_in;
    let to_path = to_in;
    while (sep := std.mem.lastIndexOfScalar(u8, from_path, '/')) {
        const suffix = from_path[sep..];
        if (!std.mem.endsWith(u8, to_path, suffix)) break;
        from_path = from_path[0..sep];
        to_path = to_path[0..(to_path.len - suffix.len)];
    }
    return PathPair{ from_path: from_path, to_path: to_path };
}

fn findByPath(old: []const SavedFile, target: []const u8): usize? {
    let i: usize = 0;
    while (i < old.len) : (i += 1) {
        if (std.mem.eql(u8, old[i].pathSlice(), target)) return i;
    }
    return null;
}

pub fn computeFormerPath(
    from_path: []const u8,
    to_path: []const u8,
    old: []const SavedFile,
    path: []const u8,
): OwnedPath? {
    if (path.len == 0 || !std.mem.startsWith(u8, path, to_path)) return null;
    const rest = path[to_path.len..];
    if (rest.len > 0 && rest[0] != '/') return null;
    let former = OwnedPath.concat(from_path, rest);
    const has_stayed = findByPath(old, former.slice()) == null && findByPath(old, path) != null;
    if (has_stayed) return null;
    return move former;
}

/// The files of `state` as if it had been saved where the program is now.
/// Returns `null` if nothing can be reused.
pub fn movedFiles(
    loaded: LoadedFiles,
    state: MovedState,
    config_path: []const u8,
): MovedFiles? {
    const old = state.files;
    const saved_for = state.config_path;
    if (isInPackage(saved_for) != isInPackage(config_path)) return null;

    const pair = withoutCommonEnd(saved_for, config_path);
    if (loaded.hash_disputed_fn(loaded.ctx, pair.from_path, pair.to_path, old) != state.disputed) {
        return null;
    }

    let files = MovedFiles.initFromOld(old);
    let at: usize = 0;
    while (at < loaded.modules.len) : (at += 1) {
        const id: FileId = @intCast(at);
        const mod = loaded.modules[at];
        const path = mod.file_name;

        let match_idx: usize? = null;
        if (former := computeFormerPath(pair.from_path, pair.to_path, old, path)) {
            match_idx = findByPath(old, former.slice());
        } else {
            if (mod.is_lib || loaded.is_bundled_fn(path) || isInPackage(path)) {
                match_idx = findByPath(old, path);
            }
        }
        let index: usize = 0;
        if (idx := match_idx) {
            index = idx;
        } else {
            continue;
        }

        let facts = old[index].facts;
        const now = mod.resolution;
        const then = loaded.resolution_with_paths_fn(loaded.ctx, id, pair.from_path, pair.to_path, old);
        if (facts.format == then.format) {
            facts.format = now.format;
        }
        facts.links = if (facts.links == then.links && !old[index].has_diagnostics) now.links else ~now.links;

        const file_ptr = files.atMut(index);
        if (!unsafe { file_ptr.isPathEmpty() }) {
            return null;
        }
        unsafe {
            file_ptr.setOwnedPath(path);
            file_ptr.facts = facts;
        }
    }
    return move files;
}
