// Source: bun-v1.5.0 src/sema/driver/compile/locator.rs | Eco: standalone
//! Source byte-offset to 1-based line/column diagnostic locators (`Locator` and `TextLocator`).

pub type FileId = u32;

/// 0-based line and UTF-16 character position.
pub struct LineChar {
    line: u32 = 0,
    character: u32 = 0,
}

/// 1-based line and column position.
pub struct LineColumn {
    line: u32 = 1,
    column: u32 = 1,
}

/// Diagnostic with resolved file path and 1-based start/end coordinates.
pub struct Diagnostic {
    code: u32 = 0,
    file: FileId? = null,
    path: []const u8 = "",
    line: u32 = 0,
    column: u32 = 0,
    end_line: u32 = 0,
    end_column: u32 = 0,
}

/// RAII growable `u32` buffer storing ECMAScript line start byte offsets.
pub struct LineStarts {
    ptr: [*]u32! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): LineStarts {
        return LineStarts{};
    }

    fn len(): usize {
        return _.len_val;
    }

    fn slice(): []const u32 {
        if (_.len_val == 0) {
            let empty: [0]u32 = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn push(*_, offset: u32) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(u32, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe {
            _.ptr[_.len_val] = offset;
        }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// Computes ECMAScript line start byte offsets (`\n`, `\r`, `\r\n`, U+2028, U+2029).
pub fn computeEcmaLineStarts(text: []const u8): LineStarts {
    let starts = LineStarts.init();
    starts.push(0);
    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b == '\n') {
            i += 1;
            starts.push(@intCast(i));
        } else if (b == '\r') {
            i += 1;
            if (i < text.len && text[i] == '\n') {
                i += 1;
            }
            starts.push(@intCast(i));
        } else if (b == 0xE2 && i + 2 < text.len && text[i + 1] == 0x80 && (text[i + 2] == 0xA8 || text[i + 2] == 0xA9)) {
            i += 3;
            starts.push(@intCast(i));
        } else {
            i += 1;
        }
    }
    return move starts;
}

/// Returns the first index `idx` such that `starts[idx] > offset` (`partition_point(|&s| s <= offset)`).
pub fn partitionPointLe(starts: []const u32, offset: u32): usize {
    let lo: usize = 0;
    let hi: usize = starts.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (starts[mid] <= offset) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// Counts UTF-16 code units in `bytes` (UTF-8 encoded).
fn utf16Len(bytes: []const u8): u32 {
    let units: u32 = 0;
    let i: usize = 0;
    while (i < bytes.len) {
        const b = bytes[i];
        if (b < 0x80) {
            units += 1;
            i += 1;
        } else if ((b & 0xE0) == 0xC0) {
            units += 1;
            i += if (i + 2 <= bytes.len) 2 else bytes.len - i;
        } else if ((b & 0xF0) == 0xE0) {
            units += 1;
            i += if (i + 3 <= bytes.len) 3 else bytes.len - i;
        } else if ((b & 0xF8) == 0xF0) {
            units += 2;
            i += if (i + 4 <= bytes.len) 4 else bytes.len - i;
        } else {
            units += 1;
            i += 1;
        }
    }
    return units;
}

/// Computes 0-based `(line, character)` for byte `offset` within `text`.
pub fn lineAndCharacter(text: []const u8, starts: []const u32, offset: u32): LineChar {
    const clamped: usize = if (@as(usize, offset) > text.len) text.len else @as(usize, offset);
    const clamped_u32: u32 = @intCast(clamped);
    const part = partitionPointLe(starts, clamped_u32);
    const line_idx: usize = if (part == 0) 0 else part - 1;
    const line_start: usize = if (line_idx < starts.len) @as(usize, starts[line_idx]) else 0;
    const slice_start = if (line_start <= clamped) line_start else clamped;
    return LineChar{
        line: @intCast(line_idx),
        character: utf16Len(text[slice_start..clamped]),
    };
}

/// Fills path and 1-based start/end coordinates on `reported`.
pub fn locatedAfter(
    path: []const u8,
    text: []const u8,
    starts: []const u32,
    start: u32,
    end: u32,
    reported: Diagnostic,
): Diagnostic {
    const s = lineAndCharacter(text, starts, start);
    const e = lineAndCharacter(text, starts, end);
    return Diagnostic{
        code: reported.code,
        file: reported.file,
        path: path,
        line: s.line + 1,
        column: s.character + 1,
        end_line: e.line + 1,
        end_column: e.character + 1,
    };
}

/// Callback fetching the module file path for a `FileId`.
pub const FileNameFn = *const fn (*!?, FileId) []const u8;

/// Diagnostic locator bound to a `FileId` in a program's `Files` table.
pub struct Locator {
    files_ctx: *!? = null,
    file_name_fn: FileNameFn,
    file_id: FileId,
    text: []const u8,
    starts: LineStarts,

    static fn init(files_ctx: *!?, file_name_fn: FileNameFn, file_id: FileId, text: []const u8): Locator {
        return Locator{
            files_ctx: files_ctx,
            file_name_fn: file_name_fn,
            file_id: file_id,
            text: text,
            starts: computeEcmaLineStarts(text),
        };
    }

    fn file(): FileId {
        return _.file_id;
    }

    fn locate(start: u32, end: u32, reported: Diagnostic): Diagnostic {
        const path = _.file_name_fn(_.files_ctx, _.file_id);
        let diag = locatedAfter(path, _.text, _.starts.slice(), start, end, reported);
        diag.file = _.file_id;
        return diag;
    }

    ~init() {
        _.starts.~init();
    }
}

/// Diagnostic locator bound directly to a `(path, text)` pair with `file = null`.
pub struct TextLocator {
    path: []const u8,
    text: []const u8,
    starts: LineStarts,

    static fn init(path: []const u8, text: []const u8): TextLocator {
        return TextLocator{
            path: path,
            text: text,
            starts: computeEcmaLineStarts(text),
        };
    }

    fn locate(start: u32, end: u32, reported: Diagnostic): Diagnostic {
        let diag = locatedAfter(_.path, _.text, _.starts.slice(), start, end, reported);
        diag.file = null;
        return diag;
    }

    fn line(offset: u32): u32 {
        return @intCast(partitionPointLe(_.starts.slice(), offset));
    }

    fn lineAndColumn(offset: u32): LineColumn {
        const lc = lineAndCharacter(_.text, _.starts.slice(), offset);
        return LineColumn{
            line: lc.line + 1,
            column: lc.character + 1,
        };
    }

    ~init() {
        _.starts.~init();
    }
}
