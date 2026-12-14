import std from "std";
import bun from "bun";
import { Data } from "../../shared/Data.zig";
import { DecoderWrap } from "./DecoderWrap.zig";
import { NewReader, DeinitGuard } from "./NewReader.zig";

@root struct CommandComplete {
    command_tag: Data = .empty,

    pub fn deinit(*_) {
        _.command_tag.deinit();
    }

    pub fn decodeInternal(*_, comptime Container: type, reader: NewReader(Container)): void! {
        const length = reader.length()?;
        if (length < 4) return error.InvalidMessageLength;
        const remaining_bytes: usize = length - 4;
        if (remaining_bytes == 0) return error.InvalidMessage;

        let body = DeinitGuard<Data>{ val: reader.read(remaining_bytes)? };
        const slice = body.val.slice();
        const nul_idx = std.mem.indexOfScalar(u8, slice, 0) ?? return error.InvalidMessage;
        if (nul_idx + 1 != remaining_bytes) return error.InvalidMessage;

        const tag = Data.create(slice[0..nul_idx], bun.default_allocator)?;
        unsafe {
            _.* = { command_tag: tag };
        }
    }

    pub const decode = DecoderWrap(@This(), decodeInternal).decode;
}
