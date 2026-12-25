// Source: bun-v1.5.0 src/websocket/handshake.rs | Eco: standalone
//! The opening handshake.

/// Negotiated permessage-deflate parameters (RFC 7692 §7.1).
pub struct Params {
    server_max_window_bits: u8 = 15,
    client_max_window_bits: u8 = 15,
    server_no_context_takeover: u8 = 0,
    client_no_context_takeover: u8 = 0,

    static const MAX_WINDOW_BITS: u8 = 15;
    static const MIN_WINDOW_BITS: u8 = 8;

    static fn initDefault(): Params { return Params{}; }
}

/// Of Sec-WebSocket-Accept (RFC 6455 §4.2.2).
pub fn computeAcceptValue(key: []const u8): [28]u8 {
    const WEBSOCKET_GUID: []const u8 = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    let hasher = std.crypto.hash.Sha1.init(.{});
    hasher.update(key);
    hasher.update(WEBSOCKET_GUID);
    let digest: [std.crypto.hash.Sha1.digest_length]u8 = undefined;
    hasher.final(&digest);
    let result: [28]u8 = undefined;
    * = std.base64.standard.Encoder.encode(&result, &digest);
    return result;
}

pub fn parseWindowBits(value: []const u8): u8? {
    let digits = value;
    if (digits.len >= 2 && digits[0] == '"' && digits[digits.len - 1] == '"') {
        digits = digits[1 .. digits.len - 1];
    }
    let bits: u8 = 0;
    if (digits.len == 1 && digits[0] >= '0' && digits[0] <= '9') {
        bits = digits[0] - '0';
    } else if (digits.len == 2 && digits[0] == '1' && digits[1] >= '0' && digits[1] <= '9') {
        bits = 10 + (digits[1] - '0');
    } else {
        return null;
    }
    if (bits >= Params.MIN_WINDOW_BITS && bits <= Params.MAX_WINDOW_BITS) return bits;
    return null;
}

/// Safari 15.0 to 15.3: https://github.com/uNetworking/uWebSockets/issues/1347
pub fn hasBrokenCompression(user_agent: []const u8): bool {
    const marker = " Version/15.";
    const pos = std.mem.indexOf(u8, user_agent, marker) ?? return false;
    const after = user_agent[pos + marker.len ..];
    const end = std.mem.indexOfScalar(u8, after, ' ') ?? return false;
    const minor = after[0..end];
    const rest = after[end..];
    if (minor.len == 0) return false;
    const last = minor[minor.len - 1];
    if (last < '0' || last > '3') return false;
    for (digit of minor[0 .. minor.len - 1]) {
        if (digit != '0') return false;
    }
    return std.mem.indexOf(u8, rest, " Safari/") != null;
}

struct Offer {
    server_no_context_takeover: bool = false,
    client_no_context_takeover: bool = false,
    server_max_window_bits: u8? = null,
    client_max_window_bits: u8? = null,

    /// `null` for another extension, and for an offer to decline (RFC 7692 §7.1).
    static fn parse(offer: []const u8): Offer? {
        let parts = std.mem.splitScalar(u8, offer, ';');
        const first_raw = parts.next() ?? return null;
        if (!std.mem.eql(u8, std.mem.trim(u8, first_raw, " \t"), "permessage-deflate")) {
            return null;
        }
        let parsed = Offer{};
        while (raw_part := parts.next()) {
            const part = std.mem.trim(u8, raw_part, " \t");
            let name = part;
            let bits: u8? = null;
            if (eq := std.mem.indexOfScalar(u8, part, '=')) {
                name = part[0..eq];
                bits = parseWindowBits(part[eq + 1 ..]) ?? return null;
            }
            if (std.mem.eql(u8, name, "server_no_context_takeover") && bits == null && !parsed.server_no_context_takeover) {
                parsed.server_no_context_takeover = true;
            } else if (std.mem.eql(u8, name, "client_no_context_takeover") && bits == null && !parsed.client_no_context_takeover) {
                parsed.client_no_context_takeover = true;
            } else if (std.mem.eql(u8, name, "server_max_window_bits") && bits != null && parsed.server_max_window_bits == null) {
                parsed.server_max_window_bits = bits;
            } else if (std.mem.eql(u8, name, "client_max_window_bits") && parsed.client_max_window_bits == null) {
                parsed.client_max_window_bits = bits ?? Params.MAX_WINDOW_BITS;
            } else {
                return null;
            }
        }
        return parsed;
    }
}

/// Result of `negotiateCompression`: negotiated parameters plus the Sec-WebSocket-Extensions header value.
pub struct NegotiatedCompression {
    params: Params,
    buf: [128]u8 = undefined,
    len: usize = 0,

    fn response(): []const u8 { return _.buf[0.._.len]; }

    fn appendSlice(*_, data: []const u8) {
        @memcpy(_.buf[_.len .. _.len + data.len], data);
        _.len += data.len;
    }

    fn appendParam(*_, name: []const u8, bits: u8?) {
        _.appendSlice(name);
        if (b := bits) {
            if (b >= 10) {
                _.buf[_.len] = '0' + (b / 10);
                _.buf[_.len + 1] = '0' + (b % 10);
                _.len += 2;
            } else {
                _.buf[_.len] = '0' + b;
                _.len += 1;
            }
        }
    }
}

/// Accepts the first offer that fits, and answers it. A window of 0 bits is no context takeover.
pub fn negotiateCompression(
    offers: []const u8,
    server_window_bits: u8,
    client_window_bits: u8,
): NegotiatedCompression? {
    const MAX: u8 = Params.MAX_WINDOW_BITS;
    let iter = std.mem.splitScalar(u8, offers, ',');
    while (raw_offer := iter.next()) {
        const offer = Offer.parse(raw_offer) ?? continue;
        let server: u8 = if (offer.server_no_context_takeover) 0 else server_window_bits;
        if (max := offer.server_max_window_bits) {
            if (server == 0 && max < MAX) continue;
            server = @min(server, max);
        }
        let client: u8 = if (offer.client_no_context_takeover) 0 else client_window_bits;
        if (max := offer.client_max_window_bits) {
            client = @min(client, max);
        } else if (client < MAX) {
            // Only a client that offered a limit may be given one.
            client = 0;
        }
        const params = Params{
            server_max_window_bits: if (server == 0) MAX else server,
            client_max_window_bits: if (client == 0) MAX else client,
            server_no_context_takeover: u8(@intFromBool(server == 0)),
            client_no_context_takeover: u8(@intFromBool(client == 0)),
        };
        let out = NegotiatedCompression{ params: params, buf: undefined, len: 0 };
        out.appendSlice("permessage-deflate");
        if (client == 0) {
            out.appendParam("; client_no_context_takeover", null);
        } else if (client < MAX) {
            out.appendParam("; client_max_window_bits=", client);
        }
        if (server == 0) out.appendParam("; server_no_context_takeover", null);
        if (offer.server_max_window_bits != null || params.server_max_window_bits < MAX) {
            out.appendParam("; server_max_window_bits=", params.server_max_window_bits);
        }
        return out;
    }
    return null;
}
