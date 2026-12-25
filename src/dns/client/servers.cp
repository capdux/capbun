// Source: bun-v1.5.0 src/dns/client/servers.rs | Eco: standalone
// The name servers, and what is known about each.

const MAX_FAILURES: u8 = 16;
const RETRY_DELAY_NS: u64 = @as(u64, 5) * @as(u64, std.time.ns_per_s);
const PERIODS: [5]u64 = [ 60, 15 * 60, 60 * 60, 24 * 60 * 60, std.math.maxInt(u64) ];

pub type ServerId = u64;
pub type SocketId = usize;

pub const Transport = enum(u8) { udp = 0, tcp = 1 };
pub const Alternate = enum(u8) { equal = 0, similar = 1, any_server = 2 };

pub const DnsFault = enum(i32) {
    enodata = 1, eformerr = 2, eservfail = 3, enotfound = 4, enotimp = 5, erefused = 6,
    ebadquery = 7, ebadname = 8, ebadfamily = 9, ebadresp = 10, econnrefused = 11, etimeout = 12,
    enomem = 15, edestruction = 16, ebadstr = 17, ebadflags = 18, ebadhints = 20, ecancelled = 24,
    eservice = 25, enoserver = 26, eai_again = -3001,
};

pub const IpAddr = union(enum) {
    v4: [4]u8,
    v6: [16]u8,

    fn eql(other: IpAddr): bool {
        return switch (_) {
            .v4 a => switch (other) { .v4 b => std.mem.eql(u8, &a, &b), .v6 => false },
            .v6 a => switch (other) { .v6 b => std.mem.eql(u8, &a, &b), .v4 => false },
        };
    }
};

pub struct SocketAddr {
    ip: IpAddr,
    port: u16,
    scope_id: u32 = 0,

    fn sameEndpoint(other: SocketAddr): bool { return _.port == other.port && _.ip.eql(other.ip); }
    fn eql(other: SocketAddr): bool { return _.sameEndpoint(other) && _.scope_id == other.scope_id; }
    fn hasScopeId(): bool { return switch (_.ip) { .v4 => false, .v6 => _.scope_id != 0 }; }
}

// By position. Those that are 64 apart count as one.
pub struct ServerSet {
    bits: u64 = 0,

    fn contains(server: Server): bool {
        const shift: u6 = @intCast(server.position % 64);
        return ((_.bits >> shift) & 1) == 1;
    }

    fn insert(*_, server: Server) {
        const shift: u6 = @intCast(server.position % 64);
        _.bits |= @as(u64, 1) << shift;
    }
}

pub struct Samples {
    period: u64 = 0,
    total_ms: u64 = 0,
    count: u64 = 0,

    fn averageMs(period: u64): u64? {
        return if (_.period == period && _.count >= 3) _.total_ms / _.count else null;
    }
}

pub struct SamplePair { current: Samples = Samples{}, previous: Samples = Samples{} }

// How long a server took, in the current and the previous period of each length.
pub struct Latency {
    buckets: [5]SamplePair = [ SamplePair{}, SamplePair{}, SamplePair{}, SamplePair{}, SamplePair{} ],

    fn record(*_, took_ns: u64, now_ns: u64) {
        const took_ms = @max(took_ns / std.time.ns_per_ms, @as(u64, 1));
        const now_secs = now_ns / std.time.ns_per_s;
        let i: usize = 0;
        while (i < PERIODS.len) : (i += 1) {
            const period = now_secs / PERIODS[i];
            if (_.buckets[i].current.period != period) {
                _.buckets[i].previous = _.buckets[i].current;
                _.buckets[i].current = Samples{ period: period, total_ms: 0, count: 0 };
            }
            _.buckets[i].current.total_ms += took_ms;
            _.buckets[i].current.count += 1;
        }
    }

    fn averageNs(now_ns: u64): u64? {
        const now_secs = now_ns / std.time.ns_per_s;
        let i: usize = 0;
        while (i < PERIODS.len) : (i += 1) {
            const period = now_secs / PERIODS[i];
            if (avg := _.buckets[i].current.averageMs(period)) return avg * std.time.ns_per_ms;
            if (avg := _.buckets[i].previous.averageMs(period -| 1)) return avg * std.time.ns_per_ms;
        }
        return null;
    }
}

pub struct Server {
    id: ServerId,
    address: SocketAddr,
    position: usize,
    failures: u8 = 0,
    last_failure: u64 = 0,
    last_error: DnsFault? = null,
    outage_ns: u64 = 0,
    retry_at_ns: u64 = 0,
    probe_at_ns: u64 = 0,
    udp: SocketId? = null,
    tcp: SocketId? = null,
    retired_tcp: SocketId? = null,
    retired_tcp_at_ns: u64 = 0,
    refuses_until_ns: u64 = 0,
    latency: Latency = Latency{},

    // Lower is better.
    fn rankLessThan(other: Server): bool {
        if (_.failures != other.failures) return _.failures < other.failures;
        if (_.last_failure != other.last_failure) return _.last_failure < other.last_failure;
        return _.position < other.position;
    }

    fn rankEql(other: Server): bool {
        return _.failures == other.failures && _.last_failure == other.last_failure && _.position == other.position;
    }

    fn getSocket(transport: Transport): SocketId? { return switch (transport) { .udp => _.udp, .tcp => _.tcp }; }
    fn setSocket(*_, transport: Transport, sock: SocketId?) { switch (transport) { .udp => _.udp = sock, .tcp => _.tcp = sock }; }
}

fn serverRankLessThan(_ctx: void, a: Server, b: Server): bool { * = _ctx; return a.rankLessThan(b); }

// Best first.
pub struct Servers {
    list: std.array_list.Managed(Server),
    last_id: ServerId = 0,
    last_failure: u64 = 0,
    probe_at_ns: u64 = 0,

    static fn init(allocator: std.mem.Allocator): Servers {
        return Servers{ list: std.array_list.Managed(Server).init(allocator) };
    }

    ~init() { _.list.deinit(); }

    fn len(): usize { return _.list.items.len; }
    fn slice(): []const Server { return _.list.items; }

    fn get(*_, id: ServerId): (*Server)? {
        for (*s of _.list.items) { if (s.id == id) return s; }
        return null;
    }

    // One that stays keeps its history. Returns whether any was added or removed.
    fn replace(*_, addresses: []const SocketAddr): bool {
        let old = std.array_list.Managed(Server).init(_.list.allocator);
        defer old.deinit();
        old.appendSlice(_.list.items) catch return false;
        _.list.clearRetainingCapacity();

        const prev_last_id = _.last_id;
        for (addr of addresses) {
            let duplicate = false;
            for (existing of _.list.items) {
                if (existing.address.sameEndpoint(addr)) { duplicate = true; break; }
            }
            if (duplicate) continue;

            const position = _.list.items.len;
            const has_scope = addr.hasScopeId();
            let reused: Server? = null;
            let idx: usize = 0;
            while (idx < old.items.len) : (idx += 1) {
                const candidate = old.items[idx];
                if (candidate.address.sameEndpoint(addr) && (!has_scope || candidate.address.eql(addr))) {
                    reused = old.orderedRemove(idx);
                    break;
                }
            }
            if (s := reused) {
                let kept = s;
                kept.position = position;
                _.list.append(kept) catch {};
            } else {
                _.last_id += 1;
                _.list.append(Server{ id: _.last_id, address: addr, position: position }) catch {};
            }
        }
        const empty_ctx: void = undefined;
        std.sort.pdq(Server, _.list.items, empty_ctx, serverRankLessThan);
        return _.last_id != prev_last_id || old.items.len > 0;
    }

    // The best, or with `random` one of the best. If avoided with no alternate, `avoided` is cleared.
    fn choose(*_, random: u16?, avoided: *ServerSet, alternate: Alternate): (*Server)? {
        if (_.list.items.len == 0) return null;
        const fewest = _.list.items[0].failures;
        let index: usize = 0;
        if (r := random) {
            let tied: usize = 0;
            while (tied < _.list.items.len && _.list.items[tied].failures == fewest) : (tied += 1) {}
            if (tied > 0) index = @as(usize, r) % tied;
        }
        if (avoided.contains(_.list.items[index])) {
            const best = _.list.items[index];
            const longest = best.outage_ns +| RETRY_DELAY_NS;
            let found_alt: usize? = null;
            let i: usize = 0;
            while (i < _.list.items.len) : (i += 1) {
                const cand = _.list.items[i];
                if (avoided.contains(cand)) continue;
                let ok = alternate == .any_server || cand.last_error == null;
                if (!ok && cand.last_error.? == .etimeout) {
                    if (cand.failures == fewest || (alternate == .similar && cand.outage_ns <= longest)) ok = true;
                }
                if (ok) { found_alt = i; break; }
            }
            if (alt_idx := found_alt) { index = alt_idx; } else { avoided.bits = 0; }
        }
        return &_.list.items[index];
    }

    fn anyFailed(): bool { return _.list.items.len > 0 && _.list.items[_.list.items.len - 1].failures > 0; }
    fn allFailed(): bool { return _.list.items.len > 0 && _.list.items[0].failures > 0; }

    // One that may have come back, other than the best.
    fn nextToProbe(*_, now_ns: u64): ServerId? {
        if (now_ns < _.probe_at_ns) return null;
        let min_due: u64? = null;
        for (s of _.list.items) {
            if (s.failures > 0) {
                const due = @max(s.retry_at_ns, s.probe_at_ns);
                min_due = if (cur := min_due) @min(cur, due) else due;
            }
        }
        _.probe_at_ns = min_due ?? 0;
        let i: usize = 1;
        while (i < _.list.items.len) : (i += 1) {
            if (_.list.items[i].failures > 0 && @max(_.list.items[i].retry_at_ns, _.list.items[i].probe_at_ns) <= now_ns) {
                _.list.items[i].probe_at_ns = now_ns +| RETRY_DELAY_NS;
                return _.list.items[i].id;
            }
        }
        return null;
    }

    fn failed(*_, id: ServerId, fault: DnsFault, now_ns: u64) {
        _.last_failure += 1;
        const number = _.last_failure;
        const retry_at = now_ns +| RETRY_DELAY_NS;
        let idx: usize = 0;
        while (idx < _.list.items.len) : (idx += 1) {
            if (_.list.items[idx].id == id) {
                const old_snap = _.list.items[idx];
                if (_.list.items[idx].failures > 0) {
                    _.list.items[idx].outage_ns +|= @min(RETRY_DELAY_NS, retry_at -| _.list.items[idx].retry_at_ns);
                }
                _.list.items[idx].failures = @min(MAX_FAILURES, _.list.items[idx].failures + 1);
                _.list.items[idx].last_failure = number;
                _.list.items[idx].last_error = fault;
                _.list.items[idx].retry_at_ns = retry_at;
                if (!_.list.items[idx].rankEql(old_snap)) _.reposition(idx);
                return;
            }
        }
    }

    fn answered(*_, id: ServerId, took_ns: u64?, now_ns: u64) {
        let idx: usize = 0;
        while (idx < _.list.items.len) : (idx += 1) {
            if (_.list.items[idx].id == id) {
                const old_snap = _.list.items[idx];
                _.list.items[idx].failures = 0;
                _.list.items[idx].last_failure = 0;
                _.list.items[idx].last_error = null;
                _.list.items[idx].outage_ns = 0;
                if (took := took_ns) _.list.items[idx].latency.record(took, now_ns);
                if (!_.list.items[idx].rankEql(old_snap)) _.reposition(idx);
                return;
            }
        }
    }

    fn reposition(*_, index: usize) {
        const server = _.list.orderedRemove(index);
        let target: usize = 0;
        while (target < _.list.items.len && _.list.items[target].rankLessThan(server)) : (target += 1) {}
        _.list.insert(target, server) catch {};
    }
}
