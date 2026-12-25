// Source: bun-v1.5.0 src/runtime/node/node_http_parser.rs | Eco: bun-only

//! `process.binding("http_parser").HTTPParser`

pub type JsGlobalPtr = *!?;
pub type JsScopePtr = *!?;
pub type JsValue = u64;
pub type MessageParserHandle = *!?;
pub type PinnedArrayBufferHandle = *!?;

pub const JS_VALUE_ZERO: JsValue = 0;
pub const JS_VALUE_UNDEFINED: JsValue = 0x0a;
pub const JS_STRING_MAX_LENGTH: u64 = 0x7fffffff;

pub const REQUEST: i32 = 1;
pub const RESPONSE: i32 = 2;

/// What `kOnHeadersComplete` can return.
pub const AFTER_HEAD_BODY: i32 = 0;
pub const AFTER_HEAD_NO_BODY: i32 = 1;
pub const AFTER_HEAD_UPGRADE: i32 = 2;
pub const AFTER_HEAD_PAUSE: i32 = 21;

/// Lenient bitflags matching `bun_http1::message::Lenient`.
pub const LENIENT_NONE: u32 = 0;
pub const LENIENT_HEADERS: u32 = 1 << 0;
pub const LENIENT_CHUNKED_LENGTH: u32 = 1 << 1;
pub const LENIENT_KEEP_ALIVE: u32 = 1 << 2;
pub const LENIENT_TRANSFER_ENCODING: u32 = 1 << 3;
pub const LENIENT_VERSION: u32 = 1 << 4;
pub const LENIENT_DATA_AFTER_CLOSE: u32 = 1 << 5;
pub const LENIENT_OPTIONAL_LF_AFTER_CR: u32 = 1 << 6;
pub const LENIENT_OPTIONAL_CRLF_AFTER_CHUNK: u32 = 1 << 7;
pub const LENIENT_OPTIONAL_CR_BEFORE_LF: u32 = 1 << 8;
pub const LENIENT_SPACES_AFTER_CHUNK_SIZE: u32 = 1 << 9;
pub const LENIENT_HEADER_VALUE_RELAXED: u32 = 1 << 10;
pub const LENIENT_ALL: u32 =
    LENIENT_HEADERS | LENIENT_CHUNKED_LENGTH | LENIENT_KEEP_ALIVE |
    LENIENT_TRANSFER_ENCODING | LENIENT_VERSION | LENIENT_DATA_AFTER_CLOSE |
    LENIENT_OPTIONAL_LF_AFTER_CR | LENIENT_OPTIONAL_CRLF_AFTER_CHUNK |
    LENIENT_OPTIONAL_CR_BEFORE_LF | LENIENT_SPACES_AFTER_CHUNK_SIZE;

pub err ParserError {
    JsException,
    Replaced,
}

/// The index of the property that holds a callback.
pub enum Callback: u32 {
    MessageBegin = 0,
    Headers = 1,
    HeadersComplete = 2,
    Body = 3,
    MessageComplete = 4,
    Execute = 5,
    Timeout = 6,
}

pub enum MessageKind: u8 {
    Request = 0,
    Response = 1,
}

pub enum StateTag: u8 {
    New = 0,
    Initialized = 1,
    Removed = 2,
    Closed = 3,
}

pub enum Progress: u8 {
    BeforeFirstMessage = 0,
    InHead = 1,
    HeadComplete = 2,
}

pub enum EofTag: u8 {
    Ignored = 0,
    CutsMessageShort = 1,
    CompletesMessage = 2,
}

pub enum EventTag: u8 {
    MessageBegin = 0,
    FieldLimitNeeded = 1,
    FieldsFull = 2,
    HeadComplete = 3,
    Body = 4,
    MessageComplete = 5,
    Done = 6,
    DoneInBody = 7,
    Failed = 8,
}

pub enum ParseErrorCode: u32 {
    None = 0,
    UnexpectedEof = 1,
    MessageBeginCallback = 2,
    HeadCompleteCallback = 3,
    MessageCompleteCallback = 4,
    Callback = 5,
    PausedAfterHead = 6,
}

@c pub struct ArrayBufferView {
    value: JsValue = JS_VALUE_ZERO,
    ptr: ([*]const u8!)? = null,
    byte_len: usize = 0,
    shared: bool = false,
    detached: bool = false,
    can_be_freed_while_pinned: bool = false,
    is_array_buffer_only: bool = false,
}

@c pub struct ParserEventRaw {
    tag: u8 = 0,
    range_start: usize = 0,
    range_end: usize = 0,
    consumed: usize = 0,
    error_code: u32 = 0,
}

@c pub struct FieldPairRaw {
    name_ptr: ([*]const u8!)? = null,
    name_len: usize = 0,
    value_ptr: ([*]const u8!)? = null,
    value_len: usize = 0,
}

@c pub struct HeadMetaRaw {
    kind: u8 = 0,
    method: u16 = 0,
    status_code: u16 = 0,
    major_version: u8 = 0,
    minor_version: u8 = 0,
    is_upgrade: bool = false,
    should_keep_alive: bool = false,
    start_line_ptr: ([*]const u8!)? = null,
    start_line_len: usize = 0,
}

pub @c {
    fn uv_hrtime(): u64;

    fn Bun__Http__maxHeaderSize(): usize;
    fn Bun__Http1__parserNew(kind: u8, lenient_bits: u32, max_header_size: u64): MessageParserHandle;
    fn Bun__Http1__parserDrop(parser: MessageParserHandle);
    fn Bun__Http1__parserError(parser: MessageParserHandle): u32;
    fn Bun__Http1__parserIsUpgrade(parser: MessageParserHandle): bool;
    fn Bun__Http1__parserFinish(parser: MessageParserHandle): u8;
    fn Bun__Http1__parserPause(parser: MessageParserHandle);
    fn Bun__Http1__parserResume(parser: MessageParserHandle);
    fn Bun__Http1__parserAdvance(parser: MessageParserHandle, ptr: ([*]const u8!)?, len: usize): ParserEventRaw;
    fn Bun__Http1__parserAbort(parser: MessageParserHandle, ptr: ([*]const u8!)?, len: usize, err_code: u32): usize;
    fn Bun__Http1__parserSetMaxFields(parser: MessageParserHandle, max_fields: u64);
    fn Bun__Http1__parserClearFields(parser: MessageParserHandle);
    fn Bun__Http1__parserClearUrl(parser: MessageParserHandle);
    fn Bun__Http1__parserSkipBody(parser: MessageParserHandle);
    fn Bun__Http1__parserSwitchProtocol(parser: MessageParserHandle);
    fn Bun__Http1__parserHeadMeta(parser: MessageParserHandle, ptr: ([*]const u8!)?, len: usize): HeadMetaRaw;
    fn Bun__Http1__parserFieldCount(parser: MessageParserHandle, ptr: ([*]const u8!)?, len: usize): usize;
    fn Bun__Http1__parserFieldAt(
        parser: MessageParserHandle,
        ptr: ([*]const u8!)?,
        len: usize,
        index: usize,
    ): FieldPairRaw;
    fn Bun__Http1__errorCodeStr(err_code: u32, out_len: *usize!): ([*]const u8!)?;
    fn Bun__Http1__errorReasonStr(err_code: u32, out_len: *usize!): ([*]const u8!)?;
    fn Bun__Http1__methodCount(): usize;
    fn Bun__Http1__methodName(index: usize, out_len: *usize!): ([*]const u8!)?;
    fn Bun__Http1__isHttp1Method(index: u8): bool;

    fn Bun__HTTPParser__scopeGlobal(cx: JsScopePtr): JsGlobalPtr;
    fn Bun__HTTPParser__setConnections(this_val: JsValue, global: JsGlobalPtr, connections: JsValue): bool;
    fn Bun__HTTPParser__updateConnections(
        this_val: JsValue,
        global: JsGlobalPtr,
        is_listed: bool,
        is_active: bool,
    ): bool;
    fn Bun__HTTPParser__inputGetCached(this_val: JsValue, out_val: *JsValue!): bool;
    fn Bun__HTTPParser__inputSetCached(this_val: JsValue, global: JsGlobalPtr, val: JsValue);
    fn Bun__HTTPParser__getConstructor(global: JsGlobalPtr): JsValue;

    fn Bun__Js__isUndefinedOrNull(val: JsValue): bool;
    fn Bun__Js__asArrayBuffer(val: JsValue, global: JsGlobalPtr, out_view: *ArrayBufferView!): bool;
    fn Bun__Js__createBuffer(global: JsGlobalPtr, ptr: ([*]const u8!)?, len: usize, out_val: *JsValue!): bool;
    fn Bun__Js__pinArrayBuffer(global: JsGlobalPtr, val: JsValue, out_view: *ArrayBufferView!): PinnedArrayBufferHandle;
    fn Bun__Js__unpinArrayBuffer(handle: PinnedArrayBufferHandle);
    fn Bun__Js__numberFromU64(v: u64): JsValue;
    fn Bun__Js__numberFromI32(v: i32): JsValue;
    fn Bun__Js__boolean(v: bool): JsValue;
    fn Bun__Js__emptyString(global: JsGlobalPtr): JsValue;
    fn Bun__Js__createLatin1String(global: JsGlobalPtr, ptr: ([*]const u8!)?, len: usize): JsValue;
    fn Bun__Js__createUtf8String(global: JsGlobalPtr, ptr: ([*]const u8!)?, len: usize): JsValue;
    fn Bun__Js__createErrorInstance(global: JsGlobalPtr, ptr: ([*]const u8!)?, len: usize): JsValue;
    fn Bun__Js__createEmptyArray(global: JsGlobalPtr, len: usize, out_val: *JsValue!): bool;
    fn Bun__Js__putNamed(obj: JsValue, global: JsGlobalPtr, key_ptr: ([*]const u8!)?, key_len: usize, val: JsValue);
    fn Bun__Js__putIndex(obj: JsValue, global: JsGlobalPtr, index: u32, val: JsValue): bool;
    fn Bun__Js__getIndex(obj: JsValue, global: JsGlobalPtr, index: u32, out_val: *JsValue!): bool;
    fn Bun__Js__isCallable(val: JsValue): bool;
    fn Bun__Js__callForRunningScript(
        cb: JsValue,
        global: JsGlobalPtr,
        this_val: JsValue,
        args: ([*]const JsValue!)?,
        arg_count: usize,
        out_val: *JsValue!,
    ): bool;
    fn Bun__Js__coerceToI32(val: JsValue, global: JsGlobalPtr, out_i32: *i32!): bool;
    fn Bun__Js__fastGetMaxHeaderPairs(obj: JsValue, global: JsGlobalPtr, out_has: *bool!, out_num: *f64!): bool;
    fn Bun__Js__throwNotInitialized(global: JsGlobalPtr);
    fn Bun__Js__throwInvalidArgValue(global: JsGlobalPtr, name_ptr: ([*]const u8!)?, name_len: usize, val: JsValue);
    fn Bun__Js__throwTypeError(global: JsGlobalPtr, ptr: ([*]const u8!)?, len: usize);
    fn Bun__Js__throwOutOfMemory(global: JsGlobalPtr);
}

/// Owned pinned ArrayBuffer guard with deterministic RAII unpin.
pub struct OwnedPinnedBuffer {
    handle: PinnedArrayBufferHandle = null,

    fn isPinned(): bool {
        return _.handle != null;
    }

    fn replace(*_, new_handle: PinnedArrayBufferHandle) {
        if (_.handle != null) {
            unsafe { Bun__Js__unpinArrayBuffer(_.handle); }
        }
        _.handle = new_handle;
    }

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__Js__unpinArrayBuffer(_.handle); }
            _.handle = null;
        }
    }
}

/// Owned parser state with RAII destruction of underlying `MessageParser`.
pub struct ParserState {
    tag: StateTag = StateTag.New,
    parser: MessageParserHandle = null,

    fn setState(*_, new_tag: StateTag, new_parser: MessageParserHandle) {
        if (_.parser != null) {
            unsafe { Bun__Http1__parserDrop(_.parser); }
            _.parser = null;
        }
        _.tag = new_tag;
        _.parser = new_parser;
    }

    fn getParser(): *!? {
        if (_.tag == StateTag.Initialized) {
            return _.parser;
        }
        return null;
    }

    ~init() {
        if (_.parser != null) {
            unsafe { Bun__Http1__parserDrop(_.parser); }
            _.parser = null;
        }
        _.tag = StateTag.Closed;
    }
}

pub struct HTTPParser {
    state: ParserState = ParserState{},
    generation: u64 = 0,
    has_flushed: bool = false,
    progress: Progress = Progress.BeforeFirstMessage,
    /// When the current message started, or 0 between messages.
    start_time: u64 = 0,

    static fn constructor(): HTTPParser {
        return HTTPParser{};
    }

    static fn call() {}

    fn ignore() {}

    fn close(*_) {
        _.setState(StateTag.Closed, null);
    }

    fn remove(*_, this_value: JsValue, cx: JsScopePtr)!ParserError {
        if (_.state.tag != StateTag.Initialized) {
            return;
        }
        _.setState(StateTag.Removed, null);
        const global = unsafe { Bun__HTTPParser__scopeGlobal(cx) };
        _.updateConnections(this_value, global)?;
    }

    fn initialize(
        *_,
        this_value: JsValue,
        cx: JsScopePtr,
        kind_i32: i32,
        type_value: JsValue,
        _resource: JsValue,
        has_max_header_size: bool,
        max_header_size_f64: f64,
        has_lenient_flags: bool,
        lenient_flags_f64: f64,
        connections: JsValue,
    )!ParserError {
        if (_.isClosed()) {
            return;
        }
        const global = unsafe { Bun__HTTPParser__scopeGlobal(cx) };
        let kind = MessageKind.Request;
        if (kind_i32 == REQUEST) {
            kind = MessageKind.Request;
        } else if (kind_i32 == RESPONSE) {
            kind = MessageKind.Response;
        } else {
            const name = "type";
            unsafe { Bun__Js__throwInvalidArgValue(global, name.ptr, name.len, type_value); }
            return error.JsException;
        }

        if (!unsafe { Bun__HTTPParser__setConnections(this_value, global, connections) }) {
            return;
        }

        let max_hdr: u64 = 0;
        if (has_max_header_size && max_header_size_f64 > 0.0) {
            max_hdr = @as(u64, @intFromFloat(max_header_size_f64));
        }
        if (max_hdr == 0) {
            max_hdr = @as(u64, unsafe { Bun__Http__maxHeaderSize() });
        }
        if (max_hdr > JS_STRING_MAX_LENGTH) {
            max_hdr = JS_STRING_MAX_LENGTH;
        }

        let lenient_bits: u32 = 0;
        if (has_lenient_flags) {
            const as_i32 = @as(i32, @intFromFloat(lenient_flags_f64));
            if (@as(f64, @floatFromInt(as_i32)) == lenient_flags_f64) {
                lenient_bits = @bitCast(as_i32);
            }
        }
        lenient_bits = lenient_bits & (LENIENT_ALL | LENIENT_HEADER_VALUE_RELAXED);

        const parser = unsafe { Bun__Http1__parserNew(@intFromEnum(kind), lenient_bits, max_hdr) };
        _.setState(StateTag.Initialized, parser);
        _.has_flushed = false;
        _.progress = Progress.BeforeFirstMessage;

        if (unsafe { Bun__Js__isUndefinedOrNull(connections) }) {
            return;
        }
        // So that a connection that sends nothing expires.
        _.start_time = unsafe { uv_hrtime() };
        _.updateConnections(this_value, global)?;
    }

    fn setState(*_, tag: StateTag, parser: MessageParserHandle) {
        _.state.setState(tag, parser);
        _.generation += 1;
    }

    fn isClosed(): bool {
        return _.state.tag == StateTag.Closed;
    }

    fn updateConnections(this_value: JsValue, global: JsGlobalPtr)!ParserError {
        const is_listed = _.state.tag != StateTag.Removed;
        const is_active = is_listed && _.start_time != 0;
        if (!unsafe { Bun__HTTPParser__updateConnections(this_value, global, is_listed, is_active) }) {
            return error.JsException;
        }
    }

    fn execute(*_, this_value: JsValue, cx: JsScopePtr, input_val: JsValue): JsValue!ParserError {
        const global = unsafe { Bun__HTTPParser__scopeGlobal(cx) };
        let input = ArrayBufferView{};
        if (!unsafe { Bun__Js__asArrayBuffer(input_val, global, &input) } || input.is_array_buffer_only) {
            return JS_VALUE_UNDEFINED;
        }

        let lasting_error: u32 = 0;
        if (_.state.tag == StateTag.New) {
            unsafe { Bun__Js__throwNotInitialized(global); }
            return error.JsException;
        } else if (_.state.tag == StateTag.Removed) {
            return unsafe { Bun__Js__numberFromU64(@as(u64, input.byte_len)) };
        } else if (_.state.tag == StateTag.Closed) {
            return JS_VALUE_UNDEFINED;
        } else {
            lasting_error = unsafe { Bun__Http1__parserError(_.state.parser) };
        }

        let cached_val: JsValue = JS_VALUE_ZERO;
        if (unsafe { Bun__HTTPParser__inputGetCached(this_value, &cached_val) }) {
            const msg = "HTTPParser.execute is not reentrant";
            unsafe { Bun__Js__throwTypeError(global, msg.ptr, msg.len); }
            return error.JsException;
        }

        if (lasting_error != 0) {
            return _.report(global, lasting_error, input.byte_len);
        }

        unsafe { Bun__HTTPParser__inputSetCached(this_value, global, input.value); }
        let drv = Driver{
            parser_obj: _,
            this_value: this_value,
            global: global,
            generation: _.generation,
        };
        const res = drv.read(*input);
        unsafe { Bun__HTTPParser__inputSetCached(this_value, global, JS_VALUE_ZERO); }
        return res;
    }

    fn finish(*_, this_value: JsValue, cx: JsScopePtr): JsValue!ParserError {
        const global = unsafe { Bun__HTTPParser__scopeGlobal(cx) };
        if (_.state.tag == StateTag.New) {
            unsafe { Bun__Js__throwNotInitialized(global); }
            return error.JsException;
        }
        let eof = @intFromEnum(EofTag.Ignored);
        const p = _.state.getParser();
        if (p != null) {
            eof = unsafe { Bun__Http1__parserFinish(p) };
        }
        if (eof == @intFromEnum(EofTag.Ignored)) {
            return JS_VALUE_UNDEFINED;
        }
        if (eof == @intFromEnum(EofTag.CutsMessageShort)) {
            if (_.isUpgrade()) {
                return JS_VALUE_UNDEFINED;
            }
            return createError(global, @intFromEnum(ParseErrorCode.UnexpectedEof), 0);
        }
        let drv = Driver{
            parser_obj: _,
            this_value: this_value,
            global: global,
            generation: _.generation,
        };
        const empty_input = ArrayBufferView{};
        drv.onMessageComplete(empty_input) catch |e| {
            if (e == error.JsException) return error.JsException;
            return JS_VALUE_UNDEFINED;
        };
        return JS_VALUE_UNDEFINED;
    }

    fn isUpgrade(): bool {
        const p = _.state.getParser();
        if (p == null) return false;
        return unsafe { Bun__Http1__parserIsUpgrade(p) };
    }

    fn report(global: JsGlobalPtr, err_code: u32, bytes_parsed: usize): JsValue {
        if (_.isUpgrade()) {
            return unsafe { Bun__Js__numberFromU64(@as(u64, bytes_parsed)) };
        }
        return createError(global, err_code, bytes_parsed);
    }

    fn pause(*_) {
        const p = _.state.getParser();
        if (p != null) {
            unsafe { Bun__Http1__parserPause(p); }
        }
    }

    fn @"resume"(*_) {
        const p = _.state.getParser();
        if (p != null) {
            unsafe { Bun__Http1__parserResume(p); }
        }
    }

    fn getCurrentBuffer(this_value: JsValue, cx: JsScopePtr): JsValue!ParserError {
        if (_.isClosed()) {
            return JS_VALUE_UNDEFINED;
        }
        const global = unsafe { Bun__HTTPParser__scopeGlobal(cx) };
        let cached_val: JsValue = JS_VALUE_ZERO;
        let view = ArrayBufferView{};
        if (unsafe { Bun__HTTPParser__inputGetCached(this_value, &cached_val) }) {
            * = unsafe { Bun__Js__asArrayBuffer(cached_val, global, &view) };
        }
        let out_val: JsValue = JS_VALUE_UNDEFINED;
        if (!unsafe { Bun__Js__createBuffer(global, view.ptr, view.byte_len, &out_val) }) {
            return error.JsException;
        }
        return out_val;
    }

    fn duration(): f64? {
        if (_.isClosed()) return null;
        if (_.start_time == 0) return 0.0;
        const now = unsafe { uv_hrtime() };
        const diff = if (now >= _.start_time) now - _.start_time else 0;
        return @as(f64, @floatFromInt(diff)) / 1.0e6;
    }

    fn headersCompleted(): bool? {
        if (_.isClosed()) return null;
        return _.progress == Progress.HeadComplete;
    }

    fn isIdle(): bool {
        return !_.isClosed() && (_.start_time == 0 || _.progress == Progress.BeforeFirstMessage);
    }

    fn isExpired(headers_deadline: u64, request_deadline: u64): bool {
        const st = _.start_time;
        return !_.isClosed() && (st < request_deadline || (st < headers_deadline && _.progress != Progress.HeadComplete));
    }

    ~init() {}
}

/// One call of `execute()` or `finish()`. No borrow of parser or input lasts across JS calls.
pub struct Driver {
    parser_obj: *HTTPParser!,
    this_value: JsValue = JS_VALUE_ZERO,
    global: JsGlobalPtr = null,
    generation: u64 = 0,

    fn read(*_, input: *ArrayBufferView): JsValue!ParserError {
        let pinned = OwnedPinnedBuffer{};
        if (input.shared || input.detached) {
            _.pin(input, *pinned)?;
        }

        while (true) {
            const p = _.getParser() catch |e| {
                if (e == error.Replaced) {
                    return unsafe { Bun__Js__numberFromU64(@as(u64, input.byte_len)) };
                }
                return error.JsException;
            };
            const event = unsafe { Bun__Http1__parserAdvance(p, input.ptr, input.byte_len) };

            const done_opt = _.handle(event, input, *pinned) catch |e| {
                const abort_code = mapCallbackAbortError(event.tag);
                const p2 = _.getParser() catch null;
                if (p2 != null) {
                    * = unsafe { Bun__Http1__parserAbort(p2.?, null, 0, abort_code) };
                }
                if (e == error.Replaced) {
                    return unsafe { Bun__Js__numberFromU64(@as(u64, input.byte_len)) };
                }
                return error.JsException;
            };

            if (result := done_opt) {
                return result;
            }
        }
    }

    fn handle(*_, event: ParserEventRaw, input: *ArrayBufferView, pinned: *OwnedPinnedBuffer): (JsValue?)!ParserError {
        const is_over = event.tag == @intFromEnum(EventTag.Done) ||
            event.tag == @intFromEnum(EventTag.DoneInBody) ||
            event.tag == @intFromEnum(EventTag.Failed);
        if (!is_over && !pinned.isPinned()) {
            _.pin(input, pinned)?;
        }

        if (event.tag == @intFromEnum(EventTag.MessageBegin)) {
            _.onMessageBegin()?;
            return null;
        }
        if (event.tag == @intFromEnum(EventTag.FieldLimitNeeded)) {
            _.readFieldLimit()?;
            return null;
        }
        if (event.tag == @intFromEnum(EventTag.FieldsFull)) {
            _.flush(input.*)?;
            return null;
        }
        if (event.tag == @intFromEnum(EventTag.HeadComplete)) {
            return _.onHeadComplete(input.*);
        }
        if (event.tag == @intFromEnum(EventTag.Body)) {
            const buf = _.createSliceBuffer(input.*, event.range_start, event.range_end)?;
            _.onBody(buf)?;
            return null;
        }
        if (event.tag == @intFromEnum(EventTag.MessageComplete)) {
            _.onMessageComplete(input.*)?;
            return null;
        }
        if (event.tag == @intFromEnum(EventTag.Done)) {
            return unsafe { Bun__Js__numberFromU64(@as(u64, event.consumed)) };
        }
        if (event.tag == @intFromEnum(EventTag.DoneInBody)) {
            const buf = _.createSliceBuffer(input.*, event.range_start, input.byte_len)?;
            _.onBody(buf)?;
            return unsafe { Bun__Js__numberFromU64(@as(u64, input.byte_len)) };
        }
        // Failed
        return unsafe { _.parser_obj.report(_.global, event.error_code, event.consumed) };
    }

    fn pin(*_, input: *ArrayBufferView, pinned: *OwnedPinnedBuffer)!ParserError {
        let val = input.value;
        if (!input.detached && (input.shared || input.can_be_freed_while_pinned)) {
            let copied: JsValue = JS_VALUE_UNDEFINED;
            if (!unsafe { Bun__Js__createBuffer(_.global, input.ptr, input.byte_len, &copied) }) {
                return error.JsException;
            }
            val = copied;
        }
        let pinned_view = ArrayBufferView{};
        const pin_handle = unsafe { Bun__Js__pinArrayBuffer(_.global, val, &pinned_view) };
        if (pin_handle == null) {
            unsafe { Bun__Js__throwOutOfMemory(_.global); }
            return error.JsException;
        }
        pinned.replace(pin_handle);
        input.* = pinned_view;
        if (input.detached) {
            const msg = "Buffer is detached";
            unsafe { Bun__Js__throwTypeError(_.global, msg.ptr, msg.len); }
            return error.JsException;
        }
        unsafe { Bun__HTTPParser__inputSetCached(_.this_value, _.global, val); }
    }

    fn checkGeneration()!ParserError {
        if (unsafe { _.parser_obj.generation } != _.generation) {
            return error.Replaced;
        }
    }

    fn getParser(): MessageParserHandle!ParserError {
        _.checkGeneration()?;
        const p = unsafe { _.parser_obj.state.getParser() };
        if (p == null) return error.Replaced;
        return p;
    }

    fn callback(cb: Callback): (JsValue?)!ParserError {
        let val: JsValue = JS_VALUE_UNDEFINED;
        if (!unsafe { Bun__Js__getIndex(_.this_value, _.global, @intFromEnum(cb), &val) }) {
            return error.JsException;
        }
        _.checkGeneration()?;
        if (unsafe { Bun__Js__isCallable(val) }) {
            return val;
        }
        return null;
    }

    fn call(cb: JsValue, args: []const JsValue): JsValue!ParserError {
        let out_val: JsValue = JS_VALUE_UNDEFINED;
        const ptr: ([*]const JsValue!)? = if (args.len > 0) args.ptr else null;
        if (!unsafe { Bun__Js__callForRunningScript(cb, _.global, _.this_value, ptr, args.len, &out_val) }) {
            return error.JsException;
        }
        _.checkGeneration()?;
        return out_val;
    }

    fn onMessageBegin(*_)!ParserError {
        unsafe {
            _.parser_obj.progress = Progress.InHead;
            _.parser_obj.start_time = uv_hrtime();
            _.parser_obj.updateConnections(_.this_value, _.global)?;
        }
        const cb_opt = _.callback(Callback.MessageBegin)?;
        if (cb := cb_opt) {
            let empty_args: [0]JsValue = undefined;
            * = _.call(cb, empty_args[0..0])?;
        }
    }

    fn readFieldLimit(*_)!ParserError {
        let has_val = false;
        let max_val: f64 = 0.0;
        if (!unsafe { Bun__Js__fastGetMaxHeaderPairs(_.this_value, _.global, &has_val, &max_val) }) {
            return error.JsException;
        }
        if (has_val && max_val > 0.0) {
            const p = _.getParser()?;
            const half = @as(u64, @intFromFloat(max_val / 2.0));
            unsafe { Bun__Http1__parserSetMaxFields(p, half); }
        }
    }

    fn onHeadComplete(*_, input: ArrayBufferView): (JsValue?)!ParserError {
        unsafe { _.parser_obj.progress = Progress.HeadComplete; }
        const cb_opt = _.callback(Callback.HeadersComplete)?;
        if (cb_opt == null) {
            return null;
        }
        const cb = cb_opt.?;

        let headers = JS_VALUE_UNDEFINED;
        let url = JS_VALUE_UNDEFINED;
        if (unsafe { _.parser_obj.has_flushed }) {
            _.flush(input)?;
        } else {
            const pair = _.createHeadersAndUrl(input, JS_VALUE_UNDEFINED)?;
            headers = pair.headers;
            url = pair.url;
        }

        const p = _.getParser()?;
        const meta = unsafe { Bun__Http1__parserHeadMeta(p, input.ptr, input.byte_len) };
        unsafe { Bun__Http1__parserClearFields(p); }

        let method_val = JS_VALUE_UNDEFINED;
        let status_code_val = JS_VALUE_UNDEFINED;
        let status_text_val = JS_VALUE_UNDEFINED;
        if (meta.kind == @intFromEnum(MessageKind.Request)) {
            method_val = unsafe { Bun__Js__numberFromI32(@as(i32, meta.method)) };
        } else {
            status_code_val = unsafe { Bun__Js__numberFromI32(@as(i32, meta.status_code)) };
            status_text_val = unsafe { Bun__Js__createLatin1String(_.global, meta.start_line_ptr, meta.start_line_len) };
        }

        const args: [9]JsValue = [
            unsafe { Bun__Js__numberFromI32(@as(i32, meta.major_version)) },
            unsafe { Bun__Js__numberFromI32(@as(i32, meta.minor_version)) },
            headers,
            method_val,
            url,
            status_code_val,
            status_text_val,
            unsafe { Bun__Js__boolean(meta.is_upgrade) },
            unsafe { Bun__Js__boolean(meta.should_keep_alive) },
        ];

        const ret = _.call(cb, args[0..9])?;
        let answer: i32 = 0;
        if (!unsafe { Bun__Js__coerceToI32(ret, _.global, &answer) }) {
            return error.JsException;
        }

        if (answer == AFTER_HEAD_BODY) {
            return null;
        }
        if (answer == AFTER_HEAD_NO_BODY) {
            const p2 = _.getParser()?;
            unsafe { Bun__Http1__parserSkipBody(p2); }
            return null;
        }
        if (answer == AFTER_HEAD_UPGRADE) {
            const p2 = _.getParser()?;
            unsafe { Bun__Http1__parserSwitchProtocol(p2); }
            return null;
        }

        const err_code = if (answer == AFTER_HEAD_PAUSE)
            @intFromEnum(ParseErrorCode.PausedAfterHead)
        else
            @intFromEnum(ParseErrorCode.HeadCompleteCallback);

        const p3 = _.getParser()?;
        const consumed = unsafe { Bun__Http1__parserAbort(p3, input.ptr, input.byte_len, err_code) };
        return unsafe { _.parser_obj.report(_.global, err_code, consumed) };
    }

    fn onBody(*_, body: JsValue)!ParserError {
        const cb_opt = _.callback(Callback.Body)?;
        if (cb := cb_opt) {
            const args: [1]JsValue = [body];
            * = _.call(cb, args[0..1])?;
        }
    }

    fn onMessageComplete(*_, input: ArrayBufferView)!ParserError {
        unsafe {
            _.parser_obj.start_time = 0;
            _.parser_obj.updateConnections(_.this_value, _.global)?;
        }
        const p = _.getParser()?;
        const field_count = unsafe { Bun__Http1__parserFieldCount(p, input.ptr, input.byte_len) };
        if (field_count > 0) {
            _.flush(input)?;
        }
        const cb_opt = _.callback(Callback.MessageComplete)?;
        if (cb := cb_opt) {
            let empty_args: [0]JsValue = undefined;
            * = _.call(cb, empty_args[0..0])?;
        }
    }

    fn flush(*_, input: ArrayBufferView)!ParserError {
        const cb_opt = _.callback(Callback.Headers)?;
        if (cb_opt == null) return;
        const empty_str = unsafe { Bun__Js__emptyString(_.global) };
        const pair = _.createHeadersAndUrl(input, empty_str)?;
        const args: [2]JsValue = [pair.headers, pair.url];
        * = _.call(cb_opt.?, args[0..2])?;
        unsafe { _.parser_obj.has_flushed = true; }
        const p = _.getParser()?;
        unsafe { Bun__Http1__parserClearUrl(p); }
    }

    fn createHeadersAndUrl(input: ArrayBufferView, url_of_response: JsValue): HeadersAndUrl!ParserError {
        const p = _.getParser()?;
        const count = unsafe { Bun__Http1__parserFieldCount(p, input.ptr, input.byte_len) };
        let headers: JsValue = JS_VALUE_UNDEFINED;
        if (!unsafe { Bun__Js__createEmptyArray(_.global, 2 * count, &headers) }) {
            return error.JsException;
        }
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const pair = unsafe { Bun__Http1__parserFieldAt(p, input.ptr, input.byte_len, i) };
            const name_val = unsafe { Bun__Js__createLatin1String(_.global, pair.name_ptr, pair.name_len) };
            const val_val = unsafe { Bun__Js__createLatin1String(_.global, pair.value_ptr, pair.value_len) };
            const idx: u32 = @intCast(i * 2);
            if (!unsafe { Bun__Js__putIndex(headers, _.global, idx, name_val) }) {
                return error.JsException;
            }
            if (!unsafe { Bun__Js__putIndex(headers, _.global, idx + 1, val_val) }) {
                return error.JsException;
            }
        }
        const meta = unsafe { Bun__Http1__parserHeadMeta(p, input.ptr, input.byte_len) };
        let url = url_of_response;
        if (meta.kind == @intFromEnum(MessageKind.Request)) {
            url = unsafe { Bun__Js__createLatin1String(_.global, meta.start_line_ptr, meta.start_line_len) };
        }
        return HeadersAndUrl{ headers: headers, url: url };
    }

    fn createSliceBuffer(input: ArrayBufferView, start: usize, end: usize): JsValue!ParserError {
        let out_val: JsValue = JS_VALUE_UNDEFINED;
        let ptr: ([*]const u8!)? = null;
        let len: usize = 0;
        if (input.ptr != null && start <= end && end <= input.byte_len) {
            const sub = unsafe { input.ptr.?[start..end] };
            ptr = sub.ptr;
            len = sub.len;
        }
        if (!unsafe { Bun__Js__createBuffer(_.global, ptr, len, &out_val) }) {
            return error.JsException;
        }
        return out_val;
    }
}

pub struct HeadersAndUrl {
    headers: JsValue = JS_VALUE_UNDEFINED,
    url: JsValue = JS_VALUE_UNDEFINED,
}

fn mapCallbackAbortError(event_tag: u8): u32 {
    if (event_tag == @intFromEnum(EventTag.MessageBegin)) {
        return @intFromEnum(ParseErrorCode.MessageBeginCallback);
    }
    if (event_tag == @intFromEnum(EventTag.HeadComplete)) {
        return @intFromEnum(ParseErrorCode.HeadCompleteCallback);
    }
    if (event_tag == @intFromEnum(EventTag.MessageComplete)) {
        return @intFromEnum(ParseErrorCode.MessageCompleteCallback);
    }
    return @intFromEnum(ParseErrorCode.Callback);
}

pub fn createError(global: JsGlobalPtr, err_code: u32, bytes_parsed: usize): JsValue {
    const title = "Parse Error";
    const obj = unsafe { Bun__Js__createErrorInstance(global, title.ptr, title.len) };
    const k_bytes = "bytesParsed";
    const v_bytes = unsafe { Bun__Js__numberFromU64(@as(u64, bytes_parsed)) };
    unsafe { Bun__Js__putNamed(obj, global, k_bytes.ptr, k_bytes.len, v_bytes); }

    let code_len: usize = 0;
    const code_ptr = unsafe { Bun__Http1__errorCodeStr(err_code, &code_len) };
    const k_code = "code";
    const v_code = unsafe { Bun__Js__createLatin1String(global, code_ptr, code_len) };
    unsafe { Bun__Js__putNamed(obj, global, k_code.ptr, k_code.len, v_code); }

    let reason_len: usize = 0;
    const reason_ptr = unsafe { Bun__Http1__errorReasonStr(err_code, &reason_len) };
    const k_reason = "reason";
    const v_reason = unsafe { Bun__Js__createLatin1String(global, reason_ptr, reason_len) };
    unsafe { Bun__Js__putNamed(obj, global, k_reason.ptr, k_reason.len, v_reason); }

    return obj;
}

fn createMethodNames(global: JsGlobalPtr, only_http1: bool): JsValue!ParserError {
    const total = unsafe { Bun__Http1__methodCount() };
    let count: usize = 0;
    let i: usize = 0;
    while (i < total) : (i += 1) {
        if (!only_http1 || unsafe { Bun__Http1__isHttp1Method(@intCast(i)) }) {
            count += 1;
        }
    }
    let arr: JsValue = JS_VALUE_UNDEFINED;
    if (!unsafe { Bun__Js__createEmptyArray(global, count, &arr) }) {
        return error.JsException;
    }
    let out_idx: u32 = 0;
    let j: usize = 0;
    while (j < total) : (j += 1) {
        if (!only_http1 || unsafe { Bun__Http1__isHttp1Method(@intCast(j)) }) {
            let name_len: usize = 0;
            const name_ptr = unsafe { Bun__Http1__methodName(j, &name_len) };
            const s = unsafe { Bun__Js__createUtf8String(global, name_ptr, name_len) };
            if (!unsafe { Bun__Js__putIndex(arr, global, out_idx, s) }) {
                return error.JsException;
            }
            out_idx += 1;
        }
    }
    return arr;
}

pub fn createMethods(global: JsGlobalPtr): JsValue!ParserError {
    return createMethodNames(global, true);
}

pub fn createAllMethods(global: JsGlobalPtr): JsValue!ParserError {
    return createMethodNames(global, false);
}

fn putConstI32(obj: JsValue, global: JsGlobalPtr, name: []const u8, value: i32) {
    const js_val = unsafe { Bun__Js__numberFromI32(value) };
    unsafe { Bun__Js__putNamed(obj, global, name.ptr, name.len, js_val); }
}

pub fn createConstructor(global: JsGlobalPtr): JsValue {
    const ctor = unsafe { Bun__HTTPParser__getConstructor(global) };
    putConstI32(ctor, global, "REQUEST", REQUEST);
    putConstI32(ctor, global, "RESPONSE", RESPONSE);
    putConstI32(ctor, global, "kOnMessageBegin", @intCast(@intFromEnum(Callback.MessageBegin)));
    putConstI32(ctor, global, "kOnHeaders", @intCast(@intFromEnum(Callback.Headers)));
    putConstI32(ctor, global, "kOnHeadersComplete", @intCast(@intFromEnum(Callback.HeadersComplete)));
    putConstI32(ctor, global, "kOnBody", @intCast(@intFromEnum(Callback.Body)));
    putConstI32(ctor, global, "kOnMessageComplete", @intCast(@intFromEnum(Callback.MessageComplete)));
    putConstI32(ctor, global, "kOnExecute", @intCast(@intFromEnum(Callback.Execute)));
    putConstI32(ctor, global, "kOnTimeout", @intCast(@intFromEnum(Callback.Timeout)));
    putConstI32(ctor, global, "kLenientNone", @bitCast(LENIENT_NONE));
    putConstI32(ctor, global, "kLenientHeaders", @bitCast(LENIENT_HEADERS));
    putConstI32(ctor, global, "kLenientChunkedLength", @bitCast(LENIENT_CHUNKED_LENGTH));
    putConstI32(ctor, global, "kLenientKeepAlive", @bitCast(LENIENT_KEEP_ALIVE));
    putConstI32(ctor, global, "kLenientTransferEncoding", @bitCast(LENIENT_TRANSFER_ENCODING));
    putConstI32(ctor, global, "kLenientVersion", @bitCast(LENIENT_VERSION));
    putConstI32(ctor, global, "kLenientDataAfterClose", @bitCast(LENIENT_DATA_AFTER_CLOSE));
    putConstI32(ctor, global, "kLenientOptionalLFAfterCR", @bitCast(LENIENT_OPTIONAL_LF_AFTER_CR));
    putConstI32(ctor, global, "kLenientOptionalCRLFAfterChunk", @bitCast(LENIENT_OPTIONAL_CRLF_AFTER_CHUNK));
    putConstI32(ctor, global, "kLenientOptionalCRBeforeLF", @bitCast(LENIENT_OPTIONAL_CR_BEFORE_LF));
    putConstI32(ctor, global, "kLenientSpacesAfterChunkSize", @bitCast(LENIENT_SPACES_AFTER_CHUNK_SIZE));
    putConstI32(ctor, global, "kLenientHeaderValueRelaxed", @bitCast(LENIENT_HEADER_VALUE_RELAXED));
    putConstI32(ctor, global, "kLenientAll", @bitCast(LENIENT_ALL));
    return ctor;
}
