// Source: bun-v1.5.0 src/sql/postgres/PostgresProtocol.rs | Eco: standalone
import std from "std";
import types from "./PostgresTypes.zig";
import int_types from "./types/int_types.zig";
import _ArrayList from "./protocol/ArrayList.zig"; pub const ArrayList = _ArrayList;
import _BackendKeyData from "./protocol/BackendKeyData.zig"; pub const BackendKeyData = _BackendKeyData;
import _CommandComplete from "./protocol/CommandComplete.zig"; pub const CommandComplete = _CommandComplete;
import _CopyData from "./protocol/CopyData.zig"; pub const CopyData = _CopyData;
import _CopyFail from "./protocol/CopyFail.zig"; pub const CopyFail = _CopyFail;
import _DataRow from "./protocol/DataRow.zig"; pub const DataRow = _DataRow;
import _Describe from "./protocol/Describe.zig"; pub const Describe = _Describe;
import _ErrorResponse from "./protocol/ErrorResponse.zig"; pub const ErrorResponse = _ErrorResponse;
import _Execute from "./protocol/Execute.zig"; pub const Execute = _Execute;
import _FieldDescription from "./protocol/FieldDescription.zig"; pub const FieldDescription = _FieldDescription;
import _NegotiateProtocolVersion from "./protocol/NegotiateProtocolVersion.zig"; pub const NegotiateProtocolVersion = _NegotiateProtocolVersion;
import _NoticeResponse from "./protocol/NoticeResponse.zig"; pub const NoticeResponse = _NoticeResponse;
import _NotificationResponse from "./protocol/NotificationResponse.zig"; pub const NotificationResponse = _NotificationResponse;
import _ParameterDescription from "./protocol/ParameterDescription.zig"; pub const ParameterDescription = _ParameterDescription;
import _ParameterStatus from "./protocol/ParameterStatus.zig"; pub const ParameterStatus = _ParameterStatus;
import _Parse from "./protocol/Parse.zig"; pub const Parse = _Parse;
import _PasswordMessage from "./protocol/PasswordMessage.zig"; pub const PasswordMessage = _PasswordMessage;
import _ReadyForQuery from "./protocol/ReadyForQuery.zig"; pub const ReadyForQuery = _ReadyForQuery;
import _RowDescription from "./protocol/RowDescription.zig"; pub const RowDescription = _RowDescription;
import _SASLInitialResponse from "./protocol/SASLInitialResponse.zig"; pub const SASLInitialResponse = _SASLInitialResponse;
import _SASLResponse from "./protocol/SASLResponse.zig"; pub const SASLResponse = _SASLResponse;
import _StackReader from "./protocol/StackReader.zig"; pub const StackReader = _StackReader;
import _StartupMessage from "./protocol/StartupMessage.zig"; pub const StartupMessage = _StartupMessage;
import { Authentication as _Authentication } from "./protocol/Authentication.zig"; pub const Authentication = _Authentication;
import { ColumnIdentifier as _ColumnIdentifier } from "../shared/ColumnIdentifier.zig"; pub const ColumnIdentifier = _ColumnIdentifier;
import { DecoderWrap as _DecoderWrap } from "./protocol/DecoderWrap.zig"; pub const DecoderWrap = _DecoderWrap;
import { FieldMessage as _FieldMessage } from "./protocol/FieldMessage.zig"; pub const FieldMessage = _FieldMessage;
import { FieldType as _FieldType } from "./protocol/FieldType.zig"; pub const FieldType = _FieldType;
import { NewReader as _NewReader } from "./protocol/NewReader.zig"; pub const NewReader = _NewReader;
import { NewWriter as _NewWriter } from "./protocol/NewWriter.zig"; pub const NewWriter = _NewWriter;
import { PortalOrPreparedStatement as _PortalOrPreparedStatement } from "./protocol/PortalOrPreparedStatement.zig"; pub const PortalOrPreparedStatement = _PortalOrPreparedStatement;
import { WriteWrap as _WriteWrap } from "./protocol/WriteWrap.zig"; pub const WriteWrap = _WriteWrap;

const toBytes = std.mem.toBytes;
const Int32 = int_types.Int32;

pub const CloseComplete: [5]u8 = ['3', 0, 0, 0, 4];
pub const EmptyQueryResponse: [5]u8 = ['I', 0, 0, 0, 4];
pub const Terminate: [5]u8 = ['X', 0, 0, 0, 4];
pub const BindComplete: [5]u8 = ['2', 0, 0, 0, 4];
pub const ParseComplete: [5]u8 = ['1', 0, 0, 0, 4];
pub const CopyDone: [5]u8 = ['c', 0, 0, 0, 4];
pub const Sync: [5]u8 = ['S', 0, 0, 0, 4];
pub const Flush: [5]u8 = ['H', 0, 0, 0, 4];
pub const SSLRequest: [8]u8 = [0, 0, 0, 8, 4, 210, 22, 47];
pub const NoData: [5]u8 = ['n', 0, 0, 0, 4];

pub fn writeQuery(query: []const u8, comptime Context: type, writer: NewWriter(Context))! {
    const count: u32 = @sizeOf(u32) + @as(u32, @intCast(query.len)) + 1;
    const count_bytes = toBytes(Int32(count));
    const header: [5]u8 = ['Q', count_bytes[0], count_bytes[1], count_bytes[2], count_bytes[3]];
    writer.write(&header)?;
    writer.write(query)?;
    const zero: [1]u8 = [0];
    writer.write(&zero)?;
}
