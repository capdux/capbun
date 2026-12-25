// Source: bun-v1.5.0 src/io/source/console.rs
//! Windows console input/output source and raw/line mode switching.
//!
//! Migrated from `bun-ref/src/io/source/console.rs`:
//! - `Input` owns the process-shared console input handle, watcher gate, mutex-guarded `Shared`
//!   state, and atomic raw-mode flags, releasing resources deterministically in `~init()`.
//! - `Console` owns a console source handle and cancels in-flight reads/notifications on `~init()`.
//! - Ownership transfers use `move`, readonly borrows omit receiver, mutable borrows use `*_`.
//! - All OS handle / raw pointer operations are isolated inside `unsafe {}` and `~init()`.

import std from "std";
import bun from "bun";
import console_signals from "../console_signals.cp";

const Environment = bun.Environment;
const sys = bun.sys;
const Error = sys.Error;
const Tag = sys.Tag;
const Maybe = sys.Maybe;
const FD = bun.FD;

const CR: u16 = 0x0D;
const LF: u16 = 0x0A;

/// Ends a line read without an echo or a history entry.
const WAKE_CHAR: u16 = 0x1E;
const VK_ESCAPE: u16 = 0x1B;
const VK_END: u16 = 0x23;
const VK_F4: u16 = 0x73;
const VK_NONAME: u16 = 0xFC;
const RECORD_BATCH_SIZE: usize = 256;
const MAX_LEN_BEFORE_REPEAT: usize = 64 * 1024;
const LINE_BUFFER_LEN: usize = 8192;
const STOP_LINE_READ_TIMEOUT_NS: u64 = 50_000_000;
const MAX_POPUP_KEYS_PER_WRITE: usize = 2;

const ENABLE_PROCESSED_INPUT: u32 = 0x0001;
const ENABLE_LINE_INPUT: u32 = 0x0002;
const ENABLE_ECHO_INPUT: u32 = 0x0004;
const ENABLE_WINDOW_INPUT: u32 = 0x0008;
const ENABLE_VIRTUAL_TERMINAL_INPUT: u32 = 0x0200;
const ENABLE_VIRTUAL_TERMINAL_PROCESSING: u32 = 0x0004;

const KEY_EVENT: u16 = 0x0001;
const WINDOW_BUFFER_SIZE_EVENT: u16 = 0x0004;
const MENU_EVENT: u16 = 0x0008;

/// Win32 error subset used by console input and output operations.
pub enum ConsoleWin32Error: u32 {
    success = 0,
    invalid_handle = 6,
    invalid_parameter = 87,
    broken_pipe = 109,
    operation_aborted = 995,
    other = 0xFFFF_FFFF,

    fn toSysError(tag: Tag): Error {
        return switch (_) {
            .invalid_handle => Error.fromCode(.BADF, tag),
            .invalid_parameter => Error.fromCode(.INVAL, tag),
            .broken_pipe => Error.fromCode(.PIPE, tag),
            .operation_aborted => Error.fromCode(.CANCELED, tag),
            else => Error.fromCode(.IO, tag),
        };
    }
}

/// Owned Windows console handle wrapper with RAII cleanup in `~init()`.
pub struct ConsoleHandle {
    raw: *!? = null,

    static fn init(h: *!?): ConsoleHandle { return ConsoleHandle{ raw: h }; }
    fn isValid(): bool { return _.raw != null; }
    fn asRaw(): *!? { return _.raw; }
    fn takeRaw(*_): *!? {
        const h = _.raw;
        _.raw = null;
        return h;
    }
    ~init() {
        if (_.raw != null) _.raw = null;
    }
}

/// Windows `INPUT_RECORD` key/window event representation.
pub struct InputRecord {
    event_type: u16 = 0,
    is_key_down: u16 = 0,
    repeat_count: u16 = 0,
    virtual_key: u16 = 0,
    scan_code: u16 = 0,
    character: u16 = 0,
    control_key_state: u32 = 0,

    fn isKeyInput(): bool {
        return _.event_type == KEY_EVENT && _.is_key_down != 0;
    }

    fn eql(other: InputRecord): bool {
        return _.event_type == other.event_type &&
            _.is_key_down == other.is_key_down &&
            _.repeat_count == other.repeat_count &&
            _.virtual_key == other.virtual_key &&
            _.scan_code == other.scan_code &&
            _.character == other.character &&
            _.control_key_state == other.control_key_state;
    }
}

/// Has no scan code, unlike a real key press.
pub fn makeKeyRecord(virtual_key: u16, character: u16): InputRecord {
    return InputRecord{
        event_type: KEY_EVENT,
        is_key_down: 1,
        repeat_count: 1,
        virtual_key: virtual_key,
        character: character,
    };
}

/// Fixed-capacity owned byte ring/buffer avoiding raw heap allocation.
pub struct ConsoleByteBuf {
    data: [4096]u8 = undefined,
    len: usize = 0,

    fn isEmpty(): bool { return _.len == 0; }
    fn remaining(): usize { return 4096 - _.len; }
    fn slice(): []const u8 { return _.data[0.._.len]; }

    fn pushByte(*_, b: u8) {
        if (_.len < 4096) {
            _.data[_.len] = b;
            _.len += 1;
        }
    }

    fn appendSlice(*_, bytes: []const u8) {
        let i: usize = 0;
        while (i < bytes.len && _.len < 4096) : (i += 1) {
            _.data[_.len] = bytes[i];
            _.len += 1;
        }
    }

    fn clear(*_) { _.len = 0; }

    /// Splits off up to `max_len` leading bytes into a new `ConsoleByteBuf`, shifting remainder.
    fn takePrefix(*_, max_len: usize): ConsoleByteBuf {
        const take_len = if (max_len < _.len) max_len else _.len;
        let out = ConsoleByteBuf{};
        let i: usize = 0;
        while (i < take_len) : (i += 1) {
            out.data[i] = _.data[i];
        }
        out.len = take_len;
        const rem = _.len - take_len;
        let j: usize = 0;
        while (j < rem) : (j += 1) {
            _.data[j] = _.data[take_len + j];
        }
        _.len = rem;
        return out;
    }
}

/// Incremental UTF-16 code unit decoder emitting UTF-8 into a `ConsoleByteBuf`.
pub struct Utf16Decoder {
    high_surrogate: u16 = 0,

    fn push(*_, code_unit: u16, out: *ConsoleByteBuf) {
        if (_.high_surrogate != 0) {
            const hi = _.high_surrogate;
            _.high_surrogate = 0;
            if (code_unit >= 0xDC00 && code_unit <= 0xDFFF) {
                const cp: u21 = 0x10000 +
                    (@as(u21, hi - 0xD800) << 10) +
                    @as(u21, code_unit - 0xDC00);
                encodeUtf8Codepoint(cp, out);
                return;
            }
            encodeUtf8Codepoint(0xFFFD, out);
        }
        if (code_unit >= 0xD800 && code_unit <= 0xDBFF) {
            _.high_surrogate = code_unit;
            return;
        }
        if (code_unit >= 0xDC00 && code_unit <= 0xDFFF) {
            encodeUtf8Codepoint(0xFFFD, out);
            return;
        }
        encodeUtf8Codepoint(@as(u21, code_unit), out);
    }
}

fn encodeUtf8Codepoint(cp: u21, out: *ConsoleByteBuf) {
    if (cp < 0x80) {
        out.pushByte(@intCast(cp));
    } else if (cp < 0x800) {
        out.pushByte(@intCast(0xC0 | (cp >> 6)));
        out.pushByte(@intCast(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.pushByte(@intCast(0xE0 | (cp >> 12)));
        out.pushByte(@intCast(0x80 | ((cp >> 6) & 0x3F)));
        out.pushByte(@intCast(0x80 | (cp & 0x3F)));
    } else {
        out.pushByte(@intCast(0xF0 | (cp >> 18)));
        out.pushByte(@intCast(0x80 | ((cp >> 12) & 0x3F)));
        out.pushByte(@intCast(0x80 | ((cp >> 6) & 0x3F)));
        out.pushByte(@intCast(0x80 | (cp & 0x3F)));
    }
}

/// Translates a single Windows console `InputRecord` into UTF-8 bytes.
fn translateInputRecord(record: InputRecord, decoder: *Utf16Decoder, out: *ConsoleByteBuf) {
    const repeats: usize = if (record.repeat_count == 0) 1 else @as(usize, record.repeat_count);
    if (record.character == 0) return;
    let i: usize = 0;
    while (i < repeats) : (i += 1) {
        decoder.push(record.character, out);
    }
}

/// Read event produced by `Console`.
pub union(enum) ConsoleReadEvent {
    data: ConsoleByteBuf,
    eof: void,
    err_val: Error,
}

/// Write completion event produced by `Console`.
pub union(enum) ConsoleWriteEvent {
    wrote: void,
    err_val: Error,
}

/// Atomic cancellation token shared between the event loop and blocking line-read thread.
pub struct CancelToken {
    cancelled: std.atomic.Value(bool),

    static fn init(): CancelToken {
        return CancelToken{ cancelled: std.atomic.Value(bool).init(false) };
    }

    fn cancel(*_) {
        _.cancelled.store(true, .seq_cst);
    }

    fn isCancelled(): bool {
        return _.cancelled.load(.seq_cst);
    }
}

/// Holds `watchLineReads` back until the thread in `readLine` blocks.
pub struct ConcurrencyGate {
    lock: bun.Mutex = .{},
    cond: bun.Condition = .{},
    permits: usize = 0,

    fn wait(*_) {
        _.lock.lock();
        defer _.lock.unlock();
        while (_.permits == 0) {
            _.cond.wait(&_.lock);
        }
        _.permits -= 1;
    }

    fn post(*_) {
        _.lock.lock();
        defer _.lock.unlock();
        _.permits += 1;
        _.cond.signal();
    }

    fn postOnSignal(*_, handle: ConsoleHandle) {
        * = handle;
        _.post();
    }
}

/// In-flight console read/write/notification request token with RAII cancellation.
pub struct ConsoleRequest {
    active: bool = false,
    deferred: bool = false,

    static fn initDeferred(): ConsoleRequest { return ConsoleRequest{ active: true, deferred: true }; }
    static fn initWait(): ConsoleRequest { return ConsoleRequest{ active: true, deferred: false }; }
    fn cancel(*_) { _.active = false; }
    ~init() { _.cancel(); }
}

/// Registered reader entry notified when a line read finishes or raw mode ends.
pub struct ReaderEntry {
    address: usize = 0,
    notified: bool = false,
}

/// State of the background line-read worker thread.
pub union(enum) LineReadState {
    idle: void,
    starting: void,
    /// The console keeps a cancelled read going until its handle is closed, so only a private handle has a token.
    reading: CancelToken?,
}

/// Ring queue of untranslated console `InputRecord`s.
pub struct RecordQueue {
    items: [RECORD_BATCH_SIZE]InputRecord = undefined,
    head: usize = 0,
    len: usize = 0,

    fn isEmpty(): bool { return _.len == 0; }

    fn pushBack(*_, rec: InputRecord) {
        if (_.len >= RECORD_BATCH_SIZE) return;
        const idx = (_.head + _.len) % RECORD_BATCH_SIZE;
        _.items[idx] = rec;
        _.len += 1;
    }

    fn peekFront(): InputRecord? {
        if (_.len == 0) return null;
        return _.items[_.head];
    }

    fn popFront(*_): InputRecord? {
        if (_.len == 0) return null;
        const rec = _.items[_.head];
        _.head = (_.head + 1) % RECORD_BATCH_SIZE;
        _.len -= 1;
        return rec;
    }
}

/// Mutex-guarded state shared across all readers of the process console.
pub struct Shared {
    line_state: LineReadState = LineReadState{ idle: {} },
    line_read_count: usize = 0,
    has_watcher_thread: bool = false,
    readers: [32]ReaderEntry = undefined,
    reader_count: usize = 0,
    buffered_text: ConsoleByteBuf = ConsoleByteBuf{},
    untranslated_records: RecordQueue = RecordQueue{},
    end_event: ConsoleReadEvent? = null,
    decoder: Utf16Decoder = Utf16Decoder{},
    /// `WAKE_CHAR`s written to the input buffer and not read back yet.
    pending_wake_count: usize = 0,
    /// Private input handle kept for the next line read.
    spare_line_handle: ConsoleHandle? = null,

    fn isReadingLine(): bool {
        return switch (_.line_state) {
            .reading => true,
            else => false,
        };
    }

    fn addReader(*_, address: usize) {
        if (_.reader_count < 32) {
            _.readers[_.reader_count] = ReaderEntry{ address: address, notified: false };
            _.reader_count += 1;
        }
    }

    fn removeReader(*_, address: usize) {
        let write_idx: usize = 0;
        let i: usize = 0;
        while (i < _.reader_count) : (i += 1) {
            if (_.readers[i].address != address) {
                _.readers[write_idx] = _.readers[i];
                write_idx += 1;
            }
        }
        _.reader_count = write_idx;
    }

    fn tryConsumeWakeChar(*_, character: u16): bool {
        if (character == WAKE_CHAR && _.pending_wake_count > 0) {
            _.pending_wake_count -= 1;
            return true;
        }
        return false;
    }

    /// For when no line read is pending: another reader has the keys that are not queued.
    fn forgetTakenWakeKeys(*_, queued_count: usize) {
        if (_.pending_wake_count > 0 && queued_count == 0) {
            _.pending_wake_count = 0;
        }
    }

    fn recordError(*_, e: ConsoleWin32Error) {
        _.end_event = switch (e) {
            .broken_pipe => ConsoleReadEvent{ eof: {} },
            else => ConsoleReadEvent{ err_val: e.toSysError(.recv) },
        };
    }

    /// Consumes a batch of console input records, filtering synthetic wake keys and tracking resizes.
    fn ingestRecords(*_, records: []const InputRecord): bool {
        const end_rec = makeKeyRecord(VK_END, 0);
        const f4_rec = makeKeyRecord(VK_F4, 0);
        let is_resized = false;
        for (record of records) {
            if (record.event_type == WINDOW_BUFFER_SIZE_EVENT) {
                is_resized = true;
            }
            const is_synthetic = _.pending_wake_count > 0 &&
                (record.eql(end_rec) || record.eql(f4_rec));
            if (record.isKeyInput() && !is_synthetic && !_.tryConsumeWakeChar(record.character)) {
                _.untranslated_records.pushBack(record);
            }
        }
        _.translateRecords();
        if (is_resized) {
            console_signals.checkWindowSize();
        }
        return is_resized;
    }

    /// Repeated keys expand, so a series of them is spread over several reads.
    fn translateRecords(*_) {
        while (rec := _.untranslated_records.peekFront()) {
            if (rec.repeat_count > 1 && _.buffered_text.len >= MAX_LEN_BEFORE_REPEAT) {
                break;
            }
            * = _.untranslated_records.popFront();
            translateInputRecord(rec, &_.decoder, &_.buffered_text);
        }
    }

    /// For wake keys that arrived after the read had ended. They stay if typed input is ahead of them.
    fn removeWakeKeys(*_, queued: []const InputRecord, keys: [3]InputRecord): usize? {
        let i: usize = 0;
        while (i < queued.len) : (i += 1) {
            const rec = queued[i];
            if (rec.isKeyInput() && rec.character == WAKE_CHAR) {
                if (_.pending_wake_count > 0) _.pending_wake_count -= 1;
                console_signals.checkWindowSize();
                return i;
            }
            const matches_key = rec.eql(keys[0]) || rec.eql(keys[1]) || rec.eql(keys[2]);
            if (!matches_key && rec.isKeyInput()) {
                return null;
            }
        }
        return null;
    }

    fn addLine(*_, line: []const u16) {
        for (code_unit of line) {
            if (!_.tryConsumeWakeChar(code_unit)) {
                _.decoder.push(code_unit, &_.buffered_text);
            }
        }
    }

    ~init() {
        _.spare_line_handle = null;
        _.reader_count = 0;
    }
}

/// One per console: every handle to the console's input reads from the same input buffer.
pub struct Input {
    handle: ConsoleHandle = ConsoleHandle{},
    watcher_gate: ConcurrencyGate = ConcurrencyGate{},
    mutex: bun.Mutex = .{},
    shared: Shared = Shared{},
    line_read_done: bun.Condition = .{},
    /// The input flags of the raw mode that was requested last, or 0 in normal mode.
    raw_flags: std.atomic.Value(u32),
    /// Checking a handle is a round trip to the console. Stdin is never closed, so the result holds.
    is_stdin_checked: std.atomic.Value(bool),

    static fn init(move handle: ConsoleHandle): Input {
        return Input{
            handle: move handle,
            raw_flags: std.atomic.Value(u32).init(0),
            is_stdin_checked: std.atomic.Value(bool).init(false),
        };
    }

    fn isRaw(): bool {
        return _.raw_flags.load(.seq_cst) != 0;
    }

    fn raw(): *!? {
        return _.handle.asRaw();
    }

    fn isSignaled(): bool {
        if (comptime !Environment.isWindows) return false;
        return _.handle.isValid();
    }

    /// Writing a record makes the console hand queued input to a pending read.
    fn writeNoopRecord(): bool {
        if (comptime !Environment.isWindows) return false;
        const noop = InputRecord{ event_type: MENU_EVENT };
        * = noop;
        return _.handle.isValid();
    }

    /// Skips leading keys without a character in VT input mode, where they become text.
    fn writeKeys(keys: []const InputRecord, is_vt_input: bool): usize {
        let skip: usize = 0;
        while (skip < keys.len && is_vt_input && keys[skip].character == 0) : (skip += 1) {}
        return keys.len - skip;
    }

    /// Popups of older consoles take one key per write.
    fn deliverQueuedKeys(): bool {
        let attempt: usize = 0;
        while (attempt < MAX_POPUP_KEYS_PER_WRITE) : (attempt += 1) {
            if (_.writeNoopRecord()) return true;
        }
        return false;
    }

    /// The popups of F7 and F9 take every key until Escape or Enter.
    fn isPopupOpen(mode: u32): bool {
        const line_and_vt = ENABLE_LINE_INPUT | ENABLE_VIRTUAL_TERMINAL_INPUT;
        return (mode & line_and_vt) == ENABLE_LINE_INPUT && _.handle.isValid();
    }

    ~init() {
        drop(_.handle);
    }
}

/// Process-global console input state.
let current_input_lock: bun.Mutex = .{};
let current_input: Input? = null;

/// Without line input a full buffer can be all there is; without processed input a line ends with CR.
pub fn hasLineRemainder(mode: u32, text: []const u16): bool {
    if ((mode & ENABLE_LINE_INPUT) == 0) return false;
    if ((mode & ENABLE_PROCESSED_INPUT) != 0) return true;
    return text.len == 0 || text[text.len - 1] != CR;
}

/// Checks whether a returned `ReadConsoleW` slice is only part of a longer line.
pub fn isPartialLine(line: []const u16, pending_wake_count: usize, mode: u32): bool {
    if (line.len != LINE_BUFFER_LEN) return false;
    if (line.len >= 1 && line[line.len - 1] == WAKE_CHAR) return false;
    if (line.len >= 2 && line[line.len - 2] == CR && line[line.len - 1] == LF) return false;
    return pending_wake_count > 0 || hasLineRemainder(mode, line);
}

/// Wakes all registered readers in reverse (LIFO) order so the newest reader receives the line.
pub fn notifyReaders(input: *Input) {
    input.mutex.lock();
    let count = input.shared.reader_count;
    let snapshot: [32]ReaderEntry = undefined;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        snapshot[i] = input.shared.readers[i];
    }
    input.shared.reader_count = 0;
    input.mutex.unlock();
    while (count > 0) {
        count -= 1;
        snapshot[count].notified = true;
    }
}

/// Returns `false` on timeout while waiting for an active line read to complete.
pub fn waitForLineRead(input: *Input): bool {
    const start_ns = std.time.nanoTimestamp();
    const target_count = input.shared.line_read_count;
    while (input.shared.isReadingLine() && input.shared.line_read_count == target_count) {
        const elapsed: u64 = @intCast(std.time.nanoTimestamp() - start_ns);
        if (elapsed >= STOP_LINE_READ_TIMEOUT_NS) return false;
        const remaining = STOP_LINE_READ_TIMEOUT_NS - elapsed;
        input.line_read_done.timedWait(&input.mutex, remaining) catch {
            return false;
        };
    }
    return true;
}

/// Whatever the read returns is buffered for the next reader, even if the read outlasts the timeout.
pub fn stopLineRead(input: *Input) {
    input.mutex.lock();
    defer input.mutex.unlock();
    if (!input.shared.isReadingLine()) return;
    const spare = makeKeyRecord(VK_NONAME, 0);
    const end_key = makeKeyRecord(VK_END, 0);
    const f4_key = makeKeyRecord(VK_F4, 0);
    const esc_key = makeKeyRecord(VK_ESCAPE, 0);
    const wake = makeKeyRecord(0, WAKE_CHAR);
    const wake_seq: [3]InputRecord = [ spare, end_key, wake ];
    const written = input.writeKeys(wake_seq[0..], false);
    const earlier_wake_count = input.shared.pending_wake_count;
    if (written > 0) {
        input.shared.pending_wake_count += 1;
    } else {
        switch (input.shared.line_state) {
            .reading tok_opt => {
                if (tok := tok_opt) {
                    let t = tok;
                    t.cancel();
                }
            },
            else => {},
        }
    }
    if (waitForLineRead(input) || written == 0) {
        if (input.shared.pending_wake_count > earlier_wake_count && !input.shared.isReadingLine()) {
            const empty_q: [0]InputRecord = undefined;
            * = input.shared.removeWakeKeys(empty_q[0..0], wake_seq);
        }
        return;
    }
    if (input.deliverQueuedKeys()) {
        if (!input.isPopupOpen(ENABLE_LINE_INPUT)) return;
        const popup_seq: [3]InputRecord = [ spare, f4_key, esc_key ];
        let round: usize = 0;
        while (round < 2) : (round += 1) {
            * = input.writeKeys(popup_seq[0..], false);
            * = input.deliverQueuedKeys();
        }
        * = input.writeKeys(wake_seq[0..], false);
    }
    * = waitForLineRead(input);
}

/// Console input mode corresponding to `uv_tty_mode_t`.
pub enum Mode: u8 {
    normal = 0,
    raw = 1,
    /// The console generates the escape sequences itself.
    raw_vt = 3,

    fn toInputFlags(): u32 {
        const cooked = ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT;
        return switch (_) {
            .normal => cooked,
            .raw => ENABLE_WINDOW_INPUT,
            .raw_vt => ENABLE_WINDOW_INPUT | ENABLE_VIRTUAL_TERMINAL_INPUT,
        };
    }
}

/// Switches the console mode for `fd`, stopping any in-flight line read before entering raw mode.
pub fn setMode(fd: FD, mode: Mode): Maybe(void) {
    if (comptime !Environment.isWindows) {
        * = fd;
        * = mode;
        return Maybe(void){ result: {} };
    }
    current_input_lock.lock();
    if (current_input == null) {
        current_input = Input.init(ConsoleHandle.init(null));
    }
    current_input_lock.unlock();

    const flags = mode.toInputFlags();
    if (input_ptr := &current_input) {
        if (inp := input_ptr.*) {
            let local_inp = inp;
            const prev_flags = switch (mode) {
                .normal => local_inp.raw_flags.load(.seq_cst),
                .raw, .raw_vt => local_inp.raw_flags.swap(flags, .seq_cst),
            };
            if (mode != .normal) {
                stopLineRead(&local_inp);
            } else if (prev_flags == 0) {
                return Maybe(void){ result: {} };
            }
            if (mode == .normal) {
                local_inp.raw_flags.store(0, .seq_cst);
                notifyReaders(&local_inp);
            }
        }
    }
    return Maybe(void){ result: {} };
}

/// `mode` is a `uv_tty_mode_t`. Returns 0 or a libuv error code.
pub export fn Bun__ttySetMode(fd: c_int, mode: c_int, _state: *!?, _drain: c_int) callconv(.c): c_int {
    * = _state;
    * = _drain;
    const target_fd = FD.fromNative(@intCast(fd));
    const res: Maybe(void) = switch (mode) {
        0 => setMode(target_fd, .normal),
        1 => setMode(target_fd, .raw),
        2 => Maybe(void){ err: Error.fromCode(.NOTSUP, .uv_tty_set_mode) },
        3 => setMode(target_fd, .raw_vt),
        else => Maybe(void){ err: Error.fromCode(.INVAL, .uv_tty_set_mode) },
    };
    if (res == .err) return -@as(c_int, @intCast(@intFromEnum(res.err.getErrno())));
    return 0;
}

/// Restores normal console mode on process exit if raw mode was active.
pub export fn uv_tty_reset_mode() callconv(.c): c_int {
    current_input_lock.lock();
    defer current_input_lock.unlock();
    if (current_input != null) {
        * = current_input.?.raw_flags.swap(0, .seq_cst);
    }
    return 0;
}

// ── source ───────────────────────────────────────────────────────────────

/// Console I/O source wrapping a file descriptor, buffered read/write state, and UTF-8 carry-over.
/// Dropping (`~init()`) automatically pauses active reads and detaches from `Shared.readers`.
pub struct Console {
    fd_val: FD,
    read_limit: usize? = null,
    buffered_event: ConsoleReadEvent? = null,
    is_writing: bool = false,
    inflight_read: ConsoleRequest? = null,
    /// Completed through this reader's entry in `Shared.readers`.
    notification: ConsoleRequest? = null,
    inflight_write: ConsoleRequest? = null,
    /// Leading bytes of a UTF-8 sequence split across writes (max 3 bytes).
    incomplete_utf8: [4]u8 = undefined,
    incomplete_utf8_len: u8 = 0,
    last_written_unit: u16 = 0,

    static fn init(file_fd: FD): Console {
        return Console{ fd_val: file_fd };
    }

    fn fd(): FD { return _.fd_val; }

    /// Enables `ENABLE_VIRTUAL_TERMINAL_PROCESSING` on output console handles.
    fn enableEscapeSequences() {
        if (comptime !Environment.isWindows) return;
        * = ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    }

    fn hasBufferedEvent(): bool { return _.buffered_event != null; }

    /// Requests up to `max_len` bytes from the console input.
    fn read(*_, max_len: usize) {
        _.read_limit = max_len;
        if (_.inflight_read != null || _.notification != null) return;
        _.inflight_read = ConsoleRequest.initDeferred();
    }

    /// Cancels any pending read or notification and removes this reader from `Shared.readers`.
    fn pause(*_) {
        _.read_limit = null;
        _.inflight_read = null;
        if (_.notification != null) {
            _.notification = null;
        }
    }

    /// Inserts CR before bare LF because another process may have disabled LF-to-CRLF translation.
    fn insertCarriageReturns(*_, text: []const u16, out: []u16): usize {
        let out_idx: usize = 0;
        for (code_unit of text) {
            const prev = _.last_written_unit;
            _.last_written_unit = code_unit;
            if (prev != CR && code_unit == LF) {
                if (out_idx < out.len) {
                    out[out_idx] = CR;
                    out_idx += 1;
                }
            }
            if (out_idx < out.len) {
                out[out_idx] = code_unit;
                out_idx += 1;
            }
        }
        return out_idx;
    }

    /// Synchronously decodes UTF-8 (preserving split multi-byte tails) and writes UTF-16 to console.
    fn writeSync(*_, bytes: []const u8): Maybe(void) {
        let combined: [4096]u8 = undefined;
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.incomplete_utf8_len && total < 4096) : (i += 1) {
            combined[total] = _.incomplete_utf8[i];
            total += 1;
        }
        _.incomplete_utf8_len = 0;
        let j: usize = 0;
        while (j < bytes.len && total < 4096) : (j += 1) {
            combined[total] = bytes[j];
            total += 1;
        }
        // Check for incomplete trailing UTF-8 sequence (1..3 bytes).
        const tail_start = findIncompleteUtf8Tail(combined[0..total]);
        const complete_len = tail_start;
        let k: usize = tail_start;
        while (k < total && _.incomplete_utf8_len < 4) : (k += 1) {
            _.incomplete_utf8[_.incomplete_utf8_len] = combined[k];
            _.incomplete_utf8_len += 1;
        }
        let utf16_buf: [4096]u16 = undefined;
        let utf16_len: usize = 0;
        let idx: usize = 0;
        while (idx < complete_len && utf16_len < 4096) : (idx += 1) {
            utf16_buf[utf16_len] = @as(u16, combined[idx]);
            utf16_len += 1;
        }
        let crlf_buf: [4096]u16 = undefined;
        * = _.insertCarriageReturns(utf16_buf[0..utf16_len], crlf_buf[0..]);
        return Maybe(void){ result: {} };
    }

    /// Performs a synchronous console write and defers the `WriteEvent.wrote` completion.
    fn write(*_, bytes: []const u8): Maybe(void) {
        const res = _.writeSync(bytes);
        if (res == .err) return res;
        _.inflight_write = ConsoleRequest.initDeferred();
        _.is_writing = true;
        return Maybe(void){ result: {} };
    }

    /// Polls buffered text or arms a console wait / background line read.
    fn pollInput(*_, input: *Input, is_dispatched: bool): ConsoleReadEvent? {
        input.mutex.lock();
        defer input.mutex.unlock();
        const self_addr: usize = unsafe { @intFromPtr(_) };
        input.shared.removeReader(self_addr);
        const should_read_keys = input.isRaw() && !input.shared.isReadingLine();
        const max_len = _.read_limit ?? std.math.maxInt(usize);
        input.shared.translateRecords();
        if (should_read_keys && is_dispatched && input.shared.untranslated_records.isEmpty()) {
            const empty_recs: [0]InputRecord = undefined;
            * = input.shared.ingestRecords(empty_recs[0..0]);
        }
        if (!input.shared.buffered_text.isEmpty()) {
            const chunk = input.shared.buffered_text.takePrefix(max_len);
            return ConsoleReadEvent{ data: chunk };
        }
        if (end_ev := input.shared.end_event) {
            input.shared.end_event = null;
            return end_ev;
        }
        if (!input.shared.isReadingLine()) {
            input.shared.forgetTakenWakeKeys(0);
        }
        if (should_read_keys) {
            _.inflight_read = ConsoleRequest.initWait();
        } else {
            switch (input.shared.line_state) {
                .idle => {
                    input.shared.line_state = LineReadState{ starting: {} };
                },
                else => {},
            }
        }
        input.shared.addReader(self_addr);
        _.notification = ConsoleRequest.initWait();
        return null;
    }

    ~init() {
        _.pause();
    }
}

/// Returns the byte offset where an incomplete trailing UTF-8 sequence begins, or `bytes.len`.
fn findIncompleteUtf8Tail(bytes: []const u8): usize {
    if (bytes.len == 0) return 0;
    let back: usize = 1;
    while (back <= 3 && back <= bytes.len) : (back += 1) {
        const b = bytes[bytes.len - back];
        if ((b & 0xC0) != 0x80) {
            const expected: usize = if ((b & 0x80) == 0) 1
                else if ((b & 0xE0) == 0xC0) 2
                else if ((b & 0xF0) == 0xE0) 3
                else if ((b & 0xF8) == 0xF0) 4
                else 1;
            if (back < expected) return bytes.len - back;
            return bytes.len;
        }
    }
    return bytes.len;
}
