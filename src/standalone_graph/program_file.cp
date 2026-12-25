// Source: bun-v1.5.0 src/standalone_graph/program_file.rs | Eco: decouple
//! A compiled program in a file of its own, which a Bun that holds no program runs: the graph, then a `Trailer`.

import builtin from "builtin";
import build_id from "../exe_format/build_id.cp";
import cut_model from "../exe_format/cut_model.cp";
import mapped_file from "../exe_format/mapped_file.cp";
import executable_file from "./executable_file.cp";
import executable_request from "./executable_request.cp";

const OwnedFd = mapped_file.OwnedFd;
const OwnedByteBuf = executable_file.OwnedByteBuf;
type SliceList = cut_model.OwnedList<[]const u8>;
pub const ExecutableDetails = executable_request.ExecutableDetails;
/// The graph begins behind it, at the head of a page of any machine.
pub const ROOM_OF_LAUNCHER: usize = 64 * 1024;
pub const MAGIC: [16]u8 = [ '\n', '-', ' ', 'B', 'u', 'n', ' ', 'p', 'r', 'o', 'g', 'r', 'a', 'm', ' ', '-' ];
pub const ROOM_OF_NAME: usize = 79;
pub fn nameOfThisBun(): []const u8 { return "Bun v1.5.0 (" ++ @tagName(builtin.os.tag) ++ " " ++ @tagName(builtin.cpu.arch) ++ ")"; }
pub const NAME_OF_THIS_BUN: []const u8 = nameOfThisBun();
pub err ProgramFileErr { IoError, WriteFailed }
pub enum ProgramFileStart: u8 { ByFlag = 0, ByLauncher = 1 }
pub type WriteInPlaceFn = *const fn (*!?, std.posix.fd_t, []const u8, []const []const u8, u32) bool;

/// The end of the file. Every version of Bun reads it before the graph, whose layout only the Bun that wrote it knows, so this one never changes.
@c pub struct Trailer {
    build_id_val: [build_id.SIZE]u8,
    /// `find_process_identity()` of the Bun that wrote the file.
    identity_of_bun: [16]u8,
    /// `NAME_OF_THIS_BUN` of that Bun, then zeros.
    name_of_bun: [ROOM_OF_NAME]u8,
    start: u8,
    magic: [16]u8,

    static fn fromBytes(bytes: []const u8): Trailer? {
        if (bytes.len < @sizeOf(Trailer)) return null;
        let raw: [@sizeOf(Trailer)]u8 = undefined;
        @memcpy(raw[0..@sizeOf(Trailer)], bytes[0..@sizeOf(Trailer)]);
        const trailer = @as(Trailer, @bitCast(raw));
        return if (std.mem.eql(u8, trailer.magic[0..16], MAGIC[0..16])) trailer else null;
    }

    /// `null`: another kind of file, or one that has lost its end.
    static fn read(fd: std.posix.fd_t): (Trailer?)!ProgramFileErr {
        if (builtin.os.tag == .windows) return null;
        const stat = std.posix.fstat(fd) catch return error.IoError;
        const end_pos: usize = if (stat.size > 0) @as(usize, @intCast(stat.size)) else 0;
        const place: u64 = @as(u64, if (end_pos >= @sizeOf(Trailer)) end_pos - @sizeOf(Trailer) else 0);
        let bytes: [128]u8 = undefined;
        @memset(bytes[0..128], 0);
        let total: usize = 0;
        while (total < @sizeOf(Trailer)) {
            const n = std.posix.pread(fd, bytes[total..@sizeOf(Trailer)], place + @as(u64, total)) catch return error.IoError;
            if (n == 0) break;
            total += n;
        }
        return if (total < @sizeOf(Trailer)) null else Trailer.fromBytes(bytes[0..@sizeOf(Trailer)]);
    }

    /// Only what is safe to print: any file can end with `MAGIC`.
    fn nameOfBun(): []const u8 {
        let len: usize = 0;
        while (len < ROOM_OF_NAME) : (len += 1) {
            const b = _.name_of_bun[len];
            if (b < 0x20 || b > 0x7E) break;
        }
        return _.name_of_bun[0..len];
    }

    fn startKind(): ProgramFileStart? {
        if (_.start == @intFromEnum(ProgramFileStart.ByFlag)) return .ByFlag;
        if (_.start == @intFromEnum(ProgramFileStart.ByLauncher)) return .ByLauncher;
        return null;
    }
}

@assertLayout(Trailer, 128);
pub fn offsetOfGraph(start: ProgramFileStart): usize {
    return switch (start) { .ByFlag => 0, .ByLauncher => ROOM_OF_LAUNCHER };
}
pub fn isProgramFile(path: [:0]const u8): bool {
    if (builtin.os.tag == .windows) return false;
    const flags = std.posix.O{ .ACCMODE = .RDONLY, .CLOEXEC = true, .NONBLOCK = true };
    const fd_raw = std.posix.openZ(path, flags, 0) catch return false;
    let file = OwnedFd.fromNative(fd_raw);
    const trailer = Trailer.read(file.handle()) catch return false;
    return trailer != null;
}
pub struct ProgramFileRequest {
    root_dir: std.posix.fd_t,
    outfile: []const u8,
    identity_of_bun: [16]u8,
    /// The shell script of `ProgramFileStart.ByLauncher`.
    launcher: ([]const u8)? = null,
    write_fn: WriteInPlaceFn,
    write_ctx: *!? = null,
}
/// `graph`: what `withGraphSlices` hands over.
pub fn write(request: ProgramFileRequest, graph: []const []const u8): ExecutableDetails!ProgramFileErr {
    const start: ProgramFileStart = if (request.launcher != null) .ByLauncher else .ByFlag;
    const mode: u32 = if (request.launcher != null) 0o755 else 0o644;
    const head_len = offsetOfGraph(start);
    let head = OwnedByteBuf.allocZeroed(head_len);
    if (head_len > 0) {
        const head_mut = head.sliceMut();
        @memset(head_mut, '\n');
        if (script := request.launcher) {
            const copy_len = @min(script.len, head_len);
            @memcpy(head_mut[0..copy_len], script[0..copy_len]);
        }
    }
    let trailer = Trailer{ build_id_val: build_id.computeOfParts(graph), identity_of_bun: request.identity_of_bun, name_of_bun: undefined, start: @intFromEnum(start), magic: MAGIC };
    @memset(trailer.name_of_bun[0..ROOM_OF_NAME], 0);
    const name_len = @min(NAME_OF_THIS_BUN.len, ROOM_OF_NAME);
    @memcpy(trailer.name_of_bun[0..name_len], NAME_OF_THIS_BUN[0..name_len]);
    const trailer_bytes = @as([128]u8, @bitCast(trailer));
    let parts = SliceList.init();
    parts.append(head.slice());
    for (g of graph) { parts.append(g); }
    parts.append(trailer_bytes[0..128]);
    const part_slice = parts.slice();
    if (!request.write_fn(request.write_ctx, request.root_dir, request.outfile, part_slice, mode)) {
        return error.WriteFailed;
    }
    let total_size: u64 = 0;
    for (p of part_slice) { total_size += @as(u64, p.len); }
    return ExecutableDetails{ trim_summary: null, size: total_size, build_id_val: trailer.build_id_val };
}
