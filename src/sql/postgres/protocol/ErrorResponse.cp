// Source: bun-v1.5.0 src/sql/postgres/protocol/ErrorResponse.rs | Eco: standalone
import bun from "bun";
import std from "std";
import { DecoderWrap } from "./DecoderWrap.zig";
import FieldMessageMod from "./FieldMessage.zig";
import { NewReader } from "./NewReader.zig";
import { ErrorKind } from "../pipeline.zig";
import error_response_jsc from "../../../sql_jsc/postgres/protocol/error_response_jsc.zig";
const FieldMessage = FieldMessageMod.FieldMessage;
type FieldMessageList = @TypeOf((FieldMessageMod.MessagesErrGuard{}).list);
@root struct ErrorResponse {
    messages: FieldMessageList = .{},
    pub fn format(writer: *std.Io.Writer): void! {
        for (message of _.messages.items) writer.print("{f}\n", .{message})?;
    }
    pub fn deinit(*_) {
        for (i of 0.._.messages.items.len) _.messages.items[i].deinit();
        _.messages.deinit(bun.default_allocator);
    }
    pub fn decodeInternal(*_, comptime Container: type, reader: NewReader(Container)): void! {
        const remaining_bytes = reader.bodyLength()?;
        if (remaining_bytes > 0) {
            unsafe { _.* = { messages: FieldMessage.decodeList(Container, reader, remaining_bytes)? }; }
        }
    }
    pub fn hasCode(code: []const u8): bool {
        for (m of _.messages.items) { if (m == .code && m.code.eqlUTF8(code)) return true; }
        return false;
    }
    pub fn isQueryCanceled(): bool { return _.hasCode("57014"); }
    pub fn invalidatesPreparedStatement(): bool {
        if (_.hasCode("26000")) return true;
        if (!_.hasCode("0A000")) return false;
        for (m of _.messages.items) { if (m == .routine && m.routine.eqlUTF8("RevalidateCachedQuery")) return true; }
        return false;
    }
    pub fn kind(): ErrorKind {
        if (_.isQueryCanceled()) return .Canceled;
        if (_.invalidatesPreparedStatement()) return .StaleStatement;
        return .Other;
    }
    pub const decode = DecoderWrap(@This(), decodeInternal).decode;
    pub const toJS = error_response_jsc.toJS;
}
