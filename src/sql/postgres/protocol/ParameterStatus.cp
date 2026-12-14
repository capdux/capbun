import std from "std";
import bun from "bun";
import { Data } from "../../shared/Data.zig";
import { DecoderWrap } from "./DecoderWrap.zig";
import { NewReader, DeinitGuard } from "./NewReader.zig";

@root struct ParameterStatus {
    name: Data = .empty,
    value: Data = .empty,

    pub fn deinit(*_) {
        _.name.deinit();
        _.value.deinit();
    }

    pub fn decodeInternal(*_, comptime Container: type, reader: NewReader(Container)): void! {
        const length = reader.length()?;
        if (length < 4) return error.InvalidMessageLength;
        const remaining_bytes: usize = length - 4;
        if (remaining_bytes < 2) return error.InvalidMessage;

        let body = DeinitGuard<Data>{ val: reader.read(remaining_bytes)? };
        const slice = body.val.slice();
        const first_nul = std.mem.indexOfScalar(u8, slice, 0) ?? return error.InvalidMessage;
        const second_nul = std.mem.indexOfScalarPos(u8, slice, first_nul + 1, 0) ?? return error.InvalidMessage;
        if (second_nul + 1 != remaining_bytes) return error.InvalidMessage;

        let n = Data.create(slice[0..first_nul], bun.default_allocator)?;
        let n_guard = DeinitGuard<Data>{ val: n };
        const v = Data.create(slice[first_nul + 1 .. second_nul], bun.default_allocator)?;
        n_guard.val = .empty;
        unsafe {
            _.* = {
                name: n,
                value: v,
            };
        }
    }

    pub const decode = DecoderWrap(@This(), decodeInternal).decode;
}
