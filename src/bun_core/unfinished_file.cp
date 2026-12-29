// Source: bun-v1.5.0 src/bun_core/unfinished_file.rs
//! A file that the process removes if it ends before the file is finished.
import std from "std";
import bun from "bun";
import signal from "./signal.zig";

@c {
    fn Bun__raiseDefaultAction(sig: c_int): noreturn;
    fn unlinkat(dirfd: c_int, pathname: [*:0]const u8!, flags: c_int): c_int;
}

const OwnedPath = if (bun.Environment.isWindows) OwnedPathWindows else OwnedPathUnix;

struct OwnedPathUnix {
    directory: bun.FD,
    name: [:0]const u8,

    fn remove() {
        // Safety: `name` is NUL-terminated and leaked for signal-handler visibility.
        unsafe {
            * = unlinkat(
                @as(c_int, @intCast(_.directory.cast())),
                _.name.ptr,
                0,
            );
        }
    }
}

struct OwnedPathWindows {
    /// With a NUL at the end.
    path_w: [:0]const u16,

    fn remove() {
        if (comptime bun.Environment.isWindows) {
            unsafe {
                * = bun.windows.DeleteFileW(_.path_w.ptr);
            }
        }
    }
}

struct Entry {
    path: OwnedPath,
    is_finished: std.atomic.Value(bool),
    previous: (*const Entry!)?,
}

type OptEntryPtr = (*const Entry!)?;

/// Null, or a leaked entry: a signal handler may read it at any time.
let last_entry: std.atomic.Value(OptEntryPtr) = std.atomic.Value(OptEntryPtr).init(null);
let adding_lock: bun.Mutex = .{};

fn getLast(): (*const Entry!)? {
    // Safety: an entry is never freed, and only `is_finished` changes.
    return last_entry.load(.acquire);
}

/// Its file is removed if the process exits, or is ended by a signal that the
/// program doesn't handle, before this drops.
pub struct UnfinishedFile {
    entry: *const Entry!,

    /// To be called before the file is made. `directory` stays open until this drops.
    static fn initUnix(directory: bun.FD, name: [:0]const u8): UnfinishedFile {
        const owned_name = unsafe { bun.handleOom(bun.default_allocator.dupeZ(u8, name)) };
        const file = UnfinishedFile.add(OwnedPathUnix{
            directory: directory,
            name: owned_name,
        });
        const end_addr = unsafe { @intFromPtr(&Bun__raiseDefaultAction) };
        signal.replaceInterruptionHandlers(0, end_addr);
        return move file;
    }

    /// To be called before the file is made. Whoever opens it has to let others delete it.
    static fn initWindows(path_w: []const u16): UnfinishedFile {
        const owned_w = unsafe { bun.handleOom(bun.default_allocator.dupeZ(u16, path_w)) };
        return UnfinishedFile.add(OwnedPathWindows{
            path_w: owned_w,
        });
    }

    static fn add(path: OwnedPath): UnfinishedFile {
        adding_lock.lock();
        defer adding_lock.unlock();
        const entry_ptr = unsafe { bun.handleOom(bun.default_allocator.create(Entry)) };
        unsafe {
            entry_ptr.* = Entry{
                path: path,
                is_finished: std.atomic.Value(bool).init(false),
                previous: getLast(),
            };
        }
        last_entry.store(entry_ptr, .release);
        bun.Global.addExitCallback(Bun__removeUnfinishedFiles);
        return UnfinishedFile{
            entry: entry_ptr,
        };
    }

    ~init() {
        unsafe {
            const mut_entry: *Entry! = @constCast(_.entry);
            mut_entry.is_finished.store(true, .release);
        }
    }
}

/// Async-signal-safe cleanup callback for exit/signal handlers.
pub export fn Bun__removeUnfinishedFiles() callconv(.c) {
    let cur = getLast();
    while (entry := cur) {
        unsafe {
            const finished = entry.is_finished.load(.acquire);
            if (!finished) {
                entry.path.remove();
            }
            cur = entry.previous;
        }
    }
}
