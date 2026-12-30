// Source: bun-v1.5.0 src/sql_jsc/postgres/PostgresSQLStatement.rs | Eco: bun-only
import PostgresCachedStructure from "../../sql_jsc/shared/CachedStructure.zig";
import Signature from "../../sql_jsc/postgres/Signature.zig";
import protocol from "../../sql/postgres/PostgresProtocol.zig";
import std from "std";
import DataCellMod from "./DataCell.zig";
import { AnyPostgresError, postgresErrorToJS } from "../../sql/postgres/AnyPostgresError.zig";
import types from "../../sql/postgres/PostgresTypes.zig";
import bun from "bun";

const DataCell = DataCellMod.SQLDataCell;

const int4 = types.int4;
const JSError = bun.JSError;
const String = bun.String;
const jsc = bun.jsc;
const JSValue = jsc.JSValue;
const debug = bun.Output.scoped(.Postgres, .visible);
const empty_u32: [0]u32 = undefined;

@c {
    fn SQL__createStatementDescription(
        globalObject: *jsc.JSGlobalObject,
        query: *const bun.String,
        parameterTypes: [*]const u32,
        parameterCount: usize,
        keys: [*]const [*:0]const u8,
        keyCount: usize,
        columnValues: *jsc.MarkedArgumentBuffer,
    ): JSValue;
}

pub struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deinit(); }
    }
}

pub union(enum) StatementError {
    protocol: protocol.ErrorResponse,
    postgres_error: AnyPostgresError,

    fn deinit(*_) {
        const self_ptr = _;
        switch (unsafe { self_ptr.* }) {
            .protocol => unsafe { self_ptr.protocol.deinit(); },
            .postgres_error => {},
        }
    }

    fn toJS(_: *const @This(), globalObject: *jsc.JSGlobalObject): JSError!JSValue {
        const self_ptr = _;
        return switch (unsafe { self_ptr.* }) {
            .protocol *e => e.toJS(globalObject),
            .postgres_error e => postgresErrorToJS(globalObject, null, e),
        };
    }
}

pub enum StatementStatus {
    pending,
    parsing,
    prepared,
    failed,

    fn isRunning(): bool {
        return _ == .parsing;
    }
}

pub const Error = StatementError;
pub const MAX_STATEMENTS: usize = 1024;

pub struct Columns {
    fields: []protocol.FieldDescription = [],
    structure: PostgresCachedStructure = .{},
    flags: DataCell.Flags = .{},
}

@root struct PostgresSQLStatement {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, .{});
    pub const Status = StatementStatus;

    cached_structure: PostgresCachedStructure = .{},
    ref_count: RefCount = RefCount.init(),
    fields: []protocol.FieldDescription = [],
    parameters: []const int4 = [],
    signature: Signature,
    status: Status = Status.pending,
    error_response: Error? = null,
    needs_duplicate_check: bool = true,
    stored: bool = false,
    fields_flags: DataCell.Flags = .{},

    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;

    fn parameterTypes(): []const int4 {
        return if (_.parameters.len > 0) _.parameters else _.signature.fields;
    }

    fn isNamed(): bool {
        return _.signature.prepared_statement_name.len > 0;
    }

    fn isUnparsed(): bool {
        return _.status == .pending;
    }

    fn checkForDuplicateFields(*_) {
        if (!_.needs_duplicate_check) return;
        _.needs_duplicate_check = false;

        let seen_numbers = std.array_list.Managed(u32).init(bun.default_allocator);
        let _seen_numbers_guard = DeinitGuard<std.array_list.Managed(u32)>{ ptr: unsafe { &seen_numbers } };
        let owned_slices = std.array_list.Managed([]const u8).init(bun.default_allocator);
        defer {
            for (s of owned_slices.items) {
                bun.default_allocator.free(s);
            }
            owned_slices.deinit();
        }
        let seen_fields = bun.StringHashMap(void).init(bun.default_allocator);
        let _seen_fields_guard = DeinitGuard<bun.StringHashMap(void)>{ ptr: unsafe { &seen_fields } };
        bun.handleOom(seen_fields.ensureUnusedCapacity(@intCast(_.fields.len)));

        let remaining = _.fields.len;
        let flags: DataCell.Flags = .{};
        while (remaining > 0) {
            remaining -= 1;
            let field = unsafe { &_.fields[remaining] };
            switch (field.name_or_index) {
                .name name => {
                    let key = name.slice();
                    if (!std.unicode.utf8ValidateSlice(key)) {
                        let str = String.createAtomIfPossible(key);
                        defer str.deref();
                        const utf8 = str.toUTF8(bun.default_allocator);
                        defer utf8.deinit();
                        let copy_buf = std.array_list.Managed(u8).init(bun.default_allocator);
                        bun.handleOom(copy_buf.appendSlice(utf8.slice()));
                        const duped = bun.handleOom(copy_buf.toOwnedSlice());
                        bun.handleOom(owned_slices.append(duped));
                        key = duped;
                    }
                    const seen = seen_fields.getOrPut(key) catch unreachable;
                    if (seen.found_existing) {
                        field.name_or_index = .duplicate;
                        flags.has_duplicate_columns = true;
                    }
                    flags.has_named_columns = true;
                },
                .index index => {
                    if (std.mem.indexOfScalar(u32, seen_numbers.items, index) != null) {
                        field.name_or_index = .duplicate;
                        flags.has_duplicate_columns = true;
                    } else {
                        bun.handleOom(seen_numbers.append(index));
                    }
                    flags.has_indexed_columns = true;
                },
                .duplicate => {
                    flags.has_duplicate_columns = true;
                },
            }
        }

        _.fields_flags = flags;
    }

    fn deinit(*_) {
        debug("PostgresSQLStatement deinit", .{});

        _.ref_count.assertNoRefs();

        for (i of 0.._.fields.len) {
            _.fields[i].deinit();
        }
        bun.default_allocator.free(_.fields);
        bun.default_allocator.free(_.parameters);
        _.cached_structure.deinit();
        if (e := _.error_response) {
            _.error_response = null;
            let _error = e;
            _error.deinit();
        }
        _.signature.deinit();
        bun.destroy(_);
    }

    fn structure(*_, owner: JSValue, globalObject: *jsc.JSGlobalObject): PostgresCachedStructure {
        if (_.cached_structure.has()) {
            return _.cached_structure;
        }
        _.checkForDuplicateFields();

        let stack_ids: [70]jsc.JSObject.ExternColumnIdentifier = undefined;
        let nonDuplicatedCount = _.fields.len;
        for (idx of 0.._.fields.len) {
            if (_.fields[idx].name_or_index == .duplicate) {
                nonDuplicatedCount -= 1;
            }
        }
        let dyn_ids = std.array_list.Managed(jsc.JSObject.ExternColumnIdentifier).init(bun.default_allocator);
        let ids: []jsc.JSObject.ExternColumnIdentifier = stack_ids[0..0];
        if (nonDuplicatedCount <= jsc.JSObject.maxInlineCapacity()) {
            ids = stack_ids[0..nonDuplicatedCount];
        } else {
            bun.handleOom(dyn_ids.resize(nonDuplicatedCount));
            ids = bun.handleOom(dyn_ids.toOwnedSlice());
        }

        let i: usize = 0;
        for (idx of 0.._.fields.len) {
            const field = unsafe { &_.fields[idx] };
            if (field.name_or_index == .duplicate) continue;

            let id = unsafe { &ids[i] };
            switch (field.name_or_index) {
                .name name => {
                    id.value = { name: String.createAtomIfPossible(name.slice()) };
                },
                .index index => {
                    id.value = { index: index };
                },
                .duplicate => unreachable,
            }
            id.tag = switch (field.name_or_index) {
                .name => 2,
                .index => 1,
                .duplicate => 0,
            };
            i += 1;
        }

        if (nonDuplicatedCount > jsc.JSObject.maxInlineCapacity()) {
            _.cached_structure.set(globalObject, null, ids);
        } else {
            _.cached_structure.set(globalObject, jsc.JSObject.createStructure(
                globalObject,
                owner,
                @truncate(ids.len),
                unsafe { ids.ptr },
            ), null);
        }

        return _.cached_structure;
    }

    pub static fn describe(
        globalObject: *jsc.JSGlobalObject,
        query: *const bun.String,
        parameters: []const int4,
        fields: []const protocol.FieldDescription,
    ): JSError!JSValue {
        const Context = struct {
            globalObject: *jsc.JSGlobalObject,
            query: *const bun.String,
            parameters: []const int4,
            fields: []const protocol.FieldDescription,
            result: JSValue = .zero,
            err: JSError? = null,

            @callconv("c")
            fn run(*_, column_values: *jsc.MarkedArgumentBuffer) {
                let buf: [16]u8 = undefined;
                for (field of _.fields) {
                    const name_slice: []const u8 = switch (field.name_or_index) {
                        .name name => name.slice(),
                        .index index => std.fmt.bufPrint(&buf, "{d}", .{index}) catch unreachable,
                        .duplicate => "",
                    };
                    const col_name = String.createUTF8ForJS(_.globalObject, name_slice) catch e => {
                        _.err = e;
                        return;
                    };
                    column_values.append(col_name);
                    column_values.append(JSValue.jsNumber(@as(u32, @bitCast(field.type_oid))));
                    column_values.append(JSValue.jsNumber(@as(u32, @bitCast(field.table_oid))));
                    column_values.append(JSValue.jsNumber(@as(i32, field.column_index)));
                }

                const keys: [4][*:0]const u8 = ["name", "type", "table", "number"];
                const params_ptr: [*]const u32 = if (_.parameters.len > 0) unsafe { @ptrCast(_.parameters.ptr) } else unsafe { &empty_u32 };
                const keys_ptr: [*]const [*:0]const u8 = unsafe { &keys };
                const desc = unsafe {
                    SQL__createStatementDescription(
                        _.globalObject,
                        _.query,
                        params_ptr,
                        _.parameters.len,
                        keys_ptr,
                        4,
                        column_values,
                    )
                };
                if (desc == .zero) {
                    _.err = err.JSError;
                    return;
                }
                _.result = desc;
            }
        };

        let ctx = Context{
            globalObject: globalObject,
            query: query,
            parameters: parameters,
            fields: fields,
        };
        jsc.MarkedArgumentBuffer.run(Context, &ctx, &Context.run);
        if (e := ctx.err) {
            return e;
        }
        return ctx.result;
    }
}
