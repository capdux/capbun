// Source: bun-v1.5.0 src/dns/client/client.rs | Eco: standalone
// Core DNS stub resolver client state machine.
import cache_mod from "./cache.cp";
import config_mod from "./config.cp";
import err_mod from "./error.cp";
import hosts_mod from "./hosts.cp";
import lookup_mod from "./lookup.cp";
import message from "./message.cp";
import servers_mod from "./servers.cp";
import system_mod from "./system.cp";
import transport_mod from "./transport.cp";
pub const NS_PER_MS: u64 = 1_000_000;
pub const NS_PER_SEC: u64 = 1_000_000_000;
/// The least time between reloads once the system names a server: reading config can take long.
const RELOAD_INTERVAL: u64 = 5 * NS_PER_SEC;
pub struct IpAddrSpec { ip: std.net.Address, port: u16 }
pub struct Options {
    /// Of the first try at a server that has yet to show how long it takes. null: system default.
    timeout: u64?,
    /// Of any try.
    max_timeout: u64?,
    /// For each server.
    tries: u32,
}
pub struct NameInfoReply {
    host: std.array_list.Managed(u8),
    /// null for port 0.
    service: std.array_list.Managed(u8)?,
    ~init() {
        _.host.deinit();
        if (*svc := _.service) svc.deinit();
    }
}
pub union(enum) Reply {
    records: message.Records,
    addresses: std.array_list.Managed(message.Address),
    names: std.array_list.Managed(std.array_list.Managed(u8)),
    name_info: NameInfoReply,
    ~init() {
        switch (_) {
            .records => |*r| r.deinit(),
            .addresses => |*addrs| addrs.deinit(),
            .names => |*list| { for (*item of list.items) item.deinit(); list.deinit(); },
            .name_info => |*info| info.~init(),
        }
    }
}
pub union(enum) Answer {
    ok: Reply,
    fault: err_mod.DnsFault,
    ~init() {
        switch (_) {
            .ok => |*reply| reply.~init(),
            .fault => {},
        }
    }
}
pub fn AnswerEntry(comptime R: type): type {
    return struct {
        request: R,
        answer: Answer,
        ~init() { _.answer.~init(); }
    };
}
pub fn Answers(comptime R: type): type { return std.array_list.Managed(AnswerEntry(R)); }
pub struct ProbedTarget { server: servers_mod.ServerId, transport: system_mod.Transport }
pub fn AddressPurpose(comptime R: type): type {
    return struct { lookup: *lookup_mod.AddressLookup(R)!, kind: message.RecordType };
}
/// What a question is asked for.
pub fn Purpose(comptime R: type): type {
    return union(enum) {
        records: R,
        addresses: AddressPurpose(R),
        names: lookup_mod.NameLookup(R),
    };
}
pub union(enum) Outcome {
    ok: message.Message,
    fault: err_mod.DnsFault,
    fn clone(): Outcome {
        return switch (_) {
            .ok => |msg| Outcome{ ok: msg.clone() },
            .fault => |f| Outcome{ fault: f },
        };
    }
    ~init() {
        switch (_) {
            .ok => |*msg| msg.deinit(),
            .fault => {},
        }
    }
}
pub struct SendStep { question: message.Question, probed: ProbedTarget? }
pub struct RetryStep { question: message.Question, fault: err_mod.DnsFault? }
pub struct EndStep { question: message.Question, outcome: Outcome }
pub fn FinishStep(comptime R: type): type { return struct { purpose: Purpose(R), outcome: Outcome }; }
/// What waits until the sockets and the deadlines have been gone through.
pub fn Step(comptime R: type): type {
    return union(enum) {
        send: SendStep,
        retry: RetryStep,
        end: EndStep,
        finish: FinishStep(R),
    };
}
fn loadConfig(system: *auto, timeout: u64?): config_mod.Config {
    let cfg = config_mod.Config.load(system);
    let chosen = cfg.timeout;
    if (t := timeout) chosen = t;
    if (v := chosen) cfg.timeout = if (v > transport_mod.MIN_TIMEOUT) v else transport_mod.MIN_TIMEOUT;
    return cfg;
}
/// A request carries an `R`, which comes back with its answer.
pub fn Client(comptime S: type, comptime R: type): type {
    return struct {
        allocator: std.mem.Allocator,
        system: S,
        config: config_mod.Config,
        /// Until `setServers`.
        uses_system_servers: bool,
        /// The last query timed out or was refused. The machine may have moved to another network.
        needs_reload: bool,
        reload_at: u64,
        timeout_option: u64?,
        max_timeout: u64?,
        tries: usize,
        servers: servers_mod.Servers,
        local_v4: ([4]u8)?,
        local_v6: ([16]u8)?,
        /// Of the hashes of questions.
        seed: u64,
        cache: cache_mod.Cache,
        hosts: hosts_mod.Hosts,
        queries: transport_mod.Queries(R),
        connections: transport_mod.Connections(S.SocketType),
        /// When the current call started.
        now: u64,
        /// Empty between calls, as is `answers`.
        steps: std.array_list.Managed(Step(R)),
        answers: Answers(R),
        static fn create(allocator: std.mem.Allocator, move sys: S, options: Options): @This() {
            let system = sys;
            let cfg = loadConfig(*system, options.timeout);
            let srvs = servers_mod.Servers.init(allocator);
            * = srvs.replaceFromSlice(cfg.takeServers());
            let seed: u64 = 0;
            let has_rand = true;
            let i: usize = 0;
            while (i < 4) : (i += 1) {
                if (rnd := system.random()) {
                    seed = (seed << 16) | u64(rnd);
                } else {
                    has_rand = false;
                    break;
                }
            }
            if (!has_rand) seed = system.now();
            return @This(){
                allocator: allocator, system: system, config: cfg,
                uses_system_servers: true, needs_reload: false, reload_at: 0,
                timeout_option: options.timeout, max_timeout: options.max_timeout,
                tries: usize(options.tries), servers: srvs, local_v4: null, local_v6: null,
                seed: seed, cache: cache_mod.Cache.init(allocator), hosts: hosts_mod.Hosts.init(allocator),
                queries: transport_mod.Queries(R).init(allocator),
                connections: transport_mod.Connections(S.SocketType).init(allocator),
                now: 0, steps: std.array_list.Managed(Step(R)).init(allocator), answers: Answers(R).init(allocator),
            };
        }
        ~init() {
            _.config.deinit(); _.servers.deinit(); _.cache.deinit(); _.hosts.deinit();
            _.queries.deinit(); _.connections.~init(); _.steps.deinit();
            for (*entry of _.answers.items) entry.~init();
            _.answers.deinit();
        }
        /// Whether one is still to be answered.
        fn hasRequests(): bool { return _.queries.count() > 0; }
        /// Best first.
        fn serverList(): []const servers_mod.Server { return _.servers.slice(); }
        /// Whether `lookup` may send a query, and neither system nor `setServers` named a server.
        fn usesDefaultServerFor(host: []const u8): bool {
            if (!_.uses_system_servers || _.config.has_nameserver) return false;
            let ans = lookup_mod.answerWithoutQuery(_.allocator, host);
            if (*a := ans) { a.~init(); return false; }
            return true;
        }
        /// Port 0 is the default one.
        fn setServers(*_, addrs: []const IpAddrSpec): Answers(R) {
            _.uses_system_servers = false;
            _.beginCall();
            let resolved = std.array_list.Managed(std.net.Address).init(_.allocator);
            defer resolved.deinit();
            for (spec of addrs) {
                let addr = spec.ip;
                addr.setPort(config_mod.portOrDefault(spec.port));
                resolved.append(addr) catch {};
            }
            * = _.servers.replaceFromSlice(resolved.items);
            _.cache.deinit();
            _.cache = cache_mod.Cache.init(_.allocator);
            transport_mod.leaveRemovedServers(_);
            transport_mod.sendHeldBack(_);
            return _.endCall();
        }
        /// What new sockets of the family of `ip` are bound to.
        fn setLocalIp(*_, ip: std.net.Address) {
            _.cache.deinit();
            _.cache = cache_mod.Cache.init(_.allocator);
            if (ip.any.family == std.posix.AF.INET) {
                const bytes = @as([4]u8, @bitCast(ip.in.sa.addr));
                const is_zero = bytes[0] == 0 && bytes[1] == 0 && bytes[2] == 0 && bytes[3] == 0;
                _.local_v4 = if (is_zero) null else bytes;
            } else if (ip.any.family == std.posix.AF.INET6) {
                const bytes = ip.in6.sa.addr;
                let is_zero = true;
                for (b of bytes) {
                    if (b != 0) { is_zero = false; break; }
                }
                _.local_v6 = if (is_zero) null else bytes;
            }
        }
        /// Asks for `name` as it is: no hosts file, no search list.
        fn resolve(*_, kind: message.RecordType, name: []const u8, move request: R): Answers(R) {
            _.beginRequest();
            _.ask(name, kind, Purpose(R){ records: request });
            return _.endCall();
        }
        fn process(*_, socket: system_mod.SocketId, events: system_mod.Events): Answers(R) {
            _.beginCall();
            transport_mod.readAndWrite(_, socket, events);
            transport_mod.timeOut(_);
            transport_mod.sendHeldBack(_);
            return _.endCall();
        }
        fn processTimeouts(*_): Answers(R) {
            _.beginCall();
            transport_mod.makeRoom(_);
            transport_mod.timeOutIfDue(_);
            transport_mod.sendHeldBack(_);
            return _.endCall();
        }
        fn cancel(*_): Answers(R) {
            _.beginCall();
            transport_mod.failAll(_, err_mod.DnsFault.ECANCELLED);
            return _.endCall();
        }
        fn close(move _): Answers(R) {
            let self_mut = move _;
            self_mut.beginCall();
            transport_mod.failAll(*self_mut, err_mod.DnsFault.EDESTRUCTION);
            const result = self_mut.endCall();
            self_mut.~init();
            return result;
        }
        fn nextCheck(): u64? { return transport_mod.nextCheck(_); }
        fn beginCall(*_) { _.now = _.system.now(); }
        fn beginRequest(*_) {
            _.beginCall();
            if (_.needs_reload && _.uses_system_servers && _.reload_at <= _.now) _.reload();
        }
        fn endCall(*_): Answers(R) {
            _.takeSteps();
            transport_mod.closeIdle(_);
            const out = _.answers;
            _.answers = Answers(R).init(_.allocator);
            return out;
        }
        /// Reload system config without ending outstanding queries.
        fn reload(*_) {
            _.needs_reload = false;
            let cfg = loadConfig(*_.system, _.timeout_option);
            if (cfg.has_nameserver) {
                if (_.servers.replaceFromSlice(cfg.takeServers())) {
                    _.cache.deinit();
                    _.cache = cache_mod.Cache.init(_.allocator);
                }
                transport_mod.leaveRemovedServers(_);
                _.config.deinit();
                _.config = cfg;
            } else if (_.config.has_nameserver) {
                cfg.deinit();
            } else {
                _.config.deinit();
                _.config = cfg;
                return;
            }
            _.reload_at = _.now +| RELOAD_INTERVAL;
        }
        fn takeSteps(*_) {
            while (_.steps.items.len > 0) {
                const step = _.steps.orderedRemove(0);
                switch (step) {
                    .send => |s| transport_mod.send(_, s.question, s.probed),
                    .retry => |r| transport_mod.retry(_, r.question, r.fault),
                    .end => |e| transport_mod.end(_, e.question, e.outcome),
                    .finish => |f| _.finish(f.purpose, f.outcome),
                }
            }
        }
        fn answer(*_, move request: R, move ans: Answer) {
            _.answers.append(AnswerEntry(R){ request: request, answer: ans }) catch {};
        }
        fn ask(*_, name: []const u8, kind: message.RecordType, move purpose: Purpose(R)) {
            const q_res = message.Question.init(_.allocator, name, kind, _.seed);
            const outcome = switch (q_res) {
                .ok => |question| blk: {
                    if (cached := _.cache.get(question, _.now, _.system)) break :blk Outcome{ ok: cached };
                    transport_mod.joinOrSend(_, question, purpose);
                    return;
                },
                .fault => |f| Outcome{ fault: f },
            };
            _.steps.append(Step(R){ finish: FinishStep(R){ purpose: purpose, outcome: outcome } }) catch {};
        }
        fn finish(*_, move purpose: Purpose(R), move outcome: Outcome) {
            switch (purpose) {
                .records => |request| {
                    const ans = switch (outcome) {
                        .ok => |msg| switch (msg.intoRecords()) {
                            .ok => |recs| Answer{ ok: Reply{ records: recs } },
                            .fault => |f| Answer{ fault: f },
                        },
                        .fault => |f| Answer{ fault: f },
                    };
                    _.answer(request, ans);
                },
                .addresses => |ap| lookup_mod.gotAddresses(_, ap.lookup, ap.kind, outcome),
                .names => |nl| lookup_mod.gotNames(_, nl, outcome),
            }
        }
    };
}
