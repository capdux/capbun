// Source: bun-v1.5.0 src/jsc/webcore/structured_clone/message.rs | Eco: bun-only

//! Structured clone `Message`, inline/heap byte storage, attachments, and transfer lists.

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsLocal = i64;
pub type JsObject = *!?;
pub type JsArrayBuffer = *!?;
pub type TransferList = *!?;
pub type ByteVecHandle = *!?;
pub type WriterHandle = *!?;
pub type AttachmentsHandle = *!?;
pub type AddressesHandle = *!?;
pub type ArrayBufferContentsHandle = *!?;
pub type SharedStringHandle = *!?;
pub type WasmModuleHandle = *!?;
pub type SharedWasmMemoryHandle = *!?;
pub type NativeSharedHandle = *!?;
pub type OpaquePtr = *!?;
pub type BoolPtr = *bool!;
pub type PortAtFn = *const fn (OpaquePtr, usize, BoolPtr): JsLocal;

pub const FEW_BYTES: usize = 95;
/// With that much after it, the last value is read as quickly as any.
pub const PADDING_BYTES: usize = 8;
pub const UNPADDED_FEW_BYTES: usize = FEW_BYTES - PADDING_BYTES;
pub const LONG_STRING_THRESHOLD: usize = 1024;
pub const TAG_ATTACHED_TEXT: u8 = 0x35;

pub err Failure {
    Invalid,
    Untransferable,
    BufferListedTwice,
    DataClone,
    BufferOfWasmMemory,
    PortListedTwice,
    PortIsGone,
    BufferDetachedMeanwhile,
    Unspecified,
    OutOfMemory,
    Thrown,
    TerminationTaken,
}

pub enum Purpose: u8 {
    copy = 0,
    post_message = 1,
    wire = 2,

    fn leavesMemory(): bool {
        return _ == Purpose.wire;
    }
}

pub enum Dialect: u8 {
    message = 0,
    wire = 1,
}

pub enum AttachmentKind: u8 {
    nothing = 0,
    buffer = 1,
    shared_string = 2,
    wasm_module = 3,
    wasm_memory = 4,
    native = 5,
}

pub @c {
    fn SCMsg__ByteVec__createEmpty(): ByteVecHandle;
    fn SCMsg__ByteVec__destroy(vec: ByteVecHandle);
    fn SCMsg__ByteVec__ptr(vec: ByteVecHandle): [*]const u8!;
    fn SCMsg__ByteVec__len(vec: ByteVecHandle): usize;

    fn SCMsg__Writer__copyPaddedFew(
        writer: WriterHandle,
        padding: usize,
        dst: [*]u8!,
        dst_len: usize,
    ): bool;
    fn SCMsg__Writer__writeU64(writer: WriterHandle, val: u64);
    fn SCMsg__Writer__takeVec(writer: WriterHandle): ByteVecHandle;

    fn SCMsg__Attachment__release(kind: u8, handle: OpaquePtr);
    fn SCMsg__Attachment__tryClone(
        kind: u8,
        handle: OpaquePtr,
        out_kind: *u8!,
        out_handle: *OpaquePtr!,
    ): bool;
    fn SCMsg__Attachment__memoryCost(kind: u8, handle: OpaquePtr): usize;

    fn SCMsg__Attachments__create(): AttachmentsHandle;
    fn SCMsg__Attachments__destroy(list: AttachmentsHandle);
    fn SCMsg__Attachments__len(list: AttachmentsHandle): usize;
    fn SCMsg__Attachments__push(list: AttachmentsHandle, kind: u8, handle: OpaquePtr);
    fn SCMsg__Attachments__extendNothing(list: AttachmentsHandle, count: usize);
    fn SCMsg__Attachments__set(
        list: AttachmentsHandle,
        index: usize,
        kind: u8,
        handle: OpaquePtr,
    );
    fn SCMsg__Attachments__get(
        list: AttachmentsHandle,
        index: usize,
        out_kind: *u8!,
        out_handle: *OpaquePtr!,
    ): bool;
    fn SCMsg__Attachments__take(
        list: AttachmentsHandle,
        index: usize,
        out_kind: *u8!,
        out_handle: *OpaquePtr!,
    ): bool;
    fn SCMsg__Attachments__memoryCost(list: AttachmentsHandle): usize;

    fn SCMsg__Addresses__create(): AddressesHandle;
    fn SCMsg__Addresses__destroy(addrs: AddressesHandle);
    fn SCMsg__Addresses__len(addrs: AddressesHandle): usize;
    fn SCMsg__Addresses__findOrPush(addrs: AddressesHandle, addr: usize): bool;

    fn SCMsg__TransferList__len(list: TransferList): usize;
    fn SCMsg__TransferList__get(list: TransferList, index: usize): JsObject;
    fn SCMsg__JsObject__address(obj: JsObject): usize;
    fn SCMsg__JsObject__isMarkedAsUntransferable(obj: JsObject, heap: JsHeap): bool;
    fn SCMsg__JsObject__asArrayBuffer(obj: JsObject): JsArrayBuffer;
    fn SCMsg__JsObject__isMessagePort(obj: JsObject): bool;
    fn SCMsg__JsObject__isPortGone(obj: JsObject): bool;
    fn SCMsg__ArrayBuffer__isDetached(buf: JsArrayBuffer): bool;
    fn SCMsg__ArrayBuffer__isShared(buf: JsArrayBuffer): bool;
    fn SCMsg__ArrayBuffer__isWasmMemory(buf: JsArrayBuffer): bool;
    fn SCMsg__ArrayBuffer__tryTransferContents(
        buf: JsArrayBuffer,
        cx: JsScope,
    ): ArrayBufferContentsHandle;

    fn SCMsg__Quick__writeFlatObject(
        heap: JsHeap,
        value: JsLocal,
        unpadded_dst: [*]u8!,
        unpadded_len: usize,
    ): bool;
    fn SCMsg__Quick__writeShortArray(
        heap: JsHeap,
        value: JsLocal,
        dst: [*]u8!,
        dst_len: usize,
    ): bool;
    fn SCMsg__Quick__tryAttachLongString(
        heap: JsHeap,
        value: JsLocal,
        threshold: usize,
        out_shared: *SharedStringHandle!,
        out_err: *u8!,
    ): bool;
    fn SCMsg__Quick__writeSimpleValue(
        heap: JsHeap,
        value: JsLocal,
        dst: [*]u8!,
        dst_len: usize,
    ): bool;

    fn SCMsg__Serializer__serialize(
        cx: JsScope,
        value: JsLocal,
        purpose: u8,
        dialect: u8,
        has_version: bool,
        transferred_buffers: AddressesHandle,
        transferred_ports: AddressesHandle,
        attachments: AttachmentsHandle,
        out_bytes_is_many: *bool!,
        out_few: [*]u8!,
        out_many: *ByteVecHandle!,
    ): u8;
    fn SCMsg__JsHeap__checkTermination(heap: JsHeap): u8;
    fn SCMsg__Deserializer__readMessage(
        heap: JsHeap,
        bytes_ptr: [*]const u8!,
        bytes_len: usize,
        attachments: AttachmentsHandle,
        attachments_owned: bool,
        port_ctx: OpaquePtr,
        port_at: PortAtFn?,
        out_val: *JsLocal!,
    ): u8;
}

fn mapFailure(code: u8): Failure {
    if (code == 1) return Failure.Invalid;
    if (code == 2) return Failure.Untransferable;
    if (code == 3) return Failure.BufferListedTwice;
    if (code == 4) return Failure.DataClone;
    if (code == 5) return Failure.BufferOfWasmMemory;
    if (code == 6) return Failure.PortListedTwice;
    if (code == 7) return Failure.PortIsGone;
    if (code == 8) return Failure.BufferDetachedMeanwhile;
    if (code == 9) return Failure.Unspecified;
    if (code == 10) return Failure.OutOfMemory;
    if (code == 11) return Failure.Thrown;
    return Failure.TerminationTaken;
}

fn attachmentKindFromU8(tag: u8): AttachmentKind {
    if (tag == 1) return AttachmentKind.buffer;
    if (tag == 2) return AttachmentKind.shared_string;
    if (tag == 3) return AttachmentKind.wasm_module;
    if (tag == 4) return AttachmentKind.wasm_memory;
    if (tag == 5) return AttachmentKind.native;
    return AttachmentKind.nothing;
}

/// Inline or heap-allocated serialized message bytes with deterministic `~init()`.
pub struct Bytes {
    few: [FEW_BYTES]u8 = undefined,
    many: ByteVecHandle = null,
    is_many: bool = false,

    static fn initFew(): Bytes {
        let b = Bytes{
            few: undefined,
            many: null,
            is_many: false,
        };
        let i: usize = 0;
        while (i < FEW_BYTES) : (i += 1) {
            b.few[i] = 0;
        }
        return b;
    }

    fn takeFrom(*_, writer: WriterHandle) {
        if (!_.is_many && unsafe { SCMsg__Writer__copyPaddedFew(writer, PADDING_BYTES, &_.few[0], FEW_BYTES) }) {
            return;
        }
        unsafe { SCMsg__Writer__writeU64(writer, 0); }
        _.clearMany();
        _.many = unsafe { SCMsg__Writer__takeVec(writer) };
        _.is_many = true;
    }

    fn asSlice(): []const u8 {
        if (_.is_many) {
            if (_.many == null) return "";
            const p = unsafe { SCMsg__ByteVec__ptr(_.many) };
            const n = unsafe { SCMsg__ByteVec__len(_.many) };
            return unsafe { p[0..n] };
        }
        return _.few[0..FEW_BYTES];
    }

    fn len(): usize {
        if (_.is_many) {
            if (_.many == null) return 0;
            return unsafe { SCMsg__ByteVec__len(_.many) };
        }
        return FEW_BYTES;
    }

    fn clearMany(*_) {
        if (_.many != null) {
            unsafe { SCMsg__ByteVec__destroy(_.many); }
            _.many = null;
        }
    }

    ~init() {
        _.clearMany();
    }
}

/// Owned structured-clone attachment with deterministic `~init()`.
pub struct Attachment {
    kind: AttachmentKind = AttachmentKind.nothing,
    handle: OpaquePtr = null,

    fn sharedString(): SharedStringHandle? {
        if (_.kind == AttachmentKind.shared_string && _.handle != null) {
            return _.handle;
        }
        return null;
    }

    fn memoryCost(): usize {
        if (_.kind == AttachmentKind.nothing || _.handle == null) return 0;
        return unsafe { SCMsg__Attachment__memoryCost(@intFromEnum(_.kind), _.handle) };
    }

    fn clear(*_) {
        if (_.kind != AttachmentKind.nothing && _.handle != null) {
            unsafe { SCMsg__Attachment__release(@intFromEnum(_.kind), _.handle); }
        }
        _.kind = AttachmentKind.nothing;
        _.handle = null;
    }

    ~init() {
        _.clear();
    }
}

/// RAII container for message attachments.
pub struct Attachments {
    raw: AttachmentsHandle = null,

    static fn init(): Attachments {
        return Attachments{ raw: unsafe { SCMsg__Attachments__create() } };
    }

    fn len(): usize {
        if (_.raw == null) return 0;
        return unsafe { SCMsg__Attachments__len(_.raw) };
    }

    fn push(*_, move item: Attachment) {
        let owned = move item;
        if (_.raw == null) {
            _.raw = unsafe { SCMsg__Attachments__create() };
        }
        if (_.raw != null) {
            unsafe { SCMsg__Attachments__push(_.raw, @intFromEnum(owned.kind), owned.handle); }
            owned.kind = AttachmentKind.nothing;
            owned.handle = null;
        }
    }

    fn extendNothing(*_, count: usize) {
        if (count == 0) return;
        if (_.raw == null) {
            _.raw = unsafe { SCMsg__Attachments__create() };
        }
        if (_.raw != null) {
            unsafe { SCMsg__Attachments__extendNothing(_.raw, count); }
        }
    }

    fn memoryCost(): usize {
        if (_.raw == null) return 0;
        return unsafe { SCMsg__Attachments__memoryCost(_.raw) };
    }

    fn clear(*_) {
        if (_.raw != null) {
            unsafe { SCMsg__Attachments__destroy(_.raw); }
            _.raw = null;
        }
    }

    ~init() {
        _.clear();
    }
}

/// The attachments, as a reader has them (shared or owned).
pub struct Attached {
    list: AttachmentsHandle = null,
    is_owned: bool = false,

    fn all(): AttachmentsHandle {
        return _.list;
    }

    fn take(*_, index: usize): Attachment? {
        if (_.list == null) return null;
        let out_kind: u8 = 0;
        let out_handle: OpaquePtr = null;
        if (_.is_owned) {
            if (!unsafe { SCMsg__Attachments__take(_.list, index, &out_kind, &out_handle) }) {
                return null;
            }
            return Attachment{
                kind: attachmentKindFromU8(out_kind),
                handle: out_handle,
            };
        }
        let k: u8 = 0;
        let h: OpaquePtr = null;
        if (!unsafe { SCMsg__Attachments__get(_.list, index, &k, &h) }) {
            return null;
        }
        if (!unsafe { SCMsg__Attachment__tryClone(k, h, &out_kind, &out_handle) }) {
            return null;
        }
        return Attachment{
            kind: attachmentKindFromU8(out_kind),
            handle: out_handle,
        };
    }

    fn takeContents(*_, index: usize): ArrayBufferContentsHandle! {
        if (item := _.take(index)) {
            let owned = move item;
            if (owned.kind == AttachmentKind.buffer && owned.handle != null) {
                const res = owned.handle;
                owned.kind = AttachmentKind.nothing;
                owned.handle = null;
                return res;
            }
        }
        return Failure.Invalid;
    }

    fn takeString(*_, index: usize): SharedStringHandle! {
        if (item := _.take(index)) {
            let owned = move item;
            if (owned.kind == AttachmentKind.shared_string && owned.handle != null) {
                const res = owned.handle;
                owned.kind = AttachmentKind.nothing;
                owned.handle = null;
                return res;
            }
        }
        return Failure.Invalid;
    }
}

/// Tracks transferred buffer and port addresses during serialization.
pub struct Transferred {
    buffers: AddressesHandle = null,
    ports: AddressesHandle = null,

    static fn collect(heap: JsHeap, list: TransferList): Transferred! {
        let this_t = Transferred{
            buffers: unsafe { SCMsg__Addresses__create() },
            ports: unsafe { SCMsg__Addresses__create() },
        };
        if (list != null) {
            const n = unsafe { SCMsg__TransferList__len(list) };
            let i: usize = 0;
            while (i < n) : (i += 1) {
                const obj = unsafe { SCMsg__TransferList__get(list, i) };
                if (obj == null) break;
                if (unsafe { SCMsg__JsObject__isMarkedAsUntransferable(obj, heap) }) {
                    return Failure.Untransferable;
                }
                const buf = unsafe { SCMsg__JsObject__asArrayBuffer(obj) };
                if (buf != null) {
                    const addr = unsafe { SCMsg__JsObject__address(obj) };
                    if (unsafe { SCMsg__Addresses__findOrPush(this_t.buffers, addr) }) {
                        return Failure.BufferListedTwice;
                    }
                    if (unsafe { SCMsg__ArrayBuffer__isDetached(buf) } || unsafe { SCMsg__ArrayBuffer__isShared(buf) }) {
                        return Failure.DataClone;
                    }
                    if (unsafe { SCMsg__ArrayBuffer__isWasmMemory(buf) }) {
                        return Failure.BufferOfWasmMemory;
                    }
                } else if (unsafe { SCMsg__JsObject__isMessagePort(obj) }) {
                    const addr = unsafe { SCMsg__JsObject__address(obj) };
                    if (unsafe { SCMsg__Addresses__findOrPush(this_t.ports, addr) }) {
                        return Failure.PortListedTwice;
                    }
                    if (unsafe { SCMsg__JsObject__isPortGone(obj) }) {
                        return Failure.PortIsGone;
                    }
                } else {
                    return Failure.DataClone;
                }
            }
        }
        return move this_t;
    }

    fn bufferCount(): usize {
        if (_.buffers == null) return 0;
        return unsafe { SCMsg__Addresses__len(_.buffers) };
    }

    ~init() {
        if (_.buffers != null) {
            unsafe { SCMsg__Addresses__destroy(_.buffers); }
            _.buffers = null;
        }
        if (_.ports != null) {
            unsafe { SCMsg__Addresses__destroy(_.ports); }
            _.ports = null;
        }
    }
}

/// Getters can have changed what `Transferred.collect` accepted. Nothing has been detached yet.
fn checkAgain(heap: JsHeap, list: TransferList)! {
    if (list == null) return;
    const n = unsafe { SCMsg__TransferList__len(list) };
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const obj = unsafe { SCMsg__TransferList__get(list, i) };
        if (obj == null) break;
        if (unsafe { SCMsg__JsObject__isMarkedAsUntransferable(obj, heap) }) {
            return Failure.Untransferable;
        }
        const buf = unsafe { SCMsg__JsObject__asArrayBuffer(obj) };
        if (buf != null && unsafe { SCMsg__ArrayBuffer__isDetached(buf) }) {
            return Failure.BufferDetachedMeanwhile;
        }
        if (unsafe { SCMsg__JsObject__isMessagePort(obj) } && unsafe { SCMsg__JsObject__isPortGone(obj) }) {
            return Failure.PortIsGone;
        }
    }
}

fn detachBuffers(cx: JsScope, list: TransferList, attachments: AttachmentsHandle)! {
    if (list == null) return;
    const n = unsafe { SCMsg__TransferList__len(list) };
    let i: usize = 0;
    let slot: usize = 0;
    while (i < n) : (i += 1) {
        const obj = unsafe { SCMsg__TransferList__get(list, i) };
        if (obj == null) break;
        const buf = unsafe { SCMsg__JsObject__asArrayBuffer(obj) };
        if (buf != null) {
            const contents = unsafe { SCMsg__ArrayBuffer__tryTransferContents(buf, cx) };
            if (contents == null) return Failure.Unspecified;
            unsafe { SCMsg__Attachments__set(attachments, slot, @intFromEnum(AttachmentKind.buffer), contents); }
            slot += 1;
        }
    }
}

/// False if it takes the full serializer.
fn writeQuickly(
    heap: JsHeap,
    value: JsLocal,
    few: *[FEW_BYTES]u8,
    attachments: *Attachments,
): bool! {
    if (unsafe { SCMsg__Quick__writeFlatObject(heap, value, &few[0], UNPADDED_FEW_BYTES) }) {
        return true;
    }
    if (unsafe { SCMsg__Quick__writeShortArray(heap, value, &few[0], FEW_BYTES) }) {
        return true;
    }
    let shared: SharedStringHandle = null;
    let str_err: u8 = 0;
    if (unsafe { SCMsg__Quick__tryAttachLongString(heap, value, LONG_STRING_THRESHOLD, &shared, &str_err) }) {
        if (str_err != 0) return mapFailure(str_err);
        attachments.push(Attachment{
            kind: AttachmentKind.shared_string,
            handle: shared,
        });
        few[0] = TAG_ATTACHED_TEXT;
        return true;
    }
    if (str_err != 0) return mapFailure(str_err);
    return unsafe { SCMsg__Quick__writeSimpleValue(heap, value, &few[0], FEW_BYTES) };
}

fn readInternal(
    heap: JsHeap,
    bytes_slice: []const u8,
    attachments: AttachmentsHandle,
    is_owned: bool,
    port_ctx: OpaquePtr,
    port_at: PortAtFn?,
): JsLocal! {
    let out_val: JsLocal = 0;
    const code = unsafe {
        SCMsg__Deserializer__readMessage(
            heap,
            bytes_slice.ptr,
            bytes_slice.len,
            attachments,
            is_owned,
            port_ctx,
            port_at,
            &out_val,
        )
    };
    if (code != 0) return mapFailure(code);
    return out_val;
}

/// A value on its way to another realm of this process.
pub struct Message {
    attachments: Attachments = Attachments{},
    bytes: Bytes = Bytes.initFew(),

    static fn empty(): Message {
        return Message{
            attachments: Attachments.init(),
            bytes: Bytes.initFew(),
        };
    }

    /// Into one that is `empty`.
    fn write(
        *_,
        cx: JsScope,
        heap: JsHeap,
        value: JsLocal,
        purpose: Purpose,
        transfer_list: TransferList,
    )! {
        if (purpose.leavesMemory() || transfer_list != null) {
            return _.serializeAndTransfer(cx, heap, value, purpose, transfer_list);
        }
        if (!_.bytes.is_many) {
            const quick = writeQuickly(heap, value, &_.bytes.few, &_.attachments)?;
            if (!quick) {
                let out_many: ByteVecHandle = null;
                let out_is_many: bool = false;
                const code = unsafe {
                    SCMsg__Serializer__serialize(
                        cx,
                        value,
                        @intFromEnum(purpose),
                        @intFromEnum(Dialect.message),
                        false,
                        null,
                        null,
                        _.attachments.raw,
                        &out_is_many,
                        &_.bytes.few[0],
                        &out_many,
                    )
                };
                if (code != 0) return mapFailure(code);
                if (out_is_many) {
                    _.bytes.clearMany();
                    _.bytes.many = out_many;
                    _.bytes.is_many = true;
                }
            }
        }
        const term_code = unsafe { SCMsg__JsHeap__checkTermination(heap) };
        if (term_code != 0) return mapFailure(term_code);
    }

    fn serializeAndTransfer(
        *_,
        cx: JsScope,
        heap: JsHeap,
        value: JsLocal,
        purpose: Purpose,
        transfer_list: TransferList,
    )! {
        const transferred = Transferred.collect(heap, transfer_list)?;
        _.attachments.extendNothing(transferred.bufferCount());
        const dialect = if (purpose.leavesMemory()) Dialect.wire else Dialect.message;
        let out_many: ByteVecHandle = null;
        let out_is_many: bool = false;
        const code = unsafe {
            SCMsg__Serializer__serialize(
                cx,
                value,
                @intFromEnum(purpose),
                @intFromEnum(dialect),
                false,
                transferred.buffers,
                transferred.ports,
                _.attachments.raw,
                &out_is_many,
                &_.bytes.few[0],
                &out_many,
            )
        };
        if (code != 0) return mapFailure(code);
        if (out_is_many) {
            _.bytes.clearMany();
            _.bytes.many = out_many;
            _.bytes.is_many = true;
        }
        const term_code = unsafe { SCMsg__JsHeap__checkTermination(heap) };
        if (term_code != 0) return mapFailure(term_code);
        checkAgain(heap, transfer_list)?;
        detachBuffers(cx, transfer_list, _.attachments.raw)?;
    }

    /// Any number of times, if nothing was transferred.
    fn read(heap: JsHeap): JsLocal! {
        return readInternal(heap, _.bytes.asSlice(), _.attachments.raw, false, null, null);
    }

    /// For the last time. The new objects take over its memory.
    fn consume(*_, heap: JsHeap, port_ctx: OpaquePtr, port_at: PortAtFn?): JsLocal! {
        return readInternal(heap, _.bytes.asSlice(), _.attachments.raw, true, port_ctx, port_at);
    }

    fn bytesSlice(): []const u8 {
        return _.bytes.asSlice();
    }

    fn memoryCost(): usize {
        return _.bytes.len() + _.attachments.memoryCost();
    }

    ~init() {
        _.attachments.clear();
        _.bytes.clearMany();
    }
}
