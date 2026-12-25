// Source: bun-v1.5.0 src/sys/windows/console.rs | Eco: decouple
//! Console I/O. Every call is a round trip to the console host process.

import key_input from "../windows_format/key_input.cp";

pub type BOOL = i32;
pub type DWORD = u32;
pub type ULONG = u32;
pub type NTSTATUS = i32;
pub type HANDLE = *!?;
pub type HMODULE = *!?;
pub type LPCWSTR = ([*:0]const u16!)?;
pub type LPCSTR = ([*:0]const u8!)?;
pub type InputRecord = key_input.InputRecord;

pub const ERROR_SUCCESS: DWORD = 0;
pub const ERROR_NOT_ENOUGH_MEMORY: DWORD = 8;
pub const GENERIC_READ: DWORD = 0x8000_0000;
pub const GENERIC_WRITE: DWORD = 0x4000_0000;
pub const FILE_SHARE_READ: DWORD = 0x0000_0001;
pub const FILE_SHARE_WRITE: DWORD = 0x0000_0002;
pub const OPEN_EXISTING: DWORD = 3;
pub const DUPLICATE_SAME_ACCESS: DWORD = 0x0000_0002;

@c pub struct COORD { x: i16 = 0, y: i16 = 0 }
@c pub struct SMALL_RECT { left: i16 = 0, top: i16 = 0, right: i16 = 0, bottom: i16 = 0 }
@c pub struct CONSOLE_SCREEN_BUFFER_INFO {
    dw_size: COORD = COORD{},
    dw_cursor_position: COORD = COORD{},
    w_attributes: u16 = 0,
    sr_window: SMALL_RECT = SMALL_RECT{},
    dw_maximum_window_size: COORD = COORD{},
}
@c struct CONSOLE_READCONSOLE_CONTROL {
    n_length: ULONG = 0,
    n_initial_chars: ULONG = 0,
    dw_ctrl_wakeup_mask: ULONG = 0,
    dw_control_key_state: ULONG = 0,
}
@c struct CONSOLE_SCREEN_BUFFER_INFOEX {
    cb_size: ULONG = 0,
    info: CONSOLE_SCREEN_BUFFER_INFO = CONSOLE_SCREEN_BUFFER_INFO{},
    w_popup_attributes: u16 = 0,
    b_fullscreen_supported: BOOL = 0,
    color_table: [16]DWORD = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
}
@c struct CONSOLE_CURSOR_INFO { dw_size: DWORD = 0, b_visible: BOOL = 0 }
@c struct CHAR_INFO { unicode_char: u16 = 0, attributes: u16 = 0 }
@c struct PROCESS_BASIC_INFORMATION {
    exit_status: NTSTATUS = 0,
    peb_base_address: *!? = null,
    affinity_mask: usize = 0,
    base_priority: i32 = 0,
    unique_process_id: usize = 0,
    inherited_from_unique_process_id: usize = 0,
}

pub const WinEventProc = *const fn (HANDLE, u32, HANDLE, i32, i32, u32, u32) callconv(.c) void;
pub const SetWinEventHookFn = *const fn (u32, u32, HANDLE, WinEventProc, u32, u32, u32) callconv(.c) HANDLE;
pub const WaitMessageFn = *const fn () callconv(.c) BOOL;
pub const PeekMessageWFn = *const fn (*[6]usize!, HANDLE, u32, u32, u32) callconv(.c) BOOL;
pub const ReadConsoleInputExWFn = *const fn (HANDLE, [*]InputRecord!, DWORD, *DWORD!, u16) callconv(.c) BOOL;
pub const LayoutEventCallback = *const fn () void;

@c {
    fn CreateFileW(lpFileName: LPCWSTR, dwDesiredAccess: DWORD, dwShareMode: DWORD, lpSecurityAttributes: *!?, dwCreationDisposition: DWORD, dwFlagsAndAttributes: DWORD, hTemplateFile: HANDLE): HANDLE;
    fn DuplicateHandle(hSourceProcessHandle: HANDLE, hSourceHandle: HANDLE, hTargetProcessHandle: HANDLE, lpTargetHandle: *HANDLE!, dwDesiredAccess: DWORD, bInheritHandle: BOOL, dwOptions: DWORD): BOOL;
    fn GetCurrentProcess(): HANDLE;
    fn CloseHandle(hObject: HANDLE): BOOL;
    fn GetLastError(): DWORD;
    fn Sleep(dwMilliseconds: DWORD);
    fn LoadLibraryW(lpLibFileName: LPCWSTR): HMODULE;
    fn GetModuleHandleW(lpModuleName: LPCWSTR): HMODULE;
    fn GetProcAddress(hModule: HMODULE, lpProcName: LPCSTR): *!?;
    fn NtQueryInformationProcess(processHandle: HANDLE, processInformationClass: ULONG, processInformation: *!?, processInformationLength: ULONG, returnLength: (*ULONG!)?): NTSTATUS;
    fn GetConsoleMode(hConsoleHandle: HANDLE, lpMode: *DWORD!): BOOL;
    fn SetConsoleMode(hConsoleHandle: HANDLE, dwMode: DWORD): BOOL;
    fn GetConsoleScreenBufferInfo(hConsoleOutput: HANDLE, lpConsoleScreenBufferInfo: *CONSOLE_SCREEN_BUFFER_INFO!): BOOL;
    fn GetConsoleScreenBufferInfoEx(hConsoleOutput: HANDLE, lpConsoleScreenBufferInfoEx: *CONSOLE_SCREEN_BUFFER_INFOEX!): BOOL;
    fn GetConsoleCursorInfo(hConsoleOutput: HANDLE, lpConsoleCursorInfo: *CONSOLE_CURSOR_INFO!): BOOL;
    fn ReadConsoleOutputW(hConsoleOutput: HANDLE, lpBuffer: [*]CHAR_INFO!, dwBufferSize: COORD, dwBufferCoord: COORD, lpReadRegion: *SMALL_RECT!): BOOL;
    fn GetNumberOfConsoleInputEvents(hConsoleInput: HANDLE, lpNumberOfEvents: *DWORD!): BOOL;
    fn PeekConsoleInputW(hConsoleInput: HANDLE, lpBuffer: [*]InputRecord!, nLength: DWORD, lpNumberOfEventsRead: *DWORD!): BOOL;
    fn ReadConsoleInputW(hConsoleInput: HANDLE, lpBuffer: [*]InputRecord!, nLength: DWORD, lpNumberOfEventsRead: *DWORD!): BOOL;
    fn WriteConsoleInputW(hConsoleInput: HANDLE, lpBuffer: [*]const InputRecord!, nLength: DWORD, lpNumberOfEventsWritten: *DWORD!): BOOL;
    fn ReadConsoleW(hConsoleInput: HANDLE, lpBuffer: [*]u16!, nNumberOfCharsToRead: DWORD, lpNumberOfCharsRead: *DWORD!, pInputControl: *CONSOLE_READCONSOLE_CONTROL!): BOOL;
    fn WriteConsoleW(hConsoleOutput: HANDLE, lpBuffer: [*]const u16!, nNumberOfCharsToWrite: DWORD, lpNumberOfCharsWritten: *DWORD!, lpReserved: (*const void!)?): BOOL;
}

pub struct Win32Error {
    code: DWORD = 0,
    static fn get(): Win32Error { return Win32Error{ code: unsafe { GetLastError() } }; }
    fn isOk(): bool { return _.code == ERROR_SUCCESS; }
}

pub fn invalidHandleValue(): HANDLE { return unsafe { @ptrFromInt(@as(usize, @bitCast(@as(isize, -1)))) }; }
fn isValidHandle(h: HANDLE): bool { return h != null && h != invalidHandleValue(); }
fn check(rc: BOOL): Win32Error? { if (rc == 0) return Win32Error.get(); return null; }
fn ntSuccess(status: NTSTATUS): bool { return status >= 0; }

/// RAII owner for a Win32 `HANDLE`; closes deterministically in `~init()`.
pub struct OwnedHandle {
    raw: HANDLE = null,
    static fn fromRaw(h: HANDLE): OwnedHandle { return OwnedHandle{ raw: h }; }
    fn asRaw(): HANDLE { return _.raw; }
    fn intoRaw(*_): HANDLE { const h = _.raw; _.raw = null; return h; }
    ~init() {
        if (isValidHandle(_.raw)) * = unsafe { CloseHandle(_.raw) };
        _.raw = null;
    }
}

/// RAII list of `HANDLE`s closed deterministically in `~init()` (used by `openInput`).
struct HandleList {
    ptr: ([*]HANDLE!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn push(*_, h: HANDLE) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            if (p := _.ptr) {
                const mem = unsafe { std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM") };
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            } else {
                const mem = unsafe { std.heap.c_allocator.alloc(HANDLE, new_cap) catch @panic("OOM") };
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        if (p := _.ptr) {
            let q = p;
            unsafe { q[_.len_val] = h; }
            _.len_val += 1;
        }
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                const h = unsafe { p[i] };
                if (isValidHandle(h)) * = unsafe { CloseHandle(h) };
            }
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

let empty_cells: [0]CHAR_INFO = undefined;

/// RAII buffer of `CHAR_INFO` cells with deterministic `~init()` release.
struct CharInfoBuf {
    ptr: ([*]CHAR_INFO!)? = null,
    len_val: usize = 0,

    static fn allocZeroed(n: usize): CharInfoBuf {
        if (n == 0) return CharInfoBuf{};
        const mem = unsafe { std.heap.c_allocator.alloc(CHAR_INFO, n) catch @panic("OOM") };
        for (*c of mem) c.* = CHAR_INFO{};
        return CharInfoBuf{ ptr: mem.ptr, len_val: n };
    }
    fn slice(): []const CHAR_INFO {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return empty_cells[0..0];
    }
    ~init() {
        if (p := _.ptr) { if (_.len_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.len_val]); } }
        _.ptr = null; _.len_val = 0;
    }
}

pub struct HandleResult { handle: OwnedHandle = OwnedHandle{}, err: Win32Error = Win32Error{}, fn isOk(): bool { return _.err.isOk(); } }
pub struct DwordResult { value: DWORD = 0, err: Win32Error = Win32Error{}, fn isOk(): bool { return _.err.isOk(); } }
pub struct BoolResult { value: bool = false, err: Win32Error = Win32Error{}, fn isOk(): bool { return _.err.isOk(); } }
pub struct SliceCountResult { count: usize = 0, err: Win32Error = Win32Error{}, fn isOk(): bool { return _.err.isOk(); } }
pub struct WindowSize { columns: u16 = 0, rows: u16 = 0 }
struct CellsResult { cells: CharInfoBuf = CharInfoBuf{}, err: Win32Error = Win32Error{}, fn isOk(): bool { return _.err.isOk(); } }

const CONIN_W: [7]u16 = ['C', 'O', 'N', 'I', 'N', '$', 0];
const USER32_W: [11]u16 = ['u', 's', 'e', 'r', '3', '2', '.', 'd', 'l', 'l', 0];
const KERNEL32_W: [13]u16 = ['k', 'e', 'r', 'n', 'e', 'l', '3', '2', '.', 'd', 'l', 'l', 0];

fn duplicateHandle(src: HANDLE): HandleResult {
    const proc = unsafe { GetCurrentProcess() };
    let dup: HANDLE = null;
    if (e := check(unsafe { DuplicateHandle(proc, src, proc, &dup, 0, 0, DUPLICATE_SAME_ACCESS) })) return HandleResult{ err: e };
    return HandleResult{ handle: OwnedHandle.fromRaw(dup) };
}

/// Reads `PEB.ProcessParameters.ConsoleHandle` via `NtQueryInformationProcess(ProcessBasicInformation)`.
fn queryPebConsoleHandle(): *!? {
    let pbi = PROCESS_BASIC_INFORMATION{};
    const status = unsafe {
        NtQueryInformationProcess(GetCurrentProcess(), 0, @ptrCast(&pbi), @sizeOf(PROCESS_BASIC_INFORMATION), null)
    };
    if (!ntSuccess(status)) return null;
    const peb_ptr = pbi.peb_base_address ?? return null;
    const ptr_size = @sizeOf(usize);
    const params_ptr = unsafe {
        const slot: *const HANDLE! = @ptrFromInt(@intFromPtr(peb_ptr) + 4 * ptr_size);
        slot.*
    } ?? return null;
    return unsafe {
        const slot: *const HANDLE! = @ptrFromInt(@intFromPtr(params_ptr) + 2 * ptr_size);
        slot.*
    };
}

/// `name` is `CONIN$` or `CONOUT$` (NUL-terminated UTF-16).
pub fn open(name: LPCWSTR): HandleResult {
    const h = unsafe { CreateFileW(name, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, null, OPEN_EXISTING, 0, null) };
    if (!isValidHandle(h)) return HandleResult{ err: Win32Error.get() };
    return HandleResult{ handle: OwnedHandle.fromRaw(h) };
}

/// Exit closes handles in ascending order. One with a pending read that precedes the connection ends the reads of every process.
pub fn openInput(): HandleResult {
    const connection = queryPebConsoleHandle();
    const conn_val: isize = if (c := connection) @bitCast(unsafe { @intFromPtr(c) }) else 0;
    let opened = open(unsafe { @ptrCast(&CONIN_W[0]) });
    if (!opened.isOk()) return HandleResult{ err: opened.err };
    let input = OwnedHandle.fromRaw(opened.handle.intoRaw());
    let lower_handles = HandleList{};
    while (true) {
        const cur_val: isize = if (h := input.asRaw()) @bitCast(unsafe { @intFromPtr(h) }) else 0;
        if (cur_val >= conn_val) break;
        let dup = duplicateHandle(input.asRaw());
        if (!dup.isOk()) return HandleResult{ err: dup.err };
        lower_handles.push(input.intoRaw());
        input = OwnedHandle.fromRaw(dup.handle.intoRaw());
    }
    return HandleResult{ handle: move input };
}

fn queryHostPid(): DWORD? {
    const PROCESS_CONSOLE_HOST_PROCESS: ULONG = 49;
    const FLAG_MASK: usize = 3;
    let pid_and_flags: usize = 0;
    const status = unsafe {
        NtQueryInformationProcess(GetCurrentProcess(), PROCESS_CONSOLE_HOST_PROCESS, @ptrCast(&pid_and_flags), @sizeOf(usize), null)
    };
    if (!ntSuccess(status)) return null;
    return @intCast(pid_and_flags & ~FLAG_MASK);
}

fn onWinEvent(_a: HANDLE, _b: u32, _c: HANDLE, _d: i32, _e: i32, _f: u32, _g: u32) callconv(.c) {}

/// Blocks the calling thread, and runs `on_layout_event` on it whenever the window size may have changed.
pub fn runResizeMessageLoop(on_layout_event: LayoutEventCallback) {
    const EVENT_CONSOLE_LAYOUT: u32 = 0x4005;
    const WINEVENT_OUTOFCONTEXT: u32 = 0;
    const PM_REMOVE: u32 = 1;
    const THROTTLE_INTERVAL_MS: DWORD = 33;

    const user32 = unsafe { LoadLibraryW(@ptrCast(&USER32_W[0])) };
    if (user32 == null) return;
    const p_set = unsafe { GetProcAddress(user32, "SetWinEventHook") } ?? return;
    const p_wait = unsafe { GetProcAddress(user32, "WaitMessage") } ?? return;
    const p_peek = unsafe { GetProcAddress(user32, "PeekMessageW") } ?? return;

    const set_hook: SetWinEventHookFn = unsafe { @ptrCast(@alignCast(p_set)) };
    const wait_message: WaitMessageFn = unsafe { @ptrCast(@alignCast(p_wait)) };
    const peek_message: PeekMessageWFn = unsafe { @ptrCast(@alignCast(p_peek)) };
    const host_pid = queryHostPid() ?? return;
    const hook = unsafe { set_hook(EVENT_CONSOLE_LAYOUT, EVENT_CONSOLE_LAYOUT, null, onWinEvent, host_pid, 0, WINEVENT_OUTOFCONTEXT) };
    if (hook == null) return;

    let msg: [6]usize = [0, 0, 0, 0, 0, 0];
    while (unsafe { wait_message() } != 0) {
        while (unsafe { peek_message(&msg, null, 0, 0, PM_REMOVE) } != 0) {}
        on_layout_event();
        // Scrolling output raises the event too.
        unsafe { Sleep(THROTTLE_INTERVAL_MS); }
    }
}

pub fn mode(console: HANDLE): DwordResult {
    let m: DWORD = 0;
    if (e := check(unsafe { GetConsoleMode(console, &m) })) return DwordResult{ err: e };
    return DwordResult{ value: m };
}

pub fn setMode(console: HANDLE, m: DWORD): Win32Error? { return check(unsafe { SetConsoleMode(console, m) }); }

pub fn queuedRecordCount(input: HANDLE): DwordResult {
    let count: DWORD = 0;
    if (e := check(unsafe { GetNumberOfConsoleInputEvents(input, &count) })) return DwordResult{ err: e };
    return DwordResult{ value: count };
}

pub fn isInput(console: HANDLE): bool { return queuedRecordCount(console).isOk(); }

fn readCells(output: HANDLE, region_in: SMALL_RECT): CellsResult {
    const MAX_CELLS: usize = 1 << 20;
    let region = region_in;
    const size = COORD{ x: (region.right -% region.left) +% 1, y: (region.bottom -% region.top) +% 1 };
    const len: usize = @as(usize, @abs(size.x)) * @as(usize, @abs(size.y));
    if (len > MAX_CELLS) return CellsResult{ err: Win32Error{ code: ERROR_NOT_ENOUGH_MEMORY } };
    let cells = CharInfoBuf.allocZeroed(len);
    const origin = COORD{ x: 0, y: 0 };
    if (p := cells.ptr) {
        if (e := check(unsafe { ReadConsoleOutputW(output, p, size, origin, &region) })) return CellsResult{ err: e };
    }
    return CellsResult{ cells: move cells };
}

fn cellHasPopupColors(cell: CHAR_INFO, popup_attr: u16): bool { return ((cell.attributes ^ popup_attr) & 0xFF) == 0; }
fn cellIsBorder(cell: CHAR_INFO, popup_attr: u16): bool {
    return cellHasPopupColors(cell, popup_attr) && cell.unicode_char >= 0x2500 && cell.unicode_char <= 0x257F;
}

/// Whether the screen buffer shows a popup of the line editor. Older consoles draw a border around it, newer ones hide the cursor.
pub fn hasPopup(output: HANDLE): BoolResult {
    const HISTORY_WIDTH: usize = 40;
    let cursor = CONSOLE_CURSOR_INFO{};
    if (e := check(unsafe { GetConsoleCursorInfo(output, &cursor) })) return BoolResult{ err: e };
    let info_ex = CONSOLE_SCREEN_BUFFER_INFOEX{ cb_size: @sizeOf(CONSOLE_SCREEN_BUFFER_INFOEX) };
    if (e := check(unsafe { GetConsoleScreenBufferInfoEx(output, &info_ex) })) return BoolResult{ err: e };

    const window = info_ex.info.sr_window;
    const win_res = readCells(output, window);
    if (!win_res.isOk()) return BoolResult{ err: win_res.err };
    const center: i16 = @intCast(@divFloor(@as(i32, window.left) + @as(i32, window.right), 2));
    const sb_res = readCells(output, SMALL_RECT{ left: center, top: 0, right: center, bottom: window.top });
    if (!sb_res.isOk()) return BoolResult{ err: sb_res.err };

    const popup_attr = info_ex.w_popup_attributes;
    const win_slice = win_res.cells.slice();
    for (c of win_slice) { if (cellIsBorder(c, popup_attr)) return BoolResult{ value: true }; }
    for (c of sb_res.cells.slice()) { if (cellIsBorder(c, popup_attr)) return BoolResult{ value: true }; }
    let run: usize = 0;
    let any_popup: bool = false;
    for (c of win_slice) {
        if (cellHasPopupColors(c, popup_attr)) {
            any_popup = true;
            run += 1;
            if (run >= HISTORY_WIDTH) return BoolResult{ value: true };
        } else {
            run = 0;
        }
    }
    return BoolResult{ value: cursor.b_visible == 0 && any_popup };
}

let read_ex_inited: bool = false;
let read_ex_cached: ReadConsoleInputExWFn? = null;

fn getReadConsoleInputExW(): ReadConsoleInputExWFn? {
    if (!read_ex_inited) {
        const k32 = unsafe { GetModuleHandleW(@ptrCast(&KERNEL32_W[0])) };
        if (k32 != null) {
            if (p := unsafe { GetProcAddress(k32, "ReadConsoleInputExW") }) {
                read_ex_cached = unsafe { @ptrCast(@alignCast(p)) };
            }
        }
        read_ex_inited = true;
    }
    return read_ex_cached;
}

/// Non-blocking: returns count of records read (0 if input queue is empty).
pub fn readRecords(input: HANDLE, records: []InputRecord): SliceCountResult {
    const CONSOLE_READ_NOWAIT: u16 = 2;
    let len: DWORD = @intCast(records.len);
    let read_count: DWORD = 0;
    if (read_ex := getReadConsoleInputExW()) {
        if (len > 0) {
            if (e := check(unsafe { read_ex(input, records.ptr, len, &read_count, CONSOLE_READ_NOWAIT) })) return SliceCountResult{ err: e };
        }
    } else {
        // Old versions of Wine do not export `ReadConsoleInputExW`.
        const queued = queuedRecordCount(input);
        if (!queued.isOk()) return SliceCountResult{ err: queued.err };
        len = @min(len, queued.value);
        if (len > 0) {
            if (e := check(unsafe { ReadConsoleInputW(input, records.ptr, len, &read_count) })) return SliceCountResult{ err: e };
        }
    }
    return SliceCountResult{ count: @min(read_count, len) };
}

/// Non-blocking. The records stay in the input queue.
pub fn peekRecords(input: HANDLE, records: []InputRecord): SliceCountResult {
    const len: DWORD = @intCast(records.len);
    let read_count: DWORD = 0;
    if (len > 0) {
        if (e := check(unsafe { PeekConsoleInputW(input, records.ptr, len, &read_count) })) return SliceCountResult{ err: e };
    }
    return SliceCountResult{ count: @min(read_count, len) };
}

/// Returns the number of records added to the input queue.
pub fn writeRecords(input: HANDLE, records: []const InputRecord): SliceCountResult {
    const len: DWORD = @intCast(records.len);
    let written_count: DWORD = 0;
    if (len > 0) {
        if (e := check(unsafe { WriteConsoleInputW(input, records.ptr, len, &written_count) })) return SliceCountResult{ err: e };
    }
    return SliceCountResult{ count: written_count };
}

/// Blocks until a line or the control character `wakeup_char` (included in the text) is entered. Empty after Ctrl+C.
pub fn readText(input: HANDLE, buffer: []u16, wakeup_char: u16): SliceCountResult {
    let control = CONSOLE_READCONSOLE_CONTROL{
        n_length: @sizeOf(CONSOLE_READCONSOLE_CONTROL),
        dw_ctrl_wakeup_mask: @as(ULONG, 1) << @as(u5, @intCast(wakeup_char & 31)),
    };
    let read_len: DWORD = 0;
    if (buffer.len > 0) {
        if (e := check(unsafe { ReadConsoleW(input, buffer.ptr, @intCast(buffer.len), &read_len, &control) })) return SliceCountResult{ err: e };
    }
    return SliceCountResult{ count: @min(buffer.len, @as(usize, read_len)) };
}

fn u16IsLead(unit: u16): bool { return unit >= 0xD800 && unit <= 0xDBFF; }

pub fn writeText(output: HANDLE, text_in: []const u16): Win32Error? {
    const MAX_CHUNK_LEN: usize = 8192;
    let text = text_in;
    while (text.len > 0) {
        let len = @min(text.len, MAX_CHUNK_LEN);
        if (len < text.len && u16IsLead(text[len - 1])) len -= 1;
        let written_len: DWORD = 0;
        if (e := check(unsafe { WriteConsoleW(output, text.ptr, @intCast(len), &written_len, null) })) return e;
        text = text[@max(@as(usize, 1), @min(@as(usize, written_len), len))..];
    }
    return null;
}

fn extent(first: i16, last: i16): u16? {
    const diff: i32 = @as(i32, last) - @as(i32, first) + 1;
    if (diff < 0 || diff > 0xFFFF) return null;
    return @intCast(diff);
}

/// `(columns, rows)` of the visible window.
pub fn windowSize(output: HANDLE): WindowSize? {
    let info = CONSOLE_SCREEN_BUFFER_INFO{};
    if (check(unsafe { GetConsoleScreenBufferInfo(output, &info) }) != null) return null;
    const w = info.sr_window;
    const cols = extent(w.left, w.right) ?? return null;
    const rows = extent(w.top, w.bottom) ?? return null;
    return WindowSize{ columns: cols, rows: rows };
}
