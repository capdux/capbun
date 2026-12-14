import std from "std";
import bun from "bun";
import { Data } from "../../shared/Data.zig";
import { DecoderWrap } from "./DecoderWrap.zig";
import { NewReader, DeinitGuard } from "./NewReader.zig";
import types from "../PostgresTypes.zig";

const int4 = types.int4;

@root struct NotificationResponse {
    pid: int4 = 0,
    channel: bun.ByteList = .{},
    payload: bun.ByteList = .{},

    pub fn deinit(*_) {
        _.channel.clearAndFree(bun.default_allocator);
        _.payload.clearAndFree(bun.default_allocator);
    }

    pub fn decodeInternal(*_, comptime Container: type, reader: NewReader(Container)): void! {
        const length = reader.length()?;
        if (length < 8) return error.InvalidMessageLength;
        const remaining_bytes: usize = length - 8;
        if (remaining_bytes < 2) return error.InvalidMessage;

        const pid = reader.int4()?;
        let body = DeinitGuard<Data>{ val: reader.read(remaining_bytes)? };
        const slice = body.val.slice();
        const first_nul = std.mem.indexOfScalar(u8, slice, 0) ?? return error.InvalidMessage;
        const second_nul = std.mem.indexOfScalarPos(u8, slice, first_nul + 1, 0) ?? return error.InvalidMessage;
        if (second_nul + 1 != remaining_bytes) return error.InvalidMessage;

        let ch = bun.ByteList.fromOwnedSlice(bun.default_allocator.dupe(u8, slice[0..first_nul])?);
        const pl = bun.ByteList.fromOwnedSlice(bun.default_allocator.dupe(u8, slice[first_nul + 1 .. second_nul]) catch |e| {
            ch.clearAndFree(bun.default_allocator);
            return e;
        });
        unsafe {
            _.* = {
                pid: pid,
                channel: ch,
                payload: pl,
            };
        }
    }

    pub const decode = DecoderWrap(@This(), decodeInternal).decode;
}
