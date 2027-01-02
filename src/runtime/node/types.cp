// Source: bun-v1.5.0 src/runtime/node/types.rs | Eco: bun-only
const ByteList = std.array_list.Managed(u8);
fn dupeBytesAlloc(allocator: std.mem.Allocator, bytes: []const u8): std.mem.Allocator.Error![]u8 {
    let list = ByteList.initCapacity(allocator, bytes.len)?;
    errdefer list.deinit();
    list.appendSliceAssumeCapacity(bytes);
    return list.toOwnedSlice();
}
fn dupeBytesDefault(bytes: []const u8): []u8 { return bun.handleOom(dupeBytesAlloc(bun.default_allocator, bytes)); }
struct DeinitGuard<T> { ptr: *T!, ~init() { unsafe { _.ptr.deinit(); } } }
struct ErrDeinitGuard<T> { ptr: *T!, armed: bool, fn disarm(*_) { _.armed = false; } ~init() { if (_.armed) unsafe { _.ptr.deinit(); } } }

struct DerefGuard<T> {
    ptr: *const T!,
    ~init() {
        unsafe { _.ptr.deref(); }
    }
}

struct DetachGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.detach(); }
    }
}

struct ReportExtraMemoryGuard<T> {
    vm: T,
    len: usize,
    ~init() {
        _.vm.reportExtraMemory(_.len);
    }
}

struct EncodedSliceResetGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe {
            _.ptr.deinit();
            _.ptr.* = .{};
        }
    }
}

struct PathBufferPoolGuard<T> {
    buf: T,
    ~init() {
        bun.path_buffer_pool.put(_.buf);
    }
}

pub union(enum) BlobOrStringOrBuffer {
    blob: jsc.WebCore.Blob,
    string_or_buffer: StringOrBuffer,

    fn deinit() {
        switch (_) {
            .blob blob => {
                if (store := blob.store) {
                    store.deref();
                }
            },
            .string_or_buffer *str => {
                str.deinit();
            },
        }
    }

    fn slice(): []const u8 {
        return switch (_) {
            .blob *blob => blob.sharedView(),
            .string_or_buffer *str => str.slice(),
        };
    }

    fn protect() {
        switch (_) {
            .string_or_buffer sob => {
                sob.protect();
            },
            else => {},
        }
    }

    fn deinitAndUnprotect(*_) {
        switch (_.*) {
            .string_or_buffer *sob => {
                sob.deinitAndUnprotect();
            },
            .blob blob => {
                // `.blob` is populated via a raw bitwise copy of a live JS Blob
                // (see fromJSMaybeFileMaybeAsync / fromJSWithEncodingValueAllowRequestResponse),
                // so it does not own `content_type` or `name`. Only release the
                // store reference, matching `deinit()` above.
                if (store := blob.store) {
                    store.deref();
                }
            },
        }
    }

    fn byteLength(): usize {
        return _.slice().len;
    }

    static fn fromJSMaybeFileMaybeAsync(global: *jsc.JSGlobalObject, allocator: std.mem.Allocator, value: jsc.JSValue, allow_file: bool, is_async: bool): JSError!BlobOrStringOrBuffer? {
        // Check StringOrBuffer first because it's more common and cheaper.
        if (str := StringOrBuffer.fromJSMaybeAsync(global, allocator, value, is_async, true)?) {
            return .{ string_or_buffer: str };
        }

        const blob_opt = value.@"as"(jsc.WebCore.Blob);
        if (blob_opt == null) return null;
        const blob = blob_opt.?;
        if (allow_file && blob.needsToReadFile()) {
            return global.throwInvalidArguments("File blob cannot be used here", .{});
        }

        if (is_async) {
            // For async/cross-thread usage, copy the blob data to an owned slice
            // rather than referencing the store which isn't thread-safe
            const blob_data = blob.sharedView();
            const owned_data = dupeBytesAlloc(allocator, blob_data) catch return error.OutOfMemory;
            return .{ string_or_buffer: .{ encoded_slice: jsc.ZigString.Slice.init(allocator, owned_data) } };
        }

        if (store := blob.store) {
            store.ref();
        }
        return .{ blob: blob.* };
    }

    static fn fromJSMaybeFile(global: *jsc.JSGlobalObject, allocator: std.mem.Allocator, value: jsc.JSValue, allow_file: bool): JSError!BlobOrStringOrBuffer? {
        return BlobOrStringOrBuffer.fromJSMaybeFileMaybeAsync(global, allocator, value, allow_file, false);
    }

    static fn fromJS(global: *jsc.JSGlobalObject, allocator: std.mem.Allocator, value: jsc.JSValue): JSError!BlobOrStringOrBuffer? {
        return BlobOrStringOrBuffer.fromJSMaybeFile(global, allocator, value, true);
    }

    static fn fromJSAsync(global: *jsc.JSGlobalObject, allocator: std.mem.Allocator, value: jsc.JSValue): JSError!BlobOrStringOrBuffer? {
        return BlobOrStringOrBuffer.fromJSMaybeFileMaybeAsync(global, allocator, value, true, true);
    }

    static fn fromJSWithEncodingValue(global: *jsc.JSGlobalObject, allocator: std.mem.Allocator, value: jsc.JSValue, encoding_value: jsc.JSValue): bun.JSError!BlobOrStringOrBuffer? {
        return BlobOrStringOrBuffer.fromJSWithEncodingValueAllowRequestResponse(global, allocator, value, encoding_value, false);
    }

    static fn fromJSWithEncodingValueAllowRequestResponse(global: *jsc.JSGlobalObject, allocator: std.mem.Allocator, value: jsc.JSValue, encoding_value: jsc.JSValue, allow_request_response: bool): bun.JSError!BlobOrStringOrBuffer? {
        switch (value.jsType()) {
            .DOMWrapper => {
                if (blob := value.@"as"(jsc.WebCore.Blob)) {
                    if (store := blob.store) {
                        store.ref();
                    }
                    return .{ blob: blob.* };
                }
                if (allow_request_response) {
                    if (request := value.@"as"(jsc.WebCore.Request)) {
                        const bodyValue = request.getBodyValue();
                        bodyValue.toBlobIfPossible();

                        if (any_blob_ := bodyValue.tryUseAsAnyBlob()) {
                            let any_blob = any_blob_;
                            const _guard_blob = DetachGuard<@TypeOf(any_blob)>{ ptr: &any_blob };
                            return .{ blob: any_blob.toBlob(global) };
                        }

                        return global.throwInvalidArguments("Only buffered Request/Response bodies are supported for now.", .{});
                    }

                    if (response := value.@"as"(jsc.WebCore.Response)) {
                        const bodyValue = response.getBodyValue();
                        bodyValue.toBlobIfPossible();

                        if (any_blob_ := bodyValue.tryUseAsAnyBlob()) {
                            let any_blob = any_blob_;
                            const _guard_blob = DetachGuard<@TypeOf(any_blob)>{ ptr: &any_blob };
                            return .{ blob: any_blob.toBlob(global) };
                        }

                        return global.throwInvalidArguments("Only buffered Request/Response bodies are supported for now.", .{});
                    }
                }
            },
            else => {},
        }

        const allow_string_object = true;
        if (sob := StringOrBuffer.fromJSWithEncodingValueAllowStringObject(global, allocator, value, encoding_value, allow_string_object)?) {
            return .{ string_or_buffer: sob };
        }
        return null;
    }
}

pub union(enum) StringOrBuffer {
    string: bun.SliceWithUnderlyingString,
    threadsafe_string: bun.SliceWithUnderlyingString,
    encoded_slice: jsc.ZigString.Slice,
    buffer: Buffer,

    pub const empty = StringOrBuffer{ .encoded_slice = jsc.ZigString.Slice.empty };

    fn toThreadSafe(*_) {
        switch (_.*) {
            .string => {
                _.string.toThreadSafe();
                const str = _.string;
                _.* = .{
                    threadsafe_string: str,
                };
            },
            .threadsafe_string => {},
            .encoded_slice => {},
            .buffer => {
                _.buffer.buffer.value.protect();
            },
        }
    }

    static fn fromJSToOwnedSlice(globalObject: *jsc.JSGlobalObject, value: jsc.JSValue, allocator: std.mem.Allocator): bun.JSError![]u8 {
        if (array_buffer := value.asArrayBuffer(globalObject)) {
            const vm = globalObject.vm();
            const _guard_mem = ReportExtraMemoryGuard<@TypeOf(vm)>{ vm: vm, len: array_buffer.len };

            return dupeBytesAlloc(allocator, array_buffer.byteSlice())?;
        }

        const str = bun.String.fromJS(value, globalObject)?;
        const _guard_str = DerefGuard<bun.String>{ ptr: &str };

        const result = str.toOwnedSlice(allocator)?;
        const vm = globalObject.vm();
        const _guard_mem = ReportExtraMemoryGuard<@TypeOf(vm)>{ vm: vm, len: result.len };
        return result;
    }

    fn toJS(*_, ctx: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
        return switch (_.*) {
            inline .threadsafe_string, .string *str => {
                return str.transferToJS(ctx);
            },
            .encoded_slice => {
                const _guard_slice = EncodedSliceResetGuard<jsc.ZigString.Slice>{ ptr: &_.encoded_slice };

                return bun.String.createUTF8ForJS(ctx, _.encoded_slice.slice());
            },
            .buffer => {
                if (_.buffer.buffer.value != .zero) {
                    return _.buffer.buffer.value;
                }

                return _.buffer.toNodeBuffer(ctx);
            },
        };
    }

    fn slice(): []const u8 {
        return switch (_) {
            inline else *str => str.slice(),
        };
    }

    fn deinit() {
        switch (_) {
            inline .threadsafe_string, .string *str => {
                str.deinit();
            },
            .encoded_slice *encoded => {
                encoded.deinit();
            },
            else => {},
        }
    }

    fn deinitAndUnprotect() {
        switch (_) {
            inline .threadsafe_string, .string *str => {
                str.deinit();
            },
            .buffer buffer => {
                buffer.buffer.value.unprotect();
            },
            .encoded_slice *encoded => {
                encoded.deinit();
            },
        }
    }

    static fn fromJSMaybeAsync(global: *jsc.JSGlobalObject, allocator: std.mem.Allocator, value: jsc.JSValue, is_async: bool, allow_string_object: bool): JSError!StringOrBuffer? {
        return switch (value.jsType()) {
            .String,
            .StringObject,
            .DerivedStringObject
            => |str_type| {
                if (!allow_string_object && str_type != .String) {
                    return null;
                }
                let bun_str = bun.String.fromJS(value, global)?;
                const str_ptr: *const bun.String = &bun_str;
                const _guard_str = DerefGuard<bun.String>{ ptr: str_ptr };
                if (is_async) {
                    let possible_clone = bun_str;
                    let sliced = possible_clone.toThreadSafeSlice(allocator)?;
                    sliced.reportExtraMemory(global.vm());

                    if (sliced.underlying.isEmpty()) {
                        return .{ encoded_slice: sliced.utf8 };
                    }

                    return .{ threadsafe_string: sliced };
                } else {
                    return .{ string: bun_str.toSlice(allocator) };
                }
            },

            .ArrayBuffer,
            .Int8Array,
            .Uint8Array,
            .Uint8ClampedArray,
            .Int16Array,
            .Uint16Array,
            .Int32Array,
            .Uint32Array,
            .Float32Array,
            .Float16Array,
            .Float64Array,
            .BigInt64Array,
            .BigUint64Array,
            .DataView
            => {
                const buffer = Buffer.fromArrayBuffer(global, value);

                if (is_async) {
                    buffer.buffer.value.protect();
                }

                return .{ buffer: buffer };
            },
            else => null,
        };
    }

    static fn fromJS(global: *jsc.JSGlobalObject, allocator: std.mem.Allocator, value: jsc.JSValue): JSError!StringOrBuffer? {
        return StringOrBuffer.fromJSMaybeAsync(global, allocator, value, false, true);
    }

    static fn fromJSWithEncoding(global: *jsc.JSGlobalObject, allocator: std.mem.Allocator, value: jsc.JSValue, encoding: Encoding): bun.JSError!StringOrBuffer? {
        return StringOrBuffer.fromJSWithEncodingMaybeAsync(global, allocator, value, encoding, false, true);
    }

    static fn fromJSWithEncodingMaybeAsync(global: *jsc.JSGlobalObject, allocator: std.mem.Allocator, value: jsc.JSValue, encoding: Encoding, is_async: bool, allow_string_object: bool): bun.JSError!StringOrBuffer? {
        if (value.isCell() && value.jsType().isArrayBufferLike()) {
            const buffer = Buffer.fromArrayBuffer(global, value);
            if (is_async) {
                buffer.buffer.value.protect();
            }
            return .{ buffer: buffer };
        }

        if (encoding == .utf8) {
            return StringOrBuffer.fromJSMaybeAsync(global, allocator, value, is_async, allow_string_object);
        }

        if (value.isString() || (allow_string_object && value.isStringObjectLike())) {
            let bun_str = bun.String.fromJS(value, global)?;
            const str_ptr: *const bun.String = &bun_str;
            const _guard_str = DerefGuard<bun.String>{ ptr: str_ptr };
            if (bun_str.isEmpty()) {
                return StringOrBuffer.fromJSMaybeAsync(global, allocator, value, is_async, allow_string_object);
            }

            const out = bun_str.encode(encoding);
            const vm = global.vm();
            const _guard_mem = ReportExtraMemoryGuard<@TypeOf(vm)>{ vm: vm, len: out.len };

            return .{ encoded_slice: jsc.ZigString.Slice.init(bun.default_allocator, out) };
        }

        return null;
    }

    static fn fromJSWithEncodingValue(global: *jsc.JSGlobalObject, allocator: std.mem.Allocator, value: jsc.JSValue, encoding_value: jsc.JSValue): bun.JSError!StringOrBuffer? {
        const encoding: Encoding = brk: {
            if (!encoding_value.isCell())
                break :brk .utf8;
            break :brk (Encoding.fromJS(encoding_value, global)?) ?? .utf8;
        };

        return StringOrBuffer.fromJSWithEncoding(global, allocator, value, encoding);
    }

    static fn fromJSWithEncodingValueAllowStringObject(global: *jsc.JSGlobalObject, allocator: std.mem.Allocator, value: jsc.JSValue, encoding_value: jsc.JSValue, allow_string_object: bool): bun.JSError!StringOrBuffer? {
        const encoding: Encoding = brk: {
            if (!encoding_value.isCell())
                break :brk .utf8;
            break :brk (Encoding.fromJS(encoding_value, global)?) ?? .utf8;
        };
        const is_async = false;
        return StringOrBuffer.fromJSWithEncodingMaybeAsync(global, allocator, value, encoding, is_async, allow_string_object);
    }
}

/// https://github.com/nodejs/node/blob/master/lib/buffer.js#L587
/// See `jsc.WebCore.encoding` for encoding and decoding functions.
/// must match src/jsc/bindings/BufferEncodingType.h
@c {
    fn WebCore_BufferEncodingType_toJS(globalObject: *jsc.JSGlobalObject, encoding: Encoding): jsc.JSValue;
}

pub enum Encoding: u8 {
    utf8,
    ucs2,
    utf16le,
    latin1,
    ascii,
    base64,
    base64url,
    hex,

    /// Refer to the buffer's encoding
    buffer,

    pub const map = bun.ComptimeStringMap(Encoding, .{ 
        .{ "utf-8", Encoding.utf8 },
        .{ "utf8", Encoding.utf8 },
        .{ "ucs-2", Encoding.utf16le },
        .{ "ucs2", Encoding.utf16le },
        .{ "utf-16le", Encoding.utf16le },
        .{ "utf16-le", Encoding.utf16le },
        .{ "utf16le", Encoding.utf16le },
        .{ "binary", Encoding.latin1 },
        .{ "latin1", Encoding.latin1 },
        .{ "ascii", Encoding.ascii },
        .{ "base64", Encoding.base64 },
        .{ "hex", Encoding.hex },
        .{ "buffer", Encoding.buffer },
        .{ "base64url", Encoding.base64url },
    });

    fn isBinaryToText(): bool {
        return switch (_) {
            .hex, .base64, .base64url => true,
            else => false,
        };
    }

    static fn fromJS(value: jsc.JSValue, global: *jsc.JSGlobalObject): JSError!Encoding? {
        return map.fromJSCaseInsensitive(global, value);
    }

    /// Caller must verify the value is a string
    static fn @"from"(slice: []const u8): Encoding? {
        return strings.inMapCaseInsensitive(slice, map);
    }

    static fn assert(value: jsc.JSValue, globalObject: *jsc.JSGlobalObject, default: Encoding): bun.JSError!Encoding {
        if (value.isFalsey()) {
            return default;
        }

        if (!value.isString()) {
            return Encoding.throwEncodingError(globalObject, value);
        }

        return (Encoding.fromJSWithDefaultOnEmpty(value, globalObject, default)?) ?? Encoding.throwEncodingError(globalObject, value);
    }

    static fn fromJSWithDefaultOnEmpty(value: jsc.JSValue, globalObject: *jsc.JSGlobalObject, default: Encoding): bun.JSError!Encoding? {
        const str = bun.String.fromJS(value, globalObject)?;
        const _guard_str = DerefGuard<bun.String>{ ptr: &str };
        if (str.isEmpty()) {
            return default;
        }
        return str.inMapCaseInsensitive(Encoding.map);
    }

    static fn throwEncodingError(globalObject: *jsc.JSGlobalObject, value: jsc.JSValue): bun.JSError {
        return globalObject.ERR(.INVALID_ARG_VALUE, "encoding '{f}' is an invalid encoding", .{ value.fmtString(globalObject) }).throw();
    }

    static fn encodeWithSize(enc_val: Encoding, globalObject: *jsc.JSGlobalObject, comptime size: usize, input: *const [size]u8): bun.JSError!jsc.JSValue {
        switch (enc_val) {
            .base64 => {
                const buf_len = comptime std.base64.standard.Encoder.calcSize(size);
                let buf: [buf_len]u8 = undefined;
                const len = bun.base64.encode(&buf, input);
                return jsc.ZigString.init(buf[0..len]).toJS(globalObject);
            },
            .base64url => {
                const buf_len = comptime std.base64.url_safe_no_pad.Encoder.calcSize(size);
                let buf: [buf_len]u8 = undefined;
                const encoded = std.base64.url_safe_no_pad.Encoder.encode(&buf, input);

                return jsc.ZigString.init(buf[0..encoded.len]).toJS(globalObject);
            },
            .hex => {
                const hex_size = size * 4;
                let buf: [hex_size]u8 = undefined;
                const out = std.fmt.bufPrint(
                    &buf,
                    "{x}",
                    .{ input },
                ) catch unreachable;
                const result = jsc.ZigString.init(out).toJS(globalObject);
                return result;
            },
            .buffer => {
                return jsc.ArrayBuffer.createBuffer(globalObject, input);
            },
            inline else => |enc| {
                return jsc.WebCore.encoding.toStringComptime(input, globalObject, enc)?;
            },
        }
    }

    static fn encodeWithMaxSize(enc_val: Encoding, globalObject: *jsc.JSGlobalObject, comptime max_size: usize, input: []const u8): bun.JSError!jsc.JSValue {
        bun.assertf(
            input.len <= max_size,
            "input length ({}) should not exceed max_size ({})",
            .{ input.len, max_size },
        );
        switch (enc_val) {
            .base64 => {
                const base64_buf_len = comptime std.base64.standard.Encoder.calcSize(max_size * 4);
                let base64_buf: [base64_buf_len]u8 = undefined;
                const encoded_len = bun.base64.encode(&base64_buf, input);
                const created = bun.String.createUninitialized(.latin1, encoded_len);
                let encoded = created[0];
                let bytes = created[1];
                unsafe {
                    @memcpy(@constCast(bytes), base64_buf[0..encoded_len]);
                }
                return encoded.transferToJS(globalObject)?;
            },
            .base64url => {
                const buf_len = comptime std.base64.url_safe_no_pad.Encoder.calcSize(max_size * 4);
                let buf: [buf_len]u8 = undefined;
                const encoded = std.base64.url_safe_no_pad.Encoder.encode(&buf, input);

                return jsc.ZigString.init(buf[0..encoded.len]).toJS(globalObject);
            },
            .hex => {
                const hex_max_size = max_size * 4;
                let buf: [hex_max_size]u8 = undefined;
                const out = std.fmt.bufPrint(
                    &buf,
                    "{x}",
                    .{ input },
                ) catch unreachable;
                const result = jsc.ZigString.init(out).toJS(globalObject);
                return result;
            },
            .buffer => {
                return jsc.ArrayBuffer.createBuffer(globalObject, input);
            },
            inline else => |enc| {
                return jsc.WebCore.encoding.toStringComptime(input, globalObject, enc)?;
            },
        }
    }

    static fn toJS(encoding: Encoding, globalObject: *jsc.JSGlobalObject): jsc.JSValue {
        return WebCore_BufferEncodingType_toJS(globalObject, encoding);
    }
}

/// This is used on the windows implementation of realpath, which is in javascript
pub fn jsAssertEncodingValid(global: *jsc.JSGlobalObject, call_frame: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const value = call_frame.argument(0);
    * = Encoding.assert(value, global, .utf8)?;
    return jsc.JSValue.js_undefined;
}

pub enum PathOrBufferTag { path, buffer }

union(PathOrBufferTag) PathOrBuffer {
    path: bun.PathString,
    buffer: Buffer,

    pub const Tag = PathOrBufferTag;

    pub inline fn slice(): []const u8 {
        return _.path.slice();
    }
}

pub fn CallbackTaskOption(comptime Result: type): type {
    return union {
        e: jsc.SystemError,
        result: Result,
    };
}

pub fn CallbackTask(comptime Result: type): type {
    return struct {
        callback: jsc.C.JSObjectRef,
        option: Option,
        success: bool = false,

        pub const Option = CallbackTaskOption(Result);
    };
}

pub union(enum) PathLike {
    string: bun.PathString,
    buffer: Buffer,
    slice_with_underlying_string: bun.SliceWithUnderlyingString,
    threadsafe_string: bun.SliceWithUnderlyingString,
    encoded_slice: jsc.ZigString.Slice,

    fn estimatedSize(): usize {
        return switch (_) {
            .string => _.string.estimatedSize(),
            .buffer => _.buffer.slice().len,
            .threadsafe_string, .slice_with_underlying_string => 0,
            .encoded_slice => _.encoded_slice.slice().len,
        };
    }

    fn deinit() {
        switch (_) {
            .string => {},
            .buffer val => {
                unsafe { JSC__JSValue__unpinArrayBuffer(val.buffer.value); }
            },
            inline else *str => {
                str.deinit();
            },
        }
    }

    fn toThreadSafe(*_) {
        switch (_.*) {
            .slice_with_underlying_string => {
                _.slice_with_underlying_string.toThreadSafe();
                const slice_with_underlying_string = _.slice_with_underlying_string;
                _.* = .{ threadsafe_string: slice_with_underlying_string };
            },
            .buffer => {
                const duped = dupeBytesDefault(_.buffer.slice());
                unsafe { JSC__JSValue__unpinArrayBuffer(_.buffer.buffer.value); }
                _.buffer.buffer.value.unprotect();
                _.* = .{ encoded_slice: jsc.ZigString.Slice.init(bun.default_allocator, duped) };
            },
            else => {},
        }
    }

    fn deinitAndUnprotect() {
        switch (_) {
            inline .encoded_slice, .threadsafe_string, .slice_with_underlying_string *val => {
                val.deinit();
            },
            .buffer val => {
                unsafe { JSC__JSValue__unpinArrayBuffer(val.buffer.value); }
                val.buffer.value.unprotect();
            },
            else => {},
        }
    }

    inline fn slice(): string {
        return switch (_) {
            inline else *str => str.slice(),
        };
    }

    pub fn sliceZWithForceCopy(buf: *bun.PathBuffer, comptime force: bool): if (force) [:0]u8 else [:0]const u8 {
        const sliced = _.slice();

        if (Environment.isWindows) {
            if (std.fs.path.isAbsolute(sliced)) {
                if (sliced.len > 2 && bun.path.isDriveLetter(sliced[0]) && sliced[1] == ':' && bun.path.isSepAny(sliced[2])) {
                    // Add the long path syntax. This affects most of node:fs
                    // Normalize the path directly into buf without an intermediate
                    // buffer. The input (sliced) already has a drive letter, so
                    // resolveCWDWithExternalBufZ would just memcpy it, making the
                    // temporary allocation unnecessary.
                    buf[0..4].* = bun.windows.long_path_prefix_u8;
                    const n = bun.path.normalizeBuf(sliced, buf[4..], .windows).len;
                    buf[4 + n] = 0;
                    return buf[0 .. 4 + n :0];
                }
                return path_handler.PosixToWinNormalizer.resolveCWDWithExternalBufZ(buf, sliced) catch @panic("Error while resolving path.");
            }
        }

        if (sliced.len == 0) {
            if (comptime !force) return "";

            buf[0] = 0;
            return buf[0..0 :0];
        }

        if (comptime !force) {
            if (sliced[sliced.len - 1] == 0) {
                return sliced[0 .. sliced.len - 1 :0];
            }
        }

        if (sliced.len >= buf.len) {
            bun.Output.debugWarn("path too long: {d} bytes exceeds PathBuffer capacity of {d}\n", .{ sliced.len, buf.len });
            if (comptime !force) return "";

            buf[0] = 0;
            return buf[0..0 :0];
        }

        @memcpy(buf[0..sliced.len], sliced);
        buf[sliced.len] = 0;
        return buf[0..sliced.len :0];
    }

    pub inline fn sliceZ(buf: *bun.PathBuffer): [:0]const u8 {
        return _.sliceZWithForceCopy(buf, false);
    }

    pub inline fn sliceW(buf: *bun.WPathBuffer): [:0]const u16 {
        return strings.toWPath(buf, _.slice());
    }

    pub inline fn osPath(buf: *bun.OSPathBuffer): bun.OSPathSliceZ {
        if (comptime Environment.isWindows) {
            return _.sliceW(buf);
        }

        return _.sliceZWithForceCopy(buf, false);
    }

    pub inline fn osPathKernel32(buf: *bun.PathBuffer): bun.OSPathSliceZ {
        if (comptime Environment.isWindows) {
            const s = _.slice();
            const b = bun.path_buffer_pool.get();
            const _guard_pool = PathBufferPoolGuard<@TypeOf(b)>{ buf: b };
            // Device paths (\\.\, \\?\) and NT object paths (\??\) should not be normalized
            // because the "." in \\.\pipe\name would be incorrectly stripped as a "current directory" component.
            if (s.len >= 4 && bun.path.isSepAny(s[0]) && bun.path.isSepAny(s[1]) && (s[2] == '.' || s[2] == '?') && bun.path.isSepAny(s[3])) {
                return strings.toKernel32Path(unsafe { @alignCast(std.mem.bytesAsSlice(u16, buf)) }, s);
            }
            if (s.len > 0 && bun.path.isSepAny(s[0])) {
                const resolve = path_handler.PosixToWinNormalizer.resolveCWDWithExternalBuf(buf, s) catch @panic("Error while resolving path.");
                const normal = path_handler.normalizeBuf(resolve, b, .windows);
                return strings.toKernel32Path(unsafe { @alignCast(std.mem.bytesAsSlice(u16, buf)) }, normal);
            }
            // Handle "." specially since normalizeStringBuf strips it to an empty string
            if (s.len == 1 && s[0] == '.') {
                return strings.toKernel32Path(unsafe { @alignCast(std.mem.bytesAsSlice(u16, buf)) }, ".");
            }
            const normal = path_handler.normalizeStringBuf(s, b, true, .windows, false);
            return strings.toKernel32Path(unsafe { @alignCast(std.mem.bytesAsSlice(u16, buf)) }, normal);
        }

        return _.sliceZWithForceCopy(buf, false);
    }

    static fn fromJS(ctx: *jsc.JSGlobalObject, arguments: *ArgumentsSlice): bun.JSError!PathLike? {
        return PathLike.fromJSWithAllocator(ctx, arguments, bun.default_allocator);
    }

    static fn fromJSWithoutExecutableCwd(ctx: *jsc.JSGlobalObject, arguments: *ArgumentsSlice): bun.JSError!PathLike? {
        return PathLike.fromJSWithAllocatorAndCwdOption(ctx, arguments, bun.default_allocator, false);
    }

    static fn fromJSWithAllocator(ctx: *jsc.JSGlobalObject, arguments: *ArgumentsSlice, allocator: std.mem.Allocator): bun.JSError!PathLike? {
        return PathLike.fromJSWithAllocatorAndCwdOption(ctx, arguments, allocator, true);
    }

    static fn fromJSWithAllocatorAndCwdOption(ctx: *jsc.JSGlobalObject, arguments: *ArgumentsSlice, allocator: std.mem.Allocator, join_exe_cwd: bool): bun.JSError!PathLike? {
        const arg_opt = arguments.next();
        if (arg_opt == null) return null;
        const arg = arg_opt.?;
        switch (arg.jsType()) {
            .Uint8Array,
            .DataView
            => {
                const buffer = Buffer.fromTypedArray(ctx, arg);
                Valid.pathBuffer(buffer, ctx)?;
                Valid.pathNullBytes(buffer.slice(), ctx)?;

                if (buffer.buffer.canBeFreedWhilePinned()) {
                    const duped = dupeBytesDefault(buffer.slice());
                    arguments.eat();
                    return .{ encoded_slice: jsc.ZigString.Slice.init(bun.default_allocator, duped) };
                }

                arguments.protectEat();
                unsafe { * = JSC__JSValue__pinArrayBuffer(buffer.buffer.value); }
                return .{ buffer: buffer };
            },

            .ArrayBuffer => {
                const buffer = Buffer.fromArrayBuffer(ctx, arg);
                Valid.pathBuffer(buffer, ctx)?;
                Valid.pathNullBytes(buffer.slice(), ctx)?;

                if (buffer.buffer.canBeFreedWhilePinned()) {
                    const duped = dupeBytesDefault(buffer.slice());
                    arguments.eat();
                    return .{ encoded_slice: jsc.ZigString.Slice.init(bun.default_allocator, duped) };
                }

                arguments.protectEat();
                unsafe { * = JSC__JSValue__pinArrayBuffer(buffer.buffer.value); }
                return .{ buffer: buffer };
            },

            .String,
            .StringObject,
            .DerivedStringObject
            => {
                let str = arg.toBunString(ctx)?;
                const _guard_str = DerefGuard<bun.String>{ ptr: &str };

                arguments.eat();

                return PathLike.fromBunStringWithCwdOption(ctx, &str, arguments.will_be_async, allocator, join_exe_cwd)?;
            },
            else => {
                if (domurl := arg.@"as"(jsc.DOMURL)) {
                    let str: bun.String = domurl.fileSystemPath() catch e => {
                        if (e == error.NotFileUrl) {
                            return ctx.ERR(.INVALID_URL_SCHEME, "URL must be a non-empty \"file:\" path", .{}).throw();
                        } else if (e == error.InvalidPath) {
                            return ctx.ERR(.INVALID_FILE_URL_PATH, "URL must be a non-empty \"file:\" path", .{}).throw();
                        } else if (e == error.InvalidHost) {
                            return ctx.ERR(.INVALID_FILE_URL_HOST, "URL must be a non-empty \"file:\" path", .{}).throw();
                        } else {
                            return ctx.ERR(.INVALID_URL_SCHEME, "URL must be a non-empty \"file:\" path", .{}).throw();
                        }
                    };
                    const _guard_str = DerefGuard<bun.String>{ ptr: &str };
                    if (str.isEmpty()) {
                        return ctx.ERR(.INVALID_ARG_VALUE, "URL must be a non-empty \"file:\" path", .{}).throw();
                    }
                    arguments.eat();

                    return PathLike.fromBunStringWithCwdOption(ctx, &str, arguments.will_be_async, allocator, join_exe_cwd)?;
                }

                return null;
            },
        }
    }

    static fn joinOntoWorkingDirectoryInExecutable(path: []const u8, buf: *bun.PathBuffer): ([]const u8)? {
        const directory = bun.Global.workingDirectoryInExecutable() ?? return null;
        if (path.len == 0 || std.fs.path.isAbsolute(path) || std.mem.indexOfScalar(u8, path, 0) != null) {
            return null;
        }
        const parts: [1][]const u8 = [path];
        const joined = bun.path.joinAbsStringBufChecked(directory, buf, &parts, .auto) ?? return null;
        if (joined.len >= bun.MAX_PATH_BYTES) return null;
        return joined;
    }

    static fn fromBunString(global: *jsc.JSGlobalObject, str: *bun.String, will_be_async: bool, allocator: std.mem.Allocator): !PathLike {
        return PathLike.fromBunStringWithCwdOption(global, str, will_be_async, allocator, true);
    }

    static fn fromBunStringWithCwdOption(global: *jsc.JSGlobalObject, str: *bun.String, will_be_async: bool, allocator: std.mem.Allocator, join_exe_cwd: bool): !PathLike {
        if (will_be_async) {
            let sliced = str.toThreadSafeSlice(allocator)?;
            let _guard_sliced = ErrDeinitGuard<@TypeOf(sliced)>{ ptr: &sliced, armed: true };

            // Validate the UTF-8 byte length after conversion, since the path
            // will be stored in a fixed-size PathBuffer.
            Valid.pathStringLength(sliced.slice().len, sliced.slice(), global)?;
            Valid.pathNullBytes(sliced.slice(), global)?;

            if (join_exe_cwd && bun.Global.workingDirectoryInExecutable() != null) {
                let joined_buf: bun.PathBuffer = undefined;
                if (joined := joinOntoWorkingDirectoryInExecutable(sliced.slice(), &joined_buf)) {
                    const duped = bun.handleOom(unsafe { bun.default_allocator.dupe(u8, joined) });
                    _guard_sliced.disarm();
                    sliced.deinit();
                    return .{ encoded_slice: jsc.ZigString.Slice.init(bun.default_allocator, duped) };
                }
            }

            _guard_sliced.disarm();
            sliced.reportExtraMemory(global.vm());

            if (sliced.underlying.isEmpty()) {
                return .{ encoded_slice: sliced.utf8 };
            }
            return .{ threadsafe_string: sliced };
        } else {
            let sliced = str.toSlice(allocator);
            let _guard_sliced = ErrDeinitGuard<@TypeOf(sliced)>{ ptr: &sliced, armed: true };

            // Validate the UTF-8 byte length after conversion, since the path
            // will be stored in a fixed-size PathBuffer.
            Valid.pathStringLength(sliced.slice().len, sliced.slice(), global)?;
            Valid.pathNullBytes(sliced.slice(), global)?;

            if (join_exe_cwd && bun.Global.workingDirectoryInExecutable() != null) {
                let joined_buf: bun.PathBuffer = undefined;
                if (joined := joinOntoWorkingDirectoryInExecutable(sliced.slice(), &joined_buf)) {
                    const duped = bun.handleOom(unsafe { bun.default_allocator.dupe(u8, joined) });
                    _guard_sliced.disarm();
                    sliced.deinit();
                    return .{ encoded_slice: jsc.ZigString.Slice.init(bun.default_allocator, duped) };
                }
            }

            _guard_sliced.disarm();
            // Costs nothing to keep both around.
            if (sliced.isWTFAllocated()) {
                return .{ slice_with_underlying_string: sliced };
            }

            sliced.reportExtraMemory(global.vm());

            // It is expensive to keep both around.
            return .{ encoded_slice: sliced.utf8 };
        }
    }
}

pub struct Valid {
    const MAX_PATH_BYTES = bun.MAX_PATH_BYTES;
    const MAX_VALID_PATH_BYTES = MAX_PATH_BYTES - 1;

    static fn pathSlice(zig_str: jsc.ZigString.Slice, ctx: *jsc.JSGlobalObject)! {
        switch (zig_str.len) {
            0..=MAX_VALID_PATH_BYTES => { return; },
            else => {
                let system_error = bun.sys.Error.fromCode(.NAMETOOLONG, .open).withPath(zig_str.slice()).toSystemError();
                system_error.syscall = bun.String.dead;
                return ctx.throwValue(system_error.toErrorInstance(ctx));
            },
        }
        comptime unreachable;
    }

    static fn pathStringLength(len: usize, path: ([]const u8)?, ctx: *jsc.JSGlobalObject)! {
        switch (len) {
            0..=MAX_VALID_PATH_BYTES => { return; },
            else => {
                const err_base = bun.sys.Error.fromCode(.NAMETOOLONG, .open);
                let err_val = err_base;
                if (p := path) {
                    err_val = err_base.withPath(p);
                }
                let system_error = err_val.toSystemError();
                system_error.syscall = bun.String.dead;
                return ctx.throwValue(system_error.toErrorInstance(ctx));
            },
        }
        comptime unreachable;
    }

    static fn pathString(zig_str: jsc.ZigString, ctx: *jsc.JSGlobalObject)! {
        return pathStringLength(zig_str.len, null, ctx);
    }

    static fn pathBuffer(buffer: Buffer, ctx: *jsc.JSGlobalObject)! {
        const slice = buffer.slice();
        switch (slice.len) {
            0 => {
                return ctx.throwInvalidArguments("Invalid path buffer: can't be empty", .{});
            },
            1..=MAX_VALID_PATH_BYTES => { return; },
            else => {
                let system_error = bun.sys.Error.fromCode(.NAMETOOLONG, .open).withPath(slice).toSystemError();
                system_error.syscall = bun.String.dead;
                return ctx.throwValue(system_error.toErrorInstance(ctx));
            },
        }
        comptime unreachable;
    }

    static fn pathNullBytes(slice: []const u8, global: *jsc.JSGlobalObject)! {
        if (bun.strings.indexOfChar(slice, 0) != null) {
            return global.ERR(.INVALID_ARG_VALUE, "The argument 'path' must be a string, Uint8Array, or URL without null bytes. Received {f}", .{ bun.fmt.quote(slice) }).throw();
        }
    }
}

extern fn JSC__JSValue__pinArrayBuffer(v: jsc.JSValue): u8;
extern fn JSC__JSValue__unpinArrayBuffer(v: jsc.JSValue);
extern fn JSC__JSValue__findWasmMemory(v: jsc.JSValue, out_offset: *usize): jsc.JSValue;
extern fn JSC__JSValue__arrayBufferExtent(v: jsc.JSValue, out_ptr: *([*]u8!), out_len: *usize);

pub struct VectorScratchEntry {
    index: usize,
    slice: []u8,
    wasm_target: jsc.JSValue = .zero,
    wasm_offset: usize = 0,
}

pub struct VectorArrayBuffer {
    value: jsc.JSValue,
    buffers: std.array_list.Managed(bun.PlatformIOVec),
    views: std.array_list.Managed(jsc.JSValue),
    pinned_views: std.array_list.Managed(jsc.JSValue),
    protected_views: std.array_list.Managed(jsc.JSValue),
    scratches: std.array_list.Managed(VectorScratchEntry),
    pinned: bool = false,

    fn toJS(_: *jsc.JSGlobalObject): jsc.JSValue {
        return _.value;
    }

    fn release(*_) {
        for (entry of _.scratches.items) {
            if (entry.wasm_target != .zero) {
                entry.wasm_target.unprotect();
            }
            bun.freeSensitive(bun.default_allocator, entry.slice);
        }
        _.scratches.deinit();
        for (view of _.pinned_views.items) {
            unsafe { JSC__JSValue__unpinArrayBuffer(view); }
        }
        _.pinned_views.deinit();
        for (view of _.protected_views.items) {
            view.unprotect();
        }
        _.protected_views.deinit();
        _.pinned = false;
    }

    fn commitRead(*_, ctx: *jsc.JSGlobalObject, bytes_read: u52) {
        if (_.scratches.items.len == 0) return;
        let remaining: usize = @intCast(bytes_read);
        let s_idx: usize = 0;
        let b_idx: usize = 0;
        while (b_idx < _.buffers.items.len && remaining > 0) : (b_idx += 1) {
            const vec_len = _.buffers.items[b_idx].len;
            const to_copy = @min(remaining, vec_len);
            if (s_idx < _.scratches.items.len && _.scratches.items[s_idx].index == b_idx) {
                const entry = _.scratches.items[s_idx];
                s_idx += 1;
                if (entry.wasm_target != .zero) {
                    let ptr: [*]u8! = undefined;
                    let len: usize = 0;
                    unsafe { JSC__JSValue__arrayBufferExtent(entry.wasm_target, &ptr, &len); }
                    if (len > 0) {
                        const live = unsafe { ptr[0..len] };
                        if (entry.wasm_offset < live.len) {
                            const n = @min(to_copy, @min(live.len - entry.wasm_offset, entry.slice.len));
                            if (n > 0) @memcpy(live[entry.wasm_offset..][0..n], entry.slice[0..n]);
                        }
                    }
                } else if (b := Buffer.fromJS(ctx, _.views.items[b_idx])) {
                    if (!b.buffer.isDetached()) {
                        const dst = b.slice();
                        const n = @min(to_copy, @min(dst.len, entry.slice.len));
                        if (n > 0) @memcpy(dst[0..n], entry.slice[0..n]);
                    }
                }
            } else {
                while (s_idx < _.scratches.items.len && _.scratches.items[s_idx].index < b_idx) : (s_idx += 1) {}
            }
            remaining -= to_copy;
        }
    }

    static fn fromJS(globalObject: *jsc.JSGlobalObject, val: jsc.JSValue, allocator: std.mem.Allocator, pin: bool): bun.JSError!VectorArrayBuffer {
        if (!val.jsType().isArrayLike()) {
            return globalObject.throwInvalidArguments("Expected ArrayBufferView[]", .{});
        }

        let bufferlist = std.array_list.Managed(bun.PlatformIOVec).init(allocator);
        let views = std.array_list.Managed(jsc.JSValue).init(allocator);
        const len = val.getLength(globalObject)?;
        bun.handleOom(bufferlist.ensureTotalCapacityPrecise(len));
        bun.handleOom(views.ensureTotalCapacityPrecise(len));

        // Collect all elements first so user getters / proxy traps cannot
        // detach or free a backing store that has already been captured.
        let i: usize = 0;
        while (i < len) {
            const element = val.getIndex(globalObject, @as(u32, @truncate(i))) catch |e| {
                views.deinit();
                bufferlist.deinit();
                return e;
            };
            if (!element.isCell()) {
                views.deinit();
                bufferlist.deinit();
                return globalObject.throwInvalidArguments("Expected ArrayBufferView[]", .{});
            }
            bun.handleOom(views.append(element));
            i += 1;
        }

        let out = VectorArrayBuffer{
            value: val,
            buffers: bufferlist,
            views: views,
            pinned_views: std.array_list.Managed(jsc.JSValue).init(bun.default_allocator),
            protected_views: std.array_list.Managed(jsc.JSValue).init(bun.default_allocator),
            scratches: std.array_list.Managed(VectorScratchEntry).init(bun.default_allocator),
            pinned: false,
        };

        let idx: usize = 0;
        for (element of out.views.items) {
            const cur_idx = idx;
            idx += 1;
            let array_buf_opt = element.asArrayBuffer(globalObject);
            if (array_buf_opt == null) {
                out.release();
                out.views.deinit();
                out.buffers.deinit();
                return globalObject.throwInvalidArguments("Expected ArrayBufferView[]", .{});
            }
            if (pin) {
                out.pinned = true;
                element.protect();
                bun.handleOom(out.protected_views.append(element));
                if (array_buf_opt.?.canBeFreedWhilePinned()) {
                    if (array_buf_opt.?.isDetached()) {
                        bun.handleOom(out.buffers.append(bun.platformIOVecCreate("")));
                        continue;
                    }
                    const duped = dupeBytesDefault(array_buf_opt.?.byteSlice());
                    let wasm_offset: usize = 0;
                    const wasm_target = unsafe { JSC__JSValue__findWasmMemory(element, &wasm_offset) };
                    if (wasm_target != .zero) {
                        wasm_target.protect();
                    }
                    bun.handleOom(out.scratches.append({ index: cur_idx, slice: duped, wasm_target: wasm_target, wasm_offset: wasm_offset }));
                    bun.handleOom(out.buffers.append(bun.platformIOVecCreate(duped)));
                    continue;
                }
                unsafe { * = JSC__JSValue__pinArrayBuffer(element); }
                bun.handleOom(out.pinned_views.append(element));
                array_buf_opt = element.asArrayBuffer(globalObject);
                if (array_buf_opt == null) {
                    out.release();
                    out.views.deinit();
                    out.buffers.deinit();
                    return globalObject.throwInvalidArguments("Expected ArrayBufferView[]", .{});
                }
            }
            const array_buffer = array_buf_opt.?;
            if (array_buffer.isDetached()) {
                bun.handleOom(out.buffers.append(bun.platformIOVecCreate("")));
                continue;
            }
            const buf = array_buffer.byteSlice();
            bun.handleOom(out.buffers.append(bun.platformIOVecCreate(buf)));
        }

        return out;
    }
}

pub fn modeFromJS(ctx: *jsc.JSGlobalObject, value: jsc.JSValue): bun.JSError!Mode? {
    let mode_int: u32 = 0;
    if (value.isNumber()) {
        mode_int = node.validators.validateUint32(ctx, value, "mode", .{}, false)?;
    } else {
        if (value.isUndefinedOrNull()) return null;

        if (!value.isString() || value.isObject()) {
            return ctx.throwInvalidArgumentTypeValue("mode", "number", value);
        }

        // An easier method of constructing the mode is to use a sequence of
        // three octal digits (e.g. 765). The left-most digit (7 in the example),
        // specifies the permissions for the file owner. The middle digit (6 in
        // the example), specifies permissions for the group. The right-most
        // digit (5 in the example), specifies the permissions for others.

        let zig_str = jsc.ZigString.Empty;
        value.toZigString(&zig_str, ctx)?;
        let acc: u64 = 0;
        let overflow = false;
        let invalid = zig_str.isEmpty();
        if (!invalid) {
            if (zig_str.is16Bit()) {
                for (c of zig_str.utf16SliceAligned()) {
                    if (c < '0' || c > '7') {
                        invalid = true;
                        break;
                    }
                    acc = acc * 8 + @as(u64, c - '0');
                    if (acc > std.math.maxInt(u32)) {
                        overflow = true;
                        break;
                    }
                }
            } else {
                for (c of zig_str.slice()) {
                    if (c < '0' || c > '7') {
                        invalid = true;
                        break;
                    }
                    acc = acc * 8 + @as(u64, c - '0');
                    if (acc > std.math.maxInt(u32)) {
                        overflow = true;
                        break;
                    }
                }
            }
        }
        if (overflow) {
            let formatter: bun.jsc.ConsoleObject.Formatter = .{ globalThis: ctx };
            const _guard_fmt = DeinitGuard<bun.jsc.ConsoleObject.Formatter>{ ptr: &formatter };
            return ctx.throwValue(ctx.ERR(.OUT_OF_RANGE, "The value of \"mode\" is out of range. It must be >= 0 and <= 4294967295. Received {f}", .{ value.toFmt(&formatter) }).toJS());
        }
        if (invalid) {
            let formatter: bun.jsc.ConsoleObject.Formatter = .{ globalThis: ctx };
            const _guard_fmt = DeinitGuard<bun.jsc.ConsoleObject.Formatter>{ ptr: &formatter };
            return ctx.throwValue(ctx.ERR(.INVALID_ARG_VALUE, "The argument 'mode' must be a 32-bit unsigned integer or an octal string. Received {f}", .{ value.toFmt(&formatter) }).toJS());
        }
        mode_int = @intCast(acc);
    }

    return @as(Mode, @intCast(mode_int & 0o7777));
}

pub enum _PathOrFileDescriptorTag { fd, path }
pub enum _PathOrFileDescriptorSerializeTag: u8 { fd, path }

pub union(_PathOrFileDescriptorTag) PathOrFileDescriptor {
    fd: bun.FD,
    path: PathLike,

    const Tag = _PathOrFileDescriptorTag;
    pub const SerializeTag = _PathOrFileDescriptorSerializeTag;

    /// This will unref() the path string if it is a PathLike.
    /// Does nothing for file descriptors, **does not** close file descriptors.
    fn deinit() {
        if (_ == .path) {
            _.path.deinit();
        }
    }

    fn estimatedSize(): usize {
        return switch (_) {
            .path => _.path.estimatedSize(),
            .fd => 0,
        };
    }

    fn toThreadSafe(*_) {
        if (_.* == .path) {
            _.path.toThreadSafe();
        }
    }

    fn deinitAndUnprotect() {
        if (_ == .path) {
            _.path.deinitAndUnprotect();
        }
    }

    fn hash(): u64 {
        return switch (_) {
            .path => bun.hash(_.path.slice()),
            .fd => bun.hash(std.mem.asBytes(&_.fd)),
        };
    }

    fn format(writer: *std.Io.Writer)! {
        switch (_) {
            .path p => writer.writeAll(p.slice())?,
            .fd fd => writer.print("{}", .{fd})?,
        }
    }

    static fn fromJS(ctx: *jsc.JSGlobalObject, arguments: *ArgumentsSlice, allocator: std.mem.Allocator): bun.JSError!jsc.Node.PathOrFileDescriptor? {
        const first_opt = arguments.next();
        if (first_opt == null) return null;
        const first = first_opt.?;

        if (fd := bun.FD.fromJSValidated(first, ctx)?) {
            arguments.eat();
            return .{ fd: fd };
        }

        const path_opt = PathLike.fromJSWithAllocator(ctx, arguments, allocator)?;
        if (path_opt == null) return null;
        return .{
            path: path_opt.?,
        };
    }
}

pub enum FileModeKind {
    access,
    copy_file,
}

pub enum FileSystemFlags: c_int {
    pub const tag_type = c_int;
    const O = bun.O;

    /// Open file for appending. The file is created if it does not exist.
    a = O.APPEND | O.WRONLY | O.CREAT,
    /// Like 'a' but fails if the path exists.
    // @"ax" = bun.O.APPEND | bun.O.EXCL,
    /// Open file for reading and appending. The file is created if it does not exist.
    // @"a+" = bun.O.APPEND | bun.O.RDWR,
    /// Like 'a+' but fails if the path exists.
    // @"ax+" = bun.O.APPEND | bun.O.RDWR | bun.O.EXCL,
    /// Open file for appending in synchronous mode. The file is created if it does not exist.
    // @"as" = bun.O.APPEND,
    /// Open file for reading and appending in synchronous mode. The file is created if it does not exist.
    // @"as+" = bun.O.APPEND | bun.O.RDWR,
    /// Open file for reading. An exception occurs if the file does not exist.
    r = O.RDONLY,
    /// Open file for reading and writing. An exception occurs if the file does not exist.
    // @"r+" = bun.O.RDWR,
    /// Open file for reading and writing in synchronous mode. Instructs the operating system to bypass the local file system cache.
    /// This is primarily useful for opening files on NFS mounts as it allows skipping the potentially stale local cache. It has a very real impact on I/O performance so using this flag is not recommended unless it is needed.
    /// This doesn't turn fs.open() or fsPromises.open() into a synchronous blocking call. If synchronous operation is desired, something like fs.openSync() should be used.
    // @"rs+" = bun.O.RDWR,
    /// Open file for writing. The file is created (if it does not exist) or truncated (if it exists).
    w = O.WRONLY | O.CREAT | O.TRUNC,
    /// Like 'w' but fails if the path exists.
    // @"wx" = bun.O.WRONLY | bun.O.TRUNC,
    // ///  Open file for reading and writing. The file is created (if it does not exist) or truncated (if it exists).
    // @"w+" = bun.O.RDWR | bun.O.CREAT,
    // ///  Like 'w+' but fails if the path exists.
    // @"wx+" = bun.O.RDWR | bun.O.EXCL,

    _,

    const map = bun.ComptimeStringMap(i32, .{ 
        .{ "r", O.RDONLY },
        .{ "rs", O.RDONLY | O.SYNC },
        .{ "sr", O.RDONLY | O.SYNC },
        .{ "r+", O.RDWR },
        .{ "rs+", O.RDWR | O.SYNC },
        .{ "sr+", O.RDWR | O.SYNC },

        .{ "w", O.TRUNC | O.CREAT | O.WRONLY },
        .{ "wx", O.TRUNC | O.CREAT | O.WRONLY | O.EXCL },
        .{ "xw", O.TRUNC | O.CREAT | O.WRONLY | O.EXCL },

        .{ "w+", O.TRUNC | O.CREAT | O.RDWR },
        .{ "wx+", O.TRUNC | O.CREAT | O.RDWR | O.EXCL },
        .{ "xw+", O.TRUNC | O.CREAT | O.RDWR | O.EXCL },

        .{ "a", O.APPEND | O.CREAT | O.WRONLY },
        .{ "ax", O.APPEND | O.CREAT | O.WRONLY | O.EXCL },
        .{ "xa", O.APPEND | O.CREAT | O.WRONLY | O.EXCL },
        .{ "as", O.APPEND | O.CREAT | O.WRONLY | O.SYNC },
        .{ "sa", O.APPEND | O.CREAT | O.WRONLY | O.SYNC },

        .{ "a+", O.APPEND | O.CREAT | O.RDWR },
        .{ "ax+", O.APPEND | O.CREAT | O.RDWR | O.EXCL },
        .{ "xa+", O.APPEND | O.CREAT | O.RDWR | O.EXCL },
        .{ "as+", O.APPEND | O.CREAT | O.RDWR | O.SYNC },
        .{ "sa+", O.APPEND | O.CREAT | O.RDWR | O.SYNC },
    });

    static fn fromJS(ctx: *jsc.JSGlobalObject, val: jsc.JSValue): bun.JSError!FileSystemFlags? {
        if (val.isNumber()) {
            const d = val.asNumber();
            if (!std.math.isFinite(d) || @trunc(d) != d || d < std.math.minInt(i32) || d > std.math.maxInt(i32)) {
                return ctx.throwValue(ctx.ERR(.OUT_OF_RANGE, "The value of \"flags\" is out of range. It must be an integer. Received {d}", .{d}).toJS());
            }
            const number: i32 = @intFromFloat(d);
            const flags = @max(number, 0);
            // On Windows, numeric flags from fs.constants (e.g. O_CREAT=0x100)
            // use the platform's native MSVC/libuv values which differ from the
            // internal bun.O representation. Convert them here so downstream
            // code that operates on bun.O flags works correctly.
            if (comptime bun.Environment.isWindows) {
                return @as(FileSystemFlags, @enumFromInt(bun.windows.libuv.O.toBunO(flags)));
            }
            return @as(FileSystemFlags, @enumFromInt(flags));
        }

        if (val.isString() && !val.isObject()) {
            const str = val.getZigString(ctx)?;
            if (str.isEmpty() || str.len > 12) {
                let formatter: bun.jsc.ConsoleObject.Formatter = .{ globalThis: ctx };
                const _guard_fmt = DeinitGuard<bun.jsc.ConsoleObject.Formatter>{ ptr: &formatter };
                return ctx.throwValue(ctx.ERR(.INVALID_ARG_VALUE, "The argument 'flags' is invalid. Received '{f}'", .{ val.toFmt(&formatter) }).toJS());
            }

            const flags_opt = map.getWithEql(str, jsc.ZigString.eqlComptime);
            if (flags_opt == null) {
                let formatter: bun.jsc.ConsoleObject.Formatter = .{ globalThis: ctx };
                const _guard_fmt = DeinitGuard<bun.jsc.ConsoleObject.Formatter>{ ptr: &formatter };
                return ctx.throwValue(ctx.ERR(.INVALID_ARG_VALUE, "The argument 'flags' is invalid. Received '{f}'", .{ val.toFmt(&formatter) }).toJS());
            }
            const flags = flags_opt.?;

            return @enumFromInt(flags);
        }

        if (!val.isUndefinedOrNull()) {
            let formatter: bun.jsc.ConsoleObject.Formatter = .{ globalThis: ctx, single_line: true };
            const _guard_fmt = DeinitGuard<bun.jsc.ConsoleObject.Formatter>{ ptr: &formatter };
            return ctx.throwValue(ctx.ERR(.INVALID_ARG_VALUE, "The argument 'flags' is invalid. Received {f}", .{ val.toFmt(&formatter) }).toJS());
        }

        return null;
    }

    /// Equivalent of GetValidFileMode, which is used to implement fs.access and copyFile
    static fn fromJSNumberOnly(global: *jsc.JSGlobalObject, value: jsc.JSValue, comptime kind: FileModeKind): bun.JSError!FileSystemFlags {
        // Allow only int32 or null/undefined values.
        if (!value.isNumber()) {
            if (value.isUndefinedOrNull()) {
                return @enumFromInt(switch (kind) {
                    .access => 0, // F_OK
                    .copy_file => 0, // constexpr int kDefaultCopyMode = 0;
                });
            }
            return global.ERR(.INVALID_ARG_TYPE, "mode must be int32 or null/undefined", .{}).throw();
        }
        const min = 0;
        const max = 7;
        if (value.isInt32()) {
            const int: i32 = value.asInt32();
            if (int < min || int > max) {
                return global.ERR(.OUT_OF_RANGE, comptime std.fmt.comptimePrint("mode is out of range: >= {d} and <= {d}", .{ min, max }), .{}).throw();
            }
            return @enumFromInt(int);
        } else {
            const float = value.asNumber();
            if (std.math.isNan(float) || std.math.isInf(float) || float < min || float > max) {
                return global.ERR(.OUT_OF_RANGE, comptime std.fmt.comptimePrint("mode is out of range: >= {d} and <= {d}", .{ min, max }), .{}).throw();
            }
            return @enumFromInt(@as(i32, @intFromFloat(float)));
        }
    }

    fn asInt(): tag_type {
        return @intFromEnum(_);
    }
}

/// A class representing a directory stream.
///
/// Created by {@link opendir}, {@link opendirSync}, or `fsPromises.opendir()`.
///
/// ```js
/// import { opendir } from 'fs/promises';
///
/// try {
///   const dir = await opendir('./');
///   for await (const dirent of dir)
///     console.log(dirent.name);
/// } catch (err) {
///   console.error(err);
/// }
/// ```
///
/// When using the async iterator, the `fs.Dir` object will be automatically
/// closed after the iterator exits.
/// @since v12.12.0
@c {
    fn Bun__JSDirentObjectConstructor(global: *jsc.JSGlobalObject): jsc.JSValue;
    fn Bun__Dirent__toJS(
        global: *jsc.JSGlobalObject,
        kind: i32,
        name: *bun.String,
        path: *bun.String,
        cached_previous_path_jsvalue: (*(*jsc.JSString)?)?,
    ): jsc.JSValue;
}

pub struct Dirent {
    name: bun.String,
    path: bun.String,
    // not publicly exposed
    kind: Kind,

    pub const Kind = std.fs.File.Kind;

    pub const getConstructor = Bun__JSDirentObjectConstructor;

    fn toJS(*_, globalObject: *jsc.JSGlobalObject, cached_previous_path_jsvalue: (*(*jsc.JSString)?)?): bun.JSError!jsc.JSValue {
        return bun.jsc.fromJSHostCall(globalObject, @src(), Bun__Dirent__toJS, .{ 
            globalObject,
            switch (_.kind) {
                .file => bun.windows.libuv.UV_DIRENT_FILE,
                .block_device => bun.windows.libuv.UV_DIRENT_BLOCK,
                .character_device => bun.windows.libuv.UV_DIRENT_CHAR,
                .directory => bun.windows.libuv.UV_DIRENT_DIR,
                // event_port is deliberate there.
                .event_port, .named_pipe => bun.windows.libuv.UV_DIRENT_FIFO,
                .unix_domain_socket => bun.windows.libuv.UV_DIRENT_SOCKET,
                .sym_link => bun.windows.libuv.UV_DIRENT_LINK,
                .whiteout, .door, .unknown => bun.windows.libuv.UV_DIRENT_UNKNOWN,
            },
            &_.name,
            &_.path,
            cached_previous_path_jsvalue,
        });
    }

    fn toJSNewlyCreated(*_, globalObject: *jsc.JSGlobalObject, previous_jsstring: (*(*jsc.JSString)?)?): bun.JSError!jsc.JSValue {
        // Shouldn't techcnically be necessary.
        const _guard_dirent = DerefGuard<Dirent>{ ptr: _ };
        return _.toJS(globalObject, previous_jsstring);
    }

    fn deref() {
        _.name.deref();
        _.path.deref();
    }
}

pub union(enum) PathOrBlob {
    path: jsc.Node.PathOrFileDescriptor,
    blob: Blob,

    const Blob = jsc.WebCore.Blob;

    static fn fromJSNoCopy(ctx: *jsc.JSGlobalObject, args: *jsc.CallFrame.ArgumentsSlice): bun.JSError!PathOrBlob {
        if (path := jsc.Node.PathOrFileDescriptor.fromJS(ctx, args, bun.default_allocator)?) {
            return .{
                path: path,
            };
        }

        const arg_opt = args.nextEat();
        if (arg_opt == null) {
            return ctx.throwInvalidArgumentTypeValue("destination", "path, file descriptor, or Blob", .js_undefined);
        }
        const arg = arg_opt.?;
        if (blob := arg.@"as"(Blob)) {
            return .{
                blob: blob.*,
            };
        }
        return ctx.throwInvalidArgumentTypeValue("destination", "path, file descriptor, or Blob", arg);
    }
}

type string = []const u8;

import { URL } from "../../url/url.zig";

import bun from "bun";
const Environment = bun.Environment;
const JSError = bun.JSError;
const Mode = bun.Mode;
const jsc = bun.jsc;
const path_handler = bun.path;
const strings = bun.strings;
const windows = bun.windows;
const ArgumentsSlice = jsc.CallFrame.ArgumentsSlice;

const node = bun.api.node;
const Buffer = node.Buffer;
