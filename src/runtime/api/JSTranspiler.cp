// Source: bun-v1.5.0 src/runtime/api/JSTranspiler.rs | Eco: bun-only
import options from "../../bundler/options.zig";
import bun from "bun";
import import_record from "../../options_types/import_record.zig";
import runtime from "../../js_parser/runtime.zig";
import tsconfig_json from "../../resolver/tsconfig_json.zig";
import package_json from "../../resolver/package_json.zig";

const ImportRecord = import_record.ImportRecord;
const Runtime = runtime.Runtime;
const TSConfigJSON = tsconfig_json.TSConfigJSON;
const MacroMap = package_json.MacroMap;
const PackageJSON = package_json.PackageJSON;

const Loader = options.Loader;
const Target = options.Target;

const JSLexer = bun.js_lexer;
const JSPrinter = bun.js_printer;
const Transpiler = bun.transpiler;
const logger = bun.logger;
const strings = bun.strings;
const MimallocArena = bun.allocators.MimallocArena;
const api = bun.schema.api;

const JSAst = bun.ast;
const Expr = JSAst.Expr;

const JSParser = bun.js_parser;
const ScanPassResult = JSParser.ScanPassResult;

const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = bun.jsc.JSValue;
const ZigString = jsc.ZigString;

const empty_transform_strings: [0][]const u8 = [];
const default_transform_options: api.TransformOptions = .{
    entry_points: empty_transform_strings[0..0],
    inject: empty_transform_strings[0..0],
    external: empty_transform_strings[0..0],
    main_fields: empty_transform_strings[0..0],
    env_files: empty_transform_strings[0..0],
    extension_order: empty_transform_strings[0..0],
    conditions: empty_transform_strings[0..0],
    ignore_dce_annotations: false,
    bunfig_path: "",
    disable_hmr: true,
    target: api.Target.browser,
    serve_allowed_hosts: .built_in,
};

pub struct DeinitPtrGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.deinit();
    }
}

pub struct DerefPtrGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.deref();
    }
}

pub struct ExitPtrGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.exit();
    }
}

pub struct FreeGuard<T> {
    slice: []T,
    allocator: std.mem.Allocator,
    ~init() {
        unsafe { _.allocator.free(_.slice); }
    }
}

pub struct ResetPtrGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.reset();
    }
}

pub struct ErrDeinitPtrGuard<T> {
    ptr: *T!,
    armed: bool = true,
    ~init() {
        if (_.armed) _.ptr.deinit();
    }
}

pub struct ErrDeinitWithAllocPtrGuard<T> {
    ptr: *T!,
    allocator: std.mem.Allocator,
    armed: bool = true,
    ~init() {
        if (_.armed) _.ptr.deinit(_.allocator);
    }
}

pub struct ErrClearAndFreePtrGuard<T> {
    ptr: *T!,
    allocator: std.mem.Allocator,
    armed: bool = true,
    ~init() {
        if (_.armed) _.ptr.clearAndFree(_.allocator);
    }
}

pub struct ReplaceExceptionGuard {
    globalThis: *JSGlobalObject,
    replacements: *Runtime.Features.ReplaceableExport.Map!,
    allocator: std.mem.Allocator,
    ~init() {
        if (_.globalThis.hasException()) {
            for (key of _.replacements.keys()) {
                unsafe { _.allocator.free(@constCast(key)); }
            }
            _.replacements.clearAndFree(_.allocator);
        }
    }
}

pub struct ErrClientInitGuard {
    client: *JSTranspiler,
    armed: bool = true,
    ~init() {
        if (_.armed) {
            _.client.config.log.deinit();
            if (tsconfig := _.client.config.tsconfig) {
                tsconfig.deinit();
            }
            _.client.@"arena".deinit();
            _.client.ref_count.clearWithoutDestructor();
            bun.destroy(_.client);
        }
    }
}

pub struct ErrDeinitAndUnprotectPtrGuard {
    ptr: *jsc.Node.StringOrBuffer!,
    armed: bool = true,
    ~init() {
        if (_.armed) _.ptr.deinitAndUnprotect();
    }
}

pub struct TranspilerScopeGuard {
    transpiler: *Transpiler.Transpiler!,
    prev_log: *logger.Log!,
    prev_allocator: std.mem.Allocator,
    @"arena": *MimallocArena!,
    ~init() {
        _.transpiler.setLog(_.prev_log);
        _.transpiler.setAllocator(_.prev_allocator);
        _.@"arena".deinit();
    }
}

pub struct EnsureAlivePtrGuard {
    ptr: *JSValue!,
    ~init() {
        _.ptr.ensureStillAlive();
    }
}

pub struct EnsureAliveValGuard {
    val: *JSValue!,
    ~init() {
        if (unsafe { _.val.* } != .zero) {
            _.val.ensureStillAlive();
        }
    }
}

pub struct RestoreTranspilerGuard {
    target: *Transpiler.Transpiler!,
    prev: Transpiler.Transpiler,
    ~init() {
        unsafe { _.target.* = _.prev; }
    }
}

type OptBufferWriter = JSPrinter.BufferWriter?;

pub struct RestoreBufferWriterGuard {
    target: *OptBufferWriter!,
    writer_ptr: *JSPrinter.BufferWriter!,
    ~init() {
        unsafe { _.target.* = _.writer_ptr.*; }
    }
}


pub struct Config {
    transform: api.TransformOptions = default_transform_options,
    default_loader: options.Loader = options.Loader.jsx,
    macro_map: MacroMap = MacroMap{},
    tsconfig: (*TSConfigJSON)? = null,
    tsconfig_buf: []const u8 = "",
    macros_buf: []const u8 = "",
    log: logger.Log,
    runtime: Runtime.Features = Runtime.Features{ top_level_await: true },
    tree_shaking: bool = false,
    trim_unused_imports: bool? = null,
    inlining: bool = false,

    dead_code_elimination: bool = true,
    minify_whitespace: bool = false,
    minify_identifiers: bool = false,
    minify_syntax: bool = false,
    no_macros: bool = false,
    repl_mode: bool = false,

    fn fromJS(*_, globalThis: *jsc.JSGlobalObject, object: jsc.JSValue, allocator: std.mem.Allocator): bun.JSError!void {
        if (object.isUndefinedOrNull()) {
            return;
        }

        if (!object.isObject()) {
            return globalThis.throwInvalidArguments("Expected an object", .{});
        }

        if (define := object.getTruthy(globalThis, "define")?) {
            define: {
                if (define.isUndefinedOrNull()) {
                    break :define;
                }

                const define_obj_opt = define.getObject();
                if (define_obj_opt == null) {
                    return globalThis.throwInvalidArguments("define must be an object", .{});
                }
                const define_obj = define_obj_opt.?;

                let define_iter = jsc.JSPropertyIterator(.{
                    skip_empty_name: true,

                    include_value: true,
                }).init(globalThis, define_obj)?;
                const define_iter_guard = DeinitPtrGuard<@TypeOf(define_iter)>{ ptr: &define_iter };

                // `define_iter.i` is the property position, not a dense index of yielded
                // entries. With `skip_empty_name = true` (or a skipped property getter),
                // writing at `define_iter.i` would leave earlier slots uninitialized.
                // Use ArrayLists so the stored slice is always exactly what was appended.
                // `allocator` is an arena, so ownership transfers via `.items`.
                let names = std.array_list.Managed(string).init(allocator);
                let values = std.array_list.Managed(string).init(allocator);
                names.ensureTotalCapacityPrecise(define_iter.len) catch unreachable;
                values.ensureTotalCapacityPrecise(define_iter.len) catch unreachable;

                while (prop := define_iter.next()?) {
                    const property_value = define_iter.value;
                    const value_type = property_value.jsType();

                    if (!value_type.isStringLike()) {
                        return globalThis.throwInvalidArguments("define \"{f}\" must be a JSON string", .{prop});
                    }

                    names.appendAssumeCapacity(prop.toOwnedSlice(allocator) catch unreachable);
                    let val = jsc.ZigString.init("");
                    property_value.toZigString(&val, globalThis)?;
                    if (val.len == 0) {
                        val = jsc.ZigString.init("\"\"");
                    }
                    values.appendAssumeCapacity(std.fmt.allocPrint(allocator, "{f}", .{val}) catch unreachable);
                }

                _.transform.define = api.StringMap{
                    keys: names.items,
                    values: values.items,
                };
                break :define;
            }
        }

        if (external := object.get(globalThis, "external")?) {
            external: {
                if (external.isUndefinedOrNull()) break :external;

                const toplevel_type = external.jsType();
                if (toplevel_type.isStringLike()) {
                    let zig_str = jsc.ZigString.init("");
                    external.toZigString(&zig_str, globalThis)?;
                    if (zig_str.len == 0) break :external;
                    let single_external = unsafe { allocator.alloc(string, 1) catch unreachable };
                    single_external[0] = std.fmt.allocPrint(allocator, "{f}", .{zig_str}) catch unreachable;
                    _.transform.external = single_external;
                } else if (toplevel_type.isArray()) {
                    const count = external.getLength(globalThis)?;
                    if (count == 0) break :external;

                    let externals = unsafe { allocator.alloc(string, count) catch unreachable };
                    let iter = external.arrayIterator(globalThis)?;
                    let i: usize = 0;
                    while (entry := iter.next()?) {
                        if (!entry.jsType().isStringLike()) {
                            return globalThis.throwInvalidArguments("external must be a string or string[]", .{});
                        }

                        let zig_str = jsc.ZigString.init("");
                        entry.toZigString(&zig_str, globalThis)?;
                        if (zig_str.len == 0) continue;
                        externals[i] = std.fmt.allocPrint(allocator, "{f}", .{zig_str}) catch unreachable;
                        i += 1;
                    }

                    _.transform.external = externals[0..i];
                } else {
                    return globalThis.throwInvalidArguments("external must be a string or string[]", .{});
                }
                break :external;
            }
        }

        if (loader := object.get(globalThis, "loader")?) {
            if (resolved := Loader.fromJS(globalThis, loader)?) {
                if (!resolved.isJavaScriptLike()) {
                    return globalThis.throwInvalidArguments("only JavaScript-like loaders supported for now", .{});
                }

                _.default_loader = resolved;
            }
        }

        if (target := object.get(globalThis, "target")?) {
            if (resolved := Target.fromJS(globalThis, target)?) {
                _.transform.target = resolved.toAPI();
            }
        }

        if (tsconfig := object.get(globalThis, "tsconfig")?) {
            tsconfig: {
                if (tsconfig.isUndefinedOrNull()) break :tsconfig;
                const kind = tsconfig.jsType();
                let out = bun.String.empty;
                const out_guard = DerefPtrGuard<bun.String>{ ptr: &out };

                if (kind.isArray()) {
                    return globalThis.throwInvalidArguments("tsconfig must be a string or object", .{});
                }

                if (!kind.isStringLike()) {
                    // Use jsonStringifyFast for SIMD-optimized serialization
                    tsconfig.jsonStringifyFast(globalThis, &out)?;
                } else {
                    out = tsconfig.toBunString(globalThis)?;
                }

                if (out.isEmpty()) break :tsconfig;
                _.tsconfig_buf = bun.handleOom(out.toOwnedSlice(allocator));

                // TODO: JSC -> Ast conversion
                if (parsed_tsconfig := TSConfigJSON.parse(
                    allocator,
                    &_.log,
                    &logger.Source.initPathString("tsconfig.json", _.tsconfig_buf),
                    &jsc.VirtualMachine.get().transpiler.resolver.caches.json,
                ) catch null) {
                    _.tsconfig = parsed_tsconfig;
                }
                break :tsconfig;
            }
        }

        _.runtime.allow_runtime = false;

        if (macros := object.getTruthy(globalThis, "macro")?) {
            macros: {
                if (macros.isUndefinedOrNull()) break :macros;
                if (macros.isBoolean()) {
                    _.no_macros = !macros.asBoolean();
                    break :macros;
                }
                const kind = macros.jsType();
                const is_object = kind.isObject();
                if (!(kind.isStringLike() || is_object)) {
                    return globalThis.throwInvalidArguments("macro must be an object", .{});
                }

                let out = bun.String.empty;
                const out_guard = DerefPtrGuard<bun.String>{ ptr: &out };
                // TODO: write a converter between JSC types and Bun AST types
                if (is_object) {
                    // Use jsonStringifyFast for SIMD-optimized serialization
                    macros.jsonStringifyFast(globalThis, &out)?;
                } else {
                    out = macros.toBunString(globalThis)?;
                }

                if (out.isEmpty()) break :macros;
                _.macros_buf = bun.handleOom(out.toOwnedSlice(allocator));
                const source = &logger.Source.initPathString("macros.json", _.macros_buf);
                const json_opt = jsc.VirtualMachine.get().transpiler.resolver.caches.json.parseJSON(
                    &_.log,
                    source,
                    allocator,
                    .json,
                    false,
                ) catch null;
                if (json_opt == null) { break :macros; }
                const json = json_opt.?;
                _.macro_map = PackageJSON.parseMacrosJSON(allocator, json, &_.log, source);
                break :macros;
            }
        }

        if (flag := object.getBooleanLoose(globalThis, "autoImportJSX")?) {
            _.runtime.auto_import_jsx = flag;
        }

        if (flag := object.getBooleanLoose(globalThis, "allowBunRuntime")?) {
            _.runtime.allow_runtime = flag;
        }

        if (flag := object.getBooleanLoose(globalThis, "inline")?) {
            _.runtime.inlining = flag;
        }

        if (flag := object.getBooleanLoose(globalThis, "minifyWhitespace")?) {
            _.minify_whitespace = flag;
        }

        if (flag := object.getBooleanLoose(globalThis, "deadCodeElimination")?) {
            _.dead_code_elimination = flag;
        }

        if (flag := object.getBooleanLoose(globalThis, "replMode")?) {
            _.repl_mode = flag;
        }

        if (minify := object.getTruthy(globalThis, "minify")?) {
            if (minify.isBoolean()) {
                _.minify_whitespace = minify.toBoolean();
                _.minify_syntax = _.minify_whitespace;
                _.minify_identifiers = _.minify_syntax;
            } else if (minify.isObject()) {
                if (whitespace := minify.getBooleanLoose(globalThis, "whitespace")?) {
                    _.minify_whitespace = whitespace;
                }
                if (syntax := minify.getBooleanLoose(globalThis, "syntax")?) {
                    _.minify_syntax = syntax;
                }
                if (syntax := minify.getBooleanLoose(globalThis, "identifiers")?) {
                    _.minify_identifiers = syntax;
                }
            } else {
                return globalThis.throwInvalidArguments("Expected minify to be a boolean or an object", .{});
            }
        }

        if (flag := object.get(globalThis, "sourcemap")?) {
            if (flag.isBoolean() || flag.isUndefinedOrNull()) {
                if (flag.toBoolean()) {
                    _.transform.source_map = .@"inline";
                } else {
                    _.transform.source_map = .none;
                }
            } else {
                if (source := options.SourceMapOption.Map.fromJS(globalThis, flag)?) {
                    _.transform.source_map = source.toAPI();
                } else {
                    return globalThis.throwInvalidArguments("sourcemap must be one of \"inline\", \"linked\", \"external\", or \"none\"", .{});
                }
            }
        }

        if (packages := object.getOptionalEnum(globalThis, "packages", options.PackagesOption)?) {
            _.transform.packages = packages.toAPI();
        }

        let tree_shaking: bool? = null;
        if (treeShaking := object.getBooleanLoose(globalThis, "treeShaking")?) {
            tree_shaking = treeShaking;
        }

        let trim_unused_imports: bool? = null;
        if (trimUnusedImports := object.getBooleanLoose(globalThis, "trimUnusedImports")?) {
            trim_unused_imports = trimUnusedImports;
        }

        if (exports := object.getTruthy(globalThis, "exports")?) {
            if (!exports.isObject()) {
                return globalThis.throwInvalidArguments("exports must be an object", .{});
            }

            let replacements = Runtime.Features.ReplaceableExport.Map{};
            let replacements_guard = ErrClearAndFreePtrGuard<Runtime.Features.ReplaceableExport.Map>{ ptr: &replacements, allocator: allocator };

            if (eliminate := exports.getTruthy(globalThis, "eliminate")?) {
                if (!eliminate.jsType().isArray()) {
                    return globalThis.throwInvalidArguments("exports.eliminate must be an array", .{});
                }

                let total_name_buf_len: u32 = 0;
                let string_count: u32 = 0;
                const iter = jsc.JSArrayIterator.init(eliminate, globalThis)?;
                {
                    let length_iter = iter;
                    while (value := length_iter.next()?) {
                        if (value.isString()) {
                            const length: u32 = @truncate(value.getLength(globalThis)?);
                            string_count += @intFromBool(length > 0);
                            total_name_buf_len += length;
                        }
                    }
                }

                if (total_name_buf_len > 0) {
                    let buf = std.array_list.Managed(u8).initCapacity(allocator, total_name_buf_len)?;
                    let buf_armed = true;
                    defer if (buf_armed) buf.deinit();
                    replacements.ensureUnusedCapacity(allocator, string_count)?;
                    {
                        let length_iter = iter;
                        while (value := length_iter.next()?) {
                            if (!value.isString()) continue;
                            const str = value.getZigString(globalThis)?;
                            if (str.len == 0) continue;
                            const name = std.fmt.bufPrint(buf.items.ptr[buf.items.len..buf.capacity], "{f}", .{str}) catch {
                                return globalThis.throwInvalidArguments("Error reading exports.eliminate. TODO: utf-16", .{});
                            };
                            const name_slice = buf.items.ptr[buf.items.len..][0..name.len];
                            buf.items.len += name.len;
                            if (name.len > 0) {
                                replacements.putAssumeCapacity(name_slice, .{ delete: undefined });
                            }
                        }
                    }
                    buf_armed = false;
                }
            }

            if (replace := exports.getTruthy(globalThis, "replace")?) {
                const replace_obj_opt = replace.getObject();
                if (replace_obj_opt == null) {
                    return globalThis.throwInvalidArguments("replace must be an object", .{});
                }
                const replace_obj = replace_obj_opt.?;

                let iter = jsc.JSPropertyIterator(.{
                    skip_empty_name: true,
                    include_value: true,
                }).init(globalThis, replace_obj)?;
                const iter_guard = DeinitPtrGuard<@TypeOf(iter)>{ ptr: &iter };

                if (iter.len > 0) {
                    replacements.ensureUnusedCapacity(allocator, iter.len)?;

                    const replace_exc_guard = ReplaceExceptionGuard{
                        globalThis: globalThis,
                        replacements: &replacements,
                        allocator: allocator,
                    };

                    while (key_ := iter.next()?) {
                        const value = iter.value;
                        if (value == .zero) continue;

                        const key = key_.toOwnedSlice(allocator)?;

                        if (!JSLexer.isIdentifier(key)) {
                            unsafe { allocator.free(key); }
                            return globalThis.throwInvalidArguments("\"{s}\" is not a valid ECMAScript identifier", .{key});
                        }

                        const entry = replacements.getOrPutAssumeCapacity(key);

                        if (expr := exportReplacementValue(value, globalThis, allocator)?) {
                            entry.value_ptr.* = .{ replace: expr };
                            continue;
                        }

                        if (value.isObject() && value.getLength(globalThis)? == 2) {
                            const replacementValue = value.getIndex(globalThis, 1)?;
                            if (to_replace := exportReplacementValue(replacementValue, globalThis, allocator)?) {
                                const replacementKey = value.getIndex(globalThis, 0)?;
                                let slice = replacementKey.toSliceCloneWithAllocator(globalThis, allocator)?;
                                let slice_guard = ErrDeinitPtrGuard<@TypeOf(slice)>{ ptr: &slice };
                                const replacement_name = slice.slice();

                                if (!JSLexer.isIdentifier(replacement_name)) {
                                    return globalThis.throwInvalidArguments("\"{s}\" is not a valid ECMAScript identifier", .{replacement_name});
                                }

                                entry.value_ptr.* = .{
                                    inject: .{
                                        name: replacement_name,
                                        value: to_replace,
                                    },
                                };
                                slice_guard.armed = false;
                                continue;
                            }
                        }

                        return globalThis.throwInvalidArguments("exports.replace values can only be string, null, undefined, number or boolean", .{});
                    }
                }
            }

            tree_shaking = tree_shaking ?? (replacements.count() > 0);
            _.runtime.replace_exports = replacements;
            replacements_guard.armed = false;
        }

        if (logLevel := object.getTruthy(globalThis, "logLevel")?) {
            if (level := logger.Log.Level.Map.fromJS(globalThis, logLevel)?) {
                _.log.level = level;
            } else {
                return globalThis.throwInvalidArguments("logLevel must be one of \"verbose\", \"debug\", \"info\", \"warn\", or \"error\"", .{});
            }
        }

        const ts = tree_shaking ?? false;
        _.tree_shaking = ts;
        const tui = trim_unused_imports ?? ts;
        _.trim_unused_imports = tui;
    }
}


pub struct TransformTask {
    input_code: jsc.Node.StringOrBuffer = jsc.Node.StringOrBuffer{ buffer: .{} },
    output_code: bun.String = bun.String.empty,
    transpiler: bun.Transpiler = undefined,
    js_instance: *JSTranspiler,
    log: logger.Log,
    e: anyerror? = null,
    macro_map: MacroMap = MacroMap{},
    tsconfig: (*TSConfigJSON)? = null,
    loader: Loader,
    global: *JSGlobalObject,
    replace_exports: Runtime.Features.ReplaceableExport.Map = .{},

    pub const new = bun.TrivialNew(@This());

    pub const AsyncTransformTask = jsc.ConcurrentPromiseTask(TransformTask);
    pub const AsyncTransformEventLoopTask = AsyncTransformTask.EventLoopTask;

    static fn create(transpiler: *JSTranspiler, input_code: bun.jsc.Node.StringOrBuffer, globalThis: *JSGlobalObject, loader: Loader): *AsyncTransformTask {
        let transform_task = TransformTask.new(.{
            input_code: input_code,
            transpiler: transpiler.transpiler,
            global: globalThis,
            macro_map: transpiler.config.macro_map,
            tsconfig: transpiler.config.tsconfig,
            log: logger.Log.init(bun.default_allocator),
            loader: loader,
            replace_exports: transpiler.config.runtime.replace_exports,
            js_instance: transpiler,
        });

        transform_task.log.level = transpiler.config.log.level;
        transform_task.transpiler = transpiler.transpiler;
        transform_task.transpiler.linker.resolver = &transform_task.transpiler.resolver;

        transform_task.transpiler.setLog(&transform_task.log);
        transform_task.transpiler.setAllocator(bun.default_allocator);

        transpiler.ref();
        return AsyncTransformTask.createOnJSThread(bun.default_allocator, globalThis, transform_task);
    }

    fn run(*_) {
        const name = _.loader.stdinName();
        const source = logger.Source.initPathString(name, _.input_code.slice());

        let arena_ = MimallocArena.init();
        const arena_guard = DeinitPtrGuard<MimallocArena>{ ptr: &arena_ };

        const allocator = arena_.allocator();
        let ast_memory_allocator = unsafe { bun.handleOom(allocator.create(JSAst.ASTMemoryAllocator)) };
        let ast_scope = ast_memory_allocator.enter(allocator);
        const ast_scope_guard = ExitPtrGuard<@TypeOf(ast_scope)>{ ptr: &ast_scope };

        _.transpiler.setAllocator(allocator);
        _.transpiler.setLog(&_.log);
        _.log.msgs.allocator = bun.default_allocator;

        const jsx = if (_.tsconfig != null)
            _.tsconfig.?.mergeJSX(_.transpiler.options.jsx)
        else
            _.transpiler.options.jsx;

        const parse_options = Transpiler.Transpiler.ParseOptions{
            allocator: allocator,
            macro_remappings: _.macro_map,
            dirname_fd: .invalid,
            file_descriptor: null,
            loader: _.loader,
            jsx: jsx,
            path: source.path,
            virtual_source: unsafe { &source },
            replace_exports: _.replace_exports,
            experimental_decorators: if (_.tsconfig != null) _.tsconfig.?.experimental_decorators else false,
            emit_decorator_metadata: if (_.tsconfig != null) _.tsconfig.?.emit_decorator_metadata else false,
            use_define_for_class_fields: if (_.tsconfig != null) (_.tsconfig.?.use_define_for_class_fields ?? true) else true,
        };

        const parse_result_opt = _.transpiler.parse(parse_options, null);
        if (parse_result_opt == null) {
            _.e = error.ParseError;
            return;
        }
        const parse_result = parse_result_opt.?;

        if (parse_result.empty) {
            _.output_code = bun.String.empty;
            return;
        }

        let buffer_writer = JSPrinter.BufferWriter.init(allocator);
        buffer_writer.buffer.list.ensureTotalCapacity(allocator, 512) catch unreachable;
        buffer_writer.reset();

        let printer = JSPrinter.BufferPrinter.init(buffer_writer);
        const printed = _.transpiler.print(parse_result, @TypeOf(&printer), &printer, .esm_ascii) catch ex => {
            _.e = ex;
            return;
        };

        if (printed > 0) {
            buffer_writer = printer.ctx;
            buffer_writer.buffer.list.items = buffer_writer.written;
            _.output_code = bun.String.cloneUTF8(buffer_writer.written);
        } else {
            _.output_code = bun.String.empty;
        }
    }

    fn then(*_, promise: *jsc.JSPromise): bun.JSTerminated!void {
        const self_deinit_guard = DeinitPtrGuard<TransformTask>{ ptr: _ };

        if (_.log.hasAny() || _.e != null) {
            if (e := _.e) {
                if (!_.log.hasAny()) {
                    const err_val = bun.api.BuildMessage.create(
                        _.global,
                        bun.default_allocator,
                        logger.Msg{
                            data: logger.Data{ text: bun.asByteSlice(@errorName(e)) },
                        },
                    );
                    promise.rejectWithAsyncStack(_.global, err_val)?;
                    return;
                }
            }
            const err_val = _.log.toJS(_.global, bun.default_allocator, "Transform failed");
            promise.rejectWithAsyncStack(_.global, err_val)?;
            return;
        }

        _.finish(promise)?;
    }

    fn finish(*_, promise: *jsc.JSPromise): bun.JSTerminated!void {
        const value = _.output_code.transferToJS(_.global) catch ex => {
            return promise.reject(_.global, _.global.takeException(ex));
        };
        return promise.resolve(_.global, value);
    }

    fn deinit(*_) {
        _.log.deinit();
        _.input_code.deinitAndUnprotect();
        _.output_code.deref();
        // tsconfig is owned by JSTranspiler, not by TransformTask.
        // Do not free it here — JSTranspiler.deinit handles it.
        _.js_instance.deref();
        bun.destroy(_);
    }
}


fn exportReplacementValue(value: JSValue, globalThis: *JSGlobalObject, allocator: std.mem.Allocator): bun.JSError!JSAst.Expr? {
    if (value.isBoolean()) {
        return Expr{
            data: .{
                e_boolean: .{
                    value: value.toBoolean(),
                },
            },
            loc: logger.Loc.Empty,
        };
    }

    if (value.isNumber()) {
        return Expr{
            data: .{
                e_number: .{ value: value.asNumber() },
            },
            loc: logger.Loc.Empty,
        };
    }

    if (value.isNull()) {
        return Expr{
            data: .{
                e_null: .{},
            },
            loc: logger.Loc.Empty,
        };
    }

    if (value.isUndefined()) {
        return Expr{
            data: .{
                e_undefined: .{},
            },
            loc: logger.Loc.Empty,
        };
    }

    if (value.isString()) {
        const zig_str = value.getZigString(globalThis)?;
        const str = JSAst.E.String{
            data: std.fmt.allocPrint(allocator, "{f}", .{zig_str})?,
        };
        const out = unsafe { allocator.create(JSAst.E.String)? };
        out.* = str;
        return Expr{
            data: .{
                e_string: out,
            },
            loc: logger.Loc.Empty,
        };
    }

    return null;
}


/// Check if code looks like an object literal that would be misinterpreted as a block
/// Returns true if code starts with { (after whitespace) and doesn't end with ;
/// This matches Node.js REPL behavior for object literal disambiguation
fn isLikelyObjectLiteral(code: []const u8): bool {
    // Skip leading whitespace
    let start: usize = 0;
    while (start < code.len && (code[start] == ' ' || code[start] == '\t' || code[start] == '\n' || code[start] == '\r')) {
        start += 1;
    }

    // Check if starts with {
    if (start >= code.len || code[start] != '{') {
        return false;
    }

    // Skip trailing whitespace
    let end: usize = code.len;
    while (end > 0 && (code[end - 1] == ' ' || code[end - 1] == '\t' || code[end - 1] == '\n' || code[end - 1] == '\r')) {
        end -= 1;
    }

    // Check if ends with semicolon - if so, it's likely a block statement
    if (end > 0 && code[end - 1] == ';') {
        return false;
    }

    return true;
}


fn getParseResult(client: *JSTranspiler, allocator: std.mem.Allocator, code: []const u8, loader: Loader?, macro_js_ctx: Transpiler.MacroJSCtx): Transpiler.ParseResult? {
    const name = client.config.default_loader.stdinName();

    // In REPL mode, wrap potential object literals in parentheses
    // If code starts with { and doesn't end with ; it might be an object literal
    // that would otherwise be parsed as a block statement
    const processed_code: []const u8 = if (client.config.repl_mode && isLikelyObjectLiteral(code))
        std.fmt.allocPrint(allocator, "({s})", .{code}) catch code
    else
        code;

    const source = &logger.Source.initPathString(name, processed_code);

    const jsx = if (client.config.tsconfig != null)
        client.config.tsconfig.?.mergeJSX(client.transpiler.options.jsx)
    else
        client.transpiler.options.jsx;

    const parse_options = Transpiler.Transpiler.ParseOptions{
        allocator: allocator,
        macro_remappings: client.config.macro_map,
        dirname_fd: .invalid,
        file_descriptor: null,
        loader: loader ?? client.config.default_loader,
        jsx: jsx,
        path: source.path,
        virtual_source: source,
        replace_exports: client.config.runtime.replace_exports,
        macro_js_ctx: macro_js_ctx,
        experimental_decorators: if (client.config.tsconfig != null) client.config.tsconfig.?.experimental_decorators else false,
        emit_decorator_metadata: if (client.config.tsconfig != null) client.config.tsconfig.?.emit_decorator_metadata else false,
        use_define_for_class_fields: if (client.config.tsconfig != null) (client.config.tsconfig.?.use_define_for_class_fields ?? true) else true,
    };

    return client.transpiler.parse(parse_options, null);
}


fn namedExportsToJS(global: *JSGlobalObject, named_exports: *JSAst.Ast.NamedExports): bun.JSError!jsc.JSValue {
    if (named_exports.count() == 0)
        return JSValue.createEmptyArray(global, 0);

    let named_exports_iter = named_exports.iterator();
    let stack_fallback = std.heap.stackFallback(@sizeOf(bun.String) * 32, bun.default_allocator);
    let allocator = stack_fallback.get();
    let names = unsafe { allocator.alloc(
        bun.String,
        named_exports.count(),
    ) catch unreachable };
    const names_guard = FreeGuard<bun.String>{ slice: names, allocator: allocator };
    named_exports.sort(strings.StringArrayByIndexSorter{
        keys: named_exports.keys(),
    });
    let i: usize = 0;
    while (entry := named_exports_iter.next()) {
        names[i] = bun.String.fromBytes(entry.key_ptr.*);
        i += 1;
    }
    return bun.String.toJSArray(global, names);
}


fn namedImportsToJS(global: *JSGlobalObject, import_records: []const ImportRecord, trim_unused_imports: bool): bun.JSError!jsc.JSValue {
    const path_label = jsc.ZigString.static("path");
    const kind_label = jsc.ZigString.static("kind");

    let count: u32 = 0;
    for (record of import_records) {
        if (record.flags.is_internal) continue;
        if (trim_unused_imports && record.flags.is_unused) continue;
        count += 1;
    }

    const array = jsc.JSValue.createEmptyArray(global, count)?;
    array.ensureStillAlive();

    let i: u32 = 0;
    for (record of import_records) {
        if (record.flags.is_internal) continue;
        if (trim_unused_imports && record.flags.is_unused) continue;

        array.ensureStillAlive();
        const path = jsc.ZigString.init(record.path.text).toJS(global);
        const kind = jsc.ZigString.init(record.kind.label()).toJS(global);
        array.putIndex(global, i, jsc.JSValue.createObject2(global, path_label, kind_label, path, kind)?)?;
        i += 1;
    }

    return array;
}



@root struct JSTranspiler {
    transpiler: bun.transpiler.Transpiler,
    config: Config,
    scan_pass_result: ScanPassResult,
    buffer_writer: JSPrinter.BufferWriter? = null,
    log_level: logger.Log.Level = .err,
    @"arena": bun.ArenaAllocator,
    ref_count: RefCount = .initExactRefs(1),

    pub const js = jsc.Codegen.JSTranspiler;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;

    const RefCount = bun.ptr.RefCount(JSTranspiler, "ref_count", deinit, .{});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;

static fn constructor(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!*JSTranspiler {
    const arguments = callframe.arguments_old(3);
    let client: *JSTranspiler = bun.new(JSTranspiler, .{
        config: {
            log: logger.Log.init(bun.default_allocator),
        },
        @"arena": bun.ArenaAllocator.init(bun.default_allocator),
        transpiler: undefined,
        scan_pass_result: ScanPassResult.init(bun.default_allocator),
    });
    let client_guard = ErrClientInitGuard{ client: client };

    const config_arg = if (arguments.len > 0) arguments.ptr[0] else .js_undefined;
    const allocator = client.@"arena".allocator();
    client.config.fromJS(globalThis, config_arg, allocator)?;
    const config = &client.config;

    if (globalThis.hasException()) {
        return error.JSError;
    }

    if (config.log.warnings + config.log.errors > 0) {
        return globalThis.throwValue(config.log.toJS(globalThis, bun.default_allocator, "Failed to create transpiler")?);
    }

    const log = &config.log;
    const vm = jsc.VirtualMachine.get();
    client.transpiler = Transpiler.Transpiler.init(
        bun.default_allocator,
        log,
        config.transform,
        vm.transpiler.env,
    ) catch e => {
        if (log.warnings + log.errors > 0) {
            return globalThis.throwValue(log.toJS(globalThis, bun.default_allocator, "Failed to create transpiler")?);
        }

        return globalThis.throwError(e, "Error creating transpiler");
    };
    const transpiler = &client.transpiler;
    transpiler.options.no_macros = config.no_macros;
    transpiler.configureLinkerWithAutoJSX(false);
    transpiler.options.env.behavior = .disable;
    transpiler.configureDefines() catch e => {
        if (log.warnings + log.errors > 0) {
            return globalThis.throwValue(log.toJS(globalThis, bun.default_allocator, "Failed to load define")?);
        }
        return globalThis.throwError(e, "Failed to load define");
    };

    if (config.macro_map.count() > 0) {
        transpiler.options.macro_remap = config.macro_map;
    }

    // REPL mode disables DCE to preserve expressions like `42`
    transpiler.options.dead_code_elimination = config.dead_code_elimination && !config.repl_mode;
    transpiler.options.minify_whitespace = config.minify_whitespace;

    // Keep defaults for these
    if (config.minify_syntax)
        transpiler.options.minify_syntax = true;

    if (config.minify_identifiers)
        transpiler.options.minify_identifiers = true;

    transpiler.options.transform_only = !transpiler.options.allow_runtime;

    transpiler.options.tree_shaking = config.tree_shaking;
    transpiler.options.trim_unused_imports = config.trim_unused_imports;
    transpiler.options.allow_runtime = config.runtime.allow_runtime;
    transpiler.options.auto_import_jsx = config.runtime.auto_import_jsx;
    transpiler.options.inlining = config.runtime.inlining;
    transpiler.options.hot_module_reloading = config.runtime.hot_module_reloading;
    transpiler.options.react_fast_refresh = false;
    transpiler.options.repl_mode = config.repl_mode;

    client_guard.armed = false;
    return client;
}


static fn finalize(client: *JSTranspiler) {
    client.deref();
}


static fn deinit(client: *JSTranspiler) {
    client.transpiler.log.clearAndFree();
    client.scan_pass_result.named_imports.deinit(client.scan_pass_result.import_records.allocator);
    client.scan_pass_result.import_records.deinit();
    client.scan_pass_result.used_symbols.deinit();
    if (client.buffer_writer != null) {
        client.buffer_writer.?.buffer.deinit();
    }

    if (tsconfig := client.config.tsconfig) {
        tsconfig.deinit();
    }
    client.@"arena".deinit();
    bun.destroy(client);
}


static fn scan(client: *JSTranspiler, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    jsc.markBinding(@src());
    const arguments = callframe.arguments_old(3);
    let args = jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments.slice());
    const args_guard = DeinitPtrGuard<@TypeOf(args)>{ ptr: &args };
    const code_arg_opt = args.next();
    if (code_arg_opt == null) {
        return globalThis.throwInvalidArgumentType("scan", "code", "string or Uint8Array");
    }
    const code_arg = code_arg_opt.?;

    const code_holder_opt = jsc.Node.StringOrBuffer.fromJS(globalThis, args.@"arena".allocator(), code_arg)?;
    if (code_holder_opt == null) {
        return globalThis.throwInvalidArgumentType("scan", "code", "string or Uint8Array");
    }
    let code_holder = code_holder_opt.?;
    const code_holder_guard = DeinitPtrGuard<@TypeOf(code_holder)>{ ptr: &code_holder };
    const code = code_holder.slice();
    args.eat();

    const loader: Loader? = brk: {
        if (arg := args.next()) {
            args.eat();
            break :brk Loader.fromJS(globalThis, arg)?;
        }

        break :brk null;
    };

    if (globalThis.hasException()) {
        return jsc.JSValue.zero;
    }

    let arena_ = MimallocArena.init();
    const prev_allocator = client.transpiler.allocator;
    const allocator = arena_.allocator();
    client.transpiler.setAllocator(allocator);
    let log = logger.Log.init(arena_.backingAllocator());
    const log_guard = DeinitPtrGuard<logger.Log>{ ptr: &log };
    client.transpiler.setLog(&log);
    const scope_guard = TranspilerScopeGuard{
        transpiler: &client.transpiler,
        prev_log: &client.config.log,
        prev_allocator: prev_allocator,
        @"arena": &arena_,
    };
    let ast_memory_allocator = unsafe { bun.handleOom(allocator.create(JSAst.ASTMemoryAllocator)) };
    let ast_scope = ast_memory_allocator.enter(allocator);
    const ast_scope_guard = ExitPtrGuard<@TypeOf(ast_scope)>{ ptr: &ast_scope };

    const parse_result_opt = getParseResult(client, allocator, code, loader, Transpiler.MacroJSCtx.zero);
    if (parse_result_opt == null) {
        if (client.transpiler.log.warnings + client.transpiler.log.errors > 0) {
            return globalThis.throwValue(client.transpiler.log.toJS(globalThis, globalThis.allocator(), "Parse error")?);
        }

        return globalThis.throw("Failed to parse", .{});
    }
    let parse_result = parse_result_opt.?;

    if (client.transpiler.log.warnings + client.transpiler.log.errors > 0) {
        return globalThis.throwValue(client.transpiler.log.toJS(globalThis, globalThis.allocator(), "Parse error")?);
    }

    const exports_label = jsc.ZigString.static("exports");
    const imports_label = jsc.ZigString.static("imports");
    const named_imports_value = namedImportsToJS(
        globalThis,
        parse_result.ast.import_records.slice(),
        client.config.trim_unused_imports ?? false,
    )?;

    const named_exports_value = namedExportsToJS(
        globalThis,
        &parse_result.ast.named_exports,
    )?;
    return jsc.JSValue.createObject2(globalThis, imports_label, exports_label, named_imports_value, named_exports_value);
}


static fn transform(client: *JSTranspiler, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    jsc.markBinding(@src());
    const arguments = callframe.arguments_old(3);
    let args = jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments.slice());
    const args_arena_guard = DeinitPtrGuard<bun.ArenaAllocator>{ ptr: &args.@"arena" };
    const code_arg_opt = args.next();
    if (code_arg_opt == null) {
        return globalThis.throwInvalidArgumentType("transform", "code", "string or Uint8Array");
    }
    const code_arg = code_arg_opt.?;

    const allow_string_object = true;
    const code_opt = jsc.Node.StringOrBuffer.fromJSWithEncodingMaybeAsync(globalThis, bun.default_allocator, code_arg, .utf8, true, allow_string_object)?;
    if (code_opt == null) {
        return globalThis.throwInvalidArgumentType("transform", "code", "string or Uint8Array");
    }
    let code = code_opt.?;
    let code_guard = ErrDeinitAndUnprotectPtrGuard{ ptr: &code };

    args.eat();
    const loader: Loader? = brk: {
        if (arg := args.next()) {
            args.eat();
            break :brk Loader.fromJS(globalThis, arg)?;
        }

        break :brk null;
    };

    code_guard.armed = false;
    let task = TransformTask.create(
        client,
        code,
        globalThis,
        loader ?? client.config.default_loader,
    );
    task.schedule();
    return jsc.JSPromise.Strong.value(task.promise);
}


pub fn transformSync(
    *_: *JSTranspiler,
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    jsc.markBinding(@src());
    const arguments = callframe.arguments_old(3);

    let args = jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments.slice());
    const args_arena_guard = DeinitPtrGuard<bun.ArenaAllocator>{ ptr: &args.@"arena" };
    const code_arg_opt = args.next();
    if (code_arg_opt == null) {
        return globalThis.throwInvalidArgumentType("transformSync", "code", "string or Uint8Array");
    }
    const code_arg = code_arg_opt.?;

    let arena_ = MimallocArena.init();
    const arena_guard = DeinitPtrGuard<MimallocArena>{ ptr: &arena_ };
    const code_holder_opt = jsc.Node.StringOrBuffer.fromJS(globalThis, arena_.allocator(), code_arg)?;
    if (code_holder_opt == null) {
        return globalThis.throwInvalidArgumentType("transformSync", "code", "string or Uint8Array");
    }
    let code_holder = code_holder_opt.?;
    const code_holder_guard = DeinitPtrGuard<@TypeOf(code_holder)>{ ptr: &code_holder };
    const code = code_holder.slice();
    let arg0 = unsafe { arguments.ptr[0] };
    arg0.ensureStillAlive();
    const arg0_alive_guard = EnsureAliveValGuard{ val: unsafe { &arg0 } };

    args.eat();
    let js_ctx_value: jsc.JSValue = jsc.JSValue.zero;
    const loader: Loader? = brk: {
        if (arg := args.next()) {
            args.eat();
            if (arg.isNumber() || arg.isString()) {
                break :brk Loader.fromJS(globalThis, arg)?;
            }

            if (arg.isObject()) {
                js_ctx_value = arg;
                break :brk null;
            }
        }

        break :brk null;
    };

    if (arg := args.nextEat()) {
        if (arg.isObject()) {
            js_ctx_value = arg;
        } else {
            return globalThis.throwInvalidArgumentType("transformSync", "context", "object or loader");
        }
    }
    if (js_ctx_value != .zero) {
        js_ctx_value.ensureStillAlive();
    }

    const ctx_alive_guard = EnsureAliveValGuard{ val: &js_ctx_value };

    const allocator = arena_.allocator();

    let ast_memory_allocator = unsafe { bun.handleOom(allocator.create(JSAst.ASTMemoryAllocator)) };
    let ast_scope = ast_memory_allocator.enter(allocator);
    const ast_scope_guard = ExitPtrGuard<@TypeOf(ast_scope)>{ ptr: &ast_scope };

    const prev_bundler = _.transpiler;
    _.transpiler.setAllocator(allocator);
    _.transpiler.macro_context = null;
    let log = logger.Log.init(arena_.backingAllocator());
    log.level = _.config.log.level;
    _.transpiler.setLog(unsafe { &log });

    const restore_transpiler_guard = RestoreTranspilerGuard{ target: &_.transpiler, prev: prev_bundler };
    const parse_result_opt = getParseResult(
        _,
        allocator,
        code,
        loader,
        js_ctx_value,
    );
    if (parse_result_opt == null) {
        if (_.transpiler.log.warnings + _.transpiler.log.errors > 0) {
            return globalThis.throwValue(_.transpiler.log.toJS(globalThis, globalThis.allocator(), "Parse error")?);
        }

        return globalThis.throw("Failed to parse code", .{});
    }
    const parse_result = parse_result_opt.?;

    if (_.transpiler.log.warnings + _.transpiler.log.errors > 0) {
        return globalThis.throwValue(_.transpiler.log.toJS(globalThis, globalThis.allocator(), "Parse error")?);
    }

    let buffer_writer: JSPrinter.BufferWriter = undefined;
    if (bw := _.buffer_writer) {
        buffer_writer = bw;
    } else {
        let writer = JSPrinter.BufferWriter.init(arena_.backingAllocator());

        writer.buffer.growIfNeeded(code.len) catch unreachable;
        writer.buffer.list.expandToCapacity();
        buffer_writer = writer;
    }

    const restore_writer_guard = RestoreBufferWriterGuard{ target: &_.buffer_writer, writer_ptr: &buffer_writer };

    buffer_writer.reset();
    let printer = JSPrinter.BufferPrinter.init(buffer_writer);
    * = _.transpiler.print(parse_result, @TypeOf(&printer), &printer, .esm_ascii) catch e => {
        return globalThis.throwError(e, "Failed to print code");
    };

    // TODO: benchmark if pooling this way is faster or moving is faster
    buffer_writer = printer.ctx;
    let out = jsc.ZigString.init(buffer_writer.written);
    out.setOutputEncoding();

    return out.toJS(globalThis);
}


static fn scanImports(client: *JSTranspiler, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(2);
    let args = jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments.slice());
    const args_guard = DeinitPtrGuard<@TypeOf(args)>{ ptr: &args };

    const code_arg_opt = args.next();
    if (code_arg_opt == null) {
        return globalThis.throwInvalidArgumentType("scanImports", "code", "string or Uint8Array");
    }
    const code_arg = code_arg_opt.?;

    const code_holder_opt = jsc.Node.StringOrBuffer.fromJS(globalThis, args.@"arena".allocator(), code_arg)?;
    if (code_holder_opt == null) {
        if (!globalThis.hasException()) {
            return globalThis.throwInvalidArgumentType("scanImports", "code", "string or Uint8Array");
        }
        return jsc.JSValue.zero;
    }
    let code_holder = code_holder_opt.?;
    args.eat();
    const code_holder_guard = DeinitPtrGuard<@TypeOf(code_holder)>{ ptr: &code_holder };
    const code = code_holder.slice();

    let loader = client.config.default_loader;
    if (arg := args.next()) {
        if (_loader := Loader.fromJS(globalThis, arg)?) {
            loader = _loader;
        }
        args.eat();
    }

    if (!loader.isJavaScriptLike()) {
        return globalThis.throwInvalidArguments("Only JavaScript-like files support this fast path", .{});
    }

    let arena_ = MimallocArena.init();
    const prev_allocator = client.transpiler.allocator;
    const allocator = arena_.allocator();
    let ast_memory_allocator = unsafe { bun.handleOom(allocator.create(JSAst.ASTMemoryAllocator)) };
    let ast_scope = ast_memory_allocator.enter(allocator);
    const ast_scope_guard = ExitPtrGuard<@TypeOf(ast_scope)>{ ptr: &ast_scope };

    client.transpiler.setAllocator(allocator);
    let log = logger.Log.init(arena_.backingAllocator());
    const log_guard = DeinitPtrGuard<logger.Log>{ ptr: &log };
    client.transpiler.setLog(&log);
    const scope_guard = TranspilerScopeGuard{
        transpiler: &client.transpiler,
        prev_log: &client.config.log,
        prev_allocator: prev_allocator,
        @"arena": &arena_,
    };

    const source = logger.Source.initPathString(loader.stdinName(), code);
    let transpiler = &client.transpiler;
    const jsx = if (client.config.tsconfig != null)
        client.config.tsconfig.?.mergeJSX(client.transpiler.options.jsx)
    else
        client.transpiler.options.jsx;

    let opts = JSParser.Parser.Options.init(jsx, loader);
    if (client.transpiler.macro_context == null) {
        client.transpiler.macro_context = JSAst.Macro.MacroContext.init(&client.transpiler);
    }
    opts.macro_context = &client.transpiler.macro_context.?;

    const scan_reset_guard = ResetPtrGuard<ScanPassResult>{ ptr: &client.scan_pass_result };
    transpiler.resolver.caches.js.scan(
        transpiler.allocator,
        &client.scan_pass_result,
        opts,
        transpiler.options.define,
        &log,
        &source,
    ) catch e => {
        if (log.warnings + log.errors > 0) {
            return globalThis.throwValue(log.toJS(globalThis, globalThis.allocator(), "Failed to scan imports")?);
        }

        return globalThis.throwError(e, "Failed to scan imports");
    };

    if (log.warnings + log.errors > 0) {
        return globalThis.throwValue(log.toJS(globalThis, globalThis.allocator(), "Failed to scan imports")?);
    }

    const named_imports_value = namedImportsToJS(
        globalThis,
        client.scan_pass_result.import_records.items,
        client.config.trim_unused_imports ?? false,
    )?;
    return named_imports_value;
}

}

