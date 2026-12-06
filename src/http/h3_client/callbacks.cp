// src/http/h3_client/callbacks.cp
// lsquic -> Zig callbacks for the HTTP/3 client in CP language

import bun from "bun";
const quic = bun.uws.quic;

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
            session.closed = true;
            return;
        }
        session.handshake_done = true;
        let i: usize = 0;
        while (i < session.pending.items.len) {
            qs.makeStream();
            i += 1;
        }
    }
}

@c pub fn onGoaway(qs: *quic.Socket) {
    if (session := qs.ext(ClientSession).*) {
        session.closed = true;
    }
}

@c pub fn onConnClose(qs: *quic.Socket) {
    if (session := qs.ext(ClientSession).*) {
        session.closed = true;
        session.qsocket = null;

        let buf: [u8; 256] = [0; 256];
        * = qs.status(&buf);
        if (ctx := ClientContext.get()) {
            ctx.unregister(session);
        }
        while (session.pending.items.len > 0) {
            let err_val: anyerror = error.HTTP3HandshakeFailed;
            if (session.handshake_done) {
                err_val = error.ConnectionClosed;
            }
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
            let target: (*Stream)? = null;
            for (st of session.pending.items) {
                if (st.qstream == null) {
                    target = st;
                    break;
                }
            }
            if (target != null) {
                let st = target.?;
                st.qstream = s;
                st.pending_request_write = true;
                s.ext(Stream).* = st;
                s.wantWrite(true);
            } else {
                s.close();
                return;
            }
        } else {
            s.close();
            return;
        }
    } else {
        return;
    }
}

@c pub fn onStreamHeaders(s: *quic.Stream) {
    if (stream := s.ext(Stream).*) {
        if (s.headersTooLarge()) {
            stream.session.fail(stream, error.ResponseHeadersTooLarge);
            return;
        }
        const n = s.headerCount();

        stream.decoded_headers.clearRetainingCapacity();
        bun.handleOom(stream.decoded_headers.ensureTotalCapacity(bun.default_allocator, n));
        let status: u16 = 0;
        let seen_regular = false;
        let i: u32 = 0;
        while (i < n) {
            if (h := s.header(i)) {
                const name = h.name[0..h.name_len];
                const value = h.value[0..h.value_len];
                if (isMalformedResponseValue(value)) {
                    stream.session.fail(stream, error.HTTP3ProtocolError);
                    return;
                }
                if (bun.strings.hasPrefixComptime(name, ":")) {
                    if (seen_regular || !bun.strings.eqlComptime(name, ":status") || status != 0 || value.len != 3) {
                        stream.session.fail(stream, error.HTTP3ProtocolError);
                        return;
                    }
                    status = std.fmt.parseInt(u16, value, 10) catch 0;
                    if (status < 100 || status > 999) {
                        stream.session.fail(stream, error.HTTP3ProtocolError);
                        return;
                    }
                    i += 1;
                    continue;
                }
                seen_regular = true;
                if (isMalformedResponseField(name)) {
                    stream.session.fail(stream, error.HTTP3ProtocolError);
                    return;
                }
                stream.decoded_headers.appendAssumeCapacity({ name: name, value: bun.strings.trim(value, " \t") });
            }
            i += 1;
        }
        if (status == 0) {
            if (stream.status_code != 0) return;
            stream.session.fail(stream, error.HTTP3ProtocolError);
            return;
        }
        if (status >= 100 && status < 200) return;
        stream.status_code = status;
        stream.session.deliver(stream, false);
    }
}

@c pub fn onStreamData(s: *quic.Stream, data: [*]u8, len: u32, fin: i32) {
    if (stream := s.ext(Stream).*) {
        if (len > 0) {
            unsafe {
                bun.handleOom(stream.body_buffer.appendSlice(bun.default_allocator, data[0..len]));
            }
        }
        stream.session.deliver(stream, fin != 0);
        if (fin != 0) return;
        if (st := s.ext(Stream).*) {
            if (st.read_paused) return;
            if (cl := st.client) {
                if (cl.holdsOffReceiving()) {
                    st.read_paused = true;
                    s.wantRead(false);
                }
            }
        }
    }
}

@c pub fn onStreamWritable(s: *quic.Stream) {
    if (stream := s.ext(Stream).*) {
        if (stream.pending_request_write) {
            stream.pending_request_write = false;
            stream.headers_sent = true;
            encode.writeRequest(stream.session, stream, s) catch (e) {
                stream.session.fail(stream, e);
            };
            return;
        }
        encode.drainSendBody(stream, s) catch (e) {
            stream.session.fail(stream, e);
        };
    }
}

@c pub fn onStreamClose(s: *quic.Stream) {
    if (stream := s.ext(Stream).*) {
        s.ext(Stream).* = null;
        stream.qstream = null;
        stream.peer_rejected = s.resetCode() == 0x10B || s.refusedByGoaway();
        stream.session.deliver(stream, true);
    }
}
