// Source: bun-v1.5.0 src/sourcemap/LineOffsetTable.rs | Eco: standalone
import std from "std";
import bun from "bun";

const BabyList = bun.BabyList;
const Logger = bun.logger;
const assert = bun.assert;
const strings = bun.strings;

export @root struct LineOffsetTable {
    columns_for_non_ascii: BabyList(i32) = {},
    byte_offset_to_first_non_ascii: u32 = 0,
    byte_offset_to_start_of_line: u32 = 0,

    pub const List = bun.MultiArrayList(LineOffsetTable);

    pub static fn findLine(byte_offsets_to_start_of_line: []const u32, loc: Logger.Loc): i32 {
        assert(loc.start > -1);
        let original_line: usize = 0;
        const loc_start = loc.start as usize;

        {
            let count = byte_offsets_to_start_of_line.len as usize;
            let i: usize = 0;
            while (count > 0) {
                const step = count / 2;
                i = original_line + step;
                if (byte_offsets_to_start_of_line[i] <= loc_start) {
                    original_line = i + 1;
                    count = count - step - 1;
                } else {
                    count = step;
                }
            }
        }

        return (original_line as i32) - 1;
    }

    pub static fn findLineWithHint(offsets: []const u32, loc: Logger.Loc, hint: u32): i32 {
        assert(loc.start > -1);
        const loc_start = loc.start as u32;
        const len = offsets.len;
        const h = hint as usize;
        if (h < len && offsets[h] <= loc_start) {
            if (h + 1 == len || loc_start < offsets[h + 1]) {
                return hint as i32;
            }
            if (h + 2 == len || loc_start < offsets[h + 2]) {
                return (hint as i32) + 1;
            }
            if (h + 3 == len || loc_start < offsets[h + 3]) {
                return (hint as i32) + 2;
            }
        }
        return findLine(offsets, loc);
    }

    pub static fn findIndex(byte_offsets_to_start_of_line: []const u32, loc: Logger.Loc): usize? {
        assert(loc.start > -1);
        let original_line: usize = 0;
        const loc_start = loc.start as usize;

        let count = byte_offsets_to_start_of_line.len as usize;
        let i: usize = 0;
        while (count > 0) {
            const step = count / 2;
            i = original_line + step;
            const byte_offset = byte_offsets_to_start_of_line[i];
            if (byte_offset == loc_start) {
                return i;
            }
            if (i + 1 < byte_offsets_to_start_of_line.len) {
                const next_byte_offset = byte_offsets_to_start_of_line[i + 1];
                if (byte_offset < loc_start && loc_start < next_byte_offset) {
                    return i;
                }
            } else if (byte_offset < loc_start) {
                return i;
            }

            if (byte_offset < loc_start) {
                original_line = i + 1;
                count = count - step - 1;
            } else {
                count = step;
            }
        }

        return null;
    }

    pub static fn generate(allocator: std.mem.Allocator, contents: []const u8, approximate_line_count: i32): List {
        let list = List{};
        list.ensureUnusedCapacity(allocator, @max(approximate_line_count, 1) as usize) catch unreachable;
        let column: i32 = 0;
        let has_non_ascii = false;
        let byte_offset_to_first_non_ascii: u32 = 0;
        let column_byte_offset: u32 = 0;
        let line_byte_offset: u32 = 0;

        let stack_fallback = std.heap.stackFallback(@sizeOf(i32) * 256, allocator);
        let columns_for_non_ascii = std.array_list.Managed(i32).initCapacity(stack_fallback.get(), 120) catch unreachable;
        const reset_end_index = stack_fallback.fixed_buffer_allocator.end_index;
        const initial_columns_for_non_ascii = columns_for_non_ascii;

        let remaining = contents;
        while (remaining.len > 0) {
            const len_ = strings.wtf8ByteSequenceLengthWithInvalid(remaining[0]);
            // `len_` is the lead byte's *declared* width; a source whose final bytes are
            // a truncated multibyte sequence declares more bytes than remain, so every
            // slice below (decode, SIMD-skip offset, advance) must use the clamped width.
            const cp_len = @min(len_ as usize, remaining.len);
            const c = if (len_ == 1)
                remaining[0] as i32
            else blk: {
                let cp_bytes: [4]u8 = [0, 0, 0, 0];
                @memcpy(cp_bytes[0..cp_len], remaining[0..cp_len]);
                break :blk strings.decodeWTF8RuneT(cp_bytes[0..4], len_, i32, 0);
            };

            if (column == 0) {
                line_byte_offset = unsafe { (@intFromPtr(remaining.ptr) - @intFromPtr(contents.ptr)) } as u32;
            }

            if (c > 0x7F && !has_non_ascii) {
                assert(unsafe { @intFromPtr(remaining.ptr) >= @intFromPtr(contents.ptr) });
                has_non_ascii = true;
                column_byte_offset = (unsafe { @intFromPtr(remaining.ptr) - @intFromPtr(contents.ptr) } - line_byte_offset) as u32;
                byte_offset_to_first_non_ascii = column_byte_offset;
            }

            if (has_non_ascii) {
                const line_bytes_so_far = (unsafe { @intFromPtr(remaining.ptr) - @intFromPtr(contents.ptr) } as u32) - line_byte_offset;
                columns_for_non_ascii.ensureUnusedCapacity((line_bytes_so_far - column_byte_offset) + 1) catch unreachable;
                while (column_byte_offset <= line_bytes_so_far) : (column_byte_offset += 1) {
                    columns_for_non_ascii.appendAssumeCapacity(column);
                }
                if (remaining.len >= 2 && remaining[0] >= 14 && remaining[0] <= 127 && remaining[1] >= 32 && remaining[1] <= 127) {
                    let run: u32 = remaining.len as u32;
                    if (j := strings.indexOfNewlineOrNonASCIICheckStart(remaining, 1, false)) {
                        run = j;
                    }
                    if (run > 1) {
                        columns_for_non_ascii.ensureUnusedCapacity((run - 1) as usize) catch unreachable;
                        let k: u32 = 1;
                        while (k < run) : (k += 1) {
                            columns_for_non_ascii.appendAssumeCapacity(column + (k as i32));
                        }
                    }
                    column += run as i32;
                    column_byte_offset = line_bytes_so_far + run;
                    remaining = remaining[run as usize..];
                    continue;
                }
            } else {
                switch (c) {
                    14..=127 => {
                        if (j := strings.indexOfNewlineOrNonASCIICheckStart(remaining, cp_len as u32, false)) {
                            column += j as i32;
                            remaining = remaining[j..];
                        } else {
                            column += remaining.len as i32;
                            remaining = remaining[remaining.len..];
                        }
                        continue;
                    },
                    else => {},
                }
            }

            switch (c) {
                '\r' | '\n' | 0x2028 | 0x2029 => {
                    if (c == '\r' && remaining.len > 1 && remaining[1] == '\n') {
                        column += 1;
                        remaining = remaining[1..];
                        continue;
                    }

                    let owned = columns_for_non_ascii.items;
                    if (stack_fallback.fixed_buffer_allocator.ownsSlice(std.mem.sliceAsBytes(owned))) {
                        owned = unsafe { allocator.dupe(i32, owned) } catch unreachable;
                    }

                    list.append(allocator, {
                        byte_offset_to_start_of_line: line_byte_offset,
                        byte_offset_to_first_non_ascii: byte_offset_to_first_non_ascii,
                        columns_for_non_ascii: BabyList(i32).fromOwnedSlice(owned),
                    }) catch unreachable;

                    column = 0;
                    has_non_ascii = false;
                    byte_offset_to_first_non_ascii = 0;
                    column_byte_offset = 0;
                    line_byte_offset = 0;

                    stack_fallback.fixed_buffer_allocator.reset();
                    stack_fallback.fixed_buffer_allocator.end_index = reset_end_index;
                    columns_for_non_ascii = initial_columns_for_non_ascii;
                },
                else => {
                    column += (@intFromBool(c > 0xFFFF) as i32) + 1;
                },
            }

            remaining = remaining[cp_len..];
        }

        if (column == 0) {
            line_byte_offset = contents.len as u32;
        }

        if (has_non_ascii) {
            const line_bytes_so_far = (contents.len as u32) - line_byte_offset;
            columns_for_non_ascii.ensureUnusedCapacity((line_bytes_so_far - column_byte_offset) + 1) catch unreachable;
            while (column_byte_offset <= line_bytes_so_far) : (column_byte_offset += 1) {
                columns_for_non_ascii.appendAssumeCapacity(column);
            }
        }
        {
            let owned = columns_for_non_ascii.toOwnedSlice() catch unreachable;
            if (stack_fallback.fixed_buffer_allocator.ownsSlice(std.mem.sliceAsBytes(owned))) {
                owned = unsafe { allocator.dupe(i32, owned) } catch unreachable;
            }
            list.append(allocator, {
                byte_offset_to_start_of_line: line_byte_offset,
                byte_offset_to_first_non_ascii: byte_offset_to_first_non_ascii,
                columns_for_non_ascii: BabyList(i32).fromOwnedSlice(owned),
            }) catch unreachable;
        }

        if (list.capacity > list.len + (list.len >> 1)) {
            list.shrinkAndFree(allocator, list.len);
        }
        return list;
    }
}
