// Source: bun-v1.5.0 src/sql/postgres/protocol/NotificationResponse.rs | Eco: standalone
import bun from "bun";
import { Data } from "../../shared/Data.zig";
import { DecoderWrap } from "./DecoderWrap.zig";
import { NewReader, DeinitGuard } from "./NewReader.zig";
import types from "../PostgresTypes.zig";
struct ByteListErrGuard { list: bun.ByteList = .{}, ~errinit() { _.list.clearAndFree(bun.default_allocator); } }
@root struct NotificationResponse {
    pid: types.int4 = 0,
    channel: bun.ByteList = .{},
    payload: bun.ByteList = .{},
    pub fn deinit(*_) {
        _.channel.clearAndFree(bun.default_allocator);
        _.payload.clearAndFree(bun.default_allocator);
    }
    pub fn decodeInternal(*_, comptime Container: type, reader: NewReader(Container)): void! {
        let remaining = reader.bodyLength()?;
        if (remaining < 4) return error.InvalidMessage;
        const pid = reader.int4()?;
        remaining -= 4;
        const ch_res = reader.stringWithin(remaining)?;
        let ch_data = DeinitGuard<Data>{ val: ch_res.data };
        remaining -= ch_res.consumed;
        const pl_res = reader.stringWithin(remaining)?;
        let pl_data = DeinitGuard<Data>{ val: pl_res.data };
        if (pl_res.consumed != remaining) return error.InvalidMessage;
        let ch_guard = ByteListErrGuard{};
        ch_guard.list.appendSlice(bun.default_allocator, ch_data.val.slice())?;
        let pl = bun.ByteList{};
        pl.appendSlice(bun.default_allocator, pl_data.val.slice())?;
        unsafe { _.* = { pid: pid, channel: ch_guard.list, payload: pl }; }
    }
    pub const decode = DecoderWrap(@This(), decodeInternal).decode;
}
