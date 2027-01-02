// Source: bun-v1.5.0 src/bundler/defines.rs | Eco: decouple
struct Globals {
    pub const Undefined = js_ast.E.Undefined{};
    pub const UndefinedPtr = &Globals.Undefined;
    pub const NaN = js_ast.E.Number{ value: std.math.nan(f64) };
    pub const NanPtr = &Globals.NaN;
    pub const Infinity = js_ast.E.Number{ value: std.math.inf(f64) };
    pub const InfinityPtr = &Globals.Infinity;
    pub const UndefinedData = js_ast.Expr.Data{ e_undefined: Globals.UndefinedPtr };
    pub const NaNData = js_ast.Expr.Data{ e_number: Globals.NanPtr };
    pub const InfinityData = js_ast.Expr.Data{ e_number: Globals.InfinityPtr };
    pub const DevStr = js_ast.E.String{ data: "development" };
    pub const ProdStr = js_ast.E.String{ data: "production" };
    pub const TestStr = js_ast.E.String{ data: "test" };
}

/// Parses an identifier or property chain such as `a.b["c-d"].e` or `process.env['APP_B']`.
pub fn parseGlobalName(allocator: std.mem.Allocator, key: []const u8): ([]const string)? {
    if (key.len == 0) return null;
    let parts = std.array_list.Managed(string).init(allocator);
    let i: usize = 0;
    const n = key.len;

    // First segment must be an identifier
    const first_start = i;
    while (i < n && key[i] != '.' && key[i] != '[') : (i += 1) {}
    const first = key[first_start..i];
    if (first.len == 0 || !js_lexer.isIdentifier(first)) {
        parts.deinit();
        return null;
    }
    parts.append(first) catch {
        parts.deinit();
        return null;
    };

    while (i < n) {
        if (key[i] == '.') {
            i += 1;
            const seg_start = i;
            while (i < n && key[i] != '.' && key[i] != '[') : (i += 1) {}
            const seg = key[seg_start..i];
            if (seg.len == 0 || !js_lexer.isIdentifier(seg)) {
                parts.deinit();
                return null;
            }
            parts.append(seg) catch {
                parts.deinit();
                return null;
            };
        } else if (key[i] == '[') {
            i += 1;
            if (i >= n || (key[i] != '"' && key[i] != '\'')) {
                parts.deinit();
                return null;
            }
            const quote = key[i];
            i += 1;
            let buf = std.array_list.Managed(u8).init(allocator);
            let closed = false;
            while (i < n) {
                const ch = key[i];
                if (ch == quote) {
                    i += 1;
                    closed = true;
                    break;
                }
                if (ch == '\\') {
                    i += 1;
                    if (i >= n) break;
                    const esc = key[i];
                    const decoded_ch: u8 = switch (esc) {
                        'n' => '\n',
                        'r' => '\r',
                        't' => '\t',
                        '\\' => '\\',
                        '"' => '"',
                        '\'' => '\'',
                        else => esc,
                    };
                    buf.append(decoded_ch) catch {
                        buf.deinit();
                        parts.deinit();
                        return null;
                    };
                    i += 1;
                } else {
                    buf.append(ch) catch {
                        buf.deinit();
                        parts.deinit();
                        return null;
                    };
                    i += 1;
                }
            }
            if (!closed || i >= n || key[i] != ']') {
                buf.deinit();
                parts.deinit();
                return null;
            }
            i += 1;
            parts.append(buf.items) catch {
                buf.deinit();
                parts.deinit();
                return null;
            };
        } else {
            parts.deinit();
            return null;
        }
    }

    return parts.toOwnedSlice() catch {
        parts.deinit();
        return null;
    };
}

pub fn isNodeEnvKey(key: []const u8): bool {
    return strings.eqlComptime(key, "process.env.NODE_ENV") ||
        strings.eqlComptime(key, "process.env[\"NODE_ENV\"]") ||
        strings.eqlComptime(key, "process.env['NODE_ENV']");
}

const defines_path = fs.Path.initWithNamespace("defines.json", "internal");
pub const RawDefines = bun.StringArrayHashMap(string);
pub const UserDefines = bun.StringHashMap(DefineData);
pub const UserDefinesArray = bun.StringArrayHashMap(DefineData);

pub struct DestroyGuard<T> {
    allocator: std.mem.Allocator,
    ptr: *T!,
    ~errinit() {
        unsafe { _.allocator.destroy(_.ptr); }
    }
}

@packed(u8) pub struct DefineDataFlags {
    _padding: u3 = 0,

    valueless: bool = false,

    can_be_removed_if_unused: bool = false,

    call_can_be_unwrapped_if_unused: js_ast.E.CallUnwrap = .never,

    method_call_must_be_replaced_with_undefined: bool = false,
}

pub struct DefineDataOptions {
    original_name: ([]const u8)? = null,
    value: js_ast.Expr.Data,
    valueless: bool = false,
    can_be_removed_if_unused: bool = false,
    call_can_be_unwrapped_if_unused: js_ast.E.CallUnwrap = .never,
    method_call_must_be_replaced_with_undefined: bool = false,
}

pub struct DefineData {
    value: js_ast.Expr.Data,

    // Not using a slice here shrinks the size from 48 bytes to 40 bytes.
    original_name_ptr: ([*]const u8)? = null,
    original_name_len: u32 = 0,

    flags: Flags = {},

    pub const Flags = DefineDataFlags;

    pub const Options = DefineDataOptions;

    static fn init(options: Options): DefineData {
        let name_ptr: ([*]const u8)? = null;
        let name_len: u32 = 0;
        if (name := options.original_name) {
            name_ptr = name.ptr;
            name_len = @truncate(name.len);
        }
        return DefineData{
            value: options.value,
            flags: {
                valueless: options.valueless,
                can_be_removed_if_unused: options.can_be_removed_if_unused,
                call_can_be_unwrapped_if_unused: options.call_can_be_unwrapped_if_unused,
                method_call_must_be_replaced_with_undefined: options.method_call_must_be_replaced_with_undefined,
            },
            original_name_ptr: name_ptr,
            original_name_len: name_len,
        };
    }

    inline fn original_name(): ([]const u8)? {
        if (_.original_name_len > 0) {
            unsafe {
                return _.original_name_ptr.?[0.._.original_name_len];
            }
        }
        return null;
    }

    /// True if accessing this value is known to not have any side effects. For
    /// example, a bare reference to "Object.create" can be removed because it
    /// does not have any observable side effects.
    inline fn can_be_removed_if_unused(): bool {
        return _.flags.can_be_removed_if_unused;
    }

    /// True if a call to this value is known to not have any side effects. For
    /// example, a bare call to "Object()" can be removed because it does not
    /// have any observable side effects.
    inline fn call_can_be_unwrapped_if_unused(): js_ast.E.CallUnwrap {
        return _.flags.call_can_be_unwrapped_if_unused;
    }

    inline fn method_call_must_be_replaced_with_undefined(): bool {
        return _.flags.method_call_must_be_replaced_with_undefined;
    }

    inline fn valueless(): bool {
        return _.flags.valueless;
    }

    static fn initBoolean(value: bool): DefineData {
        return DefineData{
            value: { e_boolean: { value: value } },
            flags: { can_be_removed_if_unused: true },
        };
    }

    static fn initStaticString(str: *const js_ast.E.String): DefineData {
        return DefineData{
            value: { e_string: unsafe { @constCast(str) } },
            flags: { can_be_removed_if_unused: true },
        };
    }

    static fn merge(a: DefineData, b: DefineData): DefineData {
        return DefineData{
            value: b.value,
            flags: {
                can_be_removed_if_unused: a.can_be_removed_if_unused(),
                call_can_be_unwrapped_if_unused: a.call_can_be_unwrapped_if_unused(),

                // TODO: investigate if this is correct. This is what it was before. But that looks strange.
                valueless: a.method_call_must_be_replaced_with_undefined() || b.method_call_must_be_replaced_with_undefined(),

                method_call_must_be_replaced_with_undefined: a.method_call_must_be_replaced_with_undefined() || b.method_call_must_be_replaced_with_undefined(),
            },
            original_name_ptr: b.original_name_ptr,
            original_name_len: b.original_name_len,
        };
    }

    static fn fromMergeableInputEntry(user_defines: *UserDefines, key: []const u8, value_str: []const u8, value_is_undefined: bool, method_call_must_be_replaced_with_undefined_: bool, log: *logger.Log, allocator: std.mem.Allocator)! {
        user_defines.putAssumeCapacity(key, DefineData.parse(
            key,
            value_str,
            value_is_undefined,
            method_call_must_be_replaced_with_undefined_,
            log,
            allocator,
        )?);
    }

    static fn parse(
        key: []const u8,
        value_str: []const u8,
        value_is_undefined: bool,
        method_call_must_be_replaced_with_undefined_: bool,
        log: *logger.Log,
        allocator: std.mem.Allocator,
    ): DefineData! {
        if (parsed_parts := parseGlobalName(allocator, key)) {
            unsafe { allocator.free(parsed_parts); }
        } else {
            log.addErrorFmt(null, logger.Loc{}, allocator, "define key \"{s}\" must be an identifier or a property chain such as a.b[\"c-d\"]", .{ key })?;
        }

        // check for nested identifiers
        let valueSplitter = std.mem.splitScalar(u8, value_str, '.');
        let isIdent = true;

        while (part := valueSplitter.next()) {
            if (!js_lexer.isIdentifier(part) || js_lexer.Keywords.has(part)) {
                isIdent = false;
                break;
            }
        }

        if (isIdent) {
            // Special-case undefined. it's not an identifier here
            // https://github.com/evanw/esbuild/issues/1407
            const value = if (value_is_undefined || strings.eqlComptime(value_str, "undefined"))
                js_ast.Expr.Data{ e_undefined: js_ast.E.Undefined{} }
            else
                js_ast.Expr.Data{ e_identifier: {
                    ref: Ref.None,
                    can_be_removed_if_unused: true,
                } };

            return DefineData{
                value: value,
                original_name_ptr: if (value_str.len > 0) value_str.ptr else null,
                original_name_len: @truncate(value_str.len),
                flags: {
                    can_be_removed_if_unused: true,
                    valueless: value_is_undefined,
                    method_call_must_be_replaced_with_undefined: method_call_must_be_replaced_with_undefined_,
                },
            };
        }
        if (!value_is_undefined && !method_call_must_be_replaced_with_undefined_) {
            if (strings.eqlComptime(value_str, "\"development\"")) return DefineData.initStaticString(&Globals.DevStr);
            if (strings.eqlComptime(value_str, "\"production\"")) return DefineData.initStaticString(&Globals.ProdStr);
            if (strings.eqlComptime(value_str, "\"test\"")) return DefineData.initStaticString(&Globals.TestStr);
            if (strings.eqlComptime(value_str, "true")) return DefineData.initBoolean(true);
            if (strings.eqlComptime(value_str, "false")) return DefineData.initBoolean(false);
        }
        const _log = log;
        const source = &logger.Source{
            contents: value_str,
            path: defines_path,
        };
        const expr = json_parser.parseEnvJSON(source, _log, allocator)?;
        const cloned = cloneDefineExprData(&expr.data, allocator, bun.StackCheck.init()) catch e => {
            if (e == error.StackOverflow) {
                log.addError(source, logger.Loc.Empty, "JSON document is too deeply nested") catch {};
            }
            return e;
        };
        return DefineData{
            value: cloned,
            original_name_ptr: if (value_str.len > 0) value_str.ptr else null,
            original_name_len: @truncate(value_str.len),
            flags: {
                can_be_removed_if_unused: expr.isPrimitiveLiteral(),
                valueless: value_is_undefined,
                method_call_must_be_replaced_with_undefined: method_call_must_be_replaced_with_undefined_,
            },
        };
    }

    static fn fromInput(defines: RawDefines, drop: []const []const u8, log: *logger.Log, allocator: std.mem.Allocator): UserDefines! {
        let user_defines = UserDefines.init(allocator);
        let iterator = defines.iterator();
        user_defines.ensureUnusedCapacity(@truncate(defines.count() + drop.len))?;
        while (entry := iterator.next()) {
            fromMergeableInputEntry(&user_defines, entry.key_ptr.*, entry.value_ptr.*, false, false, log, allocator)?;
        }

        for (drop_item of drop) {
            if (drop_item.len > 0) {
                fromMergeableInputEntry(&user_defines, drop_item, "", true, true, log, allocator)?;
            }
        }

        return user_defines;
    }
}

fn arePartsEqual(a: []const string, b: []const string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (!strings.eql(a[i], b[i])) {
            return false;
        }
    }
    return true;
}

fn cloneDefineExprData(
    data: *const js_ast.Expr.Data,
    allocator: std.mem.Allocator,
    stack_check: bun.StackCheck,
): js_ast.Expr.Data! {
    if (!stack_check.isSafeToRecurse()) {
        bun.throwStackOverflow()?;
    }
    switch (data.*) {
        .e_array el => {
            const slice = el.items.slice();
            let items = unsafe { allocator.alloc(js_ast.Expr, slice.len)? };
            for (i of 0..slice.len) {
                items[i] = js_ast.Expr{
                    loc: logger.Loc.Empty,
                    data: cloneDefineExprData(&slice[i].data, allocator, stack_check)?,
                };
            }
            const item = bun.create(allocator, js_ast.E.Array, js_ast.E.Array{
                items: js_ast.ExprNodeList.fromOwnedSlice(items),
                comma_after_spread: el.comma_after_spread,
                was_originally_macro: el.was_originally_macro,
                is_single_line: el.is_single_line,
                is_parenthesized: el.is_parenthesized,
                close_bracket_loc: logger.Loc.Empty,
            });
            return { e_array: item };
        },
        .e_object el => {
            const slice = el.properties.slice();
            let props = unsafe { allocator.alloc(js_ast.G.Property, slice.len)? };
            for (i of 0..slice.len) {
                let prop = slice[i];
                if (k := prop.key) {
                    prop.key = js_ast.Expr{
                        loc: logger.Loc.Empty,
                        data: cloneDefineExprData(&k.data, allocator, stack_check)?,
                    };
                }
                if (v := prop.value) {
                    prop.value = js_ast.Expr{
                        loc: logger.Loc.Empty,
                        data: cloneDefineExprData(&v.data, allocator, stack_check)?,
                    };
                }
                prop.initializer = null;
                props[i] = prop;
            }
            const item = bun.create(allocator, js_ast.E.Object, js_ast.E.Object{
                properties: js_ast.G.Property.List.fromOwnedSlice(props),
                comma_after_spread: el.comma_after_spread,
                is_single_line: el.is_single_line,
                is_parenthesized: el.is_parenthesized,
                was_originally_macro: el.was_originally_macro,
                close_brace_loc: logger.Loc.Empty,
            });
            return { e_object: item };
        },
        .e_string => |el| {
            if (el.isUTF8() && !bun.strings.isAllASCII(el.data)) {
                const item = bun.create(allocator, js_ast.E.String, js_ast.E.String.initReEncodeUTF8(el.data, allocator));
                return { e_string: item };
            }
            return data.deepClone(allocator);
        },
        else => return data.deepClone(allocator),
    }
}

/// The positions are in the text of the define, and the printer takes them for ones in the file.
fn clearLocs(data: *js_ast.Expr.Data) {
    switch (data.*) {
        .e_object => |obj| {
            obj.close_brace_loc = logger.Loc.Empty;
            for (*prop of obj.properties.slice()) {
                if (*key := prop.key) {
                    key.loc = logger.Loc.Empty;
                    clearLocs(&key.data);
                }
                if (*val := prop.value) {
                    val.loc = logger.Loc.Empty;
                    clearLocs(&val.data);
                }
            }
        },
        .e_array => |arr| {
            arr.close_bracket_loc = logger.Loc.Empty;
            for (*item of arr.items.slice()) {
                item.loc = logger.Loc.Empty;
                clearLocs(&item.data);
            }
        },
        else => {},
    }
}

pub const IdentifierDefine = DefineData;

pub struct DotDefine {
    parts: []const string,
    data: DefineData,
}

let empty_dot_defines: [0]DotDefine = undefined;

// var nan_val = try allocator.create(js_ast.E.Number);
const nan_val = js_ast.E.Number{ value: std.math.nan(f64) };

pub type DotDefineSlice = []DotDefine;

pub struct Define {
    identifiers: bun.StringHashMap(IdentifierDefine),
    dots: bun.StringHashMap(DotDefineSlice),
    drop_debugger: bool,
    drop_labels: []const []const u8 = [],
    allocator: std.mem.Allocator,

    pub const Data = DefineData;

    fn forIdentifier(name: []const u8): (*const IdentifierDefine)? {
        if (data := _.identifiers.getPtr(name)) {
            return data;
        }

        if (id := table.pure_global_identifier_map.get(name)) {
            return id.value();
        }

        return null;
    }

    fn insertFromIterator(*_, allocator: std.mem.Allocator, comptime Iterator: type, iter: Iterator)! {
        while (user_define := iter.next()) {
            _.insert(allocator, user_define.key_ptr.*, user_define.value_ptr.*)?;
        }
    }

    fn hasParts(parts: []const string): bool {
        if (parts.len == 0) return false;
        if (parts.len == 1) return _.identifiers.contains(parts[0]);
        const tail = parts[parts.len - 1];
        if (entries := _.dots.get(tail)) {
            for (entry of entries) {
                if (arePartsEqual(entry.parts, parts)) {
                    return true;
                }
            }
        }
        return false;
    }

    fn insertParts(*_, allocator: std.mem.Allocator, parts: []const string, value: DefineData)! {
        if (parts.len == 0) return;
        if (parts.len == 1) {
            _.identifiers.put(parts[0], value)?;
            return;
        }
        const tail = parts[parts.len - 1];
        let initial_values: []DotDefine = empty_dot_defines[0..0];

        const gpe_entry = _.dots.getOrPut(tail)?;

        if (gpe_entry.found_existing) {
            for (*part of gpe_entry.value_ptr.*) {
                if (arePartsEqual(part.parts, parts)) {
                    part.data = part.data.merge(value);
                    return;
                }
            }

            initial_values = gpe_entry.value_ptr.*;
        }

        let list = std.array_list.Managed(DotDefine).initCapacity(allocator, initial_values.len + 1)?;
        if (initial_values.len > 0) {
            list.appendSliceAssumeCapacity(initial_values);
        }

        list.appendAssumeCapacity(DotDefine{
            data: value,
            parts: parts,
        });
        gpe_entry.value_ptr.* = list.toOwnedSlice()?;
    }

    fn insert(*_, allocator: std.mem.Allocator, key: []const u8, value: DefineData)! {
        if (parsed_parts := parseGlobalName(allocator, key)) {
            _.insertParts(allocator, parsed_parts, value)?;
            return;
        }

        // Fallback for env var keys that may contain non-identifier characters (e.g. `$` or `-`).
        if (last_dot := strings.lastIndexOfChar(key, '.')) {
            const tail = key[last_dot + 1 .. key.len];
            const remainder = key[0..last_dot];
            const count = std.mem.count(u8, remainder, ".") + 1;
            let parts = unsafe { allocator.alloc(string, count + 1)? };
            let splitter = std.mem.splitScalar(u8, remainder, '.');
            let i: usize = 0;
            while (split := splitter.next()) : (i += 1) {
                parts[i] = split;
            }
            parts[i] = tail;
            _.insertParts(allocator, parts, value)?;
        } else {
            _.identifiers.put(key, value)?;
        }
    }

    fn insertGlobal(*_, allocator: std.mem.Allocator, global: []const string, value_define: *const DefineData)! {
        const key = global[global.len - 1];
        const gpe = _.dots.getOrPut(key)?;
        if (gpe.found_existing) {
            let list = std.array_list.Managed(DotDefine).initCapacity(allocator, gpe.value_ptr.*.len + 1)?;
            list.appendSliceAssumeCapacity(gpe.value_ptr.*);
            list.appendAssumeCapacity(DotDefine{
                parts: global[0..global.len],
                data: value_define.*,
            });

            unsafe { _.allocator.free(gpe.value_ptr.*); }
            gpe.value_ptr.* = list.toOwnedSlice()?;
        } else {
            let list = std.array_list.Managed(DotDefine).initCapacity(allocator, 1)?;
            list.appendAssumeCapacity(DotDefine{
                parts: global[0..global.len],
                data: value_define.*,
            });

            gpe.value_ptr.* = list.toOwnedSlice()?;
        }
    }

    static fn init(allocator: std.mem.Allocator, _user_defines: UserDefines?, string_defines: UserDefinesArray?, drop_debugger: bool, omit_unused_global_calls: bool): (*Define) ! bun.OOM {
        const define = unsafe { allocator.create(Define)? };
        const define_guard = DestroyGuard<Define>{ allocator: allocator, ptr: define };
        * = define_guard;
        define.* = {
            allocator: allocator,
            identifiers: bun.StringHashMap(IdentifierDefine).init(allocator),
            dots: bun.StringHashMap(DotDefineSlice).init(allocator),
            drop_debugger: drop_debugger,
        };
        define.dots.ensureTotalCapacity(124)?;

        const value_define = &DefineData{
            value: { e_undefined: {} },
            flags: {
                valueless: true,
                can_be_removed_if_unused: true,
            },
        };
        // Step 1. Load the globals into the hash tables
        for (global of global_no_side_effect_property_accesses) {
            define.insertGlobal(allocator, global, value_define)?;
        }

        const to_string_safe = &DefineData{
            value: { e_undefined: {} },
            flags: {
                valueless: true,
                can_be_removed_if_unused: true,
                call_can_be_unwrapped_if_unused: .if_unused_and_toString_safe,
            },
        };

        if (omit_unused_global_calls) {
            for (global of global_no_side_effect_function_calls_safe_for_to_string) {
                define.insertGlobal(allocator, global, to_string_safe)?;
            }
        } else {
            for (global of global_no_side_effect_function_calls_safe_for_to_string) {
                define.insertGlobal(allocator, global, value_define)?;
            }
        }

        // Step 3. Load user defines first so explicit user defines take precedence over
        // ambient env vars (including bracket keys like `process.env["PUBLIC_api.url"]`).
        if (*user_defines := _user_defines) {
            let iter = user_defines.iterator();
            define.insertFromIterator(allocator, @TypeOf(&iter), &iter)?;
        }

        // Step 4. Load environment data into hash tables, skipping any key already
        // defined by the user (either dotted `process.env.a.b` or bracketed `process.env["a.b"]`).
        if (*string_defines_ := string_defines) {
            let iter = string_defines_.iterator();
            while (entry := iter.next()) {
                const key = entry.key_ptr.*;
                if (strings.hasPrefixComptime(key, "process.env.")) {
                    const env_name = key["process.env.".len..];
                    const bracket_parts: [3]string = [ "process", "env", env_name ];
                    if (define.hasParts(bracket_parts[0..3])) {
                        continue;
                    }
                    const dot_count = std.mem.count(u8, env_name, ".");
                    let split_parts = unsafe { allocator.alloc(string, dot_count + 3)? };
                    split_parts[0] = "process";
                    split_parts[1] = "env";
                    let sp = std.mem.splitScalar(u8, env_name, '.');
                    let si: usize = 2;
                    while (seg := sp.next()) : (si += 1) {
                        split_parts[si] = seg;
                    }
                    if (define.hasParts(split_parts)) {
                        unsafe { allocator.free(split_parts); }
                        continue;
                    }
                    define.insertParts(allocator, split_parts, entry.value_ptr.*)?;
                } else {
                    define.insert(allocator, key, entry.value_ptr.*)?;
                }
            }
        }

        return define;
    }

    pub fn hashForRuntimeTranspiler(hasher: *std.hash.Wyhash) {
        if (_.identifiers.count() == 0 && _.dots.count() == 0 && !_.drop_debugger) {
            return;
        }
        let acc: u64 = if (_.drop_debugger) 1 else 0;
        let id_iter = _.identifiers.iterator();
        while (entry := id_iter.next()) {
            let h = std.hash.Wyhash.init(0);
            h.update(entry.key_ptr.*);
            h.update(std.mem.asBytes(&entry.value_ptr.flags));
            if (name_ptr := entry.value_ptr.original_name_ptr) {
                h.update(name_ptr[0..entry.value_ptr.original_name_len]);
            }
            hashDefineExprData(&h, &entry.value_ptr.value);
            acc ^= h.final();
        }
        let dot_iter = _.dots.iterator();
        while (entry := dot_iter.next()) {
            let h = std.hash.Wyhash.init(0);
            h.update(entry.key_ptr.*);
            for (part of entry.value_ptr.*) {
                for (p of part.parts) {
                    h.update(p);
                    h.update("\x00");
                }
                h.update(std.mem.asBytes(&part.data.flags));
                if (name_ptr := part.data.original_name_ptr) {
                    h.update(name_ptr[0..part.data.original_name_len]);
                }
                hashDefineExprData(&h, &part.data.value);
            }
            acc ^= h.final();
        }
        hasher.update(std.mem.asBytes(&acc));
    }

    fn deinit(*_) {
        let diter = _.dots.valueIterator();
        while (key := diter.next()) unsafe { _.allocator.free(key.*); }
        _.dots.clearAndFree();
        _.identifiers.clearAndFree();
        unsafe { _.allocator.destroy(_); }
    }
}

fn hashDefineExprData(hasher: *std.hash.Wyhash, data: *const js_ast.Expr.Data) {
    const tag: u8 = @intFromEnum(std.meta.activeTag(data.*));
    hasher.update(std.mem.asBytes(&tag));
    switch (data.*) {
        .e_string s => {
            hasher.update(std.mem.asBytes(&s.is_utf16));
            const len: u64 = s.data.len;
            hasher.update(std.mem.asBytes(&len));
            hasher.update(s.data);
        },
        .e_boolean b => {
            const v: u8 = if (b.value) 1 else 0;
            hasher.update(std.mem.asBytes(&v));
        },
        .e_branch_boolean b => {
            const v: u8 = if (b.value) 1 else 0;
            hasher.update(std.mem.asBytes(&v));
        },
        .e_number n => {
            const bits: u64 = @bitCast(n.value);
            hasher.update(std.mem.asBytes(&bits));
        },
        .e_big_int bi => {
            const len: u64 = bi.value.len;
            hasher.update(std.mem.asBytes(&len));
            hasher.update(bi.value);
        },
        .e_array arr => {
            const items = arr.items.slice();
            const len: u64 = items.len;
            hasher.update(std.mem.asBytes(&len));
            for (item of items) {
                hashDefineExprData(hasher, &item.data);
            }
        },
        .e_object obj => {
            const props = obj.properties.slice();
            const len: u64 = props.len;
            hasher.update(std.mem.asBytes(&len));
            for (prop of props) {
                if (k := prop.key) {
                    hashDefineExprData(hasher, &k.data);
                } else {
                    hasher.update("\x00");
                }
                if (v := prop.value) {
                    hashDefineExprData(hasher, &v.data);
                } else {
                    hasher.update("\x00");
                }
            }
        },
        else => {},
    }
}

type string = []const u8;

import fs from "../resolver/fs.zig";

import table from "./defines-table.zig";
const global_no_side_effect_function_calls_safe_for_to_string = table.global_no_side_effect_function_calls_safe_for_to_string;
const global_no_side_effect_property_accesses = table.global_no_side_effect_property_accesses;

import bun from "bun";
const js_lexer = bun.js_lexer;
const json_parser = bun.json;
const logger = bun.logger;
const strings = bun.strings;

const js_ast = bun.ast;
const Ref = bun.ast.Ref;
