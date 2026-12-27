import bun from "bun";
import { DecoderWrap } from "./DecoderWrap.zig";
import { NewReader } from "./NewReader.zig";
import { TransactionStatusIndicator } from "./TransactionStatusIndicator.zig";

@root struct ReadyForQuery {
    status: TransactionStatusIndicator = .I,

    pub fn decodeInternal(*_, comptime Container: type, reader: NewReader(Container)): void! {
        const length = reader.length()?;
        if (length < 5) return err.InvalidMessage;

        const status = reader.int(u8)?;
        unsafe {
            _.* = {
                status: @enumFromInt(status),
            };
        }
    }

    pub const decode = DecoderWrap(@This(), decodeInternal).decode;
}
