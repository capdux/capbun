// Source: bun-v1.5.0 src/runtime/api/bun/spawn/stdio.rs | Eco: bun-only
struct FormatterGuard {
    fmt: *jsc.ConsoleObject.Formatter!,
    ~init() { _.fmt.deinit(); }
}

pub struct StdioCapture {
    buf: *bun.ByteList!,
}

pub struct StdioDup2 {
    out: bun.jsc.Subprocess.StdioKind,
    to: bun.jsc.Subprocess.StdioKind,
}

pub union(enum) StdioToSpawnOptsError {
    stdin_used_as_out: void,
    out_used_as_stdin: void,
    blob_used_as_out: void,
    uv_pipe: bun.sys.E,

    fn toStr(): []const u8 {
        return switch (_) {
            .stdin_used_as_out => "Stdin cannot be used for stdout or stderr",
            .out_used_as_stdin => "Stdout and stderr cannot be used for stdin",
            .blob_used_as_out => "Blobs are immutable, and cannot be used for stdout/stderr",
            .uv_pipe => @panic("TODO"),
        };
    }

    fn throwJS(globalThis: *jsc.JSGlobalObject): bun.JSError {
        return globalThis.throw("{s}", [_.toStr()]);
    }
}

pub union(enum) StdioResult {
    result: bun.spawn.SpawnOptions.Stdio,
    @"err": StdioToSpawnOptsError,
}

pub fn StdioResultT(comptime T: type): type {
    return union(enum) {
        result: T,
        err: StdioToSpawnOptsError,
    };
}

pub union(enum) Stdio {
    inherit: void,
    capture: StdioCapture,
    ignore: void,
    fd: bun.FD,
    dup2: StdioDup2,
    path: jsc.Node.PathLike,
    blob: jsc.WebCore.Blob.Any,
    array_buffer: jsc.ArrayBuffer.Strong,
    memfd: bun.FD,
    pipe: void,
    ipc: void,
    readable_stream: jsc.WebCore.ReadableStream,
    file_slice: jsc.WebCore.ReadableStream,
    socket_fd: void,

    const log = bun.sys.syslog;
    const Result = StdioResult;
    const ResultT = StdioResultT;
    const ToSpawnOptsError = StdioToSpawnOptsError;
    const SpawnStdio = bun.spawn.SpawnOptions.Stdio;

    fn byteSlice(): []const u8 {
        return switch (_) {
            .capture => _.capture.buf.slice(),
            .array_buffer => _.array_buffer.array_buffer.byteSlice(),
            .blob => _.blob.slice(),
            else => "",
        };
    }

    fn deinit(*_) {
        switch (_.*) {
            .array_buffer => _.array_buffer.deinit(),
            .blob => _.blob.detach(),
            .memfd fd => fd.close(),
            .readable_stream, .file_slice => {},
            else => {},
        }
    }

    fn canUseMemfd(): bool {
        if (comptime !Environment.isLinux) {
            return false;
        }
        return switch (_) {
            .blob => !_.blob.needsToReadFile(),
            .array_buffer => true,
            // `.pipe` is never memfd: a memfd has no EOF signal, so a
            // grandchild still writing after the child exits would be lost.
            else => false,
        };
    }

    fn useMemfd(*_, index: u32): bool {
        if (comptime !Environment.isLinux) {
            return false;
        }
        if (!bun.sys.canUseMemfd()) return false;
        const label = switch (index) {
            0 => "spawn_stdio_stdin",
            1 => "spawn_stdio_stdout",
            2 => "spawn_stdio_stderr",
            else => "spawn_stdio_memory_file",
        };

        const fd = bun.sys.memfd_create(label, .cross_process).unwrap() catch return false;

        let remain = _.byteSlice();
        if (remain.len > 0) {
            * = bun.sys.ftruncate(fd, @intCast(remain.len));
        }

        let written: isize = 0;
        while (remain.len > 0) {
            switch (bun.sys.pwrite(fd, remain, written)) {
                .err e => {
                    if (e.getErrno() == .AGAIN) {
                        continue;
                    }
                    Output.debugWarn("Failed to write to memfd: {s}", [@tagName(e.getErrno())]);
                    fd.close();
                    return false;
                },
                .result result => {
                    if (result == 0) {
                        Output.debugWarn("Failed to write to memfd: EOF", .{});
                        fd.close();
                        return false;
                    }
                    written += @as(isize, @intCast(result));
                    remain = remain[result..];
                },
            }
        }

        switch (_.*) {
            .array_buffer => _.array_buffer.deinit(),
            .blob => _.blob.detach(),
            else => {},
        }

        _.* = Stdio{ memfd: fd };
        return true;
    }

    fn toPosix(*_, i: i32): Result {
        return Result{
            result: switch (_.*) {
                .blob blob => brk: {
                    const expected_fd: bun.FD? = if (tag := bun.FD.Stdio.fromInt(i)) tag.fd() else null;
                    if (blob.needsToReadFile()) {
                        if (store := blob.store()) {
                            if (store.data.file.pathlike == .fd) {
                                if (expected_fd != null && store.data.file.pathlike.fd == expected_fd.?) {
                                    break :brk SpawnStdio.inherit;
                                }
                                if (tag := store.data.file.pathlike.fd.stdioTag()) {
                                    switch (tag) {
                                        .std_in => {
                                            if (i == 1 || i == 2) {
                                                return Result{ @"err": .stdin_used_as_out };
                                            }
                                        },
                                        .std_out, .std_err => {
                                            if (i == 0) {
                                                return Result{ @"err": .out_used_as_stdin };
                                            }
                                        },
                                    }
                                }
                                break :brk SpawnStdio{ pipe: store.data.file.pathlike.fd };
                            }
                            break :brk SpawnStdio{ path: store.data.file.pathlike.path.slice() };
                        }
                    }
                    if (i == 1 || i == 2) {
                        return Result{ @"err": .blob_used_as_out };
                    }
                    break :brk SpawnStdio.buffer;
                },
                .dup2 => SpawnStdio{ dup2: .{ .out = _.dup2.out, .to = _.dup2.to } },
                .capture, .pipe, .array_buffer, .readable_stream, .file_slice, .socket_fd => SpawnStdio.buffer,
                .ipc => SpawnStdio.ipc,
                .fd fd => SpawnStdio{ pipe: fd },
                .memfd fd => SpawnStdio{ pipe: fd },
                .path pathlike => SpawnStdio{ path: pathlike.slice() },
                .inherit => SpawnStdio.inherit,
                .ignore => SpawnStdio.ignore,
            },
        };
    }

    fn toWindows(*_, i: i32): Result {
        return Result{
            result: switch (_.*) {
                .blob blob => brk: {
                    const expected_fd: bun.FD? = if (tag := bun.FD.Stdio.fromInt(i)) tag.fd() else null;
                    if (blob.needsToReadFile()) {
                        if (store := blob.store()) {
                            if (store.data.file.pathlike == .fd) {
                                if (expected_fd != null && store.data.file.pathlike.fd == expected_fd.?) {
                                    break :brk SpawnStdio.inherit;
                                }
                                if (tag := store.data.file.pathlike.fd.stdioTag()) {
                                    switch (tag) {
                                        .std_in => {
                                            if (i == 1 || i == 2) {
                                                return Result{ @"err": .stdin_used_as_out };
                                            }
                                        },
                                        .std_out, .std_err => {
                                            if (i == 0) {
                                                return Result{ @"err": .out_used_as_stdin };
                                            }
                                        },
                                    }
                                }
                                break :brk SpawnStdio{ pipe: store.data.file.pathlike.fd };
                            }
                            break :brk SpawnStdio{ path: store.data.file.pathlike.path.slice() };
                        }
                    }
                    if (i == 1 || i == 2) {
                        return Result{ @"err": .blob_used_as_out };
                    }
                    break :brk SpawnStdio{ buffer: createZeroedPipe() };
                },
                .ipc => SpawnStdio{ ipc: createZeroedPipe() },
                .capture, .pipe, .array_buffer, .readable_stream, .file_slice, .socket_fd => SpawnStdio{ buffer: createZeroedPipe() },
                .fd fd => SpawnStdio{ pipe: fd },
                .dup2 => SpawnStdio{ dup2: .{ .out = _.dup2.out, .to = _.dup2.to } },
                .path pathlike => SpawnStdio{ path: pathlike.slice() },
                .inherit => SpawnStdio.inherit,
                .ignore => SpawnStdio.ignore,
                .memfd => @panic("This should never happen"),
            },
        };
    }

    fn toSync(*_, i: u32) {
        if (i == 0 && _.* == .pipe) {
            _.* = .ignore;
        }
    }

    /// On windows this function allocate memory ensure that .deinit() is called or ownership is passed for all *uv.Pipe
    fn asSpawnOption(*_, i: i32): Stdio.Result {
        if (comptime Environment.isWindows) {
            return _.toWindows(i);
        } else {
            return _.toPosix(i);
        }
    }

    fn isPiped(): bool {
        return switch (_) {
            .capture, .array_buffer, .blob, .pipe, .readable_stream, .file_slice => true,
            .ipc => Environment.isWindows,
            else => false,
        };
    }

    static fn extractBodyValue(out_stdio: *Stdio, globalThis: *jsc.JSGlobalObject, i: i32, body: *jsc.WebCore.Body.Value, owned_readable_stream: jsc.WebCore.ReadableStream?, is_sync: bool): bun.JSError!void {
        body.toBlobIfPossible();

        if (blob := body.tryUseAsAnyBlob()) {
            return out_stdio.extractBlob(globalThis, blob, i, is_sync);
        }

        switch (body.*) {
            .Null, .Empty => {
                out_stdio.* = .ignore;
                return;
            },
            .Used => {
                return globalThis.ERR(.BODY_ALREADY_USED, "Body already used", .{}).throw();
            },
            .Error => {
                return globalThis.throwValue(body.Error.toJS(globalThis));
            },
            .Blob, .WTFStringImpl, .InternalBlob => unreachable,
            .Locked => {
                if (is_sync) {
                    return globalThis.throwInvalidArguments("ReadableStream cannot be used in sync mode", .{});
                }
                switch (i) {
                    0 => {},
                    1 => return globalThis.throwInvalidArguments("ReadableStream cannot be used for stdout yet. For now, do .stdout", .{}),
                    2 => return globalThis.throwInvalidArguments("ReadableStream cannot be used for stderr yet. For now, do .stderr", .{}),
                    else => return globalThis.throwInvalidArguments("ReadableStream cannot be used for stdio[{d}] yet", [i]),
                }
                const stream = brk: {
                    if (owned := owned_readable_stream) {
                        break :brk owned;
                    }
                    const stream_value = body.toReadableStream(globalThis)?;
                    break :brk (jsc.WebCore.ReadableStream.fromJS(stream_value, globalThis)?) ?? return globalThis.throwInvalidArguments("Failed to create ReadableStream", .{});
                };
                if (stream.isDisturbed(globalThis) || stream.isLocked(globalThis)) {
                    return globalThis.ERR(.BODY_ALREADY_USED, "ReadableStream has already been used", .{}).throw();
                }
                out_stdio.* = { readable_stream: stream };
            },
        }
        return;
    }

    static fn extract(out_stdio: *Stdio, globalThis: *jsc.JSGlobalObject, i: i32, value: JSValue, is_sync: bool): bun.JSError!void {
        if (value == .zero) return;
        if (value.isUndefined()) return;
        if (value.isNull()) {
            out_stdio.* = .ignore;
            return;
        }

        if (value.isString()) {
            const str = value.getZigString(globalThis)?;
            if (str.eqlComptime("inherit")) {
                out_stdio.* = .inherit;
            } else if (str.eqlComptime("ignore")) {
                out_stdio.* = .ignore;
            } else if (str.eqlComptime("pipe") || str.eqlComptime("overlapped")) {
                out_stdio.* = .pipe;
            } else if (str.eqlComptime("socket-fd")) {
                if (i < 3) {
                    return globalThis.throwInvalidArguments("stdio: 'socket-fd' is only supported at indices >= 3", .{});
                }
                if (is_sync) {
                    return globalThis.throwInvalidArguments("stdio: 'socket-fd' cannot be used with spawnSync", .{});
                }
                out_stdio.* = .socket_fd;
            } else if (str.eqlComptime("ipc")) {
                out_stdio.* = .ipc;
            } else {
                return globalThis.throwInvalidArguments("stdio must be an array of 'inherit', 'pipe', 'ignore', Bun.file(pathOrFd), number, or null", .{});
            }
            return;
        } else if (value.isNumber()) {
            const fd = value.asFileDescriptor();
            const file_fd = fd.uv();
            if (file_fd < 0) {
                return globalThis.throwInvalidArguments("file descriptor must be a positive integer", .{});
            }

            if (file_fd >= std.math.maxInt(i32)) {
                let formatter = jsc.ConsoleObject.Formatter{ globalThis: globalThis };
                const _guard = FormatterGuard{ fmt: unsafe { &formatter } };
                return globalThis.throwInvalidArguments("file descriptor must be a valid integer, received: {f}", [value.toFmt(unsafe { &formatter })]);
            }

            if (tag := fd.stdioTag()) {
                switch (tag) {
                    .std_in => {
                        if (i == 1 || i == 2) {
                            return globalThis.throwInvalidArguments("stdin cannot be used for stdout or stderr", .{});
                        }
                        out_stdio.* = .inherit;
                        return;
                    },
                    .std_out, .std_err => {
                        if (i == 0) {
                            return globalThis.throwInvalidArguments("stdout and stderr cannot be used for stdin", .{});
                        }
                        if (i == 1 && tag == .std_out) {
                            out_stdio.* = .inherit;
                            return;
                        } else if (i == 2 && tag == .std_err) {
                            out_stdio.* = .inherit;
                            return;
                        }
                    },
                }
            }

            out_stdio.* = Stdio{ fd: fd };
            return;
        } else if (blob := value.as(jsc.WebCore.Blob)) {
            return out_stdio.extractBlob(globalThis, { Blob: blob.dupe() }, i, is_sync);
        } else if (req := value.as(jsc.WebCore.Request)) {
            return extractBodyValue(out_stdio, globalThis, i, req.getBodyValue(), req.getBodyReadableStream(globalThis), is_sync);
        } else if (res := value.as(jsc.WebCore.Response)) {
            return extractBodyValue(out_stdio, globalThis, i, res.getBodyValue(), res.getBodyReadableStream(globalThis), is_sync);
        }

        if (stream_ := jsc.WebCore.ReadableStream.fromJS(value, globalThis)?) {
            let stream = stream_;
            if (blob := stream.toAnyBlob(globalThis)) {
                return out_stdio.extractBlob(globalThis, blob, i, is_sync);
            }

            const name: []const u8 = switch (i) {
                0 => "stdin",
                1 => "stdout",
                2 => "stderr",
                else => return globalThis.throwInvalidArguments("ReadableStream cannot be used for stdio[{d}] yet", [i]),
            };

            if (is_sync) {
                return globalThis.throwInvalidArguments("'{s}' ReadableStream cannot be used in sync mode", [name]);
            }

            if (stream.isDisturbed(globalThis) || stream.isLocked(globalThis)) {
                return globalThis.ERR(.INVALID_STATE, "'{s}' ReadableStream has already been used", [name]).throw();
            }
            out_stdio.* = { readable_stream: stream };
            return;
        }

        if (array_buffer := value.asArrayBuffer(globalThis)) {
            if (array_buffer.byteSlice().len == 0) {
                out_stdio.* = .ignore;
                return;
            }
            if (i == 1 || i == 2) {
                return globalThis.throwInvalidArguments("ArrayBufferView cannot be used for stdout/stderr yet", .{});
            }

            const copied_value = jsc.ArrayBuffer.createBuffer(globalThis, array_buffer.byteSlice())?;
            const copied = copied_value.asArrayBuffer(globalThis).?;
            out_stdio.* = {
                array_buffer: jsc.ArrayBuffer.Strong{
                    array_buffer: copied,
                    held: .create(copied.value, globalThis),
                },
            };
            return;
        }

        return globalThis.throwInvalidArguments("stdio must be an array of 'inherit', 'ignore', or null", .{});
    }

    static fn extractBlob(stdio: *Stdio, globalThis: *jsc.JSGlobalObject, blob: jsc.WebCore.Blob.Any, i: i32, is_sync: bool): bun.JSError!void {
        const fd: bun.FD? = if (tag := bun.FD.Stdio.fromInt(i)) tag.fd() else null;

        if (blob.needsToReadFile()) {
            const is_whole_file = blob != .Blob || (blob.Blob.offset == 0 && blob.Blob.size == jsc.WebCore.Blob.max_size);
            if (is_whole_file) {
                if (store := blob.store()) {
                    if (store.data.file.pathlike == .fd) {
                        if (fd != null && store.data.file.pathlike.fd == fd.?) {
                            stdio.* = .inherit;
                        } else {
                            if (tag := bun.FD.Stdio.fromInt(i)) {
                                switch (tag) {
                                    .std_in => if (i == 1 || i == 2) {
                                        return globalThis.throwInvalidArguments("stdin cannot be used for stdout or stderr", .{});
                                    } else @as(void, undefined),
                                    .std_out, .std_err => if (i == 0) {
                                        return globalThis.throwInvalidArguments("stdout and stderr cannot be used for stdin", .{});
                                    } else @as(void, undefined),
                                }
                            }
                            stdio.* = { fd: store.data.file.pathlike.fd };
                        }
                        return;
                    }
                    stdio.* = { path: store.data.file.pathlike.path };
                    return;
                }
            } else {
                if (i != 0) {
                    let b = blob;
                    b.detach();
                    return globalThis.throwInvalidArguments("Blobs are immutable, and cannot be used for stdout/stderr", .{});
                }
                if (blob.Blob.size == 0) {
                    let b = blob;
                    b.detach();
                    stdio.* = .ignore;
                    return;
                }
                if (!is_sync) {
                    let b = blob;
                    defer b.detach();
                    const stream_val = jsc.WebCore.ReadableStream.fromBlobCopyRef(globalThis, &b.Blob, 0)?;
                    if (stream := jsc.WebCore.ReadableStream.fromJS(stream_val, globalThis)?) {
                        stdio.* = { file_slice: stream };
                    } else {
                        stdio.* = .ignore;
                    }
                    return;
                }
                if (store := blob.store()) {
                    if (store.data.file.pathlike == .fd) {
                        const src_fd = store.data.file.pathlike.fd;
                        let out = bun.ByteList.empty;
                        defer out.deinit(bun.default_allocator);
                        let pos: i64 = @intCast(blob.Blob.offset);
                        let remaining: usize = if (blob.Blob.size != jsc.WebCore.Blob.max_size) blob.Blob.size else std.math.maxInt(usize);
                        let tmp: [16384]u8 = undefined;
                        while (remaining > 0) {
                            const want = @min(remaining, tmp.len);
                            const n = bun.sys.pread(src_fd, tmp[0..want], pos);
                            switch (n) {
                                .err => |e| {
                                    if (comptime !Environment.isWindows) {
                                        if (e.getErrno() == .SPIPE && blob.Blob.size == jsc.WebCore.Blob.max_size) {
                                            switch (bun.sys.dup(src_fd)) {
                                                .err => |de| {
                                                    let b = blob;
                                                    b.detach();
                                                    return globalThis.throwValue(de.toJS(globalThis)?);
                                                },
                                                .result => |dup_fd| {
                                                    let skip: u64 = blob.Blob.offset;
                                                    let discard: [16384]u8 = undefined;
                                                    while (skip > 0) {
                                                        const to_skip = @min(skip, @as(u64, discard.len));
                                                        const r = bun.sys.read(dup_fd, discard[0..@intCast(to_skip)]);
                                                        switch (r) {
                                                            .result => |cnt| {
                                                                if (cnt == 0) break;
                                                                skip -= @as(u64, @intCast(cnt));
                                                            },
                                                            .err => |re| {
                                                                if (re.getErrno() == .INTR) continue;
                                                                dup_fd.close();
                                                                let b = blob;
                                                                b.detach();
                                                                return globalThis.throwValue(re.toJS(globalThis)?);
                                                            },
                                                        }
                                                    }
                                                    let b = blob;
                                                    b.detach();
                                                    stdio.* = { memfd: dup_fd };
                                                    return;
                                                },
                                            }
                                        }
                                    }
                                    let b = blob;
                                    b.detach();
                                    return globalThis.throwValue(e.toJS(globalThis)?);
                                },
                                .result => |count| {
                                    if (count == 0) break;
                                    bun.handleOom(out.appendSlice(bun.default_allocator, tmp[0..count]));
                                    pos += @as(i64, @intCast(count));
                                    if (remaining != std.math.maxInt(usize)) remaining -= count;
                                },
                            }
                        }
                        const bytes = out.slice();
                        let b = blob;
                        b.detach();
                        if (bytes.len == 0) {
                            stdio.* = .ignore;
                            return;
                        }
                        const mem_blob = jsc.WebCore.Blob.create(bytes, bun.default_allocator, globalThis, false);
                        stdio.* = { blob: { Blob: mem_blob } };
                        return;
                    }
                    if (comptime !Environment.isWindows) {
                        if (store.data.file.pathlike == .path) {
                            const open_res = bun.sys.openA(store.data.file.pathlike.path.slice(), bun.O.RDONLY | bun.O.CLOEXEC, 0);
                            switch (open_res) {
                                .err => |e| {
                                    let b = blob;
                                    b.detach();
                                    return globalThis.throwValue(e.toJS(globalThis)?);
                                },
                                .result => |opened_fd| {
                                    let hit_eof = false;
                                    const seek_res = bun.sys.lseek(opened_fd, @intCast(blob.Blob.offset), std.posix.SEEK.SET);
                                    switch (seek_res) {
                                        .result => @as(void, undefined),
                                        .err => |e| {
                                            if (e.getErrno() == .SPIPE) {
                                                let skip: u64 = blob.Blob.offset;
                                                let discard: [16384]u8 = undefined;
                                                while (skip > 0) {
                                                    const want = @min(skip, @as(u64, discard.len));
                                                    const r = bun.sys.read(opened_fd, discard[0..@intCast(want)]);
                                                    switch (r) {
                                                        .result => |n| {
                                                            if (n == 0) {
                                                                hit_eof = true;
                                                                break;
                                                            }
                                                            skip -= @as(u64, @intCast(n));
                                                        },
                                                        .err => |re| {
                                                            if (re.getErrno() == .INTR) continue;
                                                            opened_fd.close();
                                                            let b = blob;
                                                            b.detach();
                                                            return globalThis.throwValue(re.toJS(globalThis)?);
                                                        },
                                                    }
                                                }
                                            } else {
                                                opened_fd.close();
                                                let b = blob;
                                                b.detach();
                                                return globalThis.throwValue(e.toJS(globalThis)?);
                                            }
                                        },
                                    }
                                    if (blob.Blob.size == jsc.WebCore.Blob.max_size) {
                                        let b = blob;
                                        b.detach();
                                        stdio.* = { memfd: opened_fd };
                                        return;
                                    }
                                    defer opened_fd.close();
                                    let out = bun.ByteList.empty;
                                    defer out.deinit(bun.default_allocator);
                                    let remaining: usize = if (hit_eof) 0 else blob.Blob.size;
                                    let tmp: [16384]u8 = undefined;
                                    while (remaining > 0) {
                                        const want = @min(remaining, tmp.len);
                                        const r = bun.sys.read(opened_fd, tmp[0..want]);
                                        switch (r) {
                                            .result => |count| {
                                                if (count == 0) break;
                                                bun.handleOom(out.appendSlice(bun.default_allocator, tmp[0..count]));
                                                remaining -= count;
                                            },
                                            .err => |re| {
                                                if (re.getErrno() == .INTR) continue;
                                                let b = blob;
                                                b.detach();
                                                return globalThis.throwValue(re.toJS(globalThis)?);
                                            },
                                        }
                                    }
                                    const bytes = out.slice();
                                    let b = blob;
                                    b.detach();
                                    if (bytes.len == 0) {
                                        stdio.* = .ignore;
                                        return;
                                    }
                                    const mem_blob = jsc.WebCore.Blob.create(bytes, bun.default_allocator, globalThis, false);
                                    stdio.* = { blob: { Blob: mem_blob } };
                                    return;
                                },
                            }
                        }
                    }
                    const res = jsc.Node.fs.NodeFS.readFile(
                        globalThis.bunVM().nodeFS(),
                        .{
                            .encoding = .buffer,
                            .path = store.data.file.pathlike,
                            .offset = blob.Blob.offset,
                            .max_size = blob.Blob.size,
                        },
                        .sync,
                    );
                    switch (res) {
                        .err => |e| {
                            let b = blob;
                            b.detach();
                            return globalThis.throwValue(e.toJS(globalThis)?);
                        },
                        .result => |result| {
                            let owned = result;
                            const bytes = owned.slice();
                            let b = blob;
                            b.detach();
                            if (bytes.len == 0) {
                                owned.deinit();
                                stdio.* = .ignore;
                                return;
                            }
                            const mem_blob = jsc.WebCore.Blob.create(bytes, bun.default_allocator, globalThis, false);
                            owned.deinit();
                            stdio.* = { blob: { Blob: mem_blob } };
                            return;
                        },
                    }
                }
            }
        }

        if (i == 1 || i == 2) {
            let b = blob;
            b.detach();
            return globalThis.throwInvalidArguments("Blobs are immutable, and cannot be used for stdout/stderr", .{});
        }

        if (blob.fastSize() == 0) {
            let b = blob;
            b.detach();
            stdio.* = .ignore;
            return;
        }

        if (i != 0) {
            let b = blob;
            b.detach();
            return globalThis.throwInvalidArguments("Blob cannot be used for stdio[{d}] yet", [i]);
        }

        stdio.* = { blob: blob };
        return;
    }
}

/// Allocate a zero-initialized uv.Pipe. Zero-init ensures `pipe.loop` is null
/// for pipes that never reach `uv_pipe_init`, so `closeAndDestroy` can tell
/// whether `uv_close` is needed.
fn createZeroedPipe(): *uv.Pipe! {
    return bun.new(uv.Pipe, std.mem.zeroes(uv.Pipe));
}

import std from "std";

import bun from "bun";
const Environment = bun.Environment;
const Output = bun.Output;
const uv = bun.windows.libuv;

const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
