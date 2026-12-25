// Source: bun-v1.5.0 src/crash_handler/program_file.rs | Eco: decouple

import builtin from "builtin";
import mmap_mod from "../sys/mmap.cp";

pub const SIZE_OF_END: usize = 128;

pub struct PosixStatSummary {
    dev: u64,
    ino: u64,
    size: u64,
}

struct ProgramFile {
    descriptor: std.posix.fd_t,
    opened: PosixStatSummary,
    path: []const u8,
    /// Private file page: Linux drops it where `cp` truncates the file, even if the same bytes follow.
    inverted_end: *[SIZE_OF_END]std.atomic.Value(u8)!,
}

let program_file_state: std.atomic.Value(u8) = std.atomic.Value(u8).init(0);
let program_file_slot: ProgramFile = undefined;

fn statFd(descriptor: std.posix.fd_t): PosixStatSummary? {
    if (builtin.os.tag == .windows) return null;
    const st = std.posix.fstat(descriptor) catch return null;
    return PosixStatSummary{ dev: @intCast(st.dev), ino: @intCast(st.ino), size: @intCast(st.size) };
}

fn placeOfEnd(file: PosixStatSummary): i64 {
    return @intCast(file.size -| @as(u64, SIZE_OF_END));
}

pub fn watchProgramFile(descriptor: std.posix.fd_t, path: []const u8) {
    if (builtin.os.tag == .windows) return;
    const opened = statFd(descriptor) ?? return;
    const prot: u32 = std.posix.PROT.READ | std.posix.PROT.WRITE;
    const flags: u32 = @bitCast(std.posix.MAP{ .TYPE = .PRIVATE });
    let end_map = mmap_mod.Mmap.init(SIZE_OF_END, prot, flags, descriptor, placeOfEnd(opened)) catch return;
    const raw = end_map.intoRaw();
    const inverted_end: *[SIZE_OF_END]std.atomic.Value(u8)! = unsafe { @ptrCast(@alignCast(raw.ptr)) };
    let i: usize = 0;
    while (i < SIZE_OF_END) : (i += 1) {
        unsafe { * = inverted_end[i].fetchXor(0xff, .monotonic); }
    }
    if (program_file_state.cmpxchgStrong(0, 1, .acq_rel, .acquire) == null) {
        program_file_slot = ProgramFile{
            descriptor: descriptor,
            opened: opened,
            path: path,
            inverted_end: inverted_end,
        };
        program_file_state.store(2, .release);
    }
}

/// The times of the file don't tell: `touch` changes them, and `cp -p` puts them back.
pub fn pathIfWrittenOver(): ([]const u8)? {
    if (builtin.os.tag == .windows) return null;
    if (program_file_state.load(.acquire) != 2) return null;
    const file = program_file_slot;
    const now = statFd(file.descriptor) ?? return null;
    if (now.dev != file.opened.dev || now.ino != file.opened.ino) return null;
    if (now.size != file.opened.size) return file.path;
    let end_buf: [SIZE_OF_END]u8 = std.mem.zeroes([SIZE_OF_END]u8);
    const offset: u64 = @intCast(placeOfEnd(file.opened));
    const n = std.posix.pread(file.descriptor, &end_buf, offset) catch return null;
    if (n < SIZE_OF_END) return file.path;
    let i: usize = 0;
    while (i < SIZE_OF_END) : (i += 1) {
        const inv = unsafe { file.inverted_end[i].load(.monotonic) };
        if (inv != ~end_buf[i]) return file.path;
    }
    return null;
}
