// AOT Phase 2G: Direct JS/TS entry source -> AOT Wire IR lowerer.
// Emits a single-block module body into dynamic Bytes, Strings, PropertyKeys, and Code tables.

import wire_records from "./wire_records.cp";

pub const StringEntry = struct {
    offset: u32,
    len: u32,
    name_class: u32,
    builtin_name: u32,
};

pub const LocalBinding = struct {
    name: []const u8,
    val_id: u32,
    is_boxed: bool = false,
};

pub const ModuleBinding = struct {
    name: []const u8,
    slot_pk: u32,
    import_prop_pk: u32 = wire_records.NONE,
    is_default_import: bool = false,
    export_prop_pk: u32 = wire_records.NONE,
    export_var_id: u32 = wire_records.NONE,
};

pub const ModuleExportEntry = struct {
    name: []const u8,
    name_str_id: u32,
    var_id: u32,
    reexport_dep_idx: u32 = wire_records.NONE,
    reexport_name: []const u8 = "",
    reexport_name_str_id: u32 = wire_records.NONE,
};

pub const CallArgs = struct {
    args: std.array_list.Managed(u32),
    has_spread: bool,
    spread_arr: u32,

    ~init() {
        _.args.deinit();
    }
};

fn isTestRunnerGlobal(name: []const u8): bool {
    return std.mem.eql(u8, name, "test")
        || std.mem.eql(u8, name, "it")
        || std.mem.eql(u8, name, "describe")
        || std.mem.eql(u8, name, "expect")
        || std.mem.eql(u8, name, "beforeAll")
        || std.mem.eql(u8, name, "beforeEach")
        || std.mem.eql(u8, name, "afterEach")
        || std.mem.eql(u8, name, "afterAll")
        || std.mem.eql(u8, name, "jest")
        || std.mem.eql(u8, name, "vi")
        || std.mem.eql(u8, name, "xit")
        || std.mem.eql(u8, name, "xtest")
        || std.mem.eql(u8, name, "xdescribe")
        || std.mem.eql(u8, name, "onTestFinished")
        || std.mem.eql(u8, name, "aroundEach")
        || std.mem.eql(u8, name, "aroundAll")
        || std.mem.eql(u8, name, "suite")
        || std.mem.eql(u8, name, "vitest")
        || std.mem.eql(u8, name, "onTestFailed")
        || std.mem.eql(u8, name, "expectTypeOf")
        || std.mem.eql(u8, name, "assertType");
}

fn sourceMentionsTestRunnerGlobal(src: []const u8): bool {
    return std.mem.indexOf(u8, src, "beforeAll") != null
        || std.mem.indexOf(u8, src, "beforeEach") != null
        || std.mem.indexOf(u8, src, "afterAll") != null
        || std.mem.indexOf(u8, src, "afterEach") != null
        || std.mem.indexOf(u8, src, "describe") != null
        || std.mem.indexOf(u8, src, "expect") != null
        || std.mem.indexOf(u8, src, "test(") != null
        || std.mem.indexOf(u8, src, "test.") != null
        || std.mem.indexOf(u8, src, "it(") != null
        || std.mem.indexOf(u8, src, "it.") != null
        || std.mem.indexOf(u8, src, "jest.") != null
        || std.mem.indexOf(u8, src, "vi.") != null
        || std.mem.indexOf(u8, src, "xtest") != null
        || std.mem.indexOf(u8, src, "xit(") != null
        || std.mem.indexOf(u8, src, "xdescribe") != null
        || std.mem.indexOf(u8, src, "onTestFinished") != null
        || std.mem.indexOf(u8, src, "onTestFailed") != null
        || std.mem.indexOf(u8, src, "aroundEach") != null
        || std.mem.indexOf(u8, src, "aroundAll") != null
        || std.mem.indexOf(u8, src, "suite(") != null
        || std.mem.indexOf(u8, src, "vitest") != null
        || std.mem.indexOf(u8, src, "expectTypeOf") != null
        || std.mem.indexOf(u8, src, "assertType") != null;
}

fn sourceImportsTestModule(src: []const u8): bool {
    return std.mem.indexOf(u8, src, "bun:test") != null
        || std.mem.indexOf(u8, src, "vitest") != null
        || std.mem.indexOf(u8, src, "@jest/globals") != null
        || std.mem.indexOf(u8, src, "node:test") != null;
}

pub const FuncDef = struct {
    name: []const u8,
    name_str_id: u32,
    fn_id: u32,
    param_count: u32,
    params_first: u32,
    code_start: u32,
    code_count: u32,
    block_count: u32,
    value_count: u32,
    decl_params_pos: usize,
    decl_body_pos: usize,
    decl_body_end: usize,
    is_expr_body: bool,
    super_base_start: usize,
    super_base_end: usize,
    is_default_derived_ctor: bool,
    ctor_fields_start: u32,
    ctor_fields_count: u32,
    is_async: bool = false,
    is_arrow: bool = false,
    is_generator: bool = false,
    slot_pk: u32 = wire_records.NONE,
    has_rest: bool = false,
    may_import_own_original: bool = false,
    captures_first: u32 = 0,
    captures_count: u32 = 0,
    source_start: u32 = 0,
    source_end: u32 = 0,
    class_id: u32 = 0,
};

pub const SwitchClause = struct {
    is_default: bool,
    test_pos: usize,
    body_pos: usize,
    body_end: usize,
};

pub const EdgeTarget = struct {
    block_id: u32,
    args: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator, block_id: u32): EdgeTarget {
        return EdgeTarget{
            block_id: block_id,
            args: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() {
        _.args.deinit();
    }
};

pub const LoopContext = struct {
    continue_block: u32,
    break_block: u32,
    snap_len: usize,
    has_for_step: bool,
    step_pos: usize,
    step_end_pos: usize,
    label: []const u8 = "",
    finally_depth: usize = 0,
    is_switch: bool = false,
};

pub const FinallyContext = struct {
    body_pos: usize,
    body_end: usize,
    prev_handler: u32,
};

pub const ClassMethodEntry = struct {
    name: []const u8,
    fn_id: u32,
    setter_fn_id: u32,
    is_static: bool,
    is_accessor: bool,
    computed_key_start: usize = 0,
    computed_key_end: usize = 0,
    is_private: bool = false,
    class_id: u32 = 0,
};

pub const ClassFieldEntry = struct {
    name: []const u8,
    init_start: usize,
    init_end: usize,
    has_init: bool,
    is_static: bool,
    computed_key_start: usize = 0,
    computed_key_end: usize = 0,
    is_private: bool = false,
    class_id: u32 = 0,
    is_static_block: bool = false,
};

pub const ClassPrivateMember = struct {
    name: []const u8,
    is_proto_member: bool,
};

pub const ClassPrivateScope = struct {
    parent_class_id: u32,
    members_start: u32,
    members_count: u32,
};

pub const ResolvedPrivate = struct {
    sid: u32,
    is_proto_member: bool,
};

pub const IRBlock = struct {
    param_count: u32,
    inst_count: u32,
    role: u32,
    has_handler: bool,
    handler_target: EdgeTarget,
    param_vals: std.array_list.Managed(u32),
    inst_vals: std.array_list.Managed(u32),
    val_operand_offsets: std.array_list.Managed(u32),
    code: std.array_list.Managed(u32),
    terminated: bool,
    term_kind: u32,
    term_pos: u32,
    term_val: u32,
    target0: EdgeTarget,
    target1: EdgeTarget,

    static fn init(allocator: std.mem.Allocator): IRBlock {
        return IRBlock{
            param_count: 0,
            inst_count: 0,
            role: wire_records.BLOCK_ROLE_ORDINARY,
            has_handler: false,
            handler_target: EdgeTarget.init(allocator, wire_records.NONE),
            param_vals: std.array_list.Managed(u32).init(allocator),
            inst_vals: std.array_list.Managed(u32).init(allocator),
            val_operand_offsets: std.array_list.Managed(u32).init(allocator),
            code: std.array_list.Managed(u32).init(allocator),
            terminated: false,
            term_kind: wire_records.TERMINATOR_RETURN,
            term_pos: wire_records.NONE,
            term_val: 0,
            target0: EdgeTarget.init(allocator, wire_records.NONE),
            target1: EdgeTarget.init(allocator, wire_records.NONE),
        };
    }

    ~init() {
        _.handler_target.~init();
        _.param_vals.deinit();
        _.inst_vals.deinit();
        _.val_operand_offsets.deinit();
        _.code.deinit();
        _.target0.~init();
        _.target1.~init();
    }
};

let empty_u32_buf: [0]u32 = undefined;

pub struct ResolvedDeps {
    allocator: std.mem.Allocator,
    map: std.StringHashMap([]const u8),

    static fn init(allocator: std.mem.Allocator): ResolvedDeps {
        return ResolvedDeps{
            allocator: allocator,
            map: std.StringHashMap([]const u8).init(allocator),
        };
    }

    ~init() {
        let it = _.map.keyIterator();
        while (k := it.next()) {
            _.allocator.free(k.*);
        }
        _.map.deinit();
    }

    fn put(*_, importer: []const u8, spec: []const u8, resolved: []const u8)! {
        let key = _.allocator.alloc(u8, importer.len + 1 + spec.len)?;
        @memcpy(key[0..importer.len], importer);
        key[importer.len] = 0;
        @memcpy(key[importer.len + 1 ..], spec);
        if (_.map.contains(key)) {
            _.allocator.free(key);
            return;
        }
        errdefer _.allocator.free(key);
        _.map.put(key, resolved)?;
    }

    fn lookup(importer: []const u8, spec: []const u8): ([]const u8)? {
        if (_.map.count() == 0) return null;
        let stack_buf: [1024]u8 = undefined;
        const total = importer.len + 1 + spec.len;
        if (total <= stack_buf.len) {
            @memcpy(stack_buf[0..importer.len], importer);
            stack_buf[importer.len] = 0;
            @memcpy(stack_buf[importer.len + 1 .. total], spec);
            return _.map.get(stack_buf[0..total]);
        }
        let heap_buf = _.allocator.alloc(u8, total) catch return null;
        defer _.allocator.free(heap_buf);
        @memcpy(heap_buf[0..importer.len], importer);
        heap_buf[importer.len] = 0;
        @memcpy(heap_buf[importer.len + 1 .. total], spec);
        return _.map.get(heap_buf);
    }
}

pub const LoweredModule = struct {
    allocator: std.mem.Allocator,
    bytes: std.array_list.Managed(u8),
    strings: std.array_list.Managed(StringEntry),
    string_map: std.AutoHashMapUnmanaged(u64, u32),
    prop_keys: std.array_list.Managed(u32),
    prop_key_map: std.AutoHashMapUnmanaged(u32, u32),
    function_map: std.StringHashMapUnmanaged(usize),
    code: std.array_list.Managed(u32),
    blocks: std.array_list.Managed(IRBlock),
    locals: std.array_list.Managed(LocalBinding),
    module_bindings: std.array_list.Managed(ModuleBinding),
    exports: std.array_list.Managed(ModuleExportEntry),
    functions: std.array_list.Managed(FuncDef),
    class_fields: std.array_list.Managed(ClassFieldEntry),
    class_private_members: std.array_list.Managed(ClassPrivateMember),
    class_private_scopes: std.array_list.Managed(ClassPrivateScope),
    capture_names: std.array_list.Managed([]const u8),
    capture_boxed: std.array_list.Managed(bool),
    loop_stack: std.array_list.Managed(LoopContext),
    finally_stack: std.array_list.Managed(FinallyContext),
    in_module_body: bool,
    block_depth: usize,
    active_handler: u32,
    declared_type_count: u32,
    module_code_start: u32,
    module_code_count: u32,
    module_block_count: u32,
    module_value_count: u32,
    module_is_async: bool,
    cur_fn_has_await: bool,
    cur_gen_buf: u32,
    init_fn_id: u32,
    entry_path: []const u8,
    mod_hash: [16]u8,
    dep_paths: std.array_list.Managed([]u8),
    dep_is_static: std.array_list.Managed(bool),
    resolved_deps: (*const ResolvedDeps)?,
    in_export: bool,
    runs_tests: bool,
    imports_test_module: bool,
    uses_require_cache: bool,
    mod_exports_val: u32,
    mod_exports_slot_pk: u32,
    test_globals_slot_pk: u32,
    import_ns_counter: u32,
    pending_label: []const u8,
    cjs_module_val: u32,
    cur_block: u32,
    cur_terminated: bool,
    block_count: u32,
    next_val: u32,
    inst_count: u32,
    global_this_val: u32,
    current_this_val: u32,
    cur_super_start: usize,
    cur_super_end: usize,
    cur_ctor_fields_start: u32,
    cur_ctor_fields_count: u32,
    cur_class_id: u32,
    has_return: bool,
    return_val: u32,
    orig_source: []const u8,
    source: []const u8,
    pos: usize,

    static fn init(allocator: std.mem.Allocator, source: []const u8): LoweredModule {
        return LoweredModule{
            allocator: allocator,
            bytes: std.array_list.Managed(u8).init(allocator),
            strings: std.array_list.Managed(StringEntry).init(allocator),
            string_map: .empty,
            prop_keys: std.array_list.Managed(u32).init(allocator),
            prop_key_map: .empty,
            function_map: .empty,
            code: std.array_list.Managed(u32).init(allocator),
            blocks: std.array_list.Managed(IRBlock).init(allocator),
            locals: std.array_list.Managed(LocalBinding).init(allocator),
            module_bindings: std.array_list.Managed(ModuleBinding).init(allocator),
            exports: std.array_list.Managed(ModuleExportEntry).init(allocator),
            functions: std.array_list.Managed(FuncDef).init(allocator),
            class_fields: std.array_list.Managed(ClassFieldEntry).init(allocator),
            class_private_members: std.array_list.Managed(ClassPrivateMember).init(allocator),
            class_private_scopes: std.array_list.Managed(ClassPrivateScope).init(allocator),
            capture_names: std.array_list.Managed([]const u8).init(allocator),
            capture_boxed: std.array_list.Managed(bool).init(allocator),
            loop_stack: std.array_list.Managed(LoopContext).init(allocator),
            finally_stack: std.array_list.Managed(FinallyContext).init(allocator),
            in_module_body: false,
            block_depth: 0,
            active_handler: wire_records.NONE,
            declared_type_count: 1,
            module_code_start: 0,
            module_code_count: 0,
            module_block_count: 0,
            module_value_count: 0,
            module_is_async: false,
            cur_fn_has_await: false,
            cur_gen_buf: wire_records.NONE,
            init_fn_id: 0,
            entry_path: "",
            mod_hash: @splat(@as(u8, '0')),
            dep_paths: std.array_list.Managed([]u8).init(allocator),
            dep_is_static: std.array_list.Managed(bool).init(allocator),
            resolved_deps: null,
            in_export: false,
            runs_tests: false,
            imports_test_module: false,
            uses_require_cache: false,
            mod_exports_val: wire_records.NONE,
            mod_exports_slot_pk: wire_records.NONE,
            test_globals_slot_pk: wire_records.NONE,
            import_ns_counter: 0,
            pending_label: "",
            cjs_module_val: wire_records.NONE,
            cur_block: 0,
            cur_terminated: false,
            block_count: 0,
            next_val: 0,
            inst_count: 0,
            global_this_val: wire_records.NONE,
            current_this_val: wire_records.NONE,
            cur_super_start: 0,
            cur_super_end: 0,
            cur_ctor_fields_start: 0,
            cur_ctor_fields_count: 0,
            cur_class_id: 0,
            has_return: false,
            return_val: 0,
            orig_source: source,
            source: source,
            pos: 0,
        };
    }

    ~init() {
        let bi: usize = 0;
        while (bi < _.blocks.items.len) : (bi += 1) {
            _.blocks.items[bi].~init();
        }
        _.blocks.deinit();
        _.bytes.deinit();
        _.strings.deinit();
        _.string_map.deinit(_.allocator);
        _.prop_keys.deinit();
        _.prop_key_map.deinit(_.allocator);
        _.function_map.deinit(_.allocator);
        _.code.deinit();
        _.locals.deinit();
        _.module_bindings.deinit();
        _.exports.deinit();
        _.functions.deinit();
        _.class_fields.deinit();
        _.class_private_members.deinit();
        _.class_private_scopes.deinit();
        _.capture_names.deinit();
        _.capture_boxed.deinit();
        _.loop_stack.deinit();
        _.finally_stack.deinit();
        for (dp of _.dep_paths.items) {
            _.allocator.free(dp);
        }
        _.dep_paths.deinit();
        _.dep_is_static.deinit();
    }

    fn stringSlice(idx: u32): []const u8 {
        const entry = _.strings.items[@as(usize, idx)];
        const start = @as(usize, entry.offset);
        return _.bytes.items[start .. start + @as(usize, entry.len)];
    }

    fn classifyNameClass(text: []const u8): u32 {
        if (text.len == 0) return 0;
        if (std.mem.eql(u8, text, "0")) return 1;
        if (std.mem.eql(u8, text, "-0") ||
            std.mem.eql(u8, text, "Infinity") ||
            std.mem.eql(u8, text, "-Infinity") ||
            std.mem.eql(u8, text, "NaN")) return 2;
        const first = text[0];
        if ((first >= '0' && first <= '9') || first == '-') {
            if (text.len <= 15 && first != '0' && first != '-') {
                let all_digits = true;
                let val: u64 = 0;
                for (ch of text) {
                    if (ch < '0' || ch > '9') {
                        all_digits = false;
                        break;
                    }
                    val = val * 10 + @as(u64, ch - '0');
                }
                if (all_digits) {
                    if (val <= 0xFFFF_FFFE) return 1;
                    return 2;
                }
            }
            if (text.len <= 32) {
                const parsed = std.fmt.parseFloat(f64, text) catch null;
                if (num := parsed) {
                    let buf: [64]u8 = undefined;
                    const fmt_opt = std.fmt.bufPrint(&buf, "{d}", .{ num }) catch null;
                    if (formatted := fmt_opt) {
                        if (std.mem.eql(u8, formatted, text)) return 2;
                    }
                }
            }
            return 0;
        }
        if (std.mem.eql(u8, text, "__proto__")) return 3;
        if (std.mem.eql(u8, text, "constructor")) return 4;
        if (std.mem.eql(u8, text, "toString") ||
            std.mem.eql(u8, text, "valueOf") ||
            std.mem.eql(u8, text, "hasOwnProperty") ||
            std.mem.eql(u8, text, "isPrototypeOf") ||
            std.mem.eql(u8, text, "propertyIsEnumerable") ||
            std.mem.eql(u8, text, "toLocaleString") ||
            std.mem.eql(u8, text, "__defineGetter__") ||
            std.mem.eql(u8, text, "__defineSetter__") ||
            std.mem.eql(u8, text, "__lookupGetter__") ||
            std.mem.eql(u8, text, "__lookupSetter__")) return 5;
        if (std.mem.eql(u8, text, "length")) return 6;
        if (std.mem.eql(u8, text, "prototype")) return 7;
        if (std.mem.eql(u8, text, "call") || std.mem.eql(u8, text, "apply")) return 8;
        if (std.mem.eql(u8, text, "bind")) return 9;
        if (std.mem.eql(u8, text, "lastIndex")) return 10;
        if (std.mem.eql(u8, text, "then")) return 11;
        if (std.mem.eql(u8, text, "toJSON")) return 12;
        return 0;
    }

    fn internString(*_, text: []const u8): u32! {
        const h = std.hash.Wyhash.hash(0, text);
        if (existing := _.string_map.get(h)) {
            if (std.mem.eql(u8, _.stringSlice(existing), text)) {
                return existing;
            }
            let i: usize = 0;
            while (i < _.strings.items.len) : (i += 1) {
                if (std.mem.eql(u8, _.stringSlice(@as(u32, @intCast(i))), text)) {
                    return @as(u32, @intCast(i));
                }
            }
        }
        const offset = @as(u32, @intCast(_.bytes.items.len));
        _.bytes.appendSlice(text)?;
        const sid = @as(u32, @intCast(_.strings.items.len));
        const builtin_id = lookupBuiltinName(text);
        _.strings.append(StringEntry{
            offset: offset,
            len: @as(u32, @intCast(text.len)),
            name_class: _.classifyNameClass(text),
            builtin_name: builtin_id,
        })?;
        if (!_.string_map.contains(h)) {
            _.string_map.put(_.allocator, h, sid)?;
        }
        return sid;
    }

    fn internOwnedString(*_, text: []const u8): u32! {
        return _.internString(text);
    }

    fn internPropKeyFromSid(*_, sid: u32): u32! {
        if (existing := _.prop_key_map.get(sid)) {
            return existing;
        }
        const pk_id = @as(u32, @intCast(_.prop_keys.items.len));
        _.prop_keys.append(sid)?;
        _.prop_key_map.put(_.allocator, sid, pk_id)?;
        return pk_id;
    }

    fn internPropKey(*_, name: []const u8): u32! {
        const sid = _.internString(name)?;
        return _.internPropKeyFromSid(sid);
    }

    fn internPrivateStringId(*_, class_id: u32, raw_name: []const u8): u32! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        defer buf.deinit();
        buf.appendSlice("__bun_priv_")?;
        buf.appendSlice(_.mod_hash[0..8])?;
        buf.append('_')?;
        let id_buf: [16]u8 = undefined;
        const id_str = std.fmt.bufPrint(id_buf[0..], "{d}", .{class_id}) catch "0";
        buf.appendSlice(id_str)?;
        buf.append('_')?;
        buf.appendSlice(raw_name)?;
        return _.internString(buf.items);
    }

    fn resolvePrivateMember(*_, raw_name: []const u8): ResolvedPrivate! {
        let cid = _.cur_class_id;
        let is_proto = false;
        let found_cid: u32 = 0;
        while (cid != 0) {
            const scope = _.class_private_scopes.items[@as(usize, cid - 1)];
            let i: u32 = 0;
            while (i < scope.members_count) : (i += 1) {
                const pm = _.class_private_members.items[@as(usize, scope.members_start + i)];
                if (std.mem.eql(u8, pm.name, raw_name)) {
                    found_cid = cid;
                    is_proto = pm.is_proto_member;
                    break;
                }
            }
            if (found_cid != 0) break;
            cid = scope.parent_class_id;
        }
        const target_cid = if (found_cid != 0) found_cid else _.cur_class_id;
        const sid = _.internPrivateStringId(target_cid, raw_name)?;
        return ResolvedPrivate{
            sid: sid,
            is_proto_member: is_proto,
        };
    }

    fn internRawOrPrivatePropKey(*_, raw_name: []const u8, is_private: bool): u32! {
        if (is_private) {
            const resolved = _.resolvePrivateMember(raw_name)?;
            return _.internPropKeyFromSid(resolved.sid);
        }
        return _.internPropKey(raw_name);
    }

    fn readMemberPropKey(*_): u32?! {
        _.skipWsAndComments();
        if (_.peek() == '#' && isIdentStart(_.peekAt(1))) {
            _.pos += 1;
            const raw = _.readIdent();
            if (raw.len == 0) return null;
            const resolved = _.resolvePrivateMember(raw)?;
            return _.internPropKeyFromSid(resolved.sid)?;
        }
        const prop = _.readIdent();
        if (prop.len == 0) return null;
        return _.internPropKey(prop)?;
    }

    fn createBlock(*_): u32! {
        const bid = @as(u32, @intCast(_.blocks.items.len));
        let blk = IRBlock.init(_.allocator);
        if (_.active_handler != wire_records.NONE) {
            blk.has_handler = true;
            blk.handler_target.block_id = _.active_handler;
        }
        _.blocks.append(move blk)?;
        return bid;
    }

    fn setCurrentBlock(*_, bid: u32) {
        _.cur_block = bid;
        _.cur_terminated = _.blocks.items[@as(usize, bid)].terminated;
    }

    fn addBlockParam(*_, bid: u32): u32 {
        const id = _.next_val;
        _.next_val += 1;
        const idx = @as(usize, bid);
        _.blocks.items[idx].param_count += 1;
        _.blocks.items[idx].param_vals.append(id) catch unreachable;
        return id;
    }

    fn setJump(*_, bid: u32, target: u32, args: []const u32)! {
        const idx = @as(usize, bid);
        _.blocks.items[idx].terminated = true;
        _.blocks.items[idx].term_kind = wire_records.TERMINATOR_JUMP;
        _.blocks.items[idx].term_pos = wire_records.NONE;
        _.blocks.items[idx].term_val = 0;
        _.blocks.items[idx].target0.block_id = target;
        _.blocks.items[idx].target0.args.clearRetainingCapacity();
        _.blocks.items[idx].target0.args.appendSlice(args)?;
        if (bid == _.cur_block) _.cur_terminated = true;
    }

    fn setBranch(*_, bid: u32, cond: u32, taken_id: u32, not_taken_id: u32)! {
        const idx = @as(usize, bid);
        _.blocks.items[idx].terminated = true;
        _.blocks.items[idx].term_kind = wire_records.TERMINATOR_BRANCH;
        _.blocks.items[idx].term_pos = 0;
        _.blocks.items[idx].term_val = cond;
        _.blocks.items[idx].target0.block_id = taken_id;
        _.blocks.items[idx].target0.args.clearRetainingCapacity();
        _.blocks.items[idx].target1.block_id = not_taken_id;
        _.blocks.items[idx].target1.args.clearRetainingCapacity();
        if (bid == _.cur_block) _.cur_terminated = true;
    }

    fn setReturn(*_, bid: u32, val: u32) {
        const idx = @as(usize, bid);
        _.blocks.items[idx].terminated = true;
        _.blocks.items[idx].term_kind = wire_records.TERMINATOR_RETURN;
        _.blocks.items[idx].term_pos = wire_records.NONE;
        _.blocks.items[idx].term_val = val;
        if (bid == _.cur_block) _.cur_terminated = true;
    }

    fn setThrow(*_, bid: u32, val: u32) {
        const idx = @as(usize, bid);
        _.blocks.items[idx].terminated = true;
        _.blocks.items[idx].term_kind = wire_records.TERMINATOR_THROW;
        _.blocks.items[idx].term_pos = 0;
        _.blocks.items[idx].term_val = val;
        if (bid == _.cur_block) _.cur_terminated = true;
    }

    fn setTarget0(*_, bid: u32, target: u32, args: []const u32)! {
        const idx = @as(usize, bid);
        _.blocks.items[idx].target0.block_id = target;
        _.blocks.items[idx].target0.args.clearRetainingCapacity();
        _.blocks.items[idx].target0.args.appendSlice(args)?;
    }

    fn setTarget1(*_, bid: u32, target: u32, args: []const u32)! {
        const idx = @as(usize, bid);
        _.blocks.items[idx].target1.block_id = target;
        _.blocks.items[idx].target1.args.clearRetainingCapacity();
        _.blocks.items[idx].target1.args.appendSlice(args)?;
    }

    fn emitWord(*_, w: u32)! {
        _.blocks.items[@as(usize, _.cur_block)].code.append(w)?;
    }

    fn emitValWord(*_, val: u32)! {
        const idx = @as(usize, _.cur_block);
        const off = @as(u32, @intCast(_.blocks.items[idx].code.items.len));
        _.blocks.items[idx].val_operand_offsets.append(off)?;
        _.blocks.items[idx].code.append(val)?;
    }

    fn beginInst(*_, opcode: u32, pos_word: u32): u32! {
        const id = _.next_val;
        _.next_val += 1;
        _.inst_count += 1;
        const idx = @as(usize, _.cur_block);
        _.blocks.items[idx].inst_count += 1;
        _.blocks.items[idx].inst_vals.append(id)?;
        _.emitWord(opcode)?;
        _.emitWord(pos_word)?;
        return id;
    }

    fn emitLoopHint(*_)! {
        * = _.beginInst(wire_records.OPCODE_LOOP_HINT, wire_records.NONE)?;
    }

    fn emitCatchValue(*_): u32! {
        return _.beginInst(wire_records.OPCODE_CATCH_VALUE, 0);
    }

    fn emitUndefined(*_): u32! {
        return _.beginInst(wire_records.OPCODE_UNDEFINED, wire_records.NONE);
    }

    fn emitNull(*_): u32! {
        return _.beginInst(wire_records.OPCODE_NULL, wire_records.NONE);
    }

    fn emitBoolean(*_, val: bool): u32! {
        const id = _.beginInst(wire_records.OPCODE_BOOLEAN, wire_records.NONE)?;
        _.emitWord(if (val) 1 else 0)?;
        return id;
    }

    fn emitInteger(*_, val: i64): u32! {
        const bits = @as(u64, @bitCast(val));
        const id = _.beginInst(wire_records.OPCODE_INTEGER, wire_records.NONE)?;
        _.emitWord(@as(u32, @truncate(bits)))?;
        _.emitWord(@as(u32, @truncate(bits >> 32)))?;
        return id;
    }

    fn emitDouble(*_, val: f64): u32! {
        const bits = @as(u64, @bitCast(val));
        const id = _.beginInst(wire_records.OPCODE_DOUBLE, wire_records.NONE)?;
        _.emitWord(@as(u32, @truncate(bits)))?;
        _.emitWord(@as(u32, @truncate(bits >> 32)))?;
        return id;
    }

    fn emitStringId(*_, sid: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_STRING, wire_records.NONE)?;
        _.emitWord(sid)?;
        return id;
    }

    fn emitString(*_, text: []const u8): u32! {
        const sid = _.internOwnedString(text)?;
        return _.emitStringId(sid);
    }

    fn emitGlobalThis(*_): u32! {
        if (_.global_this_val != wire_records.NONE) {
            return _.global_this_val;
        }
        const id = _.beginInst(wire_records.OPCODE_BUILTIN, wire_records.NONE)?;
        _.emitWord(0)?;
        _.emitWord(wire_records.BUILTIN_GLOBAL_THIS)?;
        if (_.cur_block == 0) {
            _.global_this_val = id;
        }
        return id;
    }

    fn emitBuiltin(*_, builtin_id: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_BUILTIN, wire_records.NONE)?;
        _.emitWord(0)?;
        _.emitWord(builtin_id)?;
        return id;
    }

    fn emitModuleBuiltin(*_, builtin_id: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_MODULE_BUILTIN, 0)?;
        _.emitWord(builtin_id)?;
        _.emitWord(0)?;
        return id;
    }

    fn emitPropGet(*_, obj: u32, key_id: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_PROP_GET, 0)?;
        _.emitWord(0)?;
        _.emitValWord(obj)?;
        _.emitWord(key_id)?;
        return id;
    }

    fn emitPropHas(*_, obj: u32, key_id: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_PROP_HAS, 0)?;
        _.emitWord(0)?;
        _.emitValWord(obj)?;
        _.emitWord(key_id)?;
        return id;
    }

    fn emitPropSet(*_, obj: u32, key_id: u32, mode: u32, val: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_PROP_SET, 0)?;
        _.emitWord(0)?;
        _.emitValWord(obj)?;
        _.emitWord(key_id)?;
        _.emitWord(mode)?;
        _.emitValWord(val)?;
        _.emitWord(wire_records.NONE)?;
        return id;
    }

    fn emitPropDefine(*_, obj: u32, key_id: u32, val: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_PROP_DEFINE, 0)?;
        _.emitValWord(obj)?;
        _.emitWord(key_id)?;
        _.emitValWord(val)?;
        return id;
    }

    fn emitPropDelete(*_, obj: u32, key_id: u32, mode: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_PROP_DELETE, 0)?;
        _.emitWord(0)?;
        _.emitValWord(obj)?;
        _.emitWord(key_id)?;
        _.emitWord(mode)?;
        return id;
    }

    fn emitElemGet(*_, obj: u32, key_val: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_ELEM_GET, 0)?;
        _.emitValWord(obj)?;
        _.emitValWord(key_val)?;
        return id;
    }

    fn emitElemSet(*_, obj: u32, key_val: u32, mode: u32, val: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_ELEM_SET, 0)?;
        _.emitValWord(obj)?;
        _.emitValWord(key_val)?;
        _.emitWord(mode)?;
        _.emitValWord(val)?;
        return id;
    }

    fn emitElemDelete(*_, obj: u32, key_val: u32, mode: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_ELEM_DELETE, 0)?;
        _.emitValWord(obj)?;
        _.emitValWord(key_val)?;
        _.emitWord(mode)?;
        return id;
    }

    fn emitDefineOwnFieldWithEnum(*_, obj: u32, key_val: u32, val: u32, is_enum: bool)! {
        const desc = _.emitNewDictionary()?;
        const v_pk = _.internPropKey("value")?;
        const w_pk = _.internPropKey("writable")?;
        const e_pk = _.internPropKey("enumerable")?;
        const c_pk = _.internPropKey("configurable")?;
        const t = _.emitBoolean(true)?;
        const ev = if (is_enum) t else _.emitBoolean(false)?;
        * = _.emitPropDefine(desc, v_pk, val)?;
        * = _.emitPropDefine(desc, w_pk, t)?;
        * = _.emitPropDefine(desc, e_pk, ev)?;
        * = _.emitPropDefine(desc, c_pk, t)?;
        const g = _.emitGlobalThis()?;
        const obj_pk = _.internPropKey("Object")?;
        const obj_ctor = _.emitPropGet(g, obj_pk)?;
        const def_pk = _.internPropKey("defineProperty")?;
        const def_fn = _.emitPropGet(obj_ctor, def_pk)?;
        const args: [3]u32 = [ obj, key_val, desc ];
        * = _.emitCall(def_fn, obj_ctor, args[0..3], wire_records.NONE)?;
    }

    fn emitDefineOwnField(*_, obj: u32, key_val: u32, val: u32)! {
        _.emitDefineOwnFieldWithEnum(obj, key_val, val, true)?;
    }

    fn emitElemDefine(*_, obj: u32, key_val: u32, val: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_ELEM_DEFINE, 0)?;
        _.emitValWord(obj)?;
        _.emitValWord(key_val)?;
        _.emitValWord(val)?;
        _.emitWord(wire_records.NONE)?;
        return id;
    }

    fn emitNewArray(*_, elems: []const u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_NEW_ARRAY, 0)?;
        _.emitWord(wire_records.TYPE_ANYTHING)?;
        _.emitWord(0)?;
        _.emitWord(@as(u32, @intCast(elems.len)))?;
        for (elem of elems) {
            _.emitValWord(elem)?;
        }
        return id;
    }

    fn emitAppendElement(*_, arr: u32, elem: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_APPEND_ELEMENT, 0)?;
        _.emitValWord(arr)?;
        _.emitValWord(elem)?;
        return id;
    }

    fn emitAppendSpread(*_, arr: u32, iterable: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_APPEND_SPREAD, 0)?;
        _.emitValWord(arr)?;
        _.emitValWord(iterable)?;
        return id;
    }

    fn emitAppendHole(*_, arr: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_APPEND_HOLE, 0)?;
        _.emitValWord(arr)?;
        return id;
    }

    fn emitCopyDataProperties(*_, target: u32, source: u32, excluded_keys: []const u32, excluded_vals: []const u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_COPY_DATA_PROPERTIES, 0)?;
        _.emitValWord(target)?;
        _.emitValWord(source)?;
        _.emitWord(@as(u32, @intCast(excluded_keys.len)))?;
        for (k of excluded_keys) {
            _.emitWord(k)?;
        }
        _.emitWord(@as(u32, @intCast(excluded_vals.len)))?;
        for (v of excluded_vals) {
            _.emitValWord(v)?;
        }
        return id;
    }

    fn emitCopyObject(*_, source: u32, excluded_keys: []const u32, excluded_vals: []const u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_COPY_OBJECT, 0)?;
        _.emitWord(0)?;
        _.emitValWord(source)?;
        _.emitWord(@as(u32, @intCast(excluded_keys.len)))?;
        for (k of excluded_keys) {
            _.emitWord(k)?;
        }
        _.emitWord(@as(u32, @intCast(excluded_vals.len)))?;
        for (v of excluded_vals) {
            _.emitValWord(v)?;
        }
        return id;
    }

    fn emitNewDictionary(*_): u32! {
        return _.beginInst(wire_records.OPCODE_NEW_DICTIONARY, 0);
    }

    fn emitFinishObject(*_, obj: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_FINISH_OBJECT, 0)?;
        _.emitValWord(obj)?;
        return id;
    }

    fn emitBinary(*_, opcode: u32, pos_word: u32, lhs: u32, rhs: u32): u32! {
        * = pos_word;
        const id = _.beginInst(opcode, 0)?;
        _.emitValWord(lhs)?;
        _.emitValWord(rhs)?;
        return id;
    }

    fn emitUnary(*_, opcode: u32, pos_word: u32, operand: u32): u32! {
        * = pos_word;
        const id = _.beginInst(opcode, 0)?;
        _.emitValWord(operand)?;
        return id;
    }

    fn emitCall(*_, callee: u32, this_val: u32, args: []const u32, callee_key: u32): u32! {
        const tv = if (this_val != wire_records.NONE) this_val else _.emitUndefined()?;
        const id = _.beginInst(wire_records.OPCODE_CALL, 0)?;
        _.emitWord(0)?;
        _.emitValWord(callee)?;
        _.emitValWord(tv)?;
        _.emitWord(@as(u32, @intCast(args.len)))?;
        for (arg of args) {
            _.emitValWord(arg)?;
        }
        _.emitWord(callee_key)?;
        _.emitWord(wire_records.NONE)?;
        _.emitWord(wire_records.NONE)?;
        _.emitWord(wire_records.NONE)?;
        _.emitWord(wire_records.NONE)?;
        return id;
    }

    fn emitConstruct(*_, callee: u32, args: []const u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_CONSTRUCT, 0)?;
        _.emitValWord(callee)?;
        _.emitWord(wire_records.NONE)?;
        _.emitWord(@as(u32, @intCast(args.len)))?;
        for (arg of args) {
            _.emitValWord(arg)?;
        }
        _.emitWord(wire_records.NONE)?;
        return id;
    }

    fn emitNewClosureWithCaptures(*_, fn_id: u32, captures: []const u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_NEW_CLOSURE, 0)?;
        _.emitWord(fn_id)?;
        _.emitWord(@as(u32, @intCast(captures.len)))?;
        for (cap of captures) {
            _.emitValWord(cap)?;
        }
        return id;
    }

    fn emitNewClosure(*_, fn_id: u32): u32! {
        const empty_caps: [0]u32 = undefined;
        return _.emitNewClosureWithCaptures(fn_id, empty_caps[0..0]);
    }

    fn addCaptureIfPresent(
        *_,
        ident: []const u8,
        capture_this: bool,
        cap_names: *std.array_list.Managed([]const u8),
        cap_vals: *std.array_list.Managed(u32),
        cap_boxed: *std.array_list.Managed(bool),
    )! {
        let cap_val: u32 = wire_records.NONE;
        let is_boxed = false;
        if (capture_this && _.current_this_val != wire_records.NONE && std.mem.eql(u8, ident, "this")) {
            cap_val = _.current_this_val;
        } else if (idx := _.findLocalIdx(ident)) {
            const b = _.locals.items[idx];
            cap_val = b.val_id;
            is_boxed = b.is_boxed;
        } else {
            return;
        }
        for (existing of cap_names.items) {
            if (std.mem.eql(u8, existing, ident)) return;
        }
        cap_names.append(ident)?;
        cap_vals.append(cap_val)?;
        cap_boxed.append(is_boxed)?;
    }

    fn scanCapturesInSpan(
        *_,
        start: usize,
        end: usize,
        capture_this: bool,
        cap_names: *std.array_list.Managed([]const u8),
        cap_vals: *std.array_list.Managed(u32),
        cap_boxed: *std.array_list.Managed(bool),
    ): void!anyerror {
        const src = _.orig_source;
        if (start >= end || end > src.len) return;
        let i = start;
        let prev_non_ws: u8 = 0;
        let prev_was_spread = false;
        while (i < end) {
            const c = src[i];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                i += 1;
                continue;
            }
            if (c == '/' && i + 1 < end && src[i + 1] == '/') {
                i += 2;
                while (i < end && src[i] != '\n') : (i += 1) {}
                continue;
            }
            if (c == '/' && i + 1 < end && src[i + 1] == '*') {
                i += 2;
                while (i + 1 < end && !(src[i] == '*' && src[i + 1] == '/')) : (i += 1) {}
                if (i + 1 < end) i += 2;
                continue;
            }
            if (c == '\'' || c == '"') {
                const q = c;
                i += 1;
                while (i < end) {
                    if (src[i] == '\\') {
                        i += 2;
                        continue;
                    }
                    if (src[i] == q) {
                        i += 1;
                        break;
                    }
                    i += 1;
                }
                prev_non_ws = q;
                prev_was_spread = false;
                continue;
            }
            if (c == '`') {
                i += 1;
                while (i < end) {
                    if (src[i] == '\\') {
                        i += 2;
                        continue;
                    }
                    if (src[i] == '`') {
                        i += 1;
                        break;
                    }
                    if (src[i] == '$' && i + 1 < end && src[i + 1] == '{') {
                        i += 2;
                        const expr_start = i;
                        let bd: usize = 1;
                        while (i < end && bd > 0) {
                            if (src[i] == '{') {
                                bd += 1;
                            } else if (src[i] == '}') {
                                bd -= 1;
                                if (bd == 0) break;
                            }
                            i += 1;
                        }
                        _.scanCapturesInSpan(expr_start, i, capture_this, cap_names, cap_vals, cap_boxed)?;
                        if (i < end && src[i] == '}') i += 1;
                        continue;
                    }
                    i += 1;
                }
                prev_non_ws = '`';
                prev_was_spread = false;
                continue;
            }
            if (isIdentStart(c)) {
                const id_start = i;
                i += 1;
                while (i < end && isIdentContinue(src[i])) : (i += 1) {}
                if ((prev_non_ws != '.' && prev_non_ws != '#') || prev_was_spread) {
                    _.addCaptureIfPresent(src[id_start..i], capture_this, cap_names, cap_vals, cap_boxed)?;
                }
                prev_non_ws = 'a';
                prev_was_spread = false;
                continue;
            }
            if (c == '.' && i + 2 < end && src[i + 1] == '.' && src[i + 2] == '.') {
                i += 3;
                prev_non_ws = '.';
                prev_was_spread = true;
                continue;
            }
            prev_non_ws = c;
            prev_was_spread = false;
            i += 1;
        }
    }

    fn emitClosureForFn(*_, fn_id: u32, capture_this: bool): u32!anyerror {
        if (_.locals.items.len == 0 && !(capture_this && _.current_this_val != wire_records.NONE)) {
            return _.emitNewClosure(fn_id);
        }
        const fidx = @as(usize, fn_id - 1);
        const fdef = _.functions.items[fidx];
        let cap_names = std.array_list.Managed([]const u8).init(_.allocator);
        defer cap_names.deinit();
        let cap_vals = std.array_list.Managed(u32).init(_.allocator);
        defer cap_vals.deinit();
        let cap_boxed = std.array_list.Managed(bool).init(_.allocator);
        defer cap_boxed.deinit();

        _.scanCapturesInSpan(fdef.decl_params_pos, fdef.decl_body_end, capture_this, *cap_names, *cap_vals, *cap_boxed)?;
        if (fdef.super_base_end > fdef.super_base_start) {
            _.scanCapturesInSpan(fdef.super_base_start, fdef.super_base_end, capture_this, *cap_names, *cap_vals, *cap_boxed)?;
        }
        if (fdef.ctor_fields_count > 0) {
            let cfi: u32 = 0;
            while (cfi < fdef.ctor_fields_count) : (cfi += 1) {
                const cf = _.class_fields.items[@as(usize, fdef.ctor_fields_start + cfi)];
                if (cf.computed_key_end > cf.computed_key_start) {
                    _.scanCapturesInSpan(cf.computed_key_start, cf.computed_key_end, capture_this, *cap_names, *cap_vals, *cap_boxed)?;
                }
                if (cf.has_init) {
                    _.scanCapturesInSpan(cf.init_start, cf.init_end, capture_this, *cap_names, *cap_vals, *cap_boxed)?;
                }
            }
        }

        if (cap_names.items.len > 0) {
            const cap_first = @as(u32, @intCast(_.capture_names.items.len));
            for (cname of cap_names.items) {
                _.capture_names.append(cname)?;
            }
            for (cb of cap_boxed.items) {
                _.capture_boxed.append(cb)?;
            }
            _.functions.items[fidx].captures_first = cap_first;
            _.functions.items[fidx].captures_count = @as(u32, @intCast(cap_names.items.len));
        }
        return _.emitNewClosureWithCaptures(fn_id, cap_vals.items);
    }

    fn emitNewRegExp(*_, pattern_str_id: u32, flags: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_NEW_REG_EXP, 0)?;
        _.emitWord(pattern_str_id)?;
        _.emitWord(flags)?;
        return id;
    }

    fn emitCallDirect(*_, fn_id: u32, args: []const u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_CALL_DIRECT, 0)?;
        _.emitWord(fn_id)?;
        _.emitWord(@as(u32, @intCast(args.len)))?;
        for (arg of args) {
            _.emitValWord(arg)?;
        }
        return id;
    }

    fn emitRequireDynamic(*_, spec_val: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_REQUIRE_DYNAMIC, 0)?;
        _.emitWord(0)?;
        _.emitValWord(spec_val)?;
        _.emitWord(0)?;
        _.emitWord(wire_records.NONE)?;
        return id;
    }

    fn emitModuleNamespace(*_, module_id: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_MODULE_NAMESPACE, 0)?;
        _.emitWord(0)?;
        _.emitWord(module_id)?;
        _.emitWord(0)?;
        return id;
    }

    fn emitImportModule(*_, module_id: u32, options_val: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_IMPORT_MODULE, 0)?;
        _.emitWord(module_id)?;
        if (options_val != wire_records.NONE) {
            _.emitValWord(options_val)?;
        } else {
            _.emitWord(wire_records.NONE)?;
        }
        _.emitWord(0)?;
        return id;
    }

    fn emitImportDynamic(*_, spec_val: u32, options_val: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_IMPORT_DYNAMIC, 0)?;
        _.emitWord(0)?;
        _.emitValWord(spec_val)?;
        if (options_val != wire_records.NONE) {
            _.emitValWord(options_val)?;
        } else {
            _.emitWord(wire_records.NONE)?;
        }
        _.emitWord(0)?;
        return id;
    }

    fn emitResolveDynamic(*_, spec_val: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_RESOLVE_DYNAMIC, 0)?;
        _.emitWord(0)?;
        _.emitValWord(spec_val)?;
        _.emitWord(0)?;
        return id;
    }

    fn emitAwait(*_, val: u32): u32! {
        _.cur_fn_has_await = true;
        const id = _.beginInst(wire_records.OPCODE_AWAIT, 0)?;
        _.emitValWord(val)?;
        _.emitWord(0)?;
        return id;
    }

    fn findFunction(name: []const u8): usize? {
        return _.function_map.get(name);
    }

    fn findLocalIdx(name: []const u8): usize? {
        let i = _.locals.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.locals.items[i].name, name)) {
                return i;
            }
        }
        return null;
    }

    fn findLocal(name: []const u8): u32? {
        if (idx := _.findLocalIdx(name)) {
            return _.locals.items[idx].val_id;
        }
        return null;
    }

    fn emitReadLocal(*_, name: []const u8): u32?! {
        if (idx := _.findLocalIdx(name)) {
            const b = _.locals.items[idx];
            if (b.is_boxed) {
                const zero = _.emitInteger(0)?;
                return _.emitElemGet(b.val_id, zero)?;
            }
            return b.val_id;
        }
        return null;
    }

    fn setLocalBoxed(*_, name: []const u8, val_id: u32, is_boxed: bool)! {
        let i = _.locals.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.locals.items[i].name, name)) {
                _.locals.items[i].val_id = val_id;
                _.locals.items[i].is_boxed = is_boxed;
                return;
            }
        }
        _.locals.append(LocalBinding{ name: name, val_id: val_id, is_boxed: is_boxed })?;
    }

    fn setLocal(*_, name: []const u8, val_id: u32)! {
        return _.setLocalBoxed(name, val_id, false);
    }

    fn findModuleBindingIdx(name: []const u8): usize? {
        let i = _.module_bindings.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.module_bindings.items[i].name, name)) {
                return i;
            }
        }
        return null;
    }

    fn findModuleBinding(name: []const u8): u32? {
        if (idx := _.findModuleBindingIdx(name)) {
            return _.module_bindings.items[idx].slot_pk;
        }
        return null;
    }

    fn emitPutModuleVariable(*_, var_id: u32, val_id: u32): u32! {
        const id = _.beginInst(wire_records.OPCODE_PUT_MODULE_VARIABLE, 0)?;
        _.emitWord(var_id)?;
        _.emitValWord(val_id)?;
        return id;
    }

    fn countOwnExports(): u32 {
        let count: u32 = 0;
        let ei: usize = 0;
        while (ei < _.exports.items.len) : (ei += 1) {
            if (_.exports.items[ei].var_id != wire_records.NONE) count += 1;
        }
        return count;
    }

    fn ensureExportVar(*_, name: []const u8): u32! {
        let ei: usize = 0;
        while (ei < _.exports.items.len) : (ei += 1) {
            if (std.mem.eql(u8, _.exports.items[ei].name, name)) {
                if (_.exports.items[ei].var_id != wire_records.NONE) {
                    return _.exports.items[ei].var_id;
                }
                const var_id = _.countOwnExports();
                _.exports.items[ei].var_id = var_id;
                _.exports.items[ei].reexport_dep_idx = wire_records.NONE;
                _.exports.items[ei].reexport_name = "";
                return var_id;
            }
        }
        const var_id = _.countOwnExports();
        const name_sid = _.internString(name)?;
        _.exports.append(ModuleExportEntry{
            name: name,
            name_str_id: name_sid,
            var_id: var_id,
        })?;
        return var_id;
    }

    fn ensureReexport(*_, name: []const u8, dep_idx: u32, imported_name: []const u8)! {
        let ei: usize = 0;
        while (ei < _.exports.items.len) : (ei += 1) {
            if (std.mem.eql(u8, _.exports.items[ei].name, name)) {
                return;
            }
        }
        const name_sid = _.internString(name)?;
        const imp_sid = _.internString(imported_name)?;
        _.exports.append(ModuleExportEntry{
            name: name,
            name_str_id: name_sid,
            var_id: wire_records.NONE,
            reexport_dep_idx: dep_idx,
            reexport_name: imported_name,
            reexport_name_str_id: imp_sid,
        })?;
    }

    fn resolveDep(*_, spec: []const u8): ([]u8)? {
        if (rd := _.resolved_deps) {
            if (found := rd.lookup(_.entry_path, spec)) {
                return _.allocator.dupe(u8, found) catch null;
            }
            return null;
        }
        if (std.mem.startsWith(u8, spec, "./") || std.mem.startsWith(u8, spec, "../")) {
            return resolveRelativePath(_.allocator, _.entry_path, spec);
        }
        return null;
    }

    fn ensureDepIdx(*_, spec: []const u8): u32? {
        if (resolved := _.resolveDep(spec)) {
            let di: usize = 0;
            while (di < _.dep_paths.items.len) : (di += 1) {
                if (std.mem.eql(u8, _.dep_paths.items[di], resolved)) {
                    _.allocator.free(resolved);
                    if (di < _.dep_is_static.items.len) _.dep_is_static.items[di] = true;
                    return @as(u32, @intCast(di));
                }
            }
            const dep_idx = @as(u32, @intCast(_.dep_paths.items.len));
            _.dep_paths.append(resolved) catch return null;
            _.dep_is_static.append(true) catch return null;
            return dep_idx;
        }
        return null;
    }

    fn emitExportProp(*_, name: []const u8, val_id: u32)! {
        if (_.mod_exports_val == wire_records.NONE || name.len == 0) return;
        const pk = _.internPropKey(name)?;
        * = _.emitPropSet(_.mod_exports_val, pk, 0, val_id)?;
        const var_id = _.ensureExportVar(name)?;
        * = _.emitPutModuleVariable(var_id, val_id)?;
    }

    fn bindModuleVar(*_, name: []const u8, val_id: u32)! {
        let slot_pk: u32 = wire_records.NONE;
        const exp_pk: u32 = if (_.in_export && name.len > 0) _.internPropKey(name)? else wire_records.NONE;
        if (idx := _.findModuleBindingIdx(name)) {
            slot_pk = _.module_bindings.items[idx].slot_pk;
            _.module_bindings.items[idx].import_prop_pk = wire_records.NONE;
            _.module_bindings.items[idx].is_default_import = false;
            if (exp_pk != wire_records.NONE) {
                _.module_bindings.items[idx].export_prop_pk = exp_pk;
                _.module_bindings.items[idx].export_var_id = _.ensureExportVar(name)?;
            }
        } else {
            let key_buf = std.array_list.Managed(u8).init(_.allocator);
            defer key_buf.deinit();
            key_buf.appendSlice("__bun_aot_m_")?;
            key_buf.appendSlice(_.mod_hash[0..16])?;
            key_buf.append('_')?;
            key_buf.appendSlice(name)?;
            slot_pk = _.internPropKey(key_buf.items)?;
            const exp_var_id: u32 = if (exp_pk != wire_records.NONE) _.ensureExportVar(name)? else wire_records.NONE;
            _.module_bindings.append(ModuleBinding{
                name: name,
                slot_pk: slot_pk,
                import_prop_pk: wire_records.NONE,
                is_default_import: false,
                export_prop_pk: exp_pk,
                export_var_id: exp_var_id,
            })?;
        }
        const g = _.emitGlobalThis()?;
        * = _.emitPropSet(g, slot_pk, 0, val_id)?;
        if (_.in_export && _.mod_exports_val != wire_records.NONE) {
            _.emitExportProp(name, val_id)?;
        }
    }

    fn bindImportLive(*_, local_name: []const u8, ns_slot_pk: u32, prop_pk: u32, is_default: bool)! {
        if (idx := _.findModuleBindingIdx(local_name)) {
            _.module_bindings.items[idx].slot_pk = ns_slot_pk;
            _.module_bindings.items[idx].import_prop_pk = prop_pk;
            _.module_bindings.items[idx].is_default_import = is_default;
        } else {
            _.module_bindings.append(ModuleBinding{
                name: local_name,
                slot_pk: ns_slot_pk,
                import_prop_pk: prop_pk,
                is_default_import: is_default,
                export_prop_pk: wire_records.NONE,
            })?;
        }
    }

    fn addDepAndEmitImport(*_, spec: []const u8): u32! {
        if (resolved := _.resolveDep(spec)) {
            let dep_idx: u32 = 0;
            let found = false;
            let di: usize = 0;
            while (di < _.dep_paths.items.len) : (di += 1) {
                if (std.mem.eql(u8, _.dep_paths.items[di], resolved)) {
                    dep_idx = @as(u32, @intCast(di));
                    found = true;
                    break;
                }
            }
            if (found) {
                _.allocator.free(resolved);
            } else {
                dep_idx = @as(u32, @intCast(_.dep_paths.items.len));
                _.dep_paths.append(resolved)?;
                _.dep_is_static.append(false)?;
            }
            return _.emitImportModule(0x8000_0000 | dep_idx, wire_records.NONE);
        }
        const spec_v = _.emitString(spec)?;
        return _.emitImportDynamic(spec_v, wire_records.NONE);
    }

    fn addDepAndEmitCall(*_, spec: []const u8, is_static: bool): u32! {
        if (resolved := _.resolveDep(spec)) {
            let dep_idx: u32 = 0;
            let found = false;
            let di: usize = 0;
            while (di < _.dep_paths.items.len) : (di += 1) {
                if (std.mem.eql(u8, _.dep_paths.items[di], resolved)) {
                    dep_idx = @as(u32, @intCast(di));
                    found = true;
                    if (is_static && di < _.dep_is_static.items.len) {
                        _.dep_is_static.items[di] = true;
                    }
                    break;
                }
            }
            if (found) {
                _.allocator.free(resolved);
            } else {
                dep_idx = @as(u32, @intCast(_.dep_paths.items.len));
                _.dep_paths.append(resolved)?;
                _.dep_is_static.append(is_static)?;
            }
            const undef = _.emitUndefined()?;
            const call_args: [1]u32 = [ undef ];
            return _.emitCallDirect(0x8000_0000 | dep_idx, call_args[0..1]);
        }
        const spec_v = _.emitString(spec)?;
        return _.emitRequireDynamic(spec_v);
    }

    fn addDepAndGetStaticExports(*_, spec: []const u8): u32! {
        if (resolved := _.resolveDep(spec)) {
            let dep_idx: u32 = 0;
            let found = false;
            let di: usize = 0;
            while (di < _.dep_paths.items.len) : (di += 1) {
                if (std.mem.eql(u8, _.dep_paths.items[di], resolved)) {
                    dep_idx = @as(u32, @intCast(di));
                    found = true;
                    if (di < _.dep_is_static.items.len) {
                        _.dep_is_static.items[di] = true;
                    }
                    break;
                }
            }
            const dep_path_slice = if (found) _.dep_paths.items[@as(usize, dep_idx)] else resolved;
            if (found) {
                _.allocator.free(resolved);
            } else {
                dep_idx = @as(u32, @intCast(_.dep_paths.items.len));
                _.dep_paths.append(resolved)?;
                _.dep_is_static.append(true)?;
            }
            const hval = std.hash.Wyhash.hash(0, dep_path_slice);
            const hex_digits = "0123456789abcdef";
            let exp_key_buf: [28]u8 = undefined;
            @memcpy(exp_key_buf[0..12], "__bun_aot_e_");
            let hi: usize = 0;
            while (hi < 16) : (hi += 1) {
                const shift: u6 = @as(u6, @intCast((15 - hi) * 4));
                exp_key_buf[12 + hi] = hex_digits[@as(usize, @intCast((hval >> shift) & 0xf))];
            }
            const exp_pk = _.internPropKey(exp_key_buf[0..28])?;
            const g = _.emitGlobalThis()?;
            const cached_exp = _.emitPropGet(g, exp_pk)?;
            const undef_v = _.emitUndefined()?;
            const is_undef = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, cached_exp, undef_v)?;
            const ns_blk = _.createBlock()?;
            const exp_blk = _.createBlock()?;
            const merge_blk = _.createBlock()?;
            const result_v = _.addBlockParam(merge_blk);
            _.setBranch(_.cur_block, is_undef, ns_blk, exp_blk)?;
            _.setCurrentBlock(ns_blk);
            const ns_v = _.emitModuleNamespace(0x8000_0000 | dep_idx)?;
            const a0: [1]u32 = [ ns_v ];
            _.setJump(ns_blk, merge_blk, a0[0..1])?;
            _.setCurrentBlock(exp_blk);
            const a1: [1]u32 = [ cached_exp ];
            _.setJump(exp_blk, merge_blk, a1[0..1])?;
            _.setCurrentBlock(merge_blk);
            return result_v;
        }
        const spec_v = _.emitString(spec)?;
        return _.emitRequireDynamic(spec_v);
    }

    fn tryConsumeSingleStringArg(*_): ([]const u8)? {
        const saved = _.pos;
        if (!_.matchByte('(')) return null;
        _.skipWsAndComments();
        const q = _.peek();
        if (q != '"' && q != '\'') {
            _.pos = saved;
            return null;
        }
        _.pos += 1;
        const s_start = _.pos;
        while (_.pos < _.source.len && _.source[_.pos] != q) {
            if (_.source[_.pos] == '\\') {
                _.pos = saved;
                return null;
            }
            _.pos += 1;
        }
        if (_.pos >= _.source.len) {
            _.pos = saved;
            return null;
        }
        const spec = _.source[s_start.._.pos];
        _.pos += 1;
        _.skipWsAndComments();
        if (!_.matchByte(')')) {
            _.pos = saved;
            return null;
        }
        if (spec.len == 0) {
            _.pos = saved;
            return null;
        }
        return spec;
    }

    fn declareVar(*_, name: []const u8, val_id: u32)! {
        if (name.len == 0) return;
        if (_.in_module_body && _.block_depth == 0) {
            _.bindModuleVar(name, val_id)?;
        } else {
            _.setLocal(name, val_id)?;
        }
    }

    fn assignVar(*_, name: []const u8, val_id: u32)! {
        if (idx := _.findLocalIdx(name)) {
            const b = _.locals.items[idx];
            if (b.is_boxed) {
                const zero = _.emitInteger(0)?;
                * = _.emitElemSet(b.val_id, zero, 0, val_id)?;
                return;
            }
            _.locals.items[idx].val_id = val_id;
            return;
        }
        if (mb_idx := _.findModuleBindingIdx(name)) {
            const mb = _.module_bindings.items[mb_idx];
            const g = _.emitGlobalThis()?;
            * = _.emitPropSet(g, mb.slot_pk, 0, val_id)?;
            if (mb.export_prop_pk != wire_records.NONE && _.mod_exports_slot_pk != wire_records.NONE) {
                const exp_obj = _.emitPropGet(g, _.mod_exports_slot_pk)?;
                * = _.emitPropSet(exp_obj, mb.export_prop_pk, 0, val_id)?;
            }
            if (mb.export_var_id != wire_records.NONE) {
                * = _.emitPutModuleVariable(mb.export_var_id, val_id)?;
            }
            return;
        }
        _.setLocal(name, val_id)?;
    }

    fn atEnd(): bool {
        return _.pos >= _.source.len;
    }

    fn peek(): u8 {
        if (_.pos >= _.source.len) return 0;
        return _.source[_.pos];
    }

    fn peekAt(offset: usize): u8 {
        const idx = _.pos + offset;
        if (idx >= _.source.len) return 0;
        return _.source[idx];
    }

    fn skipWsAndComments(*_) {
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                _.pos += 1;
                continue;
            }
            if (c == '/' && _.peekAt(1) == '/') {
                _.pos += 2;
                while (_.pos < _.source.len && _.source[_.pos] != '\n') {
                    _.pos += 1;
                }
                continue;
            }
            if (c == '/' && _.peekAt(1) == '*') {
                _.pos += 2;
                while (_.pos + 1 < _.source.len) {
                    if (_.source[_.pos] == '*' && _.source[_.pos + 1] == '/') {
                        _.pos += 2;
                        break;
                    }
                    _.pos += 1;
                }
                continue;
            }
            break;
        }
    }

    fn matchByte(*_, ch: u8): bool {
        _.skipWsAndComments();
        if (_.pos < _.source.len && _.source[_.pos] == ch) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    fn matchStr(*_, s: []const u8): bool {
        _.skipWsAndComments();
        if (_.pos + s.len > _.source.len) return false;
        if (!std.mem.eql(u8, _.source[_.pos .. _.pos + s.len], s)) return false;
        _.pos += s.len;
        return true;
    }

    fn readIdent(*_): []const u8 {
        _.skipWsAndComments();
        const start = _.pos;
        if (_.pos >= _.source.len) return "";
        const first = _.source[_.pos];
        if (!isIdentStart(first)) return "";
        _.pos += 1;
        while (_.pos < _.source.len && isIdentContinue(_.source[_.pos])) {
            _.pos += 1;
        }
        return _.source[start.._.pos];
    }

    fn peekKeyword(kw: []const u8): bool {
        if (_.pos + kw.len > _.source.len) return false;
        if (!std.mem.eql(u8, _.source[_.pos .. _.pos + kw.len], kw)) return false;
        if (_.pos + kw.len < _.source.len && isIdentContinue(_.source[_.pos + kw.len])) return false;
        return true;
    }

    static fn parseHexDigit(ch: u8): u32? {
        if (ch >= '0' && ch <= '9') return @as(u32, ch - '0');
        if (ch >= 'a' && ch <= 'f') return @as(u32, ch - 'a' + 10);
        if (ch >= 'A' && ch <= 'F') return @as(u32, ch - 'A' + 10);
        return null;
    }

    static fn appendWtf8CodePoint(buf: *std.array_list.Managed(u8), cp: u32)! {
        if (cp <= 0x7F) {
            buf.append(@as(u8, @intCast(cp)))?;
        } else if (cp <= 0x7FF) {
            buf.append(@as(u8, @intCast(0xC0 | (cp >> 6))))?;
            buf.append(@as(u8, @intCast(0x80 | (cp & 0x3F))))?;
        } else if (cp <= 0xFFFF) {
            buf.append(@as(u8, @intCast(0xE0 | (cp >> 12))))?;
            buf.append(@as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F))))?;
            buf.append(@as(u8, @intCast(0x80 | (cp & 0x3F))))?;
        } else if (cp <= 0x10FFFF) {
            buf.append(@as(u8, @intCast(0xF0 | (cp >> 18))))?;
            buf.append(@as(u8, @intCast(0x80 | ((cp >> 12) & 0x3F))))?;
            buf.append(@as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F))))?;
            buf.append(@as(u8, @intCast(0x80 | (cp & 0x3F))))?;
        }
    }

    fn parseHex4At(start: usize): u32? {
        if (start + 4 > _.source.len) return null;
        const d0 = parseHexDigit(_.source[start]) ?? return null;
        const d1 = parseHexDigit(_.source[start + 1]) ?? return null;
        const d2 = parseHexDigit(_.source[start + 2]) ?? return null;
        const d3 = parseHexDigit(_.source[start + 3]) ?? return null;
        return (d0 << 12) | (d1 << 8) | (d2 << 4) | d3;
    }

    fn appendDecodedEscape(*_, esc: u8, buf: *std.array_list.Managed(u8))! {
        if (esc == 'n') {
            buf.append('\n')?;
        } else if (esc == 'r') {
            buf.append('\r')?;
        } else if (esc == 't') {
            buf.append('\t')?;
        } else if (esc == 'b') {
            buf.append(0x08)?;
        } else if (esc == 'f') {
            buf.append(0x0C)?;
        } else if (esc == 'v') {
            buf.append(0x0B)?;
        } else if (esc == '0') {
            buf.append(0)?;
        } else if (esc == 'x' && _.pos + 2 <= _.source.len) {
            if (d0 := parseHexDigit(_.source[_.pos])) {
                if (d1 := parseHexDigit(_.source[_.pos + 1])) {
                    buf.append(@as(u8, @intCast((d0 << 4) | d1)))?;
                    _.pos += 2;
                    return;
                }
            }
            buf.append(esc)?;
        } else if (esc == 'u') {
            if (_.pos < _.source.len && _.source[_.pos] == '{') {
                let p = _.pos + 1;
                let cp: u32 = 0;
                let ok = false;
                while (p < _.source.len && _.source[p] != '}') : (p += 1) {
                    if (d := parseHexDigit(_.source[p])) {
                        cp = (cp << 4) | d;
                        ok = true;
                    } else {
                        ok = false;
                        break;
                    }
                }
                if (ok && p < _.source.len && _.source[p] == '}' && cp <= 0x10FFFF) {
                    appendWtf8CodePoint(buf, cp)?;
                    _.pos = p + 1;
                    return;
                }
                buf.append(esc)?;
            } else if (hi := _.parseHex4At(_.pos)) {
                _.pos += 4;
                if (hi >= 0xD800 && hi <= 0xDBFF && _.pos + 6 <= _.source.len && _.source[_.pos] == '\\' && _.source[_.pos + 1] == 'u') {
                    if (lo := _.parseHex4At(_.pos + 2)) {
                        if (lo >= 0xDC00 && lo <= 0xDFFF) {
                            const full_cp = 0x10000 + ((hi - 0xD800) << 10) + (lo - 0xDC00);
                            appendWtf8CodePoint(buf, full_cp)?;
                            _.pos += 6;
                            return;
                        }
                    }
                }
                appendWtf8CodePoint(buf, hi)?;
                return;
            } else {
                buf.append(esc)?;
            }
        } else {
            buf.append(esc)?;
        }
    }

    fn parseStringLiteral(*_, quote: u8): u32! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        defer buf.deinit();
        _.pos += 1;
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            _.pos += 1;
            if (c == quote) break;
            if (c == '\\' && _.pos < _.source.len) {
                const esc = _.source[_.pos];
                _.pos += 1;
                _.appendDecodedEscape(esc, &buf)?;
            } else {
                buf.append(c)?;
            }
        }
        return _.emitString(buf.items);
    }

    fn parseTemplateLiteral(*_): u32!anyerror {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        defer buf.deinit();
        let has_result = false;
        let result_val: u32 = 0;
        _.pos += 1;
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == '`') {
                _.pos += 1;
                break;
            }
            if (c == '$' && _.pos + 1 < _.source.len && _.source[_.pos + 1] == '{') {
                if (buf.items.len > 0) {
                    const part = _.emitString(buf.items)?;
                    buf.clearRetainingCapacity();
                    if (!has_result) {
                        result_val = part;
                        has_result = true;
                    } else {
                        result_val = _.emitBinary(wire_records.OPCODE_ADD, 0, result_val, part)?;
                    }
                }
                _.pos += 2;
                const expr_val = _.parseExpr()?;
                const str_val = _.emitUnary(wire_records.OPCODE_TO_STRING, 0, expr_val)?;
                _.skipWsAndComments();
                * = _.matchByte('}');
                if (!has_result) {
                    result_val = str_val;
                    has_result = true;
                } else {
                    result_val = _.emitBinary(wire_records.OPCODE_ADD, 0, result_val, str_val)?;
                }
                continue;
            }
            _.pos += 1;
            if (c == '\\' && _.pos < _.source.len) {
                const esc = _.source[_.pos];
                _.pos += 1;
                _.appendDecodedEscape(esc, &buf)?;
            } else {
                buf.append(c)?;
            }
        }
        if (buf.items.len > 0) {
            const tail = _.emitString(buf.items)?;
            if (!has_result) {
                result_val = tail;
                has_result = true;
            } else {
                result_val = _.emitBinary(wire_records.OPCODE_ADD, 0, result_val, tail)?;
            }
        }
        if (!has_result) {
            return _.emitString("");
        }
        return result_val;
    }

    fn isArrowFuncParen(*_): bool {
        let p = _.pos;
        if (p >= _.source.len || _.source[p] != '(') return false;
        let depth: usize = 1;
        p += 1;
        while (p < _.source.len && depth > 0) {
            const c = _.source[p];
            if (c == '"' || c == '\'' || c == '`') {
                const q = c;
                p += 1;
                while (p < _.source.len) {
                    const sc = _.source[p];
                    p += 1;
                    if (sc == '\\' && p < _.source.len) {
                        p += 1;
                    } else if (sc == q) {
                        break;
                    }
                }
                continue;
            }
            if (c == '(') {
                depth += 1;
            } else if (c == ')') {
                depth -= 1;
            }
            p += 1;
        }
        if (depth != 0) return false;
        while (p < _.source.len && (_.source[p] == ' ' || _.source[p] == '\t' || _.source[p] == '\r' || _.source[p] == '\n')) {
            p += 1;
        }
        if (p < _.source.len && _.source[p] == ':') {
            p += 1;
            let td: usize = 0;
            while (p < _.source.len) {
                const tc = _.source[p];
                if (tc == '=' && p + 1 < _.source.len && _.source[p + 1] == '>' && td == 0) {
                    return true;
                }
                if (tc == '<' || tc == '(' || tc == '[' || tc == '{') {
                    td += 1;
                } else if (tc == '>' || tc == ')' || tc == ']' || tc == '}') {
                    if (td == 0) return false;
                    td -= 1;
                } else if (td == 0 && (tc == ';' || tc == ',')) {
                    return false;
                }
                p += 1;
            }
            return false;
        }
        return p + 1 < _.source.len && _.source[p] == '=' && _.source[p + 1] == '>';
    }

    fn skipArrowExprBody(*_) {
        let pdepth: usize = 0;
        let bdepth: usize = 0;
        let kdepth: usize = 0;
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == '"' || c == '\'' || c == '`') {
                const q = c;
                _.pos += 1;
                while (_.pos < _.source.len) {
                    const sc = _.source[_.pos];
                    _.pos += 1;
                    if (sc == '\\' && _.pos < _.source.len) {
                        _.pos += 1;
                    } else if (sc == q) {
                        break;
                    }
                }
                continue;
            }
            if (c == '/' && _.pos + 1 < _.source.len && _.source[_.pos + 1] == '/') {
                while (_.pos < _.source.len && _.source[_.pos] != '\n') {
                    _.pos += 1;
                }
                continue;
            }
            if (c == '/' && _.pos + 1 < _.source.len && _.source[_.pos + 1] == '*') {
                _.pos += 2;
                while (_.pos + 1 < _.source.len && !(_.source[_.pos] == '*' && _.source[_.pos + 1] == '/')) {
                    _.pos += 1;
                }
                if (_.pos + 1 < _.source.len) _.pos += 2;
                continue;
            }
            if (c == '(') {
                pdepth += 1;
            } else if (c == ')') {
                if (pdepth == 0 && bdepth == 0 && kdepth == 0) break;
                if (pdepth > 0) pdepth -= 1;
            } else if (c == '{') {
                bdepth += 1;
            } else if (c == '}') {
                if (pdepth == 0 && bdepth == 0 && kdepth == 0) break;
                if (bdepth > 0) bdepth -= 1;
            } else if (c == '[') {
                kdepth += 1;
            } else if (c == ']') {
                if (pdepth == 0 && bdepth == 0 && kdepth == 0) break;
                if (kdepth > 0) kdepth -= 1;
            } else if (pdepth == 0 && bdepth == 0 && kdepth == 0 && (c == ',' || c == ';')) {
                break;
            }
            _.pos += 1;
        }
    }

    fn setFuncSourceSpan(*_, fn_id: u32, start_pos: usize, end_pos: usize) {
        if (fn_id == 0 || fn_id == wire_records.NONE) return;
        const idx = @as(usize, fn_id - 1);
        if (idx >= _.functions.items.len) return;
        if (_.source.ptr != _.orig_source.ptr) return;
        if (end_pos > start_pos && end_pos <= _.orig_source.len) {
            _.functions.items[idx].source_start = @as(u32, @intCast(start_pos));
            _.functions.items[idx].source_end = @as(u32, @intCast(end_pos));
        }
    }

    fn parseArrowFunc(*_, has_parens: bool, is_async: bool, fn_source_start: usize): u32!anyerror {
        let params_pos = _.pos;
        let param_count: u32 = 0;
        if (has_parens) {
            * = _.matchByte('(');
            params_pos = _.pos;
            let saw_param_token = false;
            let pdepth: usize = 1;
            while (_.pos < _.source.len && pdepth > 0) {
                const c = _.source[_.pos];
                if (c == '(') {
                    pdepth += 1;
                } else if (c == ')') {
                    pdepth -= 1;
                    if (pdepth == 0) {
                        if (saw_param_token) param_count += 1;
                        _.pos += 1;
                        break;
                    }
                } else if (pdepth == 1 && c == ',') {
                    if (saw_param_token) {
                        param_count += 1;
                        saw_param_token = false;
                    }
                } else if (pdepth == 1 && c != ' ' && c != '\t' && c != '\r' && c != '\n') {
                    saw_param_token = true;
                }
                _.pos += 1;
            }
        } else {
            params_pos = _.pos;
            const pname = _.readIdent();
            * = pname;
            param_count = 1;
        }
        _.skipWsAndComments();
        if (_.peek() == ':') {
            _.pos += 1;
            let td: usize = 0;
            while (_.pos < _.source.len) {
                const tc = _.source[_.pos];
                if (tc == '=' && _.pos + 1 < _.source.len && _.source[_.pos + 1] == '>' && td == 0) {
                    break;
                }
                if (tc == '<' || tc == '(' || tc == '[' || tc == '{') {
                    td += 1;
                } else if (tc == '>' || tc == ')' || tc == ']' || tc == '}') {
                    if (td > 0) td -= 1;
                }
                _.pos += 1;
            }
        }
        * = _.matchStr("=>");
        _.skipWsAndComments();
        let is_expr_body = false;
        let body_pos = _.pos;
        let body_end = _.pos;
        if (_.matchByte('{')) {
            body_pos = _.pos;
            _.skipRemainingBlock();
            body_end = if (_.pos > 0 && _.source[_.pos - 1] == '}') _.pos - 1 else _.pos;
        } else {
            is_expr_body = true;
            body_pos = _.pos;
            _.skipArrowExprBody();
            body_end = _.pos;
        }
        const name_sid = _.internString("<arrow>")?;
        const fn_id = @as(u32, @intCast(1 + _.functions.items.len));
        const params_first = _.declared_type_count;
        _.declared_type_count += param_count;
        _.functions.append(FuncDef{
            name: "<arrow>",
            name_str_id: name_sid,
            fn_id: fn_id,
            param_count: param_count,
            params_first: params_first,
            code_start: 0,
            code_count: 0,
            block_count: 0,
            value_count: 0,
            decl_params_pos: params_pos,
            decl_body_pos: body_pos,
            decl_body_end: body_end,
            is_expr_body: is_expr_body,
            super_base_start: 0,
            super_base_end: 0,
            is_default_derived_ctor: false,
            ctor_fields_start: 0,
            ctor_fields_count: 0,
            is_async: is_async,
            is_arrow: true,
            class_id: _.cur_class_id,
        })?;
        let fn_source_end = _.pos;
        if (is_expr_body) {
            while (fn_source_end > fn_source_start) {
                const tc = _.source[fn_source_end - 1];
                if (tc == ' ' || tc == '\t' || tc == '\r' || tc == '\n') {
                    fn_source_end -= 1;
                } else {
                    break;
                }
            }
        }
        _.setFuncSourceSpan(fn_id, fn_source_start, fn_source_end);
        return _.emitClosureForFn(fn_id, true);
    }

    fn parseNumberLiteral(*_): u32! {
        const start = _.pos;
        let is_float = false;
        let buf = std.array_list.Managed(u8).init(_.allocator);
        defer buf.deinit();

        if (_.source[_.pos] == '0' && _.pos + 1 < _.source.len && (_.source[_.pos + 1] == 'x' || _.source[_.pos + 1] == 'X')) {
            buf.append('0')?;
            buf.append('x')?;
            _.pos += 2;
            while (_.pos < _.source.len) {
                const c = _.source[_.pos];
                if (c == '_') {
                    _.pos += 1;
                    continue;
                }
                if (isHexDigit(c)) {
                    buf.append(c)?;
                    _.pos += 1;
                } else {
                    break;
                }
            }
            if (_.pos < _.source.len && _.source[_.pos] == 'n') {
                _.pos += 1;
                const g = _.emitGlobalThis()?;
                const bi_pk = _.internPropKey("BigInt")?;
                const bi_fn = _.emitPropGet(g, bi_pk)?;
                const arg_s = _.emitString(buf.items)?;
                const args: [1]u32 = [arg_s];
                return _.emitCall(bi_fn, _.emitUndefined()?, args[0..1], bi_pk);
            }
            const parsed = std.fmt.parseInt(i64, buf.items, 0) catch 0;
            return _.emitInteger(parsed);
        }

        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == '_') {
                _.pos += 1;
                continue;
            }
            if (c >= '0' && c <= '9') {
                buf.append(c)?;
                _.pos += 1;
            } else if (c == '.' && !is_float) {
                is_float = true;
                buf.append(c)?;
                _.pos += 1;
            } else if ((c == 'e' || c == 'E') && !is_float) {
                is_float = true;
                buf.append(c)?;
                _.pos += 1;
                if (_.pos < _.source.len && (_.source[_.pos] == '+' || _.source[_.pos] == '-')) {
                    buf.append(_.source[_.pos])?;
                    _.pos += 1;
                }
            } else {
                break;
            }
        }
        * = start;
        if (!is_float && _.pos < _.source.len && _.source[_.pos] == 'n') {
            _.pos += 1;
            const g = _.emitGlobalThis()?;
            const bi_pk = _.internPropKey("BigInt")?;
            const bi_fn = _.emitPropGet(g, bi_pk)?;
            const arg_s = _.emitString(buf.items)?;
            const args: [1]u32 = [arg_s];
            return _.emitCall(bi_fn, _.emitUndefined()?, args[0..1], bi_pk);
        }
        if (is_float) {
            const fval = std.fmt.parseFloat(f64, buf.items) catch 0.0;
            return _.emitDouble(fval);
        }
        const ival = std.fmt.parseInt(i64, buf.items, 10) catch {
            const fval = std.fmt.parseFloat(f64, buf.items) catch 0.0;
            return _.emitDouble(fval);
        };
        if (ival >= -2147483648 && ival <= 2147483647) {
            return _.emitInteger(ival);
        }
        return _.emitDouble(@as(f64, @floatFromInt(ival)));
    }

    fn parseRegExpLiteral(*_): u32!anyerror {
        _.pos += 1; // consume opening '/'
        const pat_start = _.pos;
        let in_char_class = false;
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == '\\' && _.pos + 1 < _.source.len) {
                _.pos += 2;
                continue;
            }
            if (c == '[') {
                in_char_class = true;
            } else if (c == ']') {
                in_char_class = false;
            } else if (c == '/' && !in_char_class) {
                break;
            } else if (c == '\n' || c == '\r') {
                break;
            }
            _.pos += 1;
        }
        const pat_end = _.pos;
        if (_.pos < _.source.len && _.source[_.pos] == '/') {
            _.pos += 1;
        }
        let flags: u32 = 0;
        while (_.pos < _.source.len && isIdentContinue(_.source[_.pos])) {
            const fc = _.source[_.pos];
            if (fc == 'd') {
                flags |= wire_records.REGEXP_FLAG_HAS_INDICES;
            } else if (fc == 'g') {
                flags |= wire_records.REGEXP_FLAG_GLOBAL;
            } else if (fc == 'i') {
                flags |= wire_records.REGEXP_FLAG_IGNORE_CASE;
            } else if (fc == 'm') {
                flags |= wire_records.REGEXP_FLAG_MULTILINE;
            } else if (fc == 's') {
                flags |= wire_records.REGEXP_FLAG_DOT_ALL;
            } else if (fc == 'u') {
                flags |= wire_records.REGEXP_FLAG_UNICODE;
            } else if (fc == 'v') {
                flags |= wire_records.REGEXP_FLAG_UNICODE_SETS;
            } else if (fc == 'y') {
                flags |= wire_records.REGEXP_FLAG_STICKY;
            }
            _.pos += 1;
        }
        const pat_sid = _.internString(_.source[pat_start..pat_end])?;
        return _.emitNewRegExp(pat_sid, flags);
    }

    fn parseFuncDefWithName(*_, display_name: []const u8, is_async: bool, fn_source_start: usize): u32!anyerror {
        _.skipWsAndComments();
        * = _.matchByte('(');
        const params_pos = _.pos;
        let param_count: u32 = 0;
        let saw_param_token = false;
        let pdepth: usize = 1;
        while (_.pos < _.source.len && pdepth > 0) {
            const c = _.source[_.pos];
            if (c == '(') {
                pdepth += 1;
            } else if (c == ')') {
                pdepth -= 1;
                if (pdepth == 0) {
                    if (saw_param_token) param_count += 1;
                    _.pos += 1;
                    break;
                }
            } else if (pdepth == 1 && c == ',') {
                if (saw_param_token) {
                    param_count += 1;
                    saw_param_token = false;
                }
            } else if (pdepth == 1 && c != ' ' && c != '\t' && c != '\r' && c != '\n') {
                saw_param_token = true;
            }
            _.pos += 1;
        }
        _.skipWsAndComments();
        if (_.peek() == ':') {
            while (_.pos < _.source.len && _.source[_.pos] != '{') {
                _.pos += 1;
            }
        }
        * = _.matchByte('{');
        const body_pos = _.pos;
        _.skipRemainingBlock();
        const body_end = if (_.pos > 0 && _.source[_.pos - 1] == '}') _.pos - 1 else _.pos;
        const name_sid = _.internString(display_name)?;
        const fn_id = @as(u32, @intCast(1 + _.functions.items.len));
        const params_first = _.declared_type_count;
        _.declared_type_count += param_count;
        _.functions.append(FuncDef{
            name: "",
            name_str_id: name_sid,
            fn_id: fn_id,
            param_count: param_count,
            params_first: params_first,
            code_start: 0,
            code_count: 0,
            block_count: 0,
            value_count: 0,
            decl_params_pos: params_pos,
            decl_body_pos: body_pos,
            decl_body_end: body_end,
            is_expr_body: false,
            super_base_start: 0,
            super_base_end: 0,
            is_default_derived_ctor: false,
            ctor_fields_start: 0,
            ctor_fields_count: 0,
            is_async: is_async,
            class_id: _.cur_class_id,
        })?;
        _.setFuncSourceSpan(fn_id, fn_source_start, _.pos);
        return fn_id;
    }

    fn parseFunctionExpr(*_, is_async: bool, fn_source_start: usize): u32!anyerror {
        _.skipWsAndComments();
        let fn_name: []const u8 = "";
        if (isIdentStart(_.peek())) {
            fn_name = _.readIdent();
        }
        const display_name = if (fn_name.len > 0) fn_name else "<anonymous>";
        const fn_id = _.parseFuncDefWithName(display_name, is_async, fn_source_start)?;
        return _.emitClosureForFn(fn_id, false);
    }

    fn parseClass(*_, is_expr: bool, class_start: usize): u32!anyerror {
        _.skipWsAndComments();
        let class_name: []const u8 = "";
        if (isIdentStart(_.peek()) && !_.peekKeyword("extends") && !_.peekKeyword("implements")) {
            class_name = _.readIdent();
        }
        _.skipWsAndComments();
        if (_.peek() == '<') {
            let td: usize = 0;
            while (_.pos < _.source.len) {
                const tc = _.source[_.pos];
                if (tc == '<') {
                    td += 1;
                } else if (tc == '>') {
                    if (td > 0) td -= 1;
                    _.pos += 1;
                    if (td == 0) break;
                    continue;
                } else if (tc == '{' && td == 0) {
                    break;
                }
                _.pos += 1;
            }
            _.skipWsAndComments();
        }
        let base_val: u32 = wire_records.NONE;
        let base_expr_start: usize = 0;
        let base_expr_end: usize = 0;
        if (_.peekKeyword("extends")) {
            const ekw = _.readIdent();
            * = ekw;
            _.skipWsAndComments();
            base_expr_start = _.pos;
            let edepth: usize = 0;
            while (_.pos < _.source.len) {
                const ec = _.source[_.pos];
                if (ec == '(' || ec == '[') {
                    edepth += 1;
                } else if (ec == ')' || ec == ']') {
                    if (edepth > 0) edepth -= 1;
                } else if (edepth == 0 && (ec == '{' || _.peekKeyword("implements"))) {
                    break;
                }
                _.pos += 1;
            }
            base_expr_end = _.pos;
            while (base_expr_end > base_expr_start) {
                const lc = _.source[base_expr_end - 1];
                if (lc == ' ' || lc == '\t' || lc == '\r' || lc == '\n') {
                    base_expr_end -= 1;
                } else {
                    break;
                }
            }
            if (base_expr_end > base_expr_start) {
                const saved_source = _.source;
                const saved_after = _.pos;
                _.source = saved_source[0..base_expr_end];
                _.pos = base_expr_start;
                base_val = _.parseExpr()?;
                _.source = saved_source;
                _.pos = saved_after;
            }
        }
        _.skipWsAndComments();
        if (_.peekKeyword("implements")) {
            * = _.readIdent();
            while (_.pos < _.source.len && _.source[_.pos] != '{') {
                _.pos += 1;
            }
        }
        * = _.matchByte('{');
        const class_id = @as(u32, @intCast(1 + _.class_private_scopes.items.len));
        const priv_members_start = @as(u32, @intCast(_.class_private_members.items.len));
        const prev_class_id = _.cur_class_id;
        _.class_private_scopes.append(ClassPrivateScope{
            parent_class_id: prev_class_id,
            members_start: priv_members_start,
            members_count: 0,
        })?;
        _.cur_class_id = class_id;
        let ctor_fn_id: u32 = wire_records.NONE;
        const empty_pos = _.pos;
        let methods = std.array_list.Managed(ClassMethodEntry).init(_.allocator);
        defer methods.deinit();
        let inst_fields = std.array_list.Managed(ClassFieldEntry).init(_.allocator);
        defer inst_fields.deinit();
        let static_fields = std.array_list.Managed(ClassFieldEntry).init(_.allocator);
        defer static_fields.deinit();

        while (!_.atEnd()) {
            _.skipWsAndComments();
            if (_.matchByte('}')) break;
            if (_.matchByte(';')) continue;
            let is_static = false;
            let is_async = false;
            let is_declare = false;
            let is_abstract = false;
            let is_static_block = false;
            let method_start = _.pos;
            while (true) {
                if (!is_static && _.peekKeyword("static")) {
                    const saved_st = _.pos;
                    const skw = _.readIdent();
                    * = skw;
                    _.skipWsAndComments();
                    const sc = _.peek();
                    if (sc == '{') {
                        is_static_block = true;
                        break;
                    }
                    if (sc == '(' || sc == '=' || sc == ';' || sc == '}' || sc == ':') {
                        _.pos = saved_st;
                        break;
                    }
                    is_static = true;
                    if (!is_async) method_start = _.pos;
                    continue;
                }
                if (_.peekKeyword("public") || _.peekKeyword("private") || _.peekKeyword("protected") ||
                    _.peekKeyword("readonly") || _.peekKeyword("override") || _.peekKeyword("declare") ||
                    _.peekKeyword("abstract") || _.peekKeyword("async") || _.peekKeyword("accessor"))
                {
                    const saved_mod = _.pos;
                    const mkw = _.readIdent();
                    _.skipWsAndComments();
                    const mc = _.peek();
                    if (mc == '(' || mc == '=' || mc == ';' || mc == '}' || mc == '\n' || mc == ':') {
                        _.pos = saved_mod;
                        break;
                    }
                    if (std.mem.eql(u8, mkw, "async")) {
                        is_async = true;
                    } else if (std.mem.eql(u8, mkw, "declare")) {
                        is_declare = true;
                    } else if (std.mem.eql(u8, mkw, "abstract")) {
                        is_abstract = true;
                    } else if (!is_async) {
                        method_start = _.pos;
                    }
                    continue;
                }
                break;
            }
            if (is_static_block) {
                * = _.matchByte('{');
                const blk_start = _.pos;
                _.skipRemainingBlock();
                const blk_end = if (_.pos > 0 && _.source[_.pos - 1] == '}') _.pos - 1 else _.pos;
                static_fields.append(ClassFieldEntry{
                    name: "",
                    init_start: blk_start,
                    init_end: blk_end,
                    has_init: true,
                    is_static: true,
                    is_static_block: true,
                    class_id: class_id,
                })?;
                continue;
            }
            let accessor_kind: u8 = 0; // 0 = method, 1 = get, 2 = set
            if (_.peekKeyword("get") || _.peekKeyword("set")) {
                const saved_gs = _.pos;
                const gskw = _.readIdent();
                _.skipWsAndComments();
                const nc = _.peek();
                if (nc == '(' || nc == '=' || nc == ';' || nc == '}' || nc == '\n') {
                    _.pos = saved_gs;
                } else {
                    accessor_kind = if (std.mem.eql(u8, gskw, "get")) 1 else 2;
                }
            }
            if (_.matchByte('*')) {
                _.skipWsAndComments();
            }
            let member_name: []const u8 = "";
            let is_private = false;
            let computed_key_start: usize = 0;
            let computed_key_end: usize = 0;
            if (_.peek() == '[') {
                _.pos += 1;
                computed_key_start = _.pos;
                let bdepth: usize = 1;
                while (_.pos < _.source.len && bdepth > 0) {
                    const bc = _.source[_.pos];
                    if (bc == '[') {
                        bdepth += 1;
                    } else if (bc == ']') {
                        bdepth -= 1;
                        if (bdepth == 0) break;
                    }
                    _.pos += 1;
                }
                computed_key_end = _.pos;
                * = _.matchByte(']');
                member_name = _.source[computed_key_start..computed_key_end];
            } else if (_.peek() == '#' && isIdentStart(_.peekAt(1))) {
                is_private = true;
                _.pos += 1;
                member_name = _.readIdent();
            } else if (isIdentStart(_.peek())) {
                member_name = _.readIdent();
            } else if (_.peek() == '"' || _.peek() == '\'') {
                member_name = _.readStringKey(_.peek())?;
            } else if (_.peek() >= '0' && _.peek() <= '9') {
                const nstart = _.pos;
                while (_.pos < _.source.len && _.source[_.pos] >= '0' && _.source[_.pos] <= '9') {
                    _.pos += 1;
                }
                member_name = _.source[nstart.._.pos];
            } else {
                _.pos += 1;
                continue;
            }
            _.skipWsAndComments();
            if (_.peek() == '?' || _.peek() == '!') {
                _.pos += 1;
                _.skipWsAndComments();
            }
            if (_.peek() == '<') {
                let md: usize = 0;
                const saved_gen = _.pos;
                while (_.pos < _.source.len) {
                    const gc = _.source[_.pos];
                    if (gc == '<') {
                        md += 1;
                    } else if (gc == '>') {
                        if (md > 0) md -= 1;
                        _.pos += 1;
                        if (md == 0) break;
                        continue;
                    } else if (gc == ';' || gc == '{' || gc == '}' || gc == '\n') {
                        _.pos = saved_gen;
                        break;
                    }
                    _.pos += 1;
                }
                _.skipWsAndComments();
            }
            if (_.peek() == '(') {
                if (is_abstract || is_declare) {
                    * = _.matchByte('(');
                    let pd: usize = 1;
                    while (_.pos < _.source.len && pd > 0) : (_.pos += 1) {
                        const pc = _.source[_.pos];
                        if (pc == '(') pd += 1 else if (pc == ')') pd -= 1;
                    }
                    _.skipWsAndComments();
                    if (_.peek() == ':') {
                        _.pos += 1;
                        let td: usize = 0;
                        while (_.pos < _.source.len) {
                            const tc = _.source[_.pos];
                            if (tc == '<' || tc == '(' || tc == '[' || tc == '{') {
                                td += 1;
                            } else if (tc == '>' || tc == ')' || tc == ']' || tc == '}') {
                                if (td == 0) break;
                                td -= 1;
                            } else if (td == 0 && (tc == ';' || tc == '\n')) {
                                break;
                            }
                            _.pos += 1;
                        }
                    }
                    if (_.pos < _.source.len && _.source[_.pos] == ';') _.pos += 1;
                    continue;
                }
                const is_ctor = !is_static && !is_private && accessor_kind == 0 && computed_key_end == 0 && std.mem.eql(u8, member_name, "constructor");
                const disp = if (is_ctor) (if (class_name.len > 0) class_name else "") else if (member_name.len > 0) member_name else "<method>";
                const m_fn_id = _.parseFuncDefWithName(disp, is_async, method_start)?;
                if (base_expr_end > base_expr_start) {
                    _.functions.items[@as(usize, m_fn_id - 1)].super_base_start = base_expr_start;
                    _.functions.items[@as(usize, m_fn_id - 1)].super_base_end = base_expr_end;
                }
                if (is_private && member_name.len > 0) {
                    let already_pm = false;
                    const sc_ref = _.class_private_scopes.items[@as(usize, class_id - 1)];
                    let pmi: u32 = 0;
                    while (pmi < sc_ref.members_count) : (pmi += 1) {
                        if (std.mem.eql(u8, _.class_private_members.items[@as(usize, sc_ref.members_start + pmi)].name, member_name)) {
                            already_pm = true;
                            break;
                        }
                    }
                    if (!already_pm) {
                        _.class_private_members.append(ClassPrivateMember{
                            name: member_name,
                            is_proto_member: !is_static,
                        })?;
                        _.class_private_scopes.items[@as(usize, class_id - 1)].members_count += 1;
                    }
                }
                if (is_ctor) {
                    ctor_fn_id = m_fn_id;
                } else if (accessor_kind != 0) {
                    let merged = false;
                    let mi: usize = 0;
                    while (mi < methods.items.len) : (mi += 1) {
                        if (methods.items[mi].is_accessor &&
                            methods.items[mi].is_static == is_static &&
                            methods.items[mi].is_private == is_private &&
                            std.mem.eql(u8, methods.items[mi].name, member_name))
                        {
                            if (accessor_kind == 1) {
                                methods.items[mi].fn_id = m_fn_id;
                            } else {
                                methods.items[mi].setter_fn_id = m_fn_id;
                            }
                            merged = true;
                            break;
                        }
                    }
                    if (!merged) {
                        methods.append(ClassMethodEntry{
                            name: member_name,
                            fn_id: if (accessor_kind == 1) m_fn_id else wire_records.NONE,
                            setter_fn_id: if (accessor_kind == 2) m_fn_id else wire_records.NONE,
                            is_static: is_static,
                            is_accessor: true,
                            computed_key_start: computed_key_start,
                            computed_key_end: computed_key_end,
                            is_private: is_private,
                            class_id: class_id,
                        })?;
                    }
                } else {
                    methods.append(ClassMethodEntry{
                        name: member_name,
                        fn_id: m_fn_id,
                        setter_fn_id: wire_records.NONE,
                        is_static: is_static,
                        is_accessor: false,
                        computed_key_start: computed_key_start,
                        computed_key_end: computed_key_end,
                        is_private: is_private,
                        class_id: class_id,
                    })?;
                }
            } else {
                // Class field declaration (optional TS type annotation + optional `= <init>`).
                if (_.peek() == ':') {
                    _.pos += 1;
                    let td: usize = 0;
                    while (_.pos < _.source.len) {
                        const tc = _.source[_.pos];
                        if (tc == '<' || tc == '(' || tc == '[' || tc == '{') {
                            td += 1;
                        } else if (tc == '>' || tc == ')' || tc == ']' || tc == '}') {
                            if (td == 0) break;
                            td -= 1;
                        } else if (td == 0 && (tc == '=' || tc == ';' || tc == '\n')) {
                            break;
                        }
                        _.pos += 1;
                    }
                    while (_.pos < _.source.len && (_.source[_.pos] == ' ' || _.source[_.pos] == '\t' || _.source[_.pos] == '\r')) {
                        _.pos += 1;
                    }
                }
                let has_init = false;
                let init_start: usize = 0;
                let init_end: usize = 0;
                if (_.peek() == '=') {
                    _.pos += 1;
                    _.skipWsAndComments();
                    has_init = true;
                    init_start = _.pos;
                    let fd: usize = 0;
                    while (_.pos < _.source.len) {
                        const fc = _.source[_.pos];
                        if (fc == '\'' || fc == '"' || fc == '`') {
                            const quote = fc;
                            _.pos += 1;
                            while (_.pos < _.source.len) {
                                const sc = _.source[_.pos];
                                if (sc == '\\') {
                                    _.pos += 2;
                                    continue;
                                }
                                if (sc == quote) {
                                    _.pos += 1;
                                    break;
                                }
                                _.pos += 1;
                            }
                            continue;
                        }
                        if (fc == '/' && _.pos + 1 < _.source.len && _.source[_.pos + 1] == '/') {
                            if (fd == 0) break;
                            while (_.pos < _.source.len && _.source[_.pos] != '\n') {
                                _.pos += 1;
                            }
                            continue;
                        }
                        if (fc == '/' && _.pos + 1 < _.source.len && _.source[_.pos + 1] == '*') {
                            _.pos += 2;
                            while (_.pos + 1 < _.source.len && !(_.source[_.pos] == '*' && _.source[_.pos + 1] == '/')) {
                                _.pos += 1;
                            }
                            if (_.pos + 1 < _.source.len) _.pos += 2;
                            continue;
                        }
                        if (fc == '(' || fc == '[' || fc == '{') {
                            fd += 1;
                        } else if (fc == ')' || fc == ']' || fc == '}') {
                            if (fd == 0) break;
                            fd -= 1;
                        } else if (fd == 0 && (fc == ';' || fc == '\n')) {
                            break;
                        }
                        _.pos += 1;
                    }
                    init_end = _.pos;
                    while (init_end > init_start) {
                        const lc = _.source[init_end - 1];
                        if (lc == ' ' || lc == '\t' || lc == '\r' || lc == '\n') {
                            init_end -= 1;
                        } else {
                            break;
                        }
                    }
                }
                if (_.pos < _.source.len && _.source[_.pos] == ';') {
                    _.pos += 1;
                }
                if (member_name.len > 0 && !is_declare && !is_abstract) {
                    if (is_private) {
                        _.class_private_members.append(ClassPrivateMember{
                            name: member_name,
                            is_proto_member: false,
                        })?;
                        _.class_private_scopes.items[@as(usize, class_id - 1)].members_count += 1;
                    }
                    const entry = ClassFieldEntry{
                        name: member_name,
                        init_start: init_start,
                        init_end: init_end,
                        has_init: has_init,
                        is_static: is_static,
                        computed_key_start: computed_key_start,
                        computed_key_end: computed_key_end,
                        is_private: is_private,
                        class_id: class_id,
                    };
                    if (is_static) {
                        static_fields.append(entry)?;
                    } else {
                        inst_fields.append(entry)?;
                    }
                }
            }
        }
        const class_end = _.pos;

        if (ctor_fn_id == wire_records.NONE) {
            const cname = if (class_name.len > 0) class_name else "";
            const name_sid = _.internString(cname)?;
            ctor_fn_id = @as(u32, @intCast(1 + _.functions.items.len));
            const params_first = _.declared_type_count;
            const is_derived_default = base_expr_end > base_expr_start;
            const default_param_count: u32 = if (is_derived_default) 1 else 0;
            if (is_derived_default) {
                _.declared_type_count += 1;
            }
            _.functions.append(FuncDef{
                name: "",
                name_str_id: name_sid,
                fn_id: ctor_fn_id,
                param_count: default_param_count,
                params_first: params_first,
                code_start: 0,
                code_count: 0,
                block_count: 0,
                value_count: 0,
                decl_params_pos: empty_pos,
                decl_body_pos: empty_pos,
                decl_body_end: empty_pos,
                is_expr_body: false,
                super_base_start: base_expr_start,
                super_base_end: base_expr_end,
                is_default_derived_ctor: is_derived_default,
                ctor_fields_start: 0,
                ctor_fields_count: 0,
                has_rest: is_derived_default,
                class_id: class_id,
            })?;
        }
        _.setFuncSourceSpan(ctor_fn_id, class_start, class_end);
        if (inst_fields.items.len > 0) {
            const cf_start = @as(u32, @intCast(_.class_fields.items.len));
            for (f of inst_fields.items) {
                _.class_fields.append(f)?;
            }
            _.functions.items[@as(usize, ctor_fn_id - 1)].ctor_fields_start = cf_start;
            _.functions.items[@as(usize, ctor_fn_id - 1)].ctor_fields_count = @as(u32, @intCast(inst_fields.items.len));
        }

        const ctor_val = _.emitClosureForFn(ctor_fn_id, false)?;
        if (!is_expr && class_name.len > 0) {
            _.declareVar(class_name, ctor_val)?;
        }

        let proto_val: u32 = wire_records.NONE;
        let object_val: u32 = wire_records.NONE;
        let define_prop_fn: u32 = wire_records.NONE;
        let define_prop_pk: u32 = wire_records.NONE;

        if (base_val != wire_records.NONE) {
            const proto_pk = _.internPropKey("prototype")?;
            proto_val = _.emitPropGet(ctor_val, proto_pk)?;
            const g = _.emitGlobalThis()?;
            const obj_pk = _.internPropKey("Object")?;
            object_val = _.emitPropGet(g, obj_pk)?;
            const sp_pk = _.internPropKey("setPrototypeOf")?;
            const sp_fn = _.emitPropGet(object_val, sp_pk)?;
            const null_v = _.emitNull()?;
            const is_null = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, base_val, null_v)?;
            const null_blk = _.createBlock()?;
            const nonnull_blk = _.createBlock()?;
            const merge_blk = _.createBlock()?;
            _.setBranch(_.cur_block, is_null, null_blk, nonnull_blk)?;
            _.setCurrentBlock(null_blk);
            const sp_null_args: [2]u32 = [proto_val, null_v];
            * = _.emitCall(sp_fn, object_val, sp_null_args[0..2], sp_pk)?;
            _.setJump(_.cur_block, merge_blk, empty_u32_buf[0..0])?;
            _.setCurrentBlock(nonnull_blk);
            const typeof_base = _.emitUnary(wire_records.OPCODE_TYPE_OF, 0, base_val)?;
            const fn_str = _.emitString("function")?;
            const is_fn = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, typeof_base, fn_str)?;
            const check_proto_blk = _.createBlock()?;
            const throw_bad_base_blk = _.createBlock()?;
            const ok_base_blk = _.createBlock()?;
            _.setBranch(_.cur_block, is_fn, check_proto_blk, throw_bad_base_blk)?;
            _.setCurrentBlock(check_proto_blk);
            const base_proto = _.emitPropGet(base_val, proto_pk)?;
            const is_proto_null = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, base_proto, null_v)?;
            const check_proto_obj_blk = _.createBlock()?;
            _.setBranch(_.cur_block, is_proto_null, ok_base_blk, check_proto_obj_blk)?;
            _.setCurrentBlock(check_proto_obj_blk);
            const typeof_proto = _.emitUnary(wire_records.OPCODE_TYPE_OF, 0, base_proto)?;
            const obj_str = _.emitString("object")?;
            const is_proto_obj = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, typeof_proto, obj_str)?;
            _.setBranch(_.cur_block, is_proto_obj, ok_base_blk, throw_bad_base_blk)?;
            _.setCurrentBlock(throw_bad_base_blk);
            const te_ctor = _.emitPropGet(g, _.internPropKey("TypeError")?)?;
            const te_msg = _.emitString("Class extends value is not a constructor or null")?;
            const te_args: [1]u32 = [te_msg];
            const te_obj = _.emitConstruct(te_ctor, te_args[0..1])?;
            _.setThrow(_.cur_block, te_obj);
            _.setCurrentBlock(ok_base_blk);
            const sp_args1: [2]u32 = [proto_val, base_proto];
            * = _.emitCall(sp_fn, object_val, sp_args1[0..2], sp_pk)?;
            const sp_args2: [2]u32 = [ctor_val, base_val];
            * = _.emitCall(sp_fn, object_val, sp_args2[0..2], sp_pk)?;
            _.setJump(_.cur_block, merge_blk, empty_u32_buf[0..0])?;
            _.setCurrentBlock(merge_blk);
        }

        for (m of methods.items) {
            if (m.is_accessor) {
                if (object_val == wire_records.NONE) {
                    const g = _.emitGlobalThis()?;
                    const obj_pk = _.internPropKey("Object")?;
                    object_val = _.emitPropGet(g, obj_pk)?;
                }
                if (define_prop_fn == wire_records.NONE) {
                    define_prop_pk = _.internPropKey("defineProperty")?;
                    define_prop_fn = _.emitPropGet(object_val, define_prop_pk)?;
                }
                let target_val: u32 = ctor_val;
                if (!m.is_static) {
                    if (proto_val == wire_records.NONE) {
                        const proto_pk = _.internPropKey("prototype")?;
                        proto_val = _.emitPropGet(ctor_val, proto_pk)?;
                    }
                    target_val = proto_val;
                }
                const desc = _.emitNewDictionary()?;
                if (m.fn_id != wire_records.NONE) {
                    const get_fn = _.emitClosureForFn(m.fn_id, false)?;
                    const get_pk = _.internPropKey("get")?;
                    * = _.emitPropDefine(desc, get_pk, get_fn)?;
                }
                if (m.setter_fn_id != wire_records.NONE) {
                    const set_fn = _.emitClosureForFn(m.setter_fn_id, false)?;
                    const set_pk = _.internPropKey("set")?;
                    * = _.emitPropDefine(desc, set_pk, set_fn)?;
                }
                const cfg_pk = _.internPropKey("configurable")?;
                const true_val = _.emitBoolean(true)?;
                * = _.emitPropDefine(desc, cfg_pk, true_val)?;
                const enum_pk = _.internPropKey("enumerable")?;
                const false_val = _.emitBoolean(false)?;
                * = _.emitPropDefine(desc, enum_pk, false_val)?;
                let key_str: u32 = wire_records.NONE;
                if (m.computed_key_end > m.computed_key_start) {
                    const saved_source = _.source;
                    const saved_pos = _.pos;
                    _.source = saved_source[0..m.computed_key_end];
                    _.pos = m.computed_key_start;
                    key_str = _.parseExpr()?;
                    _.source = saved_source;
                    _.pos = saved_pos;
                } else if (m.is_private) {
                    const psid = _.internPrivateStringId(m.class_id, m.name)?;
                    key_str = _.emitStringId(psid)?;
                } else {
                    key_str = _.emitString(m.name)?;
                }
                const def_args: [3]u32 = [target_val, key_str, desc];
                * = _.emitCall(define_prop_fn, object_val, def_args[0..3], define_prop_pk)?;
            } else {
                const m_fn = _.emitClosureForFn(m.fn_id, false)?;
                if (m.computed_key_end > m.computed_key_start || m.is_private) {
                    let key_val: u32 = wire_records.NONE;
                    if (m.computed_key_end > m.computed_key_start) {
                        const saved_source = _.source;
                        const saved_pos = _.pos;
                        _.source = saved_source[0..m.computed_key_end];
                        _.pos = m.computed_key_start;
                        key_val = _.parseExpr()?;
                        _.source = saved_source;
                        _.pos = saved_pos;
                    } else {
                        const psid = _.internPrivateStringId(m.class_id, m.name)?;
                        key_val = _.emitStringId(psid)?;
                    }
                    let target_val = ctor_val;
                    if (!m.is_static) {
                        if (proto_val == wire_records.NONE) {
                            const proto_pk = _.internPropKey("prototype")?;
                            proto_val = _.emitPropGet(ctor_val, proto_pk)?;
                        }
                        target_val = proto_val;
                    }
                    if (object_val == wire_records.NONE) {
                        const g_obj = _.emitGlobalThis()?;
                        object_val = _.emitPropGet(g_obj, _.internPropKey("Object")?)?;
                    }
                    if (define_prop_fn == wire_records.NONE) {
                        define_prop_pk = _.internPropKey("defineProperty")?;
                        define_prop_fn = _.emitPropGet(object_val, define_prop_pk)?;
                    }
                    const cm_desc = _.emitNewDictionary()?;
                    const cm_true = _.emitBoolean(true)?;
                    const cm_false = _.emitBoolean(false)?;
                    * = _.emitPropDefine(cm_desc, _.internPropKey("value")?, m_fn)?;
                    * = _.emitPropDefine(cm_desc, _.internPropKey("writable")?, if (m.is_private) cm_false else cm_true)?;
                    * = _.emitPropDefine(cm_desc, _.internPropKey("enumerable")?, cm_false)?;
                    * = _.emitPropDefine(cm_desc, _.internPropKey("configurable")?, cm_true)?;
                    const cm_args: [3]u32 = [target_val, key_val, cm_desc];
                    * = _.emitCall(define_prop_fn, object_val, cm_args[0..3], define_prop_pk)?;
                } else {
                    const m_pk = _.internPropKey(m.name)?;
                    if (m.is_static) {
                        * = _.emitPropSet(ctor_val, m_pk, 0, m_fn)?;
                    } else {
                        if (proto_val == wire_records.NONE) {
                            const proto_pk = _.internPropKey("prototype")?;
                            proto_val = _.emitPropGet(ctor_val, proto_pk)?;
                        }
                        * = _.emitPropSet(proto_val, m_pk, 0, m_fn)?;
                    }
                }
            }
        }
        if (static_fields.items.len > 0) {
            const saved_source = _.source;
            const saved_pos = _.pos;
            const prev_this = _.current_this_val;
            _.current_this_val = ctor_val;
            for (sf of static_fields.items) {
                if (sf.is_static_block) {
                    if (sf.init_end > sf.init_start) {
                        const sb_locals_len = _.locals.items.len;
                        const prev_bd = _.block_depth;
                        _.block_depth += 1;
                        _.source = _.orig_source[0..sf.init_end];
                        _.pos = sf.init_start;
                        while (!_.atEnd() && !_.cur_terminated) {
                            const sb_before = _.pos;
                            _.parseStatement()?;
                            if (_.pos == sb_before) {
                                _.pos += 1;
                            }
                        }
                        _.block_depth = prev_bd;
                        _.locals.items.len = sb_locals_len;
                    }
                    continue;
                }
                let fval: u32 = wire_records.NONE;
                if (sf.has_init && sf.init_end > sf.init_start) {
                    _.source = _.orig_source[0..sf.init_end];
                    _.pos = sf.init_start;
                    fval = _.parseExpr()?;
                } else {
                    fval = _.emitUndefined()?;
                }
                if (sf.computed_key_end > sf.computed_key_start) {
                    _.source = _.orig_source[0..sf.computed_key_end];
                    _.pos = sf.computed_key_start;
                    const key_val = _.parseExpr()?;
                    * = _.emitElemDefine(ctor_val, key_val, fval)?;
                } else if (sf.is_private) {
                    const psid = _.internPrivateStringId(sf.class_id, sf.name)?;
                    const key_val = _.emitStringId(psid)?;
                    _.emitDefineOwnFieldWithEnum(ctor_val, key_val, fval, false)?;
                } else {
                    const fpk = _.internPropKey(sf.name)?;
                    * = _.emitPropDefine(ctor_val, fpk, fval)?;
                }
            }
            _.current_this_val = prev_this;
            _.source = saved_source;
            _.pos = saved_pos;
        }
        _.cur_class_id = prev_class_id;
        return ctor_val;
    }

    fn emitInstanceFields(*_, fields_start: u32, fields_count: u32): void!anyerror {
        if (fields_count == 0) return;
        const saved_source = _.source;
        const saved_pos = _.pos;
        const this_v = if (_.current_this_val != wire_records.NONE) _.current_this_val else _.emitUndefined()?;
        let i: u32 = 0;
        while (i < fields_count) : (i += 1) {
            const cf = _.class_fields.items[@as(usize, fields_start + i)];
            let fval: u32 = wire_records.NONE;
            if (cf.has_init && cf.init_end > cf.init_start) {
                _.source = _.orig_source[0..cf.init_end];
                _.pos = cf.init_start;
                fval = _.parseExpr()?;
            } else {
                fval = _.emitUndefined()?;
            }
            if (cf.computed_key_end > cf.computed_key_start) {
                _.source = _.orig_source[0..cf.computed_key_end];
                _.pos = cf.computed_key_start;
                const key_val = _.parseExpr()?;
                _.emitDefineOwnField(this_v, key_val, fval)?;
            } else if (cf.is_private) {
                const psid = _.internPrivateStringId(cf.class_id, cf.name)?;
                const key_val = _.emitStringId(psid)?;
                _.emitDefineOwnFieldWithEnum(this_v, key_val, fval, false)?;
            } else {
                const key_val = _.emitString(cf.name)?;
                _.emitDefineOwnField(this_v, key_val, fval)?;
            }
        }
        _.source = saved_source;
        _.pos = saved_pos;
    }

    fn parsePrimary(*_): u32!anyerror {
        _.skipWsAndComments();
        if (_.atEnd()) return _.emitUndefined();
        const c = _.peek();
        if (c == '"' || c == '\'') {
            return _.parseStringLiteral(c);
        }
        if (c == '`') {
            return _.parseTemplateLiteral();
        }
        if (c == '/') {
            return _.parseRegExpLiteral();
        }
        if (c >= '0' && c <= '9') {
            return _.parseNumberLiteral();
        }
        if (c == '(') {
            if (_.isArrowFuncParen()) {
                return _.parseArrowFunc(true, false, _.pos);
            }
            _.pos += 1;
            let inner = _.parseExpr()?;
            while (_.matchByte(',')) {
                inner = _.parseExpr()?;
            }
            * = _.matchByte(')');
            return inner;
        }
        if (c == '[') {
            return _.parseArrayLiteral();
        }
        if (c == '{') {
            return _.parseObjectLiteral();
        }
        if (isIdentStart(c)) {
            const ident_start = _.pos;
            const name = _.readIdent();
            const after_ident = _.pos;
            _.skipWsAndComments();
            if (_.peek() == '=' && _.peekAt(1) == '>') {
                _.pos = ident_start;
                return _.parseArrowFunc(false, false, ident_start);
            }
            if (std.mem.eql(u8, name, "async") && std.mem.indexOfScalar(u8, _.source[after_ident.._.pos], '\n') == null) {
                if (_.peekKeyword("function")) {
                    * = _.readIdent();
                    return _.parseFunctionExpr(true, ident_start);
                }
                if (_.peek() == '(' && _.isArrowFuncParen()) {
                    return _.parseArrowFunc(true, true, ident_start);
                }
                if (isIdentStart(_.peek())) {
                    const async_param_pos = _.pos;
                    * = _.readIdent();
                    _.skipWsAndComments();
                    if (_.peek() == '=' && _.peekAt(1) == '>') {
                        _.pos = async_param_pos;
                        return _.parseArrowFunc(false, true, ident_start);
                    }
                }
            }
            _.pos = after_ident;
            if (std.mem.eql(u8, name, "function")) return _.parseFunctionExpr(false, ident_start);
            if (std.mem.eql(u8, name, "class")) return _.parseClass(true, ident_start);
            if (std.mem.eql(u8, name, "this")) {
                if (_.current_this_val != wire_records.NONE) return _.current_this_val;
                return _.emitUndefined();
            }
            if (std.mem.eql(u8, name, "undefined")) return _.emitUndefined();
            if (std.mem.eql(u8, name, "null")) return _.emitNull();
            if (std.mem.eql(u8, name, "true")) return _.emitBoolean(true);
            if (std.mem.eql(u8, name, "false")) return _.emitBoolean(false);
            if (std.mem.eql(u8, name, "globalThis")) return _.emitGlobalThis();
            return _.getOrGlobal(name);
        }
        _.pos += 1;
        return _.emitUndefined();
    }

    fn parseArrayLiteral(*_): u32!anyerror {
        _.pos += 1;
        let elems = std.array_list.Managed(u32).init(_.allocator);
        defer elems.deinit();
        let arr_val: u32 = wire_records.NONE;
        _.skipWsAndComments();
        if (!_.matchByte(']')) {
            while (!_.atEnd()) {
                _.skipWsAndComments();
                if (_.matchByte(']')) break;
                if (_.peek() == '.' && _.peekAt(1) == '.' && _.peekAt(2) == '.') {
                    _.pos += 3;
                    if (arr_val == wire_records.NONE) {
                        arr_val = _.emitNewArray(elems.items)?;
                    }
                    const spread_val = _.parseExpr()?;
                    * = _.emitAppendSpread(arr_val, spread_val)?;
                } else if (_.peek() == ',') {
                    if (arr_val == wire_records.NONE) {
                        arr_val = _.emitNewArray(elems.items)?;
                    }
                    * = _.emitAppendHole(arr_val)?;
                    _.pos += 1;
                    continue;
                } else {
                    const elem = _.parseExpr()?;
                    if (arr_val != wire_records.NONE) {
                        * = _.emitAppendElement(arr_val, elem)?;
                    } else {
                        elems.append(elem)?;
                    }
                }
                _.skipWsAndComments();
                if (_.matchByte(',')) {
                    _.skipWsAndComments();
                    if (_.matchByte(']')) break;
                    continue;
                }
                * = _.matchByte(']');
                break;
            }
        }
        if (arr_val != wire_records.NONE) {
            return arr_val;
        }
        return _.emitNewArray(elems.items);
    }

    fn readStringKey(*_, quote: u8): []const u8! {
        _.pos += 1;
        let buf = std.array_list.Managed(u8).init(_.allocator);
        defer buf.deinit();
        while (!_.atEnd()) {
            const ch = _.peek();
            if (ch == quote) {
                _.pos += 1;
                break;
            }
            if (ch == '\\') {
                _.pos += 1;
                if (_.atEnd()) break;
                const esc = _.peek();
                _.pos += 1;
                _.appendDecodedEscape(esc, &buf)?;
                continue;
            }
            buf.append(ch)?;
            _.pos += 1;
        }
        const sid = _.internString(buf.items)?;
        return _.stringSlice(sid);
    }

    fn parseObjectLiteral(*_): u32!anyerror {
        _.pos += 1;
        const obj = _.emitNewDictionary()?;
        _.skipWsAndComments();
        if (!_.matchByte('}')) {
            while (!_.atEnd()) {
                _.skipWsAndComments();
                if (_.matchByte('}')) break;
                if (_.peek() == '.' && _.peekAt(1) == '.' && _.peekAt(2) == '.') {
                    _.pos += 3;
                    const spread_val = _.parseExpr()?;
                    * = _.emitCopyDataProperties(obj, spread_val, empty_u32_buf[0..0], empty_u32_buf[0..0])?;
                } else if (_.peek() == '[') {
                    const prop_start = _.pos;
                    _.pos += 1;
                    const key_expr = _.parseExpr()?;
                    * = _.matchByte(']');
                    _.skipWsAndComments();
                    let val: u32 = 0;
                    if (_.peek() == '(') {
                        const m_fn_id = _.parseFuncDefWithName("", false, prop_start)?;
                        val = _.emitClosureForFn(m_fn_id, false)?;
                    } else {
                        * = _.matchByte(':');
                        val = _.parseExpr()?;
                    }
                    * = _.emitElemDefine(obj, key_expr, val)?;
                } else if (_.peek() == '"' || _.peek() == '\'') {
                    const prop_start = _.pos;
                    const key_name = _.readStringKey(_.peek())?;
                    const pk = _.internPropKey(key_name)?;
                    _.skipWsAndComments();
                    let val: u32 = 0;
                    if (_.peek() == '(') {
                        const m_fn_id = _.parseFuncDefWithName(key_name, false, prop_start)?;
                        val = _.emitClosureForFn(m_fn_id, false)?;
                    } else {
                        * = _.matchByte(':');
                        val = _.parseExpr()?;
                    }
                    * = _.emitPropDefine(obj, pk, val)?;
                } else if (_.peek() >= '0' && _.peek() <= '9') {
                    const prop_start = _.pos;
                    const key_expr = _.parseNumberLiteral()?;
                    _.skipWsAndComments();
                    let val: u32 = 0;
                    if (_.peek() == '(') {
                        const m_fn_id = _.parseFuncDefWithName("", false, prop_start)?;
                        val = _.emitClosureForFn(m_fn_id, false)?;
                    } else {
                        * = _.matchByte(':');
                        val = _.parseExpr()?;
                    }
                    * = _.emitElemDefine(obj, key_expr, val)?;
                } else if (isIdentStart(_.peek())) {
                    const prop_start = _.pos;
                    let is_async_method = false;
                    let key_name = _.readIdent();
                    _.skipWsAndComments();
                    const is_get = std.mem.eql(u8, key_name, "get");
                    const is_set = std.mem.eql(u8, key_name, "set");
                    if ((is_get || is_set) && (isIdentStart(_.peek()) || _.peek() == '"' || _.peek() == '\'' || _.peek() == '[')) {
                        let key_val: u32 = wire_records.NONE;
                        let acc_name: []const u8 = "";
                        if (_.peek() == '[') {
                            _.pos += 1;
                            key_val = _.parseExpr()?;
                            * = _.matchByte(']');
                        } else if (_.peek() == '"' || _.peek() == '\'') {
                            acc_name = _.readStringKey(_.peek())?;
                            key_val = _.emitString(acc_name)?;
                        } else {
                            acc_name = _.readIdent();
                            key_val = _.emitString(acc_name)?;
                        }
                        _.skipWsAndComments();
                        if (_.peek() == '(') {
                            const acc_fn_id = _.parseFuncDefWithName(acc_name, false, prop_start)?;
                            const acc_fn = _.emitClosureForFn(acc_fn_id, false)?;
                            const g_acc = _.emitGlobalThis()?;
                            const obj_ctor = _.emitPropGet(g_acc, _.internPropKey("Object")?)?;
                            const def_pk = _.internPropKey("defineProperty")?;
                            const def_fn = _.emitPropGet(obj_ctor, def_pk)?;
                            const desc = _.emitNewDictionary()?;
                            const kind_pk = _.internPropKey(if (is_get) "get" else "set")?;
                            * = _.emitPropDefine(desc, kind_pk, acc_fn)?;
                            const true_v = _.emitBoolean(true)?;
                            * = _.emitPropDefine(desc, _.internPropKey("enumerable")?, true_v)?;
                            * = _.emitPropDefine(desc, _.internPropKey("configurable")?, true_v)?;
                            const def_args: [3]u32 = [ obj, key_val, desc ];
                            * = _.emitCall(def_fn, obj_ctor, def_args[0..3], def_pk)?;
                        }
                    } else {
                        if (std.mem.eql(u8, key_name, "async") && (isIdentStart(_.peek()) || _.peek() == '"' || _.peek() == '\'')) {
                            is_async_method = true;
                            key_name = if (isIdentStart(_.peek())) _.readIdent() else _.readStringKey(_.peek())?;
                            _.skipWsAndComments();
                        }
                        const pk = _.internPropKey(key_name)?;
                        let val: u32 = 0;
                        if (_.peek() == '(') {
                            const m_fn_id = _.parseFuncDefWithName(key_name, is_async_method, prop_start)?;
                            val = _.emitClosureForFn(m_fn_id, false)?;
                        } else if (_.matchByte(':')) {
                            val = _.parseExpr()?;
                        } else {
                            val = _.getOrGlobal(key_name)?;
                        }
                        * = _.emitPropDefine(obj, pk, val)?;
                    }
                } else {
                    _.pos += 1;
                    continue;
                }
                _.skipWsAndComments();
                if (_.matchByte(',')) {
                    _.skipWsAndComments();
                    if (_.matchByte('}')) break;
                    continue;
                }
                * = _.matchByte('}');
                break;
            }
        }
        return obj;
    }

    fn parseCallArgsEx(*_): CallArgs!anyerror {
        let args = std.array_list.Managed(u32).init(_.allocator);
        errdefer args.deinit();
        let has_spread = false;
        let spread_arr: u32 = wire_records.NONE;
        _.skipWsAndComments();
        if (_.matchByte(')')) {
            return CallArgs{ args: move args, has_spread: false, spread_arr: wire_records.NONE };
        }
        while (!_.atEnd()) {
            _.skipWsAndComments();
            if (_.peek() == '.' && _.peekAt(1) == '.' && _.peekAt(2) == '.') {
                _.pos += 3;
                if (!has_spread) {
                    spread_arr = _.emitNewArray(args.items)?;
                    has_spread = true;
                }
                const sp = _.parseExpr()?;
                * = _.emitAppendSpread(spread_arr, sp)?;
            } else {
                const arg = _.parseExpr()?;
                if (has_spread) {
                    * = _.emitAppendElement(spread_arr, arg)?;
                } else {
                    args.append(arg)?;
                }
            }
            _.skipWsAndComments();
            if (_.matchByte(',')) {
                _.skipWsAndComments();
                if (_.matchByte(')')) break;
                continue;
            }
            * = _.matchByte(')');
            break;
        }
        return CallArgs{ args: move args, has_spread: has_spread, spread_arr: spread_arr };
    }

    fn emitCallWithSpread(*_, callee: u32, this_val: u32, args_arr: u32): u32! {
        const g = _.emitGlobalThis()?;
        const reflect_obj = _.emitPropGet(g, _.internPropKey("Reflect")?)?;
        const apply_pk = _.internPropKey("apply")?;
        const apply_fn = _.emitPropGet(reflect_obj, apply_pk)?;
        const tv = if (this_val != wire_records.NONE) this_val else _.emitUndefined()?;
        const call_args: [3]u32 = [ callee, tv, args_arr ];
        return _.emitCall(apply_fn, reflect_obj, call_args[0..3], apply_pk);
    }

    fn emitConstructWithSpread(*_, ctor: u32, args_arr: u32): u32! {
        const g = _.emitGlobalThis()?;
        const reflect_obj = _.emitPropGet(g, _.internPropKey("Reflect")?)?;
        const ctor_pk = _.internPropKey("construct")?;
        const ctor_fn = _.emitPropGet(reflect_obj, ctor_pk)?;
        const call_args: [2]u32 = [ ctor, args_arr ];
        return _.emitCall(ctor_fn, reflect_obj, call_args[0..2], ctor_pk);
    }

    fn parseCallArgs(*_): std.array_list.Managed(u32)!anyerror {
        let ca = _.parseCallArgsEx()?;
        return move ca.args;
    }

    fn parsePostfixTail(*_, init_obj: u32): u32!anyerror {
        let obj = init_obj;
        let last_this = wire_records.NONE;
        let last_key = wire_records.NONE;
        let opt_nullish_id = wire_records.NONE;
        while (true) {
            const before_ws = _.pos;
            _.skipWsAndComments();
            const saw_newline = std.mem.indexOfScalar(u8, _.source[before_ws.._.pos], '\n') != null;
            if (_.peek() == '?' && _.peekAt(1) == '.' && !(_.peekAt(2) >= '0' && _.peekAt(2) <= '9')) {
                _.pos += 2;
                if (opt_nullish_id == wire_records.NONE) {
                    opt_nullish_id = _.createBlock()?;
                }
                const null_val = _.emitNull()?;
                const is_null = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, obj, null_val)?;
                const check_undef_id = _.createBlock()?;
                const non_null_id = _.createBlock()?;
                _.setBranch(_.cur_block, is_null, opt_nullish_id, check_undef_id)?;
                _.setCurrentBlock(check_undef_id);
                const undef_val = _.emitUndefined()?;
                const is_undef = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, obj, undef_val)?;
                _.setBranch(_.cur_block, is_undef, opt_nullish_id, non_null_id)?;
                _.setCurrentBlock(non_null_id);
                if (_.peek() == '[') {
                    _.pos += 1;
                    const idx = _.parseExpr()?;
                    * = _.matchByte(']');
                    last_this = obj;
                    last_key = wire_records.NONE;
                    obj = _.emitElemGet(obj, idx)?;
                    continue;
                }
                if (_.peek() == '<') {
                    _.trySkipCallTypeArgs();
                }
                if (_.peek() == '(') {
                    _.pos += 1;
                    let ca = _.parseCallArgsEx()?;
                    defer ca.~init();
                    if (ca.has_spread) {
                        obj = _.emitCallWithSpread(obj, last_this, ca.spread_arr)?;
                    } else {
                        obj = _.emitCall(obj, last_this, ca.args.items, last_key)?;
                    }
                    last_this = wire_records.NONE;
                    last_key = wire_records.NONE;
                    continue;
                }
                const pk_opt = _.readMemberPropKey()?;
                if (pk := pk_opt) {
                    last_this = obj;
                    last_key = pk;
                    obj = _.emitPropGet(obj, pk)?;
                    continue;
                }
                break;
            }
            if (_.peek() == '.' && _.peekAt(1) != '.') {
                _.pos += 1;
                const pk_opt = _.readMemberPropKey()?;
                if (pk := pk_opt) {
                    last_this = obj;
                    last_key = pk;
                    obj = _.emitPropGet(obj, pk)?;
                    continue;
                }
                break;
            }
            if (_.peek() == '[') {
                _.pos += 1;
                const idx = _.parseExpr()?;
                * = _.matchByte(']');
                last_this = obj;
                last_key = wire_records.NONE;
                obj = _.emitElemGet(obj, idx)?;
                continue;
            }
            if (!saw_newline && _.peek() == '<') {
                _.trySkipCallTypeArgs();
            }
            if (_.peek() == '(') {
                _.pos += 1;
                let ca = _.parseCallArgsEx()?;
                defer ca.~init();
                if (ca.has_spread) {
                    obj = _.emitCallWithSpread(obj, last_this, ca.spread_arr)?;
                } else {
                    obj = _.emitCall(obj, last_this, ca.args.items, last_key)?;
                }
                last_this = wire_records.NONE;
                last_key = wire_records.NONE;
                continue;
            }
            if (!saw_newline && _.peek() == '!' && _.peekAt(1) != '=') {
                _.pos += 1;
                continue;
            }
            break;
        }
        if (opt_nullish_id != wire_records.NONE) {
            const non_null_exit = _.cur_block;
            const merge_id = _.createBlock()?;
            const res = _.addBlockParam(merge_id);
            const non_null_arg: [1]u32 = [ obj ];
            _.setJump(non_null_exit, merge_id, non_null_arg[0..1])?;
            _.setCurrentBlock(opt_nullish_id);
            const u = _.emitUndefined()?;
            const undef_arg: [1]u32 = [ u ];
            _.setJump(opt_nullish_id, merge_id, undef_arg[0..1])?;
            _.setCurrentBlock(merge_id);
            return res;
        }
        return obj;
    }

    fn trySkipCallTypeArgs(*_) {
        if (_.peek() != '<') return;
        const saved = _.pos;
        let depth: usize = 0;
        while (_.pos < _.source.len) {
            const ch = _.source[_.pos];
            if (ch == '<') {
                depth += 1;
                _.pos += 1;
            } else if (ch == '>') {
                if (depth == 0) {
                    _.pos = saved;
                    return;
                }
                depth -= 1;
                _.pos += 1;
                if (depth == 0) {
                    _.skipWsAndComments();
                    if (_.peek() == '(') return;
                    _.pos = saved;
                    return;
                }
            } else if (ch == ';' || ch == '{' || ch == '}' || ch == ')') {
                _.pos = saved;
                return;
            } else {
                _.pos += 1;
            }
        }
        _.pos = saved;
    }

    fn parsePostfix(*_): u32!anyerror {
        let obj = wire_records.NONE;
        _.skipWsAndComments();
        if (_.peekKeyword("new")) {
            const kw = _.readIdent();
            * = kw;
            const ctor_start = _.pos;
            obj = _.parsePrimary()?;
            while (true) {
                _.skipWsAndComments();
                if (_.peek() == '.' && _.peekAt(1) != '.') {
                    _.pos += 1;
                    const pk_opt = _.readMemberPropKey()?;
                    if (pk := pk_opt) {
                        obj = _.emitPropGet(obj, pk)?;
                        continue;
                    }
                    break;
                }
                if (_.peek() == '[') {
                    _.pos += 1;
                    const idx = _.parseExpr()?;
                    * = _.matchByte(']');
                    obj = _.emitElemGet(obj, idx)?;
                    continue;
                }
                break;
            }
            const ctor_name = std.mem.trim(u8, _.source[ctor_start.._.pos], " \t\r\n");
            const is_url_ctor = std.mem.eql(u8, ctor_name, "URL") || std.mem.eql(u8, ctor_name, "globalThis.URL");
            if (_.peek() == '<') _.trySkipCallTypeArgs();
            if (_.matchByte('(')) {
                let ca = _.parseCallArgsEx()?;
                defer ca.~init();
                if (ca.has_spread) {
                    obj = _.emitConstructWithSpread(obj, ca.spread_arr)?;
                } else {
                    obj = _.emitConstruct(obj, ca.args.items)?;
                }
            } else {
                const empty_ctor_args: [0]u32 = undefined;
                obj = _.emitConstruct(obj, empty_ctor_args[0..0])?;
            }
            if (is_url_ctor) {
                // Work around JSC::AOT stopAtFalseProof false positive when reading
                // properties directly off a newly constructed URL with non-literal args.
                const box = _.emitNewDictionary()?;
                const u_pk = _.internPropKey("u")?;
                * = _.emitPropDefine(box, u_pk, obj)?;
                obj = _.emitPropGet(box, u_pk)?;
            }
            return _.parsePostfixTail(obj);
        }
        if (_.peekKeyword("super")) {
            const skw = _.readIdent();
            * = skw;
            _.skipWsAndComments();
            if (_.matchByte('(')) {
                let sargs = _.parseCallArgs()?;
                defer sargs.deinit();
                const this_v = if (_.current_this_val != wire_records.NONE) _.current_this_val else _.emitUndefined()?;
                if (_.cur_super_end > _.cur_super_start) {
                    const saved_source = _.source;
                    const saved_pos = _.pos;
                    _.source = _.orig_source[0.._.cur_super_end];
                    _.pos = _.cur_super_start;
                    const base_ctor = _.parseExpr()?;
                    _.source = saved_source;
                    _.pos = saved_pos;

                    const g_sup = _.emitGlobalThis()?;
                    const ref_obj = _.emitPropGet(g_sup, _.internPropKey("Reflect")?)?;
                    const rc_pk = _.internPropKey("construct")?;
                    const rc_fn = _.emitPropGet(ref_obj, rc_pk)?;
                    const ctor_pk = _.internPropKey("constructor")?;
                    const nt_val = _.emitPropGet(this_v, ctor_pk)?;
                    const sargs_arr = _.emitNewArray(sargs.items)?;
                    const rc_args: [3]u32 = [ base_ctor, sargs_arr, nt_val ];
                    const sup_res = _.emitCall(rc_fn, ref_obj, rc_args[0..3], rc_pk)?;
                    _.current_this_val = sup_res;
                    if (_.cur_ctor_fields_count > 0) {
                        _.emitInstanceFields(_.cur_ctor_fields_start, _.cur_ctor_fields_count)?;
                    }
                    return sup_res;
                }
                return this_v;
            }
            if (_.peek() == '.' && _.peekAt(1) != '.') {
                _.pos += 1;
                const prop = _.readIdent();
                if (_.cur_super_end > _.cur_super_start && prop.len > 0) {
                    const saved_source = _.source;
                    const saved_pos = _.pos;
                    _.source = _.orig_source[0.._.cur_super_end];
                    _.pos = _.cur_super_start;
                    const base_ctor = _.parseExpr()?;
                    _.source = saved_source;
                    _.pos = saved_pos;

                    const proto_pk = _.internPropKey("prototype")?;
                    const base_proto = _.emitPropGet(base_ctor, proto_pk)?;
                    const m_pk = _.internPropKey(prop)?;
                    const m_val = _.emitPropGet(base_proto, m_pk)?;
                    _.skipWsAndComments();
                    if (_.matchByte('(')) {
                        let margs = _.parseCallArgs()?;
                        defer margs.deinit();
                        const this_v = if (_.current_this_val != wire_records.NONE) _.current_this_val else _.emitUndefined()?;
                        return _.emitCall(m_val, this_v, margs.items, m_pk);
                    }
                    return m_val;
                }
            }
            return _.emitUndefined();
        }
        if (isIdentStart(_.peek())) {
            const saved_pos = _.pos;
            const ident = _.readIdent();
            _.skipWsAndComments();
            if (std.mem.eql(u8, ident, "require") && _.findLocal("require") == null && _.findModuleBinding("require") == null) {
                if (_.peek() == '(') {
                    if (!_.runs_tests) {
                        if (str_spec := _.tryConsumeSingleStringArg()) {
                            obj = _.addDepAndEmitCall(str_spec, false)?;
                            return _.parsePostfixTail(obj);
                        }
                    }
                    _.pos += 1;
                    let args = _.parseCallArgs()?;
                    defer args.deinit();
                    const spec_v = if (args.items.len > 0) args.items[0] else _.emitUndefined()?;
                    obj = _.emitRequireDynamic(spec_v)?;
                    return _.parsePostfixTail(obj);
                }
                if (_.peek() == '.' && _.peekAt(1) != '.') {
                    const saved_dot = _.pos;
                    _.pos += 1;
                    const sub = _.readIdent();
                    _.skipWsAndComments();
                    if (std.mem.eql(u8, sub, "resolve") && _.peek() == '(') {
                        _.pos += 1;
                        let args = _.parseCallArgs()?;
                        defer args.deinit();
                        const spec_v = if (args.items.len > 0) args.items[0] else _.emitUndefined()?;
                        obj = _.emitResolveDynamic(spec_v)?;
                        return _.parsePostfixTail(obj);
                    }
                    if (std.mem.eql(u8, sub, "cache")) {
                        _.uses_require_cache = true;
                        obj = _.emitBuiltin(wire_records.BUILTIN_MODULE_CACHE)?;
                        return _.parsePostfixTail(obj);
                    }
                    _.pos = saved_dot;
                }
            }
            if (std.mem.eql(u8, ident, "import") && _.peek() == '(') {
                if (!_.runs_tests) {
                    if (str_spec := _.tryConsumeSingleStringArg()) {
                        obj = _.addDepAndEmitImport(str_spec)?;
                        return _.parsePostfixTail(obj);
                    }
                }
                _.pos += 1;
                let args = _.parseCallArgs()?;
                defer args.deinit();
                const spec_v = if (args.items.len > 0) args.items[0] else _.emitUndefined()?;
                const opt_v = if (args.items.len > 1) args.items[1] else wire_records.NONE;
                obj = _.emitImportDynamic(spec_v, opt_v)?;
                return _.parsePostfixTail(obj);
            }
            if (std.mem.eql(u8, ident, "import") && _.peek() == '.' && _.peekAt(1) != '.') {
                const saved_dot = _.pos;
                _.pos += 1;
                const sub = _.readIdent();
                _.skipWsAndComments();
                if (std.mem.eql(u8, sub, "meta")) {
                    if (_.peek() == '.' && _.peekAt(1) != '.') {
                        const saved_meta_dot = _.pos;
                        _.pos += 1;
                        const meta_sub = _.readIdent();
                        _.skipWsAndComments();
                        if (std.mem.eql(u8, meta_sub, "require") && _.peek() == '(') {
                            if (!_.runs_tests) {
                                if (str_spec := _.tryConsumeSingleStringArg()) {
                                    obj = _.addDepAndEmitCall(str_spec, false)?;
                                    return _.parsePostfixTail(obj);
                                }
                            }
                            _.pos += 1;
                            let args = _.parseCallArgs()?;
                            defer args.deinit();
                            const spec_v = if (args.items.len > 0) args.items[0] else _.emitUndefined()?;
                            obj = _.emitRequireDynamic(spec_v)?;
                            return _.parsePostfixTail(obj);
                        }
                        _.pos = saved_meta_dot;
                    }
                    obj = _.emitModuleBuiltin(wire_records.BUILTIN_IMPORT_META)?;
                    return _.parsePostfixTail(obj);
                }
                _.pos = saved_dot;
            }
            if (_.peek() == '(' && _.findLocal(ident) == null && _.findModuleBinding(ident) == null) {
                if (fidx := _.findFunction(ident)) {
                    const fn_id = _.functions.items[fidx].fn_id;
                    const expected_argc = @as(usize, _.functions.items[fidx].param_count);
                    const has_rest = _.functions.items[fidx].has_rest;
                    _.pos += 1;
                    let ca = _.parseCallArgsEx()?;
                    defer ca.~init();
                    if (ca.has_spread || has_rest) {
                        const fn_val = _.emitNewClosure(fn_id)?;
                        if (ca.has_spread) {
                            obj = _.emitCallWithSpread(fn_val, wire_records.NONE, ca.spread_arr)?;
                        } else {
                            obj = _.emitCall(fn_val, wire_records.NONE, ca.args.items, wire_records.NONE)?;
                        }
                        return _.parsePostfixTail(obj);
                    }
                    // Plain functions have FUNCTION_FLAG_HAS_THIS: entry param 0 is `this`.
                    let direct_args = std.array_list.Managed(u32).init(_.allocator);
                    defer direct_args.deinit();
                    direct_args.append(_.emitUndefined()?)?;
                    let ai: usize = 0;
                    while (ai < expected_argc) : (ai += 1) {
                        if (ai < ca.args.items.len) {
                            direct_args.append(ca.args.items[ai])?;
                        } else {
                            direct_args.append(_.emitUndefined()?)?;
                        }
                    }
                    obj = _.emitCallDirect(fn_id, direct_args.items)?;
                    return _.parsePostfixTail(obj);
                }
            }
            _.pos = saved_pos;
        }
        obj = _.parsePrimary()?;
        return _.parsePostfixTail(obj);
    }

    fn getOrGlobal(*_, name: []const u8): u32! {
        if (std.mem.eql(u8, name, "this")) {
            if (_.current_this_val != wire_records.NONE) return _.current_this_val;
            return _.emitUndefined();
        }
        if (std.mem.eql(u8, name, "globalThis")) {
            return _.emitGlobalThis();
        }
        if (std.mem.eql(u8, name, "__filename") && _.entry_path.len > 0) {
            return _.emitString(_.entry_path);
        }
        if (std.mem.eql(u8, name, "__dirname") && _.entry_path.len > 0) {
            return _.emitString(std.fs.path.dirname(_.entry_path) ?? ".");
        }
        if (val := _.emitReadLocal(name)?) {
            return val;
        }
        if (mb_idx := _.findModuleBindingIdx(name)) {
            const mb = _.module_bindings.items[mb_idx];
            const g = _.emitGlobalThis()?;
            const base_v = _.emitPropGet(g, mb.slot_pk)?;
            if (mb.import_prop_pk != wire_records.NONE) {
                const pv = _.emitPropGet(base_v, mb.import_prop_pk)?;
                if (mb.is_default_import) {
                    const undef_v = _.emitUndefined()?;
                    const is_undef = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, pv, undef_v)?;
                    const use_mod_blk = _.createBlock()?;
                    const use_def_blk = _.createBlock()?;
                    const merge_blk = _.createBlock()?;
                    const resolved_def = _.addBlockParam(merge_blk);
                    _.setBranch(_.cur_block, is_undef, use_mod_blk, use_def_blk)?;
                    _.setCurrentBlock(use_mod_blk);
                    const a0: [1]u32 = [ base_v ];
                    _.setJump(use_mod_blk, merge_blk, a0[0..1])?;
                    _.setCurrentBlock(use_def_blk);
                    const a1: [1]u32 = [ pv ];
                    _.setJump(use_def_blk, merge_blk, a1[0..1])?;
                    _.setCurrentBlock(merge_blk);
                    return resolved_def;
                }
                return pv;
            }
            return base_v;
        }
        if (std.mem.eql(u8, name, "require")) {
            return _.emitModuleBuiltin(wire_records.BUILTIN_MODULE_REQUIRE);
        }
        if (fidx := _.findFunction(name)) {
            const slot_pk = _.functions.items[fidx].slot_pk;
            if (slot_pk != wire_records.NONE) {
                const g_fn = _.emitGlobalThis()?;
                return _.emitPropGet(g_fn, slot_pk);
            }
            return _.emitNewClosure(_.functions.items[fidx].fn_id);
        }
        if (_.runs_tests && _.test_globals_slot_pk != wire_records.NONE && isTestRunnerGlobal(name)) {
            const g_tg = _.emitGlobalThis()?;
            const tg_ns = _.emitPropGet(g_tg, _.test_globals_slot_pk)?;
            const tg_pk = _.internPropKey(name)?;
            return _.emitPropGet(tg_ns, tg_pk);
        }
        const g = _.emitGlobalThis()?;
        const pk = _.internPropKey(name)?;
        return _.emitPropGet(g, pk);
    }

    fn parseUnary(*_): u32!anyerror {
        _.skipWsAndComments();
        if (_.peek() == '+' && _.peekAt(1) == '+') {
            _.pos += 2;
            const name = _.readIdent();
            if (name.len > 0) {
                _.skipWsAndComments();
                if (_.peek() == '.' && _.peekAt(1) != '.') {
                    _.pos += 1;
                    const pk_opt = _.readMemberPropKey()?;
                    if (pk := pk_opt) {
                        const obj = _.getOrGlobal(name)?;
                        const old = _.emitPropGet(obj, pk)?;
                        const one = _.emitInteger(1)?;
                        const next = _.emitBinary(wire_records.OPCODE_ADD, 0, old, one)?;
                        * = _.emitPropSet(obj, pk, 0, next)?;
                        return next;
                    }
                }
                const old = _.getOrGlobal(name)?;
                const one = _.emitInteger(1)?;
                const next = _.emitBinary(wire_records.OPCODE_ADD, 0, old, one)?;
                _.assignVar(name, next)?;
                return next;
            }
            return _.emitUndefined();
        }
        if (_.peek() == '-' && _.peekAt(1) == '-') {
            _.pos += 2;
            const name = _.readIdent();
            if (name.len > 0) {
                _.skipWsAndComments();
                if (_.peek() == '.' && _.peekAt(1) != '.') {
                    _.pos += 1;
                    const pk_opt = _.readMemberPropKey()?;
                    if (pk := pk_opt) {
                        const obj = _.getOrGlobal(name)?;
                        const old = _.emitPropGet(obj, pk)?;
                        const one = _.emitInteger(1)?;
                        const next = _.emitBinary(wire_records.OPCODE_SUB, 0, old, one)?;
                        * = _.emitPropSet(obj, pk, 0, next)?;
                        return next;
                    }
                }
                const old = _.getOrGlobal(name)?;
                const one = _.emitInteger(1)?;
                const next = _.emitBinary(wire_records.OPCODE_SUB, 0, old, one)?;
                _.assignVar(name, next)?;
                return next;
            }
            return _.emitUndefined();
        }
        if (_.peek() == '-' && _.peekAt(1) != '-') {
            _.pos += 1;
            const operand = _.parseUnary()?;
            return _.emitUnary(wire_records.OPCODE_NEGATE, 0, operand);
        }
        if (_.peek() == '+' && _.peekAt(1) != '+') {
            _.pos += 1;
            return _.parseUnary();
        }
        if (_.peek() == '!' && _.peekAt(1) != '=') {
            _.pos += 1;
            const operand = _.parseUnary()?;
            return _.emitUnary(wire_records.OPCODE_LOGICAL_NOT, 0, operand);
        }
        if (_.peek() == '~') {
            _.pos += 1;
            const operand = _.parseUnary()?;
            return _.emitUnary(wire_records.OPCODE_BIT_NOT, 0, operand);
        }
        if (_.peekKeyword("typeof")) {
            const kw = _.readIdent();
            * = kw;
            const operand = _.parseUnary()?;
            return _.emitUnary(wire_records.OPCODE_TYPE_OF, 0, operand);
        }
        if (_.peekKeyword("void")) {
            const kw = _.readIdent();
            * = kw;
            * = _.parseUnary()?;
            return _.emitUndefined();
        }
        if (_.peekKeyword("await")) {
            const kw = _.readIdent();
            * = kw;
            const operand = _.parseUnary()?;
            return _.emitAwait(operand);
        }
        if (_.cur_gen_buf != wire_records.NONE && _.peekKeyword("yield")) {
            const kw = _.readIdent();
            * = kw;
            _.skipWsAndComments();
            const is_star = _.matchByte('*');
            _.skipWsAndComments();
            const yv = if (_.atEnd() || _.peek() == ';' || _.peek() == '}' || _.peek() == ')' || _.peek() == ',')
                _.emitUndefined()?
            else
                _.parseAssign()?;
            if (is_star) {
                * = _.emitAppendSpread(_.cur_gen_buf, yv)?;
            } else {
                * = _.emitAppendElement(_.cur_gen_buf, yv)?;
            }
            return yv;
        }
        if (_.peekKeyword("delete")) {
            const kw = _.readIdent();
            * = kw;
            _.skipWsAndComments();
            let obj = _.parsePrimary()?;
            let pending_kind: u8 = 0; // 0=none, 1=prop, 2=elem
            let pending_obj: u32 = 0;
            let pending_key: u32 = 0;
            let last_this: u32 = wire_records.NONE;
            let last_key: u32 = wire_records.NONE;
            while (true) {
                _.skipWsAndComments();
                if (_.peek() == '.' && _.peekAt(1) != '.') {
                    _.pos += 1;
                    const prop = _.readIdent();
                    if (prop.len == 0) break;
                    if (pending_kind == 1) {
                        last_this = pending_obj;
                        last_key = pending_key;
                        obj = _.emitPropGet(pending_obj, pending_key)?;
                    } else if (pending_kind == 2) {
                        last_this = pending_obj;
                        last_key = wire_records.NONE;
                        obj = _.emitElemGet(pending_obj, pending_key)?;
                    }
                    pending_kind = 1;
                    pending_obj = obj;
                    pending_key = _.internPropKey(prop)?;
                    continue;
                }
                if (_.peek() == '[') {
                    _.pos += 1;
                    if (pending_kind == 1) {
                        last_this = pending_obj;
                        last_key = pending_key;
                        obj = _.emitPropGet(pending_obj, pending_key)?;
                    } else if (pending_kind == 2) {
                        last_this = pending_obj;
                        last_key = wire_records.NONE;
                        obj = _.emitElemGet(pending_obj, pending_key)?;
                    }
                    pending_kind = 2;
                    pending_obj = obj;
                    pending_key = _.parseExpr()?;
                    * = _.matchByte(']');
                    continue;
                }
                if (_.peek() == '(') {
                    if (pending_kind == 1) {
                        last_this = pending_obj;
                        last_key = pending_key;
                        obj = _.emitPropGet(pending_obj, pending_key)?;
                        pending_kind = 0;
                    } else if (pending_kind == 2) {
                        last_this = pending_obj;
                        last_key = wire_records.NONE;
                        obj = _.emitElemGet(pending_obj, pending_key)?;
                        pending_kind = 0;
                    }
                    _.pos += 1;
                    let args = _.parseCallArgs()?;
                    defer args.deinit();
                    obj = _.emitCall(obj, last_this, args.items, last_key)?;
                    last_this = wire_records.NONE;
                    last_key = wire_records.NONE;
                    continue;
                }
                break;
            }
            if (pending_kind == 1) {
                return _.emitPropDelete(pending_obj, pending_key, 0);
            }
            if (pending_kind == 2) {
                return _.emitElemDelete(pending_obj, pending_key, 0);
            }
            return _.emitBoolean(true);
        }
        return _.parsePostfix();
    }

    fn parseExp(*_): u32!anyerror {
        let lhs = _.parseUnary()?;
        _.skipWsAndComments();
        if (_.peek() == '*' && _.peekAt(1) == '*' && _.peekAt(2) != '=') {
            _.pos += 2;
            const rhs = _.parseExp()?;
            lhs = _.emitBinary(wire_records.OPCODE_POW, 0, lhs, rhs)?;
        }
        return lhs;
    }

    fn parseMul(*_): u32!anyerror {
        let lhs = _.parseExp()?;
        while (true) {
            _.skipWsAndComments();
            const c = _.peek();
            if (c == '*' && _.peekAt(1) != '*' && _.peekAt(1) != '=') {
                _.pos += 1;
                const rhs = _.parseExp()?;
                lhs = _.emitBinary(wire_records.OPCODE_MUL, 0, lhs, rhs)?;
            } else if (c == '/' && _.peekAt(1) != '/' && _.peekAt(1) != '*' && _.peekAt(1) != '=') {
                _.pos += 1;
                const rhs = _.parseExp()?;
                lhs = _.emitBinary(wire_records.OPCODE_DIV, 0, lhs, rhs)?;
            } else if (c == '%' && _.peekAt(1) != '=') {
                _.pos += 1;
                const rhs = _.parseExp()?;
                lhs = _.emitBinary(wire_records.OPCODE_MOD, 0, lhs, rhs)?;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseAdd(*_): u32!anyerror {
        let lhs = _.parseMul()?;
        while (true) {
            _.skipWsAndComments();
            const c = _.peek();
            if (c == '+' && _.peekAt(1) != '+' && _.peekAt(1) != '=') {
                _.pos += 1;
                const rhs = _.parseMul()?;
                lhs = _.emitBinary(wire_records.OPCODE_ADD, 0, lhs, rhs)?;
            } else if (c == '-' && _.peekAt(1) != '-' && _.peekAt(1) != '=') {
                _.pos += 1;
                const rhs = _.parseMul()?;
                lhs = _.emitBinary(wire_records.OPCODE_SUB, 0, lhs, rhs)?;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseShift(*_): u32!anyerror {
        let lhs = _.parseAdd()?;
        while (true) {
            _.skipWsAndComments();
            if (_.peek() == '>' && _.peekAt(1) == '>' && _.peekAt(2) == '>' && _.peekAt(3) != '=') {
                _.pos += 3;
                const rhs = _.parseAdd()?;
                lhs = _.emitBinary(wire_records.OPCODE_UR_SHIFT, 0, lhs, rhs)?;
            } else if (_.peek() == '>' && _.peekAt(1) == '>' && _.peekAt(2) != '>' && _.peekAt(2) != '=') {
                _.pos += 2;
                const rhs = _.parseAdd()?;
                lhs = _.emitBinary(wire_records.OPCODE_R_SHIFT, 0, lhs, rhs)?;
            } else if (_.peek() == '<' && _.peekAt(1) == '<' && _.peekAt(2) != '=') {
                _.pos += 2;
                const rhs = _.parseAdd()?;
                lhs = _.emitBinary(wire_records.OPCODE_L_SHIFT, 0, lhs, rhs)?;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseRel(*_): u32!anyerror {
        let lhs: u32 = wire_records.NONE;
        _.skipWsAndComments();
        if (_.peek() == '#' && isIdentStart(_.peekAt(1))) {
            const saved_priv = _.pos;
            _.pos += 1;
            const priv_name = _.readIdent();
            _.skipWsAndComments();
            if (_.peekKeyword("in")) {
                * = _.readIdent();
                const rhs = _.parseShift()?;
                const resolved = _.resolvePrivateMember(priv_name)?;
                if (resolved.is_proto_member) {
                    const pk = _.internPropKeyFromSid(resolved.sid)?;
                    lhs = _.emitPropHas(rhs, pk)?;
                } else {
                    const key_val = _.emitStringId(resolved.sid)?;
                    const g = _.emitGlobalThis()?;
                    const obj_ctor = _.emitPropGet(g, _.internPropKey("Object")?)?;
                    const ho_pk = _.internPropKey("hasOwn")?;
                    const ho_fn = _.emitPropGet(obj_ctor, ho_pk)?;
                    const ho_args: [2]u32 = [ rhs, key_val ];
                    lhs = _.emitCall(ho_fn, obj_ctor, ho_args[0..2], ho_pk)?;
                }
            } else {
                _.pos = saved_priv;
                lhs = _.parseShift()?;
            }
        } else {
            lhs = _.parseShift()?;
        }
        while (true) {
            const before_ws = _.pos;
            _.skipWsAndComments();
            const saw_newline = std.mem.indexOfScalar(u8, _.source[before_ws.._.pos], '\n') != null;
            if (_.matchStr("<=")) {
                const rhs = _.parseShift()?;
                lhs = _.emitBinary(wire_records.OPCODE_LESS_EQ, 0, lhs, rhs)?;
            } else if (_.matchStr(">=")) {
                const rhs = _.parseShift()?;
                lhs = _.emitBinary(wire_records.OPCODE_GREATER_EQ, 0, lhs, rhs)?;
            } else if (_.peek() == '<' && _.peekAt(1) != '<') {
                _.pos += 1;
                const rhs = _.parseShift()?;
                lhs = _.emitBinary(wire_records.OPCODE_LESS, 0, lhs, rhs)?;
            } else if (_.peek() == '>' && _.peekAt(1) != '>') {
                _.pos += 1;
                const rhs = _.parseShift()?;
                lhs = _.emitBinary(wire_records.OPCODE_GREATER, 0, lhs, rhs)?;
            } else if (_.peekKeyword("instanceof")) {
                const kw = _.readIdent();
                * = kw;
                const rhs = _.parseShift()?;
                lhs = _.emitBinary(wire_records.OPCODE_INSTANCE_OF, 0, lhs, rhs)?;
            } else if (_.peekKeyword("in")) {
                const kw = _.readIdent();
                * = kw;
                const rhs = _.parseShift()?;
                lhs = _.emitBinary(wire_records.OPCODE_ELEM_HAS, 0, rhs, lhs)?;
            } else if (!saw_newline && (_.peekKeyword("as") || _.peekKeyword("satisfies"))) {
                * = _.readIdent();
                _.skipTsTypeExpr();
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseEq(*_): u32!anyerror {
        let lhs = _.parseRel()?;
        while (true) {
            _.skipWsAndComments();
            if (_.matchStr("===")) {
                const rhs = _.parseRel()?;
                lhs = _.emitBinary(wire_records.OPCODE_STRICT_EQ, wire_records.NONE, lhs, rhs)?;
            } else if (_.matchStr("!==")) {
                const rhs = _.parseRel()?;
                const eq = _.emitBinary(wire_records.OPCODE_STRICT_EQ, wire_records.NONE, lhs, rhs)?;
                lhs = _.emitUnary(wire_records.OPCODE_LOGICAL_NOT, wire_records.NONE, eq)?;
            } else if (_.matchStr("==")) {
                const rhs = _.parseRel()?;
                lhs = _.emitBinary(wire_records.OPCODE_EQ, 0, lhs, rhs)?;
            } else if (_.matchStr("!=")) {
                const rhs = _.parseRel()?;
                const eq = _.emitBinary(wire_records.OPCODE_EQ, 0, lhs, rhs)?;
                lhs = _.emitUnary(wire_records.OPCODE_LOGICAL_NOT, wire_records.NONE, eq)?;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseBitAnd(*_): u32!anyerror {
        let lhs = _.parseEq()?;
        while (true) {
            _.skipWsAndComments();
            if (_.peek() == '&' && _.peekAt(1) != '&' && _.peekAt(1) != '=') {
                _.pos += 1;
                const rhs = _.parseEq()?;
                lhs = _.emitBinary(wire_records.OPCODE_BIT_AND, 0, lhs, rhs)?;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseBitXor(*_): u32!anyerror {
        let lhs = _.parseBitAnd()?;
        while (true) {
            _.skipWsAndComments();
            if (_.peek() == '^' && _.peekAt(1) != '=') {
                _.pos += 1;
                const rhs = _.parseBitAnd()?;
                lhs = _.emitBinary(wire_records.OPCODE_BIT_XOR, 0, lhs, rhs)?;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseBitOr(*_): u32!anyerror {
        let lhs = _.parseBitXor()?;
        while (true) {
            _.skipWsAndComments();
            if (_.peek() == '|' && _.peekAt(1) != '|' && _.peekAt(1) != '=') {
                _.pos += 1;
                const rhs = _.parseBitXor()?;
                lhs = _.emitBinary(wire_records.OPCODE_BIT_OR, 0, lhs, rhs)?;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseAnd(*_): u32!anyerror {
        let lhs = _.parseBitOr()?;
        while (true) {
            _.skipWsAndComments();
            if (_.peek() == '&' && _.peekAt(1) == '&') {
                _.pos += 2;
                const snap_len = _.locals.items.len;
                let before_vals = _.snapshotLocalVals(snap_len)?;
                defer before_vals.deinit();
                const entry_id = _.cur_block;
                const rhs_id = _.createBlock()?;
                _.setBranch(entry_id, lhs, rhs_id, wire_records.NONE)?;
                _.setCurrentBlock(rhs_id);
                const rhs = _.parseBitOr()?;
                const rhs_exit = _.cur_block;
                let rhs_vals = _.snapshotLocalVals(snap_len)?;
                defer rhs_vals.deinit();
                const merge_id = _.createBlock()?;
                const res = _.addBlockParam(merge_id);
                let lhs_args = std.array_list.Managed(u32).init(_.allocator);
                defer lhs_args.deinit();
                lhs_args.append(lhs)?;
                let rhs_args = std.array_list.Managed(u32).init(_.allocator);
                defer rhs_args.deinit();
                rhs_args.append(rhs)?;
                let merged_vals = std.array_list.Managed(u32).init(_.allocator);
                defer merged_vals.deinit();
                let mi: usize = 0;
                while (mi < snap_len) : (mi += 1) {
                    if (rhs_vals.items[mi] != before_vals.items[mi]) {
                        lhs_args.append(before_vals.items[mi])?;
                        rhs_args.append(rhs_vals.items[mi])?;
                        merged_vals.append(_.addBlockParam(merge_id))?;
                    } else {
                        merged_vals.append(before_vals.items[mi])?;
                    }
                }
                _.setTarget1(entry_id, merge_id, lhs_args.items)?;
                _.setJump(rhs_exit, merge_id, rhs_args.items)?;
                _.restoreLocalVals(merged_vals.items);
                _.setCurrentBlock(merge_id);
                lhs = res;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseOr(*_): u32!anyerror {
        let lhs = _.parseAnd()?;
        while (true) {
            _.skipWsAndComments();
            if (_.peek() == '|' && _.peekAt(1) == '|') {
                _.pos += 2;
                const snap_len = _.locals.items.len;
                let before_vals = _.snapshotLocalVals(snap_len)?;
                defer before_vals.deinit();
                const entry_id = _.cur_block;
                const rhs_id = _.createBlock()?;
                _.setBranch(entry_id, lhs, wire_records.NONE, rhs_id)?;
                _.setCurrentBlock(rhs_id);
                const rhs = _.parseAnd()?;
                const rhs_exit = _.cur_block;
                let rhs_vals = _.snapshotLocalVals(snap_len)?;
                defer rhs_vals.deinit();
                const merge_id = _.createBlock()?;
                const res = _.addBlockParam(merge_id);
                let lhs_args = std.array_list.Managed(u32).init(_.allocator);
                defer lhs_args.deinit();
                lhs_args.append(lhs)?;
                let rhs_args = std.array_list.Managed(u32).init(_.allocator);
                defer rhs_args.deinit();
                rhs_args.append(rhs)?;
                let merged_vals = std.array_list.Managed(u32).init(_.allocator);
                defer merged_vals.deinit();
                let mi: usize = 0;
                while (mi < snap_len) : (mi += 1) {
                    if (rhs_vals.items[mi] != before_vals.items[mi]) {
                        lhs_args.append(before_vals.items[mi])?;
                        rhs_args.append(rhs_vals.items[mi])?;
                        merged_vals.append(_.addBlockParam(merge_id))?;
                    } else {
                        merged_vals.append(before_vals.items[mi])?;
                    }
                }
                _.setTarget0(entry_id, merge_id, lhs_args.items)?;
                _.setJump(rhs_exit, merge_id, rhs_args.items)?;
                _.restoreLocalVals(merged_vals.items);
                _.setCurrentBlock(merge_id);
                lhs = res;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseNullish(*_): u32!anyerror {
        let lhs = _.parseOr()?;
        while (true) {
            _.skipWsAndComments();
            if (_.peek() == '?' && _.peekAt(1) == '?') {
                _.pos += 2;
                const null_val = _.emitNull()?;
                const is_null = _.emitBinary(wire_records.OPCODE_EQ, 0, lhs, null_val)?;
                const snap_len = _.locals.items.len;
                let before_vals = _.snapshotLocalVals(snap_len)?;
                defer before_vals.deinit();
                const entry_id = _.cur_block;
                const rhs_id = _.createBlock()?;
                _.setBranch(entry_id, is_null, rhs_id, wire_records.NONE)?;
                _.setCurrentBlock(rhs_id);
                const rhs = _.parseOr()?;
                const rhs_exit = _.cur_block;
                let rhs_vals = _.snapshotLocalVals(snap_len)?;
                defer rhs_vals.deinit();
                const merge_id = _.createBlock()?;
                const res = _.addBlockParam(merge_id);
                let lhs_args = std.array_list.Managed(u32).init(_.allocator);
                defer lhs_args.deinit();
                lhs_args.append(lhs)?;
                let rhs_args = std.array_list.Managed(u32).init(_.allocator);
                defer rhs_args.deinit();
                rhs_args.append(rhs)?;
                let merged_vals = std.array_list.Managed(u32).init(_.allocator);
                defer merged_vals.deinit();
                let mi: usize = 0;
                while (mi < snap_len) : (mi += 1) {
                    if (rhs_vals.items[mi] != before_vals.items[mi]) {
                        lhs_args.append(before_vals.items[mi])?;
                        rhs_args.append(rhs_vals.items[mi])?;
                        merged_vals.append(_.addBlockParam(merge_id))?;
                    } else {
                        merged_vals.append(before_vals.items[mi])?;
                    }
                }
                _.setTarget1(entry_id, merge_id, lhs_args.items)?;
                _.setJump(rhs_exit, merge_id, rhs_args.items)?;
                _.restoreLocalVals(merged_vals.items);
                _.setCurrentBlock(merge_id);
                lhs = res;
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseConditional(*_): u32!anyerror {
        let cond = _.parseNullish()?;
        _.skipWsAndComments();
        if (_.peek() == '?' && _.peekAt(1) != '?' && _.peekAt(1) != '.') {
            _.pos += 1;
            const snap_len = _.locals.items.len;
            let before_vals = _.snapshotLocalVals(snap_len)?;
            defer before_vals.deinit();
            const entry_id = _.cur_block;
            const then_id = _.createBlock()?;
            _.setBranch(entry_id, cond, then_id, wire_records.NONE)?;
            _.setCurrentBlock(then_id);
            const then_val = _.parseAssign()?;
            const then_exit = _.cur_block;
            let then_vals = _.snapshotLocalVals(snap_len)?;
            defer then_vals.deinit();
            * = _.matchByte(':');
            const else_id = _.createBlock()?;
            _.setTarget1(entry_id, else_id, empty_u32_buf[0..0])?;
            _.restoreLocalVals(before_vals.items);
            _.setCurrentBlock(else_id);
            const else_val = _.parseAssign()?;
            const else_exit = _.cur_block;
            let else_vals = _.snapshotLocalVals(snap_len)?;
            defer else_vals.deinit();
            const merge_id = _.createBlock()?;
            const res = _.addBlockParam(merge_id);
            let then_args = std.array_list.Managed(u32).init(_.allocator);
            defer then_args.deinit();
            then_args.append(then_val)?;
            let else_args = std.array_list.Managed(u32).init(_.allocator);
            defer else_args.deinit();
            else_args.append(else_val)?;
            let merged_vals = std.array_list.Managed(u32).init(_.allocator);
            defer merged_vals.deinit();
            let mi: usize = 0;
            while (mi < snap_len) : (mi += 1) {
                if (then_vals.items[mi] != else_vals.items[mi]) {
                    then_args.append(then_vals.items[mi])?;
                    else_args.append(else_vals.items[mi])?;
                    merged_vals.append(_.addBlockParam(merge_id))?;
                } else {
                    merged_vals.append(then_vals.items[mi])?;
                }
            }
            _.setJump(then_exit, merge_id, then_args.items)?;
            _.setJump(else_exit, merge_id, else_args.items)?;
            _.restoreLocalVals(merged_vals.items);
            _.setCurrentBlock(merge_id);
            return res;
        }
        return cond;
    }

    fn parseAssign(*_): u32!anyerror {
        _.skipWsAndComments();
        const saved = _.pos;
        if (_.peek() == '[' || _.peek() == '{') {
            const is_arr = _.peek() == '[';
            const open_ch: u8 = if (is_arr) '[' else '{';
            const close_ch: u8 = if (is_arr) ']' else '}';
            // Lookahead: balanced brackets followed by plain '=' (not '==' or '=>').
            let la_pos = _.pos + 1;
            let depth: usize = 1;
            while (la_pos < _.source.len && depth > 0) : (la_pos += 1) {
                const c = _.source[la_pos];
                if (c == open_ch) { depth += 1; }
                else if (c == close_ch) { depth -= 1; }
                else if (c == '"' || c == '\'') {
                    const q = c;
                    la_pos += 1;
                    while (la_pos < _.source.len) : (la_pos += 1) {
                        if (_.source[la_pos] == '\\' && la_pos + 1 < _.source.len) { la_pos += 1; continue; }
                        if (_.source[la_pos] == q) break;
                    }
                }
            }
            if (depth == 0) {
                _.pos = la_pos;
                _.skipWsAndComments();
                if (_.peek() == '=' && _.peekAt(1) != '=' && _.peekAt(1) != '>') {
                    _.pos = saved + 1;
                    let dt_is_var = std.array_list.Managed(bool).init(_.allocator);
                    defer dt_is_var.deinit();
                    let dt_var = std.array_list.Managed([]const u8).init(_.allocator);
                    defer dt_var.deinit();
                    let dt_obj = std.array_list.Managed(u32).init(_.allocator);
                    defer dt_obj.deinit();
                    let dt_key = std.array_list.Managed(u32).init(_.allocator);
                    defer dt_key.deinit();
                    let dt_is_elem = std.array_list.Managed(bool).init(_.allocator);
                    defer dt_is_elem.deinit();
                    let dt_src_pk = std.array_list.Managed(u32).init(_.allocator);
                    defer dt_src_pk.deinit();
                    let dt_src_idx = std.array_list.Managed(i32).init(_.allocator);
                    defer dt_src_idx.deinit();
                    let ok = true;
                    let arr_i: i32 = 0;
                    while (!_.atEnd()) {
                        _.skipWsAndComments();
                        if (_.peek() == close_ch) { _.pos += 1; break; }
                        if (is_arr && _.peek() == ',') {
                            _.pos += 1;
                            arr_i += 1;
                            continue;
                        }
                        let src_pk: u32 = wire_records.NONE;
                        if (!is_arr) {
                            const key_name = if (_.peek() == '"' || _.peek() == '\'')
                                _.readStringKey(_.peek())?
                            else if (isIdentStart(_.peek()))
                                _.readIdent()
                            else "";
                            if (key_name.len == 0) { ok = false; break; }
                            src_pk = _.internPropKey(key_name)?;
                            _.skipWsAndComments();
                            if (_.matchByte(':')) {
                                _.skipWsAndComments();
                            } else {
                                // Shorthand { x } = rhs
                                dt_is_var.append(true)?;
                                dt_var.append(key_name)?;
                                dt_obj.append(0)?;
                                dt_key.append(0)?;
                                dt_is_elem.append(false)?;
                                dt_src_pk.append(src_pk)?;
                                dt_src_idx.append(-1)?;
                                _.skipWsAndComments();
                                * = _.matchByte(',');
                                continue;
                            }
                        }
                        if (!isIdentStart(_.peek())) { ok = false; break; }
                        const tname = _.readIdent();
                        if (tname.len == 0) { ok = false; break; }
                        _.skipWsAndComments();
                        if (_.peek() == '.' || _.peek() == '[') {
                            let cur_obj = _.getOrGlobal(tname)?;
                            let first_seg = true;
                            let last_is_elem = false;
                            let last_key: u32 = 0;
                            while (_.peek() == '.' || _.peek() == '[') {
                                const seg_is_elem = _.peek() == '[';
                                _.pos += 1;
                                let seg_key: u32 = 0;
                                let seg_is_req_cache = false;
                                if (seg_is_elem) {
                                    seg_key = _.parseExpr()?;
                                    _.skipWsAndComments();
                                    if (!_.matchByte(']')) { ok = false; break; }
                                } else {
                                    _.skipWsAndComments();
                                    const is_seg_priv = _.peek() == '#' && isIdentStart(_.peekAt(1));
                                    if (is_seg_priv) _.pos += 1;
                                    const sp = _.readIdent();
                                    if (sp.len == 0) { ok = false; break; }
                                    if (!is_seg_priv && first_seg && std.mem.eql(u8, tname, "require") && std.mem.eql(u8, sp, "cache")) {
                                        seg_is_req_cache = true;
                                    } else {
                                        seg_key = _.internRawOrPrivatePropKey(sp, is_seg_priv)?;
                                    }
                                }
                                first_seg = false;
                                _.skipWsAndComments();
                                if (_.peek() == '.' || _.peek() == '[') {
                                    if (seg_is_req_cache) {
                                        _.uses_require_cache = true;
                                        cur_obj = _.emitBuiltin(wire_records.BUILTIN_MODULE_CACHE)?;
                                    } else if (seg_is_elem) {
                                        cur_obj = _.emitElemGet(cur_obj, seg_key)?;
                                    } else {
                                        cur_obj = _.emitPropGet(cur_obj, seg_key)?;
                                    }
                                } else {
                                    last_is_elem = seg_is_elem;
                                    last_key = seg_key;
                                    break;
                                }
                            }
                            if (!ok) break;
                            dt_is_var.append(false)?;
                            dt_var.append("")?;
                            dt_obj.append(cur_obj)?;
                            dt_key.append(last_key)?;
                            dt_is_elem.append(last_is_elem)?;
                        } else {
                            dt_is_var.append(true)?;
                            dt_var.append(tname)?;
                            dt_obj.append(0)?;
                            dt_key.append(0)?;
                            dt_is_elem.append(false)?;
                        }
                        dt_src_pk.append(src_pk)?;
                        dt_src_idx.append(arr_i)?;
                        arr_i += 1;
                        _.skipWsAndComments();
                        if (_.peek() == ',') { _.pos += 1; }
                        else if (_.peek() != close_ch) { ok = false; break; }
                    }
                    if (ok) {
                        _.skipWsAndComments();
                        if (_.peek() == '=' && _.peekAt(1) != '=' && _.peekAt(1) != '>') {
                            _.pos += 1;
                            const rhs = _.parseAssign()?;
                            let ti: usize = 0;
                            while (ti < dt_is_var.items.len) : (ti += 1) {
                                const val = if (is_arr)
                                    _.emitElemGet(rhs, _.emitInteger(@as(i64, dt_src_idx.items[ti]))?)?
                                else
                                    _.emitPropGet(rhs, dt_src_pk.items[ti])?;
                                if (dt_is_var.items[ti]) {
                                    _.assignVar(dt_var.items[ti], val)?;
                                } else if (dt_is_elem.items[ti]) {
                                    * = _.emitElemSet(dt_obj.items[ti], dt_key.items[ti], 0, val)?;
                                } else {
                                    * = _.emitPropSet(dt_obj.items[ti], dt_key.items[ti], 0, val)?;
                                }
                            }
                            return rhs;
                        }
                    }
                }
            }
            _.pos = saved;
        }
        if (isIdentStart(_.peek())) {
            const name = _.readIdent();
            const is_kw = std.mem.eql(u8, name, "true") || std.mem.eql(u8, name, "false") || std.mem.eql(u8, name, "null") || std.mem.eql(u8, name, "undefined") || std.mem.eql(u8, name, "function") || std.mem.eql(u8, name, "class");
            if (!is_kw && name.len > 0) {
                _.skipWsAndComments();
                if (std.mem.eql(u8, name, "globalThis") && _.peek() != '.' && _.peek() != '[') {
                    _.pos = saved;
                    return _.parseConditional();
                }
                if (_.peek() == '+' && _.peekAt(1) == '+') {
                    _.pos += 2;
                    const old = _.getOrGlobal(name)?;
                    const one = _.emitInteger(1)?;
                    const next = _.emitBinary(wire_records.OPCODE_ADD, 0, old, one)?;
                    _.assignVar(name, next)?;
                    return old;
                }
                if (_.peek() == '-' && _.peekAt(1) == '-') {
                    _.pos += 2;
                    const old = _.getOrGlobal(name)?;
                    const one = _.emitInteger(1)?;
                    const next = _.emitBinary(wire_records.OPCODE_SUB, 0, old, one)?;
                    _.assignVar(name, next)?;
                    return old;
                }
                if (_.peek() == '+' && _.peekAt(1) == '=') {
                    _.pos += 2;
                    const rhs = _.parseAssign()?;
                    const old = _.getOrGlobal(name)?;
                    const next = _.emitBinary(wire_records.OPCODE_ADD, 0, old, rhs)?;
                    _.assignVar(name, next)?;
                    return next;
                }
                if (_.peek() == '-' && _.peekAt(1) == '=') {
                    _.pos += 2;
                    const rhs = _.parseAssign()?;
                    const old = _.getOrGlobal(name)?;
                    const next = _.emitBinary(wire_records.OPCODE_SUB, 0, old, rhs)?;
                    _.assignVar(name, next)?;
                    return next;
                }
                if (_.peek() == '*' && _.peekAt(1) == '*' && _.peekAt(2) == '=') {
                    _.pos += 3;
                    const rhs = _.parseAssign()?;
                    const old = _.getOrGlobal(name)?;
                    const next = _.emitBinary(wire_records.OPCODE_POW, 0, old, rhs)?;
                    _.assignVar(name, next)?;
                    return next;
                }
                if (_.peek() == '*' && _.peekAt(1) == '=') {
                    _.pos += 2;
                    const rhs = _.parseAssign()?;
                    const old = _.getOrGlobal(name)?;
                    const next = _.emitBinary(wire_records.OPCODE_MUL, 0, old, rhs)?;
                    _.assignVar(name, next)?;
                    return next;
                }
                if (_.peek() == '/' && _.peekAt(1) == '=') {
                    _.pos += 2;
                    const rhs = _.parseAssign()?;
                    const old = _.getOrGlobal(name)?;
                    const next = _.emitBinary(wire_records.OPCODE_DIV, 0, old, rhs)?;
                    _.assignVar(name, next)?;
                    return next;
                }
                if (_.peek() == '%' && _.peekAt(1) == '=') {
                    _.pos += 2;
                    const rhs = _.parseAssign()?;
                    const old = _.getOrGlobal(name)?;
                    const next = _.emitBinary(wire_records.OPCODE_MOD, 0, old, rhs)?;
                    _.assignVar(name, next)?;
                    return next;
                }
                if (_.peek() == '>' && _.peekAt(1) == '>' && _.peekAt(2) == '>' && _.peekAt(3) == '=') {
                    _.pos += 4;
                    const rhs = _.parseAssign()?;
                    const old = _.getOrGlobal(name)?;
                    const next = _.emitBinary(wire_records.OPCODE_UR_SHIFT, 0, old, rhs)?;
                    _.assignVar(name, next)?;
                    return next;
                }
                if (_.peek() == '>' && _.peekAt(1) == '>' && _.peekAt(2) == '=') {
                    _.pos += 3;
                    const rhs = _.parseAssign()?;
                    const old = _.getOrGlobal(name)?;
                    const next = _.emitBinary(wire_records.OPCODE_R_SHIFT, 0, old, rhs)?;
                    _.assignVar(name, next)?;
                    return next;
                }
                if (_.peek() == '<' && _.peekAt(1) == '<' && _.peekAt(2) == '=') {
                    _.pos += 3;
                    const rhs = _.parseAssign()?;
                    const old = _.getOrGlobal(name)?;
                    const next = _.emitBinary(wire_records.OPCODE_L_SHIFT, 0, old, rhs)?;
                    _.assignVar(name, next)?;
                    return next;
                }
                if (_.peek() == '?' && _.peekAt(1) == '?' && _.peekAt(2) == '=') {
                    _.pos += 3;
                    const old = _.getOrGlobal(name)?;
                    const null_val = _.emitNull()?;
                    const is_null = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, old, null_val)?;
                    const check_undef_id = _.createBlock()?;
                    const rhs_id = _.createBlock()?;
                    const merge_id = _.createBlock()?;
                    const res = _.addBlockParam(merge_id);
                    const old_arg: [1]u32 = [ old ];
                    _.setBranch(_.cur_block, is_null, rhs_id, check_undef_id)?;
                    _.setCurrentBlock(check_undef_id);
                    const undef_val = _.emitUndefined()?;
                    const is_undef = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, old, undef_val)?;
                    _.setBranch(_.cur_block, is_undef, rhs_id, merge_id)?;
                    _.setTarget1(_.cur_block, merge_id, old_arg[0..1])?;
                    _.setCurrentBlock(rhs_id);
                    const rhs = _.parseAssign()?;
                    const is_mod = _.findLocal(name) == null && _.findModuleBinding(name) != null;
                    if (is_mod) {
                        _.assignVar(name, rhs)?;
                    }
                    const rhs_arg: [1]u32 = [ rhs ];
                    _.setJump(_.cur_block, merge_id, rhs_arg[0..1])?;
                    _.setCurrentBlock(merge_id);
                    if (!is_mod) {
                        _.assignVar(name, res)?;
                    }
                    return res;
                }
                if (_.peek() == '|' && _.peekAt(1) == '|' && _.peekAt(2) == '=') {
                    _.pos += 3;
                    const old = _.getOrGlobal(name)?;
                    const entry_id = _.cur_block;
                    const rhs_id = _.createBlock()?;
                    _.setBranch(entry_id, old, wire_records.NONE, rhs_id)?;
                    _.setCurrentBlock(rhs_id);
                    const rhs = _.parseAssign()?;
                    const is_mod = _.findLocal(name) == null && _.findModuleBinding(name) != null;
                    if (is_mod) {
                        _.assignVar(name, rhs)?;
                    }
                    const rhs_exit = _.cur_block;
                    const merge_id = _.createBlock()?;
                    const res = _.addBlockParam(merge_id);
                    const old_arg: [1]u32 = [ old ];
                    const rhs_arg: [1]u32 = [ rhs ];
                    _.setTarget0(entry_id, merge_id, old_arg[0..1])?;
                    _.setJump(rhs_exit, merge_id, rhs_arg[0..1])?;
                    _.setCurrentBlock(merge_id);
                    if (!is_mod) {
                        _.assignVar(name, res)?;
                    }
                    return res;
                }
                if (_.peek() == '&' && _.peekAt(1) == '&' && _.peekAt(2) == '=') {
                    _.pos += 3;
                    const old = _.getOrGlobal(name)?;
                    const entry_id = _.cur_block;
                    const rhs_id = _.createBlock()?;
                    _.setBranch(entry_id, old, rhs_id, wire_records.NONE)?;
                    _.setCurrentBlock(rhs_id);
                    const rhs = _.parseAssign()?;
                    const is_mod = _.findLocal(name) == null && _.findModuleBinding(name) != null;
                    if (is_mod) {
                        _.assignVar(name, rhs)?;
                    }
                    const rhs_exit = _.cur_block;
                    const merge_id = _.createBlock()?;
                    const res = _.addBlockParam(merge_id);
                    const old_arg: [1]u32 = [ old ];
                    const rhs_arg: [1]u32 = [ rhs ];
                    _.setTarget1(entry_id, merge_id, old_arg[0..1])?;
                    _.setJump(rhs_exit, merge_id, rhs_arg[0..1])?;
                    _.setCurrentBlock(merge_id);
                    if (!is_mod) {
                        _.assignVar(name, res)?;
                    }
                    return res;
                }
                if (_.peek() == '&' && _.peekAt(1) == '=') {
                    _.pos += 2;
                    const rhs = _.parseAssign()?;
                    const old = _.getOrGlobal(name)?;
                    const next = _.emitBinary(wire_records.OPCODE_BIT_AND, 0, old, rhs)?;
                    _.assignVar(name, next)?;
                    return next;
                }
                if (_.peek() == '|' && _.peekAt(1) == '=') {
                    _.pos += 2;
                    const rhs = _.parseAssign()?;
                    const old = _.getOrGlobal(name)?;
                    const next = _.emitBinary(wire_records.OPCODE_BIT_OR, 0, old, rhs)?;
                    _.assignVar(name, next)?;
                    return next;
                }
                if (_.peek() == '^' && _.peekAt(1) == '=') {
                    _.pos += 2;
                    const rhs = _.parseAssign()?;
                    const old = _.getOrGlobal(name)?;
                    const next = _.emitBinary(wire_records.OPCODE_BIT_XOR, 0, old, rhs)?;
                    _.assignVar(name, next)?;
                    return next;
                }
                if ((_.peek() == '.' && _.peekAt(1) != '.') || _.peek() == '[') {
                    // Check if a chained member access (a.b.c or a[i].b or a[i][j]) is followed by an assignment operator.
                    let scan = _.pos;
                    let seg_count: usize = 0;
                    while (scan < _.source.len) {
                        while (scan < _.source.len && (_.source[scan] == ' ' || _.source[scan] == '\t' || _.source[scan] == '\r' || _.source[scan] == '\n')) : (scan += 1) {}
                        if (scan < _.source.len && _.source[scan] == '!' && (scan + 1 >= _.source.len || _.source[scan + 1] != '=')) {
                            scan += 1;
                            continue;
                        }
                        if (scan < _.source.len && _.source[scan] == '.' && (scan + 1 >= _.source.len || _.source[scan + 1] != '.')) {
                            scan += 1;
                            while (scan < _.source.len && (_.source[scan] == ' ' || _.source[scan] == '\t' || _.source[scan] == '\r' || _.source[scan] == '\n')) : (scan += 1) {}
                            if (scan < _.source.len && _.source[scan] == '#') scan += 1;
                            if (scan >= _.source.len || !isIdentStart(_.source[scan])) break;
                            while (scan < _.source.len && isIdentContinue(_.source[scan])) : (scan += 1) {}
                            seg_count += 1;
                            continue;
                        }
                        if (scan < _.source.len && _.source[scan] == '[') {
                            scan += 1;
                            let depth: usize = 1;
                            while (scan < _.source.len && depth > 0) : (scan += 1) {
                                const sc = _.source[scan];
                                if (sc == '[') depth += 1 else if (sc == ']') depth -= 1;
                            }
                            if (depth != 0) break;
                            seg_count += 1;
                            continue;
                        }
                        break;
                    }
                    while (scan < _.source.len && (_.source[scan] == ' ' || _.source[scan] == '\t' || _.source[scan] == '\r' || _.source[scan] == '\n')) : (scan += 1) {}
                    const c0: u8 = if (scan < _.source.len) _.source[scan] else 0;
                    const c1: u8 = if (scan + 1 < _.source.len) _.source[scan + 1] else 0;
                    const c2: u8 = if (scan + 2 < _.source.len) _.source[scan + 2] else 0;
                    const c3: u8 = if (scan + 3 < _.source.len) _.source[scan + 3] else 0;
                    const is_chain_assign = seg_count > 1 && (
                        (c0 == '=' && c1 != '=' && c1 != '>') ||
                        ((c0 == '+' || c0 == '-' || c0 == '*' || c0 == '/' || c0 == '%' || c0 == '&' || c0 == '|' || c0 == '^') && c1 == '=') ||
                        ((c0 == '*' && c1 == '*' && c2 == '=') || (c0 == '<' && c1 == '<' && c2 == '=') || (c0 == '>' && c1 == '>' && c2 == '=') || (c0 == '>' && c1 == '>' && c2 == '>' && c3 == '=')) ||
                        ((c0 == '?' && c1 == '?' && c2 == '=') || (c0 == '|' && c1 == '|' && c2 == '=') || (c0 == '&' && c1 == '&' && c2 == '=')) ||
                        (c0 == '+' && c1 == '+') || (c0 == '-' && c1 == '-')
                    );
                    if (is_chain_assign) {
                        let cur_obj = _.getOrGlobal(name)?;
                        let si: usize = 0;
                        while (si + 1 < seg_count) : (si += 1) {
                            _.skipWsAndComments();
                            while (_.peek() == '!' && _.peekAt(1) != '=') {
                                _.pos += 1;
                                _.skipWsAndComments();
                            }
                            if (_.peek() == '.') {
                                _.pos += 1;
                                _.skipWsAndComments();
                                const is_sp_priv = _.peek() == '#' && isIdentStart(_.peekAt(1));
                                if (is_sp_priv) _.pos += 1;
                                const sp = _.readIdent();
                                if (!is_sp_priv && si == 0 && std.mem.eql(u8, name, "require") && std.mem.eql(u8, sp, "cache")) {
                                    _.uses_require_cache = true;
                                    cur_obj = _.emitBuiltin(wire_records.BUILTIN_MODULE_CACHE)?;
                                } else {
                                    const spk = _.internRawOrPrivatePropKey(sp, is_sp_priv)?;
                                    cur_obj = _.emitPropGet(cur_obj, spk)?;
                                }
                            } else if (_.peek() == '[') {
                                _.pos += 1;
                                const sidx = _.parseExpr()?;
                                _.skipWsAndComments();
                                * = _.matchByte(']');
                                cur_obj = _.emitElemGet(cur_obj, sidx)?;
                            }
                        }
                        _.skipWsAndComments();
                        while (_.peek() == '!' && _.peekAt(1) != '=') {
                            _.pos += 1;
                            _.skipWsAndComments();
                        }
                        let last_is_elem = false;
                        let last_key: u32 = 0;
                        if (_.peek() == '.') {
                            _.pos += 1;
                            const lpk_opt = _.readMemberPropKey()?;
                            if (lpk := lpk_opt) {
                                last_key = lpk;
                            }
                        } else if (_.peek() == '[') {
                            _.pos += 1;
                            last_key = _.parseExpr()?;
                            _.skipWsAndComments();
                            * = _.matchByte(']');
                            last_is_elem = true;
                        }
                        _.skipWsAndComments();
                        if (_.peek() == '=' && _.peekAt(1) != '=') {
                            _.pos += 1;
                            const rhs = _.parseAssign()?;
                            if (last_is_elem) { * = _.emitElemSet(cur_obj, last_key, 0, rhs)?; } else { * = _.emitPropSet(cur_obj, last_key, 0, rhs)?; }
                            return rhs;
                        }
                        if ((_.peek() == '+' && _.peekAt(1) == '+') || (_.peek() == '-' && _.peekAt(1) == '-')) {
                            const inc_op = if (_.peek() == '+') wire_records.OPCODE_ADD else wire_records.OPCODE_SUB;
                            _.pos += 2;
                            const old = if (last_is_elem) _.emitElemGet(cur_obj, last_key)? else _.emitPropGet(cur_obj, last_key)?;
                            const one = _.emitInteger(1)?;
                            const next = _.emitBinary(inc_op, 0, old, one)?;
                            if (last_is_elem) { * = _.emitElemSet(cur_obj, last_key, 0, next)?; } else { * = _.emitPropSet(cur_obj, last_key, 0, next)?; }
                            return old;
                        }
                        if ((_.peek() == '+' || _.peek() == '-' || _.peek() == '*' || _.peek() == '/' || _.peek() == '%' || _.peek() == '&' || _.peek() == '|' || _.peek() == '^') && _.peekAt(1) == '=') {
                            const op_ch = _.peek();
                            _.pos += 2;
                            const rhs = _.parseAssign()?;
                            const old = if (last_is_elem) _.emitElemGet(cur_obj, last_key)? else _.emitPropGet(cur_obj, last_key)?;
                            const op = if (op_ch == '+') wire_records.OPCODE_ADD
                                else if (op_ch == '-') wire_records.OPCODE_SUB
                                else if (op_ch == '*') wire_records.OPCODE_MUL
                                else if (op_ch == '/') wire_records.OPCODE_DIV
                                else if (op_ch == '%') wire_records.OPCODE_MOD
                                else if (op_ch == '&') wire_records.OPCODE_BIT_AND
                                else if (op_ch == '|') wire_records.OPCODE_BIT_OR
                                else wire_records.OPCODE_BIT_XOR;
                            const next = _.emitBinary(op, 0, old, rhs)?;
                            if (last_is_elem) { * = _.emitElemSet(cur_obj, last_key, 0, next)?; } else { * = _.emitPropSet(cur_obj, last_key, 0, next)?; }
                            return next;
                        }
                        if (_.peek() == '>' && _.peekAt(1) == '>' && _.peekAt(2) == '>' && _.peekAt(3) == '=') {
                            _.pos += 4;
                            const rhs = _.parseAssign()?;
                            const old = if (last_is_elem) _.emitElemGet(cur_obj, last_key)? else _.emitPropGet(cur_obj, last_key)?;
                            const next = _.emitBinary(wire_records.OPCODE_UR_SHIFT, 0, old, rhs)?;
                            if (last_is_elem) { * = _.emitElemSet(cur_obj, last_key, 0, next)?; } else { * = _.emitPropSet(cur_obj, last_key, 0, next)?; }
                            return next;
                        }
                        if ((_.peek() == '*' && _.peekAt(1) == '*' && _.peekAt(2) == '=') || (_.peek() == '<' && _.peekAt(1) == '<' && _.peekAt(2) == '=') || (_.peek() == '>' && _.peekAt(1) == '>' && _.peekAt(2) == '=')) {
                            const op = if (_.peek() == '*') wire_records.OPCODE_POW else if (_.peek() == '<') wire_records.OPCODE_L_SHIFT else wire_records.OPCODE_R_SHIFT;
                            _.pos += 3;
                            const rhs = _.parseAssign()?;
                            const old = if (last_is_elem) _.emitElemGet(cur_obj, last_key)? else _.emitPropGet(cur_obj, last_key)?;
                            const next = _.emitBinary(op, 0, old, rhs)?;
                            if (last_is_elem) { * = _.emitElemSet(cur_obj, last_key, 0, next)?; } else { * = _.emitPropSet(cur_obj, last_key, 0, next)?; }
                            return next;
                        }
                        const is_chain_nullish = _.peek() == '?' && _.peekAt(1) == '?' && _.peekAt(2) == '=';
                        const is_chain_or = _.peek() == '|' && _.peekAt(1) == '|' && _.peekAt(2) == '=';
                        const is_chain_and = _.peek() == '&' && _.peekAt(1) == '&' && _.peekAt(2) == '=';
                        if (is_chain_nullish || is_chain_or || is_chain_and) {
                            _.pos += 3;
                            const old = if (last_is_elem) _.emitElemGet(cur_obj, last_key)? else _.emitPropGet(cur_obj, last_key)?;
                            const rhs_id = _.createBlock()?;
                            const merge_id = _.createBlock()?;
                            const res = _.addBlockParam(merge_id);
                            const old_arg: [1]u32 = [ old ];
                            if (is_chain_nullish) {
                                const null_val = _.emitNull()?;
                                const is_null = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, old, null_val)?;
                                const check_undef_id = _.createBlock()?;
                                _.setBranch(_.cur_block, is_null, rhs_id, check_undef_id)?;
                                _.setCurrentBlock(check_undef_id);
                                const undef_val = _.emitUndefined()?;
                                const is_undef = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, old, undef_val)?;
                                _.setBranch(_.cur_block, is_undef, rhs_id, merge_id)?;
                                _.setTarget1(_.cur_block, merge_id, old_arg[0..1])?;
                            } else if (is_chain_or) {
                                _.setBranch(_.cur_block, old, merge_id, rhs_id)?;
                                _.setTarget0(_.cur_block, merge_id, old_arg[0..1])?;
                            } else {
                                _.setBranch(_.cur_block, old, rhs_id, merge_id)?;
                                _.setTarget1(_.cur_block, merge_id, old_arg[0..1])?;
                            }
                            _.setCurrentBlock(rhs_id);
                            const rhs = _.parseAssign()?;
                            if (last_is_elem) { * = _.emitElemSet(cur_obj, last_key, 0, rhs)?; } else { * = _.emitPropSet(cur_obj, last_key, 0, rhs)?; }
                            const rhs_arg: [1]u32 = [ rhs ];
                            _.setJump(_.cur_block, merge_id, rhs_arg[0..1])?;
                            _.setCurrentBlock(merge_id);
                            return res;
                        }
                    }
                }
                if (_.peek() == '[') {
                    _.pos += 1;
                    const idx = _.parseExpr()?;
                    _.skipWsAndComments();
                    if (_.matchByte(']')) {
                        _.skipWsAndComments();
                        if (_.peek() == '=' && _.peekAt(1) != '=') {
                            _.pos += 1;
                            const rhs = _.parseAssign()?;
                            const obj = _.getOrGlobal(name)?;
                            * = _.emitElemSet(obj, idx, 0, rhs)?;
                            return rhs;
                        }
                        if ((_.peek() == '+' && _.peekAt(1) == '+') || (_.peek() == '-' && _.peekAt(1) == '-')) {
                            const inc_op = if (_.peek() == '+') wire_records.OPCODE_ADD else wire_records.OPCODE_SUB;
                            _.pos += 2;
                            const obj = _.getOrGlobal(name)?;
                            const old = _.emitElemGet(obj, idx)?;
                            const one = _.emitInteger(1)?;
                            const next = _.emitBinary(inc_op, 0, old, one)?;
                            * = _.emitElemSet(obj, idx, 0, next)?;
                            return old;
                        }
                        if ((_.peek() == '+' || _.peek() == '-' || _.peek() == '*' || _.peek() == '/' || _.peek() == '%' || _.peek() == '&' || _.peek() == '|' || _.peek() == '^') && _.peekAt(1) == '=') {
                            const op_ch = _.peek();
                            _.pos += 2;
                            const rhs = _.parseAssign()?;
                            const obj = _.getOrGlobal(name)?;
                            const old = _.emitElemGet(obj, idx)?;
                            const op = if (op_ch == '+') wire_records.OPCODE_ADD
                                else if (op_ch == '-') wire_records.OPCODE_SUB
                                else if (op_ch == '*') wire_records.OPCODE_MUL
                                else if (op_ch == '/') wire_records.OPCODE_DIV
                                else if (op_ch == '%') wire_records.OPCODE_MOD
                                else if (op_ch == '&') wire_records.OPCODE_BIT_AND
                                else if (op_ch == '|') wire_records.OPCODE_BIT_OR
                                else wire_records.OPCODE_BIT_XOR;
                            const next = _.emitBinary(op, 0, old, rhs)?;
                            * = _.emitElemSet(obj, idx, 0, next)?;
                            return next;
                        }
                        if (_.peek() == '>' && _.peekAt(1) == '>' && _.peekAt(2) == '>' && _.peekAt(3) == '=') {
                            _.pos += 4;
                            const rhs = _.parseAssign()?;
                            const obj = _.getOrGlobal(name)?;
                            const old = _.emitElemGet(obj, idx)?;
                            const next = _.emitBinary(wire_records.OPCODE_UR_SHIFT, 0, old, rhs)?;
                            * = _.emitElemSet(obj, idx, 0, next)?;
                            return next;
                        }
                        if ((_.peek() == '*' && _.peekAt(1) == '*' && _.peekAt(2) == '=') || (_.peek() == '<' && _.peekAt(1) == '<' && _.peekAt(2) == '=') || (_.peek() == '>' && _.peekAt(1) == '>' && _.peekAt(2) == '=')) {
                            const op = if (_.peek() == '*') wire_records.OPCODE_POW else if (_.peek() == '<') wire_records.OPCODE_L_SHIFT else wire_records.OPCODE_R_SHIFT;
                            _.pos += 3;
                            const rhs = _.parseAssign()?;
                            const obj = _.getOrGlobal(name)?;
                            const old = _.emitElemGet(obj, idx)?;
                            const next = _.emitBinary(op, 0, old, rhs)?;
                            * = _.emitElemSet(obj, idx, 0, next)?;
                            return next;
                        }
                        const is_elem_nullish = _.peek() == '?' && _.peekAt(1) == '?' && _.peekAt(2) == '=';
                        const is_elem_or = _.peek() == '|' && _.peekAt(1) == '|' && _.peekAt(2) == '=';
                        const is_elem_and = _.peek() == '&' && _.peekAt(1) == '&' && _.peekAt(2) == '=';
                        if (is_elem_nullish || is_elem_or || is_elem_and) {
                            _.pos += 3;
                            const obj = _.getOrGlobal(name)?;
                            const old = _.emitElemGet(obj, idx)?;
                            const rhs_id = _.createBlock()?;
                            const merge_id = _.createBlock()?;
                            const res = _.addBlockParam(merge_id);
                            const old_arg: [1]u32 = [ old ];
                            if (is_elem_nullish) {
                                const null_val = _.emitNull()?;
                                const is_null = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, old, null_val)?;
                                const check_undef_id = _.createBlock()?;
                                _.setBranch(_.cur_block, is_null, rhs_id, check_undef_id)?;
                                _.setCurrentBlock(check_undef_id);
                                const undef_val = _.emitUndefined()?;
                                const is_undef = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, old, undef_val)?;
                                _.setBranch(_.cur_block, is_undef, rhs_id, merge_id)?;
                                _.setTarget1(_.cur_block, merge_id, old_arg[0..1])?;
                            } else if (is_elem_or) {
                                _.setBranch(_.cur_block, old, merge_id, rhs_id)?;
                                _.setTarget0(_.cur_block, merge_id, old_arg[0..1])?;
                            } else {
                                _.setBranch(_.cur_block, old, rhs_id, merge_id)?;
                                _.setTarget1(_.cur_block, merge_id, old_arg[0..1])?;
                            }
                            _.setCurrentBlock(rhs_id);
                            const rhs = _.parseAssign()?;
                            * = _.emitElemSet(obj, idx, 0, rhs)?;
                            const rhs_arg: [1]u32 = [ rhs ];
                            _.setJump(_.cur_block, merge_id, rhs_arg[0..1])?;
                            _.setCurrentBlock(merge_id);
                            return res;
                        }
                    }
                    _.pos = saved;
                    return _.parseConditional();
                }
                if (_.peek() == '.' && _.peekAt(1) != '.') {
                    _.pos += 1;
                    _.skipWsAndComments();
                    const is_priv_prop = _.peek() == '#' && isIdentStart(_.peekAt(1));
                    if (is_priv_prop) _.pos += 1;
                    const prop = _.readIdent();
                    if (prop.len > 0) {
                        _.skipWsAndComments();
                        if (_.peek() == '=' && _.peekAt(1) != '=') {
                            _.pos += 1;
                            const rhs = _.parseAssign()?;
                            const obj = _.getOrGlobal(name)?;
                            const pk = _.internRawOrPrivatePropKey(prop, is_priv_prop)?;
                            * = _.emitPropSet(obj, pk, 0, rhs)?;
                            return rhs;
                        }
                        if ((_.peek() == '+' && _.peekAt(1) == '+') || (_.peek() == '-' && _.peekAt(1) == '-')) {
                            const inc_op = if (_.peek() == '+') wire_records.OPCODE_ADD else wire_records.OPCODE_SUB;
                            _.pos += 2;
                            const obj = _.getOrGlobal(name)?;
                            const pk = _.internRawOrPrivatePropKey(prop, is_priv_prop)?;
                            const old = _.emitPropGet(obj, pk)?;
                            const one = _.emitInteger(1)?;
                            const next = _.emitBinary(inc_op, 0, old, one)?;
                            * = _.emitPropSet(obj, pk, 0, next)?;
                            return old;
                        }
                        if ((_.peek() == '+' || _.peek() == '-' || _.peek() == '*' || _.peek() == '/' || _.peek() == '%' || _.peek() == '&' || _.peek() == '|' || _.peek() == '^') && _.peekAt(1) == '=') {
                            const op_ch = _.peek();
                            _.pos += 2;
                            const rhs = _.parseAssign()?;
                            const obj = _.getOrGlobal(name)?;
                            const pk = _.internRawOrPrivatePropKey(prop, is_priv_prop)?;
                            const old = _.emitPropGet(obj, pk)?;
                            const op = if (op_ch == '+') wire_records.OPCODE_ADD
                                else if (op_ch == '-') wire_records.OPCODE_SUB
                                else if (op_ch == '*') wire_records.OPCODE_MUL
                                else if (op_ch == '/') wire_records.OPCODE_DIV
                                else if (op_ch == '%') wire_records.OPCODE_MOD
                                else if (op_ch == '&') wire_records.OPCODE_BIT_AND
                                else if (op_ch == '|') wire_records.OPCODE_BIT_OR
                                else wire_records.OPCODE_BIT_XOR;
                            const next = _.emitBinary(op, 0, old, rhs)?;
                            * = _.emitPropSet(obj, pk, 0, next)?;
                            return next;
                        }
                        if (_.peek() == '>' && _.peekAt(1) == '>' && _.peekAt(2) == '>' && _.peekAt(3) == '=') {
                            _.pos += 4;
                            const rhs = _.parseAssign()?;
                            const obj = _.getOrGlobal(name)?;
                            const pk = _.internRawOrPrivatePropKey(prop, is_priv_prop)?;
                            const old = _.emitPropGet(obj, pk)?;
                            const next = _.emitBinary(wire_records.OPCODE_UR_SHIFT, 0, old, rhs)?;
                            * = _.emitPropSet(obj, pk, 0, next)?;
                            return next;
                        }
                        if ((_.peek() == '*' && _.peekAt(1) == '*' && _.peekAt(2) == '=') || (_.peek() == '<' && _.peekAt(1) == '<' && _.peekAt(2) == '=') || (_.peek() == '>' && _.peekAt(1) == '>' && _.peekAt(2) == '=')) {
                            const op = if (_.peek() == '*') wire_records.OPCODE_POW else if (_.peek() == '<') wire_records.OPCODE_L_SHIFT else wire_records.OPCODE_R_SHIFT;
                            _.pos += 3;
                            const rhs = _.parseAssign()?;
                            const obj = _.getOrGlobal(name)?;
                            const pk = _.internRawOrPrivatePropKey(prop, is_priv_prop)?;
                            const old = _.emitPropGet(obj, pk)?;
                            const next = _.emitBinary(op, 0, old, rhs)?;
                            * = _.emitPropSet(obj, pk, 0, next)?;
                            return next;
                        }
                        const is_prop_nullish = _.peek() == '?' && _.peekAt(1) == '?' && _.peekAt(2) == '=';
                        const is_prop_or = _.peek() == '|' && _.peekAt(1) == '|' && _.peekAt(2) == '=';
                        const is_prop_and = _.peek() == '&' && _.peekAt(1) == '&' && _.peekAt(2) == '=';
                        if (is_prop_nullish || is_prop_or || is_prop_and) {
                            _.pos += 3;
                            const obj = _.getOrGlobal(name)?;
                            const pk = _.internRawOrPrivatePropKey(prop, is_priv_prop)?;
                            const old = _.emitPropGet(obj, pk)?;
                            const rhs_id = _.createBlock()?;
                            const merge_id = _.createBlock()?;
                            const res = _.addBlockParam(merge_id);
                            const old_arg: [1]u32 = [ old ];
                            if (is_prop_nullish) {
                                const null_val = _.emitNull()?;
                                const is_null = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, old, null_val)?;
                                const check_undef_id = _.createBlock()?;
                                _.setBranch(_.cur_block, is_null, rhs_id, check_undef_id)?;
                                _.setCurrentBlock(check_undef_id);
                                const undef_val = _.emitUndefined()?;
                                const is_undef = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, old, undef_val)?;
                                _.setBranch(_.cur_block, is_undef, rhs_id, merge_id)?;
                                _.setTarget1(_.cur_block, merge_id, old_arg[0..1])?;
                            } else if (is_prop_or) {
                                _.setBranch(_.cur_block, old, merge_id, rhs_id)?;
                                _.setTarget0(_.cur_block, merge_id, old_arg[0..1])?;
                            } else {
                                _.setBranch(_.cur_block, old, rhs_id, merge_id)?;
                                _.setTarget1(_.cur_block, merge_id, old_arg[0..1])?;
                            }
                            _.setCurrentBlock(rhs_id);
                            const rhs = _.parseAssign()?;
                            * = _.emitPropSet(obj, pk, 0, rhs)?;
                            const rhs_arg: [1]u32 = [ rhs ];
                            _.setJump(_.cur_block, merge_id, rhs_arg[0..1])?;
                            _.setCurrentBlock(merge_id);
                            return res;
                        }
                    }
                    _.pos = saved;
                    return _.parseConditional();
                }
                if (_.peek() == '=' && _.peekAt(1) != '=' && _.peekAt(1) != '>') {
                    _.pos += 1;
                    const rhs = _.parseAssign()?;
                    _.assignVar(name, rhs)?;
                    return rhs;
                }
            }
            _.pos = saved;
        }
        if (_.peek() == '(' && !_.isArrowFuncParen()) {
            let scan = _.pos + 1;
            let pdepth: usize = 1;
            while (scan < _.source.len && pdepth > 0) {
                const sc = _.source[scan];
                if (sc == '"' || sc == '\'' || sc == '`') {
                    const q = sc;
                    scan += 1;
                    while (scan < _.source.len) {
                        const qc = _.source[scan];
                        scan += 1;
                        if (qc == '\\' && scan < _.source.len) {
                            scan += 1;
                        } else if (qc == q) {
                            break;
                        }
                    }
                    continue;
                }
                if (sc == '(') {
                    pdepth += 1;
                } else if (sc == ')') {
                    pdepth -= 1;
                }
                scan += 1;
            }
            if (pdepth == 0) {
                let seg_count: usize = 0;
                while (scan < _.source.len) {
                    while (scan < _.source.len && (_.source[scan] == ' ' || _.source[scan] == '\t' || _.source[scan] == '\r' || _.source[scan] == '\n')) : (scan += 1) {}
                    if (scan < _.source.len && _.source[scan] == '.' && (scan + 1 >= _.source.len || _.source[scan + 1] != '.')) {
                        scan += 1;
                        while (scan < _.source.len && (_.source[scan] == ' ' || _.source[scan] == '\t' || _.source[scan] == '\r' || _.source[scan] == '\n')) : (scan += 1) {}
                        if (scan < _.source.len && _.source[scan] == '#') scan += 1;
                        if (scan >= _.source.len || !isIdentStart(_.source[scan])) break;
                        while (scan < _.source.len && isIdentContinue(_.source[scan])) : (scan += 1) {}
                        seg_count += 1;
                        continue;
                    }
                    if (scan < _.source.len && _.source[scan] == '[') {
                        scan += 1;
                        let bdepth: usize = 1;
                        while (scan < _.source.len && bdepth > 0) : (scan += 1) {
                            const sc = _.source[scan];
                            if (sc == '[') {
                                bdepth += 1;
                            } else if (sc == ']') {
                                bdepth -= 1;
                            }
                        }
                        if (bdepth != 0) break;
                        seg_count += 1;
                        continue;
                    }
                    break;
                }
                while (scan < _.source.len && (_.source[scan] == ' ' || _.source[scan] == '\t' || _.source[scan] == '\r' || _.source[scan] == '\n')) : (scan += 1) {}
                const c0: u8 = if (scan < _.source.len) _.source[scan] else 0;
                const c1: u8 = if (scan + 1 < _.source.len) _.source[scan + 1] else 0;
                const is_paren_assign = seg_count > 0 && (
                    (c0 == '=' && c1 != '=' && c1 != '>') ||
                    ((c0 == '+' || c0 == '-' || c0 == '*' || c0 == '/' || c0 == '%') && c1 == '=') ||
                    (c0 == '+' && c1 == '+') || (c0 == '-' && c1 == '-')
                );
                if (is_paren_assign) {
                    _.pos += 1;
                    let cur_obj = _.parseExpr()?;
                    _.skipWsAndComments();
                    * = _.matchByte(')');
                    let si: usize = 0;
                    while (si + 1 < seg_count) : (si += 1) {
                        _.skipWsAndComments();
                        if (_.peek() == '.') {
                            _.pos += 1;
                            const spk_opt = _.readMemberPropKey()?;
                            if (spk := spk_opt) {
                                cur_obj = _.emitPropGet(cur_obj, spk)?;
                            }
                        } else if (_.peek() == '[') {
                            _.pos += 1;
                            const sidx = _.parseExpr()?;
                            _.skipWsAndComments();
                            * = _.matchByte(']');
                            cur_obj = _.emitElemGet(cur_obj, sidx)?;
                        }
                    }
                    _.skipWsAndComments();
                    let last_is_elem = false;
                    let last_key: u32 = 0;
                    if (_.peek() == '.') {
                        _.pos += 1;
                        const lpk_opt = _.readMemberPropKey()?;
                        if (lpk := lpk_opt) {
                            last_key = lpk;
                        }
                    } else if (_.peek() == '[') {
                        _.pos += 1;
                        last_key = _.parseExpr()?;
                        _.skipWsAndComments();
                        * = _.matchByte(']');
                        last_is_elem = true;
                    }
                    _.skipWsAndComments();
                    if (_.peek() == '=' && _.peekAt(1) != '=') {
                        _.pos += 1;
                        const rhs = _.parseAssign()?;
                        if (last_is_elem) {
                            * = _.emitElemSet(cur_obj, last_key, 0, rhs)?;
                        } else {
                            * = _.emitPropSet(cur_obj, last_key, 0, rhs)?;
                        }
                        return rhs;
                    }
                    if ((_.peek() == '+' && _.peekAt(1) == '+') || (_.peek() == '-' && _.peekAt(1) == '-')) {
                        const inc_op = if (_.peek() == '+') wire_records.OPCODE_ADD else wire_records.OPCODE_SUB;
                        _.pos += 2;
                        const old = if (last_is_elem) _.emitElemGet(cur_obj, last_key)? else _.emitPropGet(cur_obj, last_key)?;
                        const one = _.emitInteger(1)?;
                        const next = _.emitBinary(inc_op, 0, old, one)?;
                        if (last_is_elem) {
                            * = _.emitElemSet(cur_obj, last_key, 0, next)?;
                        } else {
                            * = _.emitPropSet(cur_obj, last_key, 0, next)?;
                        }
                        return old;
                    }
                    if ((_.peek() == '+' || _.peek() == '-' || _.peek() == '*' || _.peek() == '/' || _.peek() == '%') && _.peekAt(1) == '=') {
                        const op_ch = _.peek();
                        _.pos += 2;
                        const rhs = _.parseAssign()?;
                        const old = if (last_is_elem) _.emitElemGet(cur_obj, last_key)? else _.emitPropGet(cur_obj, last_key)?;
                        const op = if (op_ch == '+') wire_records.OPCODE_ADD
                            else if (op_ch == '-') wire_records.OPCODE_SUB
                            else if (op_ch == '*') wire_records.OPCODE_MUL
                            else if (op_ch == '/') wire_records.OPCODE_DIV
                            else wire_records.OPCODE_MOD;
                        const next = _.emitBinary(op, 0, old, rhs)?;
                        if (last_is_elem) {
                            * = _.emitElemSet(cur_obj, last_key, 0, next)?;
                        } else {
                            * = _.emitPropSet(cur_obj, last_key, 0, next)?;
                        }
                        return next;
                    }
                }
            }
            _.pos = saved;
        }
        return _.parseConditional();
    }

    fn parseExpr(*_): u32!anyerror {
        return _.parseAssign();
    }

    fn skipTypeAnnotation(*_) {
        _.skipWsAndComments();
        if (!_.matchByte(':')) return;
        let depth: usize = 0;
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == '<' || c == '(' || c == '[' || c == '{') {
                depth += 1;
            } else if (c == '>' || c == ')' || c == ']' || c == '}') {
                if (depth > 0) depth -= 1;
            } else if (depth == 0 && (c == '=' || c == ';' || c == '\n')) {
                break;
            }
            _.pos += 1;
        }
    }

    fn skipTsTypeExpr(*_) {
        _.skipWsAndComments();
        let depth: usize = 0;
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == '\'' || c == '"') {
                _.pos += 1;
                while (_.pos < _.source.len && _.source[_.pos] != c) {
                    if (_.source[_.pos] == '\\') _.pos += 1;
                    if (_.pos < _.source.len) _.pos += 1;
                }
                if (_.pos < _.source.len) _.pos += 1;
                continue;
            }
            if (c == '<' || c == '(' || c == '[' || c == '{') {
                depth += 1;
            } else if (c == '>' || c == ')' || c == ']' || c == '}') {
                if (depth == 0) break;
                depth -= 1;
            } else if (depth == 0) {
                if (c == ';' || c == ',' || c == '\n' || c == '?' || c == ':') break;
                if (c == '=' && _.peekAt(1) == '>') {
                    _.pos += 2;
                    continue;
                }
                if (c == '=' || (c == '!' && _.peekAt(1) == '=')) break;
                if ((c == '&' && _.peekAt(1) == '&') || (c == '|' && _.peekAt(1) == '|')) break;
                if (_.peekKeyword("as") || _.peekKeyword("satisfies")) break;
            }
            _.pos += 1;
        }
    }

    fn snapshotLocalVals(*_, count: usize): std.array_list.Managed(u32)! {
        let out = std.array_list.Managed(u32).init(_.allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < count) : (i += 1) {
            out.append(_.locals.items[i].val_id)?;
        }
        return move out;
    }

    fn restoreLocalVals(*_, vals: []const u32) {
        _.locals.shrinkRetainingCapacity(vals.len);
        let i: usize = 0;
        while (i < vals.len) : (i += 1) {
            _.locals.items[i].val_id = vals[i];
        }
    }

    fn skipRemainingBlock(*_) {
        let depth: usize = 1;
        while (_.pos < _.source.len && depth > 0) {
            const c = _.source[_.pos];
            if (c == '"' || c == '\'' || c == '`') {
                const quote = c;
                _.pos += 1;
                while (_.pos < _.source.len) {
                    const sc = _.source[_.pos];
                    _.pos += 1;
                    if (sc == '\\' && _.pos < _.source.len) {
                        _.pos += 1;
                    } else if (sc == quote) {
                        break;
                    }
                }
                continue;
            }
            if (c == '/' && _.peekAt(1) == '/') {
                _.pos += 2;
                while (_.pos < _.source.len && _.source[_.pos] != '\n') {
                    _.pos += 1;
                }
                continue;
            }
            if (c == '/' && _.peekAt(1) == '*') {
                _.pos += 2;
                while (_.pos + 1 < _.source.len) {
                    if (_.source[_.pos] == '*' && _.source[_.pos + 1] == '/') {
                        _.pos += 2;
                        break;
                    }
                    _.pos += 1;
                }
                continue;
            }
            if (c == '{') {
                depth += 1;
            } else if (c == '}') {
                depth -= 1;
            }
            _.pos += 1;
        }
    }

    fn parseBlockOrStatement(*_): void!anyerror {
        _.skipWsAndComments();
        if (_.matchByte('{')) {
            _.block_depth += 1;
            defer _.block_depth -= 1;
            while (!_.atEnd()) {
                _.skipWsAndComments();
                if (_.matchByte('}')) break;
                if (_.cur_terminated) {
                    _.skipRemainingBlock();
                    break;
                }
                const before = _.pos;
                _.parseStatement()?;
                if (_.pos == before) _.pos += 1;
            }
            return;
        }
        _.parseStatement()?;
    }

    fn skipBalancedPattern(*_): usize {
        let depth: usize = 0;
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == '\'' || c == '"' || c == '`') {
                const quote = c;
                _.pos += 1;
                while (_.pos < _.source.len) {
                    const sc = _.source[_.pos];
                    if (sc == '\\') {
                        _.pos += 2;
                        continue;
                    }
                    if (sc == quote) {
                        _.pos += 1;
                        break;
                    }
                    _.pos += 1;
                }
                continue;
            }
            if (c == '[' || c == '{' || c == '(') {
                depth += 1;
            } else if (c == ']' || c == '}' || c == ')') {
                if (depth > 0) depth -= 1;
                _.pos += 1;
                if (depth == 0) break;
                continue;
            }
            _.pos += 1;
        }
        return _.pos;
    }

    fn emitDefaultIfUndefined(*_, raw_val: u32): u32!anyerror {
        const undef_val = _.emitUndefined()?;
        const is_undef = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, raw_val, undef_val)?;
        const use_def_id = _.createBlock()?;
        const cont_id = _.createBlock()?;
        const merged_val = _.addBlockParam(cont_id);
        const branch_block = _.cur_block;
        _.setBranch(branch_block, is_undef, use_def_id, cont_id)?;
        const pass_cur: [1]u32 = [raw_val];
        _.setTarget1(branch_block, cont_id, pass_cur[0..1])?;
        _.setCurrentBlock(use_def_id);
        const def_val = _.parseExpr()?;
        const pass_def: [1]u32 = [def_val];
        _.setJump(_.cur_block, cont_id, pass_def[0..1])?;
        _.setCurrentBlock(cont_id);
        return merged_val;
    }

    fn bindDestructTarget(*_, raw_val: u32): void!anyerror {
        _.skipWsAndComments();
        if (_.peek() == '[' || _.peek() == '{') {
            const sub_start = _.pos;
            const sub_end = _.skipBalancedPattern();
            let val = raw_val;
            _.skipWsAndComments();
            if (_.peek() == '=' && _.peekAt(1) != '=' && _.peekAt(1) != '>') {
                _.pos += 1;
                val = _.emitDefaultIfUndefined(raw_val)?;
            }
            const after_sub = _.pos;
            const saved_src = _.source;
            _.bindDestructPattern(sub_start, sub_end, val)?;
            _.source = saved_src;
            _.pos = after_sub;
            return;
        }
        const name = _.readIdent();
        let val = raw_val;
        _.skipWsAndComments();
        if (_.peek() == '=' && _.peekAt(1) != '=' && _.peekAt(1) != '>') {
            _.pos += 1;
            val = _.emitDefaultIfUndefined(raw_val)?;
        }
        if (name.len > 0) {
            _.declareVar(name, val)?;
        }
    }

    fn bindDestructPattern(*_, pat_start: usize, pat_end: usize, rhs_val: u32): void!anyerror {
        _.source = _.orig_source[0..pat_end];
        _.pos = pat_start;
        _.skipWsAndComments();
        if (_.matchByte('[')) {
            let idx: i64 = 0;
            while (!_.atEnd()) {
                _.skipWsAndComments();
                if (_.matchByte(']')) break;
                if (_.matchByte(',')) {
                    idx += 1;
                    continue;
                }
                if (_.peek() == '.' && _.peekAt(1) == '.' && _.peekAt(2) == '.') {
                    _.pos += 3;
                    const slice_pk = _.internPropKey("slice")?;
                    const slice_fn = _.emitPropGet(rhs_val, slice_pk)?;
                    const idx_val = _.emitInteger(idx)?;
                    const slice_args: [1]u32 = [idx_val];
                    const rest_val = _.emitCall(slice_fn, rhs_val, slice_args[0..1], slice_pk)?;
                    _.bindDestructTarget(rest_val)?;
                    _.skipWsAndComments();
                    * = _.matchByte(',');
                    * = _.matchByte(']');
                    break;
                }
                const idx_val = _.emitInteger(idx)?;
                const elem_val = _.emitElemGet(rhs_val, idx_val)?;
                _.bindDestructTarget(elem_val)?;
                idx += 1;
                _.skipWsAndComments();
                if (_.matchByte(',')) continue;
                * = _.matchByte(']');
                break;
            }
            return;
        }
        if (_.matchByte('{')) {
            let excl_keys = std.array_list.Managed(u32).init(_.allocator);
            defer excl_keys.deinit();
            let excl_vals = std.array_list.Managed(u32).init(_.allocator);
            defer excl_vals.deinit();
            while (!_.atEnd()) {
                _.skipWsAndComments();
                if (_.matchByte('}')) break;
                if (_.peek() == '.' && _.peekAt(1) == '.' && _.peekAt(2) == '.') {
                    _.pos += 3;
                    const rest_val = _.emitCopyObject(rhs_val, excl_keys.items, excl_vals.items)?;
                    _.bindDestructTarget(rest_val)?;
                    _.skipWsAndComments();
                    * = _.matchByte(',');
                    * = _.matchByte('}');
                    break;
                }
                if (_.peek() == '[') {
                    _.pos += 1;
                    const key_val = _.parseExpr()?;
                    * = _.matchByte(']');
                    excl_vals.append(key_val)?;
                    _.skipWsAndComments();
                    * = _.matchByte(':');
                    const prop_val = _.emitElemGet(rhs_val, key_val)?;
                    _.bindDestructTarget(prop_val)?;
                } else if (_.peek() == '"' || _.peek() == '\'') {
                    const key_name = _.readStringKey(_.peek())?;
                    const pk = _.internPropKey(key_name)?;
                    excl_keys.append(pk)?;
                    _.skipWsAndComments();
                    * = _.matchByte(':');
                    const prop_val = _.emitPropGet(rhs_val, pk)?;
                    _.bindDestructTarget(prop_val)?;
                } else if (_.peek() >= '0' && _.peek() <= '9') {
                    const key_val = _.parseNumberLiteral()?;
                    excl_vals.append(key_val)?;
                    _.skipWsAndComments();
                    * = _.matchByte(':');
                    const prop_val = _.emitElemGet(rhs_val, key_val)?;
                    _.bindDestructTarget(prop_val)?;
                } else if (isIdentStart(_.peek())) {
                    const prop_name = _.readIdent();
                    const pk = _.internPropKey(prop_name)?;
                    excl_keys.append(pk)?;
                    const prop_val = _.emitPropGet(rhs_val, pk)?;
                    _.skipWsAndComments();
                    if (_.matchByte(':')) {
                        _.bindDestructTarget(prop_val)?;
                    } else {
                        let val = prop_val;
                        if (_.peek() == '=' && _.peekAt(1) != '=' && _.peekAt(1) != '>') {
                            _.pos += 1;
                            val = _.emitDefaultIfUndefined(prop_val)?;
                        }
                        _.declareVar(prop_name, val)?;
                    }
                } else {
                    _.pos += 1;
                    continue;
                }
                _.skipWsAndComments();
                if (_.matchByte(',')) continue;
                * = _.matchByte('}');
                break;
            }
        }
    }

    fn parseVarDecl(*_): void!anyerror {
        const kw = _.readIdent();
        const is_mutable = !std.mem.eql(u8, kw, "const");
        while (!_.atEnd()) {
            _.skipWsAndComments();
            if (_.peek() == '[' || _.peek() == '{') {
                const pat_start = _.pos;
                const pat_end = _.skipBalancedPattern();
                _.skipTypeAnnotation();
                let rhs_val = wire_records.NONE;
                if (_.matchByte('=')) {
                    rhs_val = _.parseExpr()?;
                } else {
                    rhs_val = _.emitUndefined()?;
                }
                const after_decl = _.pos;
                const saved_src = _.source;
                _.bindDestructPattern(pat_start, pat_end, rhs_val)?;
                _.source = saved_src;
                _.pos = after_decl;
            } else {
                const name = _.readIdent();
                _.skipTypeAnnotation();
                let val = wire_records.NONE;
                const is_local_fn = name.len > 0 && !(_.in_module_body && _.block_depth == 0);
                if (_.matchByte('=')) {
                    let pre_box = wire_records.NONE;
                    if (is_local_fn) {
                        _.skipWsAndComments();
                        const ch = _.peek();
                        let starts_fn = ch == '(' && _.isArrowFuncParen();
                        if (!starts_fn && isIdentStart(ch)) {
                            const sv = _.pos;
                            const rhs_id = _.readIdent();
                            if (std.mem.eql(u8, rhs_id, "function") || std.mem.eql(u8, rhs_id, "async")) {
                                starts_fn = true;
                            } else {
                                _.skipWsAndComments();
                                if (_.peek() == '=' && _.peekAt(1) == '>') {
                                    starts_fn = true;
                                }
                            }
                            _.pos = sv;
                        }
                        if (starts_fn) {
                            const undef_v = _.emitUndefined()?;
                            const box_elems: [1]u32 = [ undef_v ];
                            pre_box = _.emitNewArray(box_elems[0..1])?;
                            _.locals.append(LocalBinding{ name: name, val_id: pre_box, is_boxed: true })?;
                        }
                    }
                    val = _.parseExpr()?;
                    if (pre_box != wire_records.NONE) {
                        const zero_v = _.emitInteger(0)?;
                        * = _.emitElemSet(pre_box, zero_v, 0, val)?;
                        _.skipWsAndComments();
                        if (!_.matchByte(',')) break;
                        continue;
                    }
                } else {
                    val = _.emitUndefined()?;
                }
                if (name.len > 0) {
                    if (is_mutable && !(_.in_module_body && _.block_depth == 0)) {
                        const box_elems: [1]u32 = [ val ];
                        const box = _.emitNewArray(box_elems[0..1])?;
                        _.locals.append(LocalBinding{ name: name, val_id: box, is_boxed: true })?;
                    } else {
                        _.declareVar(name, val)?;
                    }
                }
            }
            _.skipWsAndComments();
            if (!_.matchByte(',')) break;
        }
        * = _.matchByte(';');
    }

    fn parseIf(*_): void!anyerror {
        const kw = _.readIdent();
        * = kw;
        * = _.matchByte('(');
        const cond = _.parseExpr()?;
        * = _.matchByte(')');

        const snap_len = _.locals.items.len;
        let before_vals = _.snapshotLocalVals(snap_len)?;
        defer before_vals.deinit();

        const cond_block = _.cur_block;
        const then_id = _.createBlock()?;
        _.setBranch(cond_block, cond, then_id, wire_records.NONE)?;
        _.setCurrentBlock(then_id);

        _.parseBlockOrStatement()?;
        const then_terminated = _.cur_terminated;
        const then_exit = _.cur_block;
        let then_vals = _.snapshotLocalVals(snap_len)?;
        defer then_vals.deinit();

        _.skipWsAndComments();
        const has_else = _.peekKeyword("else");
        let else_terminated = false;
        let else_exit = cond_block;
        let else_vals = std.array_list.Managed(u32).init(_.allocator);
        defer else_vals.deinit();

        if (has_else) {
            const ekw = _.readIdent();
            * = ekw;
            _.restoreLocalVals(before_vals.items);
            const else_id = _.createBlock()?;
            _.setTarget1(cond_block, else_id, empty_u32_buf[0..0])?;
            _.setCurrentBlock(else_id);
            _.parseBlockOrStatement()?;
            else_terminated = _.cur_terminated;
            else_exit = _.cur_block;
            let ev = _.snapshotLocalVals(snap_len)?;
            defer ev.deinit();
            else_vals.appendSlice(ev.items)?;
        } else {
            else_vals.appendSlice(before_vals.items)?;
        }

        if (then_terminated && has_else && else_terminated) {
            _.locals.shrinkRetainingCapacity(snap_len);
            _.cur_terminated = true;
            return;
        }

        if (then_terminated) {
            const merge_id = _.createBlock()?;
            if (has_else) {
                _.setJump(else_exit, merge_id, empty_u32_buf[0..0])?;
                _.restoreLocalVals(else_vals.items);
            } else {
                _.setTarget1(cond_block, merge_id, empty_u32_buf[0..0])?;
                _.restoreLocalVals(before_vals.items);
            }
            _.setCurrentBlock(merge_id);
            return;
        }

        if (has_else && else_terminated) {
            const merge_id = _.createBlock()?;
            _.setJump(then_exit, merge_id, empty_u32_buf[0..0])?;
            _.restoreLocalVals(then_vals.items);
            _.setCurrentBlock(merge_id);
            return;
        }

        // Both paths reach merge_id: emit block params for modified outer locals.
        const merge_id = _.createBlock()?;
        let phi_indices = std.array_list.Managed(usize).init(_.allocator);
        defer phi_indices.deinit();
        let merged_vals = std.array_list.Managed(u32).init(_.allocator);
        defer merged_vals.deinit();
        let i: usize = 0;
        while (i < snap_len) : (i += 1) {
            if (then_vals.items[i] != else_vals.items[i]) {
                phi_indices.append(i)?;
                merged_vals.append(_.addBlockParam(merge_id))?;
            } else {
                merged_vals.append(then_vals.items[i])?;
            }
        }

        let then_args = std.array_list.Managed(u32).init(_.allocator);
        defer then_args.deinit();
        let else_args = std.array_list.Managed(u32).init(_.allocator);
        defer else_args.deinit();
        for (idx of phi_indices.items) {
            then_args.append(then_vals.items[idx])?;
            else_args.append(else_vals.items[idx])?;
        }

        _.setJump(then_exit, merge_id, then_args.items)?;
        if (has_else) {
            _.setJump(else_exit, merge_id, else_args.items)?;
        } else {
            _.setTarget1(cond_block, merge_id, else_args.items)?;
        }
        _.restoreLocalVals(merged_vals.items);
        _.setCurrentBlock(merge_id);
    }

    fn parseForStep(*_, step_pos: usize, step_end_pos: usize): void!anyerror {
        if (step_pos >= step_end_pos) return;
        const saved_source = _.source;
        const saved_pos = _.pos;
        _.source = saved_source[0..step_end_pos];
        _.pos = step_pos;
        while (_.pos < step_end_pos) {
            _.skipWsAndComments();
            if (_.pos >= step_end_pos) break;
            const sbefore = _.pos;
            * = _.parseExpr()?;
            * = _.matchByte(',');
            if (_.pos == sbefore) _.pos += 1;
        }
        _.source = saved_source;
        _.pos = saved_pos;
    }

    fn parseWhile(*_): void!anyerror {
        const kw = _.readIdent();
        * = kw;

        const snap_len = _.locals.items.len;
        let pre_vals = _.snapshotLocalVals(snap_len)?;
        defer pre_vals.deinit();

        const pre_block = _.cur_block;
        const header_id = _.createBlock()?;
        let header_vals = std.array_list.Managed(u32).init(_.allocator);
        defer header_vals.deinit();
        let k: usize = 0;
        while (k < snap_len) : (k += 1) {
            header_vals.append(_.addBlockParam(header_id))?;
        }
        _.setJump(pre_block, header_id, pre_vals.items)?;
        _.restoreLocalVals(header_vals.items);
        _.setCurrentBlock(header_id);

        _.emitLoopHint()?;
        * = _.matchByte('(');
        const cond = _.parseExpr()?;
        * = _.matchByte(')');

        const exit_id = _.createBlock()?;
        let exit_vals = std.array_list.Managed(u32).init(_.allocator);
        defer exit_vals.deinit();
        let ek: usize = 0;
        while (ek < snap_len) : (ek += 1) {
            exit_vals.append(_.addBlockParam(exit_id))?;
        }

        const cond_exit = _.cur_block;
        let cond_exit_vals = _.snapshotLocalVals(snap_len)?;
        defer cond_exit_vals.deinit();
        const body_id = _.createBlock()?;
        _.setBranch(cond_exit, cond, body_id, exit_id)?;
        _.setTarget1(cond_exit, exit_id, cond_exit_vals.items)?;
        _.setCurrentBlock(body_id);

        const while_lbl = _.pending_label;
        _.pending_label = "";
        _.loop_stack.append(LoopContext{
            continue_block: header_id,
            break_block: exit_id,
            snap_len: snap_len,
            has_for_step: false,
            step_pos: 0,
            step_end_pos: 0,
            label: while_lbl,
            finally_depth: _.finally_stack.items.len,
        })?;
        _.parseBlockOrStatement()?;
        * = _.loop_stack.pop();

        if (!_.cur_terminated) {
            let back_vals = _.snapshotLocalVals(snap_len)?;
            defer back_vals.deinit();
            _.setJump(_.cur_block, header_id, back_vals.items)?;
        }

        _.restoreLocalVals(exit_vals.items);
        _.setCurrentBlock(exit_id);
    }

    fn parseDoWhile(*_): void!anyerror {
        const kw = _.readIdent();
        * = kw;

        const snap_len = _.locals.items.len;
        let pre_vals = _.snapshotLocalVals(snap_len)?;
        defer pre_vals.deinit();

        const pre_block = _.cur_block;
        const body_id = _.createBlock()?;
        let body_vals = std.array_list.Managed(u32).init(_.allocator);
        defer body_vals.deinit();
        let k: usize = 0;
        while (k < snap_len) : (k += 1) {
            body_vals.append(_.addBlockParam(body_id))?;
        }
        const cond_id = _.createBlock()?;
        let cond_vals = std.array_list.Managed(u32).init(_.allocator);
        defer cond_vals.deinit();
        let ck: usize = 0;
        while (ck < snap_len) : (ck += 1) {
            cond_vals.append(_.addBlockParam(cond_id))?;
        }
        const exit_id = _.createBlock()?;
        let exit_vals = std.array_list.Managed(u32).init(_.allocator);
        defer exit_vals.deinit();
        let ek: usize = 0;
        while (ek < snap_len) : (ek += 1) {
            exit_vals.append(_.addBlockParam(exit_id))?;
        }

        _.setJump(pre_block, body_id, pre_vals.items)?;
        _.restoreLocalVals(body_vals.items);
        _.setCurrentBlock(body_id);
        _.emitLoopHint()?;

        const do_lbl = _.pending_label;
        _.pending_label = "";
        _.loop_stack.append(LoopContext{
            continue_block: cond_id,
            break_block: exit_id,
            snap_len: snap_len,
            has_for_step: false,
            step_pos: 0,
            step_end_pos: 0,
            label: do_lbl,
            finally_depth: _.finally_stack.items.len,
        })?;
        _.parseBlockOrStatement()?;
        * = _.loop_stack.pop();

        if (!_.cur_terminated) {
            let to_cond_vals = _.snapshotLocalVals(snap_len)?;
            defer to_cond_vals.deinit();
            _.setJump(_.cur_block, cond_id, to_cond_vals.items)?;
        }

        _.restoreLocalVals(cond_vals.items);
        _.setCurrentBlock(cond_id);
        _.skipWsAndComments();
        if (_.peekKeyword("while")) {
            const wkw = _.readIdent();
            * = wkw;
        }
        * = _.matchByte('(');
        const cond = _.parseExpr()?;
        * = _.matchByte(')');
        * = _.matchByte(';');
        const cond_exit = _.cur_block;
        let after_cond_vals = _.snapshotLocalVals(snap_len)?;
        defer after_cond_vals.deinit();
        _.setBranch(cond_exit, cond, body_id, exit_id)?;
        _.setTarget0(cond_exit, body_id, after_cond_vals.items)?;
        _.setTarget1(cond_exit, exit_id, after_cond_vals.items)?;

        _.restoreLocalVals(exit_vals.items);
        _.setCurrentBlock(exit_id);
    }

    fn parseForOfBody(*_, outer_len: usize, iter_name: []const u8, pat_start: usize, pat_end: usize, is_for_in: bool, is_for_await: bool, loop_lbl: []const u8): void!anyerror {
        let arr_val = _.parseExpr()?;
        * = _.matchByte(')');
        if (!is_for_in) {
            const g = _.emitGlobalThis()?;
            const sym_ctor = _.emitPropGet(g, _.internPropKey("Symbol")?)?;
            const empty_args: [0]u32 = undefined;
            let iter_obj: u32 = wire_records.NONE;
            if (is_for_await) {
                arr_val = _.emitAwait(arr_val)?;
                const async_sym = _.emitPropGet(sym_ctor, _.internPropKey("asyncIterator")?)?;
                const async_fn = _.emitElemGet(arr_val, async_sym)?;
                const null_v = _.emitNull()?;
                const is_null = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, async_fn, null_v)?;
                const check_u_blk = _.createBlock()?;
                const use_sync_blk = _.createBlock()?;
                const use_async_blk = _.createBlock()?;
                const iter_merge_blk = _.createBlock()?;
                iter_obj = _.addBlockParam(iter_merge_blk);
                _.setBranch(_.cur_block, is_null, use_sync_blk, check_u_blk)?;
                _.setCurrentBlock(check_u_blk);
                const undef_v = _.emitUndefined()?;
                const is_undef = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, async_fn, undef_v)?;
                _.setBranch(check_u_blk, is_undef, use_sync_blk, use_async_blk)?;
                _.setCurrentBlock(use_async_blk);
                const ao = _.emitCall(async_fn, arr_val, empty_args[0..0], wire_records.NONE)?;
                const a_arg: [1]u32 = [ ao ];
                _.setJump(use_async_blk, iter_merge_blk, a_arg[0..1])?;
                _.setCurrentBlock(use_sync_blk);
                const sync_sym = _.emitPropGet(sym_ctor, _.internPropKey("iterator")?)?;
                const sync_fn = _.emitElemGet(arr_val, sync_sym)?;
                const so = _.emitCall(sync_fn, arr_val, empty_args[0..0], wire_records.NONE)?;
                const s_arg: [1]u32 = [ so ];
                _.setJump(use_sync_blk, iter_merge_blk, s_arg[0..1])?;
                _.setCurrentBlock(iter_merge_blk);
            } else {
                const iter_sym = _.emitPropGet(sym_ctor, _.internPropKey("iterator")?)?;
                const iter_fn = _.emitElemGet(arr_val, iter_sym)?;
                iter_obj = _.emitCall(iter_fn, arr_val, empty_args[0..0], wire_records.NONE)?;
            }
            const next_pk = _.internPropKey("next")?;
            const done_pk = _.internPropKey("done")?;
            const value_pk = _.internPropKey("value")?;

            const snap_len = _.locals.items.len;
            let pre_vals = _.snapshotLocalVals(snap_len)?;
            defer pre_vals.deinit();

            const pre_block = _.cur_block;
            const header_id = _.createBlock()?;
            let header_vals = std.array_list.Managed(u32).init(_.allocator);
            defer header_vals.deinit();
            let k: usize = 0;
            while (k < snap_len) : (k += 1) {
                header_vals.append(_.addBlockParam(header_id))?;
            }
            const step_id = _.createBlock()?;
            let step_vals = std.array_list.Managed(u32).init(_.allocator);
            defer step_vals.deinit();
            let sk: usize = 0;
            while (sk < snap_len) : (sk += 1) {
                step_vals.append(_.addBlockParam(step_id))?;
            }
            const exit_id = _.createBlock()?;
            let exit_vals = std.array_list.Managed(u32).init(_.allocator);
            defer exit_vals.deinit();
            let ek: usize = 0;
            while (ek < snap_len) : (ek += 1) {
                exit_vals.append(_.addBlockParam(exit_id))?;
            }

            _.setJump(pre_block, header_id, pre_vals.items)?;
            _.restoreLocalVals(header_vals.items);
            _.setCurrentBlock(header_id);
            _.emitLoopHint()?;

            const next_fn = _.emitPropGet(iter_obj, next_pk)?;
            const step_raw = _.emitCall(next_fn, iter_obj, empty_args[0..0], next_pk)?;
            const step_obj = if (is_for_await) _.emitAwait(step_raw)? else step_raw;
            const done_val = _.emitPropGet(step_obj, done_pk)?;
            const body_id = _.createBlock()?;
            _.setBranch(_.cur_block, done_val, exit_id, body_id)?;
            _.setTarget0(_.cur_block, exit_id, header_vals.items)?;

            _.setCurrentBlock(body_id);
            const raw_elem = _.emitPropGet(step_obj, value_pk)?;
            const elem_val = if (is_for_await) _.emitAwait(raw_elem)? else raw_elem;
            if (pat_end > pat_start) {
                const saved_src = _.source;
                const saved_pos = _.pos;
                _.bindDestructPattern(pat_start, pat_end, elem_val)?;
                _.source = saved_src;
                _.pos = saved_pos;
            } else {
                _.setLocal(iter_name, elem_val)?;
            }

            _.loop_stack.append(LoopContext{
                continue_block: step_id,
                break_block: exit_id,
                snap_len: snap_len,
                has_for_step: false,
                step_pos: 0,
                step_end_pos: 0,
                label: loop_lbl,
                finally_depth: _.finally_stack.items.len,
            })?;
            _.parseBlockOrStatement()?;
            * = _.loop_stack.pop();

            if (!_.cur_terminated) {
                let to_step_vals = _.snapshotLocalVals(snap_len)?;
                defer to_step_vals.deinit();
                _.setJump(_.cur_block, step_id, to_step_vals.items)?;
            }

            _.restoreLocalVals(step_vals.items);
            _.setCurrentBlock(step_id);
            let back_vals = _.snapshotLocalVals(snap_len)?;
            defer back_vals.deinit();
            _.setJump(step_id, header_id, back_vals.items)?;

            _.restoreLocalVals(exit_vals.items[0..outer_len]);
            _.setCurrentBlock(exit_id);
            return;
        }
        {
            const g = _.emitGlobalThis()?;
            const obj_pk = _.internPropKey("Object")?;
            const obj_ctor = _.emitPropGet(g, obj_pk)?;
            const keys_pk = _.internPropKey("keys")?;
            const keys_fn = _.emitPropGet(obj_ctor, keys_pk)?;
            const k_args: [1]u32 = [arr_val];
            arr_val = _.emitCall(keys_fn, obj_ctor, k_args[0..1], keys_pk)?;
        }
        const len_pk = _.internPropKey("length")?;
        const len_val = _.emitPropGet(arr_val, len_pk)?;
        const zero = _.emitInteger(0)?;

        const idx_slot = _.locals.items.len;
        _.locals.append(LocalBinding{ name: "", val_id: zero })?;
        const snap_len = _.locals.items.len;

        let pre_vals = _.snapshotLocalVals(snap_len)?;
        defer pre_vals.deinit();

        const pre_block = _.cur_block;
        const header_id = _.createBlock()?;
        let header_vals = std.array_list.Managed(u32).init(_.allocator);
        defer header_vals.deinit();
        let k: usize = 0;
        while (k < snap_len) : (k += 1) {
            header_vals.append(_.addBlockParam(header_id))?;
        }
        const step_id = _.createBlock()?;
        let step_vals = std.array_list.Managed(u32).init(_.allocator);
        defer step_vals.deinit();
        let sk: usize = 0;
        while (sk < snap_len) : (sk += 1) {
            step_vals.append(_.addBlockParam(step_id))?;
        }
        const exit_id = _.createBlock()?;
        let exit_vals = std.array_list.Managed(u32).init(_.allocator);
        defer exit_vals.deinit();
        let ek: usize = 0;
        while (ek < snap_len) : (ek += 1) {
            exit_vals.append(_.addBlockParam(exit_id))?;
        }

        _.setJump(pre_block, header_id, pre_vals.items)?;
        _.restoreLocalVals(header_vals.items);
        _.setCurrentBlock(header_id);
        _.emitLoopHint()?;

        const cur_idx = _.locals.items[idx_slot].val_id;
        const cond = _.emitBinary(wire_records.OPCODE_LESS, 0, cur_idx, len_val)?;
        const body_id = _.createBlock()?;
        _.setBranch(header_id, cond, body_id, exit_id)?;
        _.setTarget1(header_id, exit_id, header_vals.items)?;

        _.setCurrentBlock(body_id);
        const elem_val = _.emitElemGet(arr_val, cur_idx)?;
        if (pat_end > pat_start) {
            const saved_src = _.source;
            const saved_pos = _.pos;
            _.bindDestructPattern(pat_start, pat_end, elem_val)?;
            _.source = saved_src;
            _.pos = saved_pos;
        } else {
            _.setLocal(iter_name, elem_val)?;
        }

        _.loop_stack.append(LoopContext{
            continue_block: step_id,
            break_block: exit_id,
            snap_len: snap_len,
            has_for_step: false,
            step_pos: 0,
            step_end_pos: 0,
            label: loop_lbl,
            finally_depth: _.finally_stack.items.len,
        })?;
        _.parseBlockOrStatement()?;
        * = _.loop_stack.pop();

        if (!_.cur_terminated) {
            let to_step_vals = _.snapshotLocalVals(snap_len)?;
            defer to_step_vals.deinit();
            _.setJump(_.cur_block, step_id, to_step_vals.items)?;
        }

        _.restoreLocalVals(step_vals.items);
        _.setCurrentBlock(step_id);
        const step_idx = _.locals.items[idx_slot].val_id;
        const one = _.emitInteger(1)?;
        const next_idx = _.emitBinary(wire_records.OPCODE_ADD, 0, step_idx, one)?;
        _.locals.items[idx_slot].val_id = next_idx;
        let back_vals = _.snapshotLocalVals(snap_len)?;
        defer back_vals.deinit();
        _.setJump(step_id, header_id, back_vals.items)?;

        _.restoreLocalVals(exit_vals.items[0..outer_len]);
        _.setCurrentBlock(exit_id);
    }

    fn parseFor(*_): void!anyerror {
        const for_lbl = _.pending_label;
        _.pending_label = "";
        const kw = _.readIdent();
        * = kw;
        let is_for_await = false;
        _.skipWsAndComments();
        if (_.peekKeyword("await")) {
            * = _.readIdent();
            is_for_await = true;
        }
        * = _.matchByte('(');
        _.block_depth += 1;
        defer _.block_depth -= 1;

        const outer_len = _.locals.items.len;
        _.skipWsAndComments();
        if (_.peekKeyword("interface")) {
            let depth: usize = 0;
            let saw_brace = false;
            while (_.pos < _.source.len) {
                const ch = _.source[_.pos];
                if (ch == '"' || ch == '\'' || ch == '`') {
                    const q = ch;
                    _.pos += 1;
                    while (_.pos < _.source.len) {
                        const sc = _.source[_.pos];
                        _.pos += 1;
                        if (sc == '\\' && _.pos < _.source.len) {
                            _.pos += 1;
                        } else if (sc == q) {
                            break;
                        }
                    }
                    continue;
                }
                if (ch == '{') {
                    saw_brace = true;
                    depth += 1;
                    _.pos += 1;
                    continue;
                }
                if (ch == '}') {
                    if (depth > 0) depth -= 1;
                    _.pos += 1;
                    if (saw_brace && depth == 0) break;
                    continue;
                }
                _.pos += 1;
            }
            * = _.matchByte(';');
            return;
        }
        if (_.peekKeyword("type")) {
            const saved_type = _.pos;
            * = _.readIdent();
            _.skipWsAndComments();
            if (isIdentStart(_.peek())) {
                let depth: usize = 0;
                while (_.pos < _.source.len) {
                    const ch = _.source[_.pos];
                    if (ch == '"' || ch == '\'' || ch == '`') {
                        const q = ch;
                        _.pos += 1;
                        while (_.pos < _.source.len) {
                            const sc = _.source[_.pos];
                            _.pos += 1;
                            if (sc == '\\' && _.pos < _.source.len) {
                                _.pos += 1;
                            } else if (sc == q) {
                                break;
                            }
                        }
                        continue;
                    }
                    if (ch == '{' || ch == '(' || ch == '[') {
                        depth += 1;
                        _.pos += 1;
                        continue;
                    }
                    if (ch == '}' || ch == ')' || ch == ']') {
                        if (depth > 0) depth -= 1;
                        _.pos += 1;
                        continue;
                    }
                    if (ch == ';' && depth == 0) {
                        _.pos += 1;
                        break;
                    }
                    _.pos += 1;
                }
                return;
            }
            _.pos = saved_type;
        }
        if (_.peekKeyword("declare")) {
            const saved_decl = _.pos;
            * = _.readIdent();
            _.skipWsAndComments();
            const is_ambient = _.peekKeyword("const") || _.peekKeyword("let") || _.peekKeyword("var") ||
                _.peekKeyword("function") || _.peekKeyword("async") || _.peekKeyword("class") ||
                _.peekKeyword("abstract") || _.peekKeyword("interface") || _.peekKeyword("type") ||
                _.peekKeyword("namespace") || _.peekKeyword("module") || _.peekKeyword("global") ||
                _.peekKeyword("enum");
            if (is_ambient) {
                const is_block_decl = _.peekKeyword("class") || _.peekKeyword("abstract") ||
                    _.peekKeyword("interface") || _.peekKeyword("namespace") ||
                    _.peekKeyword("module") || _.peekKeyword("global") || _.peekKeyword("enum");
                let depth: usize = 0;
                while (_.pos < _.source.len) {
                    const ch = _.source[_.pos];
                    if (ch == '"' || ch == '\'' || ch == '`') {
                        const q = ch;
                        _.pos += 1;
                        while (_.pos < _.source.len) {
                            const sc = _.source[_.pos];
                            _.pos += 1;
                            if (sc == '\\' && _.pos < _.source.len) {
                                _.pos += 1;
                            } else if (sc == q) {
                                break;
                            }
                        }
                        continue;
                    }
                    if (ch == '{' || ch == '(' || ch == '[') {
                        depth += 1;
                        _.pos += 1;
                        continue;
                    }
                    if (ch == '}' || ch == ')' || ch == ']') {
                        if (depth > 0) depth -= 1;
                        _.pos += 1;
                        if (ch == '}' && depth == 0 && is_block_decl) {
                            * = _.matchByte(';');
                            break;
                        }
                        continue;
                    }
                    if (ch == ';' && depth == 0) {
                        _.pos += 1;
                        break;
                    }
                    _.pos += 1;
                }
                return;
            }
            _.pos = saved_decl;
        }

        if (_.peekKeyword("const") || _.peekKeyword("let") || _.peekKeyword("var")) {
            const for_saved = _.pos;
            const dkw = _.readIdent();
            * = dkw;
            _.skipWsAndComments();
            if (_.peek() == '[' || _.peek() == '{') {
                const pat_start = _.pos;
                const pat_end = _.skipBalancedPattern();
                _.skipWsAndComments();
                if (_.peekKeyword("of")) {
                    const okw = _.readIdent();
                    * = okw;
                    return _.parseForOfBody(outer_len, "", pat_start, pat_end, false, is_for_await, for_lbl);
                }
                if (_.peekKeyword("in")) {
                    const ikw = _.readIdent();
                    * = ikw;
                    return _.parseForOfBody(outer_len, "", pat_start, pat_end, true, false, for_lbl);
                }
            } else if (isIdentStart(_.peek())) {
                const iter_name = _.readIdent();
                _.skipWsAndComments();
                if (_.peekKeyword("of")) {
                    const okw = _.readIdent();
                    * = okw;
                    return _.parseForOfBody(outer_len, iter_name, 0, 0, false, is_for_await, for_lbl);
                }
                if (_.peekKeyword("in")) {
                    const ikw = _.readIdent();
                    * = ikw;
                    return _.parseForOfBody(outer_len, iter_name, 0, 0, true, false, for_lbl);
                }
            }
            _.pos = for_saved;
        } else if (_.peek() == '[' || _.peek() == '{') {
            const for_saved = _.pos;
            const pat_start = _.pos;
            const pat_end = _.skipBalancedPattern();
            _.skipWsAndComments();
            if (_.peekKeyword("of")) {
                const okw = _.readIdent();
                * = okw;
                return _.parseForOfBody(outer_len, "", pat_start, pat_end, false, is_for_await, for_lbl);
            }
            if (_.peekKeyword("in")) {
                const ikw = _.readIdent();
                * = ikw;
                return _.parseForOfBody(outer_len, "", pat_start, pat_end, true, false, for_lbl);
            }
            _.pos = for_saved;
        } else if (isIdentStart(_.peek())) {
            const for_saved = _.pos;
            const iter_name = _.readIdent();
            _.skipWsAndComments();
            if (_.peekKeyword("of")) {
                const okw = _.readIdent();
                * = okw;
                return _.parseForOfBody(outer_len, iter_name, 0, 0, false, is_for_await, for_lbl);
            }
            if (_.peekKeyword("in")) {
                const ikw = _.readIdent();
                * = ikw;
                return _.parseForOfBody(outer_len, iter_name, 0, 0, true, false, for_lbl);
            }
            _.pos = for_saved;
        }
        if (_.matchByte(';')) {
            // empty init
        } else if (_.peekKeyword("const") || _.peekKeyword("let") || _.peekKeyword("var")) {
            _.parseVarDecl()?;
        } else {
            * = _.parseExpr()?;
            * = _.matchByte(';');
        }

        const snap_len = _.locals.items.len;
        let pre_vals = _.snapshotLocalVals(snap_len)?;
        defer pre_vals.deinit();

        const pre_block = _.cur_block;
        const header_id = _.createBlock()?;
        let header_vals = std.array_list.Managed(u32).init(_.allocator);
        defer header_vals.deinit();
        let k: usize = 0;
        while (k < snap_len) : (k += 1) {
            header_vals.append(_.addBlockParam(header_id))?;
        }
        _.setJump(pre_block, header_id, pre_vals.items)?;
        _.restoreLocalVals(header_vals.items);
        _.setCurrentBlock(header_id);

        _.emitLoopHint()?;
        _.skipWsAndComments();
        let cond = wire_records.NONE;
        if (_.matchByte(';')) {
            cond = _.emitBoolean(true)?;
        } else {
            cond = _.parseExpr()?;
            * = _.matchByte(';');
        }

        const step_pos = _.pos;
        let depth: usize = 0;
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == '(') {
                depth += 1;
            } else if (c == ')') {
                if (depth == 0) break;
                depth -= 1;
            }
            _.pos += 1;
        }
        const step_end_pos = _.pos;
        if (_.pos < _.source.len && _.source[_.pos] == ')') {
            _.pos += 1;
        }

        const exit_id = _.createBlock()?;
        let exit_vals = std.array_list.Managed(u32).init(_.allocator);
        defer exit_vals.deinit();
        let ek: usize = 0;
        while (ek < snap_len) : (ek += 1) {
            exit_vals.append(_.addBlockParam(exit_id))?;
        }

        const cond_exit = _.cur_block;
        let cond_exit_vals = _.snapshotLocalVals(snap_len)?;
        defer cond_exit_vals.deinit();
        const body_id = _.createBlock()?;
        _.setBranch(cond_exit, cond, body_id, exit_id)?;
        _.setTarget1(cond_exit, exit_id, cond_exit_vals.items)?;
        _.setCurrentBlock(body_id);

        _.loop_stack.append(LoopContext{
            continue_block: header_id,
            break_block: exit_id,
            snap_len: snap_len,
            has_for_step: step_pos < step_end_pos,
            step_pos: step_pos,
            step_end_pos: step_end_pos,
            label: for_lbl,
            finally_depth: _.finally_stack.items.len,
        })?;
        _.parseBlockOrStatement()?;
        * = _.loop_stack.pop();

        if (!_.cur_terminated) {
            if (step_pos < step_end_pos) {
                _.parseForStep(step_pos, step_end_pos)?;
            }
            let back_vals = _.snapshotLocalVals(snap_len)?;
            defer back_vals.deinit();
            _.setJump(_.cur_block, header_id, back_vals.items)?;
        }

        _.restoreLocalVals(exit_vals.items[0..outer_len]);
        _.setCurrentBlock(exit_id);
    }

    fn emitFinallySpan(*_, body_pos: usize, body_end: usize, handler: u32): void!anyerror {
        const saved_source = _.source;
        const saved_pos = _.pos;
        const saved_handler = _.active_handler;
        _.source = _.orig_source[0..body_end];
        _.pos = body_pos;
        _.active_handler = handler;
        while (!_.atEnd() && !_.cur_terminated) {
            const before = _.pos;
            _.parseStatement()?;
            if (_.pos == before) {
                _.pos += 1;
            }
        }
        _.source = saved_source;
        _.pos = saved_pos;
        _.active_handler = saved_handler;
    }

    fn parseTry(*_): void!anyerror {
        const kw = _.readIdent();
        * = kw;

        const snap_len = _.locals.items.len;
        let before_vals = _.snapshotLocalVals(snap_len)?;
        defer before_vals.deinit();

        const prev_handler = _.active_handler;

        // Peek ahead past `try { ... }` and optional `catch (...) { ... }` to locate optional `finally { ... }`.
        const try_start_pos = _.pos;
        let has_finally = false;
        let finally_body_pos: usize = 0;
        let finally_body_end: usize = 0;
        let after_finally_pos: usize = 0;
        {
            _.skipWsAndComments();
            if (_.matchByte('{')) {
                _.skipRemainingBlock();
            }
            _.skipWsAndComments();
            if (_.peekKeyword("catch")) {
                const pckw = _.readIdent();
                * = pckw;
                _.skipWsAndComments();
                if (_.matchByte('(')) {
                    const pe = _.readIdent();
                    * = pe;
                    _.skipWsAndComments();
                    if (_.matchByte(':')) {
                        let pd: usize = 0;
                        while (!_.atEnd()) {
                            const tc = _.peek();
                            if (tc == '(') {
                                pd += 1;
                            } else if (tc == ')') {
                                if (pd == 0) break;
                                pd -= 1;
                            }
                            _.pos += 1;
                        }
                    }
                    * = _.matchByte(')');
                }
                _.skipWsAndComments();
                if (_.matchByte('{')) {
                    _.skipRemainingBlock();
                }
                _.skipWsAndComments();
            }
            if (_.peekKeyword("finally")) {
                const pfkw = _.readIdent();
                * = pfkw;
                _.skipWsAndComments();
                if (_.matchByte('{')) {
                    has_finally = true;
                    finally_body_pos = _.pos;
                    _.skipRemainingBlock();
                    finally_body_end = if (_.pos > 0 && _.source[_.pos - 1] == '}') _.pos - 1 else _.pos;
                    after_finally_pos = _.pos;
                }
            }
            _.pos = try_start_pos;
        }

        const catch_id = _.createBlock()?;
        _.blocks.items[@as(usize, catch_id)].role = wire_records.BLOCK_ROLE_CATCH_HANDLER;

        if (has_finally) {
            _.finally_stack.append(FinallyContext{
                body_pos: finally_body_pos,
                body_end: finally_body_end,
                prev_handler: prev_handler,
            })?;
        }

        _.active_handler = catch_id;
        const try_id = _.createBlock()?;
        _.setJump(_.cur_block, try_id, empty_u32_buf[0..0])?;
        _.setCurrentBlock(try_id);

        _.parseBlockOrStatement()?;
        const try_terminated = _.cur_terminated;
        const try_exit = _.cur_block;
        let try_vals = _.snapshotLocalVals(snap_len)?;
        defer try_vals.deinit();

        _.active_handler = prev_handler;
        _.skipWsAndComments();

        if (!_.peekKeyword("catch")) {
            // `try { ... } finally { ... }` (no catch clause)
            if (has_finally) {
                * = _.finally_stack.pop();
            }

            // Exception path in catch_id: run finally, then rethrow caught exception unless finally terminated.
            _.restoreLocalVals(before_vals.items);
            _.setCurrentBlock(catch_id);
            const ex_val = _.emitCatchValue()?;
            if (has_finally) {
                _.emitFinallySpan(finally_body_pos, finally_body_end, prev_handler)?;
            }
            if (!_.cur_terminated) {
                _.setThrow(_.cur_block, ex_val);
            }

            if (has_finally) {
                _.pos = after_finally_pos;
            }

            if (try_terminated) {
                _.locals.shrinkRetainingCapacity(snap_len);
                _.cur_terminated = true;
                return;
            }

            // Normal path: continue from try_exit and run finally inline.
            _.restoreLocalVals(try_vals.items);
            _.setCurrentBlock(try_exit);
            if (has_finally) {
                _.emitFinallySpan(finally_body_pos, finally_body_end, prev_handler)?;
            }
            return;
        }

        // `try { ... } catch (...) { ... }` with optional `finally { ... }`
        let finally_ex_id: u32 = wire_records.NONE;
        if (has_finally) {
            finally_ex_id = _.createBlock()?;
            _.blocks.items[@as(usize, finally_ex_id)].role = wire_records.BLOCK_ROLE_CATCH_HANDLER;
            _.active_handler = finally_ex_id;
        }

        _.restoreLocalVals(before_vals.items);
        _.setCurrentBlock(catch_id);
        const caught_val = _.emitCatchValue()?;

        const ckw = _.readIdent();
        * = ckw;
        _.skipWsAndComments();
        if (_.matchByte('(')) {
            const err_name = _.readIdent();
            _.skipWsAndComments();
            if (_.matchByte(':')) {
                let pd: usize = 0;
                while (!_.atEnd()) {
                    const tc = _.peek();
                    if (tc == '(') {
                        pd += 1;
                    } else if (tc == ')') {
                        if (pd == 0) break;
                        pd -= 1;
                    }
                    _.pos += 1;
                }
            }
            * = _.matchByte(')');
            if (err_name.len > 0) {
                _.setLocal(err_name, caught_val)?;
            }
        }
        _.parseBlockOrStatement()?;
        const catch_terminated = _.cur_terminated;
        const catch_exit = _.cur_block;
        let catch_vals = _.snapshotLocalVals(snap_len)?;
        defer catch_vals.deinit();

        _.active_handler = prev_handler;
        if (has_finally) {
            * = _.finally_stack.pop();
        }

        let norm_terminated = false;
        let norm_block: u32 = wire_records.NONE;
        let norm_vals = std.array_list.Managed(u32).init(_.allocator);
        defer norm_vals.deinit();

        if (try_terminated && catch_terminated) {
            norm_terminated = true;
        } else if (try_terminated) {
            const merge_id = _.createBlock()?;
            _.setJump(catch_exit, merge_id, empty_u32_buf[0..0])?;
            norm_block = merge_id;
            norm_vals.appendSlice(catch_vals.items)?;
        } else if (catch_terminated) {
            const merge_id = _.createBlock()?;
            _.setJump(try_exit, merge_id, empty_u32_buf[0..0])?;
            norm_block = merge_id;
            norm_vals.appendSlice(try_vals.items)?;
        } else {
            const merge_id = _.createBlock()?;
            let phi_indices = std.array_list.Managed(usize).init(_.allocator);
            defer phi_indices.deinit();
            let i: usize = 0;
            while (i < snap_len) : (i += 1) {
                if (try_vals.items[i] != catch_vals.items[i]) {
                    phi_indices.append(i)?;
                    norm_vals.append(_.addBlockParam(merge_id))?;
                } else {
                    norm_vals.append(try_vals.items[i])?;
                }
            }
            let try_args = std.array_list.Managed(u32).init(_.allocator);
            defer try_args.deinit();
            let catch_args = std.array_list.Managed(u32).init(_.allocator);
            defer catch_args.deinit();
            for (idx of phi_indices.items) {
                try_args.append(try_vals.items[idx])?;
                catch_args.append(catch_vals.items[idx])?;
            }
            _.setJump(try_exit, merge_id, try_args.items)?;
            _.setJump(catch_exit, merge_id, catch_args.items)?;
            norm_block = merge_id;
        }

        if (!has_finally) {
            if (norm_terminated) {
                _.locals.shrinkRetainingCapacity(snap_len);
                _.cur_terminated = true;
                return;
            }
            _.restoreLocalVals(norm_vals.items);
            _.setCurrentBlock(norm_block);
            return;
        }

        // Emit exception path for throws inside `catch { ... }` -> run `finally` then rethrow.
        _.restoreLocalVals(before_vals.items);
        _.setCurrentBlock(finally_ex_id);
        const catch_ex_val = _.emitCatchValue()?;
        _.emitFinallySpan(finally_body_pos, finally_body_end, prev_handler)?;
        if (!_.cur_terminated) {
            _.setThrow(_.cur_block, catch_ex_val);
        }

        _.pos = after_finally_pos;
        if (norm_terminated) {
            _.locals.shrinkRetainingCapacity(snap_len);
            _.cur_terminated = true;
            return;
        }

        _.restoreLocalVals(norm_vals.items);
        _.setCurrentBlock(norm_block);
        _.emitFinallySpan(finally_body_pos, finally_body_end, prev_handler)?;
    }

    fn parseSwitch(*_): void!anyerror {
        const kw = _.readIdent();
        * = kw;
        * = _.matchByte('(');
        const disc = _.parseExpr()?;
        * = _.matchByte(')');
        _.skipWsAndComments();
        if (!_.matchByte('{')) {
            return;
        }

        const orig_source = _.source;
        const switch_body_start = _.pos;
        let clauses = std.array_list.Managed(SwitchClause).init(_.allocator);
        defer clauses.deinit();

        let bdepth: usize = 0;
        let pdepth: usize = 0;
        let kdepth: usize = 0;
        let default_idx: usize? = null;
        while (_.pos < _.source.len) {
            _.skipWsAndComments();
            if (_.pos >= _.source.len) break;
            const c = _.source[_.pos];
            if (c == '"' || c == '\'' || c == '`') {
                const q = c;
                _.pos += 1;
                while (_.pos < _.source.len) {
                    const sc = _.source[_.pos];
                    _.pos += 1;
                    if (sc == '\\' && _.pos < _.source.len) {
                        _.pos += 1;
                    } else if (sc == q) {
                        break;
                    }
                }
                continue;
            }
            if (bdepth == 0 && pdepth == 0 && kdepth == 0) {
                if (c == '}') {
                    if (clauses.items.len > 0) {
                        clauses.items[clauses.items.len - 1].body_end = _.pos;
                    }
                    _.pos += 1;
                    break;
                }
                if (_.peekKeyword("case")) {
                    const clause_start = _.pos;
                    if (clauses.items.len > 0) {
                        clauses.items[clauses.items.len - 1].body_end = clause_start;
                    }
                    const ckw = _.readIdent();
                    * = ckw;
                    _.skipWsAndComments();
                    const test_pos = _.pos;
                    let cp: usize = 0;
                    let cb: usize = 0;
                    let ck: usize = 0;
                    while (_.pos < _.source.len) {
                        const tc = _.source[_.pos];
                        if (tc == '"' || tc == '\'' || tc == '`') {
                            const q = tc;
                            _.pos += 1;
                            while (_.pos < _.source.len) {
                                const sc = _.source[_.pos];
                                _.pos += 1;
                                if (sc == '\\' && _.pos < _.source.len) {
                                    _.pos += 1;
                                } else if (sc == q) {
                                    break;
                                }
                            }
                            continue;
                        }
                        if (tc == '(') {
                            cp += 1;
                        } else if (tc == ')' && cp > 0) {
                            cp -= 1;
                        } else if (tc == '{') {
                            cb += 1;
                        } else if (tc == '}' && cb > 0) {
                            cb -= 1;
                        } else if (tc == '[') {
                            ck += 1;
                        } else if (tc == ']' && ck > 0) {
                            ck -= 1;
                        } else if (tc == ':' && cp == 0 && cb == 0 && ck == 0) {
                            _.pos += 1;
                            break;
                        }
                        _.pos += 1;
                    }
                    clauses.append(SwitchClause{
                        is_default: false,
                        test_pos: test_pos,
                        body_pos: _.pos,
                        body_end: _.pos,
                    })?;
                    continue;
                }
                if (_.peekKeyword("default")) {
                    const clause_start = _.pos;
                    if (clauses.items.len > 0) {
                        clauses.items[clauses.items.len - 1].body_end = clause_start;
                    }
                    const dkw = _.readIdent();
                    * = dkw;
                    _.skipWsAndComments();
                    * = _.matchByte(':');
                    default_idx = clauses.items.len;
                    clauses.append(SwitchClause{
                        is_default: true,
                        test_pos: 0,
                        body_pos: _.pos,
                        body_end: _.pos,
                    })?;
                    continue;
                }
            }
            if (c == '{') {
                bdepth += 1;
            } else if (c == '}' && bdepth > 0) {
                bdepth -= 1;
            } else if (c == '(') {
                pdepth += 1;
            } else if (c == ')' && pdepth > 0) {
                pdepth -= 1;
            } else if (c == '[') {
                kdepth += 1;
            } else if (c == ']' && kdepth > 0) {
                kdepth -= 1;
            }
            _.pos += 1;
        }
        const switch_end_pos = _.pos;
        * = switch_body_start;
        if (clauses.items.len == 0) {
            _.pos = switch_end_pos;
            return;
        }

        const snap_len = _.locals.items.len;
        let entry_vals = _.snapshotLocalVals(snap_len)?;
        defer entry_vals.deinit();

        const exit_id = _.createBlock()?;
        let exit_vals = std.array_list.Managed(u32).init(_.allocator);
        defer exit_vals.deinit();
        let ek: usize = 0;
        while (ek < snap_len) : (ek += 1) {
            exit_vals.append(_.addBlockParam(exit_id))?;
        }

        let body_ids = std.array_list.Managed(u32).init(_.allocator);
        defer body_ids.deinit();
        let body_params = std.array_list.Managed(u32).init(_.allocator);
        defer body_params.deinit();
        let ci: usize = 0;
        while (ci < clauses.items.len) : (ci += 1) {
            const bid = _.createBlock()?;
            body_ids.append(bid)?;
            let pk: usize = 0;
            while (pk < snap_len) : (pk += 1) {
                body_params.append(_.addBlockParam(bid))?;
            }
        }

        // Emit chained StrictEq + Branch dispatch blocks.
        let ti: usize = 0;
        while (ti < clauses.items.len) : (ti += 1) {
            if (clauses.items[ti].is_default) continue;
            _.source = orig_source;
            _.pos = clauses.items[ti].test_pos;
            const case_val = _.parseExpr()?;
            * = _.matchByte(':');
            const eq_val = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, disc, case_val)?;
            const next_test_id = _.createBlock()?;
            _.setBranch(_.cur_block, eq_val, body_ids.items[ti], next_test_id)?;
            _.setTarget0(_.cur_block, body_ids.items[ti], entry_vals.items)?;
            _.setCurrentBlock(next_test_id);
        }
        if (didx := default_idx) {
            _.setJump(_.cur_block, body_ids.items[didx], entry_vals.items)?;
        } else {
            _.setJump(_.cur_block, exit_id, entry_vals.items)?;
        }

        let prev_continue: u32 = exit_id;
        if (_.loop_stack.items.len > 0) {
            prev_continue = _.loop_stack.items[_.loop_stack.items.len - 1].continue_block;
        }
        const sw_lbl = _.pending_label;
        _.pending_label = "";
        _.loop_stack.append(LoopContext{
            continue_block: prev_continue,
            break_block: exit_id,
            snap_len: snap_len,
            has_for_step: false,
            step_pos: 0,
            step_end_pos: 0,
            label: sw_lbl,
            finally_depth: _.finally_stack.items.len,
            is_switch: true,
        })?;

        // Emit clause bodies with fallthrough to the next clause (or exit).
        let bi: usize = 0;
        while (bi < clauses.items.len) : (bi += 1) {
            const pstart = bi * snap_len;
            _.restoreLocalVals(body_params.items[pstart..(pstart + snap_len)]);
            _.setCurrentBlock(body_ids.items[bi]);
            _.source = orig_source[0..clauses.items[bi].body_end];
            _.pos = clauses.items[bi].body_pos;
            while (!_.atEnd() && !_.cur_terminated) {
                const before = _.pos;
                _.parseStatement()?;
                if (_.pos == before) {
                    _.pos += 1;
                }
            }
            if (!_.cur_terminated) {
                let fall_vals = _.snapshotLocalVals(snap_len)?;
                defer fall_vals.deinit();
                if (bi + 1 < clauses.items.len) {
                    _.setJump(_.cur_block, body_ids.items[bi + 1], fall_vals.items)?;
                } else {
                    _.setJump(_.cur_block, exit_id, fall_vals.items)?;
                }
            }
        }

        * = _.loop_stack.pop();
        _.source = orig_source;
        _.pos = switch_end_pos;
        _.restoreLocalVals(exit_vals.items);
        _.setCurrentBlock(exit_id);
    }

    fn parseStatement(*_): void!anyerror {
        _.skipWsAndComments();
        if (_.atEnd()) return;
        if (_.matchByte(';')) return;

        if (_.peek() == '{') {
            _.parseBlockOrStatement()?;
            return;
        }

        if (_.peekKeyword("if")) {
            _.parseIf()?;
            return;
        }

        if (_.peekKeyword("while")) {
            _.parseWhile()?;
            return;
        }

        if (_.peekKeyword("do")) {
            _.parseDoWhile()?;
            return;
        }

        if (_.peekKeyword("for")) {
            _.parseFor()?;
            return;
        }

        if (_.peekKeyword("try")) {
            _.parseTry()?;
            return;
        }

        if (_.peekKeyword("switch")) {
            _.parseSwitch()?;
            return;
        }

        if (_.peekKeyword("break")) {
            const kw = _.readIdent();
            * = kw;
            let target_lbl: []const u8 = "";
            const before_lbl = _.pos;
            while (_.pos < _.source.len && (_.source[_.pos] == ' ' || _.source[_.pos] == '\t')) : (_.pos += 1) {}
            if (isIdentStart(_.peek())) {
                target_lbl = _.readIdent();
            } else {
                _.pos = before_lbl;
            }
            * = _.matchByte(';');
            if (_.loop_stack.items.len > 0) {
                let found_idx: usize? = null;
                let li = _.loop_stack.items.len;
                while (li > 0) {
                    li -= 1;
                    if (target_lbl.len == 0 || std.mem.eql(u8, _.loop_stack.items[li].label, target_lbl)) {
                        found_idx = li;
                        break;
                    }
                }
                if (fidx := found_idx) {
                    const ctx = _.loop_stack.items[fidx];
                    if (_.finally_stack.items.len > ctx.finally_depth) {
                        const saved_flen = _.finally_stack.items.len;
                        let fi = saved_flen;
                        while (fi > ctx.finally_depth) {
                            fi -= 1;
                            const fctx = _.finally_stack.items[fi];
                            _.finally_stack.items.len = fi;
                            _.emitFinallySpan(fctx.body_pos, fctx.body_end, fctx.prev_handler)?;
                        }
                        _.finally_stack.items.len = saved_flen;
                    }
                    if (!_.cur_terminated) {
                        let break_vals = _.snapshotLocalVals(ctx.snap_len)?;
                        defer break_vals.deinit();
                        _.setJump(_.cur_block, ctx.break_block, break_vals.items)?;
                    }
                }
            }
            return;
        }

        if (_.peekKeyword("continue")) {
            const kw = _.readIdent();
            * = kw;
            let target_lbl: []const u8 = "";
            const before_lbl = _.pos;
            while (_.pos < _.source.len && (_.source[_.pos] == ' ' || _.source[_.pos] == '\t')) : (_.pos += 1) {}
            if (isIdentStart(_.peek())) {
                target_lbl = _.readIdent();
            } else {
                _.pos = before_lbl;
            }
            * = _.matchByte(';');
            if (_.loop_stack.items.len > 0) {
                let found_idx: usize? = null;
                let li = _.loop_stack.items.len;
                while (li > 0) {
                    li -= 1;
                    const cand = _.loop_stack.items[li];
                    if (cand.continue_block == wire_records.NONE || cand.is_switch) continue;
                    if (target_lbl.len == 0 || std.mem.eql(u8, cand.label, target_lbl)) {
                        found_idx = li;
                        break;
                    }
                }
                if (fidx := found_idx) {
                    const ctx = _.loop_stack.items[fidx];
                    if (_.finally_stack.items.len > ctx.finally_depth) {
                        const saved_flen = _.finally_stack.items.len;
                        let fi = saved_flen;
                        while (fi > ctx.finally_depth) {
                            fi -= 1;
                            const fctx = _.finally_stack.items[fi];
                            _.finally_stack.items.len = fi;
                            _.emitFinallySpan(fctx.body_pos, fctx.body_end, fctx.prev_handler)?;
                        }
                        _.finally_stack.items.len = saved_flen;
                    }
                    if (!_.cur_terminated) {
                        if (ctx.has_for_step) {
                            _.parseForStep(ctx.step_pos, ctx.step_end_pos)?;
                        }
                        let cont_vals = _.snapshotLocalVals(ctx.snap_len)?;
                        defer cont_vals.deinit();
                        _.setJump(_.cur_block, ctx.continue_block, cont_vals.items)?;
                    }
                }
            }
            return;
        }

        if (_.peekKeyword("throw")) {
            const kw = _.readIdent();
            * = kw;
            const val = _.parseExpr()?;
            * = _.matchByte(';');
            _.setThrow(_.cur_block, val);
            return;
        }

        if (_.peekKeyword("interface")) {
            let depth: usize = 0;
            let saw_brace = false;
            while (_.pos < _.source.len) {
                const ch = _.source[_.pos];
                if (ch == '"' || ch == '\'' || ch == '`') {
                    const q = ch;
                    _.pos += 1;
                    while (_.pos < _.source.len) {
                        const sc = _.source[_.pos];
                        _.pos += 1;
                        if (sc == '\\' && _.pos < _.source.len) {
                            _.pos += 1;
                        } else if (sc == q) {
                            break;
                        }
                    }
                    continue;
                }
                if (ch == '{') {
                    saw_brace = true;
                    depth += 1;
                    _.pos += 1;
                    continue;
                }
                if (ch == '}') {
                    if (depth > 0) depth -= 1;
                    _.pos += 1;
                    if (saw_brace && depth == 0) break;
                    continue;
                }
                _.pos += 1;
            }
            * = _.matchByte(';');
            return;
        }
        if (_.peekKeyword("type")) {
            const saved_type = _.pos;
            * = _.readIdent();
            _.skipWsAndComments();
            if (isIdentStart(_.peek())) {
                let depth: usize = 0;
                while (_.pos < _.source.len) {
                    const ch = _.source[_.pos];
                    if (ch == '"' || ch == '\'' || ch == '`') {
                        const q = ch;
                        _.pos += 1;
                        while (_.pos < _.source.len) {
                            const sc = _.source[_.pos];
                            _.pos += 1;
                            if (sc == '\\' && _.pos < _.source.len) {
                                _.pos += 1;
                            } else if (sc == q) {
                                break;
                            }
                        }
                        continue;
                    }
                    if (ch == '{' || ch == '(' || ch == '[') {
                        depth += 1;
                        _.pos += 1;
                        continue;
                    }
                    if (ch == '}' || ch == ')' || ch == ']') {
                        if (depth > 0) depth -= 1;
                        _.pos += 1;
                        continue;
                    }
                    if (ch == ';' && depth == 0) {
                        _.pos += 1;
                        break;
                    }
                    _.pos += 1;
                }
                return;
            }
            _.pos = saved_type;
        }
        if (_.peekKeyword("declare")) {
            const saved_decl = _.pos;
            * = _.readIdent();
            _.skipWsAndComments();
            const is_ambient = _.peekKeyword("const") || _.peekKeyword("let") || _.peekKeyword("var") ||
                _.peekKeyword("function") || _.peekKeyword("async") || _.peekKeyword("class") ||
                _.peekKeyword("abstract") || _.peekKeyword("interface") || _.peekKeyword("type") ||
                _.peekKeyword("namespace") || _.peekKeyword("module") || _.peekKeyword("global") ||
                _.peekKeyword("enum");
            if (is_ambient) {
                const is_block_decl = _.peekKeyword("class") || _.peekKeyword("abstract") ||
                    _.peekKeyword("interface") || _.peekKeyword("namespace") ||
                    _.peekKeyword("module") || _.peekKeyword("global") || _.peekKeyword("enum");
                let depth: usize = 0;
                while (_.pos < _.source.len) {
                    const ch = _.source[_.pos];
                    if (ch == '"' || ch == '\'' || ch == '`') {
                        const q = ch;
                        _.pos += 1;
                        while (_.pos < _.source.len) {
                            const sc = _.source[_.pos];
                            _.pos += 1;
                            if (sc == '\\' && _.pos < _.source.len) {
                                _.pos += 1;
                            } else if (sc == q) {
                                break;
                            }
                        }
                        continue;
                    }
                    if (ch == '{' || ch == '(' || ch == '[') {
                        depth += 1;
                        _.pos += 1;
                        continue;
                    }
                    if (ch == '}' || ch == ')' || ch == ']') {
                        if (depth > 0) depth -= 1;
                        _.pos += 1;
                        if (ch == '}' && depth == 0 && is_block_decl) {
                            * = _.matchByte(';');
                            break;
                        }
                        continue;
                    }
                    if (ch == ';' && depth == 0) {
                        _.pos += 1;
                        break;
                    }
                    _.pos += 1;
                }
                return;
            }
            _.pos = saved_decl;
        }

        if (_.peekKeyword("const") || _.peekKeyword("let") || _.peekKeyword("var")) {
            _.parseVarDecl()?;
            return;
        }

        if (_.peekKeyword("return")) {
            const kw = _.readIdent();
            * = kw;
            _.skipWsAndComments();
            let ret_val: u32 = 0;
            if (_.atEnd() || _.peek() == ';' || _.peek() == '}') {
                * = _.matchByte(';');
                ret_val = _.emitUndefined()?;
            } else {
                ret_val = _.parseExpr()?;
                while (_.matchByte(',')) {
                    ret_val = _.parseExpr()?;
                }
                * = _.matchByte(';');
            }
            if (_.finally_stack.items.len > 0) {
                const saved_flen = _.finally_stack.items.len;
                let fi = saved_flen;
                while (fi > 0 && !_.cur_terminated) {
                    fi -= 1;
                    const fctx = _.finally_stack.items[fi];
                    _.finally_stack.items.len = fi;
                    _.emitFinallySpan(fctx.body_pos, fctx.body_end, fctx.prev_handler)?;
                }
                _.finally_stack.items.len = saved_flen;
            }
            if (!_.cur_terminated) {
                _.setReturn(_.cur_block, ret_val);
            }
            return;
        }

        if (_.peekKeyword("abstract")) {
            const saved_abs = _.pos;
            * = _.readIdent();
            _.skipWsAndComments();
            if (_.peekKeyword("class")) {
                * = _.readIdent();
                * = _.parseClass(false, saved_abs)?;
                return;
            }
            _.pos = saved_abs;
        }

        if (_.peekKeyword("class")) {
            const cls_start = _.pos;
            const kw = _.readIdent();
            * = kw;
            * = _.parseClass(false, cls_start)?;
            return;
        }

        // Skip hoisted top-level function declarations; lower nested function declarations as closures.
        if (_.peekKeyword("async")) {
            const saved_a = _.pos;
            * = _.readIdent();
            _.skipWsAndComments();
            if (_.peekKeyword("function")) {
                if (_.in_module_body && _.block_depth == 0) {
                    _.skipFuncDecl();
                    return;
                }
                * = _.readIdent();
                _.skipWsAndComments();
                const is_gen = _.matchByte('*');
                _.skipWsAndComments();
                const fn_name = if (isIdentStart(_.peek())) _.readIdent() else "";
                const display_name = if (fn_name.len > 0) fn_name else "<anonymous>";
                const fn_id = _.parseFuncDefWithName(display_name, !is_gen, saved_a)?;
                if (is_gen) {
                    _.functions.items[@as(usize, fn_id - 1)].is_generator = true;
                }
                const cls = _.emitClosureForFn(fn_id, false)?;
                if (fn_name.len > 0) _.declareVar(fn_name, cls)?;
                return;
            }
            _.pos = saved_a;
        }
        if (_.peekKeyword("function")) {
            if (_.in_module_body && _.block_depth == 0) {
                _.skipFuncDecl();
                return;
            }
            const fn_stmt_start = _.pos;
            * = _.readIdent();
            _.skipWsAndComments();
            const is_gen = _.matchByte('*');
            _.skipWsAndComments();
            const fn_name = if (isIdentStart(_.peek())) _.readIdent() else "";
            const display_name = if (fn_name.len > 0) fn_name else "<anonymous>";
            const fn_id = _.parseFuncDefWithName(display_name, false, fn_stmt_start)?;
            if (is_gen) {
                _.functions.items[@as(usize, fn_id - 1)].is_generator = true;
            }
            const cls = _.emitClosureForFn(fn_id, false)?;
            if (fn_name.len > 0) _.declareVar(fn_name, cls)?;
            return;
        }

        // Handle top-level ESM export / import stripping.
        if (_.peekKeyword("export")) {
            const kw = _.readIdent();
            * = kw;
            _.skipWsAndComments();
            if (_.peekKeyword("default")) {
                const dkw = _.readIdent();
                * = dkw;
                _.skipWsAndComments();
                const saved_def = _.pos;
                let is_async_def = false;
                if (_.peekKeyword("async")) {
                    * = _.readIdent();
                    _.skipWsAndComments();
                    if (_.peekKeyword("function")) {
                        is_async_def = true;
                    } else {
                        _.pos = saved_def;
                    }
                }
                if (_.peekKeyword("function")) {
                    const saved_fn = _.pos;
                    const fkw = _.readIdent();
                    * = fkw;
                    _.skipWsAndComments();
                    const has_fn_name = isIdentStart(_.peek());
                    _.pos = saved_fn;
                    if (has_fn_name) {
                        const saved_fn2 = _.pos;
                        * = _.readIdent();
                        _.skipWsAndComments();
                        const fn_name = _.readIdent();
                        _.pos = saved_fn2;
                        if (fn_name.len > 0) {
                            if (fidx := _.findFunction(fn_name)) {
                                const cls = _.emitNewClosure(_.functions.items[fidx].fn_id)?;
                                _.bindModuleVar(fn_name, cls)?;
                                _.emitExportProp("default", cls)?;
                            }
                        }
                        _.skipFuncDecl();
                    } else {
                        const fkw2 = _.readIdent();
                        * = fkw2;
                        const fn_val = _.parseFunctionExpr(is_async_def, saved_def)?;
                        _.emitExportProp("default", fn_val)?;
                        * = _.matchByte(';');
                    }
                    return;
                }
                if (_.peekKeyword("abstract")) {
                    const saved_abs = _.pos;
                    * = _.readIdent();
                    _.skipWsAndComments();
                    if (_.peekKeyword("class")) {
                        * = _.readIdent();
                        const cls_val = _.parseClass(false, saved_abs)?;
                        _.emitExportProp("default", cls_val)?;
                        return;
                    }
                    _.pos = saved_abs;
                }
                if (_.peekKeyword("class")) {
                    const cls_start = _.pos;
                    const ckw = _.readIdent();
                    * = ckw;
                    const cls_val = _.parseClass(false, cls_start)?;
                    _.emitExportProp("default", cls_val)?;
                    return;
                }
                const def_val = _.parseExpr()?;
                _.emitExportProp("default", def_val)?;
                * = _.matchByte(';');
                return;
            }
            if (_.peekKeyword("type")) {
                const saved_et = _.pos;
                * = _.readIdent();
                _.skipWsAndComments();
                if (_.peek() == '{' || _.peek() == '*') {
                    let depth: usize = 0;
                    while (_.pos < _.source.len) {
                        const ch = _.source[_.pos];
                        if (ch == '{') {
                            depth += 1;
                            _.pos += 1;
                            continue;
                        }
                        if (ch == '}') {
                            if (depth > 0) depth -= 1;
                            _.pos += 1;
                            continue;
                        }
                        if (ch == ';' && depth == 0) {
                            _.pos += 1;
                            break;
                        }
                        _.pos += 1;
                    }
                    return;
                }
                _.pos = saved_et;
            }
            if (_.peek() == '{' || _.peek() == '*') {
                let is_star = false;
                let star_alias: []const u8 = "";
                let exp_locals = std.array_list.Managed([]const u8).init(_.allocator);
                defer exp_locals.deinit();
                let exp_names = std.array_list.Managed([]const u8).init(_.allocator);
                defer exp_names.deinit();
                if (_.matchByte('*')) {
                    is_star = true;
                    _.skipWsAndComments();
                    if (_.peekKeyword("as")) {
                        * = _.readIdent();
                        _.skipWsAndComments();
                        star_alias = _.readIdent();
                        _.skipWsAndComments();
                    }
                } else if (_.matchByte('{')) {
                    while (true) {
                        _.skipWsAndComments();
                        if (_.atEnd() || _.matchByte('}')) break;
                        const loc = _.readIdent();
                        if (loc.len == 0) break;
                        _.skipWsAndComments();
                        let exp_n = loc;
                        if (_.peekKeyword("as")) {
                            * = _.readIdent();
                            _.skipWsAndComments();
                            const alias = _.readIdent();
                            if (alias.len > 0) exp_n = alias;
                            _.skipWsAndComments();
                        }
                        exp_locals.append(loc)?;
                        exp_names.append(exp_n)?;
                        * = _.matchByte(',');
                    }
                    _.skipWsAndComments();
                }
                let re_spec: []const u8 = "";
                if (_.peekKeyword("from")) {
                    * = _.readIdent();
                    _.skipWsAndComments();
                    if (_.peek() == '"' || _.peek() == '\'') {
                        const q = _.peek();
                        _.pos += 1;
                        const s_start = _.pos;
                        while (_.pos < _.source.len && _.source[_.pos] != q) : (_.pos += 1) {}
                        re_spec = _.source[s_start.._.pos];
                        if (_.pos < _.source.len) _.pos += 1;
                    }
                }
                const re_imp_type = _.consumeImportAttributesType();
                if (re_spec.len > 0) {
                    const is_rel = std.mem.startsWith(u8, re_spec, "./") || std.mem.startsWith(u8, re_spec, "../");
                    if (_.runs_tests && std.mem.eql(u8, re_imp_type, "html") && !endsWithHtmlExt(re_spec)) {
                        _.emitThrowPageNotNamedAsOne()?;
                        return;
                    }
                    const src_obj = if (!_.runs_tests)
                        _.addDepAndGetStaticExports(re_spec)?
                    else if (is_rel)
                        _.emitAwait(_.emitImportDynamic(_.emitString(re_spec)?, _.emitImportAttrOptions(re_imp_type)?)?)?
                    else
                        _.emitRequireDynamic(_.emitString(re_spec)?)?;
                    if (is_star) {
                        if (star_alias.len > 0) {
                            _.emitExportProp(star_alias, src_obj)?;
                        } else if (_.mod_exports_val != wire_records.NONE) {
                            const empty_u32: [0]u32 = undefined;
                            * = _.emitCopyDataProperties(_.mod_exports_val, src_obj, empty_u32[0..0], empty_u32[0..0])?;
                        }
                    } else {
                        const re_dep_idx = if (!_.runs_tests) _.ensureDepIdx(re_spec) else null;
                        let ei: usize = 0;
                        while (ei < exp_locals.items.len) : (ei += 1) {
                            const pk = _.internPropKey(exp_locals.items[ei])?;
                            const pv = _.emitPropGet(src_obj, pk)?;
                            if (dep_idx := re_dep_idx) {
                                if (_.mod_exports_val != wire_records.NONE && exp_names.items[ei].len > 0) {
                                    const exp_pk = _.internPropKey(exp_names.items[ei])?;
                                    * = _.emitPropSet(_.mod_exports_val, exp_pk, 0, pv)?;
                                    _.ensureReexport(exp_names.items[ei], dep_idx, exp_locals.items[ei])?;
                                }
                            } else {
                                _.emitExportProp(exp_names.items[ei], pv)?;
                            }
                        }
                    }
                } else {
                    let ei: usize = 0;
                    while (ei < exp_locals.items.len) : (ei += 1) {
                        const loc_name = exp_locals.items[ei];
                        const lv = if (l := _.emitReadLocal(loc_name)?)
                            l
                        else if (slot_pk := _.findModuleBinding(loc_name))
                            _.emitPropGet(_.emitGlobalThis()?, slot_pk)?
                        else if (fidx := _.findFunction(loc_name))
                            if (_.functions.items[fidx].slot_pk != wire_records.NONE)
                                _.emitPropGet(_.emitGlobalThis()?, _.functions.items[fidx].slot_pk)?
                            else
                                _.emitNewClosure(_.functions.items[fidx].fn_id)?
                        else
                            _.emitPropGet(_.emitGlobalThis()?, _.internPropKey(loc_name)?)?;
                        _.emitExportProp(exp_names.items[ei], lv)?;
                    }
                }
                return;
            }
            const saved_exp_fn = _.pos;
            if (_.peekKeyword("async")) {
                * = _.readIdent();
                _.skipWsAndComments();
                if (!_.peekKeyword("function")) {
                    _.pos = saved_exp_fn;
                }
            }
            if (_.peekKeyword("function")) {
                const saved_fn = _.pos;
                const fkw = _.readIdent();
                * = fkw;
                _.skipWsAndComments();
                const fn_name = _.readIdent();
                _.pos = saved_fn;
                if (fn_name.len > 0) {
                    if (fidx := _.findFunction(fn_name)) {
                        const f_slot_pk = _.functions.items[fidx].slot_pk;
                        const cls = if (f_slot_pk != wire_records.NONE)
                            _.emitPropGet(_.emitGlobalThis()?, f_slot_pk)?
                        else
                            _.emitNewClosure(_.functions.items[fidx].fn_id)?;
                        _.bindModuleVar(fn_name, cls)?;
                        _.emitExportProp(fn_name, cls)?;
                    }
                }
                _.skipFuncDecl();
                return;
            }
            _.in_export = true;
            defer _.in_export = false;
            _.parseStatement()?;
            return;
        }

        if (_.peekKeyword("import")) {
            const saved_imp = _.pos;
            const ikw = _.readIdent();
            * = ikw;
            _.skipWsAndComments();
            if (_.peek() != '(' && _.peek() != '.') {
                let def_local: []const u8 = "";
                let ns_local: []const u8 = "";
                let named_imported = std.array_list.Managed([]const u8).init(_.allocator);
                defer named_imported.deinit();
                let named_local = std.array_list.Managed([]const u8).init(_.allocator);
                defer named_local.deinit();
                if (isIdentStart(_.peek())) {
                    def_local = _.readIdent();
                    _.skipWsAndComments();
                    * = _.matchByte(',');
                    _.skipWsAndComments();
                }
                if (_.matchByte('*')) {
                    _.skipWsAndComments();
                    if (_.peekKeyword("as")) {
                        * = _.readIdent();
                        _.skipWsAndComments();
                        ns_local = _.readIdent();
                        _.skipWsAndComments();
                    }
                }
                if (_.matchByte('{')) {
                    while (true) {
                        _.skipWsAndComments();
                        if (_.atEnd() || _.matchByte('}')) break;
                        const imported = _.readIdent();
                        if (imported.len == 0) break;
                        _.skipWsAndComments();
                        let local = imported;
                        if (_.peekKeyword("as")) {
                            * = _.readIdent();
                            _.skipWsAndComments();
                            const alias = _.readIdent();
                            if (alias.len > 0) local = alias;
                            _.skipWsAndComments();
                        }
                        named_imported.append(imported)?;
                        named_local.append(local)?;
                        * = _.matchByte(',');
                    }
                    _.skipWsAndComments();
                }
                let spec: []const u8 = "";
                if (_.peekKeyword("from")) {
                    * = _.readIdent();
                    _.skipWsAndComments();
                }
                if (_.peek() == '"' || _.peek() == '\'') {
                    const q = _.peek();
                    _.pos += 1;
                    const s_start = _.pos;
                    while (_.pos < _.source.len && _.source[_.pos] != q) : (_.pos += 1) {}
                    spec = _.source[s_start.._.pos];
                    if (_.pos < _.source.len) _.pos += 1;
                }
                const imp_type = _.consumeImportAttributesType();
                if (_.runs_tests && std.mem.eql(u8, imp_type, "html") && !endsWithHtmlExt(spec)) {
                    _.emitThrowPageNotNamedAsOne()?;
                    return;
                }
                if (spec.len > 0) {
                    if (!_.runs_tests && def_local.len == 0 && ns_local.len == 0 && named_imported.items.len == 0) {
                        if (_.ensureDepIdx(spec) == null) {
                            * = _.emitRequireDynamic(_.emitString(spec)?)?;
                        }
                        return;
                    }
                    const mod_obj = if (_.runs_tests)
                        _.emitAwait(_.emitImportDynamic(_.emitString(spec)?, _.emitImportAttrOptions(imp_type)?)?)?
                    else
                        _.addDepAndGetStaticExports(spec)?;
                    let ns_key = std.array_list.Managed(u8).init(_.allocator);
                    defer ns_key.deinit();
                    ns_key.appendSlice("__bun_aot_imp_")?;
                    ns_key.appendSlice(_.mod_hash[0..16])?;
                    ns_key.append('_')?;
                    let cnt_buf: [16]u8 = undefined;
                    const cnt_s = std.fmt.bufPrint(cnt_buf[0..16], "{d}", .{_.import_ns_counter}) catch "0";
                    _.import_ns_counter += 1;
                    ns_key.appendSlice(cnt_s)?;
                    const ns_slot_pk = _.internPropKey(ns_key.items)?;
                    const g_imp = _.emitGlobalThis()?;
                    * = _.emitPropSet(g_imp, ns_slot_pk, 0, mod_obj)?;
                    if (ns_local.len > 0) {
                        _.bindModuleVar(ns_local, mod_obj)?;
                    }
                    if (def_local.len > 0) {
                        const def_pk = _.internPropKey("default")?;
                        _.bindImportLive(def_local, ns_slot_pk, def_pk, !_.runs_tests)?;
                    }
                    let ni: usize = 0;
                    while (ni < named_imported.items.len) : (ni += 1) {
                        const pk = _.internPropKey(named_imported.items[ni])?;
                        _.bindImportLive(named_local.items[ni], ns_slot_pk, pk, false)?;
                    }
                }
                return;
            }
            _.pos = saved_imp;
        }

        // Labeled statements: `label: { ... }` or `label: for/while/do/switch ...`
        if (isIdentStart(_.peek())) {
            const saved_lbl = _.pos;
            const lbl = _.readIdent();
            _.skipWsAndComments();
            if (_.peek() == ':' && _.peekAt(1) != ':') {
                _.pos += 1;
                _.skipWsAndComments();
                if (_.peek() == '{') {
                    const snap_len = _.locals.items.len;
                    const exit_id = _.createBlock()?;
                    let exit_vals = std.array_list.Managed(u32).init(_.allocator);
                    defer exit_vals.deinit();
                    let ek: usize = 0;
                    while (ek < snap_len) : (ek += 1) {
                        exit_vals.append(_.addBlockParam(exit_id))?;
                    }
                    _.loop_stack.append(LoopContext{
                        continue_block: wire_records.NONE,
                        break_block: exit_id,
                        snap_len: snap_len,
                        has_for_step: false,
                        step_pos: 0,
                        step_end_pos: 0,
                        label: lbl,
                        finally_depth: _.finally_stack.items.len,
                    })?;
                    _.parseBlockOrStatement()?;
                    * = _.loop_stack.pop();
                    if (!_.cur_terminated) {
                        let end_vals = _.snapshotLocalVals(snap_len)?;
                        defer end_vals.deinit();
                        _.setJump(_.cur_block, exit_id, end_vals.items)?;
                    }
                    _.restoreLocalVals(exit_vals.items);
                    _.setCurrentBlock(exit_id);
                    return;
                }
                _.pending_label = lbl;
                _.parseStatement()?;
                _.pending_label = "";
                return;
            }
            _.pos = saved_lbl;
        }

        let expr_val = _.parseExpr()?;
        while (_.matchByte(',')) {
            expr_val = _.parseExpr()?;
        }
        * = expr_val;
        * = _.matchByte(';');
    }

    static fn endsWithHtmlExt(spec: []const u8): bool {
        let end = spec.len;
        let i: usize = 0;
        while (i < spec.len) : (i += 1) {
            if (spec[i] == '?' || spec[i] == '#') {
                end = i;
                break;
            }
        }
        const path = spec[0..end];
        if (path.len >= 5 && std.ascii.eqlIgnoreCase(path[path.len - 5..path.len], ".html")) return true;
        if (path.len >= 4 && std.ascii.eqlIgnoreCase(path[path.len - 4..path.len], ".htm")) return true;
        return false;
    }

    fn emitThrowPageNotNamedAsOne(*_)! {
        const g = _.emitGlobalThis()?;
        const err_pk = _.internPropKey("Error")?;
        const err_ctor = _.emitPropGet(g, err_pk)?;
        const msg = _.emitString("bun test --aot imports an HTML page only from a file that is named as one, like page.html")?;
        const args: [1]u32 = [ msg ];
        const err_val = _.emitConstruct(err_ctor, args[0..1])?;
        _.setThrow(_.cur_block, err_val);
    }

    fn emitImportAttrOptions(*_, import_type: []const u8): u32! {
        if (import_type.len == 0) return wire_records.NONE;
        const inner = _.emitNewDictionary()?;
        const type_pk = _.internPropKey("type")?;
        const type_val = _.emitString(import_type)?;
        * = _.emitPropDefine(inner, type_pk, type_val)?;
        const outer = _.emitNewDictionary()?;
        const with_pk = _.internPropKey("with")?;
        * = _.emitPropDefine(outer, with_pk, inner)?;
        return outer;
    }

    fn consumeImportAttributesType(*_): []const u8 {
        let found_type: []const u8 = "";
        _.skipWsAndComments();
        if (_.peekKeyword("with") || _.peekKeyword("assert")) {
            * = _.readIdent();
            _.skipWsAndComments();
            if (_.matchByte('{')) {
                while (_.pos < _.source.len) {
                    _.skipWsAndComments();
                    if (_.matchByte('}')) break;
                    let key: []const u8 = "";
                    const kq = _.peek();
                    if (kq == '"' || kq == '\'') {
                        _.pos += 1;
                        const ks = _.pos;
                        while (_.pos < _.source.len && _.source[_.pos] != kq) : (_.pos += 1) {}
                        key = _.source[ks.._.pos];
                        if (_.pos < _.source.len) _.pos += 1;
                    } else {
                        key = _.readIdent();
                    }
                    _.skipWsAndComments();
                    if (!_.matchByte(':')) break;
                    _.skipWsAndComments();
                    let val: []const u8 = "";
                    const vq = _.peek();
                    if (vq == '"' || vq == '\'') {
                        _.pos += 1;
                        const vs = _.pos;
                        while (_.pos < _.source.len && _.source[_.pos] != vq) : (_.pos += 1) {}
                        val = _.source[vs.._.pos];
                        if (_.pos < _.source.len) _.pos += 1;
                    } else {
                        val = _.readIdent();
                    }
                    if (std.mem.eql(u8, key, "type") && val.len > 0) {
                        found_type = val;
                    }
                    _.skipWsAndComments();
                    * = _.matchByte(',');
                }
            }
        }
        _.skipImportOrExportClause();
        return found_type;
    }

    fn skipImportOrExportClause(*_) {
        let bdepth: usize = 0;
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == '\'' || c == '"' || c == '`') {
                const quote = c;
                _.pos += 1;
                while (_.pos < _.source.len) {
                    const sc = _.source[_.pos];
                    _.pos += 1;
                    if (sc == '\\' && _.pos < _.source.len) {
                        _.pos += 1;
                    } else if (sc == quote) {
                        break;
                    }
                }
                continue;
            }
            if (c == '{') {
                bdepth += 1;
            } else if (c == '}') {
                if (bdepth > 0) bdepth -= 1;
            } else if (c == ';' && bdepth == 0) {
                _.pos += 1;
                return;
            } else if (c == '\n' && bdepth == 0) {
                _.pos += 1;
                return;
            }
            _.pos += 1;
        }
    }

    fn skipFuncDecl(*_) {
        const kw = _.readIdent();
        * = kw;
        _.skipWsAndComments();
        * = _.matchByte('*');
        _.skipWsAndComments();
        const name = _.readIdent();
        * = name;
        _.skipWsAndComments();
        if (_.matchByte('(')) {
            let pdepth: usize = 1;
            while (_.pos < _.source.len && pdepth > 0) {
                const c = _.source[_.pos];
                if (c == '(') {
                    pdepth += 1;
                } else if (c == ')') {
                    pdepth -= 1;
                }
                _.pos += 1;
            }
        }
        _.skipWsAndComments();
        if (_.peek() == ':') {
            while (_.pos < _.source.len && _.source[_.pos] != '{') {
                _.pos += 1;
            }
        }
        if (_.matchByte('{')) {
            _.skipRemainingBlock();
        }
    }

    fn hoistFunctionDecl(*_, is_async: bool, decl_start: usize)! {
        const kw = _.readIdent();
        * = kw;
        _.skipWsAndComments();
        const is_gen = _.matchByte('*');
        _.skipWsAndComments();
        const name = _.readIdent();
        if (name.len == 0) {
            return;
        }
        _.skipWsAndComments();
        if (!_.matchByte('(')) {
            return;
        }
        const params_pos = _.pos;
        let param_count: u32 = 0;
        let saw_param_token = false;
        let pdepth: usize = 1;
        while (_.pos < _.source.len && pdepth > 0) {
            const c = _.source[_.pos];
            if (c == '(') {
                pdepth += 1;
            } else if (c == ')') {
                pdepth -= 1;
                if (pdepth == 0) {
                    if (saw_param_token) {
                        param_count += 1;
                    }
                    _.pos += 1;
                    break;
                }
            } else if (pdepth == 1 && c == ',') {
                if (saw_param_token) {
                    param_count += 1;
                    saw_param_token = false;
                }
            } else if (pdepth == 1 && c != ' ' && c != '\t' && c != '\r' && c != '\n') {
                saw_param_token = true;
            }
            _.pos += 1;
        }
        _.skipWsAndComments();
        if (_.peek() == ':') {
            while (_.pos < _.source.len && _.source[_.pos] != '{') {
                _.pos += 1;
            }
        }
        if (!_.matchByte('{')) {
            return;
        }
        const body_pos = _.pos;
        _.skipRemainingBlock();
        const body_end = if (_.pos > 0 && _.source[_.pos - 1] == '}') _.pos - 1 else _.pos;

        const name_sid = _.internString(name)?;
        const fn_id = @as(u32, @intCast(1 + _.functions.items.len));
        const params_first = _.declared_type_count;
        _.declared_type_count += param_count;
        _.functions.append(FuncDef{
            name: name,
            name_str_id: name_sid,
            fn_id: fn_id,
            param_count: param_count,
            params_first: params_first,
            code_start: 0,
            code_count: 0,
            block_count: 0,
            value_count: 0,
            decl_params_pos: params_pos,
            decl_body_pos: body_pos,
            decl_body_end: body_end,
            is_expr_body: false,
            super_base_start: 0,
            super_base_end: 0,
            is_default_derived_ctor: false,
            ctor_fields_start: 0,
            ctor_fields_count: 0,
            is_async: is_async,
            is_generator: is_gen,
        })?;
        _.setFuncSourceSpan(fn_id, decl_start, _.pos);
        if (name.len > 0 && !_.function_map.contains(name)) {
            _.function_map.put(_.allocator, name, _.functions.items.len - 1)?;
        }
    }

    fn clearBlocks(*_) {
        let bi: usize = 0;
        while (bi < _.blocks.items.len) : (bi += 1) {
            _.blocks.items[bi].~init();
        }
        _.blocks.clearRetainingCapacity();
    }

    fn flattenCurrentBlocks(*_): u32! {
        const code_start = _.code.items.len;
        const n = _.blocks.items.len;
        if (n == 0) {
            _.block_count = 0;
            return 0;
        }

        // Compute reachable blocks in reverse postorder (RPO) from block 0.
        const visited = _.allocator.alloc(bool, n)?;
        defer _.allocator.free(visited);
        let vi: usize = 0;
        while (vi < n) : (vi += 1) {
            visited[vi] = false;
        }

        const remap = _.allocator.alloc(u32, n)?;
        defer _.allocator.free(remap);
        let mi: usize = 0;
        while (mi < n) : (mi += 1) {
            remap[mi] = wire_records.NONE;
        }

        let postorder = std.array_list.Managed(u32).init(_.allocator);
        defer postorder.deinit();
        let stack_bid = std.array_list.Managed(u32).init(_.allocator);
        defer stack_bid.deinit();
        let stack_edge = std.array_list.Managed(u8).init(_.allocator);
        defer stack_edge.deinit();

        visited[0] = true;
        stack_bid.append(0)?;
        stack_edge.append(0)?;

        while (stack_bid.items.len > 0) {
            const top = stack_bid.items.len - 1;
            const bid = stack_bid.items[top];
            const edge = stack_edge.items[top];
            const blk = &_.blocks.items[@as(usize, bid)];
            let next_target: u32 = wire_records.NONE;

            if (edge == 0) {
                stack_edge.items[top] = 1;
                if (blk.has_handler) {
                    next_target = blk.handler_target.block_id;
                }
            } else if (edge == 1) {
                stack_edge.items[top] = 2;
                if (blk.term_kind == wire_records.TERMINATOR_JUMP || blk.term_kind == wire_records.TERMINATOR_BRANCH) {
                    next_target = blk.target0.block_id;
                }
            } else if (edge == 2) {
                stack_edge.items[top] = 3;
                if (blk.term_kind == wire_records.TERMINATOR_BRANCH) {
                    next_target = blk.target1.block_id;
                }
            } else {
                * = stack_bid.pop();
                * = stack_edge.pop();
                postorder.append(bid)?;
                continue;
            }

            if (next_target != wire_records.NONE && @as(usize, next_target) < n && !visited[@as(usize, next_target)]) {
                visited[@as(usize, next_target)] = true;
                stack_bid.append(next_target)?;
                stack_edge.append(0)?;
            }
        }

        // Order reachable blocks in reverse postorder (RPO) so CFG edges (incl. try/catch) satisfy verifier.
        const kept = postorder.items.len;
        const rpo = _.allocator.alloc(u32, kept)?;
        defer _.allocator.free(rpo);
        let ri: usize = 0;
        while (ri < kept) : (ri += 1) {
            const old_id = postorder.items[kept - 1 - ri];
            rpo[ri] = old_id;
            remap[@as(usize, old_id)] = @as(u32, @intCast(ri));
        }

        // First pass: assign sequential ValueIds in RPO block/param/instruction order.
        const val_count = @as(usize, _.next_val);
        const val_remap = _.allocator.alloc(u32, val_count)?;
        defer _.allocator.free(val_remap);
        let vm: usize = 0;
        while (vm < val_count) : (vm += 1) {
            val_remap[vm] = wire_records.NONE;
        }
        let next_new_val: u32 = 0;
        let vbi: usize = 0;
        while (vbi < kept) : (vbi += 1) {
            const vb = &_.blocks.items[@as(usize, rpo[vbi])];
            for (pv of vb.param_vals.items) {
                val_remap[@as(usize, pv)] = next_new_val;
                next_new_val += 1;
            }
            for (iv of vb.inst_vals.items) {
                val_remap[@as(usize, iv)] = next_new_val;
                next_new_val += 1;
            }
        }
        _.next_val = next_new_val;

        _.block_count = @as(u32, @intCast(kept));
        let bi: usize = 0;
        while (bi < kept) : (bi += 1) {
            const b = &_.blocks.items[@as(usize, rpo[bi])];
            // BlockHead (6w): param_count, inst_count, role, subject, has_handler, frequency
            _.code.append(b.param_count)?;
            _.code.append(b.inst_count)?;
            _.code.append(b.role)?;
            _.code.append(wire_records.NONE)?;
            _.code.append(if (b.has_handler) @as(u32, 1) else @as(u32, 0))?;
            _.code.append(wire_records.BLOCK_FREQUENCY_NORMAL)?;
            // ParameterHead (1w each)
            let pi: u32 = 0;
            while (pi < b.param_count) : (pi += 1) {
                _.code.append(wire_records.TYPE_ANYTHING)?;
            }
            // Optional handler edge target
            if (b.has_handler) {
                _.code.append(remap[@as(usize, b.handler_target.block_id)])?;
                _.code.append(@as(u32, @intCast(b.handler_target.args.items.len)))?;
                _.code.append(0)?;
                for (arg of b.handler_target.args.items) {
                    _.code.append(remapValue(val_remap, arg))?;
                }
            }
            // Instructions with remapped ValueId operands
            const inst_code_start = _.code.items.len;
            _.code.appendSlice(b.code.items)?;
            for (off of b.val_operand_offsets.items) {
                const w_idx = inst_code_start + @as(usize, off);
                _.code.items[w_idx] = remapValue(val_remap, _.code.items[w_idx]);
            }
            // Terminator
            if (b.term_kind == wire_records.TERMINATOR_JUMP) {
                _.code.append(wire_records.TERMINATOR_JUMP)?;
                _.code.append(b.term_pos)?;
                _.code.append(1)?;
                _.code.append(remap[@as(usize, b.target0.block_id)])?;
                _.code.append(@as(u32, @intCast(b.target0.args.items.len)))?;
                _.code.append(0)?;
                for (arg of b.target0.args.items) {
                    _.code.append(remapValue(val_remap, arg))?;
                }
            } else if (b.term_kind == wire_records.TERMINATOR_BRANCH) {
                _.code.append(wire_records.TERMINATOR_BRANCH)?;
                _.code.append(b.term_pos)?;
                _.code.append(2)?;
                _.code.append(remapValue(val_remap, b.term_val))?;
                _.code.append(remap[@as(usize, b.target0.block_id)])?;
                _.code.append(@as(u32, @intCast(b.target0.args.items.len)))?;
                _.code.append(0)?;
                for (arg of b.target0.args.items) {
                    _.code.append(remapValue(val_remap, arg))?;
                }
                _.code.append(remap[@as(usize, b.target1.block_id)])?;
                _.code.append(@as(u32, @intCast(b.target1.args.items.len)))?;
                _.code.append(0)?;
                for (arg of b.target1.args.items) {
                    _.code.append(remapValue(val_remap, arg))?;
                }
            } else if (b.term_kind == wire_records.TERMINATOR_THROW) {
                _.code.append(wire_records.TERMINATOR_THROW)?;
                _.code.append(b.term_pos)?;
                _.code.append(0)?;
                _.code.append(remapValue(val_remap, b.term_val))?;
            } else {
                _.code.append(wire_records.TERMINATOR_RETURN)?;
                _.code.append(b.term_pos)?;
                _.code.append(0)?;
                _.code.append(remapValue(val_remap, b.term_val))?;
            }
        }
        return @as(u32, @intCast(_.code.items.len - code_start));
    }

    fn lowerAll(*_, entry_path: []const u8)! {
        // String[0] is always the module path.
        * = _.internString(entry_path)?;

        const orig_source = _.source;

        // Pass 1: Hoist top-level function declarations so recursion & forward calls work.
        let brace_depth: usize = 0;
        let paren_depth: usize = 0;
        let bracket_depth: usize = 0;
        let stmt_start = true;
        _.pos = 0;
        while (!_.atEnd()) {
            _.skipWsAndComments();
            if (_.atEnd()) break;
            const c = _.peek();
            if (c == '"' || c == '\'' || c == '`') {
                const quote = c;
                _.pos += 1;
                while (_.pos < _.source.len) {
                    const sc = _.source[_.pos];
                    _.pos += 1;
                    if (sc == '\\' && _.pos < _.source.len) {
                        _.pos += 1;
                    } else if (sc == quote) {
                        break;
                    }
                }
                stmt_start = false;
                continue;
            }
            if (brace_depth == 0 && paren_depth == 0 && bracket_depth == 0 && stmt_start && _.peekKeyword("export")) {
                const ekw = _.readIdent();
                * = ekw;
                _.skipWsAndComments();
                if (_.peekKeyword("default")) {
                    const dkw = _.readIdent();
                    * = dkw;
                    _.skipWsAndComments();
                }
                if (_.peekKeyword("async")) {
                    const saved_a = _.pos;
                    * = _.readIdent();
                    _.skipWsAndComments();
                    if (_.peekKeyword("function")) {
                        _.hoistFunctionDecl(true, saved_a)?;
                        stmt_start = true;
                        continue;
                    }
                    _.pos = saved_a;
                }
                if (_.peekKeyword("function")) {
                    _.hoistFunctionDecl(false, _.pos)?;
                    stmt_start = true;
                    continue;
                }
                stmt_start = false;
                continue;
            }
            if (brace_depth == 0 && paren_depth == 0 && bracket_depth == 0 && stmt_start && _.peekKeyword("async")) {
                const saved_a = _.pos;
                * = _.readIdent();
                _.skipWsAndComments();
                if (_.peekKeyword("function")) {
                    _.hoistFunctionDecl(true, saved_a)?;
                    stmt_start = true;
                    continue;
                }
                _.pos = saved_a;
            }
            if (brace_depth == 0 && paren_depth == 0 && bracket_depth == 0 && stmt_start && _.peekKeyword("function")) {
                _.hoistFunctionDecl(false, _.pos)?;
                stmt_start = true;
                continue;
            }
            if (c == '{') {
                brace_depth += 1;
                stmt_start = false;
            } else if (c == '}') {
                if (brace_depth > 0) brace_depth -= 1;
                if (brace_depth == 0 && paren_depth == 0 && bracket_depth == 0) {
                    stmt_start = true;
                }
            } else if (c == '(') {
                paren_depth += 1;
                stmt_start = false;
            } else if (c == ')') {
                if (paren_depth > 0) paren_depth -= 1;
                stmt_start = false;
            } else if (c == '[') {
                bracket_depth += 1;
                stmt_start = false;
            } else if (c == ']') {
                if (bracket_depth > 0) bracket_depth -= 1;
                stmt_start = false;
            } else if (c == ';') {
                if (brace_depth == 0 && paren_depth == 0 && bracket_depth == 0) {
                    stmt_start = true;
                }
            } else {
                stmt_start = false;
            }
            _.pos += 1;
        }

        // Compute per-module unique hash for isolated module slots and idempotent init guard.
        _.entry_path = entry_path;
        const hash_input = if (entry_path.len > 0) entry_path else orig_source;
        const hval = std.hash.Wyhash.hash(0, hash_input);
        const hex_digits = "0123456789abcdef";
        let hi: usize = 0;
        while (hi < 16) : (hi += 1) {
            const shift: u6 = @as(u6, @intCast((15 - hi) * 4));
            _.mod_hash[hi] = hex_digits[@as(usize, @intCast((hval >> shift) & 0xf))];
        }

        // Reserve a plain FuncDef for the idempotent per-module init function.
        const init_fi = _.functions.items.len;
        _.init_fn_id = @as(u32, @intCast(1 + init_fi));
        _.functions.append(FuncDef{
            name: "",
            name_str_id: wire_records.NONE,
            fn_id: _.init_fn_id,
            param_count: 0,
            params_first: 0,
            code_start: 0,
            code_count: 0,
            block_count: 0,
            value_count: 0,
            decl_params_pos: 0,
            decl_body_pos: 0,
            decl_body_end: 0,
            is_expr_body: false,
            super_base_start: 0,
            super_base_end: 0,
            is_default_derived_ctor: false,
            ctor_fields_start: 0,
            ctor_fields_count: 0,
            is_async: false,
        })?;

        // Pass 2: Lower module body into idempotent init function `Function[init_fn_id]`.
        _.in_module_body = true;
        _.cur_fn_has_await = false;
        _.block_depth = 0;
        _.source = orig_source;
        _.pos = 0;
        const init_entry = _.createBlock()?;
        _.setCurrentBlock(init_entry);
        // Plain functions have FUNCTION_FLAG_HAS_THIS: entry param 0 is `this`.
        _.current_this_val = _.addBlockParam(init_entry);
        const g_init = _.emitGlobalThis()?;

        let done_key_buf: [28]u8 = undefined;
        @memcpy(done_key_buf[0..12], "__bun_aot_d_");
        @memcpy(done_key_buf[12..28], _.mod_hash[0..16]);
        const done_pk = _.internPropKey(done_key_buf[0..28])?;

        let exp_key_buf: [28]u8 = undefined;
        @memcpy(exp_key_buf[0..12], "__bun_aot_e_");
        @memcpy(exp_key_buf[12..28], _.mod_hash[0..16]);
        const exp_pk = _.internPropKey(exp_key_buf[0..28])?;

        if (!_.runs_tests) {
            const already_done = _.emitPropGet(g_init, done_pk)?;
            const cached_blk = _.createBlock()?;
            const run_blk = _.createBlock()?;
            _.setBranch(init_entry, already_done, cached_blk, run_blk)?;

            _.setCurrentBlock(cached_blk);
            const cached_exp = _.emitPropGet(g_init, exp_pk)?;
            _.setReturn(cached_blk, cached_exp);

            _.setCurrentBlock(run_blk);
            const true_val = _.emitBoolean(true)?;
            * = _.emitPropSet(g_init, done_pk, 0, true_val)?;
        }

        const exports_obj = _.emitNewDictionary()?;
        * = _.emitPropSet(g_init, exp_pk, 0, exports_obj)?;
        _.mod_exports_slot_pk = exp_pk;

        const cjs_mod_obj = _.emitNewDictionary()?;
        const exports_pk = _.internPropKey("exports")?;
        * = _.emitPropSet(cjs_mod_obj, exports_pk, 0, exports_obj)?;

        _.mod_exports_val = exports_obj;
        _.cjs_module_val = cjs_mod_obj;
        _.bindModuleVar("exports", exports_obj)?;
        _.bindModuleVar("module", cjs_mod_obj)?;

        if (_.runs_tests && sourceMentionsTestRunnerGlobal(_.source)) {
            _.imports_test_module = sourceImportsTestModule(_.source);
            const tg_mod_obj = _.emitAwait(_.emitImportDynamic(_.emitString("bun:test")?, wire_records.NONE)?)?;
            let tg_slot_buf: [64]u8 = undefined;
            const tg_slot_name = std.fmt.bufPrint(tg_slot_buf[0..], "__bun_aot_tg_{s}", .{_.mod_hash[0..]}) catch "__bun_aot_tg";
            const tg_slot_pk = _.internPropKey(tg_slot_name)?;
            _.test_globals_slot_pk = tg_slot_pk;
            * = _.emitPropSet(g_init, tg_slot_pk, 0, tg_mod_obj)?;
        }

        // Materialize each top-level hoisted function closure once into its own module slot
        // so identity checks (`a === a`) and property definitions (`Object.defineProperty(fn, ...)`)
        // operate on the same function object.
        let hfi: usize = 0;
        while (hfi < init_fi) : (hfi += 1) {
            if (_.functions.items[hfi].name.len == 0) continue;
            let fn_slot_buf: [64]u8 = undefined;
            const fn_slot_name = std.fmt.bufPrint(fn_slot_buf[0..], "__bun_aot_fn_{s}_{d}", .{ _.mod_hash[0..], _.functions.items[hfi].fn_id }) catch continue;
            const fn_slot_pk = _.internPropKey(fn_slot_name)?;
            _.functions.items[hfi].slot_pk = fn_slot_pk;
            const cls_val = _.emitClosureForFn(_.functions.items[hfi].fn_id, false)?;
            * = _.emitPropSet(g_init, fn_slot_pk, 0, cls_val)?;
        }

        let hoisted_starts = std.array_list.Managed(usize).init(_.allocator);
        defer hoisted_starts.deinit();
        let hoisted_ends = std.array_list.Managed(usize).init(_.allocator);
        defer hoisted_ends.deinit();

        if (_.runs_tests && (std.mem.indexOf(u8, _.source, "vi.mock(") != null || std.mem.indexOf(u8, _.source, "jest.mock(") != null || std.mem.indexOf(u8, _.source, "vi.unmock(") != null || std.mem.indexOf(u8, _.source, "jest.unmock(") != null)) {
            // Pass 1: hoist `import ... from "bun:test"` so vi/jest/mock are bound first
            let scan_pos: usize = 0;
            while (scan_pos < _.source.len) {
                _.pos = scan_pos;
                _.skipWsAndComments();
                const h_start = _.pos;
                if (h_start >= _.source.len) break;
                if (_.peekKeyword("import")) {
                    let stmt_end = h_start;
                    let imp_depth: usize = 0;
                    while (stmt_end < _.source.len) : (stmt_end += 1) {
                        const ch = _.source[stmt_end];
                        if (ch == '{') imp_depth += 1;
                        else if (ch == '}' && imp_depth > 0) imp_depth -= 1;
                        else if (imp_depth == 0 && ch == ';') { stmt_end += 1; break; }
                        else if (imp_depth == 0 && ch == '\n') {
                            const cur = _.source[h_start..stmt_end];
                            if (std.mem.indexOf(u8, cur, "\"bun:test\"") != null || std.mem.indexOf(u8, cur, "'bun:test'") != null) { stmt_end += 1; break; }
                            if (std.mem.indexOf(u8, cur, " from ") != null && (std.mem.indexOfScalar(u8, cur, '"') != null || std.mem.indexOfScalar(u8, cur, '\'') != null)) { stmt_end += 1; break; }
                        }
                    }
                    const stmt_slice = _.source[h_start..stmt_end];
                    if (std.mem.indexOf(u8, stmt_slice, "\"bun:test\"") != null || std.mem.indexOf(u8, stmt_slice, "'bun:test'") != null) {
                        _.parseStatement()?;
                        hoisted_starts.append(h_start)?;
                        hoisted_ends.append(_.pos)?;
                        scan_pos = _.pos;
                        continue;
                    }
                }
                let depth: usize = 0;
                let p = h_start;
                while (p < _.source.len) {
                    const ch = _.source[p];
                    if (ch == '"' || ch == '\'' || ch == '`') {
                        const q = ch;
                        p += 1;
                        while (p < _.source.len) {
                            if (_.source[p] == '\\' && p + 1 < _.source.len) {
                                p += 2;
                                continue;
                            }
                            if (_.source[p] == q) {
                                p += 1;
                                break;
                            }
                            p += 1;
                        }
                        continue;
                    }
                    if (ch == '{' || ch == '(' || ch == '[') {
                        depth += 1;
                        p += 1;
                        continue;
                    }
                    if (ch == '}' || ch == ')' || ch == ']') {
                        if (depth > 0) depth -= 1;
                        p += 1;
                        if (ch == '}' && depth == 0) break;
                        continue;
                    }
                    if ((ch == ';' || ch == '\n') && depth == 0) {
                        p += 1;
                        break;
                    }
                    p += 1;
                }
                scan_pos = if (p > h_start) p else h_start + 1;
            }
            // Pass 2: hoist top-level vi.mock / jest.mock / vi.unmock / jest.unmock calls
            scan_pos = 0;
            while (scan_pos < _.source.len) {
                _.pos = scan_pos;
                _.skipWsAndComments();
                const h_start = _.pos;
                if (h_start >= _.source.len) break;
                const rem = _.source[h_start..];
                const is_hoist_mock = std.mem.startsWith(u8, rem, "vi.mock(") ||
                    std.mem.startsWith(u8, rem, "jest.mock(") ||
                    std.mem.startsWith(u8, rem, "vi.unmock(") ||
                    std.mem.startsWith(u8, rem, "jest.unmock(");
                if (is_hoist_mock) {
                    _.parseStatement()?;
                    hoisted_starts.append(h_start)?;
                    hoisted_ends.append(_.pos)?;
                    scan_pos = _.pos;
                    continue;
                }
                let depth: usize = 0;
                let p = h_start;
                while (p < _.source.len) {
                    const ch = _.source[p];
                    if (ch == '"' || ch == '\'' || ch == '`') {
                        const q = ch;
                        p += 1;
                        while (p < _.source.len) {
                            if (_.source[p] == '\\' && p + 1 < _.source.len) {
                                p += 2;
                                continue;
                            }
                            if (_.source[p] == q) {
                                p += 1;
                                break;
                            }
                            p += 1;
                        }
                        continue;
                    }
                    if (ch == '{' || ch == '(' || ch == '[') {
                        depth += 1;
                        p += 1;
                        continue;
                    }
                    if (ch == '}' || ch == ')' || ch == ']') {
                        if (depth > 0) depth -= 1;
                        p += 1;
                        if (ch == '}' && depth == 0) break;
                        continue;
                    }
                    if ((ch == ';' || ch == '\n') && depth == 0) {
                        p += 1;
                        break;
                    }
                    p += 1;
                }
                scan_pos = if (p > h_start) p else h_start + 1;
            }
            _.pos = 0;
        }

        while (!_.atEnd() && !_.cur_terminated) {
            _.skipWsAndComments();
            if (_.atEnd()) break;
            let skipped_hoisted = false;
            let h_idx: usize = 0;
            while (h_idx < hoisted_starts.items.len) : (h_idx += 1) {
                if (_.pos == hoisted_starts.items[h_idx]) {
                    _.pos = hoisted_ends.items[h_idx];
                    skipped_hoisted = true;
                    break;
                }
            }
            if (skipped_hoisted) continue;
            const before = _.pos;
            _.parseStatement()?;
            if (_.pos == before) {
                _.pos += 1;
            }
        }

        if (!_.cur_terminated) {
            const final_exp = _.emitPropGet(cjs_mod_obj, exports_pk)?;
            * = _.emitPropSet(g_init, exp_pk, 0, final_exp)?;
            if (std.mem.endsWith(u8, _.entry_path, ".cjs")) {
                const def_var = _.ensureExportVar("default")?;
                * = _.emitPutModuleVariable(def_var, final_exp)?;
            }
            _.setReturn(_.cur_block, final_exp);
        }

        const init_code_start = @as(u32, @intCast(_.code.items.len));
        const init_code_count = _.flattenCurrentBlocks()?;
        _.functions.items[init_fi].code_start = init_code_start;
        _.functions.items[init_fi].code_count = init_code_count;
        _.functions.items[init_fi].block_count = _.block_count;
        _.functions.items[init_fi].value_count = _.next_val;
        _.functions.items[init_fi].is_async = _.cur_fn_has_await;
        _.module_is_async = _.cur_fn_has_await;
        if (_.runs_tests && (std.mem.indexOf(u8, _.source, "importOriginal") != null || std.mem.indexOf(u8, _.source, "importActual") != null || std.mem.indexOf(u8, _.source, "importMock") != null || std.mem.indexOf(u8, _.source, "requireActual") != null)) {
            _.functions.items[init_fi].may_import_own_original = true;
        }

        // Emit Function[0] (moduleBody): delegates to `init_fn_id` (awaiting if async).
        _.clearBlocks();
        _.locals.clearRetainingCapacity();
        _.loop_stack.clearRetainingCapacity();
        _.finally_stack.clearRetainingCapacity();
        _.active_handler = wire_records.NONE;
        _.next_val = 0;
        _.inst_count = 0;
        _.global_this_val = wire_records.NONE;
        _.current_this_val = wire_records.NONE;
        _.cur_block = 0;
        _.cur_terminated = false;
        const entry_id = _.createBlock()?;
        _.setCurrentBlock(entry_id);
        const call_undef = _.emitUndefined()?;
        const init_args: [1]u32 = [ call_undef ];
        const init_res = _.emitCallDirect(_.init_fn_id, init_args[0..1])?;
        if (_.module_is_async) {
            const awaited = _.emitAwait(init_res)?;
            _.setReturn(entry_id, awaited);
        } else {
            _.setReturn(entry_id, init_res);
        }
        _.module_code_start = @as(u32, @intCast(_.code.items.len));
        _.module_code_count = _.flattenCurrentBlocks()?;
        _.module_block_count = _.block_count;
        _.module_value_count = _.next_val;

        // Pass 3: Lower each hoisted user function (Function[1..], skipping init_fi).
        _.in_module_body = false;
        _.mod_exports_val = wire_records.NONE;
        _.cjs_module_val = wire_records.NONE;
        _.block_depth = 0;
        let fi: usize = 0;
        while (fi < _.functions.items.len) : (fi += 1) {
            if (fi == init_fi) continue;
            const params_pos = _.functions.items[fi].decl_params_pos;
            const body_pos = _.functions.items[fi].decl_body_pos;
            const body_end = _.functions.items[fi].decl_body_end;
            const is_expr_body = _.functions.items[fi].is_expr_body;

            _.clearBlocks();
            _.locals.clearRetainingCapacity();
            _.loop_stack.clearRetainingCapacity();
            _.finally_stack.clearRetainingCapacity();
            _.active_handler = wire_records.NONE;
            _.next_val = 0;
            _.inst_count = 0;
            _.global_this_val = wire_records.NONE;
            _.current_this_val = wire_records.NONE;
            _.cur_super_start = _.functions.items[fi].super_base_start;
            _.cur_super_end = _.functions.items[fi].super_base_end;
            _.cur_ctor_fields_start = _.functions.items[fi].ctor_fields_start;
            _.cur_ctor_fields_count = _.functions.items[fi].ctor_fields_count;
            _.cur_class_id = _.functions.items[fi].class_id;
            _.cur_block = 0;
            _.cur_terminated = false;
            _.cur_fn_has_await = false;
            _.cur_gen_buf = wire_records.NONE;
            const fn_entry = _.createBlock()?;
            _.setCurrentBlock(fn_entry);

            // Entry block params: Capture[0..k-1] BEFORE `this` BEFORE Param[0..p-1].
            let captured_this_val: u32 = wire_records.NONE;
            const cap_first = _.functions.items[fi].captures_first;
            const cap_count = _.functions.items[fi].captures_count;
            let ci: u32 = 0;
            while (ci < cap_count) : (ci += 1) {
                const cap_val = _.addBlockParam(fn_entry);
                const cap_name = _.capture_names.items[@as(usize, cap_first + ci)];
                const cap_boxed = _.capture_boxed.items[@as(usize, cap_first + ci)];
                if (std.mem.eql(u8, cap_name, "this")) {
                    captured_this_val = cap_val;
                } else {
                    _.setLocalBoxed(cap_name, cap_val, cap_boxed)?;
                }
            }

            // Entry block param `cap_count` is `this` (FUNCTION_FLAG_HAS_THIS).
            const own_this_val = _.addBlockParam(fn_entry);
            _.current_this_val = if (captured_this_val != wire_records.NONE) captured_this_val else own_this_val;

            // Bind entry block parameters.
            const expected_params = _.functions.items[fi].param_count;
            let default_ctor_rest: u32 = wire_records.NONE;
            if (_.functions.items[fi].is_default_derived_ctor) {
                if (expected_params > 0) {
                    default_ctor_rest = _.addBlockParam(fn_entry);
                }
            } else if (expected_params > 0) {
                _.source = orig_source;
                _.pos = params_pos;
                let added_params: u32 = 0;
                while (!_.atEnd()) {
                    _.skipWsAndComments();
                    if (_.matchByte(')') || _.matchStr("=>")) break;
                    if (added_params >= expected_params) break;
                    if (_.matchStr("...")) {
                        _.functions.items[fi].has_rest = true;
                        _.skipWsAndComments();
                    }
                    let is_param_prop = false;
                    while (!_.atEnd()) {
                        const mp_saved = _.pos;
                        const mod_kw = _.readIdent();
                        if (std.mem.eql(u8, mod_kw, "public") || std.mem.eql(u8, mod_kw, "private") || std.mem.eql(u8, mod_kw, "protected") || std.mem.eql(u8, mod_kw, "readonly") || std.mem.eql(u8, mod_kw, "override")) {
                            _.skipWsAndComments();
                            if (isIdentStart(_.peek())) {
                                is_param_prop = true;
                                continue;
                            }
                        }
                        _.pos = mp_saved;
                        break;
                    }
                    const pname = _.readIdent();
                    let pid: u32 = wire_records.NONE;
                    if (pname.len > 0) {
                        pid = _.addBlockParam(fn_entry);
                        added_params += 1;
                        _.setLocal(pname, pid)?;
                        if (is_param_prop && _.current_this_val != wire_records.NONE) {
                            * = _.emitPropSet(_.current_this_val, _.internPropKey(pname)?, 0, pid)?;
                        }
                    } else if (_.peek() == '[' || _.peek() == '{') {
                        const open_ch = _.peek();
                        const close_ch: u8 = if (open_ch == '[') ']' else '}';
                        const pat_s = _.pos;
                        _.pos += 1;
                        let bd: usize = 1;
                        while (_.pos < _.source.len && bd > 0) : (_.pos += 1) {
                            const bc = _.source[_.pos];
                            if (bc == open_ch) bd += 1 else if (bc == close_ch) bd -= 1;
                        }
                        const pat_e = _.pos;
                        pid = _.addBlockParam(fn_entry);
                        added_params += 1;
                        const saved_src_p = _.source;
                        const saved_pos_p = _.pos;
                        _.bindDestructPattern(pat_s, pat_e, pid)?;
                        _.source = saved_src_p;
                        _.pos = saved_pos_p;
                    }
                    _.skipWsAndComments();
                    if (_.peek() == ':') {
                        let td: usize = 0;
                        while (_.pos < _.source.len) {
                            const tc = _.source[_.pos];
                            if (tc == '=' && _.peekAt(1) != '>' && td == 0) {
                                break;
                            }
                            if (tc == '<' || tc == '(' || tc == '[' || tc == '{') {
                                td += 1;
                            } else if (tc == '>' || tc == ')' || tc == ']' || tc == '}') {
                                if (td == 0) break;
                                td -= 1;
                            } else if (td == 0 && tc == ',') {
                                break;
                            }
                            _.pos += 1;
                        }
                    }
                    _.skipWsAndComments();
                    if (_.peek() == '=' && _.peekAt(1) != '>') {
                        _.pos += 1;
                        _.skipWsAndComments();
                        const def_start = _.pos;
                        let dd: usize = 0;
                        while (_.pos < _.source.len) {
                            const dc = _.source[_.pos];
                            if (dc == '\'' || dc == '"' || dc == '`') {
                                const quote = dc;
                                _.pos += 1;
                                while (_.pos < _.source.len) {
                                    const sc = _.source[_.pos];
                                    if (sc == '\\') {
                                        _.pos += 2;
                                        continue;
                                    }
                                    if (sc == quote) {
                                        _.pos += 1;
                                        break;
                                    }
                                    _.pos += 1;
                                }
                                continue;
                            }
                            if (dc == '(' || dc == '[' || dc == '{') {
                                dd += 1;
                            } else if (dc == ')' || dc == ']' || dc == '}') {
                                if (dd == 0) break;
                                dd -= 1;
                            } else if (dd == 0 && dc == ',') {
                                break;
                            }
                            _.pos += 1;
                        }
                        const def_end = _.pos;
                        if (pname.len > 0 && pid != wire_records.NONE && def_end > def_start) {
                            const undef_val = _.emitUndefined()?;
                            const is_undef = _.emitBinary(wire_records.OPCODE_STRICT_EQ, 0, pid, undef_val)?;
                            const use_def_id = _.createBlock()?;
                            const cont_id = _.createBlock()?;
                            const merged_pid = _.addBlockParam(cont_id);
                            const branch_block = _.cur_block;
                            _.setBranch(branch_block, is_undef, use_def_id, cont_id)?;
                            const pass_cur: [1]u32 = [pid];
                            _.setTarget1(branch_block, cont_id, pass_cur[0..1])?;
                            _.setCurrentBlock(use_def_id);
                            _.source = orig_source[0..def_end];
                            _.pos = def_start;
                            const def_val = _.parseExpr()?;
                            _.source = orig_source;
                            const pass_def: [1]u32 = [def_val];
                            _.setJump(_.cur_block, cont_id, pass_def[0..1])?;
                            _.setCurrentBlock(cont_id);
                            _.setLocal(pname, merged_pid)?;
                            _.pos = def_end;
                        }
                    }
                    _.skipWsAndComments();
                    if (_.matchByte(',')) continue;
                    if (_.matchByte(')') || _.matchStr("=>")) break;
                    _.pos += 1;
                }
                while (added_params < expected_params) : (added_params += 1) {
                    * = _.addBlockParam(fn_entry);
                }
            }

            // Lower function body.
            _.source = orig_source[0..body_end];
            _.pos = body_pos;
            if (is_expr_body) {
                const ret_val = _.parseExpr()?;
                _.setReturn(_.cur_block, ret_val);
            } else {
                if (_.functions.items[fi].is_default_derived_ctor && _.cur_super_end > _.cur_super_start) {
                    _.source = orig_source[0.._.cur_super_end];
                    _.pos = _.cur_super_start;
                    const base_ctor = _.parseExpr()?;
                    _.source = orig_source[0..body_end];
                    _.pos = body_pos;
                    const g = _.emitGlobalThis()?;
                    const reflect_obj = _.emitPropGet(g, _.internPropKey("Reflect")?)?;
                    const rc_pk = _.internPropKey("construct")?;
                    const rc_fn = _.emitPropGet(reflect_obj, rc_pk)?;
                    const ctor_pk = _.internPropKey("constructor")?;
                    const new_target = _.emitPropGet(_.current_this_val, ctor_pk)?;
                    const empty_rest: [0]u32 = undefined;
                    const args_arr = if (default_ctor_rest != wire_records.NONE) default_ctor_rest else _.emitNewArray(empty_rest[0..0])?;
                    const rc_args: [3]u32 = [ base_ctor, args_arr, new_target ];
                    const result = _.emitCall(rc_fn, reflect_obj, rc_args[0..3], rc_pk)?;
                    _.current_this_val = result;
                    if (_.cur_ctor_fields_count > 0) {
                        _.emitInstanceFields(_.cur_ctor_fields_start, _.cur_ctor_fields_count)?;
                    }
                    _.setReturn(_.cur_block, result);
                } else if (_.cur_super_end <= _.cur_super_start && _.cur_ctor_fields_count > 0) {
                    _.emitInstanceFields(_.cur_ctor_fields_start, _.cur_ctor_fields_count)?;
                }
                if (_.functions.items[fi].is_generator) {
                    const empty_gen: [0]u32 = undefined;
                    _.cur_gen_buf = _.emitNewArray(empty_gen[0..0])?;
                }
                while (!_.atEnd() && !_.cur_terminated) {
                    const before = _.pos;
                    _.parseStatement()?;
                    if (_.pos == before) {
                        _.pos += 1;
                    }
                }

                if (!_.cur_terminated) {
                    const ret_val = if (_.cur_gen_buf != wire_records.NONE)
                        _.cur_gen_buf
                    else if (_.cur_super_end > _.cur_super_start && _.current_this_val != wire_records.NONE)
                        _.current_this_val
                    else
                        _.emitUndefined()?;
                    _.setReturn(_.cur_block, ret_val);
                }
            }

            const fn_code_start = @as(u32, @intCast(_.code.items.len));
            const fn_code_count = _.flattenCurrentBlocks()?;
            _.functions.items[fi].code_start = fn_code_start;
            _.functions.items[fi].code_count = fn_code_count;
            _.functions.items[fi].block_count = _.block_count;
            _.functions.items[fi].value_count = _.next_val;
            if (_.cur_fn_has_await) {
                _.functions.items[fi].is_async = true;
            }
            if (body_end >= body_pos && body_end <= _.source.len) {
                const fn_src = _.source[body_pos..body_end];
                if (std.mem.indexOf(u8, fn_src, "importOriginal") != null ||
                    std.mem.indexOf(u8, fn_src, "importActual") != null ||
                    std.mem.indexOf(u8, fn_src, "importMock") != null ||
                    std.mem.indexOf(u8, fn_src, "requireActual") != null ||
                    (_.runs_tests && std.mem.indexOf(u8, fn_src, "original(") != null))
                {
                    _.functions.items[fi].may_import_own_original = true;
                }
            }
        }

        _.cur_fn_has_await = false;
        _.cur_gen_buf = wire_records.NONE;
        _.source = orig_source;
        _.current_this_val = wire_records.NONE;
        _.cur_super_start = 0;
        _.cur_super_end = 0;
        _.cur_ctor_fields_start = 0;
        _.cur_ctor_fields_count = 0;
        _.cur_class_id = 0;
        _.block_count = _.module_block_count;
        _.next_val = _.module_value_count;
    }
};

fn remapValue(val_remap: []const u32, old_v: u32): u32 {
    if (old_v != wire_records.NONE && @as(usize, old_v) < val_remap.len) {
        const mapped = val_remap[@as(usize, old_v)];
        if (mapped != wire_records.NONE) return mapped;
    }
    return old_v;
}

fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$';
}

fn isIdentContinue(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}

fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

@c {
    fn Bun__AOT__lookupBuiltinName(ptr: [*]const u8!, len: usize): u32;
}

/// Maps any JavaScript / Bun builtin name to its exact index in
/// `AOTBuiltinTableNames.cpp` (`builtinTableTextNames`) via binary search
/// in `Bun__AOT__lookupBuiltinName`. Returns `wire_records.NONE` if absent.
pub fn lookupBuiltinName(name: []const u8): u32 {
    if (name.len == 0) return wire_records.NONE;
    return unsafe { Bun__AOT__lookupBuiltinName(name.ptr, name.len) };
}

let empty_source_buf: [0]u8 = undefined;

pub fn readEntrySource(allocator: std.mem.Allocator, entry_path: []const u8): []u8 {
    if (entry_path.len == 0) {
        return empty_source_buf[0..0];
    }
    return std.fs.cwd().readFileAlloc(allocator, entry_path, 128 * 1024 * 1024) catch {
        return empty_source_buf[0..0];
    };
}

pub fn resolveRelativePath(allocator: std.mem.Allocator, base_file: []const u8, spec: []const u8): ([]u8)? {
    const base_dir = std.fs.path.dirname(base_file) ?? ".";
    const parts: [2][]const u8 = [ base_dir, spec ];
    const resolved = std.fs.path.resolve(allocator, parts[0..2]) catch return null;

    const direct_src = readEntrySource(allocator, resolved);
    if (direct_src.len > 0) {
        allocator.free(direct_src);
        return resolved;
    }

    const ext_now = std.fs.path.extension(resolved);
    if (ext_now.len == 0) {
        const exts: [12][]const u8 = [
            ".ts", ".tsx", ".js", ".jsx", ".mjs", ".cjs",
            "/index.ts", "/index.tsx", "/index.js", "/index.jsx", "/index.mjs", "/index.cjs",
        ];
        for (ext of exts) {
            const cand_parts: [2][]const u8 = [ resolved, ext ];
            const candidate = std.mem.concat(allocator, u8, cand_parts[0..2]) catch continue;
            const cand_src = readEntrySource(allocator, candidate);
            if (cand_src.len > 0) {
                allocator.free(cand_src);
                allocator.free(resolved);
                return candidate;
            }
            allocator.free(candidate);
        }
    } else if (std.mem.eql(u8, ext_now, ".js") || std.mem.eql(u8, ext_now, ".mjs")) {
        const stem = resolved[0 .. resolved.len - ext_now.len];
        const ts_ext: []const u8 = if (std.mem.eql(u8, ext_now, ".mjs")) ".mts" else ".ts";
        const ts_parts: [2][]const u8 = [ stem, ts_ext ];
        if (candidate := std.mem.concat(allocator, u8, ts_parts[0..2]) catch null) {
            const cand_src = readEntrySource(allocator, candidate);
            if (cand_src.len > 0) {
                allocator.free(cand_src);
                allocator.free(resolved);
                return candidate;
            }
            allocator.free(candidate);
        }
    }

    allocator.free(resolved);
    return null;
}

pub fn lowerSourceWithOptions(
    allocator: std.mem.Allocator,
    entry_path: []const u8,
    source: []const u8,
    runs_tests: bool,
    resolved_deps: (*const ResolvedDeps)?,
): LoweredModule! {
    let mod = LoweredModule.init(allocator, source);
    errdefer mod.~init();
    mod.runs_tests = runs_tests;
    mod.resolved_deps = resolved_deps;
    mod.lowerAll(entry_path)?;
    return move mod;
}

pub fn lowerSource(allocator: std.mem.Allocator, entry_path: []const u8, source: []const u8): LoweredModule! {
    return lowerSourceWithOptions(allocator, entry_path, source, false, null);
}
