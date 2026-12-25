// Source: bun-v1.5.0 src/s3_signing/upload.rs | Eco: standalone
//! Which request an upload sends next, and what a reply means for it. No I/O and no JS.

const TEXT_PIECE: usize = 1 << 20;

pub struct S3Error { code: []const u8, message: []const u8 }
pub enum HttpMethod: u8 { PUT, POST, DELETE }

pub struct MultiPartUploadOptions {
    part_size: u64 = 5 * 1024 * 1024,
    queue_size: u8 = 5,
    retry: u8 = 3,
    static const MAX_QUEUE_SIZE: u8 = 255;
}

/// `Create` was answered with neither an upload id nor an error code.
pub const NO_UPLOAD_ID = S3Error{ code: "UnknownError", message: "Failed to initiate multipart upload" };

pub struct ByteVec {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ByteVec { return ByteVec{ ptr: null, len_val: 0, cap_val: 0 }; }
    static fn withCapacity(cap: usize): ByteVec {
        let out = ByteVec.init();
        if (cap > 0) out.reserveExact(cap);
        return move out;
    }
    static fn fromSlice(data: []const u8): ByteVec {
        let out = ByteVec.withCapacity(data.len);
        out.extendFromSlice(data);
        return move out;
    }

    fn len(): usize { return _.len_val; }
    fn capacity(): usize { return _.cap_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn room(): usize { return _.cap_val - _.len_val; }
    fn asSlice(): []const u8 { return if (_.len_val == 0) "" else unsafe { _.ptr.?[0.._.len_val] }; }

    fn reserveExact(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        unsafe {
            const alloc = std.heap.c_allocator;
            const buf = if (_.cap_val == 0) alloc.alloc(u8, needed) catch @panic("OOM") else alloc.realloc(_.ptr.?[0.._.cap_val], needed) catch @panic("OOM");
            _.ptr = buf.ptr; _.cap_val = buf.len;
        }
    }

    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        const doubled = _.cap_val * 2;
        _.reserveExact((if (doubled > needed) doubled else needed) - _.len_val);
    }

    fn pushByte(*_, b: u8) {
        if (_.len_val >= _.cap_val) _.reserve(1);
        unsafe { _.ptr.?[_.len_val] = b; }
        _.len_val += 1;
    }

    fn extendFromSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        if (data.len > _.room()) _.reserve(data.len);
        unsafe { @memcpy(_.ptr.?[_.len_val .. _.len_val + data.len], data); }
        _.len_val += data.len;
    }

    fn appendUsizeDecimal(*_, val: usize) {
        if (val == 0) { _.pushByte('0'); return; }
        let buf: [24]u8 = undefined;
        let v = val;
        let pos: usize = 24;
        while (v > 0) { pos -= 1; buf[pos] = @as(u8, @truncate((v % 10) + '0')); v /= 10; }
        _.extendFromSlice(buf[pos..24]);
    }

    fn take(*_): ByteVec {
        const out = ByteVec{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
        return move out;
    }

    ~init() {
        if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
    }
}

struct UploadIdInner { ref_count: usize, ptr: ([*]u8!)?, len_val: usize }

/// Safe to put in a query string as it is.
pub struct UploadId {
    inner: (*UploadIdInner!)? = null,
    static const MAX_LEN: usize = 2000;

    static fn parse(id: []const u8): UploadId? {
        if (id.len == 0 || id.len > UploadId.MAX_LEN) return null;
        for (b of id) { if (b < 0x21 || b > 0x7E || b == '&' || b == '#' || b == '?') return null; }
        unsafe {
            const alloc = std.heap.c_allocator;
            const buf = alloc.alloc(u8, id.len) catch @panic("OOM");
            @memcpy(buf, id);
            const node = alloc.create(UploadIdInner) catch @panic("OOM");
            node.* = UploadIdInner{ ref_count: 1, ptr: buf.ptr, len_val: buf.len };
            return UploadId{ inner: node };
        }
    }

    fn asSlice(): []const u8 {
        if (node := _.inner) return if (node.len_val == 0) "" else unsafe { node.ptr.?[0..node.len_val] };
        return "";
    }

    fn clone(): UploadId {
        if (node := _.inner) { unsafe { node.ref_count += 1; } return UploadId{ inner: node }; }
        return UploadId{ inner: null };
    }

    ~init() {
        if (node := _.inner) {
            unsafe {
                node.ref_count -= 1;
                if (node.ref_count == 0) {
                    if (node.len_val > 0) std.heap.c_allocator.free(node.ptr.?[0..node.len_val]);
                    std.heap.c_allocator.destroy(node);
                }
            }
            _.inner = null;
        }
    }
}

struct ByteVecList {
    ptr: ([*]ByteVec!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ByteVecList { return ByteVecList{ ptr: null, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn push(*_, move item: ByteVec) {
        if (_.len_val >= _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                const alloc = std.heap.c_allocator;
                const buf = if (_.cap_val == 0) alloc.alloc(ByteVec, new_cap) catch @panic("OOM") else alloc.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = buf.ptr; _.cap_val = buf.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = move item; }
        _.len_val += 1;
    }

    fn setAt(*_, idx: usize, move item: ByteVec) {
        if (idx >= _.len_val) return;
        unsafe { _.ptr.?[idx].~init(); _.ptr.?[idx] = move item; }
    }

    fn getSlice(idx: usize): []const u8 { return if (idx >= _.len_val) "" else unsafe { _.ptr.?[idx].asSlice() }; }

    fn popFront(*_): ByteVec? {
        if (_.len_val == 0) return null;
        let first = unsafe { _.ptr.?[0].take() };
        let i: usize = 1;
        while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i - 1] = _.ptr.?[i].take(); } }
        _.len_val -= 1;
        return move first;
    }

    fn clear(*_) {
        if (_.cap_val > 0) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i].~init(); } }
            unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]); }
            _.ptr = null; _.len_val = 0; _.cap_val = 0;
        }
    }

    ~init() { _.clear(); }
}

pub struct Part { index: u32, retries: u8, data: ByteVec, ~init() { _.data.~init(); } }
pub struct PartReq { id: UploadId, part: Part, ~init() { _.id.~init(); _.part.~init(); } }
pub struct CommitReq { id: UploadId, body: ByteVec, ~init() { _.id.~init(); _.body.~init(); } }

/// Owns its body, and comes back with its reply: a retry sends the same allocation.
pub union(enum) Request {
    Put: ByteVec, Create: void, Part: PartReq, Commit: CommitReq, Abort: UploadId,

    fn method(): HttpMethod {
        return switch (_) { .Put, .Part => .PUT, .Create, .Commit => .POST, .Abort => .DELETE };
    }

    fn body(): []const u8 {
        return switch (_) { .Put => |b| b.asSlice(), .Commit => |c| c.body.asSlice(), .Part => |p| p.part.data.asSlice(), .Create, .Abort => "" };
    }

    fn query(): ByteVec? {
        switch (_) {
            .Put => return null,
            .Create => return ByteVec.fromSlice("?uploads="),
            .Part => |p| {
                let q = ByteVec.fromSlice("?partNumber=");
                q.appendUsizeDecimal(@as(usize, p.part.index) + 1);
                q.extendFromSlice("&uploadId=");
                q.extendFromSlice(p.id.asSlice());
                q.extendFromSlice("&x-id=UploadPart");
                return move q;
            },
            .Commit => |c| { let q = ByteVec.fromSlice("?uploadId="); q.extendFromSlice(c.id.asSlice()); return move q; },
            .Abort => |id| { let q = ByteVec.fromSlice("?uploadId="); q.extendFromSlice(id.asSlice()); return move q; },
        }
    }

    ~init() {
        switch (_) { .Put => |*b| b.~init(), .Part => |*p| p.~init(), .Commit => |*c| c.~init(), .Abort => |*id| id.~init(), .Create => {} }
    }
}

pub struct FailedStep {
    err_val: S3Error,
    abort_req: Request?,
    ~init() { if (_.abort_req != null) _.abort_req.?.~init(); }
}

pub union(enum) Step {
    Nothing: void, Send: Request, Drained: usize, Succeeded: void, Failed: FailedStep,
    ~init() { switch (_) { .Send => |*r| r.~init(), .Failed => |*f| f.~init(), .Nothing, .Drained, .Succeeded => {} } }
}

fn commitBody(etags: *const ByteVecList): ByteVec {
    let xml = ByteVec.fromSlice("<?xml version=\"1.0\" encoding=\"UTF-8\"?><CompleteMultipartUpload xmlns=\"http://s3.amazonaws.com/doc/2006-03-01/\">");
    let i: usize = 0;
    while (i < etags.len()) : (i += 1) {
        xml.extendFromSlice("<Part><PartNumber>");
        xml.appendUsizeDecimal(i + 1);
        xml.extendFromSlice("</PartNumber><ETag>");
        xml.extendFromSlice(etags.getSlice(i));
        xml.extendFromSlice("</ETag></Part>");
    }
    xml.extendFromSlice("</CompleteMultipartUpload>");
    return move xml;
}

struct Tail {
    full: ByteVecList,
    full_len: usize,
    last: ByteVec,
    static const BLOCK: usize = 256 * 1024;
    static const MAX_IN_BLOCKS: usize = 64 * 1024 * 1024;

    static fn init(): Tail { return Tail{ full: ByteVecList.init(), full_len: 0, last: ByteVec.init() }; }
    fn len(): usize { return _.full_len + _.last.len(); }
    fn room(): usize { return _.last.room(); }
    fn capacity(): usize { return _.full_len + _.last.capacity(); }

    fn extend(*_, bytes: []const u8, part_size: usize) {
        let rest = bytes;
        if (rest.len > _.room() && !_.last.isEmpty()) rest = _.makeRoom(rest, part_size);
        _.last.extendFromSlice(rest);
    }

    fn makeRoom(*_, bytes: []const u8, part_size: usize): []const u8 {
        const total = _.len() + bytes.len;
        if (total > part_size / 2) { _.join(part_size); return bytes; }
        if (total > Tail.MAX_IN_BLOCKS) { const twice = 2 * _.len(); _.join(if (total > twice) total else twice); return bytes; }
        if (_.last.len() + bytes.len > Tail.BLOCK) {
            const r = _.room();
            _.last.extendFromSlice(bytes[0..r]);
            const rest = bytes[r..];
            let prev = _.last.take();
            _.last = ByteVec.withCapacity(if (rest.len > Tail.BLOCK) rest.len else Tail.BLOCK);
            _.full_len += prev.len();
            _.full.push(move prev);
            return rest;
        }
        _.last.reserve(bytes.len);
        return bytes;
    }

    fn join(*_, cap: usize) {
        if (_.full.isEmpty()) { if (cap > _.last.len()) _.last.reserveExact(cap - _.last.len()); return; }
        let merged = ByteVec.withCapacity(cap);
        let i: usize = 0;
        while (i < _.full.len()) : (i += 1) { merged.extendFromSlice(_.full.getSlice(i)); }
        merged.extendFromSlice(_.last.asSlice());
        _.full.clear(); _.full_len = 0; _.last.~init(); _.last = move merged;
    }

    fn take(*_): ByteVec { _.join(_.len()); return _.last.take(); }
    fn clear(*_) { _.full.clear(); _.full_len = 0; _.last.~init(); _.last = ByteVec.init(); }
    ~init() { _.clear(); }
}

struct Sending { id: UploadId, in_flight: usize, etags: ByteVecList, ~init() { _.id.~init(); _.etags.~init(); } }
union(enum) Phase {
    Buffering: void, Putting: void, Creating: void, Sending: Sending, Committing: void, Finished: void,
    ~init() { switch (_) { .Sending => |*s| s.~init(), else => {} } }
}

fn isAllAscii(bytes: []const u8): bool {
    for (b of bytes) { if ((b & 0x80) != 0) return false; }
    return true;
}

fn appendLatin1AsUtf8(out: *ByteVec, piece: []const u8) {
    for (b of piece) {
        if (b < 0x80) { out.pushByte(b); } else { out.pushByte(0xC0 | (b >> 6)); out.pushByte(0x80 | (b & 0x3F)); }
    }
}

fn appendUtf16AsUtf8(out: *ByteVec, piece: []const u16) {
    let i: usize = 0;
    while (i < piece.len) : (i += 1) {
        const u = piece[i];
        if (u < 0x80) {
            out.pushByte(@as(u8, @truncate(u)));
        } else if (u < 0x800) {
            out.pushByte(@as(u8, @truncate(0xC0 | (u >> 6))));
            out.pushByte(@as(u8, @truncate(0x80 | (u & 0x3F))));
        } else if (u >= 0xD800 && u <= 0xDBFF && i + 1 < piece.len && piece[i + 1] >= 0xDC00 && piece[i + 1] <= 0xDFFF) {
            const cp: u32 = 0x10000 + ((@as(u32, u - 0xD800) << 10) | @as(u32, piece[i + 1] - 0xDC00));
            out.pushByte(@as(u8, @truncate(0xF0 | (cp >> 18))));
            out.pushByte(@as(u8, @truncate(0x80 | ((cp >> 12) & 0x3F))));
            out.pushByte(@as(u8, @truncate(0x80 | ((cp >> 6) & 0x3F))));
            out.pushByte(@as(u8, @truncate(0x80 | (cp & 0x3F))));
            i += 1;
        } else {
            out.pushByte(@as(u8, @truncate(0xE0 | (u >> 12))));
            out.pushByte(@as(u8, @truncate(0x80 | ((u >> 6) & 0x3F))));
            out.pushByte(@as(u8, @truncate(0x80 | (u & 0x3F))));
        }
    }
}

pub struct Upload {
    phase: Phase, ended: bool, tail: Tail, waiting: ByteVecList,
    part_size: usize, queue_size: usize, retries: u8, accepted_val: u64,

    static fn init(options: MultiPartUploadOptions): Upload {
        const q = if (options.queue_size < MultiPartUploadOptions.MAX_QUEUE_SIZE) options.queue_size else MultiPartUploadOptions.MAX_QUEUE_SIZE;
        return Upload{
            phase: .Buffering, ended: false, tail: Tail.init(), waiting: ByteVecList.init(),
            part_size: @as(usize, @intCast(options.part_size)), queue_size: @as(usize, q), retries: options.retry, accepted_val: 0,
        };
    }

    fn fitsOnePut(): bool { return _.phase == .Buffering && _.waiting.isEmpty(); }

    fn write(*_, bytes: []const u8): bool {
        std.debug.assert(!_.ended);
        _.accepted_val += @as(u64, bytes.len);
        let rest = bytes;
        let filled: bool = false;
        while (rest.len >= _.part_size - _.tail.len()) {
            const need = _.part_size - _.tail.len();
            _.tail.extend(rest[0..need], _.part_size);
            _.waiting.push(_.tail.take());
            rest = rest[need..];
            filled = true;
        }
        _.tail.extend(rest, _.part_size);
        return filled;
    }

    fn writeLatin1(*_, text: []const u8): bool {
        if (isAllAscii(text)) return _.write(text);
        let filled: bool = false;
        let pos: usize = 0;
        while (pos < text.len) {
            const chunk_end = if (pos + TEXT_PIECE < text.len) pos + TEXT_PIECE else text.len;
            const piece = text[pos..chunk_end];
            const before = _.tail.len();
            if (2 * piece.len >= _.part_size - before || (before != 0 && 2 * piece.len > _.tail.room())) {
                let encoded = ByteVec.init();
                appendLatin1AsUtf8(&encoded, piece);
                if (_.write(encoded.asSlice())) filled = true;
            } else {
                appendLatin1AsUtf8(&_.tail.last, piece);
                _.accepted_val += @as(u64, _.tail.len() - before);
            }
            pos = chunk_end;
        }
        return filled;
    }

    fn writeUtf16(*_, text: []const u16): bool {
        let filled: bool = false;
        let rest = text;
        while (rest.len > 0) {
            let len: usize = if (rest.len >= TEXT_PIECE) TEXT_PIECE else rest.len;
            if (rest.len >= TEXT_PIECE && rest[TEXT_PIECE - 1] >= 0xD800 && rest[TEXT_PIECE - 1] <= 0xDBFF) len = TEXT_PIECE - 1;
            const piece = rest[0..len];
            rest = rest[len..];
            const before = _.tail.len();
            if (3 * piece.len >= _.part_size - before || (before != 0 && 3 * piece.len > _.tail.room())) {
                let encoded = ByteVec.init();
                appendUtf16AsUtf8(&encoded, piece);
                if (_.write(encoded.asSlice())) filled = true;
            } else {
                appendUtf16AsUtf8(&_.tail.last, piece);
                _.accepted_val += @as(u64, _.tail.len() - before);
            }
        }
        return filled;
    }

    fn end(*_) {
        _.ended = true;
        if (!_.fitsOnePut() && _.tail.len() != 0) _.waiting.push(_.tail.take());
    }

    fn nextRequest(*_): Request? {
        switch (_.phase) {
            .Buffering => {
                if (!_.waiting.isEmpty()) { _.phase = .Creating; return .Create; }
                if (_.ended) { const body = _.tail.take(); _.phase = .Putting; return Request{ Put: move body }; }
                return null;
            },
            .Sending => |*sending| {
                if (sending.in_flight >= _.queue_size) return null;
                if (data := _.waiting.popFront()) {
                    const part = Part{ index: @as(u32, @intCast(sending.etags.len())), retries: _.retries, data: move data };
                    sending.in_flight += 1;
                    sending.etags.push(ByteVec.init());
                    return Request{ Part: PartReq{ id: sending.id.clone(), part: move part } };
                }
                if (!_.ended || sending.in_flight > 0) return null;
                const body = commitBody(&sending.etags);
                const id_clone = sending.id.clone();
                _.phase.~init(); _.phase = .Committing;
                return Request{ Commit: CommitReq{ id: move id_clone, body: move body } };
            },
            else => return null,
        }
    }

    fn onSuccess(*_, move request: Request, text: []const u8): Step {
        let req = move request;
        switch (req) {
            .Create => switch (_.phase) {
                .Finished => { if (id := UploadId.parse(text)) return Step{ Send: Request{ Abort: move id } }; return .Nothing; },
                .Creating => {
                    const id = UploadId.parse(text) ?? return _.fail(NO_UPLOAD_ID);
                    _.phase = Phase{ Sending: Sending{ id: move id, in_flight: 0, etags: ByteVecList.init() } };
                    return Step{ Drained: 0 };
                },
                else => return .Nothing,
            },
            .Part => |*p| switch (_.phase) {
                .Sending => |*sending| {
                    sending.in_flight -= 1;
                    sending.etags.setAt(@as(usize, p.part.index), ByteVec.fromSlice(text));
                    return Step{ Drained: p.part.data.len() };
                },
                else => return .Nothing,
            },
            .Put => { if (_.phase == .Putting) { _.phase = .Finished; return .Succeeded; } return .Nothing; },
            .Commit => { if (_.phase == .Committing) { _.phase = .Finished; return .Succeeded; } return .Nothing; },
            .Abort => return .Nothing,
        }
    }

    fn onFailure(*_, move request: Request, err_val: S3Error, can_commit: bool): Step {
        let req = move request;
        let should_retry: bool = false;
        let commit_abort_id: UploadId? = null;
        switch (req) {
            .Abort => { if (_.retries > 0) { _.retries -= 1; should_retry = true; } },
            .Put => {
                if (_.isFinished()) return .Nothing;
                if (_.retries > 0) { _.retries -= 1; should_retry = true; }
            },
            .Create => { if (_.isFinished()) return .Nothing; },
            .Part => |*p| {
                if (_.isFinished()) return .Nothing;
                if (p.part.retries > 0) { p.part.retries -= 1; should_retry = true; }
            },
            .Commit => |*c| {
                if (_.isFinished()) return .Nothing;
                if (can_commit && _.retries > 0) { _.retries -= 1; should_retry = true; } else { commit_abort_id = c.id.clone(); }
            },
        }
        if (should_retry) return Step{ Send: move req };
        if (id := commit_abort_id) {
            _.phase.~init(); _.phase = .Finished;
            return Step{ Failed: FailedStep{ err_val: err_val, abort_req: Request{ Abort: move id } } };
        }
        return _.fail(err_val);
    }

    fn fail(*_, err_val: S3Error): Step {
        if (_.phase == .Committing || _.phase == .Finished) return .Nothing;
        _.ended = true; _.tail.clear(); _.waiting.clear();
        let abort_req: Request? = null;
        switch (_.phase) { .Sending => |*sending| { abort_req = Request{ Abort: sending.id.clone() }; }, else => {} }
        _.phase.~init(); _.phase = .Finished;
        return Step{ Failed: FailedStep{ err_val: err_val, abort_req: move abort_req } };
    }

    fn unanswered(): usize { return switch (_.phase) { .Sending => |s| _.waiting.len() + s.in_flight, else => _.waiting.len() }; }
    fn hasBackpressure(): bool { return _.unanswered() >= _.queue_size; }
    fn isIdle(): bool { return _.unanswered() == 0; }
    fn isEnded(): bool { return _.ended; }
    fn isFinished(): bool { return _.phase == .Finished; }
    fn accepted(): u64 { return _.accepted_val; }
    fn memoryCost(): usize { return _.tail.capacity() + _.waiting.len() * _.part_size; }
    ~init() { _.phase.~init(); _.tail.~init(); _.waiting.~init(); }
}
