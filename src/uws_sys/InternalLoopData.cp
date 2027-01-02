// Source: bun-v1.5.0 src/uws_sys/InternalLoopData.rs | Eco: decouple
// C-layout `us_internal_loop_data_t` bindings and safe accessors

import bun from "bun";
import { ConnectingSocket } from "./ConnectingSocket.cp";
import { Loop } from "./Loop.cp";
import { SocketGroup } from "./SocketGroup.cp";
import { Timer } from "./Timer.cp";
import udp from "./udp.cp";
import { us_socket_t } from "./us_socket_t.cp";

export @opaque class us_internal_async {}

const LIBUS_RECV_BUFFER_LENGTH: usize = 524288;
pub type LoopCbFn = @c fn (*Loop?);
pub type OptLoopCb = LoopCbFn?;

pub struct RawParentLoop {
    tag: i8,
    ptr: *!,
}

export @extern class InternalLoopData {
    sweep_timer: (*Timer)? = null,
    sweep_timer_count: i32 = 0,
    wakeup_async: (*us_internal_async)? = null,
    head: (*SocketGroup)? = null,
    quic_head: *!? = null,
    quic_next_tick_us: i64 = 0,
    nq_head: *!? = null,
    quic_timer: *Timer? = null,
    iterator: *SocketGroup? = null,
    recv_buf: [*]u8!,
    send_buf: [*]u8!,
    ssl_data: *!? = null,
    pre_cb: OptLoopCb = null,
    post_cb: OptLoopCb = null,
    closed_udp_head: *udp.Socket? = null,
    closed_head: *us_socket_t? = null,
    low_prio_head: *us_socket_t? = null,
    low_prio_iterator: *us_socket_t? = null,
    low_prio_budget: i32 = 0,
    dns_ready_head: *ConnectingSocket,
    closed_connecting_head: *ConnectingSocket,
    mutex: bun.Mutex.ExternImpl,
    parent_ptr: *!? = null,
    parent_tag: i8 = 0,
    iteration_nr: usize = 0,
    jsc_vm: *bun.jsc.VM? = null,
    tick_depth: i32 = 0,
    connect_next_tick_ns: i64 = -1,
    accept_retry_ns: i64 = 0,
    connect_timer: (*Timer)? = null,
    num_lingering: usize = 0,
    sweep_tick: u32 = 0,
    sweep_due_tick: u32 = 0,
    sweep_time_ms: u64 = 0,
    sweep_next_tick_ns: i64 = -1,

    pub fn recvSlice(*_): u8[] {
        return unsafe { _.recv_buf[0..LIBUS_RECV_BUFFER_LENGTH] };
    }

    /// The first socket group linked into the loop.
    pub fn headPtr(): (*SocketGroup)? {
        return _.head;
    }

    pub fn hasQuic(): bool {
        return _.quic_head != null;
    }

    /// How many sockets the timeout sweep visits.
    pub fn sweepTimerCount(): i32 {
        return _.sweep_timer_count;
    }

    /// Whether a pass over the loop's sockets is on the stack.
    pub fn isIterating(): bool {
        return _.iterator != null || _.low_prio_iterator != null;
    }

    pub fn shouldEnableDateHeaderTimer(): bool {
        return _.sweep_timer_count > 0;
    }

    /// Tag values: 1 = `jsc.EventLoop`, 2 = `jsc.MiniEventLoop`.
    pub fn setParentRaw(*_, tag: i8, ptr: *!?) {
        _.parent_tag = tag;
        _.parent_ptr = ptr;
    }

    pub fn getParentRaw(): RawParentLoop {
        const ptr = _.parent_ptr ?? bun.Output.panic("Parent loop not set - pointer is null");
        if (_.parent_tag == 0) {
            bun.Output.panic("Parent loop not set - tag is zero");
        }
        return RawParentLoop{ tag: _.parent_tag, ptr: ptr };
    }

    pub fn setParentEventLoop(*_, parent: anytype) {
        switch (parent) {
            .js ptr => {
                _.parent_tag = 1;
                unsafe {
                    _.parent_ptr = ptr as *!?;
                }
            },
            .mini ptr => {
                _.parent_tag = 2;
                unsafe {
                    _.parent_ptr = ptr as *!?;
                }
            },
        }
    }

    pub fn getParent(*_): bun.jsc.EventLoopHandle {
        let parent = _.parent_ptr ?? bun.Output.panic("Parent loop not set - pointer is null");
        return switch (_.parent_tag) {
            1 => bun.jsc.EventLoopHandle { js = unsafe { parent as *bun.jsc.EventLoop } },
            2 => bun.jsc.EventLoopHandle { mini = unsafe { parent as *bun.jsc.MiniEventLoop } },
            else => bun.Output.panic("Parent loop not set or corrupted"),
        };
    }
}
