import bun from "bun";
import exe_identity from "../exe_format/identity.cp";
import exe_file from "../standalone_graph/executable_file.cp";
import program_file from "../standalone_graph/program_file.cp";

struct SelfIdentityCtx {
    id: [16]u8 = std.mem.zeroes([16]u8),
}

fn readSelfIdentityCb(ctx_ptr: *!?, reader: *exe_file.ImageReader): bool {
    const c: *SelfIdentityCtx! = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    const id = exe_identity.findFileIdentity(reader) catch return false;
    unsafe { c.id = id; }
    return true;
}

pub fn readSelfIdentity(): [16]u8 {
    const path = bun.selfExePath() catch return std.mem.zeroes([16]u8);
    let ic = SelfIdentityCtx{};
    const ok = exe_file.withExecutableImage(path, unsafe { @ptrCast(&ic) }, readSelfIdentityCb) catch return std.mem.zeroes([16]u8);
    if (!ok) return std.mem.zeroes([16]u8);
    return ic.id;
}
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
    fn Bun__AOT__evaluateEntryModule(global_object: *bun.jsc.JSGlobalObject!, module_index: u32): bool;
    fn Bun__AOT__setCompiledProgramRunsInPlace(v: bool);
    fn Bun__AOT__setAllowsCodeFromDisk(v: bool);
    fn Bun__AOT__loadsCodeOutsideImage(image: AotFfiSlice): bool;
    fn Bun__AOT__takePagesForTablesOfFirstThread();
    fn Bun__AOT__setVerbose(is_verbose: bool);
}

fn applyVerboseFromEnv(image_size: usize) {
    if (val := bun.getenvZ("BUN_AOT_VERBOSE")) {
        if (std.mem.eql(u8, val, "1") || std.ascii.eqlIgnoreCase(val, "true")) {
            unsafe { Bun__AOT__setVerbose(true); }
            Output.prettyErrorln("[aot] image: {d} bytes", .{image_size});
            Output.flush();
        }
    }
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

const PAYLOAD_HEADER_SIZE: usize = @sizeOf(u64);

/// Serialize a 64 KiB-aligned standalone payload containing:
///   [pad to align image past 8B len prefix] [AOT image bytes] [zero pad to 64 KiB] [AotProgramRecord (16B)] [StandaloneOffsets] [trailer]
pub fn buildPayload(allocator: std.mem.Allocator, image: []const u8): ([]u8)! {
    const image_offset = AOT_IMAGE_ALIGN - PAYLOAD_HEADER_SIZE;
    const padded_len = alignUp(image_offset + image.len, AOT_IMAGE_ALIGN);
    const record_size = @sizeOf(AotProgramRecord);
    const offsets_size = @sizeOf(StandaloneOffsets);
    const byte_count = padded_len + record_size;
    const total_len = byte_count + offsets_size + TRAILER.len;

    const buf = allocator.alloc(u8, total_len)?;
    @memset(buf, 0);
    @memcpy(buf[image_offset .. image_offset + image.len], image);

    const rec = AotProgramRecord{
        image_offset: @intCast(image_offset),
        image_length: @intCast(image.len),
        entry_point_count: 0,
        flags: 0,
    };
    const rec_bytes = std.mem.asBytes(&rec);
    @memcpy(buf[padded_len .. padded_len + record_size], rec_bytes);

    const offsets = StandaloneOffsets{
        byte_count: byte_count,
        modules_ptr: {},
        entry_point_id: 0,
        compile_exec_argv_ptr: {},
        flags: { has_compiled_program: true },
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

pub fn writesProgramAlone(): bool {
    const raw = bun.getenvZ("BUN_AOT_WRITES_PROGRAM_ALONE") ?? return false;
    if (raw.len == 0) return false;
    if (std.mem.eql(u8, raw, "0") || std.ascii.eqlIgnoreCase(raw, "false")) return false;
    return true;
}

pub fn launcherOfProgramFile(allocator: std.mem.Allocator): ([]u8)! {
    const exe_path = bun.selfExePath()?;
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice("#!/bin/sh\nexec '")?;
    for (b of exe_path) {
        if (b == '\'') {
            out.appendSlice("'\\''")?;
        } else {
            out.append(b)?;
        }
    }
    out.appendSlice("' --aot-program-file \"$0\" --aot-program-argv0 \"$0\" \"$@\"\n")?;
    return out.toOwnedSlice();
}

fn writeProgramFilePartsCb(_ctx: *!?, _root_dir: std.posix.fd_t, outfile: []const u8, parts: []const []const u8, mode: u32): bool {
    * = _ctx;
    * = _root_dir;
    const trimmed = brk: {
        let end = outfile.len;
        while (end > 1 && (outfile[end - 1] == '/' || (comptime Environment.isWindows && outfile[end - 1] == '\\'))) {
            end -= 1;
        }
        break :brk outfile[0..end];
    };
    if (st := std.fs.cwd().statFile(trimmed) catch null) {
        if (st.kind == .directory) {
            Output.prettyErrorln("<r><red>error<r><d>:<r> {s} is a directory.", .{trimmed});
            return false;
        }
    }

    const dir_name = std.fs.path.dirname(trimmed);
    const dest_dir = if (d := dir_name)
        std.fs.cwd().makeOpenPath(d, {}) catch e => {
            Output.prettyErrorln("<r><red>error<r><d>:<r> failed to open output directory {s}: {s}", .{ d, @errorName(e) });
            return false;
        }
    else
        std.fs.cwd();

    const base_name = std.fs.path.basename(trimmed);
    let tmp_name_buf: [512]u8 = undefined;
    const rand_tag = @as(u64, @truncate(@as(u128, @bitCast(std.time.nanoTimestamp()))));
    const tmp_name = std.fmt.bufPrint(&tmp_name_buf, ".{s}.{x}.tmp", .{ base_name, rand_tag }) catch {
        Output.prettyErrorln("<r><red>error<r><d>:<r> outfile name too long: {s}", .{trimmed});
        return false;
    };

    const tmp_file = dest_dir.createFile(tmp_name, .{ .truncate = true }) catch e => {
        Output.prettyErrorln("<r><red>error<r><d>:<r> failed to create program file \"{s}\": {s}", .{ trimmed, @errorName(e) });
        return false;
    };
    let write_ok = true;
    for (p of parts) {
        if (p.len == 0) continue;
        tmp_file.writeAll(p) catch e => {
            Output.prettyErrorln("<r><red>error<r><d>:<r> failed to write program file \"{s}\": {s}", .{ trimmed, @errorName(e) });
            write_ok = false;
            break;
        };
    }
    if (write_ok && (comptime Environment.isPosix) && mode == 0o755) {
        * = Syscall.fchmod(bun.FD.fromStdFile(tmp_file), 0o755);
    }
    tmp_file.close();
    if (!write_ok) {
        dest_dir.deleteFile(tmp_name) catch {};
        return false;
    }

    dest_dir.rename(tmp_name, base_name) catch e => {
        dest_dir.deleteFile(tmp_name) catch {};
        if (e == error.IsDir || e == error.NotDir) {
            Output.prettyErrorln("<r><red>error<r><d>:<r> {s} is a directory.", .{trimmed});
        } else {
            Output.prettyErrorln("<r><red>error<r><d>:<r> failed to write program file \"{s}\": {s}", .{ trimmed, @errorName(e) });
        }
        return false;
    };
    return true;
}

pub fn writeProgramFile(
    allocator: std.mem.Allocator,
    image: []const u8,
    raw_outfile: []const u8,
    entry_path: []const u8,
    has_launcher: bool,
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

    let launcher_owned: ([]u8)? = null;
    defer if (l := launcher_owned) allocator.free(l);
    if (has_launcher) {
        launcher_owned = launcherOfProgramFile(allocator) catch e => {
            Output.prettyErrorln("<r><red>error<r><d>:<r> failed to build program file launcher: {s}", .{@errorName(e)});
            return false;
        };
    }

    const req = program_file.ProgramFileRequest{
        root_dir: std.fs.cwd().fd,
        outfile: outfile,
        identity_of_bun: readSelfIdentity(),
        launcher: if (l := launcher_owned) @as([]const u8, l) else null,
        write_fn: &writeProgramFilePartsCb,
        write_ctx: null,
    };
    const graph_parts: [1][]const u8 = [payload];
    const details = program_file.write(req, graph_parts[0..1]) catch {
        return false;
    };
    if (bun.getenvZ("BUN_DEBUG_AOT") != null) {
        Output.prettyErrorln("aot program file written: {s} (size={d}B launcher={})", .{ outfile, details.size, has_launcher });
    }
    return true;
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
    compile_executable_path: ([]const u8)?,
    symbols: []const u8,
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

    let carrier_buf: bun.PathBuffer = undefined;
    let carrier_exe: [:0]const u8 = "";
    if (custom := compile_executable_path) {
        if (custom.len > 0 && custom.len < carrier_buf.len) {
            @memcpy(carrier_buf[0..custom.len], custom);
            carrier_buf[custom.len] = 0;
            carrier_exe = carrier_buf[0..custom.len :0];
        }
    }
    if (carrier_exe.len == 0) {
        carrier_exe = bun.selfExePath() catch e => {
            Output.prettyErrorln("<r><red>error<r><d>:<r> failed to locate self executable: {s}", .{@errorName(e)});
            return false;
        };
    }

    let unfinished: bun.unfinished_file.UnfinishedFile? = null;
    let fd = bun.StandaloneModuleGraph.inject(payload, carrier_exe, windows_options, target, bun.FD.cwd(), &unfinished);
    const _guard_fd = CondCloseFdGuard{ fd: &fd };
    if (fd == bun.invalid_fd) {
        Output.prettyErrorln("<r><red>error<r><d>:<r> failed to inject AOT image into executable", {});
        return false;
    }

    if (comptime Environment.isPosix) {
        * = Syscall.fchmod(fd, 0o755);
    }

    if (comptime Environment.isLinux) {
        if (symbols.len > 0 && target.os == .linux) {
            if (stat := std.posix.fstat(fd.native()) catch null) {
                const img_off: u64 = @intCast(AOT_IMAGE_ALIGN - PAYLOAD_HEADER_SIZE);
                * = exe_file.appendElfSymbols(fd.native(), @intCast(stat.size), exe_file.ImageSymbols{
                    table: symbols,
                    image_offset: img_off,
                });
            }
        }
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
    if (bun.getenvZ("BUN_DEBUG_AOT") != null) {
        Output.prettyErrorln("aot executable written: {s} (image={d}B payload={d}B)", .{ outfile, image.len, payload.len });
    }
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

struct MappedAotImage {
    bytes: []const u8,
    fd: std.posix.fd_t,
}

fn mapImageInMemfd(image: []const u8): MappedAotImage? {
    if (comptime !Environment.isLinux) return null;
    const fd = std.posix.memfd_createZ("bun-aot-image", 0) catch return null;
    let written: usize = 0;
    while (written < image.len) {
        const n = std.posix.write(fd, image[written..image.len]) catch {
            std.posix.close(fd);
            return null;
        };
        if (n == 0) {
            std.posix.close(fd);
            return null;
        }
        written += n;
    }
    const reserve_len = image.len + AOT_IMAGE_ALIGN;
    const anon_flags = std.posix.MAP{ .TYPE = .PRIVATE, .ANONYMOUS = true };
    const reserved = std.posix.mmap(
        null,
        reserve_len,
        std.posix.PROT.NONE,
        anon_flags,
        -1,
        0,
    ) catch {
        std.posix.close(fd);
        return null;
    };
    const base_addr = unsafe { @intFromPtr(reserved.ptr) };
    const aligned_addr = alignUp(base_addr, AOT_IMAGE_ALIGN);
    const target_ptr: [*]align(std.heap.page_size_min) u8 = unsafe { @ptrFromInt(aligned_addr) };
    const fixed_flags = std.posix.MAP{ .TYPE = .PRIVATE, .FIXED = true };
    const mapped = std.posix.mmap(
        target_ptr,
        image.len,
        std.posix.PROT.READ | std.posix.PROT.WRITE,
        fixed_flags,
        fd,
        0,
    ) catch {
        std.posix.munmap(reserved);
        std.posix.close(fd);
        return null;
    };
    return MappedAotImage{ bytes: mapped, fd: fd };
}

pub fn writeImageToMemfd(image: []const u8): std.posix.fd_t? {
    if (comptime !Environment.isLinux) return null;
    if (image.len == 0) return null;
    const fd = std.posix.memfd_createZ("bun-aot-test-image", 0) catch return null;
    let written: usize = 0;
    while (written < image.len) {
        const n = std.posix.write(fd, image[written..]) catch {
            std.posix.close(fd);
            return null;
        };
        if (n == 0) {
            std.posix.close(fd);
            return null;
        }
        written += n;
    }
    std.posix.lseek_SET(fd, 0) catch {};
    return fd;
}

pub fn activateFromFd(fd: std.posix.fd_t, allows_code_from_disk: bool): bool {
    if (comptime !Environment.isLinux) return false;
    const stat = std.posix.fstat(fd) catch return false;
    if (stat.size <= 0) return false;
    const img_len: usize = @intCast(stat.size);
    const reserve_len = img_len + AOT_IMAGE_ALIGN;
    const anon_flags = std.posix.MAP{ .TYPE = .PRIVATE, .ANONYMOUS = true };
    const reserved = std.posix.mmap(
        null,
        reserve_len,
        std.posix.PROT.NONE,
        anon_flags,
        -1,
        0,
    ) catch return false;
    const base_addr = unsafe { @intFromPtr(reserved.ptr) };
    const aligned_addr = alignUp(base_addr, AOT_IMAGE_ALIGN);
    const target_ptr: [*]align(std.heap.page_size_min) u8 = unsafe { @ptrFromInt(aligned_addr) };
    const fixed_flags = std.posix.MAP{ .TYPE = .PRIVATE, .FIXED = true };
    const mapped = std.posix.mmap(
        target_ptr,
        img_len,
        std.posix.PROT.READ | std.posix.PROT.WRITE,
        fixed_flags,
        fd,
        0,
    ) catch {
        std.posix.munmap(reserved);
        return false;
    };
    const identity = readSelfIdentity();
    let file_arg = AotImageFile{ descriptor: @intCast(fd), offset: 0 };
    applyVerboseFromEnv(img_len);
    const verdict = unsafe {
        Bun__AOT__useImage(
            AotFfiSlice{ ptr: mapped.ptr, len: img_len },
            &file_arg,
            &identity[0],
        )
    };
    if (verdict != 1) {
        Output.prettyErrorln("<r><red>error<r><d>:<r> {s}", .{verdictSentence(verdict) ?? "failed to activate AOT image"});
        Output.flush();
        std.process.exit(1);
    }
    unsafe {
        Bun__AOT__setCompiledProgramRunsInPlace(true);
        Bun__AOT__setAllowsCodeFromDisk(allows_code_from_disk);
        Bun__AOT__takePagesForTablesOfFirstThread();
    }
    return true;
}

/// Zero-panic startup hook: if `graph_bytes` carries an embedded AOT image, map it
/// into a 64 KiB-aligned memfd (on Linux) and pass it with `ImageFile{ descriptor, 0 }`
/// to `Bun__AOT__useImage` so the engine does not require the bytes to reside in an
/// executable `PT_LOAD` segment.
/// Returns `true` when an `AotProgramRecord` was found and `Bun__AOT__useImage` was called.
pub fn tryActivateFromGraph(graph_bytes: []const u8): bool {
    const rec = findProgramRecord(graph_bytes) ?? return false;
    const img_off = usize(rec.image_offset);
    const img_len = usize(rec.image_length);
    let image = graph_bytes[img_off .. img_off + img_len];
    let file_arg = AotImageFile{};
    let file_ptr: (*const AotImageFile!)? = null;
    let memfd_opt: std.posix.fd_t? = null;
    if (mapped := mapImageInMemfd(image)) {
        image = mapped.bytes;
        memfd_opt = mapped.fd;
        file_arg = AotImageFile{ descriptor: @intCast(mapped.fd), offset: 0 };
        file_ptr = unsafe { &file_arg };
    } else if ((unsafe { @intFromPtr(image.ptr) } & (AOT_IMAGE_ALIGN - 1)) != 0) {
        const aligned = bun.default_allocator.alignedAlloc(
            u8,
            std.mem.Alignment.fromByteUnits(AOT_IMAGE_ALIGN),
            img_len,
        ) catch return false;
        @memcpy(aligned, image);
        image = aligned;
    }
    const identity = readSelfIdentity();
    const verdict = unsafe {
        Bun__AOT__useImage(
            AotFfiSlice{ ptr: image.ptr, len: image.len },
            file_ptr,
            &identity[0],
        )
    };
    if (bun.getenvZ("BUN_DEBUG_AOT") != null) {
        Output.prettyErrorln("[aot] useImage verdict={d} (image={d}B)", .{ verdict, image.len });
    }
    if (verdict != 1) {
        if (comptime Environment.isLinux) {
            if (fd := memfd_opt) {
                std.posix.close(fd);
            }
        }
        const sentence = verdictSentence(verdict) ?? "unknown error";
        Output.prettyErrorln("<r><red>error<r><d>:<r> can't run this executable's compiled code: {s}", .{sentence});
        Output.flush();
        std.process.exit(1);
    }
    applyVerboseFromEnv(image.len);
    unsafe {
        Bun__AOT__setCompiledProgramRunsInPlace(false);
        Bun__AOT__setAllowsCodeFromDisk(Bun__AOT__loadsCodeOutsideImage(AotFfiSlice{ ptr: image.ptr, len: image.len }));
        Bun__AOT__takePagesForTablesOfFirstThread();
    }
    return true;
}

fn verdictSentence(verdict: u32): ([]const u8)? {
    return switch (verdict) {
        0 => "this build of Bun doesn't support ahead-of-time compiled code",
        1 => null,
        2 => "compiled code is disabled (BUN_JSC_useAOT=0)",
        3 => "the file is corrupt (bad header)",
        4 => "the file is truncated. Copy or download it again",
        5 => "the code isn't page-aligned. Something modified the executable after it was built",
        6 => "it needs the lowest pages of the address space to be unmapped, and this system maps them or doesn't let a program ask",
        7 => "it contains no code",
        8 => "its code could not be mapped as executable memory",
        9 => "it needs a reserved address range for the JavaScript heap, and this process doesn't have one. Rebuild with --aot-huge-heap to remove the heap limit",
        10 => "it was built with different engine options than this process uses. Unset any BUN_JSC_* environment variables, or rebuild",
        11 => "the file is corrupt (bad tables)",
        12 => "the compiler that built it doesn't match the runtime in this executable. Rebuild it",
        13 => "it was built for a different build of Bun than the one in this executable. Rebuild it",
        14 => "its code can't be placed at a random address here, and it doesn't run at a fixed one. The system refuses to map the file as executable memory and to move the loaded code with mremap",
        15 => "its header names code or data outside the segments the executable loads them in. Something modified the executable after it was built",
        16 => "the executable's own file can't be opened for reading, and this build of Bun doesn't run without that",
        else => "unknown error",
    };
}

pub fn evaluateEntryModule(global: *bun.jsc.JSGlobalObject!, module_index: u32): bool {
    return unsafe { Bun__AOT__evaluateEntryModule(global, module_index) };
}
