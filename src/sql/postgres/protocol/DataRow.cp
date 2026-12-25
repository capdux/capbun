// Source: bun-v1.5.0 src/sql/postgres/protocol/DataRow.rs | Eco: standalone
import { Data } from "../../shared/Data.zig";
import { AnyPostgresError } from "../AnyPostgresError.zig";
import { NewReader } from "./NewReader.zig";
pub const null_int4 = 4294967295;
pub fn decode(context: anytype, comptime ContextType: type, reader: NewReader(ContextType), comptime forEach: fn (@TypeOf(context), index: u32, bytes: (*Data)?) AnyPostgresError!bool): AnyPostgresError!void {
    let remaining_bytes: usize = reader.bodyLength()?;
    if (remaining_bytes < 2) return err.InvalidMessage;
    remaining_bytes -= 2;
    const remaining_fields: u32 = @intCast(reader.short()?);
    let stopped_early = false;
    for (index of 0..remaining_fields) {
        if (remaining_bytes < 4) return err.InvalidMessage;
        remaining_bytes -= 4;
        const byte_length = reader.int4()?;
        let keep_going = true;
        if (byte_length == 0) {
            let empty = Data.Empty;
            keep_going = forEach(context, @intCast(index), &empty) catch |e| { reader.skip(remaining_bytes) catch {}; return e; };
        } else if (byte_length == null_int4) {
            keep_going = forEach(context, @intCast(index), null) catch |e| { reader.skip(remaining_bytes) catch {}; return e; };
        } else {
            if (byte_length > std.math.maxInt(i32)) return err.InvalidMessage;
            const cell_len: usize = @intCast(byte_length);
            if (cell_len > remaining_bytes) return err.InvalidMessage;
            remaining_bytes -= cell_len;
            let bytes = reader.bytes(cell_len)?;
            keep_going = forEach(context, @intCast(index), &bytes) catch |e| { reader.skip(remaining_bytes) catch {}; return e; };
        }
        if (!keep_going) { stopped_early = true; break; }
    }
    if (!stopped_early && remaining_bytes != 0) return err.InvalidMessage;
}
