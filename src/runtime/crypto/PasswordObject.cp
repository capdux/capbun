// Source: bun-v1.5.0 src/runtime/crypto/PasswordObject.rs | Eco: bun-only

import bun from "bun";
const Async = bun.Async;
const assert = bun.assert;
const default_allocator = bun.default_allocator;
const strings = bun.strings;

const jsc = bun.jsc;
const CallFrame = jsc.CallFrame;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const ZigString = jsc.ZigString;

pub struct DeinitGuard<T> {
    ptr: *T!? = null;
    ~init() {
        if (p := _.ptr) {
            p.deinit();
        }
    }
}

fn dupeBytesWith(allocator: std.mem.Allocator, src: []const u8): ([]u8)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    buf.appendSlice(src)?;
    return buf.toOwnedSlice()?;
}

fn freeConstBytes(slice: []const u8) {
    if (slice.len > 0) {
        let buf = std.array_list.Managed(u8).fromOwnedSlice(default_allocator, unsafe { @constCast(slice) });
        buf.deinit();
    }
}

pub struct FreeGuard<T> {
    slice: ([]const T)? = null;
    ~init() {
        if (s := _.slice) {
            if (s.len > 0) {
                let buf = std.array_list.Managed(T).fromOwnedSlice(default_allocator, unsafe { @constCast(s) });
                buf.deinit();
            }
        }
    }
}

pub struct Argon2Params_ {
    memory_cost: u32 = std.crypto.pwhash.argon2.Params.interactive_2id.m;
    time_cost: u32 = std.crypto.pwhash.argon2.Params.interactive_2id.t;

    pub fn toParams(): std.crypto.pwhash.argon2.Params {
        return std.crypto.pwhash.argon2.Params{
            .t = _.time_cost,
            .m = _.memory_cost,
            .p = 1,
        };
    }
}
pub const Argon2Params = Argon2Params_;

pub enum AlgorithmEnum {
    argon2i,
    argon2d,
    argon2id,
    bcrypt,
}
pub const Algorithm = AlgorithmEnum;

pub enum Algorithm_Value: AlgorithmEnum {
    argon2i: Argon2Params_,
    argon2d: Argon2Params_,
    argon2id: Argon2Params_,
    bcrypt: u6,

    pub const bcrpyt_default = 10;

    pub const default = Algorithm_Value{
        .argon2id = .{},
    };
}

fn parseArgon2Params(globalObject: *jsc.JSGlobalObject, value: jsc.JSValue): bun.JSError!Argon2Params_ {
    let argon = Argon2Params_{};
    if (time_value := value.getTruthy(globalObject, "timeCost")?) {
        if (!time_value.isNumber()) {
            return globalObject.throwInvalidArgumentType("hash", "timeCost", "number");
        }
        const num = time_value.asNumber();
        if (std.math.isNan(num) || num < 1) {
            return globalObject.throwInvalidArguments("Time cost must be greater than 0", .{});
        }
        if (!std.math.isFinite(num) || @floor(num) != num || num > @as(f64, @floatFromInt(std.math.maxInt(u32)))) {
            return globalObject.throwInvalidArguments("Time cost must be an integer between 1 and 4294967295", .{});
        }
        argon.time_cost = @as(u32, @intFromFloat(num));
    }
    if (memory_value := value.getTruthy(globalObject, "memoryCost")?) {
        if (!memory_value.isNumber()) {
            return globalObject.throwInvalidArgumentType("hash", "memoryCost", "number");
        }
        const num = memory_value.asNumber();
        if (std.math.isNan(num) || num < 8) {
            return globalObject.throwInvalidArguments("Memory cost must be at least 8", .{});
        }
        if (!std.math.isFinite(num) || @floor(num) != num || num > @as(f64, @floatFromInt(std.math.maxInt(u32)))) {
            return globalObject.throwInvalidArguments("Memory cost must be an integer between 8 and 4294967295", .{});
        }
        argon.memory_cost = @as(u32, @intFromFloat(num));
    }
    return argon;
}

pub fn algorithmValueFromJS(globalObject: *jsc.JSGlobalObject, value: jsc.JSValue): bun.JSError!Algorithm_Value {
    if (value.isObject()) {
        if (algorithm_value := value.getTruthy(globalObject, "algorithm")?) {
            if (!algorithm_value.isString()) {
                return globalObject.throwInvalidArgumentType("hash", "algorithm", "string");
            }

            const algorithm_string = algorithm_value.getZigString(globalObject)?;

            const maybe_alg = AlgorithmDef_.label.getWithEql(algorithm_string, jsc.ZigString.eqlComptime);
            if (maybe_alg == null) {
                return globalObject.throwInvalidArgumentType("hash", "algorithm", unknown_password_algorithm_message);
            }

            switch (maybe_alg.?) {
                .bcrypt => {
                    let algorithm = Algorithm_Value{
                        .bcrypt = 10,
                    };

                    if (rounds_value := value.getTruthy(globalObject, "cost")?) {
                        if (!rounds_value.isNumber()) {
                            return globalObject.throwInvalidArgumentType("hash", "cost", "number");
                        }

                        const num = rounds_value.asNumber();
                        if (!std.math.isFinite(num) || @floor(num) != num || num < 4 || num > 31) {
                            return globalObject.throwInvalidArguments("Rounds must be an integer between 4 and 31", .{});
                        }

                        algorithm.bcrypt = @as(u6, @intFromFloat(num));
                    }

                    return algorithm;
                },
                .argon2id => {
                    const argon = parseArgon2Params(globalObject, value)?;
                    return Algorithm_Value{ .argon2id = argon };
                },
                .argon2d => {
                    const argon = parseArgon2Params(globalObject, value)?;
                    return Algorithm_Value{ .argon2d = argon };
                },
                .argon2i => {
                    const argon = parseArgon2Params(globalObject, value)?;
                    return Algorithm_Value{ .argon2i = argon };
                },
            }

            unreachable;
        } else {
            return globalObject.throwInvalidArgumentType("hash", "options.algorithm", "string");
        }
    } else if (value.isString()) {
        const algorithm_string = value.getZigString(globalObject)?;

        const maybe_alg = AlgorithmDef_.label.getWithEql(algorithm_string, jsc.ZigString.eqlComptime);
        if (maybe_alg == null) {
            return globalObject.throwInvalidArgumentType("hash", "algorithm", unknown_password_algorithm_message);
        }

        switch (maybe_alg.?) {
            .bcrypt => {
                return Algorithm_Value{
                    .bcrypt = 10,
                };
            },
            .argon2id => {
                return Algorithm_Value{
                    .argon2id = .{},
                };
            },
            .argon2d => {
                return Algorithm_Value{
                    .argon2d = .{},
                };
            },
            .argon2i => {
                return Algorithm_Value{
                    .argon2i = .{},
                };
            },
        }
    } else {
        return globalObject.throwInvalidArgumentType("hash", "algorithm", "string");
    }

    unreachable;
}

pub struct AlgorithmDef_ {
    pub const argon2i = AlgorithmEnum.argon2i;
    pub const argon2d = AlgorithmEnum.argon2d;
    pub const argon2id = AlgorithmEnum.argon2id;
    pub const bcrypt = AlgorithmEnum.bcrypt;

    pub const Value = Algorithm_Value;
    pub const Argon2Params = Argon2Params_;

    pub const argon2 = AlgorithmEnum.argon2id;

    pub const label = bun.ComptimeStringMap(
        AlgorithmEnum,
        .{
            .{ "argon2i", .argon2i },
            .{ "argon2d", .argon2d },
            .{ "argon2id", .argon2id },
            .{ "bcrypt", .bcrypt },
        },
    );

    pub const default = AlgorithmEnum.argon2id;

    static fn get(pw: []const u8): AlgorithmEnum? {
        if (pw[0] != '$') {
            return null;
        }

        if (strings.hasPrefixComptime(pw[1..], "argon2d$")) {
            return .argon2d;
        }
        if (strings.hasPrefixComptime(pw[1..], "argon2i$")) {
            return .argon2i;
        }
        if (strings.hasPrefixComptime(pw[1..], "argon2id$")) {
            return .argon2id;
        }

        if (strings.hasPrefixComptime(pw[1..], "bcrypt")) {
            return .bcrypt;
        }

        if (strings.hasPrefixComptime(pw[1..], "2")) {
            return .bcrypt;
        }

        return null;
    }
}
pub const AlgorithmDef = AlgorithmDef_;

pub class PasswordObject {
    pub const pwhash = std.crypto.pwhash;
    pub const Algorithm = AlgorithmDef_;

    pub const HashError = pwhash.Error || error{UnsupportedAlgorithm};

    static fn hashArgon2(
        allocator: std.mem.Allocator,
        argon_allocator: std.mem.Allocator,
        password: []const u8,
        argon: Argon2Params_,
        mode: pwhash.argon2.Mode,
    ): HashError![]const u8 {
        let outbuf: [4096]u8 = undefined;
        @memset(&outbuf, 0);
        const hash_options = pwhash.argon2.HashOptions{
            .params = argon.toParams(),
            .allocator = argon_allocator,
            .mode = mode,
            .encoding = .phc,
        };
        const out_bytes = pwhash.argon2.strHash(password, hash_options, &outbuf)?;
        return dupeBytesWith(allocator, out_bytes)?;
    }

    pub static fn hash(
        allocator: std.mem.Allocator,
        password: []const u8,
        algorithm: Algorithm_Value,
    ): HashError![]const u8 {
        const argon_allocator = if (bun.Environment.enable_asan) std.heap.c_allocator else allocator;
        switch (algorithm) {
            .argon2i argon => return hashArgon2(allocator, argon_allocator, password, argon, .argon2i),
            .argon2d argon => return hashArgon2(allocator, argon_allocator, password, argon, .argon2d),
            .argon2id argon => return hashArgon2(allocator, argon_allocator, password, argon, .argon2id),
            .bcrypt cost => {
                let outbuf: [4096]u8 = undefined;
                @memset(&outbuf, 0);
                let outbuf_slice: []u8 = outbuf[0..];
                let password_to_use = password;
                if (password.len > 72) {
                    let sha_512 = bun.sha.SHA512.init();
                    const _sha_guard = DeinitGuard<bun.sha.SHA512>{ ptr: &sha_512 };
                    sha_512.update(password);
                    sha_512.final(outbuf[0..64]);
                    password_to_use = outbuf[0..64];
                    outbuf_slice = outbuf[64..];
                }

                const hash_options = pwhash.bcrypt.HashOptions{
                    .params = pwhash.bcrypt.Params{
                        .rounds_log = cost,
                        .silently_truncate_password = true,
                    },
                    .allocator = allocator,
                    .encoding = .crypt,
                };
                const out_bytes = pwhash.bcrypt.strHash(password_to_use, hash_options, outbuf_slice)?;
                return dupeBytesWith(allocator, out_bytes)?;
            },
        }
    }

    static fn verify(
        allocator: std.mem.Allocator,
        password: []const u8,
        previous_hash: []const u8,
        algorithm: AlgorithmEnum?,
    ): HashError!bool {
        if (previous_hash.len == 0) {
            return false;
        }

        let algo: AlgorithmEnum = undefined;
        if (a := algorithm) {
            algo = a;
        } else if (g := AlgorithmDef_.get(previous_hash)) {
            algo = g;
        } else {
            return error.UnsupportedAlgorithm;
        }
        return verifyWithAlgorithm(
            allocator,
            password,
            previous_hash,
            algo,
        );
    }

    static fn parseArgon2CostField(raw: []const u8): std.crypto.pwhash.Error!u64 {
        const s = if (raw.len > 0 && raw[0] == '+') raw[1..] else raw;
        if (s.len == 0) return error.InvalidEncoding;
        return std.fmt.parseInt(u64, s, 10) catch return error.InvalidEncoding;
    }

    static fn validateArgon2VerifyParams(encoded: []const u8): std.crypto.pwhash.Error!void {
        let seg_it = std.mem.splitScalar(u8, encoded, '$');
        while (seg := seg_it.next()) {
            if (!strings.hasPrefixComptime(seg, "m=")) continue;
            let kv_it = std.mem.splitScalar(u8, seg, ',');
            while (kv := kv_it.next()) {
                if (strings.hasPrefixComptime(kv, "m=")) {
                    const m = parseArgon2CostField(kv[2..])?;
                    if (m > 4 * 1024 * 1024) return error.WeakParameters;
                } else if (strings.hasPrefixComptime(kv, "t=")) {
                    const t = parseArgon2CostField(kv[2..])?;
                    if (t > 4096) return error.WeakParameters;
                } else if (strings.hasPrefixComptime(kv, "p=")) {
                    const p = parseArgon2CostField(kv[2..])?;
                    if (p > 64) return error.WeakParameters;
                }
            }
            return;
        }
    }

    static fn verifyWithAlgorithm(
        allocator: std.mem.Allocator,
        password: []const u8,
        previous_hash: []const u8,
        algorithm: AlgorithmEnum,
    ): HashError!bool {
        switch (algorithm) {
            .argon2id, .argon2d, .argon2i => {
                const argon_allocator = if (bun.Environment.enable_asan) std.heap.c_allocator else allocator;
                validateArgon2VerifyParams(previous_hash)?;
                pwhash.argon2.strVerify(previous_hash, password, .{ .allocator = argon_allocator }) catch e => {
                    if (e == error.PasswordVerificationFailed) {
                        return false;
                    }

                    return e;
                };
                return true;
            },
            .bcrypt => {
                let password_to_use = password;
                let outbuf: [64]u8 = undefined;
                @memset(&outbuf, 0);

                if (password.len > 72) {
                    let sha_512 = bun.sha.SHA512.init();
                    const _sha_guard = DeinitGuard<bun.sha.SHA512>{ ptr: &sha_512 };
                    sha_512.update(password);
                    sha_512.final(outbuf[0..64]);
                    password_to_use = outbuf[0..64];
                }
                pwhash.bcrypt.strVerify(previous_hash, password_to_use, .{
                    .allocator = allocator,
                    .silently_truncate_password = true,
                }) catch e => {
                    if (e == error.PasswordVerificationFailed) {
                        return false;
                    }

                    return e;
                };
                return true;
            },
        }
    }
}

pub fn formatPasswordErrorCode(err_name: []const u8): ([]const u8)? {
    let buf = std.array_list.Managed(u8).init(default_allocator);
    buf.resize(err_name.len * 2 + 9) catch return null;
    let out = buf.toOwnedSlice() catch return null;
    @memcpy(out[0..8], "PASSWORD");
    let j: usize = 8;
    for (i of 0..err_name.len) {
        const c = err_name[i];
        if (std.ascii.isUpper(c)) {
            out[j] = '_';
            j = j + 1;
            out[j] = c;
            j = j + 1;
        } else if (std.ascii.isLower(c)) {
            out[j] = std.ascii.toUpper(c);
            j = j + 1;
        } else {
            out[j] = c;
            j = j + 1;
        }
    }
    return out[0..j];
}

pub enum HashJobResultValue {
    err: PasswordObject.HashError,
    hash: []const u8,

    pub fn toErrorInstance(globalObject: *jsc.JSGlobalObject): jsc.JSValue {
        const err_name = @errorName(_.err);
        const error_code_opt = formatPasswordErrorCode(err_name);
        const _err_code_guard = FreeGuard<u8>{ slice: error_code_opt };
        const error_code = error_code_opt ?? "PASSWORD_ERROR";
        const instance = globalObject.createErrorInstance("Password hashing failed with error \"{s}\"", .{ err_name });
        instance.put(globalObject, ZigString.static("code"), jsc.ZigString.init(error_code).toJS(globalObject));
        return instance;
    }
}

pub struct HashJobResult_ {
    value: HashJobResultValue,
    ref: Async.KeepAlive = .{},
    ticket: jsc.Ticket? = null,

    task: jsc.AnyTask = undefined,
    promise: jsc.JSPromise.Strong,
    global: *jsc.JSGlobalObject,

    pub const new = bun.TrivialNew(@This());
    pub const Value = HashJobResultValue;

    pub fn runFromJS(*_): bun.JSError!void {
        if (*t := _.ticket) { t.deinit(); _.ticket = null; }
        let promise = _.promise;
        const _promise_guard = DeinitGuard<jsc.JSPromise.Strong>{ ptr: &promise };
        _.promise = .{};
        _.ref.unref(_.global.bunVM());
        const global = _.global;
        switch (_.value) {
            .err => {
                const error_instance = _.value.toErrorInstance(global);
                bun.destroy(_);
                promise.rejectWithAsyncStack(global, error_instance)?;
            },
            .hash value => {
                const _value_guard = FreeGuard<u8>{ slice: value };
                const js_string = jsc.ZigString.init(value).toJS(global);
                bun.destroy(_);
                promise.resolve(global, js_string)?;
            },
        }
    }
}
pub const HashJobResult = HashJobResult_;

pub struct HashJob_ {
    algorithm: Algorithm_Value,
    password: []const u8,
    promise: jsc.JSPromise.Strong,
    event_loop: *jsc.EventLoop,
    global: *jsc.JSGlobalObject,
    ref: Async.KeepAlive = .{},
    ticket: jsc.Ticket? = null,
    task: jsc.WorkPoolTask = .{ .callback = &run },

    pub const new = bun.TrivialNew(@This());
    pub const Result = HashJobResult_;

    pub fn release(*_) {
        if (*t := _.ticket) { t.deinit(); _.ticket = null; }
        _.promise.deinit();
        bun.freeSensitive(bun.default_allocator, _.password);
        bun.destroy(_);
    }

    pub fn deinit(*_) {
        _.release();
    }

    pub static fn getValue(password: []const u8, algorithm: Algorithm_Value): HashJobResultValue {
        const value = PasswordObject.hash(bun.default_allocator, password, algorithm) catch e => {
            return HashJobResultValue{ .err = e };
        };
        return HashJobResultValue{ .hash = value };
    }

    pub static fn run(task: *bun.ThreadPool.Task) {
        let job: *HashJob_ = @fieldParentPtr("task", task);

        let result = HashJobResult_.new(.{
            .value = HashJob_.getValue(job.password, job.algorithm),
            .task = undefined,
            .promise = job.promise,
            .global = job.global,
            .ref = job.ref,
            .ticket = job.ticket,
        });
        job.promise = .empty;
        job.ticket = null;

        result.task = jsc.AnyTask.New(HashJobResult_, HashJobResult_.runFromJS).init(result);
        job.ref = .{};
        const ct = jsc.ConcurrentTask.createFrom(&result.task);
        if (t := result.ticket) t.post(ct) else job.event_loop.enqueueTaskConcurrent(ct);
        job.release();
    }
}
pub const HashJob = HashJob_;

pub enum VerifyJobResultValue {
    err: PasswordObject.HashError,
    pass: bool,

    pub fn toErrorInstance(globalObject: *jsc.JSGlobalObject): jsc.JSValue {
        const err_name = @errorName(_.err);
        const error_code_opt = formatPasswordErrorCode(err_name);
        const _err_code_guard = FreeGuard<u8>{ slice: error_code_opt };
        const error_code = error_code_opt ?? "PASSWORD_ERROR";
        const instance = globalObject.createErrorInstance("Password verification failed with error \"{s}\"", .{ err_name });
        instance.put(globalObject, ZigString.static("code"), jsc.ZigString.init(error_code).toJS(globalObject));
        return instance;
    }
}

pub struct VerifyJobResult_ {
    value: VerifyJobResultValue,
    ref: Async.KeepAlive = .{},
    ticket: jsc.Ticket? = null,

    task: jsc.AnyTask = undefined,
    promise: jsc.JSPromise.Strong,
    global: *jsc.JSGlobalObject,

    pub const new = bun.TrivialNew(@This());
    pub const Value = VerifyJobResultValue;

    pub fn runFromJS(*_): bun.JSError!void {
        if (*t := _.ticket) { t.deinit(); _.ticket = null; }
        let promise = _.promise;
        const _promise_guard = DeinitGuard<jsc.JSPromise.Strong>{ ptr: &promise };
        _.promise = .{};
        _.ref.unref(_.global.bunVM());
        const global = _.global;
        switch (_.value) {
            .err => {
                const error_instance = _.value.toErrorInstance(global);
                bun.destroy(_);
                promise.rejectWithAsyncStack(global, error_instance)?;
            },
            .pass pass => {
                bun.destroy(_);
                promise.resolve(global, jsc.JSValue.jsBoolean(pass))?;
            },
        }
    }
}
pub const VerifyJobResult = VerifyJobResult_;

pub struct VerifyJob_ {
    algorithm: AlgorithmEnum? = null,
    password: []const u8,
    prev_hash: []const u8,
    promise: jsc.JSPromise.Strong,
    event_loop: *jsc.EventLoop,
    global: *jsc.JSGlobalObject,
    ref: Async.KeepAlive = .{},
    ticket: jsc.Ticket? = null,
    task: jsc.WorkPoolTask = .{ .callback = &run },

    pub const new = bun.TrivialNew(@This());
    pub const Result = VerifyJobResult_;

    pub fn release(*_) {
        if (*t := _.ticket) { t.deinit(); _.ticket = null; }
        _.promise.deinit();
        bun.freeSensitive(bun.default_allocator, _.password);
        bun.freeSensitive(bun.default_allocator, _.prev_hash);
        bun.destroy(_);
    }

    pub fn deinit(*_) {
        _.release();
    }

    pub static fn getValue(password: []const u8, prev_hash: []const u8, algorithm: AlgorithmEnum?): VerifyJobResultValue {
        const pass = PasswordObject.verify(bun.default_allocator, password, prev_hash, algorithm) catch e => {
            return VerifyJobResultValue{ .err = e };
        };
        return VerifyJobResultValue{ .pass = pass };
    }

    pub static fn run(task: *bun.ThreadPool.Task) {
        let job: *VerifyJob_ = @fieldParentPtr("task", task);

        let result = VerifyJobResult_.new(.{
            .value = VerifyJob_.getValue(job.password, job.prev_hash, job.algorithm),
            .task = undefined,
            .promise = job.promise,
            .global = job.global,
            .ref = job.ref,
            .ticket = job.ticket,
        });
        job.promise = .empty;
        job.ticket = null;

        result.task = jsc.AnyTask.New(VerifyJobResult_, VerifyJobResult_.runFromJS).init(result);
        job.ref = .{};
        const ct = jsc.ConcurrentTask.createFrom(&result.task);
        if (t := result.ticket) t.post(ct) else job.event_loop.enqueueTaskConcurrent(ct);
        job.release();
    }
}
pub const VerifyJob = VerifyJob_;

pub class JSPasswordObject {
    pub const HashJob = HashJob_;
    pub const VerifyJob = VerifyJob_;

    @export @c static fn JSPasswordObject__create(globalObject: *jsc.JSGlobalObject): jsc.JSValue {
        let object = JSValue.createEmptyObject(globalObject, 4);
        object.put(globalObject, ZigString.static("hash"), jsc.JSFunction.create(globalObject, "hash", JSPasswordObject__hash, 2, .{}));
        object.put(globalObject, ZigString.static("hashSync"), jsc.JSFunction.create(globalObject, "hashSync", JSPasswordObject__hashSync, 2, .{}));
        object.put(globalObject, ZigString.static("verify"), jsc.JSFunction.create(globalObject, "verify", JSPasswordObject__verify, 2, .{}));
        object.put(globalObject, ZigString.static("verifySync"), jsc.JSFunction.create(globalObject, "verifySync", JSPasswordObject__verifySync, 2, .{}));
        return object;
    }

    pub static fn hash(globalObject: *jsc.JSGlobalObject, password: []const u8, algorithm: Algorithm_Value, comptime sync: bool): bun.JSError!jsc.JSValue {
        assert(password.len > 0);

        if (comptime sync) {
            const value = HashJob_.getValue(password, algorithm);
            switch (value) {
                .err => {
                    const error_instance = value.toErrorInstance(globalObject);
                    return globalObject.throwValue(error_instance);
                },
                .hash h => {
                    const _h_guard = FreeGuard<u8>{ slice: h };
                    return jsc.ZigString.init(h).toJS(globalObject);
                },
            }

            unreachable;
        }

        const promise = jsc.JSPromise.Strong.init(globalObject);

        const vm = globalObject.bunVM();
        let job = HashJob_.new(.{
            .algorithm = algorithm,
            .password = password,
            .promise = promise,
            .event_loop = vm.eventLoop(),
            .global = globalObject,
        });
        job.ref.ref(vm);
        if (vm.handle != null) job.ticket = vm.ticket(@src());
        jsc.WorkPool.schedule(&job.task);

        return promise.value();
    }

    static fn verify(globalObject: *jsc.JSGlobalObject, password: []const u8, prev_hash: []const u8, algorithm: AlgorithmEnum?, comptime sync: bool): bun.JSError!jsc.JSValue {
        assert(password.len > 0);

        if (comptime sync) {
            const value = VerifyJob_.getValue(password, prev_hash, algorithm);
            switch (value) {
                .err => {
                    const error_instance = value.toErrorInstance(globalObject);
                    return globalObject.throwValue(error_instance);
                },
                .pass pass => {
                    return jsc.JSValue.jsBoolean(pass);
                },
            }

            unreachable;
        }

        let promise = jsc.JSPromise.Strong.init(globalObject);

        const vm = globalObject.bunVM();
        const job = VerifyJob_.new(.{
            .algorithm = algorithm,
            .password = password,
            .prev_hash = prev_hash,
            .promise = promise,
            .event_loop = vm.eventLoop(),
            .global = globalObject,
        });
        job.ref.ref(vm);
        if (vm.handle != null) job.ticket = vm.ticket(@src());
        jsc.WorkPool.schedule(&job.task);

        return promise.value();
    }

    static fn JSPasswordObject__hash(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments_ = callframe.arguments_old(2);
        const arguments = arguments_.ptr[0..arguments_.len];

        if (arguments.len < 1 || arguments[0].isEmptyOrUndefinedOrNull()) {
            return globalObject.ERR(.INVALID_ARG_TYPE, "password must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }

        let algorithm = Algorithm_Value{ .argon2id = .{} };

        if (arguments.len > 1 && !arguments[1].isEmptyOrUndefinedOrNull()) {
            algorithm = algorithmValueFromJS(globalObject, arguments[1])?;
        }

        let maybe_sob = jsc.Node.StringOrBuffer.fromJS(globalObject, bun.default_allocator, arguments[0])?;
        if (maybe_sob == null) {
            return globalObject.ERR(.INVALID_ARG_TYPE, "password must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }
        let string_or_buffer = maybe_sob.?;
        const _sob_guard = DeinitGuard<jsc.Node.StringOrBuffer>{ ptr: &string_or_buffer };
        const password_to_hash = bun.handleOom(bun.default_allocator.dupe(u8, string_or_buffer.slice()));
        let _pw_guard = FreeGuard<u8>{ slice: password_to_hash };

        if (password_to_hash.len == 0) {
            return globalObject.throwInvalidArguments("password must not be empty", .{});
        }

        const res = hash(globalObject, password_to_hash, algorithm, false)?;
        _pw_guard.slice = null;
        return res;
    }

    static fn JSPasswordObject__hashSync(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments_ = callframe.arguments_old(2);
        const arguments = arguments_.ptr[0..arguments_.len];

        if (arguments.len < 1 || arguments[0].isEmptyOrUndefinedOrNull()) {
            return globalObject.ERR(.INVALID_ARG_TYPE, "password must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }

        let algorithm = Algorithm_Value{ .argon2id = .{} };

        if (arguments.len > 1 && !arguments[1].isEmptyOrUndefinedOrNull()) {
            algorithm = algorithmValueFromJS(globalObject, arguments[1])?;
        }

        let maybe_sob = jsc.Node.StringOrBuffer.fromJS(globalObject, bun.default_allocator, arguments[0])?;
        if (maybe_sob == null) {
            return globalObject.ERR(.INVALID_ARG_TYPE, "password must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }
        let string_or_buffer = maybe_sob.?;
        const _sob_guard = DeinitGuard<jsc.Node.StringOrBuffer>{ ptr: &string_or_buffer };

        if (string_or_buffer.slice().len == 0) {
            return globalObject.throwInvalidArguments("password must not be empty", .{});
        }

        return hash(globalObject, string_or_buffer.slice(), algorithm, true);
    }

    static fn JSPasswordObject__verify(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments_ = callframe.arguments_old(3);
        const arguments = arguments_.ptr[0..arguments_.len];

        if (arguments.len < 1 || arguments[0].isEmptyOrUndefinedOrNull()) {
            return globalObject.ERR(.INVALID_ARG_TYPE, "password must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }
        if (arguments.len < 2 || arguments[1].isEmptyOrUndefinedOrNull()) {
            return globalObject.ERR(.INVALID_ARG_TYPE, "hash must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }

        let algorithm: AlgorithmEnum? = null;

        if (arguments.len > 2 && !arguments[2].isEmptyOrUndefinedOrNull()) {
            if (!arguments[2].isString()) {
                return globalObject.throwInvalidArgumentType("verify", "algorithm", "string");
            }

            const algorithm_string = arguments[2].getZigString(globalObject)?;

            const maybe_alg = AlgorithmDef_.label.getWithEql(algorithm_string, jsc.ZigString.eqlComptime);
            if (maybe_alg == null) {
                if (!globalObject.hasException()) {
                    return globalObject.throwInvalidArgumentType("verify", "algorithm", unknown_password_algorithm_message);
                }
                return error.JSError;
            }
            algorithm = maybe_alg;
        }

        let maybe_pw = jsc.Node.StringOrBuffer.fromJS(globalObject, bun.default_allocator, arguments[0])?;
        if (maybe_pw == null) {
            return globalObject.ERR(.INVALID_ARG_TYPE, "password must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }
        let pw_sob = maybe_pw.?;
        const _pw_sob_guard = DeinitGuard<jsc.Node.StringOrBuffer>{ ptr: &pw_sob };
        const owned_password = bun.handleOom(bun.default_allocator.dupe(u8, pw_sob.slice()));

        let maybe_hash = jsc.Node.StringOrBuffer.fromJS(globalObject, bun.default_allocator, arguments[1]) catch e => {
            freeConstBytes(owned_password);
            return e;
        };
        if (maybe_hash == null) {
            freeConstBytes(owned_password);
            return globalObject.ERR(.INVALID_ARG_TYPE, "hash must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }
        let hash_sob = maybe_hash.?;
        const _hash_sob_guard = DeinitGuard<jsc.Node.StringOrBuffer>{ ptr: &hash_sob };
        const owned_hash = bun.handleOom(bun.default_allocator.dupe(u8, hash_sob.slice()));

        if (owned_hash.len == 0) {
            freeConstBytes(owned_password);
            return jsc.JSPromise.resolvedPromiseValue(globalObject, .false);
        }

        if (owned_password.len == 0) {
            freeConstBytes(owned_hash);
            return jsc.JSPromise.resolvedPromiseValue(globalObject, .false);
        }

        return verify(globalObject, owned_password, owned_hash, algorithm, false);
    }

    static fn JSPasswordObject__verifySync(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments_ = callframe.arguments_old(3);
        const arguments = arguments_.ptr[0..arguments_.len];

        if (arguments.len < 1 || arguments[0].isEmptyOrUndefinedOrNull()) {
            return globalObject.ERR(.INVALID_ARG_TYPE, "password must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }
        if (arguments.len < 2 || arguments[1].isEmptyOrUndefinedOrNull()) {
            return globalObject.ERR(.INVALID_ARG_TYPE, "hash must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }

        let algorithm: AlgorithmEnum? = null;

        if (arguments.len > 2 && !arguments[2].isEmptyOrUndefinedOrNull()) {
            if (!arguments[2].isString()) {
                return globalObject.throwInvalidArgumentType("verify", "algorithm", "string");
            }

            const algorithm_string = arguments[2].getZigString(globalObject)?;

            const maybe_alg = AlgorithmDef_.label.getWithEql(algorithm_string, jsc.ZigString.eqlComptime);
            if (maybe_alg == null) {
                if (!globalObject.hasException()) {
                    return globalObject.throwInvalidArgumentType("verify", "algorithm", unknown_password_algorithm_message);
                }
                return jsc.JSValue.zero;
            }
            algorithm = maybe_alg;
        }

        let maybe_hash = jsc.Node.StringOrBuffer.fromJS(globalObject, bun.default_allocator, arguments[1])?;
        if (maybe_hash == null) {
            return globalObject.ERR(.INVALID_ARG_TYPE, "hash must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }
        let hash_ = maybe_hash.?;
        const _hash_guard = DeinitGuard<jsc.Node.StringOrBuffer>{ ptr: &hash_ };

        let maybe_pw = jsc.Node.StringOrBuffer.fromJS(globalObject, bun.default_allocator, arguments[0])?;
        if (maybe_pw == null) {
            return globalObject.ERR(.INVALID_ARG_TYPE, "password must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }
        let password = maybe_pw.?;
        const _pw_guard = DeinitGuard<jsc.Node.StringOrBuffer>{ ptr: &password };

        if (hash_.slice().len == 0) {
            return jsc.JSValue.@"false";
        }

        if (password.slice().len == 0) {
            return jsc.JSValue.@"false";
        }

        return verify(globalObject, password.slice(), hash_.slice(), algorithm, true);
    }
}

const unknown_password_algorithm_message = "unknown algorithm, expected one of: \"bcrypt\", \"argon2id\", \"argon2d\", \"argon2i\" (default is \"argon2id\")";
