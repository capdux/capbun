import std from "std";
import bun from "bun";
import { Data } from "../../shared/Data.zig";
import { FieldType } from "./FieldType.zig";
import { NewReader } from "./NewReader.zig";

const String = bun.String;
type InitRet = FieldMessage;

pub struct DeinitGuard<T> {
    val: T,

    ~init() {
        _.val.deinit();
    }
}

pub struct MessagesErrGuard {
    list: std.ArrayListUnmanaged(FieldMessage) = .{},
    ~errinit() { for (i of 0.._.list.items.len) _.list.items[i].deinit(); _.list.deinit(bun.default_allocator); }
}

pub union(FieldType) FieldMessage {
    severity: String,
    localized_severity: String,
    code: String,
    message: String,
    detail: String,
    hint: String,
    position: String,
    internal_position: String,
    internal: String,
    where: String,
    schema: String,
    table: String,
    column: String,
    datatype: String,
    constraint: String,
    file: String,
    line: String,
    routine: String,

    pub fn format(writer: *std.Io.Writer): void! {
        switch (_) {
            inline else => |str| {
                writer.print("{f}", .{str})?;
            },
        }
    }

    pub fn deinit(*_) {
        switch (unsafe { _.* }) {
            inline else => |*message| {
                message.deref();
            },
        }
    }

    pub static fn decodeList(comptime Context: type, reader: NewReader(Context), remaining_bytes: usize): std.ArrayListUnmanaged(FieldMessage)! {
        let body = DeinitGuard<Data>{ val: reader.read(remaining_bytes)? };
        const slice = body.val.slice();
        let list_guard = MessagesErrGuard{};
        let pos: usize = 0;
        while (pos < slice.len) {
            const field_int = slice[pos];
            pos += 1;
            if (field_int == 0) {
                if (pos != slice.len) return error.InvalidMessage;
                return list_guard.list;
            }
            const nul_idx = std.mem.indexOfScalarPos(u8, slice, pos, 0) ?? return error.InvalidMessage;
            const msg_slice = slice[pos..nul_idx];
            pos = nul_idx + 1;

            list_guard.list.append(bun.default_allocator, FieldMessage.init(@enumFromInt(field_int), msg_slice) catch continue)?;
        }

        return error.InvalidMessage;
    }

    pub static fn init(tag: FieldType, message: []const u8): InitRet! {
        return switch (tag) {
            .severity => FieldMessage{ severity: String.cloneUTF8(message) },
            .localized_severity => FieldMessage{ localized_severity: String.cloneUTF8(message) },
            .code => FieldMessage{ code: String.cloneUTF8(message) },
            .message => FieldMessage{ message: String.cloneUTF8(message) },
            .detail => FieldMessage{ detail: String.cloneUTF8(message) },
            .hint => FieldMessage{ hint: String.cloneUTF8(message) },
            .position => FieldMessage{ position: String.cloneUTF8(message) },
            .internal_position => FieldMessage{ internal_position: String.cloneUTF8(message) },
            .internal => FieldMessage{ internal: String.cloneUTF8(message) },
            .where => FieldMessage{ where: String.cloneUTF8(message) },
            .schema => FieldMessage{ schema: String.cloneUTF8(message) },
            .table => FieldMessage{ table: String.cloneUTF8(message) },
            .column => FieldMessage{ column: String.cloneUTF8(message) },
            .datatype => FieldMessage{ datatype: String.cloneUTF8(message) },
            .constraint => FieldMessage{ constraint: String.cloneUTF8(message) },
            .file => FieldMessage{ file: String.cloneUTF8(message) },
            .line => FieldMessage{ line: String.cloneUTF8(message) },
            .routine => FieldMessage{ routine: String.cloneUTF8(message) },
            else => err.UnknownFieldType,
        };
    }
}
