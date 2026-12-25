// Source: bun-v1.5.0 src/jsc/unsettled_top_level_await.rs | Eco: bun-only

//! The warning for an entry point that nothing can finish anymore, in Node's words.

pub type JSGlobalObject = *!?;
pub type BunStringPtr = *!?;

/// No more of a line is shown.
pub const MAX_LINE_LENGTH: usize = 1024;
pub const MAIN_FILE_NAME: string = "[bun-main]";

pub const CollectCallback = *const fn (*!?, BunStringPtr, i32, i32) callconv(.c);

pub @c {
    fn Bun__forEachSuspendedTopLevelAwait(
        global: JSGlobalObject,
        context: *!?,
        callback: CollectCallback,
    );
}

/// Owned byte buffer with deterministic `~init()` deallocation.
pub struct ByteBuffer {
    ptr: ([*]u8)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn slice(): []const u8 {
        if (p := _.ptr) {
            return unsafe { p[0.._.len] };
        }
        return "";
    }

    fn reserve(*_, additional: usize) {
        const needed = _.len + additional;
        if (needed <= _.cap) return;
        let new_cap = if (_.cap == 0) 64 else _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        let next = unsafe { std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM") };
        if (old := _.ptr) {
            if (_.len > 0) {
                unsafe { @memcpy(next[0.._.len], old[0.._.len]); }
            }
            unsafe { std.heap.c_allocator.free(old[0.._.cap]); }
        }
        _.ptr = next.ptr;
        _.cap = new_cap;
    }

    fn push(*_, b: u8) {
        _.reserve(1);
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = b; }
            _.len += 1;
        }
    }

    fn appendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        _.reserve(data.len);
        if (p := _.ptr) {
            unsafe { @memcpy(p[_.len .. _.len + data.len], data); }
            _.len += data.len;
        }
    }

    fn appendDecimalI32(*_, value: i32) {
        let buf: [16]u8 = undefined;
        let n = value;
        if (n == 0) {
            _.push('0');
            return;
        }
        let neg = false;
        let u: u32 = 0;
        if (n < 0) {
            neg = true;
            u = @intCast(-@as(i64, n));
        } else {
            u = @intCast(n);
        }
        let pos: usize = 16;
        while (u > 0) {
            pos -= 1;
            const digit: u8 = @intCast(u % 10);
            buf[pos] = '0' + digit;
            u /= 10;
        }
        if (neg) {
            pos -= 1;
            buf[pos] = '-';
        }
        _.appendSlice(buf[pos..16]);
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

/// One suspended top-level await entry collected from JSC.
pub struct SuspendedEntry {
    url: ByteBuffer = ByteBuffer{},
    /// One-based, or 0.
    line: i32 = 0,
    column: i32 = 0,

    fn writeName(out: *ByteBuffer) {
        const path = _.url.slice();
        const name = basenameBytes(path);
        if (std.mem.eql(u8, name, "[eval]") || std.mem.eql(u8, name, "[stdin]")) {
            out.appendSlice(name);
        } else if (isAbsolutePath(path)) {
            out.appendSlice("file://");
            out.appendSlice(path);
        } else {
            out.appendSlice(path);
        }
    }

    fn writeSourceLine(
        out: *ByteBuffer,
        main_path: ([]const u8)?,
        eval_source: ([]const u8)?,
        is_compiled_fn: *const fn ([]const u8): bool,
        read_file_fn: *const fn ([]const u8, *ByteBuffer): bool,
    ) {
        const path = _.url.slice();
        if (_.line <= 0 || unsafe { is_compiled_fn(path) }) {
            return;
        }
        let file_buf = ByteBuffer{};
        let text: []const u8 = "";
        let use_eval = false;
        if (src := eval_source) {
            if (mp := main_path) {
                if (std.mem.eql(u8, mp, path)) {
                    text = src;
                    use_eval = true;
                }
            }
        }
        if (!use_eval) {
            if (unsafe { read_file_fn(path, &file_buf) }) {
                text = file_buf.slice();
            }
        }
        const target_idx: usize = @intCast(_.line - 1);
        const raw_line = nthLine(text, target_idx);
        if (raw_line == null) return;
        let line = raw_line.?;
        if (line.len > 0 && line[line.len - 1] == '\r') {
            line = line[0 .. line.len - 1];
        }
        const col_units: usize = if (_.column > 1) @intCast(_.column - 1) else 0;
        const start_offset = byteOffsetOfUtf16(line, col_units);
        const rel = std.mem.indexOf(u8, line[start_offset..], "await");
        if (rel == null) return;
        const caret = start_offset + rel.?;

        out.push(':');
        out.appendDecimalI32(_.line);
        out.push('\n');

        let shown = if (line.len < MAX_LINE_LENGTH) line.len else MAX_LINE_LENGTH;
        // Do not slice inside a multi-byte UTF-8 character.
        while (shown > 0 && shown < line.len && (line[shown] & 0xC0) == 0x80) {
            shown -= 1;
        }
        out.appendSlice(line[0..shown]);
        if (caret >= shown) return;

        out.push('\n');
        let offset: usize = 0;
        while (offset < caret) {
            // Preserve tabs so the caret lands under the exact column.
            out.push(if (line[offset] == '\t') '\t' else ' ');
            offset += wtf8ByteSequenceLength(line[offset]);
        }
        out.push('^');
    }

    fn write(
        out: *ByteBuffer,
        main_path: ([]const u8)?,
        eval_source: ([]const u8)?,
        is_compiled_fn: *const fn ([]const u8): bool,
        read_file_fn: *const fn ([]const u8, *ByteBuffer): bool,
    ) {
        out.appendSlice("Warning: Detected unsettled top-level await at ");
        _.writeName(out);
        _.writeSourceLine(out, main_path, eval_source, is_compiled_fn, read_file_fn);
        out.appendSlice("\n\n");
    }
}

/// Owned list of `SuspendedEntry` items with deterministic `~init()` cleanup.
pub struct SuspendedList {
    ptr: ([*]SuspendedEntry)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn push(*_, url_bytes: []const u8, line: i32, column: i32) {
        if (_.len == _.cap) {
            const new_cap = if (_.cap == 0) 8 else _.cap * 2;
            let next = unsafe { std.heap.c_allocator.alloc(SuspendedEntry, new_cap) catch @panic("OOM") };
            if (old := _.ptr) {
                if (_.len > 0) {
                    unsafe { @memcpy(next[0.._.len], old[0.._.len]); }
                }
                unsafe { std.heap.c_allocator.free(old[0.._.cap]); }
            }
            _.ptr = next.ptr;
            _.cap = new_cap;
        }
        let url_buf = ByteBuffer{};
        url_buf.appendSlice(url_bytes);
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe {
                p[_.len] = SuspendedEntry{
                    url: move url_buf,
                    line: line,
                    column: column,
                };
            }
            _.len += 1;
        }
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                unsafe { p[i].url.~init(); }
            }
            unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

/// Returns the byte length of a WTF-8 / UTF-8 sequence from its leading byte.
pub fn wtf8ByteSequenceLength(first_byte: u8): usize {
    if (first_byte < 0x80) return 1;
    if ((first_byte & 0xE0) == 0xC0) return 2;
    if ((first_byte & 0xF0) == 0xE0) return 3;
    if ((first_byte & 0xF8) == 0xF0) return 4;
    return 1;
}

/// Converts a UTF-16 code unit column offset into a UTF-8 byte offset within `line`.
pub fn byteOffsetOfUtf16(line: []const u8, units: usize): usize {
    let seen: usize = 0;
    let offset: usize = 0;
    while (offset < line.len && seen < units) {
        const width = wtf8ByteSequenceLength(line[offset]);
        seen += if (width == 4) 2 else 1;
        offset += width;
    }
    return if (offset < line.len) offset else line.len;
}

fn nthLine(text: []const u8, target: usize): ([]const u8)? {
    let current: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        if (text[i] == '\n') {
            if (current == target) return text[start..i];
            current += 1;
            start = i + 1;
        }
    }
    if (current == target && start <= text.len) {
        return text[start..text.len];
    }
    return null;
}

fn basenameBytes(path: []const u8): []const u8 {
    let i: usize = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') {
            return path[i + 1 .. path.len];
        }
    }
    return path;
}

fn isAbsolutePath(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/') return true;
    if (path.len >= 3 && path[1] == ':' && (path[2] == '\\' || path[2] == '/')) return true;
    return false;
}

/// Formats and reports unsettled top-level await warnings when the event loop drains
/// with a pending entry point (setting exit code 13 unless overridden).
pub fn reportUnsettledEntryPoint(
    global: JSGlobalObject,
    is_pending: bool,
    exit_code: *u8,
    unhandled_error_counter: usize,
    no_warnings: bool,
    main_path: ([]const u8)?,
    eval_source: ([]const u8)?,
    collect_cb: CollectCallback,
    is_compiled_fn: *const fn ([]const u8): bool,
    read_file_fn: *const fn ([]const u8, *ByteBuffer): bool,
    write_error_fn: *const fn ([]const u8),
) {
    if (!is_pending || exit_code.* != 0 || unhandled_error_counter != 0) {
        return;
    }
    exit_code.* = 13;
    if (no_warnings) {
        return;
    }

    let suspended = SuspendedList{};
    unsafe {
        Bun__forEachSuspendedTopLevelAwait(global, @ptrCast(&suspended), collect_cb);
    }

    let report = ByteBuffer{};
    let emitted: usize = 0;
    if (items := suspended.ptr) {
        let i: usize = 0;
        while (i < suspended.len) : (i += 1) {
            const url_slice = unsafe { items[i].url.slice() };
            if (!std.mem.eql(u8, url_slice, MAIN_FILE_NAME)) {
                unsafe {
                    items[i].write(&report, main_path, eval_source, is_compiled_fn, read_file_fn);
                }
                emitted += 1;
            }
        }
    }

    if (emitted == 0) {
        // Waiting on something else, such as a plugin's `onLoad`.
        let fallback = SuspendedEntry{ line: 0, column: 0 };
        if (mp := main_path) {
            fallback.url.appendSlice(mp);
        }
        report.appendSlice("Warning: The load of ");
        fallback.writeName(&report);
        report.appendSlice(" never finished, and nothing is left to wait for\n\n");
    }

    unsafe { write_error_fn(report.slice()); }
}
