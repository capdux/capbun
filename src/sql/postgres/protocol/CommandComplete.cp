// Source: bun-v1.5.0 src/sql/postgres/protocol/CommandComplete.rs | Eco: standalone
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
        const remaining = reader.bodyLength()?;
        const res = reader.stringWithin(remaining)?;
        let tag_guard = DeinitGuard<Data>{ val: res.data };
        if (res.consumed != remaining) return error.InvalidMessage;
        const tag = Data.create(tag_guard.val.slice(), bun.default_allocator)?;
        unsafe { _.* = { command_tag: tag }; }
    }

    pub const decode = DecoderWrap(@This(), decodeInternal).decode;
}
