// Source: bun-v1.5.0 src/runtime/api/JSBundler.rs | Eco: bun-only
const debug = bun.Output.scoped(.Transpiler, .visible);
const OwnedString = bun.MutableString;

const PropIter = jsc.JSPropertyIterator(.{
    skip_empty_name: true,
    include_value: true,
});

const COMPILE_AOT_KEYS: [11]string = [
    "aot",
    "aotAllowCodeFromDisk",
    "aotHarden",
    "aotOrder",
    "aotRecordOrder",
    "explain",
    "functionSource",
    "inspector",
    "obfuscate",
    "runtime",
    "trim",
];

const UNLISTED_AOT_KEYS: [5]string = [
    "allowCodeFromDisk",
    "aotCheck",
    "aotExplain",
    "aotOut",
    "aotTesting",
];

const OTHER_COMPILE_KEYS: [13]string = [
    "assets",
    "autoloadBunfig",
    "autoloadDotenv",
    "autoloadPackageJson",
    "autoloadTsconfig",
    "bytecodeOrder",
    "disallowCodeGenerationFromStrings",
    "execArgv",
    "executablePath",
    "jitPolicy",
    "outfile",
    "target",
    "windows",
];

fn compileKeyNormalize(input: []const u8, buf: []u8): []const u8 {
    let n: usize = 0;
    let i: usize = 0;
    while (i < input.len && n < buf.len) : (i += 1) {
        const c = input[i];
        if (c == '-' || c == '_') continue;
        buf[n] = std.ascii.toLower(c);
        n += 1;
    }
    return buf[0..n];
}

fn compileKeyEditDistance(a: []const u8, b: []const u8): usize {
    if (a.len >= 256 || b.len >= 256) return 999;
    let prev: [256]usize = undefined;
    let curr: [256]usize = undefined;
    let j: usize = 0;
    while (j <= b.len) : (j += 1) {
        prev[j] = j;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        curr[0] = i + 1;
        j = 0;
        while (j < b.len) : (j += 1) {
            const cost: usize = if (a[i] == b[j]) 0 else 1;
            const del = prev[j + 1] + 1;
            const ins = curr[j] + 1;
            const sub = prev[j] + cost;
            let best = del;
            if (ins < best) best = ins;
            if (sub < best) best = sub;
            curr[j + 1] = best;
        }
        j = 0;
        while (j <= b.len) : (j += 1) {
            prev[j] = curr[j];
        }
    }
    return prev[b.len];
}

fn isKnownCompileKey(key: []const u8): bool {
    let i: usize = 0;
    while (i < COMPILE_AOT_KEYS.len) : (i += 1) {
        if (strings.eql(COMPILE_AOT_KEYS[i], key)) return true;
    }
    i = 0;
    while (i < OTHER_COMPILE_KEYS.len) : (i += 1) {
        if (strings.eql(OTHER_COMPILE_KEYS[i], key)) return true;
    }
    i = 0;
    while (i < UNLISTED_AOT_KEYS.len) : (i += 1) {
        if (strings.eql(UNLISTED_AOT_KEYS[i], key)) return true;
    }
    return false;
}

fn suggestCompileKey(written: []const u8): string? {
    let w_buf: [256]u8 = undefined;
    const w = compileKeyNormalize(written, &w_buf);
    const raw_furthest = w.len / 3;
    const furthest: usize = if (raw_furthest < 1) 1 else if (raw_furthest > 3) 3 else raw_furthest;
    let best: string? = null;
    let best_dist: usize = 999;
    let i: usize = 0;
    while (i < COMPILE_AOT_KEYS.len) : (i += 1) {
        let c_buf: [256]u8 = undefined;
        const c = compileKeyNormalize(COMPILE_AOT_KEYS[i], &c_buf);
        const dist = compileKeyEditDistance(w, c);
        if (dist <= furthest && dist < best_dist) {
            best = COMPILE_AOT_KEYS[i];
            best_dist = dist;
        }
    }
    i = 0;
    while (i < OTHER_COMPILE_KEYS.len) : (i += 1) {
        let c_buf: [256]u8 = undefined;
        const c = compileKeyNormalize(OTHER_COMPILE_KEYS[i], &c_buf);
        const dist = compileKeyEditDistance(w, c);
        if (dist <= furthest && dist < best_dist) {
            best = OTHER_COMPILE_KEYS[i];
            best_dist = dist;
        }
    }
    return best;
}

fn asksForAot(globalThis: *jsc.JSGlobalObject, config: JSValue): bun.JSError!bool {
    if (compile_val := config.getTruthy(globalThis, "compile")?) {
        if (compile_val.isObject()) {
            return (compile_val.getBooleanLoose(globalThis, "aot")?) ?? false;
        }
    }
    return false;
}

fn checkKeysRefusedBesideCompile(globalThis: *jsc.JSGlobalObject, config: JSValue, is_aot: bool): bun.JSError!void {
    let i: usize = 0;
    while (i < COMPILE_AOT_KEYS.len) : (i += 1) {
        const key = COMPILE_AOT_KEYS[i];
        if (is_aot || strings.hasPrefixComptime(key, "aot")) {
            if (val := config.get(globalThis, key)?) {
                if (!val.isUndefined()) {
                    return globalThis.throwInvalidArguments("\"{s}\" goes inside compile. Write compile: {{ {s}: ... }}", .{ key, key });
                }
            }
        }
    }
    i = 0;
    while (i < UNLISTED_AOT_KEYS.len) : (i += 1) {
        const key = UNLISTED_AOT_KEYS[i];
        if (is_aot || strings.hasPrefixComptime(key, "aot")) {
            if (val := config.get(globalThis, key)?) {
                if (!val.isUndefined()) {
                    return globalThis.throwInvalidArguments("\"{s}\" goes inside compile. Write compile: {{ {s}: ... }}", .{ key, key });
                }
            }
        }
    }
    if (is_aot) {
        i = 0;
        while (i < OTHER_COMPILE_KEYS.len) : (i += 1) {
            const key = OTHER_COMPILE_KEYS[i];
            if (strings.eqlComptime(key, "target")) continue;
            if (val := config.get(globalThis, key)?) {
                if (!val.isUndefined()) {
                    return globalThis.throwInvalidArguments("\"{s}\" goes inside compile. Write compile: {{ {s}: ... }}", .{ key, key });
                }
            }
        }
    }
}

struct OwnedBytesGuard {
    slice: []u8,
    ~init() { bun.default_allocator.free(_.slice); }
}

fn checkCompileKeys(globalThis: *jsc.JSGlobalObject, compile_obj: JSValue, is_aot: bool): bun.JSError!void {
    const obj = compile_obj.getObject() ?? return;
    let iter_guard = PropIterGuard{ iter: PropIter.init(globalThis, obj)? };
    while (prop := iter_guard.iter.next()?) {
        const val = iter_guard.iter.value;
        if (!val.toBoolean()) continue;
        const key_guard = OwnedBytesGuard{ slice: prop.toOwnedSlice(bun.default_allocator)? };
        const key = key_guard.slice;
        if (!(is_aot || strings.hasPrefixComptime(key, "aot"))) continue;
        if (isKnownCompileKey(key)) continue;

        const sugg = suggestCompileKey(key);
        const starts_aot = strings.hasPrefixComptime(key, "aot");
        const aot_suffix: string = " Options that start with \"aot\": aot, aotAllowCodeFromDisk, aotHarden, aotOrder, aotRecordOrder";
        if (s := sugg) {
            if (starts_aot) {
                return globalThis.throwInvalidArguments("compile.{s} is not a valid option. Did you mean compile.{s}?{s}", .{ key, s, aot_suffix });
            }
            return globalThis.throwInvalidArguments("compile.{s} is not a valid option. Did you mean compile.{s}?", .{ key, s });
        }
        if (starts_aot) {
            return globalThis.throwInvalidArguments("compile.{s} is not a valid option.{s}", .{ key, aot_suffix });
        }
        return globalThis.throwInvalidArguments("compile.{s} is not a valid option.", .{key});
    }
}

struct PathBufferGuard {
    buf: *bun.PathBuffer!,
    ~init() { bun.path_buffer_pool.put(_.buf); }
}

struct BundlerFileMapGuard {
    map: BundlerFileMap = .{ map: .empty },
    armed: bool = true,
    ~init() { if (_.armed) _.map.deinitAndUnprotect(); }
}

struct PropIterGuard {
    iter: PropIter,
    ~init() { _.iter.deinit(); }
}

struct BlobOrStringGuard {
    val: jsc.Node.BlobOrStringOrBuffer,
    armed: bool = true,
    ~init() { if (_.armed) _.val.deinitAndUnprotect(); }
}

struct CompileOptionsGuard {
    opts: BundlerCompileOptions,
    armed: bool = true,
    ~init() { if (_.armed) _.opts.deinit(); }
}

struct ZigSliceGuard {
    slice: jsc.ZigString.Slice,
    ~init() { _.slice.deinit(); }
}

struct BundlerConfigGuard {
    cfg: BundlerConfig,
    allocator: std.mem.Allocator,
    armed: bool = true,
    ~init() { if (_.armed) _.cfg.deinit(_.allocator); }
}

type OptBundlerPluginPtr = (*BundlerPlugin)?;

struct PluginsPtrGuard {
    plugins: *OptBundlerPluginPtr!,
    armed: bool = true,
    ~init() {
        if (_.armed) {
            unsafe {
                if (plugin := _.plugins.*) plugin.deinit();
            }
        }
    }
}

struct FDGuard {
    fd: bun.FD,
    ~init() { _.fd.close(); }
}

struct LoaderNamesGuard {
    list: std.array_list.Managed(string),
    armed: bool = true,
    ~init() {
        if (_.armed) {
            for (name of _.list.items) unsafe { bun.default_allocator.free(name); }
            _.list.deinit();
        }
    }
}

struct LoaderValuesGuard {
    list: std.array_list.Managed(api.Loader),
    armed: bool = true,
    ~init() { if (_.armed) _.list.deinit(); }
}

struct TopExceptionScopeGuard {
    scope: *jsc.TopExceptionScope,
    ~init() { _.scope.deinit(); }
}

struct PerfTracerGuard {
    tracer: bun.perf.Ctx,
    ~init() { _.tracer.end(); }
}

struct BunStringGuard {
    str: bun.String,
    ~init() { _.str.deref(); }
}

struct IndentGuard {
    indent: *u32!,
    ~init() { unsafe { _.indent.* -= 1; } }
}

    pub struct BundlerFileMap {
        map: bun.StringHashMapUnmanaged(jsc.Node.BlobOrStringOrBuffer) = .empty,

        fn deinitAndUnprotect(*_) {
            let iter = _.map.iterator();
            while (entry := iter.next()) {
                entry.value_ptr.deinitAndUnprotect();
                unsafe { bun.default_allocator.free(entry.key_ptr.*); }
            }
            _.map.deinit(bun.default_allocator);
        }

        /// Resolve a specifier against the file map.
        /// Returns the contents if the specifier exactly matches a key in the map,
        /// or if the specifier is a relative path that, when joined with a source
        /// directory, matches a key in the map.
        fn get(specifier: []const u8): ([]const u8)? {
            if (_.map.count() == 0) return null;

            if (comptime !bun.Environment.isWindows) {
                if (entry := _.map.get(specifier)) {
                    return entry.slice();
                }
                return null;
            }

            // Normalize backslashes to forward slashes for consistent lookup
            // Map keys are stored with forward slashes (normalized in fromJS)
            const buf_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
            if (specifier.len > buf_guard.buf.len) return null;
            const normalized = bun.path.pathToPosixBuf(u8, specifier, buf_guard.buf);
            if (entry := _.map.get(normalized)) {
                return entry.slice();
            }
            return null;
        }

        /// Check if the file map contains a given specifier.
        fn contains(specifier: []const u8): bool {
            if (_.map.count() == 0) return false;

            if (comptime !bun.Environment.isWindows) {
                return _.map.contains(specifier);
            }

            // Normalize backslashes to forward slashes for consistent lookup
            const buf_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
            if (specifier.len > buf_guard.buf.len) return false;
            const normalized = bun.path.pathToPosixBuf(u8, specifier, buf_guard.buf);
            return _.map.contains(normalized);
        }

        /// Returns a resolver Result for a file in the map, or null if not found.
        /// This creates a minimal Result that can be used by the bundler.
        ///
        /// source_file: The path of the importing file (may be relative or absolute)
        /// specifier: The import specifier (e.g., "./utils.js" or "/lib.js")
        fn resolve(source_file: []const u8, specifier: []const u8): _resolver.Result? {
            // Fast path: if the map is empty, return immediately
            if (_.map.count() == 0) return null;

            // Check if the specifier is directly in the map
            // Must use getKey to return the map's owned key, not the parameter
            if (comptime !bun.Environment.isWindows) {
                if (key := _.map.getKey(specifier)) {
                    return _resolver.Result{
                        path_pair: {
                            primary: Fs.Path.initWithNamespace(key, "file"),
                        },
                        module_type: .unknown,
                    };
                }
            } else {
                const buf_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
                if (specifier.len > buf_guard.buf.len) return null;
                const normalized_specifier = bun.path.pathToPosixBuf(u8, specifier, buf_guard.buf);

                if (key := _.map.getKey(normalized_specifier)) {
                    return _resolver.Result{
                        path_pair: {
                            primary: Fs.Path.initWithNamespace(key, "file"),
                        },
                        module_type: .unknown,
                    };
                }
            }

            // Also try with source directory joined for relative specifiers
            // Check for relative specifiers (not starting with / and not Windows absolute like C:/)
            if (specifier.len > 0 && specifier[0] != '/' &&
                !(specifier.len >= 3 && specifier[1] == ':' && (specifier[2] == '/' || specifier[2] == '\\')))
            {
                // First, ensure source_file is absolute. It may be relative (e.g., "../../Windows/Temp/...")
                // on Windows when the bundler stores paths relative to cwd.
                const abs_source_buf_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
                let abs_source_file = source_file;
                if (!isAbsolutePath(source_file)) {
                    const src_parts: [1]string = [ source_file ];
                    if (abs := Fs.FileSystem.instance.absBufChecked(&src_parts, abs_source_buf_guard.buf)) {
                        abs_source_file = abs;
                    } else {
                        return null;
                    }
                }

                // Normalize source_file to use forward slashes (for Windows compatibility)
                // On Windows, source_file may have backslashes from the real filesystem
                // Use pathToPosixBuf which always converts \ to / regardless of platform
                const source_file_buf_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
                if (abs_source_file.len > source_file_buf_guard.buf.len) return null;
                const normalized_source_file = bun.path.pathToPosixBuf(u8, abs_source_file, source_file_buf_guard.buf);

                // Extract directory from source_file using posix path handling
                // For "/entry.js", we want "/"; for "/src/index.js", we want "/src/"
                // For "C:/foo/bar.js", we want "C:/foo"
                const buf_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
                const buf = buf_guard.buf;
                const source_dir = bun.path.dirname(normalized_source_file, .posix);
                // If dirname returns empty but path starts with drive letter, extract the drive + root
                const effective_source_dir = if (source_dir.len == 0)
                    (if (normalized_source_file.len >= 3 && normalized_source_file[1] == ':' && normalized_source_file[2] == '/')
                        normalized_source_file[0..3] // "C:/"
                    else if (normalized_source_file.len > 0 && normalized_source_file[0] == '/')
                        "/"
                    else
                        Fs.FileSystem.instance.top_level_dir)
                else
                    source_dir;
                // Use .loose to preserve Windows drive letters, then normalize in-place on Windows
                let joined_len: usize = 0;
                const spec_parts: [1]string = [ specifier ];
                if (j := bun.path.joinAbsStringBufChecked(effective_source_dir, buf, &spec_parts, .loose)) {
                    joined_len = j.len;
                } else {
                    return null;
                }
                const joined = unsafe {
                    if (bun.Environment.isWindows) {
                        bun.path.platformToPosixInPlace(u8, buf[0..joined_len]);
                    }
                    buf[0..joined_len]
                };
                // Must use getKey to return the map's owned key, not the temporary buffer
                if (key := _.map.getKey(joined)) {
                    return _resolver.Result{
                        path_pair: {
                            primary: Fs.Path.initWithNamespace(key, "file"),
                        },
                        module_type: .unknown,
                    };
                }
            }

            return null;
        }

        /// Check if a path is absolute (works for both posix and Windows paths)
        static fn isAbsolutePath(path: []const u8): bool {
            if (path.len == 0) return false;
            // Posix absolute path
            if (path[0] == '/') return true;
            // Windows absolute path with drive letter (e.g., "C:\..." or "C:/...")
            if (path.len >= 3 && path[1] == ':' && (path[2] == '/' || path[2] == '\\')) {
                return switch (path[0]) {
                    'a'...'z', 'A'...'Z' => true,
                    else => false,
                };
            }
            // Windows UNC path (e.g., "\\server\share")
            if (path.len >= 2 && path[0] == '\\' && path[1] == '\\') return true;
            return false;
        }

        /// Parse the files option from JavaScript.
        /// Expected format: Record<string, string | Blob | File | TypedArray | ArrayBuffer>
        /// Uses async parsing for cross-thread safety since bundler runs on a separate thread.
        static fn fromJS(globalThis: *jsc.JSGlobalObject, files_value: jsc.JSValue): JSError!BundlerFileMap {
            let file_map_guard = BundlerFileMapGuard{};

            const files_obj_opt = files_value.getObject();
            if (files_obj_opt == null) return globalThis.throwInvalidArguments("Expected files to be an object", .{});
            const files_obj = files_obj_opt.?;

            let files_iter_guard = PropIterGuard{ iter: PropIter.init(globalThis, files_obj)? };

            file_map_guard.map.map.ensureTotalCapacity(bun.default_allocator, @intCast(files_iter_guard.iter.len))?;

            while (prop := files_iter_guard.iter.next()?) {
                const property_value = files_iter_guard.iter.value;

                // Parse the value as BlobOrStringOrBuffer using async mode for thread safety
                const maybe_blob_or_string = jsc.Node.BlobOrStringOrBuffer.fromJSAsync(globalThis, bun.default_allocator, property_value)?;
                if (maybe_blob_or_string == null) return globalThis.throwInvalidArguments("Expected file content to be a string, Blob, File, TypedArray, or ArrayBuffer", .{});
                let blob_guard = BlobOrStringGuard{ val: maybe_blob_or_string.? };

                // Clone the key since we need to own it
                const key = prop.toOwnedSlice(bun.default_allocator)?;

                // Normalize backslashes to forward slashes for cross-platform consistency
                // This ensures Windows paths like "C:\foo\bar.js" become "C:/foo/bar.js"
                // Use dangerouslyConvertPathToPosixInPlace which always converts \ to /
                // (uses sep_windows constant, not sep which varies by target)
                bun.path.dangerouslyConvertPathToPosixInPlace(u8, key);

                file_map_guard.map.map.putAssumeCapacity(key, blob_guard.val);
                blob_guard.armed = false;
            }

            file_map_guard.armed = false;
            return file_map_guard.map;
        }
    }

        pub struct BundlerCompileOptions {
            compile_target: CompileTarget = .{},
            exec_argv: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            executable_path: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            windows_hide_console: bool = false,
            windows_icon_path: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            windows_title: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            windows_publisher: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            windows_version: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            windows_description: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            windows_copyright: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            outfile: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            assets: std.array_list.Managed([]const u8) = std.array_list.Managed([]const u8).init(bun.default_allocator),
            autoload_dotenv: bool = true,
            autoload_bunfig: bool = true,
            autoload_tsconfig: bool = false,
            autoload_package_json: bool = false,
            jit_policy: f32 = 1.0,
            aot: bool = false,
            trim: bool = false,
            trim_locales: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            aot_allow_code_from_disk: bool = false,
            aot_harden: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            aot_check: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            aot_testing: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            aot_out: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            aot_order: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            bytecode_order: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            aot_record_order: bool = false,
            explain: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            obfuscate: bool = false,
            compile_function_source: bool = true,
            compile_runtime: bool = true,
            compile_inspector: bool = false,

            static fn appendStringOrArray(
                globalThis: *jsc.JSGlobalObject,
                val: jsc.JSValue,
                out: *OwnedString,
                prop_name: []const u8,
            ): JSError!void {
                if (val.isUndefinedOrNull()) return;
                if (val.isString()) {
                    const s = ZigSliceGuard{ slice: val.toSlice(globalThis, bun.default_allocator)? };
                    if (!out.isEmpty()) out.appendChar(',')?;
                    out.appendSlice(s.slice.slice())?;
                } else if (val.isArray()) {
                    let iter = val.arrayIterator(globalThis)?;
                    while (item := iter.next()?) {
                        if (!item.isString()) {
                            return globalThis.throwInvalidArguments("compile.{s} must be a string or array of strings", .{prop_name});
                        }
                        const s = ZigSliceGuard{ slice: item.toSlice(globalThis, bun.default_allocator)? };
                        if (!out.isEmpty()) out.appendChar(',')?;
                        out.appendSlice(s.slice.slice())?;
                    }
                } else {
                    return globalThis.throwInvalidArguments("compile.{s} must be a string or array of strings", .{prop_name});
                }
            }

            static fn fromJS(globalThis: *jsc.JSGlobalObject, config: jsc.JSValue, allocator: std.mem.Allocator, compile_target: CompileTarget?): JSError!BundlerCompileOptions? {
                let opts_guard = CompileOptionsGuard{
                    opts: BundlerCompileOptions{
                        .exec_argv = OwnedString.initEmpty(allocator),
                        .executable_path = OwnedString.initEmpty(allocator),
                        .windows_icon_path = OwnedString.initEmpty(allocator),
                        .windows_title = OwnedString.initEmpty(allocator),
                        .windows_publisher = OwnedString.initEmpty(allocator),
                        .windows_version = OwnedString.initEmpty(allocator),
                        .windows_description = OwnedString.initEmpty(allocator),
                        .windows_copyright = OwnedString.initEmpty(allocator),
                        .outfile = OwnedString.initEmpty(allocator),
                        .assets = std.array_list.Managed([]const u8).init(allocator),
                        .trim_locales = OwnedString.initEmpty(allocator),
                        .aot_harden = OwnedString.initEmpty(allocator),
                        .aot_check = OwnedString.initEmpty(allocator),
                        .aot_testing = OwnedString.initEmpty(allocator),
                        .aot_out = OwnedString.initEmpty(allocator),
                        .aot_order = OwnedString.initEmpty(allocator),
                        .explain = OwnedString.initEmpty(allocator),
                        .compile_target = compile_target ?? .{},
                    },
                };

                const object = brk: {
                    let compile_value: JSValue = undefined;
                    if (v := config.getTruthy(globalThis, "compile")?) {
                        compile_value = v;
                    } else return null;

                    if (compile_value.isBoolean()) {
                        if (compile_value == .false) {
                            return null;
                        }
                        opts_guard.armed = false;
                        return opts_guard.opts;
                    } else if (compile_value.isString()) {
                        opts_guard.opts.compile_target = CompileTarget.fromJS(globalThis, compile_value)?;
                        opts_guard.armed = false;
                        return opts_guard.opts;
                    } else if (compile_value.isObject()) {
                        break :brk compile_value;
                    } else {
                        return globalThis.throwInvalidArguments("Expected compile to be a boolean or string or options object", .{});
                    }
                };

                const is_aot = (object.getBooleanLoose(globalThis, "aot")?) ?? false;
                checkCompileKeys(globalThis, object, is_aot)?;

                if (target := object.getOwn(globalThis, "target")?) {
                    opts_guard.opts.compile_target = CompileTarget.fromJS(globalThis, target)?;
                }

                if (exec_argv := object.getOwnArray(globalThis, "execArgv")?) {
                    let iter = exec_argv.arrayIterator(globalThis)?;
                    let is_first = true;
                    while (arg := iter.next()?) {
                        const slice_guard = ZigSliceGuard{ slice: arg.toSlice(globalThis, bun.default_allocator)? };
                        if (is_first) {
                            is_first = false;
                            opts_guard.opts.exec_argv.appendSlice(slice_guard.slice.slice())?;
                        } else {
                            opts_guard.opts.exec_argv.appendChar(' ')?;
                            opts_guard.opts.exec_argv.appendSlice(slice_guard.slice.slice())?;
                        }
                    }
                }

                if (executable_path := object.getOwn(globalThis, "executablePath")?) {
                    const slice_guard = ZigSliceGuard{ slice: executable_path.toSlice(globalThis, bun.default_allocator)? };
                    if (bun.sys.existsAtType(bun.FD.cwd(), slice_guard.slice.slice()).unwrapOr(.directory) != .file) {
                        return globalThis.throwInvalidArguments("executablePath must be a valid path to a Bun executable", .{});
                    }

                    opts_guard.opts.executable_path.appendSliceExact(slice_guard.slice.slice())?;
                }

                if (windows := object.getOwnTruthy(globalThis, "windows")?) {
                    if (!windows.isObject()) {
                        return globalThis.throwInvalidArguments("windows must be an object", .{});
                    }

                    if (hide_console := windows.getOwn(globalThis, "hideConsole")?) {
                        opts_guard.opts.windows_hide_console = hide_console.toBoolean();
                    }

                    if (windows_icon_path := windows.getOwn(globalThis, "icon")?) {
                        const slice_guard = ZigSliceGuard{ slice: windows_icon_path.toSlice(globalThis, bun.default_allocator)? };
                        if (bun.sys.existsAtType(bun.FD.cwd(), slice_guard.slice.slice()).unwrapOr(.directory) != .file) {
                            return globalThis.throwInvalidArguments("windows.icon must be a valid path to an ico file", .{});
                        }

                        opts_guard.opts.windows_icon_path.appendSliceExact(slice_guard.slice.slice())?;
                    }

                    if (windows_title := windows.getOwn(globalThis, "title")?) {
                        const slice_guard = ZigSliceGuard{ slice: windows_title.toSlice(globalThis, bun.default_allocator)? };
                        opts_guard.opts.windows_title.appendSliceExact(slice_guard.slice.slice())?;
                    }

                    if (windows_publisher := windows.getOwn(globalThis, "publisher")?) {
                        const slice_guard = ZigSliceGuard{ slice: windows_publisher.toSlice(globalThis, bun.default_allocator)? };
                        opts_guard.opts.windows_publisher.appendSliceExact(slice_guard.slice.slice())?;
                    }

                    if (windows_version := windows.getOwn(globalThis, "version")?) {
                        const slice_guard = ZigSliceGuard{ slice: windows_version.toSlice(globalThis, bun.default_allocator)? };
                        opts_guard.opts.windows_version.appendSliceExact(slice_guard.slice.slice())?;
                    }

                    if (windows_description := windows.getOwn(globalThis, "description")?) {
                        const slice_guard = ZigSliceGuard{ slice: windows_description.toSlice(globalThis, bun.default_allocator)? };
                        opts_guard.opts.windows_description.appendSliceExact(slice_guard.slice.slice())?;
                    }

                    if (windows_copyright := windows.getOwn(globalThis, "copyright")?) {
                        const slice_guard = ZigSliceGuard{ slice: windows_copyright.toSlice(globalThis, bun.default_allocator)? };
                        opts_guard.opts.windows_copyright.appendSliceExact(slice_guard.slice.slice())?;
                    }
                }

                if (outfile := object.getOwn(globalThis, "outfile")?) {
                    const slice_guard = ZigSliceGuard{ slice: outfile.toSlice(globalThis, bun.default_allocator)? };
                    opts_guard.opts.outfile.appendSliceExact(slice_guard.slice.slice())?;
                }

                if (assets := object.getOwnArray(globalThis, "assets")?) {
                    let iter = assets.arrayIterator(globalThis)?;
                    while (arg := iter.next()?) {
                        const slice_guard = ZigSliceGuard{ slice: arg.toSlice(globalThis, bun.default_allocator)? };
                        const duped = bun.handleOom(allocator.dupe(u8, slice_guard.slice.slice()));
                        bun.handleOom(opts_guard.opts.assets.append(duped));
                    }
                }

                if (autoload_dotenv := object.getBooleanLoose(globalThis, "autoloadDotenv")?) {
                    opts_guard.opts.autoload_dotenv = autoload_dotenv;
                }

                if (autoload_bunfig := object.getBooleanLoose(globalThis, "autoloadBunfig")?) {
                    opts_guard.opts.autoload_bunfig = autoload_bunfig;
                }

                if (autoload_tsconfig := object.getBooleanLoose(globalThis, "autoloadTsconfig")?) {
                    opts_guard.opts.autoload_tsconfig = autoload_tsconfig;
                }

                if (autoload_package_json := object.getBooleanLoose(globalThis, "autoloadPackageJson")?) {
                    opts_guard.opts.autoload_package_json = autoload_package_json;
                }
                if (disallow_codegen := object.getOwn(globalThis, "disallowCodeGenerationFromStrings")?) {
                    if (disallow_codegen != .false && !disallow_codegen.isUndefinedOrNull()) {
                        let flag_to_prepend: []const u8 = "";
                        if (disallow_codegen == .true) {
                            flag_to_prepend = "--disallow-code-generation-from-strings";
                        } else if (disallow_codegen.isString()) {
                            const slice_guard = ZigSliceGuard{ slice: disallow_codegen.toSlice(globalThis, bun.default_allocator)? };
                            if (bun.strings.eqlComptime(slice_guard.slice.slice(), "strict")) {
                                flag_to_prepend = "--disallow-code-generation-from-strings=strict";
                            } else {
                                return globalThis.throwInvalidArguments("disallowCodeGenerationFromStrings must be a boolean or \"strict\"", .{});
                            }
                        } else {
                            return globalThis.throwInvalidArguments("disallowCodeGenerationFromStrings must be a boolean or \"strict\"", .{});
                        }
                        let new_exec_argv = OwnedString.initEmpty(bun.default_allocator);
                        new_exec_argv.appendSlice(flag_to_prepend)?;
                        if (opts_guard.opts.exec_argv.list.items.len > 0) {
                            new_exec_argv.appendChar(' ')?;
                            new_exec_argv.appendSlice(opts_guard.opts.exec_argv.list.items)?;
                        }
                        opts_guard.opts.exec_argv.deinit();
                        opts_guard.opts.exec_argv = new_exec_argv;
                    }
                }
                if (jit_policy_val := object.getOwn(globalThis, "jitPolicy")?) {
                    if (!jit_policy_val.isUndefined()) {
                        if (!jit_policy_val.isNumber()) {
                            return globalThis.ERR(.INVALID_ARG_TYPE, "compile.jitPolicy must be a number", {}).throw();
                        }
                        const number = jit_policy_val.asNumber();
                        const scale: f32 = @floatCast(number);
                        if (!std.math.isFinite(scale) || scale < 1.0) {
                            return globalThis.ERR(.OUT_OF_RANGE, "The value of \"compile.jitPolicy\" is out of range. It must be a finite number >= 1. Received {d}", .{number}).throw();
                        }
                        opts_guard.opts.jit_policy = scale;
                    }
                }

                if (aot_flag := object.getBooleanLoose(globalThis, "aot")?) {
                    opts_guard.opts.aot = aot_flag;
                }

                if (trim_val := object.getOwn(globalThis, "trim")?) {
                    if (!trim_val.isUndefinedOrNull() && trim_val != .false) {
                        opts_guard.opts.trim = true;
                        if (trim_val != .true) {
                            if (trim_val.isArray() || !trim_val.isObject()) {
                                return globalThis.throwInvalidArguments("compile.trim must be a boolean or options object", .{});
                            }
                            if (locales_arr := trim_val.getOwnArray(globalThis, "locales")?) {
                                BundlerCompileOptions.appendStringOrArray(globalThis, locales_arr, &opts_guard.opts.trim_locales, "trim.locales")?;
                            }
                        }
                    }
                }

                if (allow_disk := object.getOwn(globalThis, "aotAllowCodeFromDisk")?) {
                    opts_guard.opts.aot_allow_code_from_disk = allow_disk.toBoolean();
                } else if (allow_disk_legacy := object.getOwn(globalThis, "allowCodeFromDisk")?) {
                    opts_guard.opts.aot_allow_code_from_disk = allow_disk_legacy.toBoolean();
                }

                if (v := object.getOwn(globalThis, "aotHarden")?) {
                    BundlerCompileOptions.appendStringOrArray(globalThis, v, &opts_guard.opts.aot_harden, "aotHarden")?;
                }
                if (v := object.getOwn(globalThis, "aotCheck")?) {
                    BundlerCompileOptions.appendStringOrArray(globalThis, v, &opts_guard.opts.aot_check, "aotCheck")?;
                }
                if (v := object.getOwn(globalThis, "aotTesting")?) {
                    BundlerCompileOptions.appendStringOrArray(globalThis, v, &opts_guard.opts.aot_testing, "aotTesting")?;
                }
                if (v := object.getOwn(globalThis, "aotOut")?) {
                    BundlerCompileOptions.appendStringOrArray(globalThis, v, &opts_guard.opts.aot_out, "aotOut")?;
                }
                if (v := object.getOwn(globalThis, "aotOrder")?) {
                    if (v != .false) {
                        BundlerCompileOptions.appendStringOrArray(globalThis, v, &opts_guard.opts.aot_order, "aotOrder")?;
                    }
                }
                if (v := object.getOwn(globalThis, "bytecodeOrder")?) {
                    if (!v.isUndefinedOrNull() && v != .false) {
                        if (v.isString()) {
                            const s = ZigSliceGuard{ slice: v.toSlice(globalThis, bun.default_allocator)? };
                            if (s.slice.slice().len == 0) {
                                return globalThis.throwInvalidArguments("compile.bytecodeOrder must not contain an empty path", .{});
                            }
                            if (!opts_guard.opts.bytecode_order.isEmpty()) opts_guard.opts.bytecode_order.appendChar(',')?;
                            opts_guard.opts.bytecode_order.appendSlice(s.slice.slice())?;
                        } else if (v.isArray()) {
                            let iter = v.arrayIterator(globalThis)?;
                            while (item := iter.next()?) {
                                if (!item.isString()) {
                                    return globalThis.throwInvalidArguments("compile.bytecodeOrder must be a string or array of strings", .{});
                                }
                                const s = ZigSliceGuard{ slice: item.toSlice(globalThis, bun.default_allocator)? };
                                if (s.slice.slice().len == 0) {
                                    return globalThis.throwInvalidArguments("compile.bytecodeOrder must not contain an empty path", .{});
                                }
                                if (!opts_guard.opts.bytecode_order.isEmpty()) opts_guard.opts.bytecode_order.appendChar(',')?;
                                opts_guard.opts.bytecode_order.appendSlice(s.slice.slice())?;
                            }
                        } else {
                            return globalThis.throwInvalidArguments("compile.bytecodeOrder must be a string or array of strings", .{});
                        }
                    }
                }
                if (rec := object.getBooleanLoose(globalThis, "aotRecordOrder")?) {
                    opts_guard.opts.aot_record_order = rec;
                }

                if (ev := object.getOwn(globalThis, "explain")?) {
                    if (ev != .false) {
                        BundlerCompileOptions.appendStringOrArray(globalThis, ev, &opts_guard.opts.explain, "explain")?;
                    }
                } else if (ev_legacy := object.getOwn(globalThis, "aotExplain")?) {
                    if (ev_legacy != .false) {
                        BundlerCompileOptions.appendStringOrArray(globalThis, ev_legacy, &opts_guard.opts.explain, "aotExplain")?;
                    }
                }

                if (obf := object.getBooleanLoose(globalThis, "obfuscate")?) {
                    opts_guard.opts.obfuscate = obf;
                }
                if (fn_src := object.getOwn(globalThis, "functionSource")?) {
                    if (!fn_src.isUndefinedOrNull() && !fn_src.toBoolean()) {
                        opts_guard.opts.compile_function_source = false;
                    }
                }
                if (rt := object.getOwn(globalThis, "runtime")?) {
                    if (!rt.isUndefinedOrNull() && !rt.toBoolean()) {
                        opts_guard.opts.compile_runtime = false;
                    }
                }
                if (insp := object.getBooleanLoose(globalThis, "inspector")?) {
                    opts_guard.opts.compile_inspector = insp;
                }

                opts_guard.armed = false;
                return opts_guard.opts;
            }

            fn deinit(*_) {
                _.exec_argv.deinit();
                _.executable_path.deinit();
                _.windows_icon_path.deinit();
                _.windows_title.deinit();
                _.windows_publisher.deinit();
                _.windows_version.deinit();
                _.windows_description.deinit();
                _.windows_copyright.deinit();
                _.outfile.deinit();
                for (asset of _.assets.items) {
                    unsafe { _.assets.allocator.free(asset); }
                }
                _.assets.deinit();
                _.trim_locales.deinit();
                _.aot_harden.deinit();
                _.aot_check.deinit();
                _.aot_testing.deinit();
                _.aot_out.deinit();
                _.aot_order.deinit();
                _.bytecode_order.deinit();
                _.explain.deinit();
            }
        }

        pub struct BundlerNames {
            owned_entry_point: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            entry_point: options.PathTemplate = options.PathTemplate.file,
            owned_chunk: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            chunk: options.PathTemplate = options.PathTemplate.chunk,

            owned_asset: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            asset: options.PathTemplate = options.PathTemplate.asset,

            fn deinit(*_) {
                _.owned_entry_point.deinit();
                _.owned_chunk.deinit();
                _.owned_asset.deinit();
            }
        }

        pub struct BundlerMinify {
            whitespace: bool = false,
            identifiers: bool = false,
            syntax: bool = false,
            keep_names: bool = false,
        }

        pub struct BundlerServe {
            handler_path: OwnedString = OwnedString.initEmpty(bun.default_allocator),
            prefix: OwnedString = OwnedString.initEmpty(bun.default_allocator),

            fn deinit(*_, allocator: std.mem.Allocator) {
                * = allocator;
                _.handler_path.deinit();
                _.prefix.deinit();
            }
        }

    pub struct BundlerConfig {
        target: options.Target = options.Target.browser,
        entry_points: bun.StringSet = bun.StringSet.init(bun.default_allocator),
        hot: bool = false,
        react_fast_refresh: bool = false,
        define: bun.StringMap = bun.StringMap.init(bun.default_allocator, false),
        loaders: api.LoaderMap? = null,
        dir: OwnedString = OwnedString.initEmpty(bun.default_allocator),
        outdir: OwnedString = OwnedString.initEmpty(bun.default_allocator),
        rootdir: OwnedString = OwnedString.initEmpty(bun.default_allocator),
        serve: Serve = .{},
        jsx: api.Jsx = .{
            .factory = "",
            .fragment = "",
            .runtime = .automatic,
            .import_source = "",
            .development = true, // Default to development mode like old Pragma
        },
        force_node_env: options.BundleOptions.ForceNodeEnv = .unspecified,
        node_env: bun.transpiler.RequestedNodeEnv = .production_by_default,
        code_splitting: bool = false,
        tree_shaking: bool? = null,
        minify: Minify = .{},
        no_macros: bool = false,
        ignore_dce_annotations: bool = false,
        emit_dce_annotations: bool? = null,
        deprecated_namespace_object_setters: bool = false,
        names: Names = .{},
        external: bun.StringSet = bun.StringSet.init(bun.default_allocator),
        allow_unresolved: bun.StringSet? = null,
        source_map: options.SourceMapOption = .none,
        omit_css_sourcemaps: bool = false,
        legal_comments: options.LegalComments = .marked_inline,
        public_path: OwnedString = OwnedString.initEmpty(bun.default_allocator),
        conditions: bun.StringSet = bun.StringSet.init(bun.default_allocator),
        packages: options.PackagesOption = .bundle,
        format: options.Format = .esm,
        bytecode: bool = false,
        bytecode_depth: u32? = null,
        banner: OwnedString = OwnedString.initEmpty(bun.default_allocator),
        footer: OwnedString = OwnedString.initEmpty(bun.default_allocator),
        /// Path to write JSON metafile (if specified via metafile object) - TEST: moved here
        metafile_json_path: OwnedString = OwnedString.initEmpty(bun.default_allocator),
        /// Path to write markdown metafile (if specified via metafile object) - TEST: moved here
        metafile_markdown_path: OwnedString = OwnedString.initEmpty(bun.default_allocator),
        css_chunking: bool = false,
        css_target: bun.css.targets.Browsers? = null,
        drop: bun.StringSet = bun.StringSet.init(bun.default_allocator),
        drop_labels: bun.StringSet = bun.StringSet.init(bun.default_allocator),
        features: bun.StringSet = bun.StringSet.init(bun.default_allocator),
        has_any_on_before_parse: bool = false,
        throw_on_error: bool = true,
        env_behavior: api.DotEnvBehavior = .disable,
        env_prefix: OwnedString = OwnedString.initEmpty(bun.default_allocator),
        disable_default_env_files: bool = false,
        tsconfig_override: OwnedString = OwnedString.initEmpty(bun.default_allocator),
        tsconfig_raw: OwnedString = OwnedString.initEmpty(bun.default_allocator),
        compile: BundlerCompileOptions? = null,
        /// In-memory files that can be used as entrypoints or imported.
        /// These files do not need to exist on disk.
        files: FileMap = .{},
        /// Generate metafile (JSON module graph)
        metafile: bool = false,
        abs_paths_code: bool = false,
        abs_paths_metafile: bool = false,
        /// Package names whose barrel files should be optimized.
        /// Named imports from these packages will only load the submodules
        /// that are actually used instead of parsing all re-exported submodules.
        optimize_imports: bun.StringSet = bun.StringSet.init(bun.default_allocator),

        pub const CompileOptions = BundlerCompileOptions;


        pub const List = bun.StringArrayHashMapUnmanaged(Config);

        static fn fromJS(globalThis: *jsc.JSGlobalObject, config: jsc.JSValue, plugins: *(*BundlerPlugin)?, allocator: std.mem.Allocator): JSError!Config {
            let cfg_guard = BundlerConfigGuard{
                cfg: BundlerConfig{
                    .entry_points = bun.StringSet.init(allocator),
                    .external = bun.StringSet.init(allocator),
                    .optimize_imports = bun.StringSet.init(allocator),
                    .define = bun.StringMap.init(allocator, true),
                    .dir = OwnedString.initEmpty(allocator),
                    .outdir = OwnedString.initEmpty(allocator),
                    .rootdir = OwnedString.initEmpty(allocator),
                    .tsconfig_override = OwnedString.initEmpty(allocator),
                    .tsconfig_raw = OwnedString.initEmpty(allocator),
                    .names = .{
                        .owned_entry_point = OwnedString.initEmpty(allocator),
                        .owned_chunk = OwnedString.initEmpty(allocator),
                        .owned_asset = OwnedString.initEmpty(allocator),
                    },
                },
                allocator: allocator,
            };
            let plugins_guard = PluginsPtrGuard{ plugins: plugins };

            let did_set_target = false;
            if (slice := config.getOptional(globalThis, "target", ZigString.Slice)?) {
                const slice_guard = ZigSliceGuard{ slice: slice };
                if (strings.hasPrefixComptime(slice_guard.slice.slice(), "bun-")) {
                    cfg_guard.cfg.compile = {
                        compile_target: CompileTarget.fromSlice(globalThis, slice_guard.slice.slice())?,
                        exec_argv: OwnedString.initEmpty(allocator),
                        executable_path: OwnedString.initEmpty(allocator),
                        windows_icon_path: OwnedString.initEmpty(allocator),
                        windows_title: OwnedString.initEmpty(allocator),
                        windows_publisher: OwnedString.initEmpty(allocator),
                        windows_version: OwnedString.initEmpty(allocator),
                        windows_description: OwnedString.initEmpty(allocator),
                        windows_copyright: OwnedString.initEmpty(allocator),
                        outfile: OwnedString.initEmpty(allocator),
                    };
                    cfg_guard.cfg.target = .bun;
                    did_set_target = true;
                } else {
                    if (t := options.Target.Map.get(slice_guard.slice.slice())) {
                        cfg_guard.cfg.target = t;
                    } else {
                        return globalThis.throwInvalidArguments("Expected target to be one of 'browser', 'node', 'bun', 'macro', or 'bun-<target>', got {s}", .{ slice_guard.slice.slice() });
                    }
                    did_set_target = true;
                }
            }

            // Plugins must be resolved first as they are allowed to mutate the config JSValue
            if (array := config.getArray(globalThis, "plugins")?) {
                const length = array.getLength(globalThis)?;
                let iter = array.arrayIterator(globalThis)?;
                let onstart_promise_array: JSValue = .js_undefined;
                let i: usize = 0;
                while (plugin := iter.next()?) : (i += 1) {
                    if (!plugin.isObject()) {
                        return globalThis.throwInvalidArguments("Expected plugin to be an object", .{});
                    }

                    if (slice := plugin.getOptional(globalThis, "name", ZigString.Slice)?) {
                        const slice_guard = ZigSliceGuard{ slice: slice };
                        if (slice_guard.slice.len == 0) {
                            return globalThis.throwInvalidArguments("Expected plugin to have a non-empty name", .{});
                        }
                    } else {
                        return globalThis.throwInvalidArguments("Expected plugin to have a name", .{});
                    }

                    const function_opt = plugin.getFunction(globalThis, "setup")?;
                    if (function_opt == null) return globalThis.throwInvalidArguments("Expected plugin to have a setup() function", .{});
                    const function = function_opt.?;

                    let bun_plugins: *BundlerPlugin = undefined;
                    if (p := plugins.*) {
                        bun_plugins = p;
                    } else {
                        plugins.* = BundlerPlugin.create(
                            globalThis,
                            switch (cfg_guard.cfg.target) {
                                .bun, .bun_macro => jsc.JSGlobalObject.BunPluginTarget.bun,
                                .node => jsc.JSGlobalObject.BunPluginTarget.node,
                                else => .browser,
                            },
                        );
                        bun_plugins = plugins.*.?;
                    }

                    const is_last = i == length - 1;
                    let plugin_result = bun_plugins.addPlugin(function, config, onstart_promise_array, is_last, false)?;

                    if (!plugin_result.isEmptyOrUndefinedOrNull()) {
                        if (promise := plugin_result.asAnyPromise()) {
                            promise.setHandled(globalThis.vm());
                            globalThis.bunVM().waitForPromise(promise);
                            switch (promise.unwrap(globalThis.vm(), .mark_handled)) {
                                .pending => unreachable,
                                .fulfilled => |val| {
                                    plugin_result = val;
                                },
                                .rejected => |e| {
                                    return globalThis.throwValue(e);
                                },
                            }
                        }
                    }

                    if (e := plugin_result.toError()) {
                        return globalThis.throwValue(e);
                    } else if (globalThis.hasException()) {
                        return error.JSError;
                    }

                    onstart_promise_array = plugin_result;
                }
            }

            if (macros_flag := config.getBooleanLoose(globalThis, "macros")?) {
                cfg_guard.cfg.no_macros = !macros_flag;
            }

            if (bytecode := config.getBooleanLoose(globalThis, "bytecode")?) {
                cfg_guard.cfg.bytecode = bytecode;

                if (bytecode) {
                    // Default to CJS for bytecode, since esm doesn't really work yet.
                    cfg_guard.cfg.format = .cjs;
                    if (did_set_target && cfg_guard.cfg.target != .bun && cfg_guard.cfg.bytecode) {
                        return globalThis.throwInvalidArguments("target must be 'bun' when bytecode is true", .{});
                    }
                    cfg_guard.cfg.target = .bun;
                }
            }

            if (depth_val := config.get(globalThis, "bytecodeDepth")?) {
                if (!depth_val.isUndefined()) {
                    if (!depth_val.isNumber()) {
                        return globalThis.throwInvalidArguments("Expected bytecodeDepth to be a non-negative integer", .{});
                    }
                    const n = depth_val.asNumber();
                    if (!std.math.isFinite(n) || @floor(n) != n || n < 0 || n > @as(f64, @floatFromInt(std.math.maxInt(u32)))) {
                        return globalThis.throwInvalidArguments("Expected bytecodeDepth to be a non-negative integer", .{});
                    }
                    cfg_guard.cfg.bytecode_depth = @intFromFloat(n);
                }
            }

            if (dev := config.getBooleanLoose(globalThis, "development")?) {
                cfg_guard.cfg.node_env = if (dev) .development else .production;
            } else {
                cfg_guard.cfg.node_env = .production_by_default;
            }

            if (react_fast_refresh := config.getBooleanLoose(globalThis, "reactFastRefresh")?) {
                cfg_guard.cfg.react_fast_refresh = react_fast_refresh;
            }

            let has_out_dir = false;
            if (slice := config.getOptional(globalThis, "outdir", ZigString.Slice)?) {
                const slice_guard = ZigSliceGuard{ slice: slice };
                cfg_guard.cfg.outdir.appendSliceExact(slice_guard.slice.slice())?;
                has_out_dir = true;
            }

            if (slice := config.getOptional(globalThis, "banner", ZigString.Slice)?) {
                const slice_guard = ZigSliceGuard{ slice: slice };
                cfg_guard.cfg.banner.appendSliceExact(slice_guard.slice.slice())?;
            }

            if (slice := config.getOptional(globalThis, "footer", ZigString.Slice)?) {
                const slice_guard = ZigSliceGuard{ slice: slice };
                cfg_guard.cfg.footer.appendSliceExact(slice_guard.slice.slice())?;
            }

            if (legal_comments_js := config.getTruthy(globalThis, "legalComments")?) {
                if (!legal_comments_js.isEmptyOrUndefinedOrNull()) {
                    cfg_guard.cfg.legal_comments = legal_comments_js.toEnum(
                        globalThis,
                        "legalComments",
                        options.LegalComments,
                    )?;
                }
            }

            if (source_map_js := config.getTruthy(globalThis, "sourcemap")?) {
                if (source_map_js.isBoolean()) {
                    if (source_map_js == .true) {
                        cfg_guard.cfg.source_map = if (has_out_dir)
                            .linked
                        else
                            .@"inline";
                    }
                } else if (!source_map_js.isEmptyOrUndefinedOrNull()) {
                    cfg_guard.cfg.source_map = source_map_js.toEnum(
                        globalThis,
                        "sourcemap",
                        options.SourceMapOption,
                    )?;
                }
            }

            if (env := config.get(globalThis, "env")?) {
                if (!env.isUndefined()) {
                    if (env == .@"null" || env == .@"false" || (env.isNumber() && env.asNumber() == 0)) {
                        cfg_guard.cfg.env_behavior = .disable;
                    } else if (env == .@"true" || (env.isNumber() && env.asNumber() == 1)) {
                        cfg_guard.cfg.env_behavior = .load_all;
                    } else if (env.isString()) {
                        const slice_guard = ZigSliceGuard{ slice: env.toSlice(globalThis, bun.default_allocator)? };
                        if (strings.eqlComptime(slice_guard.slice.slice(), "inline")) {
                            cfg_guard.cfg.env_behavior = .load_all;
                        } else if (strings.eqlComptime(slice_guard.slice.slice(), "disable")) {
                            cfg_guard.cfg.env_behavior = .disable;
                        } else if (asterisk := strings.indexOfChar(slice_guard.slice.slice(), '*')) {
                            if (asterisk > 0) {
                                cfg_guard.cfg.env_behavior = .prefix;
                                cfg_guard.cfg.env_prefix.appendSliceExact(slice_guard.slice.slice()[0..asterisk])?;
                            } else {
                                cfg_guard.cfg.env_behavior = .load_all;
                            }
                        } else {
                            return globalThis.throwInvalidArguments("env must be 'inline', 'disable', or a string with a '*' character", .{});
                        }
                    } else {
                        return globalThis.throwInvalidArguments("env must be 'inline', 'disable', or a string with a '*' character", .{});
                    }
                }
            }

            if (packages := config.getOptionalEnum(globalThis, "packages", options.PackagesOption)?) {
                cfg_guard.cfg.packages = packages;
            }

            // Parse JSX configuration
            if (jsx_value := config.getTruthy(globalThis, "jsx")?) {
                if (!jsx_value.isObject()) {
                    return globalThis.throwInvalidArguments("jsx must be an object", .{});
                }

                if (slice := jsx_value.getOptional(globalThis, "runtime", ZigString.Slice)?) {
                    const slice_guard = ZigSliceGuard{ slice: slice };
                    let str_lower: [128]u8 = undefined;
                    const len = @min(slice_guard.slice.len, str_lower.len);
                    * = strings.copyLowercase(slice_guard.slice.slice()[0..len], str_lower[0..len]);
                    if (runtime := options.JSX.RuntimeMap.get(str_lower[0..len])) {
                        cfg_guard.cfg.jsx.runtime = runtime.runtime;
                    } else {
                        return globalThis.throwInvalidArguments("Invalid jsx.runtime: '{s}'. Must be one of: 'classic', 'automatic', 'react', 'react-jsx', or 'react-jsxdev'", .{ slice_guard.slice.slice() });
                    }
                }

                if (slice := jsx_value.getOptional(globalThis, "factory", ZigString.Slice)?) {
                    const slice_guard = ZigSliceGuard{ slice: slice };
                    cfg_guard.cfg.jsx.factory = unsafe { allocator.dupe(u8, slice_guard.slice.slice()) }?;
                }

                if (slice := jsx_value.getOptional(globalThis, "fragment", ZigString.Slice)?) {
                    const slice_guard = ZigSliceGuard{ slice: slice };
                    cfg_guard.cfg.jsx.fragment = unsafe { allocator.dupe(u8, slice_guard.slice.slice()) }?;
                }

                if (slice := jsx_value.getOptional(globalThis, "importSource", ZigString.Slice)?) {
                    const slice_guard = ZigSliceGuard{ slice: slice };
                    cfg_guard.cfg.jsx.import_source = unsafe { allocator.dupe(u8, slice_guard.slice.slice()) }?;
                }

                if (dev := jsx_value.getBooleanLoose(globalThis, "development")?) {
                    cfg_guard.cfg.jsx.development = dev;
                    cfg_guard.cfg.jsx.development_origin = .stated;
                }

                if (val := jsx_value.getBooleanLoose(globalThis, "sideEffects")?) {
                    cfg_guard.cfg.jsx.side_effects = val;
                }
            }

            if (format := config.getOptionalEnum(globalThis, "format", options.Format)?) {
                cfg_guard.cfg.format = format;

                if (cfg_guard.cfg.bytecode && format != .cjs && format != .esm) {
                    return globalThis.throwInvalidArguments("format must be 'cjs' or 'esm' when bytecode is true.", .{});
                }
            }

            if (hot := config.getBooleanLoose(globalThis, "splitting")?) {
                cfg_guard.cfg.code_splitting = hot;
            }

            if (ts := config.getBooleanLoose(globalThis, "treeShaking")?) {
                cfg_guard.cfg.tree_shaking = ts;
            }

            if (minify := config.getTruthy(globalThis, "minify")?) {
                if (minify.isBoolean()) {
                    const value = minify.toBoolean();
                    cfg_guard.cfg.minify.whitespace = value;
                    cfg_guard.cfg.minify.syntax = value;
                    cfg_guard.cfg.minify.identifiers = value;
                } else if (minify.isObject()) {
                    if (whitespace := minify.getBooleanLoose(globalThis, "whitespace")?) {
                        cfg_guard.cfg.minify.whitespace = whitespace;
                    }
                    if (syntax := minify.getBooleanLoose(globalThis, "syntax")?) {
                        cfg_guard.cfg.minify.syntax = syntax;
                    }
                    if (restructure := minify.getBooleanLoose(globalThis, "restructure")?) {
                        if (restructure) cfg_guard.cfg.minify.syntax = true;
                    }
                    if (syntax := minify.getBooleanLoose(globalThis, "identifiers")?) {
                        cfg_guard.cfg.minify.identifiers = syntax;
                    }
                    if (keep_names := minify.getBooleanLoose(globalThis, "keepNames")?) {
                        cfg_guard.cfg.minify.keep_names = keep_names;
                    }
                } else {
                    return globalThis.throwInvalidArguments("Expected minify to be a boolean or an object", .{});
                }
            }

            if (entry_points := (config.getArray(globalThis, "entrypoints")? ?? config.getArray(globalThis, "entryPoints")?)) {
                let iter = entry_points.arrayIterator(globalThis)?;
                while (entry_point := iter.next()?) {
                    const slice_guard = ZigSliceGuard{ slice: entry_point.toSliceOrNull(globalThis)? };
                    cfg_guard.cfg.entry_points.insert(slice_guard.slice.slice())?;
                }
            } else {
                return globalThis.throwInvalidArguments("Expected entrypoints to be an array of strings", .{});
            }

            // Parse the files option for in-memory files
            if (files_obj := config.getOwnObject(globalThis, "files")?) {
                cfg_guard.cfg.files = BundlerFileMap.fromJS(globalThis, files_obj.toJS())?;
            }

            if (flag := config.getBooleanLoose(globalThis, "deprecatedNamespaceObjectSetters")?) {
                cfg_guard.cfg.deprecated_namespace_object_setters = flag;
            }

            if (flag := config.getBooleanLoose(globalThis, "emitDCEAnnotations")?) {
                cfg_guard.cfg.emit_dce_annotations = flag;
            }

            if (flag := config.getBooleanLoose(globalThis, "ignoreDCEAnnotations")?) {
                cfg_guard.cfg.ignore_dce_annotations = flag;
            }

            if (conditions_value := config.getTruthy(globalThis, "conditions")?) {
                if (conditions_value.isString()) {
                    const slice_guard = ZigSliceGuard{ slice: conditions_value.toSliceOrNull(globalThis)? };
                    cfg_guard.cfg.conditions.insert(slice_guard.slice.slice())?;
                } else if (conditions_value.jsType().isArray()) {
                    let iter = conditions_value.arrayIterator(globalThis)?;
                    while (entry_point := iter.next()?) {
                        const slice_guard = ZigSliceGuard{ slice: entry_point.toSliceOrNull(globalThis)? };
                        cfg_guard.cfg.conditions.insert(slice_guard.slice.slice())?;
                    }
                } else {
                    return globalThis.throwInvalidArguments("Expected conditions to be an array of strings", .{});
                }
            }

            if (css_target_val := config.getOwn(globalThis, "cssTarget")?) {
                if (!css_target_val.isUndefined() && !css_target_val.isNull()) {
                    let browsers: bun.css.targets.Browsers = {};
                    if (css_target_val.isString()) {
                        const slice_guard = ZigSliceGuard{ slice: css_target_val.toSliceOrNull(globalThis)? };
                        if (bad := browsers.addTargets(slice_guard.slice.slice())) {
                            return globalThis.throwInvalidArguments("Invalid cssTarget \"{s}\". {s}", .{ bad, bun.css.targets.EXPECTED_TARGET });
                        }
                    } else if (css_target_val.jsTypeLoose().isArray()) {
                        let iter = css_target_val.arrayIterator(globalThis)?;
                        while (entry := iter.next()?) {
                            const slice_guard = ZigSliceGuard{ slice: entry.toSliceOrNull(globalThis)? };
                            if (bad := browsers.addTargets(slice_guard.slice.slice())) {
                                return globalThis.throwInvalidArguments("Invalid cssTarget \"{s}\". {s}", .{ bad, bun.css.targets.EXPECTED_TARGET });
                            }
                        }
                    } else {
                        return globalThis.throwInvalidArguments("Expected cssTarget to be a string or an array of strings", .{});
                    }
                    cfg_guard.cfg.css_target = browsers;
                }
            }

            {
                const path_guard = ZigSliceGuard{
                    slice: brk: {
                        if (slice := config.getOptional(globalThis, "root", ZigString.Slice)?) {
                            break :brk slice;
                        }

                        const entry_points = cfg_guard.cfg.entry_points.keys();

                        // Check if all entry points are in the FileMap - if so, use cwd
                        if (cfg_guard.cfg.files.map.count() > 0) {
                            let all_in_filemap = true;
                            for (ep of entry_points) {
                                if (!cfg_guard.cfg.files.contains(ep)) {
                                    all_in_filemap = false;
                                    break;
                                }
                            }
                            if (all_in_filemap) {
                                break :brk ZigString.Slice.fromUTF8NeverFree(".");
                            }
                        }

                        if (entry_points.len == 1) {
                            break :brk ZigString.Slice.fromUTF8NeverFree(std.fs.path.dirname(entry_points[0]) ?? ".");
                        }

                        break :brk ZigString.Slice.fromUTF8NeverFree(resolve_path.getIfExistsLongestCommonPath(entry_points) ?? ".");
                    },
                };

                const dir_guard = FDGuard{
                    fd: bun.FD.fromStdDir(std.fs.cwd().openDir(path_guard.slice.slice(), .{}) catch e => {
                        return globalThis.throwPretty("{s}: failed to open root directory: {s}", .{ @errorName(e), path_guard.slice.slice() });
                    }),
                };

                let rootdir_buf: bun.PathBuffer = undefined;
                const rootdir = dir_guard.fd.getFdPath(&rootdir_buf) catch e => {
                    return globalThis.throwPretty("{s}: failed to get full root directory path: {s}", .{ @errorName(e), path_guard.slice.slice() });
                };
                cfg_guard.cfg.rootdir.appendSliceExact(rootdir)?;
            }

            if (externals := config.getOwnArray(globalThis, "external")?) {
                let iter = externals.arrayIterator(globalThis)?;
                while (entry_point := iter.next()?) {
                    const slice_guard = ZigSliceGuard{ slice: entry_point.toSliceOrNull(globalThis)? };
                    cfg_guard.cfg.external.insert(slice_guard.slice.slice())?;
                }
            }

            if (allow_unresolved_val := config.getOwn(globalThis, "allowUnresolved")?) {
                if (!allow_unresolved_val.isUndefined() && !allow_unresolved_val.isNull()) {
                    if (!allow_unresolved_val.jsTypeLoose().isArray()) {
                        return globalThis.throwInvalidArguments("allowUnresolved must be an array", .{});
                    }
                    cfg_guard.cfg.allow_unresolved = bun.StringSet.init(bun.default_allocator);
                    if (allow_unresolved_val.getLength(globalThis)? > 0) {
                        let iter = allow_unresolved_val.arrayIterator(globalThis)?;
                        while (entry := iter.next()?) {
                            const slice_guard = ZigSliceGuard{ slice: entry.toSliceOrNull(globalThis)? };
                            cfg_guard.cfg.allow_unresolved.?.insert(slice_guard.slice.slice())?;
                        }
                    }
                }
            }

            if (drops := config.getOwnArray(globalThis, "drop")?) {
                let iter = drops.arrayIterator(globalThis)?;
                while (entry := iter.next()?) {
                    const slice_guard = ZigSliceGuard{ slice: entry.toSliceOrNull(globalThis)? };
                    cfg_guard.cfg.drop.insert(slice_guard.slice.slice())?;
                }
            }

            if (drop_labels := config.getOwnArray(globalThis, "dropLabels")?) {
                let iter = drop_labels.arrayIterator(globalThis)?;
                while (entry := iter.next()?) {
                    const slice_guard = ZigSliceGuard{ slice: entry.toSliceOrNull(globalThis)? };
                    cfg_guard.cfg.drop_labels.insert(slice_guard.slice.slice())?;
                }
            }

            if (features := config.getOwnArray(globalThis, "features")?) {
                let iter = features.arrayIterator(globalThis)?;
                while (entry := iter.next()?) {
                    const slice_guard = ZigSliceGuard{ slice: entry.toSliceOrNull(globalThis)? };
                    cfg_guard.cfg.features.insert(slice_guard.slice.slice())?;
                }
            }

            if (optimize_imports := config.getOwnArray(globalThis, "optimizeImports")?) {
                let iter = optimize_imports.arrayIterator(globalThis)?;
                while (entry := iter.next()?) {
                    const slice_guard = ZigSliceGuard{ slice: entry.toSliceOrNull(globalThis)? };
                    cfg_guard.cfg.optimize_imports.insert(slice_guard.slice.slice())?;
                }
            }

            // if (try config.getOptional(globalThis, "dir", ZigString.Slice)) |slice| {
            //     defer slice.deinit();
            //     cfg.appendSliceExact(slice.slice()) catch unreachable;
            // } else {
            //     cfg.appendSliceExact(globalThis.bunVM().transpiler.fs.top_level_dir) catch unreachable;
            // }

            if (slice := config.getOptional(globalThis, "publicPath", ZigString.Slice)?) {
                const slice_guard = ZigSliceGuard{ slice: slice };
                cfg_guard.cfg.public_path.appendSliceExact(slice_guard.slice.slice())?;
            }

            if (naming := config.getTruthy(globalThis, "naming")?) {
                if (naming.isString()) {
                    if (slice := config.getOptional(globalThis, "naming", ZigString.Slice)?) {
                        const slice_guard = ZigSliceGuard{ slice: slice };
                        if (u := options.findUnterminatedPlaceholder(slice_guard.slice.slice())) {
                            return globalThis.throwInvalidArguments("{s}: unterminated \"{s}\" placeholder (missing \"]\") at position {d}", .{ "naming", u.tail, u.pos });
                        }
                        if (!strings.hasPrefixComptime(slice_guard.slice.slice(), "./")) {
                            cfg_guard.cfg.names.owned_entry_point.appendSliceExact("./")?;
                        }
                        cfg_guard.cfg.names.owned_entry_point.appendSliceExact(slice_guard.slice.slice())?;
                        cfg_guard.cfg.names.entry_point.data = cfg_guard.cfg.names.owned_entry_point.list.items;
                    }
                } else if (naming.isObject()) {
                    if (slice := naming.getOptional(globalThis, "entry", ZigString.Slice)?) {
                        const slice_guard = ZigSliceGuard{ slice: slice };
                        if (u := options.findUnterminatedPlaceholder(slice_guard.slice.slice())) {
                            return globalThis.throwInvalidArguments("{s}: unterminated \"{s}\" placeholder (missing \"]\") at position {d}", .{ "naming.entry", u.tail, u.pos });
                        }
                        if (!strings.hasPrefixComptime(slice_guard.slice.slice(), "./")) {
                            cfg_guard.cfg.names.owned_entry_point.appendSliceExact("./")?;
                        }
                        cfg_guard.cfg.names.owned_entry_point.appendSliceExact(slice_guard.slice.slice())?;
                        cfg_guard.cfg.names.entry_point.data = cfg_guard.cfg.names.owned_entry_point.list.items;
                    }

                    if (slice := naming.getOptional(globalThis, "chunk", ZigString.Slice)?) {
                        const slice_guard = ZigSliceGuard{ slice: slice };
                        if (u := options.findUnterminatedPlaceholder(slice_guard.slice.slice())) {
                            return globalThis.throwInvalidArguments("{s}: unterminated \"{s}\" placeholder (missing \"]\") at position {d}", .{ "naming.chunk", u.tail, u.pos });
                        }
                        if (!strings.hasPrefixComptime(slice_guard.slice.slice(), "./")) {
                            cfg_guard.cfg.names.owned_chunk.appendSliceExact("./")?;
                        }
                        cfg_guard.cfg.names.owned_chunk.appendSliceExact(slice_guard.slice.slice())?;
                        cfg_guard.cfg.names.chunk.data = cfg_guard.cfg.names.owned_chunk.list.items;
                    }

                    if (slice := naming.getOptional(globalThis, "asset", ZigString.Slice)?) {
                        const slice_guard = ZigSliceGuard{ slice: slice };
                        if (u := options.findUnterminatedPlaceholder(slice_guard.slice.slice())) {
                            return globalThis.throwInvalidArguments("{s}: unterminated \"{s}\" placeholder (missing \"]\") at position {d}", .{ "naming.asset", u.tail, u.pos });
                        }
                        if (!strings.hasPrefixComptime(slice_guard.slice.slice(), "./")) {
                            cfg_guard.cfg.names.owned_asset.appendSliceExact("./")?;
                        }
                        cfg_guard.cfg.names.owned_asset.appendSliceExact(slice_guard.slice.slice())?;
                        cfg_guard.cfg.names.asset.data = cfg_guard.cfg.names.owned_asset.list.items;
                    }
                } else {
                    return globalThis.throwInvalidArguments("Expected naming to be a string or an object", .{});
                }
            }

            if (define := config.getOwnObject(globalThis, "define")?) {
                let define_iter_guard = PropIterGuard{ iter: PropIter.init(globalThis, define)? };

                while (prop := define_iter_guard.iter.next()?) {
                    const property_value = define_iter_guard.iter.value;
                    const value_type = property_value.jsType();

                    if (!value_type.isStringLike()) {
                        return globalThis.throwInvalidArguments("define \"{f}\" must be a JSON string", .{ prop });
                    }

                    let val = jsc.ZigString.init("");
                    property_value.toZigString(&val, globalThis)?;
                    if (val.len == 0) {
                        val = jsc.ZigString.fromUTF8("\"\"");
                    }

                    const key = prop.toOwnedSlice(bun.default_allocator)?;

                    // value is always cloned
                    const value_guard = ZigSliceGuard{ slice: val.toSlice(bun.default_allocator) };

                    // .insert clones the value, but not the key
                    cfg_guard.cfg.define.insert(key, value_guard.slice.slice())?;
                }
            }

            if (loaders := config.getOwnObject(globalThis, "loader")?) {
                let loader_iter_guard = PropIterGuard{ iter: PropIter.init(globalThis, loaders)? };

                // `loader_iter.i` is the property position, not a dense index of yielded
                // entries. With `skip_empty_name = true` (or a skipped property getter),
                // writing at `loader_iter.i` would leave earlier slots uninitialized and
                // later freed as garbage. Use ArrayLists so the stored slice is always
                // exactly what was appended.
                let loader_names_guard = LoaderNamesGuard{ list: std.array_list.Managed(string).init(allocator) };
                let loader_values_guard = LoaderValuesGuard{ list: std.array_list.Managed(api.Loader).init(allocator) };

                loader_names_guard.list.ensureTotalCapacityPrecise(loader_iter_guard.iter.len)?;
                loader_values_guard.list.ensureTotalCapacityPrecise(loader_iter_guard.iter.len)?;

                while (prop := loader_iter_guard.iter.next()?) {
                    if (!prop.hasPrefixComptime(".") || prop.length() < 2) {
                        return globalThis.throwInvalidArguments("loader property names must be file extensions, such as '.txt'", .{});
                    }

                    loader_values_guard.list.appendAssumeCapacity(loader_iter_guard.iter.value.toEnumFromMap(
                        globalThis,
                        "loader",
                        api.Loader,
                        options.Loader.api_names,
                    )?);
                    loader_names_guard.list.appendAssumeCapacity(prop.toOwnedSlice(bun.default_allocator)?);
                }

                cfg_guard.cfg.loaders = api.LoaderMap{
                    extensions: loader_names_guard.list.items,
                    loaders: loader_values_guard.list.items,
                };
                loader_names_guard.armed = false;
                loader_values_guard.armed = false;
            }

            if (flag := config.getBooleanStrict(globalThis, "throw")?) {
                cfg_guard.cfg.throw_on_error = flag;
            }

            // Parse metafile option: boolean | string | { json?: string, markdown?: string }
            if (metafile_value := config.getOwn(globalThis, "metafile")?) {
                if (metafile_value.isBoolean()) {
                    cfg_guard.cfg.metafile = metafile_value == .@"true";
                } else if (metafile_value.isString()) {
                    // metafile: "path/to/meta.json" - shorthand for { json: "..." }
                    cfg_guard.cfg.metafile = true;
                    const slice_guard = ZigSliceGuard{ slice: metafile_value.toSlice(globalThis, bun.default_allocator)? };
                    cfg_guard.cfg.metafile_json_path.appendSliceExact(slice_guard.slice.slice())?;
                } else if (metafile_value.isObject()) {
                    // metafile: { json?: string, markdown?: string }
                    cfg_guard.cfg.metafile = true;
                    if (slice := metafile_value.getOptional(globalThis, "json", ZigString.Slice)?) {
                        const slice_guard = ZigSliceGuard{ slice: slice };
                        cfg_guard.cfg.metafile_json_path.appendSliceExact(slice_guard.slice.slice())?;
                    }
                    if (slice := metafile_value.getOptional(globalThis, "markdown", ZigString.Slice)?) {
                        const slice_guard = ZigSliceGuard{ slice: slice };
                        cfg_guard.cfg.metafile_markdown_path.appendSliceExact(slice_guard.slice.slice())?;
                    }
                } else if (!metafile_value.isUndefinedOrNull()) {
                    return globalThis.throwInvalidArguments("Expected metafile to be a boolean, string, or object with json/markdown paths", .{});
                }
            }

            if (abs_paths_value := config.getOwn(globalThis, "absPaths")?) {
                if (!abs_paths_value.isUndefinedOrNull()) {
                    if (!abs_paths_value.isArray()) {
                        return globalThis.throwInvalidArguments("absPaths can only contain \"code\", \"log\", \"metafile\"", .{});
                    }
                    let abs_it = abs_paths_value.arrayIterator(globalThis)?;
                    while (item := abs_it.next()?) {
                        if (!item.isString()) {
                            return globalThis.throwInvalidArguments("absPaths can only contain \"code\", \"log\", \"metafile\"", .{});
                        }
                        const sg = ZigSliceGuard{ slice: item.toSlice(globalThis, bun.default_allocator)? };
                        const s = sg.slice.slice();
                        if (bun.strings.eqlComptime(s, "code")) {
                            cfg_guard.cfg.abs_paths_code = true;
                        } else if (bun.strings.eqlComptime(s, "metafile")) {
                            cfg_guard.cfg.abs_paths_metafile = true;
                        } else if (bun.strings.eqlComptime(s, "log")) {
                        } else {
                            return globalThis.throwInvalidArguments("absPaths can only contain \"code\", \"log\", \"metafile\"", .{});
                        }
                    }
                }
            }

            if (slice := config.getOptional(globalThis, "tsconfig", ZigString.Slice)?) {
                const slice_guard = ZigSliceGuard{ slice: slice };
                const raw_path = slice_guard.slice.slice();
                if (raw_path.len > 0) {
                    let cwd_buf: bun.PathBuffer = undefined;
                    let abs_buf: bun.PathBuffer = undefined;
                    let final_buf: bun.PathBuffer = undefined;
                    const abs_path = if (std.fs.path.isAbsolute(raw_path))
                        raw_path
                    else brk: {
                        const cwd = bun.getcwd(&cwd_buf) catch e => {
                            return globalThis.throwError(e, "Failed to get current working directory");
                        };
                        let raw_parts: [1]string = [raw_path];
                        break :brk bun.path.joinAbsStringBuf(cwd, &abs_buf, &raw_parts, .auto);
                    };
                    const final_path = if (bun.sys.existsAtType(bun.FD.cwd(), abs_path).unwrapOr(.file) == .directory) brk: {
                        let ts_parts: [1]string = ["tsconfig.json"];
                        break :brk bun.path.joinAbsStringBuf(abs_path, &final_buf, &ts_parts, .auto);
                    } else abs_path;
                    cfg_guard.cfg.tsconfig_override.appendSliceExact(final_path)?;
                }
            }

            if (raw_val := (config.getTruthy(globalThis, "tsconfigRaw")?)) {
                if (cfg_guard.cfg.tsconfig_override.list.items.len > 0) {
                    return globalThis.throwInvalidArguments("Cannot use both tsconfigRaw and tsconfig", .{});
                }
                if (raw_val.isString()) {
                    const raw_slice = raw_val.toSlice(globalThis, bun.default_allocator)?;
                    const raw_guard = ZigSliceGuard{ slice: raw_slice };
                    cfg_guard.cfg.tsconfig_raw.appendSliceExact(raw_guard.slice.slice())?;
                } else if (raw_val.isObject() && !raw_val.isArray() && !raw_val.isCallable()) {
                    let json_str = bun.String.empty;
                    raw_val.jsonStringifyFast(globalThis, &json_str)?;
                    if (globalThis.hasException()) return error.JSError;
                    const json_slice = json_str.toUTF8(bun.default_allocator);
                    defer json_slice.deinit();
                    json_str.deref();
                    cfg_guard.cfg.tsconfig_raw.appendSliceExact(json_slice.slice())?;
                } else {
                    return globalThis.throwInvalidArguments("tsconfigRaw must be a string or an object", .{});
                }
            }

            const is_aot = asksForAot(globalThis, config)?;
            checkKeysRefusedBesideCompile(globalThis, config, is_aot)?;

            if (compile := (CompileOptions.fromJS(
                globalThis,
                config,
                bun.default_allocator,
                if (cfg_guard.cfg.compile != null) cfg_guard.cfg.compile.?.compile_target else null,
            )?)) {
                cfg_guard.cfg.compile = compile;
            }

            if (*compile := cfg_guard.cfg.compile) {
                // When compile + target=browser + all HTML entrypoints, produce standalone HTML.
                // Otherwise, default to bun executable compile.
                const has_all_html_entrypoints = brk: {
                    if (cfg_guard.cfg.entry_points.count() == 0) break :brk false;
                    for (ep of cfg_guard.cfg.entry_points.keys()) {
                        if (!strings.hasSuffixComptime(ep, ".html")) break :brk false;
                    }
                    break :brk true;
                };
                const is_standalone_html = cfg_guard.cfg.target == .browser && has_all_html_entrypoints;
                if (is_standalone_html) {
                    if (compile.assets.items.len > 0) {
                        return globalThis.throwInvalidArguments("Cannot use compile.assets with target 'browser' for standalone HTML", .{});
                    }
                } else {
                    if (!cfg_guard.cfg.bytecode && !compile.aot && !compile.bytecode_order.isEmpty()) {
                        return globalThis.throwInvalidArguments("compile.bytecodeOrder requires bytecode: true", .{});
                    }
                    cfg_guard.cfg.target = .bun;

                    if (compile.aot) {
                        if (cfg_guard.cfg.bytecode) {
                            return globalThis.throwInvalidArguments("compile.aot cannot be used with bytecode. Choose compile.aot for machine code or bytecode for bytecode", .{});
                        }
                        cfg_guard.cfg.format = .esm;
                        if (!compile.compile_runtime) {
                            if (compile.trim) {
                                return globalThis.throwInvalidArguments("Cannot use compile.trim with compile.runtime: false", .{});
                            }
                            if (!compile.executable_path.isEmpty()) {
                                return globalThis.throwInvalidArguments("Cannot use compile.executablePath with compile.runtime: false", .{});
                            }
                        }
                        if (!compile.explain.isEmpty()) {
                            let it = std.mem.splitScalar(u8, compile.explain.slice(), ',');
                            while (tok := it.next()) {
                                if (tok.len == 0) continue;
                                const valid = strings.eqlComptime(tok, "text") ||
                                    strings.eqlComptime(tok, "json") ||
                                    strings.eqlComptime(tok, "guards") ||
                                    strings.eqlComptime(tok, "guards-json") ||
                                    strings.eqlComptime(tok, "trim") ||
                                    strings.eqlComptime(tok, "allocations") ||
                                    strings.eqlComptime(tok, "forms") ||
                                    strings.eqlComptime(tok, "statistics");
                                if (!valid) {
                                    return globalThis.throwInvalidArguments("Invalid value for compile.explain: \"{s}\"", .{tok});
                                }
                            }
                        }
                        if (!compile.aot_harden.isEmpty()) {
                            let it = std.mem.splitScalar(u8, compile.aot_harden.slice(), ',');
                            while (tok := it.next()) {
                                if (tok.len == 0) continue;
                                const valid = strings.eqlComptime(tok, "proof-checks") ||
                                    strings.eqlComptime(tok, "bounds-checks") ||
                                    strings.eqlComptime(tok, "ignore-told-ranges");
                                if (!valid) {
                                    return globalThis.throwInvalidArguments("Invalid value for compile.aotHarden: \"{s}\". Expected proof-checks or bounds-checks", .{tok});
                                }
                            }
                        }
                    } else {
                        const aot_only_opt: ([]const u8)? = if (!compile.explain.isEmpty())
                            "compile.explain"
                        else if (!compile.compile_function_source)
                            "compile.functionSource: false"
                        else if (!compile.compile_runtime)
                            "compile.runtime: false"
                        else if (compile.obfuscate)
                            "compile.obfuscate"
                        else if (compile.compile_inspector)
                            "compile.inspector"
                        else if (compile.aot_allow_code_from_disk)
                            "compile.aotAllowCodeFromDisk"
                        else if (!compile.aot_harden.isEmpty())
                            "compile.aotHarden"
                        else if (!compile.aot_check.isEmpty())
                            "compile.aotCheck"
                        else if (!compile.aot_testing.isEmpty())
                            "compile.aotTesting"
                        else if (!compile.aot_out.isEmpty())
                            "compile.aotOut"
                        else if (!compile.aot_order.isEmpty())
                            "compile.aotOrder"
                        else if (compile.aot_record_order)
                            "compile.aotRecordOrder"
                        else
                            null;
                        if (opt_name := aot_only_opt) {
                            return globalThis.throwInvalidArguments("{s} requires compile.aot: true", .{opt_name});
                        }
                    }

                    const define_keys = compile.compile_target.defineKeys();
                    const define_values = compile.compile_target.defineValues();
                    let def_i: usize = 0;
                    while (def_i < define_keys.len) : (def_i += 1) {
                        const key = define_keys[def_i];
                        const value = define_values[def_i];
                        cfg_guard.cfg.define.insert(key, value)?;
                    }

                    const base_public_path = bun.StandaloneModuleGraph.targetBasePublicPath(cfg_guard.cfg.compile.?.compile_target.os, "root/");
                    cfg_guard.cfg.public_path.append(base_public_path)?;

                    // When using --compile, only `external` sourcemaps work, as we do not
                    // look at the source map comment. Override any other sourcemap type.
                    if (cfg_guard.cfg.source_map != .none) {
                        cfg_guard.cfg.source_map = .external;
                    }

                    if (compile.outfile.isEmpty()) {
                        const entry_point = cfg_guard.cfg.entry_points.keys()[0];
                        let outfile = std.fs.path.basename(entry_point);
                        const ext = std.fs.path.extension(outfile);
                        if (ext.len > 0) {
                            outfile = outfile[0 .. outfile.len - ext.len];
                        }

                        if (strings.eqlComptime(outfile, "index")) {
                            outfile = std.fs.path.basename(std.fs.path.dirname(entry_point) ?? "index");
                        }

                        if (strings.eqlComptime(outfile, "bun")) {
                            outfile = std.fs.path.basename(std.fs.path.dirname(entry_point) ?? "bun");
                        }

                        // If argv[0] is "bun" or "bunx", we don't check if the binary is standalone
                        if (strings.eqlComptime(outfile, "bun") || strings.eqlComptime(outfile, "bunx")) {
                            return globalThis.throwInvalidArguments("cannot use compile with an output file named 'bun' because bun won't realize it's a standalone executable. Please choose a different name for compile.outfile", .{});
                        }

                        compile.outfile.appendSliceExact(outfile)?;
                    }
                }
            }

            // ESM bytecode requires compile because module_info (import/export metadata)
            // is only available in compiled binaries. Without it, JSC must parse the file
            // twice (once for module analysis, once for bytecode), which is a deopt.
            if (cfg_guard.cfg.bytecode && cfg_guard.cfg.format == .esm && cfg_guard.cfg.compile == null) {
                return globalThis.throwInvalidArguments("ESM bytecode requires compile: true. Use format: 'cjs' for bytecode without compile.", .{});
            }

            // Validate standalone HTML mode: compile + browser target + all HTML entrypoints
            if (cfg_guard.cfg.compile != null && cfg_guard.cfg.target == .browser) {
                const has_all_html = brk: {
                    if (cfg_guard.cfg.entry_points.count() == 0) break :brk false;
                    for (ep of cfg_guard.cfg.entry_points.keys()) {
                        if (!strings.hasSuffixComptime(ep, ".html")) break :brk false;
                    }
                    break :brk true;
                };
                if (has_all_html && cfg_guard.cfg.code_splitting) {
                    return globalThis.throwInvalidArguments("Cannot use compile with target 'browser' and splitting for standalone HTML", .{});
                }
            }

            cfg_guard.armed = false;
            plugins_guard.armed = false;
            return cfg_guard.cfg;
        }

        pub const Names = BundlerNames;
        pub const Minify = BundlerMinify;
        pub const Serve = BundlerServe;


        fn deinit(*_, allocator: std.mem.Allocator) {
            _.entry_points.deinit();
            _.external.deinit();
            if (*a := _.allow_unresolved) a.deinit();
            _.define.deinit();
            _.dir.deinit();
            _.serve.deinit(allocator);
            if (loaders := _.loaders) {
                for (ext of loaders.extensions) {
                    unsafe { bun.default_allocator.free(ext); }
                }
                unsafe {
                    bun.default_allocator.free(loaders.loaders);
                    bun.default_allocator.free(loaders.extensions);
                }
            }
            // Free JSX allocated strings
            if (_.jsx.factory.len > 0) {
                unsafe { allocator.free(_.jsx.factory); }
                _.jsx.factory = "";
            }
            if (_.jsx.fragment.len > 0) {
                unsafe { allocator.free(_.jsx.fragment); }
                _.jsx.fragment = "";
            }
            if (_.jsx.import_source.len > 0) {
                unsafe { allocator.free(_.jsx.import_source); }
                _.jsx.import_source = "";
            }
            _.names.deinit();
            _.outdir.deinit();
            _.rootdir.deinit();
            _.public_path.deinit();
            _.conditions.deinit();
            _.drop.deinit();
            _.drop_labels.deinit();
            _.features.deinit();
            _.banner.deinit();
            if (*compile := _.compile) {
                compile.deinit();
            }
            _.env_prefix.deinit();
            _.footer.deinit();
            _.tsconfig_override.deinit();
            _.tsconfig_raw.deinit();
            _.optimize_imports.deinit();
            _.files.deinitAndUnprotect();
            _.metafile_json_path.deinit();
            _.metafile_markdown_path.deinit();
        }
    }

        pub struct BundlerMiniImportRecord {
            kind: bun.ImportKind,
            source_file: string = "",
            namespace: string = "",
            specifier: string = "",
            importer_source_index: u32,
            import_record_index: u32 = 0,
            range: logger.Range = logger.Range.None,
            original_target: options.Target,
            loader: options.Loader? = null,
        }

pub struct BundlerResolveSuccess {
    path: []const u8 = "",
    namespace: []const u8 = "",
    external: bool = false,

    fn deinit(*_) {
        unsafe { bun.default_allocator.free(_.path); }
        unsafe { bun.default_allocator.free(_.namespace); }
    }
}

pub union(enum) BundlerResolveValue {
    @"err": logger.Msg,
    success: BundlerResolveSuccess,
    no_match: void,
    pending: void,
    consumed: void,

    fn consume(*_): BundlerResolveValue {
        const result = _.*;
        _.* = { consumed: undefined };
        return result;
    }

    fn deinit(*_) {
        switch (_.*) {
            .success => |*success| {
                success.deinit();
            },
            .@"err" => |*e| {
                e.deinit(bun.default_allocator);
            },
            .no_match, .pending, .consumed => {},
        }
        _.* = { consumed: undefined };
    }
}

    pub struct BundlerResolve {
        bv2: *BundleV2,
        import_record: BundlerMiniImportRecord,
        value: Value,

        js_task: jsc.AnyTask,
        task: jsc.AnyEventLoop.Task,
        defer_task: jsc.AnyEventLoop.Task,

        pub const MiniImportRecord = BundlerMiniImportRecord;
        pub const Success = BundlerResolveSuccess;
        pub const Value = BundlerResolveValue;


        static fn init(bv2: *bun.BundleV2, record: BundlerMiniImportRecord): BundlerResolve {
            return {
                bv2: bv2,
                import_record: record,
                value: .pending,

                task: undefined,
                defer_task: undefined,
                js_task: undefined,
            };
        }



        fn deinit(*_) {
            _.value.deinit();
            unsafe { bun.default_allocator.destroy(_); }
        }

        const AnyTask = jsc.AnyTask.New(@This(), runOnJSThread);

        fn dispatch(*_) {
            _.js_task = AnyTask.init(_);
            _.bv2.jsLoopForPlugins().enqueueTaskConcurrent(jsc.ConcurrentTask.create(_.js_task.task()));
        }

        fn runOnJSThread(*_) {
            _.bv2.plugins.?.matchOnResolve(
                _.import_record.specifier,
                _.import_record.namespace,
                _.import_record.source_file,
                _,
                _.import_record.kind,
            );
        }

        @export @c static fn JSBundlerPlugin__onResolveAsync(
            resolve: *BundlerResolve,
            _: *!,
            path_value: JSValue,
            namespace_value: JSValue,
            external_value: JSValue,
        ) {
            if (path_value.isEmptyOrUndefinedOrNull() || namespace_value.isEmptyOrUndefinedOrNull()) {
                resolve.value = { no_match: undefined };
            } else {
                const global = resolve.bv2.plugins.?.globalObject();
                let path = path_value.toSliceCloneWithAllocator(global, bun.default_allocator) catch e => {
                    if (e == error.OutOfMemory) bun.outOfMemory();
                    const exception = global.takeException(e);
                    const msg = BundlerPlugin.msgFromJS(resolve.bv2.plugins.?, resolve.import_record.source_file, exception);
                    resolve.value = { @"err": msg };
                    resolve.bv2.onResolveAsync(resolve);
                    return;
                };
                const namespace = namespace_value.toSliceCloneWithAllocator(global, bun.default_allocator) catch e => {
                    path.deinit();
                    if (e == error.OutOfMemory) bun.outOfMemory();
                    const exception = global.takeException(e);
                    const msg = BundlerPlugin.msgFromJS(resolve.bv2.plugins.?, resolve.import_record.source_file, exception);
                    resolve.value = { @"err": msg };
                    resolve.bv2.onResolveAsync(resolve);
                    return;
                };
                resolve.value = {
                    success: {
                        path: path.slice(),
                        namespace: namespace.slice(),
                        external: external_value.to(bool),
                    },
                };
            }

            resolve.bv2.onResolveAsync(resolve);
        }


    }

pub struct BundlerLoadSuccess {
    source_code: []const u8 = "",
    loader: options.Loader = .file,
}

pub union(enum) BundlerLoadValue {
    @"err": logger.Msg,
    success: BundlerLoadSuccess,
    pending: void,
    no_match: void,
    consumed: void,

    fn deinit(*_) {
        switch (_.*) {
            .success => |success| {
                unsafe { bun.default_allocator.free(success.source_code); }
            },
            .@"err" => |*e| {
                e.deinit(bun.default_allocator);
            },
            .no_match, .pending, .consumed => {},
        }
        _.* = { consumed: undefined };
    }

    fn consume(*_): BundlerLoadValue {
        const result = _.*;
        _.* = { consumed: undefined };
        return result;
    }
}


    const DeferredTask = bun.bundle_v2.DeferredTask;


    pub struct BundlerLoad {
        bv2: *BundleV2,

        source_index: Index,
        default_loader: options.Loader,
        path: []const u8,
        namespace: []const u8,

        value: Value,
        js_task: jsc.AnyTask,
        task: jsc.AnyEventLoop.Task,
        defer_task: jsc.AnyEventLoop.Task,
        parse_task: *bun.ParseTask,
        /// Faster path: skip the extra threadpool dispatch when the file is not found
        was_file: bool,
        /// Defer may only be called once
        called_defer: bool,

        const debug_deferred = bun.Output.scoped(.BUNDLER_DEFERRED, .hidden);

        static fn init(bv2: *bun.BundleV2, parse: *bun.bundle_v2.ParseTask): BundlerLoad {
            return {
                bv2: bv2,
                parse_task: parse,
                source_index: parse.source_index,
                default_loader: parse.path.loader(&bv2.transpiler.options.loaders) ?? .js,
                value: .pending,
                path: parse.path.text,
                namespace: parse.path.namespace,
                was_file: false,
                called_defer: false,
                task: undefined,
                defer_task: undefined,
                js_task: undefined,
            };
        }

        static fn bakeGraph(load: *const BundlerLoad): bun.bake.Graph {
            return load.parse_task.known_target.bakeGraph();
        }

        pub const Success = BundlerLoadSuccess;
        pub const Value = BundlerLoadValue;

        fn deinit(*_) {
            unsafe { debug("Deinit Load(0{x}, {s})", .{ @intFromPtr(_), _.path }); }
            _.value.deinit();
        }

        const AnyTask = jsc.AnyTask.New(@This(), runOnJSThread);

        static fn runOnJSThread(load: *BundlerLoad) {
            load.bv2.plugins.?.matchOnLoad(
                load.path,
                load.namespace,
                load,
                load.default_loader,
                load.bakeGraph() != .client,
            );
        }

        fn dispatch(*_) {
            _.js_task = AnyTask.init(_);
            const concurrent_task = jsc.ConcurrentTask.createFrom(&_.js_task);
            _.bv2.jsLoopForPlugins().enqueueTaskConcurrent(concurrent_task);
        }

        @export @c static fn JSBundlerPlugin__onDefer(load: *BundlerLoad, global: *jsc.JSGlobalObject): JSValue {
            return jsc.toJSHostCall(global, @src(), BundlerLoad.onDefer, .{ load, global });
        }
        fn onDefer(*_, globalObject: *jsc.JSGlobalObject): bun.JSError!JSValue {
            if (_.called_defer) {
                return globalObject.throw("Can't call .defer() more than once within an onLoad plugin", .{});
            }
            _.called_defer = true;

            unsafe { debug_deferred("JSBundlerPlugin__onDefer(0x{x}, {s})", .{ @intFromPtr(_), _.path }); }

            // Notify the bundler thread about the deferral. This will decrement
            // the pending item counter and increment the deferred counter.
            switch (_.parse_task.ctx.loop().*) {
                .js => |jsc_event_loop| {
                    jsc_event_loop.enqueueTaskConcurrent(jsc.ConcurrentTask.fromCallback(_.parse_task.ctx, BundleV2.onNotifyDefer));
                },
                .mini => |*mini| {
                    mini.enqueueTaskConcurrentWithExtraCtx(
                        BundlerLoad,
                        BundleV2,
                        _,
                        BundlerLoad.onNotifyDeferMini,
                        .defer_task,
                    );
                },
            }

            return _.bv2.plugins.?.appendDeferPromise();
        }

        static fn onNotifyDeferMini(load: *BundlerLoad, bundle: *BundleV2) {
            * = load;
            bundle.onNotifyDefer();
        }

        @export @c fn JSBundlerPlugin__onLoadAsync(
            *_,
            _: *!,
            source_code_value: JSValue,
            loader_as_int: JSValue,
        ) {
            jsc.markBinding(@src());
            if (source_code_value.isEmptyOrUndefinedOrNull() || loader_as_int.isEmptyOrUndefinedOrNull() || !loader_as_int.isNumber()) {
                _.value = { no_match: undefined };

                if (_.was_file && !_.called_defer) {
                    // Faster path: skip the extra threadpool dispatch
                    _.bv2.graph.pool.worker_pool.schedule(bun.ThreadPool.Batch.@"from"(&_.parse_task.task));
                    _.deinit();
                    return;
                }
            } else {
                const loader: api.Loader = @enumFromInt(loader_as_int.to(u8));
                const global = _.bv2.plugins.?.globalObject();
                const source_code = jsc.Node.StringOrBuffer.fromJSToOwnedSlice(global, source_code_value, bun.default_allocator) catch e => {
                    if (e == error.OutOfMemory) bun.outOfMemory();
                    const exception = global.takeException(e);
                    const msg = BundlerPlugin.msgFromJS(_.bv2.plugins.?, _.path, exception);
                    _.value = { @"err": msg };
                    _.bv2.onLoadAsync(_);
                    return;
                };
                _.value = {
                    success: {
                        loader: options.Loader.fromAPI(loader),
                        source_code: source_code,
                    },
                };
            }

            _.bv2.onLoadAsync(_);
        }


    }


extern fn JSBundlerPlugin__create(global: *jsc.JSGlobalObject, target: jsc.JSGlobalObject.BunPluginTarget): *BundlerPlugin;
extern fn JSBundlerPlugin__callOnBeforeParsePlugins(
    plugin: *BundlerPlugin,
    bun_context: *!,
    namespace: *const String,
    path: *const String,
    on_before_parse_args: *!?,
    on_before_parse_result: *!?,
    should_continue: *i32,
): i32;
extern fn JSBundlerPlugin__hasOnBeforeParsePlugins(plugin: *BundlerPlugin): i32;
extern fn JSBundlerPlugin__tombstone(plugin: *BundlerPlugin);
extern fn JSBundlerPlugin__runOnEndCallbacks(plugin: *BundlerPlugin, arg1: jsc.JSValue, arg2: jsc.JSValue, arg3: jsc.JSValue): jsc.JSValue;
extern fn JSBundlerPlugin__globalObject(plugin: *BundlerPlugin): *jsc.JSGlobalObject;
extern fn JSBundlerPlugin__anyMatches(
    plugin: *BundlerPlugin,
    namespaceString: *const String,
    path: *const String,
    is_onLoad: bool,
): bool;
extern fn JSBundlerPlugin__matchOnLoad(
    plugin: *BundlerPlugin,
    namespaceString: *const String,
    path: *const String,
    context: *!,
    loader: u8,
    is_server_side: bool,
);
extern fn JSBundlerPlugin__matchOnResolve(
    plugin: *BundlerPlugin,
    namespaceString: *const String,
    path: *const String,
    importer: *const String,
    context: *!,
    kind: u8,
);
extern fn JSBundlerPlugin__drainDeferred(plugin: *BundlerPlugin, rejected: bool);
extern fn JSBundlerPlugin__appendDeferPromise(plugin: *BundlerPlugin): JSValue;
extern fn JSBundlerPlugin__setConfig(plugin: *BundlerPlugin, config: *!);
extern fn JSBundlerPlugin__runSetupFunction(
    plugin: *BundlerPlugin,
    arg1: jsc.JSValue,
    arg2: jsc.JSValue,
    arg3: jsc.JSValue,
    arg4: jsc.JSValue,
    arg5: jsc.JSValue,
): JSValue;

    @opaque pub struct BundlerPlugin {
        static fn create(global: *jsc.JSGlobalObject, target: jsc.JSGlobalObject.BunPluginTarget): *BundlerPlugin {
            jsc.markBinding(@src());
            const plugin = JSBundlerPlugin__create(global, target);
            jsc.JSValue.fromCell(plugin).protect();
            return plugin;
        }


        fn callOnBeforeParsePlugins(*_, ctx: *!, namespace: *const String, path: *const String, on_before_parse_args: *!?, on_before_parse_result: *!?, should_continue: *i32): i32 {
            return JSBundlerPlugin__callOnBeforeParsePlugins(_, ctx, namespace, path, on_before_parse_args, on_before_parse_result, should_continue);
        }

        fn hasOnBeforeParsePlugins(*_): bool {
            return JSBundlerPlugin__hasOnBeforeParsePlugins(_) != 0;
        }


        fn runOnEndCallbacks(*_, globalThis: *jsc.JSGlobalObject, build_promise: *jsc.JSPromise, build_result: jsc.JSValue, rejection: bun.JSError!jsc.JSValue): bun.JSError!jsc.JSValue {
            jsc.markBinding(@src());

            const rejection_value = rejection catch e =>
                if (e == error.OutOfMemory) globalThis.createOutOfMemoryError()
                else if (e == error.JSError) globalThis.takeError(e)
                else return error.JSTerminated;

            let scope: jsc.TopExceptionScope = undefined;
            scope.init(globalThis, @src());
            const scope_guard = TopExceptionScopeGuard{ scope: &scope };

            const value = JSBundlerPlugin__runOnEndCallbacks(
                _,
                build_promise.asValue(globalThis),
                build_result,
                rejection_value,
            );

            scope.returnIfException()?;

            return value;
        }

        fn deinit(*_) {
            jsc.markBinding(@src());
            JSBundlerPlugin__tombstone(_);
            jsc.JSValue.fromCell(_).unprotect();
        }

        pub const globalObject = JSBundlerPlugin__globalObject;




        pub const appendDeferPromise = JSBundlerPlugin__appendDeferPromise;

        fn hasAnyMatches(
            *_,
            path: *const Fs.Path,
            is_onLoad: bool,
        ): bool {
            jsc.markBinding(@src());
            const tracer_guard = PerfTracerGuard{ tracer: bun.perf.trace("JSBundler.hasAnyMatches") };

            const namespace_guard = BunStringGuard{
                str: if (path.isFile())
                    bun.String.empty
                else
                    bun.String.cloneUTF8(path.namespace),
            };
            const path_guard = BunStringGuard{ str: bun.String.cloneUTF8(path.text) };
            return JSBundlerPlugin__anyMatches(_, &namespace_guard.str, &path_guard.str, is_onLoad);
        }

        fn matchOnLoad(
            *_,
            path: []const u8,
            namespace: []const u8,
            context: *!,
            default_loader: options.Loader,
            is_server_side: bool,
        ) {
            jsc.markBinding(@src());
            const tracer_guard = PerfTracerGuard{ tracer: bun.perf.trace("JSBundler.matchOnLoad") };
            unsafe { debug("JSBundler.matchOnLoad(0x{x}, {s}, {s})", .{ @intFromPtr(_), namespace, path }); }
            const namespace_guard = BunStringGuard{
                str: if (namespace.len == 0)
                    bun.String.static("file")
                else
                    bun.String.cloneUTF8(namespace),
            };
            const path_guard = BunStringGuard{ str: bun.String.cloneUTF8(path) };
            JSBundlerPlugin__matchOnLoad(_, &namespace_guard.str, &path_guard.str, context, @intFromEnum(default_loader), is_server_side);
        }

        fn matchOnResolve(
            *_,
            path: []const u8,
            namespace: []const u8,
            importer: []const u8,
            context: *!,
            import_record_kind: bun.ImportKind,
        ) {
            jsc.markBinding(@src());
            const tracer_guard = PerfTracerGuard{ tracer: bun.perf.trace("JSBundler.matchOnResolve") };
            const namespace_guard = BunStringGuard{
                str: if (strings.eqlComptime(namespace, "file"))
                    bun.String.empty
                else
                    bun.String.cloneUTF8(namespace),
            };
            const path_guard = BunStringGuard{ str: bun.String.cloneUTF8(path) };
            const importer_guard = BunStringGuard{ str: bun.String.cloneUTF8(importer) };
            JSBundlerPlugin__matchOnResolve(_, &namespace_guard.str, &path_guard.str, &importer_guard.str, context, @intFromEnum(import_record_kind));
        }

        fn addPlugin(
            *_,
            object: jsc.JSValue,
            config: jsc.JSValue,
            onstart_promises_array: jsc.JSValue,
            is_last: bool,
            is_bake: bool,
        ): !JSValue {
            jsc.markBinding(@src());
            const tracer_guard = PerfTracerGuard{ tracer: bun.perf.trace("JSBundler.addPlugin") };
            return bun.jsc.fromJSHostCall(globalObject(_), @src(), JSBundlerPlugin__runSetupFunction, .{
                _,
                object,
                config,
                onstart_promises_array,
                JSValue.jsBoolean(is_last),
                JSValue.jsBoolean(is_bake),
            });
        }

        fn drainDeferred(*_, rejected: bool): bun.JSError!void {
            return bun.jsc.fromJSHostCallGeneric(_.globalObject(), @src(), JSBundlerPlugin__drainDeferred, .{ _, rejected });
        }

        fn setConfig(*_, config: *!) {
            jsc.markBinding(@src());
            JSBundlerPlugin__setConfig(_, config);
        }



        @export @c static fn JSBundlerPlugin__addError(
            ctx: *!,
            plugin: *BundlerPlugin,
            exception: JSValue,
            which: JSValue,
        ) {
            switch (which.to(i32)) {
                0 => {
                    const resolve: *BundlerResolve = bun.cast(*BundlerResolve, ctx);
                    const msg = msgFromJS(plugin, resolve.import_record.source_file, exception);
                    resolve.value = { @"err": msg };
                    resolve.bv2.onResolveAsync(resolve);
                },
                1 => {
                    const load: *BundlerLoad = bun.cast(*BundlerLoad, ctx);
                    const msg = msgFromJS(plugin, load.path, exception);
                    load.value = { @"err": msg };
                    load.bv2.onLoadAsync(load);
                },
                else => @panic("invalid error type"),
            }
        }

        /// Convert a JS exception value into a `logger.Msg`. If the conversion itself throws
        /// (e.g. `Symbol.toPrimitive` on the thrown object throws), clear that secondary
        /// exception and return a generic fallback message so `onResolveAsync`/`onLoadAsync`
        /// is still called and the bundler's pending-item counter is decremented. Returning
        /// early here would cause `Bun.build` to hang forever waiting on the counter.
        static fn msgFromJS(plugin: *BundlerPlugin, file: []const u8, exception: JSValue): logger.Msg {
            return logger.Msg.fromJS(
                bun.default_allocator,
                plugin.globalObject(),
                file,
                exception,
            ) catch e => {
                if (e == error.OutOfMemory) bun.outOfMemory();
                // We are already producing a build error for the original plugin
                // exception; the secondary exception from string conversion is not
                // useful to the user and should not be treated as unhandled.
                * = plugin.globalObject().clearExceptionExceptTermination();
                return {
                    data: {
                        text: bun.handleOom(unsafe {
                            bun.default_allocator.dupe(
                                u8,
                                "A bundler plugin threw a value that could not be converted to a string",
                            )
                        }),
                        location: { file: file, line: -1, column: -1 },
                    },
                };
            };
        }
    }


pub struct JSBundler {
    pub const OwnedString = bun.MutableString;
    pub const FileMap = BundlerFileMap;
    pub const Config = BundlerConfig;
    pub const Resolve = BundlerResolve;
    pub const Load = BundlerLoad;
    pub const Plugin = BundlerPlugin;

    static fn build(
        globalThis: *jsc.JSGlobalObject,
        arguments: []const jsc.JSValue,
    ): bun.JSError!jsc.JSValue {
        if (arguments.len == 0 || !arguments[0].isObject()) {
            return globalThis.throwInvalidArguments("Expected a config object to be passed to Bun.build", .{});
        }

        const vm = globalThis.bunVM();

        // Detect and prevent calling Bun.build from within a macro during bundling.
        // This would cause a deadlock because:
        // 1. The bundler thread (singleton) is processing the outer Bun.build
        // 2. During parsing, it encounters a macro and evaluates it
        // 3. The macro calls Bun.build, which tries to enqueue to the same singleton thread
        // 4. The singleton thread is blocked waiting for the macro to complete -> deadlock
        if (vm.macro_mode) {
            return globalThis.throw(
                "Bun.build cannot be called from within a macro during bundling.\n\nThis would cause a deadlock because the bundler is waiting for the macro to complete,\nbut the macro's Bun.build call is waiting for the bundler.\n\nTo bundle code at compile time in a macro, use Bun.spawnSync to invoke the CLI:\n  const result = Bun.spawnSync([\"bun\", \"build\", entrypoint, \"--format=esm\"]);",
                .{},
            );
        }

        let plugins: (*BundlerPlugin)? = null;
        let config = BundlerConfig.fromJS(globalThis, arguments[0], &plugins, bun.default_allocator)?;

        if (*compile := config.compile) {
            if (compile.aot) {
                const default_target = CompileTarget{};
                const ct = compile.compile_target;
                const is_cross_compile = ct.os != default_target.os ||
                    ct.arch != default_target.arch ||
                    ct.libc != default_target.libc ||
                    !ct.version.eql(default_target.version);
                const bad_banner = aotTextHasCode(config.banner.slice());
                const bad_footer = aotTextHasCode(config.footer.slice());
                if (is_cross_compile || bad_banner || bad_footer) {
                    const throw_on_error = config.throw_on_error;
                    config.deinit(bun.default_allocator);
                    if (p := plugins) p.deinit();
                    let log = bun.logger.Log.init(bun.default_allocator);
                    defer log.deinit();
                    if (is_cross_compile) {
                        log.addError(null, bun.logger.Loc.Empty, "--aot can't cross-compile. It only builds for the platform it runs on") catch {};
                    }
                    if (bad_banner) {
                        log.addError(null, bun.logger.Loc.Empty, "--aot does not support --banner with code") catch {};
                    }
                    if (bad_footer) {
                        log.addError(null, bun.logger.Loc.Empty, "--aot does not support --footer with code") catch {};
                    }
                    if (throw_on_error) {
                        const aggregate_error = log.toJSAggregateError(globalThis, bun.String.static("Bundle failed"))?;
                        return jsc.JSPromise.rejectedPromise(globalThis, aggregate_error).asValue(globalThis);
                    }
                    const build_result = jsc.JSValue.createEmptyObject(globalThis, 3);
                    const empty_outputs = jsc.JSValue.createEmptyArray(globalThis, 0)?;
                    build_result.put(globalThis, jsc.ZigString.static("outputs"), empty_outputs);
                    build_result.put(globalThis, jsc.ZigString.static("success"), .false);
                    const logs_arr = log.toJSArray(globalThis, bun.default_allocator)?;
                    build_result.put(globalThis, jsc.ZigString.static("logs"), logs_arr);
                    return jsc.JSPromise.resolvedPromiseValue(globalThis, build_result);
                }
                compile.compile_target.baseline = default_target.baseline;
            }
        }

        return bun.BundleV2.generateFromJavaScript(
            config,
            plugins,
            globalThis,
            vm.eventLoop(),
            bun.default_allocator,
        );
    }

    /// `Bun.build(config)`
    static fn buildFn(
        globalThis: *jsc.JSGlobalObject,
        callframe: *jsc.CallFrame,
    ): bun.JSError!jsc.JSValue {
        const arguments = callframe.arguments_old(1);
        return build(globalThis, arguments.slice());
    }

}

pub const FileMap = BundlerFileMap;
pub const Config = BundlerConfig;
pub const Resolve = BundlerResolve;
pub const Load = BundlerLoad;
pub const Plugin = BundlerPlugin;

comptime {
    * = BundlerResolve.JSBundlerPlugin__onResolveAsync;
    * = BundlerLoad.JSBundlerPlugin__onLoadAsync;
}

pub enum BuildArtifactOutputKind {
    chunk,
    asset,
    @"entry-point",
    sourcemap,
    bytecode,
    module_info,
    @"metafile-json",
    @"metafile-markdown",

    fn isFileInStandaloneMode(): bool {
        return _ != .sourcemap && _ != .bytecode && _ != .module_info && _ != .@"metafile-json" && _ != .@"metafile-markdown";
    }
}

pub struct BuildArtifact {
    pub const js = jsc.Codegen.JSBuildArtifact;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;

    blob: jsc.WebCore.Blob,
    loader: options.Loader = .file,
    path: []const u8 = "",
    hash: u64 = std.math.maxInt(u64),
    hash_width: u8 = 8,
    output_kind: OutputKind,
    sourcemap: jsc.Weak(void) = .{},

    pub const OutputKind = BuildArtifactOutputKind;

    fn deinit(*_) {
        _.blob.deinit();
        _.sourcemap.deinit();

        unsafe { bun.default_allocator.free(_.path); }
    }

    fn getText(
        *_,
        globalThis: *jsc.JSGlobalObject,
        callframe: *jsc.CallFrame,
    ): bun.JSError!jsc.JSValue {
        return @call(bun.callmod_inline, Blob.getText, .{ &_.blob, globalThis, callframe });
    }

    fn getJSON(
        *_,
        globalThis: *jsc.JSGlobalObject,
        callframe: *jsc.CallFrame,
    ): bun.JSError!jsc.JSValue {
        return @call(bun.callmod_inline, Blob.getJSON, .{ &_.blob, globalThis, callframe });
    }
    fn getArrayBuffer(
        *_,
        globalThis: *jsc.JSGlobalObject,
        callframe: *jsc.CallFrame,
    ): bun.JSError!JSValue {
        return @call(bun.callmod_inline, Blob.getArrayBuffer, .{ &_.blob, globalThis, callframe });
    }
    fn getSlice(
        *_,
        globalThis: *jsc.JSGlobalObject,
        callframe: *jsc.CallFrame,
    ): bun.JSError!jsc.JSValue {
        return @call(bun.callmod_inline, Blob.getSlice, .{ &_.blob, globalThis, callframe });
    }
    fn getType(
        *_,
        globalThis: *jsc.JSGlobalObject,
    ): JSValue {
        return @call(bun.callmod_inline, Blob.getType, .{ &_.blob, globalThis });
    }

    fn getStream(
        *_,
        globalThis: *jsc.JSGlobalObject,
        callframe: *jsc.CallFrame,
    ): bun.JSError!JSValue {
        return @call(bun.callmod_inline, Blob.getStream, .{ 
            &_.blob,
            globalThis,
            callframe,
        });
    }

    fn getPath(
        *_,
        globalThis: *jsc.JSGlobalObject,
    ): JSValue {
        return ZigString.fromUTF8(_.path).toJS(globalThis);
    }

    fn getLoader(
        *_,
        globalThis: *jsc.JSGlobalObject,
    ): JSValue {
        return ZigString.fromUTF8(@tagName(_.loader)).toJS(globalThis);
    }

    fn getHash(
        *_,
        globalThis: *jsc.JSGlobalObject,
    ): JSValue {
        let buf: [512]u8 = undefined;
        const out = std.fmt.bufPrint(&buf, "{f}", .{ bun.fmt.truncatedHash32WithWidth(_.hash, _.hash_width) }) catch @panic("Unexpected");
        return ZigString.init(out).toJS(globalThis);
    }

    fn getSize(*_, globalObject: *jsc.JSGlobalObject): JSValue {
        return @call(bun.callmod_inline, Blob.getSize, .{ &_.blob, globalObject });
    }

    fn getMimeType(*_, globalObject: *jsc.JSGlobalObject): JSValue {
        return @call(bun.callmod_inline, Blob.getType, .{ &_.blob, globalObject });
    }

    fn getOutputKind(*_, globalObject: *jsc.JSGlobalObject): JSValue {
        return ZigString.init(@tagName(_.output_kind)).toJS(globalObject);
    }

    fn getSourceMap(*_, _: *jsc.JSGlobalObject): JSValue {
        if (value := _.sourcemap.get()) {
            return value;
        }

        return jsc.JSValue.jsNull();
    }

    @callconv("c")
    fn finalize(*_) {
        _.deinit();

        unsafe { bun.default_allocator.destroy(_); }
    }

    fn writeFormat(*_, comptime Formatter: type, formatter: *Formatter, writer: auto, comptime enable_ansi_colors: bool)! {
        const Writer = @TypeOf(writer);

        writer.writeAll(comptime Output.prettyFmt("<r>BuildArtifact ", enable_ansi_colors))?;

        writer.print(comptime Output.prettyFmt("(<blue>{s}<r>) {{\n", enable_ansi_colors), .{ @tagName(_.output_kind) })?;

        {
            formatter.indent += 1;
            const indent_guard = IndentGuard{ indent: unsafe { &formatter.indent } };
            formatter.writeIndent(Writer, writer)?;
            writer.print(
                comptime Output.prettyFmt(
                    "<r>path<r>: <green>\"{s}\"<r>",
                    enable_ansi_colors,
                ),
                .{ _.path },
            )?;
            formatter.printComma(Writer, writer, enable_ansi_colors) catch unreachable;
            writer.writeAll("\n")?;

            formatter.writeIndent(Writer, writer)?;
            writer.print(
                comptime Output.prettyFmt(
                    "<r>loader<r>: <green>\"{s}\"<r>",
                    enable_ansi_colors,
                ),
                .{ @tagName(_.loader) },
            )?;

            formatter.printComma(Writer, writer, enable_ansi_colors) catch unreachable;
            writer.writeAll("\n")?;

            formatter.writeIndent(Writer, writer)?;

            writer.print(
                comptime Output.prettyFmt(
                    "<r>kind<r>: <green>\"{s}\"<r>",
                    enable_ansi_colors,
                ),
                .{ @tagName(_.output_kind) },
            )?;

            if (_.hash != 0) {
                formatter.printComma(Writer, writer, enable_ansi_colors) catch unreachable;
                writer.writeAll("\n")?;

                formatter.writeIndent(Writer, writer)?;
                writer.print(
                    comptime Output.prettyFmt(
                        "<r>hash<r>: <green>\"{f}\"<r>",
                        enable_ansi_colors,
                    ),
                    .{ bun.fmt.truncatedHash32WithWidth(_.hash, _.hash_width) },
                )?;
            }

            formatter.printComma(Writer, writer, enable_ansi_colors) catch unreachable;
            writer.writeAll("\n")?;

            formatter.writeIndent(Writer, writer)?;
            formatter.resetLine();
            _.blob.writeFormat(Formatter, formatter, writer, enable_ansi_colors)?;

            if (_.output_kind != .sourcemap) {
                formatter.printComma(Writer, writer, enable_ansi_colors) catch unreachable;
                writer.writeAll("\n")?;
                formatter.writeIndent(Writer, writer)?;
                writer.writeAll(
                    comptime Output.prettyFmt(
                        "<r>sourcemap<r>: ",
                        enable_ansi_colors,
                    ),
                )?;

                if (sourcemap_value := _.sourcemap.get()) {
                    if (sourcemap := sourcemap_value.@"as"(BuildArtifact)) {
                        sourcemap.writeFormat(Formatter, formatter, writer, enable_ansi_colors)?;
                    } else {
                        writer.writeAll(
                            comptime Output.prettyFmt(
                                "<yellow>null<r>",
                                enable_ansi_colors,
                            ),
                        )?;
                    }
                } else {
                    writer.writeAll(
                        comptime Output.prettyFmt(
                            "<yellow>null<r>",
                            enable_ansi_colors,
                        ),
                    )?;
                }
            }
        }
        writer.writeAll("\n")?;
        formatter.writeIndent(Writer, writer)?;
        writer.writeAll("}")?;
        formatter.resetLine();
    }
}


import CompileTarget from "../../options_types/CompileTarget.zig";
import Fs from "../../resolver/fs.zig";
import _resolver from "../../resolver/resolver.zig";
import resolve_path from "../../paths/resolve_path.zig";

import options from "../../bundler/options.zig";
const Loader = options.Loader;

import bun from "bun";
const JSError = bun.JSError;
const Output = bun.Output;
const String = bun.String;
const Transpiler = bun.transpiler;
const WebCore = bun.webcore;
const logger = bun.logger;
const strings = bun.strings;
const BundleV2 = bun.bundle_v2.BundleV2;
const Index = bun.ast.Index;
const api = bun.schema.api;

fn aotSkipLine(text: []const u8): []const u8 {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const b = text[i];
        if (b == '\n' || b == '\r') return text[i + 1..];
        if (b == 0xE2 && i + 2 < text.len && text[i + 1] == 0x80 && (text[i + 2] == 0xA8 || text[i + 2] == 0xA9)) {
            return text[i + 3..];
        }
    }
    return "";
}

fn aotTextHasCode(text: []const u8): bool {
    let rest = if (std.mem.startsWith(u8, text, "#!")) aotSkipLine(text) else text;
    while (true) {
        let trim_idx: usize = 0;
        while (trim_idx < rest.len && (rest[trim_idx] == ' ' || rest[trim_idx] == '\t' || rest[trim_idx] == '\n' || rest[trim_idx] == '\r' || rest[trim_idx] == 0x0C)) : (trim_idx += 1) {}
        rest = rest[trim_idx..];
        if (std.mem.startsWith(u8, rest, "\xEF\xBB\xBF")) {
            rest = rest[3..];
        } else if (std.mem.startsWith(u8, rest, "//")) {
            rest = aotSkipLine(rest);
        } else if (std.mem.startsWith(u8, rest, "/*")) {
            const after = rest[2..];
            if (end := std.mem.indexOf(u8, after, "*/")) {
                rest = after[end + 2..];
            } else return true;
        } else return rest.len > 0;
    }
}

const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = bun.jsc.JSValue;
const ZigString = jsc.ZigString;
const Blob = jsc.WebCore.Blob;
