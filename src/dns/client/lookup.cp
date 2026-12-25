// Source: bun-v1.5.0 src/dns/client/lookup.rs | Eco: standalone
// getaddrinfo, gethostbyaddr and getnameinfo: requests that can take multiple queries or none.
import client_mod from "./client.cp";
import config_mod from "./config.cp";
import err_mod from "./error.cp";
import hosts_mod from "./hosts.cp";
import message from "./message.cp";
import name_mod from "./name.cp";
import sort_mod from "./sort.cp";
import system_mod from "./system.cp";
pub enum Family: u8 {
    unspecified,
    inet,
    inet6,
    fn includes(ip: std.net.Address): bool {
        return switch (_) {
            .unspecified => true,
            .inet => ip.any.family == std.posix.AF.INET,
            .inet6 => ip.any.family == std.posix.AF.INET6,
        };
    }
}
/// Shared by the queries for A and AAAA. The one that finishes last goes on with it.
pub fn AddressLookup(comptime R: type): type {
    return struct {
        allocator: std.mem.Allocator,
        ref_count: usize,
        request: R,
        host: std.array_list.Managed(u8),
        family: Family,
        sources: []const config_mod.Source,
        /// The names to ask for, last first.
        candidates: std.array_list.Managed(std.array_list.Managed(u8)),
        had_no_data: bool,
        /// The first that the search passed over. It leaves open whether there is an address.
        rcode_fault: err_mod.DnsFault?,
        found: std.array_list.Managed(message.Address),
        has_ipv4: bool,
        /// Of the query that finished first.
        other_fault: err_mod.DnsFault?,
        ipv4_had_rcode_failover: bool,
        /// The question for AAAA, once its query went to another server.
        ipv6_rcode_failover: message.Question?,
        ~init() {
            _.host.deinit();
            for (*cand of _.candidates.items) cand.deinit();
            _.candidates.deinit(); _.found.deinit();
            if (*q := _.ipv6_rcode_failover) q.deinit();
        }
        fn retain(*_) { _.ref_count += 1; }
        fn releaseIsLast(*_): bool {
            if (_.ref_count <= 1) { _.ref_count = 0; return true; }
            _.ref_count -= 1;
            return false;
        }
        /// Whether another try for AAAA is not worth waiting for after one ended with `fault`.
        fn canDoWithoutIpv6(fault: err_mod.DnsFault): bool {
            let other_not_found = false;
            if (ov := _.other_fault) other_not_found = ov == .ENOTFOUND;
            return (_.has_ipv4 || other_not_found) && !(_.ipv4_had_rcode_failover && isRcodeError(fault));
        }
        fn recordRcodeFailover(*_, kind: message.RecordType, question: message.Question) {
            if (kind == .A) { _.ipv4_had_rcode_failover = true; return; }
            if (*prev := _.ipv6_rcode_failover) prev.deinit();
            _.ipv6_rcode_failover = question.clone();
        }
        fn candidate(): []const u8 {
            if (_.candidates.items.len == 0) return "";
            return _.candidates.items[_.candidates.items.len - 1].items;
        }
    };
}
pub fn NameLookup(comptime R: type): type {
    return struct {
        request: R,
        ip: std.net.Address,
        /// Non-null if the name of the service is asked for too.
        port: u16?,
        sources: []const config_mod.Source,
    };
}
/// Whether `Message.rcodeError` returns it.
pub fn isRcodeError(fault: err_mod.DnsFault): bool {
    return switch (fault) {
        .ESERVFAIL, .EREFUSED, .ENOTIMP, .EFORMERR => true,
        else => false,
    };
}
fn containsByte(haystack: []const u8, needle: u8): bool {
    for (b of haystack) { if (b == needle) return true; }
    return false;
}
fn countByte(haystack: []const u8, needle: u8): usize {
    let total: usize = 0;
    for (b of haystack) { if (b == needle) total += 1; }
    return total;
}
fn parseStrictIp(host: []const u8): std.net.Address? {
    if (addr := std.net.Address.parseIp4(host, 0) catch null) return addr;
    if (addr := std.net.Address.parseIp6(host, 0) catch null) return addr;
    return null;
}
fn isShortFormIp(host: []const u8): bool {
    if (host.len == 0) return false;
    let dots: usize = 0;
    for (b of host) {
        if (b == '.') { dots += 1; } else if (b < '0' || b > '9') return false;
    }
    return dots > 0 && dots < 3;
}
/// An address is its own answer, whatever its family. One in a short form, such as `127.1`, has none.
pub fn answerWithoutQuery(allocator: std.mem.Allocator, host: []const u8): client_mod.Answer? {
    if (ip := parseStrictIp(host)) {
        let list = std.array_list.Managed(message.Address).init(allocator);
        list.append(message.Address{ ip: ip, ttl: 0 }) catch { list.deinit(); return null; };
        return client_mod.Answer{ ok: client_mod.Reply{ addresses: list } };
    }
    let wire_buf: [name_mod.MAX_LEN]u8 = undefined;
    let is_onion = false;
    if (encoded := name_mod.encode(host, *wire_buf)) is_onion = name_mod.isOnion(encoded);
    if (is_onion || isShortFormIp(host)) return client_mod.Answer{ fault: err_mod.DnsFault.ENOTFOUND };
    return null;
}
/// hostname(7)
fn hostAlias(allocator: std.mem.Allocator, host: []const u8, system: auto): std.array_list.Managed(u8)? {
    const path = system.variable(system_mod.Variable.host_aliases);
    if (path == null || containsByte(host, '.')) return null;
    const content = system.readFile(path.?);
    if (content == null) return null;
    let line_iter = std.mem.splitScalar(u8, content.?, '\n');
    while (line := line_iter.next()) {
        let fields = std.mem.tokenizeAny(u8, line, config_mod.WHITESPACE);
        if (first := fields.next()) {
            if (!std.ascii.eqlIgnoreCase(first, host)) continue;
            if (second := fields.next()) {
                if (name_mod.isHostname(second)) {
                    let out = std.array_list.Managed(u8).init(allocator);
                    out.appendSlice(second) catch { out.deinit(); return null; };
                    return out;
                }
            }
        }
    }
    return null;
}
fn cloneBytes(allocator: std.mem.Allocator, data: []const u8): std.array_list.Managed(u8) {
    let out = std.array_list.Managed(u8).init(allocator); out.appendSlice(data) catch {}; return out;
}
/// Last first.
fn searchList(allocator: std.mem.Allocator, host: []const u8, cfg: config_mod.Config): std.array_list.Managed(std.array_list.Managed(u8)) {
    let out = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    if (host.len > 0 && host[host.len - 1] == '.') {
        out.append(cloneBytes(allocator, host)) catch {};
        return out;
    }
    const try_as_is_last = countByte(host, '.') >= cfg.ndots;
    if (!try_as_is_last) out.append(cloneBytes(allocator, host)) catch {};
    let idx = cfg.domains.items.len;
    while (idx > 0) {
        idx -= 1;
        const domain = cfg.domains.items[idx];
        let joined = std.array_list.Managed(u8).init(allocator);
        joined.appendSlice(host) catch {};
        joined.append('.') catch {};
        joined.appendSlice(domain) catch {};
        if (name_mod.canEncode(joined.items)) {
            out.append(joined) catch { joined.deinit(); };
        } else { joined.deinit(); }
    }
    if (try_as_is_last) out.append(cloneBytes(allocator, host)) catch {};
    return out;
}
fn hexDigit(nibble: u8): u8 { return if (nibble < 10) '0' + nibble else 'a' + (nibble - 10); }
/// RFC 1035 §3.5, RFC 3596 §2.5
pub fn reverseName(allocator: std.mem.Allocator, ip: std.net.Address): std.array_list.Managed(u8) {
    let out = std.array_list.Managed(u8).init(allocator);
    out.ensureTotalCapacity(72) catch {};
    if (ip.any.family == std.posix.AF.INET) {
        const octets = @as([4]u8, @bitCast(ip.in.sa.addr));
        let buf: [32]u8 = undefined;
        const text = std.fmt.bufPrint(*buf, "{d}.{d}.{d}.{d}.in-addr.arpa", .{ octets[3], octets[2], octets[1], octets[0] }) catch "";
        out.appendSlice(text) catch {};
    } else if (ip.any.family == std.posix.AF.INET6) {
        const octets = ip.in6.sa.addr;
        let idx: usize = 16;
        while (idx > 0) {
            idx -= 1;
            const octet = octets[idx];
            const nibs: [4]u8 = [ hexDigit(octet & 15), '.', hexDigit(octet >> 4), '.' ];
            out.appendSlice(nibs[0..4]) catch {};
        }
        out.appendSlice("ip6.arpa") catch {};
    }
    return out;
}
fn hostsTable(client: *auto): *const hosts_mod.Table { return client.hosts.current(client.config.hosts_path, client.system); }
/// Best first.
pub fn lookup(client: *auto, host: []const u8, family: Family, move request: auto): @TypeOf(client.answers) {
    client.beginRequest();
    if (ans := answerWithoutQuery(client.allocator, host)) {
        client.answer(request, ans);
        return client.endCall();
    }
    let candidates = std.array_list.Managed(std.array_list.Managed(u8)).init(client.allocator);
    if (alias := hostAlias(client.allocator, host, *client.system)) {
        candidates.append(alias) catch {};
    } else {
        candidates.deinit();
        candidates = searchList(client.allocator, host, client.config);
    }
    const R = @TypeOf(request);
    let state = AddressLookup(R){
        allocator: client.allocator, ref_count: 0, request: request, host: cloneBytes(client.allocator, host),
        family: family, sources: client.config.sources, candidates: candidates, had_no_data: false,
        rcode_fault: null, found: std.array_list.Managed(message.Address).init(client.allocator),
        has_ipv4: false, other_fault: null, ipv4_had_rcode_failover: false, ipv6_rcode_failover: null,
    };
    lookForAddresses(client, state, err_mod.DnsFault.ENOTFOUND);
    return client.endCall();
}
fn finishAddressFault(client: *auto, move state_in: auto, fault: err_mod.DnsFault) {
    let state = move state_in;
    const req = state.request;
    state.~init();
    client.answer(req, client_mod.Answer{ fault: fault });
}
/// `fault` is the answer if there is nowhere left to look.
fn lookForAddresses(client: *auto, move state_in: auto, fault: err_mod.DnsFault) {
    let state = move state_in;
    while (state.sources.len > 0) {
        const source = state.sources[0];
        const rest = state.sources[1..];
        if (source == .hosts) {
            const listed = hostsTable(client).addresses(state.host.items);
            let found = std.array_list.Managed(message.Address).init(client.allocator);
            for (ip of listed) { if (state.family.includes(ip)) found.append(message.Address{ ip: ip, ttl: 0 }) catch {}; }
            if (found.items.len > 0) {
                const req = state.request; state.~init();
                answerAddresses(client, req, found);
                return;
            }
            found.deinit();
        } else if (state.candidates.items.len > 0) {
            const LookupT = @TypeOf(state);
            const ptr: *LookupT! = unsafe {
                const boxed = client.allocator.create(LookupT) catch { finishAddressFault(client, state, err_mod.DnsFault.ENOMEM); return; };
                boxed.* = state;
                boxed
            };
            if (state.family != .inet6) askForAddresses(client, ptr, message.RecordType.A);
            if (state.family != .inet) askForAddresses(client, ptr, message.RecordType.AAAA);
            return;
        }
        state.sources = rest;
    }
    finishAddressFault(client, state, fault);
}
fn answerAddresses(client: *auto, move request: auto, move found_in: std.array_list.Managed(message.Address)) {
    let found = found_in;
    sort_mod.sort(found.items, *client.system);
    client.answer(request, client_mod.Answer{ ok: client_mod.Reply{ addresses: found } });
}
fn askForAddresses(client: *auto, lookup_ptr: auto, kind: message.RecordType) {
    const R = @TypeOf(lookup_ptr.request);
    unsafe { lookup_ptr.retain(); }
    const purpose = client_mod.Purpose(R){ addresses: client_mod.AddressPurpose(R){ lookup: lookup_ptr, kind: kind } };
    client.ask(unsafe { lookup_ptr.candidate() }, kind, purpose);
}
pub fn gotAddresses(client: *auto, lookup_ptr: auto, kind: message.RecordType, move outcome: client_mod.Outcome) {
    let fault = err_mod.DnsFault.ENODATA;
    switch (outcome) {
        .ok => |msg| switch (msg.intoRecords()) {
            .ok => |recs| {
                defer recs.deinit();
                let iter = recs.addresses();
                while (addr := iter.next()) {
                    unsafe {
                        lookup_ptr.found.append(addr) catch {};
                        if (addr.ip.any.family == std.posix.AF.INET) lookup_ptr.has_ipv4 = true;
                    }
                }
            },
            .fault => |f| { fault = f; },
        },
        .fault => |f| { fault = f; },
    }
    const other_fault = unsafe { lookup_ptr.other_fault };
    unsafe { lookup_ptr.other_fault = fault; }
    // As if this reply had come before the error response to AAAA, which then gets no other try.
    const ipv6_q = unsafe { const q = lookup_ptr.ipv6_rcode_failover; lookup_ptr.ipv6_rcode_failover = null; q };
    const ipv4_failover = unsafe { lookup_ptr.ipv4_had_rcode_failover };
    if (q := ipv6_q) {
        if (!ipv4_failover) client.stopWaitingForIpv6(q);
        let q_mut = q;
        q_mut.deinit();
    }
    if (!unsafe { lookup_ptr.releaseIsLast() }) return;
    let state = unsafe { const val = lookup_ptr.*; client.allocator.destroy(lookup_ptr); val };
    if (fault == .ECANCELLED || fault == .EDESTRUCTION) { finishAddressFault(client, state, fault); return; }
    if (state.found.items.len > 0) {
        const found = state.found;
        state.found = std.array_list.Managed(message.Address).init(client.allocator);
        const req = state.request; state.~init();
        answerAddresses(client, req, found);
        return;
    }
    let other = fault;
    if (ov := other_fault) other = ov;
    const a_err = if (kind == .A) fault else other;
    const aaaa_err = if (kind == .A) other else fault;
    if (a_err == .ENODATA || aaaa_err == .ENODATA) state.had_no_data = true;
    let combined = a_err;
    if (a_err == .ENODATA && isRcodeError(aaaa_err)) {
        if (state.rcode_fault == null) state.rcode_fault = aaaa_err;
        combined = .ENODATA;
    } else if (isRcodeError(a_err) && (aaaa_err == .ENOTFOUND || aaaa_err == .ENODATA)) {
        if (state.rcode_fault == null) state.rcode_fault = a_err;
        combined = aaaa_err;
    } else if (a_err == .ENODATA) { combined = aaaa_err; }
    const goes_on = switch (combined) {
        .ENOTFOUND, .ENODATA => true,
        // systemd-resolved refuses a single label: https://github.com/c-ares/c-ares/issues/852
        .ESERVFAIL, .EREFUSED => !containsByte(state.candidate(), '.'),
        else => false,
    };
    if (!goes_on) { finishAddressFault(client, state, combined); return; }
    if (state.candidates.items.len > 0) { let popped = state.candidates.pop(); popped.deinit(); }
    state.other_fault = null; state.ipv4_had_rcode_failover = false;
    let fallback = if (state.had_no_data) err_mod.DnsFault.ENODATA else combined;
    if (rf := state.rcode_fault) fallback = rf;
    lookForAddresses(client, state, fallback);
}
/// From the hosts file, it is the aliases as in Node.js, or else the canonical name.
pub fn reverse(client: *auto, ip: std.net.Address, move request: auto): @TypeOf(client.answers) { return lookupNames(client, ip, null, request); }
pub fn nameInfoLookup(client: *auto, ip: std.net.Address, port: u16, move request: auto): @TypeOf(client.answers) { return lookupNames(client, ip, port, request); }
fn lookupNames(client: *auto, ip: std.net.Address, port: u16?, move request: auto): @TypeOf(client.answers) {
    client.beginRequest();
    const R = @TypeOf(request);
    const state = NameLookup(R){ request: request, ip: ip, port: port, sources: client.config.sources };
    lookForNames(client, state, err_mod.DnsFault.ENOTFOUND);
    return client.endCall();
}
/// `fault` is the answer if there is nowhere left to look.
fn lookForNames(client: *auto, move state_in: auto, fault: err_mod.DnsFault) {
    let state = state_in;
    while (state.sources.len > 0) {
        const source = state.sources[0];
        state.sources = state.sources[1..];
        if (source == .dns) {
            let rev = reverseName(client.allocator, state.ip);
            defer rev.deinit();
            const R = @TypeOf(state.request);
            client.ask(rev.items, message.RecordType.PTR, client_mod.Purpose(R){ names: state });
            return;
        }
        const host_names = hostsTable(client).names(state.ip);
        if (host_names.len > 0) {
            const canonical = host_names[0];
            const aliases = host_names[1..];
            if (port := state.port) {
                const reply = nameInfo(client.allocator, cloneBytes(client.allocator, canonical), port, *client.system);
                client.answer(state.request, client_mod.Answer{ ok: reply });
                return;
            }
            let list = std.array_list.Managed(std.array_list.Managed(u8)).init(client.allocator);
            if (aliases.len == 0) {
                list.append(cloneBytes(client.allocator, canonical)) catch {};
            } else {
                for (a of aliases) list.append(cloneBytes(client.allocator, a)) catch {};
            }
            client.answer(state.request, client_mod.Answer{ ok: client_mod.Reply{ names: list } });
            return;
        }
    }
    client.answer(state.request, client_mod.Answer{ fault: fault });
}
pub fn gotNames(client: *auto, move state: auto, move outcome: client_mod.Outcome) {
    let has_answers = false;
    let recs_opt: message.Records? = null;
    let err_val = err_mod.DnsFault.ENOTFOUND;
    switch (outcome) {
        .ok => |msg| {
            has_answers = msg.hasAnswers();
            switch (msg.intoRecords()) {
                .ok => |recs| { recs_opt = recs; },
                .fault => |f| { err_val = f; },
            }
        },
        .fault => |f| { err_val = f; },
    }
    if (recs_opt == null) {
        if (err_val == .ECANCELLED || err_val == .EDESTRUCTION) { client.answer(state.request, client_mod.Answer{ fault: err_val }); return; }
        lookForNames(client, state, if (err_val == .ENODATA && has_answers) err_val else err_mod.DnsFault.ENOTFOUND);
        return;
    }
    let recs = recs_opt.?;
    defer recs.deinit();
    let hosts = std.array_list.Managed(std.array_list.Managed(u8)).init(client.allocator);
    let iter = recs.of(message.RecordType.PTR);
    while (rec := iter.next()) {
        switch (rec) {
            .name => |n| {
                if (n.isHostname()) {
                    let text = std.array_list.Managed(u8).init(client.allocator);
                    n.writeTo(*text);
                    if (text.items.len > 0) { hosts.append(text) catch { text.deinit(); }; } else { text.deinit(); }
                }
            },
            else => {},
        }
    }
    if (port := state.port) {
        if (hosts.items.len > 0) {
            const host = hosts.pop();
            for (*rem of hosts.items) rem.deinit();
            hosts.deinit();
            client.answer(state.request, client_mod.Answer{ ok: nameInfo(client.allocator, host, port, *client.system) });
            return;
        }
        hosts.deinit(); lookForNames(client, state, err_mod.DnsFault.ENOTFOUND);
    } else if (hosts.items.len > 0) {
        client.answer(state.request, client_mod.Answer{ ok: client_mod.Reply{ names: hosts } });
    } else { hosts.deinit(); lookForNames(client, state, err_mod.DnsFault.ENOTFOUND); }
}
fn nameInfo(allocator: std.mem.Allocator, move host: std.array_list.Managed(u8), port: u16, system: auto): client_mod.Reply {
    let service: std.array_list.Managed(u8)? = null;
    if (port != 0) {
        if (svc := system.serviceName(port)) {
            service = cloneBytes(allocator, svc);
        } else {
            let buf: [8]u8 = undefined;
            const digits = std.fmt.bufPrint(*buf, "{d}", .{port}) catch "";
            service = cloneBytes(allocator, digits);
        }
    }
    return client_mod.Reply{ name_info: client_mod.NameInfoReply{ host: host, service: service } };
}
