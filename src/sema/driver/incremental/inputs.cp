// Source: bun-v1.5.0 src/sema/driver/incremental/inputs.rs | Eco: standalone
//! What a check has read from the file system, and whether that is still so.

/// The text has to be compared.
pub const NO_STAMP: u64 = 0;
const STAMP_OF_BUNDLED: u64 = 1;
/// A second write within one tick of the file system's clock leaves the times as they are. FAT has the longest tick.
const SECONDS_PER_TICK: i64 = 2;
const USIZE_MAX: usize = 0xFFFF_FFFF_FFFF_FFFF;

pub enum CaseSensitivity: u8 { Sensitive, Insensitive }
pub enum ScriptKind: u8 { Js, Jsx, Ts, Tsx, Json, Dts }

pub struct StatInfo {
    st_mtime: i64 = 0, st_ctime: i64 = 0,
    st_mtime_nsec: i64 = 0, st_ctime_nsec: i64 = 0,
    st_size: i64 = 0, st_ino: u64 = 0,
}

pub struct VersionPair { stamp: u64, hash: u64 }
pub struct DirEntries { files: []const []const u8 = [], directories: []const []const u8 = [] }
pub struct SessionHandle { id: u64 = 0 }
pub struct ParsedFile { id: u32 = 0 }
pub struct ParsedJson { id: u32 = 0 }
pub struct ExtScriptPair { ext: []const u8 = "", kind: ScriptKind = .Js }

fn fnv1a_bytes(bytes: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of bytes) { h = (h ^ (b as u64)) *% 0x100000001b3; }
    return h;
}

fn fnv1a_u64(h: u64, v: u64): u64 {
    return (h ^ v) *% 0x100000001b3;
}

fn hash_of_stat(s: StatInfo): u64 {
    let h: u64 = 0xcbf29ce484222325;
    h = fnv1a_u64(h, @as(u64, @bitCast(s.st_mtime)));
    h = fnv1a_u64(h, @as(u64, @bitCast(s.st_ctime)));
    h = fnv1a_u64(h, @as(u64, @bitCast(s.st_mtime_nsec)));
    h = fnv1a_u64(h, @as(u64, @bitCast(s.st_ctime_nsec)));
    h = fnv1a_u64(h, @as(u64, @bitCast(s.st_size)));
    h = fnv1a_u64(h, s.st_ino);
    return h;
}

fn hash_of_entries(e: DirEntries): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (f of e.files) { h = fnv1a_u64(h, fnv1a_bytes(f)); }
    h = fnv1a_u64(h, 0xff);
    for (d of e.directories) { h = fnv1a_u64(h, fnv1a_bytes(d)); }
    return h;
}

fn ends_with_bytes(hay: []const u8, needle: []const u8): bool {
    if (hay.len < needle.len) return false;
    return std.mem.eql(u8, hay[(hay.len - needle.len)..hay.len], needle);
}

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn slice_mut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const mem = unsafe { std.heap.page_allocator.alloc(T, new_cap) } catch return;
            if (old := _.ptr) {
                if (_.len > 0) unsafe { std.mem.copyForwards(T, mem[0.._.len], old[0.._.len]); }
                unsafe { std.heap.page_allocator.free(old[0.._.cap]); }
            }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
        if (_.ptr != null) { unsafe { _.ptr.?[_.len] = item; } _.len += 1; }
    }
    ~init() {
        if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }
}

pub struct StampEntry { path: []const u8, stamp: u64 }

pub const HostIsBundledFn = *const fn ([]const u8) bool;
pub const HostStatFn = *const fn ([]const u8) StatInfo?;
pub const HostOriginFn = *const fn ([]const u8) usize;
pub const HostBoolPathFn = *const fn ([]const u8) bool;
pub const HostReadFn = *const fn ([]const u8) ([]const u8)?;
pub const HostReadSourceFn = *const fn ([]const u8) []const u8;
pub const HostRealpathFn = *const fn ([]const u8) []const u8;
pub const HostEntriesFn = *const fn ([]const u8) DirEntries;
pub const HostStandInFn = *const fn ([]const u8) ([]const u8)?;
pub const QueryPredicateFn = *const fn (Query) bool;

pub struct HostVTable {
    is_bundled_fn: HostIsBundledFn? = null,
    stat_fn: HostStatFn? = null,
    origin_fn: HostOriginFn? = null,
    is_file_fn: HostBoolPathFn? = null,
    is_dir_fn: HostBoolPathFn? = null,
    read_fn: HostReadFn? = null,
    read_source_fn: HostReadSourceFn? = null,
    realpath_fn: HostRealpathFn? = null,
    entries_fn: HostEntriesFn? = null,
    case_sens: CaseSensitivity = .Sensitive,
    single_threaded: bool = true,
    thread_count: usize = 1,

    fn is_bundled(path: []const u8): bool { if (f := _.is_bundled_fn) return f(path); return false; }
    fn stat(path: []const u8): StatInfo? { if (f := _.stat_fn) return f(path); return null; }
    fn origin(path: []const u8): usize { if (f := _.origin_fn) return f(path); return 0; }
    fn is_file(path: []const u8): bool { if (f := _.is_file_fn) return f(path); return false; }
    fn is_dir(path: []const u8): bool { if (f := _.is_dir_fn) return f(path); return false; }
    fn read(path: []const u8): ([]const u8)? { if (f := _.read_fn) return f(path); return null; }
    fn read_source(path: []const u8): []const u8 { if (f := _.read_source_fn) return f(path); return ""; }
    fn realpath(path: []const u8): []const u8 { if (f := _.realpath_fn) return f(path); return path; }
    fn entries(path: []const u8): DirEntries { if (f := _.entries_fn) return f(path); return DirEntries{}; }
}

/// Hashes of what `stat` says. The projects of a request share them. A file's is taken before its text is read.
pub struct Stamps {
    by_path: VecBuf<StampEntry> = VecBuf<StampEntry>{},
    began: i64 = 0,

    ~init() { _.by_path.~init(); }

    static fn init_with_time(began_ts: i64): Stamps {
        return Stamps{ by_path: VecBuf<StampEntry>{}, began: began_ts };
    }

    fn insert_stamp(*_, path: []const u8, stamp: u64): u64 {
        for (entry of _.by_path.slice()) {
            if (std.mem.eql(u8, entry.path, path)) return entry.stamp;
        }
        _.by_path.push(StampEntry{ path: path, stamp: stamp });
        return stamp;
    }

    fn of(*_, host: HostVTable, path: []const u8): u64 {
        if (host.is_bundled(path)) return STAMP_OF_BUNDLED;
        // Another project has emitted it into memory.
        if (host.origin(path) != 0) return NO_STAMP;
        for (entry of _.by_path.slice()) {
            if (std.mem.eql(u8, entry.path, path)) return entry.stamp;
        }
        let stamp: u64 = NO_STAMP;
        if (st := host.stat(path)) {
            const limit = _.began - SECONDS_PER_TICK;
            if (st.st_mtime < limit && st.st_ctime < limit) {
                stamp = hash_of_stat(st);
            }
        }
        return _.insert_stamp(path, stamp);
    }

    /// The stamp and the hash of the text that the file has now, given those it had. `null` if it can't be read.
    fn version(*_, host: HostVTable, path: []const u8, old: VersionPair): VersionPair? {
        const stamp = _.of(host, path);
        if (stamp == STAMP_OF_BUNDLED) return VersionPair{ stamp: STAMP_OF_BUNDLED, hash: 0 };
        if (stamp != NO_STAMP && stamp == old.stamp) return old;
        if (host.is_file(path)) {
            if (bytes := host.read(path)) {
                return VersionPair{ stamp: stamp, hash: fnv1a_bytes(bytes) };
            }
        }
        return null;
    }
}

pub enum QueryKind: u8 { Read = 0, IsFile = 1, IsDir = 2, RealPath = 3, Entries = 4 }
pub const QUERY_KIND_ALL: [5]QueryKind = [.Read, .IsFile, .IsDir, .RealPath, .Entries];

/// A question to the `Host`, other than for the text of a source file.
pub struct Query {
    path: []const u8 = "",
    kind: QueryKind = .Read,
    /// A hash, unless it's a boolean.
    answer: u64 = 0,
    /// For `QueryKind.Read`.
    stamp: u64 = 0,

    fn holds(host: HostVTable, stamps: *Stamps): bool {
        const ans: u64 = switch (_.kind) {
            .Read => {
                if (ver := stamps.version(host, _.path, VersionPair{ stamp: _.stamp, hash: _.answer })) {
                    return ver.hash == _.answer;
                }
                return _.answer == 0;
            },
            .IsFile => if (host.is_file(_.path)) 1 else 0,
            .IsDir => if (host.is_dir(_.path)) 1 else 0,
            .RealPath => fnv1a_bytes(host.realpath(_.path)),
            .Entries => hash_of_entries(host.entries(_.path)),
        };
        return ans == _.answer;
    }

    fn less_than(other: Query): bool {
        const ord = std.mem.order(u8, _.path, other.path);
        if (ord != .eq) return ord == .lt;
        const k1 = @intFromEnum(_.kind);
        const k2 = @intFromEnum(other.kind);
        if (k1 != k2) return k1 < k2;
        if (_.answer != other.answer) return _.answer < other.answer;
        return _.stamp < other.stamp;
    }
}

pub struct AskedEntry { path: []const u8, mask: u8 }

pub struct Queries {
    /// A bit for each `QueryKind`, and one for a read without a stamp.
    asked: VecBuf<AskedEntry> = VecBuf<AskedEntry>{},
    all: VecBuf<Query> = VecBuf<Query>{},

    ~init() { _.asked.~init(); _.all.~init(); }

    fn mark_bit(*_, path: []const u8, bit: u8): bool {
        const items = _.asked.slice_mut();
        for (*entry of items) {
            if (std.mem.eql(u8, entry.path, path)) {
                if ((entry.mask & bit) != 0) return false;
                entry.mask |= bit;
                return true;
            }
        }
        _.asked.push(AskedEntry{ path: path, mask: bit });
        return true;
    }

    fn into_sorted(*_, is_needed: QueryPredicateFn): VecBuf<Query> {
        let out = VecBuf<Query>{};
        for (q of _.all.slice()) {
            if (is_needed(q)) out.push(q);
        }
        let items = out.slice_mut();
        let i: usize = 1;
        while (i < items.len) : (i += 1) {
            const key = items[i];
            let j: usize = i;
            while (j > 0 && key.less_than(items[j - 1])) : (j -= 1) {
                items[j] = items[j - 1];
            }
            items[j] = key;
        }
        _.all.len = 0;
        return out;
    }
}

pub union(enum) View {
    /// The whole program is loaded, and what that asks is recorded.
    Whole: *Queries!,
    /// The source files for which this returns a text read as empty modules that begin with it.
    Without: HostStandInFn,
}

pub struct SessionPark {
    sessions: VecBuf<SessionHandle> = VecBuf<SessionHandle>{},
    ~init() { _.sessions.~init(); }
    fn push(*_, session: SessionHandle) { _.sessions.push(session); }
}

pub struct IncrementalHost {
    host: HostVTable = HostVTable{},
    stamps: *Stamps!,
    view: View,
    parked: *SessionPark!,

    fn stand_in(path: []const u8): ([]const u8)? {
        return switch (_.view) {
            .Whole _ => null,
            .Without f => f(path),
        };
    }

    fn record(kind: QueryKind, path: []const u8, stamp: u64, answer: u64) {
        let queries_ptr: *Queries! = undefined;
        switch (_.view) { .Whole q => { queries_ptr = q; }, .Without _ => return }
        const shift: u3 = if (kind == .Read && stamp == NO_STAMP) 5 else (@intFromEnum(kind) as u3);
        const bit: u8 = (@as(u8, 1)) << shift;
        unsafe {
            if (queries_ptr.mark_bit(path, bit)) {
                queries_ptr.all.push(Query{ path: path, kind: kind, answer: answer, stamp: stamp });
            }
        }
    }

    fn read(path: []const u8): ([]const u8)? {
        const stamp = unsafe { _.stamps.of(_.host, path) };
        const text = _.host.read(path);
        if (stamp != STAMP_OF_BUNDLED) {
            const eff_stamp = if (text != null) stamp else NO_STAMP;
            const ans: u64 = if (t := text) fnv1a_bytes(t) else 0;
            _.record(.Read, path, eff_stamp, ans);
        }
        return text;
    }

    fn read_source(path: []const u8): []const u8 {
        if (text := _.stand_in(path)) {
            if (ends_with_bytes(path, ".json")) return "{}";
            return if (text.len == 0) "export {};" else text;
        }
        * = unsafe { _.stamps.of(_.host, path) };
        return _.host.read_source(path);
    }

    fn origin(path: []const u8): usize {
        if (_.stand_in(path) != null) return USIZE_MAX;
        return _.host.origin(path);
    }

    fn is_file(path: []const u8): bool {
        const answer = _.host.is_file(path);
        _.record(.IsFile, path, NO_STAMP, if (answer) 1 else 0);
        return answer;
    }

    fn is_dir(path: []const u8): bool {
        const answer = _.host.is_dir(path);
        _.record(.IsDir, path, NO_STAMP, if (answer) 1 else 0);
        return answer;
    }

    fn realpath(path: []const u8): []const u8 {
        const answer = _.host.realpath(path);
        _.record(.RealPath, path, NO_STAMP, fnv1a_bytes(answer));
        return answer;
    }

    fn entries(path: []const u8): DirEntries {
        const answer = _.host.entries(path);
        _.record(.Entries, path, NO_STAMP, hash_of_entries(answer));
        return answer;
    }

    fn drop_before_the_process_ends(session: SessionHandle) {
        unsafe { _.parked.push(session); }
    }

    fn list_dir(path: []const u8): VecBuf<[]const u8> {
        const pair = _.entries(path);
        let out = VecBuf<[]const u8>{};
        for (f of pair.files) { out.push(f); }
        for (d of pair.directories) { out.push(d); }
        return out;
    }

    fn case_sensitivity(): CaseSensitivity { return _.host.case_sens; }
    fn is_single_threaded(): bool { return _.host.single_threaded; }
    fn threads(): usize { return _.host.thread_count; }
    fn ends_the_process(has_a_run: bool): bool { return has_a_run; }
    fn helpers_now(): usize? { return null; }
    fn loaded() {}
}
