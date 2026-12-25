// Source: bun-v1.5.0 src/http/h2_client/PendingConnect.rs | Eco: decouple
// Placeholder for TLS connect in flight in CP language

import bun from "bun";
import HTTPContextMod from "../HTTPContext.zig";
pub const HTTPContextTLS = HTTPContextMod.NewHTTPContext(true);
const SSLConfig = bun.api.server.ServerConfig.SSLConfig;

export @root struct PendingConnect {
    pub const new = bun.TrivialNew(@This());

    hostname: string,
    port: u16,
    ssl_config: *SSLConfig? = null,
    verification: HTTPContextMod.PeerVerification = .none,
    host_header_hash: u64 = 0,
    pool_id: u64 = 0,
    waiters: std.array_list.Managed(*bun.http.HTTPClient) = std.array_list.Managed(*bun.http.HTTPClient).init(bun.default_allocator),

    fn matches(hostname: string, port: u16, ssl_config: *SSLConfig?, verification: HTTPContextMod.PeerVerification, host_header_hash: u64, pool_id: u64): bool {
        return _.pool_id == pool_id && _.port == port && _.ssl_config == ssl_config && verification.allows(_.verification) && _.host_header_hash == host_header_hash && bun.strings.eqlLong(_.hostname, hostname, true);
    }

    fn unregisterFrom(*_, ctx: *HTTPContextTLS) {
        const list = &ctx.pending_h2_connects;
        let i: usize = 0;
        while (i < list.items.len) {
            if (list.items[i] == _) {
                list.swapRemove(i);
                return;
            }
            i += 1;
        }
    }

    fn release(*_) {
        unsafe { bun.default_allocator.free(_.hostname); }
        _.waiters.deinit();
        bun.destroy(_);
    }

    fn deinit(*_) {
        _.release();
    }
}
