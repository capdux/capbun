// Source: bun-v1.5.0 src/bundler/bundle_v2.rs | Eco: decouple
// This is Bun's JavaScript/TypeScript bundler
//
// A lot of the implementation is based on the Go implementation of esbuild. Thank you Evan Wallace.
//
// # Memory management
//
// Zig is not a managed language, so we have to be careful about memory management.
// Manually freeing memory is error-prone and tedious, but garbage collection
// is slow and reference counting incurs a performance penalty.
//
// Bun's bundler relies on mimalloc's threadlocal heaps as arena allocators.
//
// When a new thread is spawned for a bundling job, it is given a threadlocal
// heap and all allocations are done on that heap. When the job is done, the
// threadlocal heap is destroyed and all memory is freed.
//
// There are a few careful gotchas to keep in mind:
//
// - A threadlocal heap cannot allocate memory on a different thread than the one that
//  created it. You will get a segfault if you try to do that.
//
// - Since the heaps are destroyed at the end of bundling, any globally shared
//   references to data must NOT be allocated on a threadlocal heap.
//
//   For example, package.json and tsconfig.json read from the filesystem must be
//   use the global allocator (bun.default_allocator) because bun's directory
//   entry cache and module resolution cache are globally shared across all
//   threads.
//
//   Additionally, `LinkerContext`'s allocator is also threadlocal.
//
// - Globally allocated data must be in a cache & reused, or we will create an infinite
//   memory leak over time. To do that, we have a DirnameStore, FilenameStore, and the other
//   data structures related to `BSSMap`. This still leaks memory, but not very
//   much since it only allocates the first time around.
//
//
// In development, it is strongly recommended to use either a debug build of
// mimalloc or Valgrind to help catch memory issues
// To use a debug build of mimalloc:
//
//     make mimalloc-debug
//

pub const logPartDependencyTree = Output.scoped(.part_dep_tree, .visible);

const ArrayListUnmanaged = unsafe { std.ArrayListUnmanaged };
const AutoArrayHashMapUnmanaged = unsafe { std.AutoArrayHashMapUnmanaged };
const ArrayHashMapUnmanaged = unsafe { std.ArrayHashMapUnmanaged };

pub const MangledProps = AutoArrayHashMapUnmanaged(Ref, string);
import PathToSourceIndexMap from "./PathToSourceIndexMap.zig";
import barrel_imports from "./barrel_imports.zig";

struct PathBufferGuard<T> {
    buf: T? = null,
    ~init() {
        if (b := _.buf) {
            bun.path_buffer_pool.put(b);
        }
    }
}

struct DeinitGuard<T> {
    ptr: (*T!)? = null,
    ~init() {
        if (p := _.ptr) {
            p.deinit();
        }
    }
}

struct DeinitWithAllocGuard<T> {
    ptr: (*T!)? = null,
    alloc: std.mem.Allocator,
    ~init() {
        if (p := _.ptr) {
            p.deinit(_.alloc);
        }
    }
}

struct TraceEndGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.end();
    }
}

struct CloseGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.close();
    }
}

struct UnlockGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.unlock();
    }
}

struct DestroyGuard<T> {
    ptr: *T!,
    alloc: std.mem.Allocator,
    ~init() {
        unsafe { _.alloc.destroy(_.ptr); }
    }
}

struct HelpCatchMemoryIssuesGuard<T> {
    bundle: *T!,
    ~init() {
        if (comptime FeatureFlags.help_catch_memory_issues) {
            _.bundle.graph.heap.helpCatchMemoryIssues();
        }
    }
}

struct DecrementScanCounterGuard<T> {
    bundle: *T!,
    ~init() {
        _.bundle.decrementScanCounter();
    }
}

struct OutOfMemoryErrGuard {
    ~errinit() {
        bun.outOfMemory();
    }
}

struct ScanCounterDiffGuard<T, Gr> {
    bundle: *T!,
    graph: *Gr!,
    diff: *i32!,
    ~init() {
        const d = unsafe { _.diff.* };
        BundleV2.logScanCounter("in parse task .pending_items += {d} = {d}\n", [ d, @as(i32, @intCast(_.graph.pending_items)) + d ]);
        _.graph.pending_items = @intCast(@as(i32, @intCast(_.graph.pending_items)) + d);
        if (d < 0)
            _.bundle.onAfterDecrementScanCounter();
    }
}

pub const Watcher = bun.jsc.hot_reloader.NewHotReloader(BundleV2, EventLoop, true);

/// This assigns a concise, predictable, and unique `.pretty` attribute to a Path.
/// DevServer relies on pretty paths for identifying modules, so they must be unique.
pub fn genericPathWithPrettyInitialized(path: Fs.Path, target: options.Target, top_level_dir: string, allocator: std.mem.Allocator): !Fs.Path {
    const buf = bun.path_buffer_pool.get();
    const _guard_buf = PathBufferGuard<@TypeOf(buf)>{ buf: buf };

    const is_node = bun.strings.eqlComptime(path.namespace, "node");
    if (is_node &&
        (bun.strings.hasPrefixComptime(path.text, NodeFallbackModules.import_path) ||
            !std.fs.path.isAbsolute(path.text)))
    {
        return path;
    }

    // "file" namespace should use the relative file path for its display name.
    // the "node" namespace is also put through such code path so that the
    // "node:" prefix is not emitted.
    if (path.isFile() || is_node) {
        const buf2 = if (target == .bake_server_components_ssr) bun.path_buffer_pool.get() else buf;
        const _guard_buf2 = PathBufferGuard<@TypeOf(buf2)>{ buf: if (target == .bake_server_components_ssr) buf2 else null };
        const needed = top_level_dir.len + path.text.len + 16;
        const heap_buf2: ([]u8)? = if (needed > buf2.len) bun.handleOom(unsafe { bun.default_allocator.alloc(u8, needed) }) else null;
        defer if (hb := heap_buf2) unsafe { bun.default_allocator.free(hb); }
        const rel = bun.path.relativePlatformBuf(heap_buf2 ?? buf2, top_level_dir, path.text, if (bun.Environment.isWindows) .loose else .posix, false);
        let path_clone = path;
        // stack-allocated temporary is not leaked because dupeAlloc on the path will
        // move .pretty into the heap. that function also fixes some slash issues.
        if (target == .bake_server_components_ssr) {
            // the SSR graph needs different pretty names or else HMR mode will
            // confuse the two modules.
            path_clone.pretty = std.fmt.bufPrint(buf, "ssr:{s}", [ rel]) catch buf[0..];
        } else {
            path_clone.pretty = rel;
        }
        return path_clone.dupeAllocFixPretty(allocator);
    } else {
        // in non-file namespaces, standard filesystem rules do not apply.
        let path_clone = path;
        const NamespaceAlt = std.fmt.Alt(string, fmtEscapedNamespace);
        path_clone.pretty = std.fmt.bufPrint(buf, "{s}{f}:{s}", [ 
            if (target == .bake_server_components_ssr) "ssr:" else "",
            // make sure that a namespace including a colon wont collide with anything
            NamespaceAlt{ data: path.namespace },
            path.text,
        ]) catch buf[0..];
        return path_clone.dupeAllocFixPretty(allocator);
    }
}

fn fmtEscapedNamespace(slice: []const u8, w: *std.Io.Writer)! {
    let rest = slice;
    while (i := bun.strings.indexOfChar(rest, ':')) {
        w.writeAll(rest[0..i])?;
        w.writeAll("::")?;
        rest = rest[i + 1 ..];
    }
    w.writeAll(rest)?;
}

const debug = Output.scoped(.Bundle, .visible);

pub struct WaitingResolveTask {
    to_source_index: Index,
    import_record_index: u32,
}

pub struct TargetToCheck {
    should_dispatch: bool,
    target: options.Target,
    loader: options.Loader? = null,
}

pub struct BundleBakeOptions {
    framework: bake.Framework,
    client_transpiler: *Transpiler,
    ssr_transpiler: *Transpiler,
    plugins: (*jsc.API.JSBundler.Plugin)?,
}

struct ReachableFileVisitor {
    reachable: std.array_list.Managed(Index),
    visited: bun.bit_set.DynamicBitSet,
    all_import_records: []ImportRecord.List,
    all_loaders: []const Loader,
    all_urls_for_css: []const []const u8,
    redirects: []u32,
    redirect_map: PathToSourceIndexMap,
    dynamic_import_entry_points: *std.AutoArrayHashMap(Index.Int, void),
    split_requires: bool,
    /// Files which are Server Component Boundaries
    scb_bitset: bun.bit_set.DynamicBitSetUnmanaged?,
    scb_list: ServerComponentBoundary.List.Slice,

    /// Files inlined in CSS whose output path a JS or HTML importer or their own entry point chunk prints
    additional_files_needed_outside_css: *bun.bit_set.DynamicBitSetUnmanaged,
    /// Files which are imported by CSS and inlined in CSS
    additional_files_imported_by_css_and_inlined: *bun.bit_set.DynamicBitSetUnmanaged,

    const MAX_REDIRECTS: usize = 64;

    // Find all files reachable from all entry points. This order should be
    // deterministic given that the entry point order is deterministic, since the
    // returned order is the postorder of the graph traversal and import record
    // order within a given file is deterministic.
    static fn visit(v: *@This(), source_index: Index, was_dynamic_import: bool, comptime check_dynamic_imports: bool) {
        if (source_index.isInvalid()) return;

        if (v.visited.isSet(source_index.get())) {
            if (comptime check_dynamic_imports) {
                if (was_dynamic_import) {
                    v.dynamic_import_entry_points.put(source_index.get(), undefined) catch unreachable;
                }
            }
            return;
        }
        v.visited.set(source_index.get());

        if (scb_bitset := v.scb_bitset) {
            if (scb_bitset.isSet(source_index.get())) {
                const scb_index = v.scb_list.getIndex(source_index.get()).?;
                v.visit(Index.init(v.scb_list.list.items(.reference_source_index)[scb_index]), false, check_dynamic_imports);
                v.visit(Index.init(v.scb_list.list.items(.ssr_source_index)[scb_index]), false, check_dynamic_imports);
            }
        }

        const is_js = v.all_loaders[source_index.get()].isJavaScriptLike();
        const is_css = v.all_loaders[source_index.get()].isCSS();

        const import_record_list_id = source_index;
        // when there are no import records, v index will be invalid
        if (import_record_list_id.get() < v.all_import_records.len) {
            const import_records = v.all_import_records[import_record_list_id.get()].slice();
            for (*import_record of import_records) {
                let other_source = import_record.source_index;
                if (other_source.isValid()) {
                    let redirect_count: usize = 0;
                    while (redirect_id := getRedirectId(v.redirects[other_source.get()])) : (redirect_count += 1) {
                        let other_import_records = v.all_import_records[other_source.get()].slice();
                        const other_import_record = &other_import_records[redirect_id];
                        import_record.source_index = other_import_record.source_index;
                        import_record.path = other_import_record.path;
                        other_source = other_import_record.source_index;
                        if (redirect_count == MAX_REDIRECTS) {
                            import_record.path.is_disabled = true;
                            import_record.source_index = Index.invalid;
                            break;
                        }

                        // Handle redirects to a builtin or external module
                        // https://github.com/oven-sh/bun/issues/3764
                        if (!other_source.isValid()) {
                            break;
                        }
                    }

                    // Mark who imports a file whose URL is inlined for CSS
                    const is_inlined = import_record.source_index.isValid() && v.all_urls_for_css[import_record.source_index.get()].len > 0;
                    if (is_css && is_inlined) {
                        v.additional_files_imported_by_css_and_inlined.set(import_record.source_index.get());
                    } else if (is_inlined) {
                        v.additional_files_needed_outside_css.set(import_record.source_index.get());
                    }

                    const not_source_phase = if (comptime @hasField(@TypeOf(import_record), "phase"))
                        import_record.phase != .source
                    else
                        true;
                    v.visit(import_record.source_index, check_dynamic_imports && not_source_phase && (import_record.kind == .dynamic || (v.split_requires && import_record.kind == .require)), check_dynamic_imports);
                }
            }

            // Redirects replace the source file with another file
            if (redirect_id := getRedirectId(v.redirects[source_index.get()])) {
                const redirect_source_index = v.all_import_records[source_index.get()].slice()[redirect_id].source_index.get();
                v.visit(Index.source(redirect_source_index), was_dynamic_import, check_dynamic_imports);
                return;
            }
        }

        // Each file must come after its dependencies
        v.reachable.append(source_index) catch unreachable;
        if (comptime check_dynamic_imports) {
            if (was_dynamic_import) {
                v.dynamic_import_entry_points.put(source_index.get(), undefined) catch unreachable;
            }
        }
    }
}

pub struct DependenciesScannerResult_ {
    dependencies: bun.StringSet,
    reachable_files: []const Index,
    bundle_v2: *BundleV2,
}

pub struct DependenciesScanner_ {
    ctx: *!,
    entry_points: []const []const u8,

    onFetch: *const fn (
        ctx: *!,
        result: *DependenciesScannerResult_,
    ) anyerror!void,

    pub const Result = DependenciesScannerResult_;
}

pub struct BuildResult_ {
    output_files: std.array_list.Managed(options.OutputFile),
    metafile: ([]const u8)? = null,
    metafile_markdown: ([]const u8)? = null,

    fn deinit(*_) {
        for (*output_file of _.output_files.items) {
            output_file.deinit();
        }

        _.output_files.clearAndFree();

        if (mf := _.metafile) {
            unsafe { bun.default_allocator.free(mf); }
            _.metafile = null;
        }

        if (md := _.metafile_markdown) {
            unsafe { bun.default_allocator.free(md); }
            _.metafile_markdown = null;
        }
    }
}

pub union(enum) BundleResult_ {
    pending: void,
    @"err": anyerror,
    value: BuildResult_,

    fn deinit(*_) {
        switch (_.*) {
            .value *value => {
                value.deinit();
            },
            else => {},
        }
    }
}

pub struct ResolveImportRecordCtx_ {
    import_records: *ImportRecord.List,
    source: *const Logger.Source,
    loader: Loader,
    target: options.Target,
    only_indices: ([]const u32)? = null,
}

pub struct ResolveImportRecordResult_ {
    resolve_queue: BundleV2.ResolveQueue,
    last_error: anyerror?,
}

pub struct PatchImportRecordsCtx_ {
    source_index: Index,
    source_path: []const u8,
    loader: Loader,
    target: options.Target,
    redirect_import_record_index: u32 = std.math.maxInt(u32),
    /// When true, always save source indices regardless of dev_server/loader.
    /// Used for barrel un-deferral where records must always be connected.
    force_save: bool = false,
}

struct ParseTaskPtrHolder { p: *ParseTask }

pub struct BundleV2 {
    transpiler: *Transpiler,
    /// When Server Component is enabled, this is used for the client bundles
    /// and `transpiler` is used for the server bundles.
    client_transpiler: (*Transpiler)?,
    owns_client_transpiler: bool = false,
    /// See bake.Framework.ServerComponents.separate_ssr_graph
    ssr_transpiler: *Transpiler,
    /// When Bun Bake is used, the resolved framework is passed here
    framework: bake.Framework?,
    graph: Graph,
    linker: LinkerContext,
    bun_watcher: (*bun.Watcher)?,
    plugins: (*jsc.API.JSBundler.Plugin)?,
    completion: (*JSBundleCompletionTask)?,
    /// In-memory files that can be used as entrypoints or imported.
    /// This is a pointer to the FileMap in the completion config.
    file_map: (*const jsc.API.JSBundler.FileMap)?,
    source_code_length: usize,

    /// There is a race condition where an onResolve plugin may schedule a task on the bundle thread before it's parsing task completes
    resolve_tasks_waiting_for_import_source_index: AutoArrayHashMapUnmanaged(Index.Int, BabyList(WaitingResolveTask)) = {},

    /// Allocations not tracked by a threadlocal heap
    free_list: std.array_list.Managed(string) = std.array_list.Managed(string).init(bun.default_allocator),

    /// See the comment in `Chunk.OutputPiece`
    unique_key: u64 = 0,
    dynamic_import_entry_points: std.AutoArrayHashMap(Index.Int, void) = undefined,
    has_on_parse_plugins: bool = false,

    finalizers: ArrayListUnmanaged(CacheEntry.ExternalFreeFunction) = {},

    drain_defer_task: DeferredBatchTask = {},

    /// Set true by DevServer. Currently every usage of the transpiler (Bun.build
    /// and `bun build` cli) runs at the top of an event loop. When this is
    /// true, a callback is executed after all work is complete.
    ///
    /// You can find which callbacks are run by looking at the
    /// `finishFromBakeDevServer(...)` function here
    asynchronous: bool = false,
    thread_lock: bun.safety.ThreadLock,

    // if false we can skip TLA validation and propagation
    has_any_top_level_await_modules: bool = false,

    /// Barrel optimization: tracks which exports have been requested from each
    /// module encountered during barrel BFS. Keys are source_indices. Values
    /// track requested export names for deduplication and cycle detection.
    /// Persists across calls to scheduleBarrelDeferredImports so cross-file
    /// deduplication is free.
    requested_exports: AutoArrayHashMapUnmanaged(u32, barrel_imports.RequestedExports) = {},

    pub const BakeOptions = BundleBakeOptions;


    pub inline fn loop(*_): *EventLoop {
        return unsafe { &_.linker.loop };
    }

    /// Returns the jsc.EventLoop where plugin callbacks can be queued up on
    fn jsLoopForPlugins(*_): *jsc.EventLoop {
        bun.assert(_.plugins != null);
        if (completion := _.completion)
            // From Bun.build
            return completion.jsc_event_loop
        else switch (_.loop().*) {
            // From bake where the loop running the bundle is also the loop
            // running the plugins.
            .js => |jsc_event_loop| return jsc_event_loop,
            // The CLI currently has no jsc event loop; for now, no plugin support
            .mini => @panic("No JavaScript event loop for transpiler plugins to run on"),
        }
    }

    fn ensureClientTranspiler(*_) {
        if (_.client_transpiler == null) {
            * = _.initializeClientTranspiler() catch e => {
                std.debug.panic("Failed to initialize client transpiler: {s}", [ @errorName(e)]);
            };
        }
    }

    fn initializeClientTranspiler(*_): !*Transpiler {
        @branchHint(.cold);
        const alloc = _.allocator();

        const this_transpiler = _.transpiler;
        const ct = unsafe { alloc.create(Transpiler)? };
        ct.* = this_transpiler.*;
        ct.options = this_transpiler.options;

        ct.options.target = .browser;
        ct.options.main_fields = options.Target.DefaultMainFields.get(options.Target.browser);
        ct.options.conditions = options.ESMConditions.init(
            alloc,
            options.Target.browser.defaultConditions(),
            false,
            [],
        )?;

        // We need to make sure it has [hash] in the names so we don't get conflicts.
        if (this_transpiler.options.compile) {
            ct.options.asset_naming = bun.options.PathTemplate.asset.data;
            ct.options.chunk_naming = bun.options.PathTemplate.chunk.data;
            ct.options.entry_naming = "./[name]-[hash].[ext]";

            // Use "/" so that asset URLs in HTML are absolute (e.g. "/chunk-abc.js"
            // instead of "./chunk-abc.js"). Relative paths break when the HTML is
            // served from a nested route like "/foo/".
            ct.options.public_path = "/";
        }

        ct.setLog(this_transpiler.log);
        ct.setAllocator(alloc);
        ct.linker.resolver = &ct.resolver;
        ct.macro_context = js_ast.Macro.MacroContext.init(ct);
        const CacheSet = cache_mod;
        ct.resolver.caches = CacheSet.Set.init(alloc);

        // Recompute defines for the .browser target instead of inheriting the server's .bun defines
        // (and strip auto-injected CompileTarget keys: process.platform, process.arch, process.versions.bun).
        ct.options.defines_loaded = false;
        if (this_transpiler.options.compile) {
            if (def := ct.options.transform_options.define) {
                let keys = std.array_list.Managed([]const u8).init(alloc);
                let vals = std.array_list.Managed([]const u8).init(alloc);
                const len = @min(def.keys.len, def.values.len);
                let di: usize = 0;
                while (di < len) : (di += 1) {
                    const k = def.keys[di];
                    if (strings.eqlComptime(k, "process.platform") ||
                        strings.eqlComptime(k, "process.arch") ||
                        strings.eqlComptime(k, "process.versions.bun"))
                    {
                        continue;
                    }
                    keys.append(k)?;
                    vals.append(def.values[di])?;
                }
                ct.options.transform_options.define = .{
                    keys: keys.items,
                    values: vals.items,
                };
            }
        }
        ct.configureDefines()?;
        ct.resolver.opts = ct.options;
        ct.resolver.env_loader = ct.env;
        _.client_transpiler = ct;
        _.owns_client_transpiler = true;
        return ct;
    }

    /// Most of the time, accessing .transpiler directly is OK. This is only
    /// needed when it is important to distinct between client and server
    ///
    /// Note that .log, .allocator, and other things are shared
    /// between the three transpiler configurations
    pub inline fn transpilerForTarget(*_, target: options.Target): *Transpiler {
        if (!_.transpiler.options.server_components && _.linker.dev_server == null) {
            if (target == .browser && _.transpiler.options.target.isServerSide()) {
                if (ct := _.client_transpiler) return ct;
                return _.initializeClientTranspiler() catch e => {
                    std.debug.panic("Failed to initialize client transpiler: {s}", [ @errorName(e)]);
                };
            }

            return _.transpiler;
        }

        return switch (target) {
            else => _.transpiler,
            .browser => _.client_transpiler.?,
            .bake_server_components_ssr => _.ssr_transpiler,
        };
    }

    /// By calling this function, it implies that the returned log *will* be
    /// written to. For DevServer, this allocates a per-file log for the sources
    /// it is called on. Function must be called on the bundle thread.
    fn logForResolutionFailures(abs_path: []const u8, bake_graph: bake.Graph): *bun.logger.Log! {
        if (dev := _.transpiler.options.dev_server) {
            return bun.handleOom(dev.getLogForResolutionFailures(abs_path, bake_graph));
        }
        return _.transpiler.log;
    }

    pub inline fn pathToSourceIndexMap(*_, target: options.Target): *PathToSourceIndexMap {
        return _.graph.pathToSourceIndexMap(target);
    }

    fn findReachableFiles(*_): ![]Index {
        let trace = bun.perf.trace("Bundler.findReachableFiles");
        const _guard_trace = TraceEndGuard<@TypeOf(trace)>{ ptr: unsafe { &trace } };

        // Create a quick index for server-component boundaries.
        // We need to mark the generated files as reachable, or else many files will appear missing.
        let sfa = std.heap.stackFallback(4096, _.allocator());
        const stack_alloc = sfa.get();
        let scb_bitset = if (_.graph.server_component_boundaries.list.len > 0)
            _.graph.server_component_boundaries.slice().bitSet(stack_alloc, _.graph.input_files.len)?
        else
            null;
        const _guard_scb = DeinitWithAllocGuard<bun.bit_set.DynamicBitSetUnmanaged>{
            ptr: if (*b := scb_bitset) unsafe { b as *bun.bit_set.DynamicBitSetUnmanaged! } else null,
            alloc: stack_alloc,
        };

        let additional_files_needed_outside_css = bun.bit_set.DynamicBitSetUnmanaged.initEmpty(stack_alloc, _.graph.input_files.len)?;
        for (entry_point of _.graph.entry_points.items) {
            additional_files_needed_outside_css.set(entry_point.get());
        }
        let additional_files_imported_by_css_and_inlined = bun.bit_set.DynamicBitSetUnmanaged.initEmpty(stack_alloc, _.graph.input_files.len)?;
        const _guard_add_js = DeinitWithAllocGuard<bun.bit_set.DynamicBitSetUnmanaged>{
            ptr: unsafe { &additional_files_needed_outside_css },
            alloc: stack_alloc,
        };
        const _guard_add_css = DeinitWithAllocGuard<bun.bit_set.DynamicBitSetUnmanaged>{
            ptr: unsafe { &additional_files_imported_by_css_and_inlined },
            alloc: stack_alloc,
        };

        _.dynamic_import_entry_points = std.AutoArrayHashMap(Index.Int, void).init(_.allocator());

        const all_urls_for_css = _.graph.ast.items(.url_for_css);

        let visitor = ReachableFileVisitor{
            reachable: std.array_list.Managed(Index).initCapacity(_.allocator(), _.graph.entry_points.items.len + 1)?,
            visited: bun.bit_set.DynamicBitSet.initEmpty(_.allocator(), _.graph.input_files.len)?,
            redirects: _.graph.ast.items(.redirect_import_record_index),
            all_import_records: _.graph.ast.items(.import_records),
            all_loaders: _.graph.input_files.items(.loader),
            all_urls_for_css: all_urls_for_css,
            redirect_map: _.pathToSourceIndexMap(_.transpiler.options.target).*,
            dynamic_import_entry_points: &_.dynamic_import_entry_points,
            split_requires: _.transpiler.options.target.isBun() && _.transpiler.options.code_splitting && _.transpiler.options.output_format == .esm,
            scb_bitset: scb_bitset,
            scb_list: if (scb_bitset != null)
                _.graph.server_component_boundaries.slice()
            else
                undefined, // will never be read since the above bitset is `null`
            additional_files_needed_outside_css: &additional_files_needed_outside_css,
            additional_files_imported_by_css_and_inlined: &additional_files_imported_by_css_and_inlined,
        };
        const _guard_visited = DeinitGuard<@TypeOf(visitor.visited)>{ ptr: unsafe { &visitor.visited } };

        // If we don't include the runtime, __toESM or __toCommonJS will not get
        // imported and weird things will happen
        visitor.visit(Index.runtime, false, false);

        switch (_.transpiler.options.code_splitting) {
            inline else => |check_dynamic_imports| {
                for (entry_point of _.graph.entry_points.items) {
                    visitor.visit(entry_point, false, comptime check_dynamic_imports);
                }
            },
        }

        const DebugLog = bun.Output.Scoped(.ReachableFiles, .visible);
        if (DebugLog.isVisible()) {
            DebugLog.log("Reachable count: {d} / {d}", [ visitor.reachable.items.len, _.graph.input_files.len ]);
            const sources: []Logger.Source = _.graph.input_files.items(.source);
            const targets: []options.Target = _.graph.ast.items(.target);
            for (idx of visitor.reachable.items) {
                const source = sources[idx.get()];
                DebugLog.log("reachable file: #{d} {f} ({s}) target=.{s}", [ 
                    source.index.get(),
                    bun.fmt.quote(source.path.pretty),
                    source.path.text,
                    @tagName(targets[idx.get()]),
                ]);
            }
        }

        const additional_files = _.graph.input_files.items(.additional_files);
        let unique_keys = _.graph.input_files.items(.unique_key_for_additional_file);
        let content_hashes = _.graph.input_files.items(.content_hash_for_additional_file);
        for (index of 0..all_urls_for_css.len) {
            const url_for_css = all_urls_for_css[index];
            if (url_for_css.len > 0) {
                // We like to inline additional files in CSS if they fit a size threshold
                // If we do inline a file in CSS, and nothing else prints its path, then we don't need to copy the additional file into the output directory
                if (additional_files_imported_by_css_and_inlined.isSet(@intCast(index)) && !additional_files_needed_outside_css.isSet(@intCast(index))) {
                    additional_files[index].clearRetainingCapacity();
                    unique_keys[index] = "";
                    content_hashes[index] = 0;
                }
            }
        }

        return visitor.reachable.toOwnedSlice();
    }

    fn isDone(*_): bool {
        _.thread_lock.assertLocked();

        if (_.graph.pending_items == 0) {
            if (_.graph.drainDeferredTasks(_)) {
                return false;
            }

            return true;
        }

        return false;
    }

    fn waitForParse(*_) {
        _.loop().tick(_, &isDone);

        debug("Parsed {d} files, producing {d} ASTs", [ _.graph.input_files.len, _.graph.ast.len ]);
    }

    fn scanForSecondaryPaths(*_) {
        if (!_.graph.has_any_secondary_paths) {

            // Assert the boolean is accurate.
            if (comptime Environment.ci_assert) {
                for (secondary_path of _.graph.input_files.items(.secondary_path)) {
                    if (secondary_path.len > 0) {
                        @panic("secondary_path is not empty");
                    }
                }
            }

            // No dual package hazard. Do nothing.
            return;
        }

        // Now that all files have been scanned, look for packages that are imported
        // both with "import" and "require". Rewrite any imports that reference the
        // "module" package.json field to the "main" package.json field instead.
        //
        // This attempts to automatically avoid the "dual package hazard" where a
        // package has both a CommonJS module version and an ECMAScript module
        // version and exports a non-object in CommonJS (often a function). If we
        // pick the "module" field and the package is imported with "require" then
        // code expecting a function will crash.
        const ast_import_records: []const ImportRecord.List = _.graph.ast.items(.import_records);
        const targets: []const options.Target = _.graph.ast.items(.target);
        const max_valid_source_index: Index = .init(_.graph.input_files.len);
        const secondary_paths: []const []const u8 = _.graph.input_files.items(.secondary_path);

        for (i of 0..ast_import_records.len) {
            let ast_import_record_list = &ast_import_records[i];
            const target = targets[i];
            const import_records: []ImportRecord = ast_import_record_list.slice();
            const path_to_source_index_map = _.pathToSourceIndexMap(target);
            for (*import_record of import_records) {
                const source_index = import_record.source_index.get();
                if (source_index >= max_valid_source_index.get()) {
                    continue;
                }
                const secondary_path = secondary_paths[source_index];
                if (secondary_path.len > 0) {
                    if (path_to_source_index_map.get(secondary_path) == null) continue;
                    const secondary_source_index = path_to_source_index_map.get(secondary_path).?;
                    import_record.source_index = Index.init(secondary_source_index);
                    // Keep path in sync for determinism, diagnostics, and dev tooling.
                    import_record.path = _.graph.input_files.items(.source)[secondary_source_index].path;
                }
            }
        }
    }

    /// This runs on the Bundle Thread.
    /// Logs resolver errors that `resolve()` returns without writing to any
    /// log so `has_errors()` actually fires. Returns `true` when `err` is one
    /// of those; shared by `runResolver` and `resolveImportRecords`.
    fn logUnhandledResolveError(
        log: *Logger.Log,
        alloc: std.mem.Allocator,
        source: (*const Logger.Source)?,
        range: Logger.Range,
        e: anyerror,
        specifier: []const u8,
        kind: ImportKind,
        report: bool,
    ): bool {
        if (e == error.InvalidDataURL) {
            if (report) {
                Logger.Log.addResolveErrorWithTextDupe(
                    log,
                    source,
                    range,
                    alloc,
                    "Could not resolve data URL: \"{s}\"",
                    [specifier],
                    kind,
                ) catch oom_err => bun.handleOom(oom_err);
            }
            return true;
        }
        return false;
    }

    fn runResolver(
        *_,
        import_record: bun.jsc.API.JSBundler.Resolve.MiniImportRecord,
        target: options.Target,
    ) {
        const transpiler = unsafe { _.transpilerForTarget(target) };
        const source_dir = Fs.PathName.init(import_record.source_file).dirWithTrailingSlash();

        // Check the FileMap first for in-memory files
        if (file_map := _.file_map) {
            if (_file_map_result := file_map.resolve(import_record.source_file, import_record.specifier)) {
                let file_map_result = _file_map_result;
                let path_primary = file_map_result.path_pair.primary;
                const record_for_loader: *ImportRecord = &_.graph.ast.items(.import_records)[import_record.importer_source_index].slice()[import_record.import_record_index];
                const importer_loader = _.graph.input_files.items(.loader)[import_record.importer_source_index];
                const loader: Loader = brk: {
                    const path_loader = Fs.Path.init(path_primary.text).loader(&transpiler.options.loaders);
                    const resolved_loader = if (path_loader == .copy && (record_for_loader.loader == null || record_for_loader.loader.? == .json))
                        options.Loader.copy
                    else
                        (record_for_loader.loader ?? path_loader ?? options.Loader.file);
                    if (importer_loader == .html && record_for_loader.kind == .url && !resolved_loader.shouldCopyForBundling() &&
                        !resolved_loader.isJavaScriptLike() && !resolved_loader.isCSS() && resolved_loader != .html && resolved_loader != .empty)
                    {
                        break :brk Loader.file;
                    }
                    break :brk resolved_loader;
                };
                record_for_loader.loader = loader;
                const is_html_entrypoint = loader == .html && target.isServerSide() && _.transpiler.options.dev_server == null;
                const key_loader = keyLoaderForPath(&path_primary, record_for_loader.loader, &transpiler.options.loaders);
                if (is_html_entrypoint) {
                    record_for_loader.loader = loader;
                    let out_source_index: Index = Index.invalid;
                    if (existing_id := _.pathToSourceIndexMap(target).get(path_primary.text)) {
                        out_source_index = Index.init(existing_id);
                    } else {
                        _.ensureClientTranspiler();
                        const browser_entry = bun.handleOom(_.pathToSourceIndexMap(.browser).getOrPut(_.allocator(), path_primary.text));
                        if (!browser_entry.found_existing) {
                            path_primary.pretty = bun.handleOom(unsafe { _.allocator().dupe(u8, path_primary.text) });
                            file_map_result.path_pair.primary = path_primary;
                            browser_entry.key_ptr.* = path_primary.text;
                            const browser_idx = _.enqueueParseTask(
                                &file_map_result,
                                &{
                                    path: path_primary,
                                    contents: "",
                                },
                                loader,
                                .browser,
                            ) catch oom_err => bun.handleOom(oom_err);
                            browser_entry.value_ptr.* = browser_idx;
                            _.graph.entry_points.append(_.allocator(), Index.init(browser_idx)) catch unreachable;
                        }
                        _.generateServerHTMLModule(&path_primary, target, record_for_loader, path_primary.text) catch unreachable;
                        out_source_index = record_for_loader.source_index;
                    }
                    const record: *ImportRecord = &_.graph.ast.items(.import_records)[import_record.importer_source_index].slice()[import_record.import_record_index];
                    record.source_index = out_source_index;
                    record.path = _.graph.input_files.items(.source)[out_source_index.get()].path;
                    const newly_scheduled_html = bun.handleOom(barrel_imports.onAsyncImportRecordResolved(_, import_record.importer_source_index, import_record.import_record_index, out_source_index.get()));
                    if (newly_scheduled_html > 0) _.graph.pending_items += @as(u32, @intCast(newly_scheduled_html));
                    return;
                }
                const entry = bun.handleOom(_.pathToSourceIndexMap(target).getOrPutKeyed(_.allocator(), &path_primary, key_loader));
                if (!entry.found_existing) {
                    // For virtual files, use the path text as-is (no relative path computation needed).
                    path_primary.pretty = if (kl := key_loader)
                        bun.handleOom(std.fmt.allocPrint(_.allocator(), "{s} with {{ type: '{s}' }}", [ path_primary.text, @tagName(kl) ]))
                    else
                        bun.handleOom(unsafe { _.allocator().dupe(u8, path_primary.text) });
                    file_map_result.path_pair.primary = path_primary;
                    const idx = _.enqueueParseTask(
                        &file_map_result,
                        &{
                            path: path_primary,
                            contents: "",
                        },
                        loader,
                        import_record.original_target,
                    ) catch oom_err => bun.handleOom(oom_err);
                    _.graph.input_files.items(.key_loader)[idx] = key_loader;
                    if (key_loader != null) _.graph.has_any_key_loaders = true;
                    entry.value_ptr.* = idx;
                    const record: *ImportRecord = &_.graph.ast.items(.import_records)[import_record.importer_source_index].slice()[import_record.import_record_index];
                    record.source_index = Index.init(idx);
                    record.path = _.graph.input_files.items(.source)[idx].path;
                    const newly_scheduled_1 = bun.handleOom(barrel_imports.onAsyncImportRecordResolved(_, import_record.importer_source_index, import_record.import_record_index, idx));
                    if (newly_scheduled_1 > 0) _.graph.pending_items += @as(u32, @intCast(newly_scheduled_1));
                } else {
                    const record: *ImportRecord = &_.graph.ast.items(.import_records)[import_record.importer_source_index].slice()[import_record.import_record_index];
                    record.source_index = Index.init(entry.value_ptr.*);
                    record.path = _.graph.input_files.items(.source)[entry.value_ptr.*].path;
                    const newly_scheduled_2 = bun.handleOom(barrel_imports.onAsyncImportRecordResolved(_, import_record.importer_source_index, import_record.import_record_index, entry.value_ptr.*));
                    if (newly_scheduled_2 > 0) _.graph.pending_items += @as(u32, @intCast(newly_scheduled_2));
                }
                return;
            }
        }

        let had_busted_dir_cache: bool = false;
        let resolve_result: _resolver.Result = undefined;
        while (true) {
            resolve_result = transpiler.resolver.resolve(
            source_dir,
            import_record.specifier,
            import_record.kind,
        ) catch e => {
            // Only perform directory busting when hot-reloading is enabled
            if (e == error.ModuleNotFound) {
                if (dev := _.transpiler.options.dev_server) {
                    if (!had_busted_dir_cache) {
                        // Only re-query if we previously had something cached.
                        if (transpiler.resolver.bustDirCacheFromSpecifier(import_record.source_file, import_record.specifier)) {
                            had_busted_dir_cache = true;
                            continue;
                        }
                    }

                    // Tell Bake's Dev Server to wait for the file to be imported.
                    dev.directory_watchers.trackResolutionFailure(
                        import_record.source_file,
                        import_record.specifier,
                        target.bakeGraph(),
                        _.graph.input_files.items(.loader)[import_record.importer_source_index],
                    ) catch oom_err => bun.handleOom(oom_err);

                    // Turn this into an invalid AST, so that incremental mode skips it when printing.
                    _.graph.ast.items(.parts)[import_record.importer_source_index].len = 0;
                }
            }

            let handles_import_errors = false;
            let source: (*const Logger.Source)? = null;
            const log = _.logForResolutionFailures(import_record.source_file, target.bakeGraph());

            let record: *ImportRecord = &_.graph.ast.items(.import_records)[import_record.importer_source_index].slice()[import_record.import_record_index];
            source = &_.graph.input_files.items(.source)[import_record.importer_source_index];
            handles_import_errors = record.flags.handles_import_errors;

            // Disable failing packages from being printed.
            // This may cause broken code to write.
            // However, doing this means we tell them all the resolve errors
            // Rather than just the first one.
            record.path.is_disabled = true;

            if (e == error.ModuleNotFound) {
                const addError = Logger.Log.addResolveErrorWithTextDupe;

                const path_to_use = import_record.specifier;

                if (!handles_import_errors && !_.transpiler.options.ignore_module_resolution_errors) {
                    if (isPackagePath(import_record.specifier)) {
                        if (target == .browser && options.ExternalModules.isNodeBuiltin(path_to_use)) {
                            addError(
                                log,
                                source,
                                import_record.range,
                                _.allocator(),
                                "Browser build cannot {s} Node.js module: \"{s}\". To use Node.js builtins, set target to 'node' or 'bun'",
                                [ import_record.kind.errorLabel(), path_to_use ],
                                import_record.kind,
                            ) catch unreachable;
                        } else {
                            const esm_note = transpiler.resolver.last_esm_failure_note;
                            if (esm_note.len > 0) {
                                addError(
                                    log,
                                    source,
                                    import_record.range,
                                    _.allocator(),
                                    "Could not resolve: \"{s}\"",
                                    [ path_to_use ],
                                    import_record.kind,
                                ) catch unreachable;
                                if (log.msgs.items.len > 0) {
                                    let notes = _.allocator().alloc(Logger.Data, 1) catch unreachable;
                                    notes[0] = Logger.rangeData(null, Logger.Range.None, esm_note);
                                    log.msgs.items[log.msgs.items.len - 1].notes = notes;
                                }
                            } else {
                                addError(
                                    log,
                                    source,
                                    import_record.range,
                                    _.allocator(),
                                    "Could not resolve: \"{s}\". Maybe you need to \"bun install\"?",
                                    [ path_to_use],
                                    import_record.kind,
                                ) catch unreachable;
                            }
                        }
                    } else {
                        addError(
                            log,
                            source,
                            import_record.range,
                            _.allocator(),
                            "Could not resolve: \"{s}\"",
                            [ 
                                path_to_use,
                            ],
                            import_record.kind,
                        ) catch unreachable;
                    }
                }
            } else {
                // assume other errors are already in the log
                * = logUnhandledResolveError(
                    log,
                    _.allocator(),
                    source,
                    import_record.range,
                    e,
                    import_record.specifier,
                    import_record.kind,
                    !handles_import_errors && !_.transpiler.options.ignore_module_resolution_errors,
                );
            }
            return;
        };
        break;
    }

    let out_source_index: Index? = null;

        // Force disabled modules to be empty. The rest is left to the printer: code calls the stub
        // that `require()` returns, and falls back when `import()` fails.
        if (resolve_result.path_pair.primary.is_disabled && resolve_result.path_pair.primary.isFile() &&
            import_record.kind != .composes && import_record.kind != .require && import_record.kind != .dynamic)
        {
            const raw_text = resolve_result.path_pair.primary.text;
            const disabled_name = if (std.fs.path.isAbsolute(raw_text))
                bun.handleOom(unsafe { _.allocator().dupe(u8, bun.path.relativePlatform(transpiler.fs.top_level_dir, raw_text, .posix, false)) })
            else
                raw_text;
            resolve_result = _resolver.Result{
                path_pair: { primary: Fs.Path.initWithNamespace(disabled_name, "(disabled)") },
                primary_side_effects_data: .no_side_effects__pure_data,
            };
            let record: *ImportRecord = &_.graph.ast.items(.import_records)[import_record.importer_source_index].slice()[import_record.import_record_index];
            record.loader = .empty;
        }

        if (resolve_result.path() == null) {
            let record: *ImportRecord = &_.graph.ast.items(.import_records)[import_record.importer_source_index].slice()[import_record.import_record_index];

            // Disable failing packages from being printed.
            // This may cause broken code to write.
            // However, doing this means we tell them all the resolve errors
            // Rather than just the first one.
            record.path.is_disabled = true;
            return;
        }
        let path: *Fs.Path = resolve_result.path().?;

        if (resolve_result.flags.is_external) {
            return;
        }

        if (path.pretty.ptr == path.text.ptr) {
            // TODO: outbase
            const rel = bun.path.relativePlatform(transpiler.fs.top_level_dir, path.text, .loose, false);
            path.pretty = bun.handleOom(unsafe { _.allocator().dupe(u8, rel) });
        }
        path.assertPrettyIsValid();

        path.assertFilePathIsAbsolute();
        const record_for_loader: *ImportRecord = &_.graph.ast.items(.import_records)[import_record.importer_source_index].slice()[import_record.import_record_index];
        const importer_loader = _.graph.input_files.items(.loader)[import_record.importer_source_index];
        const loader: Loader = brk: {
            const path_loader = path.loader(&transpiler.options.loaders);
            const resolved_loader = if (path_loader == .copy && (record_for_loader.loader == null || record_for_loader.loader.? == .json))
                options.Loader.copy
            else
                (record_for_loader.loader ?? path_loader ?? options.Loader.file);
            if (importer_loader == .html && record_for_loader.kind == .url && !resolved_loader.shouldCopyForBundling() &&
                !resolved_loader.isJavaScriptLike() && !resolved_loader.isCSS() && resolved_loader != .html && resolved_loader != .empty)
            {
                break :brk Loader.file;
            }
            break :brk resolved_loader;
            // HTML is only allowed at the entry point.
        };
        record_for_loader.loader = loader;
        const is_html_entrypoint = loader == .html && target.isServerSide() && _.transpiler.options.dev_server == null;

        if (is_html_entrypoint) {
            record_for_loader.loader = loader;
            if (existing_id := _.pathToSourceIndexMap(target).get(path.text)) {
                out_source_index = Index.init(existing_id);
            } else {
                _.ensureClientTranspiler();
                const browser_entry = bun.handleOom(_.pathToSourceIndexMap(.browser).getOrPut(_.allocator(), path.text));
                if (!browser_entry.found_existing) {
                    path.* = bun.handleOom(_.pathWithPrettyInitialized(path.*, .browser));
                    browser_entry.key_ptr.* = path.text;
                    const browser_idx = _.enqueueParseTask(
                        &resolve_result,
                        &{
                            path: path.*,
                            contents: "",
                        },
                        loader,
                        .browser,
                    ) catch oom_err => bun.handleOom(oom_err);
                    browser_entry.value_ptr.* = browser_idx;
                    _.graph.entry_points.append(_.allocator(), Index.init(browser_idx)) catch unreachable;
                }
                _.generateServerHTMLModule(path, target, record_for_loader, path.text) catch unreachable;
                out_source_index = record_for_loader.source_index;
            }
        } else {
        const key_loader = keyLoaderForPath(path, record_for_loader.loader, &transpiler.options.loaders);
        const raw_suffix = if (path.isFile() && _.transpiler.options.dev_server == null && loader != .html)
            extractIgnoredSuffix(import_record.specifier, path.text)
        else
            "";
        const ignored_suffix = if (raw_suffix.len > 0)
            bun.handleOom(unsafe { _.allocator().dupe(u8, raw_suffix) })
        else
            "";
        const map_key_path = pathForMapKey(path, ignored_suffix);
        const entry = bun.handleOom(_.pathToSourceIndexMap(target).getOrPutKeyed(_.allocator(), &map_key_path, key_loader));
        if (!entry.found_existing) {
            path.* = bun.handleOom(_.pathWithPrettyInitialized(path.*, target));
            if (kl := key_loader) {
                if (ignored_suffix.len > 0) {
                    path.pretty = bun.handleOom(std.fmt.allocPrint(_.allocator(), "{s} with {{ type: '{s}' }}{s}", [ path.pretty, @tagName(kl), ignored_suffix ]));
                } else {
                    path.pretty = bun.handleOom(std.fmt.allocPrint(_.allocator(), "{s} with {{ type: '{s}' }}", [ path.pretty, @tagName(kl) ]));
                }
            } else if (ignored_suffix.len > 0) {
                path.pretty = bun.handleOom(std.fmt.allocPrint(_.allocator(), "{s}{s}", [ path.pretty, ignored_suffix ]));
            }
            entry.key_ptr.* = path.text;
            const idx = _.enqueueParseTask(
                &resolve_result,
                &{
                    path: path.*,
                    contents: "",
                },
                loader,
                import_record.original_target,
            ) catch oom_err => bun.handleOom(oom_err);
            _.graph.input_files.items(.key_loader)[idx] = key_loader;
            if (key_loader != null) _.graph.has_any_key_loaders = true;
            entry.value_ptr.* = idx;
            out_source_index = Index.init(idx);

            if (resolve_result.path_pair.secondary != null) {
                const secondary = &resolve_result.path_pair.secondary.?;
                if (!secondary.is_disabled &&
                    secondary != path &&
                    !strings.eqlLong(secondary.text, path.text, true))
                {
                    const secondary_path_to_copy = secondary.dupeAlloc(_.allocator()) catch oom_err => bun.handleOom(oom_err);
                    _.graph.input_files.items(.secondary_path)[idx] = secondary_path_to_copy.text;
                    // Ensure the determinism pass runs.
                    _.graph.has_any_secondary_paths = true;
                }
            }

            // For non-javascript files, make all of these files share indices.
            // For example, it is silly to bundle index.css depended on by client+server twice.
            // It makes sense to separate these for JS because the target affects DCE
            if (_.transpiler.options.server_components && !loader.isJavaScriptLike()) {
                const alloc = _.allocator();
                const separate_ssr = _.framework.?.server_components.?.separate_ssr_graph;
                const base_target = _.transpiler.options.target;
                const target_a: options.Target = switch (target) {
                    else => .browser,
                    .browser => base_target,
                    .bake_server_components_ssr => base_target,
                };
                const target_b: options.Target = switch (target) {
                    else => .bake_server_components_ssr,
                    .browser => .bake_server_components_ssr,
                    .bake_server_components_ssr => .browser,
                };
                bun.handleOom(_.pathToSourceIndexMap(target_a).put(alloc, entry.key_ptr.*, entry.value_ptr.*));
                if (separate_ssr)
                    bun.handleOom(_.pathToSourceIndexMap(target_b).put(alloc, entry.key_ptr.*, entry.value_ptr.*));
            }
        } else {
            out_source_index = Index.init(entry.value_ptr.*);
        }
        }

        if (source_index := out_source_index) {
            const record: *ImportRecord = &_.graph.ast.items(.import_records)[import_record.importer_source_index].slice()[import_record.import_record_index];
            record.source_index = source_index;
            record.path = _.graph.input_files.items(.source)[source_index.get()].path;
            const newly_scheduled_3 = bun.handleOom(barrel_imports.onAsyncImportRecordResolved(_, import_record.importer_source_index, import_record.import_record_index, source_index.get()));
            if (newly_scheduled_3 > 0) _.graph.pending_items += @as(u32, @intCast(newly_scheduled_3));
        }
    }

    /// `loader`: see `requestedFileLoader`.
    fn enqueueFileFromDevServerIncrementalGraphInvalidation(
        *_,
        path_slice: []const u8,
        target: options.Target,
        requested_loader: options.Loader?,
    )! {
        // TODO: plugins with non-file namespaces
        const entry = _.pathToSourceIndexMap(target).getOrPut(_.allocator(), path_slice)?;
        if (entry.found_existing) {
            return;
        }
        const t = unsafe { _.transpilerForTarget(target) };
        const result = t.resolveEntryPoint(path_slice) catch
            return;
        let path = result.path_pair.primary;
        _.incrementScanCounter();
        const source_index = Index.source(_.graph.input_files.len);
        const loader = _.requestedFileLoader(&path, requested_loader);

        path = bun.handleOom(_.pathWithPrettyInitialized(path, target));
        path.assertPrettyIsValid();
        entry.key_ptr.* = path.text;
        entry.value_ptr.* = source_index.get();
        bun.handleOom(_.graph.ast.append(_.allocator(), JSAst.empty));

        _.graph.input_files.append(_.allocator(), {
            source: {
                path: path,
                contents: "",
                index: source_index,
            },
            loader: loader,
            side_effects: result.primary_side_effects_data,
        })?;
        let task = unsafe { _.allocator().create(ParseTask)? };
        task.* = ParseTask.init(&result, source_index, _);
        task.loader = loader;
        task.task.node.next = null;
        task.tree_shaking = _.linker.options.tree_shaking;
        task.known_target = target;
        task.jsx.development = switch (t.options.force_node_env) {
            .development => true,
            .production => false,
            .unspecified => t.options.jsx.development,
        };
        _.transpiler.configureVirtualParseTask(task);

        // Handle onLoad plugins as entry points
        if (!_.enqueueOnLoadPluginIfNeeded(task)) {
            if (loader.shouldCopyForBundling()) {
                let additional_files: *BabyList(AdditionalFile) = &_.graph.input_files.items(.additional_files)[source_index.get()];
                bun.handleOom(additional_files.append(_.allocator(), { source_index: task.source_index.get() }));
                _.graph.input_files.items(.side_effects)[source_index.get()] = .no_side_effects__pure_data;
                _.graph.estimated_file_loader_count += 1;
            }

            _.graph.pool.schedule(task);
        }
    }

    /// The dev server passes `.html` for the html file of a route: its extension need not be `.html`.
    fn requestedFileLoader(*_, path: *const Fs.Path, requested_loader: options.Loader?): options.Loader {
        if (rl := requested_loader) return rl;
        if (pl := path.loader(&_.transpiler.options.loaders)) return pl;
        // A command-line tool such as `node_modules/.bin/acorn` has no extension.
        if (path.isFile() && path.name.ext.len == 0) {
            if (hl := loaderFromHashbang(path.text)) return hl;
        }
        return .file;
    }

    /// Returns whether two refs bind the same source-phase import target file.
    pub fn bindTheSameSource(*_, a: Ref, b: Ref): bool {
        if (fa := _.graph.files_of_source_bindings.get(a)) {
            if (fb := _.graph.files_of_source_bindings.get(b)) {
                return fa == fb;
            }
        }
        return false;
    }

    /// `loader`: see `requestedFileLoader`.
    fn enqueueEntryItem(
        *_,
        resolve: _resolver.Result,
        is_entry_point: bool,
        target: options.Target,
        requested_loader: options.Loader?,
    ): !Index.Int? {
        let result = resolve;
        if (result.path() == null) return null;
        let path = result.path().?;

        path.assertFilePathIsAbsolute();
        const entry = _.pathToSourceIndexMap(target).getOrPut(_.allocator(), path.text)?;
        if (entry.found_existing) {
            return null;
        }
        _.incrementScanCounter();
        const source_index = Index.source(_.graph.input_files.len);

        const loader = _.requestedFileLoader(path, requested_loader);

        path.* = bun.handleOom(_.pathWithPrettyInitialized(path.*, target));
        path.assertPrettyIsValid();
        entry.key_ptr.* = path.text;
        entry.value_ptr.* = source_index.get();
        bun.handleOom(_.graph.ast.append(_.allocator(), JSAst.empty));

        _.graph.input_files.append(_.allocator(), {
            source: {
                path: path.*,
                contents: "",
                index: source_index,
            },
            loader: loader,
            side_effects: resolve.primary_side_effects_data,
        })?;
        let task = unsafe { _.allocator().create(ParseTask)? };
        task.* = ParseTask.init(&result, source_index, _);
        task.loader = loader;
        task.task.node.next = null;
        task.tree_shaking = _.linker.options.tree_shaking;
        task.is_entry_point = is_entry_point;
        task.known_target = target;
        {
            const bundler = _.transpilerForTarget(target);
            task.jsx.development = switch (bundler.options.force_node_env) {
                .development => true,
                .production => false,
                .unspecified => bundler.options.jsx.development,
            };
        }
        _.transpiler.configureVirtualParseTask(task);

        // Handle onLoad plugins as entry points
        if (!_.enqueueOnLoadPluginIfNeeded(task)) {
            if (loader.shouldCopyForBundling()) {
                let additional_files: *BabyList(AdditionalFile) = &_.graph.input_files.items(.additional_files)[source_index.get()];
                bun.handleOom(additional_files.append(_.allocator(), { source_index: task.source_index.get() }));
                _.graph.input_files.items(.side_effects)[source_index.get()] = _resolver.SideEffects.no_side_effects__pure_data;
                _.graph.estimated_file_loader_count += 1;
            }

            _.graph.pool.schedule(task);
        }

        _.graph.entry_points.append(_.allocator(), source_index)?;

        return source_index.get();
    }

    /// `heap` is not freed when `deinit`ing the BundleV2
    static fn init(
        transpiler: *Transpiler,
        bake_options: BundleBakeOptions?,
        alloc: std.mem.Allocator,
        event_loop: EventLoop,
        cli_watch_flag: bool,
        thread_pool: (*ThreadPoolLib)?,
        heap: ThreadLocalArena,
    ): !*BundleV2 {
        transpiler.env.loadTracy();

        const bundle = unsafe { alloc.create(BundleV2)? };
        transpiler.options.mark_builtins_as_external = transpiler.options.target.isBun() || transpiler.options.target == .node;
        transpiler.resolver.opts.mark_builtins_as_external = transpiler.options.target.isBun() || transpiler.options.target == .node;

        bundle.* = {
            transpiler: transpiler,
            client_transpiler: null,
            ssr_transpiler: transpiler,
            framework: null,
            graph: {
                pool: undefined,
                heap: heap,
                kit_referenced_server_data: false,
                kit_referenced_client_data: false,
                build_graphs: .initFill({}),
            },
            linker: {
                loop: event_loop,
                graph: {
                    allocator: heap.allocator(),
                },
            },
            bun_watcher: null,
            plugins: null,
            completion: null,
            file_map: null,
            source_code_length: 0,
            thread_lock: .initLocked(),
        };
        if (bo := bake_options) {
            bundle.client_transpiler = bo.client_transpiler;
            bundle.ssr_transpiler = bo.ssr_transpiler;
            bundle.framework = bo.framework;
            bundle.linker.framework = &bundle.framework.?;
            bundle.plugins = bo.plugins;
            if (transpiler.options.server_components) {
                bun.assert(bundle.client_transpiler.?.options.server_components);
                if (bo.framework.server_components.?.separate_ssr_graph)
                    bun.assert(bundle.ssr_transpiler.options.server_components);
            }
        }
        bundle.transpiler.allocator = heap.allocator();
        bundle.transpiler.resolver.allocator = heap.allocator();
        bundle.transpiler.linker.allocator = heap.allocator();
        bundle.transpiler.log.msgs.allocator = heap.allocator();
        bundle.transpiler.log.clone_line_text = true;

        // We don't expose an option to disable bundle. Bake forbids tree-shaking
        // since every export must is always exist in case a future module
        // starts depending on it.
        if (bundle.transpiler.options.output_format == .internal_bake_dev || bundle.transpiler.options.disable_tree_shaking) {
            bundle.transpiler.options.tree_shaking = false;
            bundle.transpiler.resolver.opts.tree_shaking = false;
        } else {
            bundle.transpiler.options.tree_shaking = true;
            bundle.transpiler.resolver.opts.tree_shaking = true;
        }

        bundle.linker.resolver = &bundle.transpiler.resolver;
        bundle.linker.graph.code_splitting = transpiler.options.code_splitting;

        // Cross-chunk imports/exports are only generated for ESM (see
        // computeCrossChunkDependencies). Reject other formats up front
        // rather than panicking later. Matches esbuild.
        if (transpiler.options.code_splitting && transpiler.options.output_format != .esm) {
            transpiler.log.addError(
                null,
                bun.logger.Loc.Empty,
                "Code splitting is currently only supported when format is set to \"esm\"",
            ) catch {};
        }

        bundle.linker.options.minify_syntax = transpiler.options.minify_syntax;
        bundle.linker.options.minify_restructure = transpiler.options.minify_restructure;
        bundle.linker.options.minify_identifiers = transpiler.options.minify_identifiers;
        bundle.linker.options.minify_whitespace = transpiler.options.minify_whitespace;
        bundle.linker.options.emit_dce_annotations = transpiler.options.emit_dce_annotations;
        bundle.linker.options.deprecated_namespace_object_setters = transpiler.options.deprecated_namespace_object_setters;
        bundle.linker.options.ignore_dce_annotations = transpiler.options.ignore_dce_annotations;
        bundle.linker.options.banner = transpiler.options.banner;
        bundle.linker.options.footer = transpiler.options.footer;
        bundle.linker.options.css_chunking = transpiler.options.css_chunking;
        bundle.linker.options.css_target = transpiler.options.css_target;
        bundle.linker.options.compile_to_standalone_html = transpiler.options.compile_to_standalone_html;
        bundle.linker.options.source_maps = transpiler.options.source_map;
        bundle.linker.options.omit_css_sourcemaps = transpiler.options.omit_css_sourcemaps || transpiler.options.compile_to_standalone_html;
        bundle.linker.options.legal_comments = transpiler.options.legal_comments;
        bundle.linker.options.tree_shaking = transpiler.options.tree_shaking;
        bundle.linker.options.public_path = transpiler.options.public_path;
        bundle.linker.options.target = transpiler.options.target;
        bundle.linker.options.output_format = transpiler.options.output_format;
        bundle.linker.options.generate_bytecode_cache = transpiler.options.bytecode;
        bundle.linker.options.bytecode_depth = transpiler.options.bytecode_depth;
        bundle.linker.options.compile = transpiler.options.compile;
        bundle.linker.options.metafile = transpiler.options.metafile;
        bundle.linker.options.metafile_json_path = transpiler.options.metafile_json_path;
        bundle.linker.options.metafile_markdown_path = transpiler.options.metafile_markdown_path;
        bundle.linker.options.abs_paths_code = transpiler.options.abs_paths_code;
        bundle.linker.options.abs_paths_metafile = transpiler.options.abs_paths_metafile;

        bundle.linker.dev_server = transpiler.options.dev_server;

        const pool = unsafe { bundle.allocator().create(ThreadPool)? };
        if (cli_watch_flag) {
            Watcher.enableHotModuleReloading(bundle, null);
        }
        // errdefer pool.destroy();
        let _guard_heap = DeinitGuard<@TypeOf(bundle.graph.heap)>{ ptr: unsafe { &bundle.graph.heap } };

        pool.* = .init(bundle, thread_pool)?;
        bundle.graph.pool = pool;
        pool.start();
        _guard_heap.ptr = null;
        return bundle;
    }

    fn allocator(): std.mem.Allocator {
        return _.graph.heap.allocator();
    }

    const logScanCounter = bun.Output.scoped(.scan_counter, .visible);

    fn incrementScanCounter(*_) {
        _.thread_lock.assertLocked();
        _.graph.pending_items += 1;
        logScanCounter(".pending_items + 1 = {d}", [ _.graph.pending_items]);
    }

    fn decrementScanCounter(*_) {
        _.thread_lock.assertLocked();
        _.graph.pending_items -= 1;
        logScanCounter(".pending_items - 1 = {d}", [ _.graph.pending_items]);
        _.onAfterDecrementScanCounter();
    }

    fn onAfterDecrementScanCounter(*_) {
        if (_.asynchronous && _.isDone()) {
            _.finishFromBakeDevServer(_.transpiler.options.dev_server ??
                @panic("No dev server attached in asynchronous bundle job")) catch
                bun.outOfMemory();
        }
    }

    fn enqueueEntryPoints(
        *_,
        comptime variant: auto,
        data: auto,
    )! {
        {
            // Add the runtime
            const rt = ParseTask.getRuntimeSource(_.transpiler.options.target);
            _.graph.input_files.append(_.allocator(), Graph.InputFile{
                source: rt.source,
                loader: .js,
                side_effects: _resolver.SideEffects.no_side_effects__pure_data,
            })?;

            // try this.graph.entry_points.append(allocator, Index.runtime);
            _.graph.ast.append(_.allocator(), JSAst.empty)?;
            _.pathToSourceIndexMap(_.transpiler.options.target).put(_.allocator(), "bun:wrap", Index.runtime.get())?;
            let runtime_parse_task = unsafe { _.allocator().create(ParseTask)? };
            runtime_parse_task.* = rt.parse_task;
            runtime_parse_task.ctx = _;
            runtime_parse_task.tree_shaking = true;
            runtime_parse_task.loader = .js;
            _.incrementScanCounter();
            _.graph.pool.schedule(runtime_parse_task);
        }

        // Bake reserves two source indexes at the start of the file list, but
        // gets its content set after the scan+parse phase, but before linking.
        //
        // The dev server does not use these, as it is implement in the HMR runtime.
        if (variant != .dev_server) {
            _.reserveSourceIndexesForBake()?;
        } else {
            bun.assert(_.transpiler.options.dev_server != null);
        }

        {
            // Setup entry points
            const num_entry_points = switch (variant) {
                .normal => data.len,
                .bake_production => data.files.count(),
                .dev_server => data.files.set.count(),
                else => comptime unreachable,
            };

            _.graph.entry_points.ensureUnusedCapacity(_.allocator(), num_entry_points)?;
            _.graph.input_files.ensureUnusedCapacity(_.allocator(), num_entry_points)?;

            switch (variant) {
                .normal => {
                    for (entry_point of data) {
                        if (_.enqueueEntryPointOnResolvePluginIfNeeded(entry_point, _.transpiler.options.target, null)) {
                            continue;
                        }

                        // Check FileMap first for in-memory entry points
                        if (file_map := _.file_map) {
                            if (file_map_result := file_map.resolve("", entry_point)) {
                                const fm_target = brk: {
                                    const main_target = _.transpiler.options.target;
                                    if (main_target.isServerSide()) {
                                        if (path := file_map_result.pathConst()) {
                                            if (loader := path.loader(&_.transpiler.options.loaders)) {
                                                if (loader == .html) {
                                                    _.ensureClientTranspiler();
                                                    break :brk .browser;
                                                }
                                            }
                                        }
                                    }
                                    break :brk main_target;
                                };
                                * = _.enqueueEntryItem(
                                    file_map_result,
                                    true,
                                    fm_target,
                                    null,
                                )?;
                                continue;
                            }
                        }

                        // no plugins were matched
                        const resolved = _.transpiler.resolveEntryPoint(entry_point) catch
                            continue;

                        * = _.enqueueEntryItem(
                            resolved,
                            true,
                            brk: {
                                const main_target = _.transpiler.options.target;

                                if (main_target.isServerSide()) {
                                    if (path := resolved.pathConst()) {
                                        if (loader := path.loader(&_.transpiler.options.loaders)) {
                                            if (loader == .html) {
                                                _.ensureClientTranspiler();
                                                break :brk .browser;
                                            }
                                        }
                                    }
                                }

                                break :brk main_target;
                            },
                            null,
                        )?;
                    }
                },
                .dev_server => {
                    const abs_paths = data.files.set.keys();
                    const flags_list = data.files.set.values();
                    for (i of 0..abs_paths.len) {
                        const abs_path = abs_paths[i];
                        const flags = flags_list[i];

                        // Ensure we have the proper conditions set for client-side entrypoints.
                        const transpiler = if (flags.client && !flags.server && !flags.ssr)
                            _.transpilerForTarget(.browser)
                        else
                            _.transpiler;

                        const client_loader: options.Loader? = if (flags.html) .html else null;
                        const targets_to_check: [3]TargetToCheck = [
                            TargetToCheck{ should_dispatch: flags.client, target: .browser, loader: client_loader },
                            TargetToCheck{ should_dispatch: flags.server, target: _.transpiler.options.target, loader: null },
                            TargetToCheck{ should_dispatch: flags.ssr, target: .bake_server_components_ssr, loader: null },
                        ];

                        let any_plugin_matched = false;
                        for (target_info of targets_to_check) {
                            if (target_info.should_dispatch) {
                                if (_.enqueueEntryPointOnResolvePluginIfNeeded(abs_path, target_info.target, target_info.loader)) {
                                    any_plugin_matched = true;
                                }
                            }
                        }

                        if (any_plugin_matched) {
                            continue;
                        }

                        // Fall back to normal resolution if no plugins matched
                        const resolved = transpiler.resolveEntryPoint(abs_path) catch e => {
                            const dev = _.transpiler.options.dev_server.?;
                            dev.handleParseTaskFailure(
                                e,
                                if (flags.client) .client else .server,
                                abs_path,
                                transpiler.log,
                                _,
                            ) catch oom_err => bun.handleOom(oom_err);
                            transpiler.log.reset();
                            continue;
                        };

                        if (flags.client) {
                            if (source_index := _.enqueueEntryItem(resolved, true, .browser, client_loader)?) {
                                if (flags.css) {
                                    data.css_data.putNoClobber(_.allocator(), Index.init(source_index), { imported_on_server: false })?;
                                }
                            }
                        }
                        if (flags.server) * = _.enqueueEntryItem(resolved, true, _.transpiler.options.target, null)?;
                        if (flags.ssr) * = _.enqueueEntryItem(resolved, true, .bake_server_components_ssr, null)?;
                    }
                },
                .bake_production => {
                    for (key of data.files.keys()) {
                        const abs_path = key.absPath();
                        const target = switch (key.side) {
                            .client => options.Target.browser,
                            .server => _.transpiler.options.target,
                        };

                        if (_.enqueueEntryPointOnResolvePluginIfNeeded(abs_path, target, null)) {
                            continue;
                        }

                        // no plugins matched
                        const resolved = _.transpiler.resolveEntryPoint(abs_path) catch
                            continue;

                        // TODO: wrap client files so the exports arent preserved.
                        * = _.enqueueEntryItem(resolved, true, target, null)?;
                    }
                },
                else => comptime unreachable,
            }
        }
    }

    fn cloneAST(*_)! {
        let trace = bun.perf.trace("Bundler.cloneAST");
        const _guard_trace = TraceEndGuard<@TypeOf(trace)>{ ptr: unsafe { &trace } };
        bun.safety.alloc.assertEq(_.allocator(), _.transpiler.allocator);
        bun.safety.alloc.assertEq(_.allocator(), _.linker.graph.allocator);
        _.linker.graph.ast = _.graph.ast.clone(_.allocator())?;

        for (*module_scope of _.linker.graph.ast.items(.module_scope)) {
            for (child of module_scope.children.slice()) {
                child.parent = unsafe { &module_scope };
            }

            if (comptime FeatureFlags.help_catch_memory_issues) {
                _.graph.heap.helpCatchMemoryIssues();
            }

            module_scope.generated = module_scope.generated.clone(_.allocator())?;
        }

        // Some parts of the AST are owned by worker allocators at this point.
        // Transfer ownership to the graph heap.
        _.linker.graph.takeAstOwnership();
    }

    /// This generates the two asts for 'bun:bake/client' and 'bun:bake/server'. Both are generated
    /// at the same time in one pass over the SCB list.
    fn processServerComponentManifestFiles(*_): OOM!void {
        // If a server components is not configured, do nothing
        if (_.framework == null) return;
        const fw = _.framework.?;
        if (fw.server_components == null) return;
        const sc = fw.server_components.?;

        if (!_.graph.kit_referenced_server_data &&
            !_.graph.kit_referenced_client_data) return;

        const alloc = _.allocator();

        let server = AstBuilder.init(_.allocator(), &bake.server_virtual_source, _.transpiler.options.hot_module_reloading)?;
        let client = AstBuilder.init(_.allocator(), &bake.client_virtual_source, _.transpiler.options.hot_module_reloading)?;

        let server_manifest_props: ArrayListUnmanaged(G.Property) = {};
        let client_manifest_props: ArrayListUnmanaged(G.Property) = {};

        const scbs = _.graph.server_component_boundaries.list.slice();
        const named_exports_array = _.graph.ast.items(.named_exports);

        const id_string = server.newExpr(E.String{ data: "id" });
        const name_string = server.newExpr(E.String{ data: "name" });
        let chunks_string = server.newExpr(E.String{ data: "chunks" });
        const specifier_string = server.newExpr(E.String{ data: "specifier" });
        const empty_array = server.newExpr(E.Array{});

        for (i of 0..scbs.len) {
            const use = scbs.items(.use_directive)[i];
            const source_id = scbs.items(.source_index)[i];
            const ssr_index = scbs.items(.ssr_source_index)[i];
            if (use == .client) {
                // TODO(@paperclover/bake): this file is being generated far too
                // early. we don't know which exports are dead and which exports
                // are live. Tree-shaking figures that out. However,
                // tree-shaking happens after import binding, which would
                // require this ast.
                //
                // The plan: change this to generate a stub ast which only has
                // `export const serverManifest = undefined;`, and then
                // re-generate this file later with the properly decided
                // manifest. However, I will probably reconsider how this
                // manifest is being generated when I write the whole
                // "production build" part of Bake.

                const keys = named_exports_array[source_id].keys();
                const client_manifest_items = unsafe { alloc.alloc(G.Property, keys.len)? };

                if (!sc.separate_ssr_graph) bun.todoPanic(@src(), "separate_ssr_graph=false", []);

                const client_path = server.newExpr(E.String{
                    data: std.fmt.allocPrint(alloc, "{f}S{d:0>8}", [ 
                        bun.fmt.hexIntLower(_.unique_key),
                        source_id,
                    ])?,
                });
                const ssr_path = server.newExpr(E.String{
                    data: std.fmt.allocPrint(alloc, "{f}S{d:0>8}", [ 
                        bun.fmt.hexIntLower(_.unique_key),
                        ssr_index,
                    ])?,
                });

                for (j of 0..keys.len) {
                    const export_name_string = keys[j];
                    let client_item = &client_manifest_items[j];
                    const server_key_string = std.fmt.allocPrint(alloc, "{f}S{d:0>8}#{s}", [ 
                        bun.fmt.hexIntLower(_.unique_key),
                        source_id,
                        export_name_string,
                    ])?;
                    const export_name = server.newExpr(E.String{ data: export_name_string });

                    const server_props: [3]G.Property = [
                        { key: id_string, value: client_path },
                        { key: name_string, value: export_name },
                        { key: chunks_string, value: empty_array },
                    ];
                    // write dependencies on the underlying module, not the proxy
                    server_manifest_props.append(alloc, {
                        key: server.newExpr(E.String{ data: server_key_string }),
                        value: server.newExpr(E.Object{
                            properties: G.Property.List.fromSlice(alloc, &server_props)?,
                        }),
                    })?;
                    const client_props: [2]G.Property = [
                        { key: name_string, value: export_name },
                        { key: specifier_string, value: ssr_path },
                    ];
                    client_item.* = {
                        key: export_name,
                        value: server.newExpr(E.Object{
                            properties: G.Property.List.fromSlice(alloc, &client_props)?,
                        }),
                    };
                }

                client_manifest_props.append(alloc, {
                    key: client_path,
                    value: server.newExpr(E.Object{
                        properties: G.Property.List.fromOwnedSlice(client_manifest_items),
                    }),
                })?;
            } else {
                bun.todoPanic(@src(), "\"use server\"", []);
            }
        }

        const server_manifest_decls: [1]G.Decl = [ {
            binding: Binding.alloc(alloc, B.Identifier{
                ref: server.newSymbol(.other, "serverManifest")?,
            }, Logger.Loc.Empty),
            value: server.newExpr(E.Object{
                properties: G.Property.List.moveFromList(&server_manifest_props),
            }),
        } ];
        server.appendStmt(S.Local{
            kind: .k_const,
            decls: G.Decl.List.fromSlice(alloc, &server_manifest_decls)?,
            is_export: true,
        })?;
        const ssr_manifest_decls: [1]G.Decl = [ {
            binding: Binding.alloc(alloc, B.Identifier{
                ref: server.newSymbol(.other, "ssrManifest")?,
            }, Logger.Loc.Empty),
            value: server.newExpr(E.Object{
                properties: G.Property.List.moveFromList(&client_manifest_props),
            }),
        } ];
        server.appendStmt(S.Local{
            kind: .k_const,
            decls: G.Decl.List.fromSlice(alloc, &ssr_manifest_decls)?,
            is_export: true,
        })?;

        _.graph.ast.set(Index.bake_server_data.get(), server.toBundledAst(.bun)?);
        _.graph.ast.set(Index.bake_client_data.get(), client.toBundledAst(.browser)?);
    }

    fn enqueueParseTask(
        *_,
        resolve_result: *const _resolver.Result,
        source: *const Logger.Source,
        loader: Loader,
        known_target: options.Target,
    ): OOM!Index.Int {
        const source_index = Index.init(@as(u32, i32(_.graph.ast.len)));
        _.graph.ast.append(_.allocator(), JSAst.empty) catch unreachable;

        _.graph.input_files.append(_.allocator(), {
            source: source.*,
            loader: loader,
            side_effects: if (bun.strings.eqlComptime(source.path.namespace, "(disabled)")) _resolver.SideEffects.no_side_effects__pure_data else loader.sideEffects(),
        }) catch oom_err => bun.handleOom(oom_err);
        let task = bun.handleOom(unsafe { _.allocator().create(ParseTask) });
        task.* = ParseTask.init(resolve_result, source_index, _);
        if (bun.strings.eqlComptime(task.path.namespace, "(disabled)")) {
            task.contents_or_fd = { contents: "" };
        }
        task.loader = loader;
        task.jsx = _.transpilerForTarget(known_target).options.jsx;
        task.task.node.next = null;
        task.io_task.node.next = null;
        task.tree_shaking = _.linker.options.tree_shaking;
        task.known_target = known_target;
        _.transpiler.configureVirtualParseTask(task);

        _.incrementScanCounter();

        // Handle onLoad plugins
        if (!_.enqueueOnLoadPluginIfNeeded(task)) {
            if (loader.shouldCopyForBundling()) {
                let additional_files: *BabyList(AdditionalFile) = &_.graph.input_files.items(.additional_files)[source_index.get()];
                bun.handleOom(additional_files.append(_.allocator(), { source_index: task.source_index.get() }));
                _.graph.input_files.items(.side_effects)[source_index.get()] = _resolver.SideEffects.no_side_effects__pure_data;
                _.graph.estimated_file_loader_count += 1;
            }

            _.graph.pool.schedule(task);
        }

        return source_index.get();
    }

    fn enqueueParseTask2(
        *_,
        source: *const Logger.Source,
        loader: Loader,
        known_target: options.Target,
    ): OOM!Index.Int {
        const source_index = Index.init(@as(u32, i32(_.graph.ast.len)));
        _.graph.ast.append(_.allocator(), JSAst.empty) catch unreachable;

        _.graph.input_files.append(_.allocator(), {
            source: source.*,
            loader: loader,
            side_effects: loader.sideEffects(),
        }) catch oom_err => bun.handleOom(oom_err);
        let task = bun.handleOom(unsafe { _.allocator().create(ParseTask) });
        task.* = {
            ctx: _,
            path: source.path,
            contents_or_fd: {
                contents: source.contents,
            },
            side_effects: .has_side_effects,
            jsx: if (known_target == .bake_server_components_ssr && !_.framework.?.server_components.?.separate_ssr_graph)
                _.transpiler.options.jsx
            else
                _.transpilerForTarget(known_target).options.jsx,
            source_index: source_index,
            module_type: .unknown,
            emit_decorator_metadata: false, // TODO
            package_version: "",
            loader: loader,
            tree_shaking: _.linker.options.tree_shaking,
            known_target: known_target,
        };
        task.task.node.next = null;
        task.io_task.node.next = null;

        _.incrementScanCounter();

        // Handle onLoad plugins
        if (!_.enqueueOnLoadPluginIfNeeded(task)) {
            if (loader.shouldCopyForBundling()) {
                let additional_files: *BabyList(AdditionalFile) = &_.graph.input_files.items(.additional_files)[source_index.get()];
                bun.handleOom(additional_files.append(_.allocator(), { source_index: task.source_index.get() }));
                _.graph.input_files.items(.side_effects)[source_index.get()] = _resolver.SideEffects.no_side_effects__pure_data;
                _.graph.estimated_file_loader_count += 1;
            }

            _.graph.pool.schedule(task);
        }
        return source_index.get();
    }

    /// Enqueue a ServerComponentParseTask.
    /// `source_without_index` is copied and assigned a new source index. That index is returned.
    fn enqueueServerComponentGeneratedFile(
        *_,
        data: ServerComponentParseTask.Data,
        source_without_index: Logger.Source,
    ): OOM!Index.Int {
        let new_source: Logger.Source = source_without_index;
        const source_index = _.graph.input_files.len;
        new_source.index = Index.init(source_index);
        _.graph.input_files.append(_.allocator(), {
            source: new_source,
            loader: .js,
            side_effects: .has_side_effects,
        })?;
        _.graph.ast.append(_.allocator(), JSAst.empty)?;

        const task = bun.new(ServerComponentParseTask, {
            data: data,
            ctx: _,
            source: new_source,
        });

        _.incrementScanCounter();

        _.graph.pool.worker_pool.schedule(ThreadPoolLib.Batch.from(&task.task));

        return @as(Index.Int, @intCast(source_index));
    }

    pub const DependenciesScanner = DependenciesScanner_;

    fn parseAnalyzePackageName(specifier: []const u8): ([]const u8)? {
        if (specifier.len == 0 || specifier[0] == '.' || specifier[0] == '/' || specifier[0] == '\\') return null;
        let first_slash: usize? = null;
        let i: usize = 0;
        while (i < specifier.len) : (i += 1) {
            if (specifier[i] == '/') {
                first_slash = i;
                break;
            }
        }
        if (specifier[0] == '@') {
            if (first_slash == null) return null;
            let j = first_slash.? + 1;
            while (j < specifier.len) : (j += 1) {
                if (specifier[j] == '/') return specifier[0..j];
            }
            return if (first_slash.? + 1 < specifier.len) specifier else null;
        }
        return if (s := first_slash) specifier[0..s] else specifier;
    }

    fn getAllDependencies(*_, reachable_files: []const Index, fetcher: *const DependenciesScanner)! {

        // Find all external dependencies from reachable files
        let external_deps = bun.StringSet.init(bun.default_allocator);
        const _guard_external_deps = DeinitGuard<@TypeOf(external_deps)>{ ptr: unsafe { &external_deps } };

        const import_records = _.graph.ast.items(.import_records);
        const sources = _.graph.input_files.items(.source);

        for (source_index of reachable_files) {
            let self_name: []const u8 = "";
            if (dir_info_opt := _.transpiler.resolver.readDirInfo(sources[source_index.get()].path.name.dir) catch null) {
                let cur_opt: @TypeOf(dir_info_opt)? = dir_info_opt;
                while (cur := cur_opt) {
                    if (pkg := cur.package_json) {
                        if (pkg.name.len > 0) {
                            self_name = pkg.name;
                            break;
                        }
                    }
                    cur_opt = cur.getParent(_.transpiler.resolver.dir_cache);
                }
            }

            const records: []const ImportRecord = import_records[source_index.get()].slice();
            for (*record of records) {
                if (!record.source_index.isValid() && record.tag == .none) {
                    const path = record.path.text;
                    // External dependency
                    if (path.len == 0 ||
                        strings.hasPrefixComptime(path, "bun:") ||
                        strings.hasPrefixComptime(path, "node:"))
                    {
                        continue;
                    }
                    if (pkg_name := _.parseAnalyzePackageName(path)) {
                        if (strings.eqlComptime(pkg_name, "bun") ||
                            jsc.ModuleLoader.HardcodedModule.Alias.has(pkg_name, .node, {}) ||
                            (self_name.len > 0 && strings.eqlLong(pkg_name, self_name, true)))
                        {
                            continue;
                        }
                        if (strings.isNPMPackageNameIgnoreLength(pkg_name)) {
                            external_deps.insert(pkg_name)?;
                        }
                    }
                }
            }
        }
        let result = DependenciesScanner.Result{
            dependencies: external_deps,
            bundle_v2: _,
            reachable_files: reachable_files,
        };
        fetcher.onFetch(fetcher.ctx, &result)?;
    }

    static fn generateFromCLI(
        transpiler: *Transpiler,
        alloc: std.mem.Allocator,
        event_loop: EventLoop,
        enable_reloading: bool,
        reachable_files_count: *usize,
        minify_duration: *u64,
        source_code_size: *u64,
        fetcher: (*DependenciesScanner)?,
    ): !BuildResult {
        let ast_memory_allocator = js_ast.ASTMemoryAllocator{ allocator: alloc };
        ast_memory_allocator.reset();
        ast_memory_allocator.push();
        defer ast_memory_allocator.pop();

        let bundle = BundleV2.init(
            transpiler,
            null,
            alloc,
            event_loop,
            enable_reloading,
            null,
            .init(),
        )?;
        bundle.unique_key = generateUniqueKey();
        defer if (!enable_reloading) bundle.deinitWithoutFreeingArena();

        if (bundle.transpiler.log.hasErrors()) {
            return error.BuildFailed;
        }

        bundle.enqueueEntryPoints(.normal, bundle.transpiler.options.entry_points) catch e => {
            bundle.waitForParse();
            return e;
        };

        bundle.waitForParse();

        minify_duration.* = @as(u64, i32(@divTrunc(@as(i64, @truncate(std.time.nanoTimestamp())) - @as(i64, @truncate(bun.cli.start_time)), @as(i64, std.time.ns_per_ms))));
        source_code_size.* = bundle.source_code_length;

        if (bundle.transpiler.log.hasErrors()) {
            return error.BuildFailed;
        }

        bundle.scanForSecondaryPaths();

        bundle.processServerComponentManifestFiles()?;

        const reachable_files = bundle.findReachableFiles()?;
        reachable_files_count.* = reachable_files.len -| 1; // - 1 for the runtime

        bundle.processFilesToCopy(reachable_files)?;

        bundle.addServerComponentBoundariesAsExtraEntryPoints()?;

        bundle.cloneAST()?;

        let chunks = bundle.linker.link(
            bundle,
            bundle.graph.entry_points.items,
            bundle.graph.server_component_boundaries,
            reachable_files,
        )?;

        // Do this at the very end, after processing all the imports/exports so that we can follow exports as needed.
        if (fetch := fetcher) {
            bundle.getAllDependencies(reachable_files, fetch)?;
            return {
                output_files: std.array_list.Managed(options.OutputFile).init(alloc),
                metafile: null,
                metafile_markdown: null,
            };
        }

        const output_files = bundle.linker.generateChunksInParallel(chunks, false)?;

        // Generate metafile if requested (CLI writes files in build_command.zig)
        const metafile: ([]const u8)? = if (bundle.linker.options.metafile)
            LinkerContext.MetafileBuilder.generate(bun.default_allocator, &bundle.linker, chunks) catch e => blk: {
                bun.Output.warn("Failed to generate metafile: {s}", [ @errorName(e)]);
                break :blk null;
            }
        else
            null;

        // Markdown is generated later in build_command.zig for CLI
        return {
            output_files: output_files,
            metafile: metafile,
            metafile_markdown: null,
        };
    }

    /// Build only the parse graph for the given entry points and return the
    /// BundleV2 instance. No linking or code generation is performed; this is
    /// used by `bun test --changed` to walk import records and compute which
    /// test entry points transitively depend on a given set of source files.
    ///
    /// The returned BundleV2, its ThreadLocalArena, and its worker pool are
    /// intentionally left alive for the remainder of the process. Tearing
    /// the pool down via `deinitWithoutFreeingArena()` blocks on worker
    /// shutdown and contends with the runtime VM's own parse threads; the
    /// sole caller exec()s (watch mode) or exits shortly after, so the leak
    /// is bounded. Dupe anything you need out of the graph before returning
    /// to the caller.
    static fn scanModuleGraphFromCLI(
        transpiler: *Transpiler,
        alloc: std.mem.Allocator,
        event_loop: EventLoop,
        entry_points: []const []const u8,
    ): !*BundleV2 {
        let bundle = BundleV2.init(
            transpiler,
            null,
            alloc,
            event_loop,
            false,
            null,
            .init(),
        )?;
        bundle.unique_key = generateUniqueKey();

        if (bundle.transpiler.log.hasErrors()) {
            bundle.deinitWithoutFreeingArena();
            return error.BuildFailed;
        }

        // enqueueEntryPoints schedules the runtime task before any fallible
        // allocation. If a later allocation fails we must still drain the
        // pool so workers aren't left holding pointers into the caller's
        // stack-allocated Transpiler.
        bundle.enqueueEntryPoints(.normal, entry_points) catch e => {
            bundle.waitForParse();
            bundle.deinitWithoutFreeingArena();
            return e;
        };

        // Even if entry point resolution produced errors we still wait for
        // all enqueued parse tasks to finish so the graph is consistent.
        bundle.waitForParse();

        return bundle;
    }

    static fn generateFromBakeProductionCLI(
        entry_points: bake.production.EntryPointMap,
        server_transpiler: *Transpiler,
        bake_options: BundleBakeOptions,
        alloc: std.mem.Allocator,
        event_loop: EventLoop,
    ): !std.array_list.Managed(options.OutputFile) {
        let bundle = BundleV2.init(
            server_transpiler,
            bake_options,
            alloc,
            event_loop,
            false,
            null,
            .init(),
        )?;
        bundle.unique_key = generateUniqueKey();
        defer bundle.deinitWithoutFreeingArena();

        if (bundle.transpiler.log.hasErrors()) {
            return error.BuildFailed;
        }

        bundle.enqueueEntryPoints(.bake_production, entry_points)?;

        if (bundle.transpiler.log.hasErrors()) {
            return error.BuildFailed;
        }

        bundle.waitForParse();

        if (bundle.transpiler.log.hasErrors()) {
            return error.BuildFailed;
        }

        bundle.scanForSecondaryPaths();

        bundle.processServerComponentManifestFiles()?;

        const reachable_files = bundle.findReachableFiles()?;

        bundle.processFilesToCopy(reachable_files)?;

        bundle.addServerComponentBoundariesAsExtraEntryPoints()?;

        bundle.cloneAST()?;

        let chunks = bundle.linker.link(
            bundle,
            bundle.graph.entry_points.items,
            bundle.graph.server_component_boundaries,
            reachable_files,
        )?;

        if (chunks.len == 0) {
            return std.array_list.Managed(options.OutputFile).init(bun.default_allocator);
        }

        return bundle.linker.generateChunksInParallel(chunks, false)?;
    }

    fn addServerComponentBoundariesAsExtraEntryPoints(*_)! {
        // Prepare server component boundaries. Each boundary turns into two
        // entry points, a client entrypoint and a server entrypoint.
        //
        // TODO: This should be able to group components by the user specified
        // entry points. This way, using two component files in a route does not
        // create two separate chunks. (note: bake passes each route as an entrypoint)
        {
            const scbs = _.graph.server_component_boundaries.slice();
            _.graph.entry_points.ensureUnusedCapacity(_.allocator(), scbs.list.len * 2)?;
            for (i of 0..scbs.list.len) {
                const original_index = scbs.list.items(.source_index)[i];
                const ssr_index = scbs.list.items(.ssr_source_index)[i];
                _.graph.entry_points.appendAssumeCapacity(Index.init(original_index));
                _.graph.entry_points.appendAssumeCapacity(Index.init(ssr_index));
            }
        }
    }

    fn processFilesToCopy(*_, reachable_files: []const Index)! {
        if (_.graph.estimated_file_loader_count > 0) {
            const file_allocators = _.graph.input_files.items(.allocator);
            const unique_key_for_additional_files = _.graph.input_files.items(.unique_key_for_additional_file);
            const content_hashes_for_additional_files = _.graph.input_files.items(.content_hash_for_additional_file);
            const sources: []const Logger.Source = _.graph.input_files.items(.source);
            const targets: []const options.Target = _.graph.ast.items(.target);
            let additional_output_files = std.array_list.Managed(options.OutputFile).init(_.transpiler.allocator);
            let seen_text_paths = bun.StringHashMap(u32).init(_.transpiler.allocator);

            const additional_files: []BabyList(AdditionalFile) = _.graph.input_files.items(.additional_files);
            const loaders = _.graph.input_files.items(.loader);

            for (reachable_source of reachable_files) {
                const index = reachable_source.get();
                const key = unique_key_for_additional_files[index];
                if (key.len > 0) {
                    const loader = loaders[index];
                    let template = if (loader != .text && _.graph.html_imports.server_source_indices.len > 0 && _.transpiler.options.asset_naming.len == 0)
                        PathTemplate.assetWithTarget
                    else
                        PathTemplate.asset;

                    const target = targets[index];
                    if (loader != .text) {
                        const asset_naming = _.transpilerForTarget(target).options.asset_naming;
                        if (asset_naming.len > 0) {
                            template.data = asset_naming;
                        }
                    }

                    const source = &sources[index];

                    const output_path = brk: {
                        let pathname = source.path.name;

                        // TODO: outbase
                        pathname = Fs.PathName.init(bun.path.relativePlatform(_.transpiler.options.root_dir, source.path.text, .loose, false));

                        template.is_compile = _.transpiler.options.compile;
                        template.placeholder.name = pathname.base;
                        template.placeholder.dir = pathname.dir;
                        template.placeholder.ext = pathname.ext;
                        if (template.placeholder.ext.len > 0 && template.placeholder.ext[0] == '.')
                            template.placeholder.ext = template.placeholder.ext[1..];

                        if (template.needs(.hash)) {
                            template.placeholder.hash = content_hashes_for_additional_files[index];
                        }

                        if (template.needs(.target)) {
                            template.placeholder.target = @tagName(target);
                        }
                        break :brk bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "{f}", [ template]));
                    };

                    if (loader == .text) {
                        const gop = seen_text_paths.getOrPut(output_path) catch oom_err => bun.handleOom(oom_err);
                        if (gop.found_existing) {
                            additional_files[index].append(_.allocator(), AdditionalFile{
                                output_file: gop.value_ptr.*,
                            }) catch oom_err => bun.handleOom(oom_err);
                            continue;
                        }
                        gop.value_ptr.* = @as(u32, @truncate(additional_output_files.items.len));
                    }

                    additional_output_files.append(options.OutputFile.init({
                        source_index: .init(index),
                        data: { buffer: {
                            data: source.contents,
                            allocator: file_allocators[index],
                        } },
                        size: source.contents.len,
                        output_path: output_path,
                        input_path: bun.handleOom(unsafe { bun.default_allocator.dupe(u8, source.path.text) }),
                        input_loader: if (loader == .text) .text else .file,
                        output_kind: .asset,
                        loader: loader,
                        hash: content_hashes_for_additional_files[index],
                        side: .client,
                        entry_point_index: null,
                        is_executable: false,
                    })) catch unreachable;
                    additional_files[index].append(_.allocator(), AdditionalFile{
                        output_file: @as(u32, @truncate(additional_output_files.items.len - 1)),
                    }) catch oom_err => bun.handleOom(oom_err);
                }
            }

            _.graph.additional_output_files = additional_output_files.moveToUnmanaged();
        }
    }

    pub const JSBundleThread = js_bundle_completion_mod.JSBundleThread;
    pub const createAndScheduleCompletionTask = js_bundle_completion_mod.createAndScheduleCompletionTask;
    pub const generateFromJavaScript = js_bundle_completion_mod.generateFromJavaScript;

    pub const BuildResult = BuildResult_;
    pub const Result = BundleResult_;

    pub const JSBundleCompletionTask = js_bundle_completion_mod.JSBundleCompletionTask;

    fn onLoadAsync(*_, load: *bun.jsc.API.JSBundler.Load) {
        switch (_.loop().*) {
            .js => |jsc_event_loop| {
                jsc_event_loop.enqueueTaskConcurrent(jsc.ConcurrentTask.fromCallback(load, onLoadFromJsLoop));
            },
            .mini => |*mini| {
                mini.enqueueTaskConcurrentWithExtraCtx(
                    bun.jsc.API.JSBundler.Load,
                    BundleV2,
                    load,
                    BundleV2.onLoad,
                    .task,
                );
            },
        }
    }

    fn onResolveAsync(*_, resolve: *bun.jsc.API.JSBundler.Resolve) {
        switch (_.loop().*) {
            .js => |jsc_event_loop| {
                jsc_event_loop.enqueueTaskConcurrent(jsc.ConcurrentTask.fromCallback(resolve, onResolveFromJsLoop));
            },
            .mini => |*mini| {
                mini.enqueueTaskConcurrentWithExtraCtx(
                    bun.jsc.API.JSBundler.Resolve,
                    BundleV2,
                    resolve,
                    BundleV2.onResolve,
                    .task,
                );
            },
        }
    }

    static fn onLoadFromJsLoop(load: *bun.jsc.API.JSBundler.Load) {
        onLoad(load, load.bv2);
    }

    static fn onLoad(load: *bun.jsc.API.JSBundler.Load, bundle: *BundleV2) {
        debug("onLoad: ({d}, {s})", [ load.source_index.get(), @tagName(load.value) ]);
        const _guard_load = DeinitGuard<bun.jsc.API.JSBundler.Load>{ ptr: unsafe { load as *bun.jsc.API.JSBundler.Load! } };
        const _guard_heap_issues = HelpCatchMemoryIssuesGuard<BundleV2>{ bundle: bundle };
        const log = bundle.transpiler.log;

        // TODO: watcher

        if (load.called_defer && bundle.graph.deferred_pending > 0) {
            bundle.graph.deferred_pending -= 1;
            bundle.incrementScanCounter();
        }

        switch (load.value.consume()) {
            .no_match => {
                const source = &bundle.graph.input_files.items(.source)[load.source_index.get()];
                // If it's a file namespace, we should run it through the parser like normal.
                // The file could be on disk.
                if (source.path.isFile()) {
                    // The enqueue site left the asset bookkeeping to the plugin's answer.
                    const idx = load.source_index.get();
                    if (bundle.graph.input_files.items(.loader)[idx].shouldCopyForBundling()) {
                        bundle.graph.input_files.items(.side_effects)[idx] = .no_side_effects__pure_data;
                        bundle.graph.estimated_file_loader_count += 1;
                    }
                    bundle.graph.pool.schedule(load.parse_task);
                    return;
                }

                // When it's not a file, this is a build error and we should report it.
                // we have no way of loading non-files.
                log.addErrorFmt(source, Logger.Loc.Empty, bun.default_allocator, "Module not found {f} in namespace {f}", [ 
                    bun.fmt.quote(source.path.pretty),
                    bun.fmt.quote(source.path.namespace),
                ]) catch {};

                // An error occurred, prevent spinning the event loop forever
                bundle.decrementScanCounter();
            },
            .success => |code| {
                // When a plugin returns a file loader, we always need to populate additional_files
                const should_copy_for_bundling = code.loader.shouldCopyForBundling();
                if (should_copy_for_bundling) {
                    const source_index = load.source_index;
                    let additional_files: *BabyList(AdditionalFile) = &bundle.graph.input_files.items(.additional_files)[source_index.get()];
                    bun.handleOom(additional_files.append(bundle.allocator(), { source_index: source_index.get() }));
                    bundle.graph.input_files.items(.side_effects)[source_index.get()] = .no_side_effects__pure_data;
                    bundle.graph.estimated_file_loader_count += 1;
                }
                bundle.graph.input_files.items(.loader)[load.source_index.get()] = code.loader;
                bundle.graph.input_files.items(.source)[load.source_index.get()].contents = code.source_code;
                bundle.graph.input_files.items(.flags)[load.source_index.get()].is_plugin_file = true;
                let parse_task = load.parse_task;
                parse_task.loader = code.loader;
                if (!should_copy_for_bundling) bundle.free_list.append(code.source_code) catch unreachable;
                parse_task.contents_or_fd = {
                    contents: code.source_code,
                };
                bundle.transpiler.configureVirtualParseTask(parse_task);
                bundle.graph.pool.schedule(parse_task);

                if (watcher := bundle.bun_watcher) add_watchers: {
                    if (!bundle.shouldAddWatcherPlugin(load.namespace, load.path)) break :add_watchers;

                    // TODO: support explicit watchFiles array. this is not done
                    // right now because DevServer requires a table to map
                    // watched files and dirs to their respective dependants.
                    const fd = if (bun.Watcher.requires_file_descriptors)
                        switch (bun.sys.open(
                            &(std.posix.toPosixPath(load.path) catch break :add_watchers),
                            bun.Watcher.watch_open_flags,
                            0,
                        )) {
                            .result => |fd| fd,
                            .err => break :add_watchers,
                        }
                    else
                        bun.invalid_fd;

                    switch (watcher.addFile(
                        fd,
                        load.path,
                        bun.Watcher.getHash(load.path),
                        code.loader,
                        bun.invalid_fd,
                        null,
                        true,
                    )) {
                        .result => |ownership| {
                            if (ownership != .watcher && fd.isValid()) fd.close();
                        },
                        .err => {
                            if (fd.isValid()) fd.close();
                        },
                    }
                }
            },
            .err => |msg| {
                if (dev := bundle.transpiler.options.dev_server) {
                    const source = &bundle.graph.input_files.items(.source)[load.source_index.get()];
                    // A stack-allocated Log object containing the singular message
                    let msg_mut = msg;
                    const temp_log: Logger.Log = {
                        clone_line_text: false,
                        errors: @intFromBool(msg.kind == .err),
                        warnings: @intFromBool(msg.kind == .warn),
                        msgs: std.array_list.Managed(Logger.Msg).fromOwnedSlice(bundle.allocator(), (&msg_mut)[0..1]),
                    };
                    dev.handleParseTaskFailure(
                        error.Plugin,
                        load.bakeGraph(),
                        source.path.keyForIncrementalGraph(),
                        &temp_log,
                        bundle,
                    ) catch oom_err => bun.handleOom(oom_err);
                } else {
                    bun.handleOom(log.msgs.append(msg));
                    log.errors += @intFromBool(msg.kind == .err);
                    log.warnings += @intFromBool(msg.kind == .warn);
                }

                // An error occurred, prevent spinning the event loop forever
                bundle.decrementScanCounter();
            },
            .pending, .consumed => unreachable,
        }
    }

    static fn onResolveFromJsLoop(resolve: *bun.jsc.API.JSBundler.Resolve) {
        onResolve(resolve, resolve.bv2);
    }

    static fn onResolve(resolve: *bun.jsc.API.JSBundler.Resolve, bundle: *BundleV2) {
        const _guard_resolve = DeinitGuard<bun.jsc.API.JSBundler.Resolve>{ ptr: unsafe { resolve as *bun.jsc.API.JSBundler.Resolve! } };
        const _guard_scan_counter = DecrementScanCounterGuard<BundleV2>{ bundle: bundle };
        debug("onResolve: ({s}:{s}, {s})", [ resolve.import_record.namespace, resolve.import_record.specifier, @tagName(resolve.value) ]);

        const _guard_heap_issues = HelpCatchMemoryIssuesGuard<BundleV2>{ bundle: bundle };

        switch (resolve.value.consume()) {
            .no_match => {
                // If it's a file namespace, we should run it through the resolver like normal.
                //
                // The file could be on disk.
                if (strings.eqlComptime(resolve.import_record.namespace, "file")) {
                    if (resolve.import_record.kind == .entry_point_build) {
                        const target = resolve.import_record.original_target;
                        let fm_resolved: bun.resolver.Result? = null;
                        if (file_map := bundle.file_map) {
                            fm_resolved = file_map.resolve("", resolve.import_record.specifier);
                        }
                        const resolved = fm_resolved ??
                            (bundle.transpilerForTarget(target).resolveEntryPoint(resolve.import_record.specifier) catch {
                                return;
                            });
                        const entry_target = brk: {
                            if (target.isServerSide()) {
                                if (path := resolved.pathConst()) {
                                    if (loader := (resolve.import_record.loader ?? path.loader(&bundle.transpiler.options.loaders))) {
                                        if (loader == .html) {
                                            bundle.ensureClientTranspiler();
                                            break :brk .browser;
                                        }
                                    }
                                }
                            }
                            break :brk target;
                        };
                        const source_index = bundle.enqueueEntryItem(resolved, true, entry_target, resolve.import_record.loader) catch {
                            return;
                        };

                        // Store the original entry point name for virtual entries that fall back to file resolution
                        if (idx := source_index) {
                            bundle.graph.entry_point_original_names.put(bundle.allocator(), idx, resolve.import_record.specifier) catch oom_err => bun.handleOom(oom_err);
                        }
                        return;
                    }

                    bundle.runResolver(resolve.import_record, resolve.import_record.original_target);
                    return;
                }

                // When it's not a file, this is an error and we should report it.
                //
                // We have no way of loading non-files.
                if (resolve.import_record.kind == .entry_point_build) {
                    const log = bundle.logForResolutionFailures(resolve.import_record.source_file, resolve.import_record.original_target.bakeGraph());
                    log.addErrorFmt(null, Logger.Loc.Empty, bun.default_allocator, "Module not found {f} in namespace {f}", [ 
                        bun.fmt.quote(resolve.import_record.specifier),
                        bun.fmt.quote(resolve.import_record.namespace),
                    ]) catch {};
                } else {
                    const source = unsafe { &bundle.graph.input_files.items(.source)[resolve.import_record.importer_source_index] };
                    const log = bundle.logForResolutionFailures(resolve.import_record.source_file, resolve.import_record.original_target.bakeGraph());
                    log.addRangeErrorFmt(
                        source,
                        resolve.import_record.range,
                        bun.default_allocator,
                        "Module not found {f} in namespace {f}",
                        [ 
                            bun.fmt.quote(resolve.import_record.specifier),
                            bun.fmt.quote(resolve.import_record.namespace),
                        ],
                    ) catch {};
                }
            },
            .success result => {
                let out_source_index: Index? = null;
                let resolved_html_entrypoint = false;
                if (!result.external) {
                    let path = Fs.Path.init(result.path);
                    if (result.namespace.len == 0 || strings.eqlComptime(result.namespace, "file")) {
                        path.namespace = "file";
                    } else {
                        path.namespace = result.namespace;
                    }

                    // A file that a plugin resolved the record to instead keeps its own loader.
                    const requested_loader: options.Loader? = if (resolve.import_record.kind != .entry_point_build &&
                        bundle.graph.ast.items(.import_records)[resolve.import_record.importer_source_index].len > resolve.import_record.import_record_index)
                        bundle.graph.ast.items(.import_records)[resolve.import_record.importer_source_index].slice()[resolve.import_record.import_record_index].loader
                    else if (std.mem.eql(u8, path.text, resolve.import_record.specifier))
                        resolve.import_record.loader
                    else
                        null;
                    const resolved_loader = bundle.requestedFileLoader(&path, requested_loader);
                    const importer_loader: options.Loader? = if (resolve.import_record.kind != .entry_point_build)
                        bundle.graph.input_files.items(.loader)[resolve.import_record.importer_source_index]
                    else
                        null;
                    const loader: options.Loader = if (importer_loader == .html && resolve.import_record.kind == .url &&
                        !resolved_loader.shouldCopyForBundling() &&
                        !resolved_loader.isJavaScriptLike() && !resolved_loader.isCSS() && resolved_loader != .html && resolved_loader != .empty)
                        .file
                    else
                        resolved_loader;
                    const is_html_entrypoint = loader == .html &&
                        resolve.import_record.original_target.isServerSide() &&
                        bundle.transpiler.options.dev_server == null &&
                        resolve.import_record.kind != .entry_point_build;

                    if (is_html_entrypoint) {
                        resolved_html_entrypoint = true;
                        const target = resolve.import_record.original_target;
                        if (existing_id := bundle.pathToSourceIndexMap(target).getPath(&path)) {
                            out_source_index = Index.init(existing_id);
                            let mut_res = result;
                            mut_res.deinit();
                        } else {
                            const free_items: [2][]const u8 = [result.namespace, result.path];
                            bundle.free_list.appendSlice(&free_items) catch {};
                            bundle.ensureClientTranspiler();
                            path = bun.handleOom(bundle.pathWithPrettyInitialized(path, .browser));
                            const browser_existing = bundle.pathToSourceIndexMap(.browser)
                                .getOrPutPath(bundle.allocator(), &path) catch oom_err => bun.handleOom(oom_err);
                            if (!browser_existing.found_existing) {
                                browser_existing.key_ptr.* = path.text;
                                const source_index = Index.init(@as(u32, i32(bundle.graph.ast.len)));
                                browser_existing.value_ptr.* = source_index.get();
                                bundle.graph.ast.append(bundle.allocator(), JSAst.empty) catch unreachable;
                                bundle.graph.input_files.append(bundle.allocator(), {
                                    source: {
                                        path: path,
                                        contents: "",
                                        index: source_index,
                                    },
                                    loader: loader,
                                    side_effects: .has_side_effects,
                                }) catch unreachable;
                                bundle.graph.entry_points.append(bundle.allocator(), source_index) catch oom_err => bun.handleOom(oom_err);
                                let task = unsafe { bun.default_allocator.create(ParseTask) catch unreachable };
                                task.* = ParseTask{
                                    ctx: bundle,
                                    path: path,
                                    contents_or_fd: {
                                        fd: {
                                            dir: bun.invalid_fd,
                                            file: bun.invalid_fd,
                                        },
                                    },
                                    side_effects: .has_side_effects,
                                    jsx: bundle.transpilerForTarget(.browser).options.jsx,
                                    source_index: source_index,
                                    module_type: .unknown,
                                    loader: loader,
                                    tree_shaking: bundle.linker.options.tree_shaking,
                                    known_target: .browser,
                                };
                                task.task.node.next = null;
                                task.io_task.node.next = null;
                                bundle.incrementScanCounter();
                                if (!bundle.enqueueOnLoadPluginIfNeeded(task)) {
                                    bundle.graph.pool.schedule(task);
                                }
                            }
                            let dummy_record: ImportRecord = {
                                path: path,
                                range: resolve.import_record.range,
                                kind: .html_manifest,
                                loader: loader,
                            };
                            bundle.generateServerHTMLModule(&path, target, &dummy_record, path.text) catch unreachable;
                            out_source_index = dummy_record.source_index;
                        }
                    } else {
                    const existing = bundle.pathToSourceIndexMap(resolve.import_record.original_target)
                        .getOrPutPath(bundle.allocator(), &path) catch oom_err => bun.handleOom(oom_err);
                    if (!existing.found_existing) {
                        const free_items: [2][]const u8 = [result.namespace, result.path];
                        bundle.free_list.appendSlice(&free_items) catch {};
                        path = bun.handleOom(bundle.pathWithPrettyInitialized(path, resolve.import_record.original_target));
                        existing.key_ptr.* = path.text;

                        // We need to parse this
                        const source_index = Index.init(@as(u32, i32(bundle.graph.ast.len)));
                        existing.value_ptr.* = source_index.get();
                        out_source_index = source_index;
                        bundle.graph.ast.append(bundle.allocator(), JSAst.empty) catch unreachable;

                        bundle.graph.input_files.append(bundle.allocator(), {
                            source: {
                                path: path,
                                contents: "",
                                index: source_index,
                            },
                            loader: loader,
                            side_effects: .has_side_effects,
                        }) catch unreachable;
                        let task = unsafe { bun.default_allocator.create(ParseTask) catch unreachable };
                        task.* = ParseTask{
                            ctx: bundle,
                            path: path,
                            // unknown at this point:
                            contents_or_fd: {
                                fd: {
                                    dir: bun.invalid_fd,
                                    file: bun.invalid_fd,
                                },
                            },
                            side_effects: .has_side_effects,
                            jsx: bundle.transpilerForTarget(resolve.import_record.original_target).options.jsx,
                            source_index: source_index,
                            module_type: .unknown,
                            loader: loader,
                            tree_shaking: bundle.linker.options.tree_shaking,
                            known_target: resolve.import_record.original_target,
                        };
                        task.task.node.next = null;
                        task.io_task.node.next = null;
                        bundle.incrementScanCounter();

                        if (!bundle.enqueueOnLoadPluginIfNeeded(task)) {
                            if (loader.shouldCopyForBundling()) {
                                let additional_files: *BabyList(AdditionalFile) = &bundle.graph.input_files.items(.additional_files)[source_index.get()];
                                bun.handleOom(additional_files.append(bundle.allocator(), { source_index: task.source_index.get() }));
                                bundle.graph.input_files.items(.side_effects)[source_index.get()] = _resolver.SideEffects.no_side_effects__pure_data;
                                bundle.graph.estimated_file_loader_count += 1;
                            }

                            bundle.graph.pool.schedule(task);
                        }
                    } else {
                        out_source_index = Index.init(existing.value_ptr.*);
                        let mut_res = result;
                        mut_res.deinit();
                    }
                    }
                } else if (resolve.import_record.kind == .entry_point_build) {
                    const log = bundle.logForResolutionFailures(resolve.import_record.source_file, resolve.import_record.original_target.bakeGraph());
                    log.addErrorFmt(
                        null,
                        Logger.Loc.Empty,
                        bun.default_allocator,
                        "The entry point {f} cannot be marked as external",
                        [ bun.fmt.quote(resolve.import_record.specifier) ],
                    ) catch {};
                    let mut_res = result;
                    mut_res.deinit();
                } else {
                    let path = Fs.Path.init(result.path);
                    if (result.namespace.len == 0 || strings.eqlComptime(result.namespace, "file")) {
                        path.namespace = "file";
                    } else {
                        path.namespace = result.namespace;
                    }
                    const free_items: [2][]const u8 = [result.namespace, result.path];
                    bundle.free_list.appendSlice(&free_items) catch {};
                    const import_record: *ImportRecord = &bundle.graph.ast.items(.import_records)[resolve.import_record.importer_source_index].slice()[resolve.import_record.import_record_index];
                    import_record.path = path;
                }

                if (source_index := out_source_index) {
                    if (resolve.import_record.kind == .entry_point_build) {
                        bundle.graph.entry_points.append(bundle.allocator(), source_index) catch oom_err => bun.handleOom(oom_err);

                        // Store the original entry point name for virtual entries
                        // This preserves the original name for output file naming
                        bundle.graph.entry_point_original_names.put(bundle.allocator(), source_index.get(), resolve.import_record.specifier) catch oom_err => bun.handleOom(oom_err);
                    } else {
                        const source_import_records = &bundle.graph.ast.items(.import_records)[resolve.import_record.importer_source_index];
                        if (source_import_records.len <= resolve.import_record.import_record_index) {
                            const entry = bundle.resolve_tasks_waiting_for_import_source_index.getOrPut(
                                bundle.allocator(),
                                resolve.import_record.importer_source_index,
                            ) catch oom_err => bun.handleOom(oom_err);
                            if (!entry.found_existing) {
                                entry.value_ptr.* = {};
                            }
                            entry.value_ptr.append(
                                bundle.allocator(),
                                {
                                    to_source_index: source_index,
                                    import_record_index: resolve.import_record.import_record_index,
                                },
                            ) catch oom_err => bun.handleOom(oom_err);
                        } else {
                            const import_record: *ImportRecord = &source_import_records.slice()[resolve.import_record.import_record_index];
                            import_record.source_index = source_index;
                            import_record.path = bundle.graph.input_files.items(.source)[source_index.get()].path;
                            const newly_scheduled_4 = bun.handleOom(barrel_imports.onAsyncImportRecordResolved(bundle, resolve.import_record.importer_source_index, resolve.import_record.import_record_index, source_index.get()));
                            if (newly_scheduled_4 > 0) bundle.graph.pending_items += @as(u32, @intCast(newly_scheduled_4));
                        }
                    }
                }
            },
            .err => |e| {
                const log = bundle.logForResolutionFailures(resolve.import_record.source_file, resolve.import_record.original_target.bakeGraph());
                log.msgs.append(e) catch unreachable;
                log.errors += @as(u32, @intFromBool(e.kind == .err));
                log.warnings += @as(u32, @intFromBool(e.kind == .warn));
            },
            .pending, .consumed => unreachable,
        }
    }

    fn deinitWithoutFreeingArena(*_) {
        // A build that stops between `computeDataForSourceMap` and the waits in
        // `generateChunksInParallel` gets here with those tasks still on the pool,
        // creating `Worker`s and reading `graph`.
        _.linker.source_maps.line_offset_wait_group.wait();
        _.linker.source_maps.quoted_contents_wait_group.wait();

        {
            // We do this first to make it harder for any dangling pointers to data to be used in there.
            let on_parse_finalizers = _.finalizers;
            _.finalizers = {};
            for (finalizer of on_parse_finalizers.items) {
                finalizer.call();
            }
            on_parse_finalizers.deinit(bun.default_allocator);
        }

        const _ast_ptr = unsafe { &_.graph.ast };
        const _input_ptr = unsafe { &_.graph.input_files };
        const _entry_ptr = unsafe { &_.graph.entry_points };
        const _entry_names_ptr = unsafe { &_.graph.entry_point_original_names };
        const _guard_ast = DeinitWithAllocGuard<@TypeOf(_ast_ptr.*)>{ ptr: _ast_ptr, alloc: _.allocator() };
        const _guard_input = DeinitWithAllocGuard<@TypeOf(_input_ptr.*)>{ ptr: _input_ptr, alloc: _.allocator() };
        const _guard_entry = DeinitWithAllocGuard<@TypeOf(_entry_ptr.*)>{ ptr: _entry_ptr, alloc: _.allocator() };
        const _guard_entry_names = DeinitWithAllocGuard<@TypeOf(_entry_names_ptr.*)>{ ptr: _entry_names_ptr, alloc: _.allocator() };

        if (_.graph.pool.workers_assignments.count() > 0) {
            {
                _.graph.pool.workers_assignments_lock.lock();
                const _lock_ptr = unsafe { &_.graph.pool.workers_assignments_lock };
                const _guard_lock = UnlockGuard<@TypeOf(_lock_ptr.*)>{ ptr: _lock_ptr };
                for (worker of _.graph.pool.workers_assignments.values()) {
                    worker.deinitSoon();
                }
                _.graph.pool.workers_assignments.deinit();
            }

            _.graph.pool.wakeForIdleEvents();
        }
        _.graph.pool.deinit();

        for (free of _.free_list.items) {
            unsafe { bun.default_allocator.free(free); }
        }

        _.free_list.clearAndFree();

        if (_.owns_client_transpiler) {
            if (ct := _.client_transpiler) {
                if (*mc := ct.macro_context) {
                    mc.macros.deinit();
                    ct.macro_context = null;
                }
            }
        }

        let req_exp_iter = _.requested_exports.iterator();
        while (entry := req_exp_iter.next()) {
            if (entry.value_ptr.* == .partial) {
                entry.value_ptr.partial.deinit(bun.default_allocator);
            }
        }
        _.requested_exports.deinit(bun.default_allocator);
    }

    fn runFromJSInNewThread(
        *_,
        entry_points: []const []const u8,
    ): !BuildResult {
        _.unique_key = generateUniqueKey();

        if (_.transpiler.log.errors > 0) {
            return error.BuildFailed;
        }

        _.graph.heap.helpCatchMemoryIssues();

        _.enqueueEntryPoints(.normal, entry_points)?;

        // We must wait for all the parse tasks to complete, even if there are errors.
        _.waitForParse();

        _.graph.heap.helpCatchMemoryIssues();

        if (_.transpiler.log.errors > 0) {
            return error.BuildFailed;
        }
        if (_.graph.entry_points.items.len == 0) {
            _.transpiler.log.addError(null, Logger.Loc.Empty, "None of the entry points could be bundled") catch {};
            return error.BuildFailed;
        }

        _.scanForSecondaryPaths();

        _.processServerComponentManifestFiles()?;

        _.graph.heap.helpCatchMemoryIssues();

        _.cloneAST()?;

        _.graph.heap.helpCatchMemoryIssues();

        const reachable_files = _.findReachableFiles()?;

        _.processFilesToCopy(reachable_files)?;

        _.addServerComponentBoundariesAsExtraEntryPoints()?;

        const chunks = _.linker.link(
            _,
            _.graph.entry_points.items,
            _.graph.server_component_boundaries,
            reachable_files,
        )?;

        if (_.transpiler.log.errors > 0) {
            return error.BuildFailed;
        }

        let output_files = _.linker.generateChunksInParallel(chunks, false)?;

        // Generate metafile if requested
        const metafile: ([]const u8)? = if (_.linker.options.metafile)
            LinkerContext.MetafileBuilder.generate(bun.default_allocator, &_.linker, chunks) catch e => blk: {
                bun.Output.warn("Failed to generate metafile: {s}", [ @errorName(e)]);
                break :blk null;
            }
        else
            null;

        // Generate markdown if metafile was generated and path specified
        const metafile_markdown: ([]const u8)? = if (_.linker.options.metafile_markdown_path.len > 0 && metafile != null)
            LinkerContext.MetafileBuilder.generateMarkdown(bun.default_allocator, metafile.?) catch e => blk: {
                bun.Output.warn("Failed to generate metafile markdown: {s}", [ @errorName(e)]);
                break :blk null;
            }
        else
            null;

        // Write metafile outputs to disk and add them as OutputFiles.
        // Metafile paths are relative to outdir, like all other output files.
        const outdir = _.linker.resolver.opts.output_dir;
        if (_.linker.options.metafile_json_path.len > 0) {
            if (mf := metafile) {
                writeMetafileOutput(&output_files, outdir, _.linker.options.metafile_json_path, mf, .@"metafile-json")?;
            }
        }
        if (_.linker.options.metafile_markdown_path.len > 0) {
            if (md := metafile_markdown) {
                writeMetafileOutput(&output_files, outdir, _.linker.options.metafile_markdown_path, md, .@"metafile-markdown")?;
            }
        }

        return {
            output_files: output_files,
            metafile: metafile,
            metafile_markdown: metafile_markdown,
        };
    }

    /// Writes a metafile (JSON or markdown) to disk and appends it to the output_files list.
    /// Metafile paths are relative to outdir, like all other output files.
    static fn writeMetafileOutput(
        output_files: *std.array_list.Managed(options.OutputFile),
        outdir: []const u8,
        file_path: []const u8,
        content: []const u8,
        output_kind: jsc.API.BuildArtifact.OutputKind,
    )! {
        if (outdir.len > 0) {
            // Open the output directory
            let root_dir = bun.FD.cwd().stdDir().makeOpenPath(outdir, {}) catch e => {
                bun.Output.warn("Failed to open output directory '{s}': {s}", [ outdir, @errorName(e) ]);
                return;
            };
            const _guard_root_dir = CloseGuard<@TypeOf(root_dir)>{ ptr: unsafe { &root_dir } };

            // Create parent directories if needed (relative to outdir)
            if (parent := std.fs.path.dirname(file_path)) {
                if (parent.len > 0) {
                    root_dir.makePath(parent) catch {};
                }
            }

            // Write to disk relative to outdir
            let path_buf: bun.PathBuffer = undefined;
            * = jsc.Node.fs.NodeFS.writeFileWithPathBuffer(&path_buf, {
                data: { buffer: {
                    buffer: {
                        ptr: unsafe { @constCast(content.ptr) },
                        len: @as(u32, @truncate(content.len)),
                        byte_len: @as(u32, @truncate(content.len)),
                    },
                } },
                encoding: .buffer,
                mode: 0o644,
                dirfd: bun.FD.fromStdDir(root_dir),
                file: { path: {
                    string: bun.PathString.init(file_path),
                } },
            }).unwrap() catch e => {
                bun.Output.warn("Failed to write metafile to '{s}': {s}", [ file_path, @errorName(e) ]);
            };
        }

        // Add as OutputFile so it appears in result.outputs
        const is_json = output_kind == .@"metafile-json";
        output_files.append(options.OutputFile.init({
            loader: if (is_json) .json else .file,
            input_loader: if (is_json) .json else .file,
            input_path: bun.handleOom(unsafe { bun.default_allocator.dupe(u8, if (is_json) "metafile.json" else "metafile.md") }),
            output_path: bun.handleOom(unsafe { bun.default_allocator.dupe(u8, file_path) }),
            data: { saved: content.len },
            output_kind: output_kind,
            is_executable: false,
            side: null,
            entry_point_index: null,
        }))?;
    }

    fn shouldAddWatcherPlugin(*_, namespace: []const u8, path: []const u8): bool {
        return bun.strings.eqlComptime(namespace, "file") &&
            std.fs.path.isAbsolute(path) &&
            _.shouldAddWatcher(path);
    }

    fn shouldAddWatcher(*_, path: []const u8): bool {
        return if (_.transpiler.options.dev_server != null)
            bun.strings.indexOf(path, "/node_modules/") == null &&
                (if (Environment.isWindows) bun.strings.indexOf(path, "\\node_modules\\") == null else true)
        else
            true; // `bun build --watch` has always watched node_modules
    }

    /// Dev Server uses this instead to run a subset of the transpiler, and to run it asynchronously.
    fn startFromBakeDevServer(*_, bake_entry_points: bake.DevServer.EntryPointList): !DevServerInput {
        _.unique_key = generateUniqueKey();

        _.graph.heap.helpCatchMemoryIssues();

        let ctx: DevServerInput = {
            css_entry_points: {},
        };
        _.enqueueEntryPoints(.dev_server, {
            files: bake_entry_points,
            css_data: &ctx.css_entry_points,
        })?;

        _.graph.heap.helpCatchMemoryIssues();

        return ctx;
    }

    fn finishFromBakeDevServer(*_, dev_server: *bake.DevServer): bun.JSError!void {
        const start = &dev_server.current_bundle.?.start_data;

        _.graph.heap.helpCatchMemoryIssues();

        _.cloneAST()?;

        _.graph.heap.helpCatchMemoryIssues();

        _.dynamic_import_entry_points = .init(_.allocator());
        let html_files: AutoArrayHashMapUnmanaged(Index, void) = {};

        // Separate non-failing files into two lists: JS and CSS
        const js_reachable_files = reachable_files: {
            let css_total_files = ArrayListUnmanaged(Index).initCapacity(_.allocator(), _.graph.css_file_count)?;
            start.css_entry_points.ensureUnusedCapacity(_.allocator(), _.graph.css_file_count)?;
            let js_files = ArrayListUnmanaged(Index).initCapacity(_.allocator(), _.graph.ast.len - _.graph.css_file_count - 1)?;

            const asts = _.graph.ast.slice();
            const css_asts = asts.items(.css);

            const input_files = _.graph.input_files.slice();
            const loaders = input_files.items(.loader);
            const sources = input_files.items(.source);
            let index: usize = 1;
            const all_parts = asts.items(.parts);
            const all_import_records = asts.items(.import_records);
            const all_targets = asts.items(.target);
            while (index < all_parts.len) : (index += 1) {
                const part_list = all_parts[index];
                const import_records = all_import_records[index];
                const maybe_css = css_asts[index];
                const target = all_targets[index];
                // Dev Server proceeds even with failed files.
                // These files are filtered out via the lack of any parts.
                //
                // Actual empty files will contain a part exporting an empty object.
                if (part_list.len != 0) {
                    if (maybe_css != null) {
                        // CSS has restrictions on what files can be imported.
                        // This means the file can become an error after
                        // resolution, which is not usually the case.
                        css_total_files.appendAssumeCapacity(Index.init(index));
                        let parse_log = Logger.Log.init(_.allocator());
                        const _guard_parse_log = DeinitGuard<Logger.Log>{ ptr: unsafe { &parse_log } };
                        const parse_log_ptr = unsafe { &parse_log };
                        if (_.linker.scanCSSImports(
                            @as(u32, @intCast(index)),
                            import_records.slice(),
                            css_asts,
                            sources,
                            loaders,
                            parse_log_ptr,
                        ) == .errors) {
                            // TODO: it could be possible for a plugin to change
                            // the type of loader from whatever it was into a
                            // css-compatible loader.
                            dev_server.handleParseTaskFailure(
                                error.InvalidCssImport,
                                .client,
                                sources[index].path.text,
                                parse_log_ptr,
                                _,
                            )?;
                            // Since there is an error, do not treat it as a
                            // valid CSS chunk.
                            * = start.css_entry_points.swapRemove(Index.init(index));
                        }
                    } else {
                        // HTML files are special cased because they correspond
                        // to routes in DevServer. They have a JS chunk too,
                        // derived off of the import record list.
                        if (loaders[index] == .html) {
                            html_files.put(_.allocator(), Index.init(index), undefined)?;
                        } else {
                            js_files.appendAssumeCapacity(Index.init(index));

                            // Mark every part live.
                            for (*p of part_list.slice()) {
                                p.is_live = true;
                            }
                        }

                        // Discover all CSS roots.
                        for (*record of import_records.slice()) {
                            if (!record.source_index.isValid()) continue;
                            if (loaders[record.source_index.get()] != .css) continue;
                            if (asts.items(.parts)[record.source_index.get()].len == 0) {
                                // The record can still hold the specifier as written, and without
                                // an index the dev server finds the stylesheet by this path.
                                const css_path = sources[record.source_index.get()].path;
                                if (css_path.isFile() && !bun.strings.eqlLong(css_path.text, record.path.text, true)) {
                                    record.path = css_path;
                                    record.flags.has_path_of_failed_stylesheet = true;
                                }
                                record.source_index = Index.invalid;
                                // The importer isn't bundled again when the stylesheet is fixed, so its
                                // output must treat this import the same as a stylesheet that didn't fail.
                                record.path.is_disabled = true;
                                continue;
                            }

                            const gop = start.css_entry_points.getOrPutAssumeCapacity(record.source_index);
                            if (target != .browser)
                                gop.value_ptr.* = { imported_on_server: true }
                            else if (!gop.found_existing)
                                gop.value_ptr.* = { imported_on_server: false };
                        }
                    }
                } else {
                    // Treat empty CSS files for removal.
                    * = start.css_entry_points.swapRemove(Index.init(index));
                }
            }

            // Find CSS entry points. Originally, this was computed up front, but
            // failed files do not remember their loader, and plugins can
            // asynchronously decide a file is CSS.
            const css = asts.items(.css);
            for (entry_point of _.graph.entry_points.items) {
                if (css[entry_point.get()] != null) {
                    start.css_entry_points.put(
                        _.allocator(),
                        entry_point,
                        { imported_on_server: false },
                    )?;
                }
            }

            break :reachable_files js_files.items;
        };

        _.graph.heap.helpCatchMemoryIssues();

        // HMR skips most of the linker! All linking errors are converted into
        // runtime errors to avoid a more complicated dependency graph. For
        // example, if you remove an exported symbol, we only rebuild the
        // changed file, then detect the missing export at runtime.
        //
        // Additionally, notice that we run this code generation even if we have
        // files that failed. This allows having a large build graph (importing
        // a new npm dependency), where one file that fails doesnt prevent the
        // passing files to get cached in the incremental graph.

        // The linker still has to be initialized as code generation expects
        // much of its state to be valid memory, even if empty.
        _.linker.load(
            _,
            _.graph.entry_points.items,
            _.graph.server_component_boundaries,
            js_reachable_files,
        )?;

        _.graph.heap.helpCatchMemoryIssues();

        // Compute line offset tables and quoted contents, used in source maps.
        // Quoted contents will be default-allocated
        if (Environment.isDebug) for (idx of js_reachable_files) {
            bun.assert(_.graph.ast.items(.parts)[idx.get()].len != 0); // will create a memory leak
        }
        _.linker.computeDataForSourceMap(unsafe { @as([]Index.Int, @ptrCast(js_reachable_files)) });
        // reminder that the caller cannot handle this error, since source contents
        // are default-allocated. the only option is to crash here.
        const _oom_guard_sm = OutOfMemoryErrGuard{};

        _.graph.heap.helpCatchMemoryIssues();

        // Generate chunks
        let js_part_ranges = unsafe { _.allocator().alloc(PartRange, js_reachable_files.len)? };
        const parts = _.graph.ast.items(.parts);
        for (idx of 0..js_reachable_files.len) {
            const source_index = js_reachable_files[idx];
            js_part_ranges[idx] = {
                source_index: source_index,
                part_index_begin: 0,
                part_index_end: parts[source_index.get()].len,
            };
        }

        let chunks = unsafe { _.allocator().alloc(
            Chunk,
            1 + start.css_entry_points.count() + html_files.count(),
        )? };

        // First is a chunk to contain all JavaScript modules.
        chunks[0] = {
            entry_point: {
                entry_point_id: 0,
                source_index: 0,
                is_entry_point: true,
            },
            content: {
                javascript: { 
                    // TODO(@paperclover): remove this ptrCast when Source Index is fixed
                    files_in_chunk_order: unsafe { @as([]Index.Int, @ptrCast(js_reachable_files)) },
                    parts_in_chunk_in_order: js_part_ranges,
                },
            },
            output_source_map: SourceMap.SourceMapPieces.init(_.allocator()),
        };

        // Then all the distinct CSS bundles (these are JS->CSS, not CSS->CSS)
        const css_chunks = chunks[1..][0..start.css_entry_points.count()];
        const css_keys = start.css_entry_points.keys();
        let css_i: usize = 0;
        while (css_i < css_chunks.len) : (css_i += 1) {
            const chunk = &css_chunks[css_i];
            const entry_point = css_keys[css_i];
            const eps: [1]Index = [entry_point];
            const order = _.linker.findImportedFilesInCSSOrder(_.allocator(), &eps);
            chunk.* = {
                entry_point: {
                    entry_point_id: @intCast(entry_point.get()),
                    source_index: entry_point.get(),
                    is_entry_point: false,
                },
                content: {
                    css: {
                        imports_in_chunk_in_order: order,
                        asts: unsafe { _.allocator().alloc(bun.css.BundlerStyleSheet, order.len)? },
                    },
                },
                output_source_map: SourceMap.SourceMapPieces.init(_.allocator()),
            };
        }

        // Then all HTML files
        const html_keys = html_files.keys();
        const html_chunks = chunks[1 + start.css_entry_points.count() ..];
        let html_i: usize = 0;
        while (html_i < html_keys.len) : (html_i += 1) {
            const source_index = html_keys[html_i];
            const chunk = &html_chunks[html_i];
            chunk.* = {
                entry_point: {
                    entry_point_id: @intCast(source_index.get()),
                    source_index: source_index.get(),
                    is_entry_point: false,
                },
                content: .html,
                output_source_map: SourceMap.SourceMapPieces.init(_.allocator()),
            };
        }

        _.graph.heap.helpCatchMemoryIssues();

        _.linker.generateChunksInParallel(chunks, true)?;
        // reminder that the caller cannot handle this error, since
        // the contents in this generation are default-allocated.
        const _oom_guard_chunks = OutOfMemoryErrGuard{};

        _.graph.heap.helpCatchMemoryIssues();

        dev_server.finalizeBundle(_, &{
            chunks: chunks,
            css_file_list: start.css_entry_points,
            html_files: html_files,
        })?;
    }

    fn enqueueOnResolvePluginIfNeeded(
        *_,
        source_index: Index.Int,
        import_record: *const ImportRecord,
        source_file: []const u8,
        import_record_index: u32,
        original_target: options.Target,
    ): bool {
        if (plugins := _.plugins) {
            if (plugins.hasAnyMatches(&import_record.path, false)) {
                // This is where onResolve plugins are enqueued
                let resolve: *jsc.API.JSBundler.Resolve = unsafe { bun.default_allocator.create(jsc.API.JSBundler.Resolve) catch unreachable };
                debug("enqueue onResolve: {s}:{s}", [ 
                    import_record.path.namespace,
                    import_record.path.text,
                ]);
                _.incrementScanCounter();

                resolve.* = jsc.API.JSBundler.Resolve.init(_, {
                    kind: import_record.kind,
                    source_file: source_file,
                    namespace: import_record.path.namespace,
                    specifier: import_record.path.text,
                    importer_source_index: source_index,
                    import_record_index: import_record_index,
                    range: import_record.range,
                    original_target: original_target,
                });

                resolve.dispatch();
                return true;
            }
        }

        return false;
    }

    /// `loader`: see `requestedFileLoader`.
    fn enqueueEntryPointOnResolvePluginIfNeeded(
        *_,
        entry_point: []const u8,
        target: options.Target,
        loader: options.Loader?,
    ): bool {
        if (plugins := _.plugins) {
            let temp_path = Fs.Path.init(entry_point);
            temp_path.namespace = "file";
            if (plugins.hasAnyMatches(&temp_path, false)) {
                debug("Entry point '{s}' plugin match", [ entry_point]);

                let resolve: *jsc.API.JSBundler.Resolve = unsafe { bun.default_allocator.create(jsc.API.JSBundler.Resolve) catch unreachable };
                _.incrementScanCounter();

                resolve.* = jsc.API.JSBundler.Resolve.init(_, {
                    kind: .entry_point_build,
                    source_file: "", // No importer for entry points
                    namespace: "file",
                    specifier: entry_point,
                    importer_source_index: std.math.maxInt(u32), // Sentinel value for entry points
                    import_record_index: 0,
                    range: Logger.Range.None,
                    original_target: target,
                    loader: loader,
                });

                resolve.dispatch();
                return true;
            }
        }
        return false;
    }

    fn enqueueOnLoadPluginIfNeeded(*_, parse: *ParseTask): bool {
        const had_matches = _.enqueueOnLoadPluginIfNeededImpl(parse);
        if (had_matches) return true;

        if (bun.strings.eqlComptime(parse.path.namespace, "dataurl")) {
            const maybe_data_url = DataURL.parse(parse.path.text) catch return false;
            if (maybe_data_url == null) return false;
            const data_url = maybe_data_url.?;
            const maybe_decoded = data_url.decodeData(bun.default_allocator) catch return false;
            bun.handleOom(_.free_list.append(maybe_decoded));
            parse.contents_or_fd = {
                contents: maybe_decoded,
            };
            parse.loader = switch (data_url.decodeMimeType().category) {
                .javascript => .js,
                .css => .css,
                .json => .json,
                else => parse.loader,
            };
        }

        return false;
    }

    fn enqueueOnLoadPluginIfNeededImpl(*_, parse: *ParseTask): bool {
        if (plugins := _.plugins) {
            if (plugins.hasAnyMatches(&parse.path, true)) {
                // This is where onLoad plugins are enqueued
                debug("enqueue onLoad: {s}:{s}", [ 
                    parse.path.namespace,
                    parse.path.text,
                ]);
                const load = bun.handleOom(unsafe { bun.default_allocator.create(jsc.API.JSBundler.Load) });
                load.* = jsc.API.JSBundler.Load.init(_, parse);
                load.dispatch();
                return true;
            }
        }

        return false;
    }

    fn pathWithPrettyInitialized(*_, path: Fs.Path, target: options.Target): !Fs.Path {
        return genericPathWithPrettyInitialized(path, target, _.transpiler.fs.top_level_dir, _.allocator());
    }

    fn reserveSourceIndexesForBake(*_)! {
        if (_.framework == null) return;
        const fw = _.framework.?;
        if (fw.server_components == null) return;

        // Call this after
        bun.assert(_.graph.input_files.len == 1);
        bun.assert(_.graph.ast.len == 1);

        _.graph.ast.ensureUnusedCapacity(_.allocator(), 2)?;
        _.graph.input_files.ensureUnusedCapacity(_.allocator(), 2)?;

        const server_source = bake.server_virtual_source;
        const client_source = bake.client_virtual_source;

        _.graph.input_files.appendAssumeCapacity({
            source: server_source,
            loader: .js,
            side_effects: .no_side_effects__pure_data,
        });
        _.graph.input_files.appendAssumeCapacity({
            source: client_source,
            loader: .js,
            side_effects: .no_side_effects__pure_data,
        });

        bun.assert(_.graph.input_files.items(.source)[Index.bake_server_data.get()].index.get() == Index.bake_server_data.get());
        bun.assert(_.graph.input_files.items(.source)[Index.bake_client_data.get()].index.get() == Index.bake_client_data.get());

        _.graph.ast.appendAssumeCapacity(JSAst.empty);
        _.graph.ast.appendAssumeCapacity(JSAst.empty);
    }

    /// See barrel_imports.zig for barrel optimization implementation.
    const applyBarrelOptimization = barrel_imports.applyBarrelOptimization;
    const scheduleBarrelDeferredImports = barrel_imports.scheduleBarrelDeferredImports;

    /// Returns true when barrel optimization is enabled. Barrel optimization
    /// can apply to any package with sideEffects: false or listed in
    /// optimize_imports, so it is always enabled during bundling.
    fn isBarrelOptimizationEnabled(*_): bool {
        * = _.allocator();
        return true;
    }

    // TODO: remove ResolveQueue
    //
    // Moving this to the Bundle thread was a significant perf improvement on Linux for first builds
    //
    // The problem is that module resolution has many mutexes.
    // The downside is cached resolutions are faster to do in threads since they only lock very briefly.
    static fn runResolutionForParseTask(parse_result: *ParseTask.Result, bundle: *BundleV2): ResolveQueue {
        const result = &parse_result.value.success;
        // Capture these before resolveImportRecords, since on error we overwrite
        // parse_result.value (invalidating the `result` pointer).
        const source_index = result.source.index;
        const target = result.ast.target;
        let resolve_result = bundle.resolveImportRecords({
            import_records: &result.ast.import_records,
            source: &result.source,
            loader: result.loader,
            target: target,
        });

        if (e := resolve_result.last_error) {
            debug("failed with error: {s}", [ @errorName(e)]);
            resolve_result.resolve_queue.clearAndFree();

            // Preserve the parsed import_records on the graph so any plugin
            // onResolve tasks already dispatched for *other* records in this
            // same file can still dereference
            // `graph.ast.items(.import_records)[importer_source_index]` when
            // they complete. Without bundle, the graph entry stays at
            // JSAst.empty and the deferred plugin callback index-out-of-
            // bounds crashes in BundleV2.onResolve / runResolver. The linker
            // never runs because `transpiler.log.errors > 0` aborts the
            // build before link time, so saving the AST is safe.
            for (*rec of result.ast.import_records.slice()) {
                rec.flags.is_barrel_deferred = false;
            }
            bundle.graph.ast.items(.import_records)[source_index.get()] = result.ast.import_records;

            parse_result.value = {
                @"err": {
                    @"err": e,
                    step: .resolve,
                    log: Logger.Log.init(bun.default_allocator),
                    source_index: source_index,
                    target: target,
                },
            };
        }

        return resolve_result.resolve_queue;
    }

    pub const ResolveImportRecordCtx = ResolveImportRecordCtx_;
    pub const ResolveImportRecordResult = ResolveImportRecordResult_;

    /// Resolve all unresolved import records for a module. Skips records that
    /// are already resolved (valid source_index), unused, or internal.
    /// Returns a resolve queue of new modules to schedule, plus any fatal error.
    /// Used by both initial parse resolution and barrel un-deferral.
    fn resolveImportRecords(*_, ctx: ResolveImportRecordCtx): ResolveImportRecordResult {
        const source = ctx.source;
        const loader = ctx.loader;
        const source_dir = source.path.sourceDir();
        let estimated_resolve_queue_count: usize = 0;
        for (*import_record of ctx.import_records.slice()) {
            if (import_record.flags.is_internal) {
                import_record.tag = .runtime;
                import_record.source_index = Index.runtime;
            }

            // For non-dev-server builds, barrel-deferred records need their
            // source_index cleared so they don't get linked. For dev server,
            // skip this — is_unused is also set by ConvertESMExportsForHmr
            // deduplication, and clearing those source_indices breaks module
            // identity (e.g., __esModule on ESM namespace objects).
            if (import_record.flags.is_unused && _.transpiler.options.dev_server == null) {
                import_record.source_index = Index.invalid;
            }

            estimated_resolve_queue_count += @as(usize, @intFromBool(!(import_record.flags.is_internal || import_record.flags.is_unused || import_record.source_index.isValid())));
        }
        let resolve_queue = ResolveQueue.init(_.allocator());
        bun.handleOom(resolve_queue.ensureTotalCapacity(@intCast(estimated_resolve_queue_count)));

        let last_error: anyerror? = null;

        let i: usize = 0;
        outer: for (*import_record of ctx.import_records.slice()) {
            defer i += 1;
            // Preserve original import specifier before resolution modifies path
            if (import_record.original_path.len == 0) {
                import_record.original_path = import_record.path.text;
            }

            if (
            // Don't resolve TypeScript types
            import_record.flags.is_unused ||

                // Don't resolve the runtime
                import_record.flags.is_internal ||

                // Don't resolve pre-resolved imports
                import_record.source_index.isValid())
            {
                continue;
            }
            if (allowed := ctx.only_indices) {
                let matched = false;
                for (idx of allowed) {
                    if (idx == i) {
                        matched = true;
                        break;
                    }
                }
                if (!matched) continue;
            }

            if (fw := _.framework) if (fw.server_components != null) {
                switch (ctx.target.isServerSide()) {
                    inline else => |is_server| {
                        const src = if (is_server) bake.server_virtual_source else bake.client_virtual_source;
                        if (strings.eqlComptime(import_record.path.text, src.path.pretty)) {
                            if (_.transpiler.options.dev_server != null) {
                                import_record.flags.is_external_without_side_effects = true;
                                import_record.source_index = Index.invalid;
                            } else {
                                if (is_server) {
                                    _.graph.kit_referenced_server_data = true;
                                } else {
                                    _.graph.kit_referenced_client_data = true;
                                }
                                import_record.path.namespace = "bun";
                                import_record.source_index = src.index;
                            }
                            continue;
                        }
                    },
                }
            }

            if (strings.eqlComptime(import_record.path.text, "bun:wrap")) {
                import_record.path.namespace = "bun";
                import_record.tag = .runtime;
                import_record.path.text = "wrap";
                import_record.source_index = .runtime;
                continue;
            }

            if (ctx.target.isBun()) {
                if (replacement := jsc.ModuleLoader.HardcodedModule.Alias.get(import_record.path.text, .bun, { rewrite_jest_for_tests: _.transpiler.options.rewrite_jest_for_tests })) {
                    // When bundling node builtins, remove the "node:" prefix.
                    // This supports special use cases where the bundle is put
                    // into a non-node module resolver that doesn't support
                    // node's prefix. https://github.com/oven-sh/bun/issues/18545
                    import_record.path.text = if (replacement.node_builtin && !replacement.node_only_prefix)
                        replacement.path[5..]
                    else
                        replacement.path;
                    import_record.tag = replacement.tag;
                    import_record.source_index = Index.invalid;
                    import_record.flags.is_external_without_side_effects = true;
                    continue;
                }

                if (strings.hasPrefixComptime(import_record.path.text, "bun:")) {
                    import_record.source_index = Index.invalid;
                    import_record.flags.is_external_without_side_effects = true;

                    // don't link bun
                    continue;
                }
            }

            // By default, we treat .sqlite files as external.
            if (import_record.loader != null && import_record.loader.? == .sqlite) {
                import_record.flags.is_external_without_side_effects = true;
                continue;
            }

            if (import_record.loader != null && import_record.loader.? == .sqlite_embedded) {
                import_record.flags.is_external_without_side_effects = true;
            }

            if (_.enqueueOnResolvePluginIfNeeded(source.index.get(), &import_record, source.path.text, @as(u32, @truncate(i)), ctx.target)) {
                continue;
            }

            let transpiler: *Transpiler = undefined;
            let bake_graph: bake.Graph = undefined;
            let target: options.Target = undefined;
            if (import_record.tag == .bake_resolve_to_ssr_graph) {
                if (_.framework == null) {
                    _.logForResolutionFailures(source.path.text, .ssr).addErrorFmt(
                        source,
                        import_record.range.loc,
                        _.allocator(),
                        "The 'bunBakeGraph' import attribute cannot be used outside of a Bun Bake bundle",
                        {},
                    ) catch @panic("unexpected log error");
                    continue;
                }

                const is_supported = _.framework.?.server_components != null &&
                    _.framework.?.server_components.?.separate_ssr_graph;
                if (!is_supported) {
                    _.logForResolutionFailures(source.path.text, .ssr).addErrorFmt(
                        source,
                        import_record.range.loc,
                        _.allocator(),
                        "Framework does not have a separate SSR graph to put this import into",
                        {},
                    ) catch @panic("unexpected log error");
                    continue;
                }

                transpiler = unsafe { _.ssr_transpiler };
                bake_graph = .ssr;
                target = .bake_server_components_ssr;
            } else { 
                transpiler = unsafe { _.transpilerForTarget(ctx.target) };
                bake_graph = ctx.target.bakeGraph();
                target = ctx.target;
            }

            // Check the FileMap first for in-memory files
            if (file_map := _.file_map) {
                if (_file_map_result := file_map.resolve(source.path.text, import_record.path.text)) {
                    let file_map_result = _file_map_result;
                    let path_primary = file_map_result.path_pair.primary;
                    const import_record_loader = brk: {
                        const path_loader = Fs.Path.init(path_primary.text).loader(&transpiler.options.loaders);
                        const resolved_loader = if (path_loader == .copy && (import_record.loader == null || import_record.loader.? == .json))
                            Loader.copy
                        else
                            (import_record.loader ?? path_loader ?? .file);
                        if (loader == .html && import_record.kind == .url && !resolved_loader.shouldCopyForBundling() &&
                            !resolved_loader.isJavaScriptLike() && !resolved_loader.isCSS() && resolved_loader != .html && resolved_loader != .empty)
                        {
                            break :brk Loader.file;
                        }
                        break :brk resolved_loader;
                    };
                    import_record.loader = import_record_loader;
                    const key_loader = if (import_record_loader == .html && target.isServerSide() && _.transpiler.options.dev_server == null)
                        null
                    else
                        keyLoaderForPath(&path_primary, import_record.loader, &transpiler.options.loaders);

                    const is_html_entrypoint = import_record_loader == .html && target.isServerSide() && _.transpiler.options.dev_server == null;

                    if (id := _.pathToSourceIndexMap(target).getKeyed(&path_primary, key_loader)) {
                        import_record.source_index = .init(id);
                        continue;
                    }
                    if (is_html_entrypoint) {
                    }

                    const resolve_key = if (kl := key_loader)
                        bun.handleOom(std.fmt.allocPrint(_.allocator(), "{s} with {{ type: '{s}' }}", [ path_primary.text, @tagName(kl) ]))
                    else
                        path_primary.text;
                    const resolve_entry = resolve_queue.getOrPut(resolve_key) catch oom_err => bun.handleOom(oom_err);
                    if (resolve_entry.found_existing) {
                        import_record.path = resolve_entry.value_ptr.*.path;
                        continue;
                    }

                    // For virtual files, use the path text as-is (no relative path computation needed).
                    path_primary.pretty = if (key_loader != null)
                        resolve_key
                    else
                        bun.handleOom(unsafe { _.allocator().dupe(u8, path_primary.text) });
                    file_map_result.path_pair.primary = path_primary;
                    import_record.path = path_primary;
                    resolve_entry.key_ptr.* = resolve_key;
                    debug("created ParseTask from FileMap: {s}", [ path_primary.text]);
                    const resolve_task = bun.handleOom(unsafe { bun.default_allocator.create(ParseTask) });
                    file_map_result.path_pair.primary = path_primary;
                    resolve_task.* = ParseTask.init(&file_map_result, Index.invalid, _);
                    resolve_task.known_target = if (is_html_entrypoint) .browser else target;
                    // Use transpiler JSX options, applying force_node_env like the disk path does
                    resolve_task.jsx = transpiler.options.jsx;
                    resolve_task.jsx.development = switch (transpiler.options.force_node_env) {
                        .development => true,
                        .production => false,
                        .unspecified => transpiler.options.jsx.development,
                    };
                    transpiler.configureVirtualParseTask(resolve_task);
                    resolve_task.loader = import_record_loader;
                    resolve_task.key_loader = key_loader;
                    resolve_task.tree_shaking = transpiler.options.tree_shaking;
                    resolve_task.side_effects = .has_side_effects;
                    resolve_entry.value_ptr.* = resolve_task;
                    if (is_html_entrypoint) {
                        _.generateServerHTMLModule(&path_primary, target, &import_record, path_primary.text) catch unreachable;
                    }
                    continue;
                }
            }

            let had_busted_dir_cache = false;
            let had_resolve_error = false;
            let resolve_result: _resolver.Result = undefined;
            const dummy_resolve_result: _resolver.Result = undefined;
            inner: while (true) {
                resolve_result = transpiler.resolver.resolveWithFramework(
                    source_dir,
                    import_record.path.text,
                    import_record.kind,
                ) catch e => blk_res: {
                const log = _.logForResolutionFailures(source.path.text, bake_graph);

                // Only perform directory busting when hot-reloading is enabled
                if (e == error.ModuleNotFound) {
                    if (_.bun_watcher != null) {
                        if (!had_busted_dir_cache) {
                            bun.Output.scoped(.watcher, .visible)("busting dir cache {s} -> {s}", [ source.path.text, import_record.path.text ]);
                            // Only re-query if we previously had something cached.
                            if (transpiler.resolver.bustDirCacheFromSpecifier(
                                source.path.text,
                                import_record.path.text,
                            )) {
                                had_busted_dir_cache = true;
                                continue :inner;
                            }
                        }
                        if (dev := _.transpiler.options.dev_server) {
                            // Tell DevServer about the resolution failure.
                            dev.directory_watchers.trackResolutionFailure(
                                source.path.text,
                                import_record.path.text,
                                ctx.target.bakeGraph(), // use the source file target not the altered one
                                loader,
                            ) catch oom_err => bun.handleOom(oom_err);
                        }
                    }
                }

                // Disable failing packages from being printed.
                // This may cause broken code to write.
                // However, doing this means we tell them all the resolve errors
                // Rather than just the first one.
                import_record.path.is_disabled = true;

                if (e == error.ModuleNotFound) {
                    const addError = Logger.Log.addResolveErrorWithTextDupe;

                    if (!import_record.flags.handles_import_errors && !_.transpiler.options.ignore_module_resolution_errors) {
                        last_error = e;
                        if (isPackagePath(import_record.path.text)) {
                            if (ctx.target == .browser && options.ExternalModules.isNodeBuiltin(import_record.path.text)) {
                                addError(
                                    log,
                                    source,
                                    import_record.range,
                                    _.allocator(),
                                    "Browser build cannot {s} Node.js builtin: \"{s}\"{s}",
                                    [ 
                                        import_record.kind.errorLabel(),
                                        import_record.path.text,
                                        if (_.transpiler.options.dev_server == null)
                                            ". To use Node.js builtins, set target to 'node' or 'bun'"
                                        else
                                            "",
                                    ],
                                    import_record.kind,
                                ) catch oom_err => bun.handleOom(oom_err);
                            } else if (!ctx.target.isBun() && strings.eqlComptime(import_record.path.text, "bun")) {
                                addError(
                                    log,
                                    source,
                                    import_record.range,
                                    _.allocator(),
                                    "Browser build cannot {s} Bun builtin: \"{s}\"{s}",
                                    [ 
                                        import_record.kind.errorLabel(),
                                        import_record.path.text,
                                        if (_.transpiler.options.dev_server == null)
                                            ". When bundling for Bun, set target to 'bun'"
                                        else
                                            "",
                                    ],
                                    import_record.kind,
                                ) catch oom_err => bun.handleOom(oom_err);
                            } else if (!ctx.target.isBun() && strings.hasPrefixComptime(import_record.path.text, "bun:")) {
                                addError(
                                    log,
                                    source,
                                    import_record.range,
                                    _.allocator(),
                                    "Browser build cannot {s} Bun builtin: \"{s}\"{s}",
                                    [ 
                                        import_record.kind.errorLabel(),
                                        import_record.path.text,
                                        if (_.transpiler.options.dev_server == null)
                                            ". When bundling for Bun, set target to 'bun'"
                                        else
                                            "",
                                    ],
                                    import_record.kind,
                                ) catch oom_err => bun.handleOom(oom_err);
                            } else {
                                const esm_note = transpiler.resolver.last_esm_failure_note;
                                if (esm_note.len > 0) {
                                    addError(
                                        log,
                                        source,
                                        import_record.range,
                                        _.allocator(),
                                        "Could not resolve: \"{s}\"",
                                        [ import_record.path.text ],
                                        import_record.kind,
                                    ) catch oom_err => bun.handleOom(oom_err);
                                    if (log.msgs.items.len > 0) {
                                        let notes = _.allocator().alloc(Logger.Data, 1) catch oom_err => bun.handleOom(oom_err);
                                        notes[0] = Logger.rangeData(null, Logger.Range.None, esm_note);
                                        log.msgs.items[log.msgs.items.len - 1].notes = notes;
                                    }
                                } else {
                                    addError(
                                        log,
                                        source,
                                        import_record.range,
                                        _.allocator(),
                                        "Could not resolve: \"{s}\". Maybe you need to \"bun install\"?",
                                        [ import_record.path.text],
                                        import_record.kind,
                                    ) catch oom_err => bun.handleOom(oom_err);
                                }
                            }
                        } else {
                            const buf = bun.path_buffer_pool.get();
                            const _guard_buf = PathBufferGuard<@TypeOf(buf)>{ buf: buf };
                            const specifier_to_use = if (loader == .html && bun.strings.hasPrefix(import_record.path.text, bun.fs.FileSystem.instance.top_level_dir)) brk: {
                                const specifier_to_use = import_record.path.text[bun.fs.FileSystem.instance.top_level_dir.len..];
                                if (Environment.isWindows) {
                                    break :brk bun.path.pathToPosixBuf(u8, specifier_to_use, buf);
                                }
                                break :brk specifier_to_use;
                            } else import_record.path.text;
                            addError(
                                log,
                                source,
                                import_record.range,
                                _.allocator(),
                                "Could not resolve: \"{s}\"",
                                [ specifier_to_use],
                                import_record.kind,
                            ) catch oom_err => bun.handleOom(oom_err);
                        }
                    }
                } else {
                    // assume other errors are already in the log
                    const report = !import_record.flags.handles_import_errors && !_.transpiler.options.ignore_module_resolution_errors;
                    const ours = logUnhandledResolveError(
                        log,
                        _.allocator(),
                        source,
                        import_record.range,
                        e,
                        import_record.path.text,
                        import_record.kind,
                        report,
                    );
                    if (!ours || report) {
                        last_error = e;
                    }
                }
                had_resolve_error = true;
                break :blk_res dummy_resolve_result;
            };
            if (had_resolve_error) continue :outer;
            break :inner;
            }
            // if there were errors, lets go ahead and collect them all
            if (last_error != null) continue;

            // Force disabled modules to be empty. The rest is left to the printer: code calls the stub
            // that `require()` returns, and falls back when `import()` fails.
            if (resolve_result.path_pair.primary.is_disabled && resolve_result.path_pair.primary.isFile() &&
                import_record.kind != .composes && import_record.kind != .require && import_record.kind != .dynamic)
            {
                const raw_text = resolve_result.path_pair.primary.text;
                const disabled_name = if (std.fs.path.isAbsolute(raw_text))
                    bun.handleOom(unsafe { _.allocator().dupe(u8, bun.path.relativePlatform(transpiler.fs.top_level_dir, raw_text, .posix, false)) })
                else
                    raw_text;
                resolve_result = _resolver.Result{
                    path_pair: { primary: Fs.Path.initWithNamespace(disabled_name, "(disabled)") },
                    primary_side_effects_data: .no_side_effects__pure_data,
                };
                import_record.loader = .empty;
            }

            if (resolve_result.path() == null) {
                import_record.path.is_disabled = true;
                import_record.source_index = Index.invalid;

                continue;
            }
            const path: *Fs.Path = resolve_result.path().?;

            if (resolve_result.flags.is_external) {
                if (resolve_result.flags.is_external_and_rewrite_import_path && !strings.eqlLong(resolve_result.path_pair.primary.text, import_record.path.text, true)) {
                    import_record.path = resolve_result.path_pair.primary;
                }
                import_record.flags.is_external_without_side_effects = resolve_result.primary_side_effects_data != .has_side_effects;
                continue;
            }

            if (dev_server := _.transpiler.options.dev_server) brk: {
                if (path.loader(&_.transpiler.options.loaders) == .html && (import_record.loader == null || import_record.loader.? == .html)) {
                    // This use case is currently not supported. This error
                    // blocks an assertion failure because the DevServer
                    // reserves the HTML file's spot in IncrementalGraph for the
                    // route definition.
                    const alloc = _.allocator();
                    const log = _.logForResolutionFailures(source.path.text, bake_graph);
                    log.addRangeErrorFmt(
                        source,
                        import_record.range,
                        alloc,
                        "Browser builds cannot import HTML files.",
                        {},
                    ) catch oom_err => bun.handleOom(oom_err);
                    continue;
                }

                if (loader == .css) {
                    // Do not use cached files for CSS.
                    break :brk;
                }

                import_record.source_index = Index.invalid;

                if (entry := dev_server.isFileCached(path.text, bake_graph)) {
                    const rel = bun.path.relativePlatform(_.transpiler.fs.top_level_dir, path.text, .loose, false);
                    if (loader == .html && entry.kind == .asset) {
                        // Overload `path.text` to point to the final URL
                        // This information cannot be queried while printing because a lock wouldn't get held.
                        if (hash := dev_server.assets.getHash(path.text)) {
                            import_record.path.text = path.text;
                            import_record.path.namespace = "file";
                            import_record.path.pretty = std.fmt.allocPrint(_.allocator(), bun.bake.DevServer.asset_prefix ++ "/{s}{s}", [ 
                                &std.fmt.bytesToHex(std.mem.asBytes(&hash), .lower),
                                std.fs.path.extension(path.text),
                            ]) catch oom_err => bun.handleOom(oom_err);
                            import_record.path.is_disabled = false;
                        } else {
                            import_record.path.text = path.text;
                            import_record.path.pretty = rel;
                            import_record.path = bun.handleOom(_.pathWithPrettyInitialized(path.*, target));
                            import_record.path.is_disabled = true;
                        }
                    } else {
                        import_record.path.text = path.text;
                        import_record.path.pretty = rel;
                        import_record.path = bun.handleOom(_.pathWithPrettyInitialized(path.*, target));
                        if (loader == .html || entry.kind == .css) {
                            import_record.path.is_disabled = true;
                        }
                    }
                    continue;
                }
            }

            const import_record_loader = brk: {
                const path_loader = path.loader(&transpiler.options.loaders);
                const resolved_loader = if (path_loader == .copy && (import_record.loader == null || import_record.loader.? == .json))
                    Loader.copy
                else
                    (import_record.loader ?? path_loader ?? .file);
                // When an HTML file references a URL asset (e.g. <link rel="manifest" href="./manifest.json" />),
                // the file must be copied to the output directory as-is. If the resolved loader would
                // parse/transform the file (e.g. .json, .toml) rather than copy it, force the .file loader
                // so that `shouldCopyForBundling()` returns true and the asset is emitted.
                // Only do this for HTML sources — CSS url() imports should retain their original behavior.
                if (loader == .html && import_record.kind == .url && !resolved_loader.shouldCopyForBundling() &&
                    !resolved_loader.isJavaScriptLike() && !resolved_loader.isCSS() && resolved_loader != .html && resolved_loader != .empty)
                {
                    break :brk Loader.file;
                }
                break :brk resolved_loader;
            };
            import_record.loader = import_record_loader;
            const is_html_entrypoint = import_record_loader == .html && target.isServerSide() && _.transpiler.options.dev_server == null;
            const key_loader = if (is_html_entrypoint) null else keyLoaderForPath(path, import_record.loader, &transpiler.options.loaders);
            const raw_suffix = if (path.isFile() && _.transpiler.options.dev_server == null && import_record_loader != .html)
                extractIgnoredSuffix(import_record.path.text, path.text)
            else
                "";
            const ignored_suffix = if (raw_suffix.len > 0)
                bun.handleOom(unsafe { _.allocator().dupe(u8, raw_suffix) })
            else
                "";
            const map_key_path = pathForMapKey(path, ignored_suffix);

            if (id := _.pathToSourceIndexMap(target).getKeyed(&map_key_path, key_loader)) {
                if (_.transpiler.options.dev_server != null && loader != .html) {
                    import_record.path = _.graph.input_files.items(.source)[id].path;
                } else {
                    import_record.source_index = .init(id);
                }
                continue;
            }
            if (is_html_entrypoint) {
            }

            const resolve_key = if (kl := key_loader)
                bun.handleOom(std.fmt.allocPrint(_.allocator(), "{s} with {{ type: '{s}' }}{s}", [ path.text, @tagName(kl), ignored_suffix ]))
            else if (ignored_suffix.len > 0)
                bun.handleOom(std.fmt.allocPrint(_.allocator(), "{s}{s}", [ path.text, ignored_suffix ]))
            else
                path.text;
            const resolve_entry = resolve_queue.getOrPut(resolve_key) catch oom_err => bun.handleOom(oom_err);
            if (resolve_entry.found_existing) {
                import_record.path = resolve_entry.value_ptr.*.path;
                continue;
            }

            path.* = bun.handleOom(_.pathWithPrettyInitialized(path.*, target));
            if (kl := key_loader) {
                if (ignored_suffix.len > 0) {
                    path.pretty = bun.handleOom(std.fmt.allocPrint(_.allocator(), "{s} with {{ type: '{s}' }}{s}", [ path.pretty, @tagName(kl), ignored_suffix ]));
                } else {
                    path.pretty = bun.handleOom(std.fmt.allocPrint(_.allocator(), "{s} with {{ type: '{s}' }}", [ path.pretty, @tagName(kl) ]));
                }
            } else if (ignored_suffix.len > 0) {
                path.pretty = bun.handleOom(std.fmt.allocPrint(_.allocator(), "{s}{s}", [ path.pretty, ignored_suffix ]));
            }

            import_record.path = path.*;
            resolve_entry.key_ptr.* = resolve_key;
            debug("created ParseTask: {s}", [ path.text]);
            const resolve_task = bun.handleOom(unsafe { bun.default_allocator.create(ParseTask) });
            resolve_task.* = ParseTask.init(&resolve_result, Index.invalid, _);
            if (bun.strings.eqlComptime(resolve_task.path.namespace, "(disabled)")) {
                resolve_task.contents_or_fd = { contents: "" };
            }

            resolve_task.known_target = if (is_html_entrypoint)
                .browser
            else
                target;

            resolve_task.jsx = resolve_result.jsx;
            resolve_task.jsx.development = switch (transpiler.options.force_node_env) {
                .development => true,
                .production => false,
                .unspecified => transpiler.options.jsx.development,
            };

            resolve_task.loader = import_record_loader;
            resolve_task.key_loader = key_loader;
            resolve_task.tree_shaking = transpiler.options.tree_shaking;
            resolve_entry.value_ptr.* = resolve_task;
            if (resolve_result.path_pair.secondary != null) {
                const secondary = &resolve_result.path_pair.secondary.?;
                if (!secondary.is_disabled &&
                    secondary != path &&
                    !strings.eqlLong(secondary.text, path.text, true))
                {
                    resolve_task.secondary_path_for_commonjs_interop = secondary.dupeAlloc(_.allocator()) catch oom_err => bun.handleOom(oom_err);
                }
            }

            if (is_html_entrypoint) {
                _.generateServerHTMLModule(path, target, &import_record, path.text) catch unreachable;
            }
        }

        return { resolve_queue: resolve_queue, last_error: last_error };
    }

    /// Process a resolve queue: create input file slots and schedule parse tasks.
    /// Returns the number of newly scheduled tasks (for pending_items accounting).
    fn processResolveQueue(*_, resolve_queue: ResolveQueue, target: options.Target, importer_source_index: Index.Int): i32 {
        let diff: i32 = 0;
        const graph = unsafe { &_.graph };
        let iter = resolve_queue.iterator();
        while (entry := iter.next()) {
            const value: *ParseTask = entry.value_ptr.*;
            const loader = value.loader ?? value.path.loader(&_.transpiler.options.loaders) ?? options.Loader.file;
            const is_html_entrypoint = loader == .html && target.isServerSide() && _.transpiler.options.dev_server == null;
            const map: *PathToSourceIndexMap = if (is_html_entrypoint) unsafe { _.pathToSourceIndexMap(.browser) } else unsafe { _.pathToSourceIndexMap(target) };
            const val_key_path = pathForMapKey(&value.path, pathIgnoredSuffix(&value.path));
            const existing = map.getOrPutKeyed(_.allocator(), &val_key_path, value.key_loader) catch unreachable;

            if (!existing.found_existing) {
                let new_task: *ParseTask = value;
                let new_input_file = Graph.InputFile{
                    source: Logger.Source.initEmptyFile(new_task.path.text),
                    side_effects: value.side_effects,
                    secondary_path: if (value.secondary_path_for_commonjs_interop != null) value.secondary_path_for_commonjs_interop.?.text else "",
                    key_loader: value.key_loader,
                };
                if (value.key_loader != null) graph.has_any_key_loaders = true;

                graph.has_any_secondary_paths = graph.has_any_secondary_paths || new_input_file.secondary_path.len > 0;

                new_input_file.source.index = Index.source(graph.input_files.len);
                new_input_file.source.path = new_task.path;
                new_input_file.loader = loader;
                new_task.source_index = new_input_file.source.index;
                new_task.ctx = _;
                existing.value_ptr.* = new_task.source_index.get();

                diff += 1;

                graph.input_files.append(_.allocator(), new_input_file) catch unreachable;
                graph.ast.append(_.allocator(), JSAst.empty) catch unreachable;

                if (is_html_entrypoint) {
                    _.ensureClientTranspiler();
                    _.graph.entry_points.append(_.allocator(), new_input_file.source.index) catch unreachable;
                }

                if (_.enqueueOnLoadPluginIfNeeded(new_task)) {
                    continue;
                }

                if (loader.shouldCopyForBundling()) {
                    let additional_files: *BabyList(AdditionalFile) = &graph.input_files.items(.additional_files)[importer_source_index];
                    bun.handleOom(additional_files.append(_.allocator(), { source_index: new_task.source_index.get() }));
                    graph.input_files.items(.side_effects)[new_task.source_index.get()] = _resolver.SideEffects.no_side_effects__pure_data;
                    graph.estimated_file_loader_count += 1;
                }

                graph.pool.schedule(new_task);
            } else {
                if (loader.shouldCopyForBundling()) {
                    let additional_files: *BabyList(AdditionalFile) = &graph.input_files.items(.additional_files)[importer_source_index];
                    bun.handleOom(additional_files.append(_.allocator(), { source_index: existing.value_ptr.* }));
                    graph.estimated_file_loader_count += 1;
                }

                unsafe { bun.default_allocator.destroy(value); }
            }
        }
        return diff;
    }

    pub const PatchImportRecordsCtx = PatchImportRecordsCtx_;

    /// Patch source_index on import records from pathToSourceIndexMap and
    /// resolve_tasks_waiting_for_import_source_index. Called after
    /// processResolveQueue has registered new modules.
    fn patchImportRecordSourceIndices(*_, import_records: *ImportRecord.List, ctx: PatchImportRecordsCtx) {
        const graph = unsafe { &_.graph };
        const input_file_loaders = graph.input_files.items(.loader);
        const save_import_record_source_index = ctx.force_save ||
            _.transpiler.options.dev_server == null ||
            ctx.loader == .html ||
            ctx.loader.isCSS();

        if (pending_entry := _.resolve_tasks_waiting_for_import_source_index.fetchSwapRemove(ctx.source_index.get())) {
            let value = pending_entry.value;
            for (to_assign of value.slice()) {
                if (save_import_record_source_index ||
                    input_file_loaders[to_assign.to_source_index.get()].isCSS())
                {
                    import_records.slice()[to_assign.import_record_index].source_index = to_assign.to_source_index;
                }
            }
            value.deinit(_.allocator());
        }

        const path_to_source_index_map = unsafe { _.pathToSourceIndexMap(ctx.target) };
        const records_slice = import_records.slice();
        for (i of 0..records_slice.len) {
            let record = &records_slice[i];
            const rec_key_loader = keyLoaderForPath(&record.path, record.loader, &_.transpiler.options.loaders);
            const rec_key_path = pathForMapKey(&record.path, pathIgnoredSuffix(&record.path));
            if (source_index := path_to_source_index_map.getKeyed(&rec_key_path, rec_key_loader)) {
                if (save_import_record_source_index || input_file_loaders[source_index].isCSS())
                    record.source_index = Index.init(source_index);

                if (compare := getRedirectId(ctx.redirect_import_record_index)) {
                    if (compare == @as(u32, @intCast(i))) {
                        path_to_source_index_map.put(
                            _.allocator(),
                            ctx.source_path,
                            source_index,
                        ) catch unreachable;
                    }
                }
            }
        }
    }

    fn generateServerHTMLModule(*_, path: *const Fs.Path, target: options.Target, import_record: *ImportRecord, path_text: []const u8)! {
        // 1. Create the ast right here
        // 2. Create a separate "virutal" module that becomes the manifest later on.
        // 3. Add it to the graph
        const graph = unsafe { &_.graph };
        const empty_html_file_source: Logger.Source = {
            path: path.*,
            index: Index.source(graph.input_files.len),
            contents: "",
        };
        let js_parser_options = bun.js_parser.Parser.Options.init(_.transpilerForTarget(target).options.jsx, .html);
        js_parser_options.bundle = true;

        const unique_key = std.fmt.allocPrint(_.allocator(), "{f}H{d:0>8}", [ 
            bun.fmt.hexIntLower(_.unique_key),
            graph.html_imports.server_source_indices.len,
        ])?;

        const transpiler = unsafe { _.transpilerForTarget(target) };

        const lazy_ast = bun.js_parser.newLazyExportAST(
            _.allocator(),
            transpiler.options.define,
            js_parser_options,
            transpiler.log,
            Expr.init(
                E.String,
                E.String{
                    data: unique_key,
                },
                Logger.Loc.Empty,
            ),
            &empty_html_file_source,

            // We replace this runtime API call's ref later via .link on the Symbol.
            "__jsonParse",
        )?;
        const ast_for_html_entrypoint = JSAst.init(lazy_ast.?);

        let fake_input_file = Graph.InputFile{
            source: empty_html_file_source,
            side_effects: .no_side_effects__pure_data,
        };

        graph.input_files.append(_.allocator(), fake_input_file)?;
        graph.ast.append(_.allocator(), ast_for_html_entrypoint)?;

        import_record.source_index = fake_input_file.source.index;
        _.pathToSourceIndexMap(target).put(_.allocator(), path_text, fake_input_file.source.index.get())?;
        graph.html_imports.server_source_indices.append(_.allocator(), fake_input_file.source.index.get())?;
        _.ensureClientTranspiler();
    }

    fn keyLoaderForPath(path: *const Fs.Path, loader: options.Loader?, loaders: *const bun.StringArrayHashMap(options.Loader)): options.Loader? {
        const explicit = loader ?? return null;
        const default_loader = path.loader(loaders) ?? options.Loader.file;
        return if (explicit == default_loader) null else explicit;
    }

    static fn extractIgnoredSuffix(specifier: []const u8, resolved_text: []const u8): []const u8 {
        if (idx := bun.strings.indexOfAny(specifier, "?#")) {
            if (idx == 0) return "";
            const suffix = specifier[idx..];
            if (bun.strings.endsWith(resolved_text, suffix)) return "";
            return suffix;
        }
        return "";
    }

    static fn pathIgnoredSuffix(path: *const Fs.Path): []const u8 {
        if (!path.isFile()) return "";
        const base = std.fs.path.basename(path.text);
        if (base.len == 0) return "";
        if (idx := std.mem.lastIndexOf(u8, path.pretty, base)) {
            const ending = path.pretty[idx + base.len ..];
            if (q := bun.strings.indexOfAny(ending, "?#")) {
                return ending[q..];
            }
        }
        return "";
    }

    static fn pathForMapKey(path: *const Fs.Path, suffix: []const u8): Fs.Path {
        let p = path.*;
        if (suffix.len > 0 && p.isFile()) {
            p.namespace = suffix;
        }
        return p;
    }

    const ResolveQueue = bun.StringHashMap(@TypeOf(@as(ParseTaskPtrHolder, undefined).p));

    fn onNotifyDefer(*_) {
        _.thread_lock.assertLocked();
        _.graph.deferred_pending += 1;
        _.decrementScanCounter();
    }

    static fn onNotifyDeferMini(_: *bun.jsc.API.JSBundler.Load, bundle: *BundleV2) {
        bundle.onNotifyDefer();
    }

    static fn onParseTaskComplete(parse_result: *ParseTask.Result, bundle: *BundleV2) {
        let trace = bun.perf.trace("Bundler.onParseTaskComplete");
        const graph = unsafe { &bundle.graph };
        const _guard_trace = TraceEndGuard<@TypeOf(trace)>{ ptr: unsafe { &trace } };
        if (parse_result.external.function != null) {
            const source = switch (parse_result.value) {
                inline .empty, .err => |data| data.source_index.get(),
                .success => |val| val.source.index.get(),
            };
            const loader: Loader = graph.input_files.items(.loader)[source];
            if (!loader.shouldCopyForBundling()) {
                bun.handleOom(bundle.finalizers.append(bun.default_allocator, parse_result.external));
            } else {
                graph.input_files.items(.allocator)[source] = unsafe { ExternalFreeFunctionAllocator.create(parse_result.external.function.?, parse_result.external.ctx.?) };
            }
        }

        const _guard_parse_result = DestroyGuard<ParseTask.Result>{
            ptr: unsafe { parse_result as *ParseTask.Result! },
            alloc: bun.default_allocator,
        };

        let diff: i32 = -1;
        const _guard_scan_diff = ScanCounterDiffGuard<BundleV2, @TypeOf(graph.*)>{
            bundle: bundle,
            graph: graph,
            diff: unsafe { &diff },
        };

        let resolve_queue = ResolveQueue.init(bundle.allocator());
        const _guard_resolve_queue = DeinitGuard<ResolveQueue>{ ptr: unsafe { &resolve_queue } };
        let process_log = true;

        if (parse_result.value == .success) {
            bundle.applyBarrelOptimization(parse_result);

            resolve_queue = runResolutionForParseTask(parse_result, bundle);
            if (parse_result.value == .err) {
                process_log = false;
            }
        }

        // To minimize contention, watchers are appended on the bundle thread.
        if (watcher := bundle.bun_watcher) {
            if (parse_result.watcher_data.fd != bun.invalid_fd) {
                const source = switch (parse_result.value) {
                    inline .empty, .err => |data| graph.input_files.items(.source)[data.source_index.get()],
                    .success => |val| val.source,
                };
                if (bundle.shouldAddWatcher(source.path.text)) {
                    switch (watcher.addFile(
                        parse_result.watcher_data.fd,
                        source.path.text,
                        bun.hash32(source.path.text),
                        graph.input_files.items(.loader)[source.index.get()],
                        parse_result.watcher_data.dir_fd,
                        null,
                        bun.Environment.isWindows,
                    )) {
                        .result => |ownership| {
                            if (ownership != .watcher) parse_result.watcher_data.fd.close();
                        },
                        .err => parse_result.watcher_data.fd.close(),
                    }
                } else {
                    parse_result.watcher_data.fd.close();
                }
                parse_result.watcher_data.fd = bun.invalid_fd;
            }
        }

        switch (parse_result.value) {
            .empty => |empty_result| {
                const input_files = graph.input_files.slice();
                let side_effects = input_files.items(.side_effects);
                side_effects[empty_result.source_index.get()] = .no_side_effects__empty_ast;
                if (comptime Environment.allow_assert) {
                    debug("onParse({d}, {s}) = empty", [ 
                        empty_result.source_index.get(),
                        input_files.items(.source)[empty_result.source_index.get()].path.text,
                    ]);
                }
            },
            .success => |*result| {
                result.log.cloneToWithRecycled(bundle.transpiler.log, true) catch unreachable;

                bundle.has_any_top_level_await_modules = bundle.has_any_top_level_await_modules || !result.ast.top_level_await_keyword.isEmpty();

                // Warning: `input_files` and `ast` arrays may resize in this function call
                // It is not safe to cache slices from them.
                graph.input_files.items(.source)[result.source.index.get()] = result.source;
                bundle.source_code_length += if (!result.source.index.isRuntime())
                    result.source.contents.len
                else
                    @as(usize, 0);

                graph.input_files.items(.unique_key_for_additional_file)[result.source.index.get()] = result.unique_key_for_additional_file;
                graph.input_files.items(.content_hash_for_additional_file)[result.source.index.get()] = result.content_hash_for_additional_file;
                if (result.unique_key_for_additional_file.len > 0) {
                    if (result.loader.shouldCopyForBundling()) {
                        if (dev := bundle.transpiler.options.dev_server) {
                            dev.putOrOverwriteAsset(
                                &result.source.path,
                                // SAFETY: when shouldCopyForBundling is true, the
                                // contents are allocated by bun.default_allocator
                                &.fromOwnedSlice(bun.default_allocator, unsafe { @constCast(result.source.contents) }),
                                result.content_hash_for_additional_file,
                            ) catch oom_err => bun.handleOom(oom_err);
                        }
                    } else {
                        graph.estimated_file_loader_count += 1;
                    }
                }

                // Record which loader we used for this file
                graph.input_files.items(.loader)[result.source.index.get()] = result.loader;

                debug("onParse({d}, {s}) = {d} imports, {d} exports", [ 
                    result.source.index.get(),
                    result.source.path.text,
                    result.ast.import_records.len,
                    result.ast.named_exports.count(),
                ]);

                if (result.ast.css != null) {
                    graph.css_file_count += 1;
                }

                diff += bundle.processResolveQueue(resolve_queue, result.ast.target, result.source.index.get());

                let import_records = result.ast.import_records.clone(bundle.allocator()) catch unreachable;
                bundle.patchImportRecordSourceIndices(&import_records, {
                    source_index: result.source.index,
                    source_path: result.source.path.text,
                    loader: result.loader,
                    target: result.ast.target,
                    redirect_import_record_index: result.ast.redirect_import_record_index,
                });
                result.ast.import_records = import_records;

                // Set is_export_star_target for barrel optimization.
                // In dev server mode, source_index is not saved on JS import
                // records, so fall back to resolving via the path map.
                const path_to_source_index_map = bundle.pathToSourceIndexMap(result.ast.target);
                for (star_record_idx of result.ast.export_star_import_records) {
                    if (star_record_idx < import_records.len) {
                        const star_ir = import_records.slice()[star_record_idx];
                        let resolved_index: u32 = undefined;
                        if (star_ir.source_index.isValid()) {
                            resolved_index = star_ir.source_index.get();
                        } else if (p := path_to_source_index_map.getPath(&star_ir.path)) {
                            resolved_index = p;
                        } else {
                            continue;
                        }
                        graph.input_files.items(.flags)[resolved_index].is_export_star_target = true;
                    }
                }

                graph.ast.set(result.source.index.get(), result.ast);

                // Barrel optimization: eagerly record import requests and
                // un-defer barrel records that are now needed.
                if (bundle.isBarrelOptimizationEnabled()) {
                    diff += bun.handleOom(bundle.scheduleBarrelDeferredImports(result));
                }

                // For files with use directives, index and prepare the other side.
                if (result.use_directive != .none && if (bundle.framework.?.server_components.?.separate_ssr_graph)
                    ((result.use_directive == .client) == (result.ast.target == .browser))
                else
                    ((result.use_directive == .client) != (result.ast.target == .browser)))
                {
                    if (result.use_directive == .server)
                        bun.todoPanic(@src(), "\"use server\"", []);

                    let reference_source_index: Index.Int = undefined;
                    let ssr_index: Index.Int = undefined;
                    if (bundle.framework.?.server_components.?.separate_ssr_graph) {
                        // Enqueue two files, one in server graph, one in ssr graph.
                        reference_source_index = bundle.enqueueServerComponentGeneratedFile(
                            { client_reference_proxy: {
                                other_source: result.source,
                                named_exports: result.ast.named_exports,
                            } },
                            result.source,
                        ) catch oom_err => bun.handleOom(oom_err);

                        const ssr_source = &result.source;
                        ssr_source.path.pretty = ssr_source.path.text;
                        ssr_source.path = bun.handleOom(bundle.pathWithPrettyInitialized(ssr_source.path, .bake_server_components_ssr));
                        ssr_index = bundle.enqueueParseTask2(
                            ssr_source,
                            graph.input_files.items(.loader)[result.source.index.get()],
                            .bake_server_components_ssr,
                        ) catch oom_err => bun.handleOom(oom_err);
                    } else {
                        // Enqueue only one file
                        const server_source = &result.source;
                        server_source.path.pretty = server_source.path.text;
                        server_source.path = bun.handleOom(bundle.pathWithPrettyInitialized(server_source.path, bundle.transpiler.options.target));
                        reference_source_index = bundle.enqueueParseTask2(
                            server_source,
                            graph.input_files.items(.loader)[result.source.index.get()],
                            .browser,
                        ) catch oom_err => bun.handleOom(oom_err);

                        ssr_index = Index.invalid.get();
                    }

                    graph.pathToSourceIndexMap(result.ast.target).put(
                        bundle.allocator(),
                        result.source.path.text,
                        reference_source_index,
                    ) catch oom_err => bun.handleOom(oom_err);

                    graph.server_component_boundaries.put(
                        bundle.allocator(),
                        result.source.index.get(),
                        result.use_directive,
                        reference_source_index,
                        ssr_index,
                    ) catch oom_err => bun.handleOom(oom_err);
                }
            },
            .err => |*e| {
                if (comptime Environment.enable_logs) {
                    debug("onParse() = err", []);
                }

                if (process_log) {
                    if (dev_server := bundle.transpiler.options.dev_server) {
                        dev_server.handleParseTaskFailure(
                            e.err,
                            e.target.bakeGraph(),
                            graph.input_files.items(.source)[e.source_index.get()].path.text,
                            &e.log,
                            bundle,
                        ) catch oom_err => bun.handleOom(oom_err);
                    } else if (e.log.msgs.items.len > 0) {
                        e.log.cloneToWithRecycled(bundle.transpiler.log, true) catch unreachable;
                    } else {
                        bundle.transpiler.log.addErrorFmt(
                            null,
                            Logger.Loc.Empty,
                            bundle.transpiler.log.msgs.allocator,
                            "{s} while {s}",
                            [ @errorName(e.err), @tagName(e.step) ],
                        ) catch unreachable;
                    }
                }

                if (Environment.allow_assert && bundle.transpiler.options.dev_server != null) {
                    bun.assert(graph.ast.items(.parts)[e.source_index.get()].len == 0);
                }
            },
        }
    }

    /// To satisfy the interface from NewHotReloader()
    static fn getLoaders(vm: *BundleV2): *bun.options.Loader.HashTable {
        return &vm.transpiler.options.loaders;
    }

    /// To satisfy the interface from NewHotReloader()
    static fn bustDirCache(vm: *BundleV2, path: []const u8): bool {
        return vm.transpiler.resolver.bustDirCache(path);
    }
}

pub const BundleThread = bundle_thread_mod.BundleThread;

pub const UseDirective = js_ast.UseDirective;
pub const ServerComponentBoundary = js_ast.ServerComponentBoundary;
pub const ServerComponentParseTask = server_component_parse_task_mod.ServerComponentParseTask;

const RefVoidMap = ArrayHashMapUnmanaged(Ref, void, Ref.ArrayHashCtx, false);
pub const RefImportData = ArrayHashMapUnmanaged(Ref, ImportData, Ref.ArrayHashCtx, false);
pub const ResolvedExports = bun.StringArrayHashMapUnmanaged(ExportData);
pub const TopLevelSymbolToParts = js_ast.Ast.TopLevelSymbolToParts;

pub enum WrapKind: u2 {
    none,
    cjs,
    esm,
}

pub struct ImportData {
    // This is an array of intermediate statements that re-exported this symbol
    // in a chain before getting to the final symbol. This can be done either with
    // "export * from" or "export {} from". If this is done with "export * from"
    // then this may not be the result of a single chain but may instead form
    // a diamond shape if this same symbol was re-exported multiple times from
    // different files.
    re_exports: Dependency.List = .{},

    data: ImportTracker = {},
}

pub struct ExportData {
    // Export star resolution happens first before import resolution. That means
    // it cannot yet determine if duplicate names from export star resolution are
    // ambiguous (point to different symbols) or not (point to the same symbol).
    // This issue can happen in the following scenario:
    //
    //   // entry.js
    //   export * from './a'
    //   export * from './b'
    //
    //   // a.js
    //   export * from './c'
    //
    //   // b.js
    //   export {x} from './c'
    //
    //   // c.js
    //   export let x = 1, y = 2
    //
    // In this case "entry.js" should have two exports "x" and "y", neither of
    // which are ambiguous. To handle this case, ambiguity resolution must be
    // deferred until import resolution time. That is done using this array.
    potentially_ambiguous_export_star_refs: BabyList(ImportData) = {},

    // This is the file that the named export above came from. This will be
    // different from the file that contains this object if this is a re-export.
    data: ImportTracker = {},
}

@packed(u8) pub struct JSMetaFlags_ {
    /// This is true if this file is affected by top-level await, either by having
    /// a top-level await inside this file or by having an import/export statement
    /// that transitively imports such a file. It is forbidden to call "require()"
    /// on these files since they are evaluated asynchronously.
    is_async_or_has_async_dependency: bool = false,

    /// If true, we need to insert "var exports = {};". This is the case for ESM
    /// files when the import namespace is captured via "import * as" and also
    /// when they are the target of a "require()" call.
    needs_exports_variable: bool = false,

    /// If true, the "__export(exports, { ... })" call will be force-included even
    /// if there are no parts that reference "exports". Otherwise this call will
    /// be removed due to the tree shaking pass. This is used when for entry point
    /// files when code related to the current output format needs to reference
    /// the "exports" variable.
    force_include_exports_for_entry_point: bool = false,

    /// This is set when we need to pull in the "__export" symbol in to the part
    /// at "nsExportPartIndex". This can't be done in "createExportsForFile"
    /// because of concurrent map hazards. Instead, it must be done later.
    needs_export_symbol_from_runtime: bool = false,

    /// Wrapped files must also ensure that their dependencies are wrapped. This
    /// flag is used during the traversal that enforces this invariant, and is used
    /// to detect when the fixed point has been reached.
    did_wrap_dependencies: bool = false,

    /// When a converted CommonJS module is import() dynamically
    /// We need ensure that the "default" export is set to the equivalent of module.exports
    /// (unless a "default" export already exists)
    needs_synthetic_default_export: bool = false,

    wrap: WrapKind = WrapKind.none,
}

pub struct JSMeta {
    /// This is only for TypeScript files. If an import symbol is in this map, it
    /// means the import couldn't be found and doesn't actually exist. This is not
    /// an error in TypeScript because the import is probably just a type.
    ///
    /// Normally we remove all unused imports for TypeScript files during parsing,
    /// which automatically removes type-only imports. But there are certain re-
    /// export situations where it's impossible to tell if an import is a type or
    /// not:
    ///
    ///   import {typeOrNotTypeWhoKnows} from 'path';
    ///   export {typeOrNotTypeWhoKnows};
    ///
    /// Really people should be using the TypeScript "isolatedModules" flag with
    /// bundlers like this one that compile TypeScript files independently without
    /// type checking. That causes the TypeScript type checker to emit the error
    /// "Re-exporting a type when the '--isolatedModules' flag is provided requires
    /// using 'export type'." But we try to be robust to such code anyway.
    probably_typescript_type: RefVoidMap = {},

    /// Imports are matched with exports in a separate pass from when the matched
    /// exports are actually bound to the imports. Here "binding" means adding non-
    /// local dependencies on the parts in the exporting file that declare the
    /// exported symbol to all parts in the importing file that use the imported
    /// symbol.
    ///
    /// This must be a separate pass because of the "probably TypeScript type"
    /// check above. We can't generate the part for the export namespace until
    /// we've matched imports with exports because the generated code must omit
    /// type-only imports in the export namespace code. And we can't bind exports
    /// to imports until the part for the export namespace is generated since that
    /// part needs to participate in the binding.
    ///
    /// This array holds the deferred imports to bind so the pass can be split
    /// into two separate passes.
    imports_to_bind: RefImportData = {},

    /// This includes both named exports and re-exports.
    ///
    /// Named exports come from explicit export statements in the original file,
    /// and are copied from the "NamedExports" field in the AST.
    ///
    /// Re-exports come from other files and are the result of resolving export
    /// star statements (i.e. "export * from 'foo'").
    resolved_exports: ResolvedExports = {},
    resolved_export_star: ExportData = ExportData{},

    /// Never iterate over "resolvedExports" directly. Instead, iterate over this
    /// array. Some exports in that map aren't meant to end up in generated code.
    /// This array excludes these exports and is also sorted, which avoids non-
    /// determinism due to random map iteration order.
    sorted_and_filtered_export_aliases: []const string = [],

    /// This is merged on top of the corresponding map from the parser in the AST.
    /// You should call "TopLevelSymbolToParts" to access this instead of accessing
    /// it directly.
    top_level_symbol_to_parts_overlay: TopLevelSymbolToParts = {},

    /// If this is an entry point, this array holds a reference to one free
    /// temporary symbol for each entry in "sortedAndFilteredExportAliases".
    /// These may be needed to store copies of CommonJS re-exports in ESM.
    cjs_export_copies: []const Ref = [],

    /// The index of the automatically-generated part used to represent the
    /// CommonJS or ESM wrapper. This part is empty and is only useful for tree
    /// shaking and code splitting. The wrapper can't be inserted into the part
    /// because the wrapper contains other parts, which can't be represented by
    /// the current part system. Only wrapped files have one of these.
    wrapper_part_index: Index = Index.invalid,

    /// The index of the automatically-generated part used to handle entry point
    /// specific stuff. If a certain part is needed by the entry point, it's added
    /// as a dependency of this part. This is important for parts that are marked
    /// as removable when unused and that are not used by anything else. Only
    /// entry point files have one of these.
    entry_point_part_index: Index = Index.invalid,

    flags: Flags = {},

    pub const Flags = JSMetaFlags_;
}

pub union(enum) AdditionalFile {
    source_index: Index.Int,
    output_file: Index.Int,
}

pub enum EntryPointKind {
    none,
    user_specified,
    dynamic_import,
    html,

    fn outputKind(): jsc.API.BuildArtifact.OutputKind {
        return switch (_) {
            .user_specified => .@"entry-point",
            else => .chunk,
        };
    }

    inline fn isEntryPoint(): bool {
        return _ != .none;
    }

    inline fn isUserSpecifiedEntryPoint(): bool {
        return _ == .user_specified;
    }

    // TODO: delete
    inline fn isServerEntryPoint(): bool {
        return _ == .user_specified;
    }
}

pub struct EntryPoint {
    /// This may be an absolute path or a relative path. If absolute, it will
    /// eventually be turned into a relative path by computing the path relative
    /// to the "outbase" directory. Then this relative path will be joined onto
    /// the "outdir" directory to form the final output path for this entry point.
    output_path: bun.PathString = bun.PathString.empty,

    /// This is the source index of the entry point. This file must have a valid
    /// entry point kind (i.e. not "none").
    source_index: Index.Int = 0,

    /// Manually specified output paths are ignored when computing the default
    /// "outbase" directory, which is computed as the lowest common ancestor of
    /// all automatically generated output paths.
    output_path_was_auto_generated: bool = false,

    pub const List = MultiArrayList(EntryPoint);

    pub const Kind = EntryPointKind;
}

struct AstSourceIDMapping {
    id: Index.Int,
    source_index: Index.Int,
}

pub struct PartRange {
    source_index: Index = Index.invalid,
    part_index_begin: u32 = 0,
    part_index_end: u32 = 0,
}

@packed(u96) pub struct StableRef {
    stable_source_index: Index.Int,
    ref: Ref,

    pub static fn isLessThan(_: void, a: StableRef, b: StableRef): bool {
        return a.stable_source_index < b.stable_source_index ||
            (a.stable_source_index == b.stable_source_index && a.ref.innerIndex() < b.ref.innerIndex());
    }
}

pub enum ImportTrackerStatus {
    /// The imported file has no matching export
    no_match,

    /// The imported file has a matching export
    found,

    /// The imported file is CommonJS and has unknown exports
    cjs,

    /// The import is missing but there is a dynamic fallback object
    dynamic_fallback,

    /// The import is missing but there is a dynamic fallback object
    /// and the file was originally CommonJS.
    dynamic_fallback_interop_default,

    /// The import was treated as a CommonJS import but the file is known to have no exports
    cjs_without_exports,

    /// The imported file was disabled by mapping it to false in the "browser"
    /// field of package.json
    disabled,

    /// The imported file is external and has unknown exports
    external,

    /// This is a missing re-export in a TypeScript file, so it's probably a type
    probably_typescript_type,
}

pub struct ImportTracker {
    source_index: Index = Index.invalid,
    name_loc: Logger.Loc = Logger.Loc.Empty,
    import_ref: Ref = Ref.None,

    const Status = ImportTrackerStatus;

    pub const Iterator = ImportTrackerIterator_;
}

pub struct ImportTrackerIterator_ {
    status: ImportTracker.Status = ImportTracker.Status.no_match,
    value: ImportTracker = {},
    import_data: []ImportData = [],
    default_alias_of: Ref = Ref.None,
}

pub const PathTemplate = options.PathTemplate;

pub const Chunk = chunk_mod.Chunk;
pub const ChunkImport = chunk_mod.ChunkImport;

pub struct CrossChunkImportItem_ {
    export_alias: string = "",
    ref: Ref = Ref.None,

    pub const List = bun.BabyList(CrossChunkImportItem_);

    static fn lessThan(_: void, a: CrossChunkImportItem_, b: CrossChunkImportItem_): bool {
        return strings.order(a.export_alias, b.export_alias) == .lt;
    }
}

pub struct CrossChunkImport {
    chunk_index: Index.Int = 0,
    sorted_import_items: CrossChunkImportItem_.List = undefined,

    pub const Item = CrossChunkImportItem_;

    static fn lessThan(_: void, a: CrossChunkImport, b: CrossChunkImport): bool {
        return std.math.order(a.chunk_index, b.chunk_index) == .lt;
    }

    pub const List = std.array_list.Managed(CrossChunkImport);

    static fn sortedCrossChunkImports(
        list: *List,
        chunks: []Chunk,
        imports_from_other_chunks: *Chunk.ImportsFromOtherChunks,
    )! {
        let result = list.*;
        defer {
            list.* = result;
        }

        result.clearRetainingCapacity();
        result.ensureTotalCapacity(imports_from_other_chunks.count())?;

        const import_items_list = imports_from_other_chunks.values();
        const chunk_indices = imports_from_other_chunks.keys();
        let chunk_i: usize = 0;
        while (chunk_i < chunk_indices.len) : (chunk_i += 1) {
            const chunk_index = chunk_indices[chunk_i];
            const import_items = import_items_list[chunk_i];
            let chunk = &chunks[chunk_index];

            // Sort imports from a single chunk by alias for determinism
            const exports_to_other_chunks = &chunk.content.javascript.exports_to_other_chunks;
            // TODO: do we need to clone this array?
            for (*item of import_items.slice()) {
                item.export_alias = exports_to_other_chunks.get(item.ref).?;
                bun.assert(item.export_alias.len > 0);
            }
            const sort_ctx: void = undefined;
            std.sort.pdq(CrossChunkImport.Item, import_items.slice(), sort_ctx, CrossChunkImport.Item.lessThan);

            result.append(CrossChunkImport{
                chunk_index: chunk_index,
                sorted_import_items: import_items,
            }) catch unreachable;
        }

        const sort_ctx: void = undefined;
        std.sort.pdq(CrossChunkImport, result.items, sort_ctx, CrossChunkImport.lessThan);
    }
}

pub enum CompileResultDeclKind: u1 { declared, lexical }

pub struct CompileResultDeclInfo {
    pub const Kind = CompileResultDeclKind;
    name: []const u8,
    kind: Kind,
}

pub struct JavaScriptCompileResult {
    source_index: Index.Int,
    result: js_printer.PrintResult,
    /// Top-level declarations collected from converted statements during
    /// parallel printing. Used by postProcessJSChunk to populate ModuleInfo
    /// without re-scanning the original (unconverted) AST.
    decls: []const CompileResultDeclInfo = [],

    pub fn code(): []const u8 {
        return switch (_.result) {
            .result => |result| result.code,
            else => "",
        };
    }
}

pub struct CssCompileResult {
    result: bun.Maybe(string, anyerror),
    source_index: Index.Int,
    source_map: bun.SourceMap.Chunk? = null,
}

pub struct HtmlCompileResult {
    source_index: Index.Int,
    code: []const u8,
    /// Offsets are used for DevServer to inject resources without re-bundling
    script_injection_offset: u32,
}

const _empty_compile_result = CompileResult{
    javascript: JavaScriptCompileResult{
        source_index: 0,
        result: js_printer.PrintResult{
            result: {
                code: "",
            },
        },
    },
};

pub union(enum) CompileResult {
    pub const DeclInfo = CompileResultDeclInfo;

    javascript: JavaScriptCompileResult,
    css: CssCompileResult,
    html: HtmlCompileResult,

    pub const empty = _empty_compile_result;

    fn code(): []const u8 {
        return switch (_) {
            .javascript r => r.code(),
            .css c => switch (c.result) {
                .result v => v,
                .err => "",
            },
            .html c => c.code,
        };
    }

    fn sourceMapChunk(): SourceMap.Chunk? {
        return switch (_) {
            .javascript r => switch (r.result) {
                .result r2 => r2.source_map,
                else => null,
            },
            .css c => c.source_map,
            .html => null,
        };
    }

    fn sourceIndex(): Index.Int {
        return switch (_) {
            .javascript r => r.source_index,
            .css c => c.source_index,
            .html h => h.source_index,
        };
    }
}

pub struct CompileResultForSourceMap {
    source_map_chunk: SourceMap.Chunk,
    generated_offset: SourceMap.LineColumnOffset,
    source_index: u32,
}

pub struct ContentHasher {
    pub const Hash = std.hash.XxHash64;

    // xxhash64 outperforms Wyhash if the file is > 1KB or so
    hasher: Hash = .init(0),

    const log = bun.Output.scoped(.ContentHasher, .hidden);

    fn write(*_, bytes: []const u8) {
        log("HASH_UPDATE {d}:\n{s}\n----------\n", [ bytes.len, std.mem.sliceAsBytes(bytes) ]);
        _.hasher.update(std.mem.asBytes(&bytes.len));
        _.hasher.update(bytes);
    }

    static fn run(bytes: []const u8): u64 {
        let hasher = ContentHasher{};
        hasher.write(bytes);
        return hasher.digest();
    }

    fn writeInts(*_, i: []const u32) {
        log("HASH_UPDATE: {any}\n", [ i]);
        _.hasher.update(std.mem.sliceAsBytes(i));
    }

    fn digest(*_): u64 {
        return _.hasher.final();
    }
}

// non-allocating
// meant to be fast but not 100% thorough
// users can correctly put in a trailing slash if they want
// this is just being nice
pub fn cheapPrefixNormalizer(prefix: []const u8, suffix: []const u8): [2]string {
    if (prefix.len == 0) {
        const suffix_no_slash = bun.strings.removeLeadingDotSlash(suffix);
        return { 
            if (strings.hasPrefixComptime(suffix_no_slash, "../")) "" else "./",
            suffix_no_slash,
        };
    }

    // There are a few cases here we want to handle:
    // ["https://example.com/", "/out.js"]  => "https://example.com/out.js"
    // ["/foo/", "/bar.js"] => "/foo/bar.js"
    if (strings.endsWithChar(prefix, '/') || (Environment.isWindows && strings.endsWithChar(prefix, '\\'))) {
        if (strings.startsWithChar(suffix, '/') || (Environment.isWindows && strings.startsWithChar(suffix, '\\'))) {
            return { 
                prefix[0..prefix.len],
                suffix[1..suffix.len],
            };
        }

        // It gets really complicated if we try to deal with URLs more than this
        // These would be ideal:
        // - example.com + ./out.js => example.com/out.js
        // - example.com/foo + ./out.js => example.com/fooout.js
        // - example.com/bar/ + ./out.js => example.com/bar/out.js
        // But it's not worth the complexity to handle these cases right now.
    }

    return { 
        prefix,
        bun.strings.removeLeadingDotSlash(suffix),
    };
}

fn getRedirectId(id: u32): u32? {
    if (id == std.math.maxInt(u32)) {
        return null;
    }
    return id;
}

pub fn targetFromHashbang(buffer: []const u8): options.Target? {
    if (buffer.len > "#!/usr/bin/env bun".len) {
        if (strings.hasPrefixComptime(buffer, "#!/usr/bin/env bun")) {
            switch (buffer["#!/usr/bin/env bun".len]) {
                '\n', ' ' => return options.Target.bun,
                else => {},
            }
        }
    }
    return null;
}

pub const AstBuilder = ast_builder_mod.AstBuilder;

pub struct CssEntryPointMeta {
    /// When this is true, a stub file is added to the Server's IncrementalGraph
    imported_on_server: bool,
}

/// The lifetime of this structure is tied to the bundler's arena
pub struct DevServerInput {
    css_entry_points: AutoArrayHashMapUnmanaged(Index, CssEntryPointMeta),
}

/// The lifetime of this structure is tied to the bundler's arena
pub struct DevServerOutput {
    chunks: []Chunk,
    css_file_list: AutoArrayHashMapUnmanaged(Index, CssEntryPointMeta),
    html_files: AutoArrayHashMapUnmanaged(Index, void),

    static fn jsPseudoChunk(out: *const DevServerOutput): *Chunk {
        return &out.chunks[0];
    }

    static fn cssChunks(out: *const DevServerOutput): []Chunk {
        return out.chunks[1..][0..out.css_file_list.count()];
    }

    static fn htmlChunks(out: *const DevServerOutput): []Chunk {
        return out.chunks[1 + out.css_file_list.count() ..][0..out.html_files.count()];
    }
}

pub fn generateUniqueKey(): u64 {
    const key = std.crypto.random.int(u64) & @as(u64, 0x0FFFFFFF_FFFFFFFF);
    // without this check, putting unique_key in an object key would
    // sometimes get converted to an identifier. ensuring it starts
    // with a number forces that optimization off.
    if (Environment.isDebug) {
        let buf: [16]u8 = undefined;
        const hex = std.fmt.bufPrint(&buf, "{f}", [ bun.fmt.hexIntLower(key)]) catch
            unreachable;
        switch (hex[0]) {
            '0'..='9' => {},
            else => Output.panic("unique key is a valid identifier: {s}", [ hex]),
        }
    }
    return key;
}

pub const ExternalFreeCallback = @typeInfo(@FieldType(CacheEntry.ExternalFreeFunction, "function")).optional.child;

pub struct ExternalFreeFunctionAllocator {
    free_callback: ExternalFreeCallback,
    context: *!,

    const vtable: std.mem.Allocator.VTable = {
        alloc: &alloc,
        free: &free,
        resize: &std.mem.Allocator.noResize,
        remap: &std.mem.Allocator.noRemap,
    };

    static fn create(free_callback: ExternalFreeCallback, context: *!): std.mem.Allocator {
        const vt = &ExternalFreeFunctionAllocator.vtable;
        return {
            ptr: bun.create(bun.default_allocator, ExternalFreeFunctionAllocator, {
                free_callback: free_callback,
                context: context,
            }),
            vtable: vt,
        };
    }

    static fn alloc(_: *!, _: usize, _: std.mem.Alignment, _: usize): [*]u8? {
        return null;
    }

    static fn free(ext_free_function: *!, _: []u8, _: std.mem.Alignment, _: usize) {
        const info: *ExternalFreeFunctionAllocator = unsafe { @ptrCast(@alignCast(ext_free_function)) };
        const cb = if (comptime @typeInfo(@typeInfo(@TypeOf(info.free_callback)).pointer.child) == .pointer) info.free_callback.* else info.free_callback;
        @call(.auto, cb, .{ info.context });
        unsafe { bun.default_allocator.destroy(info); }
    }
}

/// The loader of a file that begins with `#!/usr/bin/env node` or `#!/usr/local/bin/bun run`.
pub fn loaderFromHashbang(path: []const u8): options.Loader? {
    let buffer: [256]u8 = undefined;
    let file = std.fs.cwd().openFile(path, {}) catch return null;
    defer file.close();
    const n = file.read(&buffer) catch return null;
    let start = strings.withoutUTF8BOM(buffer[0..n]);
    if (!strings.hasPrefixComptime(start, "#!")) return null;
    start = start[2..];
    const line_len = strings.indexOfChar(start, '\n') ?? start.len;
    const first_line = start[0..line_len];
    let it = std.mem.tokenizeAny(u8, first_line, " \t\r");
    while (word := it.next()) {
        const base = std.fs.path.basename(word);
        if (strings.eqlComptime(base, "node") || strings.eqlComptime(base, "nodejs")) {
            return .js;
        }
        if (strings.eqlComptime(base, "bun")) {
            return .tsx;
        }
    }
    return null;
}

/// Returns true if `allocator` definitely has a valid `.ptr`.
/// May return false even if `.ptr` is valid.
///
/// This function should check whether `allocator` matches any internal allocator types known to
/// have valid pointers. Allocators defined outside of this file, like `std.heap.ArenaAllocator`,
/// don't need to be checked.
pub fn allocatorHasPointer(allocator: std.mem.Allocator): bool {
    return allocator.vtable == &ExternalFreeFunctionAllocator.vtable;
}

import lex from "../js_parser/lexer.zig";
import Logger from "../logger/logger.zig";
pub const Part = js_ast.Part;
import js_printer from "../js_printer/js_printer.zig";
pub const js_ast = bun.ast;
import linker from "./linker.zig";
pub const SourceMap = bun.SourceMap;
pub const StringJoiner = bun.StringJoiner;
pub const base64 = bun.base64;
pub const Ref = bun.ast.Ref;
pub const ThreadLocalArena = bun.allocators.MimallocArena;
pub const BabyList = bun.collections.BabyList;
import Fs from "../resolver/fs.zig";
pub const api = bun.schema.api;
import _resolver from "../resolver/resolver.zig";
pub const ImportRecord = bun.ImportRecord;
pub const ImportKind = bun.ImportKind;
pub const allocators = bun.allocators;
import resolve_path from "../paths/resolve_path.zig";
import runtime from "../js_parser/runtime.zig";
import Timer from "../perf/system_timer.zig";
pub const OOM = bun.OOM;

import HTMLScanner from "./HTMLScanner.zig";
pub const isPackagePath = _resolver.isPackagePath;
import NodeFallbackModules from "../resolver/node_fallbacks.zig";
pub const CacheEntry = cache_mod.Fs.Entry;
pub const URL = url_mod.URL;
pub const Resolver = _resolver.Resolver;
pub const TOML = bun.interchange.toml.TOML;
pub const Dependency = js_ast.Dependency;
pub const JSAst = js_ast.BundledAst;
pub const Loader = options.Loader;
pub const Index = bun.ast.Index;
pub const Symbol = js_ast.Symbol;
pub const EventLoop = bun.jsc.AnyEventLoop;
pub const MultiArrayList = bun.MultiArrayList;
pub const Stmt = js_ast.Stmt;
pub const Expr = js_ast.Expr;
pub const E = js_ast.E;
pub const S = js_ast.S;
pub const G = js_ast.G;
pub const B = js_ast.B;
pub const Binding = js_ast.Binding;
pub const AutoBitSet = bun.bit_set.AutoBitSet;
pub const renamer = bun.renamer;
pub const StableSymbolCount = renamer.StableSymbolCount;
pub const MinifyRenamer = renamer.MinifyRenamer;
pub const Scope = js_ast.Scope;
pub const jsc = bun.jsc;
pub const debugTreeShake = Output.scoped(.TreeShake, .hidden);
pub const debugPartRanges = Output.scoped(.PartRanges, .hidden);
pub const BitSet = bun.bit_set.DynamicBitSetUnmanaged;
pub const Async = bun.Async;
pub const Loc = Logger.Loc;
pub const bake = bun.bake;
pub const lol = bun.LOLHTML;
pub const DataURL = _resolver.DataURL;
import IndexStringMap from "./IndexStringMap.zig";
pub const DeferredBatchTask = deferred_batch_task_mod.DeferredBatchTask;
pub const ThreadPool = thread_pool_mod.ThreadPool;
pub const ParseTask = parse_task_mod.ParseTask;
pub const LinkerContext = linker_context_mod.LinkerContext;
pub const LinkerGraph = linker_graph_mod.LinkerGraph;
import Graph from "./Graph.zig";
import cache_mod from "./cache.zig";
import js_bundle_completion_mod from "../bundler_jsc/JSBundleCompletionTask.zig";
import bundle_thread_mod from "./BundleThread.zig";
import server_component_parse_task_mod from "./ServerComponentParseTask.zig";
import chunk_mod from "./Chunk.zig";
import ast_builder_mod from "./AstBuilder.zig";
import url_mod from "../url/url.zig";
import deferred_batch_task_mod from "./DeferredBatchTask.zig";
import thread_pool_mod from "./ThreadPool.zig";
import parse_task_mod from "./ParseTask.zig";
import linker_context_mod from "./LinkerContext.zig";
import linker_graph_mod from "./LinkerGraph.zig";


// C++ binding for lazy metafile getter (defined in BundlerMetafile.cpp)
// Uses jsc.conv (SYSV_ABI on Windows x64) for proper calling convention
// Sets up metafile object with { json: <lazy parsed>, markdown?: string }

import options from "./options.zig";

import bun from "bun";
const Environment = bun.Environment;
const FeatureFlags = bun.FeatureFlags;
const Output = bun.Output;
const ThreadPoolLib = bun.ThreadPool;
const Transpiler = bun.Transpiler;
const default_allocator = bun.default_allocator;
const strings = bun.strings;
