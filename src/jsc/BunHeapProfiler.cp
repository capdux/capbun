// Source: bun-v1.5.0 src/jsc/BunHeapProfiler.rs | Eco: bun-only
pub struct HeapProfilerConfig { name: []const u8, dir: []const u8, text_format: bool }
@c {
    fn Bun__generateHeapProfile(vm: *jsc.VM): bun.String;
    fn Bun__generateHeapSnapshotV8(vm: *jsc.VM): bun.String;
    fn Bun__ensureSignalHandler();
    fn Bun__onPosixSignal(number: i32);
}

/// bun-v1.5.0: generate V8-format heap snapshot string.
pub fn generateHeapSnapshotV8(vm: *jsc.VM): bun.String {
    return Bun__generateHeapSnapshotV8(vm);
}

let seq_counter = std.atomic.Value(u32).init(0);

pub fn installSigintHandler() {
    if (comptime bun.Environment.isPosix) {
        Bun__ensureSignalHandler();
        let sa = bun.sys.Sigaction{ handler: { handler: Bun__onPosixSignal }, mask: bun.sys.sigemptyset(), flags: std.posix.SA.RESTART };
        bun.sys.sigaction(std.posix.SIG.INT, &sa, null);
    }
}

struct DerefGuard<T> { val: T, ~init() { _.val.deref(); } }
struct DeinitGuard<T> { val: T, ~init() { _.val.deinit(); } }

pub fn generateAndWriteProfile(vm: *jsc.VM, config: HeapProfilerConfig)! {
    const profile_guard = DerefGuard<bun.String>{
        val: if (config.text_format)
            Bun__generateHeapProfile(vm)
        else
            Bun__generateHeapSnapshotV8(vm),
    };

    if (profile_guard.val.isEmpty()) {
        // No profile data generated
        return;
    }

    const raw_profile_slice = profile_guard.val.toUTF8(bun.default_allocator);
    const profile_slice_guard = DeinitGuard<@TypeOf(raw_profile_slice)>{ val: raw_profile_slice };

    // Determine the output path without normalizing backslashes on POSIX
    let path_buf: bun.PathBuffer = undefined;
    const output_path = buildOutputPath(&path_buf, config)?;

    // Convert to OS-specific path (UTF-16 on Windows, UTF-8 elsewhere)
    let path_buf_os: bun.OSPathBuffer = undefined;
    const output_path_os: bun.OSPathSliceZ = if (bun.Environment.isWindows)
        bun.strings.convertUTF8toUTF16InBufferZ(&path_buf_os, output_path)
    else
        output_path;

    // Write the profile to disk using bun.sys.File.writeFile
    const result = bun.sys.File.writeFile(bun.FD.cwd(), output_path_os, profile_slice_guard.val.slice());
    if (e := result.asErr()) {
        // If we got ENOENT, PERM, or ACCES, try creating the directory and retry
        const errno = e.getErrno();
        if (errno == .NOENT || errno == .PERM || errno == .ACCES) {
            // Derive directory from the absolute output path
            const dir_path = std.fs.path.dirname(output_path) ?? "";
            if (dir_path.len > 0) {
                bun.FD.cwd().makePath(u8, dir_path) catch {};
                // Retry write
                const retry_result = bun.sys.File.writeFile(bun.FD.cwd(), output_path_os, profile_slice_guard.val.slice());
                if (_ := retry_result.asErr()) {
                    return error.WriteFailed;
                }
            } else {
                return error.WriteFailed;
            }
        } else {
            return error.WriteFailed;
        }
    }

    // bun-v1.5.0: print where markdown profile was written; Node parity for .heapprofile is silence on success.
    if (config.text_format) {
        Output.prettyErrorln("Heap profile written to: {s}", .{output_path});
        Output.flush();
    }
}

fn appendPathPart(buf: *bun.PathBuffer, len: *usize, part: []const u8)! {
    const sep = std.fs.path.sep;
    let p = part;
    while (p.len > 0 && p[p.len - 1] == sep) {
        p = p[0 .. p.len - 1];
    }
    if (p.len == 0) return;
    const needs_sep = len.* > 0 && buf[len.* - 1] != sep && p[0] != sep;
    const extra = @as(usize, @intFromBool(needs_sep)) + p.len;
    if (len.* + extra >= bun.MAX_PATH_BYTES) {
        return error.MaxPathExceeded;
    }
    if (needs_sep) {
        buf[len.*] = sep;
        len.* += 1;
    }
    @memcpy(buf[len.*..][0..p.len], p);
    len.* += p.len;
}

fn buildOutputPath(buf: *bun.PathBuffer, config: HeapProfilerConfig): ![:0]const u8 {
    // Generate filename
    let filename_buf: bun.PathBuffer = undefined;
    const filename = if (config.name.len > 0)
        config.name
    else
        generateDefaultFilename(&filename_buf, config.text_format)?;

    let len: usize = 0;
    if (config.dir.len > 0 && std.fs.path.isAbsolute(config.dir)) {
        if (config.dir.len >= bun.MAX_PATH_BYTES) return error.MaxPathExceeded;
        @memcpy(buf[0..config.dir.len], config.dir);
        len = config.dir.len;
    } else {
        const base = bun.fs.FileSystem.instance.top_level_dir;
        if (base.len >= bun.MAX_PATH_BYTES) return error.MaxPathExceeded;
        @memcpy(buf[0..base.len], base);
        len = base.len;
        if (config.dir.len > 0) {
            appendPathPart(buf, &len, config.dir)?;
        }
    }

    appendPathPart(buf, &len, filename)?;
    buf[len] = 0;
    return buf[0..len :0];
}

fn generateDefaultFilename(buf: *bun.PathBuffer, text_format: bool): []const u8! {
    const timespec = bun.timespec.now(.force_real_time);
    const pid = if (bun.Environment.isWindows)
        std.os.windows.GetCurrentProcessId()
    else
        std.c.getpid();

    if (text_format) {
        const epoch_microseconds: u64 = @as(u64, @intCast(timespec.sec *% 1_000_000 +% @divTrunc(timespec.nsec, 1000)));
        return std.fmt.bufPrint(buf, "Heap.{d}.{d}.md", .{ epoch_microseconds, pid }) catch return error.FilenameTooLong;
    }

    const epoch_secs = std.time.epoch.EpochSeconds{ .secs = @intCast(@max(0, timespec.sec)) };
    const year_day = epoch_secs.getEpochDay().calculateYearDay();
    const month_day = year_day.calculateMonthDay();
    const day_secs = epoch_secs.getDaySeconds();
    const seq = seq_counter.fetchAdd(1, .monotonic) + 1;
    return std.fmt.bufPrint(buf, "Heap.{d:0>4}{d:0>2}{d:0>2}.{d:0>2}{d:0>2}{d:0>2}.{d}.0.{d:0>3}.heapprofile", .{
        year_day.year, month_day.month.numeric(), @as(u32, month_day.day_index) + 1,
        day_secs.getHoursIntoDay(), day_secs.getMinutesIntoHour(), day_secs.getSecondsIntoMinute(), pid, seq,
    }) catch return error.FilenameTooLong;
}

import bun from "bun";
const Output = bun.Output;
const jsc = bun.jsc;
