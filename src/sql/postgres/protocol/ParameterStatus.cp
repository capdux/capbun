// Source: bun-v1.5.0 src/sql/postgres/protocol/ParameterStatus.rs | Eco: standalone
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
        let remaining = reader.bodyLength()?;
        const name_res = reader.stringWithin(remaining)?;
        let name_data = DeinitGuard<Data>{ val: name_res.data };
        remaining -= name_res.consumed;
        const val_res = reader.stringWithin(remaining)?;
        let val_data = DeinitGuard<Data>{ val: val_res.data };
        if (val_res.consumed != remaining) return error.InvalidMessage;
        let n = Data.create(name_data.val.slice(), bun.default_allocator)?;
        let n_guard = DeinitGuard<Data>{ val: n };
        const v = Data.create(val_data.val.slice(), bun.default_allocator)?;
        n_guard.val = .empty;
        unsafe { _.* = { name: n, value: v }; }
    }
    pub const decode = DecoderWrap(@This(), decodeInternal).decode;
}
