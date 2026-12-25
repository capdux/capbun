// Source: bun-v1.5.0 src/sql_jsc/mysql/MySQLStatement.rs | Eco: bun-only
import CachedStructure from "../shared/CachedStructure.zig";
import ColumnDefinition41 from "../../sql/mysql/protocol/ColumnDefinition41.zig";
import ErrorPacket from "../../sql/mysql/protocol/ErrorPacket.zig";
import Signature from "./protocol/Signature.zig";
import std from "std";
import types from "../../sql/mysql/MySQLTypes.zig";
import { SQLDataCell } from "../shared/SQLDataCell.zig";
import MySQLParamMod from "../../sql/mysql/MySQLParam.zig";
import bun from "bun";

pub const Param = MySQLParamMod.Param;

const String = bun.String;
const jsc = bun.jsc;
const JSValue = jsc.JSValue;
const debug = bun.Output.scoped(.MySQLStatement, .hidden);

@packed(u8) pub struct ExecutionFlags {
    header_received: bool = false,
    needs_duplicate_check: bool = true,
    need_to_send_params: bool = true,
    columns_eof_received: bool = false,
    _: u4 = 0,
}

pub enum StatementStatus {
    pending,
    parsing,
    prepared,
    failed,
}

pub struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deinit(); }
    }
}

@root struct MySQLStatement {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, .{});
    pub const Status = StatementStatus;

    cached_structure: CachedStructure = .{},
    ref_count: RefCount = RefCount.init(),
    statement_id: u32 = 0,
    params: []Param = [],
    params_received: u32 = 0,

    columns: []ColumnDefinition41 = [],
    columns_received: u32 = 0,

    signature: Signature,
    status: Status = Status.parsing,
    error_response: ErrorPacket = { error_code: 0 },
    execution_flags: ExecutionFlags = .{},
    fields_flags: SQLDataCell.Flags = .{},
    result_count: u64 = 0,

    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;

    fn reset(*_) {
        _.result_count = 0;
        _.columns_received = 0;
        _.execution_flags = .{};
    }

    pub fn clearStructure(*_) {
        _.cached_structure.deinit();
        _.cached_structure = .{};
        _.fields_flags = .{};
    }

    pub fn clearDescription(*_) {
        _.cached_structure.clearDescription();
    }

    fn deinit(*_) {
        debug("MySQLStatement deinit", .{});

        for (i of 0.._.columns.len) {
            _.columns[i].deinit();
        }
        if (_.columns.len > 0) {
            unsafe { bun.default_allocator.free(_.columns); }
        }
        if (_.params.len > 0) {
            unsafe { bun.default_allocator.free(_.params); }
        }
        _.cached_structure.deinit();
        _.error_response.deinit();
        _.signature.deinit();
        bun.destroy(_);
    }

    fn checkForDuplicateFields(*_) {
        if (!_.execution_flags.needs_duplicate_check) return;
        _.execution_flags.needs_duplicate_check = false;

        let seen_numbers = std.array_list.Managed(u32).init(bun.default_allocator);
        let _seen_numbers_guard = DeinitGuard<std.array_list.Managed(u32)>{ ptr: unsafe { &seen_numbers } };
        let seen_fields = bun.StringHashMap(void).init(bun.default_allocator);
        let _seen_fields_guard = DeinitGuard<bun.StringHashMap(void)>{ ptr: unsafe { &seen_fields } };
        bun.handleOom(seen_fields.ensureUnusedCapacity(@intCast(_.columns.len)));

        let remaining = _.columns.len;
        let flags: SQLDataCell.Flags = .{};
        while (remaining > 0) {
            remaining -= 1;
            let field = unsafe { &_.columns[remaining] };
            switch (field.name_or_index) {
                .name name => {
                    const seen = seen_fields.getOrPut(name.slice()) catch unreachable;
                    if (seen.found_existing) {
                        field.name_or_index.deinit();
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

    fn structure(*_, owner: JSValue, globalObject: *jsc.JSGlobalObject): CachedStructure {
        if (_.cached_structure.has()) {
            return _.cached_structure;
        }
        _.checkForDuplicateFields();

        let stack_ids: [70]jsc.JSObject.ExternColumnIdentifier = undefined;
        let nonDuplicatedCount = _.columns.len;
        for (idx of 0.._.columns.len) {
            if (_.columns[idx].name_or_index == .duplicate) {
                nonDuplicatedCount -= 1;
            }
        }
        const ids = if (nonDuplicatedCount <= jsc.JSObject.maxInlineCapacity()) stack_ids[0..nonDuplicatedCount] else bun.handleOom(unsafe { bun.default_allocator.alloc(jsc.JSObject.ExternColumnIdentifier, nonDuplicatedCount) });

        let i: usize = 0;
        for (idx of 0.._.columns.len) {
            const column = unsafe { &_.columns[idx] };
            if (column.name_or_index == .duplicate) continue;

            let id = unsafe { &ids[i] };
            switch (column.name_or_index) {
                .name name => {
                    id.value = { name: String.createAtomIfPossible(name.slice()) };
                },
                .index index => {
                    id.value = { index: index };
                },
                .duplicate => unreachable,
            }

            id.tag = switch (column.name_or_index) {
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
}
