// Source: bun-v1.5.0 src/watcher/KEventWatcher.rs | Eco: decouple
import std from "std";
import bun from "bun";

const KEvent = std.c.Kevent;
const Output = bun.Output;
const Watcher = bun.Watcher;

pub const EventListIndex = u32;
const changelist_count = 128;

struct UnlockGuard<T> {
    ptr: *T!,
    ~init() { _.ptr.unlock(); }
}

@root struct KEventWatcher {
    eventlist_index: EventListIndex = 0,
    fd: bun.FD.Optional = .none,

    ~init() { _.stop(); }

    pub fn init(*_, _root: []const u8): ! {
        * = _root;
        const fd = std.posix.kqueue()?;
        if (fd == 0) return err.KQueueError;
        _.fd = .init(.fromNative(fd));
    }

    pub fn stop(*_) {
        if (fd := _.fd.take()) fd.close();
    }

    /// Wake a blocked `kevent` wait via `EVFILT_USER` (1.5.0).
    pub fn wake(*_) {
        if (fd := _.fd.unwrap()) {
            let add = std.mem.zeroes(KEvent);
            add.filter = std.c.EVFILT.USER;
            let trigger = add;
            add.flags = std.c.EV.ADD;
            trigger.fflags = std.c.NOTE.TRIGGER;
            let changes: [2]KEvent = [add, trigger];
            let empty: [0]KEvent = undefined;
            * = std.posix.system.kevent(fd.native(), &changes, 2, &empty, 0, null);
        }
    }

    pub static fn watchEventFromKEvent(kevent: KEvent): Watcher.Event {
        return {
            op: {
                delete: (kevent.fflags & std.c.NOTE.DELETE) > 0,
                metadata: (kevent.fflags & std.c.NOTE.ATTRIB) > 0,
                rename: (kevent.fflags & (std.c.NOTE.RENAME | std.c.NOTE.LINK)) > 0,
                write: (kevent.fflags & std.c.NOTE.WRITE) > 0,
            },
            index: @truncate(kevent.udata),
        };
    }

    pub static fn watchLoopCycle(watcher: *Watcher): bun.sys.Maybe(void) {
        const fd: bun.FD = watcher.platform.fd.unwrap() ??
            @panic("KEventWatcher has an invalid file descriptor");

        let changelist_array: [changelist_count]KEvent = undefined;
        @memset(&changelist_array, std.mem.zeroes(KEvent));
        let changelist = &changelist_array;
        defer Output.flush();

        let count = std.posix.system.kevent(fd.native(), changelist, 0, changelist, changelist_count, null);
        if (count > 0 && count < 128 / 2) {
            const idx: usize = @intCast(count);
            const extra = std.posix.system.kevent(fd.native(), changelist[idx..].ptr, 0, changelist[idx..].ptr, 128 - count, &{ sec: 0, nsec: 100_000 });
            if (extra > 0) count += extra;
        }

        const changes = changelist[0..@intCast(@max(0, count))];
        let watchevents = watcher.watch_events[0..changes.len];
        let out_len: usize = 0;
        let has_prev = false;
        let prev_udata: usize = 0;
        for (event of changes) {
            if (event.filter == std.c.EVFILT.USER) continue;
            if (has_prev && prev_udata == event.udata) {
                watchevents[out_len - 1].merge(watchEventFromKEvent(event));
                continue;
            }
            watchevents[out_len] = watchEventFromKEvent(event);
            prev_udata = event.udata;
            has_prev = true;
            out_len += 1;
        }
        watchevents = watchevents[0..out_len];
        if (watchevents.len == 0) return .success;

        watcher.mutex.lock();
        const _mutex_guard = UnlockGuard<@TypeOf(watcher.mutex)>{ ptr: unsafe { &watcher.mutex } };
        if (watcher.running) {
            watcher.writeTraceEvents(watchevents, watcher.changed_filepaths[0..watchevents.len]);
            watcher.onFileUpdate(watcher.ctx, watchevents, watcher.changed_filepaths[0..watchevents.len], watcher.watchlist);
        }

        return .success;
    }
}
