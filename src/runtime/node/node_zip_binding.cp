// Source: bun-v1.5.0 src/runtime/node/node_zip_binding.rs | Eco: bun-only

//! What the ZIP classes of `node:zlib` stand on: `src/js/internal/zip.ts`.

pub type Fd = i32;
pub type JsHeapHandle = *!?;
pub type JsScopeHandle = *!?;
pub type JSGlobalObjectHandle = *!?;
pub type JSValueHandle = u64;
pub type ArchiveArcHandle = *!?;
pub type NewHeaderArcHandle = *!?;
pub type PinnedBytesHandle = *!?;
pub type ReadingArcHandle = *!?;
pub type SharedZstdHandle = *!?;
pub type DirectoryHandle = *!?;
pub type ByteVecHandle = *!?;
pub type FailureHandle = *!?;
pub type PromiseStrongHandle = *!?;
pub type ZipIndexHandle = *!?;
pub type ZipMemberHandle = *!?;
pub type ZipReaderHandle = *!?;
pub type ZipEncoderHandle = *!?;
pub type ZipWriterHandle = *!?;

pub const JS_UNDEFINED: JSValueHandle = 0;

pub const METHOD_STORE: u16 = 0;
pub const METHOD_DEFLATE: u16 = 8;
pub const METHOD_ZSTD: u16 = 93;

pub const PART_LEN: usize = 64 * 1024;
pub const DIRECTORY_LOOKBEHIND: usize = 64 * 1024;
pub const MAX_SAFE_FILE_SIZE: u64 = 1 << 52;
pub const UNIX_PERM_MASK: u32 = 0o7777;

pub err ZipBindingError {
    JsException,
    AllocError,
    ZipFailure,
}

pub enum ChecksumMode: u8 {
    Ignore = 0,
    Verify = 1,
}

pub enum CompressionKind: u8 {
    Store = 0,
    Deflate = 1,
    Zstd = 2,
}

pub enum InputKind: u8 {
    File = 0,
    Bytes = 1,
}

pub enum HeadersKind: u8 {
    Read = 0,
    New = 1,
}

pub enum WorkKind: u8 {
    Open = 0,
    Content = 1,
    Read = 2,
    Compress = 3,
    Part = 4,
}

pub enum OutcomeKind: u8 {
    Index = 0,
    Bytes = 1,
    Compressed = 2,
    Failed = 3,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct ZipSum {
    crc32: u32,
    size: u64,
}

@c pub struct ZipContents {
    method: u16,
    flags: u16,
    crc32: u32,
    size: u64,
    size_step: u64,
    compressed_size: u64,
    offset: u64,
    has_encryption: bool,
}

@c pub struct JsResultVal {
    ok: bool,
    value: JSValueHandle,
}

@c pub struct ModifiedResult {
    ok: bool,
    is_utc: bool,
    utc_ms: i64,
    dos_time: u32,
}

pub @c {
    // Error & JS helpers
    fn Bun__Zip__throwFailure(heap: JsHeapHandle, failure: FailureHandle);
    fn Bun__Zip__throwProblem(heap: JsHeapHandle, problem_code: u32, member_name: RawSlice);
    fn Bun__Zip__throwAllocError(heap: JsHeapHandle);
    fn Bun__Zip__failureDestroy(failure: FailureHandle);
    fn Bun__Zip__errorToJs(global: JSGlobalObjectHandle, failure: FailureHandle): JSValueHandle;
    fn Bun__Zip__dosTimeToMs(global: JSGlobalObjectHandle, dos_time: u32, out_ms: *f64!): bool;
    fn Bun__Zip__heapGlobal(heap: JsHeapHandle): JSGlobalObjectHandle;
    fn Bun__Zip__scopeGlobal(cx: JsScopeHandle): JSGlobalObjectHandle;
    fn Bun__Zip__createBuffer(heap: JsHeapHandle, data: RawSlice): JsResultVal;
    fn Bun__Zip__createBufferFromVec(heap: JsHeapHandle, vec: ByteVecHandle): JsResultVal;
    fn Bun__Zip__createBufferFromVecGlobal(global: JSGlobalObjectHandle, vec: ByteVecHandle): JsResultVal;
    fn Bun__Zip__createUtf8String(heap: JsHeapHandle, data: RawSlice): JsResultVal;
    fn Bun__Zip__reportExtraMemory(heap: JsHeapHandle, this_val: JSValueHandle, grown: usize);
    fn Bun__Zip__memberSetCompressedCached(member_val: JSValueHandle, global: JSGlobalObjectHandle, bytes_val: JSValueHandle);

    // ByteVec & PinnedBytes
    fn Bun__Zip__vecCreate(): ByteVecHandle;
    fn Bun__Zip__vecDestroy(v: ByteVecHandle);
    fn Bun__Zip__vecLen(v: ByteVecHandle): usize;
    fn Bun__Zip__vecCapacity(v: ByteVecHandle): usize;
    fn Bun__Zip__vecSlice(v: ByteVecHandle): RawSlice;
    fn Bun__Zip__vecClear(v: ByteVecHandle);
    fn Bun__Zip__vecTruncate(v: ByteVecHandle, len: usize);
    fn Bun__Zip__vecAppend(v: ByteVecHandle, data: RawSlice): bool;
    fn Bun__Zip__vecDrainPrefix(v: ByteVecHandle, count: usize);
    fn Bun__Zip__pinnedBytesDestroy(pb: PinnedBytesHandle);

    // CRC32
    fn Bun__Zip__crc32(prev: u32, data: RawSlice): u32;

    // ZipIndex / Archive
    fn Bun__Zip__archiveOpenMemory(data: RawSlice, out_fail: *FailureHandle!): ArchiveArcHandle;
    fn Bun__Zip__archiveOpenFd(fd: Fd, max_safe_size: u64, out_fail: *FailureHandle!): ArchiveArcHandle;
    fn Bun__Zip__archiveClone(arc: ArchiveArcHandle): ArchiveArcHandle;
    fn Bun__Zip__archiveRelease(arc: ArchiveArcHandle);
    fn Bun__Zip__archiveMemoryCost(arc: ArchiveArcHandle): usize;
    fn Bun__Zip__archiveEntryCount(arc: ArchiveArcHandle): usize;
    fn Bun__Zip__archiveNames(arc: ArchiveArcHandle, heap: JsHeapHandle): JsResultVal;
    fn Bun__Zip__archiveComment(arc: ArchiveArcHandle, heap: JsHeapHandle): JsResultVal;
    fn Bun__Zip__archiveRawComment(arc: ArchiveArcHandle): RawSlice;
    fn Bun__Zip__archiveAppendOffset(arc: ArchiveArcHandle, out_offset: *u64!): bool;
    fn Bun__Zip__archiveCheck(arc: ArchiveArcHandle, out_fail: *FailureHandle!): bool;
    fn Bun__Zip__archiveCreateMember(arc: ArchiveArcHandle, index: usize): ZipMemberHandle;
    fn Bun__Zip__indexIntoJs(heap: JsHeapHandle, arc: ArchiveArcHandle): JSValueHandle;
    fn Bun__Zip__indexIntoJsGlobal(global: JSGlobalObjectHandle, arc: ArchiveArcHandle): JSValueHandle;

    // ZipMember
    fn Bun__Zip__memberCreate(
        global: JSGlobalObjectHandle,
        name: RawSlice,
        comment: RawSlice,
        is_symlink: bool,
        mode: u32,
        modified_ms: i64,
        out_fail: *FailureHandle!,
    ): ZipMemberHandle;
    fn Bun__Zip__memberClone(m: ZipMemberHandle): ZipMemberHandle;
    fn Bun__Zip__memberDestroy(m: ZipMemberHandle);
    fn Bun__Zip__memberIntoJs(heap: JsHeapHandle, m: ZipMemberHandle): JSValueHandle;
    fn Bun__Zip__memberIntoJsGlobal(global: JSGlobalObjectHandle, m: ZipMemberHandle): JSValueHandle;
    fn Bun__Zip__memberEstimatedSize(m: ZipMemberHandle): usize;
    fn Bun__Zip__memberContents(m: ZipMemberHandle): ZipContents;
    fn Bun__Zip__memberFlags(m: ZipMemberHandle): u16;
    fn Bun__Zip__memberLocalOffset(m: ZipMemberHandle): u64;
    fn Bun__Zip__memberLinkTargetLen(m: ZipMemberHandle): usize;
    fn Bun__Zip__memberUnixMode(m: ZipMemberHandle): u32;
    fn Bun__Zip__memberIsSymlink(m: ZipMemberHandle): bool;
    fn Bun__Zip__memberRawName(m: ZipMemberHandle): RawSlice;
    fn Bun__Zip__memberComment(m: ZipMemberHandle, heap: JsHeapHandle): JsResultVal;
    fn Bun__Zip__memberModified(m: ZipMemberHandle): ModifiedResult;
    fn Bun__Zip__memberReadAllMemory(m: ZipMemberHandle, data: RawSlice, verify: bool, out_fail: *FailureHandle!): ByteVecHandle;
    fn Bun__Zip__memberReadAllFd(m: ZipMemberHandle, fd: Fd, verify: bool, out_fail: *FailureHandle!): ByteVecHandle;
    fn Bun__Zip__memberCompress(
        m: ZipMemberHandle,
        data: RawSlice,
        wanted_method: u16,
        out_member: *ZipMemberHandle!,
        out_bytes: *ByteVecHandle!,
        out_fail: *FailureHandle!,
    ): bool;
    fn Bun__Zip__memberStreamed(m: ZipMemberHandle, method: u16, size_limit: u64): ZipMemberHandle;
    fn Bun__Zip__memberWriteLocalHeader(m: ZipMemberHandle, out: ByteVecHandle, out_fail: *FailureHandle!): bool;
    fn Bun__Zip__memberWriteDescriptor(m: ZipMemberHandle, out: ByteVecHandle, out_fail: *FailureHandle!): bool;
    fn Bun__Zip__memberAsCopy(m: ZipMemberHandle, out_fail: *FailureHandle!): ZipMemberHandle;
    fn Bun__Zip__memberPlacedAt(m: ZipMemberHandle, local_offset: u64, data_offset: u64): ZipMemberHandle;
    fn Bun__Zip__memberWithSum(m: ZipMemberHandle, method: u16, sum: ZipSum, compressed_size: u64): ZipMemberHandle;

    // ZipReader / Reading
    fn Bun__Zip__readingCreate(m: ZipMemberHandle, is_in_file: bool, verify: bool, out_fail: *FailureHandle!): ReadingArcHandle;
    fn Bun__Zip__readingClone(r: ReadingArcHandle): ReadingArcHandle;
    fn Bun__Zip__readingRelease(r: ReadingArcHandle);
    fn Bun__Zip__readingIsDone(r: ReadingArcHandle): bool;
    fn Bun__Zip__readingClose(r: ReadingArcHandle);
    fn Bun__Zip__readingReadMemory(r: ReadingArcHandle, data: RawSlice, part_len: usize, out_fail: *FailureHandle!): ByteVecHandle;
    fn Bun__Zip__readingReadFd(r: ReadingArcHandle, fd: Fd, part_len: usize, out_fail: *FailureHandle!): ByteVecHandle;
    fn Bun__Zip__readerIntoJs(heap: JsHeapHandle, r: ReadingArcHandle): JSValueHandle;

    // ZipEncoder / Zstd
    fn Bun__Zip__zstdStreamCreate(): SharedZstdHandle;
    fn Bun__Zip__zstdStreamClone(z: SharedZstdHandle): SharedZstdHandle;
    fn Bun__Zip__zstdStreamRelease(z: SharedZstdHandle);
    fn Bun__Zip__compressPart(
        input: ByteVecHandle,
        is_last: bool,
        zstd: SharedZstdHandle,
        out_fail: *FailureHandle!,
    ): ByteVecHandle;

    // Directory / ZipWriter
    fn Bun__Zip__dirCreate(): DirectoryHandle;
    fn Bun__Zip__dirDestroy(d: DirectoryHandle);
    fn Bun__Zip__dirMemoryCost(d: DirectoryHandle): usize;
    fn Bun__Zip__dirAdd(d: DirectoryHandle, m: ZipMemberHandle, local_offset: u64, out_fail: *FailureHandle!): bool;
    fn Bun__Zip__dirKeep(d: DirectoryHandle, m: ZipMemberHandle, out_fail: *FailureHandle!): bool;
    fn Bun__Zip__dirFinish(
        d: DirectoryHandle,
        offset: u64,
        passed: RawSlice,
        comment: RawSlice,
        out_fail: *FailureHandle!,
    ): ByteVecHandle;

    // Async Job scheduling
    fn Bun__Zip__scheduleOpen(cx: JsScopeHandle, fd: Fd): JSValueHandle;
    fn Bun__Zip__scheduleContentFile(cx: JsScopeHandle, m: ZipMemberHandle, fd: Fd, verify: bool): JSValueHandle;
    fn Bun__Zip__scheduleContentBytes(cx: JsScopeHandle, m: ZipMemberHandle, bytes: PinnedBytesHandle, verify: bool): JSValueHandle;
    fn Bun__Zip__scheduleReadFile(cx: JsScopeHandle, r: ReadingArcHandle, fd: Fd): JSValueHandle;
    fn Bun__Zip__scheduleReadBytes(cx: JsScopeHandle, r: ReadingArcHandle, bytes: PinnedBytesHandle): JSValueHandle;
    fn Bun__Zip__scheduleCompress(cx: JsScopeHandle, m: ZipMemberHandle, data: PinnedBytesHandle, method: u16): JSValueHandle;
    fn Bun__Zip__schedulePart(cx: JsScopeHandle, input: ByteVecHandle, is_last: bool, zstd: SharedZstdHandle): JSValueHandle;
    fn Bun__Zip__promiseSettle(promise: PromiseStrongHandle, global: JSGlobalObjectHandle, is_ok: bool, val: JSValueHandle): bool;
    fn Bun__Zip__promiseRejectAsync(promise: PromiseStrongHandle, global: JSGlobalObjectHandle, err_val: JSValueHandle): bool;
}

fn toRawSlice(s: []const u8): RawSlice {
    if (s.len == 0) {
        return RawSlice{ ptr: null, len: 0 }
    }
    return RawSlice{ ptr: s.ptr, len: s.len }
}

fn fromRawSlice(r: RawSlice): []const u8 {
    if (r.len == 0) return "";
    if (p := r.ptr) {
        return unsafe { p[0..r.len] }
    }
    return "";
}

pub fn checksumMode(verify: bool): ChecksumMode {
    return if (verify) .Verify else .Ignore;
}

pub fn compressionOf(method: u16): CompressionKind {
    if (method == METHOD_DEFLATE) return .Deflate;
    if (method == METHOD_ZSTD) return .Zstd;
    return .Store;
}

fn failAndThrow(heap: JsHeapHandle, failure: FailureHandle)! {
    unsafe {
        Bun__Zip__throwFailure(heap, failure);
        Bun__Zip__failureDestroy(failure);
    }
    return error.JsException;
}

struct ByteVecGuard {
    handle: ByteVecHandle,

    static fn create(): ByteVecGuard {
        return ByteVecGuard{ handle: unsafe { Bun__Zip__vecCreate() } }
    }

    fn len(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__Zip__vecLen(_.handle) }
    }

    fn capacity(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__Zip__vecCapacity(_.handle) }
    }

    fn asSlice(): []const u8 {
        if (_.handle == null) return "";
        return fromRawSlice(unsafe { Bun__Zip__vecSlice(_.handle) });
    }

    fn clear(*_) {
        if (_.handle != null) {
            unsafe {
                Bun__Zip__vecClear(_.handle);
            }
        }
    }

    fn truncate(*_, n: usize) {
        if (_.handle != null) {
            unsafe {
                Bun__Zip__vecTruncate(_.handle, n);
            }
        }
    }

    fn append(*_, data: []const u8): bool {
        if (_.handle == null) return false;
        return unsafe { Bun__Zip__vecAppend(_.handle, toRawSlice(data)) }
    }

    fn drainPrefix(*_, count: usize) {
        if (_.handle != null) {
            unsafe {
                Bun__Zip__vecDrainPrefix(_.handle, count);
            }
        }
    }

    fn release(*_): ByteVecHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Zip__vecDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

pub struct ZipIndex {
    archive: ArchiveArcHandle,

    static fn read(bytes: []const u8, out_fail: *FailureHandle!): ZipIndex? {
        const arc = unsafe { Bun__Zip__archiveOpenMemory(toRawSlice(bytes), out_fail) }
        if (arc == null) return null;
        return ZipIndex{ archive: arc }
    }

    static fn open(fd: Fd, out_fail: *FailureHandle!): ZipIndex? {
        const arc = unsafe { Bun__Zip__archiveOpenFd(fd, MAX_SAFE_FILE_SIZE, out_fail) }
        if (arc == null) return null;
        return ZipIndex{ archive: arc }
    }

    fn estimatedSize(): usize {
        if (_.archive == null) return 0;
        return unsafe { Bun__Zip__archiveMemoryCost(_.archive) }
    }

    fn names(heap: JsHeapHandle): JSValueHandle! {
        const res = unsafe { Bun__Zip__archiveNames(_.archive, heap) }
        if (!res.ok) return error.JsException;
        return res.value;
    }

    fn comment(heap: JsHeapHandle): JSValueHandle! {
        const res = unsafe { Bun__Zip__archiveComment(_.archive, heap) }
        if (!res.ok) return error.JsException;
        return res.value;
    }

    fn rawComment(heap: JsHeapHandle): JSValueHandle! {
        const raw = unsafe { Bun__Zip__archiveRawComment(_.archive) }
        const res = unsafe { Bun__Zip__createBuffer(heap, raw) }
        if (!res.ok) return error.JsException;
        return res.value;
    }

    fn getAppendOffset(): u64? {
        let offset: u64 = 0;
        if (unsafe { Bun__Zip__archiveAppendOffset(_.archive, &offset) }) {
            return offset;
        }
        return null;
    }

    fn check(heap: JsHeapHandle)! {
        let fail: FailureHandle = null;
        if (!unsafe { Bun__Zip__archiveCheck(_.archive, &fail) }) {
            failAndThrow(heap, fail)?;
        }
    }

    fn member(heap: JsHeapHandle, index: usize): JSValueHandle? {
        const mh = unsafe { Bun__Zip__archiveCreateMember(_.archive, index) }
        if (mh == null) return null;
        return unsafe { Bun__Zip__memberIntoJs(heap, mh) }
    }

    fn releaseArchive(*_): ArchiveArcHandle {
        const arc = _.archive;
        _.archive = null;
        return arc;
    }

    ~init() {
        if (_.archive != null) {
            unsafe {
                Bun__Zip__archiveRelease(_.archive);
            }
            _.archive = null;
        }
    }
}

pub fn readIndex(heap: JsHeapHandle, bytes: []const u8): JSValueHandle! {
    let fail: FailureHandle = null;
    const arc = unsafe { Bun__Zip__archiveOpenMemory(toRawSlice(bytes), &fail) }
    if (arc == null) {
        failAndThrow(heap, fail)?;
    }
    return unsafe { Bun__Zip__indexIntoJs(heap, arc) }
}

pub fn openIndex(cx: JsScopeHandle, fd: Fd): JSValueHandle {
    return unsafe { Bun__Zip__scheduleOpen(cx, fd) }
}

pub fn openIndexSync(heap: JsHeapHandle, fd: Fd): JSValueHandle! {
    let fail: FailureHandle = null;
    const arc = unsafe { Bun__Zip__archiveOpenFd(fd, MAX_SAFE_FILE_SIZE, &fail) }
    if (arc == null) {
        failAndThrow(heap, fail)?;
    }
    return unsafe { Bun__Zip__indexIntoJs(heap, arc) }
}

pub struct ZipMember {
    handle: ZipMemberHandle,

    fn cloneHandle(): ZipMemberHandle {
        if (_.handle == null) {
            const empty: ZipMemberHandle = null;
            return empty;
        }
        return unsafe { Bun__Zip__memberClone(_.handle) }
    }

    fn estimatedSize(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__Zip__memberEstimatedSize(_.handle) }
    }

    fn getMethod(): u16 {
        return unsafe { Bun__Zip__memberContents(_.handle) }.method;
    }

    fn getFlags(): u16 {
        return unsafe { Bun__Zip__memberFlags(_.handle) }
    }

    fn getCrc32(): u32 {
        return unsafe { Bun__Zip__memberContents(_.handle) }.crc32;
    }

    fn getSize(): f64 {
        const c = unsafe { Bun__Zip__memberContents(_.handle) }
        const link_len = unsafe { Bun__Zip__memberLinkTargetLen(_.handle) }
        return f64(c.size + u64(link_len));
    }

    fn getCompressedSize(): f64 {
        return f64(unsafe { Bun__Zip__memberContents(_.handle) }.compressed_size);
    }

    fn getDataOffset(): f64 {
        return f64(unsafe { Bun__Zip__memberContents(_.handle) }.offset);
    }

    fn getMode(): u32 {
        return unsafe { Bun__Zip__memberUnixMode(_.handle) } & UNIX_PERM_MASK;
    }

    fn getIsSymlink(): bool {
        return unsafe { Bun__Zip__memberIsSymlink(_.handle) }
    }

    fn nameBuffer(heap: JsHeapHandle): JSValueHandle! {
        const raw = unsafe { Bun__Zip__memberRawName(_.handle) }
        const res = unsafe { Bun__Zip__createBuffer(heap, raw) }
        if (!res.ok) return error.JsException;
        return res.value;
    }

    fn comment(heap: JsHeapHandle): JSValueHandle! {
        const res = unsafe { Bun__Zip__memberComment(_.handle, heap) }
        if (!res.ok) return error.JsException;
        return res.value;
    }

    fn modified(heap: JsHeapHandle): f64! {
        const mod = unsafe { Bun__Zip__memberModified(_.handle) }
        if (!mod.ok) return error.JsException;
        if (mod.is_utc) {
            return f64(mod.utc_ms);
        }
        let ms: f64 = 0.0;
        const global = unsafe { Bun__Zip__heapGlobal(heap) }
        if (!unsafe { Bun__Zip__dosTimeToMs(global, mod.dos_time, &ms) }) {
            return error.JsException;
        }
        return ms;
    }

    fn contentOfFile(cx: JsScopeHandle, fd: Fd, verify: bool): JSValueHandle {
        const cloned = _.cloneHandle();
        return unsafe { Bun__Zip__scheduleContentFile(cx, cloned, fd, verify) }
    }

    fn contentOfBytes(cx: JsScopeHandle, bytes: PinnedBytesHandle, verify: bool): JSValueHandle {
        const cloned = _.cloneHandle();
        return unsafe { Bun__Zip__scheduleContentBytes(cx, cloned, bytes, verify) }
    }

    fn contentOfFileSync(heap: JsHeapHandle, fd: Fd, verify: bool): JSValueHandle! {
        let fail: FailureHandle = null;
        let vec = ByteVecGuard{
            handle: unsafe { Bun__Zip__memberReadAllFd(_.handle, fd, verify, &fail) },
        }
        if (vec.handle == null) {
            failAndThrow(heap, fail)?;
        }
        const rel = vec.release();
        const res = unsafe { Bun__Zip__createBufferFromVec(heap, rel) }
        if (!res.ok) return error.JsException;
        return res.value;
    }

    fn contentOfBytesSync(heap: JsHeapHandle, bytes: []const u8, verify: bool): JSValueHandle! {
        let fail: FailureHandle = null;
        let vec = ByteVecGuard{
            handle: unsafe { Bun__Zip__memberReadAllMemory(_.handle, toRawSlice(bytes), verify, &fail) },
        }
        if (vec.handle == null) {
            failAndThrow(heap, fail)?;
        }
        const rel = vec.release();
        const res = unsafe { Bun__Zip__createBufferFromVec(heap, rel) }
        if (!res.ok) return error.JsException;
        return res.value;
    }

    fn reader(heap: JsHeapHandle, is_in_file: bool, verify: bool): JSValueHandle! {
        let fail: FailureHandle = null;
        const r = unsafe { Bun__Zip__readingCreate(_.handle, is_in_file, verify, &fail) }
        if (r == null) {
            failAndThrow(heap, fail)?;
        }
        return unsafe { Bun__Zip__readerIntoJs(heap, r) }
    }

    fn compress(cx: JsScopeHandle, data: PinnedBytesHandle, method: u16): JSValueHandle {
        const cloned = _.cloneHandle();
        return unsafe { Bun__Zip__scheduleCompress(cx, cloned, data, method) }
    }

    fn compressSync(heap: JsHeapHandle, data: []const u8, method: u16): JSValueHandle! {
        let out_member: ZipMemberHandle = null;
        let out_bytes: ByteVecHandle = null;
        let fail: FailureHandle = null;
        const ok = unsafe {
            Bun__Zip__memberCompress(_.handle, toRawSlice(data), method, &out_member, &out_bytes, &fail)
        }
        if (!ok) {
            failAndThrow(heap, fail)?;
        }
        let result = CompressedResult{
            member: out_member,
            bytes: out_bytes,
        }
        const global = unsafe { Bun__Zip__heapGlobal(heap) }
        return result.intoJs(global);
    }

    fn streamed(heap: JsHeapHandle, method: u16, expected_size: u64): JSValueHandle {
        // What does not shrink grows by less than that. With more to spare, Java fails on files that fit.
        const size_limit = expected_size +| (expected_size / 4096);
        const m = unsafe { Bun__Zip__memberStreamed(_.handle, method, size_limit) }
        return unsafe { Bun__Zip__memberIntoJs(heap, m) }
    }

    fn localHeader(heap: JsHeapHandle): JSValueHandle! {
        let out = ByteVecGuard.create();
        let fail: FailureHandle = null;
        if (!unsafe { Bun__Zip__memberWriteLocalHeader(_.handle, out.handle, &fail) }) {
            failAndThrow(heap, fail)?;
        }
        const res = unsafe { Bun__Zip__createBuffer(heap, toRawSlice(out.asSlice())) }
        if (!res.ok) return error.JsException;
        return res.value;
    }

    fn descriptor(heap: JsHeapHandle): JSValueHandle! {
        let out = ByteVecGuard.create();
        let fail: FailureHandle = null;
        if (!unsafe { Bun__Zip__memberWriteDescriptor(_.handle, out.handle, &fail) }) {
            failAndThrow(heap, fail)?;
        }
        const res = unsafe { Bun__Zip__createBuffer(heap, toRawSlice(out.asSlice())) }
        if (!res.ok) return error.JsException;
        return res.value;
    }

    fn copy(heap: JsHeapHandle): JSValueHandle! {
        let fail: FailureHandle = null;
        const cp = unsafe { Bun__Zip__memberAsCopy(_.handle, &fail) }
        if (cp == null) {
            failAndThrow(heap, fail)?;
        }
        return unsafe { Bun__Zip__memberIntoJs(heap, cp) }
    }

    fn placedAt(heap: JsHeapHandle, local_offset: u64, data_offset: u64): JSValueHandle {
        const placed = unsafe { Bun__Zip__memberPlacedAt(_.handle, local_offset, data_offset) }
        return unsafe { Bun__Zip__memberIntoJs(heap, placed) }
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Zip__memberDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

pub fn createMember(
    heap: JsHeapHandle,
    name: []const u8,
    comment: []const u8,
    is_symlink: bool,
    mode: u32,
    modified: f64,
): JSValueHandle! {
    const milliseconds = @as(i64, @intFromFloat(modified));
    const global = unsafe { Bun__Zip__heapGlobal(heap) }
    let fail: FailureHandle = null;
    const mh = unsafe {
        Bun__Zip__memberCreate(global, toRawSlice(name), toRawSlice(comment), is_symlink, mode, milliseconds, &fail)
    }
    if (mh == null) {
        failAndThrow(heap, fail)?;
    }
    return unsafe { Bun__Zip__memberIntoJs(heap, mh) }
}

pub struct CompressedResult {
    member: ZipMemberHandle,
    bytes: ByteVecHandle,

    fn intoJs(*_, global: JSGlobalObjectHandle): JSValueHandle! {
        const mh = _.member;
        _.member = null;
        const bh = _.bytes;
        _.bytes = null;
        const member_val = unsafe { Bun__Zip__memberIntoJsGlobal(global, mh) }
        if (bh != null) {
            const buf_res = unsafe { Bun__Zip__createBufferFromVecGlobal(global, bh) }
            if (!buf_res.ok) return error.JsException;
            unsafe {
                Bun__Zip__memberSetCompressedCached(member_val, global, buf_res.value);
            }
        }
        return member_val;
    }

    ~init() {
        if (_.member != null) {
            unsafe {
                Bun__Zip__memberDestroy(_.member);
            }
            _.member = null;
        }
        if (_.bytes != null) {
            unsafe {
                Bun__Zip__vecDestroy(_.bytes);
            }
            _.bytes = null;
        }
    }
}

pub struct ZipReader {
    reading: ReadingArcHandle,

    fn getIsDone(): bool {
        if (_.reading == null) return true;
        return unsafe { Bun__Zip__readingIsDone(_.reading) }
    }

    fn readFile(cx: JsScopeHandle, fd: Fd): JSValueHandle {
        const cloned = unsafe { Bun__Zip__readingClone(_.reading) }
        return unsafe { Bun__Zip__scheduleReadFile(cx, cloned, fd) }
    }

    fn readBytes(cx: JsScopeHandle, bytes: PinnedBytesHandle): JSValueHandle {
        const cloned = unsafe { Bun__Zip__readingClone(_.reading) }
        return unsafe { Bun__Zip__scheduleReadBytes(cx, cloned, bytes) }
    }

    fn close() {
        if (_.reading != null) {
            unsafe {
                Bun__Zip__readingClose(_.reading);
            }
        }
    }

    ~init() {
        if (_.reading != null) {
            unsafe {
                Bun__Zip__readingRelease(_.reading);
            }
            _.reading = null;
        }
    }
}

pub struct ZipEncoder {
    member: ZipMember,
    sum: ZipSum,
    part: ByteVecGuard,
    zstd: SharedZstdHandle,

    static fn create(member_handle: ZipMemberHandle): ZipEncoder {
        const cloned = unsafe { Bun__Zip__memberClone(member_handle) }
        const method = unsafe { Bun__Zip__memberContents(cloned) }.method;
        const zstd: SharedZstdHandle = if (compressionOf(method) == .Zstd) unsafe { Bun__Zip__zstdStreamCreate() } else null;
        return ZipEncoder{
            member: ZipMember{ handle: cloned },
            sum: ZipSum{ crc32: 0, size: 0 },
            part: ByteVecGuard.create(),
            zstd: zstd,
        }
    }

    fn push(*_, heap: JsHeapHandle, chunk: []const u8, offset: usize): usize! {
        const taken_all: []const u8 = if (offset < chunk.len) chunk[offset..] else "";
        const cur_len = _.part.len();
        const space = if (PART_LEN > cur_len) PART_LEN - cur_len else @as(usize, 0);
        const take_len = if (taken_all.len < space) taken_all.len else space;
        const taken = taken_all[0..take_len];

        if (_.member.getMethod() != METHOD_STORE) {
            if (!_.part.append(taken)) {
                unsafe {
                    Bun__Zip__throwAllocError(heap);
                }
                return error.AllocError;
            }
        }
        const next_crc = unsafe { Bun__Zip__crc32(_.sum.crc32, toRawSlice(taken)) }
        _.sum.crc32 = next_crc;
        _.sum.size += u64(taken.len);
        return taken.len;
    }

    fn getIsFull(): bool {
        return _.part.len() == PART_LEN;
    }

    fn flush(*_, cx: JsScopeHandle, is_last: bool): JSValueHandle {
        const input = _.part.release();
        _.part = ByteVecGuard.create();
        const zstd_cloned: SharedZstdHandle = if (_.zstd != null) unsafe { Bun__Zip__zstdStreamClone(_.zstd) } else null;
        return unsafe { Bun__Zip__schedulePart(cx, input, is_last, zstd_cloned) }
    }

    fn finish(heap: JsHeapHandle, compressed_size: u64): JSValueHandle {
        const method = _.member.getMethod();
        const out_m = unsafe { Bun__Zip__memberWithSum(_.member.handle, method, _.sum, compressed_size) }
        return unsafe { Bun__Zip__memberIntoJs(heap, out_m) }
    }

    fn close(*_) {
        _.part.clear();
        if (_.zstd != null) {
            unsafe {
                Bun__Zip__zstdStreamRelease(_.zstd);
            }
            _.zstd = null;
        }
    }

    ~init() {
        _.member.~init();
        _.part.~init();
        if (_.zstd != null) {
            unsafe {
                Bun__Zip__zstdStreamRelease(_.zstd);
            }
            _.zstd = null;
        }
    }
}

pub struct ZipWriter {
    directory: DirectoryHandle,
    pending: ByteVecGuard,
    /// Ends with what is in front of the directory.
    passed: ByteVecGuard,
    size: usize,

    static fn create(): ZipWriter {
        return ZipWriter{
            directory: unsafe { Bun__Zip__dirCreate() },
            pending: ByteVecGuard.create(),
            passed: ByteVecGuard.create(),
            size: 0,
        }
    }

    fn estimatedSize(): usize {
        return _.size;
    }

    fn add(*_, heap: JsHeapHandle, member_handle: ZipMemberHandle, local_offset: u64)! {
        let fail: FailureHandle = null;
        if (!unsafe { Bun__Zip__dirAdd(_.directory, member_handle, local_offset, &fail) }) {
            failAndThrow(heap, fail)?;
        }
    }

    fn keep(*_, heap: JsHeapHandle, member_handle: ZipMemberHandle)! {
        let fail: FailureHandle = null;
        if (!unsafe { Bun__Zip__dirKeep(_.directory, member_handle, &fail) }) {
            failAndThrow(heap, fail)?;
        }
    }

    fn addCopy(*_, heap: JsHeapHandle, member_handle: ZipMemberHandle, bytes: []const u8, local_offset: u64): usize! {
        let fail: FailureHandle = null;
        const copy_h = unsafe { Bun__Zip__memberAsCopy(member_handle, &fail) }
        if (copy_h == null) {
            failAndThrow(heap, fail)?;
        }
        const copy_guard = ZipMember{ handle: copy_h }
        const start = _.pending.len();

        let ok = unsafe { Bun__Zip__memberWriteLocalHeader(copy_guard.handle, _.pending.handle, &fail) }
        if (ok) {
            const c = unsafe { Bun__Zip__memberContents(copy_guard.handle) }
            const copy_len = usize(c.compressed_size);
            if (copy_len <= bytes.len) {
                ok = _.pending.append(bytes[0..copy_len]);
                if (!ok) {
                    _.pending.truncate(start);
                    unsafe {
                        Bun__Zip__throwAllocError(heap);
                    }
                    return error.AllocError;
                }
            } else {
                _.pending.truncate(start);
                unsafe {
                    Bun__Zip__throwAllocError(heap);
                }
                return error.AllocError;
            }
        }
        if (ok) {
            ok = unsafe { Bun__Zip__memberWriteDescriptor(copy_guard.handle, _.pending.handle, &fail) }
        }
        if (!ok) {
            _.pending.truncate(start);
            failAndThrow(heap, fail)?;
        }
        _.add(heap, copy_guard.handle, local_offset)?;
        return _.pending.len() - start;
    }

    fn pass(*_, this_val: JSValueHandle, heap: JsHeapHandle, bytes: []const u8)! {
        const kept = DIRECTORY_LOOKBEHIND;
        const tail_start = if (bytes.len > kept) bytes.len - kept else @as(usize, 0);
        const last = bytes[tail_start..];
        const cur_passed = _.passed.len();
        if (cur_passed + last.len > 2 * kept) {
            _.passed.drainPrefix(cur_passed + last.len - kept);
        }
        if (!_.passed.append(last)) {
            unsafe {
                Bun__Zip__throwAllocError(heap);
            }
            return error.AllocError;
        }
        const new_size = unsafe { Bun__Zip__dirMemoryCost(_.directory) } + _.pending.capacity() + _.passed.capacity();
        const before = _.size;
        _.size = new_size;
        if (new_size > before) {
            unsafe {
                Bun__Zip__reportExtraMemory(heap, this_val, new_size - before);
            }
        }
    }

    fn take(*_, this_val: JSValueHandle, heap: JsHeapHandle): JSValueHandle! {
        const pending_slice = _.pending.asSlice();
        _.pass(this_val, heap, pending_slice)?;
        const res = unsafe { Bun__Zip__createBuffer(heap, toRawSlice(pending_slice)) }
        if (!res.ok) return error.JsException;
        _.pending.clear();
        return res.value;
    }

    fn finish(*_, heap: JsHeapHandle, offset: u64, comment: []const u8): JSValueHandle! {
        const passed_slice = _.passed.asSlice();
        let fail: FailureHandle = null;
        let out = ByteVecGuard{
            handle: unsafe {
                Bun__Zip__dirFinish(_.directory, offset, toRawSlice(passed_slice), toRawSlice(comment), &fail)
            },
        }
        _.passed.clear();
        if (out.handle == null) {
            failAndThrow(heap, fail)?;
        }
        const res = unsafe { Bun__Zip__createBuffer(heap, toRawSlice(out.asSlice())) }
        if (!res.ok) return error.JsException;
        return res.value;
    }

    fn close(*_) {
        if (_.directory != null) {
            unsafe {
                Bun__Zip__dirDestroy(_.directory);
            }
            _.directory = unsafe { Bun__Zip__dirCreate() }
        }
        _.pending.clear();
        _.passed.clear();
        _.size = 0;
    }

    ~init() {
        if (_.directory != null) {
            unsafe {
                Bun__Zip__dirDestroy(_.directory);
            }
            _.directory = null;
        }
        _.pending.~init();
        _.passed.~init();
    }
}
