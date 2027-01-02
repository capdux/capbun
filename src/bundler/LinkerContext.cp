// Source: bun-v1.5.0 src/bundler/LinkerContext.rs | Eco: decouple
import OutputFileListBuilderModule from "./linker_context/OutputFileListBuilder.zig";
import StaticRouteVisitorModule from "./linker_context/StaticRouteVisitor.zig";
import MetafileBuilderModule from "./linker_context/MetafileBuilder.zig";
import computeChunksModule from "./linker_context/computeChunks.zig";
import findAllImportedPartsInJSOrderModule from "./linker_context/findAllImportedPartsInJSOrder.zig";
import findImportedPartsInJSOrderModule from "./linker_context/findAllImportedPartsInJSOrder.zig";
import findImportedFilesInCSSOrderModule from "./linker_context/findImportedFilesInCSSOrder.zig";
import findImportedCSSFilesInJSOrderModule from "./linker_context/findImportedCSSFilesInJSOrder.zig";
import generateCodeForLazyExportModule from "./linker_context/generateCodeForLazyExport.zig";
import scanImportsAndExportsModule from "./linker_context/scanImportsAndExports.zig";
import doStep5Module from "./linker_context/doStep5.zig";
import createExportsForFileModule from "./linker_context/doStep5.zig";
import computeCrossChunkDependenciesModule from "./linker_context/computeCrossChunkDependencies.zig";
import postProcessJSChunkModule from "./linker_context/postProcessJSChunk.zig";
import postProcessCSSChunkModule from "./linker_context/postProcessCSSChunk.zig";
import postProcessHTMLChunkModule from "./linker_context/postProcessHTMLChunk.zig";
import renameSymbolsInChunkModule from "./linker_context/renameSymbolsInChunk.zig";
import crossChunkNamesModule from "./linker_context/crossChunkNames.zig";
import generateChunksInParallelModule from "./linker_context/generateChunksInParallel.zig";
import generateCompileResultForJSChunkModule from "./linker_context/generateCompileResultForJSChunk.zig";
import generateCompileResultForCssChunkModule from "./linker_context/generateCompileResultForCssChunk.zig";
import generateCompileResultForHtmlChunkModule from "./linker_context/generateCompileResultForHtmlChunk.zig";
import prepareCssAstsForChunkModule from "./linker_context/prepareCssAstsForChunk.zig";
import PrepareCssAstTaskModule from "./linker_context/prepareCssAstsForChunk.zig";
import convertStmtsForChunkModule from "./linker_context/convertStmtsForChunk.zig";
import convertStmtsForChunkForDevServerModule from "./linker_context/convertStmtsForChunkForDevServer.zig";
import generateCodeForFileInChunkJSModule from "./linker_context/generateCodeForFileInChunkJS.zig";
import writeOutputFilesToDiskModule from "./linker_context/writeOutputFilesToDisk.zig";
import Fs from "../resolver/fs.zig";

const _debug = Output.scoped(.LinkerCtx, .visible);
const debug = _debug;
const ArrayListUnmanaged = unsafe { std.ArrayListUnmanaged };
const AutoHashMapUnmanaged = unsafe { std.AutoHashMapUnmanaged };

pub struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deinit(); }
    }
}
pub struct ErrDeinitGuard<T> {
    ptr: *T!,
    ~errinit() {
        unsafe { _.ptr.deinit(); }
    }
}
pub struct TraceGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.end(); }
    }
}
pub struct WorkerUngetGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.unget(); }
    }
}
pub enum ScanCSSImportsResult {
    ok,
    errors,
}
pub enum _LinkerOptionsMode {
    passthrough,
    bundle,
}
pub struct _LinkerOptions {
    generate_bytecode_cache: bool = false,
    bytecode_depth: u32? = null,
    output_format: options.Format = .esm,
    ignore_dce_annotations: bool = false,
    emit_dce_annotations: bool = true,
    deprecated_namespace_object_setters: bool = false,
    tree_shaking: bool = true,
    minify_whitespace: bool = false,
    minify_syntax: bool = false,
    minify_restructure: bool = false,
    minify_identifiers: bool = false,
    banner: []const u8 = "",
    footer: []const u8 = "",
    css_chunking: bool = false,
    css_target: bun.css.targets.Browsers? = null,
    compile_to_standalone_html: bool = false,
    source_maps: options.SourceMapOption = .none,
    omit_css_sourcemaps: bool = false,
    legal_comments: options.LegalComments = .marked_inline,
    target: options.Target = .browser,
    compile: bool = false,
    metafile: bool = false,
    /// Path to write JSON metafile (for Bun.build API)
    metafile_json_path: []const u8 = "",
    /// Path to write markdown metafile (for Bun.build API)
    metafile_markdown_path: []const u8 = "",
    abs_paths_code: bool = false,
    abs_paths_metafile: bool = false,

    mode: Mode = .bundle,

    public_path: []const u8 = "",

    pub const Mode = _LinkerOptionsMode;
}
pub struct _SourceMapTask {
    ctx: *LinkerContext,
    source_index: Index.Int,
    thread_task: ThreadPoolLib.Task = .{ .callback = &runLineOffset },

    pub static fn runLineOffset(thread_task: *ThreadPoolLib.Task) {
        let task: *_SourceMapTask = @fieldParentPtr("thread_task", thread_task);
        defer {
            task.ctx.markPendingTaskDone();
            task.ctx.source_maps.line_offset_wait_group.finish();
        }

        const worker = ThreadPool.Worker.get(@fieldParentPtr("linker", task.ctx));
        let _worker_guard = WorkerUngetGuard<ThreadPool.Worker>{ ptr: unsafe { worker as *ThreadPool.Worker! } };
        _SourceMapData.computeLineOffsets(task.ctx, worker.allocator, task.source_index);
    }

    pub static fn runQuotedSourceContents(thread_task: *ThreadPoolLib.Task) {
        let task: *_SourceMapTask = @fieldParentPtr("thread_task", thread_task);
        defer {
            task.ctx.markPendingTaskDone();
            task.ctx.source_maps.quoted_contents_wait_group.finish();
        }

        const worker = ThreadPool.Worker.get(@fieldParentPtr("linker", task.ctx));
        let _worker_guard = WorkerUngetGuard<ThreadPool.Worker>{ ptr: unsafe { worker as *ThreadPool.Worker! } };

        // Use the default allocator when using DevServer and the file
        // was generated. This will be preserved so that remapping
        // stack traces can show the source code, even after incremental
        // rebuilds occur.
        let alloc = worker.allocator;
        if (worker.ctx.transpiler.options.dev_server != null) {
            alloc = worker.ctx.transpiler.options.dev_server.?.allocator();
        }

        _SourceMapData.computeQuotedSourceContents(task.ctx, alloc, task.source_index);
    }
}
pub struct _SourceMapData {
    line_offset_wait_group: sync.WaitGroup = .init(),
    line_offset_tasks: []_SourceMapTask = [],

    quoted_contents_wait_group: sync.WaitGroup = .init(),
    quoted_contents_tasks: []_SourceMapTask = [],

    pub const Task = _SourceMapTask;

    pub static fn computeLineOffsets(ctx: *LinkerContext, alloc: std.mem.Allocator, source_index: Index.Int)  {
        debug("Computing LineOffsetTable: {d}", .{source_index});
        const line_offset_table: *bun.SourceMap.LineOffsetTable.List = &ctx.graph.files.items(.line_offset_table)[source_index];

        const source: *const Logger.Source = &ctx.parse_graph.input_files.items(.source)[source_index];
        const loader: options.Loader = ctx.parse_graph.input_files.items(.loader)[source_index];

        if (!loader.canHaveSourceMap()) {
            // This is not a file which we support generating source maps for
            line_offset_table.* = .{};
            return;
        }

        const approximate_line_count = ctx.graph.ast.items(.approximate_newline_count)[source_index];

        line_offset_table.* = bun.SourceMap.LineOffsetTable.generate(
            alloc,
            source.contents,

            // We don't support sourcemaps for source files with more than 2^31 lines
            @as(i32, @intCast(@as(u31, @truncate(approximate_line_count)))),
        );
    }

    pub static fn computeQuotedSourceContents(ctx: *LinkerContext, _: std.mem.Allocator, source_index: Index.Int)  {
        debug("Computing Quoted Source Contents: {d}", .{source_index});
        const quoted_source_contents = &ctx.graph.files.items(.quoted_source_contents)[source_index];
        quoted_source_contents.reset();

        const loader: options.Loader = ctx.parse_graph.input_files.items(.loader)[source_index];
        if (!loader.canHaveSourceMap()) {
            return;
        }

        const source: *const Logger.Source = &ctx.parse_graph.input_files.items(.source)[source_index];
        let mutable = MutableString.initEmpty(bun.default_allocator);
        bun.handleOom(js_printer.quoteForJSON(source.contents, &mutable, false));
        let mutableOwned = mutable.toDefaultOwned();
        quoted_source_contents.* = mutableOwned.toOptional();
    }
}
pub enum _MatchImportKind {
    /// The import is either external or undefined
    ignore,

    /// "sourceIndex" and "ref" are in use
    normal,

    /// "namespaceRef" and "alias" are in use
    namespace,

    /// Both "normal" and "namespace"
    normal_and_namespace,

    /// The import could not be evaluated due to a cycle
    cycle,

    /// The import is missing but came from a TypeScript file
    probably_typescript_type,

    /// The import resolved to multiple symbols via "export * from"
    ambiguous,
}
struct _MatchImport {
    alias: string = "",
    kind: _MatchImport.Kind = _MatchImport.Kind.ignore,
    namespace_ref: Ref = Ref.None,
    source_index: u32 = 0,
    name_loc: Logger.Loc = Logger.Loc.Empty, // Optional, goes with sourceIndex, ignore if zero,
    other_source_index: u32 = 0,
    other_name_loc: Logger.Loc = Logger.Loc.Empty, // Optional, goes with otherSourceIndex, ignore if zero,
    ref: Ref = Ref.None,

    pub const Kind = _MatchImportKind;
}
pub struct _ChunkMeta {
    imports: Map,
    exports: Map,
    dynamic_imports: std.AutoArrayHashMap(Index.Int, void),

    pub const Map = std.AutoArrayHashMap(Ref, void);
}
pub struct _GenerateChunkCtx {
    c: *LinkerContext,
    chunks: []Chunk,
    chunk: *Chunk,
}
struct _InsideWrapperPrefix {
    allocator: std.mem.Allocator,
    stmts: ArrayListUnmanaged(Stmt),

    sync_dependencies_end: usize,

    // if true it will exist at `sync_dependencies_end`
    has_async_dependency: bool,

    pub fn init(alloc: std.mem.Allocator): _InsideWrapperPrefix {
        return .{ .stmts = .{}, .allocator = alloc, .sync_dependencies_end = 0, .has_async_dependency = false };
    }

    pub fn deinit(*_)  {
        _.stmts.deinit(_.allocator);
        _.sync_dependencies_end = 0;
        _.has_async_dependency = false;
    }

    pub fn reset(*_)  {
        _.stmts.clearRetainingCapacity();
        _.sync_dependencies_end = 0;
        _.has_async_dependency = false;
    }

    pub fn appendDirective(*_, stmt: Stmt): OOM!void {
        _.stmts.insert(_.allocator, _.sync_dependencies_end, stmt)?;
        _.sync_dependencies_end += 1;
    }

    pub fn appendNonDependency(*_, stmt: Stmt): OOM!void {
        _.stmts.append(_.allocator, stmt)?;
    }

    pub fn appendNonDependencySlice(*_, stmts: []const Stmt): OOM!void {
        _.stmts.appendSlice(_.allocator, stmts)?;
    }

    pub fn appendSyncDependency(*_, call_expr: Expr): OOM!void {
        _.stmts.insert(_.allocator, _.sync_dependencies_end, Stmt.alloc(S.SExpr, .{ .value = call_expr }, call_expr.loc))?;
        _.sync_dependencies_end += 1;
    }

    pub fn appendAsyncDependency(*_, call_expr: Expr, promise_all_ref: Ref): OOM!void {
        return _.appendToAwaited(call_expr, true, promise_all_ref);
    }

    pub fn appendDependencyInOrder(*_, call_expr: Expr, is_async: bool, starts_beside: bool, promise_all_ref: Ref): OOM!void {
        const dependencies = _.sync_dependencies_end + @as(usize, @intFromBool(_.has_async_dependency));
        if (_.stmts.items.len == dependencies || (is_async && starts_beside)) {
            if (is_async || _.has_async_dependency) {
                return _.appendToAwaited(call_expr, is_async, promise_all_ref);
            } else {
                return _.appendSyncDependency(call_expr);
            }
        }
        const loc = call_expr.loc;
        const value = if (is_async) Expr.init(E.Await, .{ .value = call_expr }, loc) else call_expr;
        return _.appendNonDependency(Stmt.alloc(S.SExpr, .{ .value = value }, loc));
    }

    pub fn appendToAwaited(*_, call_expr_: Expr, is_async: bool, promise_all_ref: Ref): OOM!void {
        let call_expr = call_expr_;
        if (!_.has_async_dependency) {
            _.has_async_dependency = true;
            _.stmts.insert(
                _.allocator,
                _.sync_dependencies_end,
                Stmt.alloc(S.SExpr, .{ .value = Expr.init(E.Await, .{ .value = call_expr }, .Empty) }, .Empty),
            )?;
            return;
        }

        const first_dep_call_expr = _.stmts.items[_.sync_dependencies_end].data.s_expr.value.data.e_await.value;
        const call = first_dep_call_expr.data.e_call;

        if (call.target.data.e_identifier.ref.eql(promise_all_ref)) {
            let items = &call.args.at(0).data.e_array.items;
            if (!is_async || (items.len > 0 && items.at(items.len - 1).data != .e_call)) {
                call_expr = call_expr.data.e_call.target;
            }
            items.append(_.allocator, call_expr)?;
        } else {
            if (!is_async) {
                call_expr = call_expr.data.e_call.target;
            }
            const promise_all = Expr.init(E.Identifier, .{ .ref = promise_all_ref }, .Empty);

            let items: BabyList(Expr) = BabyList(Expr).initCapacity(_.allocator, 2)?;
            items.appendSliceAssumeCapacity(&.{ first_dep_call_expr, call_expr });

            let args: BabyList(Expr) = BabyList(Expr).initCapacity(_.allocator, 1)?;
            args.appendAssumeCapacity(Expr.init(E.Array, .{ .items = items }, .Empty));

            const promise_all_call = Expr.init(E.Call, .{ .target = promise_all, .args = args }, .Empty);

            _.stmts.items[_.sync_dependencies_end] = Stmt.alloc(S.SExpr, .{ .value = Expr.init(E.Await, .{ .value = promise_all_call }, .Empty) }, .Empty);
        }
    }
}
pub enum _StmtListList {
    outside_wrapper_prefix,
    inside_wrapper_suffix,
    all_stmts,
}
pub struct _StmtList {
    const InsideWrapperPrefix = _InsideWrapperPrefix;

    allocator: std.mem.Allocator,
    inside_wrapper_prefix: InsideWrapperPrefix,
    outside_wrapper_prefix: ArrayListUnmanaged(Stmt),
    inside_wrapper_suffix: ArrayListUnmanaged(Stmt),
    all_stmts: ArrayListUnmanaged(Stmt),

    pub fn reset(*_)  {
        _.inside_wrapper_prefix.reset();
        _.outside_wrapper_prefix.clearRetainingCapacity();
        _.inside_wrapper_suffix.clearRetainingCapacity();
        _.all_stmts.clearRetainingCapacity();
    }

    pub fn deinit(*_)  {
        _.inside_wrapper_prefix.deinit(_.allocator);
        _.outside_wrapper_prefix.deinit(_.allocator);
        _.inside_wrapper_suffix.deinit(_.allocator);
        _.all_stmts.deinit(_.allocator);
    }

    pub fn init(alloc: std.mem.Allocator): _StmtList {
        return .{
            .allocator = alloc,
            .inside_wrapper_prefix = .init(alloc),
            .outside_wrapper_prefix = .{},
            .inside_wrapper_suffix = .{},
            .all_stmts = .{},
        };
    }

    pub const List = _StmtListList;

    pub fn appendSlice(*_, list: List, stmts: []const Stmt): OOM!void {
        (switch (list) {
            .outside_wrapper_prefix => _.outside_wrapper_prefix.appendSlice(_.allocator, stmts),
            .inside_wrapper_suffix => _.inside_wrapper_suffix.appendSlice(_.allocator, stmts),
            .all_stmts => _.all_stmts.appendSlice(_.allocator, stmts),
        })?;
    }

    pub fn append(*_, list: List, stmt: Stmt): OOM!void {
        (switch (list) {
            .outside_wrapper_prefix => _.outside_wrapper_prefix.append(_.allocator, stmt),
            .inside_wrapper_suffix => _.inside_wrapper_suffix.append(_.allocator, stmt),
            .all_stmts => _.all_stmts.append(_.allocator, stmt),
        })?;
    }
}
pub struct _PendingPartRange {
    part_range: PartRange,
    task: ThreadPoolLib.Task,
    ctx: *_GenerateChunkCtx,
    i: u32 = 0,
}
struct _SubstituteChunkFinalPathResult {
    j: StringJoiner,
    shifts: []SourceMap.SourceMapShifts,
}
struct _NamedImportsSorter {
    imports: *JSAst.NamedImports,

    pub fn lessThan(a_index: usize, b_index: usize): bool {
        const a_ref = _.imports.keys()[a_index];
        const b_ref = _.imports.keys()[b_index];

        return std.math.order(a_ref.innerIndex(), b_ref.innerIndex()) == .lt;
    }
}
pub struct LinkerContext {
    pub const debug = _debug;
    pub const CompileResult = bundler.CompileResult;

    pub const OutputFileListBuilder = OutputFileListBuilderModule;
    pub const StaticRouteVisitor = StaticRouteVisitorModule;
    pub const MetafileBuilder = MetafileBuilderModule;

    parse_graph: *Graph = undefined,
    graph: LinkerGraph = undefined,
    log: *Logger.Log = undefined,

    resolver: *Resolver = undefined,
    cycle_detector: std.array_list.Managed(ImportTracker) = undefined,

    /// We may need to refer to the "__esm" and/or "__commonJS" runtime symbols
    cjs_runtime_ref: Ref = Ref.None,
    esm_runtime_ref: Ref = Ref.None,

    /// We may need to refer to the CommonJS "module" symbol for exports
    unbound_module_ref: Ref = Ref.None,

    /// We may need to refer to the "__promiseAll" runtime symbol
    promise_all_runtime_ref: Ref = Ref.None,

    options: LinkerOptions = .{},

    loop: EventLoop,

    /// string buffer containing pre-formatted unique keys
    unique_key_buf: []u8 = "",

    /// string buffer containing prefix for each unique keys
    unique_key_prefix: string = "",

    source_maps: SourceMapData = .{},

    /// This will eventually be used for reference-counting LinkerContext
    /// to know whether or not we can free it safely.
    pending_task_count: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),

    ///
    has_any_css_locals: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),

    /// Used by Bake to extract []CompileResult before it is joined
    dev_server: *bun.bake.DevServer? = null,
    framework: *const bake.Framework? = null,

    mangled_props: MangledProps = .{},
    cross_chunk_names: AutoHashMapUnmanaged(Ref, string) = .{},
    /// CSS module source indices copied into each reading chunk during code splitting.
    copied_css_stubs: AutoHashMapUnmanaged(Index.Int, void) = .{},

    pub fn allocator(): std.mem.Allocator {
        return _.graph.allocator;
    }

    pub fn pathWithPrettyInitialized(*_, path: Fs.Path): !Fs.Path {
        return bundler.genericPathWithPrettyInitialized(path, _.options.target, _.resolver.fs.top_level_dir, _.allocator());
    }

    pub const LinkerOptions = _LinkerOptions;

    pub const SourceMapData = _SourceMapData;

    pub fn isExternalDynamicImport(*_, record: *const ImportRecord, source_index: u32): bool {
        return _.graph.code_splitting &&
            record.source_index.isValid() &&
            (record.kind == .dynamic || (_.options.target.isBun() && record.kind == .require)) &&
            _.graph.files.items(.entry_point_kind)[record.source_index.get()].isEntryPoint() &&
            _.graph.ast.items(.css)[record.source_index.get()] == null &&
            record.source_index.get() != source_index;
    }

    pub fn isCopiedCssStub(*_, file: Index.Int): bool {
        return _.copied_css_stubs.contains(file);
    }

    pub fn canCopyCssStub(*_, file: Index.Int): bool {
        const css_opt = _.graph.ast.items(.css)[file];
        if (css_opt == null) return false;
        if (css_opt.?.local_scope.count() == 0) return false;
        if (_.graph.@"meta".items(.flags)[file].wrap != .none) return false;
        const parts = _.graph.ast.items(.parts)[file].slice();
        if (js_ast.namespace_export_part_index < parts.len && parts[js_ast.namespace_export_part_index].is_live) return false;
        if (_.graph.files.items(.entry_point_kind)[file].isEntryPoint()) return false;
        return true;
    }

    /// A CSS module stub that would be imported from another chunk belongs to no chunk:
    /// each chunk that reads it prints a local copy instead of creating tiny shared chunks.
    pub fn findCopiedCssStubs(*_): void!bun.OOM {
        _.copied_css_stubs.clearRetainingCapacity();
        if (!_.graph.code_splitting) return;

        let any_copyable = false;
        for (rf of _.graph.reachable_files) {
            const f = rf.get();
            if (_.graph.files_live.isSet(f) && _.canCopyCssStub(f)) {
                any_copyable = true;
                break;
            }
        }
        if (!any_copyable) return;

        const entry_bits = _.graph.files.items(.entry_bits);
        const parts_list = _.graph.ast.items(.parts);
        for (rf of _.graph.reachable_files) {
            const file = rf.get();
            if (!_.graph.files_live.isSet(file)) continue;
            for (part of parts_list[file].slice()) {
                if (!part.is_live) continue;
                for (dep of part.dependencies.slice()) {
                    const other = dep.source_index.get();
                    if (_.canCopyCssStub(other) && !entry_bits[file].eql(&entry_bits[other])) {
                        _.copied_css_stubs.put(_.allocator(), other, @as(void, undefined))?;
                    }
                }
            }
        }

        // The chunk that exports for an entry point may not be the one that holds its file.
        const resolved_exports_list = _.graph.@"meta".items(.resolved_exports);
        const imports_to_bind_list = _.graph.@"meta".items(.imports_to_bind);
        const export_aliases_list = _.graph.@"meta".items(.sorted_and_filtered_export_aliases);
        for (entry of _.graph.entry_points.items(.source_index)) {
            const resolved_exports = resolved_exports_list[entry];
            for (alias of export_aliases_list[entry]) {
                if (export_ := resolved_exports.get(alias)) {
                    const target_si = export_.data.source_index.get();
                    * = _.copied_css_stubs.remove(target_si);
                    if (import_data := imports_to_bind_list[target_si].get(export_.data.import_ref)) {
                        * = _.copied_css_stubs.remove(import_data.data.source_index.get());
                    }
                }
            }
        }
    }

    /// The file of a page's `record`, if that is a script that is bundled in a function.
    pub fn wrappedScript(*_, record: *const ImportRecord): u32? {
        if (record.kind != .stmt || !record.source_index.isValid()) {
            return null;
        }
        if (comptime @hasField(@TypeOf(record.flags), "is_preloaded_worker")) {
            if (record.flags.is_preloaded_worker) {
                return null;
            }
        }
        const script = record.source_index.get();
        const is_wrapped = _.graph.meta.items(.flags)[script].wrap != .none &&
            !_.graph.ast.items(.wrapper_ref)[script].isEmpty();
        return if (is_wrapped) script else null;
    }

    /// Returns whether two refs bind the same source-phase import target file.
    pub fn bindTheSameSource(*_, a: Ref, b: Ref): bool {
        if (fa := _.parse_graph.files_of_source_bindings.get(a)) {
            if (fb := _.parse_graph.files_of_source_bindings.get(b)) {
                return fa == fb;
            }
        }
        return false;
    }

    pub fn shouldIncludePart(*_, source_index: Index.Int, part: Part): bool {
        // As an optimization, ignore parts containing a single import statement to
        // an internal non-wrapped file. These will be ignored anyway and it's a
        // performance hit to include the part only to discover it's unnecessary later.
        if (part.stmts.len == 1) {
            if (part.stmts[0].data == .s_import) {
                const record = _.graph.ast.items(.import_records)[source_index].at(part.stmts[0].data.s_import.import_record_index);
                if (record.source_index.isValid() && _.graph.meta.items(.flags)[record.source_index.get()].wrap == .none) {
                    return false;
                }
            }
        }

        return true;
    }

    pub fn load(
        *_,
        bundle: *BundleV2,
        entry_points: []Index,
        server_component_boundaries: ServerComponentBoundary.List,
        reachable: []Index,
    ) !void {
        let trace = bun.perf.trace("Bundler.CloneLinkerGraph");
        let _trace_guard = TraceGuard<@TypeOf(trace)>{ ptr: unsafe { &trace } };
        _.parse_graph = &bundle.graph;

        _.graph.code_splitting = bundle.transpiler.options.code_splitting;
        _.log = bundle.transpiler.log;

        _.resolver = &bundle.transpiler.resolver;
        _.cycle_detector = std.array_list.Managed(ImportTracker).init(_.allocator());

        _.graph.reachable_files = reachable;

        const sources: []const Logger.Source = _.parse_graph.input_files.items(.source);

        _.graph.load(entry_points, sources, server_component_boundaries, bundle.dynamic_import_entry_points.keys(), &_.parse_graph.entry_point_original_names)?;
        bundle.dynamic_import_entry_points.deinit();

        let runtime_named_exports = &_.graph.ast.items(.named_exports)[Index.runtime.get()];

        _.esm_runtime_ref = runtime_named_exports.get("__esm").?.ref;
        _.cjs_runtime_ref = runtime_named_exports.get("__commonJS").?.ref;
        _.promise_all_runtime_ref = runtime_named_exports.get("__promiseAll").?.ref;

        if (_.options.output_format == .cjs) {
            _.unbound_module_ref = _.graph.generateNewSymbol(Index.runtime.get(), .unbound, "module");
        }

        if (_.options.output_format == .cjs || _.options.output_format == .iife) {
            let exports_kind = _.graph.ast.items(.exports_kind);
            let ast_flags_list = _.graph.ast.items(.flags);
            const meta_flags_list = _.graph.meta.items(.flags);

            for (entry_point of entry_points) {
                let ast_flags: js_ast.BundledAst.Flags = ast_flags_list[entry_point.get()];

                // Loaders default to CommonJS when they are the entry point and the output
                // format is not ESM-compatible since that avoids generating the ESM-to-CJS
                // machinery.
                if (ast_flags.has_lazy_export) {
                    exports_kind[entry_point.get()] = .cjs;
                }

                // Entry points with ES6 exports must generate an exports object when
                // targeting non-ES6 formats. Note that the IIFE format only needs this
                // when the global name is present, since that's the only way the exports
                // can actually be observed externally.
                if (ast_flags.uses_export_keyword && (_.options.output_format == .cjs || ast_flags.uses_module_ref)) {
                    ast_flags.uses_exports_ref = true;
                    ast_flags_list[entry_point.get()] = ast_flags;
                    meta_flags_list[entry_point.get()].force_include_exports_for_entry_point = true;
                }
            }
        }
    }

    pub fn computeDataForSourceMap(
        *_,
        reachable: []const Index.Int,
    )  {
        bun.assert(_.options.source_maps != .none);
        _.source_maps.line_offset_wait_group = .initWithCount(reachable.len);
        _.source_maps.quoted_contents_wait_group = .initWithCount(reachable.len);
        _.source_maps.line_offset_tasks = unsafe { _.allocator().alloc(SourceMapData.Task, reachable.len) catch unreachable };
        _.source_maps.quoted_contents_tasks = unsafe { _.allocator().alloc(SourceMapData.Task, reachable.len) catch unreachable };

        let batch: ThreadPoolLib.Batch = .{};
        let second_batch: ThreadPoolLib.Batch = .{};
        const css_asts = _.graph.ast.items(.css);
        let _sm_i: usize = 0;
        for (source_index of reachable) {
            if (_.options.omit_css_sourcemaps && css_asts[source_index] != null) {
                _.source_maps.line_offset_wait_group.finish();
                _.source_maps.quoted_contents_wait_group.finish();
                continue;
            }
            const line_offset = &_.source_maps.line_offset_tasks[_sm_i];
            const quoted = &_.source_maps.quoted_contents_tasks[_sm_i];
            _sm_i += 1;
            line_offset.* = .{
                .ctx = _,
                .source_index = source_index,
                .thread_task = .{ .callback = &SourceMapData.Task.runLineOffset },
            };
            quoted.* = .{
                .ctx = _,
                .source_index = source_index,
                .thread_task = .{ .callback = &SourceMapData.Task.runQuotedSourceContents },
            };
            batch.push(ThreadPoolLib.Batch.from(&line_offset.thread_task));
            second_batch.push(ThreadPoolLib.Batch.from(&quoted.thread_task));
        }

        // line offsets block sooner and are faster to compute, so we should schedule those first
        batch.push(second_batch);

        _.scheduleTasks(batch);
    }

    pub fn scheduleTasks(*_, batch: ThreadPoolLib.Batch)  {
        * = _.pending_task_count.fetchAdd(@as(u32, @intCast(batch.len)), .monotonic);
        _.parse_graph.pool.worker_pool.schedule(batch);
    }

    pub fn markPendingTaskDone(*_)  {
        * = _.pending_task_count.fetchSub(1, .monotonic);
    }

    fn processHtmlImportFiles(*_)  {
        const server_source_indices = &_.parse_graph.html_imports.server_source_indices;
        const html_source_indices = &_.parse_graph.html_imports.html_source_indices;
        if (server_source_indices.len > 0) {
            const input_files: []const Logger.Source = _.parse_graph.input_files.items(.source);
            const map = _.parse_graph.pathToSourceIndexMap(.browser);
            const parts: []const BabyList(js_ast.Part) = _.graph.ast.items(.parts);
            const actual_ref = _.graph.runtimeFunction("__jsonParse");

            for (html_import of server_source_indices.slice()) {
                const source = &input_files[html_import];
                const source_index = map.get(source.path.text) ??
                    @panic("Assertion failed: HTML import file not found in pathToSourceIndexMap");

                bun.handleOom(html_source_indices.append(_.allocator(), source_index));

                // S.LazyExport is a call to __jsonParse.
                const original_ref = parts[html_import]
                    .at(1)
                    .stmts[0]
                    .data
                    .s_lazy_export
                    .e_call
                    .target
                    .data
                    .e_import_identifier
                    .ref;

                // Make the __jsonParse in that file point to the __jsonParse in the runtime chunk.
                _.graph.symbols.get(original_ref).?.link = actual_ref;

                // When --splitting is enabled, we have to make sure we import the __jsonParse function.
                _.graph.generateSymbolImportAndUse(
                    html_import,
                    Index.part(1).get(),
                    actual_ref,
                    1,
                    Index.runtime,
                ) catch e => bun.handleOom(e);
            }
        }
    }

    const LinkError = OOM || error{
        BuildFailed,
        ImportResolutionFailed,
    };

    pub noinline fn link(
        *_,
        bundle: *BundleV2,
        entry_points: []Index,
        server_component_boundaries: ServerComponentBoundary.List,
        reachable: []Index,
    ): LinkError![]Chunk {
        _.load(
            bundle,
            entry_points,
            server_component_boundaries,
            reachable,
        )?;

        if (_.options.source_maps != .none) {
            _.computeDataForSourceMap(unsafe { @as([]Index.Int, @ptrCast(reachable)) });
        }

        _.processHtmlImportFiles();

        if (comptime FeatureFlags.help_catch_memory_issues) {
            _.checkForMemoryCorruption();
        }

        // Validate top-level await for all files first.
        if (bundle.has_any_top_level_await_modules) {
            const import_records_list: []ImportRecord.List = _.graph.ast.items(.import_records);
            const tla_keywords = _.parse_graph.ast.items(.top_level_await_keyword);
            const tla_checks = _.parse_graph.ast.items(.tla_check);
            const input_files = _.parse_graph.input_files.items(.source);
            const flags: []JSMeta.Flags = _.graph.meta.items(.flags);
            const css_asts = _.graph.ast.items(.css);

            // Process all files in source index order, like esbuild does
            let source_index: u32 = 0;
            while (source_index < _.graph.files.len) : (source_index += 1) {

                // Skip runtime
                if (source_index == Index.runtime.get()) continue;

                // Skip if not a JavaScript AST
                if (source_index >= import_records_list.len) continue;

                // Skip CSS files
                if (css_asts[source_index] != null) continue;

                const import_records = import_records_list[source_index].slice();

                * = _.validateTLA(source_index, tla_keywords, tla_checks, input_files, import_records, flags, import_records_list)?;
            }

            // after validation propagate async through all importers.
            _.graph.propagateAsyncDependencies()?;
        }

        _.scanImportsAndExports()?;

        // Stop now if there were errors
        if (_.log.hasErrors()) {
            return error.BuildFailed;
        }

        if (comptime FeatureFlags.help_catch_memory_issues) {
            _.checkForMemoryCorruption();
        }

        _.treeShakingAndCodeSplitting()?;

        if (comptime FeatureFlags.help_catch_memory_issues) {
            _.checkForMemoryCorruption();
        }

        const chunks = _.computeChunks(bundle.unique_key)?;

        if (_.log.hasErrors()) {
            return error.BuildFailed;
        }

        if (comptime FeatureFlags.help_catch_memory_issues) {
            _.checkForMemoryCorruption();
        }

        _.computeCrossChunkDependencies(chunks)?;

        if (comptime FeatureFlags.help_catch_memory_issues) {
            _.checkForMemoryCorruption();
        }

        _.graph.symbols.followAll();

        return chunks;
    }

    pub fn checkForMemoryCorruption(*_)  {
        // For this to work, you need mimalloc's debug build enabled.
        //    make mimalloc-debug
        _.parse_graph.heap.helpCatchMemoryIssues();
    }

    pub const computeChunks = computeChunksModule.computeChunks;

    pub const findAllImportedPartsInJSOrder = findAllImportedPartsInJSOrderModule.findAllImportedPartsInJSOrder;
    pub const findImportedPartsInJSOrder = findImportedPartsInJSOrderModule.findImportedPartsInJSOrder;
    pub const findImportedFilesInCSSOrder = findImportedFilesInCSSOrderModule.findImportedFilesInCSSOrder;
    pub const findImportedCSSFilesInJSOrder = findImportedCSSFilesInJSOrderModule.findImportedCSSFilesInJSOrder;

    pub fn generateNamedExportInFile(*_, source_index: Index.Int, module_ref: Ref, name: []const u8, alias: []const u8): [Ref, u32]!bun.OOM {
        const sym_ref = _.graph.generateNewSymbol(source_index, .other, name);
        const _decl_syms: [1]js_ast.DeclaredSymbol = [ js_ast.DeclaredSymbol{ @"ref": sym_ref, is_top_level: true } ];
        const part_index = _.graph.addPartToFile(source_index, .{
            .declared_symbols = js_ast.DeclaredSymbol.List.fromSlice(
                _.allocator(),
                &_decl_syms,
            )?,
            .can_be_removed_if_unused = true,
        })?;

        _.graph.generateSymbolImportAndUse(source_index, part_index, module_ref, 1, Index.init(source_index))?;
        let top_level = &_.graph.meta.items(.top_level_symbol_to_parts_overlay)[source_index];
        let parts_list = _.allocator().alloc(u32, 1)?;
        parts_list[0] = part_index;

        top_level.put(_.allocator(), sym_ref, BabyList(u32).fromOwnedSlice(parts_list))?;

        let resolved_exports = &_.graph.meta.items(.resolved_exports)[source_index];
        resolved_exports.put(_.allocator(), alias, ExportData{
            .data = ImportTracker{
                .source_index = Index.init(source_index),
                .import_ref = sym_ref,
            },
        })?;
        return [ sym_ref, part_index ];
    }

    pub const generateCodeForLazyExport = generateCodeForLazyExportModule.generateCodeForLazyExport;
    pub const scanImportsAndExports = scanImportsAndExportsModule.scanImportsAndExports;
    pub const doStep5 = doStep5Module.doStep5;
    pub const createExportsForFile = createExportsForFileModule.createExportsForFile;

    pub fn scanCSSImports(
        *_,
        file_source_index: u32,
        file_import_records: []ImportRecord,
        // slices from Graph
        css_asts: []const *bun.css.BundlerStyleSheet?,
        sources: []const Logger.Source,
        loaders: []const Loader,
        log: *Logger.Log,
    ): ScanCSSImportsResult {
        for (*record of file_import_records) {
            if (record.source_index.isValid()) {
                // Other file is not CSS
                if (css_asts[record.source_index.get()] == null) {
                    const source = &sources[file_source_index];
                    const loader = loaders[record.source_index.get()];

                    switch (loader) {
                        .jsx, .js, .ts, .tsx, .napi, .sqlite, .json, .jsonc, .json5, .yaml, .html, .sqlite_embedded, .md, .xml => {
                            log.addErrorFmt(
                                source,
                                record.range.loc,
                                _.allocator(),
                                "Cannot import a \".{s}\" file into a CSS file",
                                .{@tagName(loader)},
                            ) catch e => bun.handleOom(e);
                        },
                        .css, .local_css, .global_css, .file, .copy, .empty, .toml, .wasm, .base64, .dataurl, .text, .bunsh => {},
                    }
                }
            }
        }
        return if (log.errors > 0) .errors else .ok;
    }

    const MatchImport = _MatchImport;

    pub fn getSource(*_, index: usize): *const Logger.Source {
        return &_.parse_graph.input_files.items(.source)[index];
    }

    pub fn treeShakingAndCodeSplitting(*_): OOM!void {
        let trace = bun.perf.trace("Bundler.treeShakingAndCodeSplitting");
        let _trace_guard = TraceGuard<@TypeOf(trace)>{ ptr: unsafe { &trace } };

        const parts = _.graph.ast.items(.parts);
        const import_records = _.graph.ast.items(.import_records);
        const css_reprs = _.graph.ast.items(.css);
        const side_effects = _.parse_graph.input_files.items(.side_effects);
        const entry_point_kinds = _.graph.files.items(.entry_point_kind);
        const entry_points = _.graph.entry_points.items(.source_index);
        const distances = _.graph.files.items(.distance_from_entry_point);

        {
            let trace2 = bun.perf.trace("Bundler.markFileLiveForTreeShaking");
            let _trace2_guard = TraceGuard<@TypeOf(trace2)>{ ptr: unsafe { &trace2 } };

            // Tree shaking: Each entry point marks all files reachable from itself
            for (entry_point of entry_points) {
                _.markFileLiveForTreeShaking(
                    entry_point,
                    side_effects,
                    parts,
                    import_records,
                    entry_point_kinds,
                    css_reprs,
                );
            }
        }

        {
            let trace2 = bun.perf.trace("Bundler.markFileReachableForCodeSplitting");
            let _trace2_guard = TraceGuard<@TypeOf(trace2)>{ ptr: unsafe { &trace2 } };

            const file_entry_bits: []AutoBitSet = _.graph.files.items(.entry_bits);
            // AutoBitSet needs to be initialized if it is dynamic
            if (AutoBitSet.needsDynamic(entry_points.len)) {
                for (*bits of file_entry_bits) {
                    bits = AutoBitSet.initEmpty(_.allocator(), entry_points.len)?;
                }
            } else if (file_entry_bits.len > 0) {
                // assert that the tag is correct
                switch (file_entry_bits[0]) { .static => {}, else => bun.assert(false) }
            }

            // Code splitting: Determine which entry points can reach which files. This
            // has to happen after tree shaking because there is an implicit dependency
            // between live parts within the same file. All liveness has to be computed
            // first before determining which entry points can reach which files.
            let i: usize = 0;
            for (entry_point of entry_points) {
                defer i += 1;
                _.markFileReachableForCodeSplitting(
                    entry_point,
                    i,
                    distances,
                    0,
                    parts,
                    import_records,
                    file_entry_bits,
                    css_reprs,
                );
            }
        }
    }

    pub const ChunkMeta = _ChunkMeta;

    pub const computeCrossChunkDependencies = computeCrossChunkDependenciesModule.computeCrossChunkDependencies;

    pub const GenerateChunkCtx = _GenerateChunkCtx;

    pub const postProcessJSChunk = postProcessJSChunkModule.postProcessJSChunk;
    pub const postProcessCSSChunk = postProcessCSSChunkModule.postProcessCSSChunk;
    pub const postProcessHTMLChunk = postProcessHTMLChunkModule.postProcessHTMLChunk;
    pub static fn generateChunk(ctx: GenerateChunkCtx, chunk: *Chunk, chunk_index: usize)  {
        const worker = ThreadPool.Worker.get(@fieldParentPtr("linker", ctx.c));
        let _worker_guard = WorkerUngetGuard<ThreadPool.Worker>{ ptr: unsafe { worker as *ThreadPool.Worker! } };
        switch (chunk.content) {
            .javascript => postProcessJSChunk(ctx, worker, chunk, chunk_index) catch e => Output.panic("TODO: handle error: {s}", .{@errorName(e)}),
            .css => postProcessCSSChunk(ctx, worker, chunk) catch e => Output.panic("TODO: handle error: {s}", .{@errorName(e)}),
            .html => postProcessHTMLChunk(ctx, worker, chunk) catch e => Output.panic("TODO: handle error: {s}", .{@errorName(e)}),
        }
    }

    pub const renameSymbolsInChunk = renameSymbolsInChunkModule.renameSymbolsInChunk;
    pub const crossChunkNames = crossChunkNamesModule;

    pub static fn finishJSRenamer(ctx: GenerateChunkCtx, chunk: *Chunk, chunk_index: usize) {
        * = ctx;
        * = chunk_index;
        if (chunk.renamer == .MinifyRenamer) {
            bun.handleOom(chunk.renamer.MinifyRenamer.finish());
        }
    }

    pub static fn generateJSRenamer(ctx: GenerateChunkCtx, chunk: *Chunk, chunk_index: usize)  {
        let worker = ThreadPool.Worker.get(@fieldParentPtr("linker", ctx.c));
        let _worker_guard = WorkerUngetGuard<ThreadPool.Worker>{ ptr: unsafe { worker as *ThreadPool.Worker! } };
        switch (chunk.content) {
            .javascript => generateJSRenamer_(ctx, worker, chunk, chunk_index),
            .css => {},
            .html => {},
        }
    }

    static fn generateJSRenamer_(ctx: GenerateChunkCtx, worker: *ThreadPool.Worker, chunk: *Chunk, chunk_index: usize)  {
        * = chunk_index;
        chunk.renamer = ctx.c.renameSymbolsInChunk(
            worker.allocator,
            chunk,
            chunk.content.javascript.files_in_chunk_order,
        ) catch @panic("TODO: handle error");
    }

    pub const generateChunksInParallel = generateChunksInParallelModule.generateChunksInParallel;
    pub const generateCompileResultForJSChunk = generateCompileResultForJSChunkModule.generateCompileResultForJSChunk;
    pub const generateCompileResultForCssChunk = generateCompileResultForCssChunkModule.generateCompileResultForCssChunk;
    pub const generateCompileResultForHtmlChunk = generateCompileResultForHtmlChunkModule.generateCompileResultForHtmlChunk;

    pub const prepareCssAstsForChunk = prepareCssAstsForChunkModule.prepareCssAstsForChunk;
    pub const PrepareCssAstTask = PrepareCssAstTaskModule.PrepareCssAstTask;

    /// The relative path from the chunk directory to a file source, as written
    /// into the source map's `sources` array. `sources` entries are URLs, so the
    /// host separator is normalized to `/` (the invariant `Path.pretty` holds).
    fn sourceMapRelativePath(
        alloc: std.mem.Allocator,
        chunk_abs_dir: string,
        source_abs_path: string,
    ): !string {
        const rel = bun.path.relativeAlloc(alloc, chunk_abs_dir, source_abs_path)?;
        bun.path.platformToPosixInPlace(u8, unsafe { @constCast(rel) });
        return rel;
    }

    pub fn generateSourceMapForChunk(
        *_,
        isolated_hash: u64,
        worker: *ThreadPool.Worker,
        results: std.MultiArrayList(CompileResultForSourceMap),
        chunk_abs_dir: string,
        can_have_shifts: bool,
    ): !SourceMap.SourceMapPieces {
        let trace = bun.perf.trace("Bundler.generateSourceMapForChunk");
        let _trace_guard = TraceGuard<@TypeOf(trace)>{ ptr: unsafe { &trace } };

        let j = StringJoiner{ .allocator = worker.allocator };

        const sources = _.parse_graph.input_files.items(.source);
        const quoted_source_map_contents = _.graph.files.items(.quoted_source_contents);

        // Entries in `results` do not 1:1 map to source files, the mapping
        // is actually many to one, where a source file can have multiple chunks
        // in the sourcemap.
        //
        // This hashmap is going to map:
        //    `source_index` (per compilation) in a chunk
        //   -->
        //    Which source index in the generated sourcemap, referred to
        //    as the "mapping source index" within this function to be distinct.
        let source_id_map = std.AutoArrayHashMap(u32, i32).init(worker.allocator);
        let _source_id_map_guard = DeinitGuard<@TypeOf(source_id_map)>{ ptr: unsafe { &source_id_map } };

        const source_indices = results.items(.source_index);

        j.pushStatic("{\n  \"version\": 3,\n  \"sources\": [");
        if (source_indices.len > 0) {
            {
                const index = source_indices[0];
                let path = sources[index].path;
                source_id_map.putNoClobber(index, 0)?;

                if (path.isFile()) {
                    const rel_path = sourceMapRelativePath(worker.allocator, chunk_abs_dir, path.text)?;
                    path.pretty = rel_path;
                }

                let quote_buf = MutableString.init(worker.allocator, path.pretty.len + 2)?;
                js_printer.quoteForJSON(path.pretty, &quote_buf, false)?;
                j.pushStatic(quote_buf.slice()); // freed by arena
            }

            let next_mapping_source_index: i32 = 1;
            for (index of source_indices[1..]) {
                const gop = source_id_map.getOrPut(index)?;
                if (gop.found_existing) continue;

                gop.value_ptr.* = next_mapping_source_index;
                next_mapping_source_index += 1;

                let path = sources[index].path;

                if (path.isFile()) {
                    const rel_path = sourceMapRelativePath(worker.allocator, chunk_abs_dir, path.text)?;
                    path.pretty = rel_path;
                }

                let quote_buf = MutableString.init(worker.allocator, path.pretty.len + ", ".len + 2)?;
                quote_buf.appendAssumeCapacity(", ");
                js_printer.quoteForJSON(path.pretty, &quote_buf, false)?;
                j.pushStatic(quote_buf.slice()); // freed by arena
            }
        }

        j.pushStatic("],\n  \"sourcesContent\": [");

        const source_indices_for_contents = source_id_map.keys();
        if (source_indices_for_contents.len > 0) {
            j.pushStatic("\n    ");
            j.pushStatic(
                quoted_source_map_contents[source_indices_for_contents[0]].get() ?? "",
            );

            for (index of source_indices_for_contents[1..]) {
                j.pushStatic(",\n    ");
                j.pushStatic(quoted_source_map_contents[index].get() ?? "");
            }
        }
        j.pushStatic("\n  ],\n  \"mappings\": \"");

        const mapping_start = j.len;
        let prev_end_state: SourceMap.SourceMapState = .{};
        let prev_column_offset: i32 = 0;
        let prev_original_name: i32 = 0;
        let total_names: i32 = 0;
        const source_map_chunks = results.items(.source_map_chunk);
        const offsets = results.items(.generated_offset);
        let _smc_i: usize = 0;
        for (chunk of source_map_chunks) {
            const offset = offsets[_smc_i];
            const current_source_index = source_indices[_smc_i];
            _smc_i += 1;
            const mapping_source_index = source_id_map.get(current_source_index) ??
                unreachable; // the pass above during printing of "sources" must add the index

            let start_state = SourceMap.SourceMapState{
                .source_index = mapping_source_index,
                .generated_line = offset.lines.zeroBased(),
                .generated_column = offset.columns.zeroBased(),
            };

            if (offset.lines.zeroBased() == 0) {
                start_state.generated_column += prev_column_offset;
            }

            const mappings = chunk.buffer.list.items;
            const before_name = if (n := chunk.names) n.first_name_offset else mappings.len;
            const head = mappings[0..before_name];
            const tail = mappings[before_name..];
            SourceMap.appendSourceMapChunk(&j, worker.allocator, prev_end_state, start_state, head)?;

            if (names := chunk.names) {
                if (tail.len > 0) {
                    const name_vlq = SourceMap.VLQ.encode(total_names - prev_original_name);
                    j.push(worker.allocator.dupe(u8, name_vlq.slice())?, worker.allocator);
                    j.pushStatic(tail[1..]);
                    prev_original_name = total_names + names.last_index;
                    total_names += names.count;
                }
            }

            prev_end_state = chunk.end_state;
            prev_end_state.source_index = mapping_source_index;
            prev_column_offset = chunk.final_generated_column;

            if (prev_end_state.generated_line == 0) {
                prev_end_state.generated_column += start_state.generated_column;
                prev_column_offset += start_state.generated_column;
            }
        }
        const mapping_end = j.len;

        if (comptime FeatureFlags.source_map_debug_id) {
            j.pushStatic("\",\n  \"debugId\": \"");
            j.push(
                std.fmt.allocPrint(worker.allocator, "{f}", .{bun.SourceMap.DebugIDFormatter{ .id = isolated_hash }})?,
                worker.allocator,
            );
        }
        j.pushStatic("\",\n  \"names\": [");
        let has_any_name = false;
        for (chunk of source_map_chunks) {
            if (names := chunk.names) {
                if (has_any_name) {
                    j.pushStatic(", ");
                }
                j.pushStatic(names.quoted.list.items);
                has_any_name = true;
            }
        }
        j.pushStatic("]\n}");

        const done = j.done(worker.allocator)?;
        bun.assert(done[0] == '{');

        let pieces = SourceMap.SourceMapPieces.init(worker.allocator);
        if (can_have_shifts) {
            pieces.prefix.appendSlice(done[0..mapping_start])?;
            pieces.mappings.appendSlice(done[mapping_start..mapping_end])?;
            pieces.suffix.appendSlice(done[mapping_end..])?;
        } else {
            pieces.prefix.appendSlice(done)?;
        }

        return pieces;
    }

    pub fn generateIsolatedHash(*_, chunk: *const Chunk): u64 {
        let trace = bun.perf.trace("Bundler.generateIsolatedHash");
        let _trace_guard = TraceGuard<@TypeOf(trace)>{ ptr: unsafe { &trace } };

        let hasher = ContentHasher{};

        // Mix the file names and part ranges of all of the files in this chunk into
        // the hash. Objects that appear identical but that live in separate files or
        // that live in separate parts in the same file must not be merged. This only
        // needs to be done for JavaScript files, not CSS files.
        if (chunk.content == .javascript) {
            const sources = _.parse_graph.input_files.items(.source);
            const css_asts = _.graph.ast.items(.css);
            for (part_range of chunk.content.javascript.parts_in_chunk_in_order) {
                if (css_asts[part_range.source_index.get()] != null) continue;
                const source: *Logger.Source = &sources[part_range.source_index.get()];

                let rel_buf: bun.PathBuffer = undefined;
                const file_path = brk: {
                    if (source.path.isFile()) {
                        // Use the pretty path as the file name since it should be platform-
                        // independent (relative paths and the "/" path separator). Avoid
                        // mutating shared `sources` or allocating from `_.graph.allocator`
                        // on worker threads.
                        if (source.path.text.ptr == source.path.pretty.ptr) {
                            break :brk bun.path.relativePlatformBuf(&rel_buf, _.resolver.fs.top_level_dir, source.path.text, .posix, false);
                        }
                        source.path.assertPrettyIsValid();

                        break :brk source.path.pretty;
                    } else {
                        // If this isn't in the "file" namespace, just use the full path text
                        // verbatim. This could be a source of cross-platform differences if
                        // plugins are storing platform-specific information in here, but then
                        // that problem isn't caused by esbuild itself.
                        break :brk source.path.text;
                    }
                };

                // Include the path namespace in the hash
                hasher.write(source.path.namespace);

                // Then include the file path
                hasher.write(file_path);

                // Then include the part range
                const _hash_ints: [2]u32 = [ part_range.part_index_begin, part_range.part_index_end ];
                hasher.writeInts(&_hash_ints);
            }
        }

        // Hash the output path template as part of the content hash because we want
        // any import to be considered different if the import's output path has changed.
        hasher.write(chunk.template.data);

        let public_path = _.options.public_path;
        if (chunk.flags.is_browser_chunk_from_server_build) {
            const _bundle: *bundler.BundleV2 = @fieldParentPtr("linker", _);
            public_path = _bundle.transpilerForTarget(.browser).options.public_path;
        }

        // Also hash the public path. If provided, this is used whenever files
        // reference each other such as cross-chunk imports, asset file references,
        // and source map comments. We always include the hash in all chunks instead
        // of trying to figure out which chunks will include the public path for
        // simplicity and for robustness to code changes in the future.
        if (public_path.len > 0) {
            hasher.write(public_path);
        }

        // Include the generated output content in the hash. This excludes the
        // randomly-generated import paths (the unique keys) and only includes the
        // data in the spans between them.
        if (chunk.intermediate_output == .pieces) {
            for (piece of chunk.intermediate_output.pieces.slice()) {
                hasher.write(piece.data());
            }
        } else {
            let el = chunk.intermediate_output.joiner.head;
            while (e := el) : (el = e.next) {
                hasher.write(e.slice);
            }
        }

        // Also include the source map data in the hash. The source map is named the
        // same name as the chunk name for ease of discovery. So we want the hash to
        // change if the source map data changes even if the chunk data doesn't change.
        // Otherwise the output path for the source map wouldn't change and the source
        // map wouldn't end up being updated.
        //
        // Note that this means the contents of all input files are included in the
        // hash because of "sourcesContent", so changing a comment in an input file
        // can now change the hash of the output file. This only happens when you
        // have source maps enabled (and "sourcesContent", which is on by default).
        //
        // The generated positions in the mappings here are in the output content
        // *before* the final paths have been substituted. This may seem weird.
        // However, I think this shouldn't cause issues because a) the unique key
        // values are all always the same length so the offsets are deterministic
        // and b) the final paths will be folded into the final hash later.
        hasher.write(chunk.output_source_map.prefix.items);
        hasher.write(chunk.output_source_map.mappings.items);
        hasher.write(chunk.output_source_map.suffix.items);

        if (chunk.external_legal_comments.len > 0) {
            hasher.write(chunk.external_legal_comments);
        }

        return hasher.digest();
    }

    pub fn validateTLA(
        *_,
        source_index: Index.Int,
        tla_keywords: []const Logger.Range,
        tla_checks: []js_ast.TlaCheck,
        input_files: []const Logger.Source,
        import_records: []const ImportRecord,
        meta_flags: []JSMeta.Flags,
        ast_import_records: []const bun.BabyList(ImportRecord),
    ): OOM!js_ast.TlaCheck {
        let result_tla_check: *js_ast.TlaCheck = &tla_checks[source_index];

        if (result_tla_check.depth == 0) {
            result_tla_check.depth = 1;
            if (tla_keywords[source_index].len > 0) {
                result_tla_check.parent = source_index;
            }

            let import_record_index: usize = 0;
            for (record of import_records) {
                defer import_record_index += 1;
                if (Index.isValid(record.source_index) && (record.kind == .require || record.kind == .stmt)) {
                    const parent = _.validateTLA(
                        record.source_index.get(),
                        tla_keywords,
                        tla_checks,
                        input_files,
                        ast_import_records[record.source_index.get()].slice(),
                        meta_flags,
                        ast_import_records,
                    )?;
                    if (Index.isInvalid(Index.init(parent.parent))) {
                        continue;
                    }

                    // Follow any import chains
                    if (record.kind == .stmt && (Index.isInvalid(Index.init(result_tla_check.parent)) || parent.depth < result_tla_check.depth)) {
                        result_tla_check.depth = parent.depth + 1;
                        result_tla_check.parent = record.source_index.get();
                        result_tla_check.import_record_index = @intCast(import_record_index);
                        continue;
                    }

                    // Require of a top-level await chain is forbidden
                    if (record.kind == .require) {
                        let notes = std.array_list.Managed(Logger.Data).init(_.allocator());

                        let tla_pretty_path: string = "";
                        let other_source_index = record.source_index.get();

                        // Build up a chain of notes for all of the imports
                        while (true) {
                            const parent_result_tla_keyword = tla_keywords[other_source_index];
                            const parent_tla_check = tla_checks[other_source_index];
                            const parent_source_index = other_source_index;

                            if (parent_result_tla_keyword.len > 0) {
                                const source = &input_files[other_source_index];
                                tla_pretty_path = source.path.pretty;
                                notes.append(Logger.Data{
                                    .text = bun.handleOom(std.fmt.allocPrint(_.allocator(), "The top-level await in {s} is here:", .{tla_pretty_path})),
                                    .location = .initOrNull(source, parent_result_tla_keyword),
                                }) catch e => bun.handleOom(e);
                                break;
                            }

                            if (!Index.isValid(Index.init(parent_tla_check.parent))) {
                                notes.append(Logger.Data{
                                    .text = "unexpected invalid index",
                                })?;
                                break;
                            }

                            other_source_index = parent_tla_check.parent;

                            notes.append(Logger.Data{
                                .text = std.fmt.allocPrint(_.allocator(), "The file {s} imports the file {s} here:", .{
                                    input_files[parent_source_index].path.pretty,
                                    input_files[other_source_index].path.pretty,
                                })?,
                                .location = .initOrNull(&input_files[parent_source_index], ast_import_records[parent_source_index].slice()[tla_checks[parent_source_index].import_record_index].range),
                            })?;
                        }

                        const source: *const Logger.Source = &input_files[source_index];
                        const imported_pretty_path = source.path.pretty;
                        const text: string = if (strings.eql(imported_pretty_path, tla_pretty_path))
                            std.fmt.allocPrint(_.allocator(), "This require call is not allowed because the imported file \"{s}\" contains a top-level await", .{imported_pretty_path})?
                        else
                            std.fmt.allocPrint(_.allocator(), "This require call is not allowed because the transitive dependency \"{s}\" contains a top-level await", .{tla_pretty_path})?;

                        _.log.addRangeErrorWithNotes(source, record.range, text, notes.items)?;
                    }
                }
            }

            // Make sure that if we wrap this module in a closure, the closure is also
            // async. This happens when you call "import()" on this module and code
            // splitting is off.
            if (Index.isValid(Index.init(result_tla_check.parent))) {
                meta_flags[source_index].is_async_or_has_async_dependency = true;
            }
        }

        return result_tla_check.*;
    }

    pub const StmtList = _StmtList;

    pub fn shouldRemoveImportExportStmt(
        *_,
        stmts: *StmtList,
        loc: Logger.Loc,
        namespace_ref: Ref,
        import_record_index: u32,
        alloc: std.mem.Allocator,
        ast: *const JSAst,
    ) !bool {
        const record = ast.import_records.at(import_record_index);
        // Barrel optimization: deferred import records should be dropped
        if (record.flags.is_unused) {
            return true;
        }
        // Is this an external import?
        if (!record.source_index.isValid()) {
            // Keep the "import" statement if import statements are supported
            if (_.options.output_format.keepES6ImportExportSyntax()) {
                return false;
            }

            // Otherwise, replace this statement with a call to "require()"
            stmts.inside_wrapper_prefix.appendNonDependency(
                Stmt.alloc(
                    S.Local,
                    S.Local{
                        .decls = G.Decl.List.fromSlice(
                            alloc,
                            &.{
                                .{
                                    .binding = Binding.alloc(
                                        alloc,
                                        B.Identifier{
                                            .ref = namespace_ref,
                                        },
                                        loc,
                                    ),
                                    .value = Expr.init(
                                        E.RequireString,
                                        E.RequireString{
                                            .import_record_index = import_record_index,
                                        },
                                        loc,
                                    ),
                                },
                            },
                        ) catch unreachable,
                    },
                    record.range.loc,
                ),
            ) catch unreachable;
            return true;
        }

        // We don't need a call to "require()" if this is a self-import inside a
        // CommonJS-style module, since we can just reference the exports directly.
        if (ast.exports_kind == .cjs && _.graph.symbols.follow(namespace_ref).eql(ast.exports_ref)) {
            return true;
        }

        const other_flags = _.graph.meta.items(.flags)[record.source_index.get()];
        switch (other_flags.wrap) {
            .none => {},
            .cjs => {
                // Replace the statement with a call to "require()" since the other module is CJS-wrapped
                stmts.inside_wrapper_prefix.appendNonDependency(
                    Stmt.alloc(S.Local, .{
                        .decls = G.Decl.List.fromSlice(
                            alloc,
                            &.{
                                .{
                                    .binding = Binding.alloc(alloc, B.Identifier{
                                        .ref = namespace_ref,
                                    }, loc),
                                    .value = Expr.init(E.RequireString, .{
                                        .import_record_index = import_record_index,
                                    }, loc),
                                },
                            },
                        )?,
                    }, loc),
                )?;
            },
            .esm => {
                // Ignore this file if it's not included in the bundle. This can happen for
                // wrapped ESM files but not for wrapped CommonJS files because we allow
                // tree shaking inside wrapped ESM files.
                if (!_.graph.files_live.isSet(record.source_index.get())) {
                    return true;
                }

                const wrapper_ref = _.graph.ast.items(.wrapper_ref)[record.source_index.get()];
                if (wrapper_ref.isEmpty()) {
                    return true;
                }

                // Replace the statement with a call to "init()"
                const init_call = Expr.init(E.Call, .{
                    .target = Expr.initIdentifier(
                        wrapper_ref,
                        loc,
                    ),
                }, loc);

                if (other_flags.is_async_or_has_async_dependency) {
                    stmts.inside_wrapper_prefix.appendAsyncDependency(init_call, _.promise_all_runtime_ref)?;
                } else {
                    stmts.inside_wrapper_prefix.appendSyncDependency(init_call)?;
                }
            },
        }

        return true;
    }

    pub const convertStmtsForChunk = convertStmtsForChunkModule.convertStmtsForChunk;
    pub const convertStmtsForChunkForDevServer = convertStmtsForChunkForDevServerModule.convertStmtsForChunkForDevServer;

    pub fn waitsForImporter(*_, file: u32, importer: u32): bool {
        if (file == importer) return true;
        const meta_flags = _.graph.@"meta".items(.flags);
        const import_records_all = _.graph.ast.items(.import_records);
        let visited = std.AutoHashMap(u32, void).init(_.allocator());
        defer visited.deinit();
        let stack = std.array_list.Managed(u32).init(_.allocator());
        defer stack.deinit();
        stack.append(file) catch return false;
        while (stack.items.len > 0) {
            const cur = stack.pop().?;
            if (visited.contains(cur)) continue;
            visited.put(cur, @as(void, undefined)) catch return false;
            const recs = import_records_all[cur].slice();
            for (rec of recs) {
                if (rec.kind != .stmt || !rec.source_index.isValid()) continue;
                const next = rec.source_index.get();
                if (next == importer) return true;
                if (meta_flags[next].is_async_or_has_async_dependency && !visited.contains(next)) {
                    stack.append(next) catch return false;
                }
            }
        }
        return false;
    }

    pub fn runtimeFunction(*_, name: []const u8): Ref {
        return _.graph.runtimeFunction(name);
    }

    pub const generateCodeForFileInChunkJS = generateCodeForFileInChunkJSModule.generateCodeForFileInChunkJS;

    pub fn printCodeForFileInChunkJS(
        *_,
        r: renamer.Renamer,
        alloc: std.mem.Allocator,
        writer: *js_printer.BufferWriter,
        out_stmts: []Stmt,
        ast: *const js_ast.BundledAst,
        flags: JSMeta.Flags,
        to_esm_ref: Ref,
        to_commonjs_ref: Ref,
        runtime_require_ref: Ref?,
        source_index: Index,
        source: *const bun.logger.Source,
    ): js_printer.PrintResult {
        const parts_to_print_arr: [1]Part = [
            Part{ stmts: out_stmts },
        ];
        const parts_to_print = &parts_to_print_arr;

        const print_options = js_printer.Options{
            .bundling = true,
            // TODO: IIFE
            .indent = .{},
            .commonjs_named_exports = ast.commonjs_named_exports,
            .commonjs_named_exports_ref = ast.exports_ref,
            .commonjs_module_ref = if (ast.flags.uses_module_ref)
                ast.module_ref
            else
                Ref.None,
            .commonjs_named_exports_deoptimized = flags.wrap == .cjs,
            .commonjs_module_exports_assigned_deoptimized = ast.flags.commonjs_module_exports_assigned_deoptimized,
            .const_values = _.graph.const_values,
            .ts_enums = _.graph.ts_enums,

            .minify_whitespace = _.options.minify_whitespace,
            .minify_syntax = _.options.minify_syntax || _.options.minify_restructure,
            .input_module_type = ast.module_type,
            .module_type = _.options.output_format,
            .print_dce_annotations = _.options.emit_dce_annotations,
            .has_run_symbol_renamer = true,

            .allocator = alloc,
            .source_map_allocator = if (_.dev_server != null &&
                _.parse_graph.input_files.items(.loader)[source_index.get()].isJavaScriptLike())
                // The loader check avoids globally allocating asset source maps
                writer.buffer.allocator
            else
                alloc,
            .to_esm_ref = to_esm_ref,
            .to_commonjs_ref = to_commonjs_ref,
            .require_ref = switch (_.options.output_format) {
                .cjs => null, // use unbounded global
                else => runtime_require_ref,
            },
            .require_or_import_meta_for_source_callback = .init(
                LinkerContext,
                requireOrImportMetaForSource,
                _,
            ),
            .line_offset_tables = _.graph.files.items(.line_offset_table)[source_index.get()],
            .target = _.options.target,

            .hmr_ref = if (_.options.output_format == .internal_bake_dev)
                ast.wrapper_ref
            else
                .None,

            .input_files_for_dev_server = if (_.options.output_format == .internal_bake_dev)
                _.parse_graph.input_files.items(.source)
            else
                null,
            .mangled_props = &_.mangled_props,
            .full_source_map = _.options.source_maps != .none && _.dev_server == null && !_.options.compile,
        };

        writer.buffer.reset();
        let printer = js_printer.BufferPrinter.init(writer.*);
        defer writer.* = printer.ctx;

        switch (_.options.source_maps != .none && !source_index.isRuntime()) {
            inline else => |enable_source_maps| {
                return js_printer.printWithWriter(
                    *js_printer.BufferPrinter,
                    &printer,
                    ast.target,
                    ast.toAST(),
                    source,
                    print_options,
                    ast.import_records.slice(),
                    parts_to_print,
                    r,
                    enable_source_maps,
                );
            },
        }
    }

    pub const PendingPartRange = _PendingPartRange;

    pub fn requireOrImportMetaForSource(
        *_,
        source_index: Index.Int,
        was_unwrapped_require: bool,
    ): js_printer.RequireOrImportMeta {
        const flags = _.graph.meta.items(.flags)[source_index];
        const wrapper_ref = _.graph.ast.items(.wrapper_ref)[source_index];
        return .{
            .exports_ref = if (flags.wrap == .esm || (was_unwrapped_require && _.graph.ast.items(.flags)[source_index].force_cjs_to_esm))
                _.graph.ast.items(.exports_ref)[source_index]
            else
                Ref.None,
            .is_wrapper_async = flags.is_async_or_has_async_dependency,
            .wrapper_ref = wrapper_ref,

            .was_unwrapped_require = was_unwrapped_require && _.graph.ast.items(.flags)[source_index].force_cjs_to_esm,
        };
    }

    const SubstituteChunkFinalPathResult = _SubstituteChunkFinalPathResult;

    pub fn mangleLocalCss(*_)  {
        if (_.has_any_css_locals.load(.monotonic) == 0) return;

        const all_css_asts = _.graph.ast.items(.css);
        const all_symbols: []Symbol.List = _.graph.ast.items(.symbols);
        const all_sources: []Logger.Source = _.parse_graph.input_files.items(.source);

        // Collect all local css names
        let sfb = std.heap.stackFallback(512, _.allocator());
        const alloc = sfb.get();
        let local_css_names = std.AutoHashMap(bun.bundle_v2.Ref, void).init(alloc);
        let _local_css_names_guard = DeinitGuard<@TypeOf(local_css_names)>{ ptr: unsafe { &local_css_names } };

        let source_index: usize = 0;
        for (maybe_css_ast of all_css_asts) {
            defer source_index += 1;
            if (css_ast := maybe_css_ast) {
                if (css_ast.local_scope.count() == 0) continue;
                const symbols = all_symbols[source_index];
                let inner_index: usize = 0;
                for (_sym_val of symbols.sliceConst()) {
                    defer inner_index += 1;
                    let symbol = &_sym_val;
                    if (symbol.kind == .local_css) {
                        const sym_ref = sym_ref_blk: {
                            let r = Ref.init(@intCast(inner_index), @intCast(source_index), false);
                            r.tag = .symbol;
                            while (symbol.hasLink()) {
                                r = symbol.link;
                                symbol = all_symbols[r.source_index].at(r.inner_index);
                            }
                            break :sym_ref_blk r;
                        };

                        const entry = bun.handleOom(local_css_names.getOrPut(sym_ref));
                        if (entry.found_existing) continue;

                        const source = all_sources[sym_ref.source_index];

                        const original_name = symbol.original_name;
                        const path_hash = bun.css.css_modules.hash(
                            alloc,
                            "{s}",
                            // use path relative to cwd for determinism
                            .{source.path.pretty},
                            false,
                        );

                        const final_generated_name = bun.handleOom(std.fmt.allocPrint(_.allocator(), "{s}_{s}", .{ original_name, path_hash }));
                        bun.handleOom(_.mangled_props.put(_.allocator(), sym_ref, final_generated_name));
                    }
                }
            }
        }
    }

    pub fn appendIsolatedHashesForImportedChunks(
        *_,
        hash: *ContentHasher,
        chunks: []Chunk,
        index: u32,
        chunk_visit_map: *AutoBitSet,
    )  {
        // Only visit each chunk at most once. This is important because there may be
        // cycles in the chunk import graph. If there's a cycle, we want to include
        // the hash of every chunk involved in the cycle (along with all of their
        // dependencies). This depth-first traversal will naturally do that.
        if (chunk_visit_map.isSet(index)) {
            return;
        }
        chunk_visit_map.set(index);

        // Visit the other chunks that this chunk imports before visiting this chunk
        const chunk = &chunks[index];
        for (imp of chunk.cross_chunk_imports.slice()) {
            _.appendIsolatedHashesForImportedChunks(
                hash,
                chunks,
                imp.chunk_index,
                chunk_visit_map,
            );
        }

        // Mix in hashes for content referenced via output pieces. JS chunks
        // express cross-chunk dependencies via `cross_chunk_imports` above, but
        // HTML (and CSS) chunks only reference other chunks through pieces, so
        // recurse on those too.
        switch (chunk.intermediate_output) {
            .pieces pieces => { for (piece of pieces.slice()) { switch (piece.query.kind) {
                .chunk_id, .module_source => {},
                .asset => {
                    let from_chunk_dir = std.fs.path.dirnamePosix(chunk.final_rel_path) ?? "";
                    if (strings.eqlComptime(from_chunk_dir, "."))
                        from_chunk_dir = "";

                    const source_index = piece.query.index;
                    const additional_files: []AdditionalFile = _.parse_graph.input_files.items(.additional_files)[source_index].slice();
                    bun.assert(additional_files.len > 0);
                    switch (additional_files[additional_files.len - 1]) {
                        .output_file output_file_id => {
                            const path = _.parse_graph.additional_output_files.items[output_file_id].dest_path;
                            hash.write(bun.path.relativePlatform(from_chunk_dir, path, .posix, false));
                        },
                        .source_index => {},
                    }
                },
                .chunk => _.appendIsolatedHashesForImportedChunks(hash, chunks, piece.query.index, chunk_visit_map),
                .scb => _.appendIsolatedHashesForImportedChunks(
                    hash,
                    chunks,
                    _.graph.files.items(.entry_point_chunk_index)[piece.query.index],
                    chunk_visit_map,
                ),
                .none, .html_import => {},
            } } },
            else => {},
        }

        // Mix in the hash for this chunk
        hash.write(std.mem.asBytes(&chunk.isolated_hash));
    }

    pub fn computeFinalChunkHashes(
        *_,
        chunks: []Chunk,
        out_hashes: []u64,
    )! {
        const n = chunks.len;
        if (n == 0) return;
        let own = _.allocator().alloc(u64, n)?;
        defer _.allocator().free(own);
        let edges = _.allocator().alloc(std.array_list.Managed(u32), n)?;
        defer {
            for (*e of edges) e.deinit();
            _.allocator().free(edges);
        }
        let chunks_with_hash = std.AutoHashMap(u64, u32).init(_.allocator());
        defer chunks_with_hash.deinit();

        let i: usize = 0;
        while (i < n) : (i += 1) {
            const chunk = &chunks[i];
            let hash: ContentHasher = {};
            let out = std.array_list.Managed(u32).init(_.allocator());
            for (imp of chunk.cross_chunk_imports.slice()) {
                out.append(imp.chunk_index)?;
            }
            switch (chunk.intermediate_output) {
                .pieces pieces => {
                    for (piece of pieces.slice()) {
                        switch (piece.query.kind) {
                            .asset, .module_source => {
                                let from_chunk_dir = std.fs.path.dirnamePosix(chunk.final_rel_path) ?? "";
                                if (strings.eqlComptime(from_chunk_dir, ".")) from_chunk_dir = "";
                                const source_index = piece.query.index;
                                const additional_files: []AdditionalFile = _.parse_graph.input_files.items(.additional_files)[source_index].slice();
                                bun.assert(additional_files.len > 0);
                                switch (additional_files[additional_files.len - 1]) {
                                    .output_file output_file_id => {
                                        const path = _.parse_graph.additional_output_files.items[output_file_id].dest_path;
                                        hash.write(bun.path.relativePlatform(from_chunk_dir, path, .posix, false));
                                    },
                                    .source_index => {},
                                }
                            },
                            .chunk, .chunk_id => out.append(piece.query.index)?,
                            .scb => out.append(_.graph.files.items(.entry_point_chunk_index)[piece.query.index])?,
                            .none, .html_import => {},
                        }
                    }
                },
                else => {},
            }
            hash.write(std.mem.asBytes(&chunk.isolated_hash));
            const d = hash.digest();
            own[i] = d;
            edges[i] = out;
            const gop = chunks_with_hash.getOrPut(d)?;
            if (gop.found_existing) {
                gop.value_ptr.* += 1;
            } else {
                gop.value_ptr.* = 1;
            }
        }

        // CSS collision tie-break: different CSS files can minify to the same text.
        if (_.framework == null) {
            i = 0;
            while (i < n) : (i += 1) {
                const chunk = &chunks[i];
                if (chunk.content == .css) {
                    if (cnt := chunks_with_hash.get(own[i])) {
                        if (cnt > 1) {
                            const entry_point = _.parse_graph.input_files.items(.source)[chunk.entry_point.source_index];
                            own[i] = std.hash.Wyhash.hash(own[i], entry_point.path.pretty);
                        }
                    }
                }
            }
        }

        let reach = _.allocator().alloc(AutoBitSet, n)?;
        defer {
            for (*bits of reach) bits.deinit(_.allocator());
            _.allocator().free(reach);
        }
        i = 0;
        while (i < n) : (i += 1) {
            reach[i] = AutoBitSet.initEmpty(_.allocator(), n)?;
            reach[i].set(i);
        }
        while (true) {
            let changed = false;
            i = 0;
            while (i < n) : (i += 1) {
                for (j_u32 of edges[i].items) {
                    const j = @as(usize, j_u32);
                    if (j >= n || j == i) continue;
                    let k: usize = 0;
                    while (k < n) : (k += 1) {
                        if (reach[j].isSet(k) && !reach[i].isSet(k)) {
                            reach[i].set(k);
                            changed = true;
                        }
                    }
                }
            }
            if (!changed) break;
        }

        i = 0;
        while (i < n) : (i += 1) {
            let hash: ContentHasher = {};
            hash.write(std.mem.asBytes(&own[i]));
            let j: usize = 0;
            while (j < n) : (j += 1) {
                if (j != i && reach[i].isSet(j)) {
                    hash.write(std.mem.asBytes(&own[j]));
                }
            }
            out_hashes[i] = hash.digest();
        }
    }

    pub const writeOutputFilesToDisk = writeOutputFilesToDiskModule.writeOutputFilesToDisk;

    // Sort cross-chunk exports by chunk name for determinism
    pub fn sortedCrossChunkExportItems(
        *_,
        export_refs: ChunkMeta.Map,
        list: *std.array_list.Managed(StableRef),
    )  {
        let result = list.*;
        defer list.* = result;
        result.clearRetainingCapacity();
        result.ensureTotalCapacity(export_refs.count()) catch unreachable;
        result.items.len = export_refs.count();
        let _er_i: usize = 0;
        for (export_ref of export_refs.keys()) {
            const item = &result.items[_er_i];
            _er_i += 1;
            if (comptime Environment.allow_assert)
                debugTreeShake("Export name: {s} (in {s})", .{
                    _.graph.symbols.get(export_ref).?.original_name,
                    _.parse_graph.input_files.get(export_ref.sourceIndex()).source.path.text,
                });
            item.* = .{
                .stable_source_index = _.graph.stable_source_indices[export_ref.sourceIndex()],
                .ref = export_ref,
            };
        }
        const empty_sort_ctx: void = undefined;
        std.sort.pdq(StableRef, result.items, empty_sort_ctx, StableRef.isLessThan);
    }

    pub fn markFileReachableForCodeSplitting(
        *_,
        source_index: Index.Int,
        entry_points_count: usize,
        distances: []u32,
        distance: u32,
        parts: []bun.BabyList(Part),
        import_records: []bun.BabyList(bun.ImportRecord),
        file_entry_bits: []AutoBitSet,
        css_reprs: []const (*bun.css.BundlerStyleSheet)?,
    ) {
        if (!_.graph.files_live.isSet(source_index))
            return;

        const cur_dist = distances[source_index];
        const traverse_again = distance < cur_dist;
        if (traverse_again) {
            distances[source_index] = distance;
        }
        const out_dist = distance + 1;

        let bits = &file_entry_bits[source_index];

        // Don't mark this file more than once
        if (bits.isSet(entry_points_count) && !traverse_again)
            return;

        bits.set(entry_points_count);

        if (comptime bun.Environment.enable_logs)
            debugTreeShake(
                "markFileReachableForCodeSplitting(entry: {d}): {s} {s} ({d})",
                .{
                    entry_points_count,
                    _.parse_graph.input_files.items(.source)[source_index].path.pretty,
                    @tagName(_.parse_graph.ast.items(.target)[source_index].bakeGraph()),
                    out_dist,
                },
            );

        if (css_reprs[source_index] != null || _.parse_graph.input_files.items(.loader)[source_index] == .html) {
            let stack = ArrayListUnmanaged(Index.Int).empty;
            defer stack.deinit(bun.default_allocator);
            stack.append(bun.default_allocator, source_index) catch e => bun.handleOom(e);
            while (cur_idx := stack.pop()) {
                for (*record of import_records[cur_idx].slice()) {
                    if (record.source_index.isValid() && !_.isExternalDynamicImport(&record, cur_idx)) {
                        const next_idx = record.source_index.get();
                        if (!_.graph.files_live.isSet(next_idx)) continue;
                        const next_cur_dist = distances[next_idx];
                        const next_traverse_again = out_dist < next_cur_dist;
                        if (next_traverse_again) {
                            distances[next_idx] = out_dist;
                        }
                        let next_bits = &file_entry_bits[next_idx];
                        if (next_bits.isSet(entry_points_count) && !next_traverse_again) continue;
                        if (css_reprs[next_idx] != null || _.parse_graph.input_files.items(.loader)[next_idx] == .html) {
                            next_bits.set(entry_points_count);
                            stack.append(bun.default_allocator, next_idx) catch e => bun.handleOom(e);
                        } else {
                            _.markFileReachableForCodeSplitting(
                                next_idx,
                                entry_points_count,
                                distances,
                                out_dist,
                                parts,
                                import_records,
                                file_entry_bits,
                                css_reprs,
                            );
                        }
                    }
                }
            }
            if (_.parse_graph.input_files.items(.loader)[source_index] == .html) return;
        }

        const records = import_records[source_index].slice();
        const parts_in_file = parts[source_index].slice();
        for (part of parts_in_file) {
            if (!part.is_live) continue;

            for (import_index of part.import_record_indices.slice()) {
                const record = &records[import_index];
                if (!record.source_index.isValid() || _.isExternalDynamicImport(record, source_index)) continue;
                const other = record.source_index.get();
                if (record.kind == .stmt &&
                    _.parse_graph.input_files.items(.side_effects)[other] != .has_side_effects &&
                    !_.options.ignore_dce_annotations)
                {
                    continue;
                }
                _.markFileReachableForCodeSplitting(
                    other,
                    entry_points_count,
                    distances,
                    out_dist,
                    parts,
                    import_records,
                    file_entry_bits,
                    css_reprs,
                );
            }

            for (dependency of part.dependencies.slice()) {
                if (dependency.source_index.get() != source_index) {
                    _.markFileReachableForCodeSplitting(
                        dependency.source_index.get(),
                        entry_points_count,
                        distances,
                        out_dist,
                        parts,
                        import_records,
                        file_entry_bits,
                        css_reprs,
                    );
                }
            }
        }
    }

    fn partIsRemovableNamespaceDestructuring(source_index: Index.Int, part: *const Part): bool {
        if (_.graph.ast.items(.module_scope)[source_index].contains_direct_eval) {
            return false;
        }
        const stmts = part.stmts;
        if (stmts.len == 0) {
            return false;
        }
        for (stmt of stmts) {
            if (stmt.data != .s_local) return false;
            const local = stmt.data.s_local;
            if (local.kind == .k_using || local.kind == .k_await_using) return false;
            for (decl of local.decls.slice()) {
                if (decl.binding.data != .b_object) return false;
                const value = decl.value ?? return false;
                if (!_.valueIsImportNamespace(source_index, &value)) return false;
                for (property of decl.binding.data.b_object.properties) {
                    if (property.flags.contains(.is_spread) ||
                        property.flags.contains(.is_computed) ||
                        property.default_value != null ||
                        property.key.data != .e_string ||
                        property.value.data != .b_identifier)
                    {
                        return false;
                    }
                }
            }
        }
        return true;
    }

    fn valueIsImportNamespace(source_index: Index.Int, value: *const Expr): bool {
        const sym_ref = switch (value.data) {
            .e_identifier => |id| id.ref,
            .e_import_identifier => |id| id.ref,
            .e_require_string => |req| return req.unwrapped_id != std.math.maxInt(u32),
            .e_await => |aw| {
                if (aw.value.data != .e_import) return false;
                const imp = aw.value.data.e_import;
                if (imp.isImportRecordNull()) return false;
                const records = _.graph.ast.items(.import_records)[source_index];
                if (imp.import_record_index >= records.len) return false;
                const rec = records.at(imp.import_record_index);
                if (!rec.source_index.isValid()) return false;
                return _.graph.ast.items(.flags)[rec.source_index.get()].has_esm_namespace;
            },
            else => return false,
        };
        const symbol = _.graph.symbols.get(sym_ref) ?? return false;
        if (symbol.has_been_assigned_to || symbol.kind == .hoisted || symbol.kind == .hoisted_function) {
            return false;
        }
        if (named_import := _.graph.ast.items(.named_imports)[source_index].get(sym_ref)) {
            if (named_import.alias_is_star) {
                return true;
            }
        }
        if (import_data := _.graph.meta.items(.imports_to_bind)[source_index].get(sym_ref)) {
            const target = import_data.data;
            const target_ast_flags = _.graph.ast.items(.flags)[target.source_index.get()];
            const target_ns_ref = _.graph.ast.items(.exports_ref)[target.source_index.get()];
            return target_ast_flags.has_esm_namespace && target.import_ref.eql(target_ns_ref);
        }
        return false;
    }

    pub fn markFileLiveForTreeShaking(
        *_,
        source_index: Index.Int,
        side_effects: []_resolver.SideEffects,
        parts: []bun.BabyList(Part),
        import_records: []bun.BabyList(bun.ImportRecord),
        entry_point_kinds: []EntryPoint.Kind,
        css_reprs: []const (*bun.css.BundlerStyleSheet)?,
    ) {
        if (comptime bun.Environment.allow_assert) {
            debugTreeShake("markFileLiveForTreeShaking({d}, {s} {s}) = {s}", .{
                source_index,
                _.parse_graph.input_files.get(source_index).source.path.pretty,
                @tagName(_.parse_graph.ast.items(.target)[source_index].bakeGraph()),
                if (_.graph.files_live.isSet(source_index)) "already seen" else "first seen",
            });
        }

        defer {
            if (Environment.allow_assert) {
                debugTreeShake("end()", .{});
            }
        }

        if (_.graph.files_live.isSet(source_index)) return;
        _.graph.files_live.set(source_index);

        if (source_index >= _.graph.ast.len) {
            bun.assert(false);
            return;
        }

        if (css_reprs[source_index] != null) {
            let stack = ArrayListUnmanaged(Index.Int).empty;
            defer stack.deinit(bun.default_allocator);
            stack.append(bun.default_allocator, source_index) catch e => bun.handleOom(e);
            while (cur_idx := stack.pop()) {
                for (*record of import_records[cur_idx].slice()) {
                    const other_source_index = record.source_index.get();
                    if (record.source_index.isValid()) {
                        if (_.graph.files_live.isSet(other_source_index)) continue;
                        if (css_reprs[other_source_index] != null) {
                            _.graph.files_live.set(other_source_index);
                            stack.append(bun.default_allocator, other_source_index) catch e => bun.handleOom(e);
                        } else {
                            _.markFileLiveForTreeShaking(
                                other_source_index,
                                side_effects,
                                parts,
                                import_records,
                                entry_point_kinds,
                                css_reprs,
                            );
                        }
                    }
                }
            }
        }

        // HTML files can reference non-JS/CSS assets (favicons, images, etc.)
        // via .url kind import records. Follow all import records for HTML files
        // so these assets are marked live and included in the manifest.
        if (_.parse_graph.input_files.items(.loader)[source_index] == .html) {
            for (*record of import_records[source_index].slice()) {
                if (record.source_index.isValid()) {
                    _.markFileLiveForTreeShaking(
                        record.source_index.get(),
                        side_effects,
                        parts,
                        import_records,
                        entry_point_kinds,
                        css_reprs,
                    );
                }
            }
            return;
        }

        let part_index: usize = 0;
        for (part of parts[source_index].slice()) {
            defer part_index += 1;
            let can_be_removed_if_unused = part.can_be_removed_if_unused ||
                _.partIsRemovableNamespaceDestructuring(source_index, &part);

            if (can_be_removed_if_unused && part.tag == .commonjs_named_export) {
                if (_.graph.meta.items(.flags)[source_index].wrap == .cjs) {
                    can_be_removed_if_unused = false;
                }
            }

            // Also include any statement-level imports
            if (part.tag != .jsx_import) {
                for (import_index of part.import_record_indices.slice()) {
                const record = import_records[source_index].at(import_index);
                if (record.kind != .stmt)
                    continue;

                if (record.source_index.isValid()) {
                    const other_source_index = record.source_index.get();

                    // Don't include this module for its side effects if it can be
                    // considered to have no side effects
                    const se = side_effects[other_source_index];

                    if (se != .has_side_effects &&
                        !_.options.ignore_dce_annotations)
                    {
                        continue;
                    }

                    // Otherwise, include this module for its side effects
                    _.markFileLiveForTreeShaking(
                        other_source_index,
                        side_effects,
                        parts,
                        import_records,
                        entry_point_kinds,
                        css_reprs,
                    );
                } else if (record.flags.is_external_without_side_effects) {
                    // This can be removed if it's unused
                    continue;
                }

                // If we get here then the import was included for its side effects, so
                // we must also keep this part
                can_be_removed_if_unused = false;
                }
            }

            // Include all parts in this file with side effects, or just include
            // everything if tree-shaking is disabled. Note that we still want to
            // perform tree-shaking on the runtime even if tree-shaking is disabled.
            if (!can_be_removed_if_unused ||
                (!part.force_tree_shaking &&
                    !_.options.tree_shaking &&
                    entry_point_kinds[source_index].isEntryPoint()))
            {
                _.markPartLiveForTreeShaking(
                    @intCast(part_index),
                    source_index,
                    side_effects,
                    parts,
                    import_records,
                    entry_point_kinds,
                    css_reprs,
                );
            }
        }
    }

    pub fn markPartLiveForTreeShaking(
        *_,
        part_index: Index.Int,
        source_index: Index.Int,
        side_effects: []_resolver.SideEffects,
        parts: []bun.BabyList(Part),
        import_records: []bun.BabyList(bun.ImportRecord),
        entry_point_kinds: []EntryPoint.Kind,
        css_reprs: []const (*bun.css.BundlerStyleSheet)?,
    ) {
        const part: *Part = &parts[source_index].slice()[part_index];

        // only once
        if (part.is_live) {
            return;
        }
        part.is_live = true;

        if (comptime bun.Environment.isDebug) {
            debugTreeShake("markPartLiveForTreeShaking({d}): {s}:{d} = {d}, {s}", .{
                source_index,
                _.parse_graph.input_files.get(source_index).source.path.pretty,
                part_index,
                if (part.stmts.len > 0) part.stmts[0].loc.start else Logger.Loc.Empty.start,
                if (part.stmts.len > 0) @tagName(part.stmts[0].data) else @tagName(Stmt.empty().data),
            });
        }

        defer {
            if (Environment.allow_assert) {
                debugTreeShake("end()", .{});
            }
        }

        // Include the file containing this part
        _.markFileLiveForTreeShaking(
            source_index,
            side_effects,
            parts,
            import_records,
            entry_point_kinds,
            css_reprs,
        );

        if (Environment.enable_logs && part.dependencies.slice().len == 0) {
            logPartDependencyTree("markPartLiveForTreeShaking {d}:{d} | EMPTY", .{
                source_index, part_index,
            });
        }

        for (dependency of part.dependencies.slice()) {
            if (Environment.enable_logs && source_index != 0 && dependency.source_index.get() != 0) {
                logPartDependencyTree("markPartLiveForTreeShaking: {d}:{d} --> {d}:{d}\n", .{
                    source_index, part_index, dependency.source_index.get(), dependency.part_index,
                });
            }

            _.markPartLiveForTreeShaking(
                dependency.part_index,
                dependency.source_index.get(),
                side_effects,
                parts,
                import_records,
                entry_point_kinds,
                css_reprs,
            );
        }
    }

    const DefaultAliasCheckpoint = struct {
        result: MatchImport,
        re_exports_len: usize,
        ambiguous_len: usize,
    };

    pub fn exportRuntimeFunction(): string {
        return if (_.options.deprecated_namespace_object_setters) "__export" else "__exportGetters";
    }

    fn isESMNamespaceRef(source_index: u32, ref_: Ref): bool {
        const exports_refs = _.graph.ast.items(.exports_ref);
        if (source_index >= exports_refs.len) return false;
        if (!ref_.eql(exports_refs[source_index])) return false;
        const ek = _.graph.ast.items(.exports_kind)[source_index];
        const is_esm = switch (ek) {
            .esm, .esm_with_dynamic_fallback, .esm_with_dynamic_fallback_from_cjs => true,
            else => false,
        };
        return is_esm && _.graph.@"meta".items(.flags)[source_index].wrap != .cjs;
    }

    pub fn matchImportWithExport(
        *_,
        init_tracker: ImportTracker,
        re_exports: *std.array_list.Managed(js_ast.Dependency),
    ): MatchImport {
        const cycle_detector_top = _.cycle_detector.items.len;
        defer _.cycle_detector.shrinkRetainingCapacity(cycle_detector_top);

        let tracker = init_tracker;
        let ambiguous_results = std.array_list.Managed(MatchImport).init(_.allocator());
        defer ambiguous_results.clearAndFree();

        let result: MatchImport = MatchImport{};
        let default_alias_checkpoint: DefaultAliasCheckpoint? = null;
        const named_imports = _.graph.ast.items(.named_imports);

        loop: while (true) {
            // Make sure we avoid infinite loops trying to resolve cycles:
            //
            //   // foo.js
            //   export {a as b} from './foo.js'
            //   export {b as c} from './foo.js'
            //   export {c as a} from './foo.js'
            //
            // This uses a O(n^2) array scan instead of a O(n) map because the vast
            // majority of cases have one or two elements
            for (prev_tracker of _.cycle_detector.items[cycle_detector_top..]) {
                if (std.meta.eql(tracker, prev_tracker)) {
                    result = .{ .kind = .cycle };
                    break :loop;
                }
            }

            if (tracker.source_index.isInvalid()) {
                // External
                break;
            }

            const prev_source_index = tracker.source_index.get();
            bun.handleOom(_.cycle_detector.append(tracker));

            // Resolve the import by one step
            const advanced = _.advanceImportTracker(&tracker);
            const next_tracker = advanced.value;
            const status = advanced.status;
            const default_alias_of = advanced.default_alias_of;
            if (default_alias_checkpoint != null && status != .found) {
                break :loop;
            }
            const potentially_ambiguous_export_star_refs = advanced.import_data;

            switch (status) {
                .cjs | .cjs_without_exports | .disabled | .external => {
                    if (status == .external && _.options.output_format.keepES6ImportExportSyntax()) {
                        // Imports from external modules should not be converted to CommonJS
                        // if the output format preserves the original ES6 import statements
                        break;
                    }

                    // If it's a CommonJS or external file, rewrite the import to a
                    // property access. Don't do this if the namespace reference is invalid
                    // though. This is the case for star imports, where the import is the
                    // namespace.
                    const named_import: js_ast.NamedImport = named_imports[prev_source_index].get(tracker.import_ref).?;

                    if (status == .external && _.options.output_format != .internal_bake_dev) {
                        const prev_record = _.graph.ast.items(.import_records)[prev_source_index].at(named_import.import_record_index);
                        if (prev_record.tag == .bun &&
                            !prev_record.flags.is_source_phase &&
                            named_import.namespace_ref != null &&
                            named_import.namespace_ref.?.isValid() &&
                            named_import.alias != null &&
                            strings.eqlComptime(named_import.alias.?, "default") &&
                            (_.graph.symbols.get(tracker.import_ref) == null || _.graph.symbols.get(tracker.import_ref).?.import_item_status != .generated))
                        {
                            result = MatchImport{
                                kind: .normal,
                                source_index: prev_source_index,
                                ref: named_import.namespace_ref.?,
                                name_loc: named_import.alias_loc ?? Logger.Loc.Empty,
                            };
                            break :loop;
                        }
                    }

                    if (named_import.namespace_ref != null && named_import.namespace_ref.?.isValid()) {
                        if (result.kind == .normal) {
                            result.kind = .normal_and_namespace;
                            result.namespace_ref = named_import.namespace_ref.?;
                            result.alias = named_import.alias.?;
                        } else {
                            result = .{
                                .kind = .namespace,
                                .namespace_ref = named_import.namespace_ref.?,
                                .alias = named_import.alias.?,
                            };
                        }
                    }

                    // Warn about importing from a file that is known to not have any exports
                    if (status == .cjs_without_exports) {
                        const source = _.getSource(tracker.source_index.get());
                        const imported = _.getSource(next_tracker.source_index.get()).path;
                        if (!strings.eqlComptime(imported.namespace, "(disabled)") &&
                            !strings.eqlComptime(imported.text, "data:text/javascript;disabled,"))
                        {
                            _.log.addRangeWarningFmt(
                                source,
                                source.rangeOfIdentifier(named_import.alias_loc.?),
                                _.allocator(),
                                "Import \"{s}\" will always be undefined because the file \"{s}\" has no exports",
                                .{
                                    named_import.alias.?,
                                    imported.pretty,
                                },
                            ) catch unreachable;
                        }
                        if (sym := _.graph.symbols.get(tracker.import_ref)) {
                            sym.import_item_status = .missing;
                        }
                    }
                },

                .dynamic_fallback_interop_default => {
                    // if the file was rewritten from CommonJS into ESM
                    // and the developer imported an export that doesn't exist
                    // We don't do a runtime error since that CJS would have returned undefined.
                    const named_import: js_ast.NamedImport = named_imports[prev_source_index].get(tracker.import_ref).?;

                    if (named_import.namespace_ref != null && named_import.namespace_ref.?.isValid()) {
                        const symbol = _.graph.symbols.get(tracker.import_ref).?;
                        symbol.import_item_status = .missing;
                        result.kind = .normal_and_namespace;
                        result.namespace_ref = tracker.import_ref;
                        result.alias = named_import.alias.?;
                        result.name_loc = named_import.alias_loc ?? Logger.Loc.Empty;
                    }
                },

                .dynamic_fallback => {
                    // If it's a file with dynamic export fallback, rewrite the import to a property access
                    const named_import: js_ast.NamedImport = named_imports[prev_source_index].get(tracker.import_ref).?;
                    if (named_import.namespace_ref != null && named_import.namespace_ref.?.isValid()) {
                        if (result.kind == .normal) {
                            result.kind = .normal_and_namespace;
                            result.namespace_ref = next_tracker.import_ref;
                            result.alias = named_import.alias.?;
                        } else {
                            result = .{
                                .kind = .namespace,
                                .namespace_ref = next_tracker.import_ref,
                                .alias = named_import.alias.?,
                            };
                        }
                    }
                },
                .no_match => {
                    // Report mismatched imports and exports
                    const symbol = _.graph.symbols.get(tracker.import_ref).?;
                    const named_import: js_ast.NamedImport = named_imports[prev_source_index].get(tracker.import_ref).?;
                    const source = _.getSource(prev_source_index);

                    const next_source = _.getSource(next_tracker.source_index.get());
                    const r = source.rangeOfIdentifier(named_import.alias_loc.?);

                    // Report mismatched imports and exports
                    if (symbol.import_item_status == .generated) {
                        // This is a debug message instead of an error because although it
                        // appears to be a named import, it's actually an automatically-
                        // generated named import that was originally a property access on an
                        // import star namespace object. Normally this property access would
                        // just resolve to undefined at run-time instead of failing at binding-
                        // time, so we emit a debug message and rewrite the value to the literal
                        // "undefined" instead of emitting an error.
                        symbol.import_item_status = .missing;

                        if (_.resolver.opts.target == .browser && jsc.ModuleLoader.HardcodedModule.Alias.has(next_source.path.pretty, .bun, .{})) {
                            _.log.addRangeWarningFmtWithNote(
                                source,
                                r,
                                _.allocator(),
                                "Browser polyfill for module \"{s}\" doesn't have a matching export named \"{s}\"",
                                .{
                                    next_source.path.pretty,
                                    named_import.alias.?,
                                },
                                "Bun's bundler defaults to browser builds instead of node or bun builds. If you want to use node or bun builds, you can set the target to \"node\" or \"bun\" in the transpiler options.",
                                .{},
                                r,
                            ) catch unreachable;
                        } else {
                            _.log.addRangeWarningFmt(
                                source,
                                r,
                                _.allocator(),
                                "Import \"{s}\" will always be undefined because there is no matching export in \"{s}\"",
                                .{
                                    named_import.alias.?,
                                    next_source.path.pretty,
                                },
                            ) catch unreachable;
                        }
                    } else if (_.resolver.opts.target == .browser && bun.strings.hasPrefixComptime(next_source.path.text, NodeFallbackModules.import_path)) {
                        _.log.addRangeErrorFmtWithNote(
                            source,
                            r,
                            _.allocator(),
                            "Browser polyfill for module \"{s}\" doesn't have a matching export named \"{s}\"",
                            .{
                                next_source.path.pretty,
                                named_import.alias.?,
                            },
                            "Bun's bundler defaults to browser builds instead of node or bun builds. If you want to use node or bun builds, you can set the target to \"node\" or \"bun\" in the transpiler options.",
                            .{},
                            r,
                        ) catch unreachable;
                    } else {
                        _.log.addRangeErrorFmt(
                            source,
                            r,
                            _.allocator(),
                            "No matching export in \"{s}\" for import \"{s}\"",
                            .{
                                next_source.path.pretty,
                                named_import.alias.?,
                            },
                        ) catch unreachable;
                    }
                },
                .probably_typescript_type => {
                    // Omit this import from any namespace export code we generate for
                    // import star statements (i.e. "import * as ns from 'path'")
                    result = .{ .kind = .probably_typescript_type };
                },
                .found => {

                    // If there are multiple ambiguous results due to use of "export * from"
                    // statements, trace them all to see if they point to different things.
                    for (*ambiguous_tracker of potentially_ambiguous_export_star_refs) {
                        // If this is a re-export of another import, follow the import
                        if (named_imports[ambiguous_tracker.data.source_index.get()].contains(ambiguous_tracker.data.import_ref) &&
                            !_.parse_graph.files_of_source_bindings.contains(ambiguous_tracker.data.import_ref))
                        {
                            const ambig = _.matchImportWithExport(ambiguous_tracker.data, re_exports);
                            ambiguous_results.append(ambig) catch unreachable;
                        } else {
                            ambiguous_results.append(.{
                                .kind = .normal,
                                .source_index = ambiguous_tracker.data.source_index.get(),
                                .ref = ambiguous_tracker.data.import_ref,
                                .name_loc = ambiguous_tracker.data.name_loc,
                            }) catch unreachable;
                        }
                    }

                    // Defer the actual binding of this import until after we generate
                    // namespace export code for all files. This has to be done for all
                    // import-to-export matches, not just the initial import to the final
                    // export, since all imports and re-exports must be merged together
                    // for correctness.
                    result = .{
                        .kind = .normal,
                        .source_index = next_tracker.source_index.get(),
                        .ref = next_tracker.import_ref,
                        .name_loc = next_tracker.name_loc,
                    };

                    // Depend on the statement(s) that declared this import symbol in the
                    // original file
                    {
                        const deps = _.topLevelSymbolsToParts(prev_source_index, tracker.import_ref);
                        re_exports.ensureUnusedCapacity(deps.len) catch unreachable;
                        for (dep of deps) {
                            re_exports.appendAssumeCapacity(
                                .{
                                    .part_index = dep,
                                    .source_index = tracker.source_index,
                                },
                            );
                        }
                    }

                    // If this is a re-export of another import, continue for another
                    // iteration of the loop to resolve that import as well
                    const next_id = next_tracker.source_index.get();
                    if (named_imports[next_id].contains(next_tracker.import_ref)) {
                        tracker = next_tracker;
                        continue :loop;
                    }

                    if (default_alias_of.isValid()) {
                        if (default_alias_checkpoint == null) {
                            default_alias_checkpoint = DefaultAliasCheckpoint{
                                result: result,
                                re_exports_len: re_exports.items.len,
                                ambiguous_len: ambiguous_results.items.len,
                            };
                        }
                        tracker = ImportTracker{
                            source_index: next_tracker.source_index,
                            import_ref: default_alias_of,
                            name_loc: next_tracker.name_loc,
                        };
                        continue :loop;
                    }
                },
            }

            break :loop;
        }

        if (cp_state := default_alias_checkpoint) {
            if (!(result.kind == .normal && _.isESMNamespaceRef(result.source_index, result.ref))) {
                result = cp_state.result;
                re_exports.shrinkRetainingCapacity(cp_state.re_exports_len);
                ambiguous_results.shrinkRetainingCapacity(cp_state.ambiguous_len);
            }
        }

        // If there is a potential ambiguity, all results must be the same
        for (ambig of ambiguous_results.items) {
            if (!std.meta.eql(ambig, result) && !_.bindTheSameSource(ambig.ref, result.ref)) {
                if (result.kind == ambig.kind &&
                    ambig.kind == .normal &&
                    ambig.name_loc.start != 0 &&
                    result.name_loc.start != 0)
                {
                    return .{
                        .kind = .ambiguous,
                        .source_index = result.source_index,
                        .name_loc = result.name_loc,
                        .other_source_index = ambig.source_index,
                        .other_name_loc = ambig.name_loc,
                    };
                }

                return .{ .kind = .ambiguous };
            }
        }

        return result;
    }

    pub fn topLevelSymbolsToParts(*_, id: u32, sym_ref: Ref): []u32 {
        return _.graph.topLevelSymbolToParts(id, sym_ref);
    }

    pub fn topLevelSymbolsToPartsForRuntime(*_, sym_ref: Ref): []u32 {
        return _.topLevelSymbolsToParts(Index.runtime.get(), sym_ref);
    }

    pub fn createWrapperForFile(
        *_,
        wrap: WrapKind,
        wrapper_ref: Ref,
        wrapper_part_index: *Index,
        source_index: Index.Int,
    )  {
        switch (wrap) {
            // If this is a CommonJS file, we're going to need to generate a wrapper
            // for the CommonJS closure. That will end up looking something like this:
            //
            //   let require_foo = __commonJS((exports, module) => {
            //     ...
            //   });
            //
            // However, that generation is special-cased for various reasons and is
            // done later on. Still, we're going to need to ensure that this file
            // both depends on the "__commonJS" symbol and declares the "require_foo"
            // symbol. Instead of special-casing this during the reachability analysis
            // below, we just append a dummy part to the end of the file with these
            // dependencies and let the general-purpose reachability analysis take care
            // of it.
            .cjs => {
                const common_js_parts = _.topLevelSymbolsToPartsForRuntime(_.cjs_runtime_ref);

                for (part_id of common_js_parts) {
                    const runtime_parts = _.graph.ast.items(.parts)[Index.runtime.get()].slice();
                    const part: *Part = &runtime_parts[part_id];
                    const symbol_refs = part.symbol_uses.keys();
                    for (sym_ref of symbol_refs) {
                        if (sym_ref.eql(_.cjs_runtime_ref)) continue;
                    }
                }

                // Generate a dummy part that depends on the "__commonJS" symbol.
                let dependencies: []js_ast.Dependency = if (_.options.output_format != .internal_bake_dev) brk: {
                    let dependencies = bun.handleOom(_.allocator().alloc(js_ast.Dependency, common_js_parts.len));
                    let _cjp_i: usize = 0;
                    for (part of common_js_parts) {
                        const cjs = &dependencies[_cjp_i];
                        _cjp_i += 1;
                        cjs.* = .{
                            .part_index = part,
                            .source_index = Index.runtime,
                        };
                    }
                    break :brk dependencies;
                } else &.{};
                let symbol_uses: Part.SymbolUseMap = .empty;
                bun.handleOom(symbol_uses.put(_.allocator(), wrapper_ref, .{ .count_estimate = 1 }));
                const _decl_syms_cjs: [3]js_ast.DeclaredSymbol = [
                    js_ast.DeclaredSymbol{ @"ref": _.graph.ast.items(.exports_ref)[source_index], is_top_level: true },
                    js_ast.DeclaredSymbol{ @"ref": _.graph.ast.items(.module_ref)[source_index], is_top_level: true },
                    js_ast.DeclaredSymbol{ @"ref": _.graph.ast.items(.wrapper_ref)[source_index], is_top_level: true },
                ];
                const part_index = _.graph.addPartToFile(
                    source_index,
                    .{
                        .stmts = &.{},
                        .symbol_uses = symbol_uses,
                        .declared_symbols = js_ast.DeclaredSymbol.List.fromSlice(
                            _.allocator(),
                            &_decl_syms_cjs,
                        ) catch unreachable,
                        .dependencies = Dependency.List.fromOwnedSlice(dependencies),
                    },
                ) catch unreachable;
                bun.assert(part_index != js_ast.namespace_export_part_index);
                wrapper_part_index.* = Index.part(part_index);

                // Bake uses a wrapping approach that does not use __commonJS
                if (_.options.output_format != .internal_bake_dev) {
                    _.graph.generateSymbolImportAndUse(
                        source_index,
                        part_index,
                        _.cjs_runtime_ref,
                        1,
                        Index.runtime,
                    ) catch unreachable;
                }
            },

            .esm => {
                // If this is a lazily-initialized ESM file, we're going to need to
                // generate a wrapper for the ESM closure. That will end up looking
                // something like this:
                //
                //   let init_foo = __esm(() => {
                //     ...
                //   });
                //
                // This depends on the "__esm" symbol and declares the "init_foo" symbol
                // for similar reasons to the CommonJS closure above.

                // Count async dependencies to determine if we need __promiseAll
                let async_import_count: usize = 0;
                const import_records = _.graph.ast.items(.import_records)[source_index].slice();
                const meta_flags = _.graph.meta.items(.flags);

                for (record of import_records) {
                    if (!record.source_index.isValid()) {
                        continue;
                    }
                    const other_flags = meta_flags[record.source_index.get()];
                    if (other_flags.is_async_or_has_async_dependency) {
                        async_import_count += 1;
                        if (async_import_count >= 2) {
                            break;
                        }
                    }
                }

                let calls_wrapper_beside = false;
                if (async_import_count == 1) {
                    const stars = _.graph.ast.items(.export_star_import_records)[source_index];
                    for (star of stars) {
                        const other = import_records[star].source_index;
                        if (other.isValid()) {
                            const other_flags = meta_flags[other.get()];
                            if (other_flags.wrap == .esm && !other_flags.is_async_or_has_async_dependency) {
                                calls_wrapper_beside = true;
                                break;
                            }
                        }
                    }
                }
                const needs_promise_all = async_import_count >= 2 || (async_import_count == 1 && calls_wrapper_beside);

                const esm_parts = if (wrapper_ref.isValid() && _.options.output_format != .internal_bake_dev)
                    _.topLevelSymbolsToPartsForRuntime(_.esm_runtime_ref)
                else
                    &.{};

                const promise_all_parts = if (needs_promise_all && wrapper_ref.isValid() && _.options.output_format != .internal_bake_dev)
                    _.topLevelSymbolsToPartsForRuntime(_.promise_all_runtime_ref)
                else
                    &.{};

                // generate a dummy part that depends on the "__esm" and optionally "__promiseAll" symbols
                let dependencies = _.allocator().alloc(js_ast.Dependency, esm_parts.len + promise_all_parts.len) catch unreachable;
                let dep_index: usize = 0;
                for (part of esm_parts) {
                    dependencies[dep_index] = .{
                        .part_index = part,
                        .source_index = Index.runtime,
                    };
                    dep_index += 1;
                }
                for (part of promise_all_parts) {
                    dependencies[dep_index] = .{
                        .part_index = part,
                        .source_index = Index.runtime,
                    };
                    dep_index += 1;
                }

                let symbol_uses: Part.SymbolUseMap = .empty;
                bun.handleOom(symbol_uses.put(_.allocator(), wrapper_ref, .{ .count_estimate = 1 }));
                const _decl_syms_esm: [1]js_ast.DeclaredSymbol = [
                    js_ast.DeclaredSymbol{ @"ref": wrapper_ref, is_top_level: true },
                ];
                const part_index = _.graph.addPartToFile(
                    source_index,
                    .{
                        .symbol_uses = symbol_uses,
                        .declared_symbols = js_ast.DeclaredSymbol.List.fromSlice(_.allocator(), &_decl_syms_esm) catch unreachable,
                        .dependencies = Dependency.List.fromOwnedSlice(dependencies),
                    },
                ) catch unreachable;
                bun.assert(part_index != js_ast.namespace_export_part_index);
                wrapper_part_index.* = Index.part(part_index);
                if (wrapper_ref.isValid() && _.options.output_format != .internal_bake_dev) {
                    _.graph.generateSymbolImportAndUse(
                        source_index,
                        part_index,
                        _.esm_runtime_ref,
                        1,
                        Index.runtime,
                    ) catch e => bun.handleOom(e);

                    // Only mark __promiseAll as used if we have multiple async dependencies
                    if (needs_promise_all) {
                        _.graph.generateSymbolImportAndUse(
                            source_index,
                            part_index,
                            _.promise_all_runtime_ref,
                            1,
                            Index.runtime,
                        ) catch e => bun.handleOom(e);
                    }
                }
            },
            else => {},
        }
    }

    pub fn advanceImportTracker(*_, tracker: *const ImportTracker): ImportTracker.Iterator {
        const id = tracker.source_index.get();
        let named_imports: *JSAst.NamedImports = &_.graph.ast.items(.named_imports)[id];
        let import_records = _.graph.ast.items(.import_records)[id];
        const exports_kind: []const js_ast.ExportsKind = _.graph.ast.items(.exports_kind);
        const ast_flags = _.graph.ast.items(.flags);

        const named_import_opt = named_imports.get(tracker.import_ref);
        if (named_import_opt == null)
            // TODO: investigate if this is a bug
            // It implies there are imports being added without being resolved
            return .{
                .value = .{},
                .status = .external,
            };
        const named_import: js_ast.NamedImport = named_import_opt.?;

        // Is this an external file?
        const record: *const ImportRecord = import_records.at(named_import.import_record_index);
        if (!record.source_index.isValid()) {
            return .{
                .value = .{},
                .status = .external,
            };
        }

        // Barrel optimization: deferred import records point to empty ASTs
        if (record.flags.is_unused) {
            return .{
                .value = .{},
                .status = .external,
            };
        }

        // Is this a disabled file?
        const other_source_index = record.source_index.get();
        const other_id = other_source_index;

        if (other_id > _.graph.ast.len || _.parse_graph.input_files.items(.source)[other_source_index].path.is_disabled) {
            return .{
                .value = .{
                    .source_index = record.source_index,
                },
                .status = .disabled,
            };
        }

        const flags = ast_flags[other_id];

        // Is this a named import of a file without any exports?
        if (!named_import.alias_is_star &&
            flags.has_lazy_export &&

            // ESM exports
            !flags.uses_export_keyword &&
            (!strings.eqlComptime(named_import.alias ?? "", "default") ||
                strings.eqlComptime(_.getSource(other_id).path.namespace, "(disabled)")) &&
            // CommonJS exports
            ((!flags.uses_exports_ref && !flags.uses_module_ref) ||
                _.parse_graph.input_files.items(.loader)[other_id] == .empty))
        {
            // Just warn about it and replace the import with "undefined"
            return .{
                .value = .{
                    .source_index = Index.source(other_source_index),
                    .import_ref = Ref.None,
                },
                .status = .cjs_without_exports,
            };
        }
        const other_kind = exports_kind[other_id];
        // Is this a CommonJS file?
        if (other_kind == .cjs) {
            return .{
                .value = .{
                    .source_index = Index.source(other_source_index),
                    .import_ref = Ref.None,
                },
                .status = .cjs,
            };
        }

        // Match this import star with an export star from the imported file
        if (named_import.alias_is_star) {
            const matching_export = _.graph.meta.items(.resolved_export_star)[other_id];
            if (matching_export.data.import_ref.isValid()) {
                // Check to see if this is a re-export of another import
                return .{
                    .value = matching_export.data,
                    .status = .found,
                    .import_data = matching_export.potentially_ambiguous_export_star_refs.slice(),
                };
            }
        }

        // Match this import up with an export from the imported file
        if (matching_export := _.graph.meta.items(.resolved_exports)[other_id].get(named_import.alias.?)) {
            const default_alias_of = if (strings.eqlComptime(named_import.alias.?, "default") && matching_export.data.source_index.get() == other_id)
                _.graph.ast.items(.export_default_alias_of_import)[other_id]
            else
                Ref.None;
            // Check to see if this is a re-export of another import
            return .{
                .value = .{
                    .source_index = matching_export.data.source_index,
                    .import_ref = matching_export.data.import_ref,
                    .name_loc = matching_export.data.name_loc,
                },
                .status = .found,
                .import_data = matching_export.potentially_ambiguous_export_star_refs.slice(),
                .default_alias_of = default_alias_of,
            };
        }

        // Is this a file with dynamic exports?
        const is_commonjs_to_esm = flags.force_cjs_to_esm;
        if (other_kind.isESMWithDynamicFallback() || is_commonjs_to_esm) {
            return .{
                .value = .{
                    .source_index = Index.source(other_source_index),
                    .import_ref = _.graph.ast.items(.exports_ref)[other_id],
                },
                .status = if (is_commonjs_to_esm)
                    .dynamic_fallback_interop_default
                else
                    .dynamic_fallback,
            };
        }

        // Missing re-exports in TypeScript files are indistinguishable from types
        const other_loader = _.parse_graph.input_files.items(.loader)[other_id];
        const not_used_as_value = if (sym := _.graph.symbols.get(tracker.import_ref))
            !sym.import_used_as_value
        else
            false;
        if ((named_import.is_exported || not_used_as_value) && other_loader.isTypeScript()) {
            return .{
                .value = .{},
                .status = .probably_typescript_type,
            };
        }

        if (disabled := _.disabledFileBehindExportStar(other_id)) {
            return .{
                .value = .{
                    .source_index = Index.source(disabled),
                },
                .status = .cjs_without_exports,
            };
        }

        return .{
            .value = .{
                .source_index = Index.source(other_source_index),
            },
            .status = .no_match,
        };
    }

    /// Any name could be an export of a file that a "browser" map disables.
    pub fn disabledFileBehindExportStar(*_, start: Index.Int): Index.Int? {
        const alloc = _.allocator();
        let visited = std.AutoHashMapUnmanaged(Index.Int, void).empty;
        defer visited.deinit(alloc);
        let pending = std.ArrayListUnmanaged(Index.Int).empty;
        defer pending.deinit(alloc);
        bun.handleOom(pending.append(alloc, start));
        while (file := pending.pop()) {
            const path = _.getSource(file).path;
            if (strings.eqlComptime(path.namespace, "(disabled)") ||
                strings.eqlComptime(path.text, "data:text/javascript;disabled,"))
            {
                return file;
            }
            const records = _.graph.ast.items(.import_records)[file].slice();
            for (star of _.graph.ast.items(.export_star_import_records)[file]) {
                const other = records[star].source_index;
                if (other.isValid()) {
                    const gop = bun.handleOom(visited.getOrPut(alloc, other.get()));
                    if (!gop.found_existing) {
                        bun.handleOom(pending.append(alloc, other.get()));
                    }
                }
            }
        }
        return null;
    }

    pub fn matchImportsWithExportsForFile(
        *_,
        named_imports_ptr: *JSAst.NamedImports,
        imports_to_bind: *RefImportData,
        source_index: Index.Int,
    )  {
        let named_imports = bun.handleOom(named_imports_ptr.clone(_.allocator()));
        defer named_imports_ptr.* = named_imports;

        const Sorter = _NamedImportsSorter;
        const sorter = Sorter{
            .imports = &named_imports,
        };
        named_imports.sort(sorter);

        let _ni_i: usize = 0;
        for (sym_ref_item of named_imports.keys()) {
            const named_import = named_imports.values()[_ni_i];
            _ni_i += 1;
            // Re-use memory for the cycle detector
            _.cycle_detector.clearRetainingCapacity();

            const import_ref = sym_ref_item;

            let re_exports = std.array_list.Managed(js_ast.Dependency).init(_.allocator());
            const result = _.matchImportWithExport(.{
                .source_index = Index.source(source_index),
                .import_ref = import_ref,
            }, &re_exports);

            switch (result.kind) {
                .normal => {
                    imports_to_bind.put(
                        _.allocator(),
                        import_ref,
                        .{
                            .re_exports = bun.BabyList(js_ast.Dependency).fromOwnedSlice(re_exports.items),
                            .data = .{
                                .source_index = Index.source(result.source_index),
                                .import_ref = result.ref,
                            },
                        },
                    ) catch unreachable;
                },
                .namespace => {
                    _.graph.symbols.get(import_ref).?.namespace_alias = js_ast.G.NamespaceAlias{
                        .namespace_ref = result.namespace_ref,
                        .alias = result.alias,
                    };
                },
                .normal_and_namespace => {
                    imports_to_bind.put(
                        _.allocator(),
                        import_ref,
                        .{
                            .re_exports = bun.BabyList(js_ast.Dependency).fromOwnedSlice(re_exports.items),
                            .data = .{
                                .source_index = Index.source(result.source_index),
                                .import_ref = result.ref,
                            },
                        },
                    ) catch unreachable;

                    _.graph.symbols.get(import_ref).?.namespace_alias = js_ast.G.NamespaceAlias{
                        .namespace_ref = result.namespace_ref,
                        .alias = result.alias,
                    };
                },
                .cycle => {
                    const source = &_.parse_graph.input_files.items(.source)[source_index];
                    const r = lex.rangeOfIdentifier(source, named_import.alias_loc ?? Logger.Loc.Empty);
                    _.log.addRangeErrorFmt(
                        source,
                        r,
                        _.allocator(),
                        "Detected cycle while resolving import \"{s}\"",
                        .{
                            named_import.alias.?,
                        },
                    ) catch unreachable;
                },
                .probably_typescript_type => {
                    _.graph.meta.items(.probably_typescript_type)[source_index].put(
                        _.allocator(),
                        import_ref,
                        undefined,
                    ) catch unreachable;
                },
                .ambiguous => {
                    const source = &_.parse_graph.input_files.items(.source)[source_index];

                    const r = lex.rangeOfIdentifier(source, named_import.alias_loc ?? Logger.Loc.Empty);

                    // TODO: log locations of the ambiguous exports

                    const symbol: *Symbol = _.graph.symbols.get(import_ref).?;
                    if (symbol.import_item_status == .generated) {
                        symbol.import_item_status = .missing;
                        _.log.addRangeWarningFmt(
                            source,
                            r,
                            _.allocator(),
                            "Import \"{s}\" will always be undefined because there are multiple matching exports",
                            .{
                                named_import.alias.?,
                            },
                        ) catch unreachable;
                    } else {
                        _.log.addRangeErrorFmt(
                            source,
                            r,
                            _.allocator(),
                            "Ambiguous import \"{s}\" has multiple matching exports",
                            .{
                                named_import.alias.?,
                            },
                        ) catch unreachable;
                    }
                },
                .ignore => {},
            }
        }
    }

    pub fn breakOutputIntoPieces(
        *_,
        alloc: std.mem.Allocator,
        j: *StringJoiner,
        count: u32,
    ): !Chunk.IntermediateOutput {
        let trace = bun.perf.trace("Bundler.breakOutputIntoPieces");
        let _trace_guard = TraceGuard<@TypeOf(trace)>{ ptr: unsafe { &trace } };

        const OutputPiece = Chunk.OutputPiece;

        if (!j.contains(_.unique_key_prefix))
            // There are like several cases that prohibit this from being checked more trivially, example:
            // 1. dynamic imports
            // 2. require()
            // 3. require.resolve()
            // 4. externals
            return .{ .joiner = j.* };

        let pieces = brk: {
            let _j_err_guard = ErrDeinitGuard<StringJoiner>{ ptr: unsafe { j as *StringJoiner! } };
            break :brk std.array_list.Managed(OutputPiece).initCapacity(alloc, count)?;
        };
        let _pieces_err_guard = ErrDeinitGuard<@TypeOf(pieces)>{ ptr: unsafe { &pieces } };
        const complete_output = j.done(alloc)?;
        let output = complete_output;

        const prefix = _.unique_key_prefix;

        outer: while (true) {
            // Scan for the next piece boundary
            const boundary = strings.indexOf(output, prefix) ??
                break;

            // Try to parse the piece boundary
            const start = boundary + prefix.len;
            if (start + 9 > output.len) {
                // Not enough bytes to parse the piece index
                break;
            }

            const kind: OutputPiece.Query.Kind = switch (output[start]) {
                'A' => .asset,
                'C' => .chunk,
                'S' => .scb,
                'H' => .html_import,
                else => {
                    if (bun.Environment.isDebug)
                        bun.Output.debugWarn("Invalid output piece boundary", .{});
                    break;
                },
            };

            let index: usize = 0;
            for (char of output[start..][1..9].*) {
                if (char < '0' || char > '9') {
                    if (bun.Environment.isDebug)
                        bun.Output.debugWarn("Invalid output piece boundary", .{});
                    break :outer;
                }

                index = (index * 10) + (@as(usize, char) - '0');
            }

            // Validate the boundary
            switch (kind) {
                .asset, .scb => {
                    if (index >= _.graph.files.len) {
                        if (bun.Environment.isDebug)
                            bun.Output.debugWarn("Invalid output piece boundary", .{});
                        break;
                    }
                },
                .chunk => {
                    if (index >= count) {
                        if (bun.Environment.isDebug)
                            bun.Output.debugWarn("Invalid output piece boundary", .{});
                        break;
                    }
                },
                .html_import => {
                    if (index >= _.parse_graph.html_imports.server_source_indices.len) {
                        if (bun.Environment.isDebug)
                            bun.Output.debugWarn("Invalid output piece boundary", .{});
                        break;
                    }
                },
                else => unreachable,
            }

            pieces.append(OutputPiece.init(output[0..boundary], .{
                .kind = kind,
                .index = @intCast(index),
            }))?;
            output = output[boundary + prefix.len + 9 ..];
        }

        pieces.append(OutputPiece.init(output, OutputPiece.Query.none))?;

        return .{
            .pieces = bun.BabyList(Chunk.OutputPiece).fromOwnedSlice(pieces.items),
        };
    }
}
pub const Ref = bun.ast.Ref;
pub const ThreadPoolLib = bun.ThreadPool;

pub const Index = bun.ast.Index;
const debugTreeShake = Output.scoped(.TreeShake, .hidden);

pub const DeferredBatchTask = bun.bundle_v2.DeferredBatchTask;
pub const ThreadPool = bun.bundle_v2.ThreadPool;
pub const ParseTask = bun.bundle_v2.ParseTask;

type string = []const u8;

import NodeFallbackModules from "../resolver/node_fallbacks.zig";
import js_printer from "../js_printer/js_printer.zig";
import lex from "../js_parser/lexer.zig";
import linker from "./linker.zig";
import runtime from "../js_parser/runtime.zig";


import Logger from "../logger/logger.zig";
const Loc = Logger.Loc;

import _resolver from "../resolver/resolver.zig";
const Resolver = _resolver.Resolver;

import options from "./options.zig";
const Loader = options.Loader;

import bun from "bun";
const Environment = bun.Environment;
const FeatureFlags = bun.FeatureFlags;
const ImportRecord = bun.ImportRecord;
const MultiArrayList = bun.MultiArrayList;
const MutableString = bun.MutableString;
const OOM = bun.OOM;
const Output = bun.Output;
const SourceMap = bun.SourceMap;
const StringJoiner = bun.StringJoiner;
const bake = bun.bake;
const base64 = bun.base64;
const renamer = bun.renamer;
const strings = bun.strings;
const sync = bun.threading;
const AutoBitSet = bun.bit_set.AutoBitSet;
const BabyList = bun.collections.BabyList;

const js_ast = bun.ast;
const B = js_ast.B;
const Binding = js_ast.Binding;
const Dependency = js_ast.Dependency;
const E = js_ast.E;
const Expr = js_ast.Expr;
const G = js_ast.G;
const JSAst = js_ast.BundledAst;
const Part = js_ast.Part;
const S = js_ast.S;
const Stmt = js_ast.Stmt;
const Symbol = js_ast.Symbol;

const bundler = bun.bundle_v2;
const AdditionalFile = bundler.AdditionalFile;
const BundleV2 = bundler.BundleV2;
const Chunk = bundler.Chunk;
const CompileResultForSourceMap = bundler.CompileResultForSourceMap;
const ContentHasher = bundler.ContentHasher;
const EntryPoint = bundler.EntryPoint;
const ExportData = bundler.ExportData;
const Graph = bundler.Graph;
const ImportTracker = bundler.ImportTracker;
const JSMeta = bundler.JSMeta;
const LinkerGraph = bundler.LinkerGraph;
const MangledProps = bundler.MangledProps;
const PartRange = bundler.PartRange;
const RefImportData = bundler.RefImportData;
const ServerComponentBoundary = bundler.ServerComponentBoundary;
const StableRef = bundler.StableRef;
const WrapKind = bundler.WrapKind;
const genericPathWithPrettyInitialized = bundler.genericPathWithPrettyInitialized;
const logPartDependencyTree = bundler.logPartDependencyTree;

const jsc = bun.jsc;
const EventLoop = bun.jsc.AnyEventLoop;
