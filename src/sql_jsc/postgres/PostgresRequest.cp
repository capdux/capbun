// Source: bun-v1.5.0 src/sql_jsc/postgres/PostgresRequest.rs | Eco: bun-only
import PostgresSQLConnection from "./PostgresSQLConnection.zig";
import PostgresSQLQuery from "./PostgresSQLQuery.zig";
import PostgresSQLStatement from "./PostgresSQLStatement.zig";
import Signature from "../../sql_jsc/postgres/Signature.zig";
import protocol from "../../sql/postgres/PostgresProtocol.zig";
import std from "std";
import { QueryBindingIterator } from "../../sql_jsc/shared/QueryBindingIterator.zig";
import types from "../../sql/postgres/PostgresTypes.zig";
import bun from "bun";

const AnyPostgresError = types.AnyPostgresError;
const int4 = types.int4;
const short = types.short;
const String = bun.String;
const jsc = bun.jsc;
const JSValue = jsc.JSValue;
const debug = bun.Output.scoped(.Postgres, .visible);
const max_parameters = std.math.maxInt(u16);

type PostgresSQLQueryPtr = *PostgresSQLQuery;
pub const Queue = bun.LinearFifo(PostgresSQLQueryPtr, .Dynamic);

struct DerefGuard<T> {
    val: T,

    ~init() {
        _.val.deref();
    }
}

struct DeinitGuard<T> {
    val: T,

    ~init() {
        _.val.deinit();
    }
}

fn isList(js_type: jsc.JSValue.JSType): bool {
    return js_type.isArray() || js_type == .Int32Array;
}

fn isBytes(js_type: jsc.JSValue.JSType): bool {
    return js_type.isArrayBufferLike() && js_type != .Int32Array;
}

/// `null` is SQL NULL, which fits every type.
pub fn declaredTypes(globalObject: *jsc.JSGlobalObject, values: JSValue): bun.JSError!std.array_list.Managed(int4?) {
    let iter = jsc.JSArrayIterator.init(values, globalObject)?;
    let declared = std.array_list.Managed(int4?).init(bun.default_allocator);
    errdefer declared.deinit();
    const cap = @min(@as(usize, iter.len), @as(usize, max_parameters));
    bun.handleOom(declared.ensureTotalCapacity(cap));
    while (value := iter.next()?) {
        if (value.isEmptyOrUndefinedOrNull()) {
            bun.handleOom(declared.append(null));
        } else {
            const tag = types.Tag.fromJS(globalObject, value)?;
            bun.handleOom(declared.append(@intFromEnum(tag)));
        }
    }
    return declared;
}

pub fn needsParameterTypes(globalObject: *jsc.JSGlobalObject, values: JSValue): bun.JSError!bool {
    if (values.isEmptyOrUndefinedOrNull()) {
        return false;
    }
    let iter = jsc.JSArrayIterator.init(values, globalObject)?;
    while (value := iter.next()?) {
        const js_type = value.jsType();
        if (!js_type.isObject() ||
            js_type.isStringLike() ||
            js_type == .JSDate ||
            isBytes(js_type))
        {
            continue;
        }
        if (isList(js_type) || value.implementsToString(globalObject)?) {
            return true;
        }
    }
    return false;
}

fn shouldForceText(tag: types.Tag, value: JSValue): bool {
    if (!tag.isParamBinarySupported()) return false;
    if (value.isEmptyOrUndefinedOrNull()) return true;
    if (value.isString()) return true;
    if (value.isDate()) {
        if (tag != .timestamp && tag != .timestamptz) return true;
        const ts = value.getUnixTimestamp();
        if (std.math.isNan(ts) || std.math.isInf(ts)) return true;
        return false;
    }
    if (value.isCell()) {
        const js_type = value.jsType();
        if (isList(js_type)) {
            if (js_type == .Int32Array && tag == .bytea) return false;
            return true;
        }
        if (js_type.isObject() && !js_type.isStringLike() && !isBytes(js_type) && js_type != .HeapBigInt) {
            return true;
        }
    }
    return false;
}

fn writeStringEncoded(as_json: bool, escape_pg_array: bool, globalObject: *jsc.JSGlobalObject, value: JSValue, comptime Context: type, writer: protocol.NewWriter(Context)): void! {
    let str_guard = DerefGuard<bun.String>{ val: bun.String.empty };
    if (as_json) {
        value.jsonStringifyFast(globalObject, &str_guard.val)?;
    } else {
        const str_val = String.fromJS(value, globalObject)?;
        if (str_val.tag == .Dead) return err.OutOfMemory;
        str_guard.val = str_val;
    }
    const raw_slice = str_guard.val.toUTF8WithoutRef(bun.default_allocator);
    let slice_guard = DeinitGuard<@TypeOf(raw_slice)>{ val: raw_slice };
    const slice = slice_guard.val.slice();
    if (escape_pg_array) {
        let start: usize = 0;
        for (idx of 0..slice.len) {
            const i = @as(usize, @intCast(idx));
            const ch = slice[i];
            if (ch == '"' || ch == '\\') {
                if (i > start) writer.write(slice[start..i])?;
                writer.write(if (ch == '"') "\\\"" else "\\\\")?;
                start = i + 1;
            }
        }
        if (start < slice.len) writer.write(slice[start..])?;
    } else {
        const l = writer.length()?;
        writer.write(slice)?;
        l.writeExcludingSelf()?;
    }
}

fn writePgArray(tag: types.Tag, globalObject: *jsc.JSGlobalObject, value: JSValue, comptime Context: type, writer: protocol.NewWriter(Context)): void! {
    const l = writer.length()?;
    writer.write("{")?;
    const delim: []const u8 = if (tag == .box_array) ";" else ",";
    const is_json_arr = tag == .json_array || tag == .jsonb_array;
    let arr_iter = jsc.JSArrayIterator.init(value, globalObject)?;
    let first = true;
    while (elem := arr_iter.next()?) {
        if (!first) writer.write(delim)?;
        first = false;
        if (elem.isEmptyOrUndefinedOrNull()) {
            writer.write("NULL")?;
            continue;
        }
        writer.write("\"")?;
        writeStringEncoded(is_json_arr, true, globalObject, elem, Context, writer)?;
        writer.write("\"")?;
    }
    writer.write("}")?;
    l.writeExcludingSelf()?;
}

pub fn writeBind(
    name: []const u8,
    cursor_name: bun.String,
    globalObject: *jsc.JSGlobalObject,
    values_array: JSValue,
    columns_value: JSValue,
    parameter_fields: []const int4,
    result_fields: []const protocol.FieldDescription,
    is_raw: bool,
    comptime Context: type,
    writer: protocol.NewWriter(Context),
): void! {
    writer.write("B")?;
    const length = writer.length()?;

    writer.String(cursor_name)?;
    writer.@"string"(name)?;

    if (parameter_fields.len > max_parameters) {
        return err.TooManyParameters;
    }

    const len: u16 = @intCast(parameter_fields.len);
    writer.short(len)?;

    let iter = QueryBindingIterator.init(values_array, columns_value, globalObject)?;
    for (i of 0..len) {
        const parameter_field = parameter_fields[i];
        const is_custom_type = std.math.maxInt(short) < parameter_field;
        const tag: types.Tag = if (is_custom_type) .text else @enumFromInt(@as(short, @intCast(parameter_field)));

        iter.to(@intCast(i));
        const val_opt = iter.next()?;
        if (val_opt == null && iter.anyFailed()) {
            return err.InvalidQueryBinding;
        }
        const force_text = is_custom_type || (tag.isParamBinarySupported() && brk: {
            if (value := val_opt) {
                break :brk shouldForceText(tag, value);
            }
            break :brk false;
        });

        if (force_text) {
            writer.short(0)?;
            continue;
        }

        writer.short(tag.paramFormatCode())?;
    }

    writer.short(len)?;

    debug("Bind: {f} ({d} args)", .{ bun.fmt.quote(name), len });
    iter.to(0);
    let i: usize = 0;
    while (value := iter.next()?) {
        defer i += 1;
        const tag: types.Tag = brk: {
            if (i >= len) {
                break :brk .text;
            }
            const parameter_field = parameter_fields[i];
            const is_custom_type = std.math.maxInt(short) < parameter_field;
            break :brk if (is_custom_type) .text else @enumFromInt(@as(short, @intCast(parameter_field)));
        };
        if (value.isEmptyOrUndefinedOrNull()) {
            debug("  -> NULL", .{});
            writer.int4(@bitCast(@as(i32, -1)))?;
            continue;
        }
        if (comptime bun.Environment.enable_logs) {
            debug("  -> {s}", .{tag.tagName() ?? "(unknown)"});
        }

        if (!tag.isParamBinarySupported() || shouldForceText(tag, value)) {
            const is_json = tag == .json || tag == .jsonb;
            if (value.isDate()) {
                const ts = value.getUnixTimestamp();
                if (std.math.isNan(ts) || std.math.isInf(ts)) {
                    const l = writer.length()?;
                    writer.write("Invalid Date")?;
                    l.writeExcludingSelf()?;
                } else if (is_json) {
                    writeStringEncoded(true, false, globalObject, value, Context, writer)?;
                } else {
                    let iso_buf: [28]u8 = undefined;
                    const iso = value.toISOString(globalObject, &iso_buf);
                    if (tag == .time || tag == .timetz) {
                        if (t_idx := std.mem.indexOfScalar(u8, iso, 'T')) iso_buf[t_idx] = ' ';
                    }
                    const l = writer.length()?;
                    writer.write(iso_buf[0..iso.len])?;
                    l.writeExcludingSelf()?;
                }
            } else if (value.isCell()) {
                const js_type = value.jsType();
                if (isList(js_type) && !is_json && tag.isArray()) {
                    writePgArray(tag, globalObject, value, Context, writer)?;
                } else {
                    const is_plain_obj = !isList(js_type) && js_type.isObject() && !js_type.isStringLike() && !isBytes(js_type) && js_type != .HeapBigInt && !(value.implementsToString(globalObject)?);
                    writeStringEncoded(is_json || is_plain_obj, false, globalObject, value, Context, writer)?;
                }
            } else {
                writeStringEncoded(is_json, false, globalObject, value, Context, writer)?;
            }
            continue;
        }

        switch (tag) {
            .@"bool" => {
                const l = writer.length()?;
                const b: [1]u8 = [@intFromBool(value.toBoolean())];
                writer.write(&b)?;
                l.writeExcludingSelf()?;
            },
            .timestamp, .timestamptz => {
                const l = writer.length()?;
                writer.int8(types.date.fromJS(globalObject, value)?)?;
                l.writeExcludingSelf()?;
            },
            .bytea => {
                let bytes: []const u8 = "";
                if (buf := value.asArrayBuffer(globalObject)) {
                    bytes = buf.byteSlice();
                }
                const l = writer.length()?;
                debug("    {d} bytes", .{bytes.len});

                writer.write(bytes)?;
                l.writeExcludingSelf()?;
            },
            .int4 => {
                const l = writer.length()?;
                writer.int4(@bitCast(value.coerceToInt32(globalObject)?))?;
                l.writeExcludingSelf()?;
            },
            .float8 => {
                const l = writer.length()?;
                writer.@"f64"(@bitCast(value.toNumber(globalObject)?))?;
                l.writeExcludingSelf()?;
            },
            else => writeStringEncoded(false, false, globalObject, value, Context, writer)?,
        }
    }

    let any_non_text_fields: bool = false;
    for (field of result_fields) {
        if (field.typeTag().isResultBinarySupported(is_raw)) {
            any_non_text_fields = true;
            break;
        }
    }

    if (any_non_text_fields) {
        if (result_fields.len > max_parameters) {
            return err.TooManyParameters;
        }
        writer.short(result_fields.len)?;
        for (field of result_fields) {
            writer.short(field.typeTag().resultFormatCode(is_raw))?;
        }
    } else {
        writer.short(0)?;
    }

    length.write()?;
}

pub fn writeQuery(
    query: []const u8,
    name: []const u8,
    params: []const int4,
    comptime Context: type,
    writer: protocol.NewWriter(Context),
): AnyPostgresError!void {
    {
        let q = protocol.Parse{
            name: name,
            params: params,
            query: query,
        };
        q.writeInternal(Context, writer)?;
        debug("Parse: {f}", .{bun.fmt.quote(query)});
    }

    {
        let d = protocol.Describe{
            p: { prepared_statement: name },
        };
        d.writeInternal(Context, writer)?;
        debug("Describe: {f}", .{bun.fmt.quote(name)});
    }
}

pub fn prepareAndQueryWithSignature(
    globalObject: *jsc.JSGlobalObject,
    query: []const u8,
    array_value: JSValue,
    comptime Context: type,
    writer: protocol.NewWriter(Context),
    signature: *Signature,
): AnyPostgresError!void {
    writeQuery(query, signature.prepared_statement_name, signature.fields, Context, writer)?;
    const empty_params: [0]int4 = undefined;
    const empty_fields: [0]protocol.FieldDescription = undefined;
    writeBind(signature.prepared_statement_name, bun.String.empty, globalObject, array_value, .zero, &empty_params, &empty_fields, false, Context, writer)?;
    let exec = protocol.Execute{
        p: { prepared_statement: signature.prepared_statement_name },
    };
    exec.writeInternal(Context, writer)?;

    const sync = protocol.Sync;
    writer.write(&sync)?;
}

pub fn bindAndExecute(
    globalObject: *jsc.JSGlobalObject,
    statement: *PostgresSQLStatement,
    array_value: JSValue,
    columns_value: JSValue,
    is_raw: bool,
    comptime Context: type,
    writer: protocol.NewWriter(Context),
): void! {
    writeBind(statement.signature.prepared_statement_name, bun.String.empty, globalObject, array_value, columns_value, statement.parameters, statement.fields, is_raw, Context, writer)?;
    let exec = protocol.Execute{
        p: { prepared_statement: statement.signature.prepared_statement_name },
    };
    exec.writeInternal(Context, writer)?;

    const sync = protocol.Sync;
    writer.write(&sync)?;
}

pub fn parseAndBindAndExecute(
    globalObject: *jsc.JSGlobalObject,
    query: []const u8,
    statement: *PostgresSQLStatement,
    array_value: JSValue,
    columns_value: JSValue,
    include_describe: bool,
    is_raw: bool,
    comptime Context: type,
    writer: protocol.NewWriter(Context),
): AnyPostgresError!void {
    const name = statement.signature.prepared_statement_name;

    {
        let q = protocol.Parse{
            name: name,
            params: statement.signature.fields,
            query: query,
        };
        q.writeInternal(Context, writer)?;
        debug("Parse: {f}", .{bun.fmt.quote(query)});
    }

    if (include_describe) {
        let d = protocol.Describe{
            p: { prepared_statement: name },
        };
        d.writeInternal(Context, writer)?;
        debug("Describe: {f}", .{bun.fmt.quote(name)});
    }

    const param_fields = if (statement.parameters.len > 0) statement.parameters else statement.signature.fields;
    const empty_fields: [0]protocol.FieldDescription = undefined;
    const result_fields: []const protocol.FieldDescription = &empty_fields;

    writeBind(name, bun.String.empty, globalObject, array_value, columns_value, param_fields, result_fields, is_raw, Context, writer)?;

    let exec = protocol.Execute{
        p: { prepared_statement: name },
    };
    exec.writeInternal(Context, writer)?;

    const sync = protocol.Sync;
    writer.write(&sync)?;
}

pub fn executeQuery(
    query: []const u8,
    comptime Context: type,
    writer: protocol.NewWriter(Context),
): void! {
    protocol.writeQuery(query, Context, writer)?;
}

pub fn onData(
    connection: *PostgresSQLConnection,
    comptime Context: type,
    reader: protocol.NewReader(Context),
): void! {
    while (true) {
        if (connection.status == .failed || connection.status == .disconnected) return;
        reader.markMessageStart();
        const c = reader.int(u8)?;
        debug("read: {c}", .{c});
        switch (c) {
            'D' => connection.on(.DataRow, Context, reader)?,
            'd' => connection.on(.CopyData, Context, reader)?,
            'A' => connection.on(.NotificationResponse, Context, reader)?,
            'S' => {
                if (connection.tls_status == .message_sent) {
                    bun.debugAssert(connection.tls_status.message_sent == 8);
                    connection.tls_status = .ssl_ok;
                    connection.setupTLS();
                    return;
                }
                connection.on(.ParameterStatus, Context, reader)?;
            },
            'Z' => connection.on(.ReadyForQuery, Context, reader)?,
            'C' => connection.on(.CommandComplete, Context, reader)?,
            '2' => connection.on(.BindComplete, Context, reader)?,
            '1' => connection.on(.ParseComplete, Context, reader)?,
            't' => connection.on(.ParameterDescription, Context, reader)?,
            'T' => connection.on(.RowDescription, Context, reader)?,
            'R' => connection.on(.Authentication, Context, reader)?,
            'n' => connection.on(.NoData, Context, reader)?,
            'K' => connection.on(.BackendKeyData, Context, reader)?,
            'E' => connection.on(.ErrorResponse, Context, reader)?,
            's' => connection.on(.PortalSuspended, Context, reader)?,
            '3' => connection.on(.CloseComplete, Context, reader)?,
            'G' => connection.on(.CopyInResponse, Context, reader)?,
            'N' => {
                if (connection.tls_status == .message_sent) {
                    connection.tls_status = .ssl_not_available;
                    debug("Server does not support SSL", .{});
                    switch (connection.ssl_mode) {
                        .require, .verify_ca, .verify_full => {
                            connection.fail("Server does not support SSL", err.TLSNotAvailable);
                            return;
                        },
                        else => {
                            connection.start();
                        },
                    }
                    continue;
                }
                connection.on(.NoticeResponse, Context, reader)?;
            },
            'I' => connection.on(.EmptyQueryResponse, Context, reader)?,
            'H' => connection.on(.CopyOutResponse, Context, reader)?,
            'c' => connection.on(.CopyDone, Context, reader)?,
            'W' => connection.on(.CopyBothResponse, Context, reader)?,
            else => {
                debug("Unknown message: {c}", .{c});
                const len = reader.length()?;
                if (len < 4) return error.InvalidMessageLength;
                const to_skip = len - 4;
                debug("to_skip: {d}", .{to_skip});
                reader.skip(@intCast(to_skip))?;
            },
        }
        if (connection.status == .failed || connection.status == .disconnected) return;
    }
}
