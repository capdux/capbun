// Source: bun-v1.5.0 src/http/h3_client/callbacks.rs | Eco: decouple
// lsquic -> CP callbacks for the HTTP/3 client

import bun from "bun";
const quic = bun.uws.quic;

import * as AltSvc from "./AltSvc.cp";
import { ClientContext } from "./ClientContext.cp";
import { ClientSession } from "./ClientSession.cp";
import { Stream } from "./Stream.cp";
import * as encode from "./encode.cp";
import { isMalformedResponseField, isMalformedResponseValue } from "../h2_client/dispatch.cp";

export fn register(qctx: *quic.Context) {
    qctx.onHskDone(onHskDone);
    qctx.onGoaway(onGoaway);
    qctx.onClose(onConnClose);
    qctx.onStreamOpen(onStreamOpen);
    qctx.onStreamHeaders(onStreamHeaders);
    qctx.onStreamData(onStreamData);
    qctx.onStreamWritable(onStreamWritable);
    qctx.onStreamClose(onStreamClose);
}

@c pub fn onHskDone(qs: *quic.Socket, ok: i32) {
    if (session := qs.ext(ClientSession).*) {
        if (ok == 0) {
            session.markClosed();
            return;
        }
        session.handshake_done = true;
        let i: usize = 0;
        while (i < session.pending.items.len) : (i += 1) {
            qs.makeStream();
        }
    }
}

@c pub fn onGoaway(qs: *quic.Socket) {
    if (session := qs.ext(ClientSession).*) {
        session.markClosed();
    }
}

@c pub fn onConnClose(qs: *quic.Socket) {
    if (session := qs.ext(ClientSession).*) {
        session.markClosed();
        session.qsocket = null;

        let buf: [u8; 256] = [0; 256];
        * = qs.status(&buf);
        if (ctx := ClientContext.get()) ctx.unregister(session);
        if (!session.handshake_done && !session.isClosedByUs()) {
            AltSvc.reportUnreachable(session.hostname, session.port);
        }
        while (session.pending.items.len > 0) {
            const err_val: anyerror = if (session.handshake_done) error.ConnectionClosed else error.HTTP3HandshakeFailed;
            session.retryOrFail(session.pending.items[0], err_val);
        }
        bun.http.H3.live_sessions.fetchSub(1, .monotonic);
        session.deref();
    }
}

@c pub fn onStreamOpen(s: *quic.Stream, is_client: i32) {
    s.ext(Stream).* = null;
    if (is_client == 0) return;

    if (qs := s.socket()) {
        if (session := qs.ext(ClientSession).*) {
            for (st of session.pending.items) {
                if (st.qstream == null) {
                    st.qstream = s;
                    st.pending_request_write = true;
                    s.ext(Stream).* = st;
                    s.wantWrite(true);
                    return;
                }
            }
        }
        s.close();
    }
}

@c pub fn onStreamHeaders(s: *quic.Stream) {
    if (stream := s.ext(Stream).*) {
        if (s.headersTooLarge()) {
            stream.session.fail(stream, error.ResponseHeadersTooLarge);
            return;
        }
        const n = s.headerCount();
        const is_trailer = stream.status_code != 0;
        if (!is_trailer) {
            stream.decoded_headers.clearRetainingCapacity();
            bun.handleOom(stream.decoded_headers.ensureTotalCapacity(n));
        }
        let status: u16 = 0;
        let seen_status = false;
        let seen_regular = false;
        let i: u32 = 0;
        while (i < n) : (i += 1) {
            if (h := s.header(i)) {
                const name = h.name[0..h.name_len];
                const value = h.value[0..h.value_len];
                if (isMalformedResponseValue(value)) {
                    stream.session.fail(stream, error.HTTP3ProtocolError);
                    return;
                }
                if (bun.strings.hasPrefixComptime(name, ":")) {
                    if (is_trailer || seen_regular || !bun.strings.eqlComptime(name, ":status") || seen_status || value.len != 3) {
                        stream.session.fail(stream, error.HTTP3ProtocolError);
                        return;
                    }
                    seen_status = true;
                    status = std.fmt.parseInt(u16, value, 10) catch 0;
                    if (status < 100 || status > 999 || status == 101) {
                        stream.session.fail(stream, error.HTTP3ProtocolError);
                        return;
                    }
                    continue;
                }
                seen_regular = true;
                if (!is_trailer) {
                    if (isMalformedResponseField(name)) {
                        stream.session.fail(stream, error.HTTP3ProtocolError);
                        return;
                    }
                    stream.decoded_headers.appendAssumeCapacity({ name: name, value: bun.strings.trim(value, " \t") });
                }
            }
        }
        if (is_trailer) return;
        if (status == 0) {
            stream.session.fail(stream, error.HTTP3ProtocolError);
            return;
        }
        if (status >= 100 && status < 200) return;
        stream.status_code = status;
        stream.session.deliver(stream, false);
    }
}

@c pub fn onStreamData(s: *quic.Stream, data: [*]const u8, len: u32, fin: i32) {
    if (stream := s.ext(Stream).*) {
        if (len > 0) {
            unsafe { bun.handleOom(stream.body_buffer.appendSlice(data[0..len])); }
        }
        if (fin != 0) stream.fin_received = true;
        if (fin != 0 && stream.headers_delivered && s.connectionFailed()) {
            if (cl := stream.client) {
                if (cl.state.content_length == null) {
                    stream.session.fail(stream, error.HTTP3ProtocolError);
                    return;
                }
            }
        }
        stream.session.deliver(stream, fin != 0);
        if (fin != 0) return;
        if (st := s.ext(Stream).*) {
            if (cl := st.client) {
                s.holdWindow(cl.holdsOffReceiving());
            }
        }
    }
}

@c pub fn onStreamWritable(s: *quic.Stream) {
    if (stream := s.ext(Stream).*) {
        if (stream.pending_request_write) {
            stream.pending_request_write = false;
            stream.headers_sent = true;
            encode.writeRequest(stream.session, stream, s) catch (e) { stream.session.fail(stream, e); };
            return;
        }
        encode.drainSendBody(stream, s) catch (e) { stream.session.fail(stream, e); };
    }
}

@c pub fn onStreamClose(s: *quic.Stream) {
    if (stream := s.ext(Stream).*) {
        s.ext(Stream).* = null;
        stream.qstream = null;
        stream.peer_rejected = s.resetCode() == 0x10B || s.refusedByGoaway();
        if (!stream.fin_received && stream.headers_delivered) {
            if (s.resetReceived()) {
                stream.session.fail(stream, error.HTTP3StreamReset);
            } else if (s.connectionFailed()) {
                stream.session.fail(stream, error.HTTP3ProtocolError);
            } else {
                stream.session.fail(stream, error.ConnectionClosed);
            }
            return;
        }
        stream.session.deliver(stream, true);
    }
}
