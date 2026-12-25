// Source: bun-v1.5.0 src/http/RequestTrace.rs | Eco: decouple

import owner_mod from "./RequestOwner.cp";

const RequestOwnerHandle = owner_mod.RequestOwnerHandle;

// --- RAII owned bytes & header list ---

pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn empty(): OwnedBytes { return OwnedBytes{ ptr: null, len_val: 0, cap: 0 }; }

    static fn fromSlice(bytes: []const u8): OwnedBytes {
        let out = OwnedBytes.empty();
        out.extendFromSlice(bytes);
        return move out;
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const u8 {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 64 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM");
            if (_.len_val > 0) {
                if (old := _.ptr) {
                    @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.c_allocator.free(old[0.._.cap]);
                }
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }

    fn push(*_, byte: u8) {
        _.reserve(1);
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = byte; }
            _.len_val += 1;
        }
    }

    fn extendFromSlice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        _.reserve(bytes.len);
        if (*p := _.ptr) {
            unsafe { @memcpy(p[_.len_val.._.len_val + bytes.len], bytes); }
            _.len_val += bytes.len;
        }
    }

    fn take(*_): OwnedBytes {
        const prev = OwnedBytes{ ptr: _.ptr, len_val: _.len_val, cap: _.cap };
        _.ptr = null;
        _.len_val = 0;
        _.cap = 0;
        return move prev;
    }

    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

pub struct HeaderSlice { name: []const u8, value: []const u8 }

pub struct OwnedHeader {
    name: OwnedBytes,
    value: OwnedBytes,
    static fn fromSlices(name: []const u8, value: []const u8): OwnedHeader {
        return OwnedHeader{ name: OwnedBytes.fromSlice(name), value: OwnedBytes.fromSlice(value) };
    }
    ~init() { _.name.~init(); _.value.~init(); }
}

pub struct OwnedHeaders {
    ptr: ([*]OwnedHeader!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): OwnedHeaders { return OwnedHeaders{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }

    fn slice(): []const OwnedHeader {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn append(*_, name: []const u8, value: []const u8) {
        if (_.len_val == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc(OwnedHeader, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old := _.ptr) {
                        @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                        std.heap.c_allocator.free(old[0.._.cap]);
                    }
                }
                _.ptr = mem.ptr;
                _.cap = new_cap;
            }
        }
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = OwnedHeader.fromSlices(name, value); }
            _.len_val += 1;
        }
    }

    ~init() {
        if (_.cap > 0) {
            if (*p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } }
                unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

// --- Core trace domain types ---

pub enum TraceProtocol: u8 { Http1_1 = 0, Http2 = 1, Http3 = 2 }
pub enum RequestStageKind: u8 { Headers = 0, Body = 1, ProxyBody = 2, Done = 3 }
pub enum TracedStage: u8 { Nothing = 0, Head = 1, HeadAndBody = 2 }
pub struct Endpoints { local: std.net.Address? = null, remote: std.net.Address? = null }

/// The first request, or the one that follows a redirect, before it is sent.
pub struct Hop {
    method: OwnedBytes,
    origin: OwnedBytes,
    path: OwnedBytes,
    headers: OwnedHeaders,
    has_body: bool,
    content_length: u64?,

    ~init() {
        _.method.~init();
        _.origin.~init();
        _.path.~init();
        _.headers.~init();
    }
}

pub struct HeadSentData {
    head: OwnedBytes,
    protocol: TraceProtocol,
    endpoints: Endpoints?,

    ~init() { _.head.~init(); }
}

pub struct ResponseHeadData {
    status_code: u16,
    status_text: OwnedBytes,
    headers: OwnedHeaders,

    ~init() {
        _.status_text.~init();
        _.headers.~init();
    }
}

pub union(enum) TraceEvent {
    Connecting,
    HeadSent: HeadSentData,
    BodyChunkSent: OwnedBytes,
    BodySent,
    DeclaredLengthSent,
    ResponseHead: ResponseHeadData,
    BodyChunkReceived: OwnedBytes,
    ResponseEnd,
    Redirect: Hop,

    ~init() {
        switch (*_) {
            .HeadSent *d => d.~init(),
            .BodyChunkSent *b => b.~init(),
            .ResponseHead *r => r.~init(),
            .BodyChunkReceived *b => b.~init(),
            .Redirect *h => h.~init(),
            .Connecting, .BodySent, .DeclaredLengthSent, .ResponseEnd => {},
        }
    }
}

/// RAII FIFO ring buffer for `TraceEvent` (replaces Rust `VecDeque<Event>`).
pub struct EventQueue {
    ptr: ([*]TraceEvent!)? = null,
    head: usize = 0,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): EventQueue { return EventQueue{ ptr: null, head: 0, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }

    fn grow(*_) {
        const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        unsafe {
            let mem = std.heap.c_allocator.alloc(TraceEvent, new_cap) catch @panic("OOM");
            if (_.len_val > 0) {
                if (old := _.ptr) {
                    let i: usize = 0;
                    while (i < _.len_val) : (i += 1) {
                        mem[i] = old[(_.head + i) % _.cap];
                    }
                    std.heap.c_allocator.free(old[0.._.cap]);
                }
            }
            _.ptr = mem.ptr;
            _.head = 0;
            _.cap = new_cap;
        }
    }

    fn pushBack(*_, move event: TraceEvent) {
        if (_.len_val == _.cap) _.grow();
        if (*p := _.ptr) {
            const idx = (_.head + _.len_val) % _.cap;
            unsafe { p[idx] = move event; }
            _.len_val += 1;
        }
    }

    fn popFront(*_): TraceEvent? {
        if (_.len_val == 0) return null;
        if (*p := _.ptr) {
            const ev = unsafe { p[_.head] };
            _.head = (_.head + 1) % _.cap;
            _.len_val -= 1;
            return move ev;
        }
        return null;
    }

    ~init() {
        if (_.cap > 0) {
            if (*p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) {
                    unsafe { p[(_.head + i) % _.cap].~init(); }
                }
                unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            }
            _.ptr = null;
            _.head = 0;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

/// Thread-safe event queue shared between the HTTP thread and JS trace consumer.
pub struct RequestTrace {
    mutex: std.Thread.Mutex = std.Thread.Mutex{},
    events: EventQueue = EventQueue.init(),
    headers_of_next_hop: OwnedHeaders? = null,
    wants_sent_chunks: bool = false,
    wants_received_chunks: bool = false,

    static fn init(wants_sent_chunks: bool, wants_received_chunks: bool): RequestTrace {
        return RequestTrace{
            wants_sent_chunks: wants_sent_chunks,
            wants_received_chunks: wants_received_chunks,
        };
    }

    fn wantsSentChunks(): bool { return _.wants_sent_chunks; }
    fn wantsReceivedChunks(): bool { return _.wants_received_chunks; }

    /// Returns `true` if this was the first queued event so the owner should be notified.
    fn push(*_, move event: TraceEvent): bool {
        _.mutex.lock();
        _.events.pushBack(move event);
        const was_empty = _.events.len() == 1;
        _.mutex.unlock();
        return was_empty;
    }

    fn pop(*_): TraceEvent? {
        _.mutex.lock();
        const ev = _.events.popFront();
        _.mutex.unlock();
        return move ev;
    }

    /// `null` sends the headers of the `Hop`.
    fn setNextHopHeaders(*_, move headers: OwnedHeaders?) {
        _.mutex.lock();
        if (*prev := _.headers_of_next_hop) { prev.~init(); }
        _.headers_of_next_hop = move headers;
        _.mutex.unlock();
    }

    fn takeNextHopHeaders(*_): OwnedHeaders? {
        _.mutex.lock();
        if (h := _.headers_of_next_hop) {
            const out = OwnedHeaders{ ptr: h.ptr, len_val: h.len_val, cap: h.cap };
            _.headers_of_next_hop = null;
            _.mutex.unlock();
            return move out;
        }
        _.mutex.unlock();
        return null;
    }

    ~init() {
        _.events.~init();
        if (*h := _.headers_of_next_hop) { h.~init(); }
        _.headers_of_next_hop = null;
    }
}

/// Per-request tracing state owned by an `HTTPClient`.
pub struct Tracing {
    trace: *RequestTrace!,
    own_len: usize = 0,
    own_disable_keepalive: bool = false,
    head: OwnedBytes = OwnedBytes.empty(),
    endpoints: Endpoints? = null,

    fn emit(*_, owner: *RequestOwnerHandle, move event: TraceEvent) {
        const should_notify = unsafe { _.trace.push(move event) };
        if (should_notify) owner.onTrace();
    }

    fn traceNoSocket(*_) { _.endpoints = null; }

    fn traceEndpoints(*_, ep: Endpoints) { _.endpoints = ep; }

    fn traceHead(*_, method: []const u8, path: []const u8, headers: []const HeaderSlice, protocol: TraceProtocol) {
        _.head.~init();
        _.head = textOfHead(method, path, headers, protocol);
    }

    fn traceReceivedChunk(*_, owner: *RequestOwnerHandle, chunk: []const u8) {
        const wants = unsafe { _.trace.wantsReceivedChunks() };
        if (wants && chunk.len > 0) {
            _.emit(owner, TraceEvent{ BodyChunkReceived: OwnedBytes.fromSlice(chunk) });
        }
    }

    fn emitRequestStage(
        *_,
        owner: *RequestOwnerHandle,
        stage: RequestStageKind,
        traced: *TracedStage,
        protocol: TraceProtocol,
        inline_body: []const u8,
    ) {
        const is_done = stage == .Done;
        if ((is_done || stage == .Body || stage == .ProxyBody) && traced.* == .Nothing) {
            traced.* = .Head;
            const head_bytes = _.head.take();
            _.emit(owner, TraceEvent{
                HeadSent: HeadSentData{
                    head: move head_bytes,
                    protocol: protocol,
                    endpoints: _.endpoints,
                },
            });
            const wants_sent = unsafe { _.trace.wantsSentChunks() };
            if (inline_body.len > 0 && wants_sent) {
                _.emit(owner, TraceEvent{ BodyChunkSent: OwnedBytes.fromSlice(inline_body) });
            }
        }
        if (is_done && traced.* == .Head) {
            traced.* = .HeadAndBody;
            _.emit(owner, TraceEvent.BodySent);
        }
    }

    ~init() { _.head.~init(); }
}

/// Without the empty line, and without what only a proxy is to read.
pub fn textOfHead(
    method: []const u8,
    path: []const u8,
    headers: []const HeaderSlice,
    protocol: TraceProtocol,
): OwnedBytes {
    const is_http1 = protocol == .Http1_1;
    let text = OwnedBytes.empty();
    if (is_http1) {
        text.extendFromSlice(method);
        text.extendFromSlice(" ");
        text.extendFromSlice(path);
        text.extendFromSlice(" HTTP/1.1\r\n");
    } else {
        text.extendFromSlice(":method: ");
        text.extendFromSlice(method);
        text.extendFromSlice("\r\n:scheme: https\r\n:path: ");
        text.extendFromSlice(path);
        text.extendFromSlice("\r\n");
    }

    for (header of headers) {
        const name = header.name;
        if (is_http1) {
            text.extendFromSlice(name);
        } else if (std.ascii.eqlIgnoreCase(name, "host")) {
            text.extendFromSlice(":authority");
        } else if (std.ascii.eqlIgnoreCase(name, "connection")
            || std.ascii.eqlIgnoreCase(name, "transfer-encoding"))
        {
            continue;
        } else {
            for (b of name) {
                text.push(std.ascii.toLower(b));
            }
        }
        text.extendFromSlice(": ");
        text.extendFromSlice(header.value);
        text.extendFromSlice("\r\n");
    }
    return move text;
}
