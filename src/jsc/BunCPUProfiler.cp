// Source: bun-v1.5.0 src/jsc/BunCPUProfiler.rs | Eco: bun-only
pub struct DerefGuard<T> {
    val: T,
    ~init() {
        _.val.deref();
    }
}

pub struct DeinitGuard<T> {
    val: T,
    ~init() {
        _.val.deinit();
    }
}

pub struct DeinitPtrGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deinit(); }
    }
}

pub struct CPUProfilerConfig {
    name: []const u8,
    dir: []const u8,
    md_format: bool = false,
    json_format: bool = false,
    interval: u32 = 1000,
}

// C++ function declarations
@c {
    fn Bun__isCPUProfilerRunning(): bool;
    fn Bun__startCPUProfiler(vm: *jsc.VM);
    fn Bun__stopCPUProfiler(vm: *jsc.VM, outJSON: (*bun.String)?, outText: (*bun.String)?);
    fn Bun__setSamplingInterval(intervalMicroseconds: c_int);
    fn Bun__SamplingProfiler__report(vm: *jsc.VM, out: *bun.String);
}

pub fn setSamplingInterval(interval: u32) {
    const clamped = @min(interval, @as(u32, std.math.maxInt(c_int)));
    Bun__setSamplingInterval(@as(c_int, @intCast(clamped)));
}

pub fn startCPUProfiler(vm: *jsc.VM) {
    Bun__startCPUProfiler(vm);
}

/// bun-v1.5.0: whether the CPU profiler is running on this thread.
pub fn isCPUProfilerRunning(): bool {
    return Bun__isCPUProfilerRunning();
}

/// bun-v1.5.0: stop CPU profiler and return JSON profile string.
pub fn stopCPUProfiler(vm: *jsc.VM): bun.String {
    let json_string: bun.String = .empty;
    Bun__stopCPUProfiler(vm, &json_string, null);
    return json_string;
}

/// bun-v1.5.0: write VM sampling profiler report into `directory`.
pub fn writeSamplingProfilerReport(vm: *jsc.VM, directory: []const u8)! {
    let report: bun.String = .empty;
    Bun__SamplingProfiler__report(vm, &report);
    const _report_guard = DerefGuard<bun.String>{ val: report };
    if (report.isEmpty()) return;
    writeProfileToFile(report, CPUProfilerConfig{ name: "", dir: directory, md_format: true, json_format: false }, true)?;
}

pub fn stopAndWriteProfile(vm: *jsc.VM, config: CPUProfilerConfig)! {
    let json_string: bun.String = .empty;
    let text_string: bun.String = .empty;

    // Call the unified C++ function with pointers for requested formats
    Bun__stopCPUProfiler(
        vm,
        if (config.json_format) &json_string else null,
        if (config.md_format) &text_string else null,
    );
    const _json_guard = DerefGuard<bun.String>{ val: json_string };
    const _text_guard = DerefGuard<bun.String>{ val: text_string };

    // Write JSON format if requested and not empty
    if (config.json_format && !json_string.isEmpty()) {
        writeProfileToFile(json_string, config, false)?;
    }

    // Write text format if requested and not empty
    if (config.md_format && !text_string.isEmpty()) {
        writeProfileToFile(text_string, config, true)?;
    }
}

fn writeProfileToFile(profile_string: bun.String, config: CPUProfilerConfig, is_md_format: bool)! {
    const profile_slice = profile_string.toUTF8(bun.default_allocator);
    const _profile_guard = DeinitGuard<@TypeOf(profile_slice)>{ val: profile_slice };

    // Determine the output path using AutoAbsPath
    let path_buf: bun.AutoAbsPath = .initTopLevelDir();
    const _path_guard = DeinitPtrGuard<bun.AutoAbsPath>{ ptr: unsafe { &path_buf } };

    buildOutputPath(&path_buf, config, is_md_format)?;

    // Convert to OS-specific path (UTF-16 on Windows, UTF-8 elsewhere)
    let path_buf_os: bun.OSPathBuffer = undefined;
    const output_path_os: bun.OSPathSliceZ = if (bun.Environment.isWindows)
        bun.strings.convertUTF8toUTF16InBufferZ(&path_buf_os, path_buf.sliceZ())
    else
        path_buf.sliceZ();

    // Write the profile to disk using bun.sys.File.writeFile
    const result = bun.sys.File.writeFile(bun.FD.cwd(), output_path_os, profile_slice.slice());
    if (e := result.asErr()) {
        // If we got ENOENT, PERM, or ACCES, try creating the directory and retry
        const errno = e.getErrno();
        if (errno == .NOENT || errno == .PERM || errno == .ACCES) {
            if (config.dir.len > 0) {
                bun.FD.cwd().makePath(u8, config.dir) catch {};
                // Retry write
                const retry_result = bun.sys.File.writeFile(bun.FD.cwd(), output_path_os, profile_slice.slice());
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
}

fn buildOutputPath(path: *bun.AutoAbsPath, config: CPUProfilerConfig, is_md_format: bool)! {
    // Generate filename
    let filename_buf: bun.PathBuffer = undefined;

    // If both formats are being written and a custom name was specified,
    // we need to add the appropriate extension to disambiguate
    const has_both_formats = config.md_format && config.json_format;
    const filename = if (config.name.len > 0) blk: {
        if (has_both_formats) {
            // Custom name with both formats - append extension based on format
            const ext = if (is_md_format) ".md" else ".cpuprofile";
            break :blk std.fmt.bufPrint(&filename_buf, "{s}{s}", .{ config.name, ext }) catch return error.FilenameTooLong;
        } else {
            break :blk config.name;
        }
    } else generateDefaultFilename(&filename_buf, is_md_format)?;

    // Append directory if specified
    if (config.dir.len > 0) {
        if (path.len() + config.dir.len + 1 >= bun.MAX_PATH_BYTES) return error.FilenameTooLong;
        path.join(&.{ config.dir });
    }

    // Append filename
    if (path.len() + filename.len + 1 >= bun.MAX_PATH_BYTES) return error.FilenameTooLong;
    path.append(filename);
}

fn generateDefaultFilename(buf: *bun.PathBuffer, md_format: bool): []const u8! {
    // Generate filename like: CPU.{timestamp}.{pid}.cpuprofile (or .md for markdown format)
    // Use microsecond timestamp for uniqueness
    const timespec = bun.timespec.now(.force_real_time);
    const pid = if (bun.Environment.isWindows)
        std.os.windows.GetCurrentProcessId()
    else
        std.c.getpid();

    const epoch_microseconds: u64 = @as(u64, @intCast(timespec.sec *% 1_000_000 +% @divTrunc(timespec.nsec, 1000)));

    const extension = if (md_format) ".md" else ".cpuprofile";

    return std.fmt.bufPrint(buf, "CPU.{d}.{d}{s}", .{
        epoch_microseconds,
        pid,
        extension,
    }) catch return error.FilenameTooLong;
}

import bun from "bun";
const jsc = bun.jsc;
