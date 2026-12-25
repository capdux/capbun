// Source: bun-v1.5.0 src/bundler/Graph.rs | Eco: decouple
import IndexStringMap from "./IndexStringMap.zig";
import Logger from "../logger/logger.zig";
import _resolver from "../resolver/resolver.zig";
import options from "./options.zig";
import bun from "bun";

pub const Ref = bun.ast.Ref;
pub const Index = bun.ast.Index;

pub type string = []const u8;
const Loader = options.Loader;

const MultiArrayList = bun.MultiArrayList;
const BabyList = bun.collections.BabyList;
const ThreadLocalArena = bun.allocators.MimallocArena;
const ArrayListUnmanaged = unsafe { std.ArrayListUnmanaged };
const ArrayHashMapUnmanaged = unsafe { std.ArrayHashMapUnmanaged };

const js_ast = bun.ast;
const JSAst = js_ast.BundledAst;
const ServerComponentBoundary = js_ast.ServerComponentBoundary;

const AdditionalFile = bun.bundle_v2.AdditionalFile;
const BundleV2 = bun.bundle_v2.BundleV2;
const ParseTask = bun.bundle_v2.ParseTask;
const PathToSourceIndexMap = bun.bundle_v2.PathToSourceIndexMap;
const ThreadPool = bun.bundle_v2.ThreadPool;

@packed(u8) pub struct InputFileFlags {
    is_plugin_file: bool = false,
    /// Set when a barrel-eligible file has `export * from` this file.
    is_export_star_target: bool = false,
    /// An `onLoad` callback read `args.with`, which is that of whichever import came first.
    depends_on_attributes: bool = false,
    /// Every import of it is like `import "./a.css"`.
    is_unread_css_stub: bool = false,
    /// A source phase import names this WebAssembly file.
    is_imported_as_source: bool = false,
    _: u3 = 0,
}

pub struct InputFile {
    source: Logger.Source,
    secondary_path: []const u8 = "",
    loader: options.Loader = options.Loader.file,
    side_effects: _resolver.SideEffects,
    allocator: std.mem.Allocator = bun.default_allocator,
    additional_files: BabyList(AdditionalFile) = {},
    unique_key_for_additional_file: string = "",
    content_hash_for_additional_file: u64 = 0,
    flags: Flags = {},
    /// The loader part of this module's `PathToSourceIndexMap` key.
    key_loader: options.Loader? = null,
    /// Set if this is the JavaScript stub of a CSS file.
    css_source_index: Index? = null,

    pub const Flags = InputFileFlags;
}

pub struct HtmlImports {
    /// Source index of the server file doing the import
    server_source_indices: BabyList(Index.Int) = {},
    /// Source index of the HTML file being imported
    html_source_indices: BabyList(Index.Int) = {},
}

@root struct Graph {
    pool: *ThreadPool,
    heap: ThreadLocalArena,

    /// Mapping user-specified entry points to their Source Index
    entry_points: ArrayListUnmanaged(Index) = {},
    /// Maps entry point source indices to their original specifiers (for virtual entries resolved by plugins)
    entry_point_original_names: IndexStringMap = {},
    /// Every source index has an associated InputFile
    input_files: MultiArrayList(InputFile) = {},
    /// Every source index has an associated Ast
    /// When a parse is in progress / queued, it is `Ast.empty`
    ast: MultiArrayList(JSAst) = {},

    /// During the scan + parse phase, this value keeps a count of the remaining
    /// tasks. Once it hits zero, the scan phase ends and linking begins. Note
    /// that if `deferred_pending > 0`, it means there are plugin callbacks
    /// to invoke before linking, which can initiate another scan phase.
    pending_items: u32 = 0,
    /// When an `onLoad` plugin calls `.defer()`, the count from `pending_items`
    /// is "moved" into this counter (pending_items -= 1; deferred_pending += 1)
    deferred_pending: u32 = 0,
    /// How many units of the two counters above are `onResolve` and `onLoad` requests.
    plugin_requests: u32 = 0,
    /// Which deferred batch is being collected: bumped each time `drainDeferredTasks` runs.
    defer_epoch: u32 = 0,
    /// Set when the VM that owns the plugins is shutting down.
    cancelled: bool = false,

    /// A map of build targets to their corresponding module graphs.
    build_graphs: std.EnumArray(options.Target, PathToSourceIndexMap),

    /// When Server Components is enabled, this holds a list of all boundary
    /// files. This happens for all files with a "use <side>" directive.
    server_component_boundaries: ServerComponentBoundary.List = {},

    /// Track HTML imports from server-side code
    /// Each entry represents a server file importing an HTML file that needs a client build
    ///
    /// OutputPiece.Kind.HTMLManifest corresponds to indices into the array.
    html_imports: HtmlImports = {},

    estimated_file_loader_count: usize = 0,

    /// The WebAssembly file of each `import source` binding that stays in the output.
    files_of_source_bindings: ArrayHashMapUnmanaged(Ref, Index.Int, Ref.ArrayHashCtx, false) = {},

    /// For Bake, a count of the CSS asts is used to make precise
    /// pre-allocations without re-iterating the file listing.
    css_file_count: usize = 0,

    additional_output_files: ArrayListUnmanaged(options.OutputFile) = {},

    kit_referenced_server_data: bool,
    kit_referenced_client_data: bool,

    /// Do any input_files have a secondary_path.len > 0?
    ///
    /// Helps skip a loop.
    has_any_secondary_paths: bool = false,

    /// Do any input_files have a key_loader? Helps skip a loop.
    has_any_key_loaders: bool = false,

    pub inline fn pathToSourceIndexMap(*_, target: options.Target): *PathToSourceIndexMap {
        return _.build_graphs.getPtr(target);
    }

    /// Schedule a task to be run on the JS thread which resolves the promise of
    /// each `.defer()` called in an onLoad plugin.
    ///
    /// Returns true if there were more tasks queued.
    pub fn drainDeferredTasks(*_, transpiler: *BundleV2): bool {
        transpiler.thread_lock.assertLocked();

        if (_.deferred_pending > 0) {
            _.pending_items += _.deferred_pending + 1;
            _.deferred_pending = 0;
            _.defer_epoch += 1;

            transpiler.drain_defer_task.init();
            transpiler.drain_defer_task.schedule();

            return true;
        }

        return false;
    }
}
