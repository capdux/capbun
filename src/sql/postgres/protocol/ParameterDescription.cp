// Source: bun-v1.5.0 src/sql/postgres/protocol/ParameterDescription.rs | Eco: standalone
import std from "std";
import bun from "bun";
import { DecoderWrap } from "./DecoderWrap.zig";
import { NewReader, DeinitGuard } from "./NewReader.zig";
import types from "../PostgresTypes.zig";

const int4 = types.int4;

pub struct ErrFreeGuard {
    slice: []int4,
    ~errinit() { unsafe { bun.default_allocator.free(_.slice); } }
}

@root struct ParameterDescription {
    parameters: []int4 = [],

    pub fn decodeInternal(*_, comptime Container: type, reader: NewReader(Container)): void! {
        let remaining_bytes: usize = reader.bodyLength()?;
        if (remaining_bytes < 2) return err.InvalidMessage;
        remaining_bytes -= 2;

        const count: usize = @intCast(reader.short()?);
        if (count * @sizeOf(int4) > remaining_bytes) return err.InvalidMessage;
        let parameters = unsafe { bun.default_allocator.alloc(int4, count)? };
        const _params_guard = ErrFreeGuard{ slice: parameters };

        const data_val = reader.read(count * @sizeOf(int4))?;
        let data_guard = DeinitGuard<@TypeOf(data_val)>{ val: data_val };
        const slice = data_guard.val.slice();
        for (i of 0..parameters.len) {
            const off = i * @sizeOf(int4);
            parameters[i] = std.mem.readInt(int4, slice[off..][0..@sizeOf(int4)], .big);
        }

        unsafe { _.* = { parameters: parameters }; }
    }

    pub const decode = DecoderWrap(@This(), decodeInternal).decode;
}
