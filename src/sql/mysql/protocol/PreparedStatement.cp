// Source: bun-v1.5.0 src/sql/mysql/protocol/PreparedStatement.rs | Eco: standalone
import std from "std";
import bun from "bun";
import AnyMySQLError from "./AnyMySQLError.zig";
import CommandTypeMod from "./CommandType.zig";
import PacketHeader from "./PacketHeader.cp";
import ParamMod from "../MySQLParam.zig";
import TypesMod from "../MySQLTypes.zig";
import NewReaderMod from "./NewReader.zig";
import NewWriterMod from "./NewWriter.zig";

const CommandType = CommandTypeMod.CommandType;
const Param = ParamMod.Param;
const Value = TypesMod.Value;

pub struct DeinitGuard<T> {
    val: T,
    ~init() { _.val.deinit(); }
}

const NewReader = NewReaderMod.NewReader;
const decoderWrap = NewReaderMod.decoderWrap;
const NewWriter = NewWriterMod.NewWriter;
const writeWrap = NewWriterMod.writeWrap;
const debug = bun.Output.scoped(.PreparedStatement, .hidden);
const empty_values: [0]Value = undefined;

/// Patch statement_id in-place for an already-encoded COM_STMT_EXECUTE packet.
pub fn setStatementId(execute: []u8, statement_id: u32): bool {
    const start: usize = PacketHeader.size + 1;
    if (execute.len < start + 4) return false;
    std.mem.writeInt(u32, execute[start .. start + 4], statement_id, .little);
    return true;
}

export struct PrepareOK {
    status: u8 = 0,
    statement_id: u32,
    num_columns: u16,
    num_params: u16,
    warning_count: u16,

    pub fn decodeInternal(*_, comptime Context: type, reader: NewReader(Context)): anyerror!void {
        _.status = reader.int(u8)?;
        if (_.status != 0) return error.InvalidPrepareOKPacket;
        _.statement_id = reader.int(u32)?;
        _.num_columns = reader.int(u16)?;
        _.num_params = reader.int(u16)?;
        * = reader.int(u8)?;
        _.warning_count = reader.int(u16)?;
    }

    pub const decode = decoderWrap(PrepareOK, decodeInternal).decode;
}

export struct Execute {
    statement_id: u32,
    flags: u8 = 0,
    iteration_count: u32 = 1,
    params: []Value = empty_values[0..0],
    param_types: []const Param,
    new_params_bind_flag: bool,

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.params.len) : (i += 1) {
            _.params[i].deinit(bun.default_allocator);
        }
        if (_.params.len > 0) {
            unsafe { bun.default_allocator.free(_.params); }
        }
    }

    fn writeNullBitmap(comptime Context: type, writer: NewWriter(Context)): AnyMySQLError.Error!void {
        let offset: usize = 0;
        while (offset < _.params.len) : (offset += 8) {
            const end = @min(offset + 8, _.params.len);
            let byte: u8 = 0;
            let bit: usize = offset;
            while (bit < end) : (bit += 1) {
                if (_.params[bit] == .@"null") {
                    byte |= @as(u8, 1) << @as(u3, @truncate(bit - offset));
                }
            }
            writer.int1(byte)?;
        }
    }

    pub fn writeInternal(comptime Context: type, writer: NewWriter(Context)): AnyMySQLError.Error!void {
        writer.int1(@intFromEnum(CommandType.COM_STMT_EXECUTE))?;
        writer.int4(_.statement_id)?;
        writer.int1(_.flags)?;
        writer.int4(_.iteration_count)?;

        if (_.params.len > 0) {
            _.writeNullBitmap(Context, writer)?;
            writer.int1(@intFromBool(_.new_params_bind_flag))?;

            if (_.new_params_bind_flag) {
                const param_types = _.param_types;
                for (param_type of param_types) {
                    debug("New params bind flag {s} unsigned? {}", .{ @tagName(param_type.type), param_type.flags.UNSIGNED });
                    writer.int1(@intFromEnum(param_type.type))?;
                    writer.int1(if (param_type.flags.UNSIGNED) 0x80 else 0)?;
                }
            }

            let idx: usize = 0;
            while (idx < _.params.len) {
                const param = &_.params[idx];
                const param_type = _.param_types[idx];
                idx += 1;
                if (unsafe { param.* } == .@"null" || param_type.type == .MYSQL_TYPE_NULL) continue;

                const val = param.toData(param_type.type)?;
                let val_guard = DeinitGuard<@TypeOf(val)>{ val: val };
                if (param_type.type.isBinaryFormatSupported()) {
                    writer.write(val_guard.val.slice())?;
                } else {
                    writer.writeLengthEncodedString(val_guard.val.slice())?;
                }
            }
        }
    }

    pub const write = writeWrap(Execute, writeInternal).write;
}
