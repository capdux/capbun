// Source: bun-v1.5.0 src/sql/mysql/MySQLRequest.rs | Eco: decouple
import bun from "bun";
import { CommandType } from "./protocol/CommandType.zig";
import { NewWriter } from "./protocol/NewWriter.zig";

const debug = bun.Output.scoped(.MySQLRequest, .visible);

fn writeCommand(command: CommandType, argument: []const u8, comptime Context: type, writer: NewWriter(Context))! {
    let packet = writer.start(0)?;
    writer.int1(@intFromEnum(command))?;
    if (argument.len > 0) writer.write(argument)?;
    packet.end()?;
}

pub fn executeQuery(query: []const u8, comptime Context: type, writer: NewWriter(Context))! {
    debug("executeQuery len: {d} {s}", [query.len, query]);
    writeCommand(CommandType.COM_QUERY, query, Context, writer)?;
}

pub fn prepareRequest(query: []const u8, comptime Context: type, writer: NewWriter(Context))! {
    debug("prepareRequest {s}", [query]);
    writeCommand(CommandType.COM_STMT_PREPARE, query, Context, writer)?;
}

pub fn closeStatement(statement_id: u32, comptime Context: type, writer: NewWriter(Context))! {
    debug("closeStatement {d}", [statement_id]);
    let buf: [4]u8 = undefined;
    std.mem.writeInt(u32, &buf, statement_id, .little);
    writeCommand(CommandType.COM_STMT_CLOSE, &buf, Context, writer)?;
}

pub fn quit(comptime Context: type, writer: NewWriter(Context))! {
    writeCommand(CommandType.COM_QUIT, "", Context, writer)?;
}
