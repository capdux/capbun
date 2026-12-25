// Source: bun-v1.5.0 src/sys/native_test_shims.rs
//! Symbols that the rest of Bun provides, for standalone native test binaries.
import std from "std";

pub export fn __bun_crash_handler_dump_stack_trace(
    first_address: usize,
    max_frames: usize,
) callconv(.c) {
    * = first_address;
    * = max_frames;
}

pub export fn highway_index_of_char(haystack_ptr: [*]const u8!, len: usize, needle: u8): usize callconv(.c) {
    // Safety: caller passes a valid byte slice of `len` bytes.
    const haystack = unsafe { haystack_ptr[0..len] };
    return std.mem.indexOfScalar(u8, haystack, needle) ?? len;
}

pub export fn highway_last_index_of_char(haystack_ptr: [*]const u8!, len: usize, needle: u8): usize callconv(.c) {
    // Safety: caller passes a valid byte slice of `len` bytes.
    const haystack = unsafe { haystack_ptr[0..len] };
    return std.mem.lastIndexOfScalar(u8, haystack, needle) ?? len;
}

pub export fn highway_memmem(
    haystack_ptr: [*]const u8!,
    len: usize,
    needle_ptr: [*]const u8!,
    needle_len: usize,
): ([*]const u8!)? callconv(.c) {
    // Safety: caller passes two valid byte slices.
    const haystack = unsafe { haystack_ptr[0..len] };
    const needle = unsafe { needle_ptr[0..needle_len] };
    if (needle_len == 0) {
        return if (len == 0) null else haystack_ptr;
    }
    if (idx := std.mem.indexOf(u8, haystack, needle)) {
        return unsafe { haystack_ptr + idx };
    }
    return null;
}

pub export fn highway_memrmem16(
    haystack_ptr: [*]const u16!,
    len: usize,
    needle_ptr: [*]const u16!,
    needle_len: usize,
): usize callconv(.c) {
    // Safety: caller passes two valid UTF-16 slices.
    const haystack = unsafe { haystack_ptr[0..len] };
    const needle = unsafe { needle_ptr[0..needle_len] };
    if (needle_len == 0) {
        return if (len == 0) std.math.maxInt(usize) else len - 1;
    }
    return std.mem.lastIndexOf(u16, haystack, needle) ?? std.math.maxInt(usize);
}

pub export fn highway_last_index_of_slash(path_ptr: [*]const u8!, len: usize): usize callconv(.c) {
    // Safety: caller passes a valid byte slice of `len` bytes.
    return highway_last_index_of_char(path_ptr, len, '/');
}
