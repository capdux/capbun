//! POSIX backend for `fs.watch()`.
//!
//! This is deliberately independent of `bun.Watcher` (the bundler/--watch/--hot
//! watcher). `bun.Watcher` is shaped around a module graph — its WatchItem carries
//! `options.Loader`, `*PackageJSON`, a `*bun.fs.FileSystem`, and on Windows is pinned
//! to `top_level_dir`. None of that applies to `fs.watch()`, and routing `fs.watch()`
//! through it required a 1k-line shim (the old version of this file) full of
//! lock-ordering workarounds, a WorkPool directory crawler, and a bolted-on FSEvents
//! side-channel.
//!
//! The Windows backend (`win_watcher.zig`, libuv `uv_fs_event`) never went through
//! `bun.Watcher` and is a quarter of the size; this file gives Linux/macOS/FreeBSD
//! the same shape:
//!
//!   PathWatcherManager        process-global, lazy, owns the OS resource
//!     ├─ Linux:   one inotify fd + one reader thread, wd → PathWatcher map
//!     ├─ macOS:   delegates to fs_events.zig (one CFRunLoop thread, one FSEventStream)
//!     └─ FreeBSD: one kqueue fd + one reader thread, fd → PathWatcher map
//!
//!   PathWatcher               one per unique (realpath, recursive) — deduped
//!     └─ handlers[]           the JS FSWatcher contexts sharing this watch
//!
//! A second `fs.watch()` on the same path returns the existing PathWatcher with a
//! new handler appended. `detach()` removes a handler; the last one out tears down
//! the OS watch.

import bun from "bun";
import INotifyWatcher from "../../watcher/INotifyWatcher.zig";
const Environment = bun.Environment;
const Mutex = bun.Mutex;
const Output = bun.Output;

const jsc = bun.jsc;
const VirtualMachine = jsc.VirtualMachine;

const FSWatcher = bun.jsc.Node.fs.Watcher;
const Event = FSWatcher.Event;
const onPathUpdateFn = FSWatcher.onPathUpdate;
const onUpdateEndFn = FSWatcher.onUpdateEnd;

/// Process-global manager. Created on first `fs.watch()`, never destroyed (matches
/// the FSEvents loop and Windows libuv loop lifetimes).
let default_manager: (*PathWatcherManager)? = null;
let default_manager_mutex: bun.Mutex = {};

const log = Output.scoped(.@"fs.watch", .hidden);

pub struct PathBufferGuard<T> {
    buf: T,
    ~init() {
        bun.path_buffer_pool.put(_.buf);
    }
}

pub struct CloseGuard<T> {
    fd: T,
    ~init() {
        _.fd.close();
    }
}

pub struct DeinitWithAllocGuard<T> {
    ptr: *T!,
    alloc: std.mem.Allocator,
    ~init() {
        _.ptr.deinit(_.alloc);
    }
}

pub struct MutexGuard {
    mutex: *bun.Mutex!,
    ~init() {
        _.mutex.unlock();
    }
}

pub struct PathWatcherManager {
    /// Guards `watchers` and all per-platform dispatch maps. The reader thread holds
    /// this while dispatching, so `detach()` on the JS thread cannot free a PathWatcher
    /// mid-emit. A single lock here replaces the three interacting mutexes of the old
    /// design.
    mutex: bun.Mutex = {},

    /// Dedup map: dedup key → PathWatcher. The key is the resolved path with a one-byte
    /// suffix encoding `recursive` (so `fs.watch(p)` and `fs.watch(p, {recursive:true})`
    /// don't share — they want different OS registrations on every platform).
    watchers: bun.StringArrayHashMapUnmanaged(*PathWatcher) = {},

    /// Platform-specific state (inotify fd / kqueue fd + dispatch maps + thread).
    /// On macOS this is empty — FSEvents owns its own thread via `fs_events.zig`.
    platform: Platform = {},

    static fn get(): bun.sys.Maybe(*PathWatcherManager) {
        // No unlocked fast path: `default_manager` is a plain global and an unsynchronized
        // read here would be textbook broken DCLP (a concurrent Worker's first `fs.watch()`
        // on ARM64 could observe the non-null pointer before `m.* = .{}` is visible and
        // lock a garbage `m.mutex`). `get()` runs once per `fs.watch()` call; the mutex is
        // uncontended after initialization.
        default_manager_mutex.lock();
        const _manager_lock = MutexGuard{ mutex: unsafe { &default_manager_mutex } };
        if (m := default_manager) return { result: m };

        const m = bun.handleOom(bun.default_allocator.create(PathWatcherManager));
        m.* = {};
        switch (Platform.init(m)) {
            .err e => {
                bun.default_allocator.destroy(m);
                return { err: e };
            },
            .result => {},
        }
        default_manager = m;
        return { result: m };
    }

    /// Build the dedup key into `buf`. Not null-terminated; only used as a hashmap key.
    static fn makeKey(buf: []u8, resolved_path: []const u8, recursive: bool): []const u8 {
        @memcpy(buf[0..resolved_path.len], resolved_path);
        buf[resolved_path.len] = if (recursive) @as(u8, 'R') else @as(u8, 'N');
        return buf[0 .. resolved_path.len + 1];
    }

    /// Remove `watcher` from the dedup map. Caller holds `mutex`.
    fn unlinkWatcherLocked(*_, watcher: *PathWatcher) {
        if (i := std.mem.indexOfScalar(*PathWatcher, _.watchers.values(), watcher)) {
            bun.default_allocator.free(_.watchers.keys()[i]);
            _.watchers.swapRemoveAt(i);
        }
    }
}

type CtxPtr = *!;

pub enum _EventType {
    rename,
    change,

    static fn toEvent(event_type: _EventType, path: FSWatcher.EventPathString): Event {
        return switch (event_type) {
            inline else => |t| @unionInit(Event, @tagName(t), path),
        };
    }
}

pub struct _ChangeEvent {
    hash: u64 = 0,
    event_type: _EventType = .change,
    timestamp: i64 = 0,

    fn shouldEmit(*_, hash: u64, timestamp: i64, event_type: _EventType): bool {
        const time_diff = timestamp - _.timestamp;
        if ((_.timestamp == 0 || time_diff > 1) ||
            _.event_type != event_type || _.hash != hash)
        {
            _.timestamp = timestamp;
            _.event_type = event_type;
            _.hash = hash;
            return true;
        }
        return false;
    }
}

pub struct PathWatcher {
    manager: (*PathWatcherManager)?,

    /// Canonical absolute path (realpath of the user-supplied path). Owned.
    path: [:0]const u8,
    recursive: bool,
    is_file: bool,

    /// JS `FSWatcher` contexts sharing this OS watch. Each gets its own ChangeEvent
    /// for per-handler duplicate suppression (same as win_watcher.zig). Guarded by
    /// `manager.mutex` on all platforms — every emit path (inotify/kqueue reader
    /// threads and the Darwin FSEvents callback) holds it while iterating, so
    /// attach/detach can never race with dispatch.
    handlers: std.AutoArrayHashMapUnmanaged(CtxPtr, ChangeEvent) = {},

    /// Per-platform per-watch state (inotify wds, kqueue fds, or the FSEventsWatcher).
    platform: Platform.Watch = {},

    pub const new = bun.TrivialNew(PathWatcher);

    pub const EventType = _EventType;

    /// Per-handler duplicate suppression.
    ///
    /// The predicate is intentionally identical to `win_watcher.zig` and the old
    /// `path_watcher.zig` so POSIX and Windows agree on which bursts are coalesced.
    /// It suppresses only when, within the same millisecond, *both* the hash and
    /// the event type match the previous emission — arguably too aggressive, but
    /// changing it here would diverge from Windows; fixing all three together is
    /// a separate change.
    pub const ChangeEvent = _ChangeEvent;

    pub const Callback = fn (ctx: *!?, event: Event, is_file: bool);
    pub const UpdateEndCallback = fn (ctx: *!?);

    /// Called from the platform reader thread with `manager.mutex` held.
    /// `rel_path` is borrowed — `onPathUpdatePosix` dupes it before enqueuing.
    fn emit(*_, event_type: EventType, rel_path: []const u8, is_file: bool) {
        const timestamp = std.time.milliTimestamp();
        const hash = bun.hash(rel_path);
        const values = _.handlers.values();
        const keys = _.handlers.keys();
        let i: usize = 0;
        while (i < values.len) : (i += 1) {
            const ctx = keys[i];
            const last = &values[i];
            if (last.shouldEmit(hash, timestamp, event_type)) {
                onPathUpdateFn(ctx, event_type.toEvent(rel_path), is_file);
            }
        }
    }

    fn emitUnsuppressed(*_, event_type: EventType, rel_path: []const u8, is_file: bool) {
        for (ctx of _.handlers.keys()) {
            onPathUpdateFn(ctx, event_type.toEvent(rel_path), is_file);
        }
    }

    fn emitError(*_, e: bun.sys.Error, close: bool) {
        for (ctx of _.handlers.keys()) {
            onPathUpdateFn(ctx, .{ .@"error" = .{ .err = e, .close = close } }, false);
        }
    }

    fn emitOverflow(*_) {
        for (ctx of _.handlers.keys()) {
            onPathUpdateFn(ctx, .{ .no_filename = .change }, false);
        }
    }

    /// Signals end-of-batch so `FSWatcher` can flush its queued events to the JS thread.
    /// Caller holds `manager.mutex`.
    fn flush(*_) {
        for (ctx of _.handlers.keys()) {
            onUpdateEndFn(ctx);
        }
    }

    /// JS-thread entry point from `FSWatcher.detach()`. Removes one handler; if it was
    /// the last, tears down the OS watch and frees.
    ///
    /// All bookkeeping (handlers, dedup map, platform dispatch maps) happens under
    /// `manager.mutex` in one critical section so a concurrent `watch()` from another
    /// Worker cannot observe a zero-handler PathWatcher still present in the dedup map.
    ///
    /// On macOS the FSEvents unregister happens *after* releasing `manager.mutex`:
    /// `FSEventsWatcher.deinit()` takes the FSEvents loop mutex, and the CF thread's
    /// `_events_cb` holds that mutex while calling into `onFSEvent` (which takes
    /// `manager.mutex`). Holding both here would be AB/BA with the CF thread. Once
    /// `fse.deinit()` returns, `_events_cb` has released the loop mutex and nulled our
    /// slot, so no further callbacks will fire and `destroy()` is safe.
    fn detach(*_, ctx: *!) {
        if (_.manager == null) {
            * = _.handlers.swapRemove(ctx);
            if (_.handlers.count() == 0) _.destroy();
            return;
        }
        const manager = _.manager.?;

        manager.mutex.lock();
        * = _.handlers.swapRemove(ctx);
        if (_.handlers.count() > 0) {
            manager.mutex.unlock();
            return;
        }

        // Last handler gone — make this watcher unreachable before dropping the lock.
        manager.unlinkWatcherLocked(_);
        _.manager = null;
        if (comptime !Environment.isMac) {
            Platform.removeWatch(manager, _);
        }
        manager.mutex.unlock();

        if (comptime Environment.isMac) {
            // Takes fsevents_loop.mutex; must not hold manager.mutex (see doc comment).
            Platform.removeWatch(manager, _);
        }
        _.destroy();
    }

    fn destroy(*_) {
        _.handlers.deinit(bun.default_allocator);
        Platform.Watch.deinit(&_.platform);
        bun.default_allocator.free(_.path);
        bun.destroy(_);
    }
}

pub fn watch(
    vm: *VirtualMachine,
    path: [:0]const u8,
    recursive: bool,
    comptime callback: PathWatcher.Callback,
    comptime updateEnd: PathWatcher.UpdateEndCallback,
    ctx: *!,
): bun.sys.Maybe(*PathWatcher) {
    // The callback/updateEnd are comptime so the emit path can call them directly
    // without an indirect-call-per-event; assert they're what node_fs_watcher passes.
    comptime bun.assert(callback == onPathUpdateFn);
    comptime bun.assert(updateEnd == onUpdateEndFn);
    * = vm;

    const manager = switch (PathWatcherManager.get()) {
        .err e => return { err: e },
        .result m => m,
    };

    // Resolve to a canonical path so `fs.watch("./x")` and `fs.watch("/abs/x")` dedup;
    // FSEvents reports events by realpath so macOS needs this for prefix matching too.
    //
    // Open with O_PATH|O_DIRECTORY first and retry without O_DIRECTORY on ENOTDIR —
    // that tells us file-vs-dir without a separate stat, follows symlinks, and the
    // resulting fd feeds `getFdPath` for the realpath. One or two syscalls instead
    // of lstat + open + (stat) in the old code. `O.PATH` is 0 on macOS (degrades to
    // O_RDONLY, which is what F_GETPATH needs anyway).
    let resolve_buf = bun.path_buffer_pool.get();
    const _resolve_buf_guard = PathBufferGuard<@TypeOf(resolve_buf)>{ buf: resolve_buf };
    let is_file = false;
    let probe_fd: bun.FD = undefined;
    switch (bun.sys.open(path, bun.O.PATH | bun.O.DIRECTORY | bun.O.CLOEXEC, 0)) {
        .result f => {
            probe_fd = f;
        },
        .err e => {
            if (e.getErrno() == .NOTDIR) {
                is_file = true;
                switch (bun.sys.open(path, bun.O.PATH | bun.O.CLOEXEC, 0)) {
                    .result f => {
                        probe_fd = f;
                    },
                    .err e2 => return { err: e2.withoutPath() },
                }
            } else {
                return { err: e.withoutPath() };
            }
        },
    }
    const _probe_fd_guard = CloseGuard<bun.FD>{ fd: probe_fd };
    const resolved: [:0]const u8 = switch (bun.sys.getFdPath(probe_fd, resolve_buf)) {
        .err => path, // fall back to the caller's path; best effort
        .result r => brk: {
            resolve_buf[r.len] = 0;
            break :brk resolve_buf[0..r.len :0];
        },
    };

    const key_buf = bun.path_buffer_pool.get();
    const _key_buf_guard = PathBufferGuard<@TypeOf(key_buf)>{ buf: key_buf };
    const key = PathWatcherManager.makeKey(key_buf, resolved, recursive);

    manager.mutex.lock();

    const gop = bun.handleOom(manager.watchers.getOrPut(bun.default_allocator, key));
    if (gop.found_existing) {
        const existing = gop.value_ptr.*;
        bun.handleOom(existing.handlers.put(bun.default_allocator, ctx, {}));
        manager.mutex.unlock();
        return { result: existing };
    }

    // New watcher: own the key and path.
    gop.key_ptr.* = bun.handleOom(bun.default_allocator.dupe(u8, key));
    const watcher = PathWatcher.@"new"(.{
        .manager = manager,
        .path = bun.handleOom(bun.default_allocator.dupeZ(u8, resolved)),
        .recursive = recursive,
        .is_file = is_file,
    });
    bun.handleOom(watcher.handlers.put(bun.default_allocator, ctx, {}));
    gop.value_ptr.* = watcher;

    // Linux/FreeBSD: `addWatch` mutates the platform dispatch maps (wd_map/entries)
    // which live under `manager.mutex`, so call it while still locked.
    //
    // macOS: `addWatch` calls `FSEvents.watch()` which takes the FSEvents loop mutex.
    // The CF thread holds that mutex while calling `onFSEvent`, which in turn takes
    // `manager.mutex`. To keep lock order one-way (fsevents → manager), release ours
    // first. Another Worker's `watch()` finding this PathWatcher in the interim is
    // fine — it just appends a handler; events won't deliver until the FSEventStream
    // is scheduled anyway.
    if (comptime !Environment.isMac) {
        if (e := Platform.addWatch(manager, watcher).asErr()) {
            // Still under the same lock as the map insertion, so no other thread
            // can have observed `watcher` yet — unconditional destroy is safe.
            manager.unlinkWatcherLocked(watcher);
            manager.mutex.unlock();
            watcher.manager = null;
            watcher.destroy();
            // `Linux.addOne` builds the error with `.path = watcher.path`, which we
            // just freed; strip it like every other return in this function.
            return { err: e.withoutPath() };
        }
        manager.mutex.unlock();
        return { result: watcher };
    }

    manager.mutex.unlock();

    if (e := Platform.addWatch(manager, watcher).asErr()) {
        // `watcher` was visible in the dedup map while we were unlocked above; a
        // concurrent Worker's `fs.watch()` on the same path may have attached a
        // handler and already returned `watcher` to its caller. Only destroy if
        // ours was the last handler; otherwise surface the error to the survivors
        // and leave `watcher.manager` set so their `detach()` takes the locked path
        // (→ `unlinkWatcherLocked` no-ops, `removeWatch` no-ops on null `fsevents`,
        // then frees). Never free memory another thread holds.
        manager.mutex.lock();
        manager.unlinkWatcherLocked(watcher);
        * = watcher.handlers.swapRemove(ctx);
        if (watcher.handlers.count() > 0) {
            watcher.emitError(e, true);
            watcher.flush();
            manager.mutex.unlock();
            return { err: e.withoutPath() };
        }
        watcher.manager = null;
        manager.mutex.unlock();
        watcher.destroy();
        return { err: e.withoutPath() };
    }
    return { result: watcher };
}

// --------------------------------------------------------------------------------------
// Platform backends
// --------------------------------------------------------------------------------------

/// Shared recursive directory walk for Linux and Kqueue: open `abs_dir`, iterate,
/// and for every entry call `cb` with (abs, rel, is_file); recurse into
/// subdirectories. When `dirs_only`, non-directory entries are skipped entirely
/// (inotify delivers file events on the parent dir's wd so we only need a watch
/// per directory; kqueue needs an fd per file too). Best-effort — an unreadable
/// subdirectory just stops that branch (matches Node). Uses `bun.sys` /
/// `bun.DirIterator` / `bun.path` throughout; no std.fs.
fn joinZBufSpill(buf: []u8, spill: *std.ArrayListUnmanaged(u8), parts: []const []const u8): [:0]const u8 {
    let upper: usize = 2;
    for (p of parts) {
        upper += p.len + 1;
    }
    if (upper <= buf.len) {
        return bun.path.joinZBuf(buf, parts, .posix);
    }
    spill.clearRetainingCapacity();
    bun.handleOom(spill.ensureTotalCapacity(bun.default_allocator, upper));
    return bun.path.joinZBuf(spill.allocatedSlice(), parts, .posix);
}

struct _WalkLevel { start: usize, next: usize, abs_len: usize, rel_len: usize }

fn walkReadDir(abs_dir: [:0]const u8, abs_len: usize, rel_len: usize, comptime dirs_only: bool, pending: *std.ArrayListUnmanaged(u8), levels: *std.ArrayListUnmanaged(_WalkLevel)) {
    let dfd: bun.FD = undefined;
    switch (bun.sys.open(abs_dir, bun.O.RDONLY | bun.O.DIRECTORY | bun.O.CLOEXEC, 0)) {
        .err => { return; },
        .result f => { dfd = f; },
    }
    const _dfd_guard = CloseGuard<bun.FD>{ fd: dfd };
    let it = bun.DirIterator.iterate(dfd, bun.DirIterator.PathType.u8);
    const alloc = bun.default_allocator;
    const start = pending.items.len;
    while (true) {
        switch (it.next()) {
            .err => { break; },
            .result opt => {
                if (entry := opt) {
                    const child_is_file = entry.kind != .directory;
                    if (dirs_only && child_is_file) continue;
                    const name = entry.name.slice();
                    if (name.len == 0) continue;
                    bun.handleOom(pending.append(alloc, if (child_is_file) @as(u8, 1) else @as(u8, 0)));
                    bun.handleOom(pending.appendSlice(alloc, name));
                    bun.handleOom(pending.append(alloc, 0));
                } else { break; }
            },
        }
    }
    if (pending.items.len > start) {
        bun.handleOom(levels.append(alloc, _WalkLevel{ start: start, next: start, abs_len: abs_len, rel_len: rel_len }));
    }
}

fn walkSubtree(abs_dir: [:0]const u8, rel_dir: []const u8, comptime dirs_only: bool, ctx: auto, comptime cb: fn (ctx: @TypeOf(ctx), abs: [:0]const u8, rel: []const u8, is_file: bool) void) {
    const alloc = bun.default_allocator;
    let abs: std.ArrayListUnmanaged(u8) = {};
    defer abs.deinit(alloc);
    let rel: std.ArrayListUnmanaged(u8) = {};
    defer rel.deinit(alloc);
    let pending: std.ArrayListUnmanaged(u8) = {};
    defer pending.deinit(alloc);
    let levels: std.ArrayListUnmanaged(_WalkLevel) = {};
    defer levels.deinit(alloc);

    bun.handleOom(abs.appendSlice(alloc, abs_dir));
    bun.handleOom(rel.appendSlice(alloc, rel_dir));
    walkReadDir(abs_dir, abs.items.len, rel.items.len, dirs_only, &pending, &levels);

    while (levels.items.len > 0) {
        const li = levels.items.len - 1;
        const lvl = levels.items[li];
        if (lvl.next == pending.items.len) {
            pending.shrinkRetainingCapacity(lvl.start);
            * = levels.pop();
            continue;
        }
        const rec = pending.items[lvl.next..];
        const is_file = rec[0] != 0;
        const name_buf = rec[1..];
        const name_len = std.mem.indexOfScalar(u8, name_buf, 0) orelse name_buf.len;
        const name = name_buf[0..name_len];
        levels.items[li].next += 1 + name_len + 1;

        abs.shrinkRetainingCapacity(lvl.abs_len);
        if (abs.items.len > 0 && abs.items[abs.items.len - 1] != '/') bun.handleOom(abs.append(alloc, '/'));
        bun.handleOom(abs.appendSlice(alloc, name));
        const new_abs_len = abs.items.len;
        bun.handleOom(abs.append(alloc, 0));
        const child_abs: [:0]const u8 = abs.items[0 .. new_abs_len :0];

        rel.shrinkRetainingCapacity(lvl.rel_len);
        if (rel.items.len > 0) bun.handleOom(rel.append(alloc, '/'));
        bun.handleOom(rel.appendSlice(alloc, name));

        cb(ctx, child_abs, rel.items, is_file);
        if (!is_file) walkReadDir(child_abs, new_abs_len, rel.items.len, dirs_only, &pending, &levels);
    }
}

struct _WindowsWatch {
    fn deinit(*_) {}
}

struct _WindowsPlatform {
    pub const Watch = _WindowsWatch;
    static fn init(_: *PathWatcherManager): bun.sys.Maybe(void) {
        return { err: { errno: @intFromEnum(bun.sys.E.NOTSUP), syscall: .watch } };
    }
    static fn addWatch(_: *PathWatcherManager, _: *PathWatcher): bun.sys.Maybe(void) {
        return { err: { errno: @intFromEnum(bun.sys.E.NOTSUP), syscall: .watch } };
    }
    static fn removeWatch(_: *PathWatcherManager, _: *PathWatcher) {}
}

const Platform = switch (Environment.os) {
    .linux => Linux,
    .mac => Darwin,
    .freebsd => Kqueue,
    // win_watcher.zig imports PathWatcher.EventType from this file, so this type must
    // resolve on Windows even though none of the code paths run. The stub keeps the
    // struct fields typed while the actual Windows backend lives in win_watcher.zig.
    .windows => _WindowsPlatform,
    .wasm => @compileError("unsupported"),
};

struct _LinuxWdOwner {
    watcher: *PathWatcher,
    /// Path of the watched directory/file relative to `watcher.path`. Empty for
    /// the root. Owned; freed when this owner is removed from the wd.
    subpath: [:0]const u8,
}

pub struct _LinuxWatch {
    /// All wds belonging to this PathWatcher (one for a file/non-recursive dir,
    /// many for a recursive dir).
    wds: std.ArrayListUnmanaged(i32) = {},

    fn deinit(*_) {
        _.wds.deinit(bun.default_allocator);
    }
}

struct _LinuxWalkCtx {
    m: *PathWatcherManager, w: *PathWatcher, first_err: *((bun.sys.Error)?)!,
    static fn f(ctx: _LinuxWalkCtx, abs: [:0]const u8, rel: []const u8, _: bool) {
        if (e := Linux.addOne(ctx.m, ctx.w, abs, rel).asErr()) { unsafe { if (ctx.first_err.* == null) ctx.first_err.* = e.clone(bun.default_allocator); } }
    }
}

struct _LinuxCreateCtx {
    m: *PathWatcherManager, w: *PathWatcher, first_err: *((bun.sys.Error)?)!,
    static fn f(ctx: _LinuxCreateCtx, abs: [:0]const u8, entry_rel: []const u8, entry_is_file: bool) {
        if (!entry_is_file) {
            if (e := Linux.addOne(ctx.m, ctx.w, abs, entry_rel).asErr()) { unsafe { if (ctx.first_err.* == null) ctx.first_err.* = e.clone(bun.default_allocator); } }
        }
        ctx.w.emit(.rename, entry_rel, entry_is_file);
    }
}

/// Linux: one inotify fd, one blocking reader thread, wd → {PathWatcher, subpath} map.
/// Recursive watches are implemented by walking the tree at subscribe time and adding
/// a wd per directory, then adding new subdirectories as they appear (IN_CREATE|IN_ISDIR).
struct Linux {
    fd: bun.FD = bun.invalid_fd,
    running: std.atomic.Value(bool) = .init(true),
    /// wd → list of owners. `inotify_add_watch` returns the same wd for the same
    /// inode on a given inotify fd, so two PathWatchers whose roots overlap (e.g.
    /// a recursive watch on `/a` plus a watch on `/a/sub`) end up sharing a wd. Each
    /// owner gets its own subpath so the event can be reported relative to the right
    /// root, and `inotify_rm_watch` is only issued when the last owner detaches.
    wd_map: std.AutoHashMapUnmanaged(i32, std.ArrayListUnmanaged(WdOwner)) = {},

    const WdOwner = _LinuxWdOwner;

    pub const Watch = _LinuxWatch;

    const IN = std.os.linux.IN;
    const watch_file_mask: u32 = IN.MODIFY | IN.ATTRIB | IN.MOVE_SELF | IN.DELETE_SELF;
    const watch_dir_mask: u32 = IN.MODIFY | IN.ATTRIB | IN.CREATE | IN.DELETE | IN.DELETE_SELF |
        IN.MOVED_FROM | IN.MOVED_TO | IN.MOVE_SELF | IN.ONLYDIR;

    static fn init(manager: *PathWatcherManager): bun.sys.Maybe(void) {
        const rc = bun.sys.syscall.inotify_init1(IN.CLOEXEC);
        if (e := bun.sys.Maybe(void).errnoSys(rc, .watch)) return e;
        manager.platform.fd = .fromNative(@intCast(rc));
        // The manager is process-global and never torn down, so the reader thread is
        // a daemon — detach it instead of stashing a handle we'd never join.
        let thread = std.Thread.spawn(.{}, threadMain, .{ manager }) catch {
            manager.platform.fd.close();
            return { err: { errno: @intFromEnum(bun.sys.E.NOMEM), syscall: .watch } };
        };
        thread.detach();
        return .success;
    }

    /// Caller holds `manager.mutex`.
    static fn addWatch(manager: *PathWatcherManager, watcher: *PathWatcher): bun.sys.Maybe(void) {
        switch (addOne(manager, watcher, watcher.path, "")) {
            .err e => return { err: e },
            .result => {},
        }
        if (watcher.recursive && !watcher.is_file) {
            if (e := walkAndAdd(manager, watcher, watcher.path, "")) {
                let err_mut = e; defer err_mut.deinit();
                watcher.emitError(err_mut, false);
                watcher.flush();
            }
        }
        return .success;
    }

    /// Add a single inotify watch and record ownership. Caller holds `manager.mutex`.
    static fn addOne(
        manager: *PathWatcherManager,
        watcher: *PathWatcher,
        abs_path: [:0]const u8,
        subpath: []const u8,
    ): bun.sys.Maybe(void) {
        const plat = &manager.platform;
        const mask: u32 = if (watcher.is_file && subpath.len == 0) watch_file_mask else watch_dir_mask;
        const rc = bun.sys.syscall.inotify_add_watch(plat.fd.cast(), abs_path, mask);
        if (e := bun.sys.Maybe(void).errnoSysP(rc, .watch, abs_path)) {
            // ENOTDIR/ENOENT during a recursive walk just means we raced; skip.
            if (subpath.len > 0) {
                const err_no = e.err.getErrno();
                if (err_no == .NOENT || err_no == .NOTDIR) return .success;
            }
            return e;
        }
        const wd: i32 = @intCast(rc);
        const gop = bun.handleOom(plat.wd_map.getOrPut(bun.default_allocator, wd));
        if (!gop.found_existing) gop.value_ptr.* = {};
        // This wd may already have this watcher as an owner:
        //   - IN_CREATE raced the initial walk (same subpath → the reassign is a no-op)
        //   - a subdirectory was *renamed* within the tree: IN_MOVED_TO re-adds it,
        //     inotify returns the same wd (it watches by inode), and the cached subpath
        //     is now stale. Overwrite so later events under the moved dir report the
        //     new name. `walkAndAdd` never follows symlinks (`entry.kind == .directory`,
        //     not `.sym_link`), so this can't pick a longer alias via a cycle.
        for (*o of gop.value_ptr.items) {
            if (o.watcher == watcher) {
                if (!bun.strings.eql(o.subpath, subpath)) {
                    const old = o.subpath;
                    o.subpath = bun.handleOom(bun.default_allocator.dupeZ(u8, subpath));
                    bun.default_allocator.free(old);
                }
                return .success;
            }
        }
        bun.handleOom(gop.value_ptr.append(bun.default_allocator, {
            watcher: watcher,
            subpath: bun.handleOom(bun.default_allocator.dupeZ(u8, subpath)),
        }));
        bun.handleOom(watcher.platform.wds.append(bun.default_allocator, wd));
        log("inotify_add_watch({s}) → wd={d} sub='{s}' owners={d}", .{ abs_path, wd, subpath, gop.value_ptr.items.len });
        return .success;
    }

    /// Best-effort recursive directory walk. inotify watches are per-directory (events
    /// for files arrive on their parent's wd), so only descend into subdirectories.
    static fn walkAndAdd(manager: *PathWatcherManager, watcher: *PathWatcher, abs_dir: [:0]const u8, rel_dir: []const u8): (bun.sys.Error)? {
        let first_err: (bun.sys.Error)? = null;
        const walk_ctx = _LinuxWalkCtx{ m: manager, w: watcher, first_err: unsafe { &first_err } };
        walkSubtree(abs_dir, rel_dir, true, walk_ctx, _LinuxWalkCtx.f);
        return first_err;
    }

    /// Caller holds `manager.mutex`. Drops this watcher's ownership of each of its
    /// wds; only issues `inotify_rm_watch` once a wd has no remaining owners.
    static fn removeWatch(manager: *PathWatcherManager, watcher: *PathWatcher) {
        const plat = &manager.platform;
        for (wd of watcher.platform.wds.items) {
            if (owners := plat.wd_map.getPtr(wd)) {
                let j: usize = 0;
                while (j < owners.items.len) {
                    if (owners.items[j].watcher == watcher) {
                        bun.default_allocator.free(owners.items[j].subpath);
                        * = owners.swapRemove(j);
                    } else j += 1;
                }
                if (owners.items.len == 0) {
                    owners.deinit(bun.default_allocator);
                    * = plat.wd_map.remove(wd);
                    * = bun.sys.syscall.inotify_rm_watch(plat.fd.cast(), wd);
                }
            }
        }
        watcher.platform.wds.clearRetainingCapacity();
    }

    /// The kernel `struct inotify_event` header. Shared with the bundler watcher;
    /// field naming there is `watch_descriptor` / `name_len`.
    const InotifyEvent = INotifyWatcher.Event;

    static fn threadMain(manager: *PathWatcherManager) {
        Output.Source.configureNamedThread("fs.watch");
        const plat = &manager.platform;
        // Large enough for a burst of events; inotify guarantees whole events per read.
        const inotify_buf_size = 64 * 1024;
        @align(@alignOf(InotifyEvent)) let buf: [inotify_buf_size]u8 = undefined;
        let path_buf: bun.PathBuffer = undefined;
        let rel_spill: std.ArrayListUnmanaged(u8) = {};
        defer rel_spill.deinit(bun.default_allocator);

        while (plat.running.load(.acquire)) {
            const rc = bun.sys.syscall.read(plat.fd.cast(), &buf, buf.len);
            switch (bun.sys.getErrno(rc)) {
                .SUCCESS => {},
                .AGAIN, .INTR => continue,
                else => |errno| {
                    // Fatal: surface to every watcher, then exit the thread.
                    const e: bun.sys.Error = {
                        errno: @truncate(@intFromEnum(errno)),
                        syscall: .read,
                    };
                    manager.mutex.lock();
                    for (w of manager.watchers.values()) {
                        w.emitError(e, true);
                        w.flush();
                    }
                    manager.mutex.unlock();
                    return;
                },
            }
            const n: usize = @intCast(rc);
            if (n == 0) continue;

            manager.mutex.lock();
            // Track which PathWatchers got at least one event so we flush() each once.
            let touched: std.AutoArrayHashMapUnmanaged(*PathWatcher, void) = {};
            const _touched_guard = DeinitWithAllocGuard<@TypeOf(touched)>{ ptr: unsafe { &touched }, alloc: bun.default_allocator };

            let i: usize = 0;
            while (i < n) {
                const ev: *align(1) const InotifyEvent = unsafe { @ptrCast(buf[i..].ptr) };
                i += @sizeOf(InotifyEvent) + ev.name_len;
                const wd = ev.watch_descriptor;

                if ((ev.mask & IN.Q_OVERFLOW) != 0) {
                    for (w of manager.watchers.values()) {
                        w.emitOverflow();
                        const empty_void: void = undefined;
                        bun.handleOom(touched.put(bun.default_allocator, w, empty_void));
                    }
                    continue;
                }

                // Kernel retired this wd (rm_watch, or the watched inode is gone).
                if ((ev.mask & IN.IGNORED) != 0) {
                    if (owners := plat.wd_map.getPtr(wd)) {
                        for (o of owners.items) {
                            const w = o.watcher;
                            if (o.subpath.len == 0 && (w.is_file || !w.recursive)) {
                                w.emitUnsuppressed(.rename, bun.path.basename(w.path), w.is_file);
                                * = bun.handleOom(touched.getOrPut(bun.default_allocator, w));
                            }
                            bun.default_allocator.free(o.subpath);
                            if (idx := std.mem.indexOfScalar(i32, w.platform.wds.items, wd)) {
                                * = w.platform.wds.swapRemove(idx);
                            }
                        }
                        owners.deinit(bun.default_allocator);
                        * = plat.wd_map.remove(wd);
                    }
                    continue;
                }

                if (plat.wd_map.getPtr(wd) == null) continue;

                const name: []const u8 = if (ev.name_len > 0) name_blk: {
                    const name_ptr: [*:0]const u8 = unsafe { @ptrCast(buf[i - ev.name_len ..].ptr) };
                    break :name_blk bun.sliceTo(name_ptr, 0);
                } else "";

                const is_dir_child = (ev.mask & IN.ISDIR) != 0;
                const event_type: PathWatcher.EventType = if ((ev.mask &
                    (IN.CREATE | IN.DELETE | IN.DELETE_SELF | IN.MOVE_SELF | IN.MOVED_FROM | IN.MOVED_TO)) != 0)
                    .rename
                else
                    .change;

                // Dispatch to every owner of this wd. The recursive branch below calls
                // `addOne`/`walkAndAdd`, which insert into `wd_map` via `getOrPut` and
                // may rehash — that would invalidate any pointer into the map's value
                // storage. Re-fetch the owners list by key each iteration rather than
                // caching `getPtr(wd)` across the loop.
                let oi: usize = 0;
                while (true) : (oi += 1) {
                    const owners_opt = plat.wd_map.getPtr(wd);
                    if (owners_opt == null) break;
                    const owners = owners_opt.?;
                    if (oi >= owners.items.len) break;
                    const owner = owners.items[oi];
                    const watcher = owner.watcher;
                    // `owner.subpath` is heap-owned by the entry and stays valid across a
                    // rehash (only the ArrayList header moves), so copying it out here is
                    // not required.

                    // Build the path relative to this owner's root.
                    const rel: []const u8 = if (watcher.is_file || (owner.subpath.len == 0 && name.len == 0 && !watcher.recursive))
                        bun.path.basename(watcher.path)
                    else if (owner.subpath.len == 0)
                        name
                    else if (name.len == 0)
                        owner.subpath
                    else
                        joinZBufSpill(&path_buf, &rel_spill, &[ owner.subpath, name ]);

                    watcher.emit(event_type, rel, !is_dir_child && !(((ev.mask & (IN.DELETE_SELF | IN.MOVE_SELF)) != 0) && !watcher.is_file));
                    * = bun.handleOom(touched.getOrPut(bun.default_allocator, watcher));

                    // Recursive: a new directory appeared under this owner's tree —
                    // start watching it so future events inside it are delivered.
                    // This is what makes `{recursive: true}` track structure changes
                    // after the initial crawl (#15939/#15085).
                    if (watcher.recursive && is_dir_child && ((ev.mask & (IN.CREATE | IN.MOVED_TO)) != 0) && name.len > 0) {
                        const abs_buf = bun.path_buffer_pool.get();
                        const _abs_buf_guard = PathBufferGuard<@TypeOf(abs_buf)>{ buf: abs_buf };
                        let abs_spill: std.ArrayListUnmanaged(u8) = {};
                        defer abs_spill.deinit(bun.default_allocator);
                        const child_abs = joinZBufSpill(abs_buf, &abs_spill, &[ watcher.path, owner.subpath, name ]);
                        // These may rehash `wd_map`; `owners` is re-fetched next iteration.
                        let add_err: (bun.sys.Error)? = if (e := addOne(manager, watcher, child_abs, rel).asErr()) e.clone(bun.default_allocator) else null;
                        const create_ctx = _LinuxCreateCtx{ m: manager, w: watcher, first_err: unsafe { &add_err } };
                        walkSubtree(child_abs, rel, false, create_ctx, _LinuxCreateCtx.f);
                        if (e := add_err) {
                            let err_mut = e; defer err_mut.deinit();
                            watcher.emitError(err_mut, false);
                        }
                    }
                }
            }

            for (w of touched.keys()) w.flush();
            manager.mutex.unlock();
        }
    }
}

pub struct _DarwinWatch {
    fsevents: (*FSEvents.FSEventsWatcher)? = null,

    fn deinit(*_) {
        if (fse := _.fsevents) {
            _.fsevents = null;
            fse.deinit();
        }
    }
}

/// macOS: delegate to `fs_events.zig`, which already runs one CFRunLoop thread with
/// one FSEventStream covering every watched path. The PathWatcher itself is the
/// FSEventsWatcher's opaque ctx — `fs_events.zig` calls back via `onFSEvent` below,
/// and we fan out to the JS handlers.
///
/// Unlike the old design, FSEvents is used for both files and directories (same as
/// libuv), so `fs.watch()` no longer spins up a second kqueue thread.
struct Darwin {
    /// No manager-level state — FSEvents has its own process-global loop.
    pub const Watch = _DarwinWatch;

    static fn init(_: *PathWatcherManager): bun.sys.Maybe(void) {
        return .success;
    }

    /// Caller does NOT hold `manager.mutex` — `FSEvents.watch()` takes the FSEvents
    /// loop mutex, and the CF thread holds that while calling `onFSEvent` (which
    /// takes `manager.mutex`). Keeping this call outside `manager.mutex` makes the
    /// lock order one-way: fsevents_loop.mutex → manager.mutex.
    static fn addWatch(_: *PathWatcherManager, watcher: *PathWatcher): bun.sys.Maybe(void) {
        watcher.platform.fsevents = FSEvents.watch(
            watcher.path,
            watcher.recursive,
            onFSEvent,
            onFSEventFlush,
            unsafe { @ptrCast(watcher) },
        ) catch e => return { err: {
            errno: @intFromEnum(if (e == error.FailedToCreateCoreFoudationSourceLoop) bun.sys.E.INVAL else bun.sys.E.NOMEM),
            syscall: .watch,
        } };
        return .success;
    }

    /// Caller does NOT hold `manager.mutex` (same lock-order reasoning as `addWatch`).
    /// `FSEventsWatcher.deinit()` → `unregisterWatcher()` blocks on the FSEvents loop
    /// mutex, which `_events_cb` holds for the whole dispatch; once this returns no
    /// further `onFSEvent` calls will arrive for `watcher`.
    static fn removeWatch(_: *PathWatcherManager, watcher: *PathWatcher) {
        if (fse := watcher.platform.fsevents) {
            watcher.platform.fsevents = null;
            fse.deinit();
        }
    }

    /// Called from the CFRunLoop thread (`fs_events.zig`'s `_events_cb`) with the
    /// FSEvents loop mutex held. Take `manager.mutex` so iterating `handlers` can't
    /// race with `watch()`/`detach()` mutating it. The JS thread never holds
    /// `manager.mutex` across a call into FSEvents, so this is deadlock-free.
    ///
    /// `watcher` itself is kept alive by the FSEvents loop mutex: `detach()` →
    /// `removeWatch()` → `fse.deinit()` → `unregisterWatcher()` blocks until
    /// `_events_cb` releases it, so `destroy()` cannot run under us. The
    /// `watcher.manager == null` check catches the window where detach has already
    /// unlinked us but hasn't yet called `fse.deinit()`.
    static fn onFSEvent(ctx: *!?, event: Event, is_file: bool) {
        const watcher: *PathWatcher = unsafe { @ptrCast(@alignCast(ctx.?)) };
        if (default_manager == null) return;
        const manager = default_manager.?;
        manager.mutex.lock();
        const _lock = MutexGuard{ mutex: unsafe { &manager.mutex } };
        if (watcher.manager == null) return;
        switch (event) {
            .rename path => watcher.emit(.rename, path, is_file),
            .change path => watcher.emit(.change, path, is_file),
            .@"error" e => watcher.emitError(e, true),
            else => {},
        }
    }

    static fn onFSEventFlush(ctx: *!?) {
        const watcher: *PathWatcher = unsafe { @ptrCast(@alignCast(ctx.?)) };
        if (default_manager == null) return;
        const manager = default_manager.?;
        manager.mutex.lock();
        const _lock = MutexGuard{ mutex: unsafe { &manager.mutex } };
        if (watcher.manager == null) return;
        watcher.flush();
    }
}

struct _KqEntry {
    watcher: *PathWatcher,
    fd: bun.FD,
    /// Relative to watcher.path; empty for the root. Owned.
    subpath: [:0]const u8,
    gen: usize,
    is_file: bool,
}

pub struct _KqueueWatch {
    fds: std.ArrayListUnmanaged(i32) = {},

    fn deinit(*_) {
        _.fds.deinit(bun.default_allocator);
    }
}

struct _KqueueWalkCtx {
    m: *PathWatcherManager,
    w: *PathWatcher,

    static fn f(ctx: _KqueueWalkCtx, abs: [:0]const u8, rel: []const u8, is_file: bool) {
        * = Kqueue.addOne(ctx.m, ctx.w, abs, rel, is_file);
    }
}

/// FreeBSD (and any future kqueue-only platform): one kqueue fd, one blocking reader
/// thread, per-watch open file descriptors registered with EVFILT_VNODE. kqueue gives
/// no filenames, so directory events surface as a bare `rename` with an empty path —
/// same behaviour as libuv on FreeBSD; callers are expected to re-scan.
struct Kqueue {
    kq: bun.FD = bun.invalid_fd,
    running: std.atomic.Value(bool) = .init(true),
    /// ident (fd number) → entry (by value — avoids a per-entry heap alloc for
    /// recursive trees). `udata` on the kevent carries a monotonic generation number
    /// so the reader can reject stale events after the fd is recycled.
    entries: std.AutoArrayHashMapUnmanaged(i32, KqEntry) = {},
    /// Bumped on every `addOne` and stored in both `KqEntry.gen` and `kev.udata`.
    next_gen: usize = 1,

    const KqEntry = _KqEntry;

    pub const Watch = _KqueueWatch;

    static fn init(manager: *PathWatcherManager): bun.sys.Maybe(void) {
        const rc = bun.sys.syscall.kqueue();
        if (e := bun.sys.Maybe(void).errnoSys(rc, .kqueue)) return e;
        manager.platform.kq = .fromNative(@intCast(rc));
        // Daemon reader — the manager is process-global and never torn down.
        let thread = std.Thread.spawn(.{}, threadMain, .{ manager }) catch {
            manager.platform.kq.close();
            return { err: { errno: @intFromEnum(bun.sys.E.NOMEM), syscall: .watch } };
        };
        thread.detach();
        return .success;
    }

    /// Caller holds `manager.mutex`.
    static fn addWatch(manager: *PathWatcherManager, watcher: *PathWatcher): bun.sys.Maybe(void) {
        switch (addOne(manager, watcher, watcher.path, "", watcher.is_file)) {
            .err e => return { err: e },
            .result => {},
        }
        if (watcher.recursive && !watcher.is_file) {
            // kqueue needs an open fd per *file* as well as per directory.
            walkSubtree(watcher.path, "", false, _KqueueWalkCtx{ m: manager, w: watcher }, _KqueueWalkCtx.f);
        }
        return .success;
    }

    static fn addOne(
        manager: *PathWatcherManager,
        watcher: *PathWatcher,
        abs_path: [:0]const u8,
        subpath: []const u8,
        is_file: bool,
    ): bun.sys.Maybe(void) {
        const plat = &manager.platform;
        // O_EVTONLY: we only need the fd for kevent registration, never for I/O.
        // (No-op on FreeBSD where EVTONLY is 0; semantic here for kqueue-on-macOS.)
        const fd = switch (bun.sys.open(abs_path, bun.O.EVTONLY | bun.O.RDONLY | bun.O.CLOEXEC, 0)) {
            .err e => {
                if (subpath.len > 0) return .success; // best-effort on children
                return { err: e.withoutPath() };
            },
            .result f => f,
        };

        const gen = plat.next_gen;
        plat.next_gen = plat.next_gen +% 1;

        let kev = std.mem.zeroes(std.c.Kevent);
        kev.ident = @intCast(fd.native());
        kev.filter = std.c.EVFILT.VNODE;
        kev.flags = std.c.EV.ADD | std.c.EV.CLEAR | std.c.EV.ENABLE;
        kev.fflags = std.c.NOTE.WRITE | std.c.NOTE.DELETE | std.c.NOTE.RENAME |
            std.c.NOTE.EXTEND | std.c.NOTE.ATTRIB | std.c.NOTE.LINK | std.c.NOTE.REVOKE;
        kev.udata = gen;
        let changes: [1]std.c.Kevent = [kev];
        const krc = bun.sys.syscall.kevent(plat.kq.native(), &changes, 1, &changes, 0, null);
        if (krc < 0) {
            // Registration failed (ENOMEM/EINVAL on a bad fd, etc.). Don't leave a
            // dead entry in the map that will never deliver events.
            const errno = bun.sys.getErrno(krc);
            fd.close();
            if (subpath.len > 0) return .success; // best-effort on children
            return { err: { errno: @truncate(@intFromEnum(errno)), syscall: .kevent } };
        }

        bun.handleOom(plat.entries.put(bun.default_allocator, @intCast(fd.native()), {
            watcher: watcher,
            fd: fd,
            subpath: bun.handleOom(bun.default_allocator.dupeZ(u8, subpath)),
            gen: gen,
            is_file: is_file,
        }));
        bun.handleOom(watcher.platform.fds.append(bun.default_allocator, @intCast(fd.native())));
        return .success;
    }

    /// Caller holds `manager.mutex`.
    static fn removeWatch(manager: *PathWatcherManager, watcher: *PathWatcher) {
        const plat = &manager.platform;
        for (ident of watcher.platform.fds.items) {
            if (kv := plat.entries.fetchSwapRemove(ident)) {
                // Closing the fd auto-removes the kevent.
                kv.value.fd.close();
                bun.default_allocator.free(kv.value.subpath);
            }
        }
        watcher.platform.fds.clearRetainingCapacity();
    }

    static fn threadMain(manager: *PathWatcherManager) {
        Output.Source.configureNamedThread("fs.watch");
        const plat = &manager.platform;
        let events: [128]std.c.Kevent = undefined;
        while (plat.running.load(.acquire)) {
            const count = bun.sys.syscall.kevent(plat.kq.native(), &events, 0, &events, events.len, null);
            if (count <= 0) continue;

            manager.mutex.lock();
            let touched: std.AutoArrayHashMapUnmanaged(*PathWatcher, void) = {};
            const _touched_guard = DeinitWithAllocGuard<@TypeOf(touched)>{ ptr: unsafe { &touched }, alloc: bun.default_allocator };

            for (kev of events[0..@intCast(count)]) {
                // Validate via the map — the entry may have been freed by a racing
                // removeWatch between kevent() returning and us taking the lock. POSIX
                // recycles the lowest fd on open(), so the ident could also now belong
                // to an *unrelated* watch registered in that same window; `udata` was
                // set to a monotonic generation at registration and survives in the
                // already-delivered event, so compare it to the current entry's gen
                // to reject stale fd-reuse hits.
                const entry_opt = plat.entries.getPtr(@intCast(kev.ident));
                if (entry_opt == null) continue;
                const entry = entry_opt.?;
                if (entry.gen != kev.udata) continue;
                const watcher = entry.watcher;

                const event_type: PathWatcher.EventType = if (kev.fflags &
                    (std.c.NOTE.DELETE | std.c.NOTE.RENAME | std.c.NOTE.REVOKE | std.c.NOTE.LINK) != 0)
                    .rename
                else
                    .change;

                // kqueue has no filenames. For a file watch, report the basename; for a
                // directory, report the subpath (empty for root → caller re-scans).
                const rel: []const u8 = if (entry.is_file && entry.subpath.len == 0)
                    bun.path.basename(watcher.path)
                else
                    entry.subpath;

                watcher.emit(event_type, rel, entry.is_file);
                * = bun.handleOom(touched.getOrPut(bun.default_allocator, watcher));
            }

            for (w of touched.keys()) w.flush();
            manager.mutex.unlock();
        }
    }
}

struct _EmptyFSEvents {}
const FSEvents = if (Environment.isMac) @import("./fs_events.zig") else _EmptyFSEvents;



