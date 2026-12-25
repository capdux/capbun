// Source: bun-v1.5.0 src/uws_sys/quic/PendingConnect.rs | Eco: decouple

import { Socket } from "./Socket.cp";

@c {
    fn us_quic_pending_connect_addrinfo(pc: *PendingConnect): *!;
    fn us_quic_pending_connect_resolved(pc: *PendingConnect): (*Socket)?;
    fn us_quic_pending_connect_cancel(pc: *PendingConnect);
}

export @opaque class PendingConnect {
    pub fn addrinfo(*_): *! {
        return us_quic_pending_connect_addrinfo(_);
    }
    pub fn resolved(*_): (*Socket)? {
        return us_quic_pending_connect_resolved(_);
    }
    pub fn cancel(*_) {
        us_quic_pending_connect_cancel(_);
    }
}

/// Owned handle for `us_quic_pending_connect_s`; cancelled on drop unless resolved.
pub struct OwnedPendingConnect {
    raw: (*PendingConnect)? = null,

    ~init() {
        if (pc := _.raw) {
            _.raw = null;
            us_quic_pending_connect_cancel(pc);
        }
    }

    static fn fromRaw(pc: *PendingConnect): OwnedPendingConnect {
        return OwnedPendingConnect{ raw: pc };
    }

    fn addrinfo(): *! {
        return us_quic_pending_connect_addrinfo(_.raw.?);
    }

    fn resolved(*_): (*Socket)? {
        if (pc := _.raw) {
            _.raw = null;
            return us_quic_pending_connect_resolved(pc);
        }
        return null;
    }
}
