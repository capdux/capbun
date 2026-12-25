// Source: bun-v1.5.0 src/sema/resolve/code/memory_host.rs | Eco: standalone
//! In-memory resolver host, symlink follower, runtime module/claim matching,
//! minimal strict JSON parser, and resolution formatting helpers.

pub const MAX_FOLLOWED_LINKS: usize = 16;
pub type HostModuleId = u32;

pub enum ExternalKind: u8 { UncompiledCode, CompiledCode }
pub enum CodeImportKind: u8 { EntryPoint, Import, Require }
pub enum CodeImportForm: u8 { Static, Dynamic }
pub enum ScriptKind: u8 { Js, Jsx, Ts, Tsx, Json }
pub enum NotFoundReason: u8 { PackageNotFound, FileNotFound, PathOutside, Other }
pub enum AllCause: u8 { NoConstantPrefix, DynamicTarget, UnsupportedPattern }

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
            const mem = std.heap.c_allocator.alloc(u8, total) catch @panic("OOM");
            if (a.len > 0) std.mem.copyForwards(u8, mem[0..a.len], a);
            if (b.len > 0) std.mem.copyForwards(u8, mem[a.len..total], b);
            return ByteBuf{ ptr: mem.ptr, len_val: total, cap_val: total };
        }
    }

    static fn concat3(a: []const u8, b: []const u8, c: []const u8): ByteBuf {
        const total = a.len + b.len + c.len;
        if (total == 0) return ByteBuf{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, total) catch @panic("OOM");
            if (a.len > 0) std.mem.copyForwards(u8, mem[0..a.len], a);
            if (b.len > 0) std.mem.copyForwards(u8, mem[a.len..(a.len + b.len)], b);
            if (c.len > 0) std.mem.copyForwards(u8, mem[(a.len + b.len)..total], c);
            return ByteBuf{ ptr: mem.ptr, len_val: total, cap_val: total };
        }
    }

    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return "";
    }

    fn clone(): ByteBuf { return ByteBuf.fromSlice(_.slice()); }
    fn eqlBytes(other: []const u8): bool { return std.mem.eql(u8, _.slice(), other); }

    fn reserve(*_, extra: usize) {
        const need = _.len_val + extra;
        if (need <= _.cap_val) return;
        let nc: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
        while (nc < need) nc *= 2;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }

    fn push(*_, byte: u8) { _.reserve(1); unsafe { _.ptr.?[_.len_val] = byte; } _.len_val += 1; }

    fn appendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        _.reserve(data.len);
        unsafe { std.mem.copyForwards(u8, _.ptr.?[_.len_val..(_.len_val + data.len)], data); }
        _.len_val += data.len;
    }

    fn appendU32(*_, val: u32) {
        let buf: [16]u8 = undefined;
        let v = val;
        let n: usize = 0;
        if (v == 0) { _.push('0'); return; }
        while (v > 0) { buf[n] = @as(u8, @intCast(v % 10)) + '0'; v /= 10; n += 1; }
        let i = n;
        while (i > 0) { i -= 1; _.push(buf[i]); }
    }

    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct ByteBufVec {
    ptr: ([*]ByteBuf!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn slice(): []const ByteBuf {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let e: [0]ByteBuf = undefined; return e[0..0];
    }

    fn push(*_, move item: ByteBuf) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(ByteBuf, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = move item; } _.len_val += 1;
    }

    fn containsBytes(target: []const u8): bool {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) { if (unsafe { _.ptr.?[i].eqlBytes(target) }) return true; }
        return false;
    }

    fn sortAndDedup(*_) {
        if (_.len_val <= 1) return;
        let i: usize = 1;
        while (i < _.len_val) : (i += 1) {
            let j = i;
            while (j > 0) : (j -= 1) {
                const a = unsafe { _.ptr.?[j - 1].slice() };
                const b = unsafe { _.ptr.?[j].slice() };
                if (std.mem.order(u8, a, b) == .gt) {
                    unsafe { const tmp = _.ptr.?[j - 1]; _.ptr.?[j - 1] = _.ptr.?[j]; _.ptr.?[j] = tmp; }
                } else break;
            }
        }
        let write: usize = 1;
        let read: usize = 1;
        while (read < _.len_val) : (read += 1) {
            const prev = unsafe { _.ptr.?[write - 1].slice() };
            const cur = unsafe { _.ptr.?[read].slice() };
            if (std.mem.eql(u8, prev, cur)) {
                unsafe { _.ptr.?[read].~init(); }
            } else {
                if (write != read) unsafe { _.ptr.?[write] = _.ptr.?[read]; }
                write += 1;
            }
        }
        _.len_val = write;
    }

    ~init() {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i].~init(); } }
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct BytePair {
    first: ByteBuf = ByteBuf{}, second: ByteBuf = ByteBuf{},
    ~init() { _.first.~init(); _.second.~init(); }
}

pub struct BytePairVec {
    ptr: ([*]BytePair!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn slice(): []const BytePair {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let e: [0]BytePair = undefined; return e[0..0];
    }

    fn push(*_, move item: BytePair) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(BytePair, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = move item; } _.len_val += 1;
    }

    fn upsert(*_, key: []const u8, val: []const u8) {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (unsafe { _.ptr.?[i].first.eqlBytes(key) }) {
                unsafe { _.ptr.?[i].second.~init(); _.ptr.?[i].second = ByteBuf.fromSlice(val); }
                return;
            }
        }
        _.push(BytePair{ first: ByteBuf.fromSlice(key), second: ByteBuf.fromSlice(val) });
    }

    fn findFirst(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (unsafe { _.ptr.?[i].first.eqlBytes(key) }) return unsafe { _.ptr.?[i].second.slice() };
        }
        return null;
    }

    fn containsFirst(key: []const u8): bool { return _.findFirst(key) != null; }

    ~init() {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i].~init(); } }
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct ExternalSpec {
    specifier: ByteBuf = ByteBuf{}, kind: ExternalKind = .UncompiledCode,
    fn clone(): ExternalSpec { return ExternalSpec{ specifier: _.specifier.clone(), kind: _.kind }; }
    fn eql(other: ExternalSpec): bool { return _.kind == other.kind && _.specifier.eqlBytes(other.specifier.slice()); }
    ~init() { _.specifier.~init(); }
}

pub union(enum) HostResolution {
    Unclaimed: void, Module: HostModuleId, Path: ByteBuf, External: ExternalSpec, Erased: void,

    fn isUnclaimed(): bool { return switch (_) { .Unclaimed => true, else => false }; }

    fn clone(): HostResolution {
        return switch (_) {
            .Unclaimed => HostResolution{ Unclaimed: {} },
            .Module id => HostResolution{ Module: id },
            .Path p => HostResolution{ Path: p.clone() },
            .External ext => HostResolution{ External: ext.clone() },
            .Erased => HostResolution{ Erased: {} },
        };
    }

    fn eql(other: HostResolution): bool {
        return switch (_) {
            .Unclaimed => switch (other) { .Unclaimed => true, else => false },
            .Erased => switch (other) { .Erased => true, else => false },
            .Module a => switch (other) { .Module b => a == b, else => false },
            .Path a => switch (other) { .Path b => a.eqlBytes(b.slice()), else => false },
            .External a => switch (other) { .External b => a.eql(b), else => false },
        };
    }

    ~init() {
        switch (_) {
            .Path p => { let mut_p = p; mut_p.~init(); },
            .External ext => { let mut_e = ext; mut_e.~init(); },
            else => {},
        }
    }
}

pub struct HostResolutionVec {
    ptr: ([*]HostResolution!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const HostResolution { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]HostResolution = undefined; return e[0..0]; }
    fn push(*_, move item: HostResolution) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(HostResolution, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = move item; } _.len_val += 1;
    }
    ~init() {
        let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i].~init(); } }
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct RuntimeModuleEntry {
    specifier: ByteBuf = ByteBuf{}, resolution: HostResolution = HostResolution{ Unclaimed: {} },
    ~init() { _.specifier.~init(); _.resolution.~init(); }
}

pub struct RuntimeModuleVec {
    ptr: ([*]RuntimeModuleEntry!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn push(*_, move item: RuntimeModuleEntry) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(RuntimeModuleEntry, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = move item; } _.len_val += 1;
    }
    ~init() {
        let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i].~init(); } }
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct Claim {
    specifier: ByteBuf = ByteBuf{}, has_importer: bool = false, importer: ByteBuf = ByteBuf{},
    resolution: HostResolution = HostResolution{ Unclaimed: {} },
    ~init() { _.specifier.~init(); _.importer.~init(); _.resolution.~init(); }
}

pub struct ClaimVec {
    ptr: ([*]Claim!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn push(*_, move item: Claim) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(Claim, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = move item; } _.len_val += 1;
    }
    ~init() {
        let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i].~init(); } }
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct ReadCountEntry { path: ByteBuf = ByteBuf{}, count: usize = 0, ~init() { _.path.~init(); } }

pub struct ReadCountVec {
    ptr: ([*]ReadCountEntry!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn increment(*_, path: []const u8) {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            if (unsafe { _.ptr.?[i].path.eqlBytes(path) }) { unsafe { _.ptr.?[i].count += 1; } return; }
        }
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(ReadCountEntry, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = ReadCountEntry{ path: ByteBuf.fromSlice(path), count: 1 }; } _.len_val += 1;
    }

    fn get(path: []const u8): usize {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) { if (unsafe { _.ptr.?[i].path.eqlBytes(path) }) return unsafe { _.ptr.?[i].count }; }
        return 0;
    }

    ~init() {
        let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i].~init(); } }
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct FileSpec { path: []const u8, text: []const u8 }
pub struct CodeRequest { specifier: []const u8, importer: []const u8, directory: []const u8, kind: CodeImportKind = .Import, form: CodeImportForm = .Static }
pub struct FileSearch { specifier: []const u8, directory: []const u8, prefers_module_field: bool = false }

pub struct FoundFile {
    path: ByteBuf = ByteBuf{}, has_required: bool = false, required: ByteBuf = ByteBuf{},
    links_followed: bool = false, has_side_effects: bool = false,
    ~init() { _.path.~init(); _.required.~init(); }
}

pub union(enum) FoundCode {
    File: FoundFile, External: ByteBuf, NotFound: NotFoundReason,
    fn isFile(): bool { return switch (_) { .File => true, else => false }; }
    ~init() {
        switch (_) {
            .File f => { let mf = f; mf.~init(); },
            .External s => { let ms = s; ms.~init(); },
            .NotFound => {},
        }
    }
}

pub union(enum) CodeResolution { File: []const u8, External: []const u8, HostModule: HostModuleId, Erased: void, NotFound: NotFoundReason }
pub union(enum) ComputedCandidate { File: []const u8, HostModule: HostModuleId }
pub struct ComputedAll { cause: AllCause = .NoConstantPrefix, host_modules: []const ComputedCandidate = [] }
pub union(enum) ComputedResolution { Candidates: []const ComputedCandidate, All: ComputedAll }
pub struct ComputedPattern { importer: []const u8, prefix: []const u8, suffix: []const u8, kind: CodeImportKind = .Import }

pub struct JsonVec {
    ptr: ([*]Json!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const Json { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]Json = undefined; return e[0..0]; }
    fn push(*_, move item: Json) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(Json, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = move item; } _.len_val += 1;
    }
    ~init() {
        let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i].~init(); } }
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct JsonObject {
    keys: ByteBufVec = ByteBufVec{}, vals: JsonVec = JsonVec{},
    fn push(*_, move key: ByteBuf, move val: Json) { _.keys.push(move key); _.vals.push(move val); }
    fn findFirst(key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.keys.len_val) : (i += 1) { if (unsafe { _.keys.ptr.?[i].eqlBytes(key) }) return i; }
        return null;
    }
    ~init() { _.keys.~init(); _.vals.~init(); }
}

pub union(enum) Json {
    Null: void, Bool: bool, Number: f64, String: ByteBuf, Array: JsonVec, Object: JsonObject,
    fn asStr(): ([]const u8)? { return switch (_) { .String s => s.slice(), else => null }; }
    ~init() {
        switch (_) {
            .String s => { let ms = s; ms.~init(); },
            .Array a => { let ma = a; ma.~init(); },
            .Object o => { let mo = o; mo.~init(); },
            else => {},
        }
    }
}

pub fn jsonGetFirst(node: *const Json, key: []const u8): (*const Json)? {
    return switch (node.*) {
        .Object obj => {
            if (idx := obj.findFirst(key)) return unsafe { &obj.vals.ptr.?[idx] };
            return null;
        },
        else => null,
    };
}

pub fn parentDirectory(path: []const u8): []const u8 {
    if (path.len == 0) return "";
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') return if (i == 0) "/" else path[0..i];
    }
    return "";
}

pub fn insidePath(directory: []const u8, name: []const u8): ByteBuf {
    if (directory.len == 0) return ByteBuf.fromSlice(name);
    if (std.mem.eql(u8, directory, "/")) return ByteBuf.concat2("/", name);
    return ByteBuf.concat3(directory, "/", name);
}

pub fn stripPrefixBytes(s: []const u8, prefix: []const u8): ([]const u8)? {
    if (s.len < prefix.len) return null;
    if (!std.mem.eql(u8, s[0..prefix.len], prefix)) return null;
    return s[prefix.len..];
}

pub fn hasSuffixBytes(s: []const u8, suffix: []const u8): bool {
    if (s.len < suffix.len) return false;
    return std.mem.eql(u8, s[(s.len - suffix.len)..], suffix);
}

pub fn containsByte(s: []const u8, needle: u8): bool {
    for (b of s) { if (b == needle) return true; }
    return false;
}

pub fn entryName(directory: []const u8, path: []const u8): ([]const u8)? {
    const rest_opt = stripPrefixBytes(path, directory);
    if (rest_opt == null) return null;
    const rest = rest_opt.?;
    let name: []const u8 = rest;
    if (!std.mem.eql(u8, directory, "/")) {
        const sub_opt = stripPrefixBytes(rest, "/");
        if (sub_opt == null) return null;
        name = sub_opt.?;
    }
    if (name.len > 0 && !containsByte(name, '/')) return name;
    return null;
}

pub struct MemoryHost {
    files: BytePairVec = BytePairVec{},
    directories: ByteBufVec = ByteBufVec{},
    links: BytePairVec = BytePairVec{},
    runtime_modules: RuntimeModuleVec = RuntimeModuleVec{},
    claims: ClaimVec = ClaimVec{},
    required: BytePairVec = BytePairVec{},
    node_paths: ByteBufVec = ByteBufVec{},
    found: BytePairVec = BytePairVec{},
    found_with_side_effects: ByteBufVec = ByteBufVec{},
    holds_modules_with_queries_flag: bool = false,
    given_in_memory: ByteBufVec = ByteBufVec{},
    reads_table: ReadCountVec = ReadCountVec{},

    static fn fromFiles(specs: []const FileSpec): MemoryHost {
        let host = MemoryHost{};
        for (spec of specs) {
            host.addParentDirectories(spec.path);
            host.files.upsert(spec.path, spec.text);
        }
        return move host;
    }

    fn addParentDirectories(*_, path: []const u8) {
        let dir = parentDirectory(path);
        while (dir.len > 0) {
            if (!_.directories.containsBytes(dir)) _.directories.push(ByteBuf.fromSlice(dir));
            if (std.mem.eql(u8, dir, "/")) break;
            dir = parentDirectory(dir);
        }
    }

    fn addLink(*_, link_path: []const u8, target: []const u8) {
        _.addParentDirectories(link_path);
        _.links.push(BytePair{ first: ByteBuf.fromSlice(link_path), second: ByteBuf.fromSlice(target) });
    }

    fn requiredInPlaceOf(*_, imported: []const u8, req: []const u8) {
        _.required.push(BytePair{ first: ByteBuf.fromSlice(imported), second: ByteBuf.fromSlice(req) });
    }

    fn addFinds(*_, specifier: []const u8, path: []const u8) {
        _.found.push(BytePair{ first: ByteBuf.fromSlice(specifier), second: ByteBuf.fromSlice(path) });
    }

    fn addFindsWithSideEffects(*_, specifier: []const u8, path: []const u8) {
        _.found_with_side_effects.push(ByteBuf.fromSlice(specifier));
        _.addFinds(specifier, path);
    }

    fn setHoldingModulesWithQueries(*_, enabled: bool) { _.holds_modules_with_queries_flag = enabled; }
    fn addGivenInMemory(*_, path: []const u8) { _.given_in_memory.push(ByteBuf.fromSlice(path)); }
    fn addNodePath(*_, directory: []const u8) { _.node_paths.push(ByteBuf.fromSlice(directory)); }
    fn addModule(*_, specifier: []const u8, id: HostModuleId) { _.addRuntimeModule(specifier, HostResolution{ Module: id }); }

    fn addRuntimeModule(*_, specifier: []const u8, move resolution: HostResolution) {
        _.runtime_modules.push(RuntimeModuleEntry{ specifier: ByteBuf.fromSlice(specifier), resolution: move resolution });
    }

    fn addClaim(*_, specifier: []const u8, move resolution: HostResolution) {
        _.claims.push(Claim{ specifier: ByteBuf.fromSlice(specifier), has_importer: false, importer: ByteBuf{}, resolution: move resolution });
    }

    fn addClaimFrom(*_, importer: []const u8, specifier: []const u8, move resolution: HostResolution) {
        _.claims.push(Claim{ specifier: ByteBuf.fromSlice(specifier), has_importer: true, importer: ByteBuf.fromSlice(importer), resolution: move resolution });
    }

    fn findLongestLinkIndex(path: []const u8): usize? {
        let best_idx: usize? = null;
        let best_len: usize = 0;
        let i: usize = 0;
        while (i < _.links.len_val) : (i += 1) {
            const link_path = unsafe { _.links.ptr.?[i].first.slice() };
            if (rest := stripPrefixBytes(path, link_path)) {
                if ((rest.len == 0 || rest[0] == '/') && (best_idx == null || link_path.len > best_len)) {
                    best_idx = i; best_len = link_path.len;
                }
            }
        }
        return best_idx;
    }

    fn followLinks(path: []const u8): ByteBuf {
        let current = ByteBuf.fromSlice(path);
        let step: usize = 0;
        while (step < MAX_FOLLOWED_LINKS) : (step += 1) {
            const idx_opt = _.findLongestLinkIndex(current.slice());
            if (idx := idx_opt) {
                const link_len = unsafe { _.links.ptr.?[idx].first.len_val };
                const target = unsafe { _.links.ptr.?[idx].second.slice() };
                const tail = current.slice()[link_len..];
                let next = ByteBuf.concat2(target, tail);
                current.~init();
                current = move next;
            } else break;
        }
        return move current;
    }

    fn readCount(path: []const u8): usize {
        const real = _.followLinks(path);
        return _.reads_table.get(real.slice());
    }

    fn read(*_, path: []const u8): ByteBuf? {
        const real = _.followLinks(path);
        _.reads_table.increment(real.slice());
        if (text := _.files.findFirst(real.slice())) return ByteBuf.fromSlice(text);
        return null;
    }

    fn isFile(path: []const u8): bool { const real = _.followLinks(path); return _.files.containsFirst(real.slice()); }
    fn isDir(path: []const u8): bool { const real = _.followLinks(path); return _.directories.containsBytes(real.slice()); }
    fn realpath(path: []const u8): ByteBuf { return _.followLinks(path); }

    fn listDir(path: []const u8): ByteBufVec {
        const dir = _.followLinks(path);
        const dir_s = dir.slice();
        let names = ByteBufVec{};
        let i: usize = 0;
        while (i < _.files.len_val) : (i += 1) {
            if (n := entryName(dir_s, unsafe { _.files.ptr.?[i].first.slice() })) names.push(ByteBuf.fromSlice(n));
        }
        i = 0;
        while (i < _.directories.len_val) : (i += 1) {
            if (n := entryName(dir_s, unsafe { _.directories.ptr.?[i].slice() })) names.push(ByteBuf.fromSlice(n));
        }
        i = 0;
        while (i < _.links.len_val) : (i += 1) {
            if (n := entryName(dir_s, unsafe { _.links.ptr.?[i].first.slice() })) names.push(ByteBuf.fromSlice(n));
        }
        names.sortAndDedup();
        return move names;
    }

    fn scriptKind(path: []const u8): ScriptKind? { * = path; return null; }
    fn scriptsOfPage(page: []const u8): ByteBufVec { * = page; return ByteBufVec{}; }
    fn parsePackageJson(text: []const u8): Json? { return parseJson(text); }
    fn parseRuntimePackageJson(text: []const u8): Json? { return parseJson(text); }
    fn parseRuntimeTsconfig(text: []const u8): Json? { return parseJson(text); }

    fn parallel(count: usize, ctx: *!?, work: *const fn (*!?, usize)) {
        let i: usize = 0;
        while (i < count) : (i += 1) work(ctx, i);
    }

    fn resolveRuntimeModule(specifier: []const u8): HostResolution {
        let i: usize = 0;
        while (i < _.runtime_modules.len_val) : (i += 1) {
            if (unsafe { _.runtime_modules.ptr.?[i].specifier.eqlBytes(specifier) }) {
                return unsafe { _.runtime_modules.ptr.?[i].resolution.clone() };
            }
        }
        return HostResolution{ Unclaimed: {} };
    }

    fn resolveCode(request: CodeRequest): HostResolution {
        const rm = _.resolveRuntimeModule(request.specifier);
        if (!rm.isUnclaimed()) return move rm;
        let i: usize = 0;
        while (i < _.claims.len_val) : (i += 1) {
            const spec_ok = unsafe { _.claims.ptr.?[i].specifier.eqlBytes(request.specifier) };
            const imp_ok = unsafe { !_.claims.ptr.?[i].has_importer || _.claims.ptr.?[i].importer.eqlBytes(request.importer) };
            if (spec_ok && imp_ok) return unsafe { _.claims.ptr.?[i].resolution.clone() };
        }
        return HostResolution{ Unclaimed: {} };
    }

    fn leavesPackagesOutside(): bool { return _.claims.len_val > 0; }
    fn holdsModulesWithQueries(): bool { return _.holds_modules_with_queries_flag; }
    fn isGivenInMemory(path: []const u8): bool { return _.given_in_memory.containsBytes(path); }

    fn addModuleWithQuery(path: []const u8, query: []const u8, kind: CodeImportKind): ByteBuf? {
        * = kind;
        if (hasSuffixBytes(path, ".json")) return null;
        return ByteBuf.concat2(path, query);
    }

    fn findThroughImports(search: FileSearch): FoundCode? {
        let dir = search.directory;
        while (dir.len > 0) {
            const pkg_path = insidePath(dir, "package.json");
            const real = _.followLinks(pkg_path.slice());
            if (text := _.files.findFirst(real.slice())) {
                if (manifest := parseJson(text)) {
                    if (imports_node := jsonGetFirst(unsafe { &manifest }, "imports")) {
                        if (target_node := jsonGetFirst(imports_node, search.specifier)) {
                            if (target_str := target_node.asStr()) {
                                return FoundCode{ External: ByteBuf.fromSlice(target_str) };
                            }
                        }
                    }
                    return null;
                }
            }
            if (std.mem.eql(u8, dir, "/")) break;
            dir = parentDirectory(dir);
        }
        return null;
    }

    fn findFilePlainly(search: FileSearch): FoundCode {
        let candidate = if (search.specifier.len > 0 && search.specifier[0] == '/')
            ByteBuf.fromSlice(search.specifier)
        else
            insidePath(search.directory, search.specifier);
        if (_.isFile(candidate.slice())) {
            let real = _.followLinks(candidate.slice());
            return FoundCode{
                File: FoundFile{ path: move real, has_required: false, required: ByteBuf{}, links_followed: true, has_side_effects: false },
            };
        }
        return FoundCode{ NotFound: .FileNotFound };
    }

    fn findCodeFile(search: FileSearch): FoundCode {
        if (path := _.found.findFirst(search.specifier)) {
            return FoundCode{
                File: FoundFile{
                    path: ByteBuf.fromSlice(path), has_required: false, required: ByteBuf{},
                    links_followed: true, has_side_effects: _.found_with_side_effects.containsBytes(search.specifier),
                },
            };
        }
        let imp_opt = _.findThroughImports(search);
        let result = FoundCode{ NotFound: .FileNotFound };
        if (imp_opt != null) {
            result = imp_opt.?;
            imp_opt = null;
        } else {
            result = _.findFilePlainly(search);
        }
        const is_rel_or_abs = search.specifier.len > 0 && (search.specifier[0] == '/' || search.specifier[0] == '.');
        if (!result.isFile() && !is_rel_or_abs) {
            let i: usize = 0;
            while (i < _.node_paths.len_val) : (i += 1) {
                const np = unsafe { _.node_paths.ptr.?[i].slice() };
                const joined = insidePath(np, search.specifier);
                let alt = _.findFilePlainly(FileSearch{
                    specifier: joined.slice(), directory: search.directory, prefers_module_field: search.prefers_module_field,
                });
                if (alt.isFile()) { result.~init(); result = move alt; break; }
            }
        }
        if (search.prefers_module_field) {
            switch (result) {
                .File f => {
                    if (req := _.required.findFirst(f.path.slice())) {
                        return FoundCode{
                            File: FoundFile{
                                path: f.path.clone(), has_required: true, required: ByteBuf.fromSlice(req),
                                links_followed: f.links_followed, has_side_effects: f.has_side_effects,
                            },
                        };
                    }
                },
                else => {},
            }
        }
        return move result;
    }

    fn findRuntimeModules(prefix: []const u8, suffix: []const u8): HostResolutionVec {
        let out = HostResolutionVec{};
        let i: usize = 0;
        while (i < _.runtime_modules.len_val) : (i += 1) {
            const spec = unsafe { _.runtime_modules.ptr.?[i].specifier.slice() };
            if (rest := stripPrefixBytes(spec, prefix)) {
                if (hasSuffixBytes(rest, suffix)) out.push(_.resolveRuntimeModule(spec));
            }
        }
        return move out;
    }

    ~init() {
        _.files.~init(); _.directories.~init(); _.links.~init(); _.runtime_modules.~init();
        _.claims.~init(); _.required.~init(); _.node_paths.~init(); _.found.~init();
        _.found_with_side_effects.~init(); _.given_in_memory.~init(); _.reads_table.~init();
    }
}

pub fn formatNotFoundReason(reason: NotFoundReason): []const u8 {
    return switch (reason) {
        .PackageNotFound => "PackageNotFound", .FileNotFound => "FileNotFound",
        .PathOutside => "PathOutside", .Other => "Other",
    };
}

pub fn formatAllCause(cause: AllCause): []const u8 {
    return switch (cause) {
        .NoConstantPrefix => "NoConstantPrefix", .DynamicTarget => "DynamicTarget", .UnsupportedPattern => "UnsupportedPattern",
    };
}

pub fn formatResolution(answer: CodeResolution): ByteBuf {
    return switch (answer) {
        .File p => ByteBuf.fromSlice(p),
        .External s => ByteBuf.concat3("External(", s, ")"),
        .HostModule id => {
            let out = ByteBuf.fromSlice("HostModule(HostModuleId(");
            out.appendU32(id); out.appendSlice("))");
            return move out;
        },
        .Erased => ByteBuf.fromSlice("Erased"),
        .NotFound r => ByteBuf.concat3("NotFound(", formatNotFoundReason(r), ")"),
    };
}

pub fn formatCandidate(candidate: ComputedCandidate): ByteBuf {
    return switch (candidate) {
        .File p => ByteBuf.fromSlice(p),
        .HostModule id => { let out = ByteBuf.fromSlice("host:"); out.appendU32(id); return move out; },
    };
}

pub fn formatComputedResolution(answer: ComputedResolution): ByteBuf {
    let out = ByteBuf{};
    switch (answer) {
        .Candidates items => {
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ");
                const part = formatCandidate(items[i]);
                out.appendSlice(part.slice());
            }
        },
        .All all_info => {
            out.appendSlice("All("); out.appendSlice(formatAllCause(all_info.cause)); out.push(')');
            let i: usize = 0;
            while (i < all_info.host_modules.len) : (i += 1) {
                out.appendSlice(", ");
                const part = formatCandidate(all_info.host_modules[i]);
                out.appendSlice(part.slice());
            }
        },
    }
    return move out;
}

pub struct JsonParser {
    text: []const u8,
    position: usize = 0,

    fn peek(): u8? {
        if (_.position < _.text.len) return _.text[_.position];
        return null;
    }

    fn skipWhitespace(*_) {
        while (_.position < _.text.len) {
            const b = _.text[_.position];
            if (b == ' ' || b == '\t' || b == '\n' || b == '\r') _.position += 1 else break;
        }
    }

    fn consume(*_, token: []const u8): bool {
        _.skipWhitespace();
        if (_.position + token.len > _.text.len) return false;
        if (std.mem.eql(u8, _.text[_.position..(_.position + token.len)], token)) {
            _.position += token.len;
            return true;
        }
        return false;
    }

    fn expectDigits(*_): usize? {
        const start = _.position;
        while (_.position < _.text.len) {
            const b = _.text[_.position];
            if (b >= '0' && b <= '9') _.position += 1 else break;
        }
        if (_.position > start) return _.position - start;
        return null;
    }

    fn parseValue(*_): Json? {
        _.skipWhitespace();
        const b_opt = _.peek();
        if (b_opt == null) return null;
        return switch (b_opt.?) {
            '{' => _.parseObject(),
            '[' => _.parseArray(),
            '"' => {
                let s_opt = _.parseString();
                if (s_opt == null) return null;
                const s = s_opt.?;
                s_opt = null;
                return Json{ String: move s };
            },
            't' => if (_.consume("true")) Json{ Bool: true } else null,
            'f' => if (_.consume("false")) Json{ Bool: false } else null,
            'n' => if (_.consume("null")) Json{ Null: {} } else null,
            else => _.parseNumber(),
        };
    }

    fn parseObject(*_): Json? {
        _.position += 1;
        let obj = JsonObject{};
        if (!_.consume("}")) {
            let done = false;
            while (!done) {
                let k_opt = _.parseString();
                if (k_opt == null) return null;
                let key = k_opt.?;
                k_opt = null;
                if (!_.consume(":")) return null;
                let v_opt = _.parseValue();
                if (v_opt == null) return null;
                let val = v_opt.?;
                v_opt = null;
                obj.push(move key, move val);
                if (_.consume("}")) {
                    done = true;
                } else if (!_.consume(",")) {
                    return null;
                }
            }
        }
        return Json{ Object: move obj };
    }

    fn parseArray(*_): Json? {
        _.position += 1;
        let items = JsonVec{};
        if (!_.consume("]")) {
            let done = false;
            while (!done) {
                let v_opt = _.parseValue();
                if (v_opt == null) return null;
                let val = v_opt.?;
                v_opt = null;
                items.push(move val);
                if (_.consume("]")) {
                    done = true;
                } else if (!_.consume(",")) {
                    return null;
                }
            }
        }
        return Json{ Array: move items };
    }

    fn parseString(*_): ByteBuf? {
        if (!_.consume("\"")) return null;
        let value = ByteBuf{};
        while (true) {
            const b_opt = _.peek();
            if (b_opt == null) return null;
            const byte = b_opt.?;
            _.position += 1;
            if (byte == '"') break;
            if (byte == '\\') {
                const e_opt = _.peek();
                if (e_opt == null) return null;
                const esc = e_opt.?;
                _.position += 1;
                const mapped: u8 = switch (esc) {
                    '"', '\\', '/' => esc,
                    'n' => '\n',
                    't' => '\t',
                    else => return null,
                };
                value.push(mapped);
            } else if (byte <= 0x1F) {
                return null;
            } else {
                value.push(byte);
            }
        }
        return move value;
    }

    fn parseNumber(*_): Json? {
        const start = _.position;
        if (b := _.peek()) { if (b == '-') _.position += 1; }
        let has_leading_zero = false;
        if (b := _.peek()) { has_leading_zero = b == '0'; }
        const d_opt = _.expectDigits();
        if (d_opt == null) return null;
        if (d_opt.? > 1 && has_leading_zero) return null;
        if (b := _.peek()) {
            if (b == '.') {
                _.position += 1;
                if (_.expectDigits() == null) return null;
            }
        }
        if (b := _.peek()) {
            if (b == 'e' || b == 'E') {
                _.position += 1;
                if (s := _.peek()) { if (s == '+' || s == '-') _.position += 1; }
                if (_.expectDigits() == null) return null;
            }
        }
        const slice = _.text[start.._.position];
        const parsed = std.fmt.parseFloat(f64, slice) catch return null;
        return Json{ Number: parsed };
    }
}

pub fn parseJson(text: []const u8): Json? {
    let parser = JsonParser{ text: text, position: 0 };
    let v_opt = parser.parseValue();
    if (v_opt == null) return null;
    parser.skipWhitespace();
    if (parser.position == text.len) {
        const val = v_opt.?;
        v_opt = null;
        return move val;
    }
    return null;
}

pub fn verifyMemoryHostSelfTest(): bool {
    const specs: [2]FileSpec = [
        FileSpec{ path: "/p/a/b/c.ts", text: "" },
        FileSpec{ path: "/p/d.ts", text: "ok" },
    ];
    let host = MemoryHost.fromFiles(specs[0..2]);
    if (!host.isDir("/") || !host.isDir("/p") || !host.isDir("/p/a") || !host.isDir("/p/a/b")) return false;
    if (!host.isFile("/p/a/b/c.ts") || host.isDir("/p/a/b/c.ts") || host.isDir("/q")) return false;
    host.addLink("/p/alias.ts", "/p/d.ts");
    const real = host.realpath("/p/alias.ts");
    if (!real.eqlBytes("/p/d.ts")) return false;
    const read_opt = host.read("/p/alias.ts");
    if (read_opt == null) return false;
    if (host.readCount("/p/d.ts") != 1) return false;
    host.addModule("node:fs", 7);
    const res = host.resolveCode(CodeRequest{ specifier: "node:fs", importer: "/p/a.ts", directory: "/p", kind: .Import, form: .Static });
    if (!res.eql(HostResolution{ Module: 7 })) return false;
    if (parseJson("{\"a\": [1, true, null]}") == null) return false;
    if (parseJson("[1,]") != null) return false;
    if (parseJson("01") != null) return false;
    return true;
}
