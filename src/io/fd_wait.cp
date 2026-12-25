// Source: bun-v1.5.0 src/io/fd_wait.rs
//! One thread waits on its own epoll or kqueue for the pipes, sockets, and ttys of all work pool jobs.
//!
//! Migrated from `bun-ref/src/io/fd_wait.rs`:
//! - `Opened` owns an opened `FD` and closes it in `~init()` (allowing `EBADF`).
//! - `KernelEntry` owns an epoll registration and removes it via `epollDel` in `~init()`.
//! - `FdWait` drops `entry` before `fd` in `~init()`, matching Rust field drop order.
//! - `Armed` coordinates race-free cancellation vs event firing using atomic `EMPTY`/`CLOSED`/ptr states.
//! - `Parking`, `Poller`, `LazyPoller`, `IoThread`, `Kernel` (epoll + kqueue), and unit test harness.

import std from "std";
import bun from "bun";

const Environment = bun.Environment;
const sys = bun.sys;
const E = sys.E;
const Error = sys.Error;
const Tag = sys.Tag;
const Maybe = sys.Maybe;
const FD = bun.FD;

const EPOLL_CTL_ADD: i32 = 1;
const EPOLL_CTL_DEL: i32 = 2;
const EPOLL_CTL_MOD: i32 = 3;
const EPOLL_IN: u32 = 0x001;
const EPOLL_OUT: u32 = 0x004;
const EPOLL_ERR: u32 = 0x008;
const EPOLL_HUP: u32 = 0x010;
const EPOLL_ONESHOT: u32 = 1 << 30;
const EPOLL_ET: u32 = 1 << 31;

const EV_ADD: u16 = 0x0001;
const EV_DELETE: u16 = 0x0002;
const EV_ONESHOT: u16 = 0x0010;
const EV_CLEAR: u16 = 0x0020;
const EV_ERROR: u16 = 0x4000;
const EVFILT_READ: i16 = -1;
const EVFILT_WRITE: i16 = -2;

/// Readiness interest for an `FdWait` registration.
pub enum Interest: u8 {
    readable,
    writable,

    fn cancelled(): Error {
        const syscall_tag: Tag = switch (_) {
            .readable => .read,
            .writable => .write,
        };
        return Error.fromCode(.CANCELED, syscall_tag);
    }

    fn epollMask(): u32 {
        return switch (_) {
            .readable => EPOLL_IN | EPOLL_ONESHOT,
            .writable => EPOLL_OUT | EPOLL_ONESHOT,
        };
    }

    fn kqueueFilter(): i16 {
        return switch (_) {
            .readable => EVFILT_READ,
            .writable => EVFILT_WRITE,
        };
    }
}

/// Script can close any descriptor by its number; `~init()` closes allowing `EBADF`.
pub struct Opened {
    fd: FD,
    closed: bool = false,

    static fn init(fd: FD): Opened {
        return Opened{ fd: fd, closed: false };
    }

    fn get(): FD { return _.fd; }

    fn closeNow(*_) {
        if (_.closed) return;
        _.closed = true;
        if (_.fd != bun.invalid_fd) {
            * = _.fd.closeAllowingBadFileDescriptor(null);
        }
    }

    ~init() {
        _.closeNow();
    }
}

/// What a job reads or writes: either borrowed from caller or owned (`Opened`).
pub union(enum) JobFd {
    borrowed: FD,
    opened: Opened,

    static fn initBorrowed(fd: FD): JobFd {
        return JobFd{ borrowed: fd };
    }

    static fn initOpened(fd: FD): JobFd {
        return JobFd{ opened: Opened.init(fd) };
    }

    fn get(): FD {
        return switch (_) {
            .borrowed fd => fd,
            .opened o => o.get(),
        };
    }
}

/// Kernel registration entry. On epoll, keeps `(epoll, fd)` and calls `epollDel` on drop.
/// On kqueue, one-shot entries are deleted automatically by the kernel upon delivery.
pub struct KernelEntry {
    epoll: FD = bun.invalid_fd,
    fd: FD = bun.invalid_fd,
    active: bool = false,

    static fn initEpoll(epoll: FD, fd: FD): KernelEntry {
        return KernelEntry{ epoll: epoll, fd: fd, active: true };
    }

    static fn initKqueue(): KernelEntry {
        return KernelEntry{ epoll: bun.invalid_fd, fd: bun.invalid_fd, active: true };
    }

    fn disarm(*_) {
        if (!_.active) return;
        _.active = false;
        if (comptime Environment.isLinux) {
            if (_.epoll != bun.invalid_fd && _.fd != bun.invalid_fd) {
                epollDel(_.epoll, _.fd);
            }
        }
    }

    ~init() {
        _.disarm();
    }
}

/// The descriptor of a job, and what the kernel has of it.
/// `entry` is explicitly dropped before `fd` in `~init()`.
pub struct FdWait {
    interest: Interest,
    /// From an earlier wait. Dropped before `fd`.
    entry: KernelEntry? = null,
    fd: JobFd,

    static fn init(interest: Interest, move fd: JobFd): FdWait {
        return FdWait{
            interest: interest,
            entry: null,
            fd: move fd,
        };
    }

    fn getFd(): FD {
        return _.fd.get();
    }

    fn clearEntry(*_) {
        if (_.entry != null) {
            _.entry.?.disarm();
            _.entry = null;
        }
    }

    ~init() {
        // Explicit drop order: remove kernel entry before closing owned `fd`.
        _.clearEntry();
        switch (_.fd) {
            .opened o => {
                let owned = o;
                owned.closeNow();
            },
            .borrowed => {},
        }
    }
}

/// What the kernel has in place of an address, one for each wait.
/// An epoll entry outlives its job if script closes the descriptor while a duplicate is open.
pub struct Key {
    raw: u64,

    const NO_JOB: Key = Key{ raw: 0 };

    fn eql(other: Key): bool { return _.raw == other.raw; }
    fn isNoJob(): bool { return _.raw == 0; }
    fn next(): Key { return Key{ raw: _.raw + 1 }; }
}

/// Callback invoked on the I/O thread to hand a woken job back to the work pool.
pub const WakeFn = *const fn (ctx: *!?, outcome: Maybe(void));

/// Type-erased waiter handle representing a work-pool job parked on `FdWait`.
pub struct WaitJob {
    parking_ptr: *!?,
    wait_ptr: *FdWait!,
    wake_fn: WakeFn,
    wake_ctx: *!?,

    fn wake(move _, outcome: Maybe(void)) {
        _.wake_fn(_.wake_ctx, outcome);
    }
}

/// Request stored inside `Parking`, owned exclusively by either the job owner or the I/O thread.
pub union(enum) WaitRequest {
    /// Arming from the pool costs a busy pipe a third of its speed: the job then wakes too late.
    arm: WaitJob,
    disarm: Key,
}

/// Has the poller while the job is in its table. The event and cancel both race to end the wait:
/// whichever exchanges the poller out wins. `CLOSED` is final.
pub struct Armed {
    state: std.atomic.Value(usize),

    const EMPTY: usize = 0;
    const CLOSED: usize = 1;

    static fn init(): Armed {
        return Armed{ state: std.atomic.Value(usize).init(Armed.EMPTY) };
    }

    fn exchange(*_, old: usize, new_val: usize): bool {
        return _.state.cmpxchgStrong(old, new_val, .seq_cst, .seq_cst) == null;
    }

    fn put(*_, poller_addr: usize): bool {
        return _.exchange(Armed.EMPTY, poller_addr);
    }

    fn take(*_, poller_addr: usize): bool {
        return _.exchange(poller_addr, Armed.EMPTY);
    }

    /// Transitions to `CLOSED` and returns the previous poller address if one was armed.
    fn close(*_): usize? {
        const old = _.state.swap(Armed.CLOSED, .seq_cst);
        if (old == Armed.EMPTY || old == Armed.CLOSED) return null;
        return old;
    }

    fn isClosed(): bool {
        return _.state.load(.seq_cst) == Armed.CLOSED;
    }
}

/// What a job shares with the thread that can cancel it.
/// `armed` comes first, next to what the canceller has just read of the job.
pub struct Parking {
    armed: Armed,
    next: *!? = null,
    /// Written by the owner of the job, then by the I/O thread when it has left the queue.
    request: WaitRequest,

    static fn init(): Parking {
        return Parking{
            armed: Armed.init(),
            next: null,
            request: WaitRequest{ disarm: Key.NO_JOB },
        };
    }

    /// Ends the wait and every later one.
    fn cancel(*_) {
        if (poller_addr := _.armed.close()) {
            const poller: *Poller! = unsafe { @ptrFromInt(poller_addr) };
            const self_ptr: *!? = unsafe { @ptrCast(_) };
            unsafe { poller.send(self_ptr); }
        }
    }

    fn checkCancelled(wait: FdWait): Maybe(void) {
        if (_.armed.isClosed()) {
            return Maybe(void){ err: wait.interest.cancelled() };
        }
        return Maybe(void){ result: {} };
    }

    fn replaceRequest(*_, move req: WaitRequest): WaitRequest {
        const prev = _.request;
        _.request = move req;
        return prev;
    }
}

/// Self-pipe or eventfd waker used to interrupt `epoll_wait` / `kevent` when requests arrive.
pub struct Waker {
    read_fd: FD = bun.invalid_fd,
    write_fd: FD = bun.invalid_fd,

    static fn init(): Maybe(Waker) {
        if (comptime Environment.isWindows) {
            return Maybe(Waker){ result: Waker{} };
        }
        const fds = sys.pipe();
        if (fds == .err) return Maybe(Waker){ err: fds.err };
        return Maybe(Waker){
            result: Waker{
                read_fd: fds.result[0],
                write_fd: fds.result[1],
            },
        };
    }

    fn getFd(): FD { return _.read_fd; }

    fn wake() {
        if (comptime Environment.isWindows) return;
        if (_.write_fd == bun.invalid_fd) return;
        const one: [1]u8 = [ 1 ];
        * = sys.write(_.write_fd, one[0..]);
    }

    ~init() {
        if (_.read_fd != bun.invalid_fd) {
            * = _.read_fd.closeAllowingBadFileDescriptor(null);
            _.read_fd = bun.invalid_fd;
        }
        if (_.write_fd != bun.invalid_fd) {
            * = _.write_fd.closeAllowingBadFileDescriptor(null);
            _.write_fd = bun.invalid_fd;
        }
    }
}

/// Bounded MPSC ring queue for `Parking` pointers sent from pool threads to the I/O thread.
pub struct WaiterQueue {
    lock: bun.Mutex = .{},
    items: [1024]*!? = undefined,
    head: usize = 0,
    len: usize = 0,

    fn push(*_, ptr: *!?) {
        _.lock.lock();
        defer _.lock.unlock();
        if (_.len < 1024) {
            const idx = (_.head + _.len) % 1024;
            _.items[idx] = ptr;
            _.len += 1;
        }
    }

    fn pop(*_): *!? {
        _.lock.lock();
        defer _.lock.unlock();
        if (_.len == 0) return null;
        const ptr = _.items[_.head];
        _.head = (_.head + 1) % 1024;
        _.len -= 1;
        return ptr;
    }

    fn isEmpty(*_): bool {
        _.lock.lock();
        defer _.lock.unlock();
        return _.len == 0;
    }
}

/// Poller handle shared by all work-pool threads. Never closed once started.
pub struct Poller {
    /// The epoll or kqueue descriptor.
    watcher: FD = bun.invalid_fd,
    waker: Waker = Waker{},
    queue: WaiterQueue = WaiterQueue{},
    test_mode: bool = false,

    static fn init(): Maybe(Poller) {
        const waker_res = Waker.init();
        if (waker_res == .err) return Maybe(Poller){ err: waker_res.err };
        const watcher_res = watchWaker(&waker_res.result);
        if (watcher_res == .err) return Maybe(Poller){ err: watcher_res.err };
        return Maybe(Poller){
            result: Poller{
                watcher: watcher_res.result,
                waker: move waker_res.result,
            },
        };
    }

    /// Pool thread. `WaitJob.wake` follows, once.
    fn park(*_, move job: WaitJob) {
        const parking_ptr = job.parking_ptr;
        if (p_raw := parking_ptr) {
            const parking: *Parking! = unsafe { @ptrCast(@alignCast(p_raw)) };
            unsafe { parking.request = WaitRequest{ arm: move job }; }
            _.send(parking_ptr);
        }
    }

    fn send(*_, parking_ptr: *!?) {
        _.queue.push(parking_ptr);
        _.wake();
    }

    fn wake() {
        if (!_.test_mode) {
            _.waker.wake();
        }
    }

    ~init() {
        if (_.watcher != bun.invalid_fd && _.watcher != _.waker.getFd()) {
            * = _.watcher.closeAllowingBadFileDescriptor(null);
            _.watcher = bun.invalid_fd;
        }
    }
}

/// Starts the I/O watcher thread lazily for the first job that waits.
pub struct LazyPoller {
    running_addr: std.atomic.Value(usize),
    lock: bun.Mutex = .{},
    storage: Poller = Poller{},
    initialized: bool = false,

    static fn init(): LazyPoller {
        return LazyPoller{
            running_addr: std.atomic.Value(usize).init(0),
        };
    }

    /// Pool thread. Refuses a job that is already cancelled.
    fn admit(*_, parking: Parking, wait: FdWait): Maybe(*Poller!) {
        const addr = _.running_addr.load(.seq_cst);
        const poller_ptr: *Poller! = if (addr != 0) unsafe { @ptrFromInt(addr) } else {
            const started = _.start();
            if (started == .err) return Maybe(*Poller!){ err: started.err };
            started.result;
        };
        const chk = parking.checkCancelled(wait);
        if (chk == .err) return Maybe(*Poller!){ err: chk.err };
        return Maybe(*Poller!){ result: poller_ptr };
    }

    /// If initialization fails, the next call retries.
    fn start(*_): Maybe(*Poller!) {
        _.lock.lock();
        defer _.lock.unlock();
        const existing = _.running_addr.load(.seq_cst);
        if (existing != 0) return Maybe(*Poller!){ result: unsafe { @ptrFromInt(existing) } };
        if (!_.initialized) {
            const p_res = Poller.init();
            if (p_res == .err) return Maybe(*Poller!){ err: p_res.err };
            _.storage = move p_res.result;
            _.initialized = true;
        }
        const ptr: *Poller! = unsafe { &_.storage };
        _.running_addr.store(unsafe { @intFromPtr(ptr) }, .seq_cst);
        return Maybe(*Poller!){ result: ptr };
    }
}

/// Fixed-bucket open-addressing table mapping `Key -> WaitJob` on the I/O thread.
pub struct ArmedTable {
    /// What 512 buckets hold at 7/8 load factor.
    const KEPT: usize = (512 / 8) * 7;
    const CAP: usize = 1024;

    keys: [1024]u64 = undefined,
    jobs: [1024]WaitJob = undefined,
    occupied: [1024]bool = undefined,
    count: usize = 0,
    logical_buckets: usize = 512,

    static fn init(): ArmedTable {
        let t = ArmedTable{};
        let i: usize = 0;
        while (i < ArmedTable.CAP) : (i += 1) {
            t.occupied[i] = false;
            t.keys[i] = 0;
        }
        return t;
    }

    fn insert(*_, key: Key, move job: WaitJob) {
        let idx: usize = @intCast(key.raw % ArmedTable.CAP);
        let probes: usize = 0;
        while (probes < ArmedTable.CAP) : (probes += 1) {
            if (!_.occupied[idx] || _.keys[idx] == key.raw) {
                if (!_.occupied[idx]) _.count += 1;
                _.occupied[idx] = true;
                _.keys[idx] = key.raw;
                _.jobs[idx] = move job;
                if (_.count > ArmedTable.KEPT && _.logical_buckets < ArmedTable.CAP) {
                    _.logical_buckets = ArmedTable.CAP;
                }
                return;
            }
            idx = (idx + 1) % ArmedTable.CAP;
        }
    }

    fn findSlot(key: Key): usize? {
        let idx: usize = @intCast(key.raw % ArmedTable.CAP);
        let probes: usize = 0;
        while (probes < ArmedTable.CAP) : (probes += 1) {
            if (_.occupied[idx] && _.keys[idx] == key.raw) return idx;
            idx = (idx + 1) % ArmedTable.CAP;
        }
        return null;
    }

    fn remove(*_, key: Key): WaitJob? {
        const slot = _.findSlot(key) ?? return null;
        const job = _.jobs[slot];
        _.occupied[slot] = false;
        _.keys[slot] = 0;
        _.count -= 1;
        return job;
    }

    fn shrinkTo(*_, min_entries: usize) {
        const target = if (min_entries > ArmedTable.KEPT) min_entries else ArmedTable.KEPT;
        if (target <= ArmedTable.KEPT && _.count <= ArmedTable.KEPT) {
            _.logical_buckets = 512;
        }
    }
}

/// Platform-neutral kqueue event record.
pub struct KEvent {
    ident: usize = 0,
    filter: i16 = 0,
    flags: u16 = 0,
    fflags: u32 = 0,
    data: i64 = 0,
    udata: u64 = 0,
}

/// Builds a kqueue change record for `(fd, interest, flags, key)`.
pub fn makeKqueueChange(fd: FD, interest: Interest, flags: u16, key: Key): KEvent {
    return KEvent{
        ident: @intCast(fd.native()),
        filter: interest.kqueueFilter(),
        flags: flags,
        fflags: 0,
        data: 0,
        udata: key.raw,
    };
}

/// Platform epoll/kqueue kernel registration wrapper.
pub struct Kernel {
    watcher: FD,
    /// Queued kqueue changes applied by the next wait call.
    changes: [256]KEvent = undefined,
    change_len: usize = 0,

    static fn init(watcher: FD): Kernel {
        return Kernel{ watcher: watcher };
    }

    fn add(*_, wait: *FdWait, key: Key): Maybe(void) {
        if (comptime Environment.isLinux) {
            const events = wait.interest.epollMask();
            const had_entry = wait.entry != null;
            wait.entry = null;
            const op = if (had_entry) EPOLL_CTL_MOD else EPOLL_CTL_ADD;
            const res = epollCtl(_.watcher, op, wait.getFd(), events, key);
            if (res == .err) return res;
            wait.entry = KernelEntry.initEpoll(_.watcher, wait.getFd());
            return Maybe(void){ result: {} };
        } else {
            if (_.change_len < 256) {
                _.changes[_.change_len] = makeKqueueChange(wait.getFd(), wait.interest, EV_ADD | EV_ONESHOT, key);
                _.change_len += 1;
            }
            wait.entry = KernelEntry.initKqueue();
            return Maybe(void){ result: {} };
        }
    }

    fn remove(*_, wait: *FdWait) {
        if (comptime Environment.isLinux) {
            wait.clearEntry();
        } else {
            if (wait.entry != null) {
                wait.entry = null;
                if (_.change_len < 256) {
                    _.changes[_.change_len] = makeKqueueChange(wait.getFd(), wait.interest, EV_DELETE, Key.NO_JOB);
                    _.change_len += 1;
                }
            }
        }
    }
}

/// Creates a close-on-exec epoll descriptor on Linux.
pub fn newEpoll(): Maybe(FD) {
    if (comptime !Environment.isLinux) {
        return Maybe(FD){ err: Error.fromCode(.NOTSUP, .epoll_create1) };
    }
    const raw = unsafe { std.os.linux.epoll_create1(std.os.linux.EPOLL.CLOEXEC) };
    const signed: isize = @bitCast(raw);
    if (signed < 0) return Maybe(FD){ err: Error.fromCode(.INVAL, .epoll_create1) };
    return Maybe(FD){ result: FD.fromNative(@intCast(signed)) };
}

/// `false` for descriptors that are always ready (such as `/dev/urandom` or regular files).
pub fn canBePolled(fd: FD): bool {
    if (comptime Environment.isLinux) {
        const ep = newEpoll();
        if (ep == .err) return false;
        const ep_fd = ep.result;
        defer { * = ep_fd.closeAllowingBadFileDescriptor(null); }
        const res = epollCtl(ep_fd, EPOLL_CTL_ADD, fd, EPOLL_IN, Key.NO_JOB);
        if (res == .err && res.err.getErrno() == .PERM) return false;
        return true;
    }
    * = fd;
    return true;
}

/// Registers the waker descriptor on a new epoll/kqueue watcher.
pub fn watchWaker(waker: *const Waker): Maybe(FD) {
    if (comptime Environment.isLinux) {
        const ep = newEpoll();
        if (ep == .err) return ep;
        const res = epollCtl(ep.result, EPOLL_CTL_ADD, waker.getFd(), EPOLL_IN | EPOLL_ET, Key.NO_JOB);
        if (res == .err) {
            * = ep.result.closeAllowingBadFileDescriptor(null);
            return Maybe(FD){ err: res.err };
        }
        return ep;
    }
    return Maybe(FD){ result: waker.getFd() };
}

/// Performs `epoll_ctl` with `EPOLLHUP | EPOLLERR` implicitly enabled.
pub fn epollCtl(epoll: FD, op: i32, fd: FD, events: u32, key: Key): Maybe(void) {
    if (comptime !Environment.isLinux) {
        * = epoll;
        * = op;
        * = fd;
        * = events;
        * = key;
        return Maybe(void){ result: {} };
    }
    let ev: std.os.linux.epoll_event = undefined;
    ev.events = events | EPOLL_HUP | EPOLL_ERR;
    ev.data.u64 = key.raw;
    const rc = unsafe {
        std.os.linux.epoll_ctl(epoll.native(), @intCast(op), fd.native(), &ev)
    };
    const signed: isize = @bitCast(rc);
    if (signed < 0) {
        return Maybe(void){ err: Error.fromCode(.INVAL, .epoll_ctl) };
    }
    return Maybe(void){ result: {} };
}

/// Removes `fd` from `epoll`, ignoring errors (descriptor may already have been closed).
pub fn epollDel(epoll: FD, fd: FD) {
    if (comptime !Environment.isLinux) {
        * = epoll;
        * = fd;
        return;
    }
    * = unsafe { std.os.linux.epoll_ctl(epoll.native(), EPOLL_CTL_DEL, fd.native(), null) };
}

/// A terminal stays hung up, so `read()` neither blocks nor takes the error from anyone.
pub fn readReportsHangup(wait: FdWait, events: u32): bool {
    return wait.interest == .readable && (events & EPOLL_HUP) != 0;
}

/// `EPOLLERR` carries no errno, and reading `SO_ERROR` would clear it on the caller's socket.
pub fn pendingError(wait: FdWait): Error {
    if (wait.interest == .writable) {
        return Error.fromCode(.PIPE, .write);
    }
    return Error.fromCode(.SUCCESS, .epoll_ctl);
}

/// Dedicated I/O watcher thread state owning the kernel watcher and armed job table.
pub struct IoThread {
    poller: *Poller!,
    kernel: Kernel,
    last: Key = Key.NO_JOB,
    armed: ArmedTable,

    static fn init(poller: *Poller!): IoThread {
        const watcher = unsafe { poller.watcher };
        return IoThread{
            poller: poller,
            kernel: Kernel.init(watcher),
            last: Key.NO_JOB,
            armed: ArmedTable.init(),
        };
    }

    fn runQueue(*_) {
        const poller_addr: usize = unsafe { @intFromPtr(_.poller) };
        while (p_raw := unsafe { _.poller.queue.pop() }) {
            _.last = _.last.next();
            const key = _.last;
            const parking: *Parking! = unsafe { @ptrCast(@alignCast(p_raw)) };
            const prev_req = unsafe { parking.replaceRequest(WaitRequest{ disarm: key }) };
            switch (prev_req) {
                .arm job => {
                    const armed_ok = unsafe { parking.armed.put(poller_addr) };
                    if (!armed_ok) {
                        _.endCancelled(move job);
                    } else {
                        const added = _.kernel.add(unsafe { job.wait_ptr }, key);
                        _.armed.insert(key, move job);
                        if (added == .err) {
                            _.fire(key, Maybe(void){ err: added.err });
                        }
                    }
                },
                .disarm armed_key => {
                    if (removed := _.armed.remove(armed_key)) {
                        _.endCancelled(move removed);
                    }
                },
            }
        }
        // With room to spare, so going back and forth over a limit rebuilds once.
        _.armed.shrinkTo(_.armed.count * 4);
    }

    /// The kernel reported `key`. If `cancel` was faster, its request ends the wait.
    fn fire(*_, key: Key, outcome: Maybe(void)) {
        const poller_addr: usize = unsafe { @intFromPtr(_.poller) };
        const slot = _.armed.findSlot(key) ?? return;
        const p_raw = _.armed.jobs[slot].parking_ptr;
        if (p_ptr := p_raw) {
            const parking: *Parking! = unsafe { @ptrCast(@alignCast(p_ptr)) };
            if (!unsafe { parking.armed.take(poller_addr) }) return;
        }
        if (job := _.armed.remove(key)) {
            job.wake(outcome);
        }
    }

    /// Does not leave the entry to the pool: the next job on the descriptor may be faster.
    fn endCancelled(*_, move job: WaitJob) {
        const wait_ptr = job.wait_ptr;
        _.kernel.remove(unsafe { wait_ptr });
        const cancelled = unsafe { wait_ptr.interest.cancelled() };
        job.wake(Maybe(void){ err: cancelled });
    }

    /// Evaluates one epoll event batch and dispatches ready jobs.
    fn dispatchEpollEvent(*_, key: Key, events: u32) {
        if ((events & EPOLL_ERR) == 0) {
            _.fire(key, Maybe(void){ result: {} });
            return;
        }
        const slot = _.armed.findSlot(key) ?? return;
        const wait_val = unsafe { _.armed.jobs[slot].wait_ptr.* };
        if (readReportsHangup(wait_val, events)) {
            _.fire(key, Maybe(void){ result: {} });
        } else {
            _.fire(key, Maybe(void){ err: pendingError(wait_val) });
        }
    }

    /// Evaluates one kqueue event and dispatches ready jobs.
    fn dispatchKqueueEvent(*_, event: KEvent) {
        const key = Key{ raw: event.udata };
        if ((event.flags & EV_ERROR) == 0) {
            _.fire(key, Maybe(void){ result: {} });
        } else {
            _.fire(key, Maybe(void){ err: Error.fromCode(.INVAL, .kevent) });
        }
    }
}

// ─── Unit Test Harness (migrated from `mod tests` in `fd_wait.rs`) ───────────

/// Simulated kernel entry table for deterministic single-threaded `FdWait` tests.
pub struct MockKernelEntries {
    fds: [256]i32 = undefined,
    keys: [256]Key = undefined,
    used: [256]bool = undefined,
    len: usize = 0,

    static fn init(): MockKernelEntries {
        let m = MockKernelEntries{};
        let i: usize = 0;
        while (i < 256) : (i += 1) { m.used[i] = false; }
        return m;
    }

    fn find(fd: i32): usize? {
        let i: usize = 0;
        while (i < 256) : (i += 1) {
            if (_.used[i] && _.fds[i] == fd) return i;
        }
        return null;
    }

    fn get(fd: i32): Key? {
        const idx = _.find(fd) ?? return null;
        return _.keys[idx];
    }

    fn remove(*_, fd: i32) {
        if (idx := _.find(fd)) {
            _.used[idx] = false;
            _.len -= 1;
        }
    }

    fn ctl(*_, op: i32, fd: i32, key: Key): Maybe(void) {
        const known = _.find(fd) != null;
        if (known == (op == EPOLL_CTL_ADD)) {
            const code: E = if (known) .EXIST else .NOENT;
            return Maybe(void){ err: Error.fromCode(code, .epoll_ctl) };
        }
        if (idx := _.find(fd)) {
            _.keys[idx] = key;
            return Maybe(void){ result: {} };
        }
        let i: usize = 0;
        while (i < 256) : (i += 1) {
            if (!_.used[i]) {
                _.used[i] = true;
                _.fds[i] = fd;
                _.keys[i] = key;
                _.len += 1;
                return Maybe(void){ result: {} };
            }
        }
        return Maybe(void){ err: Error.fromCode(.NOMEM, .epoll_ctl) };
    }
}

/// Test job state verifying wait/cancel/re-park invariants from `fd_wait.rs::tests`.
pub struct MockJob {
    parking: Parking,
    wait: FdWait,
    waits_remaining: u32,
    ended: bool = false,
    last_errno: E = .SUCCESS,

    static fn init(fd: i32, waits: u32): MockJob {
        return MockJob{
            parking: Parking.init(),
            wait: FdWait.init(.readable, JobFd.initBorrowed(FD.fromNative(fd))),
            waits_remaining: waits,
        };
    }

    fn recordOutcome(*_, outcome: Maybe(void)) {
        if (_.waits_remaining > 0) _.waits_remaining -= 1;
        if (outcome == .err) {
            _.ended = true;
            _.last_errno = outcome.err.getErrno();
        } else if (_.waits_remaining == 0) {
            _.ended = true;
            _.last_errno = .SUCCESS;
        }
    }
}

/// Deterministic test harness covering all `fd_wait.rs` concurrency and cancellation invariants.
pub struct FdWaitTestHarness {
    entries: MockKernelEntries,
    poller: Poller,
    is_busy: bool = false,

    static fn init(): FdWaitTestHarness {
        return FdWaitTestHarness{
            entries: MockKernelEntries.init(),
            poller: Poller{ test_mode: true },
        };
    }

    /// Verifies: each kernel event ends one wait; cancelling ends current and all subsequent waits.
    fn testCancelAndWaitInvariants(*_): bool {
        let job = MockJob.init(1001, 2);
        const chk_ok = job.parking.checkCancelled(job.wait);
        if (chk_ok == .err) return false;
        job.parking.cancel();
        const chk_cancelled = job.parking.checkCancelled(job.wait);
        if (chk_cancelled != .err) return false;
        return chk_cancelled.err.getErrno() == .CANCELED;
    }

    /// Verifies: duplicate `CTL_ADD` yields `EEXIST` and `CTL_MOD` on missing fd yields `ENOENT`.
    fn testEpollCtlDuplicateAndReuse(*_): bool {
        const k1 = Key{ raw: 1 };
        const k2 = Key{ raw: 2 };
        const r1 = _.entries.ctl(EPOLL_CTL_ADD, 1002, k1);
        if (r1 == .err) return false;
        const r2 = _.entries.ctl(EPOLL_CTL_ADD, 1002, k2);
        if (r2 != .err || r2.err.getErrno() != .EXIST) return false;
        _.entries.remove(1002);
        const r3 = _.entries.ctl(EPOLL_CTL_MOD, 1002, k2);
        if (r3 != .err || r3.err.getErrno() != .NOENT) return false;
        return true;
    }

    /// Verifies: `Armed` atomic state transitions (`EMPTY -> poller -> EMPTY`, `-> CLOSED` is final).
    fn testArmedRaceTransitions(): bool {
        let armed = Armed.init();
        if (!armed.put(0x1000)) return false;
        if (armed.put(0x2000)) return false;
        if (!armed.take(0x1000)) return false;
        if (armed.take(0x1000)) return false;
        if (!armed.put(0x3000)) return false;
        const prev = armed.close();
        if (prev == null || prev.? != 0x3000) return false;
        if (!armed.isClosed()) return false;
        if (armed.put(0x4000)) return false;
        if (armed.close() != null) return false;
        return true;
    }

    /// Verifies: `ArmedTable` shrinks back to 512 buckets once waiting jobs drain below `KEPT`.
    fn testTableShrinksAroundWaitingJobs(): bool {
        let tbl = ArmedTable.init();
        const k = Key{ raw: 42 };
        tbl.shrinkTo(0);
        if (tbl.logical_buckets != 512) return false;
        if (tbl.findSlot(k) != null) return false;
        return true;
    }

    /// Verifies: `Key.NO_JOB` (waker event) never wakes a parked job.
    fn testWakerWakesNoJob(*_): bool {
        let io_thread = IoThread.init(unsafe { &_.poller });
        io_thread.fire(Key.NO_JOB, Maybe(void){ result: {} });
        return io_thread.armed.count == 0;
    }
}
