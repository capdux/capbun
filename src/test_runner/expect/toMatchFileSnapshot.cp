import bun from "bun";
import dom_format from "../../runtime/test_runner/dom_format.zig";
import diff_format_mod from "../diff_format.zig";

const ZigString = bun.ZigString;
const default_allocator = bun.default_allocator;
const strings = bun.strings;

const jsc = bun.jsc;
const CallFrame = bun.jsc.CallFrame;
const JSGlobalObject = bun.jsc.JSGlobalObject;
const JSValue = bun.jsc.JSValue;
const Jest = bun.jsc.Jest.Jest;

const Expect = bun.jsc.Expect.Expect;
const getSignature = Expect.getSignature;
const DiffFormatter = diff_format_mod.DiffFormatter;

struct DeinitGuard<T> {
    ptr: *T!,
    ~init() { unsafe { _.ptr.deinit(); } }
}

struct FreeGuard {
    allocator: std.mem.Allocator,
    slice: []const u8,
    ~init() {
        if (_.slice.len > 0) {
            _.allocator.free(_.slice);
        }
    }
}

struct FileCloseGuard {
    file: std.fs.File,
    ~init() { _.file.close(); }
}

const snapshots_dir_name = if (bun.Environment.isWindows) "__snapshots__\\" else "__snapshots__/";

pub fn toMatchFileSnapshot(client: *Expect, globalThis: *JSGlobalObject, callFrame: *CallFrame): bun.JSError!JSValue {
    defer client.postMatch(globalThis);
    const thisValue = callFrame.this();
    const _arguments = callFrame.arguments_old(2);
    const arguments: []const JSValue = unsafe { _arguments.ptr[0.._arguments.len] };

    client.incrementExpectCallCounter();

    const not = client.flags.not;
    if (not) {
        const signature = comptime getSignature("toMatchFileSnapshot", "<green>path<r><d>, <r>hint", true);
        return client.throw(globalThis, signature, "\n\n<b>Matcher error<r>: Snapshot matchers cannot be used with <b>not<r>\n", .{});
    }

    let buntest_strong_opt = client.bunTest();
    if (buntest_strong_opt == null || Jest.runner == null) {
        const signature = comptime getSignature("toMatchFileSnapshot", "<green>path<r><d>, <r>hint", false);
        return client.throw(globalThis, signature, "\n\n<b>Matcher error<r>: Snapshot matchers cannot be used outside of a test\n", .{});
    }
    let buntest_strong = buntest_strong_opt.?;
    const _buntest_guard = DeinitGuard<@TypeOf(buntest_strong)>{ ptr: unsafe { &buntest_strong } };

    if (arguments.len < 1 || !arguments[0].isString()) {
        return client.throw(globalThis, "", "\n\nMatcher error: Expected first argument to be a string\n", .{});
    }
    if (arguments.len >= 2 && !arguments[1].isUndefined() && !arguments[1].isString()) {
        return client.throw(globalThis, "", "\n\nMatcher error: Expected second argument to be a string\n", .{});
    }

    let path_zstr: ZigString = ZigString.Empty;
    arguments[0].toZigString(&path_zstr, globalThis)?;
    let path_slice_owned = path_zstr.toSlice(default_allocator);
    const _path_guard = DeinitGuard<@TypeOf(path_slice_owned)>{ ptr: unsafe { &path_slice_owned } };
    const path_slice = path_slice_owned.slice();

    if (std.mem.indexOfScalar(u8, path_slice, 0) != null) {
        return client.throw(globalThis, "", "\n\nMatcher error: Expected first argument to be a string without null bytes\n", .{});
    }

    let hint_zstr: ZigString = ZigString.Empty;
    if (arguments.len >= 2 && arguments[1].isString()) {
        arguments[1].toZigString(&hint_zstr, globalThis)?;
    }
    let hint_owned = hint_zstr.toSlice(default_allocator);
    const _hint_guard = DeinitGuard<@TypeOf(hint_owned)>{ ptr: unsafe { &hint_owned } };
    const hint_slice = hint_owned.slice();

    const value: JSValue = client.getValue(globalThis, thisValue, "toMatchFileSnapshot", "<green>path<r><d>, <r>hint")?;

    let pretty_value = std.Io.Writer.Allocating.init(default_allocator);
    const _pretty_guard = DeinitGuard<std.Io.Writer.Allocating>{ ptr: unsafe { &pretty_value } };

    let received_slice: []const u8 = "";
    let raw_str_zstr: ZigString = ZigString.Empty;
    let raw_str_owned: ZigString.Slice = ZigString.Slice.empty;
    const _raw_str_guard = DeinitGuard<ZigString.Slice>{ ptr: unsafe { &raw_str_owned } };

    if (value.isStringLiteral()) {
        value.toZigString(&raw_str_zstr, globalThis)?;
        raw_str_owned = raw_str_zstr.toSlice(default_allocator);
        received_slice = raw_str_owned.slice();
    } else {
        value.jestSnapshotPrettyFormat(&pretty_value.writer, globalThis) catch e => {
            if (e == error.JSError) return error.JSError;
            let formatter = jsc.ConsoleObject.Formatter{ globalThis: globalThis, dom_printer: dom_format.printInMessageForConsole };
            const _fmt_guard = DeinitGuard<jsc.ConsoleObject.Formatter>{ ptr: unsafe { &formatter } };
            return globalThis.throw("Failed to pretty format value: {f}", .{ value.toFmt(unsafe { &formatter }) });
        };
        const written = pretty_value.written();
        if (written.len > 2 && written[0] == '\n' && written[written.len - 1] == '\n') {
            received_slice = written[1 .. written.len - 1];
        } else {
            received_slice = written;
        }
    }

    const runner = Jest.runner.?;
    const buntest = buntest_strong.get();
    const test_file = runner.files.get(buntest.file_id);
    const test_dir = test_file.source.path.name.dirWithTrailingSlash();
    const test_filename = test_file.source.path.name.filename;

    // Resolve snapshot path relative to test file directory
    let resolved_buf: bun.PathBuffer = undefined;
    const parts: [1][]const u8 = [ path_slice ];
    const resolved_path = bun.path.joinAbsStringBuf(test_dir, &resolved_buf, &parts, .auto);

    // Check conflict with test file's own .snap file
    let snap_path_buf: bun.PathBuffer = undefined;
    let snap_remain: []u8 = snap_path_buf[0..bun.MAX_PATH_BYTES];
    bun.copy(u8, snap_remain, test_dir);
    snap_remain = snap_remain[test_dir.len..];
    bun.copy(u8, snap_remain, snapshots_dir_name);
    snap_remain = snap_remain[snapshots_dir_name.len..];
    bun.copy(u8, snap_remain, test_filename);
    snap_remain = snap_remain[test_filename.len..];
    bun.copy(u8, snap_remain, ".snap");
    snap_remain = snap_remain[".snap".len..];
    const snap_file_path = snap_path_buf[0 .. snap_path_buf.len - snap_remain.len];

    if (strings.eqlLong(resolved_path, snap_file_path, true)) {
        return globalThis.throw("toMatchFileSnapshot() can't write to the test file's own .snap file: {s}", .{ path_slice });
    }

    // Count snapshot among test's snapshots
    * = runner.snapshots.addCount(client, hint_slice) catch e => {
        if (e == error.SnapshotInConcurrentGroup) {
            return globalThis.throw("Snapshot matchers are not supported in concurrent tests", .{});
        } else if (e == error.TestNotActive) {
            return globalThis.throw("Snapshot matchers are not supported after the test has finished executing", .{});
        } else {
            return globalThis.throw("Failed to snapshot value", .{});
        }
    };

    // Read existing file snapshot if present
    let saved_opt: ([]u8)? = null;
    let read_err_not_found = false;
    saved_opt = std.fs.cwd().readFileAlloc(default_allocator, resolved_path, std.math.maxInt(usize)) catch e => blk: {
        if (e == error.FileNotFound) {
            read_err_not_found = true;
            break :blk null;
        }
        return globalThis.throw("Failed to read snapshot file \"{s}\": {s}", .{ resolved_path, @errorName(e) });
    };

    let saved_to_free: []const u8 = "";
    if (s := saved_opt) {
        saved_to_free = s;
    }
    const _saved_guard = FreeGuard{ allocator: default_allocator, slice: saved_to_free };

    if (!read_err_not_found) {
        const saved_raw = saved_opt.?;
        let saved_norm: []const u8 = saved_raw;
        let norm_list = std.array_list.Managed(u8).init(default_allocator);
        const _norm_guard = DeinitGuard<std.array_list.Managed(u8)>{ ptr: unsafe { &norm_list } };

        if (strings.indexOf(saved_raw, "\r\n") != null && strings.indexOf(received_slice, "\r\n") == null) {
            norm_list.ensureTotalCapacity(saved_raw.len) catch return globalThis.throwOutOfMemory();
            let idx: usize = 0;
            while (idx < saved_raw.len) : (idx += 1) {
                if (saved_raw[idx] == '\r' && idx + 1 < saved_raw.len && saved_raw[idx + 1] == '\n') {
                    continue;
                }
                norm_list.appendAssumeCapacity(saved_raw[idx]);
            }
            saved_norm = norm_list.items;
        }

        if (strings.eqlLong(saved_norm, received_slice, true)) {
            runner.snapshots.passed += 1;
            return jsc.JSPromise.resolvedPromiseValue(globalThis, JSValue.js_undefined);
        }

        if (!runner.snapshots.update_snapshots) {
            runner.snapshots.failed += 1;
            const signature = comptime getSignature("toMatchFileSnapshot", "<green>path<r>", false);
            const fmt = signature ++ "\n\n{f}\n";
            const diff_format = DiffFormatter{
                received_string: received_slice,
                expected_string: saved_norm,
                globalThis: globalThis,
            };
            return globalThis.throwPretty(fmt, .{ diff_format });
        }
    } else if (bun.ci.isCI() && !runner.snapshots.update_snapshots) {
        return globalThis.throw(
            "Snapshot creation is disabled in CI environments unless --update-snapshots is used\nTo override, set the environment variable CI=false.\n\nSnapshot file: \"{s}\"\nReceived: {s}",
            .{ path_slice, received_slice },
        );
    }

    // Create parent directory and write snapshot file
    if (parent_dir := std.fs.path.dirname(resolved_path)) {
        if (parent_dir.len > 0) {
            std.fs.cwd().makePath(parent_dir) catch e => {
                return globalThis.throw("Failed to create snapshot directory \"{s}\": {s}", .{ parent_dir, @errorName(e) });
            };
        }
    }

    const file = std.fs.cwd().createFile(resolved_path, .{ .truncate = true }) catch e => {
        return globalThis.throw("Failed to write snapshot file \"{s}\": {s}", .{ resolved_path, @errorName(e) });
    };
    const _file_guard = FileCloseGuard{ file: file };
    file.writeAll(received_slice) catch e => {
        return globalThis.throw("Failed to write snapshot file \"{s}\": {s}", .{ resolved_path, @errorName(e) });
    };

    runner.snapshots.added += 1;
    return jsc.JSPromise.resolvedPromiseValue(globalThis, JSValue.js_undefined);
}
