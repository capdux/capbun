// This implements the JavaScript SourceMap class from Node.js.
import std from "std";
import bun from "bun";

const jsc = bun.jsc;
const CallFrame = jsc.CallFrame;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const Mapping = bun.SourceMap.Mapping;

extern fn Bun__createNodeModuleSourceMapOriginObject(
    globalObject: *JSGlobalObject,
    name: JSValue,
    line: JSValue,
    column: JSValue,
    source: JSValue,
): JSValue;

extern fn Bun__createNodeModuleSourceMapEntryObject(
    globalObject: *JSGlobalObject,
    generatedLine: JSValue,
    generatedColumn: JSValue,
    originalLine: JSValue,
    originalColumn: JSValue,
    source: JSValue,
    name: JSValue,
): JSValue;

pub let @"--enable-source-maps" = false;

pub const js = jsc.Codegen.JSSourceMap;
pub const fromJS = js.fromJS;
pub const fromJSDirect = js.fromJSDirect;
pub const toJS = js.toJS;

struct DerefGuard<T> {
    ptr: *T!?,
    ~init() {
        if (p := _.ptr) p.deref();
    }
}

struct DeinitGuard<T> {
    ptr: *T!?,
    ~init() {
        if (p := _.ptr) p.deinit();
    }
}

struct StringListGuard {
    ptr: *std.array_list.Managed(bun.String)!?,
    ~init() {
        if (list := _.ptr) {
            for (*str of list.items) str.deref();
            list.deinit();
        }
    }
}

@root struct JSSourceMap {
    sourcemap: *bun.SourceMap.ParsedSourceMap,
    sources: []bun.String = [],
    names: []bun.String = [],

    static fn findSourceMap(
        globalObject: *JSGlobalObject,
        callFrame: *CallFrame,
    ): JSValue ! bun.JSError {
        if (!@field(@This(), "--enable-source-maps")) {
            return JSValue.js_undefined;
        }

        const source_url_value = callFrame.argument(0);
        if (!source_url_value.isString()) {
            return JSValue.js_undefined;
        }

        let source_url_string = bun.String.fromJS(source_url_value, globalObject)?;
        let _source_url_string_guard = DerefGuard<bun.String>{ ptr: &source_url_string };

        let source_url_slice = source_url_string.toUTF8(bun.default_allocator);
        let _source_url_slice_guard = DeinitGuard<@TypeOf(source_url_slice)>{ ptr: &source_url_slice };

        let source_url: []const u8 = source_url_slice.slice();
        if (bun.strings.hasPrefix(source_url, "node:") || bun.strings.hasPrefix(source_url, "bun:") || bun.strings.hasPrefix(source_url, "data:")) {
            return JSValue.js_undefined;
        }

        if (source_url_index := bun.strings.indexOf(source_url, "://")) {
            if (bun.strings.eqlComptime(source_url[0..source_url_index], "file")) {
                const path = bun.jsc.URL.pathFromFileURL(source_url_string);

                if (path.tag == .Dead) {
                    return globalObject.ERR(.INVALID_URL, "Invalid URL: {s}", [source_url]).throw();
                }

                source_url_string.deref();
                source_url_slice.deinit();
                source_url_string = path;
                source_url_slice = path.toUTF8(bun.default_allocator);
                source_url = source_url_slice.slice();
            }
        }

        const vm = globalObject.bunVM();
        const source_map_opt = vm.source_mappings.get(source_url);
        if (source_map_opt == null) {
            return JSValue.js_undefined;
        }
        const source_map = source_map_opt.?;
        let fake_sources_array = bun.default_allocator.alloc(bun.String, 1) catch {
            return globalObject.throwOutOfMemory();
        };
        fake_sources_array[0] = source_url_string.dupeRef();

        const instance = bun.new(JSSourceMap, {
            sourcemap: source_map,
            sources: fake_sources_array,
            names: [],
        });

        return instance.toJS(globalObject);
    }

    pub static fn constructor(
        globalObject: *JSGlobalObject,
        callFrame: *CallFrame,
        thisValue: JSValue,
    ): *JSSourceMap ! bun.JSError {
        const payload_arg = callFrame.argument(0);
        const options_arg = callFrame.argument(1);

        globalObject.validateObject("payload", payload_arg, {})?;

        let line_lengths: JSValue = JSValue.zero;
        if (options_arg.isObject()) {
            if (lengths := options_arg.getIfPropertyExists(globalObject, "lineLengths")?) {
                if (lengths.jsType().isArray()) {
                    line_lengths = lengths;
                }
            }
        }

        let arena_alloc = bun.ArenaAllocator.init(bun.default_allocator);
        let _arena_guard = DeinitGuard<bun.ArenaAllocator>{ ptr: &arena_alloc };
        const arena_allocator = arena_alloc.allocator();

        const mappings_opt = payload_arg.getStringish(globalObject, "mappings")?;
        if (mappings_opt == null) {
            return globalObject.throwInvalidArguments("payload 'mappings' must be a string", {});
        }
        let mappings_value = mappings_opt.?;
        let _mappings_val_guard = DerefGuard<bun.String>{ ptr: &mappings_value };

        let mappings_str = mappings_value.toUTF8(arena_allocator);
        let _mappings_str_guard = DeinitGuard<@TypeOf(mappings_str)>{ ptr: &mappings_str };

        let names = std.array_list.Managed(bun.String).init(bun.default_allocator);
        let names_guard = StringListGuard{ ptr: &names };

        let sources = std.array_list.Managed(bun.String).init(bun.default_allocator);
        let sources_guard = StringListGuard{ ptr: &sources };

        if (sources_value := payload_arg.getArray(globalObject, "sources")?) {
            let iter = sources_value.arrayIterator(globalObject)?;
            while (source := iter.next()?) {
                const source_str = source.toBunString(globalObject)?;
                sources.append(source_str)?;
            }
        }

        if (names_value := payload_arg.getArray(globalObject, "names")?) {
            let iter = names_value.arrayIterator(globalObject)?;
            while (name := iter.next()?) {
                const name_str = name.toBunString(globalObject)?;
                names.append(name_str)?;
            }
        }

        const parse_result = bun.SourceMap.Mapping.parse(
            bun.default_allocator,
            mappings_str.slice(),
            null,
            @intCast(sources.items.len),
            std.math.maxInt(i32),
            { allow_names: true, sort: true },
        );

        const mapping_list = switch (parse_result) {
            .success parsed => parsed,
            .fail fail => {
                if (loc := fail.loc.toNullable()) {
                    return globalObject.throwValue(globalObject.createSyntaxErrorInstance("{s} at {d}", [fail.msg, loc.start]));
                }
                return globalObject.throwValue(globalObject.createSyntaxErrorInstance("{s}", [fail.msg]));
            },
        };

        const source_map = bun.new(JSSourceMap, {
            sourcemap: bun.new(bun.SourceMap.ParsedSourceMap, mapping_list),
            sources: sources.items,
            names: names.items,
        });
        names_guard.ptr = null;
        sources_guard.ptr = null;

        if (payload_arg != JSValue.zero) {
            js.payloadSetCached(thisValue, globalObject, payload_arg);
        }
        if (line_lengths != JSValue.zero) {
            js.lineLengthsSetCached(thisValue, globalObject, line_lengths);
        }

        return source_map;
    }

    pub fn memoryCost(*_): usize {
        return @sizeOf(JSSourceMap) + _.sources.len * @sizeOf(bun.String) + _.sourcemap.memoryCost();
    }

    pub fn estimatedSize(*_): usize {
        return _.memoryCost();
    }

    pub fn getPayload(*_, globalObject: *JSGlobalObject): JSValue {
        * = globalObject;
        return JSValue.js_undefined;
    }

    pub fn getLineLengths(*_, globalObject: *JSGlobalObject): JSValue {
        * = globalObject;
        return JSValue.js_undefined;
    }

    static fn getLineColumn(globalObject: *JSGlobalObject, callFrame: *CallFrame): [2]i32 ! bun.JSError {
        const line_number_value = callFrame.argument(0);
        const column_number_value = callFrame.argument(1);

        return [
            line_number_value.coerce(i32, globalObject)?,
            column_number_value.coerce(i32, globalObject)?,
        ];
    }

    fn mappingNameToJS(globalObject: *JSGlobalObject, mapping: *const Mapping): JSValue ! bun.JSError {
        const name_index = mapping.nameIndex();
        if (name_index >= 0) {
            if (name := _.sourcemap.mappings.getName(name_index)) {
                return bun.String.createUTF8ForJS(globalObject, name);
            } else {
                const index: usize = @intCast(name_index);
                if (index < _.names.len) {
                    return _.names[index].toJS(globalObject);
                }
            }
        }
        return JSValue.js_undefined;
    }

    fn sourceNameToJS(globalObject: *JSGlobalObject, mapping: *const Mapping): JSValue ! bun.JSError {
        const source_index = mapping.sourceIndex();
        const len_i32: i32 = @intCast(_.sources.len);
        if (source_index >= 0 && source_index < len_i32) {
            const idx: usize = @intCast(source_index);
            return _.sources[idx].toJS(globalObject);
        }

        return JSValue.js_undefined;
    }

    pub fn findOrigin(*_, globalObject: *JSGlobalObject, callFrame: *CallFrame): JSValue ! bun.JSError {
        const coords = getLineColumn(globalObject, callFrame)?;
        if (coords[0] < 0 || coords[1] < 0 || coords[0] == std.math.maxInt(i32) || coords[1] == std.math.maxInt(i32)) {
            return jsc.JSValue.createEmptyObject(globalObject, 0);
        }
        const mapping_opt = _.sourcemap.findMapping(.fromZeroBased(coords[0]), .fromZeroBased(coords[1]));
        if (mapping_opt == null) return jsc.JSValue.createEmptyObject(globalObject, 0);
        const mapping: Mapping = mapping_opt.?;
        const name = _.mappingNameToJS(globalObject, &mapping)?;
        const source = _.sourceNameToJS(globalObject, &mapping)?;
        return unsafe {
            Bun__createNodeModuleSourceMapOriginObject(
                globalObject,
                name,
                jsc.JSValue.jsNumber(mapping.originalLine()),
                jsc.JSValue.jsNumber(mapping.originalColumn()),
                source,
            )
        };
    }

    pub fn findEntry(*_, globalObject: *JSGlobalObject, callFrame: *CallFrame): JSValue ! bun.JSError {
        const coords = getLineColumn(globalObject, callFrame)?;
        if (coords[0] < 0 || coords[1] < 0 || coords[0] == std.math.maxInt(i32) || coords[1] == std.math.maxInt(i32)) {
            return jsc.JSValue.createEmptyObject(globalObject, 0);
        }
        const mapping_opt = _.sourcemap.findMapping(.fromZeroBased(coords[0]), .fromZeroBased(coords[1]));
        if (mapping_opt == null) return jsc.JSValue.createEmptyObject(globalObject, 0);
        const mapping: Mapping = mapping_opt.?;
        const name = _.mappingNameToJS(globalObject, &mapping)?;
        const source = _.sourceNameToJS(globalObject, &mapping)?;
        return unsafe {
            Bun__createNodeModuleSourceMapEntryObject(
                globalObject,
                jsc.JSValue.jsNumber(mapping.generatedLine()),
                jsc.JSValue.jsNumber(mapping.generatedColumn()),
                jsc.JSValue.jsNumber(mapping.originalLine()),
                jsc.JSValue.jsNumber(mapping.originalColumn()),
                source,
                name,
            )
        };
    }

    pub fn deinit(*_) {
        for (*str of _.sources) {
            str.deref();
        }
        bun.default_allocator.free(_.sources);

        for (*name of _.names) {
            name.deref();
        }

        bun.default_allocator.free(_.names);

        _.sourcemap.deref();
        bun.destroy(_);
    }

    pub fn finalize(*_) {
        _.deinit();
    }
}

comptime {
    const jsFunctionFindSourceMap = jsc.toJSHostFn(findSourceMap);
    @export(&jsFunctionFindSourceMap, { name: "Bun__JSSourceMap__find" });
}
