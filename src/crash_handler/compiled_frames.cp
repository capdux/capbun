// Source: bun-v1.5.0 src/crash_handler/compiled_frames.rs | Eco: decouple
// Compiled AOT frame resolution, crash-link frame decoding, and removed-feature trap checks.

import builtin from "builtin";
import build_id from "./build_id.cp";

type RawConstPtr = *const void!;
type RawU8MutPtr = [*]u8!;
type RawUsizeConstPtr = [*]const usize!;
type RawUsizeMutPtr = [*]usize!;

@c {
    fn Bun__AOT__offsetInCode(address: RawConstPtr): i64;
    fn Bun__AOT__frameAtReturnAddress(return_address: RawConstPtr): i64;
    fn Bun__AOT__describeAddresses(
        addresses: RawUsizeConstPtr,
        count: usize,
        buffer: RawU8MutPtr,
        capacity: usize,
    ): usize;
    fn Bun__AOT__addressOfOffsetInCode(offset: usize): usize;
    fn alarm(seconds: u32): u32;
}

const SECONDS_TO_DESCRIBE_FRAMES: u32 = 2;
/// The object of a frame in compiled code, as the link of a crash report names it.
pub const OBJECT_NAME: string = "aot";
const ID_DIGITS_IN_REPORT: usize = 16;
const VLQ_BASE64_CHARS: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/// The start of a build ID, as a report has it.
pub type ShortBuildId = [ID_DIGITS_IN_REPORT]u8;
pub type WriteCallback = *const fn (*!?, []const u8) void;

/// RAII heap-owned byte buffer isolating raw c_allocator operations inside `unsafe {}`.
pub struct OwnedBytes {
    ptr: RawU8MutPtr?;
    len: usize;
    cap: usize;

    static fn empty(): OwnedBytes { return OwnedBytes{ ptr: null, len: 0, cap: 0 }; }

    static fn allocZeroed(size: usize): OwnedBytes {
        if (size == 0) return OwnedBytes.empty();
        let allocated: RawU8MutPtr? = null;
        unsafe {
            const slice = std.heap.c_allocator.alloc(u8, size) catch return OwnedBytes.empty();
            @memset(slice, 0);
            allocated = slice.ptr;
        }
        return OwnedBytes{ ptr: allocated, len: size, cap: size };
    }

    fn asBytes(): []const u8 {
        if (_.len > 0) { if (p := _.ptr) return unsafe { p[0.._.len] }; }
        return "";
    }

    fn asBytesMut(*_): []u8 {
        if (_.len > 0) { if (p := _.ptr) return unsafe { p[0.._.len] }; }
        let z: [0]u8 = undefined;
        return z[0..0];
    }

    fn truncate(*_, new_len: usize) { if (new_len < _.len) _.len = new_len; }
    fn isEmpty(): bool { return _.len == 0; }

    ~init() {
        if (p := _.ptr) {
            if (_.cap > 0) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null; _.len = 0; _.cap = 0;
        }
    }
}

/// RAII growable address list for decoded crash-report frame offsets.
pub struct OwnedAddresses {
    ptr: RawUsizeMutPtr?;
    len: usize;
    cap: usize;

    static fn empty(): OwnedAddresses { return OwnedAddresses{ ptr: null, len: 0, cap: 0 }; }

    fn push(*_, addr: usize): bool {
        if (_.len == _.cap) {
            const next_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            let next_ptr: RawUsizeMutPtr? = null;
            unsafe {
                const next_slice = std.heap.c_allocator.alloc(usize, next_cap) catch return false;
                if (old_p := _.ptr) {
                    if (_.len > 0) @memcpy(next_slice[0.._.len], old_p[0.._.len]);
                    if (_.cap > 0) std.heap.c_allocator.free(old_p[0.._.cap]);
                }
                next_ptr = next_slice.ptr;
            }
            _.ptr = next_ptr;
            _.cap = next_cap;
        }
        if (p := _.ptr) {
            let mp = p;
            unsafe { mp[_.len] = addr; }
            _.len += 1;
            return true;
        }
        return false;
    }

    fn asSlice(): []const usize {
        if (_.len > 0) { if (p := _.ptr) return unsafe { p[0.._.len] }; }
        let z: [0]usize = undefined;
        return z[0..0];
    }

    ~init() {
        if (p := _.ptr) {
            if (_.cap > 0) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null; _.len = 0; _.cap = 0;
        }
    }
}

pub struct AddressRange {
    start: usize;
    end: usize;

    fn contains(addr: usize): bool {
        return addr >= _.start && addr < _.end;
    }
}

fn ownShortBuildId(): ShortBuildId? {
    if (id := build_id.buildId()) {
        const hex = build_id.writeHexadecimal(id[0..16]);
        let digits: ShortBuildId = [0; ID_DIGITS_IN_REPORT];
        let i: usize = 0;
        while (i < ID_DIGITS_IN_REPORT) : (i += 1) digits[i] = hex[i];
        return digits;
    }
    return null;
}

/// For the first such frame.
pub fn objectNameWithBuild(): ([19]u8)? {
    if (short_id := ownShortBuildId()) {
        let name: [19]u8 = [0; 19];
        name[0] = 'a';
        name[1] = 'o';
        name[2] = 't';
        let i: usize = 0;
        while (i < ID_DIGITS_IN_REPORT) : (i += 1) name[3 + i] = short_id[i];
        return name;
    }
    return null;
}

pub fn offsetInCode(address: usize): i32? {
    const raw = unsafe { Bun__AOT__offsetInCode(@ptrFromInt(address)) };
    if (raw < 0 || raw > std.math.maxInt(i32)) return null;
    return i32(raw);
}

pub fn frameAtReturnAddress(return_address: usize): i64? {
    const raw = unsafe { Bun__AOT__frameAtReturnAddress(@ptrFromInt(return_address)) };
    if (raw < 0) return null;
    return raw;
}

fn describe(addresses: []const usize, buffer: []u8): usize {
    if (addresses.len == 0 || buffer.len == 0) return 0;
    // SAFETY: both slices are initialized for the passed lengths, and at most buffer.len is written.
    return unsafe {
        Bun__AOT__describeAddresses(addresses.ptr, addresses.len, buffer.ptr, buffer.len)
    };
}

fn describeOrEndProcess(addresses: []const usize, buffer: []u8): usize {
    if (builtin.os.tag != .windows) {
        unsafe { * = alarm(SECONDS_TO_DESCRIBE_FRAMES); }
        const length = describe(addresses, buffer);
        unsafe { * = alarm(0); }
        return length;
    }
    return describe(addresses, buffer);
}

/// For a process that is crashing: the tables that are read may be what is broken.
pub fn writeFramesOnStack(addresses: []const usize, write_ctx: *!?, write_fn: WriteCallback) {
    let has_compiled = false;
    let i: usize = 0;
    while (i < addresses.len) : (i += 1) {
        if (offsetInCode(addresses[i]) != null) {
            has_compiled = true;
            break;
        }
    }
    if (!has_compiled) return;

    let frames: [4096]u8 = [0; 4096];
    const length = describeOrEndProcess(addresses, frames[0..4096]);
    if (length > 0 && length <= 4096) {
        write_fn(write_ctx, "Compiled JavaScript on the stack:\n");
        write_fn(write_ctx, frames[0..length]);
        write_fn(write_ctx, "\n");
    }
}

pub enum DecodedReportTag: u8 { frames, no_compiled_frames, other_build }

pub struct DecodedReport {
    tag: DecodedReportTag;
    frames: OwnedBytes;
    of_report: ShortBuildId?;
    of_executable: ShortBuildId;

    static fn noCompiledFrames(): DecodedReport {
        return DecodedReport{ tag: .no_compiled_frames, frames: OwnedBytes.empty(), of_report: null, of_executable: [0; ID_DIGITS_IN_REPORT] };
    }

    static fn fromFrames(move buf: OwnedBytes): DecodedReport {
        return DecodedReport{ tag: .frames, frames: move buf, of_report: null, of_executable: [0; ID_DIGITS_IN_REPORT] };
    }

    static fn otherBuild(of_report: ShortBuildId?, of_executable: ShortBuildId): DecodedReport {
        return DecodedReport{ tag: .other_build, frames: OwnedBytes.empty(), of_report: of_report, of_executable: of_executable };
    }

    ~init() { _.frames.~init(); }
}

struct VlqBuf {
    bytes: [16]u8;
    len: usize;

    fn asBytes(): []const u8 {
        return _.bytes[0.._.len];
    }
}

fn vlqEncode(value: i32): VlqBuf {
    let out = VlqBuf{ bytes: [0; 16], len: 0 };
    let v: u32 = if (value < 0) (u32(-value) << 1) | 1 else (u32(value) << 1);
    while (true) {
        let digit: u32 = v & 0x1f;
        v >>= 5;
        if (v != 0) digit |= 0x20;
        if (out.len < 16) {
            out.bytes[out.len] = VLQ_BASE64_CHARS[usize(digit)];
            out.len += 1;
        }
        if (v == 0) break;
    }
    return out;
}

struct VlqDecodeResult {
    value: i32;
    start: usize;
}

fn base64Val(b: u8): i32 {
    if (b >= 'A' && b <= 'Z') return i32(b - 'A');
    if (b >= 'a' && b <= 'z') return i32(b - 'a') + 26;
    if (b >= '0' && b <= '9') return i32(b - '0') + 52;
    if (b == '+') return 62;
    if (b == '/') return 63;
    return -1;
}

fn vlqDecode(input: []const u8, start_at: usize): VlqDecodeResult {
    let pos = start_at;
    let result: u32 = 0;
    let shift: u5 = 0;
    while (pos < input.len) {
        const digit = base64Val(input[pos]);
        if (digit < 0) return VlqDecodeResult{ value: 0, start: start_at };
        pos += 1;
        result |= u32(digit & 0x1f) << shift;
        if ((digit & 0x20) == 0) {
            const is_neg = (result & 1) != 0;
            const mag: i32 = i32(result >> 1);
            return VlqDecodeResult{ value: if (is_neg) -mag else mag, start: pos };
        }
        if (shift >= 25) return VlqDecodeResult{ value: 0, start: start_at };
        shift += 5;
    }
    return VlqDecodeResult{ value: 0, start: start_at };
}

fn prefixOfObject(name_length: usize): VlqBuf {
    let out = VlqBuf{ bytes: [0; 16], len: 0 };
    const p1 = vlqEncode(1);
    const p2 = vlqEncode(i32(name_length));
    let i: usize = 0;
    while (i < p1.len && out.len < 16) : (i += 1) {
        out.bytes[out.len] = p1.bytes[i];
        out.len += 1;
    }
    i = 0;
    while (i < p2.len && out.len < 16) : (i += 1) {
        out.bytes[out.len] = p2.bytes[i];
        out.len += 1;
    }
    return out;
}

fn sliceHasSuffix(haystack: []const u8, suffix: []const u8): bool {
    if (suffix.len > haystack.len) return false;
    const base = haystack.len - suffix.len;
    let i: usize = 0;
    while (i < suffix.len) : (i += 1) {
        if (haystack[base + i] != suffix[i]) return false;
    }
    return true;
}

fn indexOfObjectName(haystack: []const u8): usize? {
    if (haystack.len < 3) return null;
    let i: usize = 0;
    while (i + 3 <= haystack.len) : (i += 1) {
        if (haystack[i] == 'a' && haystack[i + 1] == 'o' && haystack[i + 2] == 't') return i;
    }
    return null;
}

fn shortIdsEqual(a: ShortBuildId, b: ShortBuildId): bool {
    let i: usize = 0;
    while (i < ID_DIGITS_IN_REPORT) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

pub fn reportCompiledFrames(report: []const u8): DecodedReport {
    const prefix = prefixOfObject(OBJECT_NAME.len);
    const prefix_with_build = prefixOfObject(OBJECT_NAME.len + ID_DIGITS_IN_REPORT);
    let of_report: ShortBuildId? = null;
    let addresses = OwnedAddresses.empty();
    let at: usize = 0;

    while (at < report.len) {
        const found = indexOfObjectName(report[at..report.len]) ?? break;
        const name = at + found;
        at = name + OBJECT_NAME.len;

        if (sliceHasSuffix(report[0..name], prefix_with_build.asBytes())) {
            if (at + ID_DIGITS_IN_REPORT > report.len) break;
            if (of_report == null) {
                let parsed: ShortBuildId = [0; ID_DIGITS_IN_REPORT];
                let k: usize = 0;
                while (k < ID_DIGITS_IN_REPORT) : (k += 1) parsed[k] = report[at + k];
                of_report = parsed;
            }
            at += ID_DIGITS_IN_REPORT;
        } else if (!sliceHasSuffix(report[0..name], prefix.asBytes())) {
            continue;
        }

        const decoded = vlqDecode(report, at);
        if (decoded.start == at) continue;
        at = decoded.start;
        if (decoded.value >= 0) {
            const addr = unsafe { Bun__AOT__addressOfOffsetInCode(usize(decoded.value) + 1) };
            * = addresses.push(addr);
        }
    }

    if (addresses.len == 0) return DecodedReport.noCompiledFrames();

    if (own_id := ownShortBuildId()) {
        let matches = false;
        if (rep_id := of_report) matches = shortIdsEqual(rep_id, own_id);
        if (!matches) return DecodedReport.otherBuild(of_report, own_id);
    }

    let frames = OwnedBytes.allocZeroed(1024 * addresses.len);
    const length = describe(addresses.asSlice(), frames.asBytesMut());
    frames.truncate(length);
    if (frames.isEmpty()) return DecodedReport.noCompiledFrames();
    return DecodedReport.fromFrames(move frames);
}

/// Checks whether `pc` is at a compiled stop instruction (breakpoint or illegal trap).
pub fn isOwnStop(signal: i32, code: i32, address: usize, pc: usize, in_own_segment: bool): bool {
    const is_macos = builtin.os.tag == .macos;
    const is_raised = !is_macos && code > 0;
    const is_breakpoint = signal == 5;
    const is_illegal = signal == 4;
    if (!is_breakpoint && !is_illegal) {
        return (pc == address || is_raised) && offsetInCode(pc) == null;
    }
    if (!is_macos && !is_raised) return false;
    const adj_pc = if (builtin.cpu.arch == .x86_64 && is_breakpoint) pc -% 1 else pc;
    if (offsetInCode(adj_pc) == null && !in_own_segment) return false;
    if (!is_macos) return true;

    let bytes: [4]u8 = [0; 4];
    unsafe {
        const src: [*]const u8! = @ptrFromInt(adj_pc);
        bytes[0] = src[0];
        bytes[1] = src[1];
        bytes[2] = src[2];
        bytes[3] = src[3];
    }
    if (builtin.cpu.arch == .aarch64) {
        const word = std.mem.readInt(u32, bytes[0..4], .little);
        if (is_breakpoint) return (word & 0xffe0_001f) == 0xd420_0000;
        return word < (@as(u32, 1) << 16);
    }
    if (is_breakpoint) return bytes[0] == 0xcc;
    return bytes[0] == 0xd6 || (bytes[0] == 0x0f && bytes[1] == 0x0b);
}
