// Source: bun-v1.5.0 src/runtime/dns_jsc/answer_jsc.rs | Eco: bun-only

//! DNS replies and errors converted into JS values.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type JSPromisePtr = *!?;
pub type ReplyHandle = *!?;
pub type RecordsHandle = *!?;
pub type RecordIterHandle = *!?;
pub type RecordHandle = *!?;
pub type ScratchHandle = *!?;
pub type SystemErrorHandle = *!?;
pub type JSValue = i64;

pub const JSVALUE_UNDEFINED: JSValue = 10;
pub const UV_EAI_NONAME: i32 = -3008;
pub const UV_EAI_NODATA: i32 = -3007;

pub err JsError {
    Thrown,
}

/// Whose conventions a DNS JS value follows.
pub union(enum) Api {
    Bun: void,
    Node: bool,

    fn isBun(): bool {
        return switch (_) {
            .Bun => true,
            .Node => false,
        };
    }

    fn isNodeNoTtl(): bool {
        return switch (_) {
            .Bun => false,
            .Node ttl => !ttl,
        };
    }
}

pub enum RecordType: u8 {
    ANY = 0,
    A = 1,
    AAAA = 2,
    CNAME = 3,
    MX = 4,
    NS = 5,
    TXT = 6,
    SRV = 7,
    PTR = 8,
    NAPTR = 9,
    SOA = 10,
    TLSA = 11,
    CAA = 12,

    fn name(): string {
        return switch (_) {
            .ANY => "ANY",
            .A => "A",
            .AAAA => "AAAA",
            .CNAME => "CNAME",
            .MX => "MX",
            .NS => "NS",
            .TXT => "TXT",
            .SRV => "SRV",
            .PTR => "PTR",
            .NAPTR => "NAPTR",
            .SOA => "SOA",
            .TLSA => "TLSA",
            .CAA => "CAA",
        };
    }
}

pub enum ReplyKind: u8 {
    Records = 0,
    Addresses = 1,
    Names = 2,
    NameInfo = 3,
}

pub enum RecordKind: u8 {
    Address = 0,
    Name = 1,
    Mx = 2,
    Txt = 3,
    Srv = 4,
    Naptr = 5,
    Soa = 6,
    Tlsa = 7,
    Caa = 8,
}

@c pub struct RawBytes {
    ptr: ([*]const u8!)?,
    len: usize,
}

fn rawToSlice(r: RawBytes): []const u8 {
    if (r.len == 0) return "";
    if (p := r.ptr) {
        return unsafe { p[0..r.len] };
    }
    return "";
}

pub @c {
    fn Bun__DnsAnswer__createUtf8(global: JSGlobalObjectPtr, ptr: ([*]const u8!)?, len: usize, out_val: *JSValue!): bool;
    fn Bun__DnsAnswer__createLatin1(global: JSGlobalObjectPtr, ptr: ([*]const u8!)?, len: usize, out_val: *JSValue!): bool;
    fn Bun__DnsAnswer__createEmptyArray(global: JSGlobalObjectPtr, cap: usize, out_arr: *JSValue!): bool;
    fn Bun__DnsAnswer__arrayPutIndex(global: JSGlobalObjectPtr, arr: JSValue, idx: u32, val: JSValue): bool;
    fn Bun__DnsAnswer__createArray2(global: JSGlobalObjectPtr, a: JSValue, b: JSValue, out_arr: *JSValue!): bool;
    fn Bun__DnsAnswer__objectPut(global: JSGlobalObjectPtr, obj: JSValue, key_ptr: ([*]const u8!)?, key_len: usize, val: JSValue);
    fn Bun__DnsAnswer__objectPutNonEnum(global: JSGlobalObjectPtr, obj: JSValue, key_ptr: ([*]const u8!)?, key_len: usize, val: JSValue);
    fn Bun__DnsAnswer__objectPutMayBeIndex(global: JSGlobalObjectPtr, obj: JSValue, key_ptr: ([*]const u8!)?, key_len: usize, val: JSValue): bool;

    fn Bun__DnsAnswer__replyKind(reply: ReplyHandle): u8;
    fn Bun__DnsAnswer__replyRecords(reply: ReplyHandle): RecordsHandle;
    fn Bun__DnsAnswer__replyAddressesToJs(reply: ReplyHandle, global: JSGlobalObjectPtr, out_arr: *JSValue!): bool;
    fn Bun__DnsAnswer__replyNamesToJs(reply: ReplyHandle, global: JSGlobalObjectPtr, out_arr: *JSValue!): bool;
    fn Bun__DnsAnswer__replyNameInfoHost(reply: ReplyHandle, out: *RawBytes!);
    fn Bun__DnsAnswer__replyNameInfoService(reply: ReplyHandle, out: *RawBytes!): bool;

    fn Bun__DnsAnswer__recordsAsked(records: RecordsHandle): u8;
    fn Bun__DnsAnswer__recordsAddressesToJs(records: RecordsHandle, global: JSGlobalObjectPtr, out_arr: *JSValue!): bool;
    fn Bun__DnsAnswer__recordsIterNew(records: RecordsHandle, kind: u8, max_count: usize): RecordIterHandle;
    fn Bun__DnsAnswer__recordsIterPeek(iter: RecordIterHandle): bool;
    fn Bun__DnsAnswer__recordsIterNext(iter: RecordIterHandle): RecordHandle;
    fn Bun__DnsAnswer__recordsIterDrop(iter: RecordIterHandle);

    fn Bun__DnsAnswer__scratchNew(): ScratchHandle;
    fn Bun__DnsAnswer__scratchDrop(s: ScratchHandle);

    fn Bun__DnsAnswer__recordToJs(
        record: RecordHandle,
        has_type_name: bool,
        type_name: JSValue,
        asked: u8,
        is_bun: bool,
        scratch: ScratchHandle,
        global: JSGlobalObjectPtr,
        out_val: *JSValue!,
    ): bool;

    fn Bun__DnsAnswer__errorCode(err_code: i32): RawBytes;
    fn Bun__DnsAnswer__errorIsEnotfound(err_code: i32): bool;
    fn Bun__DnsAnswer__uvErrorName(uv_errno: i32, out: *RawBytes!): bool;
    fn Bun__DnsAnswer__addrInfoToUvErrno(status: i32, out_uv: *i32!): bool;

    fn Bun__DnsAnswer__sysErrorCreate(
        errno_val: i32,
        code_ptr: ([*]const u8!)?,
        code_len: usize,
        msg_ptr: ([*]const u8!)?,
        msg_len: usize,
        syscall_ptr: ([*]const u8!)?,
        syscall_len: usize,
        host_ptr: ([*]const u8!)?,
        host_len: usize,
    ): SystemErrorHandle;
    fn Bun__DnsAnswer__sysErrorDrop(e: SystemErrorHandle);
    fn Bun__DnsAnswer__sysErrorToInstance(e: SystemErrorHandle, global: JSGlobalObjectPtr): JSValue;

    fn Bun__DnsAnswer__preferAsyncStack(instance: JSValue, global: JSGlobalObjectPtr, promise: JSPromisePtr): bool;
    fn Bun__DnsAnswer__asPromise(val: JSValue): JSPromisePtr;
    fn Bun__DnsAnswer__scopeGlobal(cx: JsScopeHandle): JSGlobalObjectPtr;
    fn Bun__DnsAnswer__canonicalizeIp(
        src_ptr: ([*]const u8!)?,
        src_len: usize,
        out_buf: ([*]u8!)?,
        out_cap: usize,
        out_len: *usize!,
    ): bool;
}

/// RAII scratch buffer for formatting DNS wire names into UTF-8.
struct ScratchBuf {
    handle: ScratchHandle = null,

    static fn create(): ScratchBuf {
        return ScratchBuf{ handle: unsafe { Bun__DnsAnswer__scratchNew() } };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__DnsAnswer__scratchDrop(h); }
        }
    }
}

/// RAII iterator over DNS records of a specific `RecordType`.
struct RecordIter {
    handle: RecordIterHandle = null,

    static fn open(records: RecordsHandle, kind: RecordType, max_count: usize): RecordIter {
        return RecordIter{
            handle: unsafe { Bun__DnsAnswer__recordsIterNew(records, @intFromEnum(kind), max_count) },
        };
    }

    fn hasNext(): bool {
        if (_.handle == null) return false;
        return unsafe { Bun__DnsAnswer__recordsIterPeek(_.handle) };
    }

    fn next(*_): RecordHandle {
        if (_.handle == null) {
            const empty: RecordHandle = null;
            return empty;
        }
        return unsafe { Bun__DnsAnswer__recordsIterNext(_.handle) };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__DnsAnswer__recordsIterDrop(h); }
        }
    }
}

/// Owned `SystemError` handle with deterministic RAII release.
pub struct OwnedSystemError {
    handle: SystemErrorHandle = null,

    fn toErrorInstance(global: JSGlobalObjectPtr): JSValue {
        return unsafe { Bun__DnsAnswer__sysErrorToInstance(_.handle, global) };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__DnsAnswer__sysErrorDrop(h); }
        }
    }
}

fn createUtf8(global: JSGlobalObjectPtr, bytes: []const u8): JSValue!JsError {
    let val: JSValue = JSVALUE_UNDEFINED;
    const ptr: ([*]const u8!)? = if (bytes.len == 0) null else bytes.ptr;
    if (!unsafe { Bun__DnsAnswer__createUtf8(global, ptr, bytes.len, &val) }) return error.Thrown;
    return val;
}

fn createLatin1(global: JSGlobalObjectPtr, bytes: []const u8): JSValue!JsError {
    let val: JSValue = JSVALUE_UNDEFINED;
    const ptr: ([*]const u8!)? = if (bytes.len == 0) null else bytes.ptr;
    if (!unsafe { Bun__DnsAnswer__createLatin1(global, ptr, bytes.len, &val) }) return error.Thrown;
    return val;
}

pub fn replyToJs(reply: ReplyHandle, api: Api, global: JSGlobalObjectPtr): JSValue!JsError {
    const kind_u8 = unsafe { Bun__DnsAnswer__replyKind(reply) };
    if (kind_u8 == @intFromEnum(ReplyKind.Records)) {
        const recs = unsafe { Bun__DnsAnswer__replyRecords(reply) };
        return recordsToJs(recs, api, global);
    }
    if (kind_u8 == @intFromEnum(ReplyKind.Addresses)) {
        let arr: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__DnsAnswer__replyAddressesToJs(reply, global, &arr) }) return error.Thrown;
        return arr;
    }
    if (kind_u8 == @intFromEnum(ReplyKind.Names)) {
        let arr: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__DnsAnswer__replyNamesToJs(reply, global, &arr) }) return error.Thrown;
        return arr;
    }
    let host_raw = RawBytes{ ptr: null, len: 0 };
    unsafe { Bun__DnsAnswer__replyNameInfoHost(reply, &host_raw); }
    const host_js = createUtf8(global, rawToSlice(host_raw))?;
    let svc_raw = RawBytes{ ptr: null, len: 0 };
    let svc_js: JSValue = JSVALUE_UNDEFINED;
    if (unsafe { Bun__DnsAnswer__replyNameInfoService(reply, &svc_raw) }) {
        svc_js = createUtf8(global, rawToSlice(svc_raw))?;
    }
    let pair: JSValue = JSVALUE_UNDEFINED;
    if (!unsafe { Bun__DnsAnswer__createArray2(global, host_js, svc_js, &pair) }) return error.Thrown;
    return pair;
}

fn recordToJs(
    record: RecordHandle,
    type_name: JSValue?,
    asked: RecordType,
    api: Api,
    scratch: ScratchHandle,
    global: JSGlobalObjectPtr,
): JSValue!JsError {
    let out: JSValue = JSVALUE_UNDEFINED;
    const has_tn = type_name != null;
    const tn_val: JSValue = type_name ?? JSVALUE_UNDEFINED;
    if (!unsafe {
        Bun__DnsAnswer__recordToJs(record, has_tn, tn_val, @intFromEnum(asked), api.isBun(), scratch, global, &out)
    }) {
        return error.Thrown;
    }
    if (!api.isBun() && (asked == .NAPTR || asked == .SOA)) {
        const k = "type";
        unsafe { Bun__DnsAnswer__objectPut(global, out, k.ptr, k.len, JSVALUE_UNDEFINED); }
    }
    return out;
}

fn recordsToJs(records: RecordsHandle, api: Api, global: JSGlobalObjectPtr): JSValue!JsError {
    const asked: RecordType = @enumFromInt(unsafe { Bun__DnsAnswer__recordsAsked(records) });
    const scratch = ScratchBuf.create();

    if ((asked == .A || asked == .AAAA) && api.isNodeNoTtl()) {
        let arr: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__DnsAnswer__recordsAddressesToJs(records, global, &arr) }) return error.Thrown;
        return arr;
    }
    if (asked == .CNAME) {
        let arr: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__DnsAnswer__createEmptyArray(global, 0, &arr) }) return error.Thrown;
        let it = RecordIter.open(records, .CNAME, 1);
        let idx: u32 = 0;
        while (true) {
            const rec = it.next();
            if (rec == null) break;
            const js_rec = recordToJs(rec, null, asked, api, scratch.handle, global)?;
            if (!unsafe { Bun__DnsAnswer__arrayPutIndex(global, arr, idx, js_rec) }) return error.Thrown;
            idx += 1;
        }
        return arr;
    }
    if (asked == .SOA) {
        let it = RecordIter.open(records, .SOA, 1);
        const first = it.next();
        if (first == null) return JSVALUE_UNDEFINED;
        return recordToJs(first, null, asked, api, scratch.handle, global);
    }
    if (asked != .ANY) {
        let type_name: JSValue? = null;
        if (!api.isBun() && (asked == .MX || asked == .SRV || asked == .CAA)) {
            type_name = createLatin1(global, asked.name())?;
        }
        let arr: JSValue = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__DnsAnswer__createEmptyArray(global, 0, &arr) }) return error.Thrown;
        let it = RecordIter.open(records, asked, 0xFFFF_FFFF);
        let idx: u32 = 0;
        while (true) {
            const rec = it.next();
            if (rec == null) break;
            const js_rec = recordToJs(rec, type_name, asked, api, scratch.handle, global)?;
            if (!unsafe { Bun__DnsAnswer__arrayPutIndex(global, arr, idx, js_rec) }) return error.Thrown;
            idx += 1;
        }
        return arr;
    }

    let all: JSValue = JSVALUE_UNDEFINED;
    if (!unsafe { Bun__DnsAnswer__createEmptyArray(global, 0, &all) }) return error.Thrown;
    let len: u32 = 0;
    const kinds: [12]RecordType = [
        .CNAME, .A, .AAAA, .MX, .NS, .TXT, .SRV, .PTR, .NAPTR, .SOA, .TLSA, .CAA,
    ];
    for (kind of kinds) {
        const max_n: usize = if (kind == .CNAME || kind == .SOA) 1 else 0xFFFF_FFFF;
        let it = RecordIter.open(records, kind, max_n);
        if (!it.hasNext()) continue;
        const type_name = createLatin1(global, kind.name())?;
        while (true) {
            const rec = it.next();
            if (rec == null) break;
            const js_rec = recordToJs(rec, type_name, asked, api, scratch.handle, global)?;
            if (!unsafe { Bun__DnsAnswer__arrayPutIndex(global, all, len, js_rec) }) return error.Thrown;
            len += 1;
        }
    }
    return all;
}

pub fn codeWithoutPrefix(err_code: i32): string {
    const full = rawToSlice(unsafe { Bun__DnsAnswer__errorCode(err_code) });
    if (full.len >= 4) return full[4..];
    return full;
}

fn nameDnsException(instance: JSValue, global: JSGlobalObjectPtr): JSValue!JsError {
    const name_js = createUtf8(global, "DNSException")?;
    const k = "name";
    unsafe { Bun__DnsAnswer__objectPut(global, instance, k.ptr, k.len, name_js); }
    return instance;
}

fn buildSystemError(
    err_code: i32,
    use_full_code: bool,
    syscall: []const u8,
    hostname: ([]const u8)?,
): OwnedSystemError {
    const short_code = codeWithoutPrefix(err_code);
    const full_code = rawToSlice(unsafe { Bun__DnsAnswer__errorCode(err_code) });
    const code = if (use_full_code) full_code else short_code;
    const errno_val: i32 = if (use_full_code)
        err_code
    else if (unsafe { Bun__DnsAnswer__errorIsEnotfound(err_code) })
        UV_EAI_NONAME
    else
        err_code;

    let msg_buf: [512]u8 = undefined;
    let msg: string = "";
    if (host := hostname) {
        msg = std.fmt.bufPrint(msg_buf[0..], "{s} {s} {s}", .{ syscall, short_code, host }) catch short_code;
    } else {
        msg = std.fmt.bufPrint(msg_buf[0..], "{s} {s}", .{ syscall, short_code }) catch short_code;
    }
    let host_ptr: ([*]const u8!)? = null;
    let host_len: usize = 0;
    if (host := hostname) {
        if (host.len > 0) {
            host_ptr = host.ptr;
            host_len = host.len;
        }
    }
    const h = unsafe {
        Bun__DnsAnswer__sysErrorCreate(
            errno_val,
            if (code.len == 0) null else code.ptr,
            code.len,
            if (msg.len == 0) null else msg.ptr,
            msg.len,
            if (syscall.len == 0) null else syscall.ptr,
            syscall.len,
            host_ptr,
            host_len,
        )
    };
    return OwnedSystemError{ handle: h };
}

pub fn errorForPromise(
    err_code: i32,
    syscall: []const u8,
    hostname: ([]const u8)?,
    promise: JSPromisePtr,
    global: JSGlobalObjectPtr,
): JSValue!JsError {
    const sys_err = buildSystemError(err_code, true, syscall, hostname);
    const instance = nameDnsException(sys_err.toErrorInstance(global), global)?;
    if (!unsafe { Bun__DnsAnswer__preferAsyncStack(instance, global, promise) }) {
        const short_code = codeWithoutPrefix(err_code);
        let stack_buf: [576]u8 = undefined;
        let stack_str: string = "DNSException";
        if (host := hostname) {
            stack_str = std.fmt.bufPrint(stack_buf[0..], "DNSException: {s} {s} {s}", .{ syscall, short_code, host }) catch "DNSException";
        } else {
            stack_str = std.fmt.bufPrint(stack_buf[0..], "DNSException: {s} {s}", .{ syscall, short_code }) catch "DNSException";
        }
        const stack_js = createUtf8(global, stack_str)?;
        const k = "stack";
        unsafe { Bun__DnsAnswer__objectPutNonEnum(global, instance, k.ptr, k.len, stack_js); }
    }
    return instance;
}

pub fn preferAsyncStack(cx: JsScopeHandle, err_val: JSValue, promise_val: JSValue) {
    const promise = unsafe { Bun__DnsAnswer__asPromise(promise_val) };
    if (promise != null) {
        const global = unsafe { Bun__DnsAnswer__scopeGlobal(cx) };
        * = unsafe { Bun__DnsAnswer__preferAsyncStack(err_val, global, promise) };
    }
}

pub fn systemErrorWithSyscallAndHostname(err_code: i32, syscall: []const u8, hostname: []const u8): OwnedSystemError {
    return buildSystemError(err_code, false, syscall, hostname);
}

pub fn errorToJsWithSyscallAndHostname(
    err_code: i32,
    global: JSGlobalObjectPtr,
    syscall: []const u8,
    hostname: []const u8,
): JSValue!JsError {
    const sys_err = buildSystemError(err_code, false, syscall, hostname);
    return nameDnsException(sys_err.toErrorInstance(global), global);
}

pub fn getaddrinfoError(status: i32, hostname: []const u8): OwnedSystemError? {
    let uv_errno: i32 = 0;
    if (!unsafe { Bun__DnsAnswer__addrInfoToUvErrno(status, &uv_errno) }) return null;
    let code: string = "UNKNOWN";
    let name_raw = RawBytes{ ptr: null, len: 0 };
    if (uv_errno == UV_EAI_NODATA || uv_errno == UV_EAI_NONAME) {
        code = "ENOTFOUND";
    } else if (unsafe { Bun__DnsAnswer__uvErrorName(uv_errno, &name_raw) }) {
        code = rawToSlice(name_raw);
    }
    let msg_buf: [512]u8 = undefined;
    const msg = std.fmt.bufPrint(msg_buf[0..], "getaddrinfo {s} {s}", .{ code, hostname }) catch "getaddrinfo";
    const sc = "getaddrinfo";
    const h = unsafe {
        Bun__DnsAnswer__sysErrorCreate(
            uv_errno,
            code.ptr,
            code.len,
            msg.ptr,
            msg.len,
            sc.ptr,
            sc.len,
            if (hostname.len == 0) null else hostname.ptr,
            hostname.len,
        )
    };
    return OwnedSystemError{ handle: h };
}

pub fn notAHostnameError(global: JSGlobalObjectPtr, enotfound_code: i32, hostname: []const u8): JSValue {
    const sys_err = systemErrorWithSyscallAndHostname(enotfound_code, "getaddrinfo", hostname);
    return sys_err.toErrorInstance(global);
}

pub fn canonicalizeIp(cx: JsScopeHandle, address: []const u8, address_value: JSValue): JSValue!JsError {
    const global = unsafe { Bun__DnsAnswer__scopeGlobal(cx) };
    let buf: [64]u8 = undefined;
    let out_len: usize = 0;
    const src_ptr: ([*]const u8!)? = if (address.len == 0) null else address.ptr;
    if (!unsafe { Bun__DnsAnswer__canonicalizeIp(src_ptr, address.len, buf[0..].ptr, buf.len, &out_len) }) {
        return JSVALUE_UNDEFINED;
    }
    const canonical = buf[0..out_len];
    if (std.mem.eql(u8, address, canonical)) {
        return address_value;
    }
    return createUtf8(global, canonical);
}
