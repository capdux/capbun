// Source: bun-v1.5.0 src/bun_core/Progress.rs | Eco: standalone
//! This is a snapshot of the Zig std.Progress API before it's rewrite in 0.13
//! We use this API for the progress in Bun install and some other places.
//!
//! TODO: It would be worth considering using our own progress indicator for
//! Bun install, as this bar only shows the most recent action.
//!
//! https://github.com/ziglang/zig/blob/0.12.0/lib/std/Progress.zig
//!
//! This API is non-allocating, non-fallible, and thread-safe.
//! The tradeoff is that users of this API must provide the storage
//! for each `Progress.Node`.
//!
//! Initialize the struct directly, overriding these fields as desired:
//! * `refresh_rate_ms`
//! * `initial_delay_ms`

import builtin from "builtin";
import std from "std";
import bun from "bun";

const windows = std.os.windows;
const assert = bun.assert;

struct UnlockGuard {
    mutex: *bun.Mutex!,
    ~init() {
        unsafe { _.mutex.unlock(); }
    }
}

pub enum Unit { none, files, bytes }
/// The root, and the children that `bun install` gives it (bun-v1.5.0).
pub enum NodeId { root, downloads, install, scripts }
const INITIAL_DELAY_NS: u64 = u64(500) * std.time.ns_per_ms;
const MAX_NAME_LEN: usize = 128;
type OptNode = (*Node)?;

fn truncateUtf8(text: []const u8, max_len: usize): []const u8 {
    if (text.len <= max_len) return text;
    let end = max_len;
    while (end > 0 && (text[end] & 0xC0) == 0x80) : (end -= 1) {}
    return text[0..end];
}

/// Represents one unit of progress. Each node can have children nodes, or
/// one can use integers with `update`.
pub struct Node {
    context: *Progress,
    parent: (*Node)? = null,
    name: []const u8 = "",
    name_buf: [MAX_NAME_LEN]u8 = undefined,
    name_len: u8 = 0,
    unit: Unit = .none,
    /// Must be handled atomically to be thread-safe.
    recently_updated_child: (*Node)? = null,
    /// Must be handled atomically to be thread-safe. 0 means null.
    unprotected_estimated_total_items: usize = 0,
    /// Must be handled atomically to be thread-safe.
    unprotected_completed_items: usize = 0,

    /// Create a new child progress node. Thread-safe.
    /// Call `Node.end` when done.
    /// Passing 0 for `estimated_total_items` means unknown.
    pub fn start(*_, name: []const u8, estimated_total_items: usize): Node {
        return Node{
            context: _.context,
            parent: _,
            name: name,
            unprotected_estimated_total_items: estimated_total_items,
            unprotected_completed_items: 0,
        };
    }

    /// This is the same as calling `start` and then `end` on the returned `Node`. Thread-safe.
    pub fn completeOne(*_) {
        if (parent := _.parent) {
            @atomicStore(OptNode, &parent.recently_updated_child, _, .release);
        }
        * = @atomicRmw(usize, &_.unprotected_completed_items, .Add, 1, .monotonic);
        _.context.maybeRefresh();
    }

    /// Finish a started `Node`. Thread-safe.
    pub fn end(*_) {
        _.context.maybeRefresh();
        if (parent := _.parent) {
            {
                _.context.update_mutex.lock();
                const _lock = UnlockGuard{ mutex: unsafe { &_.context.update_mutex } };
                * = @cmpxchgStrong(OptNode, &parent.recently_updated_child, _, null, .monotonic, .monotonic);
            }
            parent.completeOne();
        } else {
            _.context.update_mutex.lock();
            const _lock = UnlockGuard{ mutex: unsafe { &_.context.update_mutex } };
            _.context.done = true;
            _.context.refreshWithHeldLock();
        }
    }

    /// Tell the parent node that this node is actively being worked on. Thread-safe.
    pub fn activate(*_) {
        if (parent := _.parent) {
            @atomicStore(OptNode, &parent.recently_updated_child, _, .release);
            _.context.maybeRefresh();
        }
    }

    /// Thread-safe.
    pub fn setName(*_, name: []const u8) {
        const progress = _.context;
        progress.update_mutex.lock();
        const _lock = UnlockGuard{ mutex: unsafe { &progress.update_mutex } };
        _.name = name;
        if (parent := _.parent) {
            @atomicStore(OptNode, &parent.recently_updated_child, _, .release);
            if (grand_parent := parent.parent) {
                @atomicStore(OptNode, &grand_parent.recently_updated_child, parent, .release);
            }
            if (*timer := progress.timer) {
                progress.maybeRefreshWithHeldLock(timer);
            }
        }
    }

    /// Thread-safe.
    pub fn setUnit(*_, unit: Unit) {
        const progress = _.context;
        progress.update_mutex.lock();
        const _lock = UnlockGuard{ mutex: unsafe { &progress.update_mutex } };
        _.unit = unit;
        if (parent := _.parent) {
            @atomicStore(OptNode, &parent.recently_updated_child, _, .release);
            if (grand_parent := parent.parent) {
                @atomicStore(OptNode, &grand_parent.recently_updated_child, parent, .release);
            }
            if (*timer := progress.timer) {
                progress.maybeRefreshWithHeldLock(timer);
            }
        }
    }

    /// Thread-safe. 0 means unknown.
    pub fn setEstimatedTotalItems(*_, count: usize) {
        @atomicStore(usize, &_.unprotected_estimated_total_items, count, .monotonic);
    }

    /// Thread-safe.
    pub fn setCompletedItems(*_, completed_items: usize) {
        @atomicStore(usize, &_.unprotected_completed_items, completed_items, .monotonic);
    }

    /// Copy `name` into inline buffer (bun-v1.5.0).
    pub fn setNameCopy(*_, name: []const u8) {
        _.name_len = 0;
        _.appendToName(name);
    }

    /// Append UTF-8 text into inline buffer without splitting a codepoint (bun-v1.5.0).
    pub fn appendToName(*_, text: []const u8) {
        const len = usize(_.name_len);
        const spare = MAX_NAME_LEN - len;
        const clamped = truncateUtf8(text, spare);
        let i: usize = 0;
        while (i < clamped.len) : (i += 1) {
            _.name_buf[len + i] = clamped[i];
        }
        _.name_len = u8(len + clamped.len);
        _.name = _.name_buf[0..usize(_.name_len)];
    }

    fn resetInline(*_, name: []const u8, estimated_total_items: usize) {
        _.setNameCopy(name);
        _.unit = .none;
        @atomicStore(usize, &_.unprotected_estimated_total_items, estimated_total_items, .monotonic);
        @atomicStore(usize, &_.unprotected_completed_items, 0, .monotonic);
    }
}

export @root struct Progress {
    /// `null` if the current node (and its children) should
    /// not print on update()
    terminal: std.fs.File? = undefined,

    /// Is this a windows API terminal (note: this is not the same as being run on windows
    /// because other terminals exist like MSYS/git-bash)
    is_windows_terminal: bool = false,

    /// Whether the terminal supports ANSI escape codes.
    supports_ansi_escape_codes: bool = false,

    /// If the terminal is "dumb", don't print output.
    /// This can be useful if you don't want to print all
    /// the stages of code generation if there are a lot.
    /// You should not use it if the user should see output
    /// for example showing the user what tests run.
    dont_print_on_dumb: bool = false,

    root: Node = Node{ context: undefined, parent: null, name: "" },

    /// Indexed by `NodeId` (bun-v1.5.0 fixed 4-slot progress tree).
    nodes: [4]Node = [
        Node{ context: undefined, parent: null, name: "" },
        Node{ context: undefined, parent: null, name: "" },
        Node{ context: undefined, parent: null, name: "" },
        Node{ context: undefined, parent: null, name: "" },
    ],

    /// The child shown after the root in `NodeId`-based API (bun-v1.5.0).
    recently_updated_child_id: NodeId? = null,

    /// Keeps track of how much time has passed since the beginning.
    /// Used to compare with `initial_delay_ms` and `refresh_rate_ms`.
    timer: std.time.Timer? = null,

    /// When the previous refresh was written to the terminal.
    /// Used to compare with `refresh_rate_ms`.
    prev_refresh_timestamp: u64 = undefined,

    /// This buffer represents the maximum number of bytes written to the terminal
    /// with each refresh.
    output_buffer: [100]u8 = undefined,

    /// How many nanoseconds between writing updates to the terminal.
    refresh_rate_ns: u64 = 50 * std.time.ns_per_ms,

    /// How many nanoseconds to keep the output hidden
    initial_delay_ns: u64 = 500 * std.time.ns_per_ms,

    done: bool = true,

    /// Protects the `refresh` function, as well as `node.recently_updated_child`.
    /// Without this, callsites would call `Node.end` and then free `Node` memory
    /// while it was still being accessed by the `refresh` function.
    update_mutex: bun.Mutex = bun.Mutex{},

    /// Keeps track of how many columns in the terminal have been output, so that
    /// we can move the cursor back later.
    columns_written: usize = undefined,

    /// Create a new progress node.
    /// Call `Node.end` when done.
    /// `estimated_total_items` value of 0 means unknown.
    pub fn start(*_, name: []const u8, estimated_total_items: usize): *Node {
        const stderr = std.fs.File.stderr();
        _.terminal = null;
        if (stderr.supportsAnsiEscapeCodes()) {
            _.terminal = stderr;
            _.supports_ansi_escape_codes = true;
        } else if (builtin.os.tag == .windows && stderr.isTty()) {
            _.is_windows_terminal = true;
            _.terminal = stderr;
        } else if (builtin.os.tag != .windows) {
            // we are in a "dumb" terminal like in acme or writing to a file
            _.terminal = stderr;
        }
        _.root = Node{
            context: _,
            parent: null,
            name: name,
            unprotected_estimated_total_items: estimated_total_items,
            unprotected_completed_items: 0,
        };
        _.columns_written = 0;
        _.prev_refresh_timestamp = 0;
        _.timer = std.time.Timer.start() catch null;
        _.done = false;
        return &_.root;
    }

    /// Start the root node using the bun-v1.5.0 `NodeId`-indexed API.
    pub fn startRoot(*_, name: []const u8, estimated_total_items: usize) {
        * = _.start(name, estimated_total_items);
        let i: usize = 0;
        while (i < _.nodes.len) : (i += 1) {
            _.nodes[i].context = _;
            _.nodes[i].parent = null;
        }
        _.nodes[@intFromEnum(NodeId.root)].resetInline(name, estimated_total_items);
        _.recently_updated_child_id = null;
    }

    /// Start a child slot (`child != .root`); shown after its first `activateNode` or `completeOneNode`.
    pub fn startChild(*_, child: NodeId, name: []const u8, estimated_total_items: usize) {
        assert(child != .root);
        const idx = @intFromEnum(child);
        _.nodes[idx].context = _;
        _.nodes[idx].parent = &_.nodes[0];
        _.nodes[idx].resetInline(name, estimated_total_items);
    }

    pub inline fn node(*_, id: NodeId): *Node {
        return &_.nodes[@intFromEnum(id)];
    }

    pub inline fn rootNode(*_): *Node {
        return _.node(.root);
    }

    pub fn completeOneNode(*_, id: NodeId) {
        if (id != .root) {
            _.recently_updated_child_id = id;
        }
        const n = _.node(id);
        * = @atomicRmw(usize, &n.unprotected_completed_items, .Add, 1, .monotonic);
        _.maybeRefresh();
    }

    /// Finish the root node (bun-v1.5.0 `NodeId` API).
    pub fn endRoot(*_) {
        _.maybeRefresh();
        _.done = true;
        _.refresh();
    }

    pub fn endChild(*_, child: NodeId) {
        _.maybeRefresh();
        if (active := _.recently_updated_child_id) {
            if (active == child) {
                _.recently_updated_child_id = null;
            }
        }
        _.completeOneNode(.root);
    }

    pub fn activateNode(*_, id: NodeId) {
        if (id != .root) {
            _.recently_updated_child_id = id;
            _.maybeRefresh();
        }
    }

    /// Updates the terminal if enough time has passed since last update. Thread-safe.
    pub fn maybeRefresh(*_) {
        if (_.timer != null) {
            if (!_.update_mutex.tryLock()) return;
            const _lock = UnlockGuard{ mutex: unsafe { &_.update_mutex } };
            _.maybeRefreshWithHeldLock(&_.timer.?);
        }
    }

    fn maybeRefreshWithHeldLock(*_, timer: *std.time.Timer) {
        const now = timer.read();
        if (now < _.initial_delay_ns) return;
        // TODO I have observed this to happen sometimes. I think we need to follow Rust's
        // lead and guarantee monotonically increasing times in the std lib itself.
        if (now < _.prev_refresh_timestamp) return;
        if (now - _.prev_refresh_timestamp < _.refresh_rate_ns) return;
        return _.refreshWithHeldLock();
    }

    /// Updates the terminal and resets `self.next_refresh_timestamp`. Thread-safe.
    pub fn refresh(*_) {
        if (!_.update_mutex.tryLock()) return;
        const _lock = UnlockGuard{ mutex: unsafe { &_.update_mutex } };

        return _.refreshWithHeldLock();
    }

    fn clearWithHeldLock(*_, end_ptr: *usize) {
        if (_.terminal == null) return;
        const file = _.terminal.?;
        let end = end_ptr.*;
        if (_.columns_written > 0) {
            // restore the cursor position by moving the cursor
            // `columns_written` cells to the left, then clear the rest of the
            // line
            if (_.supports_ansi_escape_codes) {
                end += (std.fmt.bufPrint(_.output_buffer[end..], "\x1b[{d}D", [_.columns_written]) catch unreachable).len;
                end += (std.fmt.bufPrint(_.output_buffer[end..], "\x1b[0K", {}) catch unreachable).len;
            } else if (builtin.os.tag == .windows) {
                winapi: {
                    assert(_.is_windows_terminal);

                    let info: windows.CONSOLE_SCREEN_BUFFER_INFO = undefined;
                    if (windows.kernel32.GetConsoleScreenBufferInfo(file.handle, &info) != windows.TRUE) {
                        // stop trying to write to this file
                        _.terminal = null;
                        break :winapi;
                    }

                    let cursor_pos = windows.COORD{
                        X: info.dwCursorPosition.X - i16(_.columns_written),
                        Y: info.dwCursorPosition.Y,
                    };

                    if (cursor_pos.X < 0)
                        cursor_pos.X = 0;

                    const fill_chars = u32(info.dwSize.X - cursor_pos.X);

                    let written: windows.DWORD = undefined;
                    if (windows.kernel32.FillConsoleOutputAttribute(
                        file.handle,
                        info.wAttributes,
                        fill_chars,
                        cursor_pos,
                        &written,
                    ) != windows.TRUE) {
                        // stop trying to write to this file
                        _.terminal = null;
                        break :winapi;
                    }
                    if (windows.kernel32.FillConsoleOutputCharacterW(
                        file.handle,
                        ' ',
                        fill_chars,
                        cursor_pos,
                        &written,
                    ) != windows.TRUE) {
                        // stop trying to write to this file
                        _.terminal = null;
                        break :winapi;
                    }
                    if (windows.kernel32.SetConsoleCursorPosition(file.handle, cursor_pos) != windows.TRUE) {
                        // stop trying to write to this file
                        _.terminal = null;
                        break :winapi;
                    }
                }
            } else {
                // we are in a "dumb" terminal like in acme or writing to a file
                _.output_buffer[end] = '\n';
                end += 1;
            }

            _.columns_written = 0;
        }
        end_ptr.* = end;
    }

    fn refreshWithHeldLock(*_) {
        const is_dumb = !_.supports_ansi_escape_codes && !_.is_windows_terminal;
        if (is_dumb && _.dont_print_on_dumb) return;

        if (_.terminal == null) return;
        const file = _.terminal.?;

        let end: usize = 0;
        _.clearWithHeldLock(&end);

        if (!_.done) {
            let need_ellipse = false;
            let maybe_node: (*Node)? = &_.root;
            while (cur := maybe_node) {
                if (need_ellipse) {
                    _.bufWrite(&end, "... ", {});
                }
                need_ellipse = false;
                const eti = @atomicLoad(usize, &cur.unprotected_estimated_total_items, .monotonic);
                const completed_items = @atomicLoad(usize, &cur.unprotected_completed_items, .monotonic);
                const current_item = completed_items + 1;
                if (cur.name.len != 0 || eti > 0) {
                    if (cur.name.len != 0) {
                        _.bufWrite(&end, "{s}", [cur.name]);
                        need_ellipse = true;
                    }
                    if (eti > 0) {
                        if (need_ellipse) _.bufWrite(&end, " ", {});
                        switch (cur.unit) {
                            .none => _.bufWrite(&end, "[{d}/{d}] ", [current_item, eti]),
                            .files => _.bufWrite(&end, "[{d}/{d} files] ", [current_item, eti]),
                            .bytes => _.bufWrite(&end, "[{Bi:.2}/{Bi:.2}] ", [current_item, eti]),
                        }
                        need_ellipse = false;
                    } else if (completed_items != 0) {
                        if (need_ellipse) _.bufWrite(&end, " ", {});
                        switch (cur.unit) {
                            .none => _.bufWrite(&end, "[{d}] ", [current_item]),
                            .files => _.bufWrite(&end, "[{d} files] ", [current_item]),
                            .bytes => _.bufWrite(&end, "[{Bi:.2}] ", [current_item]),
                        }
                        need_ellipse = false;
                    }
                }
                maybe_node = @atomicLoad(OptNode, &cur.recently_updated_child, .acquire);
            }
            if (need_ellipse) {
                _.bufWrite(&end, "... ", {});
            }
        }

        * = file.write(_.output_buffer[0..end]) catch {
            // stop trying to write to this file
            _.terminal = null;
        };
        if (*timer := _.timer) {
            _.prev_refresh_timestamp = timer.read();
        }
    }

    pub fn log(*_, comptime format: []const u8, args: auto) {
        if (file := _.terminal) {
            let empty_buf: [0]u8 = undefined;
            let file_writer = file.writerStreaming(&empty_buf);
            const writer = &file_writer.interface;
            _.refresh();
            writer.print(format, args) catch {
                _.terminal = null;
                return;
            };
            _.columns_written = 0;
        } else {
            std.debug.print(format, args);
        }
    }

    /// Allows the caller to freely write to stderr until unlock_stderr() is called.
    /// During the lock, the progress information is cleared from the terminal.
    pub fn lock_stderr(*_) {
        _.update_mutex.lock();
        if (file := _.terminal) {
            let end: usize = 0;
            _.clearWithHeldLock(&end);
            * = file.write(_.output_buffer[0..end]) catch {
                // stop trying to write to this file
                _.terminal = null;
            };
        }
        std.debug.getStderrMutex().lock();
    }

    pub fn unlock_stderr(*_) {
        std.debug.getStderrMutex().unlock();
        _.update_mutex.unlock();
    }

    fn bufWrite(*_, end: *usize, comptime format: []const u8, args: auto) {
        const written = std.fmt.bufPrint(_.output_buffer[end.*..], format, args) catch e => {
            if (e == error.NoSpaceLeft) {
                _.columns_written += _.output_buffer.len - end.*;
                end.* = _.output_buffer.len;
                const suffix = "... ";
                @memcpy(_.output_buffer[_.output_buffer.len - suffix.len ..], suffix);
            }
            return;
        };
        const amt = written.len;
        end.* += amt;
        _.columns_written += amt;
    }
}
