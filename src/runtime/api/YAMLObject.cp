// Source: bun-v1.5.0 src/runtime/api/YAMLObject.rs | Eco: bun-only
pub struct DeinitGuard<T> { ptr: (*T)?, ~init() { if (p := _.ptr) { p.deinit(); } } }

pub struct DerefGuard<T> {
    ptr: (*T)?,
    ~init() {
        if (p := _.ptr) {
            p.deref();
        }
    }
}

pub struct ExitGuard<T> {
    ptr: (*T)?,
    ~init() {
        if (p := _.ptr) {
            p.exit();
        }
    }
}

struct PropNewlineResult {
    needs_newline: bool,
    unwrapped: JSValue,
}

pub fn create(globalThis: *jsc.JSGlobalObject): jsc.JSValue {
    const object = JSValue.createEmptyObject(globalThis, 2);
    object.put(
        globalThis,
        ZigString.static("parse"),
        jsc.JSFunction.create(
            globalThis,
            "parse",
            parse,
            1,
            {},
        ),
    );
    object.put(
        globalThis,
        ZigString.static("stringify"),
        jsc.JSFunction.create(
            globalThis,
            "stringify",
            stringify,
            3,
            {},
        ),
    );

    return object;
}

pub fn stringify(global: *JSGlobalObject, callFrame: *jsc.CallFrame): JSError!JSValue {
    const args = callFrame.argumentsAsArray(3);
    const value = args[0];
    const replacer = args[1];
    const space_value = args[2];

    value.ensureStillAlive();

    if (value.isUndefined() || value.isSymbol() || value.isFunction()) {
        return JSValue.js_undefined;
    }

    if (!replacer.isUndefinedOrNull()) {
        return global.throw("YAML.stringify does not support the replacer argument", {});
    }

    let scope: bun.AllocationScope = .init(bun.default_allocator);
    let _scope_guard = DeinitGuard<bun.AllocationScope>{ ptr: unsafe { &scope } };

    let stringifier: Stringifier = .init(scope.allocator(), global, space_value)?;
    let _stringifier_guard = DeinitGuard<Stringifier>{ ptr: unsafe { &stringifier } };

    let ctx: StringifyCtx = {
        stringifier: unsafe { &stringifier },
        global: global,
        value: value,
        result: .zero,
        err: null,
    };

    MarkedArgumentBuffer.run(StringifyCtx, &ctx, &StringifyCtx.run);

    if (e := ctx.err) {
        return stringifyErrorToJSError(e, global);
    }

    return ctx.result;
}

struct StringifyCtx {
    stringifier: *Stringifier,
    global: *JSGlobalObject,
    value: JSValue,
    result: JSValue,
    err: StringifyError?,

    @callconv("c") static fn run(ctx: *StringifyCtx, args: *MarkedArgumentBuffer) {
        ctx.stringifier.findAnchorsAndAliases(ctx.global, ctx.value, .root, args) catch e => { ctx.err = e; return; };
        ctx.stringifier.stringifyValue(ctx.global, ctx.value) catch e => { ctx.err = e; return; };
        const res = ctx.stringifier.buildJSValue(ctx.global) catch e => { ctx.err = e; return; };
        ctx.result = res;
    }
}

fn stringifyErrorToJSError(e: anyerror, global: *JSGlobalObject): JSError {
    @branchHint(.cold);
    if (e == error.StackOverflow) return global.throwStackOverflow();
    if (e == error.OutOfMemory) return error.OutOfMemory;
    if (e == error.JSTerminated) return error.JSTerminated;
    return error.JSError;
}


pub enum YamlBase {
    dec,
    hex,
    oct,
}

pub enum AnchorOrigin {
    root,
    array_item,
    prop_value,
}

pub struct PropValue {
    prop_name: String,
    counter: usize,
    use_value_fallback: bool,
}

pub union(AnchorOrigin) Name {
    root: void,
    array_item: usize,
    prop_value: PropValue,
}

pub union(AnchorOrigin) ValueOrigin {
    root: void,
    array_item: void,
    prop_value: String,
}

pub struct AnchorAlias {
    anchored: bool,
    used: bool,
    name: Name,

    static fn init(origin: ValueOrigin): AnchorAlias {
        return {
            anchored: false,
            used: false,
            name: switch (origin) {
                .root => .root,
                .array_item => Name{ array_item: 0 },
                .prop_value => Name{ prop_value: PropValue{ prop_name: origin.prop_value, counter: 0, use_value_fallback: false } },
            },
        };
    }
}

pub fn spaceInit(global: *JSGlobalObject, space_value: JSValue): JSError!Space {
    const space = space_value.unwrapBoxedPrimitive(global)?;
    if (space.isNumber()) {
        const num_f = space.asNumber();
        if (!(num_f >= 1)) return Space.minified;
        return Space{ number: if (num_f > 10) 10 else @intFromFloat(num_f) };
    }

    if (space.isString()) {
        const str = space.toBunString(global)?;
        if (str.length() == 0) {
            str.deref();
            return Space.minified;
        }
        return Space{ str: str };
    }

    return Space.minified;
}

pub fn spaceDeinit(this_space: *Space) {
    switch (this_space.*) {
        .minified, .number => {},
        .str str => {
            str.deref();
        },
    }
}

pub union(enum) Space {
    minified: void,
    number: u32,
    str: String,

    pub const init = spaceInit;
    pub const deinit = spaceDeinit;
}

pub err StringifyError {
    JSError,
    JSTerminated,
    OutOfMemory,
    StackOverflow,
}
pub const PropIter = jsc.JSPropertyIterator({ skip_empty_name: false, include_value: true, include_symbols: false });

fn isValidAnchorName(str: String): bool {
    const len = str.length();
    if (len == 0) return false;
    let i: usize = 0;
    while (i < len) : (i += 1) {
        const c = str.charAt(i);
        if (c <= 0x20 || c == 0x7F || (c >= 0x80 && c <= 0x9F) || c == 0xFEFF || c == ',' || c == '[' || c == ']' || c == '{' || c == '}') return false;
    }
    return true;
}

fn isReservedAnchorName(bytes: []const u8): bool {
    const prefix_len: usize = if (std.mem.startsWith(u8, bytes, "item") && bytes.len > 4) 4 else if (std.mem.startsWith(u8, bytes, "value") && bytes.len > 5) 5 else return false;
    for (c of bytes[prefix_len..]) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

pub struct Stringifier {
    allocator: std.mem.Allocator,
    stack_check: bun.StackCheck,
    builder: wtf.StringBuilder.StringBuilder,
    indent: usize,
    seq_indent: usize,

    known_collections: std.AutoHashMap(JSValue, AnchorAlias),
    array_item_counter: usize,
    value_anchor_counter: usize,
    prop_names: bun.StringHashMap(usize),
    used_anchor_names: bun.StringHashMap(void),
    owned_anchor_names: std.array_list.Managed([]const u8),

    space: Space,

    static fn init(allocator: std.mem.Allocator, global: *JSGlobalObject, space_value: JSValue): JSError!Stringifier {
        let prop_names: bun.StringHashMap(usize) = bun.StringHashMap(usize).init(allocator);
        prop_names.put("root", 1)?;
        let used_anchor_names: bun.StringHashMap(void) = bun.StringHashMap(void).init(allocator);
        const unit_val: void = undefined;
        used_anchor_names.put("root", unit_val)?;
        return {
            allocator: allocator,
            stack_check: .init(),
            builder: .init(),
            indent: 0,
            seq_indent: 0,
            known_collections: .init(allocator),
            array_item_counter: 0,
            value_anchor_counter: 0,
            prop_names: prop_names,
            used_anchor_names: used_anchor_names,
            owned_anchor_names: std.array_list.Managed([]const u8).init(allocator),
            space: Space.init(global, space_value)?,
        };
    }

    fn buildJSValue(*_, global: *JSGlobalObject): JSError!JSValue {
        return _.builder.toString(global);
    }

    fn deinit(*_) {
        _.builder.deinit();
        _.known_collections.deinit();
        _.prop_names.deinit();
        _.used_anchor_names.deinit();
        for (k of _.owned_anchor_names.items) {
            unsafe { _.allocator.free(k); }
        }
        _.owned_anchor_names.deinit();
        _.space.deinit();
    }

    fn nextUniqueAnchor(*_, prefix: []const u8, counter: *usize): StringifyError!usize {
        const unit_val: void = undefined;
        while (true) {
            const c = counter.*;
            counter.* += 1;
            const candidate = std.fmt.allocPrint(_.allocator, "{s}{d}", { prefix, c })?;
            if (!_.used_anchor_names.contains(candidate)) {
                _.owned_anchor_names.append(candidate) catch e => {
                    unsafe { _.allocator.free(candidate); }
                    return e;
                };
                _.used_anchor_names.put(candidate, unit_val)?;
                return c;
            }
            unsafe { _.allocator.free(candidate); }
        }
    }

    fn findAnchorsAndAliases(*_, global: *JSGlobalObject, value: JSValue, origin: ValueOrigin, args: *MarkedArgumentBuffer): StringifyError!void {
        if (!_.stack_check.isSafeToRecurse()) return error.StackOverflow;
        const unwrapped = value.unwrapBoxedPrimitive(global)?;
        if (unwrapped.isNull() || unwrapped.isNumber() || unwrapped.isBoolean() || unwrapped.isString()) return;
        if (unwrapped.isBigInt()) return global.throw("YAML.stringify cannot serialize BigInt", {});
        if (comptime Environment.ci_assert) bun.assertWithLocation(unwrapped.isObject(), @src());

        const object_entry = _.known_collections.getOrPut(unwrapped)?;
        if (object_entry.found_existing) {
            if (object_entry.value_ptr.used) return;
            object_entry.value_ptr.used = true;
            const unit_val: void = undefined;

            switch (object_entry.value_ptr.name) {
                .root => {},
                .array_item => {
                    object_entry.value_ptr.name.array_item = _.nextUniqueAnchor("item", unsafe { &_.array_item_counter })?;
                },
                .prop_value => {
                    const prop_name = object_entry.value_ptr.name.prop_value.prop_name;
                    let utf8_slice = prop_name.toUTF8(_.allocator); defer utf8_slice.deinit();
                    const utf8 = utf8_slice.slice();
                    if (!isValidAnchorName(prop_name) || isReservedAnchorName(utf8)) {
                        object_entry.value_ptr.name.prop_value.counter = _.nextUniqueAnchor("value", unsafe { &_.value_anchor_counter })?;
                        object_entry.value_ptr.name.prop_value.use_value_fallback = true;
                        return;
                    }
                    if (name_entry := _.prop_names.getEntry(utf8)) {
                        object_entry.value_ptr.name.prop_value.counter = _.nextUniqueAnchor(name_entry.key_ptr.*, name_entry.value_ptr)?;
                    } else {
                        const owned = unsafe { _.allocator.dupe(u8, utf8)? };
                        _.owned_anchor_names.append(owned) catch e => { unsafe { _.allocator.free(owned); } return e; };
                        const name_entry = _.prop_names.getOrPut(owned)?;
                        if (!_.used_anchor_names.contains(owned)) {
                            name_entry.value_ptr.* = 1; _.used_anchor_names.put(owned, unit_val)?; object_entry.value_ptr.name.prop_value.counter = 0;
                        } else {
                            name_entry.value_ptr.* = 1; object_entry.value_ptr.name.prop_value.counter = _.nextUniqueAnchor(owned, name_entry.value_ptr)?;
                        }
                    }
                    object_entry.value_ptr.name.prop_value.use_value_fallback = false;
                },
            }
            return;
        }

        args.append(unwrapped);
        object_entry.value_ptr.* = AnchorAlias.init(origin);

        if (unwrapped.isArray()) {
            let iter = unwrapped.arrayIterator(global)?;
            while (item := iter.next()?) {
                if (item.isUndefined() || item.isSymbol() || item.isFunction()) continue;
                _.findAnchorsAndAliases(global, item, .array_item, args)?;
            }
            return;
        }

        let iter_props: PropIter = (PropIter.init(global, (unwrapped.toObject(global))?))?;
        let _iter_props_guard = DeinitGuard<PropIter>{ ptr: unsafe { &iter_props } };
        while (prop_name := iter_props.next()?) {
            if (iter_props.value.isUndefined() || iter_props.value.isSymbol() || iter_props.value.isFunction()) continue;
            _.findAnchorsAndAliases(global, iter_props.value, ValueOrigin{ prop_value: prop_name }, args)?;
        }
    }


    fn stringifyValue(*_, global: *JSGlobalObject, value: JSValue): StringifyError!void {
        if (!_.stack_check.isSafeToRecurse()) {
            return error.StackOverflow;
        }

        const unwrapped = value.unwrapBoxedPrimitive(global)?;
        return _.stringifyUnwrappedValue(global, unwrapped);
    }

    fn stringifyUnwrappedValue(*_, global: *JSGlobalObject, unwrapped: JSValue): StringifyError!void {
        if (!_.stack_check.isSafeToRecurse()) {
            return error.StackOverflow;
        }

        if (unwrapped.isNull()) {
            _.builder.append(.latin1, "null");
            return;
        }

        if (unwrapped.isNumber()) {
            if (unwrapped.isInt32()) {
                _.builder.append(.@"int", unwrapped.asInt32());
                return;
            }

            const num = unwrapped.asNumber();
            if (std.math.isNegativeInf(num)) {
                _.builder.append(.latin1, "-.inf");
                // } else if (std.math.isPositiveInf(num)) {
                //     builder.append(.latin1, "+.inf");
            } else if (std.math.isInf(num)) {
                _.builder.append(.latin1, ".inf");
            } else if (std.math.isNan(num)) {
                _.builder.append(.latin1, ".nan");
            } else if (std.math.isNegativeZero(num)) {
                _.builder.append(.latin1, "-0");
            } else if (std.math.isPositiveZero(num)) {
                _.builder.append(.latin1, "0");
            } else {
                let num_str = unwrapped.toBunString(global)?;
                let _num_str_guard = DerefGuard<String>{ ptr: unsafe { &num_str } };
                _.builder.append(.latin1, num_str.latin1());
            }
            return;
        }

        if (unwrapped.isBigInt()) {
            return global.throw("YAML.stringify cannot serialize BigInt", {});
        }

        if (unwrapped.isBoolean()) {
            if (unwrapped.asBoolean()) {
                _.builder.append(.latin1, "true");
            } else {
                _.builder.append(.latin1, "false");
            }
            return;
        }

        if (unwrapped.isString()) {
            let value_str = unwrapped.toBunString(global)?;
            let _value_str_guard = DerefGuard<String>{ ptr: unsafe { &value_str } };

            _.appendString(value_str);
            return;
        }

        if (comptime Environment.ci_assert) {
            bun.assertWithLocation(unwrapped.isObject(), @src());
        }

        let has_anchor: (*AnchorAlias)? = null;
        if (anchor := _.known_collections.getPtr(unwrapped)) {
            if (anchor.used) {
                has_anchor = anchor;
            }
        }

        if (anchor := has_anchor) {
            _.builder.append(.lchar, if (anchor.anchored) '*' else '&');

            switch (anchor.name) {
                .root => {
                    _.builder.append(.latin1, "root");
                },
                .array_item => {
                    _.builder.append(.latin1, "item");
                    _.builder.append(.@"usize", anchor.name.array_item);
                },
                .prop_value prop_value => {
                    if (prop_value.use_value_fallback || prop_value.prop_name.length() == 0) {
                        _.builder.append(.latin1, "value");
                        _.builder.append(.@"usize", prop_value.counter);
                    } else {
                        _.builder.append(.@"string", anchor.name.prop_value.prop_name);
                        if (anchor.name.prop_value.counter != 0) {
                            _.builder.append(.@"usize", anchor.name.prop_value.counter);
                        }
                    }
                },
            }

            if (anchor.anchored) {
                return;
            }

            switch (_.space) {
                .minified => {
                    _.builder.append(.lchar, ' ');
                },
                .number, .str => {
                    _.newline();
                },
            }
            anchor.anchored = true;
        }

        if (unwrapped.isArray()) {
            let iter = unwrapped.arrayIterator(global)?;

            if (iter.len == 0) {
                _.builder.append(.latin1, "[]");
                return;
            }

            switch (_.space) {
                .minified => {
                    _.builder.append(.lchar, '[');
                    let first = true;
                    while (item := iter.next()?) {
                        if (item.isUndefined() || item.isSymbol() || item.isFunction()) {
                            continue;
                        }

                        if (!first) {
                            _.builder.append(.lchar, ',');
                        }
                        first = false;

                        _.stringifyValue(global, item)?;
                    }
                    _.builder.append(.lchar, ']');
                },
                .number, .str => {
                    _.builder.ensureUnusedCapacity(iter.len * "- ".len);
                    let first = true;
                    while (item := iter.next()?) {
                        if (item.isUndefined() || item.isSymbol() || item.isFunction()) {
                            continue;
                        }

                        if (!first) {
                            _.newline();
                        }
                        first = false;

                        _.builder.append(.latin1, "- ");

                        // don't need to print a newline here for any value

                        _.seq_indent += 2;
                        _.stringifyValue(global, item)?;
                        _.seq_indent -= 2;
                    }
                    if (first) {
                        _.builder.append(.latin1, "[]");
                    }
                },
            }

            return;
        }

        let iter_props: PropIter = (PropIter.init(
            global,
            (unwrapped.toObject(global))?,
        ))?;
        let _iter_props_guard = DeinitGuard<PropIter>{ ptr: unsafe { &iter_props } };

        if (iter_props.len == 0) {
            _.builder.append(.latin1, "{}");
            return;
        }

        switch (_.space) {
            .minified => {
                _.builder.append(.lchar, '{');
                let first = true;
                while (prop_name := iter_props.next()?) {
                    if (iter_props.value.isUndefined() || iter_props.value.isSymbol() || iter_props.value.isFunction()) {
                        continue;
                    }

                    if (!first) {
                        _.builder.append(.lchar, ',');
                    }
                    first = false;

                    _.appendString(prop_name);
                    _.builder.append(.latin1, ": ");

                    _.stringifyValue(global, iter_props.value)?;
                }
                _.builder.append(.lchar, '}');
            },
            .number, .str => {
                _.builder.ensureUnusedCapacity(iter_props.len * ": ".len);

                let first = true;
                while (prop_name := iter_props.next()?) {
                    if (iter_props.value.isUndefined() || iter_props.value.isSymbol() || iter_props.value.isFunction()) {
                        continue;
                    }

                    if (!first) {
                        _.newline();
                    }
                    first = false;

                    _.appendString(prop_name);
                    const nl = _.propValueNeedsNewline(global, iter_props.value)?;
                    if (nl.needs_newline) {
                        _.builder.append(.lchar, ':');
                        _.indent += 1;
                        _.newline();
                        _.stringifyUnwrappedValue(global, nl.unwrapped)?;
                        _.indent -= 1;
                    } else {
                        _.builder.append(.latin1, ": ");
                        _.indent += 1;
                        _.stringifyUnwrappedValue(global, nl.unwrapped)?;
                        _.indent -= 1;
                    }
                }
                if (first) {
                    _.builder.append(.latin1, "{}");
                }
            },
        }
    }

    /// Does this object property value need a newline? True for non-empty or anchored/aliased arrays and objects.
    fn propValueNeedsNewline(*_, global: *JSGlobalObject, value: JSValue): JSError!PropNewlineResult {
        if (value.isNumber() || value.isBoolean() || value.isNull() || value.isString()) {
            return PropNewlineResult{ needs_newline: false, unwrapped: value };
        }
        const unwrapped = value.unwrapBoxedPrimitive(global)?;
        if (unwrapped.isNumber() || unwrapped.isBoolean() || unwrapped.isNull() || unwrapped.isString()) {
            return PropNewlineResult{ needs_newline: false, unwrapped: unwrapped };
        }
        if (anchor := _.known_collections.getPtr(unwrapped)) {
            if (anchor.used) {
                return PropNewlineResult{ needs_newline: true, unwrapped: unwrapped };
            }
        }
        if (unwrapped.isArray()) {
            let iter = unwrapped.arrayIterator(global)?;
            while (item := iter.next()?) {
                if (!item.isUndefined() && !item.isSymbol() && !item.isFunction()) {
                    return PropNewlineResult{ needs_newline: true, unwrapped: unwrapped };
                }
            }
            return PropNewlineResult{ needs_newline: false, unwrapped: unwrapped };
        }
        let iter_props: PropIter = (PropIter.init(
            global,
            (unwrapped.toObject(global))?,
        ))?;
        let _iter_props_guard = DeinitGuard<PropIter>{ ptr: unsafe { &iter_props } };
        while (prop := iter_props.next()?) {
            * = prop;
            if (!iter_props.value.isUndefined() && !iter_props.value.isSymbol() && !iter_props.value.isFunction()) {
                return PropNewlineResult{ needs_newline: true, unwrapped: unwrapped };
            }
        }
        return PropNewlineResult{ needs_newline: false, unwrapped: unwrapped };
    }

    fn newline(*_) {
        const indent_count = _.indent;
        const extra_spaces = _.seq_indent;

        switch (_.space) {
            .minified => {},
            .number space_num => {
                _.builder.append(.lchar, '\n');
                const total_spaces = indent_count * space_num + extra_spaces;
                _.builder.ensureUnusedCapacity(total_spaces);
                for (loop_num of 0..total_spaces) {
                    _.builder.append(.lchar, ' ');
                }
            },
            .str space_str => {
                _.builder.append(.lchar, '\n');

                const clamped = if (space_str.length() > 10)
                    space_str.substringWithLen(0, 10)
                else
                    space_str;

                _.builder.ensureUnusedCapacity(indent_count * clamped.length() + extra_spaces);
                for (loop_str of 0..indent_count) {
                    _.builder.append(.@"string", clamped);
                }
                for (loop_extra of 0..extra_spaces) {
                    _.builder.append(.lchar, ' ');
                }
            },
        }
    }

    fn appendDoubleQuotedString(*_, str: String) {
        _.builder.append(.lchar, '"');

        let i: usize = 0;
        while (i < str.length()) : (i += 1) {
            const c = str.charAt(i);

            switch (c) {
                0x00 => _.builder.append(.latin1, "\\0"),
                0x01 => _.builder.append(.latin1, "\\x01"),
                0x02 => _.builder.append(.latin1, "\\x02"),
                0x03 => _.builder.append(.latin1, "\\x03"),
                0x04 => _.builder.append(.latin1, "\\x04"),
                0x05 => _.builder.append(.latin1, "\\x05"),
                0x06 => _.builder.append(.latin1, "\\x06"),
                0x07 => _.builder.append(.latin1, "\\a"), // bell
                0x08 => _.builder.append(.latin1, "\\b"), // backspace
                0x09 => _.builder.append(.latin1, "\\t"), // tab
                0x0a => _.builder.append(.latin1, "\\n"), // line feed
                0x0b => _.builder.append(.latin1, "\\v"), // vertical tab
                0x0c => _.builder.append(.latin1, "\\f"), // form feed
                0x0d => _.builder.append(.latin1, "\\r"), // carriage return
                0x0e => _.builder.append(.latin1, "\\x0e"),
                0x0f => _.builder.append(.latin1, "\\x0f"),
                0x10 => _.builder.append(.latin1, "\\x10"),
                0x11 => _.builder.append(.latin1, "\\x11"),
                0x12 => _.builder.append(.latin1, "\\x12"),
                0x13 => _.builder.append(.latin1, "\\x13"),
                0x14 => _.builder.append(.latin1, "\\x14"),
                0x15 => _.builder.append(.latin1, "\\x15"),
                0x16 => _.builder.append(.latin1, "\\x16"),
                0x17 => _.builder.append(.latin1, "\\x17"),
                0x18 => _.builder.append(.latin1, "\\x18"),
                0x19 => _.builder.append(.latin1, "\\x19"),
                0x1a => _.builder.append(.latin1, "\\x1a"),
                0x1b => _.builder.append(.latin1, "\\e"), // escape
                0x1c => _.builder.append(.latin1, "\\x1c"),
                0x1d => _.builder.append(.latin1, "\\x1d"),
                0x1e => _.builder.append(.latin1, "\\x1e"),
                0x1f => _.builder.append(.latin1, "\\x1f"),
                0x22 => _.builder.append(.latin1, "\\\""), // "
                0x5c => _.builder.append(.latin1, "\\\\"), // \
                0x7f => _.builder.append(.latin1, "\\x7f"), // delete
                0x85 => _.builder.append(.latin1, "\\N"), // next line
                0xa0 => _.builder.append(.latin1, "\\_"), // non-breaking space
                0x2028 => _.builder.append(.latin1, "\\L"), // line separator
                0x2029 => _.builder.append(.latin1, "\\P"), // paragraph separator

                else => _.builder.append(.uchar, c),
            }
        }

        _.builder.append(.lchar, '"');
    }

    fn appendString(*_, str: String) {
        if (stringNeedsQuotes(str)) {
            _.appendDoubleQuotedString(str);
            return;
        }
        _.builder.append(.@"string", str);
    }

    static fn stringNeedsQuotes(str: String): bool {
        if (str.isEmpty()) {
            return true;
        }

        switch (str.charAt(str.length() - 1)) {
            // whitespace characters
            ' ',
            '\t',
            '\n',
            '\r',
            // trailing colon can be misinterpreted as a mapping indicator
            // https://github.com/oven-sh/bun/issues/25439
            ':'
            => { return true; },
            else => {},
        }

        switch (str.charAt(0)) {
            // starting with an indicator character requires quotes
            '&',
            '*',
            '?',
            '|',
            '-',
            '<',
            '>',
            '!',
            '%',
            '@',
            ':',
            ',',
            '[',
            ']',
            '{',
            '}',
            '#',
            '\'',
            '"',
            '`',
            // starting with whitespace requires quotes
            ' ',
            '\t',
            '\n',
            '\r'
            => { return true; },

            else => {},
        }

        const keywords: [32][]const u8 = [
            "true",
            "True",
            "TRUE",
            "false",
            "False",
            "FALSE",
            "yes",
            "Yes",
            "YES",
            "no",
            "No",
            "NO",
            "on",
            "On",
            "ON",
            "off",
            "Off",
            "OFF",
            "n",
            "N",
            "y",
            "Y",
            "null",
            "Null",
            "NULL",
            "~",
            ".inf",
            ".Inf",
            ".INF",
            ".nan",
            ".NaN",
            ".NAN",
        ];

        inline for (keyword of keywords) {
            if (str.eqlComptime(keyword)) {
                return true;
            }
        }

        let i: usize = 0;
        while (i < str.length()) {
            switch (str.charAt(i)) {
                // flow indicators need to be quoted always
                '{',
                '}',
                '[',
                ']',
                ','
                => { return true; },

                ':'
                => {
                    if (i + 1 < str.length()) {
                        switch (str.charAt(i + 1)) {
                            ' ',
                            '\t',
                            '\n',
                            '\r'
                            => { return true; },
                            else => {},
                        }
                    }
                    i += 1;
                },

                '#',
                '`',
                '\''
                => { return true; },

                '-' => {
                    if (i + 2 < str.length() && str.charAt(i + 1) == '-' && str.charAt(i + 2) == '-') {
                        if (i + 3 >= str.length()) {
                            return true;
                        }
                        switch (str.charAt(i + 3)) {
                            ' ',
                            '\t',
                            '\r',
                            '\n',
                            '[',
                            ']',
                            '{',
                            '}',
                            ','
                            => { return true; },
                            else => {},
                        }
                    }

                    if (i == 0 && stringIsNumber(str)) {
                        return true;
                    }
                    i += 1;
                },
                '.' => {
                    if (i + 2 < str.length() && str.charAt(i + 1) == '.' && str.charAt(i + 2) == '.') {
                        if (i + 3 >= str.length()) {
                            return true;
                        }
                        switch (str.charAt(i + 3)) {
                            ' ',
                            '\t',
                            '\r',
                            '\n',
                            '[',
                            ']',
                            '{',
                            '}',
                            ','
                            => { return true; },
                            else => {},
                        }
                    }

                    if (i == 0 && stringIsNumber(str)) {
                        return true;
                    }
                    i += 1;
                },

                '0'..='9' => {
                    if (i == 0 && stringIsNumber(str)) {
                        return true;
                    }
                    i += 1;
                },

                '+' => {
                    // Leading '+' followed by digits/dot parses as a positive number.
                    if (i == 0 && stringIsNumber(str)) {
                        return true;
                    }
                    i += 1;
                },

                0x00..=0x1f,
                0x22,
                0x7f,
                0x85,
                0xa0,
                0x2028,
                0x2029,
                0xfeff
                => { return true; },

                else => {
                    i += 1;
                },
            }
        }

        return false;
    }

    /// Returns true when `str` would be parsed back as a number by `YAML.parse`.
    ///
    /// This mirrors the rules in `src/interchange/yaml.zig`'s `tryResolveNumber`:
    /// - Optional leading sign, optionally followed by `.inf`/`.Inf`/`.INF` for signed infinity.
    /// - Otherwise a numeric mantissa: digits/`.`/`e`/`E`/hex letters, plus additional `+`/`-`
    ///   (the parser accepts any number of `+` after the leading sign as long as no `x` was
    ///   seen, and at most one additional `-`).
    /// - `0x` / `0X` → hex digits; `0o` / `0O` → octal digits.
    /// - Additionally, `wtf.parseDouble` is a prefix parser, so a leading numeric prefix is
    ///   enough for `YAML.parse` to resolve a number — e.g. `"1+5"` round-trips to `1`.
    ///   We err on the side of quoting when the parser's scanner would accept the full token
    ///   as `valid`.
}


    fn stringIsNumber(str: String): bool {
        const len = str.length();
        if (len == 0) return false;

        let i: usize = 0;

        // Optional leading sign.
        const first = str.charAt(0);
        const signed = first == '+' || first == '-';
        if (signed) {
            i = 1;
            if (i >= len) return false; // bare "+" / "-" isn't a number
            // Signed special floats: "+.inf", "+.Inf", "+.INF" (and the '-' variants).
            // The parser also rejects ".nan" after a sign, so we only check ".inf" here.
            if (str.charAt(i) == '.' && isInfSuffix(str, i)) return true;
        }

        // Hex / octal base prefix.
        let base: YamlBase = YamlBase.dec;
        if (i + 1 < len && str.charAt(i) == '0') {
            switch (str.charAt(i + 1)) {
                'x', 'X' => {
                    base = YamlBase.hex;
                    i += 2;
                    if (i >= len) return false; // "0x" alone isn't hex
                },
                'o', 'O' => {
                    base = YamlBase.oct;
                    i += 2;
                    if (i >= len) return false; // "0o" alone isn't oct
                },
                else => {},
            }
        }

        // Scan the rest. Track the minimal state the parser uses to decide validity.
        let saw_dot = false;
        let saw_exp = false;
        let saw_minus_after_sign = false;

        while (i < len) : (i += 1) {
            const c = str.charAt(i);
            switch (c) {
                '0'...'9' => {},
                'a'...'d', 'f', 'A'...'D', 'F' => {
                    // Hex digits only valid in hex base.
                    if (base != YamlBase.hex) return false;
                },
                'e', 'E' => {
                    if (base == YamlBase.dec) {
                        if (saw_exp) return false;
                        saw_exp = true;
                    }
                    // In hex base, 'e'/'E' are just hex digits.
                },
                '.' => {
                    if (saw_dot || base != YamlBase.dec) return false;
                    saw_dot = true;
                },
                '+' => {
                    // Parser rule: '+' accepted unless we're in hex base.
                    if (base == YamlBase.hex) return false;
                },
                '-' => {
                    // Parser rule: at most one '-' after the leading sign.
                    if (saw_minus_after_sign) return false;
                    saw_minus_after_sign = true;
                },
                else => {
                    return false;
                },
            }
        }
        return true;
    }

    /// True if the three chars after position `i` (which is a `.`) spell "inf", "Inf",
    /// or "INF" — the suffix the YAML parser accepts after a signed `.` to mean
    /// +/- infinity. Over-matches `+.infX` etc., which is harmless for the quoting
    /// decision.
    fn isInfSuffix(str: String, i: usize): bool {
        if (i + 4 > str.length()) return false;
        const a = str.charAt(i + 1);
        const b = str.charAt(i + 2);
        const c = str.charAt(i + 3);
        return (a == 'i' && b == 'n' && c == 'f') ||
            (a == 'I' && b == 'n' && c == 'f') ||
            (a == 'I' && b == 'N' && c == 'F');
    }pub fn parse(
    global: *jsc.JSGlobalObject,
    callFrame: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    let arena_allocator = bun.ArenaAllocator.init(bun.default_allocator);
    let _arena_guard = DeinitGuard<bun.ArenaAllocator>{ ptr: unsafe { &arena_allocator } };
    const allocator = arena_allocator.allocator();

    let ast_memory_allocator = unsafe { bun.handleOom(allocator.create(ast.ASTMemoryAllocator)) };
    let ast_scope = ast_memory_allocator.enter(allocator);
    let _ast_scope_guard = ExitGuard<@TypeOf(ast_scope)>{ ptr: unsafe { &ast_scope } };

    const input_value = callFrame.argumentsAsArray(1)[0];

    if (blob := input_value.@"as"(jsc.WebCore.Blob)) {
        if (blob.needsToReadFile() || blob.isS3()) {
            return global.throwInvalidArguments("File blob cannot be used here", .{});
        }
    }

    const maybe_input = jsc.Node.BlobOrStringOrBuffer.fromJS(global, arena_allocator.allocator(), input_value)?;
    let input: jsc.Node.BlobOrStringOrBuffer = undefined;
    if (v := maybe_input) {
        input = v;
    } else {
        let str = input_value.toBunString(global)?;
        let _str_guard = DerefGuard<String>{ ptr: unsafe { &str } };
        input = jsc.Node.BlobOrStringOrBuffer{ string_or_buffer: .{ .string = str.toSlice(arena_allocator.allocator()) } };
    }
    let _input_guard = DeinitGuard<jsc.Node.BlobOrStringOrBuffer>{ ptr: unsafe { &input } };

    let input_bytes = input.slice();
    if (ab := input_value.asArrayBuffer(global)) {
        if (ab.shared) {
            input_bytes = unsafe { bun.handleOom(arena_allocator.allocator().dupe(u8, input_bytes)) };
        }
    }
    if (input_bytes.len > std.math.maxInt(i32)) {
        return global.throwRangeError(@as(i64, @intCast(@min(input_bytes.len, @as(usize, std.math.maxInt(i64))))), .{ .field_name = "input.byteLength", .max = std.math.maxInt(i32) });
    }

    let log = logger.Log.init(bun.default_allocator);
    let _log_guard = DeinitGuard<logger.Log>{ ptr: unsafe { &log } };

    const source = &logger.Source.initPathString("input.yaml", input_bytes);

    const root = bun.interchange.yaml.YAML.parse(source, &log, arena_allocator.allocator()) catch e => {
        if (e == error.OutOfMemory) return error.OutOfMemory;
        if (e == error.StackOverflow) return global.throwStackOverflow();
        if (log.msgs.items.len > 0) {
            const first_msg = log.msgs.items[0];
            const error_text = first_msg.data.text;
            return global.throwValue(global.createSyntaxErrorInstance("YAML Parse error: {s}", { error_text }));
        }
        return global.throwValue(global.createSyntaxErrorInstance("YAML Parse error: Unable to parse YAML string", {}));
    };

    let ctx: ParserCtx = {
        seen_objects: .init(arena_allocator.allocator()),
        stack_check: .init(),
        global: global,
        root: root,
        result: .zero,
        pending: std.array_list.Managed(PendingProperty).init(arena_allocator.allocator()),
    };
    let _ctx_guard = DeinitGuard<ParserCtx>{ ptr: unsafe { &ctx } };

    MarkedArgumentBuffer.run(ParserCtx, &ctx, &ParserCtx.run);

    return ctx.result;
}

type SeenObjectPtr = *!;

struct PendingProperty {
    mapping: JSValue,
    key: JSValue,
    value: JSValue,
}

struct ParserCtx {
    seen_objects: std.AutoHashMap(SeenObjectPtr, JSValue),
    stack_check: bun.StackCheck,

    global: *JSGlobalObject,
    root: Expr,

    result: JSValue,
    pending: std.array_list.Managed(PendingProperty),

    static fn deinit(ctx: *ParserCtx) {
        ctx.seen_objects.deinit();
        ctx.pending.deinit();
    }

    @callconv("c") static fn run(ctx: *ParserCtx, args: *MarkedArgumentBuffer) {
        const parsed = ctx.toJS(args, ctx.root) catch e => {
            if (e == error.OutOfMemory) {
                ctx.result = ctx.global.throwOutOfMemoryValue();
                return;
            } else if (e == error.JSError || e == error.JSTerminated) {
                ctx.result = .zero;
                return;
            } else if (e == error.StackOverflow) {
                const _err = ctx.global.throwStackOverflow();
                * = &_err;
                ctx.result = .zero;
                return;
            }
            unreachable;
        };
        for (p of ctx.pending.items) {
            let key_str = p.key.toBunString(ctx.global) catch |e| {
                * = e;
                ctx.result = .zero;
                return;
            };
            let _key_str_guard = DerefGuard<String>{ ptr: unsafe { &key_str } };
            p.mapping.putMayBeIndex(ctx.global, &key_str, p.value) catch |e| {
                * = e;
                ctx.result = .zero;
                return;
            };
        }
        ctx.result = parsed;
    }

    const ToJSError = error{ JSError, OutOfMemory, JSTerminated, StackOverflow };

    static fn toJS(ctx: *ParserCtx, args: *MarkedArgumentBuffer, expr: Expr): ToJSError!JSValue {
        if (!ctx.stack_check.isSafeToRecurse()) {
            return error.StackOverflow;
        }
        switch (expr.data) {
            .e_null => {
                return JSValue.null;
            },
            .e_boolean boolean => {
                return JSValue.jsBoolean(boolean.value);
            },
            .e_number number => {
                return JSValue.jsNumber(number.value);
            },
            .e_string str => {
                return str.toJS(bun.default_allocator, ctx.global);
            },
            .e_array => {
                if (arr := ctx.seen_objects.get(expr.data.e_array)) {
                    return arr;
                }

                let arr = JSValue.createEmptyArray(ctx.global, expr.data.e_array.items.len)?;

                args.append(arr);
                ctx.seen_objects.put(expr.data.e_array, arr)?;

                let idx: usize = 0;
                for (item of expr.data.e_array.slice()) {
                    const i: u32 = @as(u32, @truncate(idx));
                    const value = ctx.toJS(args, item)?;
                    arr.putIndex(ctx.global, i, value)?;
                    idx += 1;
                }

                return arr;
            },
            .e_object => {
                if (obj := ctx.seen_objects.get(expr.data.e_object)) {
                    return obj;
                }

                let obj = JSValue.createEmptyObject(ctx.global, expr.data.e_object.properties.len);

                args.append(obj);
                ctx.seen_objects.put(expr.data.e_object, obj)?;

                let is_pending = false;
                for (prop of expr.data.e_object.properties.slice()) {
                    const key_expr = prop.key.?;
                    const value_expr = prop.value.?;

                    const key = ctx.toJS(args, key_expr)?;
                    const value = ctx.toJS(args, value_expr)?;

                    is_pending = is_pending || key.isObject();
                    if (is_pending) {
                        args.append(key);
                        args.append(value);
                        ctx.pending.append(PendingProperty{
                            mapping: obj,
                            key: key,
                            value: value,
                        })?;
                        continue;
                    }

                    let key_str = key.toBunString(ctx.global)?;
                    let _key_str_guard = DerefGuard<String>{ ptr: unsafe { &key_str } };

                    obj.putMayBeIndex(ctx.global, &key_str, value)?;
                }

                return obj;
            },

            // unreachable. the yaml AST does not use any other
            // expr types
            else => {
                return JSValue.js_undefined;
            },
        }
    }
}


import bun from "bun";
const Environment = bun.Environment;
const JSError = bun.JSError;
const String = bun.String;
const default_allocator = bun.default_allocator;
const logger = bun.logger;
const YAML = bun.interchange.yaml.YAML;

const ast = bun.ast;
const Expr = ast.Expr;

const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const MarkedArgumentBuffer = jsc.MarkedArgumentBuffer;
const ZigString = jsc.ZigString;
const wtf = bun.jsc.wtf;
