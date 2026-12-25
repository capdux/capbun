// Source: bun-v1.5.0 src/sql/postgres/pipeline.rs | Eco: decouple
//! The requests of a session, in the order in which the server answers them, and the statements they run.

pub const MAX_PIPELINE_SIZE: usize = std.math.maxInt(u16);

pub err PipelineError { ExpectedRequest, UnexpectedMessage, OutOfMemory }

/// Generic RAII owned slice (replaces Rust `Box<[T]>`).
pub struct OwnedSlice<T> {
    ptr: [*]T!? = null,
    len: usize = 0,

    static fn empty(): OwnedSlice<T> { return OwnedSlice<T>{}; }

    static fn fromSlice(items: []const T): OwnedSlice<T>! {
        if (items.len == 0) return OwnedSlice<T>{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(T, items.len)?;
            @memcpy(mem, items);
            return OwnedSlice<T>{ ptr: mem.ptr, len: items.len };
        }
    }

    ~init() {
        if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.len]); } _.ptr = null; _.len = 0; }
    }

    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty_arr: [0]T = undefined;
        return empty_arr[0..0];
    }

    fn isEmpty(): bool { return _.len == 0; }

    fn take(*_): OwnedSlice<T> {
        const out = OwnedSlice<T>{ ptr: _.ptr, len: _.len };
        _.ptr = null;
        _.len = 0;
        return out;
    }
}

pub union(enum) Protocol {
    Simple,
    Extended: struct { describe_first: bool },
}

/// `describing`: the batch has a Describe that is not answered yet.
pub union(enum) Stage {
    Queued,
    Preparing: struct { describing: bool },
    Binding: struct { describing: bool },
    Running,
    Answered,
}

pub union(enum) Reply {
    Deliver,
    Cancelling,
    OwesCancel: struct { rejected: bool },
    FailAtReady,
    Skip,
}

/// Names a request of a Pipeline. Only `push` makes one, each greater than the last, so the queue is sorted.
pub struct Turn {
    value: u64,
    fn eql(other: Turn): bool { return _.value == other.value; }
}

pub union(enum) Step {
    Query,
    Parse: struct { close: bool, bind: bool },
    Bind,
}

pub enum ErrorKind: u8 { Canceled, StaleStatement, Other }
pub enum Cached: u8 { Keep, Forget, Close }

pub union(enum) OnError {
    Retry: struct { cancelled: bool },
    Fail: struct { keep_error: bool, cached: Cached },
}

pub union(enum) StmtState<E> {
    Unparsed: struct { stored: bool },
    Parsing: struct { stored: bool },
    Prepared,
    Failed: E,
}

/// Reference-counted statement metadata shared between host cache and pipelined entries.
pub struct Statement<E, C> {
    ref_count: u32,
    name: OwnedSlice<u8>,
    declared: OwnedSlice<u32>,
    described: OwnedSlice<u32>,
    state: StmtState<E>,
    columns: C,

    ~init() { _.name.~init(); _.declared.~init(); _.described.~init(); }
    fn isNamed(): bool { return !_.name.isEmpty(); }
    fn isUnparsed(): bool { return switch (_.state) { .Unparsed => true, else => false }; }
    fn failure(): E? { return switch (_.state) { .Failed => |e| e, else => null }; }
    fn fail(*_, err_val: E) { _.state = StmtState<E>{ Failed: err_val }; }
    fn describedSlice(): []const u32 { return _.described.slice(); }
    fn takeDescribed(*_): OwnedSlice<u32> { return _.described.take(); }

    /// Each type is the one Parse declared, or the one the server chose where Parse declared none.
    fn accepts(types: []const (u32?)): bool {
        const decl = _.declared.slice();
        if (types.len != decl.len) return false;
        const desc = _.described.slice();
        let i: usize = 0;
        while (i < types.len) : (i += 1) {
            if (oid := types[i]) {
                const declared_oid = decl[i];
                if (oid != declared_oid && (declared_oid != 0 || i >= desc.len || desc[i] != oid)) return false;
            }
        }
        return true;
    }

    /// The server's types once it has described the statement, until then the declared ones.
    fn parameterTypes(): []const u32 {
        const desc = _.described.slice();
        return if (desc.len == 0) _.declared.slice() else desc;
    }
}

/// RAII intrusive reference-counted pointer to `Statement<E, C>` (mirrors Rust `RefPtr`).
pub struct StmtPtr<E, C> {
    ptr: *Statement(E, C)!? = null,

    static fn create(id: u64?, move declared: OwnedSlice<u32>, columns: C): StmtPtr<E, C>! {
        let name = OwnedSlice<u8>.empty();
        if (v := id) {
            let tmp: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&tmp, "P{d}", .{v}) catch return error.OutOfMemory;
            name = OwnedSlice<u8>.fromSlice(s)?;
        }
        let stmt_init = Statement<E, C>{
            ref_count: 1, name: move name, declared: move declared,
            described: OwnedSlice<u32>.empty(), state: StmtState<E>{ Unparsed: .{ stored: false } }, columns: columns,
        };
        unsafe {
            const p = std.heap.c_allocator.create(@TypeOf(stmt_init))?;
            p.* = move stmt_init;
            return StmtPtr<E, C>{ ptr: p };
        }
    }

    fn retain(): StmtPtr<E, C> {
        if (p := _.ptr) { unsafe { p.ref_count += 1; } return StmtPtr<E, C>{ ptr: p }; }
        return StmtPtr<E, C>{};
    }

    ~init() {
        if (p := _.ptr) {
            unsafe {
                if (p.ref_count <= 1) { p.~init(); std.heap.c_allocator.destroy(p); } else { p.ref_count -= 1; }
            }
            _.ptr = null;
        }
    }

    fn get(): *Statement(E, C)! { return _.ptr.?; }
}

pub struct Entry<R, E, C> {
    turn: Turn,
    request: R,
    statement: StmtPtr<E, C>,
    protocol: Protocol,
    stage: Stage,
    reply: Reply,
    retried: bool,

    ~init() { _.statement.~init(); }
    fn turnId(): Turn { return _.turn; }
    fn keepsError(): bool { return switch (_.reply) { .FailAtReady => true, else => false }; }
    fn isCancelling(): bool { return switch (_.reply) { .Cancelling => true, else => false }; }
    fn isSimple(): bool { return switch (_.protocol) { .Simple => true, else => false }; }
    fn owesCancel(): bool { return switch (_.reply) { .OwesCancel => true, else => false }; }

    fn isRejected(): bool {
        return switch (_.reply) {
            .OwesCancel => |o| o.rejected,
            .FailAtReady, .Skip => true,
            .Deliver, .Cancelling => false,
        };
    }

    /// Lets go of the statement, which the host's cache evicts only when nothing holds it.
    fn intoRequest(move _): R {
        const req = _.request;
        _.statement.~init();
        return req;
    }
}

pub union(enum) OnCancel<R, E, C> {
    Unqueued: Entry<R, E, C>,
    InFlight: struct { may_run: bool },

    ~init() { switch (_) { .Unqueued => |*e| e.~init(), .InFlight => {} } }
}

pub struct NextStep<R, E, C> { entry: *const Entry(R, E, C)!, step: Step? }
pub struct ErrorOutcome<R, E, C> { entry: *const Entry(R, E, C)!, action: OnError }

/// RAII dynamic ring-buffer deque for pipeline entries (replaces Rust `VecDeque`).
struct EntryDeque<R, E, C> {
    ptr: [*]Entry(R, E, C)!? = null,
    head: usize = 0,
    len: usize = 0,
    cap: usize = 0,

    static fn init(): EntryDeque<R, E, C> { return EntryDeque<R, E, C>{}; }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) unsafe { p[(_.head + i) % _.cap].~init(); }
            unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            _.ptr = null; _.head = 0; _.len = 0; _.cap = 0;
        }
    }

    fn grow(*_)! {
        const next_cap = if (_.cap == 0) @as(usize, 8) else _.cap * 2;
        const EntryT = std.meta.Child(@TypeOf(_.ptr.?));
        unsafe {
            let mem = std.heap.c_allocator.alloc(EntryT, next_cap)?;
            if (p := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) mem[i] = p[(_.head + i) % _.cap];
                std.heap.c_allocator.free(p[0.._.cap]);
            }
            _.ptr = mem.ptr; _.head = 0; _.cap = next_cap;
        }
    }

    fn pushBack(*_, move entry: Entry<R, E, C>)! {
        if (_.len == _.cap) _.grow()?;
        if (p := _.ptr) {
            let q = p;
            const tail = (_.head + _.len) % _.cap;
            unsafe { q[tail] = move entry; }
            _.len += 1;
        }
    }

    fn popFront(*_): Entry<R, E, C>? {
        if (_.len == 0) return null;
        if (p := _.ptr) {
            const out = unsafe { p[_.head] };
            _.head = (_.head + 1) % _.cap;
            _.len -= 1;
            return out;
        }
        return null;
    }

    fn removeAt(*_, pos: usize): Entry<R, E, C>? {
        if (pos >= _.len) return null;
        if (p := _.ptr) {
            let q = p;
            const out = unsafe { q[(_.head + pos) % _.cap] };
            let i = pos;
            while (i + 1 < _.len) : (i += 1) unsafe { q[(_.head + i) % _.cap] = q[(_.head + i + 1) % _.cap]; }
            _.len -= 1;
            return out;
        }
        return null;
    }

    fn get(pos: usize): (*const Entry(R, E, C)!)? {
        if (pos >= _.len) return null;
        if (p := _.ptr) return unsafe { &p[(_.head + pos) % _.cap] };
        return null;
    }

    fn getMut(*_, pos: usize): (*Entry(R, E, C)!)? {
        if (pos >= _.len) return null;
        if (p := _.ptr) return unsafe { &p[(_.head + pos) % _.cap] };
        return null;
    }

    fn front(): (*const Entry(R, E, C)!)? { return _.get(0); }
    fn frontMut(*_): (*Entry(R, E, C)!)? { return _.getMut(0); }

    fn partitionPoint(turn: Turn): usize {
        let lo: usize = 0;
        let hi: usize = _.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (e := _.get(mid)) {
                if (unsafe { e.turn.value } < turn.value) { lo = mid + 1; } else { hi = mid; }
            } else break;
        }
        return lo;
    }
}

pub struct Pipeline<R, E, C> {
    queue: EntryDeque<R, E, C>,
    pushed: u64,
    written: usize,
    pipelining: bool,
    parsing: bool,
    cancel_in_flight: bool,
    transaction_status: u8,

    static fn init(pipelining: bool): Pipeline<R, E, C> {
        return Pipeline<R, E, C>{
            queue: EntryDeque<R, E, C>.init(), pushed: 0, written: 0,
            pipelining: pipelining, parsing: false, cancel_in_flight: false, transaction_status: 'I',
        };
    }

    ~init() { _.queue.~init(); }

    fn push(*_, request: R, move statement: StmtPtr<E, C>, protocol: Protocol): Turn! {
        switch (protocol) {
            .Simple => { unsafe { statement.get().state = StmtState<E>{ Parsing: .{ stored: false } }; } },
            .Extended => {},
        }
        const turn = Turn{ value: _.pushed };
        _.pushed += 1;
        let entry = Entry<R, E, C>{
            turn: turn, request: request, statement: move statement,
            protocol: protocol, stage: .Queued, reply: .Deliver, retried: false,
        };
        _.queue.pushBack(move entry)?;
        return turn;
    }

    fn pop(*_): Entry<R, E, C>? {
        if (_.written > 0) _.written -= 1;
        return _.queue.popFront();
    }

    fn head(): (*const Entry(R, E, C)!)! { return _.queue.front() ?? error.ExpectedRequest; }
    fn headMut(*_): (*Entry(R, E, C)!)! { return _.queue.frontMut() ?? error.ExpectedRequest; }
    fn isEmpty(): bool { return _.queue.len == 0; }
    fn isBusy(): bool { return !_.isEmpty() || _.cancel_in_flight; }
    fn hasWritten(): bool { return _.written != 0; }

    /// Also while a request that user code has seen rejected can still change it.
    fn inTransaction(): bool {
        if (_.transaction_status != 'I') return true;
        if (h := _.queue.front()) return unsafe { h.isRejected() };
        return false;
    }

    fn findPos(turn: Turn): usize? {
        const pos = _.queue.partitionPoint(turn);
        if (e := _.queue.get(pos)) { if (unsafe { e.turn.eql(turn) }) return pos; }
        return null;
    }

    fn live(*_, turn: Turn): (*const R!)? {
        const pos = _.findPos(turn) ?? return null;
        if (e := _.queue.get(pos)) { if (unsafe { !e.isRejected() }) return unsafe { &e.request }; }
        return null;
    }

    fn running(turn: Turn): (*const Entry(R, E, C)!)? {
        const h = _.queue.front() ?? return null;
        if (unsafe { !h.turn.eql(turn) }) return null;
        const is_queued = switch (unsafe { h.stage }) { .Queued => true, else => false };
        return if (is_queued) null else h;
    }

    fn unwritten(): (*const Entry(R, E, C)!)? {
        if (_.cancel_in_flight) return null;
        if (_.written > 0) {
            if (last := _.queue.get(_.written - 1)) { if (unsafe { last.owesCancel() }) return null; }
        }
        const next_entry = _.queue.get(_.written) ?? return null;
        const is_queued = switch (unsafe { next_entry.stage }) { .Queued => true, else => false };
        return if (is_queued) next_entry else null;
    }

    fn next(buffered: usize): NextStep<R, E, C>? {
        const next_entry = _.unwritten() ?? return null;
        if (unsafe { next_entry.isRejected() }) return NextStep<R, E, C>{ entry: next_entry, step: null };
        const stmt_state = unsafe { next_entry.statement.get().state };
        switch (stmt_state) { .Failed => return NextStep<R, E, C>{ entry: next_entry, step: null }, else => {} }
        const idle = _.written == 0;
        switch (unsafe { next_entry.protocol }) {
            .Simple => {
                if (!idle) return null;
                return NextStep<R, E, C>{ entry: next_entry, step: .Query };
            },
            .Extended => |ext| {
                switch (stmt_state) {
                    .Parsing => return null,
                    .Prepared => {
                        if (!idle && !_.hasRoom(buffered)) return null;
                        return NextStep<R, E, C>{ entry: next_entry, step: .Bind };
                    },
                    .Unparsed => |u| {
                        if (!idle) return null;
                        return NextStep<R, E, C>{ entry: next_entry, step: Step{ Parse: .{ close: u.stored, bind: !ext.describe_first } } };
                    },
                    .Failed => return NextStep<R, E, C>{ entry: next_entry, step: null },
                }
            },
        }
    }

    fn hasRoom(buffered: usize): bool {
        if (!_.pipelining || _.parsing || buffered >= MAX_PIPELINE_SIZE) return false;
        if (h := _.queue.front()) { if (unsafe { h.isSimple() }) return false; }
        return true;
    }

    fn wrote(*_, turn: Turn, step: Step): bool {
        const unwr = _.unwritten() ?? return false;
        if (unsafe { !unwr.turn.eql(turn) }) return false;
        const entry = _.queue.getMut(_.written) ?? return false;
        switch (step) {
            .Parse => |p| {
                unsafe { entry.statement.get().state = StmtState<E>{ Parsing: .{ stored: p.close } }; }
                _.parsing = true;
                if (p.bind) {
                    unsafe { entry.stage = Stage{ Binding: .{ describing: true } }; }
                    _.written += 1;
                } else {
                    unsafe { entry.stage = Stage{ Preparing: .{ describing: true } }; }
                }
            },
            .Query => { unsafe { entry.stage = .Running; } _.written += 1; },
            .Bind => { unsafe { entry.stage = Stage{ Binding: .{ describing: false } }; } _.written += 1; },
        }
        return true;
    }

    fn unqueue(*_, turn: Turn): Entry<R, E, C>? {
        const pos = _.findPos(turn) ?? return null;
        if (pos < _.written) return null;
        return _.queue.removeAt(pos);
    }

    fn reject(*_, turn: Turn): (*const R!)? {
        const pos = _.findPos(turn) ?? return null;
        const entry = _.queue.getMut(pos) ?? return null;
        switch (unsafe { entry.reply }) {
            .Deliver, .Cancelling => { unsafe { entry.reply = .Skip; } },
            .OwesCancel => |o| {
                if (o.rejected) return null;
                unsafe { entry.reply = Reply{ OwesCancel: .{ rejected: true } }; }
            },
            .FailAtReady, .Skip => return null,
        }
        return unsafe { &entry.request };
    }

    fn executed(): ((*const Entry(R, E, C)!)?)! {
        const h = _.head()?;
        if (_.written == 0) return error.UnexpectedMessage;
        return if (unsafe { h.isRejected() }) null else h;
    }

    fn onResult(*_): (*const Entry(R, E, C)!)! {
        const h = _.headMut()?;
        unsafe { h.stage = .Answered; }
        return h;
    }

    fn onParseComplete(*_)! {
        const stmt = unsafe { _.head()?.statement.get() };
        switch (unsafe { stmt.state }) {
            .Parsing => {
                if (unsafe { stmt.declared.len > 0 }) {
                    unsafe { stmt.state = StmtState<E>{ Parsing: .{ stored: true } }; }
                } else {
                    unsafe { stmt.state = .Prepared; }
                    _.parsing = false;
                }
            },
            else => {},
        }
    }

    fn onParameterDescription(*_, move types: OwnedSlice<u32>)! {
        const stmt = unsafe { _.head()?.statement.get() };
        unsafe { stmt.described.~init(); stmt.described = move types; }
        switch (unsafe { stmt.state }) {
            .Parsing => { unsafe { stmt.state = .Prepared; } _.parsing = false; },
            else => {},
        }
    }

    fn onRowDescription(*_)! {
        const h = _.headMut()?;
        switch (unsafe { h.stage }) {
            .Preparing => { unsafe { h.stage = Stage{ Preparing: .{ describing: false } }; } },
            .Binding => { unsafe { h.stage = Stage{ Binding: .{ describing: false } }; } },
            else => {},
        }
    }

    /// And NoData.
    fn onBindComplete(*_)! {
        const h = _.headMut()?;
        switch (unsafe { h.stage }) {
            .Preparing => { unsafe { h.stage = Stage{ Preparing: .{ describing: false } }; } },
            .Binding => { unsafe { h.stage = .Running; } },
            else => {},
        }
    }

    /// The request that it ends.
    fn onReadyForQuery(*_, transaction_status: u8): Entry<R, E, C>? {
        _.transaction_status = transaction_status;
        _.parsing = false;
        const h = _.queue.frontMut() ?? return null;
        if (unsafe { h.isRejected() }) return _.pop();
        switch (unsafe { h.stage }) {
            .Answered => return _.pop(),
            .Preparing => { unsafe { h.stage = .Queued; } return null; },
            .Queued, .Binding, .Running => return null,
        }
    }

    /// Handles a server ErrorResponse for the head request.
    fn onError(*_, kind: ErrorKind, err_val: E, move replacement: StmtPtr<E, C>?): ErrorOutcome<R, E, C>? {
        const h = _.queue.frontMut() ?? return null;
        const stmt = unsafe { h.statement.get() };
        const st_state = unsafe { stmt.state };
        const h_stage = unsafe { h.stage };
        let cached: Cached = .Keep;
        let is_lost = false;
        let lost_stored = false;
        switch (st_state) {
            .Parsing => |p| { is_lost = true; lost_stored = p.stored; },
            .Prepared => {
                const is_binding = switch (h_stage) { .Binding => true, else => false };
                if (is_binding && kind == .StaleStatement && unsafe { stmt.isNamed() }) {
                    if (_.written == 1 && _.transaction_status == 'I' && unsafe { !h.retried }) {
                        if (repl := move replacement) {
                            unsafe {
                                h.statement.~init();
                                h.statement = move repl;
                                h.stage = Stage{ Preparing: .{ describing: false } };
                                h.retried = true;
                            }
                            _.written = 0;
                            return ErrorOutcome<R, E, C>{ entry: h, action: OnError{ Retry: .{ cancelled: unsafe { h.isCancelling() } } } };
                        }
                    }
                    cached = .Close;
                } else {
                    const is_desc = switch (h_stage) { .Preparing => |p| p.describing, .Binding => |b| b.describing, else => false };
                    if (is_desc) { is_lost = true; lost_stored = true; }
                }
            },
            else => {},
        }
        if (is_lost) {
            if (kind == .Canceled) {
                unsafe { stmt.state = StmtState<E>{ Unparsed: .{ stored: lost_stored } }; }
                cached = .Keep;
            } else {
                unsafe { stmt.fail(err_val); }
                cached = if (unsafe { !stmt.isNamed() }) .Keep else if (!lost_stored) .Forget else .Close;
            }
        }
        const keep_error = unsafe { !h.isRejected() };
        if (keep_error) unsafe { h.reply = .FailAtReady; }
        return ErrorOutcome<R, E, C>{ entry: h, action: OnError{ Fail: .{ keep_error: keep_error, cached: cached } } };
    }

    fn cancel(*_, turn: Turn): OnCancel<R, E, C>? {
        const pos = _.findPos(turn) ?? return null;
        const entry = _.queue.getMut(pos) ?? return null;
        let rejected = false;
        switch (unsafe { entry.reply }) {
            .Deliver, .Cancelling => rejected = false,
            .OwesCancel => |o| rejected = o.rejected,
            .FailAtReady => return null,
            .Skip => rejected = true,
        }
        const is_queued = switch (unsafe { entry.stage }) { .Queued => true, else => false };
        if (is_queued) {
            if (removed := _.queue.removeAt(pos)) return OnCancel<R, E, C>{ Unqueued: move removed };
            return null;
        }
        unsafe { entry.reply = Reply{ OwesCancel: .{ rejected: rejected } }; }
        return OnCancel<R, E, C>{ InFlight: .{ may_run: pos < _.written } };
    }

    @inline fn toStop(): Turn? {
        const h = _.queue.front() ?? return null;
        if (unsafe { !h.owesCancel() } || _.cancel_in_flight) return null;
        const limit = @min(_.written, _.queue.len);
        let i: usize = 0;
        while (i < limit) : (i += 1) {
            if (e := _.queue.get(i)) { if (unsafe { !e.owesCancel() }) return null; }
        }
        return unsafe { h.turn };
    }

    fn onCancelDialed(*_) {
        _.cancel_in_flight = true;
        if (h := _.queue.frontMut()) unsafe { h.reply = if (h.isRejected()) .Skip else .Cancelling; }
    }

    fn onCancelEnded(*_) { _.cancel_in_flight = false; }
}
