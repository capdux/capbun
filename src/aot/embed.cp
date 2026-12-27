import bun from "bun";
const Output = bun.Output;
const Environment = bun.Environment;
const Syscall = bun.sys;
const StandaloneOffsets = bun.standalone_module_graph_mod.StandaloneOffsets;

pub const AOT_IMAGE_ALIGN: usize = 64 * 1024;
const TRAILER = "\n---- Bun! ----\n";

/// Mirror of `bun.standalone_graph.compiled_program.CompiledProgramRecord` (16B).
@c pub struct AotProgramRecord {
    image_offset: u32,
    image_length: u32,
    entry_point_count: u32,
    flags: u32,
}

@assertLayout(AotProgramRecord, 16);

@c pub struct AotFfiSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
}

@c pub struct AotImageFile {
    descriptor: isize = -1,
    offset: i64 = 0,
}

@c {
    fn Bun__AOT__useImage(image: AotFfiSlice, file_or_null: (*const AotImageFile!)?, identity: *const u8!): u32;
}

struct CondCloseFdGuard {
    fd: *bun.FD,
    ~init() {
        if (_.fd.* != bun.invalid_fd) {
            _.fd.close();
        }
    }
}

fn alignUp(value: usize, alignment: usize): usize {
    const rem = value % alignment;
    if (rem == 0) return value;
    return value + (alignment - rem);
}

/// Serialize a 64 KiB-aligned standalone payload containing:
///   [AOT image bytes] [zero pad to 64 KiB] [AotProgramRecord (16B)] [StandaloneOffsets] [trailer]
pub fn buildPayload(allocator: std.mem.Allocator, image: []const u8): ([]u8)! {
    const padded_image_len = alignUp(image.len, AOT_IMAGE_ALIGN);
    const record_size = @sizeOf(AotProgramRecord);
    const offsets_size = @sizeOf(StandaloneOffsets);
    const byte_count = padded_image_len + record_size;
    const total_len = byte_count + offsets_size + TRAILER.len;

    const buf = allocator.alloc(u8, total_len)?;
    @memset(buf, 0);
    @memcpy(buf[0..image.len], image);

    const rec = AotProgramRecord{
        image_offset: 0,
        image_length: @intCast(image.len),
        entry_point_count: 0,
        flags: 0,
    };
    const rec_bytes = std.mem.asBytes(&rec);
    @memcpy(buf[padded_image_len .. padded_image_len + record_size], rec_bytes);

    const offsets = StandaloneOffsets{
        byte_count: byte_count,
        modules_ptr: {},
        entry_point_id: 0,
        compile_exec_argv_ptr: {},
        flags: {},
    };
    const off_bytes = std.mem.asBytes(&offsets);
    @memcpy(buf[byte_count .. byte_count + offsets_size], off_bytes);
    @memcpy(buf[byte_count + offsets_size .. total_len], TRAILER);

    return buf;
}

fn resolveOutfile(raw_outfile: []const u8, entry_path: []const u8): []const u8 {
    if (raw_outfile.len > 0) return raw_outfile;
    const base = std.fs.path.basename(entry_path);
    const ext = std.fs.path.extension(base);
    const stem = if (ext.len > 0) base[0 .. base.len - ext.len] else base;
    if (stem.len == 0) return "aot-out";
    return stem;
}

/// Embed the compiled AOT image into a standalone executable at `raw_outfile`.
/// Returns `true` on success, `false` after printing an error on failure.
pub fn embedIntoExecutable(
    allocator: std.mem.Allocator,
    image: []const u8,
    raw_outfile: []const u8,
    entry_path: []const u8,
    windows_options: bun.options.WindowsOptions,
    target: *const bun.StandaloneModuleGraph.CompileTarget,
): bool {
    if (image.len == 0 || image.len > std.math.maxInt(u32)) {
        Output.prettyErrorln("<r><red>error<r><d>:<r> invalid AOT image size: {d}", .{image.len});
        return false;
    }

    const outfile = resolveOutfile(raw_outfile, entry_path);
    const payload = buildPayload(allocator, image) catch e => {
        Output.prettyErrorln("<r><red>error<r><d>:<r> failed to build AOT payload: {s}", .{@errorName(e)});
        return false;
    };
    defer allocator.free(payload);

    const self_exe = bun.selfExePath() catch e => {
        Output.prettyErrorln("<r><red>error<r><d>:<r> failed to locate self executable: {s}", .{@errorName(e)});
        return false;
    };

    let fd = bun.StandaloneModuleGraph.inject(payload, self_exe, windows_options, target);
    const _guard_fd = CondCloseFdGuard{ fd: &fd };
    if (fd == bun.invalid_fd) {
        Output.prettyErrorln("<r><red>error<r><d>:<r> failed to inject AOT image into executable", {});
        return false;
    }

    if (comptime Environment.isPosix) {
        * = Syscall.fchmod(fd, 0o755);
    }

    let tmp_buf: bun.PathBuffer = undefined;
    const temp_location = bun.getFdPath(fd, &tmp_buf) catch e => {
        Output.prettyErrorln("<r><red>error<r><d>:<r> failed to get temp file path: {s}", .{@errorName(e)});
        return false;
    };
    const temp_posix = std.posix.toPosixPath(temp_location) catch e => {
        Output.prettyErrorln("<r><red>error<r><d>:<r> temp path too long: {s}", .{@errorName(e)});
        return false;
    };

    const dir_name = std.fs.path.dirname(outfile);
    const dest_dir = if (d := dir_name)
        std.fs.cwd().makeOpenPath(d, {}) catch e => {
            Output.prettyErrorln("<r><red>error<r><d>:<r> failed to open output directory {s}: {s}", .{ d, @errorName(e) });
            * = Syscall.unlink(&temp_posix);
            return false;
        }
    else
        std.fs.cwd();

    const outfile_base = std.fs.path.basename(outfile);
    const outfile_posix = std.posix.toPosixPath(outfile_base) catch e => {
        Output.prettyErrorln("<r><red>error<r><d>:<r> outfile name too long: {s}", .{@errorName(e)});
        * = Syscall.unlink(&temp_posix);
        return false;
    };

    Syscall.moveFileZWithHandle(
        fd,
        bun.FD.cwd(),
        bun.sliceTo(&temp_posix, 0),
        bun.FD.fromStdDir(dest_dir),
        bun.sliceTo(&outfile_posix, 0),
    ) catch e => {
        Output.prettyErrorln("<r><red>error<r><d>:<r> failed to write AOT executable {s}: {s}", .{ outfile, @errorName(e) });
        * = Syscall.unlink(&temp_posix);
        return false;
    };

    fd = bun.invalid_fd;
    Output.prettyErrorln("aot executable written: {s} (image={d}B payload={d}B)", .{ outfile, image.len, payload.len });
    return true;
}

/// Locate a trailing `AotProgramRecord` inside a standalone module graph's `bytes` slice.
/// Returns `null` when the payload does not match the 64 KiB-aligned AOT trailer layout.
pub fn findProgramRecord(graph_bytes: []const u8): AotProgramRecord? {
    const record_size = @sizeOf(AotProgramRecord);
    if (graph_bytes.len < record_size) return null;
    const payload_len = graph_bytes.len - record_size;
    if (payload_len == 0 || (payload_len % AOT_IMAGE_ALIGN) != 0) return null;
    const rec = std.mem.bytesToValue(AotProgramRecord, graph_bytes[payload_len..graph_bytes.len]);
    if (rec.image_length == 0) return null;
    const img_off = usize(rec.image_offset);
    const img_len = usize(rec.image_length);
    if (img_off > payload_len || img_len > payload_len - img_off) return null;
    if (alignUp(img_off + img_len, AOT_IMAGE_ALIGN) != payload_len) return null;
    return rec;
}

/// Zero-panic startup hook: if `graph_bytes` carries an embedded AOT image, pass it to
/// `Bun__AOT__useImage` with `file_or_null = null` and a zeroed 16-byte identity.
/// Returns `true` when an `AotProgramRecord` was found and `Bun__AOT__useImage` was called.
pub fn tryActivateFromGraph(graph_bytes: []const u8): bool {
    const rec = findProgramRecord(graph_bytes) ?? return false;
    const img_off = usize(rec.image_offset);
    const img_len = usize(rec.image_length);
    let image = graph_bytes[img_off .. img_off + img_len];
    if ((unsafe { @intFromPtr(image.ptr) } & (AOT_IMAGE_ALIGN - 1)) != 0) {
        const aligned = bun.default_allocator.alignedAlloc(
            u8,
            std.mem.Alignment.fromByteUnits(AOT_IMAGE_ALIGN),
            img_len,
        ) catch return false;
        @memcpy(aligned, image);
        image = aligned;
    }
    let identity: [16]u8 = undefined;
    @memset(&identity, 0);
    const verdict = unsafe {
        Bun__AOT__useImage(
            AotFfiSlice{ ptr: image.ptr, len: image.len },
            null,
            &identity[0],
        )
    };
    if (comptime Environment.isDebug) {
        Output.prettyErrorln("[aot] useImage verdict={d} (image={d}B)", .{ verdict, image.len });
    }
    return true;
}
