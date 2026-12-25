// Source: bun-v1.5.0 src/runtime/cli/compile_command/library/entry_points.rs | Eco: standalone

//! Library entry point discovery from `package.json` exports, module/main, and index files.

pub type ExprHandle = *!?;
pub type ExprIterHandle = *!?;
pub type OutdirHandle = *!?;

pub const TYPESCRIPT_EXTENSIONS: [3]string = [ ".ts", ".tsx", ".mts" ];
pub const DECLARATION_EXTENSIONS: [2]string = [ ".d.ts", ".d.mts" ];
pub const TYPESCRIPT_INDEX_FILES: [6]string = [
    "index.ts",
    "index.tsx",
    "index.mts",
    "src/index.ts",
    "src/index.tsx",
    "src/index.mts",
];
pub const JAVASCRIPT_INDEX_FILES: [4]string = [
    "index.js",
    "index.mjs",
    "src/index.js",
    "src/index.mjs",
];

pub enum ExistsAtType: u8 {
    None = 0,
    File = 1,
    Directory = 2,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

pub @c {
    fn Bun__EntryPoints__allocBytes(len: usize): ([*]u8!)?;
    fn Bun__EntryPoints__freeBytes(ptr: ([*]u8!)?, len: usize);
    fn Bun__EntryPoints__allocList(cap: usize): ([*]RawBytes!)?;
    fn Bun__EntryPoints__reallocList(ptr: ([*]RawBytes!)?, old_cap: usize, new_cap: usize): ([*]RawBytes!)?;
    fn Bun__EntryPoints__freeList(ptr: ([*]RawBytes!)?, cap: usize);

    fn Bun__Ast__Expr__get(expr: ExprHandle, key_ptr: ([*]const u8!)?, key_len: usize): ExprHandle;
    fn Bun__Ast__Expr__asUtf8StringLiteral(expr: ExprHandle, out: *RawBytes!): bool;
    fn Bun__Ast__Expr__asArrayIter(expr: ExprHandle): ExprIterHandle;
    fn Bun__Ast__ExprIter__next(iter: ExprIterHandle): ExprHandle;
    fn Bun__Ast__ExprIter__drop(iter: ExprIterHandle);
    fn Bun__Ast__Expr__propertyCount(expr: ExprHandle): usize;
    fn Bun__Ast__Expr__propertyValueAt(expr: ExprHandle, index: usize): ExprHandle;

    fn Bun__Outdir__isOnTheWayTo(outdir: OutdirHandle, path_ptr: ([*]const u8!)?, path_len: usize): bool;
    fn Bun__Paths__resolvePortable(
        dir_ptr: ([*]const u8!)?,
        dir_len: usize,
        written_ptr: ([*]const u8!)?,
        written_len: usize,
        out_path: *RawBytes!,
    ): bool;
    fn Bun__Sys__existsAtTypeCwd(path_ptr: ([*]const u8!)?, path_len: usize): u8;
}

/// Owned heap byte slice with deterministic RAII deallocation.
pub struct OwnedPath {
    raw: RawBytes = RawBytes{ ptr: null, len: 0 },

    static fn copyFrom(bytes: []const u8): OwnedPath? {
        if (bytes.len == 0) {
            return OwnedPath{ raw: RawBytes{ ptr: null, len: 0 } };
        }
        const ptr = unsafe { Bun__EntryPoints__allocBytes(bytes.len) };
        if (p := ptr) {
            unsafe { @memcpy(p[0..bytes.len], bytes); }
            return OwnedPath{ raw: RawBytes{ ptr: p, len: bytes.len } };
        }
        return null;
    }

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    fn takeRaw(*_): RawBytes {
        const out = _.raw;
        _.raw = RawBytes{ ptr: null, len: 0 };
        return out;
    }

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            _.raw.ptr = null;
            _.raw.len = 0;
            unsafe { Bun__EntryPoints__freeBytes(p, n); }
        }
    }
}

/// Owned list of `OwnedPath` entries with deterministic RAII deallocation.
pub struct PathList {
    ptr: ([*]RawBytes!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn get(index: usize): []const u8 {
        if (index >= _.len) return "";
        if (p := _.ptr) {
            const entry = unsafe { p[index] };
            if (entry.len == 0) return "";
            if (ep := entry.ptr) {
                return unsafe { ep[0..entry.len] };
            }
        }
        return "";
    }

    fn contains(needle: []const u8): bool {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (std.mem.eql(u8, _.get(i), needle)) return true;
        }
        return false;
    }

    fn push(*_, move item: OwnedPath): bool {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 4 else _.cap * 2;
            const next_ptr = if (_.ptr == null)
                unsafe { Bun__EntryPoints__allocList(new_cap) }
            else
                unsafe { Bun__EntryPoints__reallocList(_.ptr, _.cap, new_cap) };
            if (next_ptr == null) return false;
            _.ptr = next_ptr;
            _.cap = new_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            let owned = move item;
            unsafe { p[_.len] = owned.takeRaw(); }
            _.len += 1;
            return true;
        }
        return false;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const entry = unsafe { p[i] };
                if (ep := entry.ptr) {
                    unsafe { Bun__EntryPoints__freeBytes(ep, entry.len); }
                }
            }
            const c = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            unsafe { Bun__EntryPoints__freeList(p, c); }
        }
    }
}

/// RAII guard for an AST array iterator.
struct ExprIterGuard {
    handle: ExprIterHandle = null,

    fn next(): *!? {
        if (_.handle == null) return null;
        return unsafe { Bun__Ast__ExprIter__next(_.handle) };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__Ast__ExprIter__drop(h); }
        }
    }
}

pub fn findEntryPoints(
    directory: []const u8,
    package_json: ExprHandle,
    outdir: OutdirHandle,
): PathList {
    let targets = PathList{};
    if (package_json != null) {
        const exports_expr = unsafe { Bun__Ast__Expr__get(package_json, "exports".ptr, 7) };
        if (exports_expr != null) {
            collectExportTargets(exports_expr, *targets);
        }
    }

    let exported = PathList{};
    let i: usize = 0;
    while (i < targets.len) : (i += 1) {
        const target = targets.get(i);
        if (isTypescript(target)) {
            if (path := findSource(directory, outdir, target)) {
                if (!exported.contains(path.slice())) {
                    * = exported.push(move path);
                }
            }
        }
    }
    if (!exported.isEmpty()) {
        return move exported;
    }

    let named = PathList{};
    const member_names: [2]string = [ "module", "main" ];
    if (package_json != null) {
        for (name of member_names) {
            const member = unsafe { Bun__Ast__Expr__get(package_json, name.ptr, name.len) };
            if (member != null) {
                let raw = RawBytes{ ptr: null, len: 0 };
                if (unsafe { Bun__Ast__Expr__asUtf8StringLiteral(member, &raw) }) {
                    const owned = OwnedPath{ raw: raw };
                    * = named.push(move owned);
                }
            }
        }
    }

    let result = PathList{};
    if (found := findFirstCandidate(directory, outdir, named)) {
        * = result.push(move found);
    }
    return move result;
}

fn findFirstCandidate(
    directory: []const u8,
    outdir: OutdirHandle,
    named: PathList,
): OwnedPath? {
    let ni: usize = 0;
    while (ni < named.len) : (ni += 1) {
        const written = named.get(ni);
        if (isTypescript(written)) {
            if (path := findSource(directory, outdir, written)) {
                return move path;
            }
        }
    }
    for (written of TYPESCRIPT_INDEX_FILES) {
        if (path := findSource(directory, outdir, written)) {
            return move path;
        }
    }
    ni = 0;
    while (ni < named.len) : (ni += 1) {
        const written = named.get(ni);
        if (!isTypescript(written)) {
            if (path := findSource(directory, outdir, written)) {
                return move path;
            }
        }
    }
    for (written of JAVASCRIPT_INDEX_FILES) {
        if (path := findSource(directory, outdir, written)) {
            return move path;
        }
    }
    return null;
}

fn findSource(directory: []const u8, outdir: OutdirHandle, written: []const u8): OwnedPath? {
    if (path := findFile(directory, written)) {
        const s = path.slice();
        const blocked = unsafe {
            Bun__Outdir__isOnTheWayTo(outdir, if (s.len == 0) null else s.ptr, s.len)
        };
        if (!blocked) return move path;
    }
    return null;
}

fn collectExportTargets(exports_expr: ExprHandle, targets: *PathList) {
    let raw = RawBytes{ ptr: null, len: 0 };
    if (unsafe { Bun__Ast__Expr__asUtf8StringLiteral(exports_expr, &raw) }) {
        const owned = OwnedPath{ raw: raw };
        * = targets.push(move owned);
        return;
    }
    const iter_handle = unsafe { Bun__Ast__Expr__asArrayIter(exports_expr) };
    if (iter_handle != null) {
        const fallbacks = ExprIterGuard{ handle: iter_handle };
        while (true) {
            const fallback = fallbacks.next();
            if (fallback == null) break;
            collectExportTargets(fallback, targets);
        }
        return;
    }
    const prop_count = unsafe { Bun__Ast__Expr__propertyCount(exports_expr) };
    let idx: usize = 0;
    while (idx < prop_count) : (idx += 1) {
        const inner = unsafe { Bun__Ast__Expr__propertyValueAt(exports_expr, idx) };
        if (inner != null) {
            collectExportTargets(inner, targets);
        }
    }
}

fn hasSuffixIn(path: []const u8, extensions: []const string): bool {
    for (ext of extensions) {
        if (std.mem.endsWith(u8, path, ext)) return true;
    }
    return false;
}

fn isTypescript(path: []const u8): bool {
    return hasSuffixIn(path, TYPESCRIPT_EXTENSIONS[0..]) &&
        !hasSuffixIn(path, DECLARATION_EXTENSIONS[0..]);
}

fn findFile(directory: []const u8, written: []const u8): OwnedPath? {
    let abs = OwnedPath{};
    const resolved = unsafe {
        Bun__Paths__resolvePortable(
            if (directory.len == 0) null else directory.ptr,
            directory.len,
            if (written.len == 0) null else written.ptr,
            written.len,
            &abs.raw,
        )
    };
    if (!resolved) return null;
    const s = abs.slice();
    if (std.mem.indexOfScalar(u8, s, 0) != null) return null;
    const kind = unsafe { Bun__Sys__existsAtTypeCwd(if (s.len == 0) null else s.ptr, s.len) };
    if (kind == @intFromEnum(ExistsAtType.File)) {
        return move abs;
    }
    return null;
}
