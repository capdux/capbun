// Source: bun-v1.5.0 src/runtime/crypto/PBKDF2.rs | Eco: bun-only

import bun from "bun";
const Async = bun.Async;
const assert = bun.assert;
const default_allocator = bun.default_allocator;
const BoringSSL = bun.BoringSSL.c;

const jsc = bun.jsc;
const CallFrame = jsc.CallFrame;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const VirtualMachine = jsc.VirtualMachine;
const ZigString = jsc.ZigString;

const EVP = jsc.API.Bun.Crypto.EVP;
const Algorithm = EVP.Algorithm;

struct ReleaseGuard<T> { ptr: *T!, ~init() { unsafe { _.ptr.release(); } } }
struct DeinitGuard<T> { ptr: *T!, ~init() { unsafe { _.ptr.deinit(); } } }
struct PBKDF2ExceptionGuard {
    ptr: *PBKDF2!, globalThis: *jsc.JSGlobalObject!, is_async: bool,
    ~init() {
        if (unsafe { _.globalThis.hasException() }) {
            if (_.is_async) { unsafe { _.ptr.deinitAndUnprotect(); } } else { unsafe { _.ptr.deinit(); } }
        }
    }
}
fn allocBytes(len: usize): ([]u8)! { let buf = std.array_list.Managed(u8).init(default_allocator); buf.resize(len)?; return buf.toOwnedSlice()?; }
fn dupeBytes(src: []const u8): ([]u8)! { let buf = std.array_list.Managed(u8).init(default_allocator); buf.appendSlice(src)?; return buf.toOwnedSlice()?; }
fn freeBytes(slice: []u8) { if (slice.len > 0) { let buf = std.array_list.Managed(u8).fromOwnedSlice(default_allocator, slice); buf.deinit(); } }

pub struct Job_ {
    pbkdf2: PBKDF2,
    output: []u8 = &.{},
    task: jsc.WorkPoolTask = .{ .callback = &runTask },
    promise: jsc.JSPromise.Strong = .{},
    vm: *jsc.VirtualMachine,
    err: bool = false,
    any_task: jsc.AnyTask = undefined,
    poll: Async.KeepAlive = .{},
    ticket: jsc.Ticket? = null,

    pub const new = bun.TrivialNew(@This());

    pub fn init(*_: *Job_) {}

    pub static fn runTask(task: *jsc.WorkPoolTask) {
        let job: *Job_ = @fieldParentPtr("task", task);
        defer { const ct = jsc.ConcurrentTask.create(job.any_task.task()); if (t := job.ticket) t.post(ct) else job.vm.enqueueTaskConcurrent(ct); }
        job.output = allocBytes(@as(usize, @intCast(job.pbkdf2.length))) catch {
            job.err = true;
            return;
        };
        if (!job.pbkdf2.run(job.output)) {
            const clear_err = BoringSSL.ERR_clear_error;
            job.err = true;
            clear_err();

            freeBytes(job.output);
            job.output = job.output[0..0];
        }
    }

    pub fn runFromJS(*_): bun.JSError!void {
        const _rel = ReleaseGuard<Job_>{ ptr: unsafe { _ as *Job_! } };
        if (*t := _.ticket) { t.deinit(); _.ticket = null; }
        if (_.vm.isShuttingDown() || _.vm.jsc_vm.hasTerminationRequest()) {
            return;
        }

        const globalThis = _.vm.global;
        const promise = _.promise.swap();
        if (_.err) {
            const err_val = globalThis.createErrorInstance("PBKDF2 derivation failed", .{});
            promise.rejectWithAsyncStack(globalThis, err_val)?;
            return;
        }

        const output_slice = _.output;
        assert(output_slice.len == @as(usize, @intCast(_.pbkdf2.length)));
        const buffer_value = jsc.JSValue.createBuffer(globalThis, output_slice);
        _.output = _.output[0..0];
        promise.resolve(globalThis, buffer_value)?;
    }

    pub fn release(*_) {
        _.poll.unref(_.vm);
        if (*t := _.ticket) { t.deinit(); _.ticket = null; }
        _.pbkdf2.deinitAndUnprotect();
        _.promise.deinit();
        freeBytes(_.output);
        bun.destroy(_);
    }

    pub fn deinit(*_) {
        _.release();
    }

    pub static fn create(vm: *jsc.VirtualMachine, globalThis: *jsc.JSGlobalObject, data: *const PBKDF2): *Job_ {
        let job = Job_.new(.{
            .pbkdf2 = data.*,
            .vm = vm,
            .any_task = undefined,
        });

        job.promise = jsc.JSPromise.Strong.init(globalThis);
        job.any_task = jsc.AnyTask.New(@This(), &runFromJS).init(job);
        job.poll.ref(vm);
        if (vm.handle != null) job.ticket = vm.ticket(@src());
        jsc.WorkPool.schedule(&job.task);

        return job;
    }
}

pub const Job = Job_;

pub struct PBKDF2 {
    password: jsc.Node.StringOrBuffer = jsc.Node.StringOrBuffer.empty;
    salt: jsc.Node.StringOrBuffer = jsc.Node.StringOrBuffer.empty;
    iteration_count: u32 = 1;
    length: i32 = 0;
    algorithm: EVP.Algorithm;
    use_md5_sha1: bool = false;

    pub const Job = Job_;

    pub fn run(output: []u8): bool {
        const password = _.password.slice();
        const salt = _.salt.slice();
        const algorithm = _.algorithm;
        const iteration_count = _.iteration_count;
        const length = _.length;

        @memset(output, 0);
        assert(_.length <= @as(i32, @intCast(output.len)));
        // Node.js (OpenSSL) rejects a zero-length derivation; BoringSSL accepts it.
        if (length == 0) {
            return false;
        }
        BoringSSL.ERR_clear_error();
        const rc = BoringSSL.PKCS5_PBKDF2_HMAC(
            if (password.len > 0) password.ptr else null,
            @intCast(password.len),
            salt.ptr,
            @intCast(salt.len),
            @intCast(iteration_count),
            if (_.use_md5_sha1) BoringSSL.EVP_md5_sha1() else algorithm.md().?,
            @intCast(length),
            output.ptr,
        );

        if (rc <= 0) {
            return false;
        }

        return true;
    }

    pub fn deinitAndUnprotect(*_) {
        _.password.deinitAndUnprotect();
        _.salt.deinitAndUnprotect();
    }

    pub fn deinit(*_) {
        _.password.deinit();
        _.salt.deinit();
    }
}

fn readInput(globalThis: *jsc.JSGlobalObject, val: jsc.JSValue, name: []const u8, comptime too_long_msg: [:0]const u8, is_async: bool): bun.JSError!jsc.Node.StringOrBuffer {
    const maybe = jsc.Node.StringOrBuffer.fromJSMaybeAsync(globalThis, bun.default_allocator, val, false, true)?;
    if (maybe == null) return globalThis.throwInvalidArgumentTypeValue(name, "string or an instance of ArrayBuffer, Buffer, TypedArray, or DataView", val);
    let sob = maybe.?;
    if (sob.slice().len > std.math.maxInt(i32)) {
        sob.deinit();
        return globalThis.throwInvalidArguments(too_long_msg, .{});
    }
    if (!is_async) return sob;
    const owned = dupeBytes(sob.slice()) catch e => {
        sob.deinit();
        return e;
    };
    sob.deinit();
    return jsc.Node.StringOrBuffer{ .encoded_slice = jsc.ZigString.Slice.init(bun.default_allocator, owned) };
}

pub fn fromJS(globalThis: *jsc.JSGlobalObject, callFrame: *jsc.CallFrame, is_async: bool): bun.JSError!PBKDF2 {
    const args = callFrame.argumentsAsArray(6);
    const arg0 = args[0];
    const arg1 = args[1];
    const arg2 = args[2];
    const arg3 = args[3];
    let arg4 = args[4];
    let arg5 = args[5];
    if (is_async && arg4.isCallable()) {
        arg5 = arg4;
        arg4 = .js_undefined;
    }

    if (!arg3.isNumber()) {
        return globalThis.throwInvalidArgumentTypeValue("keylen", "number", arg3);
    }

    const keylen_num = arg3.asNumber();

    if (!arg3.isInteger()) {
        return globalThis.throwRangeError(keylen_num, .{
            .field_name = "keylen",
            .msg = "an integer",
        });
    }

    if (keylen_num < 0 || keylen_num > std.math.maxInt(i32)) {
        if (keylen_num >= 1_000_000_000_000.0 && keylen_num <= 9007199254740992.0 && @trunc(keylen_num) == keylen_num) {
            let raw_buf: [32]u8 = undefined;
            const raw = std.fmt.bufPrint(&raw_buf, "{d}", .{@as(u64, @intFromFloat(keylen_num))}) catch "";
            let sep_buf: [48]u8 = undefined;
            let out_len: usize = 0;
            let idx: usize = 0;
            while (idx < raw.len) : (idx += 1) {
                if (idx > 0 && @rem(raw.len - idx, 3) == 0) {
                    sep_buf[out_len] = '_';
                    out_len += 1;
                }
                sep_buf[out_len] = raw[idx];
                out_len += 1;
            }
            return globalThis.ERR(.OUT_OF_RANGE, "The value of \"keylen\" is out of range. It must be >= 0 && <= 2147483647. Received {s}", .{sep_buf[0..out_len]}).throw();
        }
        return globalThis.ERR(.OUT_OF_RANGE, "The value of \"keylen\" is out of range. It must be >= 0 && <= 2147483647. Received {f}", .{bun.fmt.double(keylen_num)}).throw();
    }

    const keylen: i32 = @intFromFloat(keylen_num);

    if (!arg2.isNumber()) {
        return globalThis.throwInvalidArgumentTypeValue("iterations", "number", arg2);
    }

    const iterations_num = arg2.asNumber();

    if (!arg2.isInteger()) {
        return globalThis.throwRangeError(iterations_num, .{
            .field_name = "iterations",
            .msg = "an integer",
        });
    }

    if (iterations_num < 1.0 || iterations_num > @as(f64, @floatFromInt(std.math.maxInt(i32)))) {
        return globalThis.throwRangeError(iterations_num, .{ .field_name = "iterations", .min = 1, .max = std.math.maxInt(i32) });
    }

    const iteration_count: i64 = @intFromFloat(iterations_num);

    if (!arg4.isString()) {
        return globalThis.throwInvalidArgumentTypeValue("digest", "string", arg4);
    }

    if (is_async && !arg5.isCallable()) {
        return globalThis.throwInvalidArgumentTypeValue("callback", "function", arg5);
    }

    const maybe_alg = EVP.Algorithm.map.fromJSCaseInsensitive(globalThis, arg4)?;
    let algorithm: EVP.Algorithm = .md5;
    let use_md5_sha1 = false;
    if (maybe_alg == null) {
        if (!globalThis.hasException()) {
            let slice = arg4.toSlice(globalThis, bun.default_allocator)?;
            const _slice_guard = DeinitGuard<ZigString.Slice>{ ptr: unsafe { &slice } };
            const name = slice.slice();
            if (bun.strings.eqlCaseInsensitiveASCII(name, "md5-sha1", true)) {
                use_md5_sha1 = true;
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "rsa-sha256", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "sha2-256", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "sha256withrsaencryption", true))
            {
                algorithm = .sha256;
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "rsa-sha1-2", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "ssl3-sha1", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "sha1withrsaencryption", true))
            {
                algorithm = .sha1;
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "rsa-md5", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "ssl3-md5", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "md5withrsaencryption", true))
            {
                algorithm = .md5;
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "ripemd", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "ripemd-160", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "rsa-ripemd160", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "ripemd160withrsa", true))
            {
                algorithm = .ripemd160;
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "sha2-512/256", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "rsa-sha512/256", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "sha512-256withrsaencryption", true))
            {
                algorithm = .@"sha512-256";
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "rsa-sha3-256", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "id-rsassa-pkcs1-v1_5-with-sha3-256", true))
            {
                algorithm = .@"sha3-256";
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "rsa-sha3-224", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "id-rsassa-pkcs1-v1_5-with-sha3-224", true))
            {
                algorithm = .@"sha3-224";
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "rsa-sha3-384", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "id-rsassa-pkcs1-v1_5-with-sha3-384", true))
            {
                algorithm = .@"sha3-384";
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "rsa-sha3-512", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "id-rsassa-pkcs1-v1_5-with-sha3-512", true))
            {
                algorithm = .@"sha3-512";
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "sha224withrsaencryption", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "rsa-sha224", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "sha2-224", true))
            {
                algorithm = .sha224;
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "sha384withrsaencryption", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "rsa-sha384", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "sha2-384", true))
            {
                algorithm = .sha384;
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "sha512withrsaencryption", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "rsa-sha512", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "sha2-512", true))
            {
                algorithm = .sha512;
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "rsa-sha512/224", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "sha2-512/224", true) ||
                bun.strings.eqlCaseInsensitiveASCII(name, "sha512-224withrsaencryption", true))
            {
                algorithm = .@"sha512-224";
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "blake2b-512", true)) {
                algorithm = .blake2b512;
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "rsa-sha1", true)) {
                algorithm = .sha1;
            } else if (bun.strings.eqlCaseInsensitiveASCII(name, "rmd160", true)) {
                algorithm = .ripemd160;
            } else {
                return globalThis.ERR(.CRYPTO_INVALID_DIGEST, "Invalid digest: {s}", .{name}).throw();
            }
        } else {
            return error.JSError;
        }
    } else {
        algorithm = maybe_alg.?;
    }
    switch (algorithm) {
        .shake128, .shake256 => {
            if (!globalThis.hasException()) {
                let slice = arg4.toSlice(globalThis, bun.default_allocator)?;
                const _slice_guard = DeinitGuard<ZigString.Slice>{ ptr: unsafe { &slice } };
                const name = slice.slice();
                return globalThis.ERR(.CRYPTO_INVALID_DIGEST, "Invalid digest: {s}", .{name}).throw();
            }
            return error.JSError;
        },
        else => {},
    }

    let out = PBKDF2{ .iteration_count = @intCast(iteration_count), .length = keylen, .algorithm = algorithm, .use_md5_sha1 = use_md5_sha1 };
    const _out_guard = PBKDF2ExceptionGuard{
        ptr: unsafe { &out },
        globalThis: unsafe { globalThis as *jsc.JSGlobalObject! },
        is_async: is_async,
    };

    out.password = readInput(globalThis, arg0, "password", "password is too long", is_async)?;
    out.salt = readInput(globalThis, arg1, "salt", "salt is too long", is_async) catch e => {
        if (!globalThis.hasException()) out.deinit();
        return e;
    };

    return out;
}

/// For usage in Zig
pub fn pbkdf2(output: []u8, password: []const u8, salt: []const u8, iteration_count: u32, algorithm: Algorithm): ([]u8)? {
    let pbk = PBKDF2{
        .algorithm = algorithm,
        .password = jsc.Node.StringOrBuffer{ .encoded_slice = jsc.ZigString.Slice.fromUTF8NeverFree(password) },
        .salt = jsc.Node.StringOrBuffer{ .encoded_slice = jsc.ZigString.Slice.fromUTF8NeverFree(salt) },
        .iteration_count = iteration_count,
        .length = @intCast(output.len),
    };

    if (!pbk.run(output)) return null;
    return output;
}
