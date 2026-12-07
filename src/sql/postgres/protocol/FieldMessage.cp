import std from "std";
import bun from "bun";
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

    pub static fn decodeList(comptime Context: type, reader: NewReader(Context)): std.ArrayListUnmanaged(FieldMessage)! {
        let list_guard = MessagesErrGuard{};
        while (true) {
            const field_int = reader.int(u8)?;
            if (field_int == 0) break;
            const field: FieldType = @enumFromInt(field_int);

            const msg_val = reader.readZ()?;
            let msg_guard = DeinitGuard<@TypeOf(msg_val)>{ val: msg_val };
            if (msg_guard.val.slice().len == 0) break;

            list_guard.list.append(bun.default_allocator, FieldMessage.init(field, msg_guard.val.slice()) catch continue)?;
        }

        return list_guard.list;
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
