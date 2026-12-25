// Source: bun-v1.5.0 src/dns/client/transport.rs | Eco: standalone
// Getting a question to a server and the reply back.
import client_mod from "./client.cp";
import err_mod from "./error.cp";
import message from "./message.cp";
import servers_mod from "./servers.cp";
import system_mod from "./system.cp";
const NS_PER_MS: u64 = 1_000_000;
const NS_PER_SEC: u64 = 1_000_000_000;
const MAX_U64: u64 = 0xffff_ffff_ffff_ffff;
pub const MIN_TIMEOUT: u64 = 250 * NS_PER_MS;
const DEFAULT_TIMEOUT: u64 = 2 * NS_PER_SEC;
/// Of the first round, unless another limit was asked for.
const MAX_TIMEOUT: u64 = 5 * NS_PER_SEC;
/// Of the last try, likewise.
const MAX_LAST_TIMEOUT: u64 = 30 * NS_PER_SEC;
const TIMEOUT_PER_LATENCY: u32 = 5;
/// The end of a timeout can wait for it.
const CHECK_INTERVAL: u64 = 1 * NS_PER_SEC;
/// After which a datagram is sent again for one more that waits for the reply. It doubles.
const REPEAT_DELAY: u64 = 10 * NS_PER_MS;
/// In a row and for each server, whatever the number of tries.
const MAX_FAILURES_BEFORE_TIMEOUT: usize = 64;
/// An error response sends a query to another server until it has had this many tries for each.
const RCODE_FAILOVER_ROUNDS: usize = 2;
/// One new query in this many is also sent to a server that failed.
const PROBE_ODDS: u16 = 10;
/// Replies that have not come after one do not all come at once.
const PAUSE: u64 = 2 * NS_PER_MS;
/// Room that is added after each such time while queries are held back, whether or not replies come.
const GROWTH: usize = 8;
/// dnsmasq and CoreDNS refuse what is over their limit of queries at a time, which is higher.
const CROWD: usize = 64;
/// For how long a server that refused without one is taken at its word, from the last refusal on.
const REFUSAL_MEMORY: u64 = 60 * NS_PER_SEC;
/// In a row. Fewer may be about the names.
const MANY_REFUSALS: usize = 6;
/// For how long only replies make room then.
const LONG_PAUSE: u64 = 100 * NS_PER_MS;
/// After which a query is sent whether or not there is room for the reply.
const MAX_HOLD: u64 = 2 * NS_PER_SEC;
/// From there on, a socket that is retired takes more tries.
const MANY_SOCKETS: usize = 256;
/// Half of the ids.
const MAX_TRIES_PER_SOCKET: usize = 1 << 15;
/// Messages that answer nothing, after which the event loop gets its turn.
const MAX_STRAYS_PER_READ: usize = 4096;
/// Datagrams that are not accounted for, after which a socket counts as broken.
const SPARE_STRAYS: usize = 32;
const MAX_FRAME_LEN: usize = 2 + 65535;
/// A stream that is so far behind takes no more.
const LONG_OUTPUT_LEN: usize = 256 * MAX_TRIES_PER_SOCKET;
pub const MessageId = u16;
pub const TryNumber = u64;
/// Where a `Try` is, if it still is.
pub struct Place { socket: system_mod.SocketId, id: MessageId }
pub struct Deadline {
    at: u64,
    number: TryNumber,
    fn lessThan(other: Deadline): bool { return if (_.at != other.at) _.at < other.at else _.number < other.number; }
    fn eql(other: Deadline): bool { return _.at == other.at && _.number == other.number; }
}
pub union(enum) State {
    /// It goes into overtime if that ends after the deadline.
    on_time: u64,
    /// It has timed out, and no try is left.
    overtime,
    /// It has timed out on a stream, which loses nothing. The reply still counts.
    late,
    fn isLate(): bool { return switch (_) { .late => true, else => false }; }
    fn isOvertime(): bool { return switch (_) { .overtime => true, else => false }; }
}
/// A message that was sent.
pub struct Try {
    /// That of a probe belongs to no `Query`.
    question: message.Question,
    sent: u64,
    repeat_at: u64,
    is_in_crowd: bool,
    deadline: Deadline,
    state: State,
    ~init() { _.question.deinit(); }
}
/// A question that has no reply yet. Between calls, it has one `Try` that is not late, or is held back.
pub fn Query(comptime R: type): type {
    return struct {
        question: message.Question,
        waiting: std.array_list.Managed(client_mod.Purpose(R)),
        transport: system_mod.Transport,
        last_try: Place?,
        /// At most one for each stream.
        late_tries: std.array_list.Managed(Place),
        /// What a try that is held back would have had.
        least_timeout: u64,
        failed_tries: usize,
        failures_since_timeout: usize,
        /// Since then. A socket that fails counts once for all its tries, unlike a timeout.
        avoided: servers_mod.ServerSet,
        rcode_error_from: servers_mod.ServerSet,
        /// How often it went to another server after an error response.
        rcode_failovers: usize,
        last_error: err_mod.DnsFault,
        ~init() {
            _.question.deinit();
            _.waiting.deinit();
            _.late_tries.deinit();
        }
        /// The lookups that need not wait for another try.
        fn finishWithoutIpv6(*_, fault: err_mod.DnsFault, steps: *std.array_list.Managed(client_mod.Step(R))) {
            let idx: usize = 0;
            while (idx < _.waiting.items.len) {
                const keep = switch (_.waiting.items[idx]) {
                    .addresses => |ap| if (ap.kind == .AAAA) !unsafe { ap.lookup.canDoWithoutIpv6(fault) } else true,
                    else => true,
                };
                if (!keep) {
                    const purpose = _.waiting.orderedRemove(idx);
                    steps.append(client_mod.Step(R){
                        finish: client_mod.FinishStep(R){ purpose: purpose, outcome: client_mod.Outcome{ fault: fault } },
                    }) catch {};
                } else { idx += 1; }
            }
        }
    };
}
pub fn Queries(comptime R: type): type {
    return struct {
        items_list: std.array_list.Managed(Query(R)),
        static fn init(allocator: std.mem.Allocator): @This() {
            return @This(){ items_list: std.array_list.Managed(Query(R)).init(allocator) };
        }
        fn deinit(*_) {
            for (*q of _.items_list.items) q.~init();
            _.items_list.deinit();
        }
        fn count(): usize { return _.items_list.items.len; }
        fn findIndex(question: message.Question): usize? {
            let idx: usize = 0;
            while (idx < _.items_list.items.len) : (idx += 1) {
                if (_.items_list.items[idx].question.hash == question.hash && _.items_list.items[idx].question.is(question)) {
                    return idx;
                }
            }
            return null;
        }
        fn findMatchingIndex(question: message.Question, does_rcode_failover: bool): usize? {
            let idx: usize = 0;
            while (idx < _.items_list.items.len) : (idx += 1) {
                const q = _.items_list.items[idx];
                const max_failed = if (does_rcode_failover) q.rcode_failovers else 0;
                if (q.question.hash == question.hash && q.failed_tries <= max_failed && q.question.matches(question.bytes())) {
                    return idx;
                }
            }
            return null;
        }
    };
}
pub struct UnsentEntry {
    number: TryNumber,
    data: std.array_list.Managed(u8),
    ~init() { _.data.deinit(); }
}
pub struct DeadlineEntry { deadline: Deadline, place: Place }
pub struct HeldBackEntry { question: message.Question, until: u64 }
const READABLE = system_mod.Events{ readable: true, writable: false, failed: false };
pub union(enum) SendResult { sent: usize, would_block, failed }
/// Returns `would_block` if there is no room, `failed` on fatal socket error.
fn sendOnSocket(socket: *auto, data: []const u8): SendResult {
    const send_fn = @TypeOf(socket.*).send;
    return switch (send_fn(socket, data)) {
        .ok => |n| SendResult{ sent: n },
        .would_block => SendResult.would_block,
        .failed => SendResult.failed,
    };
}
fn isUnspecifiedIp(addr: std.net.Address): bool {
    if (addr.any.family == std.posix.AF.INET) {
        const b = @as([4]u8, @bitCast(addr.in.sa.addr));
        return b[0] == 0 && b[1] == 0 && b[2] == 0 && b[3] == 0;
    }
    if (addr.any.family == std.posix.AF.INET6) {
        for (b of addr.in6.sa.addr) { if (b != 0) return false; }
        return true;
    }
    return false;
}
fn samePeer(a: std.net.Address, b: std.net.Address): bool {
    if (a.any.family != b.any.family || a.getPort() != b.getPort()) return false;
    if (a.any.family == std.posix.AF.INET) return a.in.sa.addr == b.in.sa.addr;
    if (a.any.family == std.posix.AF.INET6) return std.mem.eql(u8, a.in6.sa.addr[0..16], b.in6.sa.addr[0..16]);
    return false;
}
fn insertUnsentSorted(unsent: *std.array_list.Managed(UnsentEntry), number: TryNumber, data: std.array_list.Managed(u8)) {
    let idx: usize = 0;
    while (idx < unsent.items.len && unsent.items[idx].number < number) : (idx += 1) {}
    if (idx < unsent.items.len && unsent.items[idx].number == number) {
        unsent.items[idx].data.deinit();
        unsent.items[idx].data = data;
        return;
    }
    unsent.insert(idx, UnsentEntry{ number: number, data: data }) catch { let owned = data; owned.deinit(); };
}
fn removeUnsentByNumber(unsent: *std.array_list.Managed(UnsentEntry), number: TryNumber) {
    let idx: usize = 0;
    while (idx < unsent.items.len) : (idx += 1) {
        if (unsent.items[idx].number == number) {
            let removed = unsent.orderedRemove(idx);
            removed.~init();
            return;
        }
    }
}
pub fn Connection(comptime T: type): type {
    return struct {
        allocator: std.mem.Allocator,
        socket: T,
        transport: system_mod.Transport,
        server: servers_mod.ServerId,
        peer: std.net.Address,
        is_connecting: bool,
        /// It follows one that failed, and has had no reply.
        is_second_chance: bool,
        /// null until it is watched.
        watches_writable: bool?,
        tries: std.AutoHashMap(MessageId, Try),
        /// The ids of the tries over UDP that `Connections.forget` removed. Their replies can still come.
        abandoned_ids: std.AutoHashMap(MessageId, void),
        /// It should take no more tries.
        is_retired: bool,
        /// A timeout of this try, or of an older one, does not tell against it.
        cleared_up_to: TryNumber,
        /// For how many more replies the receive buffer has it.
        room: usize,
        /// The last reply, the last time `room` was filled up, or the end of a long pause.
        quiet_since: u64,
        strays_left: usize,
        refusals_in_a_row: usize,
        /// What a stream has yet to take.
        output: std.array_list.Managed(u8),
        /// The datagrams of the tries that the system had no room for.
        unsent: std.array_list.Managed(UnsentEntry),
        /// Since the last flush.
        was_written: bool,
        /// The start of a frame.
        input: std.array_list.Managed(u8),
        static fn open(
            allocator: std.mem.Allocator, system: *auto, transport: system_mod.Transport,
            server: servers_mod.Server, local: std.net.Address?, now: u64, datagrams_held: usize,
        ): @This()? {
            let peer = server.address;
            if (isUnspecifiedIp(peer)) {
                const port = peer.getPort();
                if (peer.any.family == std.posix.AF.INET) {
                    peer = std.net.Address.initIp4([ 127, 0, 0, 1 ], port);
                } else if (peer.any.family == std.posix.AF.INET6) {
                    const loopback6: [16]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 ];
                    peer = std.net.Address.initIp6(loopback6, port, 0, 0);
                }
            }
            const sock_opt = system.connect(transport, peer, local);
            if (sock_opt == null) return null;
            const sock = sock_opt.?;
            let is_second = false;
            if (le := server.last_error) is_second = le == .ECONNREFUSED;
            return @This(){
                allocator: allocator, is_connecting: sock.isConnecting(), is_second_chance: is_second,
                socket: sock, transport: transport, server: server.id, peer: peer, watches_writable: null,
                tries: std.AutoHashMap(MessageId, Try).init(allocator),
                abandoned_ids: std.AutoHashMap(MessageId, void).init(allocator),
                is_retired: false, cleared_up_to: 0, room: datagrams_held, quiet_since: now,
                strays_left: SPARE_STRAYS, refusals_in_a_row: 0,
                output: std.array_list.Managed(u8).init(allocator),
                unsent: std.array_list.Managed(UnsentEntry).init(allocator),
                was_written: false, input: std.array_list.Managed(u8).init(allocator),
            };
        }
        ~init() {
            let iter = _.tries.valueIterator();
            while (t := iter.next()) unsafe { t.~init(); }
            _.tries.deinit();
            _.abandoned_ids.deinit();
            _.output.deinit();
            for (*u of _.unsent.items) u.~init();
            _.unsent.deinit();
            _.input.deinit();
            _.socket.deinit();
        }
        fn canTakeMore(): bool {
            return _.tries.count() + _.abandoned_ids.count() < MAX_TRIES_PER_SOCKET && _.output.items.len < LONG_OUTPUT_LEN;
        }
        /// In place of a new one, which there is not. Finding that out can take long.
        fn renew(*_, last_try: TryNumber) {
            if (_.transport == .udp) {
                _.is_retired = false;
                _.cleared_up_to = last_try;
            }
        }
        fn write(*_, question: message.Question, id: MessageId, number: TryNumber): bool {
            const has_to_wait = _.is_connecting || _.output.items.len > 0;
            question.writeQuery(id, _.transport, *_.output);
            if (_.transport == .udp) {
                _.room = _.room -| 1;
                _.was_written = true;
                switch (sendOnSocket(*_.socket, _.output.items)) {
                    .failed => { _.output.clearRetainingCapacity(); return false; },
                    .would_block => {
                        let copy = std.array_list.Managed(u8).init(_.allocator);
                        copy.appendSlice(_.output.items) catch {};
                        insertUnsentSorted(*_.unsent, number, copy);
                    },
                    .sent => {},
                }
                _.output.clearRetainingCapacity();
            } else if (!has_to_wait) { return _.flush(); }
            _.watch();
            return true;
        }
        fn flush(*_): bool {
            _.is_connecting = false;
            if (_.output.items.len > 0) {
                switch (sendOnSocket(*_.socket, _.output.items)) {
                    .failed => return false,
                    .sent => |n| {
                        const drained = if (n < _.output.items.len) n else _.output.items.len;
                        if (drained > 0) {
                            const rem = _.output.items.len - drained;
                            if (rem > 0) std.mem.copyForwards(u8, _.output.items[0..rem], _.output.items[drained.._.output.items.len]);
                            _.output.shrinkRetainingCapacity(rem);
                        }
                    },
                    .would_block => {},
                }
            }
            // What was reported may be out of date.
            let can_wait = _.was_written;
            _.was_written = false;
            while (_.unsent.items.len > 0) {
                switch (sendOnSocket(*_.socket, _.unsent.items[0].data.items)) {
                    .failed => return false,
                    .sent => { can_wait = true; },
                    .would_block => { if (can_wait) break; },
                }
                let removed = _.unsent.orderedRemove(0);
                removed.~init();
            }
            _.watch();
            return true;
        }
        fn watch(*_) {
            const writable = _.output.items.len > 0 || _.unsent.items.len > 0;
            let same = false;
            if (prev := _.watches_writable) same = prev == writable;
            _.watches_writable = writable;
            if (!same) _.socket.watch(writable);
        }
    };
}
/// Those of the last tries that ended. Replies can be late, and some networks repeat them.
pub struct RecentIds {
    allocator: std.mem.Allocator,
    newer: std.array_list.Managed(u64),
    older: std.array_list.Managed(u64),
    count: usize,
    static const GENERATION_LEN: usize = 1 << 13;
    static const WORD_COUNT: usize = (1 << 16) / 64;
    static fn init(allocator: std.mem.Allocator): RecentIds {
        return RecentIds{
            allocator: allocator,
            newer: std.array_list.Managed(u64).init(allocator),
            older: std.array_list.Managed(u64).init(allocator),
            count: 0,
        };
    }
    ~init() { _.newer.deinit(); _.older.deinit(); }
    fn insert(*_, id: MessageId) {
        if (_.count % RecentIds.GENERATION_LEN == 0) {
            _.older.deinit();
            _.older = _.newer;
            _.newer = std.array_list.Managed(u64).init(_.allocator);
            _.newer.appendNTimes(0, RecentIds.WORD_COUNT) catch {};
        }
        _.count += 1;
        const idx = usize(id) >> 6;
        const bit = @as(u6, @truncate(id));
        if (idx < _.newer.items.len) _.newer.items[idx] |= (@as(u64, 1) << bit);
    }
    fn contains(id: MessageId): bool {
        const idx = usize(id) >> 6;
        const mask = @as(u64, 1) << @as(u6, @truncate(id));
        if (idx < _.newer.items.len && (_.newer.items[idx] & mask) != 0) return true;
        if (idx < _.older.items.len && (_.older.items[idx] & mask) != 0) return true;
        return false;
    }
}
fn insertDeadlineSorted(list: *std.array_list.Managed(DeadlineEntry), deadline: Deadline, place: Place) {
    let idx: usize = 0;
    while (idx < list.items.len && list.items[idx].deadline.lessThan(deadline)) : (idx += 1) {}
    if (idx < list.items.len && list.items[idx].deadline.eql(deadline)) {
        list.items[idx].place = place;
        return;
    }
    list.insert(idx, DeadlineEntry{ deadline: deadline, place: place }) catch {};
}
fn removeDeadline(list: *std.array_list.Managed(DeadlineEntry), deadline: Deadline) {
    let idx: usize = 0;
    while (idx < list.items.len) : (idx += 1) {
        if (list.items[idx].deadline.eql(deadline)) { * = list.orderedRemove(idx); return; }
    }
}
fn sortTriesByAge(tries: []Try) {
    let i: usize = 1;
    while (i < tries.len) : (i += 1) {
        let j = i;
        while (j > 0 && tries[j].deadline.number < tries[j - 1].deadline.number) : (j -= 1) {
            const tmp = tries[j];
            tries[j] = tries[j - 1];
            tries[j - 1] = tmp;
        }
    }
}
fn sortAndDedupSockets(sockets: *std.array_list.Managed(system_mod.SocketId)) {
    let items = sockets.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j = i;
        while (j > 0 && items[j] < items[j - 1]) : (j -= 1) {
            const tmp = items[j];
            items[j] = items[j - 1];
            items[j - 1] = tmp;
        }
    }
    if (items.len <= 1) return;
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < items.len) : (read_idx += 1) {
        if (items[read_idx] != items[write_idx - 1]) {
            items[write_idx] = items[read_idx];
            write_idx += 1;
        }
    }
    sockets.shrinkRetainingCapacity(write_idx);
}
pub fn Connections(comptime T: type): type {
    return struct {
        allocator: std.mem.Allocator,
        open: std.AutoHashMap(system_mod.SocketId, Connection(T)),
        deadlines: std.array_list.Managed(DeadlineEntry),
        /// Those that may have been left without a try during this call.
        idle: std.array_list.Managed(system_mod.SocketId),
        last_try: TryNumber,
        recent_ids: RecentIds,
        /// The queries for which there was no room, and until when they wait for it.
        held_back: std.array_list.Managed(HeldBackEntry),
        /// The last one that had none.
        full: system_mod.SocketId,
        /// When the timer is to go through the deadlines. It runs more often while queries are held back.
        check_at: u64,
        static fn init(allocator: std.mem.Allocator): @This() {
            return @This(){
                allocator: allocator,
                open: std.AutoHashMap(system_mod.SocketId, Connection(T)).init(allocator),
                deadlines: std.array_list.Managed(DeadlineEntry).init(allocator),
                idle: std.array_list.Managed(system_mod.SocketId).init(allocator),
                last_try: 0, recent_ids: RecentIds.init(allocator),
                held_back: std.array_list.Managed(HeldBackEntry).init(allocator),
                full: 0, check_at: 0,
            };
        }
        ~init() {
            let iter = _.open.valueIterator();
            while (conn := iter.next()) unsafe { conn.~init(); }
            _.open.deinit();
            _.deadlines.deinit();
            _.idle.deinit();
            _.recent_ids.~init();
            for (*hb of _.held_back.items) hb.question.deinit();
            _.held_back.deinit();
        }
        /// Returns what has to be asked elsewhere, oldest first.
        fn closeList(*_, move conns_in: std.array_list.Managed(Connection(T))): std.array_list.Managed(Try) {
            let conns = conns_in;
            let tries = std.array_list.Managed(Try).init(_.allocator);
            for (*conn of conns.items) {
                let iter = conn.tries.valueIterator();
                while (t_ptr := iter.next()) {
                    let t = unsafe { t_ptr.* };
                    if (!t.state.isLate()) {
                        removeDeadline(*_.deadlines, t.deadline);
                        tries.append(t) catch { t.~init(); };
                    } else { t.~init(); }
                }
                conn.tries.clearRetainingCapacity();
                conn.~init();
            }
            conns.deinit();
            sortTriesByAge(tries.items);
            return tries;
        }
        fn closeOne(*_, move conn: Connection(T)): std.array_list.Managed(Try) {
            let list = std.array_list.Managed(Connection(T)).init(_.allocator);
            list.append(conn) catch {};
            return _.closeList(list);
        }
        fn stream(*_, socket: system_mod.SocketId?, to: servers_mod.ServerId): *Connection(T)!? {
            if (sid := socket) {
                if (conn := _.open.getPtr(sid)) {
                    if (unsafe { conn.server == to && conn.transport == .tcp }) return conn;
                }
            }
            return null;
        }
        fn forget(*_, question: message.Question, places: []const Place) {
            for (p of places) {
                if (conn := _.open.getPtr(p.socket)) {
                    let has_match = false;
                    if (existing := unsafe { conn.tries.get(p.id) }) has_match = existing.question.is(question);
                    if (has_match) {
                        if (kv := unsafe { conn.tries.fetchRemove(p.id) }) {
                            let removed_try = kv.value;
                            const deadline = removed_try.deadline;
                            removed_try.~init();
                            removeDeadline(*_.deadlines, deadline);
                            unsafe {
                                removeUnsentByNumber(*conn.unsent, deadline.number);
                                if (conn.transport == .udp) conn.abandoned_ids.put(p.id, undefined) catch {};
                            }
                            _.recent_ids.insert(p.id);
                            _.idle.append(p.socket) catch {};
                        }
                    }
                }
            }
        }
    };
}
/// When to call `processTimeouts`, by the clock of `System.now`.
pub fn nextCheck(client: auto): u64? {
    if (client.connections.held_back.items.len > 0) return client.now +| PAUSE;
    if (client.connections.deadlines.items.len > 0) return client.connections.check_at;
    return null;
}
fn putOffCheck(client: *auto) {
    let interval = CHECK_INTERVAL;
    if (t := client.config.timeout) { if (t < interval) interval = t; }
    if (mt := client.max_timeout) { if (mt < interval) interval = mt; }
    client.connections.check_at = client.now +| interval;
}
pub fn timeOutIfDue(client: *auto) {
    if (client.connections.check_at <= client.now) {
        putOffCheck(client);
        timeOut(client);
    }
}
pub fn joinOrSend(client: *auto, move question: message.Question, move purpose: auto) {
    const does_rcode_failover = switch (purpose) { .addresses => true, else => false };
    if (idx := client.queries.findMatchingIndex(question, does_rcode_failover)) {
        const q = *client.queries.items_list.items[idx];
        switch (purpose) {
            .addresses => |ap| {
                if (q.rcode_failovers > 0) unsafe { ap.lookup.recordRcodeFailover(ap.kind, q.question); }
            },
            else => {},
        }
        q.waiting.append(purpose) catch {};
        const last_try = q.last_try;
        let q_drop = question;
        q_drop.deinit();
        repeat(client, last_try);
        return;
    }
    const R = @TypeOf(client.queries.items_list.items[0].waiting.items[0]);
    let waiting = std.array_list.Managed(R).init(client.allocator);
    waiting.append(purpose) catch {};
    const QueryT = @TypeOf(client.queries.items_list.items[0]);
    client.queries.items_list.append(QueryT{
        question: question.clone(), waiting: waiting, transport: client.config.transport,
        last_try: null, late_tries: std.array_list.Managed(Place).init(client.allocator),
        least_timeout: 0, failed_tries: 0, failures_since_timeout: 0,
        avoided: servers_mod.ServerSet.empty(), rcode_error_from: servers_mod.ServerSet.empty(),
        rcode_failovers: 0, last_error: err_mod.DnsFault.ETIMEOUT,
    }) catch {};
    if (client.servers.anyFailed()) {
        if (rnd := client.system.random()) { if (rnd % PROBE_ODDS == 0) probe(client, question, client.config.transport); }
    }
    send(client, question, null);
}
/// If it was lost, all that come later would have to wait for the timeout.
fn repeat(client: *auto, place: Place?) {
    if (p := place) {
        if (conn := client.connections.open.getPtr(p.socket)) {
            if (!unsafe { conn.transport == .udp && conn.room > 0 }) return;
            if (it := unsafe { conn.tries.getPtr(p.id) }) {
                if (unsafe { it.repeat_at <= client.now }) {
                    unsafe { it.repeat_at = client.now +| (client.now -| it.sent); }
                    const q_clone = unsafe { it.question.clone() };
                    const number = unsafe { it.deadline.number };
                    const ok = unsafe { conn.write(q_clone, p.id, number) };
                    let q_drop = q_clone;
                    q_drop.deinit();
                    if (!ok) { if (kv := client.connections.open.fetchRemove(p.socket)) fail(client, kv.value, null); }
                }
            }
        }
    }
}
fn probe(client: *auto, question: message.Question, transport: system_mod.Transport) {
    if (srv := client.servers.nextToProbe(client.now)) {
        const StepT = @TypeOf(client.steps.items[0]);
        client.steps.append(StepT{
            send: client_mod.SendStep{
                question: question.detached(),
                probed: client_mod.ProbedTarget{ server: srv, transport: transport },
            },
        }) catch {};
    }
}
pub fn send(client: *auto, move question: message.Question, probed: client_mod.ProbedTarget?) {
    if (held := sendOrHold(client, question, probed, true)) {
        if (probed == null) {
            client.connections.held_back.append(HeldBackEntry{ question: held, until: client.now +| MAX_HOLD }) catch {
                let h = held; h.deinit();
            };
        } else { let h = held; h.deinit(); }
    }
}
pub fn sendHeldBack(client: *auto) {
    client.takeSteps();
    while (client.connections.held_back.items.len > 0) {
        const entry = client.connections.held_back.orderedRemove(0);
        if (held := sendOrHold(client, entry.question, null, client.now < entry.until)) {
            client.connections.held_back.insert(0, HeldBackEntry{ question: held, until: entry.until }) catch {
                let h = held; h.deinit();
            };
            return;
        }
        client.takeSteps();
    }
}
/// Reading is what makes room.
pub fn makeRoom(client: *auto) {
    if (client.connections.held_back.items.len > 0) {
        readAndWrite(client, client.connections.full, READABLE);
        if (full := client.connections.open.getPtr(client.connections.full)) {
            if (unsafe { full.quiet_since <= client.now }) {
                const max_held = @TypeOf(client.system).DATAGRAMS_HELD;
                unsafe {
                    const next_room = full.room + GROWTH;
                    full.room = if (next_room < max_held) next_room else max_held;
                }
            }
        }
    }
}
/// Gives `question` back if there is no room.
fn sendOrHold(client: *auto, move question: message.Question, probed: client_mod.ProbedTarget?, can_wait: bool): message.Question? {
    if (client.connections.deadlines.items.len == 0) putOffCheck(client);
    const count = client.servers.len();
    const q_idx = client.queries.findIndex(question);
    let server_opt: (*servers_mod.Server!)? = null;
    let transport = client.config.transport;
    if (idx := q_idx) {
        const q = *client.queries.items_list.items[idx];
        const rnd = if (client.config.rotate) client.system.random() else null;
        const alternate = switch (q.last_error) {
            .ETIMEOUT, .EBADRESP => servers_mod.Alternate.equal,
            .ECONNREFUSED => servers_mod.Alternate.similar,
            else => servers_mod.Alternate.any,
        };
        server_opt = client.servers.choose(rnd, *q.avoided, alternate);
        transport = q.transport;
    } else if (pt := probed) {
        server_opt = client.servers.getPtr(pt.server);
        transport = pt.transport;
    } else {
        let q_drop = question;
        q_drop.deinit();
        return null;
    }
    if (server_opt == null) {
        const StepT = @TypeOf(client.steps.items[0]);
        client.steps.append(StepT{ end: client_mod.EndStep{ question: question, outcome: client_mod.Outcome{ fault: err_mod.DnsFault.ENOSERVER } } }) catch {};
        return null;
    }
    const server = server_opt.?;
    const has_many = client.connections.open.count() >= MANY_SOCKETS;
    const prev_sock = unsafe { server.socket(transport).* };
    let last_sock: usize? = null;
    if (ps := prev_sock) {
        if (c := client.connections.open.getPtr(ps)) {
            if (unsafe { c.server == server.id && c.transport == transport }) last_sock = ps;
        }
    }
    let chosen_sock: usize = 0;
    let use_existing = false;
    if (ls := last_sock) {
        if (c := client.connections.open.getPtr(ls)) {
            if (unsafe { c.canTakeMore() && (has_many || !c.is_retired) }) {
                chosen_sock = ls;
                use_existing = true;
            }
        }
    }
    if (!use_existing) {
        let local: std.net.Address? = null;
        const srv_addr = unsafe { server.address };
        if (srv_addr.any.family == std.posix.AF.INET) {
            if (v4 := client.local_v4) local = std.net.Address.initIp4(v4, 0);
        } else if (srv_addr.any.family == std.posix.AF.INET6) {
            if (v6 := client.local_v6) local = std.net.Address.initIp6(v6, 0, 0, 0);
        }
        const ConnT = Connection(@TypeOf(client.system).SocketType);
        const max_held = @TypeOf(client.system).DATAGRAMS_HELD;
        if (new_conn := ConnT.open(client.allocator, *client.system, transport, unsafe { server.* }, local, client.now, max_held)) {
            chosen_sock = new_conn.socket.id();
            client.connections.open.put(chosen_sock, new_conn) catch {};
        } else if (ls := last_sock) {
            if (c := client.connections.open.getPtr(ls)) {
                if (unsafe { c.canTakeMore() }) {
                    unsafe { c.renew(client.connections.last_try); }
                    chosen_sock = ls;
                } else {
                    client.servers.failed(unsafe { server.id }, err_mod.DnsFault.ECONNREFUSED, client.now);
                    retryLater(client, question, null, err_mod.DnsFault.ECONNREFUSED);
                    return null;
                }
            }
        } else {
            client.servers.failed(unsafe { server.id }, err_mod.DnsFault.ECONNREFUSED, client.now);
            retryLater(client, question, null, err_mod.DnsFault.ECONNREFUSED);
            return null;
        }
    }
    const conn = client.connections.open.getPtr(chosen_sock).?;
    let timeout = DEFAULT_TIMEOUT;
    if (avg := unsafe { server.latency.average(client.now) }) {
        timeout = avg *| u64(TIMEOUT_PER_LATENCY);
    } else if (cfg_t := client.config.timeout) { timeout = cfg_t; }
    if (timeout < MIN_TIMEOUT) timeout = MIN_TIMEOUT;
    let cap_timeout = MAX_TIMEOUT;
    if (mt := client.max_timeout) cap_timeout = mt;
    if (timeout > cap_timeout) timeout = cap_timeout;
    if (idx := q_idx) {
        const lt = client.queries.items_list.items[idx].least_timeout;
        client.queries.items_list.items[idx].least_timeout = 0;
        if (lt > timeout) timeout = lt;
    }
    if (unsafe { conn.room == 0 } && can_wait) {
        client.connections.full = chosen_sock;
        if (idx := q_idx) client.queries.items_list.items[idx].least_timeout = timeout;
        return question;
    }
    let chosen_id: MessageId? = null;
    if (idx := q_idx) {
        for (lp of client.queries.items_list.items[idx].late_tries.items) {
            if (lp.socket == chosen_sock) {
                let is_ours = false;
                if (t := unsafe { conn.tries.get(lp.id) }) is_ours = t.question.is(question);
                if (is_ours) { chosen_id = lp.id; break; }
            }
        }
    }
    while (chosen_id == null) {
        const rnd_id = client.system.random();
        if (rnd_id == null) {
            client.connections.idle.append(chosen_sock) catch {};
            const StepT = @TypeOf(client.steps.items[0]);
            client.steps.append(StepT{ end: client_mod.EndStep{ question: question, outcome: client_mod.Outcome{ fault: err_mod.DnsFault.ECONNREFUSED } } }) catch {};
            return null;
        }
        const cand_id = rnd_id.?;
        if (!unsafe { conn.tries.contains(cand_id) || conn.abandoned_ids.contains(cand_id) }) chosen_id = cand_id;
    }
    const id = chosen_id.?;
    client.connections.last_try += 1;
    const number = client.connections.last_try;
    if (!unsafe { conn.write(question, id, number) }) {
        if (kv := client.connections.open.fetchRemove(chosen_sock)) fail(client, kv.value, question);
        return null;
    }
    unsafe { server.socket(transport).* = chosen_sock; }
    let failed_tries: usize = 0;
    if (idx := q_idx) failed_tries = client.queries.items_list.items[idx].failed_tries;
    const raw_rounds = if (count > 0) failed_tries / count else 0;
    const rounds = if (raw_rounds < client.tries) raw_rounds else client.tries;
    timeout = backOff(timeout, client.max_timeout, rounds, *client.system);
    let overtime_until = client.now;
    if (idx := q_idx) {
        client.queries.items_list.items[idx].last_try = Place{ socket: chosen_sock, id: id };
        // An estimate is no reason to give up sooner than was asked for.
        if (failed_tries + 1 >= count * client.tries) {
            let asked: u64 = 0;
            if (cfg_t := client.config.timeout) asked = cfg_t;
            let max_last = MAX_LAST_TIMEOUT;
            if (mt := client.max_timeout) max_last = mt;
            if (asked > max_last) asked = max_last;
            overtime_until = client.now +| asked;
        }
    }
    const deadline = Deadline{ at: client.now +| timeout, number: number };
    insertDeadlineSorted(*client.connections.deadlines, deadline, Place{ socket: chosen_sock, id: id });
    const new_try = Try{
        question: question, sent: client.now, repeat_at: client.now +| REPEAT_DELAY,
        is_in_crowd: client.connections.deadlines.items.len > CROWD,
        deadline: deadline, state: State{ on_time: overtime_until },
    };
    unsafe { conn.tries.put(id, new_try) catch {}; }
    return null;
}
pub fn end(client: *auto, move question: message.Question, move outcome: client_mod.Outcome) {
    defer { let q = question; q.deinit(); let o = outcome; o.~init(); }
    const idx = client.queries.findIndex(question);
    if (idx == null) return;
    let query = client.queries.items_list.swapRemove(idx.?);
    if (query.late_tries.items.len > 0) {
        if (lt := query.last_try) query.late_tries.append(lt) catch {};
        client.connections.forget(question, query.late_tries.items);
    }
    // `resolve` gets the error response of the first server, so it must not find this in the cache.
    if (query.rcode_failovers == 0) {
        switch (outcome) {
            .ok => |msg| client.cache.insert(question, msg, client.now, client.system),
            .fault => {},
        }
    }
    for (purpose of query.waiting.items) client.finish(purpose, outcome.clone());
    query.waiting.clearRetainingCapacity();
    query.~init();
}
fn retryLater(client: *auto, move question: message.Question, avoided: servers_mod.ServerId?, fault: err_mod.DnsFault) {
    if (sid := avoided) {
        if (srv := client.servers.getPtr(sid)) {
            if (idx := client.queries.findIndex(question)) {
                client.queries.items_list.items[idx].avoided.insert(unsafe { srv.* });
            }
        }
    }
    const StepT = @TypeOf(client.steps.items[0]);
    client.steps.append(StepT{ retry: client_mod.RetryStep{ question: question, fault: fault } }) catch {};
}
pub fn retry(client: *auto, move question: message.Question, fault_opt: err_mod.DnsFault?) {
    const idx = client.queries.findIndex(question);
    if (idx == null) { let q = question; q.deinit(); return; }
    const q = *client.queries.items_list.items[idx.?];
    let fault = q.last_error;
    if (f := fault_opt) fault = f;
    q.last_error = fault;
    q.failed_tries += 1;
    if (fault == .ETIMEOUT) {
        q.failures_since_timeout = 0;
        q.avoided = q.rcode_error_from;
    } else { q.failures_since_timeout += 1; }
    q.finishWithoutIpv6(fault, *client.steps);
    if (q.waiting.items.len > 0
        && q.failed_tries < client.servers.len() * client.tries
        && q.failures_since_timeout < client.servers.len() * MAX_FAILURES_BEFORE_TIMEOUT)
    {
        if (client.servers.allFailed()) probe(client, question, q.transport);
        send(client, question, null);
    } else {
        if (fault == .ETIMEOUT || fault == .ECONNREFUSED) client.needs_reload = true;
        end(client, question, client_mod.Outcome{ fault: fault });
    }
}
/// After an error response, `lookup` asks another server as `getaddrinfo` does. Returns whether query goes on.
fn tryRcodeFailover(
    client: *auto, question: message.Question, response: message.Message, from_server: servers_mod.ServerId, state: State,
): bool {
    const fault_opt = response.rcodeError();
    const q_idx = client.queries.findIndex(question);
    const srv_opt = client.servers.getPtr(from_server);
    if (fault_opt == null || q_idx == null || srv_opt == null) return false;
    const fault = fault_opt.?;
    const q = *client.queries.items_list.items[q_idx.?];
    const srv = unsafe { srv_opt.?.* };
    q.rcode_error_from.insert(srv);
    q.avoided.insert(srv);
    let all_errored = true;
    for (s of client.servers.slice()) {
        if (!q.rcode_error_from.contains(s)) { all_errored = false; break; }
    }
    let has_addr_waiter = false;
    for (w of q.waiting.items) {
        switch (w) { .addresses => { has_addr_waiter = true; break; }, else => {} }
    }
    if (all_errored || q.failed_tries + 1 >= client.servers.len() * RCODE_FAILOVER_ROUNDS || !has_addr_waiter) { return false; }
    q.rcode_failovers += 1;
    const StepT = @TypeOf(client.steps.items[0]);
    let idx: usize = 0;
    while (idx < q.waiting.items.len) {
        switch (q.waiting.items[idx]) {
            .addresses => |ap| { unsafe { ap.lookup.recordRcodeFailover(ap.kind, question); } idx += 1; },
            else => {
                const other_purpose = q.waiting.orderedRemove(idx);
                client.steps.append(StepT{
                    finish: client_mod.FinishStep(@TypeOf(other_purpose)){
                        purpose: other_purpose, outcome: client_mod.Outcome{ ok: response.clone() },
                    },
                }) catch {};
            },
        }
    }
    // Otherwise another try is outstanding.
    if (!state.isLate()) {
        client.steps.append(StepT{ retry: client_mod.RetryStep{ question: question.clone(), fault: fault } }) catch {};
    }
    return true;
}
pub fn stopWaitingForIpv6(client: *auto, question: message.Question) {
    const idx = client.queries.findIndex(question);
    if (idx == null) return;
    const q = *client.queries.items_list.items[idx.?];
    const fault = q.last_error;
    const last_try = q.last_try;
    q.finishWithoutIpv6(fault, *client.steps);
    if (q.waiting.items.len == 0) {
        if (lt := last_try) {
            const arr: [1]Place = [ lt ];
            client.connections.forget(question, arr[0..1]);
        }
        end(client, question.clone(), client_mod.Outcome{ fault: fault });
    }
}
/// `next` is what it was about to take.
fn fail(client: *auto, move conn: auto, next: message.Question?) {
    const has_substitute = goBackFrom(client, conn);
    if (!has_substitute) client.servers.failed(conn.server, err_mod.DnsFault.ECONNREFUSED, client.now);
    const is_unproven = conn.transport == .tcp && conn.cleared_up_to == 0;
    const avoided: servers_mod.ServerId? = if (conn.is_second_chance || is_unproven) conn.server else null;
    let tries = client.connections.closeOne(conn);
    defer tries.deinit();
    const StepT = @TypeOf(client.steps.items[0]);
    for (t of tries.items) {
        if (has_substitute) {
            client.steps.append(StepT{ send: client_mod.SendStep{ question: t.question, probed: null } }) catch {};
        } else { retryLater(client, t.question, avoided, err_mod.DnsFault.ECONNREFUSED); }
    }
    if (nq := next) {
        if (has_substitute) {
            client.steps.append(StepT{ send: client_mod.SendStep{ question: nq, probed: null } }) catch {};
        } else { retryLater(client, nq, avoided, err_mod.DnsFault.ECONNREFUSED); }
    }
}
/// To the stream that was retired for this one. The server may have had no second one to give.
fn goBackFrom(client: *auto, failed: auto): bool {
    if (failed.transport == .udp || failed.cleared_up_to > 0 || failed.is_retired) return false;
    const last_try = client.connections.last_try;
    if (srv := client.servers.getPtr(failed.server)) {
        const retired = unsafe { srv.retired_tcp };
        const srv_id = unsafe { srv.id };
        if (old := client.connections.stream(retired, srv_id)) {
            if (unsafe { old.canTakeMore() }) {
                unsafe { old.is_retired = false; old.cleared_up_to = last_try; srv.socket(.tcp).* = retired; }
                return true;
            }
        }
    }
    return false;
}
/// It was retired, and has turned out to work. The one that took its place may have yet to.
fn goBackTo(client: *auto, old: *auto) {
    if (srv := client.servers.getPtr(old.server)) {
        const sock = unsafe { srv.socket(.tcp).* };
        const srv_id = unsafe { srv.id };
        if (new_c := client.connections.stream(sock, srv_id)) {
            if (unsafe { new_c.cleared_up_to > 0 }) return;
            unsafe { new_c.is_retired = true; srv.retired_tcp = sock; }
        }
        old.is_retired = false;
        unsafe { srv.socket(.tcp).* = old.socket.id(); }
    }
}
pub fn leaveRemovedServers(client: *auto) {
    for (*q of client.queries.items_list.items) {
        q.avoided = servers_mod.ServerSet.empty();
        q.rcode_error_from = servers_mod.ServerSet.empty();
    }
    let to_remove = std.array_list.Managed(system_mod.SocketId).init(client.allocator);
    defer to_remove.deinit();
    let iter = client.connections.open.iterator();
    while (entry := iter.next()) {
        if (client.servers.getPtr(unsafe { entry.value_ptr.server }) == null) {
            to_remove.append(unsafe { entry.key_ptr.* }) catch {};
        }
    }
    const ConnT = Connection(@TypeOf(client.system).SocketType);
    let left = std.array_list.Managed(ConnT).init(client.allocator);
    for (sid of to_remove.items) {
        if (kv := client.connections.open.fetchRemove(sid)) left.append(kv.value) catch {};
    }
    let tries = client.connections.closeList(left);
    defer tries.deinit();
    const StepT = @TypeOf(client.steps.items[0]);
    for (t of tries.items) {
        client.steps.append(StepT{ retry: client_mod.RetryStep{ question: t.question, fault: null } }) catch {};
    }
}
pub fn failAll(client: *auto, fault: err_mod.DnsFault) {
    const ConnT = Connection(@TypeOf(client.system).SocketType);
    let all_conns = std.array_list.Managed(ConnT).init(client.allocator);
    let keys = std.array_list.Managed(system_mod.SocketId).init(client.allocator);
    defer keys.deinit();
    let k_iter = client.connections.open.keyIterator();
    while (k := k_iter.next()) keys.append(unsafe { k.* }) catch {};
    for (sid of keys.items) {
        if (kv := client.connections.open.fetchRemove(sid)) all_conns.append(kv.value) catch {};
    }
    let tries = client.connections.closeList(all_conns);
    defer tries.deinit();
    const StepT = @TypeOf(client.steps.items[0]);
    for (t of tries.items) {
        client.steps.append(StepT{ end: client_mod.EndStep{ question: t.question, outcome: client_mod.Outcome{ fault: fault } } }) catch {};
    }
    while (client.connections.held_back.items.len > 0) {
        const hb = client.connections.held_back.orderedRemove(0);
        client.steps.append(StepT{ end: client_mod.EndStep{ question: hb.question, outcome: client_mod.Outcome{ fault: fault } } }) catch {};
    }
}
pub fn closeIdle(client: *auto) {
    while (client.connections.idle.items.len > 0) {
        const sid = client.connections.idle.orderedRemove(0);
        if (conn := client.connections.open.getPtr(sid)) {
            if (unsafe { conn.tries.count() == 0 }) {
                if (kv := client.connections.open.fetchRemove(sid)) {
                    let removed = kv.value;
                    removed.~init();
                }
            }
        }
    }
}
pub fn timeOut(client: *auto) {
    // Replies may be waiting for their turn in the event loop.
    let sockets = std.array_list.Managed(system_mod.SocketId).init(client.allocator);
    defer sockets.deinit();
    for (d of client.connections.deadlines.items) {
        if (d.deadline.at > client.now) break;
        sockets.append(d.place.socket) catch {};
    }
    if (sockets.items.len == 0) return;
    let iter = client.connections.open.iterator();
    while (entry := iter.next()) {
        if (unsafe { entry.value_ptr.transport == .tcp }) sockets.append(unsafe { entry.key_ptr.* }) catch {};
    }
    sortAndDedupSockets(*sockets);
    for (sid of sockets.items) readAndWrite(client, sid, READABLE);
    while (client.connections.deadlines.items.len > 0 && client.connections.deadlines.items[0].deadline.at <= client.now) {
        const first = client.connections.deadlines.orderedRemove(0);
        const sid = first.place.socket;
        const id = first.place.id;
        if (kv := client.connections.open.fetchRemove(sid)) {
            let conn = kv.value;
            if (t_kv := conn.tries.fetchRemove(id)) {
                if (kept := giveUpOn(client, conn, id, t_kv.value)) client.connections.open.put(sid, kept) catch {};
            } else { client.connections.open.put(sid, conn) catch {}; }
        }
        // It is still there if it went into overtime.
        repeat(client, Place{ socket: sid, id: id });
    }
}
/// Returns `connection` unless it has to make way for that of the retries.
fn giveUpOn(client: *auto, move conn_in: auto, id: MessageId, move it_in: Try): @TypeOf(conn_in)? {
    let conn = move conn_in;
    let it = move it_in;
    const place = Place{ socket: conn.socket.id(), id: id };
    const number = it.deadline.number;
    const is_suspect = !it.state.isOvertime() && number > conn.cleared_up_to;
    const loses_nothing = conn.transport == .tcp;
    if (!it.state.isOvertime()) client.servers.failed(conn.server, err_mod.DnsFault.ETIMEOUT, client.now);
    const q_idx = client.queries.findIndex(it.question);
    if (idx := q_idx) client.queries.items_list.items[idx].finishWithoutIpv6(err_mod.DnsFault.ETIMEOUT, *client.steps);
    let went_overtime = false;
    if (idx := q_idx) {
        switch (it.state) {
            .on_time => |overtime_until| {
                if (overtime_until > client.now && client.queries.items_list.items[idx].waiting.items.len > 0) {
                    client.queries.items_list.items[idx].failed_tries += 1;
                    it.state = .overtime;
                    it.deadline.at = overtime_until;
                    insertDeadlineSorted(*client.connections.deadlines, it.deadline, place);
                    conn.tries.put(id, it) catch {};
                    went_overtime = true;
                }
            },
            else => {},
        }
    }
    if (!went_overtime) {
        const StepT = @TypeOf(client.steps.items[0]);
        client.steps.append(StepT{ retry: client_mod.RetryStep{ question: it.question.clone(), fault: err_mod.DnsFault.ETIMEOUT } }) catch {};
        removeUnsentByNumber(*conn.unsent, number);
        conn.strays_left += 1;
        client.connections.recent_ids.insert(id);
        if (loses_nothing && q_idx != null) {
            const q = *client.queries.items_list.items[q_idx.?];
            let li: usize = 0;
            while (li < q.late_tries.items.len) {
                if (q.late_tries.items[li].socket == place.socket) { * = q.late_tries.orderedRemove(li); } else { li += 1; }
            }
            q.late_tries.append(place) catch {};
            it.state = .late;
            conn.tries.put(id, it) catch {};
        } else { it.~init(); }
    }
    if (!loses_nothing) {
        if (is_suspect) conn.is_retired = true;
    } else if (is_suspect) {
        // It stays open for the replies, and servers have few connections to give.
        if (srv := client.servers.getPtr(conn.server)) {
            const retired = unsafe { srv.retired_tcp };
            const srv_id = unsafe { srv.id };
            let other_retired = false;
            if (other := client.connections.stream(retired, srv_id)) other_retired = unsafe { other.is_retired };
            const is_stale = (client.now -| unsafe { srv.retired_tcp_at }) >= MAX_TIMEOUT;
            if (!other_retired || (is_stale && !conn.is_retired)) {
                unsafe { srv.retired_tcp_at = client.now; srv.retired_tcp = place.socket; }
                conn.is_retired = true;
            }
        }
    }
    if (!conn.is_retired || conn.tries.count() > 0) return conn;
    conn.~init();
    return null;
}
pub fn readAndWrite(client: *auto, socket: system_mod.SocketId, events: system_mod.Events) {
    const kv = client.connections.open.fetchRemove(socket);
    if (kv == null) return;
    let conn = kv.?.value;
    let has_failed = events.failed;
    if (!has_failed && events.readable && !readFromConnection(client, *conn)) has_failed = true;
    if (!has_failed && events.writable && !conn.flush()) has_failed = true;
    if (has_failed) {
        let has_non_late = false;
        let iter = conn.tries.valueIterator();
        while (t := iter.next()) {
            if (!unsafe { t.state.isLate() }) { has_non_late = true; break; }
        }
        if (has_non_late) { fail(client, conn, null); } else { conn.~init(); }
    } else {
        client.connections.idle.append(socket) catch {};
        client.connections.open.put(socket, conn) catch {};
    }
}
fn readFromConnection(client: *auto, conn: *auto): bool {
    let buffer = conn.input;
    conn.input = std.array_list.Managed(u8).init(client.allocator);
    let strays: usize = 0;
    let ok = true;
    while (strays < MAX_STRAYS_PER_READ && conn.tries.count() > 0 && !conn.is_connecting) {
        buffer.ensureUnusedCapacity(MAX_FRAME_LEN) catch {};
        switch (conn.socket.receive(*buffer)) {
            .ok => |sender| {
                if (conn.transport == .udp) {
                    let is_from_peer = false;
                    if (s := sender) is_from_peer = samePeer(s, conn.peer);
                    if (!is_from_peer || !receive(client, conn, buffer.items)) {
                        let accounted = false;
                        if (msg_id := message.idOf(buffer.items)) {
                            accounted = conn.abandoned_ids.remove(msg_id)
                                || client.connections.recent_ids.contains(msg_id)
                                || conn.tries.contains(msg_id);
                        }
                        if (!accounted) {
                            if (conn.strays_left == 0) { buffer.deinit(); return false; }
                            conn.strays_left -= 1;
                        }
                        strays += 1;
                    }
                    buffer.clearRetainingCapacity();
                    continue;
                }
                const is_drained = buffer.items.len < buffer.capacity;
                let rest: []const u8 = buffer.items;
                while (frame := message.takeFrame(*rest)) { if (!receive(client, conn, frame)) strays += 1; }
                const consumed = buffer.items.len - rest.len;
                if (consumed > 0) {
                    const rem = buffer.items.len - consumed;
                    if (rem > 0) std.mem.copyForwards(u8, buffer.items[0..rem], buffer.items[consumed..buffer.items.len]);
                    buffer.shrinkRetainingCapacity(rem);
                }
                if (is_drained) break;
            },
            .would_block => {
                if ((client.now -| conn.quiet_since) >= PAUSE) {
                    conn.room = @TypeOf(client.system).DATAGRAMS_HELD;
                    conn.quiet_since = client.now;
                }
                break;
            },
            .failed => {
                // Linux reports it before the datagrams that have arrived.
                if (conn.transport == .udp && ok) { ok = false; continue; }
                buffer.deinit();
                return false;
            },
        }
    }
    if (buffer.items.len > 0) {
        conn.input.deinit();
        conn.input = buffer;
    } else { buffer.deinit(); }
    return ok;
}
/// Returns whether `bytes` were the reply to a try.
fn receive(client: *auto, conn: *auto, bytes: []const u8): bool {
    const id_opt = message.idOf(bytes);
    if (id_opt == null) return false;
    const id = id_opt.?;
    const existing = conn.tries.getPtr(id);
    if (existing == null) return false;
    const transport = conn.transport;
    const rec_opt = message.Message.receive(client.allocator, bytes, unsafe { existing.?.question }, transport);
    if (rec_opt == null) return false;
    const received = rec_opt.?;
    const kv = conn.tries.fetchRemove(id).?;
    const it = kv.value;
    const took = client.now -| it.sent;
    if (transport == .tcp) {
        conn.cleared_up_to = client.connections.last_try;
        if (conn.is_retired) goBackTo(client, conn);
    } else {
        // Not worth the memory if each socket closes after one reply.
        if (conn.tries.count() > 0 || client.connections.recent_ids.count > 0) client.connections.recent_ids.insert(id);
        const max_held = @TypeOf(client.system).DATAGRAMS_HELD;
        const next_room = conn.room + 1;
        conn.room = if (next_room < max_held) next_room else max_held;
        if (client.now > conn.quiet_since) conn.quiet_since = client.now;
    }
    const is_malformed = switch (received) { .malformed => true, else => false };
    conn.is_second_chance = conn.is_second_chance && is_malformed;
    removeUnsentByNumber(*conn.unsent, it.deadline.number);
    removeDeadline(*client.connections.deadlines, it.deadline);
    const is_refusal = switch (received) { .reply => |m| m.isRefusal(), else => false };
    conn.refusals_in_a_row = if (is_refusal) conn.refusals_in_a_row + 1 else 0;
    let server_not_refusing = false;
    if (srv := client.servers.getPtr(conn.server)) server_not_refusing = unsafe { srv.refuses_until <= client.now };
    const may_be_overloaded = is_refusal && it.is_in_crowd && transport == .udp && server_not_refusing;
    const StepT = @TypeOf(client.steps.items[0]);
    switch (received) {
        .reply => |msg| {
            if (may_be_overloaded) {
                let m = msg; m.deinit();
                if (conn.refusals_in_a_row >= MANY_REFUSALS) {
                    conn.room = 0;
                    conn.quiet_since = client.now +| LONG_PAUSE;
                }
                retryLater(client, it.question, null, err_mod.DnsFault.EREFUSED);
                return true;
            }
            if (is_refusal) {
                if (srv := client.servers.getPtr(conn.server)) unsafe { srv.refuses_until = client.now +| REFUSAL_MEMORY; }
            }
            client.needs_reload = is_refusal;
            const rtt: u64? = if (msg.rcodeError() == null) took else null;
            client.servers.answered(conn.server, rtt, client.now);
            if (tryRcodeFailover(client, it.question, msg, conn.server, it.state)) {
                let q = it.question; q.deinit();
                let m = msg; m.deinit();
                return true;
            }
            if (!it.state.isLate()) {
                client.steps.append(StepT{ end: client_mod.EndStep{ question: it.question, outcome: client_mod.Outcome{ ok: msg } } }) catch {};
                return true;
            }
            // What becomes of the last try no longer counts.
            if (q_idx := client.queries.findIndex(it.question)) {
                if (lt := client.queries.items_list.items[q_idx].last_try) {
                    const arr: [1]Place = [ lt ];
                    client.connections.forget(it.question, arr[0..1]);
                }
            }
            client.steps.insert(0, StepT{ end: client_mod.EndStep{ question: it.question, outcome: client_mod.Outcome{ ok: msg } } }) catch {};
        },
        .truncated => {
            if (q_idx := client.queries.findIndex(it.question)) client.queries.items_list.items[q_idx].transport = .tcp;
            client.steps.append(StepT{ send: client_mod.SendStep{ question: it.question, probed: null } }) catch {};
        },
        .malformed => {
            if (it.state.isLate()) {
                let q = it.question; q.deinit();
            } else {
                client.servers.failed(conn.server, err_mod.DnsFault.EBADRESP, client.now);
                retryLater(client, it.question, conn.server, err_mod.DnsFault.EBADRESP);
            }
        },
    }
    return true;
}
/// `rounds` is how many times all servers have been tried.
fn backOff(timeout: u64, max_opt: u64?, rounds: usize, system: *auto): u64 {
    if (rounds == 0) return timeout;
    const timeout_ms = timeout / NS_PER_MS;
    const shift: u6 = if (rounds >= 63) 63 else @as(u6, @truncate(rounds));
    const doubled_ms = timeout_ms *| (@as(u64, 1) << shift);
    let capped = doubled_ms *| NS_PER_MS;
    let max_val = MAX_U64;
    if (m := max_opt) max_val = m;
    if (capped > max_val) capped = max_val;
    const capped_ms = capped / NS_PER_MS;
    let rnd: u16 = 0;
    if (r := system.random()) rnd = r;
    const jitter = @as(f32, @floatFromInt(rnd)) / 65535.0 * 0.5;
    const sub_ms = @as(u64, @intFromFloat(@as(f32, @floatFromInt(capped_ms)) * jitter));
    const result = (capped_ms -| sub_ms) *| NS_PER_MS;
    return if (result > timeout) result else timeout;
}
