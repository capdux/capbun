// Source: bun-v1.5.0 src/valkey/client.rs | Eco: decouple
//! The client without its socket, timers and script: every method returns what is left to do.

import std from "std";
import * as command from "./command.cp";
import * as listeners_mod from "./listeners.cp";
import * as proto from "./valkey_protocol.cp";

const Reply = command.Reply;
const Ack = command.Ack;
const ByteBuf = command.ByteBuf;
const Listeners = listeners_mod.Listeners;
const Name = listeners_mod.Name;
const Ticket = listeners_mod.Ticket;
const Undo = listeners_mod.Undo;
const OwnedList = listeners_mod.OwnedList;
const RESPValue = proto.RESPValue;
const RESPType = proto.RESPType;
const Push = proto.Push;
const RedisError = proto.RedisError;
const ValkeyReader = proto.ValkeyReader;

const FIRST_DELAY_MS: u32 = 50;
const MAX_DELAY_MS: u32 = 2000;
const MAX_SCAN_DEPTH: usize = 128;

/// RAII growable byte buffer with a read cursor (mirrors `OffsetByteList`).
pub struct OffsetByteBuf {
    buf: ByteBuf = ByteBuf.init(), offset: usize = 0,
    static fn init(): OffsetByteBuf { return OffsetByteBuf{ buf: ByteBuf.init(), offset: 0 }; }
    fn len(): usize { return if (_.buf.len() > _.offset) _.buf.len() - _.offset else 0; }
    fn isEmpty(): bool { return _.len() == 0; }
    fn capacity(): usize { return _.buf.capacity(); }
    fn remaining(): []const u8 { const s = _.buf.asSlice(); return if (_.offset >= s.len) "" else s[_.offset..]; }
    fn reserve(*_, additional: usize) { _.buf.reserve(additional); }
    fn extendFromSlice(*_, bytes: []const u8) { _.buf.extendFromSlice(bytes); }
    fn consume(*_, amount: usize) {
        const next_off = _.offset + amount;
        if (next_off >= _.buf.len()) { _.buf.clear(); _.offset = 0; } else { _.offset = next_off; }
    }
    fn clearAndFree(*_) { _.buf.clearAndFree(); _.offset = 0; }
    ~init() { _.clearAndFree(); }
}

pub enum ScanResult: u8 { Complete, NeedMoreData }

/// Incrementally locates the end of the next complete RESP reply without materializing values.
pub struct ReplyScanner {
    pos: usize = 0, stack: OwnedList(u64) = OwnedList(u64).init(), crlf_skip: usize = 0,
    static fn default(): ReplyScanner { return ReplyScanner{ pos: 0, stack: OwnedList(u64).init(), crlf_skip: 0 }; }
    fn reset(*_) { _.pos = 0; _.stack.clear(); _.crlf_skip = 0; }
    fn scan(*_, buffer: []const u8): ScanResult ! RedisError {
        while (true) {
            let reader = ValkeyReader.init(buffer);
            reader.pos = _.pos;
            const children = scanOne(&reader, _.stack.len(), _.crlf_skip) catch |e| {
                if (e == error.InvalidResponse) {
                    _.crlf_skip = if (reader.pos == _.pos + 1 && buffer.len > reader.pos) buffer.len - reader.pos - 1 else 0;
                    return .NeedMoreData;
                }
                return e;
            };
            _.crlf_skip = 0; _.pos = reader.pos;
            if (child_count := children) { if (child_count > 0) { _.stack.push(child_count); continue; } }
            while (!_.stack.isEmpty()) {
                let top = _.stack.asMutSlice();
                const idx = top.len - 1;
                top[idx] -= 1;
                if (top[idx] > 0) break;
                * = _.stack.pop();
            }
            if (_.stack.isEmpty()) return .Complete;
        }
    }
    ~init() { _.stack.clearAndFree(); }
}

fn scanUntilCRLF(reader: *ValkeyReader, skip: usize): RedisError!void {
    const start = reader.pos + @min(skip, reader.buffer.len - reader.pos);
    const slice = reader.buffer[start..];
    let i: usize = 0;
    while (i + 1 < slice.len) : (i += 1) {
        if (slice[i] == '\r' && slice[i + 1] == '\n') {
            reader.pos = start + i + 2;
            return;
        }
    }
    return error.InvalidResponse;
}

fn scanOne(reader: *ValkeyReader, depth: usize, crlf_skip: usize): u64? ! RedisError {
    const ty = RESPType.fromByte(reader.readByte()?) ?? return error.InvalidResponseType;
    return switch (ty) {
        .SimpleString, .Error, .Integer, .Double, .Boolean, .Null, .BigNumber => { scanUntilCRLF(reader, crlf_skip)?; return null; },
        .BulkString, .VerbatimString => {
            const len = reader.readInteger()?;
            if (len < 0) return null;
            const ulen: usize = @intCast(len);
            if (reader.pos + ulen + 2 > reader.buffer.len) return error.InvalidResponse;
            if (reader.buffer[reader.pos + ulen] != '\r' || reader.buffer[reader.pos + ulen + 1] != '\n') return error.InvalidBulkString;
            reader.pos += ulen + 2;
            return null;
        },
        .Array, .Set, .Push => {
            if (depth >= MAX_SCAN_DEPTH) return error.NestingDepthExceeded;
            const len = reader.readInteger()?;
            return if (len <= 0) null else @intCast(len);
        },
        .Map, .Attribute => {
            if (depth >= MAX_SCAN_DEPTH) return error.NestingDepthExceeded;
            const len = reader.readInteger()?;
            if (len < 0) return null;
            return @as(u64, @intCast(len)) * 2 + (if (ty == .Attribute) @as(u64, 1) else 0);
        },
    };
}

/// Generic RAII ring-buffer deque with deterministic `~init()` (mirrors Rust `VecDeque<T>`).
pub fn RingDeque(comptime T: type): type {
    return struct {
        ptr: ([*]T!)? = null, head: usize = 0, len_val: usize = 0, cap_val: usize = 0,
        static fn init(): @This() { return @This(){ ptr: null, head: 0, len_val: 0, cap_val: 0 }; }
        static fn fromList(move list: OwnedList(T)): @This() {
            let dq = @This().init();
            for (item of list.asSlice()) dq.pushBack(item);
            return move dq;
        }
        fn len(): usize { return _.len_val; }
        fn isEmpty(): bool { return _.len_val == 0; }
        fn capacity(): usize { return _.cap_val; }
        fn physIdx(logical: usize): usize { return (_.head + logical) % _.cap_val; }
        fn at(logical: usize): T { const p = _.ptr.?; return unsafe { p[_.physIdx(logical)] }; }
        fn front(): (*const T!)? { if (_.len_val == 0) return null; if (p := _.ptr) return unsafe { &p[_.head] }; return null; }
        fn ensureCap(*_, min_cap: usize) {
            if (min_cap <= _.cap_val) return;
            const next_cap = @max(min_cap, if (_.cap_val == 0) @as(usize, 4) else _.cap_val * 2);
            let new_mem = unsafe { std.heap.c_allocator.alloc(T, next_cap) } catch @panic("OOM");
            if (p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) new_mem[i] = unsafe { p[_.physIdx(i)] };
                if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = new_mem.ptr; _.head = 0; _.cap_val = next_cap;
        }
        fn pushBack(*_, move item: T) {
            _.ensureCap(_.len_val + 1);
            if (p := _.ptr) { let mp = p; unsafe { mp[_.physIdx(_.len_val)] = move item; } _.len_val += 1; }
        }
        fn pushFront(*_, move item: T) {
            _.ensureCap(_.len_val + 1);
            _.head = if (_.head == 0) _.cap_val - 1 else _.head - 1;
            if (p := _.ptr) { let mp = p; unsafe { mp[_.head] = move item; } _.len_val += 1; }
        }
        fn popFront(*_): T? {
            if (_.len_val == 0) return null;
            const p = _.ptr.?;
            const item = unsafe { p[_.head] };
            _.head = (_.head + 1) % _.cap_val; _.len_val -= 1;
            return move item;
        }
        fn clear(*_) { _.head = 0; _.len_val = 0; }
        ~init() {
            if (p := _.ptr) {
                if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
                _.ptr = null; _.head = 0; _.len_val = 0; _.cap_val = 0;
            }
        }
    };
}

/// Connection configuration owned by `Client`.
pub struct Config {
    username: Name = Name.init(),
    password: Name = Name.init(),
    database: u32 = 0,
    idle_timeout_ms: u32 = 0,
    connection_timeout_ms: u32 = 10000,
    max_retries: u32 = 20,
    enable_auto_reconnect: bool = true,
    enable_offline_queue: bool = true,
    enable_auto_pipelining: bool = true,

    static fn default(): Config { return Config{}; }
    fn clone(): Config {
        return Config{
            username: _.username.clone(), password: _.password.clone(), database: _.database,
            idle_timeout_ms: _.idle_timeout_ms, connection_timeout_ms: _.connection_timeout_ms,
            max_retries: _.max_retries, enable_auto_reconnect: _.enable_auto_reconnect,
            enable_offline_queue: _.enable_offline_queue, enable_auto_pipelining: _.enable_auto_pipelining,
        };
    }
    ~init() { _.username.clearAndFree(); _.password.clearAndFree(); }
}

/// Since the server last took a connection.
pub type Retries = u32;

pub union(enum) Goal {
    Connect: Retries, Reconnect: u32, Outlast: u32,
    static const FIRST: Goal = Goal{ Connect: 0 };
    fn retries(): Retries { return switch (_) { .Connect r => r, .Reconnect r => r, .Outlast r => r }; }
}

pub union(enum) By {
    Flag: void, Script: Goal,
    fn claimed(): Goal { return switch (_) { .Flag => Goal.FIRST, .Script goal => goal }; }
}

pub union(enum) End { Policy: By, Requested: Retries, Final: void, Failed: void, FailedUnclaimed: void }

pub union(enum) Expect {
    Reply: Reply, Database: u32, Multi: void, Exec: Reply,
    fn reply(): Reply { return switch (_) { .Reply r => r, .Exec r => r, .Database, .Multi => .Value }; }
    fn mattersAtExec(): bool { return switch (_) { .Database => true, else => _.reply().keepsBytes() }; }
    static fn select(database: []const u8, rep: Reply): Expect {
        const parsed = std.fmt.parseInt(u32, database, 10) catch return Expect{ Reply: rep };
        return Expect{ Database: parsed };
    }
}

pub union(enum) Step { Dial: void, Hello: void, Select: RESPValue }
pub struct NamedTail { kind: Ack, names: RingDeque(Name) }
pub struct CountingDownTail { kind: Ack, count: i64 }

/// The acknowledgements that the request answered last may still draw.
pub union(enum) Tail {
    None: void,
    Named: NamedTail,
    /// It had no arguments: each carries a count one below the last.
    CountingDown: CountingDownTail,

    static fn after(kind: Ack, move names: OwnedList(Name), ack: []const RESPValue): Tail {
        let dq = RingDeque(Name).fromList(move names);
        if (first := dq.popFront()) {
            let dropped = first;
            dropped.clearAndFree();
            return Tail{ Named: NamedTail{ kind: kind, names: move dq } };
        }
        if (ack.len == 2) {
            const has_chan = switch (ack[0]) {
                .BulkString bs => bs != null,
                else => false,
            };
            if (has_chan) {
                switch (ack[1]) {
                    .Integer count => return Tail{ CountingDown: CountingDownTail{ kind: kind, count: count } },
                    else => {},
                }
            }
        }
        return .None;
    }

    fn take(*_, kind: Ack, ack: []const RESPValue): bool {
        if (ack.len == 0) return false;
        switch (_.*) {
            .None => return false,
            .Named named => {
                if (named.kind != kind) return false;
                const bulk_name = switch (ack[0]) {
                    .BulkString maybe_b => maybe_b ?? return false,
                    else => return false,
                };
                let found_at: usize? = null;
                let i: usize = 0;
                while (i < named.names.len()) : (i += 1) {
                    if (std.mem.eql(u8, named.names.at(i).asSlice(), bulk_name)) {
                        found_at = i;
                        break;
                    }
                }
                const at_idx = found_at ?? return false;
                let updated = named.names;
                let j: usize = 0;
                while (j <= at_idx) : (j += 1) {
                    if (popped := updated.popFront()) {
                        let d = popped;
                        d.clearAndFree();
                    }
                }
                _.* = Tail{ Named: NamedTail{ kind: named.kind, names: move updated } };
                return true;
            },
            .CountingDown cd => {
                if (cd.kind != kind || ack.len != 2) return false;
                const has_chan = switch (ack[0]) {
                    .BulkString bs => bs != null,
                    else => false,
                };
                if (!has_chan) return false;
                const count = switch (ack[1]) {
                    .Integer c => c,
                    else => return false,
                };
                if (count < std.math.maxInt(i64) && count + 1 == cd.count) {
                    _.* = Tail{ CountingDown: CountingDownTail{ kind: cd.kind, count: count } };
                    return true;
                }
                return false;
            },
        }
    }
}

pub struct OpeningState { step: Step, by: By }
pub struct RestoringState { channel: Name, rest: RingDeque(Name), retries: Retries }

pub union(enum) State {
    Idle: void, Opening: OpeningState, Spare: void, Restoring: RestoringState,
    Ready: Tail, Queuing: OwnedList(Expect), Ending: End, Backoff: Goal, Closed: void,
}

pub enum Mode: u8 { Fresh, Plain, Subscriber }
pub struct Attempt { _token: u8 = 0 }
pub enum Sent: u8 { Buffered, Batched, Queued }
pub enum Awaited: u8 { No, ByWorkOrBytes, ByWorkOrHandlers, Yes }
pub union(enum) Close { Nothing: void, Socket: void, Retry: Attempt }
pub enum Reason: u8 { Requested, Final, RetriesUsedUp }
pub union(enum) Input { Borrowed: []const u8, Buffered: void }
pub struct ExecutedEntry { value: RESPValue, reply: Reply }

pub fn Request(comptime P: type): type {
    return struct { promise: P, kind: Ack, names: OwnedList(Name), ticket: Ticket? };
}

pub fn InFlight(comptime P: type): type {
    return union(enum) {
        Plain: struct { expect: Expect, promise: P },
        Ack: Request(P),
        fn intoPromise(move _): P { return switch (_) { .Plain p => p.promise, .Ack req => req.promise }; }
    };
}

pub fn Queued(comptime P: type): type {
    return struct { bytes: Name, can_pipeline: bool, request: InFlight(P) };
}

pub fn Acked(comptime P: type): type {
    return union(enum) { Nobody: void, Channel: P, Raw: struct { promise: P, value: RESPValue } };
}

pub fn Event(comptime P: type): type {
    return union(enum) {
        Ignored: void,
        Connected: RESPValue,
        Resolved: struct { promise: P, value: RESPValue, reply: Reply },
        Executed: struct { promise: P, results: OwnedList(ExecutedEntry) },
        Rejected: struct { promise: P, message: Name, undo: OwnedList(Undo) },
        Message: []RESPValue,
        PatternMessage: void,
        Subscribed: Acked(P),
        Unsubscribed: Acked(P),
        Broken: struct { message: Name, err_code: RedisError },
        Busy: Name,
        NotRestored: struct { channel: Name, message: Name },
    };
}

pub fn Handshake(comptime P: type): type {
    return union(enum) { Select: RESPValue, Complete: RESPValue, Refused: struct { step: Step, event: Event(P) } };
}

pub fn Lost(comptime P: type): type {
    return union(enum) {
        ForGood: struct { reason: Reason, pending: OwnedList(P), undo: OwnedList(Undo) },
        Retry: struct { delay_ms: u32, in_flight: OwnedList(P), undo: OwnedList(Undo) },
    };
}

fn brokenEvent(comptime P: type, message: []const u8, err_code: RedisError): Event(P) {
    return Event(P){ Broken: .{ .message = Name.fromSlice(message), .err_code = err_code } };
}

fn refusedEvent(comptime P: type, message: []const u8, err_code: RedisError): Event(P) {
    const passing: [5][]const u8 = [ "LOADING ", "BUSY ", "MASTERDOWN ", "TRYAGAIN ", "ERR max number of clients" ];
    for (prefix of passing) { if (std.mem.startsWith(u8, message, prefix)) return Event(P){ Busy: Name.fromSlice(message) }; }
    return brokenEvent(P, message, err_code);
}

fn restoringState(move channels: RingDeque(Name), retries: Retries): State {
    let dq = move channels;
    if (next_chan := dq.popFront()) return State{ Restoring: RestoringState{ channel: move next_chan, rest: move dq, retries: retries } };
    return State{ Ready: .None };
}

/// `P` stands for whoever waits for a command; the client only hands it back.
pub fn Client(comptime P: type): type {
    const Ev = Event(P);
    const Hs = Handshake(P);
    const IF = InFlight(P);
    const Q = Queued(P);
    const Req = Request(P);
    const Ak = Acked(P);
    const Ls = Lost(P);

    return struct {
        cfg: Config,
        /// For the next handshake: the config's, until the server confirms another.
        database: u32,
        state: State,
        mode: Mode,
        listeners: Listeners,
        out_buf: OffsetByteBuf,
        in_buf: OffsetByteBuf,
        /// Resumes over `in_buf`.
        scanner: ReplyScanner,
        in_flight: RingDeque(IF),
        queue: RingDeque(Q),
        allocator: std.mem.Allocator,

        static fn init(move cfg: Config): @This() {
            const db = cfg.database;
            return @This(){
                cfg: move cfg,
                database: db,
                state: .Idle,
                mode: .Fresh,
                listeners: Listeners.default(),
                out_buf: OffsetByteBuf.init(),
                in_buf: OffsetByteBuf.init(),
                scanner: ReplyScanner.default(),
                in_flight: RingDeque(IF).init(),
                queue: RingDeque(Q).init(),
                allocator: std.heap.c_allocator,
            };
        }

        fn config(): *const Config! {
            return &_.cfg;
        }

        fn isDialing(): bool {
            return switch (_.state) {
                .Opening op => switch (op.step) { .Dial => true, else => false },
                else => false,
            };
        }

        fn isConnected(): bool {
            return switch (_.state) {
                .Restoring, .Ready, .Queuing, .Spare => true,
                .Idle, .Opening, .Ending, .Backoff, .Closed => false,
            };
        }

        fn isEnding(): bool {
            return switch (_.state) { .Ending => true, else => false };
        }

        fn awaited(): Awaited {
            return switch (_.state) {
                .Idle, .Spare, .Closed => .No,
                .Opening op => switch (op.by) {
                    .Flag => .No,
                    .Script goal => switch (goal) {
                        .Connect, .Reconnect => .Yes,
                        .Outlast => .ByWorkOrHandlers,
                    },
                },
                .Ending end_state => switch (end_state) {
                    .Policy by => switch (by) {
                        .Flag => .No,
                        .Script goal => switch (goal) {
                            .Connect, .Reconnect => .Yes,
                            .Outlast => .ByWorkOrHandlers,
                        },
                    },
                    .FailedUnclaimed => .No,
                    .Requested, .Final, .Failed => .Yes,
                },
                .Restoring, .Ready, .Queuing => .ByWorkOrBytes,
                .Backoff goal => switch (goal) {
                    .Connect, .Reconnect => .Yes,
                    .Outlast => .ByWorkOrHandlers,
                },
            };
        }

        fn hasFailed(): bool {
            return switch (_.state) {
                .Ending end_state => switch (end_state) {
                    .Failed, .FailedUnclaimed => true,
                    else => false,
                },
                .Closed => true,
                else => false,
            };
        }

        fn isSubscriber(): bool { return _.mode == .Subscriber; }
        fn mayUnsubscribe(): bool { return _.mode != .Fresh; }

        fn leaveSubscriberModeWithoutListeners(*_) {
            if (_.isSubscriber() && _.listeners.isEmpty()) _.mode = .Plain;
        }

        /// Script dropped the listeners of `channel` but for those at the indices that `keep` names.
        fn retainListeners(*_, channel: []const u8, ctx: auto, keep: auto) {
            _.listeners.retain(channel, ctx, keep);
            _.droppedListeners();
        }

        fn clearListeners(*_) {
            _.listeners.clear();
            _.droppedListeners();
        }

        /// No acknowledgement follows an UNSUBSCRIBE that cannot be sent.
        fn droppedListeners(*_) {
            if (_.rejection() != null) _.leaveSubscriberModeWithoutListeners();
        }

        fn hasCommands(): bool {
            return !_.nothingIsInFlight() || !_.queue.isEmpty();
        }

        fn bufferedAmount(): usize {
            return _.out_buf.len() + _.in_buf.len();
        }

        fn memoryCost(): usize {
            let q_bytes: usize = 0;
            let i: usize = 0;
            while (i < _.queue.len()) : (i += 1) {
                q_bytes += _.queue.at(i).bytes.len();
            }
            return _.out_buf.capacity()
                + _.in_buf.capacity()
                + _.in_flight.len() * @sizeOf(IF)
                + _.queue.len() * @sizeOf(Q)
                + q_bytes;
        }

        /// What bounds the current state; 0 for nothing.
        fn timeoutMs(): u32 {
            if (_.isConnected()) return _.cfg.idle_timeout_ms;
            if (_.hasFailed()) return 0;
            return _.cfg.connection_timeout_ms;
        }

        /// An explicit `connect()`, ahead of `claimAndDial` and `redial`.
        fn connect(*_) {
            switch (_.state) {
                .Backoff, .Closed => { _.state = State{ Backoff: Goal.FIRST }; },
                .Ending end_state => switch (end_state) {
                    .Failed, .FailedUnclaimed => { _.state = State{ Ending: .Final }; },
                    .Requested retries => {
                        _.state = State{ Ending: End{ Policy: By{ Script: Goal{ Connect: retries } } } };
                    },
                    .Policy by => {
                        _.state = State{ Ending: End{ Policy: By{ Script: Goal{ Connect: by.claimed().retries() } } } };
                    },
                    .Final => {},
                },
                .Opening op => {
                    _.state = State{ Opening: OpeningState{
                        step: op.step,
                        by: By{ Script: Goal{ Connect: op.by.claimed().retries() } },
                    } };
                },
                .Spare => _.claim(),
                .Idle, .Restoring, .Ready, .Queuing => {},
            }
        }

        fn close(*_): Close {
            switch (_.state) {
                .Idle, .Closed => return .Nothing,
                .Ending end_state => switch (end_state) {
                    .Requested, .Final, .Failed => return .Nothing,
                    .FailedUnclaimed => {
                        _.state = State{ Ending: .Failed };
                        return .Nothing;
                    },
                    .Policy by => {
                        _.state = State{ Ending: End{ Requested: by.claimed().retries() } };
                        return .Nothing;
                    },
                },
                .Opening op => {
                    _.state = State{ Ending: End{ Requested: op.by.claimed().retries() } };
                    return .Socket;
                },
                .Restoring rs => {
                    _.state = State{ Ending: End{ Requested: rs.retries } };
                    return .Socket;
                },
                .Ready, .Queuing, .Spare => {
                    _.state = State{ Ending: End{ Requested: 0 } };
                    return .Socket;
                },
                .Backoff goal => {
                    _.state = State{ Ending: End{ Requested: goal.retries() } };
                    return Close{ Retry: Attempt{} };
                },
            }
        }

        /// Script touched the client.
        fn claim(*_) {
            switch (_.state) {
                .Opening op => {
                    _.state = State{ Opening: OpeningState{
                        step: op.step,
                        by: By{ Script: op.by.claimed() },
                    } };
                },
                .Ending end_state => switch (end_state) {
                    .Policy by => {
                        _.state = State{ Ending: End{ Policy: By{ Script: by.claimed() } } };
                    },
                    .FailedUnclaimed => { _.state = State{ Ending: .Failed }; },
                    .Requested, .Final, .Failed => {},
                },
                .Spare => { _.state = State{ Ready: .None }; },
                .Idle, .Restoring, .Ready, .Queuing, .Backoff, .Closed => {},
            }
        }

        /// Ahead of every command.
        fn claimAndDial(*_): Attempt? {
            _.claim();
            return _.leaveIdle(By{ Script: Goal.FIRST });
        }

        /// A dial that script did not ask for. If it is lost unclaimed, the first command dials again.
        fn preconnect(*_): Attempt? {
            return _.leaveIdle(.Flag);
        }

        fn leaveIdle(*_, by: By): Attempt? {
            return switch (_.state) {
                .Idle => _.dial(by),
                else => null,
            };
        }

        fn redial(*_): Attempt? {
            return switch (_.state) {
                .Backoff goal => _.dial(By{ Script: goal }),
                else => null,
            };
        }

        fn dial(*_, by: By): Attempt {
            _.state = State{ Opening: OpeningState{ step: .Dial, by: by } };
            return Attempt{};
        }

        /// The dial gave no socket.
        fn dialFailed(*_) {
            switch (_.state) {
                .Opening op => switch (op.step) {
                    .Dial => { _.state = State{ Ending: End{ Policy: op.by } }; },
                    else => {},
                },
                else => {},
            }
        }

        /// The transport is up. A TLS renegotiation says so again.
        fn start(*_) {
            const by = switch (_.state) {
                .Opening op => switch (op.step) {
                    .Dial => op.by,
                    else => { return; },
                },
                else => { return; },
            };
            _.state = State{ Opening: OpeningState{ step: .Hello, by: by } };
            const username = _.cfg.username.asSlice();
            const password = _.cfg.password.asSlice();
            const user: []const u8 = if (username.len == 0) "default" else username;
            const hello: [4][]const u8 = [ "3", "AUTH", user, password ];
            const anonymous = username.len == 0 && password.len == 0;
            const arg_count: usize = if (anonymous) 1 else 4;
            command.encode("HELLO", hello[0..arg_count], &_.out_buf.buf);
            _.writeSelect();
        }

        fn writeSelect(*_) {
            if (_.database > 0) {
                let digits_buf: [16]u8 = undefined;
                const db_str = std.fmt.bufPrint(&digits_buf, "{d}", .{ _.database }) catch unreachable;
                const args: [1][]const u8 = [ db_str ];
                command.encode("SELECT", args[0..1], &_.out_buf.buf);
            }
        }

        /// Gives up the attempt, if there is one, without a retry: the caller rejects these and closes the socket.
        fn fail(*_): OwnedList(P)? {
            const next_end: End = switch (_.state) {
                .Idle, .Backoff, .Closed => return null,
                .Ending end_state => switch (end_state) {
                    .Failed, .FailedUnclaimed => return null,
                    .Policy by => switch (by) {
                        .Flag => .FailedUnclaimed,
                        .Script => .Failed,
                    },
                    .Requested, .Final => .Failed,
                },
                .Opening op => switch (op.by) {
                    .Flag => .FailedUnclaimed,
                    .Script => .Failed,
                },
                .Spare => .FailedUnclaimed,
                .Restoring, .Ready, .Queuing => .Failed,
            };
            _.state = State{ Ending: next_end };
            return _.takePending();
        }

        /// For a reason that passes. Whether that costs only this attempt: the caller closes the socket, else it fails.
        fn abandonHandshake(*_): bool {
            const n = switch (_.state) {
                .Opening op => switch (op.by) {
                    .Script goal => switch (goal) {
                        .Reconnect r => r,
                        .Outlast r => r,
                        .Connect => return false,
                    },
                    .Flag => return false,
                },
                else => return false,
            };
            _.state = State{ Ending: End{ Policy: By{ Script: Goal{ Outlast: n } } } };
            return true;
        }

        /// The TLS session broke. Non-null if that counts as a lost connection and not as a failed handshake.
        fn sessionBroke(*_): OwnedList(P)? {
            const in_select = switch (_.state) {
                .Opening op => switch (op.step) { .Select => true, else => false },
                else => false,
            };
            const said_hello = _.isConnected() || in_select;
            if (said_hello && _.cfg.enable_auto_reconnect) {
                return _.takeInFlight();
            }
            return null;
        }

        /// The socket closed, or there never was one.
        fn lost(*_, move attempt: Attempt, owner_is_gone: bool): Ls {
            * = attempt;
            _.out_buf.clearAndFree();
            _.in_buf.clearAndFree();
            _.scanner.reset();

            let next_goal: Goal? = null;
            let final_state: State = .Closed;
            let final_reason: Reason = .Final;

            switch (_.state) {
                .Opening op => switch (op.by) {
                    .Script goal => { next_goal = bumpGoal(goal); },
                    .Flag => { final_state = .Idle; final_reason = .Final; },
                },
                .Ending end_state => switch (end_state) {
                    .Policy by => switch (by) {
                        .Script goal => { next_goal = bumpGoal(goal); },
                        .Flag => { final_state = .Idle; final_reason = .Final; },
                    },
                    .FailedUnclaimed => { final_state = .Idle; final_reason = .Final; },
                    .Requested => { final_state = .Closed; final_reason = .Requested; },
                    .Final, .Failed => { final_state = .Closed; final_reason = .Final; },
                },
                .Backoff goal => { next_goal = bumpGoal(goal); },
                .Restoring rs => { next_goal = Goal{ Reconnect: rs.retries +| 1 }; },
                .Ready, .Queuing => { next_goal = Goal{ Reconnect: 1 }; },
                .Spare => { final_state = .Idle; final_reason = .Final; },
                .Idle, .Closed => { final_state = .Closed; final_reason = .Final; },
            }

            if (goal := next_goal) {
                if (owner_is_gone || !_.cfg.enable_auto_reconnect) {
                    final_state = .Closed;
                    final_reason = .Final;
                } else if (goal.retries() > _.cfg.max_retries) {
                    final_state = .Closed;
                    final_reason = .RetriesUsedUp;
                } else {
                    _.state = State{ Backoff: goal };
                    const shift_amt: u5 = @intCast(@min(goal.retries(), @as(u32, 10)) - 1);
                    const delay_ms = @min(FIRST_DELAY_MS << shift_amt, MAX_DELAY_MS);
                    return Ls{ Retry: .{
                        .delay_ms = delay_ms,
                        .in_flight = _.takeInFlight(),
                        .undo = _.undoUnanswered(),
                    } };
                }
            }

            _.state = final_state;
            return Ls{ ForGood: .{
                .reason = final_reason,
                .pending = _.takePending(),
                .undo = _.undoUnanswered(),
            } };
        }

        /// With nothing in flight. Covers what `fail` and `sessionBroke` took as well.
        fn undoUnanswered(*_): OwnedList(Undo) {
            let queued_ticket: Ticket? = null;
            let i: usize = 0;
            while (i < _.queue.len()) : (i += 1) {
                switch (_.queue.at(i).request) {
                    .Ack req => {
                        if (t := req.ticket) {
                            queued_ticket = t;
                            break;
                        }
                    },
                    .Plain => {},
                }
            }
            const undo = _.listeners.abandon(queued_ticket);
            _.leaveSubscriberModeWithoutListeners();
            return move undo;
        }

        fn takeInFlight(*_): OwnedList(P) {
            let out = OwnedList(P).init();
            while (item := _.in_flight.popFront()) {
                out.push(item.intoPromise());
            }
            return move out;
        }

        fn takePending(*_): OwnedList(P) {
            let pending = _.takeInFlight();
            while (q := _.queue.popFront()) {
                let b = q.bytes;
                b.clearAndFree();
                pending.push(q.request.intoPromise());
            }
            return move pending;
        }

        /// Why a command cannot be sent or queued now.
        fn rejection(): ([]const u8)? {
            if (_.hasFailed()) return "Connection has failed";
            if (!_.isConnected() && !_.cfg.enable_offline_queue) {
                return "Connection is closed and offline queue is disabled";
            }
            return null;
        }

        /// For a client with no `rejection`.
        fn send(*_, name: []const u8, args: []const []const u8, rep: Reply, move promise: P): Sent {
            if (kind := Ack.fromBytesAsciiIgnoreCase(name)) {
                return _.sendForAck(name, args, kind, null, move promise);
            }
            let expect = Expect{ Reply: rep };
            if (std.ascii.eqlIgnoreCase(name, "EXEC")) {
                expect = Expect{ Exec: rep };
            } else if (args.len == 0 && std.ascii.eqlIgnoreCase(name, "MULTI")) {
                expect = .Multi;
            } else if (args.len == 0 && std.ascii.eqlIgnoreCase(name, "RESET")) {
                expect = Expect{ Database: _.cfg.database };
            } else if (args.len == 1 && std.ascii.eqlIgnoreCase(name, "SELECT")) {
                expect = Expect.select(args[0], rep);
            }
            return _.enqueue(name, args, IF{ Plain: .{ .expect = expect, .promise = move promise } });
        }

        /// As `send`, once script has stored a listener for each of `names`.
        fn subscribe(*_, names: []const []const u8, move promise: P): Sent {
            if (_.mode == .Fresh) _.mode = .Plain;
            const ticket = _.listeners.add(names);
            return _.sendForAck("SUBSCRIBE", names, .Subscribe, ticket, move promise);
        }

        fn sendForAck(*_, name: []const u8, args: []const []const u8, kind: Ack, ticket: Ticket?, move promise: P): Sent {
            let owned_names = OwnedList(Name).init();
            for (arg of args) owned_names.push(Name.fromSlice(arg));
            const req = Req{
                promise: move promise,
                kind: kind,
                names: move owned_names,
                ticket: ticket,
            };
            return _.enqueue(name, args, IF{ Ack: move req });
        }

        fn enqueue(*_, name: []const u8, args: []const []const u8, move request: IF): Sent {
            const can_pipe = command.canPipeline(name);
            const batches = can_pipe && _.cfg.enable_auto_pipelining;
            const is_conn = _.isConnected();
            const goes_now = !batches && is_conn && _.queue.isEmpty() && _.nothingIsInFlight();

            if (goes_now) {
                command.encode(name, args, &_.out_buf.buf);
                _.in_flight.pushBack(move request);
                return .Buffered;
            }
            let bytes = ByteBuf.init();
            command.encode(name, args, &bytes);
            _.queue.pushBack(Q{ bytes: move bytes, can_pipeline: can_pipe, request: move request });
            return if (batches && is_conn) .Batched else .Queued;
        }

        /// Moves the head of the queue to `output` if it travels alone. Whether `batch` is due.
        fn advance(*_): bool {
            if (!_.out_buf.isEmpty() || !_.isConnected()) return false;
            if (_.nothingIsInFlight()) {
                if (head := _.queue.front()) {
                    if (!head.can_pipeline) {
                        if (alone := _.queue.popFront()) _.putInFlight(move alone);
                    }
                }
            }
            if (head := _.queue.front()) return head.can_pipeline;
            return false;
        }

        fn nothingIsInFlight(): bool {
            return _.in_flight.isEmpty() && !_.isRestoring();
        }

        fn isRestoring(): bool {
            return switch (_.state) { .Restoring => true, else => false };
        }

        /// Moves what may share a write to `output`. Whether to come back.
        fn batch(*_): bool {
            if (!_.isConnected()) return false;
            let total_len: usize = 0;
            let i: usize = 0;
            while (i < _.queue.len()) : (i += 1) {
                const item = _.queue.at(i);
                if (!item.can_pipeline) break;
                total_len += item.bytes.len();
            }
            _.out_buf.reserve(total_len);
            while (head := _.queue.front()) {
                if (!head.can_pipeline) break;
                if (next_q := _.queue.popFront()) _.putInFlight(move next_q);
            }
            return !_.queue.isEmpty();
        }

        fn putInFlight(*_, move queued: Q) {
            _.out_buf.extendFromSlice(queued.bytes.asSlice());
            let b = queued.bytes;
            b.clearAndFree();
            _.in_flight.pushBack(move queued.request);
        }

        /// What the socket has yet to take.
        fn output(): []const u8 {
            return _.out_buf.remaining();
        }

        fn wrote(*_, len: usize) {
            _.out_buf.consume(len);
        }

        /// Copies `data` only if it continues a partial reply.
        fn feed(*_, data: []const u8): Input {
            if (_.in_buf.isEmpty()) return Input{ Borrowed: data };
            _.in_buf.extendFromSlice(data);
            return .Buffered;
        }

        /// `null` once `input` holds no complete reply.
        fn nextEvent(*_, input: *Input): Ev? {
            const value = switch (input.*) {
                .Borrowed data => {
                    if (data.len == 0) return null;
                    let reader = ValkeyReader.init(data);
                    const val = reader.readValue(_.allocator) catch |e| {
                        if (e == error.InvalidResponse) {
                            _.scanner.reset();
                            _.in_buf.extendFromSlice(data);
                            input.* = Input{ Borrowed: "" };
                            return null;
                        }
                        input.* = Input{ Borrowed: "" };
                        return brokenEvent(P, "Failed to read data (stack path)", e);
                    };
                    input.* = Input{ Borrowed: data[reader.pos..] };
                    return _.route(move val);
                },
                .Buffered => {
                    const maybe_val = _.readBuffered() catch |e| {
                        input.* = Input{ Borrowed: "" };
                        return brokenEvent(P, "Failed to read data (buffer path)", e);
                    };
                    const val = maybe_val ?? return null;
                    return _.route(move val);
                },
            };
            return value;
        }

        fn readBuffered(*_): RESPValue? ! RedisError {
            const buffered = _.in_buf.remaining();
            if (buffered.len == 0) return null;
            const scan_res = _.scanner.scan(buffered)?;
            if (scan_res == .NeedMoreData) return null;
            let reader = ValkeyReader.init(buffered);
            const value = reader.readValue(_.allocator)?;
            const consumed = reader.pos;
            _.in_buf.consume(consumed);
            _.scanner.reset();
            return value;
        }

        fn route(*_, value: RESPValue): Ev {
            switch (_.state) {
                .Ready => return _.onReply(value),
                else => {},
            }
            const is_for_restore = switch (value) {
                .Push push_val => std.mem.eql(u8, push_val.kind, "subscribe"),
                else => true,
            };
            const prev = _.state;
            _.state = .Closed;
            let hs: Hs = undefined;
            let by: By = .Flag;
            switch (prev) {
                .Opening op => switch (op.step) {
                    .Hello => {
                        hs = _.onHello(value);
                        by = op.by;
                    },
                    .Select hello => {
                        hs = _.onSelect(value, hello);
                        by = op.by;
                    },
                    .Dial => {
                        _.state = prev;
                        return .Ignored;
                    },
                },
                .Queuing queued => {
                    _.state = _.aheadOfReplyInMulti(&value, move queued);
                    return _.onReply(value);
                },
                .Restoring rs => {
                    if (is_for_restore) {
                        _.state = restoringState(move rs.rest, rs.retries);
                        return switch (value) {
                            .Error msg => Ev{ NotRestored: .{
                                .channel = move rs.channel,
                                .message = Name.fromSlice(msg),
                            } },
                            .Push => {
                                _.mode = .Subscriber;
                                return .Ignored;
                            },
                            else => .Ignored,
                        };
                    }
                    _.state = State{ Restoring: move rs };
                    return _.onReply(value);
                },
                .Ready, .Spare => {
                    _.state = prev;
                    return _.onReply(value);
                },
                .Idle, .Ending, .Backoff, .Closed => {
                    _.state = prev;
                    return .Ignored;
                },
            }
            return switch (hs) {
                .Select hello => {
                    _.state = State{ Opening: OpeningState{ step: Step{ Select: hello }, by: by } };
                    return .Ignored;
                },
                .Complete hello => {
                    _.state = _.connected(by);
                    return Ev{ Connected: hello };
                },
                .Refused refused_hs => {
                    _.state = State{ Opening: OpeningState{ step: refused_hs.step, by: by } };
                    return refused_hs.event;
                },
            };
        }

        fn onHello(value: RESPValue): Hs {
            const refusal: Ev = switch (value) {
                .Error msg => {
                    const idx = std.mem.indexOf(u8, msg, ", with args beginning with");
                    const clean = if (i := idx) msg[0..i] else msg;
                    return Hs{ Refused: .{
                        .step = .Hello,
                        .event = refusedEvent(P, clean, error.AuthenticationFailed),
                    } };
                },
                .SimpleString text => {
                    if (std.mem.eql(u8, text, "OK")) return _.greeted(value);
                    return Hs{ Refused: .{
                        .step = .Hello,
                        .event = brokenEvent(P, "Authentication failed (unexpected response)", error.AuthenticationFailed),
                    } };
                },
                .Map entries => {
                    for (entry of entries) {
                        const is_proto = switch (entry.key) {
                            .SimpleString k => std.mem.eql(u8, k, "proto"),
                            else => false,
                        };
                        if (is_proto) {
                            switch (entry.value) {
                                .Integer v => {
                                    if (v != 3) {
                                        return Hs{ Refused: .{
                                            .step = .Hello,
                                            .event = brokenEvent(P, "Server does not support RESP3", error.UnsupportedProtocol),
                                        } };
                                    }
                                },
                                else => {},
                            }
                        }
                    }
                    return _.greeted(value);
                },
                else => brokenEvent(P, "Authentication failed with unexpected response", error.AuthenticationFailed),
            };
            return Hs{ Refused: .{ .step = .Hello, .event = refusal } };
        }

        fn greeted(hello: RESPValue): Hs {
            if (_.database > 0) return Hs{ Select: hello };
            return Hs{ Complete: hello };
        }

        fn onSelect(*_, value: RESPValue, hello: RESPValue): Hs {
            const refusal: Ev = switch (value) {
                .SimpleString text => {
                    if (std.mem.eql(u8, text, "OK")) return Hs{ Complete: hello };
                    return Hs{ Refused: .{
                        .step = Step{ Select: hello },
                        .event = brokenEvent(P, "SELECT command failed with non-OK response", error.InvalidResponse),
                    } };
                },
                .Error msg => {
                    if (_.database != _.cfg.database
                        && (std.mem.startsWith(u8, msg, "NOPERM ") || std.mem.startsWith(u8, msg, "NOAUTH ")))
                    {
                        _.database = _.cfg.database;
                        _.writeSelect();
                        return _.greeted(hello);
                    }
                    const ev = refusedEvent(P, msg, error.InvalidCommand);
                    switch (ev) {
                        .Broken => { _.database = _.cfg.database; },
                        else => {},
                    }
                    return Hs{ Refused: .{ .step = Step{ Select: hello }, .event = ev } };
                },
                else => {
                    _.database = _.cfg.database;
                    return Hs{ Refused: .{
                        .step = Step{ Select: hello },
                        .event = brokenEvent(P, "Received non-SELECT response while in the SELECT state.", error.InvalidResponse),
                    } };
                },
            };
            return Hs{ Refused: .{ .step = Step{ Select: hello }, .event = refusal } };
        }

        fn connected(*_, by: By): State {
            const goal = switch (by) {
                .Script g => g,
                .Flag => return .Spare,
            };
            let channels = _.listeners.confirmedChannels();
            for (chan of channels.asSlice()) {
                const s = chan.asSlice();
                _.out_buf.reserve(s.len + 64);
                const args: [1][]const u8 = [ s ];
                command.encode("SUBSCRIBE", args[0..1], &_.out_buf.buf);
            }
            const dq = RingDeque(Name).fromList(move channels);
            return restoringState(move dq, goal.retries());
        }

        fn aheadOfReplyInMulti(value: *const RESPValue, move queued: OwnedList(Expect)): State {
            let q = move queued;
            let keep_queuing = false;
            if (_.in_flight.front() == null) {
                keep_queuing = true;
            } else {
                switch (value.*) {
                    .Push => { keep_queuing = true; },
                    else => {
                        const expect: Expect = switch (_.in_flight.front().?.*) {
                            .Plain p => p.expect,
                            .Ack => Expect{ Reply: .Value },
                        };
                        const is_exec = switch (expect) { .Exec => true, else => false };
                        if (is_exec) {
                            keep_queuing = switch (value.*) { .Array => true, else => false };
                        } else {
                            switch (value.*) {
                                .Error => { keep_queuing = true; },
                                .SimpleString text => {
                                    if (std.mem.eql(u8, text, "QUEUED")) {
                                        if (!q.isEmpty() || expect.mattersAtExec()) q.push(expect);
                                        keep_queuing = true;
                                    }
                                },
                                else => {},
                            }
                        }
                    },
                }
            }
            if (keep_queuing) return State{ Queuing: move q };
            q.clearAndFree();
            return State{ Ready: .None };
        }

        fn onReply(*_, value: RESPValue): Ev {
            return switch (value) {
                .Push push_val => _.onPush(push_val),
                .Error msg => {
                    if (_.isSubscriber()) {
                        return Ev{ Broken: .{ .message = Name.fromSlice(msg), .err_code = error.ServerError } };
                    }
                    return _.answer(value);
                },
                else => _.answer(value),
            };
        }

        fn answer(*_, value: RESPValue): Ev {
            switch (_.state) {
                .Ready tail => switch (tail) {
                    .Named, .CountingDown => { _.state = State{ Ready: .None }; },
                    .None => {},
                },
                else => {},
            }
            const popped = _.in_flight.popFront() ?? return .Ignored;
            const pair = switch (popped) {
                .Plain p => p,
                .Ack req => return _.answerWithoutAck(move req, value),
            };
            const expect = pair.expect;
            const promise = pair.promise;
            return switch (value) {
                .Error msg => Ev{ Rejected: .{
                    .promise = promise,
                    .message = Name.fromSlice(msg),
                    .undo = OwnedList(Undo).init(),
                } },
                .Integer int_val => {
                    const is_bool = switch (expect) {
                        .Reply r => r == .Bool,
                        else => false,
                    };
                    if (is_bool) {
                        return Ev{ Resolved: .{
                            .promise = promise,
                            .value = RESPValue{ Boolean: int_val > 0 },
                            .reply = .Bool,
                        } };
                    }
                    return switch (expect) {
                        .Reply rep => Ev{ Resolved: .{ .promise = promise, .value = value, .reply = rep } },
                        else => _.answerTracked(value, expect, promise),
                    };
                },
                else => switch (expect) {
                    .Reply rep => Ev{ Resolved: .{ .promise = promise, .value = value, .reply = rep } },
                    else => _.answerTracked(value, expect, promise),
                },
            };
        }

        fn answerTracked(*_, value: RESPValue, expect: Expect, promise: P): Ev {
            switch (expect) {
                .Database db => {
                    switch (value) {
                        .SimpleString status => {
                            if (std.mem.eql(u8, status, "OK") || std.mem.eql(u8, status, "RESET")) {
                                _.database = db;
                            }
                        },
                        else => {},
                    }
                },
                .Multi => {
                    switch (_.state) {
                        .Ready => { _.state = State{ Queuing: OwnedList(Expect).init() }; },
                        else => {},
                    }
                },
                .Exec others => {
                    switch (value) {
                        .Array items => {
                            switch (_.state) {
                                .Queuing queued => {
                                    _.state = State{ Ready: .None };
                                    if (!queued.isEmpty() || others.keepsBytes()) {
                                        const results = _.executed(items, others, move queued);
                                        return Ev{ Executed: .{ .promise = promise, .results = move results } };
                                    }
                                },
                                else => {},
                            }
                        },
                        else => {},
                    }
                },
                .Reply => {},
            }
            return Ev{ Resolved: .{ .promise = promise, .value = value, .reply = expect.reply() } };
        }

        fn executed(*_, results_in: []RESPValue, others: Reply, move queued: OwnedList(Expect)): OwnedList(ExecutedEntry) {
            let out = OwnedList(ExecutedEntry).init();
            out.reserveExact(results_in.len);
            for (item of results_in) {
                out.push(ExecutedEntry{ value: item, reply: others });
            }
            let last_db: u32? = null;
            let entries = out.asMutSlice();
            const q_slice = queued.asSlice();
            const pair_len = @min(entries.len, q_slice.len);
            let step: usize = 0;
            while (step < pair_len) : (step += 1) {
                const r_idx = entries.len - 1 - step;
                const q_idx = q_slice.len - 1 - step;
                switch (q_slice[q_idx]) {
                    .Database db => {
                        switch (entries[r_idx].value) {
                            .SimpleString text => {
                                if (std.mem.eql(u8, text, "OK") && last_db == null) last_db = db;
                            },
                            else => {},
                        }
                    },
                    .Reply own_rep => {
                        if (own_rep.keepsBytes()) entries[r_idx].reply = own_rep;
                    },
                    .Multi, .Exec => {},
                }
            }
            if (db := last_db) _.database = db;
            return move out;
        }

        fn answerWithoutAck(*_, move req: Req, value: RESPValue): Ev {
            const is_resp2_sub = switch (value) {
                .Array items => blk: {
                    if (items.len == 0) break :blk false;
                    const kind_bytes = switch (items[0]) {
                        .BulkString maybe_k => maybe_k ?? break :blk false,
                        else => break :blk false,
                    };
                    if (k := Ack.fromBytes(kind_bytes)) {
                        break :blk k.subscribes() && req.kind.subscribes();
                    }
                    break :blk false;
                },
                else => false,
            };
            if (is_resp2_sub) {
                _.in_flight.pushFront(IF{ Ack: move req });
                return brokenEvent(
                    P,
                    "Subscriptions need RESP3, but this connection uses RESP2",
                    error.UnsupportedProtocol,
                );
            } else {
                switch (value) {
                    .Error msg => {
                        const undo = if (t := req.ticket)
                            _.listeners.refuse(t, req.names.asSlice())
                        else
                            OwnedList(Undo).init();
                        return Ev{ Rejected: .{
                            .promise = req.promise,
                            .message = Name.fromSlice(msg),
                            .undo = move undo,
                        } };
                    },
                    else => {},
                }
                if (t := req.ticket) _.listeners.confirm(t);
                return Ev{ Resolved: .{ .promise = req.promise, .value = value, .reply = .Value } };
            }
        }

        fn onPush(*_, push_val: Push): Ev {
            if (_.isSubscriber()) {
                if (std.mem.eql(u8, push_val.kind, "message")) {
                    return Ev{ Message: push_val.data };
                }
                if (std.mem.eql(u8, push_val.kind, "pmessage") || std.mem.eql(u8, push_val.kind, "smessage")) {
                    return .PatternMessage;
                }
            }
            const kind = Ack.fromBytes(push_val.kind) ?? return _.onUnknownPush(push_val);
            switch (_.state) {
                .Ready tail => {
                    let t = tail;
                    if (t.take(kind, push_val.data)) {
                        _.state = State{ Ready: move t };
                        return .Ignored;
                    }
                    _.state = State{ Ready: .None };
                },
                else => {},
            }
            const is_behind = _.isRestoring();
            let promise: P? = null;
            if (!is_behind) {
                if (head := _.in_flight.front()) {
                    const is_ack = switch (head.*) { .Ack => true, .Plain => false };
                    if (is_ack) {
                        if (popped := _.in_flight.popFront()) {
                            switch (popped) {
                                .Ack req => {
                                    if (t := req.ticket) _.listeners.confirm(t);
                                    switch (_.state) {
                                        .Ready => {
                                            _.state = State{ Ready: Tail.after(req.kind, move req.names, push_val.data) };
                                        },
                                        else => {},
                                    }
                                    promise = req.promise;
                                },
                                .Plain p => { promise = p.promise; },
                            }
                        }
                    }
                }
            }
            const acked: Ak = if (p := promise)
                (if (kind == .Subscribe || kind == .Unsubscribe)
                    Ak{ Channel: p }
                else
                    Ak{ Raw: .{ .promise = p, .value = RESPValue{ Push: push_val } } })
            else if (!_.isSubscriber())
                return .Ignored
            else
                .Nobody;

            if (kind.subscribes()) {
                _.mode = .Subscriber;
                return Ev{ Subscribed: acked };
            }
            _.leaveSubscriberModeWithoutListeners();
            return Ev{ Unsubscribed: acked };
        }

        fn onUnknownPush(*_, push_val: Push): Ev {
            const has_double_prefix = push_val.kind.len > 1
                && (push_val.kind[0] == 'p' || push_val.kind[0] == 's')
                && Ack.fromBytes(push_val.kind[1..]) != null;
            if (!has_double_prefix) return .Ignored;
            const front_is_ack = if (head := _.in_flight.front())
                switch (head.*) { .Ack => true, .Plain => false }
            else
                false;
            if (!front_is_ack && !_.isSubscriber() && !_.isRestoring()) {
                return _.answer(RESPValue{ Push: push_val });
            }
            return brokenEvent(P, "Unexpected push message kind without promise", error.InvalidResponseType);
        }

        ~init() {
            _.out_buf.clearAndFree();
            _.in_buf.clearAndFree();
            _.scanner.reset();
            _.listeners.clear();
            _.in_flight.clear();
            _.queue.clear();
        }
    };
}

fn bumpGoal(goal: Goal): Goal {
    return switch (goal) {
        .Connect n => Goal{ Connect: n +| 1 },
        .Reconnect n => Goal{ Reconnect: n +| 1 },
        .Outlast n => Goal{ Outlast: n +| 1 },
    };
}
