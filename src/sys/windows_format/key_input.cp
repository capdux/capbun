// Source: bun-v1.5.0 src/sys/windows_format/key_input.rs | Eco: standalone

//! Translates console input records into the bytes a terminal would send.

/// `INPUT_RECORD` with its union read as `KEY_EVENT_RECORD`.
@c pub struct InputRecord {
    event_type: u16 = 0,
    padding: u16 = 0,
    is_key_down: i32 = 0,
    repeat_count: u16 = 0,
    virtual_key: u16 = 0,
    scan_code: u16 = 0,
    character: u16 = 0,
    control_key_state: u32 = 0,

    /// A key press, or an Alt release that carries a character from an Alt code or a paste.
    fn isKeyInput(): bool {
        return _.event_type == KEY_EVENT
            && (_.is_key_down != 0 || (_.virtual_key == VK_MENU && _.character != 0));
    }

    fn isAltCodeDigit(): bool {
        if ((_.control_key_state & (LEFT_ALT_PRESSED | ENHANCED_KEY)) != LEFT_ALT_PRESSED) {
            return false;
        }
        return switch (_.virtual_key) {
            VK_CLEAR => true,
            VK_PRIOR..=VK_DOWN => true,
            VK_INSERT => true,
            VK_NUMPAD0..=VK_NUMPAD9 => true,
            else => false,
        };
    }
}

@assertLayout(InputRecord, 20);

pub const KEY_EVENT: u16 = 1;
pub const WINDOW_BUFFER_SIZE_EVENT: u16 = 4;
pub const MENU_EVENT: u16 = 8;

const RIGHT_ALT_PRESSED: u32 = 0x1;
const LEFT_ALT_PRESSED: u32 = 0x2;
const RIGHT_CTRL_PRESSED: u32 = 0x4;
const LEFT_CTRL_PRESSED: u32 = 0x8;
const SHIFT_PRESSED: u32 = 0x10;
const ENHANCED_KEY: u32 = 0x100;

const VK_CLEAR: u16 = 0x0C;
const VK_MENU: u16 = 0x12;
const VK_PRIOR: u16 = 0x21;
const VK_DOWN: u16 = 0x28;
const VK_INSERT: u16 = 0x2D;
const VK_DELETE: u16 = 0x2E;
const VK_NUMPAD0: u16 = 0x60;
const VK_NUMPAD9: u16 = 0x69;
const VK_DECIMAL: u16 = 0x6E;
const VK_F1: u16 = 0x70;
const VK_F12: u16 = 0x7B;

// Escape sequences without the leading ESC: unmodified, Shift, Ctrl, Shift+Ctrl.
const INSERT: [4][]const u8 = ["[2~", "[2;2~", "[2;5~", "[2;6~"];
const DELETE: [4][]const u8 = ["[3~", "[3;2~", "[3;5~", "[3;6~"];
const CLEAR: [4][]const u8 = ["[G", "[1;2G", "[1;5G", "[1;6G"];
const PRIOR: [4][]const u8 = ["[5~", "[5;2~", "[5;5~", "[5;6~"];
const NEXT: [4][]const u8 = ["[6~", "[6;2~", "[6;5~", "[6;6~"];
const END: [4][]const u8 = ["[4~", "[4;2~", "[4;5~", "[4;6~"];
const HOME: [4][]const u8 = ["[1~", "[1;2~", "[1;5~", "[1;6~"];
const LEFT: [4][]const u8 = ["[D", "[1;2D", "[1;5D", "[1;6D"];
const UP: [4][]const u8 = ["[A", "[1;2A", "[1;5A", "[1;6A"];
const RIGHT: [4][]const u8 = ["[C", "[1;2C", "[1;5C", "[1;6C"];
const DOWN: [4][]const u8 = ["[B", "[1;2B", "[1;5B", "[1;6B"];

const NAVIGATION_KEYS: [8][4][]const u8 = [PRIOR, NEXT, END, HOME, LEFT, UP, RIGHT, DOWN];
const NUMPAD_KEYS: [10][4][]const u8 = [INSERT, END, DOWN, NEXT, LEFT, CLEAR, RIGHT, HOME, UP, PRIOR];
const FUNCTION_KEYS: [12][4][]const u8 = [
    ["[[A", "[23~", "[11^", "[23^"],
    ["[[B", "[24~", "[12^", "[24^"],
    ["[[C", "[25~", "[13^", "[25^"],
    ["[[D", "[26~", "[14^", "[26^"],
    ["[[E", "[28~", "[15^", "[28^"],
    ["[17~", "[29~", "[17^", "[29^"],
    ["[18~", "[31~", "[18^", "[31^"],
    ["[19~", "[32~", "[19^", "[32^"],
    ["[20~", "[33~", "[20^", "[33^"],
    ["[21~", "[34~", "[21^", "[34^"],
    ["[23~", "[23$", "[23^", "[23@"],
    ["[24~", "[24$", "[24^", "[24@"],
];

fn findEscapeSequences(virtual_key: u16): ([4][]const u8)? {
    if (virtual_key == VK_CLEAR) return CLEAR;
    if (virtual_key == VK_INSERT) return INSERT;
    if (virtual_key == VK_DELETE || virtual_key == VK_DECIMAL) return DELETE;
    if (virtual_key >= VK_PRIOR && virtual_key <= VK_DOWN) {
        return NAVIGATION_KEYS[usize(virtual_key - VK_PRIOR)];
    }
    if (virtual_key >= VK_NUMPAD0 && virtual_key <= VK_NUMPAD9) {
        return NUMPAD_KEYS[usize(virtual_key - VK_NUMPAD0)];
    }
    if (virtual_key >= VK_F1 && virtual_key <= VK_F12) {
        return FUNCTION_KEYS[usize(virtual_key - VK_F1)];
    }
    return null;
}

/// Owned byte buffer with deterministic `~init()` RAII release.
pub struct ByteBuf {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ByteBuf {
        return ByteBuf{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    fn len(): usize {
        return _.len_val;
    }

    fn slice(): []const u8 {
        if (_.len_val == 0) return "";
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 32 else _.cap_val * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        unsafe {
            const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }

    fn push(*_, byte: u8) {
        _.reserve(1);
        unsafe { _.ptr[_.len_val] = byte; }
        _.len_val += 1;
    }

    fn appendSlice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        _.reserve(bytes.len);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + bytes.len], bytes); }
        _.len_val += bytes.len;
    }

    fn insert(*_, index: usize, byte: u8) {
        _.reserve(1);
        let i: usize = _.len_val;
        while (i > index) {
            i -= 1;
            unsafe { _.ptr[i + 1] = _.ptr[i]; }
        }
        unsafe { _.ptr[index] = byte; }
        _.len_val += 1;
    }

    fn extendFromWithin(*_, start: usize, end: usize) {
        if (end <= start) return;
        const count = end - start;
        _.reserve(count);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + count], _.ptr[start..end]); }
        _.len_val += count;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

fn kiEncodeUtf8(out: *ByteBuf, cp: u32) {
    let buf: [4]u8 = [0, 0, 0, 0];
    let n: usize = 0;
    if (cp < 0x80) {
        buf[0] = u8(cp);
        n = 1;
    } else if (cp < 0x800) {
        buf[0] = u8(0xC0 | (cp >> 6));
        buf[1] = u8(0x80 | (cp & 0x3F));
        n = 2;
    } else if (cp < 0x10000) {
        buf[0] = u8(0xE0 | (cp >> 12));
        buf[1] = u8(0x80 | ((cp >> 6) & 0x3F));
        buf[2] = u8(0x80 | (cp & 0x3F));
        n = 3;
    } else {
        buf[0] = u8(0xF0 | (cp >> 18));
        buf[1] = u8(0x80 | ((cp >> 12) & 0x3F));
        buf[2] = u8(0x80 | ((cp >> 6) & 0x3F));
        buf[3] = u8(0x80 | (cp & 0x3F));
        n = 4;
    }
    out.appendSlice(buf[0..n]);
}

/// Incremental UTF-16 to UTF-8 decoder.
pub struct Utf16Decoder {
    high_surrogate: u16? = null,

    static fn init(): Utf16Decoder {
        return Utf16Decoder{};
    }

    fn push(*_, unit: u16, out: *ByteBuf) {
        const pending_surrogate = _.high_surrogate;
        _.high_surrogate = null;
        const is_high_surrogate = unit >= 0xD800 && unit <= 0xDBFF;
        if (is_high_surrogate) {
            _.high_surrogate = unit;
        }

        if (pending := pending_surrogate) {
            if (!is_high_surrogate && unit >= 0xDC00 && unit <= 0xDFFF) {
                const cp = 0x10000 + ((u32(pending - 0xD800) << 10) | u32(unit - 0xDC00));
                kiEncodeUtf8(out, cp);
                return;
            }
            kiEncodeUtf8(out, 0xFFFD);
        }

        if (!is_high_surrogate) {
            if (unit >= 0xDC00 && unit <= 0xDFFF) {
                kiEncodeUtf8(out, 0xFFFD);
            } else {
                kiEncodeUtf8(out, u32(unit));
            }
        }
    }
}

pub fn translate(record: InputRecord, decoder: *Utf16Decoder, out: *ByteBuf) {
    const ESCAPE: u8 = 0x1B;

    if (!record.isKeyInput() || record.isAltCodeDigit()) {
        return;
    }
    const has_alt = (record.control_key_state & (LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED)) != 0;
    const has_ctrl = (record.control_key_state & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) != 0;
    const has_shift = (record.control_key_state & SHIFT_PRESSED) != 0;
    const start = out.len();
    if (record.character != 0) {
        decoder.push(record.character, out);
        // Ctrl+Alt is AltGr, which gets no ESC prefix.
        if (has_alt && !has_ctrl && record.is_key_down != 0 && out.len() > start) {
            out.insert(start, ESCAPE);
        }
    } else if (sequences := findEscapeSequences(record.virtual_key)) {
        if (has_alt) {
            out.push(ESCAPE);
        }
        out.push(ESCAPE);
        const shift_idx: usize = if (has_shift) 1 else 0;
        const ctrl_idx: usize = if (has_ctrl) 2 else 0;
        const sequence = sequences[shift_idx + ctrl_idx];
        out.appendSlice(sequence);
    }
    const end = out.len();
    let rep: u16 = 1;
    while (rep < record.repeat_count) : (rep += 1) {
        out.extendFromWithin(start, end);
    }
}
