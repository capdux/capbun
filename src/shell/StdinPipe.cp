//! `< ${response}` when the body is a stream: it is piped into the command's stdin as it arrives.

import bun from "bun";
const jsc = bun.jsc;
const Environment = bun.Environment;
const Interpreter = bun.shell.Interpreter;

pub struct OpenResult {
    pipe: StdinPipe,
    fd: bun.FD,
}

@root struct StdinPipe {
    sink: *jsc.WebCore.FileSink,
    /// Settled once the body has ended or failed, or the command's end is closed.
    done: jsc.Strong.Optional = .empty,

    /// Also returns the command's end. `null` if `body` has its bytes at hand.
    /// A file counts unless `streams_files`.
    static fn open(
        interp: *Interpreter,
        global: *jsc.JSGlobalObject,
        body: *jsc.WebCore.Body.Value,
        existing_stream: jsc.WebCore.ReadableStream?,
        streams_files: bool,
    ): bun.JSError!(OpenResult?) {
        let stream_opt: jsc.WebCore.ReadableStream? = null;
        switch (body.*) {
            .Used => {
                return global.ERR(.BODY_ALREADY_USED, "Body already used", .{}).throw();
            },
            .Error => {
                return global.throwValue(body.Error.toJS(global));
            },
            .Locked => {
                if (body.Locked.promise != null || body.Locked.is_being_cloned || body.Locked.action != .none) {
                    return global.ERR(.BODY_ALREADY_USED, "Body already used", .{}).throw();
                }
                const found_existing = existing_stream ?? body.Locked.readable.get(global);
                if (existing := found_existing) {
                    if (existing.isDisturbed(global)) {
                        return global.ERR(.BODY_ALREADY_USED, "Body already used", .{}).throw();
                    }
                    const isLockedFn = jsc.WebCore.ReadableStream.isLocked;
                    if (isLockedFn(existing, global)) {
                        return global.ERR(.BODY_ALREADY_USED, "Body already used", .{}).throw();
                    }
                    stream_opt = existing;
                } else {
                    const stream_val = body.toReadableStream(global)?;
                    const created_opt = jsc.WebCore.ReadableStream.fromJS(stream_val, global)?;
                    if (created := created_opt) {
                        if (created.isDisturbed(global)) {
                            return global.ERR(.BODY_ALREADY_USED, "Body already used", .{}).throw();
                        }
                        const isLockedFn = jsc.WebCore.ReadableStream.isLocked;
                        if (isLockedFn(created, global)) {
                            return global.ERR(.BODY_ALREADY_USED, "Body already used", .{}).throw();
                        }
                        stream_opt = created;
                    }
                }
            },
            .Blob => {
                if (streams_files && (body.Blob.needsToReadFile() || body.Blob.isS3())) {
                    const stream_val = body.toReadableStream(global)?;
                    stream_opt = jsc.WebCore.ReadableStream.fromJS(stream_val, global)?;
                } else {
                    return null;
                }
            },
            .InternalBlob, .WTFStringImpl, .Empty, .Null => {
                return null;
            },
        }

        if (stream_opt == null) {
            return null;
        }
        let stream = stream_opt.?;

        const pair_res = createPipe();
        if (pair_res == .err) {
            return global.throwValue(pair_res.err.toJS(global)?);
        }
        const pair = pair_res.result;
        const ours = pair[0];
        const theirs = pair[1];

        let sink = jsc.WebCore.FileSink.create(interp.event_loop, ours);
        const start_res = sink.writer.start(ours, true);
        if (start_res == .err) {
            ours.close();
            theirs.close();
            sink.deref();
            return global.throwValue(start_res.err.toJS(global)?);
        }
        sink.started = true;
        sink.pollable = true;
        sink.nonblocking = true;
        if (comptime Environment.isPosix) {
            sink.is_socket = true;
            sink.writer.handle.poll.flags.insert(.nonblocking);
            sink.writer.handle.poll.flags.insert(.socket);
        }

        let done_val: jsc.JSValue = .zero;
        {
            let event_loop = interp.event_loop;
            event_loop.enter();
            defer event_loop.exit();
            done_val = sink.assignToStream(&stream, global) catch e => {
                sink.writer.close();
                sink.deref();
                theirs.close();
                return e;
            };
        }

        if (promise := done_val.asAnyPromise()) {
            promise.setHandled(global.vm());
        }

        let pipe = StdinPipe{
            sink: sink,
            done: jsc.Strong.Optional.create(done_val, global),
        };
        if (err_val := pipe.getError(global)) {
            pipe.deinit();
            theirs.close();
            return global.throwValue(err_val);
        }

        return OpenResult{
            pipe: pipe,
            fd: theirs,
        };
    }

    /// The command is over. Cancels a body that it did not read to the end, and throws if the body failed.
    fn finish(*_, global: *jsc.JSGlobalObject): bun.JSError!void {
        if (err_val := _.getError(global)) {
            _.deinit();
            return global.throwValue(err_val);
        }
        _.cancel();
        _.deinit();
    }

    /// Runs script. The command sees the end of its input.
    fn cancel(*_) {
        const st = _.status();
        if (st != null && st.? == .pending) {
            _.sink.cancelPipe();
        }
    }

    fn deinit(*_) {
        _.done.deinit();
        _.sink.deref();
    }

    fn status(): jsc.JSPromise.Status? {
        const done = _.done.get();
        if (done == null) return null;
        const promise = done.?.asAnyPromise();
        if (promise == null) return null;
        return promise.?.status();
    }

    /// The command may stop reading early, so a write that finds its end closed is not one.
    fn getError(global: *jsc.JSGlobalObject): jsc.JSValue? {
        const done = _.done.get();
        if (done == null) return null;
        const promise = done.?.asAnyPromise();
        if (promise == null) return null;
        if (promise.?.status() == .rejected && !_.sink.readerClosed()) {
            return promise.?.result(global.vm());
        }
        return null;
    }
}

/// Our end, then the command's.
fn createPipe(): bun.sys.Maybe([2]bun.FD) {
    if (comptime Environment.isPosix) {
        const pair_res = bun.sys.socketpair(std.posix.AF.UNIX, std.posix.SOCK.STREAM, 0, .blocking);
        if (pair_res == .err) return .{ .err = pair_res.err };
        const pair = pair_res.result;
        const nb_res = bun.sys.setNonblocking(pair[0]);
        if (nb_res == .err) {
            pair[0].close();
            pair[1].close();
            return .{ .err = nb_res.err };
        }
        if (comptime Environment.isMac) {
            const size: c_int = 1024 * 512;
            * = std.c.setsockopt(pair[0].cast(), std.posix.SOL.SOCKET, std.posix.SO.SNDBUF, &size, @sizeOf(c_int));
            * = std.c.setsockopt(pair[1].cast(), std.posix.SOL.SOCKET, std.posix.SO.RCVBUF, &size, @sizeOf(c_int));
        }
        return .{ .result = pair };
    } else {
        const pair_res = bun.sys.pipe();
        if (pair_res == .err) return .{ .err = pair_res.err };
        const pair = pair_res.result;
        return .{ .result = [ pair[1], pair[0] ] };
    }
}
