// Source: bun-v1.5.0 src/jsc/webcore/structured_clone.rs | Eco: bun-only

//! `structuredClone()`, `postMessage()`, `serialize()` of `bun:jsc` and `node:v8`, and advanced IPC.

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsLocal = i64;
pub type JSObject = *!?;
pub type JSArray = *!?;
pub type JSArrayBuffer = *!?;
pub type JSArrayBufferView = *!?;
pub type BufferSource = *!?;
pub type TransferList = *!?;
pub type RawMarkedList = *!?;
pub type RawMessage = *!?;
pub type RawAttachments = *!?;
pub type RawByteVec = *!?;
pub type RawScratch = *!?;
pub type RawScratchBox = *!?;
pub type JsError = *!?;
pub type OpaquePtr = *!?;

pub const NO_ERROR: JsError = null;
pub const JS_NULL: JsLocal = 0;
pub const DOM_EXCEPTION_DATA_CLONE_ERROR: u8 = 25;

/// How deep the graph is followed on the native stack at a time.
pub const MAX_NESTED_CALLS: u32 = 16;
/// `minBytesOfSharedString`. A message shares such a string with the sender.
pub const LONG_STRING: usize = 256;
/// How many cheap steps there are between two looks at whether to stop.
pub const STEPS_PER_POLL: u32 = 1 << 16;
/// Of each list in `Scratch`.
pub const MAX_KEPT_ITEMS: usize = 1 << 12;

pub type PortAtFn = *const fn (OpaquePtr, usize, *bool!): JsLocal;
pub type RacyBytesCallback = *const fn (OpaquePtr, [*]const u8!, usize): JsLocal;

pub @c {
    fn SC__JsHeap__checkTermination(heap: JsHeap): u8;
    fn SC__JsHeap__stackOverflow(heap: JsHeap): JsError;
    fn SC__JsHeap__typeError(heap: JsHeap, msg_ptr: [*]const u8!, msg_len: usize): JsError;
    fn SC__JsHeap__domException(heap: JsHeap, code: u8, msg_ptr: [*]const u8!, msg_len: usize): JsError;
    fn SC__JsHeap__fromJsErrorKind(kind: u8): JsError;
    fn SC__JsHeap__shareBytes(heap: JsHeap, bytes: RawByteVec, kind: u8, out_err: *JsError!): JsLocal;

    fn SC__JsScope__heap(cx: JsScope): JsHeap;
    fn SC__JsScope__catchThrown(cx: JsScope): bool;
    fn SC__JsScope__takeTermination(cx: JsScope): bool;

    fn SC__JsLocal__isUndefinedOrNull(value: JsLocal): bool;
    fn SC__JsLocal__downcastObject(value: JsLocal): JSObject;
    fn SC__JsLocal__downcastArrayBuffer(value: JsLocal): JSArrayBuffer;
    fn SC__JsLocal__downcastArrayBufferView(value: JsLocal): JSArrayBufferView;
    fn SC__JsLocal__asString(value: JsLocal): *!?;
    fn SC__JSString__resolve(str_obj: *!?, heap: JsHeap): u8;
    fn SC__JSString__eqAscii(str_obj: *!?, heap: JsHeap, ptr: [*]const u8!, len: usize): bool;
    fn SC__JSObject__getNamedIfExists(
        obj: JSObject,
        cx: JsScope,
        name_ptr: [*]const u8!,
        name_len: usize,
        out_found: *bool!,
        out_err: *JsError!,
    ): JsLocal;
    fn SC__JSArray__asValue(arr: JSArray): JsLocal;
    fn SC__JSArrayBuffer__isDetached(buf: JSArrayBuffer): bool;
    fn SC__JSArrayBuffer__upcastSource(buf: JSArrayBuffer): BufferSource;
    fn SC__JSArrayBufferView__isDetached(view: JSArrayBufferView): bool;
    fn SC__JSArrayBufferView__upcastSource(view: JSArrayBufferView): BufferSource;
    fn SC__BufferSource__withRacyBytes(
        source: BufferSource,
        heap: JsHeap,
        ctx: OpaquePtr,
        cb: RacyBytesCallback,
    ): JsLocal;

    fn SC__MarkedList__create(heap: JsHeap): RawMarkedList;
    fn SC__MarkedList__destroy(list: RawMarkedList);
    fn SC__TransferList__readOptions(cx: JsScope, options: JsLocal, list: RawMarkedList): JsError;
    fn SC__TransferList__readSequence(cx: JsScope, seq: JsLocal, list: RawMarkedList): JsError;
    fn SC__TransferList__unlessEmpty(list: RawMarkedList): TransferList;
    fn SC__TransferList__len(list: TransferList): usize;
    fn SC__TransferList__getObject(list: TransferList, index: usize): JSObject;
    fn SC__TransferList__objectAsValue(obj: JSObject): JsLocal;
    fn SC__JSObject__isMessagePortRef(obj: JSObject): bool;

    fn SC__Attachments__create(): RawAttachments;
    fn SC__Attachments__destroy(att: RawAttachments);
    fn SC__ByteVec__create(): RawByteVec;
    fn SC__ByteVec__destroy(vec: RawByteVec);

    fn SC__Message__createEmpty(): RawMessage;
    fn SC__Message__destroy(msg: RawMessage);
    fn SC__Message__write(
        msg: RawMessage,
        cx: JsScope,
        value: JsLocal,
        context: u8,
        has_dest: bool,
        dest: u8,
        transfer_list: TransferList,
    ): u64;
    fn SC__Message__consume(
        msg: RawMessage,
        heap: JsHeap,
        port_ctx: OpaquePtr,
        port_fn: PortAtFn,
        out_failure: *u64!,
    ): JsLocal;

    fn SC__Serializer__serialize(
        cx: JsScope,
        value: JsLocal,
        context: u8,
        has_dest: bool,
        dest: u8,
        dialect: u8,
        has_version: bool,
        transferred: TransferList,
        attachments: RawAttachments,
        out_bytes: *RawByteVec!,
    ): u64;
    fn SC__Deserializer__readBytes(
        heap: JsHeap,
        bytes_ptr: [*]const u8!,
        bytes_len: usize,
        context: u8,
        has_dest: bool,
        dest: u8,
        out_failure: *u64!,
    ): JsLocal;
    fn SC__Copier__tryCopy(
        heap: JsHeap,
        value: JsLocal,
        out_copied: *bool!,
        out_failure: *u64!,
    ): JsLocal;

    fn SC__Scratch__get(): RawScratch;
    fn SC__ScratchBox__create(kind: u8): RawScratchBox;
    fn SC__ScratchBox__destroy(kind: u8, ptr: RawScratchBox);
    fn SC__PortIndexVec__create(cap: usize): *!?;
    fn SC__PortIndexVec__push(vec: *!?, index: usize): bool;
    fn SC__PortIndexVec__get(vec: *!?, index: usize, out_ok: *bool!): usize;
    fn SC__PortIndexVec__destroy(vec: *!?);
}

pub enum JsErrorKind: u8 {
    Ok = 0,
    Thrown = 1,
    OutOfMemory = 2,
    Terminated = 3,
}

pub enum Context: u8 {
    Default = 0,
    WorkerPostMessage = 1,
    Ipc = 2,
    Storage = 3,
}

pub enum SerializeFor: u8 {
    Storage = 0,
    AnotherProcess = 1,
}

pub enum Dialect: u8 {
    Wire = 0,
    Memory = 1,
}

pub enum SharedBytesAs: u8 {
    SharedArrayBuffer = 0,
    Buffer = 1,
}

/// As wide as a value, so that a `Result` of either fits two registers.
pub enum Failure: u64 {
    /// Not yet: what is left to do is in the frames, to which the caller adds its own.
    Suspended = 1,
    /// Not yet: there was a terminator in the place of a string.
    NoString = 2,
    /// Not yet: there was `ABSENT` in the place of a value.
    Absent = 3,
    Thrown = 4,
    TerminationTaken = 5,
    OutOfMemory = 6,
    StackOverflow = 7,
    Invalid = 8,
    Unspecified = 9,
    DataClone = 10,
    Untransferable = 11,
    BufferListedTwice = 12,
    BufferOfWasmMemory = 13,
    BufferDetachedMeanwhile = 14,
    PortListedTwice = 15,
    PortNotListed = 16,
    PortIsGone = 17,
    PortIsSource = 18,
    InvalidTransferable = 19,

    static fn fromCode(code: u64): Failure? {
        if (code == 0 || code > 19) return null;
        return @enumFromInt(code);
    }

    static fn fromJsError(kind: JsErrorKind): Failure {
        return switch (kind) {
            .Thrown => .Thrown,
            .OutOfMemory => .OutOfMemory,
            .Terminated => .TerminationTaken,
            .Ok => .Unspecified,
        };
    }

    static fn fromAllocError(): Failure {
        return .OutOfMemory;
    }

    fn intoError(heap: JsHeap): JsError {
        if (_ == .Thrown) return unsafe { SC__JsHeap__fromJsErrorKind(1) };
        if (_ == .TerminationTaken) return unsafe { SC__JsHeap__fromJsErrorKind(3) };
        if (_ == .OutOfMemory) return unsafe { SC__JsHeap__fromJsErrorKind(2) };
        if (_ == .StackOverflow) return unsafe { SC__JsHeap__stackOverflow(heap) };
        if (_ == .Invalid || _ == .Suspended || _ == .NoString || _ == .Absent) {
            const msg = "Unable to deserialize data.";
            return unsafe { SC__JsHeap__typeError(heap, msg.ptr, msg.len) };
        }
        if (_ == .Unspecified) {
            const msg = "Type error";
            return unsafe { SC__JsHeap__typeError(heap, msg.ptr, msg.len) };
        }
        if (_ == .BufferOfWasmMemory) {
            const msg = "Cannot transfer a WebAssembly.Memory";
            return unsafe { SC__JsHeap__typeError(heap, msg.ptr, msg.len) };
        }
        const message = switch (_) {
            .DataClone => "",
            .Untransferable => "Cannot transfer object marked as untransferable",
            .BufferListedTwice => "Transfer list contains duplicate ArrayBuffer",
            .BufferDetachedMeanwhile => "ArrayBuffer in transfer list was detached during serialization",
            .PortListedTwice => "Transfer list contains duplicate MessagePort",
            .PortNotListed => "Object that needs transfer was found in message but not listed in transferList",
            .PortIsGone => "MessagePort in transfer list is already detached",
            .PortIsSource => "Transfer list contains source port",
            .InvalidTransferable => "Found invalid value in transferList.",
            else => "",
        };
        return unsafe {
            SC__JsHeap__domException(heap, DOM_EXCEPTION_DATA_CLONE_ERROR, message.ptr, message.len)
        };
    }

    /// As `JsScope::catch`. Returns `true` on Ok, `false` on Stopped.
    fn catchFailure(cx: JsScope): bool {
        if (_ == .Thrown) return unsafe { SC__JsScope__catchThrown(cx) };
        if (_ == .TerminationTaken) return false;
        return unsafe { SC__JsScope__takeTermination(cx) };
    }
}

pub struct Purpose {
    context: Context = .Default,
    /// `null` if the copy stays in this process's memory.
    destination: SerializeFor? = null,

    static fn copy(): Purpose {
        return Purpose{ context: .Default, destination: null };
    }

    static fn postMessage(): Purpose {
        return Purpose{ context: .WorkerPostMessage, destination: null };
    }

    static fn storage(): Purpose {
        return Purpose{ context: .Default, destination: .Storage };
    }

    static fn fromSerializeFor(dest: SerializeFor): Purpose {
        return Purpose{ context: .Default, destination: dest };
    }

    fn hasBlobs(): bool {
        if (dest := _.destination) {
            return dest != .AnotherProcess;
        }
        return true;
    }

    fn leavesMemory(): bool {
        return _.destination != null;
    }
}

pub struct Request {
    purpose: Purpose = Purpose{},
    dialect: Dialect = .Wire,
    has_version: bool = true,
    transferred: TransferList = null,
    attachments: RawAttachments = null,
}

/// Owned RAII handle for a cached scratch allocation.
pub struct KeptScratch {
    kind: u8 = 0,
    ptr: RawScratchBox = null,

    static fn create(kind: u8): KeptScratch {
        return KeptScratch{ kind: kind, ptr: null };
    }

    fn take(*_): RawScratchBox? {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            return p;
        }
        const created = unsafe { SC__ScratchBox__create(_.kind) };
        if (created == null) return null;
        return created;
    }

    fn put(*_, it: RawScratchBox) {
        if (_.ptr != null) {
            unsafe { SC__ScratchBox__destroy(_.kind, _.ptr); }
        }
        _.ptr = it;
    }

    ~init() {
        if (_.ptr != null) {
            unsafe { SC__ScratchBox__destroy(_.kind, _.ptr); }
            _.ptr = null;
        }
    }
}

/// What a VM keeps from one call to the next.
pub struct Scratch {
    serializer: KeptScratch = KeptScratch{ kind: 0, ptr: null },
    deserializer: KeptScratch = KeptScratch{ kind: 1, ptr: null },
    copier: KeptScratch = KeptScratch{ kind: 2, ptr: null },
    memory_of_strings: usize = 0,

    static fn get(): RawScratch {
        return unsafe { SC__Scratch__get() };
    }
}

pub struct OwnedBytes {
    raw: RawByteVec = null,

    static fn create(): OwnedBytes {
        return OwnedBytes{ raw: unsafe { SC__ByteVec__create() } };
    }

    fn takeRaw(*_): RawByteVec {
        const raw = _.raw;
        _.raw = null;
        return raw;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { SC__ByteVec__destroy(_.raw); }
            _.raw = null;
        }
    }
}

pub struct OwnedAttachments {
    raw: RawAttachments = null,

    static fn create(): OwnedAttachments {
        return OwnedAttachments{ raw: unsafe { SC__Attachments__create() } };
    }

    ~init() {
        if (_.raw != null) {
            unsafe { SC__Attachments__destroy(_.raw); }
            _.raw = null;
        }
    }
}

pub struct OwnedMessage {
    raw: RawMessage = null,

    static fn empty(): OwnedMessage {
        return OwnedMessage{ raw: unsafe { SC__Message__createEmpty() } };
    }

    fn write(*_, cx: JsScope, value: JsLocal, purpose: Purpose, transfer_list: TransferList): Failure? {
        const has_dest = purpose.destination != null;
        const dest_val: u8 = if (d := purpose.destination) @intFromEnum(d) else 0;
        const code = unsafe {
            SC__Message__write(_.raw, cx, value, @intFromEnum(purpose.context), has_dest, dest_val, transfer_list)
        };
        return Failure.fromCode(code);
    }

    fn consume(*_, heap: JsHeap, port_ctx: OpaquePtr, port_fn: PortAtFn): CloneValueResult {
        let fail_code: u64 = 0;
        const val = unsafe { SC__Message__consume(_.raw, heap, port_ctx, port_fn, &fail_code) };
        if (_.raw != null) {
            unsafe { SC__Message__destroy(_.raw); }
            _.raw = null;
        }
        return CloneValueResult{ value: val, failure: Failure.fromCode(fail_code) };
    }

    ~init() {
        if (_.raw != null) {
            unsafe { SC__Message__destroy(_.raw); }
            _.raw = null;
        }
    }
}

pub struct MarkedListScope {
    raw: RawMarkedList = null,

    static fn create(heap: JsHeap): MarkedListScope {
        return MarkedListScope{ raw: unsafe { SC__MarkedList__create(heap) } };
    }

    ~init() {
        if (_.raw != null) {
            unsafe { SC__MarkedList__destroy(_.raw); }
            _.raw = null;
        }
    }
}

pub struct PortIndexVec {
    raw: *!? = null,

    static fn create(cap: usize): PortIndexVec {
        return PortIndexVec{ raw: unsafe { SC__PortIndexVec__create(cap) } };
    }

    fn push(*_, index: usize): bool {
        if (_.raw == null) return false;
        return unsafe { SC__PortIndexVec__push(_.raw, index) };
    }

    fn get(index: usize): usize? {
        if (_.raw == null) return null;
        let ok = false;
        const val = unsafe { SC__PortIndexVec__get(_.raw, index, &ok) };
        if (!ok) return null;
        return val;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { SC__PortIndexVec__destroy(_.raw); }
            _.raw = null;
        }
    }
}

pub struct CloneValueResult {
    value: JsLocal = JS_NULL,
    failure: Failure? = null,
}

pub struct ToBytesResult {
    bytes: OwnedBytes = OwnedBytes{},
    failure: Failure? = null,
}

pub struct BindgenResult {
    value: JsLocal = JS_NULL,
    err_val: JsError = NO_ERROR,

    static fn ok(value: JsLocal): BindgenResult {
        return BindgenResult{ value: value, err_val: NO_ERROR };
    }

    static fn fail(err_val: JsError): BindgenResult {
        return BindgenResult{ value: JS_NULL, err_val: err_val };
    }
}

pub fn poll(heap: JsHeap, step: u32): Failure? {
    if (step % STEPS_PER_POLL == STEPS_PER_POLL - 1) {
        const kind: JsErrorKind = @enumFromInt(unsafe { SC__JsHeap__checkTermination(heap) });
        if (kind != .Ok) return Failure.fromJsError(kind);
    }
    return null;
}

pub fn toBytes(cx: JsScope, value: JsLocal, purpose: Purpose): ToBytesResult {
    std.debug.assert(purpose.context == .Default && purpose.leavesMemory());
    let attachments = OwnedAttachments.create();
    let out_raw: RawByteVec = null;
    const has_dest = purpose.destination != null;
    const dest_val: u8 = if (d := purpose.destination) @intFromEnum(d) else 0;
    const code = unsafe {
        SC__Serializer__serialize(
            cx,
            value,
            @intFromEnum(purpose.context),
            has_dest,
            dest_val,
            @intFromEnum(Dialect.Wire),
            true,
            null,
            attachments.raw,
            &out_raw,
        )
    };
    if (fail := Failure.fromCode(code)) {
        if (out_raw != null) {
            unsafe { SC__ByteVec__destroy(out_raw); }
        }
        return ToBytesResult{ bytes: OwnedBytes{}, failure: fail };
    }
    const heap = unsafe { SC__JsScope__heap(cx) };
    const term_kind: JsErrorKind = @enumFromInt(unsafe { SC__JsHeap__checkTermination(heap) });
    if (term_kind != .Ok) {
        if (out_raw != null) {
            unsafe { SC__ByteVec__destroy(out_raw); }
        }
        return ToBytesResult{ bytes: OwnedBytes{}, failure: Failure.fromJsError(term_kind) };
    }
    return ToBytesResult{ bytes: OwnedBytes{ raw: out_raw }, failure: null };
}

/// `purpose` is what they have been written for.
pub fn fromBytes(heap: JsHeap, bytes_ptr: [*]const u8!, bytes_len: usize, purpose: Purpose): CloneValueResult {
    const term_kind: JsErrorKind = @enumFromInt(unsafe { SC__JsHeap__checkTermination(heap) });
    if (term_kind != .Ok) {
        return CloneValueResult{ value: JS_NULL, failure: Failure.fromJsError(term_kind) };
    }
    if (bytes_len == 0) {
        return CloneValueResult{ value: JS_NULL, failure: null };
    }
    const has_dest = purpose.destination != null;
    const dest_val: u8 = if (d := purpose.destination) @intFromEnum(d) else 0;
    let fail_code: u64 = 0;
    const val = unsafe {
        SC__Deserializer__readBytes(
            heap,
            bytes_ptr,
            bytes_len,
            @intFromEnum(purpose.context),
            has_dest,
            dest_val,
            &fail_code,
        )
    };
    return CloneValueResult{ value: val, failure: Failure.fromCode(fail_code) };
}

struct PortLookupCtx {
    transfer_list: TransferList = null,
    ports_raw: *!? = null,
}

fn scPortAtCallback(raw_ctx: OpaquePtr, index: usize, out_found: *bool!): JsLocal {
    if (raw_ctx == null) {
        unsafe { out_found.* = false; }
        return JS_NULL;
    }
    const ctx: *const PortLookupCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const list = unsafe { ctx.transfer_list };
    const ports_raw = unsafe { ctx.ports_raw };
    if (list == null || ports_raw == null) {
        unsafe { out_found.* = false; }
        return JS_NULL;
    }
    let ok = false;
    const slot = unsafe { SC__PortIndexVec__get(ports_raw, index, &ok) };
    if (!ok) {
        unsafe { out_found.* = false; }
        return JS_NULL;
    }
    const obj = unsafe { SC__TransferList__getObject(list, slot) };
    if (obj == null) {
        unsafe { out_found.* = false; }
        return JS_NULL;
    }
    unsafe { out_found.* = true; }
    return unsafe { SC__TransferList__objectAsValue(obj) };
}

/// A port in the transfer list stays what it is.
pub fn cloneThroughMessage(
    cx: JsScope,
    value: JsLocal,
    purpose: Purpose,
    transfer_list: TransferList,
): CloneValueResult {
    let message = OwnedMessage.empty();
    if (fail := message.write(cx, value, purpose, transfer_list)) {
        return CloneValueResult{ value: JS_NULL, failure: fail };
    }
    const count = if (transfer_list != null) unsafe { SC__TransferList__len(transfer_list) } else 0;
    let ports = PortIndexVec.create(count);
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const obj = unsafe { SC__TransferList__getObject(transfer_list, i) };
        if (obj != null && unsafe { SC__JSObject__isMessagePortRef(obj) }) {
            * = ports.push(i);
        }
    }
    const lookup = PortLookupCtx{ transfer_list: transfer_list, ports_raw: ports.raw };
    const heap = unsafe { SC__JsScope__heap(cx) };
    return message.consume(heap, unsafe { &lookup }, scPortAtCallback);
}

pub fn cloneValue(cx: JsScope, value: JsLocal): CloneValueResult {
    const heap = unsafe { SC__JsScope__heap(cx) };
    let copied = false;
    let fail_code: u64 = 0;
    const fast = unsafe { SC__Copier__tryCopy(heap, value, &copied, &fail_code) };
    if (fail := Failure.fromCode(fail_code)) {
        return CloneValueResult{ value: JS_NULL, failure: fail };
    }
    if (copied) {
        return CloneValueResult{ value: fast, failure: null };
    }
    return cloneThroughMessage(cx, value, Purpose.postMessage(), null);
}

// ── bindings ──

pub fn structuredClone(cx: JsScope, has_value: bool, value: JsLocal, options: JsLocal): BindgenResult {
    const heap = unsafe { SC__JsScope__heap(cx) };
    if (!has_value) {
        const msg = "structuredClone requires 1 argument";
        return BindgenResult.fail(unsafe { SC__JsHeap__typeError(heap, msg.ptr, msg.len) });
    }
    let res = CloneValueResult{};
    if (unsafe { SC__JsLocal__isUndefinedOrNull(options) }) {
        res = cloneValue(cx, value);
    } else {
        const list_scope = MarkedListScope.create(heap);
        const read_err = unsafe { SC__TransferList__readOptions(cx, options, list_scope.raw) };
        if (read_err != NO_ERROR) {
            return BindgenResult.fail(read_err);
        }
        const tl = unsafe { SC__TransferList__unlessEmpty(list_scope.raw) };
        if (tl == null) {
            res = cloneValue(cx, value);
        } else {
            res = cloneThroughMessage(cx, value, Purpose.postMessage(), tl);
        }
    }
    if (fail := res.failure) {
        return BindgenResult.fail(fail.intoError(heap));
    }
    return BindgenResult.ok(res.value);
}

pub fn structuredCloneAdvanced(
    cx: JsScope,
    value: JsLocal,
    transferred: JSArray,
    crosses_processes: bool,
    is_for_storage: bool,
    context: Context,
): BindgenResult {
    const heap = unsafe { SC__JsScope__heap(cx) };
    const dest: SerializeFor? = if (crosses_processes) .AnotherProcess else if (is_for_storage) .Storage else null;
    const purpose = Purpose{ context: context, destination: dest };
    const list_scope = MarkedListScope.create(heap);
    const seq_val = unsafe { SC__JSArray__asValue(transferred) };
    const read_err = unsafe { SC__TransferList__readSequence(cx, seq_val, list_scope.raw) };
    if (read_err != NO_ERROR) {
        return BindgenResult.fail(read_err);
    }
    const tl = unsafe { SC__TransferList__unlessEmpty(list_scope.raw) };
    const res = cloneThroughMessage(cx, value, purpose, tl);
    if (fail := res.failure) {
        return BindgenResult.fail(fail.intoError(heap));
    }
    return BindgenResult.ok(res.value);
}

pub fn serialize(cx: JsScope, value: JsLocal, options: JsLocal): BindgenResult {
    const heap = unsafe { SC__JsScope__heap(cx) };
    let kind: SharedBytesAs = .SharedArrayBuffer;
    const opt_obj = unsafe { SC__JsLocal__downcastObject(options) };
    if (opt_obj != null) {
        let found = false;
        let get_err: JsError = NO_ERROR;
        const prop = "binaryType";
        const binary_type = unsafe {
            SC__JSObject__getNamedIfExists(opt_obj, cx, prop.ptr, prop.len, &found, &get_err)
        };
        if (get_err != NO_ERROR) return BindgenResult.fail(get_err);
        if (found) {
            const str_obj = unsafe { SC__JsLocal__asString(binary_type) };
            if (str_obj == null) {
                const msg = "binaryType must be a string";
                return BindgenResult.fail(unsafe { SC__JsHeap__typeError(heap, msg.ptr, msg.len) });
            }
            const resolve_kind: JsErrorKind = @enumFromInt(unsafe { SC__JSString__resolve(str_obj, heap) });
            if (resolve_kind != .Ok) {
                return BindgenResult.fail(Failure.fromJsError(resolve_kind).intoError(heap));
            }
            const nb = "nodebuffer";
            if (unsafe { SC__JSString__eqAscii(str_obj, heap, nb.ptr, nb.len) }) {
                kind = .Buffer;
            }
        }
    }
    let out = toBytes(cx, value, Purpose.storage());
    if (fail := out.failure) {
        return BindgenResult.fail(fail.intoError(heap));
    }
    let share_err: JsError = NO_ERROR;
    const raw_bytes = out.bytes.takeRaw();
    const shared = unsafe {
        SC__JsHeap__shareBytes(heap, raw_bytes, @intFromEnum(kind), &share_err)
    };
    if (share_err != NO_ERROR) return BindgenResult.fail(share_err);
    return BindgenResult.ok(shared);
}

struct DeserializeCtx {
    heap: JsHeap = null,
    failure: Failure? = null,
}

fn scDeserializeCallback(raw_ctx: OpaquePtr, bytes_ptr: [*]const u8!, bytes_len: usize): JsLocal {
    const ctx: *DeserializeCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const heap = unsafe { ctx.heap };
    const res = fromBytes(heap, bytes_ptr, bytes_len, Purpose.storage());
    unsafe { ctx.failure = res.failure; }
    return res.value;
}

pub fn deserialize(heap: JsHeap, bytes: JsLocal): BindgenResult {
    let source: BufferSource = null;
    let is_detached = false;
    const ab = unsafe { SC__JsLocal__downcastArrayBuffer(bytes) };
    if (ab != null) {
        source = unsafe { SC__JSArrayBuffer__upcastSource(ab) };
        is_detached = unsafe { SC__JSArrayBuffer__isDetached(ab) };
    } else {
        const view = unsafe { SC__JsLocal__downcastArrayBufferView(bytes) };
        if (view != null) {
            source = unsafe { SC__JSArrayBufferView__upcastSource(view) };
            is_detached = unsafe { SC__JSArrayBufferView__isDetached(view) };
        }
    }
    if (source == null) {
        const msg = "First argument must be an ArrayBuffer";
        return BindgenResult.fail(unsafe { SC__JsHeap__typeError(heap, msg.ptr, msg.len) });
    }
    if (is_detached) {
        const msg = "Cannot deserialize a detached ArrayBuffer";
        return BindgenResult.fail(unsafe { SC__JsHeap__typeError(heap, msg.ptr, msg.len) });
    }
    let dctx = DeserializeCtx{ heap: heap, failure: null };
    const val = unsafe {
        SC__BufferSource__withRacyBytes(source, heap, &dctx, scDeserializeCallback)
    };
    if (fail := dctx.failure) {
        return BindgenResult.fail(fail.intoError(heap));
    }
    return BindgenResult.ok(val);
}
