// Source: bun-v1.5.0 src/exe_format/lib.rs | Eco: standalone
//! Executable format inspection and rewriting (ELF, Mach-O, PE) for Bun standalone executables.
import std from "std";

pub import build_id from "./build_id.zig";
pub import builtins from "./builtins.zig";
pub import cut_choice from "./cut_choice.zig";
pub import cut_model from "./cut_model.zig";
pub import elf from "./elf.zig";
pub import elf_ranges from "./elf_ranges.zig";
pub import elf_relocations from "./elf_relocations.zig";
pub import err_mod from "./error.zig";
pub import executable_memory_filter from "./executable_memory_filter.zig";
pub import macho_types from "./macho_types.zig";
pub import pe_unwind from "./pe_unwind.zig";
pub import section from "./section.zig";

pub const ExeFormatError = err_mod.ExeFormatError;
pub const ExeFormatErr = err_mod.ExeFormatErr;

pub struct ByteRangeU64 {
    start: u64,
    end: u64,

    fn isEmpty(): bool {
        return _.start >= _.end;
    }
}

// --- byte helpers ---
// Shared by `elf.cp` and `macho.cp` for unaligned in-place read/modify/write of
// C-ABI POD header structs that live at arbitrary byte offsets inside an image.

/// Read a `T` from the start of `bytes`. Panics if `bytes` is shorter.
@inline pub fn readStruct(comptime T: type, bytes: []const u8): T {
    std.debug.assert(bytes.len >= @sizeOf(T));
    let out: T = undefined;
    const dst = std.mem.asBytes(&out);
    @memcpy(dst, bytes[0..@sizeOf(T)]);
    return out;
}

/// Write `value` to the start of `bytes`. Panics if `bytes` is shorter.
@inline pub fn writeStruct(comptime T: type, bytes: []u8, value: *const T) {
    std.debug.assert(bytes.len >= @sizeOf(T));
    const src = std.mem.asBytes(value);
    @memcpy(bytes[0..@sizeOf(T)], src);
}

/// The pages that hold `code`, in the section of a payload, where the payload stands
/// behind its length. `code` is relative to the payload.
pub fn pagesOfCode(code: ByteRangeU64, section_size: u64, page_size: u64): ByteRangeU64 {
    const header_size: u64 = @sizeOf(u64);
    const start = ((code.start + header_size) / page_size) * page_size;
    const end = @min(alignUp(code.end + header_size, page_size), section_size);
    return ByteRangeU64{
        start: @min(start, end),
        end: end,
    };
}

/// Round `value` up to the next multiple of `alignment`.
/// Handles `alignment == 0` (returns `value` unchanged) and non-power-of-two alignments.
pub fn alignUp(value: u64, alignment: u64): u64 {
    if (alignment == 0) {
        return value;
    }
    const over = value % alignment;
    if (over == 0) {
        return value;
    }
    return value + (alignment - over);
}
