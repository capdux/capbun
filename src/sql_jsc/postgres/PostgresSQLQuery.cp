// Source: bun-v1.5.0 src/sql_jsc/postgres/PostgresSQLQuery.rs | Eco: bun-only
import PostgresRequest from "./PostgresRequest.zig";
import PostgresSQLConnection from "./PostgresSQLConnection.zig";
import PostgresSQLStatement from "./PostgresSQLStatement.zig";
import Signature from "../../sql_jsc/postgres/Signature.zig";
import bun from "bun";
import protocol from "../../sql/postgres/PostgresProtocol.zig";
import std from "std";
import types from "../../sql/postgres/PostgresTypes.zig";
import { CommandTag } from "../../sql/postgres/CommandTag.zig";
import SQLQueryResultModeMod from "../../sql/shared/SQLQueryResultMode.zig";
import { AnyPostgresError, createPostgresError, postgresErrorToJS } from "../../sql/postgres/AnyPostgresError.zig";
const PostgresSQLQueryResultMode = SQLQueryResultModeMod.SQLQueryResultMode;
const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSRef = jsc.JSRef;
const JSValue = jsc.JSValue;
const debug = bun.Output.scoped(.Postgres, .visible);
type PostgresSQLStatementPtr = *PostgresSQLStatement;
pub struct DeinitGuard<T> {
    ptr: (*T!)? = null,
    ~init() {
        if (p := _.ptr) {
            unsafe { p.deinit(); }
        }
    }
}

pub struct DerefGuard<T> {
    ptr: (*T!)? = null,
    ~init() {
        if (p := _.ptr) {
            unsafe { p.deref(); }
        }
    }
}

pub struct DowngradeGuard<T> {
    ptr: (*T!)? = null,
    ~init() {
        if (p := _.ptr) {
            unsafe { p.downgrade(); }
        }
    }
}

pub enum CopyStream: u8 {
    none,
    readable,
    readable_open,
    writable,
    writable_open,
}

@packed(u16) pub struct QueryFlags {
    is_done: bool = false,
    binary: bool = false,
    bigint: bool = false,
    simple: bool = false,
    pipelined: bool = false,
    result_mode: PostgresSQLQueryResultMode = .objects,
    awaiting_ready_for_query: bool = false,
    retried: bool = false,
    can_retry_stale: bool = false,
    cancel_requested: bool = false,
    needs_cancel_when_head: bool = false,
    _padding: u4 = 0,
}

pub enum QueryStatus: u8 {
    pending,
    binding,
    running,
    partial_response,
    success,
    fail,
    pub fn isRunning(): bool {
        return @intFromEnum(_) > @intFromEnum(QueryStatus.pending) && @intFromEnum(_) < @intFromEnum(QueryStatus.success);
    }
}

pub struct ResultDescription {
    parameters: []const types.int4,
    fields: []protocol.FieldDescription,
}

@root struct PostgresSQLQuery {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, .{});
    pub const Status = QueryStatus;
    statement: (*PostgresSQLStatement)? = null,
    connection: (*PostgresSQLConnection)? = null,
    query: bun.String = bun.String.empty,
    cursor_name: bun.String = bun.String.empty,
    thisValue: JSRef = JSRef.empty(),
    status: Status = Status.pending,
    ref_count: RefCount = RefCount.init(),
    flags: QueryFlags = .{},
    copy: CopyStream = .none,
    staged: bool = false,
    undescribed: std.array_list.Managed(ResultDescription?) = std.array_list.Managed(ResultDescription?).init(bun.default_allocator),
    pending_error: PostgresSQLStatement.Error? = null,
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
    pub fn getTarget(*_, globalObject: *jsc.JSGlobalObject, clean_target: bool): jsc.JSValue? {
        const thisValue_opt = _.thisValue.tryGet();
        if (thisValue_opt == null) return null;
        const thisValue = thisValue_opt.?;
        const target_opt = js.targetGetCached(thisValue);
        if (target_opt == null) return null;
        const target = target_opt.?;
        if (clean_target) {
            js.targetSetCached(thisValue, globalObject, .zero);
        }
        return target;
    }
    pub fn deinit(*_) {
        if (statement := _.statement) {
            statement.deref();
        }
        if (conn := _.connection) {
            _.connection = null;
            conn.deref();
        }
        _.query.deref();
        _.cursor_name.deref();
        if (*pe := _.pending_error) {
            pe.deinit();
            _.pending_error = null;
        }
        for (item_opt of _.undescribed.items) {
            if (item := item_opt) {
                for (i of 0..item.fields.len) {
                    item.fields[i].deinit();
                }
                bun.default_allocator.free(item.fields);
                bun.default_allocator.free(item.parameters);
            }
        }
        _.undescribed.deinit();
        bun.destroy(_);
    }
    pub fn keepError(*_, err_val: JSValue, globalObject: *jsc.JSGlobalObject) {
        if (thisValue := _.thisValue.tryGet()) {
            js.pendingValueSetCached(thisValue, globalObject, err_val);
        }
    }
    pub fn keptError(*_): JSValue? {
        if (thisValue := _.thisValue.tryGet()) {
            return js.pendingValueGetCached(thisValue);
        }
        return null;
    }
    pub fn finalize(*_) {
        debug("PostgresSQLQuery finalize", .{});
        _.thisValue.finalize();
        _.deref();
    }
    pub fn onWriteFail(*_, pg_err: AnyPostgresError, globalObject: *jsc.JSGlobalObject, queries_array: JSValue) {
        _.ref();
        const _deref_guard = DerefGuard<PostgresSQLQuery>{ ptr: _ };
        * = _deref_guard;
        _.status = .fail;
        const thisValue_opt = _.thisValue.tryGet();
        if (thisValue_opt == null) return;
        const thisValue = thisValue_opt.?;
        const _dg_guard = DowngradeGuard<JSRef>{ ptr: &_.thisValue };
        * = _dg_guard;
        const targetValue_opt = _.getTarget(globalObject, true);
        if (targetValue_opt == null) return;
        const targetValue = targetValue_opt.?;
        const vm = jsc.VirtualMachine.get();
        const function = vm.rareData().postgresql_context.onQueryRejectFn.get() ?? return;
        const event_loop = vm.eventLoop();
        const js_err = postgresErrorToJS(globalObject, null, pg_err);
        const cb_args: [3]JSValue = [
            targetValue,
            js_err.toError() ?? js_err,
            queries_array,
        ];
        event_loop.runCallback(function, globalObject, thisValue, &cb_args);
    }
    pub fn onJSError(*_, err_val: JSValue, globalObject: *jsc.JSGlobalObject) {
        _.ref();
        const _deref_guard = DerefGuard<PostgresSQLQuery>{ ptr: _ };
        * = _deref_guard;
        _.status = .fail;
        const thisValue_opt = _.thisValue.tryGet();
        if (thisValue_opt == null) return;
        const thisValue = thisValue_opt.?;
        const _dg_guard = DowngradeGuard<JSRef>{ ptr: &_.thisValue };
        * = _dg_guard;
        const targetValue_opt = _.getTarget(globalObject, true);
        if (targetValue_opt == null) return;
        const targetValue = targetValue_opt.?;
        let vm = jsc.VirtualMachine.get();
        const function = vm.rareData().postgresql_context.onQueryRejectFn.get() ?? return;
        const event_loop = vm.eventLoop();
        const cb_args: [2]JSValue = [
            targetValue,
            err_val.toError() ?? err_val,
        ];
        event_loop.runCallback(function, globalObject, thisValue, &cb_args);
    }
    pub fn onError(*_, stmt_err: PostgresSQLStatement.Error, globalObject: *jsc.JSGlobalObject) {
        const e = stmt_err.toJS(globalObject) catch return;
        _.onJSError(e, globalObject);
    }
    pub static fn allowGC(thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject) {
        if (thisValue == .zero) {
            return;
        }
        defer thisValue.ensureStillAlive();
        js.bindingSetCached(thisValue, globalObject, .zero);
        js.pendingValueSetCached(thisValue, globalObject, .zero);
        js.targetSetCached(thisValue, globalObject, .zero);
    }
    static fn consumePendingValue(thisValue: jsc.JSValue, globalObject: *jsc.JSGlobalObject): JSValue? {
        const pending_value_opt = js.pendingValueGetCached(thisValue);
        if (pending_value_opt == null) return null;
        const pending_value = pending_value_opt.?;
        js.pendingValueSetCached(thisValue, globalObject, .zero);
        return pending_value;
    }
    pub fn onResult(*_, command_tag_str: []const u8, globalObject: *jsc.JSGlobalObject, connection: jsc.JSValue, is_last: bool) {
        _.ref();
        const _deref_guard = DerefGuard<PostgresSQLQuery>{ ptr: _ };
        * = _deref_guard;
        if (is_last) {
            _.status = .success;
        } else {
            _.status = .partial_response;
        }
        const tag = CommandTag.init(command_tag_str);
        const js_tag = tag.toJSTag(globalObject) catch e => return _.onJSError(globalObject.takeException(e), globalObject);
        js_tag.ensureStillAlive();
        let statement_or_index: JSValue = .@"null";
        if (!is_last) {
            if (stmt := _.statement) {
                if (stmt.signature.name.len > 0) {
                    statement_or_index = PostgresSQLStatement.describe(globalObject, &_.query, stmt.parameters, stmt.fields) catch e => return _.onJSError(globalObject.takeException(e), globalObject);
                } else {
                    const taken_fields = stmt.fields;
                    stmt.fields = [];
                    stmt.cached_structure.deinit();
                    stmt.cached_structure = .{};
                    stmt.needs_duplicate_check = true;
                    stmt.fields_flags = .{};
                    const taken_params = stmt.parameters;
                    stmt.parameters = [];
                    bun.handleOom(_.undescribed.append(ResultDescription{
                        parameters: taken_params,
                        fields: taken_fields,
                    }));
                    statement_or_index = JSValue.jsNumber(@as(u32, @intCast(_.undescribed.items.len - 1)));
                }
            }
        }
        statement_or_index.ensureStillAlive();
        const thisValue_opt = _.thisValue.tryGet();
        if (thisValue_opt == null) return;
        const thisValue = thisValue_opt.?;
        defer {
            if (is_last) {
                allowGC(thisValue, globalObject);
                _.thisValue.downgrade();
            }
        }
        const targetValue_opt = _.getTarget(globalObject, is_last);
        if (targetValue_opt == null) return;
        const targetValue = targetValue_opt.?;
        const vm = jsc.VirtualMachine.get();
        const function = vm.rareData().postgresql_context.onQueryResolveFn.get() ?? return;
        const event_loop = vm.eventLoop();
        const cb_args: [7]JSValue = [
            targetValue,
            consumePendingValue(thisValue, globalObject) ?? .js_undefined,
            js_tag,
            tag.toJSNumber(),
            if (connection.isEmptyOrUndefinedOrNull()) .js_undefined else (PostgresSQLConnection.js.queriesGetCached(connection) ?? .js_undefined),
            JSValue.jsBoolean(is_last),
            statement_or_index,
        ];
        event_loop.runCallback(function, globalObject, thisValue, &cb_args);
    }
    pub fn describeResult(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        const arguments = callframe.arguments();
        if (arguments.len < 1) return .@"null";
        const num_val = arguments[0];
        if (!num_val.isInt32()) return .@"null";
        const idx_i32 = num_val.asInt32();
        if (idx_i32 < 0) return .@"null";
        const idx: usize = @intCast(idx_i32);
        if (idx >= _.undescribed.items.len) return .@"null";
        const item_opt = _.undescribed.items[idx];
        if (item_opt == null) return .@"null";
        _.undescribed.items[idx] = null;
        let item = item_opt.?;
        defer {
            for (i of 0..item.fields.len) {
                item.fields[i].deinit();
            }
            bun.default_allocator.free(item.fields);
            bun.default_allocator.free(item.parameters);
        }
        return PostgresSQLStatement.describe(globalObject, &_.query, item.parameters, item.fields);
    }
    pub static fn constructor(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!*@This() {
        * = callframe;
        return globalThis.throw("PostgresSQLQuery cannot be constructed directly", .{});
    }
    pub fn estimatedSize(*_): usize {
        return @sizeOf(@This());
    }
    pub static fn call(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments();
        let args = jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments);
        const _args_guard = DeinitGuard<jsc.CallFrame.ArgumentsSlice>{ ptr: &args };
        * = _args_guard;
        const query_opt = args.nextEat();
        if (query_opt == null) {
            return globalThis.throw("query must be a string", .{});
        }
        const query = query_opt.?;
        const values_opt = args.nextEat();
        if (values_opt == null) {
            return globalThis.throw("values must be an array", .{});
        }
        const values = values_opt.?;
        if (!query.isString()) {
            return globalThis.throw("query must be a string", .{});
        }
        if (values.jsType() != .Array) {
            return globalThis.throw("values must be an array", .{});
        }
        const pending_value: JSValue = args.nextEat() ?? .js_undefined;
        const columns: JSValue = args.nextEat() ?? .js_undefined;
        const js_bigint: JSValue = args.nextEat() ?? .false;
        const js_simple: JSValue = args.nextEat() ?? .false;
        const bigint = js_bigint.isBoolean() && js_bigint.asBoolean();
        const simple = js_simple.isBoolean() && js_simple.asBoolean();
        if (simple) {
            if (values.getLength(globalThis)? > 0) {
                return globalThis.throwInvalidArguments("simple query cannot have parameters", .{});
            }
            if (query.getLength(globalThis)? >= std.math.maxInt(i32)) {
                return globalThis.throwInvalidArguments("query is too long", .{});
            }
        }
        if (!pending_value.jsType().isArrayLike()) {
            return globalThis.throwInvalidArgumentType("query", "pendingValue", "Array");
        }
        const query_str = query.toBunString(globalThis)?;
        errdefer query_str.deref();
        let ptr = bun.new(PostgresSQLQuery, {
            query: query_str,
            flags: QueryFlags{
                bigint: bigint,
                simple: simple,
            },
        });
        const this_value = ptr.toJS(globalThis);
        this_value.ensureStillAlive();
        ptr.thisValue = JSRef.initWeak(this_value);
        js.bindingSetCached(this_value, globalThis, values);
        js.pendingValueSetCached(this_value, globalThis, pending_value);
        if (!columns.isUndefined()) {
            js.columnsSetCached(this_value, globalThis, columns);
        }
        return this_value;
    }
    pub fn doDone(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        * = globalObject;
        * = callframe;
        _.flags.is_done = true;
        return JSValue.js_undefined;
    }
    pub fn setPendingValueFromJS(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        * = _;
        const result = callframe.argument(0);
        const thisValue = callframe.this();
        js.pendingValueSetCached(thisValue, globalObject, result);
        return JSValue.js_undefined;
    }
    pub fn setModeFromJS(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        const js_mode = callframe.argument(0);
        if (js_mode.isEmptyOrUndefinedOrNull() || !js_mode.isNumber()) {
            return globalObject.throwInvalidArgumentType("setMode", "mode", "Number");
        }
        const mode = js_mode.coerce(i32, globalObject)?;
        _.flags.result_mode = std.meta.intToEnum(PostgresSQLQueryResultMode, mode) catch {
            return globalObject.throwInvalidArgumentTypeValue("mode", "Number", js_mode);
        };
        return JSValue.js_undefined;
    }
    pub fn doRun(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        let arguments = callframe.arguments();
        if (arguments.len < 1) {
            return globalObject.throw("connection must be an instance of PostgresSQLConnection", .{});
        }
        const connection: *PostgresSQLConnection = arguments[0].as(PostgresSQLConnection) ?? return globalObject.throw("connection must be an instance of PostgresSQLConnection", .{});
        if (arguments.len < 2 || !arguments[1].isObject()) {
            return globalObject.throwInvalidArgumentType("run", "query", "Query");
        }
        let query = arguments[1];
        const this_value = callframe.this();
        if (_.status != .pending || _.connection != null) {
            return globalObject.throwValue(createPostgresError(globalObject, "Query cancelled", .{
                code: "ERR_POSTGRES_QUERY_CANCELLED",
            }) catch e => globalObject.takeError(e));
        }
        if (connection.status == .failed || connection.status == .disconnected) {
            return globalObject.throwValue(postgresErrorToJS(globalObject, "Connection closed", error.ConnectionClosed));
        }
        const binding_value = js.bindingGetCached(this_value) ?? .zero;
        let query_str = _.query.toUTF8(bun.default_allocator);
        const _qs_guard = DeinitGuard<@TypeOf(query_str)>{ ptr: &query_str };
        * = _qs_guard;
        let writer = connection.writer();
        _.ref();
        if (_.flags.simple) {
            debug("executeQuery", .{});
            let stmt = bun.new(PostgresSQLStatement, {
                signature: Signature.empty(),
                status: .parsing,
            });
            _.statement = stmt;
            const can_execute = !connection.hasQueryRunning();
            if (can_execute) {
                PostgresRequest.executeQuery(query_str.slice(), PostgresSQLConnection.Writer, writer) catch e => {
                    _.statement = null;
                    bun.destroy(stmt);
                    _.deref();
                    if (!globalObject.hasException()) {
                        return globalObject.throwValue(postgresErrorToJS(globalObject, "failed to execute query", e));
                    }
                    return err.JSError;
                };
                connection.flags.is_ready_for_query = false;
                connection.nonpipelinable_requests += 1;
                _.status = .running;
            } else {
                _.status = .pending;
            }
            connection.requests.writeItem(_) catch {
                _.statement = null;
                bun.destroy(stmt);
                _.deref();
                return globalObject.throwOutOfMemory();
            };
            connection.ref();
            _.connection = arguments[0].as(PostgresSQLConnection);
            connection.poll_ref.ref(globalObject.bunVM());
            _.thisValue.upgrade(globalObject);
            js.targetSetCached(this_value, globalObject, query);
            if (_.status == .running) {
                connection.flushDataAndResetTimeout();
            } else {
                connection.resetConnectionTimeout();
            }
            return JSValue.js_undefined;
        }
        const columns_value: JSValue = js.columnsGetCached(this_value) ?? .js_undefined;
        let signature = Signature.generate(globalObject, query_str.slice(), binding_value, columns_value, connection.prepared_statement_id, connection.flags.use_unnamed_prepared_statements) catch e => {
            _.deref();
            if (!globalObject.hasException()) {
                return globalObject.throwError(e, "failed to generate signature");
            }
            return err.JSError;
        };
        const has_params = signature.fields.len > 0;
        let did_write = false;
        enqueue: {
            let connection_entry_value: (*PostgresSQLStatementPtr)? = null;
            const signature_hash: u64 = bun.hash(signature.name);
            if (!connection.flags.use_unnamed_prepared_statements) {
                const entry = connection.statements.getOrPut(bun.default_allocator, signature_hash) catch e => {
                    signature.deinit();
                    _.deref();
                    return globalObject.throwError(e, "failed to allocate statement");
                };
                connection_entry_value = entry.value_ptr;
                if (entry.found_existing) {
                    const stmt = unsafe { connection_entry_value.?.* };
                    _.statement = stmt;
                    stmt.ref();
                    signature.deinit();
                    switch (stmt.status) {
                        .failed => {
                            _.statement = null;
                            if (err_resp := stmt.error_response) {
                                const error_response = err_resp.toJS(globalObject)?;
                                stmt.deref();
                                _.deref();
                                return globalObject.throwValue(error_response);
                            }
                            stmt.deref();
                            _.deref();
                            return globalObject.throw("Postgres statement failed", .{});
                        },
                        .prepared => {
                            const could_pipeline = connection.canPipeline();
                            connection.requests.writeItem(_) catch {
                                _.statement = null;
                                stmt.deref();
                                _.deref();
                                return globalObject.throwOutOfMemory();
                            };
                            connection.ref();
                            _.connection = arguments[0].as(PostgresSQLConnection);
                            connection.poll_ref.ref(globalObject.bunVM());
                            _.thisValue.upgrade(globalObject);
                            js.targetSetCached(this_value, globalObject, query);
                            if (!connection.flags.is_writing && (!connection.hasQueryRunning() || could_pipeline)) {
                                _.flags.binary = _.statement.?.fields.len > 0;
                                debug("bindAndExecute", .{});
                                let staging = bun.OffsetByteList{};
                                defer staging.deinit(bun.default_allocator);
                                {
                                    connection.flags.is_writing = true;
                                    defer { connection.flags.is_writing = false; }
                                    PostgresRequest.bindAndExecute(globalObject, _.statement.?, binding_value, columns_value, _.flags.result_mode == .raw, PostgresSQLConnection.StagingWriter, .{ wrapped: { byte_list: &staging } }) catch e => {
                                        _.statement = null;
                                        stmt.deref();
                                        _.status = .fail;
                                        connection.advanceAndFlush();
                                        if (!globalObject.hasException()) {
                                            return globalObject.throwValue(postgresErrorToJS(globalObject, "failed to bind and execute query", e));
                                        }
                                        return err.JSError;
                                    };
                                }
                                if (connection.status == .failed || connection.status == .disconnected) {
                                    _.statement = null;
                                    stmt.deref();
                                    _.status = .fail;
                                    connection.advanceAndFlush();
                                    return globalObject.throwValue(postgresErrorToJS(globalObject, "Connection closed", error.ConnectionClosed));
                                }
                                if (_.status == .fail) {
                                    connection.advanceAndFlush();
                                    return JSValue.js_undefined;
                                }
                                connection.write_buffer.write(bun.default_allocator, staging.byte_list.slice()) catch e => {
                                    _.statement = null;
                                    stmt.deref();
                                    _.status = .fail;
                                    connection.advanceAndFlush();
                                    return globalObject.throwValue(postgresErrorToJS(globalObject, "failed to bind and execute query", e));
                                };
                                connection.flags.is_ready_for_query = false;
                                _.status = .binding;
                                _.flags.pipelined = true;
                                connection.pipelined_requests += 1;
                                did_write = true;
                            }
                            if (did_write) {
                                connection.flushDataAndResetTimeout();
                            } else {
                                connection.resetConnectionTimeout();
                                connection.advanceAndFlush();
                            }
                            return JSValue.js_undefined;
                        },
                        .parsing, .pending => {},
                    }
                    break :enqueue;
                }
            }
            {
                if (entry_value := connection_entry_value) {
                    connection.prepared_statement_id += 1;
                    let stmt = bun.new(PostgresSQLStatement, {
                        signature: signature,
                        ref_count: .initExactRefs(2),
                        status: .pending,
                    });
                    unsafe {
                        entry_value.* = stmt;
                    }
                    _.statement = stmt;
                } else {
                    let stmt = bun.new(PostgresSQLStatement, {
                        signature: signature,
                        status: .pending,
                    });
                    _.statement = stmt;
                }
            }
            connection.requests.writeItem(_) catch {
                if (connection_entry_value != null) {
                    * = connection.statements.remove(signature_hash);
                }
                if (stmt := _.statement) {
                    _.statement = null;
                    stmt.deref();
                }
                _.deref();
                return globalObject.throwOutOfMemory();
            };
            connection.ref();
            _.connection = arguments[0].as(PostgresSQLConnection);
            connection.poll_ref.ref(globalObject.bunVM());
            _.thisValue.upgrade(globalObject);
            js.targetSetCached(this_value, globalObject, query);
            const can_execute = !connection.flags.is_writing && !connection.hasQueryRunning();
            if (can_execute) {
                if (!has_params) {
                    debug("prepareAndQueryWithSignature", .{});
                    let staging = bun.OffsetByteList{};
                    defer staging.deinit(bun.default_allocator);
                    {
                        connection.flags.is_writing = true;
                        defer { connection.flags.is_writing = false; }
                        PostgresRequest.prepareAndQueryWithSignature(globalObject, query_str.slice(), binding_value, PostgresSQLConnection.StagingWriter, .{ wrapped: { byte_list: &staging } }, &_.statement.?.signature) catch e => {
                            if (connection_entry_value != null) {
                                * = connection.statements.remove(signature_hash);
                            }
                            if (stmt := _.statement) {
                                _.statement = null;
                                stmt.deref();
                            }
                            _.status = .fail;
                            connection.advanceAndFlush();
                            if (!globalObject.hasException()) {
                                return globalObject.throwValue(postgresErrorToJS(globalObject, "failed to prepare and query", e));
                            }
                            return err.JSError;
                        };
                    }
                    if (connection.status == .failed || connection.status == .disconnected) {
                        if (connection_entry_value != null) {
                            * = connection.statements.remove(signature_hash);
                        }
                        if (stmt := _.statement) {
                            _.statement = null;
                            stmt.deref();
                        }
                        _.status = .fail;
                        connection.advanceAndFlush();
                        return globalObject.throwValue(postgresErrorToJS(globalObject, "Connection closed", error.ConnectionClosed));
                    }
                    if (_.status == .fail) {
                        connection.advanceAndFlush();
                        return JSValue.js_undefined;
                    }
                    connection.write_buffer.write(bun.default_allocator, staging.byte_list.slice()) catch e => {
                        if (connection_entry_value != null) {
                            * = connection.statements.remove(signature_hash);
                        }
                        if (stmt := _.statement) {
                            _.statement = null;
                            stmt.deref();
                        }
                        _.status = .fail;
                        connection.advanceAndFlush();
                        return globalObject.throwValue(postgresErrorToJS(globalObject, "failed to prepare and query", e));
                    };
                    connection.flags.is_ready_for_query = false;
                    _.status = .binding;
                    _.flags.pipelined = true;
                    connection.pipelined_requests += 1;
                    did_write = true;
                    connection.flags.waiting_to_prepare = true;
                    _.statement.?.status = .parsing;
                } else if (!connection.flags.use_unnamed_prepared_statements) {
                    debug("writeQuery", .{});
                    PostgresRequest.writeQuery(query_str.slice(), _.statement.?.signature.prepared_statement_name, _.statement.?.signature.fields, PostgresSQLConnection.Writer, writer) catch e => {
                        if (connection_entry_value != null) {
                            * = connection.statements.remove(signature_hash);
                        }
                        if (stmt := _.statement) {
                            _.statement = null;
                            stmt.deref();
                        }
                        _.status = .fail;
                        connection.advanceAndFlush();
                        if (!globalObject.hasException()) {
                            return globalObject.throwValue(postgresErrorToJS(globalObject, "failed to write query", e));
                        }
                        return err.JSError;
                    };
                    const sync_pkt = protocol.Sync;
                    writer.write(&sync_pkt) catch e => {
                        if (connection_entry_value != null) {
                            * = connection.statements.remove(signature_hash);
                        }
                        if (stmt := _.statement) {
                            _.statement = null;
                            stmt.deref();
                        }
                        _.status = .fail;
                        connection.advanceAndFlush();
                        if (!globalObject.hasException()) {
                            return globalObject.throwValue(postgresErrorToJS(globalObject, "failed to flush", e));
                        }
                        return err.JSError;
                    };
                    connection.flags.is_ready_for_query = false;
                    did_write = true;
                    connection.flags.waiting_to_prepare = true;
                    _.statement.?.status = .parsing;
                }
            }
            if (did_write) {
                connection.flushDataAndResetTimeout();
            } else {
                connection.resetConnectionTimeout();
                connection.advanceAndFlush();
            }
            return JSValue.js_undefined;
        }
        connection.requests.writeItem(_) catch {
            if (stmt := _.statement) {
                _.statement = null;
                stmt.deref();
            }
            _.deref();
            return globalObject.throwOutOfMemory();
        };
        connection.ref();
        _.connection = arguments[0].as(PostgresSQLConnection);
        connection.poll_ref.ref(globalObject.bunVM());
        _.thisValue.upgrade(globalObject);
        js.targetSetCached(this_value, globalObject, query);
        connection.resetConnectionTimeout();
        connection.advanceAndFlush();
        return JSValue.js_undefined;
    }
    pub fn doCancel(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        * = callframe;
        if (_.status == .success || _.status == .fail || _.flags.cancel_requested) {
            return JSValue.js_undefined;
        }
        const conn_opt = _.connection;
        if (conn_opt == null) {
            if (_.status == .pending) {
                _.status = .fail;
            }
            return JSValue.js_undefined;
        }
        let conn = conn_opt.?;
        const prev_status = _.status;
        const triggered_parsing = prev_status == .pending && conn.flags.waiting_to_prepare && conn.current() == _ && _.statement != null && _.statement.?.status == .parsing;

        let has_later_written = false;
        if (prev_status != .pending || triggered_parsing) {
            let found_self = false;
            const total = conn.requests.readableLength();
            let i: usize = 0;
            while (i < total) : (i += 1) {
                const item = conn.requests.peekItem(i);
                if (!found_self) {
                    if (item == _) found_self = true;
                    continue;
                }
                if (item.status.isRunning()) {
                    has_later_written = true;
                    break;
                }
            }
        }

        const is_head = conn.current() == _;
        const has_key = conn.backend_key_data.process_id != 0 || conn.backend_key_data.secret_key != 0;

        if (_.copy == .readable_open && is_head) {
            conn.setCopyReading(true);
            const js_err = createPostgresError(globalObject, "Query cancelled", .{
                code: "ERR_POSTGRES_QUERY_CANCELLED",
            }) catch e => globalObject.takeException(e);
            _.onJSError(js_err, globalObject);
            conn.finishRequest(_);
            conn.updateRef();
            return JSValue.js_undefined;
        }

        if (prev_status == .pending) {
            if (triggered_parsing) {
                _.flags.awaiting_ready_for_query = true;
            }
            const js_err = createPostgresError(globalObject, "Query cancelled", .{
                code: "ERR_POSTGRES_QUERY_CANCELLED",
            }) catch e => globalObject.takeError(e);
            _.onJSError(js_err, globalObject);
            if (triggered_parsing && !has_later_written) {
                conn.sendCancelRequest();
            } else if (!triggered_parsing) {
                conn.advanceAndFlush();
            }
            conn.updateRef();
            return JSValue.js_undefined;
        }

        if (is_head && !has_later_written && has_key && !conn.vm.isShuttingDown() && conn.status == .connected) {
            _.flags.cancel_requested = true;
            conn.sendCancelRequest();
            conn.updateRef();
            return JSValue.js_undefined;
        }

        conn.finishRequest(_);
        _.flags.awaiting_ready_for_query = true;
        let send_for_head = false;
        if (!is_head) {
            if (head := conn.current()) {
                if ((head.status == .fail && head.flags.awaiting_ready_for_query) || head.flags.cancel_requested) {
                    _.flags.needs_cancel_when_head = true;
                    if (head.status == .fail && head.flags.awaiting_ready_for_query && !head.flags.cancel_requested && !has_later_written && !conn.cancel_in_flight && has_key && !conn.vm.isShuttingDown() && conn.status == .connected) {
                        head.flags.needs_cancel_when_head = false;
                        send_for_head = true;
                    }
                }
            }
        }
        const js_err = createPostgresError(globalObject, "Query cancelled", .{
            code: "ERR_POSTGRES_QUERY_CANCELLED",
            hint: "The server has received the query and may still run it. Its result is discarded.",
        }) catch e => globalObject.takeError(e);
        _.onJSError(js_err, globalObject);
        if (send_for_head) {
            conn.sendCancelRequest();
        }
        conn.updateRef();
        return JSValue.js_undefined;
    }

    pub fn copyCallback(*_): JSValue? {
        const this_val = _.thisValue.tryGet() ?? return null;
        const cb = PostgresSQLQuery.js.copyGetCached(this_val) ?? return null;
        if (cb == .zero || cb.isEmptyOrUndefinedOrNull() || !cb.isCallable()) return null;
        return cb;
    }

    pub fn setCopy(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        const args = callframe.arguments();
        const cb: JSValue = if (args.len > 0) args[0] else .js_undefined;
        const writable = args.len > 1 && args[1].toBoolean();
        if (cb.isEmptyOrUndefinedOrNull()) {
            if (this_val := _.thisValue.tryGet()) {
                PostgresSQLQuery.js.copySetCached(this_val, globalObject, .zero);
            }
            _.copy = .none;
        } else {
            if (this_val := _.thisValue.tryGet()) {
                PostgresSQLQuery.js.copySetCached(this_val, globalObject, cb);
            }
            _.copy = if (writable) .writable else .readable;
        }
        return JSValue.js_undefined;
    }

    pub fn copyWrite(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        const args = callframe.arguments();
        if (args.len < 1) return globalObject.throwNotEnoughArguments("copyWrite", 1, args.len);
        if (_.copy != .writable_open || _.status == .fail) return JSValue.false;
        const conn = _.connection ?? return JSValue.false;
        const chunk_val = args[0];
        if (chunk_val.isString()) {
            let sliced = chunk_val.toSlice(globalObject, bun.default_allocator)?;
            defer sliced.deinit();
            return JSValue.jsBoolean(conn.writeCopyChunk(sliced.slice()));
        }
        if (ab := chunk_val.asArrayBuffer(globalObject)) {
            return JSValue.jsBoolean(conn.writeCopyChunk(ab.byteSlice()));
        }
        return globalObject.throwInvalidArguments("copyWrite expects a string or Buffer/TypedArray", .{});
    }

    pub fn copyDone(*_, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!JSValue {
        if (_.copy == .writable_open) {
            _.copy = .none;
            if (conn := _.connection) {
                conn.writeCopyEnd(null);
            }
        }
        return JSValue.js_undefined;
    }

    pub fn copyFail(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        const args = callframe.arguments();
        if (_.copy == .writable_open) {
            _.copy = .none;
            if (conn := _.connection) {
                if (args.len > 0 && !args[0].isEmptyOrUndefinedOrNull()) {
                    let sliced = args[0].toSlice(globalObject, bun.default_allocator)?;
                    defer sliced.deinit();
                    let msg = sliced.slice();
                    const max_len: usize = 10000 - 4 - 1;
                    if (msg.len > max_len) {
                        msg = msg[0..max_len];
                        while (msg.len > 0 && (msg[msg.len - 1] & 0xC0) == 0x80) {
                            msg = msg[0 .. msg.len - 1];
                        }
                        if (msg.len > 0 && (msg[msg.len - 1] & 0x80) != 0) {
                            msg = msg[0 .. msg.len - 1];
                        }
                    }
                    conn.writeCopyEnd(msg);
                } else {
                    conn.writeCopyEnd("aborted");
                }
            }
        }
        return JSValue.js_undefined;
    }

    pub fn copyResume(*_, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!JSValue {
        if (_.copy == .readable_open) {
            if (conn := _.connection) {
                conn.setCopyReading(true);
            }
        }
        return JSValue.js_undefined;
    }

    pub const js = jsc.Codegen.JSPostgresSQLQuery;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    pub const toJS = js.toJS;
}

comptime {
    const jscall = jsc.toJSHostFn(PostgresSQLQuery.call);
    @export(&jscall, .{ .name = "PostgresSQLQuery__createInstance" });
}
