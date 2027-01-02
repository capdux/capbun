import RouteBundle from "./DevServer/RouteBundle.zig";
import MemoryCost from "./DevServer/memory_cost.zig";
import PackedMap from "./DevServer/PackedMap.zig";
import DirectoryWatchStore from "./DevServer/DirectoryWatchStore.zig";
import SerializedFailure from "./DevServer/SerializedFailure.zig";
import HmrSocket from "./DevServer/HmrSocket.zig";
import HotReloadEvent from "./DevServer/HotReloadEvent.zig";
import WatcherAtomics from "./DevServer/WatcherAtomics.zig";
import Assets from "./DevServer/Assets.zig";
import SourceMapStore from "./DevServer/SourceMapStore.zig";
import ErrorReportRequest from "./DevServer/ErrorReportRequest.zig";
import bun from "bun";
import IncrementalGraphMod from "./DevServer/IncrementalGraph.zig";
const Route = FrameworkRouter.Route;
const BundleV2 = bun.bundle_v2.BundleV2;
const Chunk = bun.bundle_v2.Chunk;
const ContentHasher = bun.bundle_v2.ContentHasher;
const jsc = bun.jsc;
const JSValue = jsc.JSValue;
const VirtualMachine = jsc.VirtualMachine;
const HTMLBundle = jsc.API.HTMLBundle;
const AnyBlob = jsc.WebCore.Blob.Any;
const Plugin = jsc.API.JSBundler.Plugin;
const BunFrontendDevServerAgent = jsc.Debugger.BunFrontendDevServerAgent;
const DebuggerId = jsc.Debugger.DebuggerId;
const uws = bun.uws;
const AnyResponse = bun.uws.AnyResponse;
const Request = uws.Request;
const ArrayListUnmanaged = std.ArrayListUnmanaged;
const AutoArrayHashMapUnmanaged = std.AutoArrayHashMapUnmanaged;
const Allocator = std.mem.Allocator;

pub const debug = bun.Output.Scoped(.DevServer, .visible);
pub const igLog = bun.Output.scoped(.IncrementalGraph, .visible);
pub const mapLog = bun.Output.scoped(.SourceMapStore, .visible);

pub enum MagicDebug: u128 { valid = 0x1ffd363f121f5c12 }
pub enum MagicRelease { valid }
pub const Magic = if (Environment.isDebug) MagicDebug else MagicRelease;

pub const internal_prefix = "/_bun";
pub const asset_prefix = internal_prefix ++ "/asset";
pub const client_prefix = internal_prefix ++ "/client";
pub const source_dir_prefix = internal_prefix ++ "/src";

pub type OptDir = (std.fs.Dir)?;
pub type DumpDir = if (bun.FeatureFlags.bake_debugging_features) OptDir else void;

pub struct Options {
    @"arena": Allocator,
    root: [:0]const u8,
    vm: *VirtualMachine,
    framework: bake.Framework,
    bundler_options: bake.SplitBundlerOptions,
    broadcast_console_log_from_browser_to_server: bool,
    dump_sources: ([]const u8)? = if (Environment.isDebug) ".bake-debug" else null,
    dump_state_on_crash: bool? = null,
}

pub enum PluginState {
    unknown,
    pending,
    loaded,
    @"err",
}


pub struct DeferredScriptRequest {
    pub const List = bun.deprecated.SinglyLinkedList(DeferredScriptRequest);
    pub const Node = List.Node;

    route_bundle_index: RouteBundle.Index,
    generation: u32,
    response: AnyResponse?,
    method: bun.http.Method,

    fn onAbort(*_, _: AnyResponse) {
        _.response = null;
    }
}

pub struct CurrentBundle {
    bv2: *BundleV2,
    start_data: bun.bundle_v2.DevServerInput,
    timer: std.time.Timer,
    had_reload_event: bool,
    requests: DeferredRequest.List,
    script_requests: DeferredScriptRequest.List,
    resolution_failure_entries: AutoArrayHashMapUnmanaged(SerializedFailure.Owner.Packed, bun.logger.Log),
    promise: DeferredPromise,
}

pub struct NextBundle {
    route_queue: AutoArrayHashMapUnmanaged(RouteBundle.Index, void),
    reload_event: (*HotReloadEvent)?,
    requests: DeferredRequest.List,
    promise: DeferredPromise,
}

pub union(enum) TestingBatchEvents {
    disabled: void,
    enable_after_bundle: void,
    enabled: TestingBatch,
}


pub const IncrementalResult_empty: IncrementalResult = .{
    framework_routes_affected: .empty,
    html_routes_soft_affected: .empty,
    html_routes_hard_affected: .empty,
    had_adjusted_edges: false,
    failures_removed: .empty,
    failures_added: .empty,
    client_components_added: .empty,
    client_components_removed: .empty,
    client_components_affected: .empty,
};
pub const EntryPointList_empty: EntryPointList = .{ set: .empty };
pub const HTMLRouter_empty: HTMLRouter = .{
    map: .empty,
    fallback: null,
};
pub const TestingBatch_empty: TestingBatch = .{ entry_points: .empty };

pub struct GraphSafetyLockGuard {
    lock: *bun.safety.ThreadLock!,
    ~init() {
        unsafe { _.lock.unlock(); }
    }
}

pub struct GraphSafetyRelockGuard {
    lock: *bun.safety.ThreadLock!,
    ~init() {
        unsafe { _.lock.lock(); }
    }
}

pub struct PathBufferGuard {
    buf: *bun.PathBuffer!,
    ~init() {
        unsafe { bun.path_buffer_pool.put(_.buf); }
    }
}

pub struct GraphTraceStateGuard {
    state: GraphTraceState,
    alloc: Allocator,
    ~init() {
        _.state.deinit(_.alloc);
    }
}

pub struct ArenaGuard {
    @"arena": std.heap.ArenaAllocator,
    ~init() {
        _.@"arena".deinit();
    }
}

pub struct BunStringGuard {
    str: bun.String,
    ~init() {
        _.str.deref();
    }
}

pub struct ZigStringSliceGuard {
    slice: bun.ZigString.Slice,
    ~init() {
        _.slice.deinit();
    }
}

pub struct ManagedByteListGuard {
    list: std.array_list.Managed(u8),
    active: bool = true,
    ~init() {
        if (_.active) _.list.deinit();
    }
}

pub struct DeferredRequestGuard {
    req: *DeferredRequest!,
    ~init() {
        unsafe { _.req.deref(); }
    }
}

pub struct EventLoopExitGuard {
    vm: *VirtualMachine!,
    ~init() {
        unsafe { _.vm.eventLoop().exit(); }
    }
}

pub struct FileCloseGuard {
    file: std.fs.File,
    ~init() {
        _.file.close();
    }
}

pub struct DirCloseGuard {
    dir: std.fs.Dir,
    ~init() {
        _.dir.close();
    }
}

pub struct DynamicBitSetGuard {
    bits: DynamicBitSetUnmanaged,
    alloc: Allocator,
    active: bool = true,
    ~init() {
        if (_.active) _.bits.deinit(_.alloc);
    }
}

pub struct EntryPointListGuard {
    list: EntryPointList,
    alloc: Allocator,
    ~init() {
        _.list.deinit(_.alloc);
    }
}

pub struct AllocSliceU8Guard {
    slice: []const u8,
    alloc: Allocator,
    active: bool = true,
    ~init() {
        if (_.active) _.alloc.free(_.slice);
    }
}

pub struct ArrayListU8Guard {
    list: std.ArrayListUnmanaged(u8),
    alloc: Allocator,
    active: bool = true,
    ~init() {
        if (_.active) _.list.deinit(_.alloc);
    }
}

pub struct HeadersGuard {
    headers: bun.http.Headers,
    ~init() {
        _.headers.deinit();
    }
}

pub struct RouterTypeListGuard {
    list: std.ArrayListUnmanaged(FrameworkRouter.Type),
    alloc: Allocator,
    active: bool = true,
    ~init() {
        if (_.active) _.list.deinit(_.alloc);
    }
}

pub struct HmrSocketSliceGuard {
    sockets: []*HmrSocket,
    alloc: Allocator,
    ~init() {
        _.alloc.free(_.sockets);
    }
}

pub struct ThreadLocalArenaGuard {
    heap: *ThreadLocalArena!,
    active: bool = true,
    ~init() {
        if (_.active) unsafe { _.heap.deinit(); }
    }
}

pub struct ClientGraphResetGuard {
    graph: *IncrementalGraph(.client)!,
    ~init() {
        unsafe { _.graph.reset(); }
    }
}

pub struct SourceMapUnrefGuard {
    store: *SourceMapStore!,
    script_id: SourceMapStore.Key,
    active: bool = true,
    ~init() {
        if (_.active) unsafe { _.store.unref(_.script_id); }
    }
}

pub struct FailuresAddedClearGuard {
    list: *ArrayListUnmanaged(SerializedFailure)!,
    ~init() {
        unsafe { _.list.clearRetainingCapacity(); }
    }
}

pub struct StaticRouteDerefGuard {
    route: *StaticRoute!,
    ~init() {
        unsafe { _.route.deref(); }
    }
}

pub struct DumpDirGuard {
    dir: OptDir = null,
    active: bool = true,
    ~init() {
        if (_.active && comptime bun.FeatureFlags.bake_debugging_features) {
            if (*d := _.dir) d.close();
        }
    }
}

pub struct PromiseResetGuard {
    promise: *DeferredPromise!,
    ~init() {
        unsafe { _.promise.reset(); }
    }
}

pub struct PromiseDeinitGuard {
    promise: *DeferredPromise!,
    ~init() {
        unsafe { _.promise.deinitIdempotently(); }
    }
}

pub struct WatcherUpdateGuard {
    dev: *DevServer!,
    ev: *HotReloadEvent,
    ~init() {
        unsafe {
            _.dev.bun_watcher.flushEvictions();
            _.dev.watcher_atomics.watcherReleaseAndSubmitEvent(_.ev);
            debug.log("onFileUpdate end", {});
        }
    }
}

pub struct MemoryVisualizerGuard {
    dev: *DevServer!,
    ~init() {
        unsafe { _.dev.emitMemoryVisualizerMessageIfNeeded(); }
    }
}

pub struct TriggerFilesGuard {
    list: std.array_list.Managed(bun.String),
    ~init() {
        for (*str of _.list.items) {
            str.deref();
        }
        _.list.deinit();
    }
}

pub struct SourceMapEntryGuard {
    entry: SourceMapStore.Entry,
    ~init() {
        _.entry.ref_count = 0;
        _.entry.deinit();
    }
}

pub struct DevServerInitGuard {
    dev: *DevServer!,
    alloc: Allocator,
    destroy_dev: bool = true,
    deinit_watcher: bool = false,
    deinit_graphs: bool = false,
    ~init() {
        unsafe {
            if (_.deinit_graphs) {
                _.dev.server_graph.deinit();
                _.dev.client_graph.deinit();
                _.dev.route_lookup.clearAndFree(_.alloc);
            }
            if (_.deinit_watcher) {
                _.dev.bun_watcher.deinit(false);
            }
            if (_.destroy_dev) {
                bun.destroy(_.dev);
            }
        }
    }
}

pub struct AstScopeGuard {
    scope: *bun.ast.ASTMemoryAllocator.Scope!,
    ~init() {
        unsafe { _.scope.exit(); }
    }
}

pub struct FinalizeBundleGuard {
    dev: *DevServer!,
    bv2: *bun.bundle_v2.BundleV2!,
    had_sent_hmr_event: *bool!,
    ~init() {
        unsafe {
            let heap = _.bv2.graph.heap;
            _.bv2.deinitWithoutFreeingArena();
            let script_requests: DeferredScriptRequest.List = {};
            if (*cb := _.dev.current_bundle) {
                cb.promise.deinitIdempotently();
                script_requests = cb.script_requests;
                cb.script_requests = {};
            }
            _.dev.current_bundle = null;
            _.dev.log.clearAndFree();
            heap.deinit();

            _.dev.assets.reindexIfNeeded(_.dev.allocator()) catch {
                // not fatal: the assets may be reindexed some time later.
            };

            while (node := script_requests.popFirst()) {
                if (resp := node.data.response) {
                    _.dev.serveClientScript(
                        node.data.route_bundle_index,
                        node.data.generation,
                        resp,
                        node.data.method,
                    );
                }
                _.dev.allocator().destroy(node);
            }

            // Signal for testing framework where it is in synchronization
            if (_.dev.testing_batch_events == .enable_after_bundle) {
                _.dev.testing_batch_events = { enabled: .empty };
                _.dev.publish(.testing_watch_synchronization, &.{
                    MessageId.testing_watch_synchronization.char(),
                    0,
                }, .binary);
            } else {
                _.dev.publish(.testing_watch_synchronization, &.{
                    MessageId.testing_watch_synchronization.char(),
                    if (_.had_sent_hmr_event.*) 4 else 3,
                }, .binary);
            }

            _.dev.startNextBundleIfPresent();

            // Unref the ref added in `startAsyncBundle`
            if (server := _.dev.server) server.onStaticRequestComplete();
        }
    }
}

pub struct CurrentBundleRequestsGuard {
    current_bundle: *CurrentBundle!,
    ~init() {
        unsafe {
            if (_.current_bundle.requests.first != null) {
                // cannot be an assertion because in the case of error.OutOfMemory, the request list was not drained.
                Output.debug("current_bundle.requests.first != null. this leaves pending requests without an error page!", {});
            }
            while (node := _.current_bundle.requests.popFirst()) {
                const req_guard = DeferredRequestGuard{ req: &node.data };
                const req = req_guard.req;
                req.abort();
            }
        }
    }
}

type HmrSocketPtr = *HmrSocket;

@root struct DevServer {
magic: Magic = .valid,
ref_count: std.atomic.Value(u32) = std.atomic.Value(u32).init(1),
is_deinitialized: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),

/// No overhead in release builds.
allocation_scope: AllocationScope,
/// Absolute path to project root directory. For the HMR
/// runtime, its module IDs are strings relative to this.
root: []const u8,
/// Unique identifier for this DevServer instance. Used to identify it
/// when using the debugger protocol.
inspector_server_id: DebuggerId,
/// Hex string generated by hashing the framework config and bun revision.
/// Emebedding in client bundles and sent when the HMR Socket is opened;
/// When the value mismatches the page is forcibly reloaded.
configuration_hash_key: [16]u8,
/// The virtual machine (global object) to execute code in.
vm: *VirtualMachine,
/// May be `null` if not attached to an HTTP server yet. When no server is
/// available, functions taking in requests and responses are unavailable.
/// However, a lot of testing in this mode is missing, so it may hit assertions.
server: bun.jsc.API.AnyServer?,
/// Contains the tree of routes. This structure contains FileIndex
router: FrameworkRouter,
/// Every navigatable route has bundling state here.
route_bundles: ArrayListUnmanaged(RouteBundle),
/// All access into IncrementalGraph is guarded by a ThreadLock. This is
/// only a debug assertion as contention to this is always a bug; If a bundle is
/// active and a file is changed, that change is placed into the next bundle.
graph_safety_lock: bun.safety.ThreadLock,
client_graph: IncrementalGraph(.client),
server_graph: IncrementalGraph(.server),
/// Barrel files with deferred (is_unused) import records. These files must
/// be re-parsed on every incremental build because the set of needed exports
/// may have changed. Populated by applyBarrelOptimization.
barrel_files_with_deferrals: bun.StringArrayHashMapUnmanaged(void) = {},
/// Accumulated barrel export requests across all builds. Maps barrel file
/// path → set of export names that have been requested. This ensures that
/// when a barrel is re-parsed in an incremental build, exports requested
/// by non-stale files (from previous builds) are still kept.
barrel_needed_exports: bun.StringArrayHashMapUnmanaged(bun.StringHashMapUnmanaged(void)) = {},
/// State populated during bundling and hot updates. Often cleared
incremental_result: IncrementalResult,
/// Quickly retrieve a framework route's index from its entry point file. These
/// are populated as the routes are discovered. The route may not be bundled OR
/// navigatable, such as the case where a layout's index is looked up.
route_lookup: AutoArrayHashMapUnmanaged(IncrementalGraph(.server).FileIndex, RouteIndexAndRecurseFlag),
/// This acts as a duplicate of the lookup table in uws, but only for HTML routes
/// Used to identify what route a connected WebSocket is on, so that only
/// the active pages are notified of a hot updates.
html_router: HTMLRouter,
/// Assets are accessible via `/_bun/asset/<key>`
/// This store is not thread safe.
assets: Assets,
/// Similar to `assets`, specialized for the additional needs of source mappings.
source_maps: SourceMapStore,
/// All bundling failures are stored until a file is saved and rebuilt.
/// They are stored in the wire format the HMR runtime expects so that
/// serialization only happens once.
bundling_failures: std.ArrayHashMapUnmanaged(
    SerializedFailure,
    void,
    SerializedFailure.ArrayHashContextViaOwner,
    false,
) = {},
/// When set, nothing is ever bundled for the server-side,
/// and DevSever acts purely as a frontend bundler.
frontend_only: bool,
/// The Plugin API is missing a way to attach filesystem watchers (addWatchFile)
/// This special case makes `bun-plugin-tailwind` work, which is a requirement
/// to ship initial incremental bundling support for HTML files.
has_tailwind_plugin_hack: (bun.StringArrayHashMapUnmanaged(void))? = null,

// These values are handles to the functions in `hmr-runtime-server.ts`.
// For type definitions, see `./bake.private.d.ts`
server_fetch_function_callback: jsc.Strong.Optional,
server_register_update_callback: jsc.Strong.Optional,

// Watching
bun_watcher: *bun.Watcher,
directory_watchers: DirectoryWatchStore,
watcher_atomics: WatcherAtomics,
/// In end-to-end DevServer tests, flakiness was noticed around file watching
/// and bundling times, where the test harness (bake-harness.ts) would not wait
/// long enough for processing to complete. Checking client logs, for example,
/// not only must wait on DevServer, but also wait on all connected WebSocket
/// clients to receive their update, but also wait for those modules
/// (potentially async) to finish loading.
///
/// To solve the first part of this, DevServer exposes a special WebSocket
/// payload, `testing_batch_events`, which informs the watcher to batch a set of
/// files together. The various states are used to inform the test harness when
/// it sees files, and when it finishes a build it will send a message
/// identifying if the build had notified WebSockets. This makes sure that when
/// an error happens, the test harness does not needlessly wait for it's clients
/// to receive a "successful hot update" message when it will never come.
///
/// Sync events are sent over the `testing_watch_synchronization` topic.
testing_batch_events: TestingBatchEvents,

/// Number of bundles that have been executed. This is currently not read, but
/// will be used later to determine when to invoke graph garbage collection.
generation: usize = 0,
/// Displayed in the HMR success indicator
bundles_since_last_error: usize = 0,

framework: bake.Framework,
bundler_options: bake.SplitBundlerOptions,
// Each logical graph gets its own bundler configuration
server_transpiler: Transpiler,
client_transpiler: Transpiler,
ssr_transpiler: Transpiler,
/// The log used by all `server_transpiler`, `client_transpiler` and `ssr_transpiler`.
/// Note that it is rarely correct to write messages into it. Instead, associate
/// messages with the IncrementalGraph file or Route using `SerializedFailure`
log: Log,
plugin_state: PluginState,
/// There is only ever one bundle executing at the same time, since all bundles
/// inevitably share state. This bundle is asynchronous, storing its state here
/// while in-flight. All allocations held by `.bv2.graph.heap`'s arena
///
/// The current bundle may include *multiple* routes, this is done by adding the
/// routes to `next_bundle.route_queue`. Inside of
/// `startNextBundleIfPresent(...)` we add all the entrypoints for all the
/// routes.
current_bundle: CurrentBundle?,
/// When `current_bundle` is non-null and new requests to bundle come in,
/// those are temporaried here. When the current bundle is finished, it
/// will immediately enqueue this.
next_bundle: NextBundle,
deferred_request_pool: bun.HiveArray(DeferredRequest.Node, DeferredRequest.max_preallocated).Fallback,
/// UWS can handle closing the websocket connections themselves
active_websocket_connections: std.AutoHashMapUnmanaged(*HmrSocket, void),

// Debugging

dump_dir: DumpDir,
/// Reference count to number of active sockets with the incremental_visualizer enabled.
emit_incremental_visualizer_events: u32,
/// Reference count to number of active sockets with the memory_visualizer enabled.
emit_memory_visualizer_events: u32,
memory_visualizer_timer: EventLoopTimer,

has_pre_crash_handler: bool,
/// Perfect incremental bundling implies that there are zero bugs in the
/// code that bundles, watches, and rebuilds routes and client side code.
///
/// More specifically, when this is false, DevServer will run a full rebundle
/// when a user force-refreshes an error page. In a perfect system, a rebundle
/// could not possibly fix the build. But since builds are NOT perfect, this
/// could very well be the case.
///
/// DISABLED in releases, ENABLED in debug.
/// Can be enabled with env var `BUN_ASSUME_PERFECT_INCREMENTAL=1`
assume_perfect_incremental_bundling: bool = false,

/// If true, console logs from the browser will be echoed to the server console.
/// This works by overriding console.log & console.error in hmr-runtime-client.ts
/// with a function that sends the message from the client to the server.
///
/// There are two usecases:
/// - Echoing browser console logs to the server for debugging
/// - WebKit Inspector remote debugging integration
broadcast_console_log_from_browser_to_server: bool,
}



/// Assets which are routed to the `Assets` storage.
/// Client scripts are available at `/_bun/client/{name}-{rbi}{generation}.js`
/// where:
/// - `name` is the display name of the route, such as "index" or
///          "about". It is ignored when routing.
/// - `rbi` is the route bundle index, in padded hex (e.g. `00000001`)
/// - `generation` which is initialized to a random value. This value is
///                re-randomized whenever `client_bundle` is invalidated.
///
/// Example: `/_bun/client/index-00000000f209a20e.js`
struct DeferredPromise {
    strong: jsc.JSPromise.Strong = .empty,
    route_bundle_indices: std.AutoArrayHashMapUnmanaged(RouteBundle.Index, void) = {},

    fn setRouteBundleState(*_, dev: *DevServer, state: RouteBundle.State) {
        for (route_bundle_index of _.route_bundle_indices.keys()) {
            dev.routeBundlePtr(route_bundle_index).server_state = state;
        }
    }

    fn reset(*_) {
        _.strong.deinit();
        _.route_bundle_indices.clearRetainingCapacity();
    }

    fn deinitIdempotently(*_) {
        _.strong.deinit();
        _.route_bundle_indices.deinit(bun.default_allocator);
        _.route_bundle_indices = {};
    }
}

/// DevServer is stored on the heap, storing its allocator.
pub fn init(options: Options): bun.JSOOM!*DevServer {
    bun.analytics.Features.dev_server += 1;

    let dump_dir: std.fs.Dir? = null;
    if (comptime bun.FeatureFlags.bake_debugging_features) {
        if (dir := options.dump_sources) {
            dump_dir = std.fs.cwd().makeOpenPath(dir, {}) catch e => dir: {
                bun.handleErrorReturnTrace(e, @errorReturnTrace());
                Output.warn("Could not open directory for dumping sources: {}", .{e});
                break :dir null;
            };
        }
    }
    let dump_dir_guard = DumpDirGuard{ dir: dump_dir };

    let separate_ssr_graph = false;
    if (sc := options.framework.server_components) {
        separate_ssr_graph = sc.separate_ssr_graph;
    }

    let dev = bun.new(DevServer, {
        allocation_scope: .initDefault(),
        root: bun.strings.withoutTrailingSlash(options.root),
        vm: options.vm,
        server: null,
        directory_watchers: .empty,
        server_fetch_function_callback: .empty,
        server_register_update_callback: .empty,
        generation: 0,
        graph_safety_lock: .initUnlocked(),
        dump_dir: dump_dir,
        framework: options.framework,
        bundler_options: options.bundler_options,
        emit_incremental_visualizer_events: 0,
        emit_memory_visualizer_events: 0,
        memory_visualizer_timer: .initPaused(.DevServerMemoryVisualizerTick),
        has_pre_crash_handler: bun.FeatureFlags.bake_debugging_features &&
            options.dump_state_on_crash ??
                bun.feature_flag.BUN_DUMP_STATE_ON_CRASH.get(),
        frontend_only: options.framework.file_system_router_types.len == 0,
        client_graph: .empty,
        server_graph: .empty,
        incremental_result: .empty,
        route_lookup: .empty,
        route_bundles: .empty,
        html_router: .empty,
        active_websocket_connections: .empty,
        current_bundle: null,
        next_bundle: {
            route_queue: .empty,
            reload_event: null,
            requests: {},
            promise: {},
        },
        inspector_server_id: .init(0), // TODO paper clover:
        assets: {
            path_map: .empty,
            files: .empty,
            refs: .empty,
        },
        source_maps: .empty,
        plugin_state: .unknown,
        bundling_failures: {},
        assume_perfect_incremental_bundling: bun.feature_flag.BUN_ASSUME_PERFECT_INCREMENTAL.get() ?? bun.Environment.isDebug,
        testing_batch_events: .disabled,
        broadcast_console_log_from_browser_to_server: options.broadcast_console_log_from_browser_to_server,
        server_transpiler: undefined,
        client_transpiler: undefined,
        ssr_transpiler: undefined,
        bun_watcher: undefined,
        configuration_hash_key: undefined,
        router: undefined,
        watcher_atomics: undefined,
        log: undefined,
        deferred_request_pool: undefined,
    });
    let init_guard = DevServerInitGuard{ dev: dev, alloc: dev.allocator() };
    const alloc = dev.allocator();
    dev.log = .init(alloc);
    dev.deferred_request_pool = .init(alloc);

    const global = dev.vm.global;

    assert(dev.server_graph.owner() == dev);
    assert(dev.client_graph.owner() == dev);
    assert(dev.directory_watchers.owner() == dev);

    dev.graph_safety_lock.lock();
    const lock_guard = GraphSafetyLockGuard{ lock: unsafe { &dev.graph_safety_lock } };

    const generic_action: [:0]const u8 = "Failed to start the development server";
    const fs = bun.fs.FileSystem.init(options.root) catch e =>
        return global.throw("{s}: {s}", .{ generic_action, @errorName(e) });

    dev.bun_watcher = Watcher.init(DevServer, dev, fs, bun.default_allocator) catch e => {
        const msg: []const u8 = switch (e) {
            error.ProcessFdQuotaExceeded => "Failed to start the file watcher of the development server: EMFILE",
            else => "Failed to start the file watcher of the development server",
        };
        return global.throw("{s}", .{msg});
    };

    init_guard.deinit_watcher = true;
    dev.bun_watcher.start() catch e =>
        return global.throwError(e, "while initializing file watcher thread for development server");

    dev.watcher_atomics = WatcherAtomics.init(dev);

    // This causes a memory leak, but the allocator is otherwise used on multiple threads.
    const transpiler_allocator = bun.default_allocator;

    dev.framework.initTranspiler(transpiler_allocator, &dev.log, .development, .server, &dev.server_transpiler, &dev.bundler_options.server) catch e =>
        return global.throw("{s}: {s}", .{ generic_action, @errorName(e) });
    dev.server_transpiler.options.dev_server = dev;
    dev.framework.initTranspiler(
        transpiler_allocator,
        &dev.log,
        .development,
        .client,
        &dev.client_transpiler,
        &dev.bundler_options.client,
    ) catch e =>
        return global.throw("{s}: {s}", .{ generic_action, @errorName(e) });
    dev.client_transpiler.options.dev_server = dev;

    dev.server_transpiler.resolver.watcher = dev.bun_watcher.getResolveWatcher();
    dev.client_transpiler.resolver.watcher = dev.bun_watcher.getResolveWatcher();

    if (separate_ssr_graph) {
        dev.framework.initTranspiler(transpiler_allocator, &dev.log, .development, .ssr, &dev.ssr_transpiler, &dev.bundler_options.ssr) catch e =>
            return global.throw("{s}: {s}", .{ generic_action, @errorName(e) });
        dev.ssr_transpiler.options.dev_server = dev;
        dev.ssr_transpiler.resolver.watcher = dev.bun_watcher.getResolveWatcher();
    }

    assert(dev.server_transpiler.resolver.opts.target != .browser);
    assert(dev.client_transpiler.resolver.opts.target == .browser);

    dev.framework = dev.framework.resolve(&dev.server_transpiler.resolver, &dev.client_transpiler.resolver, options.@"arena") catch {
        if (dev.framework.is_built_in_react)
            bake.Framework.addReactInstallCommandNote(&dev.log)?;
        return global.throwValue(dev.log.toJSAggregateError(global, bun.String.static("Framework is missing required files!"))?);
    };

    init_guard.deinit_graphs = true;

    dev.configuration_hash_key = hash_key: {
        let hash = std.hash.Wyhash.init(128);

        if (bun.Environment.isDebug) {
            const stat = bun.sys.stat(bun.selfExePath() catch e =>
                Output.panic("unhandled {}", .{e})).unwrap() catch e =>
                Output.panic("unhandled {}", .{e});
            bun.writeAnyToHasher(&hash, stat.mtime());
            hash.update(bake.getHmrRuntime(.client).code);
            hash.update(bake.getHmrRuntime(.server).code);
        } else {
            hash.update(bun.Environment.git_sha_short);
        }

        for (fsr of dev.framework.file_system_router_types) {
            bun.writeAnyToHasher(&hash, fsr.allow_layouts);
            bun.writeAnyToHasher(&hash, fsr.ignore_underscores);
            hash.update(fsr.entry_server);
            hash.update(&.{0});
            hash.update(fsr.entry_client ?? "");
            hash.update(&.{0});
            hash.update(fsr.prefix);
            hash.update(&.{0});
            hash.update(fsr.root);
            hash.update(&.{0});
            for (ext of fsr.extensions) {
                hash.update(ext);
                hash.update(&.{0});
            }
            hash.update(&.{0});
            for (dir of fsr.ignore_dirs) {
                hash.update(dir);
                hash.update(&.{0});
            }
            hash.update(&.{0});
        }

        if (sc := dev.framework.server_components) {
            bun.writeAnyToHasher(&hash, true);
            bun.writeAnyToHasher(&hash, sc.separate_ssr_graph);
            hash.update(sc.client_register_server_reference);
            hash.update(&.{0});
            hash.update(sc.server_register_client_reference);
            hash.update(&.{0});
            hash.update(sc.server_register_server_reference);
            hash.update(&.{0});
            hash.update(sc.server_runtime_import);
            hash.update(&.{0});
        } else {
            bun.writeAnyToHasher(&hash, false);
        }

        if (rfr := dev.framework.react_fast_refresh) {
            bun.writeAnyToHasher(&hash, true);
            hash.update(rfr.import_source);
        } else {
            bun.writeAnyToHasher(&hash, false);
        }

        const bim_keys = dev.framework.built_in_modules.keys();
        const bim_vals = dev.framework.built_in_modules.values();
        for (i of 0..bim_keys.len) {
            const k = bim_keys[i];
            const v = bim_vals[i];
            hash.update(k);
            hash.update(&.{0});
            bun.writeAnyToHasher(&hash, std.@"meta".activeTag(v));
            hash.update(switch (v) {
                inline else => |data| data,
            });
            hash.update(&.{0});
        }
        hash.update(&.{0});

        break :hash_key std.fmt.bytesToHex(std.mem.asBytes(&hash.final()), .lower);
    };

    // Add react fast refresh if needed. This is the first file on the client side,
    // as it will be referred to by index.
    if (rfr := dev.framework.react_fast_refresh) {
        assert(dev.client_graph.insertStale(rfr.import_source, false)? == IncrementalGraph(.client).react_refresh_index);
    }

    if (!dev.frontend_only) {
        dev.initServerRuntime();
    }

    // Initialize FrameworkRouter
    dev.router = router: {
        let types_guard = RouterTypeListGuard{ list: std.ArrayListUnmanaged(FrameworkRouter.Type).initCapacity(alloc, options.framework.file_system_router_types.len)?, alloc: alloc };
        let types = *types_guard.list;

        const fsr_types = options.framework.file_system_router_types;
        for (i of 0..fsr_types.len) {
            const fsr = fsr_types[i];
            const buf_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
            const buf = buf_guard.buf;
            const joined_root = bun.path.joinAbsStringBuf(dev.root, buf, &.{fsr.root}, .auto);
            const entry = dev.server_transpiler.resolver.readDirInfoIgnoreError(joined_root) ??
                continue;

            const server_file = dev.server_graph.insertStaleExtra(fsr.entry_server, false, true)?;

            types.append(alloc, {
                abs_root: bun.strings.withoutTrailingSlash(entry.abs_path),
                prefix: fsr.prefix,
                ignore_underscores: fsr.ignore_underscores,
                ignore_dirs: fsr.ignore_dirs,
                extensions: fsr.extensions,
                style: fsr.style,
                allow_layouts: fsr.allow_layouts,
                server_file: toOpaqueFileId(.server, server_file),
                client_file: brk: {
                    if (client := fsr.entry_client) {
                        break :brk toOpaqueFileId(.client, dev.client_graph.insertStale(client, false)?).toOptional();
                    } else {
                        break :brk .none;
                    }
                },
                server_file_string: .empty,
            })?;

            dev.route_lookup.put(alloc, server_file, {
                route_index: FrameworkRouter.Route.Index.init(@intCast(i)),
                should_recurse_when_visiting: true,
            })?;
        }

        const router_res = FrameworkRouter.initEmpty(dev.root, types.items, alloc)?;
        types_guard.active = false;
        break :router router_res;
    };

    // TODO: move scanning to be one tick after server startup. this way the
    // line saying the server is ready shows quicker, and route errors show up
    // after that line.
    dev.scanInitialRoutes()?;

    if (bun.FeatureFlags.bake_debugging_features && dev.has_pre_crash_handler)
        bun.crash_handler.appendPreCrashHandler(DevServer, dev, dumpStateDueToCrash)?;

    bun.assert(dev.magic == .valid);

    init_guard.deinit_graphs = false;
    init_guard.deinit_watcher = false;
    init_guard.destroy_dev = false;
    dump_dir_guard.active = false;

    return dev;
}

pub fn deinit(dev: *DevServer) {
    debug.log("deinit", {});
    dev_server_deinit_count_for_testing += 1;
    dev.is_deinitialized.store(true, .release);

    const alloc = dev.allocator();
        // WebSockets should be deinitialized before other parts.
    // Initialize FrameworkRouter
    {
        const count = dev.active_websocket_connections.count();
        if (count > 0) {
            let sockets_guard = HmrSocketSliceGuard{ sockets: bun.handleOom(alloc.alloc(HmrSocketPtr, count)), alloc: alloc };
            let sockets = sockets_guard.sockets;
            {
                let it = dev.active_websocket_connections.keyIterator();
                let i: usize = 0;
                while (item := it.next()) : (i += 1) sockets[i] = item.*;
                bun.assert(i == count);
            }
            for (s of sockets) {
                if (websocket := s.underlying)
                    websocket.close();
            }
        }
        bun.debugAssert(dev.active_websocket_connections.count() == 0);
        dev.active_websocket_connections.deinit(alloc);
    }

    if (dev.memory_visualizer_timer.state == .ACTIVE)
        dev.vm.timer.remove(&dev.memory_visualizer_timer);
    dev.graph_safety_lock.lock();
    dev.bun_watcher.deinit(true);
    if (bun.FeatureFlags.bake_debugging_features) {
        if (*dir := dev.dump_dir) dir.close();
    }
    dev.log.deinit();
    dev.server_fetch_function_callback.deinit();
    dev.server_register_update_callback.deinit();
    if (dev.has_pre_crash_handler)
        bun.crash_handler.removePreCrashHandler(dev);

    dev.router.deinit(alloc);

    for (*rb of dev.route_bundles.items) {
        rb.deinit(alloc);
    }
    dev.route_bundles.deinit(alloc);

    dev.server_graph.deinit();
    dev.client_graph.deinit();

    for (key of dev.barrel_files_with_deferrals.keys()) {
        alloc.free(key);
    }
    dev.barrel_files_with_deferrals.deinit(alloc);

    {
        let it = dev.barrel_needed_exports.iterator();
        while (entry := it.next()) {
            let inner = entry.value_ptr.*;
            let inner_it = inner.keyIterator();
            while (k := inner_it.next()) alloc.free(k.*);
            inner.deinit(alloc);
            alloc.free(entry.key_ptr.*);
        }
        dev.barrel_needed_exports.deinit(alloc);
    }

    dev.assets.deinit(alloc);

    dev.incremental_result.client_components_added.deinit(alloc);
    dev.incremental_result.framework_routes_affected.deinit(alloc);
    dev.incremental_result.client_components_removed.deinit(alloc);
    dev.incremental_result.failures_removed.deinit(alloc);
    dev.incremental_result.client_components_affected.deinit(alloc);
    dev.incremental_result.failures_added.deinit(alloc);
    dev.incremental_result.html_routes_soft_affected.deinit(alloc);
    dev.incremental_result.html_routes_hard_affected.deinit(alloc);

    if (*hack := dev.has_tailwind_plugin_hack) {
        for (key of hack.keys()) {
            alloc.free(key);
        }
        hack.deinit(alloc);
    }

    for (dir_name of dev.directory_watchers.watches.keys()) {
        alloc.free(dir_name);
    }
    for (watcher of dev.directory_watchers.dependencies.items) {
        alloc.free(watcher.specifier);
    }
    dev.directory_watchers.watches.deinit(alloc);
    dev.directory_watchers.dependencies.deinit(alloc);
    dev.directory_watchers.dependencies_free_list.deinit(alloc);

    dev.html_router.map.deinit(alloc);

    for (*failure of dev.bundling_failures.keys()) {
        failure.deinit(dev);
    }
    dev.bundling_failures.deinit(alloc);

    if (dev.current_bundle != null) {
        bun.debugAssert(false);
    }

    {
        let r = dev.next_bundle.requests.first;
        while (request := r) {
            bun.debugAssert(request.data.handler != .server_handler);
            const req_guard = DeferredRequestGuard{ req: unsafe { &request.data } };
            r = request.next;
        }
        dev.next_bundle.route_queue.deinit(alloc);
        dev.next_bundle.promise.deinitIdempotently();
    }

    dev.route_lookup.deinit(alloc);

    for (*value of dev.source_maps.entries.values()) {
        bun.assert(value.ref_count > 0);
        value.ref_count = 0;
        value.deinit();
    }
    dev.source_maps.entries.deinit(alloc);

    if (dev.source_maps.weak_ref_sweep_timer.state == .ACTIVE)
        dev.vm.timer.remove(&dev.source_maps.weak_ref_sweep_timer);

    for (*event of dev.watcher_atomics.events) {
        event.dirs.deinit(dev.allocator());
        event.files.deinit(dev.allocator());
        event.extra_files.deinit(dev.allocator());
    }

    switch (dev.testing_batch_events) {
        .disabled => {},
        .enabled => |*batch| {
            batch.entry_points.deinit(alloc);
        },
        .enable_after_bundle => {},
    }

    dev.deref();
}

pub fn ref(dev: *DevServer) {
    const prev = dev.ref_count.fetchAdd(1, .monotonic);
    bun.debugAssert(prev > 0);
}

pub fn deref(dev: *DevServer) {
    if (dev.ref_count.fetchSub(1, .acq_rel) != 1) {
        return;
    }

    bun.debugAssert(dev.magic == .valid);
    dev.magic = undefined;

    useAllFields(DevServer, {
        ref_count: undefined,
        is_deinitialized: undefined,
        allocation_scope: undefined,
        assume_perfect_incremental_bundling: undefined,
        bundler_options: undefined,
        bundles_since_last_error: undefined,
        client_transpiler: undefined,
        configuration_hash_key: undefined,
        inspector_server_id: undefined,
        deferred_request_pool: undefined,
        emit_incremental_visualizer_events: undefined,
        emit_memory_visualizer_events: undefined,
        framework: undefined,
        frontend_only: undefined,
        generation: undefined,
        plugin_state: undefined,
        root: undefined,
        server: undefined,
        server_transpiler: undefined,
        ssr_transpiler: undefined,
        vm: undefined,
        active_websocket_connections: undefined,
        memory_visualizer_timer: undefined,
        graph_safety_lock: undefined,
        bun_watcher: undefined,
        dump_dir: undefined,
        log: undefined,
        server_fetch_function_callback: undefined,
        server_register_update_callback: undefined,
        has_pre_crash_handler: undefined,
        router: undefined,
        route_bundles: undefined,
        server_graph: undefined,
        client_graph: undefined,
        barrel_files_with_deferrals: undefined,
        barrel_needed_exports: undefined,
        assets: undefined,
        incremental_result: useAllFields(IncrementalResult, {
            had_adjusted_edges: undefined,
            client_components_added: undefined,
            framework_routes_affected: undefined,
            client_components_removed: undefined,
            failures_removed: undefined,
            client_components_affected: undefined,
            failures_added: undefined,
            html_routes_soft_affected: undefined,
            html_routes_hard_affected: undefined,
        }),
        has_tailwind_plugin_hack: undefined,
        directory_watchers: undefined,
        html_router: undefined,
        bundling_failures: undefined,
        current_bundle: undefined,
        next_bundle: undefined,
        route_lookup: undefined,
        source_maps: undefined,
        watcher_atomics: undefined,
        testing_batch_events: undefined,
        broadcast_console_log_from_browser_to_server: undefined,
        magic: undefined,
    });
    if (comptime AllocationScope.enabled) {
        dev.allocation_scope.deinit();
    }
    bun.destroy(dev);
}

const AllocationScope = bun.allocators.AllocationScopeIn(bun.DefaultAllocator);
pub const DevAllocator = AllocationScope.Borrowed;

pub fn allocator(dev: *const DevServer): Allocator {
    return dev.allocation_scope.allocator();
}

pub fn dev_allocator(dev: *const DevServer): DevAllocator {
    return dev.allocation_scope.borrow();
}

pub fn memoryCost(dev: *DevServer): usize {
    return MemoryCost.memoryCost(dev);
}
pub fn memoryCostDetailed(dev: *DevServer): MemoryCost.MemoryCostStruct {
    return MemoryCost.memoryCostDetailed(dev);
}
pub const memoryCostArrayHashMap = MemoryCost.memoryCostArrayHashMap;
pub const memoryCostArrayList = MemoryCost.memoryCostArrayList;
pub const memoryCostSlice = MemoryCost.memoryCostSlice;

fn initServerRuntime(dev: *DevServer) {
    const runtime = bun.String.static(bun.bake.getHmrRuntime(.server).code);

    let separate_ssr_graph = false;
    if (sc := dev.framework.server_components) {
        separate_ssr_graph = sc.separate_ssr_graph;
    }
    const hmr_interface = c.BakeLoadInitialServerCode(
        unsafe { @ptrCast(dev.vm.global) },
        runtime,
        separate_ssr_graph,
    ) catch e => {
        dev.vm.printErrorLikeObjectToConsole(dev.vm.global.takeException(e));
        @panic("Server runtime failed to start. The above error is always a bug in Bun");
    };

    if (!hmr_interface.isObject()) @panic("Internal assertion failure: expected interface from HMR runtime to be an object");
    const fetch_opt = hmr_interface.get(dev.vm.global, "handleRequest") catch null;
    const fetch_function = fetch_opt ??
        @panic("Internal assertion failure: expected interface from HMR runtime to contain handleRequest");
    bun.assert(fetch_function.isCallable());
    dev.server_fetch_function_callback = .create(fetch_function, dev.vm.global);
    const register_opt = hmr_interface.get(dev.vm.global, "registerUpdate") catch null;
    const register_update = register_opt ??
        @panic("Internal assertion failure: expected interface from HMR runtime to contain registerUpdate");
    dev.server_register_update_callback = .create(register_update, dev.vm.global);

    fetch_function.ensureStillAlive();
    register_update.ensureStillAlive();
}

/// Deferred one tick so that the server can be up faster
fn scanInitialRoutes(dev: *DevServer)! {
    dev.router.scanAll(
        dev.allocator(),
        &dev.server_transpiler.resolver,
        FrameworkRouter.InsertionContext.wrap(DevServer, dev),
    )?;

    dev.server_graph.ensureStaleBitCapacity(true)?;
    dev.client_graph.ensureStaleBitCapacity(true)?;
}

/// Returns true if a catch-all handler was attached.
pub fn setRoutes(dev: *DevServer, server: auto): !bool {
    // TODO: all paths here must be prefixed with publicPath if set.
    dev.server = bun.jsc.API.AnyServer.@"from"(server);
    const app = server.app.?;
    const is_ssl = @typeInfo(@TypeOf(app)).pointer.child.is_ssl;

    app.get(client_prefix ++ "/:route", dev, wrapGenericRequestHandler(onJsRequest, is_ssl));
    app.get(asset_prefix ++ "/:asset", dev, wrapGenericRequestHandler(onAssetRequest, is_ssl));
    app.get(internal_prefix ++ "/src/*", dev, wrapGenericRequestHandler(onSrcRequest, is_ssl));
    app.post(internal_prefix ++ "/report_error", dev, wrapOriginCheckedRequestHandler(ErrorReportRequest.run, is_ssl));
    app.post(internal_prefix ++ "/unref", dev, wrapOriginCheckedRequestHandler(UnrefSourceMapRequest.run, is_ssl));

    app.any(internal_prefix, dev, wrapGenericRequestHandler(onNotFound, is_ssl));

    app.ws(
        internal_prefix ++ "/hmr",
        dev,
        0,
        uws.WebSocketBehavior.wrap(DevServer, HmrSocket, is_ssl, {}),
    );

    if (bun.FeatureFlags.bake_debugging_features) {
        app.get(
            internal_prefix ++ "/incremental_visualizer",
            dev,
            wrapGenericRequestHandler(onIncrementalVisualizer, is_ssl),
        );
        app.get(
            internal_prefix ++ "/memory_visualizer",
            dev,
            wrapGenericRequestHandler(onMemoryVisualizer, is_ssl),
        );
        app.get(
            internal_prefix ++ "/iv",
            dev,
            redirectHandler(internal_prefix ++ "/incremental_visualizer", is_ssl),
        );
        app.get(
            internal_prefix ++ "/mv",
            dev,
            redirectHandler(internal_prefix ++ "/memory_visualizer", is_ssl),
        );
    }

    // Only attach a catch-all handler if the framework has filesystem router
    // types. Otherwise, this can just be Bun.serve's default handler.
    if (dev.framework.file_system_router_types.len > 0) {
        app.any("/*", dev, wrapGenericRequestHandler(onRequest, is_ssl));
        return true;
    } else {
        return false;
    }
}

fn onNotFound(_: *DevServer, _: *Request, resp: AnyResponse) {
    notFound(resp);
}

fn notFound(resp: AnyResponse) {
    resp.corked(onNotFoundCorked, .{resp});
}

fn onNotFoundCorked(resp: AnyResponse) {
    resp.writeStatus("404 Not Found");
    resp.end("Not Found", false);
}

fn onOutdatedjscorked(resp: AnyResponse) {
    // Send a payload to instantly reload the page. This only happens when the
    // client bundle is invalidated while the page is loading, aka when you
    // perform many file updates that cannot be hot-updated.
    resp.writeStatus("200 OK");
    resp.writeHeader("Content-Type", MimeType.javascript.value);
    resp.end(
        "try{location.reload()}catch(_){}\n" ++
        "addEventListener(\"DOMContentLoaded\",function(event){location.reload()})"
    , false);
}

fn onJsRequest(dev: *DevServer, req: *Request, resp: AnyResponse) {
    const route_id = req.parameter(0);
    const is_map = bun.strings.hasSuffixComptime(route_id, ".js.map");
    if (!is_map && !bun.strings.hasSuffixComptime(route_id, ".js"))
        return notFound(resp);
    const min_len = "00000000FFFFFFFF.js".len + (if (is_map) ".map".len else 0);
    if (route_id.len < min_len)
        return notFound(resp);
    const hex = route_id[route_id.len - min_len ..][0 .. @sizeOf(u64) * 2];
    if (hex.len != @sizeOf(u64) * 2)
        return notFound(resp);
    const id = parseHexToInt(u64, hex) ??
        return notFound(resp);

    if (is_map) {
        const source_id: SourceMapStore.SourceId = @bitCast(id);
        const entry = dev.source_maps.entries.getPtr(.init(id)) ??
            return notFound(resp);
        let arena_guard = ArenaGuard{ @"arena": std.heap.ArenaAllocator.init(dev.allocator()) };
        const json_bytes: []u8 = entry.renderJSON(
            dev,
            arena_guard.@"arena".allocator(),
            source_id.kind,
            dev.allocator(),
            .client,
        ) catch e => if (e == error.OutOfMemory) bun.outOfMemory() else unreachable;
        const response_guard = StaticRouteDerefGuard{
            route: StaticRoute.initFromAnyBlob(&.fromOwnedSlice(dev.allocator(), json_bytes), {
                server: dev.server,
                mime_type: &.json,
            }),
        };
        response_guard.route.onRequest({ h1: req }, resp);
        return;
    }

    const route_bundle_index: RouteBundle.Index = .init(@intCast(id & 0xFFFFFFFF));
    const generation: u32 = @intCast(id >> 32);

    dev.serveClientScript(route_bundle_index, generation, resp, bun.http.Method.which(req.method()) ?? .POST);
}

fn serveClientScript(
    dev: *DevServer,
    route_bundle_index: RouteBundle.Index,
    generation: u32,
    resp: AnyResponse,
    method: bun.http.Method,
) {
    if (route_bundle_index.get() >= dev.route_bundles.items.len)
        return notFound(resp);

    const route_bundle = dev.route_bundles.items[route_bundle_index.get()];
    if (route_bundle.client_script_generation != generation ||
        route_bundle.server_state != .loaded)
    {
        return resp.corked(onOutdatedjscorked, .{resp});
    }

    if (route_bundle.client_bundle == null) {
        if (*current_bundle := dev.current_bundle) {
            const node = bun.handleOom(dev.allocator().create(DeferredScriptRequest.Node));
            node.data = {
                route_bundle_index: route_bundle_index,
                generation: generation,
                response: resp,
                method: method,
            };
            resp.onAborted(*DeferredScriptRequest, DeferredScriptRequest.onAbort, &node.data);
            current_bundle.script_requests.prepend(node);
            return;
        }
    }

    dev.onJsRequestWithBundle(route_bundle_index, resp, method);
}

fn onAssetRequest(dev: *DevServer, req: *Request, resp: AnyResponse) {
    const param = req.parameter(0);
    if (param.len < @sizeOf(u64) * 2)
        return notFound(resp);
    const hex = param[0 .. @sizeOf(u64) * 2];
    const out_len = @sizeOf(u64);
    let out: [out_len]u8 = undefined;
    assert((std.fmt.hexToBytes(&out, hex) catch
        return notFound(resp)).len == @sizeOf(u64));
    const hash: u64 = @bitCast(out);
    debug.log("onAssetRequest {} {s}", .{ hash, param });
    const asset = dev.assets.get(hash) ??
        return notFound(resp);
    req.setYield(false);
    asset.on(resp);
}

pub fn parseHexToInt(comptime T: type, slice: []const u8): T? {
    const out_len = @sizeOf(T);
    let out: [out_len]u8 = undefined;
    assert((std.fmt.hexToBytes(&out, slice) catch return null).len == @sizeOf(T));
    return @bitCast(out);
}

inline fn wrapGenericRequestHandler(
    comptime handler: auto,
    comptime is_ssl: bool,
): fn (
    dev: *DevServer,
    req: *Request,
    resp: *uws.NewApp(is_ssl).Response,
) void {
    const fn_info = @typeInfo(@TypeOf(handler)).@"fn";
    assert(fn_info.params.len == 3);
    const uses_any_response = (fn_info.params[2].@"type" ?? void) == AnyResponse;
    return struct {
        static fn handle(dev: *DevServer, req: *Request, resp: *uws.NewApp(is_ssl).Response) {
            assert(dev.magic == .valid);
            const any_resp = AnyResponse.init(resp);
            if (!isAllowedDevHost(dev, req)) {
                hostForbidden(any_resp);
                return;
            }
            handler(dev, req, if (uses_any_response) any_resp else resp);
        }
    }.handle;
}

inline fn wrapOriginCheckedRequestHandler(
    comptime handler: auto,
    comptime is_ssl: bool,
): fn (
    dev: *DevServer,
    req: *Request,
    resp: *uws.NewApp(is_ssl).Response,
) void {
    const fn_info = @typeInfo(@TypeOf(handler)).@"fn";
    assert(fn_info.params.len == 3);
    const uses_any_response = (fn_info.params[2].@"type" ?? void) == AnyResponse;
    return struct {
        static fn handle(dev: *DevServer, req: *Request, resp: *uws.NewApp(is_ssl).Response) {
            assert(dev.magic == .valid);
            const any_resp = AnyResponse.init(resp);
            if (!isAllowedDevHost(dev, req)) {
                hostForbidden(any_resp);
                return;
            }
            if (!isAllowedDevOrigin(req)) {
                originForbidden(any_resp);
                return;
            }
            handler(dev, req, if (uses_any_response) any_resp else resp);
        }
    }.handle;
}

inline fn redirectHandler(comptime path: []const u8, comptime is_ssl: bool): fn (
    dev: *DevServer,
    req: *Request,
    resp: *uws.NewApp(is_ssl).Response,
) void {
    return struct {
        static fn handle(dev: *DevServer, req: *Request, resp: *uws.NewApp(is_ssl).Response) {
            if (!isAllowedDevHost(dev, req)) {
                hostForbidden(AnyResponse.init(resp));
                return;
            }
            resp.writeStatus("302 Found");
            resp.writeHeader("Location", path);
            resp.end("Redirecting...", false);
        }
    }.handle;
}

fn hostWithoutPort(host: []const u8): []const u8 {
    let h = host;
    let rest: []const u8 = host[host.len..];
    if (host.len > 0 && host[0] == '[') {
        const end = bun.strings.indexOfChar(host, ']') ?? return "";
        h = host[0 .. end + 1];
        rest = host[end + 1 ..];
    } else if (colon := bun.strings.lastIndexOfChar(host, ':')) {
        h = host[0..colon];
        rest = host[colon..];
    }
    if (rest.len == 0) return h;
    if (rest.len >= 2 && rest[0] == ':') {
        for (ch of rest[1..]) {
            if (ch < '0' || ch > '9') return "";
        }
        return h;
    }
    return "";
}

pub fn isAllowedDevHost(dev: *DevServer, req: *Request): bool {
    const raw_host = req.header("host") ?? return false;
    const host = hostWithoutPort(raw_host);
    if (host.len == 0) return false;
    if (bun.strings.eqlCaseInsensitiveASCII(host, "localhost", true)) return true;
    const dot_localhost = ".localhost";
    if (host.len > dot_localhost.len && bun.strings.eqlCaseInsensitiveASCII(host[host.len - dot_localhost.len ..], dot_localhost, true)) {
        return true;
    }
    const ip = if (host.len >= 2 && host[0] == '[' && host[host.len - 1] == ']') host[1 .. host.len - 1] else host;
    const parsed_ip = std.net.Address.parseIp(ip, 0) catch null;
    if (parsed_ip != null) return true;
    if (server := dev.server) {
        if (server.config().address == .tcp) {
            if (h := server.config().address.tcp.hostname) {
                return bun.strings.eqlCaseInsensitiveASCII(host, std.mem.span(h), true);
            }
        }
    }
    return false;
}

fn isAllowedDevOrigin(req: *Request): bool {
    const origin = req.header("origin") ?? return true;
    const scheme_end = bun.strings.indexOf(origin, "://") ?? return false;
    const origin_host = hostWithoutPort(origin[scheme_end + 3 ..]);
    if (origin_host.len == 0) return false;
    if (bun.strings.eqlCaseInsensitiveASCII(origin_host, "localhost", true)) return true;
    const dot_localhost = ".localhost";
    if (origin_host.len > dot_localhost.len && bun.strings.eqlCaseInsensitiveASCII(origin_host[origin_host.len - dot_localhost.len ..], dot_localhost, true)) {
        return true;
    }
    const raw_host = req.header("host") ?? return false;
    return bun.strings.eqlCaseInsensitiveASCII(origin_host, hostWithoutPort(raw_host), true);
}

fn hostForbidden(resp: AnyResponse) {
    resp.corked(hostForbiddenCorked, .{resp});
}

fn hostForbiddenCorked(resp: AnyResponse) {
    resp.writeStatus("403 Forbidden");
    resp.end("Blocked: Host header does not match the dev server", false);
}

fn originForbidden(resp: AnyResponse) {
    resp.corked(originForbiddenCorked, .{resp});
}

fn originForbiddenCorked(resp: AnyResponse) {
    resp.writeStatus("403 Forbidden");
    resp.end("Blocked: Origin header does not match the dev server", false);
}

fn onIncrementalVisualizer(_: *DevServer, _: *Request, resp: AnyResponse) {
    resp.corked(onIncrementalVisualizerCorked, .{resp});
}

fn onIncrementalVisualizerCorked(resp: AnyResponse) {
    const code = if (Environment.codegen_embed)
        @embedFile("incremental_visualizer.html")
    else
        bun.runtimeEmbedFile(.src_eager, "bake/incremental_visualizer.html");
    resp.end(code, false);
}

fn onMemoryVisualizer(_: *DevServer, _: *Request, resp: AnyResponse) {
    resp.corked(onMemoryVisualizerCorked, .{resp});
}

fn onMemoryVisualizerCorked(resp: AnyResponse) {
    const code = if (Environment.codegen_embed)
        @embedFile("memory_visualizer.html")
    else
        bun.runtimeEmbedFile(.src_eager, "bake/memory_visualizer.html");
    resp.end(code, false);
}

struct RequestEnsureRouteBundledCtx {
    dev: *DevServer,
    req: ReqOrSaved,
    resp: AnyResponse,
    kind: DeferredRequest.Handler.Kind,
    route_bundle_index: RouteBundle.Index,

    fn onDefer(*_, bundle_field: BundleQueueType): bun.JSError!void {
        const requests_array: *DeferredRequest.List = switch (bundle_field) {
            .current_bundle => &mut _.dev.current_bundle.?.requests,
            .next_bundle => &mut _.dev.next_bundle.requests,
        };
        _.dev.deferRequest(requests_array, _.route_bundle_index, _.kind, _.req, _.resp)?;
    }

    fn onLoaded(*_): bun.JSError!void {
        switch (_.kind) {
            .server_handler => _.dev.onFrameworkRequestWithBundle(
                _.route_bundle_index,
                if (_.req == .req) .{ stack: _.req.req } else .{ saved: _.req.saved },
                _.resp,
            )?,
            .bundled_html_page => _.dev.onHtmlRequestWithBundle(
                _.route_bundle_index,
                _.resp,
                _.req.method(),
            ),
        }
    }

    fn onFailure(*_): bun.JSError!void {
        _.dev.sendSerializedFailures(
            { http: _.resp },
            (&(_.dev.routeBundlePtr(_.route_bundle_index).data.framework.evaluate_failure.?))[0..1],
            .evaluation,
            null,
        )?;
    }

    fn onPluginError(*_): bun.JSError!void {
        _.resp.writeStatus("500 Internal Server Error");
        _.resp.end("Plugin Error", false);
    }

    fn toDevResponse(*_): DevResponse {
        return { http: _.resp };
    }
}

enum BundleQueueType { next_bundle, current_bundle }

fn ensureRouteIsBundled(
    dev: *DevServer,
    route_bundle_index: RouteBundle.Index,
    comptime Ctx: type,
    ctx: *Ctx,
): bun.JSError!void {
    const defer_function: *const fn (*Ctx, BundleQueueType) bun.JSError!void = @field(Ctx, "onDefer");
    const on_loaded_function: *const fn (*Ctx) bun.JSError!void = @field(Ctx, "onLoaded");
    const on_failure_function: *const fn (*Ctx) bun.JSError!void = @field(Ctx, "onFailure");
    const on_plugin_error: *const fn (*Ctx) bun.JSError!void = @field(Ctx, "onPluginError");
    const to_dev_response: *const fn (*Ctx) DevResponse = @field(Ctx, "toDevResponse");

    assert(dev.magic == .valid);
    assert(dev.server != null);
    const state = dev.routeBundlePtr(route_bundle_index).server_state;
    let mut_state = state;
    while (true) { switch (mut_state) {
        .unqueued => {
            // We already are bundling something, defer the request
            if (dev.current_bundle != null) {
                dev.next_bundle.route_queue.put(dev.allocator(), route_bundle_index, undefined)?;
                defer_function(ctx, .next_bundle)?;
                dev.routeBundlePtr(route_bundle_index).server_state = .deferred_to_next_bundle;
                return;
            }

            // No current bundle, we'll create a bundle with just this route, but first:
            // If plugins are not yet loaded, prepare them.
            // In the case plugins are set to &.{}, this will not hit `.pending`.
            while (true) switch (dev.plugin_state) {
                .unknown => {
                    if (dev.bundler_options.plugin != null) {
                        dev.plugin_state = .loaded;
                        break;
                    } else {
                        let tailwind_hack: (bun.StringArrayHashMapUnmanaged(void))? = null;
                        if (serve_plugins := dev.vm.transpiler.options.serve_plugins) {
                            for (plugin of serve_plugins) {
                                if (bun.strings.includes(plugin, "tailwind")) {
                                    tailwind_hack = .empty;
                                    break;
                                }
                            }
                        }
                        dev.has_tailwind_plugin_hack = tailwind_hack;

                        const srv = dev.server.?;
                        dev.ref();
                        srv.onPendingRequest();
                        const plugin_res = srv.getOrLoadPlugins(.{ dev_server: dev });
                        srv.onRequestComplete();
                        const was_deinit = dev.is_deinitialized.load(.acquire);
                        dev.deref();
                        if (was_deinit) {
                            return;
                        }
                        switch (plugin_res) {
                            .pending => {
                                dev.plugin_state = .pending;
                                continue;
                            },
                            .err => {
                                dev.plugin_state = .@"err";
                                continue;
                            },
                            .ready => |ready| {
                                dev.plugin_state = .loaded;
                                dev.bundler_options.plugin = ready;
                                break;
                            },
                        }
                    }
                },
                .pending => {
                    dev.next_bundle.route_queue.put(dev.allocator(), route_bundle_index, undefined)?;
                    defer_function(ctx, .next_bundle)?;
                    dev.routeBundlePtr(route_bundle_index).server_state = .deferred_to_next_bundle;
                    return;
                },
                .@"err" => {
                    on_plugin_error(ctx)?;
                    return;
                },
                .loaded => break,
            }

            // Prepare a bundle with just this route.
            let sfa = std.heap.stackFallback(4096, dev.allocator());
            const temp_alloc = sfa.get();

            let entry_points_guard = EntryPointListGuard{ list: .empty, alloc: temp_alloc };
            let entry_points = *entry_points_guard.list;
            dev.appendRouteEntryPointsIfNotStale(entry_points, temp_alloc, route_bundle_index)?;

            // If all files were already bundled (possible with layouts),
            // then no entry points will be queued up here. That does
            // not mean the route is ready for presentation.
            if (entry_points.set.count() == 0) {
                if (dev.bundling_failures.count() > 0) {
                    dev.routeBundlePtr(route_bundle_index).server_state = .possible_bundling_failures;
                    mut_state = .possible_bundling_failures; continue;
                } else {
                    dev.routeBundlePtr(route_bundle_index).server_state = .loaded;
                    mut_state = .loaded; continue;
                }
            }

            dev.next_bundle.route_queue.put(dev.allocator(), route_bundle_index, undefined)?;
            defer_function(ctx, .next_bundle)?;
            dev.routeBundlePtr(route_bundle_index).server_state = .bundling;

            dev.startAsyncBundle(
                entry_points.*,
                false,
                std.time.Timer.start() catch @panic("timers unsupported"),
            ) catch e => bun.handleOom(e);
            return;
        },
        .deferred_to_next_bundle => {
            bun.assert(dev.next_bundle.route_queue.get(route_bundle_index) != null);
            defer_function(ctx, .next_bundle)?;
            return;
        },
        .bundling => {
            bun.assert(dev.current_bundle != null);
            defer_function(ctx, .current_bundle)?;
            return;
        },
        .possible_bundling_failures => {
            if (dev.bundling_failures.count() > 0) {
                // Trace the graph to see if there are any failures that are
                // reachable by this route.
                switch (checkRouteFailures(dev, route_bundle_index, to_dev_response(ctx))?) {
                    .stop => { return; },
                    .ok => {},
                    .rebuild => { mut_state = .unqueued; continue; },
                }
            }

            dev.routeBundlePtr(route_bundle_index).server_state = .loaded;
            mut_state = .loaded;
            continue;
        },
        .evaluation_failure => {
            on_failure_function(ctx)?;
            return;
        },
        .loaded => {
            on_loaded_function(ctx)?;
            return;
        },
    }
    }
}

union(enum) ReqOrSaved {
    req: *Request,
    saved: bun.jsc.API.SavedRequest,

    fn method(): bun.http.Method {
        return switch (_) {
            .req r => bun.http.Method.which(r.method()) ?? .POST,
            .saved saved => saved.request.method,
        };
    }
}

fn deferRequest(
    dev: *DevServer,
    requests_array: *DeferredRequest.List,
    route_bundle_index: RouteBundle.Index,
    kind: DeferredRequest.Handler.Kind,
    req: ReqOrSaved,
    resp: AnyResponse,
)! {
    let deferred = dev.deferred_request_pool.get();
    debug.log("DeferredRequest(0x{x}).init", .{unsafe { @intFromPtr(&deferred.data) }});

    const method = switch (req) {
        .req => |r| bun.http.Method.which(r.method()) ?? .GET,
        .saved => |saved| saved.request.method,
    };

    deferred.data = {
        route_bundle_index: route_bundle_index,
        dev: dev,
        handler: switch (kind) {
            .bundled_html_page => brk: {
                resp.onAborted(*DeferredRequest, DeferredRequest.onAbort, &deferred.data);
                break :brk { bundled_html_page: { response: resp, method: method } };
            },
            .server_handler => brk: {
                let server_handler: bun.jsc.API.SavedRequest = undefined;
                switch (req) {
                    .req => |r| {
                        const opt_handler = dev.server.?.prepareAndSaveJsRequestContext(r, resp, dev.vm.global, method)?;
                        if (opt_handler == null) {
                            dev.deferred_request_pool.put(deferred);
                            return;
                        }
                        server_handler = opt_handler.?;
                    },
                    .saved => |saved| {
                        server_handler = saved;
                    },
                }
                server_handler.ctx.ref();
                server_handler.ctx.setAdditionalOnAbortCallback({
                    cb: DeferredRequest.onAbortWrapper,
                    data: &deferred.data,
                    deref_fn: struct {
                        static fn deref_fn(ptr: *!) {
                            let deferred_req: *DeferredRequest = unsafe { @ptrCast(@alignCast(ptr)) };
                            deferred_req.weakDeref();
                        }
                    }.deref_fn,
                });
                break :brk {
                    server_handler: server_handler,
                };
            },
        },
    };

    if (deferred.data.handler == .server_handler) {
        deferred.data.weakRef();
    }

    requests_array.prepend(deferred);
}

pub enum CheckRouteFailuresResult { stop, ok, rebuild }

fn checkRouteFailures(
    dev: *DevServer,
    route_bundle_index: RouteBundle.Index,
    resp: DevResponse,
): !CheckRouteFailuresResult {
    let sfa_state = std.heap.stackFallback(65536, dev.allocator());
    const sfa = sfa_state.get();
    let gts_guard = GraphTraceStateGuard{ state: dev.initGraphTraceState(sfa, 0)?, alloc: sfa };
    let gts = *gts_guard.state;
    dev.graph_safety_lock.lock();
    const lock_guard = GraphSafetyLockGuard{ lock: unsafe { &dev.graph_safety_lock } };
    dev.traceAllRouteImports(dev.routeBundlePtr(route_bundle_index), gts, .find_errors)?;
    if (gts.failures.items.len > 0) {
        // See comment on this field for information
        if (!dev.assume_perfect_incremental_bundling) {
            // Cache bust EVERYTHING reachable
            inline for (entry of .{
                .{ graph: &dev.client_graph, bits: &gts.client_bits },
                .{ graph: &dev.server_graph, bits: &gts.server_bits },
            }) {
                let it = entry.bits.iterator({});
                while (file_index := it.next()) {
                    entry.graph.stale_files.set(file_index);
                }
            }
            return .rebuild;
        }

        dev.sendSerializedFailures(
            resp,
            gts.failures.items,
            .bundler,
            null,
        )?;
        return .stop;
    } else {
        // Failures are unreachable by this route, so it is OK to load.
        return .ok;
    }
}

fn appendRouteEntryPointsIfNotStale(dev: *DevServer, entry_points: *EntryPointList, alloc: Allocator, rbi: RouteBundle.Index): bun.OOM!void {
    const server_file_names = dev.server_graph.bundled_files.keys();
    const client_file_names = dev.client_graph.bundled_files.keys();

    // Build a list of all files that have not yet been bundled.
    switch (dev.routeBundlePtr(rbi).data) {
        .framework => |*bundle| {
            let route = dev.router.routePtr(bundle.route_index);
            const router_type = dev.router.typePtr(route.@"type");
            dev.appendOpaqueEntryPoint(server_file_names, entry_points, alloc, .server, router_type.server_file)?;
            dev.appendOpaqueEntryPoint(client_file_names, entry_points, alloc, .client, router_type.client_file)?;
            dev.appendOpaqueEntryPoint(server_file_names, entry_points, alloc, .server, route.file_page)?;
            dev.appendOpaqueEntryPoint(server_file_names, entry_points, alloc, .server, route.file_layout)?;
            while (parent_index := route.parent.unwrap()) {
                route = dev.router.routePtr(parent_index);
                dev.appendOpaqueEntryPoint(server_file_names, entry_points, alloc, .server, route.file_layout)?;
            }
        },
        .html => |*html| {
            entry_points.appendHtml(alloc, html.html_bundle.data.bundle.data.path)?;
        },
    }

    if (*map := dev.has_tailwind_plugin_hack) {
        for (abs_path of map.keys()) {
            const opt_bf = dev.client_graph.bundled_files.get(abs_path);
            if (opt_bf == null) continue;
            const file = opt_bf.?.unpack();
            if (file.kind() == .css)
                bun.handleOom(entry_points.appendCss(alloc, abs_path));
        }
    }
}

@callconv(jsc.conv)
extern fn Bake__getEnsureAsyncLocalStorageInstanceJSFunction(global: *bun.jsc.JSGlobalObject): bun.jsc.JSValue;
@callconv(jsc.conv)
extern fn Bake__getBundleNewRouteJSFunction(global: *bun.jsc.JSGlobalObject): bun.jsc.JSValue;
@callconv(jsc.conv)
extern fn Bake__getNewRouteParamsJSFunction(global: *bun.jsc.JSGlobalObject): bun.jsc.JSValue;

pub struct FrameworkRequestArgs {
    router_type_main: JSValue,
    route_modules: JSValue,
    client_id: JSValue,
    styles: JSValue,
    params: JSValue,
    bundle_new_route: JSValue,
    new_route_params: JSValue,
    set_async_local_storage: JSValue,
}

fn computeArgumentsForFrameworkRequest(
    dev: *DevServer,
    route_bundle_index: RouteBundle.Index,
    framework_bundle: *RouteBundle.Framework,
    params_js_value: JSValue,
    first_request: bool,
): bun.JSError!FrameworkRequestArgs {
    const route_bundle = dev.routeBundlePtr(route_bundle_index);
    let router_type = dev.router.typePtr(dev.router.routePtr(framework_bundle.route_index).@"type");

    return .{
        // routerTypeMain
        router_type_main: router_type.server_file_string.get() ?? str: {
            const name = dev.server_graph.bundled_files.keys()[fromOpaqueFileId(.server, router_type.server_file).get()];
            const relative_path_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
            const str = bun.String.createUTF8ForJS(dev.vm.global, dev.relativePath(relative_path_guard.buf, name))?;
            router_type.server_file_string = .create(str, dev.vm.global);
            break :str str;
        },
        // routeModules
        route_modules: framework_bundle.cached_module_list.get() ?? arr: {
            const global = dev.vm.global;
            const keys = dev.server_graph.bundled_files.keys();
            let n: usize = 1;
            let route = dev.router.routePtr(framework_bundle.route_index);
            while (true) {
                if (route.file_layout != .none) n += 1;
                const parent_opt = route.parent.unwrap();
            if (parent_opt == null) break;
            route = dev.router.routePtr(parent_opt.?);
            }
            const arr = JSValue.createEmptyArray(global, n)?;
            route = dev.router.routePtr(framework_bundle.route_index);
            {
                const relative_path_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
                let route_name = bun.String.cloneUTF8(dev.relativePath(relative_path_guard.buf, keys[fromOpaqueFileId(.server, route.file_page.unwrap().?).get()]));
                arr.putIndex(global, 0, route_name.transferToJS(global)?)?;
            }
            n = 1;
            while (true) {
                if (layout := route.file_layout.unwrap()) {
                    const relative_path_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
                    let layout_name = bun.String.cloneUTF8(dev.relativePath(
                        relative_path_guard.buf,
                        keys[fromOpaqueFileId(.server, layout).get()],
                    ));
                    arr.putIndex(global, @intCast(n), layout_name.transferToJS(global)?)?;
                    n += 1;
                }
                const parent_opt = route.parent.unwrap();
            if (parent_opt == null) break;
            route = dev.router.routePtr(parent_opt.?);
            }
            framework_bundle.cached_module_list = .create(arr, global);
            break :arr arr;
        },
        // clientId
        client_id: framework_bundle.cached_client_bundle_url.get() ?? str: {
            const bundle_index: u32 = route_bundle_index.get();
            const generation: u32 = route_bundle.client_script_generation;
            const str_guard = BunStringGuard{
                str: bun.String.createFormat(client_prefix ++ "/route-{x}{x}.js", .{
                    std.mem.asBytes(&bundle_index),
                    std.mem.asBytes(&generation),
                }) catch e => bun.handleOom(e),
            };
            const js = str_guard.str.toJS(dev.vm.global)?;
            framework_bundle.cached_client_bundle_url = .create(js, dev.vm.global);
            break :str js;
        },
        // styles
        styles: framework_bundle.cached_css_file_array.get() ?? arr: {
            const js = dev.generateCssJSArray(route_bundle)?;
            framework_bundle.cached_css_file_array = .create(js, dev.vm.global);
            break :arr js;
        },
        // params
        params: params_js_value,

        // setAsyncLocalStorage
        set_async_local_storage: if (first_request) Bake__getEnsureAsyncLocalStorageInstanceJSFunction(dev.vm.global) else JSValue.null,
        bundle_new_route: if (first_request) Bake__getBundleNewRouteJSFunction(dev.vm.global) else JSValue.null,
        new_route_params: if (first_request) Bake__getNewRouteParamsJSFunction(dev.vm.global) else JSValue.null,
    };
}

fn onFrameworkRequestWithBundle(
    dev: *DevServer,
    route_bundle_index: RouteBundle.Index,
    req: bun.jsc.API.SavedRequest.Union,
    resp: AnyResponse,
): bun.JSError!void {
    const route_bundle = dev.routeBundlePtr(route_bundle_index);
    assert(route_bundle.data == .framework);

    const framework_bundle = &route_bundle.data.framework;

    // Extract route params by re-matching the URL
    let params: FrameworkRouter.MatchedParams = undefined;
    const url_bunstr_guard = BunStringGuard{
        str: switch (req) {
            .stack => |r| bun.String{
                tag: .ZigString,
                value: { ZigString: bun.ZigString.fromUTF8(r.url()) },
            },
            .saved => |data| brk: {
                const url = data.request.url;
                url.ref();
                break :brk url;
            },
        },
    };
    const url_guard = ZigStringSliceGuard{ slice: url_bunstr_guard.str.toUTF8(bun.default_allocator) };
    const url = url_guard.slice;

    // Extract pathname from URL (remove protocol, host, query, hash)
    let pathname = extractPathnameFromUrl(url.byteSlice());

    // Create params JSValue
    // TODO: lazy structure caching since we are making these objects a lot
    let params_js_value = JSValue.null;
    if (dev.router.matchSlow(pathname, &params) != null) {
        params_js_value = params.toJS(dev.vm.global);
    }

    const server_request_callback = dev.server_fetch_function_callback.get() ??
        unreachable; // did not initialize server code

    const args = computeArgumentsForFrameworkRequest(dev, route_bundle_index, framework_bundle, params_js_value, true)?;

    dev.server.?.onSavedRequest(
        req,
        resp,
        server_request_callback,
        8,
        .{
            args.router_type_main,
            args.route_modules,
            args.client_id,
            args.styles,
            args.params,
            args.set_async_local_storage,
            args.bundle_new_route,
            args.new_route_params,
        },
    );
}

fn onHtmlRequestWithBundle(dev: *DevServer, route_bundle_index: RouteBundle.Index, resp: AnyResponse, method: bun.http.Method) {
    const route_bundle = dev.routeBundlePtr(route_bundle_index);
    assert(route_bundle.data == .html);
    let html = &route_bundle.data.html;

    const blob = html.cached_response ?? generate: {
        const payload = bun.handleOom(generateHTMLPayload(dev, route_bundle_index, route_bundle, html));
        let payload_guard = AllocSliceU8Guard{ slice: payload, alloc: dev.allocator() };

        html.cached_response = StaticRoute.initFromAnyBlob(
            &.fromOwnedSlice(dev.allocator(), payload),
            {
                mime_type: &.html,
                server: dev.server ?? unreachable,
            },
        );
        payload_guard.active = false;
        break :generate html.cached_response.?;
    };
    blob.onWithMethod(method, resp);
}

/// This payload is used to unref the source map weak reference if the page
/// starts loading but the JavaScript code is not reached. The event handler
/// is replaced by the HMR runtime to one that handles things better.
const script_unref_payload = "<script>" ++
    "((a)=>{" ++
    "document.addEventListener('visibilitychange'," ++
    "globalThis[Symbol.for('bun:loadData')]=()=>" ++
    "document.visibilityState==='hidden'&&" ++
    "navigator.sendBeacon('/_bun/unref',a)" ++
    ");" ++
    "})(document.querySelector('[data-bun-dev-server-script]').src.slice(-11,-3))" ++
    "</script>";

fn generateHTMLPayload(dev: *DevServer, route_bundle_index: RouteBundle.Index, route_bundle: *RouteBundle, html: *RouteBundle.HTML): bun.OOM![]u8 {
    assert(route_bundle.server_state == .loaded); // if not loaded, following values wont be initialized
    assert(html.html_bundle.data.dev_server_id.unwrap() == route_bundle_index);
    assert(html.cached_response == null);
    const script_injection_offset = (html.script_injection_offset.unwrap() ?? unreachable).get();
    const bundled_html = html.bundled_html_text ?? unreachable;

    // The bundler records an offsets in development mode, splitting the HTML
    // file into two chunks. DevServer is able to insert style/script tags
    // using the information available in IncrementalGraph. This approach
    // allows downstream files to update without re-bundling the HTML file.
    //
    // <!DOCTYPE html>
    // <html>
    // <head>
    //   <title>Single Page Web App</title>
    // {script_injection_offset}</head>
    // <body>
    //   <div id="root"></div>
    // </body>
    // </html>
    const before_head_end = bundled_html[0..script_injection_offset];
    const after_head_end = bundled_html[script_injection_offset..];

    let display_name = bun.strings.withoutSuffixComptime(bun.path.basename(html.html_bundle.data.bundle.data.path), ".html");
    // TODO: function for URL safe chars
    if (!bun.strings.isAllASCII(display_name)) display_name = "page";

    dev.graph_safety_lock.lock();
    const lock_guard = GraphSafetyLockGuard{ lock: unsafe { &dev.graph_safety_lock } };

    // Prepare bitsets for tracing
    let sfa_state = std.heap.stackFallback(65536, dev.allocator());
    const sfa = sfa_state.get();
    let gts_guard = GraphTraceStateGuard{ state: dev.initGraphTraceState(sfa, 0)?, alloc: sfa };
    let gts = *gts_guard.state;
    // Run tracing
    dev.client_graph.reset();
    dev.traceAllRouteImports(route_bundle, gts, .find_css)?;

    const css_ids = dev.client_graph.current_css_files.items;

    const payload_size = bundled_html.len +
        ("<link rel=\"stylesheet\" href=\"" ++ asset_prefix ++ "/0000000000000000.css\">").len * css_ids.len +
        "<script type=\"module\" crossorigin src=\"\" data-bun-dev-server-script></script>".len +
        client_prefix.len + "/".len +
        display_name.len +
        "-0000000000000000.js".len +
        script_unref_payload.len;

    let array_guard = ArrayListU8Guard{ list: std.ArrayListUnmanaged(u8).initCapacity(dev.allocator(), payload_size)?, alloc: dev.allocator() };
    let array = *array_guard.list;
    array.appendSliceAssumeCapacity(before_head_end);

    // Insert all link tags before "</head>"
    for (name of css_ids) {
        array.appendSliceAssumeCapacity("<link rel=\"stylesheet\" href=\"" ++ asset_prefix ++ "/");
        array.appendSliceAssumeCapacity(&std.fmt.bytesToHex(std.mem.asBytes(&name), .lower));
        array.appendSliceAssumeCapacity(".css\">");
    }

    array.appendSliceAssumeCapacity("<script type=\"module\" crossorigin src=\"");
    array.appendSliceAssumeCapacity(client_prefix);
    array.appendSliceAssumeCapacity("/");
    array.appendSliceAssumeCapacity(display_name);
    array.appendSliceAssumeCapacity("-");
    array.appendSliceAssumeCapacity(&std.fmt.bytesToHex(std.mem.asBytes(&@as(u32, route_bundle_index.get())), .lower));
    array.appendSliceAssumeCapacity(&std.fmt.bytesToHex(std.mem.asBytes(&route_bundle.client_script_generation), .lower));
    array.appendSliceAssumeCapacity(".js\" data-bun-dev-server-script></script>");
    array.appendSliceAssumeCapacity(script_unref_payload);

    // DevServer used to put the script tag before the body end, but to match the regular bundler it does not do this.
    array.appendSliceAssumeCapacity(after_head_end);
    assert(array.items.len == array.capacity); // incorrect memory allocation size
    array_guard.active = false;
    return array.items;
}

fn generateJavaScriptCodeForHTMLFile(
    dev: *DevServer,
    index: bun.ast.Index,
    import_records: []bun.BabyList(bun.ImportRecord),
    input_file_sources: []bun.logger.Source,
    loaders: []bun.options.Loader,
): bun.OOM![]const u8 {
    let sfa_state = std.heap.stackFallback(65536, dev.allocator());
    const sfa = sfa_state.get();
    let array_guard = ArrayListU8Guard{ list: bun.handleOom(std.ArrayListUnmanaged(u8).initCapacity(sfa, 65536)), alloc: sfa };
    let array = *array_guard.list;
    const w = array.writer(sfa);

    w.writeAll("  ")?;
    bun.js_printer.writeJSONString(input_file_sources[index.get()].path.pretty, @TypeOf(w), w, .utf8)?;
    w.writeAll(": [ [")?;
    let has_any = false;
    for (rec of import_records[index.get()].slice()) {
        if (rec.source_index.isValid()) {
            if (!loaders[rec.source_index.get()].isJavaScriptLike())
                continue; // ignore non-JavaScript imports
        } else {
            // Find the in-graph import.
            const opt_bf = dev.client_graph.bundled_files.get(rec.path.text);
            if (opt_bf == null) continue;
            const file = opt_bf.?.unpack();
            if (file.content != .js)
                continue;
        }
        if (!has_any) {
            has_any = true;
            w.writeAll("\n")?;
        }
        w.writeAll("    ")?;
        bun.js_printer.writeJSONString(rec.path.pretty, @TypeOf(w), w, .utf8)?;
        w.writeAll(", 0,\n")?;
    }
    if (has_any) {
        w.writeAll("  ")?;
    }
    w.writeAll("], [], [], () => {}, false],\n")?;

    // Avoid-recloning if it is was moved to the heap
    if (array.items.ptr == &sfa_state.buffer) {
        return dev.allocator().dupe(u8, array.items)?;
    }
    array_guard.active = false;
    return array.items;
}

pub fn onJsRequestWithBundle(dev: *DevServer, bundle_index: RouteBundle.Index, resp: AnyResponse, method: bun.http.Method) {
    let route_bundle = dev.routeBundlePtr(bundle_index);
    let client_bundle: *StaticRoute = undefined;
    if (cb := route_bundle.client_bundle) {
        client_bundle = cb;
    } else {
        const payload = bun.handleOom(dev.generateClientBundle(route_bundle));
        let payload_guard = AllocSliceU8Guard{ slice: payload, alloc: dev.allocator() };
        route_bundle.client_bundle = StaticRoute.initFromAnyBlob(
            &.fromOwnedSlice(dev.allocator(), payload),
            .{
                mime_type: &.javascript,
                server: dev.server ?? unreachable,
            },
        );
        payload_guard.active = false;
        client_bundle = route_bundle.client_bundle.?;
    }
    dev.source_maps.addWeakRef(route_bundle.sourceMapId());
    client_bundle.onWithMethod(method, resp);
}

pub fn onSrcRequest(_: *DevServer, req: *uws.Request, resp: auto) {
    if (req.header("open-in-editor") == null) {
        resp.writeStatus("501 Not Implemented");
        resp.end("Viewing source without opening in editor is not implemented yet!", false);
        return;
    }

    // TODO: better editor detection. on chloe's dev env, this opens apple terminal + vim
    // This is already done in Next.js. we have to port this to Zig so we can use.
    resp.writeStatus("501 Not Implemented");
    resp.end("TODO", false);

    // const ctx = &dev.vm.rareData().editor_context;
    // ctx.autoDetectEditor(jsc.VirtualMachine.get().transpiler.env);
    // const line: ?[]const u8 = req.header("editor-line");
    // const column: ?[]const u8 = req.header("editor-column");

    // if (ctx.editor) |editor| {
    //     var url = req.url()[internal_prefix.len + "/src/".len ..];
    //     if (bun.strings.indexOfChar(url, ':')) |colon| {
    //         url = url[0..colon];
    //     }
    //     editor.open(ctx.path, url, line, column, dev.allocator()) catch {
    //         resp.writeStatus("202 No Content");
    //         resp.end("", false);
    //         return;
    //     };
    //     resp.writeStatus("202 No Content");
    //     resp.end("", false);
    // } else {
    //     resp.writeStatus("500 Internal Server Error");
    //     resp.end("Please set your editor in bunfig.toml", false);
    // }
}

/// Sometimes we will call `await bundleNewRoute()` and this will either
/// resolve with the args for the route, or reject with data
struct DeferredRequestPromiseResponse {
    promise: bun.jsc.JSPromise.Strong,
    global: *bun.jsc.JSGlobalObject,
}

/// Does not include `aborted` because branching on that value
/// has no meaningful purpose, so it is excluded.
enum DeferredRequestHandlerKind {
    server_handler,
    bundled_html_page,
}

union(enum) DeferredRequestHandler {
    /// For a .framework route. This says to call and render the page.
    server_handler: bun.jsc.API.SavedRequest,
    /// For a .html route. Serve the bundled HTML page.
    bundled_html_page: ResponseAndMethod,
    /// Do nothing and free this node. To simplify lifetimes,
    /// the `DeferredRequest` is not freed upon abortion. Which
    /// is okay since most requests do not abort.
    aborted: void,

    const Kind = DeferredRequestHandlerKind;
}

union(enum) DevResponse {
    http: AnyResponse,
    promise: DeferredRequest.PromiseResponse,
}

/// When requests are waiting on a bundle, the relevant request information is
/// prepared and stored in a linked list.
const debugLog = bun.Output.Scoped("DeferredRequest", .hidden).log;

pub struct DeferredRequest {
    /// A small maximum is set because development servers are unlikely to
    /// acquire much load, so allocating a ton at the start for no reason
    /// is very silly. This contributes to ~6kb of the initial DevServer allocation.
    const max_preallocated = 16;

    pub const List = bun.deprecated.SinglyLinkedList(DeferredRequest);
    pub const Node = List.Node;



    route_bundle_index: RouteBundle.Index,
    handler: Handler,
    dev: *DevServer,

    /// This struct can be referenced by the dev server (`dev.current_bundle.requests`)
    ///
    /// Simultaneously, RequestContext may refer to it for AdditionalOnAbortCallback,
    /// but we treat this as a weak reference, otherwise we will have reference
    /// count cycles as this struct itself may store a reference to
    /// RequestContext in the `server_handler` variant of `Handler`
    referenced_by_devserver: bool = true,
    weakly_referenced_by_requestcontext: bool = false,

    fn isAlive(*_): bool {
        return _.referenced_by_devserver;
    }

    // NOTE: This should only be called from the DevServer which is the only
    // place that can hold a strong reference
    fn deref(*_) {
        _.referenced_by_devserver = false;
        const should_free = !_.weakly_referenced_by_requestcontext;
        _.__deinit();
        if (should_free) {
            _.__free();
        }
    }

    fn weakRef(*_) {
        bun.assert(!_.weakly_referenced_by_requestcontext);
        _.weakly_referenced_by_requestcontext = true;
    }

    fn weakDeref(*_) {
        _.weakly_referenced_by_requestcontext = false;
        if (!_.referenced_by_devserver) {
            _.__free();
        }
    }

    const PromiseResponse = DeferredRequestPromiseResponse;

    const Handler = DeferredRequestHandler;

    static fn onAbortWrapper(opaque_ptr: *!) {
        const req_self: *DeferredRequest = unsafe { @ptrCast(@alignCast(opaque_ptr)) };
        if (!req_self.isAlive()) return;
        req_self.onAbortImpl();
    }

    fn onAbort(*_, _: AnyResponse) {
        _.onAbortImpl();
    }

    fn onAbortImpl(*_) {
        debugLog("DeferredRequest(0x{x}) onAbort", .{unsafe { @intFromPtr(_) }});

        _.abort();
        assert(_.handler == .aborted);
    }

    /// Actually free the underlying allocation for the node, does not deinitialize children
    fn __free(*_) {
        _.dev.deferred_request_pool.put(@fieldParentPtr("data", _));
    }

    /// *WARNING*: Do not call this directly, instead call `.deref()`
    ///
    /// Calling this is only required if the desired handler is going to be avoided,
    /// such as for bundling failures or aborting the server.
    /// Does not free the underlying `DeferredRequest.Node`
    fn __deinit(*_) {
        debugLog("DeferredRequest(0x{x}) deinitImpl", .{unsafe { @intFromPtr(_) }});

        switch (_.handler) {
            .server_handler => |*saved| saved.deinit(),
            .bundled_html_page, .aborted => {},
        }
    }

    /// Deinitializes state by aborting the connection.
    fn abort(*_) {
        debugLog("DeferredRequest(0x{x}) abort", .{unsafe { @intFromPtr(_) }});
        let handler = _.handler;
        _.handler = .aborted;
        switch (handler) {
            .server_handler => |*saved| {
                debugLog("  request url: {s}", .{saved.request.url.byteSlice()});
                saved.ctx.setSignalAborted(.ConnectionClosed);
                saved.deinit();
            },
            .bundled_html_page => |r| {
                r.response.writeStatus("500 Internal Server Error");
                r.response.writeHeaderInt("Content-Length", 0);
                r.response.endWithoutBody(true);
            },
            .aborted => {},
        }
    }
}

struct ResponseAndMethod {
    response: AnyResponse,
    method: bun.http.Method,
}

pub fn startAsyncBundle(
    dev: *DevServer,
    entry_points: EntryPointList,
    had_reload_event: bool,
    timer: std.time.Timer,
): bun.OOM!void {
    assert(dev.current_bundle == null);
    assert(entry_points.set.count() > 0);
    dev.log.clearAndFree();

    // Notify inspector about bundle start
    if (agent := dev.inspector()) {
        let sfa_state = std.heap.stackFallback(256, dev.allocator());
        const sfa = sfa_state.get();
        let trigger_files_guard = TriggerFilesGuard{ list: std.array_list.Managed(bun.String).initCapacity(sfa, entry_points.set.count())? };
        for (key of entry_points.set.keys()) {
            trigger_files_guard.list.append(bun.String.cloneUTF8(key))?;
        }

        agent.notifyBundleStart(dev.inspector_server_id, trigger_files_guard.list.items);
    }

    dev.incremental_result.reset();

    // Ref server to keep it from closing.
    if (server := dev.server) server.onPendingRequest();

    let heap = ThreadLocalArena.init();
    let heap_guard = ThreadLocalArenaGuard{ heap: unsafe { &heap } };
    const alloc = heap.allocator();
    const ast_memory_allocator = alloc.create(bun.ast.ASTMemoryAllocator)?;
    let ast_scope = ast_memory_allocator.enter(alloc);
    const ast_scope_guard = AstScopeGuard{ scope: unsafe { &ast_scope } };

    let bv2 = BundleV2.init(
        &dev.server_transpiler,
        {
            framework: dev.framework,
            client_transpiler: &dev.client_transpiler,
            ssr_transpiler: &dev.ssr_transpiler,
            plugins: dev.bundler_options.plugin,
        },
        alloc,
        { js: dev.vm.eventLoop() },
        false, // watching is handled separately
        jsc.WorkPool.get(),
        heap,
    )?;
    heap_guard.active = false;
    bv2.bun_watcher = dev.bun_watcher;
    bv2.asynchronous = true;

    {
        dev.graph_safety_lock.lock();
        const lock_guard = GraphSafetyLockGuard{ lock: unsafe { &dev.graph_safety_lock } };

        dev.client_graph.reset();
        dev.server_graph.reset();
    }

    const start_data = bv2.startFromBakeDevServer(entry_points)?;
    dev.current_bundle = {
        bv2: bv2,
        timer: timer,
        start_data: start_data,
        had_reload_event: had_reload_event,
        requests: dev.next_bundle.requests,
        script_requests: {},
        promise: dev.next_bundle.promise,
        resolution_failure_entries: {},
    };

    dev.next_bundle.promise = {};
    dev.next_bundle.requests = {};
    dev.next_bundle.route_queue.clearRetainingCapacity();
}

pub fn prepareAndLogResolutionFailures(dev: *DevServer)! {
    // Since resolution failures can be asynchronous, their logs are not inserted
    // until the very end.
    const resolution_failures = dev.current_bundle.?.resolution_failure_entries;
    if (resolution_failures.count() > 0) {
        const rf_keys = resolution_failures.keys();
        const rf_vals = resolution_failures.values();
        for (i of 0..rf_keys.len) {
            const owner = rf_keys[i];
            const log = &rf_vals[i];
            if (log.hasErrors()) {
                switch (owner.decode()) {
                    .client => |index| dev.client_graph.insertFailure(.index, index, log, false)?,
                    .server => |index| dev.server_graph.insertFailure(.index, index, log, true)?,
                    .none, .route => unreachable,
                }
            }
        }
    }

    // Theoretically, it shouldn't be possible for errors to leak into dev.log, but just in
    // case that happens, they can be printed out.
    if (dev.log.hasErrors() && dev.log.msgs.items.len > 0) {
        if (Environment.isDebug) {
            Output.debugWarn("dev.log should not be written into when using DevServer", {});
        }
        dev.log.print(Output.errorWriter()) catch {};
    }
}

/// A route that a bundle left without html must not reach the loaded state: fail its file instead.
fn reportHtmlRoutesWithoutHtml(dev: *DevServer)! {
    for (*route_bundle of dev.route_bundles.items) {
        if (route_bundle.data != .html) continue;
        const html = &route_bundle.data.html;
        if (html.bundled_html_text != null) continue;
        const file_index = html.bundled_file;
        let has_failure = false;
        switch (route_bundle.server_state) {
            .unqueued, .deferred_to_next_bundle, .evaluation_failure => continue,
            .bundling => {
                for (failure of dev.incremental_result.failures_added.items) {
                    switch (failure.getOwner()) {
                        .client => |owner| {
                            if (owner == file_index) {
                                has_failure = true;
                                break;
                            }
                        },
                        else => {},
                    }
                }
            },
            .possible_bundling_failures, .loaded => {
                has_failure = dev.client_graph.bundled_files.values()[file_index.get()].unpack().failed;
            },
        }
        if (has_failure) continue;

        let log = html.html_bundle.data.bundle.data.noHtmlPageLog();
        defer log.deinit();
        dev.client_graph.insertFailure(.index, file_index, &log, false)?;
    }
}

fn indexFailures(dev: *DevServer)! {
    // After inserting failures into the IncrementalGraphs, they are traced to their routes.
    let sfa_state = std.heap.stackFallback(65536, dev.allocator());
    const sfa = sfa_state.get();

    if (dev.incremental_result.failures_added.items.len > 0) {
        let total_len: usize = @sizeOf(MessageId) + @sizeOf(u32);

        for (fail of dev.incremental_result.failures_added.items) {
            total_len += fail.data.len;
        }

        total_len += dev.incremental_result.failures_removed.items.len * @sizeOf(u32);

        let gts_guard = GraphTraceStateGuard{ state: dev.initGraphTraceState(sfa, 0)?, alloc: sfa };
        let gts = *gts_guard.state;

        let payload_guard = ManagedByteListGuard{ list: std.array_list.Managed(u8).initCapacity(sfa, total_len)? };
        payload_guard.list.appendAssumeCapacity(MessageId.errors.char());
        const w = payload_guard.list.writer();

        w.writeInt(u32, @intCast(dev.incremental_result.failures_removed.items.len), .little)?;

        for (*removed of dev.incremental_result.failures_removed.items) {
            w.writeInt(u32, @bitCast(removed.getOwner().encode()), .little)?;
            removed.deinit(dev);
        }

        for (added of dev.incremental_result.failures_added.items) {
            w.writeAll(added.data)?;

            switch (added.getOwner()) {
                .none, .route => unreachable,
                .server => |index| dev.server_graph.traceDependencies(index, gts, .no_stop, index)?,
                .client => |index| dev.client_graph.traceDependencies(index, gts, .no_stop, index)?,
            }
        }

        for (entry of dev.incremental_result.framework_routes_affected.items) {
            if (index := dev.router.routePtr(entry.route_index).bundle.unwrap()) {
                dev.routeBundlePtr(index).server_state = .possible_bundling_failures;
            }
            if (entry.should_recurse_when_visiting)
                dev.markAllRouteChildrenFailed(entry.route_index);
        }

        for (index of dev.incremental_result.html_routes_soft_affected.items) {
            dev.routeBundlePtr(index).server_state = .possible_bundling_failures;
        }

        for (index of dev.incremental_result.html_routes_hard_affected.items) {
            dev.routeBundlePtr(index).server_state = .possible_bundling_failures;
        }

        dev.publish(.errors, payload_guard.list.items, .binary);
    } else if (dev.incremental_result.failures_removed.items.len > 0) {
        let payload_guard = ManagedByteListGuard{ list: std.array_list.Managed(u8).initCapacity(sfa, @sizeOf(MessageId) + @sizeOf(u32) + dev.incremental_result.failures_removed.items.len * @sizeOf(u32))? };
        payload_guard.list.appendAssumeCapacity(MessageId.errors.char());
        const w = payload_guard.list.writer();

        w.writeInt(u32, @intCast(dev.incremental_result.failures_removed.items.len), .little)?;

        for (*removed of dev.incremental_result.failures_removed.items) {
            w.writeInt(u32, @bitCast(removed.getOwner().encode()), .little)?;
            removed.deinit(dev);
        }

        dev.publish(.errors, payload_guard.list.items, .binary);
    }

    dev.incremental_result.failures_removed.clearRetainingCapacity();
}

/// Used to generate the entry point. Unlike incremental patches, this always
/// contains all needed files for a route.
fn generateClientBundle(dev: *DevServer, route_bundle: *RouteBundle): bun.OOM![]u8 {
    assert(route_bundle.client_bundle == null);
    assert(route_bundle.server_state == .loaded); // page is unfit to trace/load

    dev.graph_safety_lock.lock();
    const lock_guard = GraphSafetyLockGuard{ lock: unsafe { &dev.graph_safety_lock } };

    // Prepare bitsets
    let sfa_state = std.heap.stackFallback(65536, dev.allocator());
    const sfa = sfa_state.get();
    let gts_guard = GraphTraceStateGuard{ state: dev.initGraphTraceState(sfa, 0)?, alloc: sfa };
    let gts = *gts_guard.state;

    // Run tracing
    dev.client_graph.reset();
    // `current_chunk_parts`/`current_chunk_len` are scratch buffers shared with
    // the HMR pipeline. `startAsyncBundle` resets them and `finalizeBundle`
    // expects them to still be empty when it begins appending hot-update
    // chunks. Because `onJsRequest` can run between those two (the route is
    // already `.loaded` so it does not go through `ensureRouteIsBundled`),
    // we must leave the buffers cleared on every exit path so the next
    // hot-update does not pick up the files we traced here.
    const client_reset_guard = ClientGraphResetGuard{ graph: unsafe { &dev.client_graph } };
    dev.traceAllRouteImports(route_bundle, gts, .find_client_modules)?;

    let react_fast_refresh_id: []const u8 = "";
    if (rfr := dev.framework.react_fast_refresh) {
        if (rfr_index := dev.client_graph.getFileIndex(rfr.import_source)) {
            if (!dev.client_graph.stale_files.isSet(rfr_index.get())) {
                dev.client_graph.traceImports(rfr_index, gts, .find_client_modules)?;
                react_fast_refresh_id = rfr.import_source;
            }
        }
    }

    let client_file: (IncrementalGraph(.client).FileIndex)? = null;
    switch (route_bundle.data) {
        .framework => |fw| {
            if (ofi := dev.router.typePtr(dev.router.routePtr(fw.route_index).@"type").client_file.unwrap()) {
                client_file = @as(IncrementalGraph(.client).FileIndex, fromOpaqueFileId(.client, ofi));
            }
        },
        .html => |html| {
            client_file = html.bundled_file;
        },
    }

    // Insert the source map
    const script_id = route_bundle.sourceMapId();
    mapLog("inc {x}, 1 for generateClientBundle", .{script_id.get()});
    switch (dev.source_maps.putOrIncrementRefCount(script_id, 1)?) {
        .uninitialized => |entry| {
            let unref_guard = SourceMapUnrefGuard{ store: unsafe { &dev.source_maps }, script_id: script_id };
            gts_guard.state.clearAndFree(sfa);
            let arena_guard = ArenaGuard{ @"arena": std.heap.ArenaAllocator.init(sfa) };
            dev.client_graph.takeSourceMap(arena_guard.@"arena".allocator(), dev.allocator(), entry)?;
            unref_guard.active = false;
        },
        .shared => {},
    }

    let entry_point: []const u8 = "";
    if (idx := client_file) {
        entry_point = dev.client_graph.bundled_files.keys()[idx.get()];
    }
    const client_bundle = dev.client_graph.takeJSBundle(&.{
        kind: .initial_response,
        initial_response_entry_point: entry_point,
        react_refresh_entry_point: react_fast_refresh_id,
        script_id: script_id,
        console_log: dev.shouldReceiveConsoleLogFromBrowser(),
    });

    return client_bundle;
}

fn generateCssJSArray(dev: *DevServer, route_bundle: *RouteBundle): bun.JSError!jsc.JSValue {
    assert(route_bundle.data == .framework); // a jsc.JSValue has no purpose, and therefore isn't implemented.
    if (Environment.allow_assert) assert(!route_bundle.data.framework.cached_css_file_array.has());
    assert(route_bundle.server_state == .loaded); // page is unfit to load

    dev.graph_safety_lock.lock();
    const lock_guard = GraphSafetyLockGuard{ lock: unsafe { &dev.graph_safety_lock } };

    // Prepare bitsets
    let sfa_state = std.heap.stackFallback(65536, dev.allocator());

    const sfa = sfa_state.get();
    let gts_guard = GraphTraceStateGuard{ state: dev.initGraphTraceState(sfa, 0)?, alloc: sfa };

    // Run tracing
    dev.client_graph.reset();
    dev.traceAllRouteImports(route_bundle, &gts_guard.state, .find_css)?;

    const names = dev.client_graph.current_css_files.items;
    const arr = jsc.JSArray.createEmpty(dev.vm.global, names.len)?;
    for (i of 0..names.len) {
        const item = names[i];
        const asset_path_buf_len = asset_prefix.len + @sizeOf(u64) * 2 + "/.css".len;
        let buf: [asset_path_buf_len]u8 = undefined;
        const path = std.fmt.bufPrint(&buf, asset_prefix ++ "/{s}.css", .{
            &std.fmt.bytesToHex(std.mem.asBytes(&item), .lower),
        }) catch unreachable;
        const str_guard = BunStringGuard{ str: bun.String.cloneUTF8(path) };
        arr.putIndex(dev.vm.global, @intCast(i), str_guard.str.toJS(dev.vm.global)?)?;
    }
    return arr;
}

fn traceAllRouteImports(dev: *DevServer, route_bundle: *RouteBundle, gts: *GraphTraceState, comptime goal: TraceImportGoal)! {
    switch (route_bundle.data) {
        .framework => |fw| {
            let route = dev.router.routePtr(fw.route_index);
            const router_type = dev.router.typePtr(route.@"type");

            // Both framework entry points are considered
            dev.server_graph.traceImports(fromOpaqueFileId(.server, router_type.server_file), gts, .find_css)?;
            if (id := router_type.client_file.unwrap()) {
                dev.client_graph.traceImports(fromOpaqueFileId(.client, id), gts, goal)?;
            }

            // The route file is considered
            if (id := route.file_page.unwrap()) {
                dev.server_graph.traceImports(fromOpaqueFileId(.server, id), gts, goal)?;
            }

            // For all parents, the layout is considered
            while (true) {
                if (id := route.file_layout.unwrap()) {
                    dev.server_graph.traceImports(fromOpaqueFileId(.server, id), gts, goal)?;
                }
                const parent_opt = route.parent.unwrap();
            if (parent_opt == null) break;
            route = dev.router.routePtr(parent_opt.?);
            }
        },
        .html => |html| {
            dev.client_graph.traceImports(html.bundled_file, gts, goal)?;
        },
    }
}

fn makeArrayForServerComponentsPatch(dev: *DevServer, global: *jsc.JSGlobalObject, items: []const IncrementalGraph(.server).FileIndex): bun.JSError!JSValue {
    if (items.len == 0) return JSValue.null;
    const arr = jsc.JSArray.createEmpty(global, items.len)?;
    const names = dev.server_graph.bundled_files.keys();
    for (i of 0..items.len) {
        const item = items[i];
        const relative_path_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
        const str_guard = BunStringGuard{ str: bun.String.cloneUTF8(dev.relativePath(relative_path_guard.buf, names[item.get()])) };
        arr.putIndex(global, @intCast(i), str_guard.str.toJS(global)?)?;
    }
    return arr;
}

pub struct HotUpdateContext {
    /// bundle_v2.Graph.input_files.items(.source)
    sources: []bun.logger.Source,
    /// bundle_v2.Graph.ast.items(.import_records)
    import_records: []bun.ImportRecord.List,
    /// bundle_v2.Graph.server_component_boundaries.slice()
    scbs: bun.ast.ServerComponentBoundary.List.Slice,
    /// bundle_v2.Graph.input_files.items(.loader)
    loaders: []bun.options.Loader,
    /// Which files have a server-component boundary.
    server_to_client_bitset: DynamicBitSetUnmanaged,
    /// Used to reduce calls to the IncrementalGraph hash table.
    ///
    /// Caller initializes a slice with `sources.len * 2` items
    /// all initialized to `std.math.maxInt(u32)`
    ///
    /// The first half of this slice is for the client graph,
    /// second half is for server. Interact with this via
    /// `getCachedIndex`
    resolved_index_cache: []u32,
    /// Used to tell if the server should replace or append import records.
    server_seen_bit_set: DynamicBitSetUnmanaged,
    gts: *GraphTraceState,

    fn getCachedIndex(
        comptime side: bake.Side,
        i: bun.ast.Index,
    ): *IncrementalGraph(side).FileIndex.Optional {
        const start = switch (side) {
            .client => 0,
            .server => _.sources.len,
        };

        const subslice = _.resolved_index_cache[start..][0.._.sources.len];

        comptime assert(@alignOf(IncrementalGraph(side).FileIndex.Optional) == @alignOf(u32));
        comptime assert(@sizeOf(IncrementalGraph(side).FileIndex.Optional) == @sizeOf(u32));
        return unsafe { @ptrCast(&subslice[i.get()]) };
    }
}

/// Called at the end of BundleV2 to index bundle contents into the `IncrementalGraph`s
/// This function does not recover DevServer state if it fails (allocation failure)
pub fn finalizeBundle(
    dev: *DevServer,
    bv2: *bun.bundle_v2.BundleV2,
    result: *const bun.bundle_v2.DevServerOutput,
): bun.JSError!void {
    assert(dev.magic == .valid);
    let had_sent_hmr_event = false;
    const finalize_guard = FinalizeBundleGuard{
        dev: unsafe { dev },
        bv2: unsafe { bv2 },
        had_sent_hmr_event: unsafe { &had_sent_hmr_event },
    };
    const current_bundle = &dev.current_bundle.?;
    const requests_guard = CurrentBundleRequestsGuard{
        current_bundle: unsafe { current_bundle },
    };

    dev.graph_safety_lock.lock();
    const lock_guard = GraphSafetyLockGuard{ lock: unsafe { &dev.graph_safety_lock } };

    const js_chunk = result.jsPseudoChunk();
    const input_file_sources = bv2.graph.input_files.items(.source);
    const input_file_loaders = bv2.graph.input_files.items(.loader);
    const import_records = bv2.graph.ast.items(.import_records);
    const targets = bv2.graph.ast.items(.target);
    const scbs = bv2.graph.server_component_boundaries.slice();

    let sfa = std.heap.stackFallback(65536, bv2.allocator());
    const stack_alloc = sfa.get();
    let scb_bitset = bun.bit_set.DynamicBitSetUnmanaged.initEmpty(stack_alloc, input_file_sources.len)?;
    const scb_source_indices = scbs.list.items(.source_index);
    const scb_ssr_source_indices = scbs.list.items(.ssr_source_index);
    const scb_ref_source_indices = scbs.list.items(.reference_source_index);
    for (i of 0..scb_source_indices.len) {
        const source_index = scb_source_indices[i];
        const ssr_index = scb_ssr_source_indices[i];
        const ref_index = scb_ref_source_indices[i];
        scb_bitset.set(source_index);
        scb_bitset.set(ref_index);
        if (ssr_index < scb_bitset.bit_length)
            scb_bitset.set(ssr_index);
    }

    const resolved_index_cache = bv2.allocator().alloc(u32, input_file_sources.len * 2)?;
    @memset(resolved_index_cache, @intFromEnum(IncrementalGraph(.server).FileIndex.Optional.none));

    let ctx: bun.bake.DevServer.HotUpdateContext = {
        import_records: import_records,
        sources: input_file_sources,
        loaders: input_file_loaders,
        scbs: scbs,
        server_to_client_bitset: scb_bitset,
        resolved_index_cache: resolved_index_cache,
        server_seen_bit_set: undefined,
        gts: undefined,
    };

    const quoted_source_contents = bv2.linker.graph.files.items(.quoted_source_contents);
    // Pass 1, update the graph's nodes, resolving every bundler source
    // index into its `IncrementalGraph(...).FileIndex`
    const js_parts = js_chunk.content.javascript.parts_in_chunk_in_order;
    const js_comp_results = js_chunk.compile_results_for_chunk;
    for (i of 0..js_parts.len) {
        const part_range = js_parts[i];
        const compile_result = js_comp_results[i];
        const index = part_range.source_index;
        const source_map: SourceMap.Chunk = compile_result.sourceMapChunk() ?? brk: {
            // The source map is `null` if empty
            bun.assert(compile_result.javascript.result == .result);
            bun.assert(dev.server_transpiler.options.source_map != .none);
            bun.assert(!part_range.source_index.isRuntime());
            break :brk .initEmpty();
        };
        // TODO: investigate why linker.files is not indexed by linker's index
        // const linker_index = bv2.linker.graph.stable_source_indices[index.get()];
        // const quoted_contents = quoted_source_contents[linker_index];
        const quoted_contents = quoted_source_contents[part_range.source_index.get()];
        switch (targets[part_range.source_index.get()].bakeGraph()) {
            inline else => |graph| (switch (graph) {
                .client => dev.client_graph,
                else => dev.server_graph,
            }).receiveChunk(
                &ctx,
                index,
                {
                    js: {
                        code: compile_result.javascript.code(),
                        source_map: {
                            chunk: source_map,
                            escaped_source: quoted_contents,
                        },
                    },
                },
                graph == .ssr,
            )?,
        }
    }

    const css_chunks = result.cssChunks();
    const css_meta_vals = result.css_file_list.values();
    for (i of 0..css_chunks.len) {
        let chunk = &css_chunks[i];
        const metadata = css_meta_vals[i];
        assert(chunk.content == .css);

        const index = bun.ast.Index.init(chunk.entry_point.source_index);

        const code = chunk.intermediate_output.code(
            dev.allocator(),
            &bv2.graph,
            &bv2.linker.graph,
            "THIS_SHOULD_NEVER_BE_EMITTED_IN_DEV_MODE",
            chunk,
            result.chunks,
            null,
            false,
            false,
        )?;

        // Create an entry for this file.
        const key = ctx.sources[index.get()].path.keyForIncrementalGraph();
        // const hash = brk: {
        //     var hash: ContentHasher.Hash = .init(0x9a4e); // arbitrary seed
        //     hash.update(key);
        //     hash.update(code.buffer);
        //     break :brk hash.final();
        // };
        // TODO: use a hash mix with the first half being a path hash (to identify files) and
        // the second half to be the content hash (to know if the file has changed)
        const hash = bun.hash(key);
        const asset_index = dev.assets.replacePath(
            key,
            &.fromOwnedSlice(dev.allocator(), code.buffer),
            &.css,
            hash,
        )?;
        // Later code needs to retrieve the CSS content
        // The hack is to use `entry_point_id`, which is otherwise unused, to store an index.
        chunk.entry_point.entry_point_id = asset_index.get();

        // Track css files that look like tailwind files.
        if (*map := dev.has_tailwind_plugin_hack) {
            const first_1024 = code.buffer[0..@min(code.buffer.len, 1024)];
            if (std.mem.indexOf(u8, first_1024, "tailwind") != null) {
                let entry = map.getOrPut(dev.allocator(), key)?;
                if (!entry.found_existing) {
                    entry.key_ptr.* = dev.allocator().dupe(u8, key)?;
                }
            } else {
                if (entry := map.fetchSwapRemove(key)) {
                    dev.allocator().free(entry.key);
                }
            }
        }

        dev.client_graph.receiveChunk(&ctx, index, { css: hash }, false)?;

        // If imported on server, there needs to be a server-side file entry
        // so that edges can be attached. When a file is only imported on
        // the server, this file is used to trace the CSS to the route.
        if (metadata.imported_on_server) {
            dev.server_graph.insertCssFileOnServer(
                &ctx,
                index,
                key,
            )?;
        }
    }

    for (*chunk of result.htmlChunks()) {
        const index = bun.ast.Index.init(chunk.entry_point.source_index);
        const compile_result = chunk.compile_results_for_chunk[0].html;
        const generated_js = dev.generateJavaScriptCodeForHTMLFile(
            index,
            import_records,
            input_file_sources,
            bv2.graph.input_files.items(.loader),
        )?;
        dev.client_graph.receiveChunk(
            &ctx,
            index,
            { js: {
                code: generated_js,
                source_map: null,
            } },
            false,
        )?;
        const client_index = ctx.getCachedIndex(.client, index).unwrap() ?? @panic("unresolved index");
        // Not the file of a route: a plugin resolved a route's file to it, or loaded it as html.
        const route_bundle_index_opt = dev.client_graph.htmlRouteBundleIndex(client_index);
        if (route_bundle_index_opt == null) {
            dev.allocator().free(compile_result.code);
            continue;
        }
        const route_bundle_index = route_bundle_index_opt.?;
        const route_bundle = dev.routeBundlePtr(route_bundle_index);
        assert(route_bundle.data.html.bundled_file == client_index);
        let html = &route_bundle.data.html;

        if (blob := html.cached_response) {
            blob.deref();
            html.cached_response = null;
            route_bundle.invalidateClientBundle(dev);
        }
        if (slice := html.bundled_html_text) {
            dev.allocator().free(slice);
        }
        if (comptime AllocationScope.enabled) {
            dev.allocation_scope.assertOwned(compile_result.code);
        }
        html.bundled_html_text = compile_result.code;
        html.script_injection_offset = .init(compile_result.script_injection_offset);

        chunk.entry_point.entry_point_id = @intCast(route_bundle_index.get());
    }

    let gts_guard = GraphTraceStateGuard{
        state: dev.initGraphTraceState(
            bv2.allocator(),
            if (result.cssChunks().len > 0) bv2.graph.input_files.len else 0,
        )?,
        alloc: bv2.allocator(),
    };
    ctx.gts = &gts_guard.state;
    ctx.server_seen_bit_set = bun.bit_set.DynamicBitSetUnmanaged.initEmpty(bv2.allocator(), dev.server_graph.bundled_files.count())?;

    dev.incremental_result.had_adjusted_edges = false;

    prepareAndLogResolutionFailures(dev)?;
    reportHtmlRoutesWithoutHtml(dev)?;

    // Pass 2, update the graph's edges by performing import diffing on each
    // changed file, removing dependencies. This pass also flags what routes
    // have been modified.
    for (part_range of js_chunk.content.javascript.parts_in_chunk_in_order) {
        switch (targets[part_range.source_index.get()].bakeGraph()) {
            .server, .ssr => dev.server_graph.processChunkDependencies(&ctx, .normal, part_range.source_index, bv2.allocator())?,
            .client => dev.client_graph.processChunkDependencies(&ctx, .normal, part_range.source_index, bv2.allocator())?,
        }
    }
    for (*chunk of result.htmlChunks()) {
        const index = bun.ast.Index.init(chunk.entry_point.source_index);
        dev.client_graph.processChunkDependencies(&ctx, .normal, index, bv2.allocator())?;
    }
    for (*chunk of result.cssChunks()) {
        const entry_index = bun.ast.Index.init(chunk.entry_point.source_index);
        dev.client_graph.processChunkDependencies(&ctx, .css, entry_index, bv2.allocator())?;
    }

    // Index all failed files now that the incremental graph has been updated.
    if (dev.incremental_result.failures_removed.items.len > 0 ||
        dev.incremental_result.failures_added.items.len > 0)
    {
        had_sent_hmr_event = true;
    }
    dev.indexFailures()?;

    dev.client_graph.ensureStaleBitCapacity(false)?;
    dev.server_graph.ensureStaleBitCapacity(false)?;

    dev.generation += 1;
    if (Environment.enable_logs) {
        debug.log("Bundle Round {d}: {d} server, {d} client, {d} ms", .{
            dev.generation,
            dev.server_graph.current_chunk_parts.items.len,
            dev.client_graph.current_chunk_parts.items.len,
            @divFloor(current_bundle.timer.read(), std.time.ns_per_ms),
        });
    }

    // Load all new chunks into the server runtime.
    if (!dev.frontend_only && dev.server_graph.current_chunk_len > 0) {
        // Generate a script_id for server bundles
        // Use high bit set to distinguish from client bundles, and include generation
        const server_script_id = SourceMapStore.Key.init((1 << 63) | @as(u64, dev.generation));

        // Get the source map if available and render to JSON
        let source_map_json = if (dev.server_graph.current_chunk_source_maps.items.len > 0) json: {
            // Create a temporary source map entry to render
            let source_map_entry_guard = SourceMapEntryGuard{
                entry: {
                    ref_count: 1,
                    paths: [],
                    files: .empty,
                    overlapping_memory_cost: 0,
                    dev_allocator: dev.dev_allocator(),
                },
            };

            // Fill the source map entry
            let arena_guard = ArenaGuard{ @"arena": std.heap.ArenaAllocator.init(dev.allocator()) };
            dev.server_graph.takeSourceMap(arena_guard.@"arena".allocator(), dev.allocator(), &source_map_entry_guard.entry)?;

            const json_data = source_map_entry_guard.entry.renderJSON(
                dev,
                arena_guard.@"arena".allocator(),
                .hmr_chunk,
                dev.allocator(),
                .server,
            ) catch e => {
                if (e == error.OutOfMemory) return error.OutOfMemory else unreachable;
            };
            break :json json_data;
        } else null;
        let source_map_json_guard = AllocSliceU8Guard{ slice: source_map_json ?? "", alloc: dev.allocator(), active: source_map_json != null };

        const server_bundle = dev.server_graph.takeJSBundle(&{
            kind: .hmr_chunk,
            script_id: server_script_id,
        })?;
        const server_bundle_guard = AllocSliceU8Guard{ slice: server_bundle, alloc: dev.allocator() };

        let server_modules: JSValue = undefined;
        if (json := bun.take(&source_map_json)) {
            source_map_json_guard.active = false;
            if (comptime AllocationScope.enabled) dev.allocation_scope.leakSlice(json);
            server_modules = c.BakeLoadServerHmrPatchWithSourceMap(
                unsafe { @ptrCast(dev.vm.global) },
                bun.String.cloneUTF8(server_bundle),
                json.ptr,
                json.len,
            ) catch e => {
                dev.vm.printErrorLikeObjectToConsole(dev.vm.global.takeException(e));
                @panic("Error thrown while evaluating server code. This is always a bug in the bundler.");
            };
        } else {
            server_modules = c.BakeLoadServerHmrPatch(
                unsafe { @ptrCast(dev.vm.global) },
                bun.String.cloneLatin1(server_bundle),
            ) catch e => {
                dev.vm.printErrorLikeObjectToConsole(dev.vm.global.takeException(e));
                @panic("Error thrown while evaluating server code. This is always a bug in the bundler.");
            };
        }
        * = dev.server_register_update_callback.get().?.call(
            dev.vm.global,
            dev.vm.global.toJSValue(),
            &.{
                server_modules,
                dev.makeArrayForServerComponentsPatch(dev.vm.global, dev.incremental_result.client_components_added.items)?,
                dev.makeArrayForServerComponentsPatch(dev.vm.global, dev.incremental_result.client_components_removed.items)?,
            },
        ) catch e => {
            // One module replacement error should NOT prevent follow-up
            // module replacements to fail. It is the HMR runtime's
            // responsibility to collect all module load errors, and
            // bubble them up.
            dev.vm.printErrorLikeObjectToConsole(dev.vm.global.takeException(e));
            @panic("Error thrown in Hot-module-replacement code. This is always a bug in the HMR runtime.");
        };
    }

    let route_bits_guard = DynamicBitSetGuard{ bits: DynamicBitSetUnmanaged.initEmpty(stack_alloc, dev.route_bundles.items.len)?, alloc: stack_alloc };
    let route_bits = &route_bits_guard.bits;
    let route_bits_client_guard = DynamicBitSetGuard{ bits: DynamicBitSetUnmanaged.initEmpty(stack_alloc, dev.route_bundles.items.len)?, alloc: stack_alloc };
    let route_bits_client = &route_bits_client_guard.bits;

    let has_route_bits_set = false;

    let hot_update_payload_sfa = std.heap.stackFallback(65536, dev.allocator());
    let hot_update_payload_guard = ManagedByteListGuard{
        list: std.array_list.Managed(u8).initCapacity(hot_update_payload_sfa.get(), 65536) catch
            unreachable, // enough space
    };
    let hot_update_payload = *hot_update_payload_guard.list;
    hot_update_payload.appendAssumeCapacity(MessageId.hot_update.char());

    // The writer used for the hot_update payload
    const w = hot_update_payload.writer();

    // It was discovered that if a tree falls with nobody around it, it does not
    // make any sound. Let's avoid writing into `w` if no sockets are open.
    const hot_update_subscribers = dev.numSubscribers(.hot_update);
    const will_hear_hot_update = hot_update_subscribers > 0;

    // This list of routes affected excludes client code. This means changing
    // a client component wont count as a route to trigger a reload on.
    //
    // A second trace is required to determine what routes had changed bundles,
    // since changing a layout affects all child routes. Additionally, routes
    // that do not have a bundle will not be cleared (as there is nothing to
    // clear for those)
    if (will_hear_hot_update &&
        current_bundle.had_reload_event &&
        (dev.incremental_result.framework_routes_affected.items.len +
            dev.incremental_result.html_routes_hard_affected.items.len) > 0 &&
        dev.bundling_failures.count() == 0)
    {
        has_route_bits_set = true;

        // A bit-set is used to avoid duplicate entries. This is not a problem
        // with `dev.incremental_result.framework_routes_affected`
        for (request of dev.incremental_result.framework_routes_affected.items) {
            const route = dev.router.routePtr(request.route_index);
            if (id := route.bundle.unwrap()) route_bits.set(id.get());
            if (request.should_recurse_when_visiting) {
                markAllRouteChildren(&dev.router, 1, .{route_bits}, request.route_index);
            }
        }
        for (route_bundle_index of dev.incremental_result.html_routes_hard_affected.items) {
            route_bits.set(route_bundle_index.get());
            route_bits_client.set(route_bundle_index.get());
        }

        // List 1
        let it = route_bits.iterator({ kind: .set });
        while (bundled_route_index := it.next()) {
            const bundle = &dev.route_bundles.items[bundled_route_index];
            if (bundle.active_viewers == 0) continue;
            w.writeInt(i32, @intCast(bundled_route_index), .little)?;
        }
    }
    w.writeInt(i32, -1, .little)?;

    // When client component roots get updated, the `client_components_affected`
    // list contains the server side versions of these roots. These roots are
    // traced to the routes so that the client-side bundles can be properly
    // invalidated.
    if (dev.incremental_result.client_components_affected.items.len > 0) {
        has_route_bits_set = true;

        dev.incremental_result.framework_routes_affected.clearRetainingCapacity();
        dev.incremental_result.html_routes_hard_affected.clearRetainingCapacity();
        dev.incremental_result.html_routes_soft_affected.clearRetainingCapacity();
        gts_guard.state.clear();

        for (index of dev.incremental_result.client_components_affected.items) {
            dev.server_graph.traceDependencies(index, &gts_guard.state, .no_stop, index)?;
        }

        // A bit-set is used to avoid duplicate entries. This is not a problem
        // with `dev.incremental_result.routes_affected`
        for (request of dev.incremental_result.framework_routes_affected.items) {
            const route = dev.router.routePtr(request.route_index);
            if (id := route.bundle.unwrap()) {
                route_bits.set(id.get());
                route_bits_client.set(id.get());
            }
            if (request.should_recurse_when_visiting) {
                markAllRouteChildren(&dev.router, 2, .{ route_bits, route_bits_client }, request.route_index);
            }
        }

        // Free old bundles
        let it = route_bits_client.iterator({ kind: .set });
        while (bundled_route_index := it.next()) {
            const bundle = &dev.route_bundles.items[bundled_route_index];
            bundle.invalidateClientBundle(dev);
        }
    } else if (dev.incremental_result.html_routes_hard_affected.items.len > 0) {
        // When only HTML routes were affected, there may not be any client
        // components that got affected, but the bundles for these HTML routes
        // are invalid now. That is why HTML routes above writes into
        // `route_bits_client`.

        // Free old bundles
        let it = route_bits_client.iterator({ kind: .set });
        while (bundled_route_index := it.next()) {
            const bundle = &dev.route_bundles.items[bundled_route_index];
            bundle.invalidateClientBundle(dev);
        }
    }

    // Softly affected HTML routes only need the bundle invalidated. WebSocket
    // connections don't have to be told anything.
    if (dev.incremental_result.html_routes_soft_affected.items.len > 0) {
        for (index of dev.incremental_result.html_routes_soft_affected.items) {
            dev.routeBundlePtr(index).invalidateClientBundle(dev);
            route_bits.set(index.get());
        }
        has_route_bits_set = true;
    }

    // `route_bits` will have all of the routes that were modified. If any of
    // these have active viewers, DevServer should inform them of CSS attachments. These
    // route bundles also need to be invalidated of their css attachments.
    if (has_route_bits_set &&
        (will_hear_hot_update || dev.incremental_result.had_adjusted_edges))
    {
        let it = route_bits.iterator({ kind: .set });
        // List 2
        while (i := it.next()) {
            const route_bundle = dev.routeBundlePtr(RouteBundle.Index.init(@intCast(i)));
            if (dev.incremental_result.had_adjusted_edges) {
                switch (route_bundle.data) {
                    .framework => |*fw_bundle| fw_bundle.cached_css_file_array.clearWithoutDeallocation(),
                    .html => |*html| {
                        if (blob := html.cached_response) {
                            blob.deref();
                            html.cached_response = null;
                        }
                    },
                }
            }
            if (route_bundle.active_viewers == 0 || !will_hear_hot_update) continue;
            w.writeInt(i32, @intCast(i), .little)?;

            // If no edges were changed, then it is impossible to
            // change the list of CSS files.
            if (dev.incremental_result.had_adjusted_edges) {
                gts_guard.state.clear();
                dev.client_graph.current_css_files.clearRetainingCapacity();
                dev.traceAllRouteImports(route_bundle, &gts_guard.state, .find_css)?;
                const css_ids = dev.client_graph.current_css_files.items;

                w.writeInt(i32, @intCast(css_ids.len), .little)?;
                for (css_id of css_ids) {
                    w.writeAll(&std.fmt.bytesToHex(std.mem.asBytes(&css_id), .lower))?;
                }
            } else {
                w.writeInt(i32, -1, .little)?;
            }
        }
    }
    w.writeInt(i32, -1, .little)?;

    if (will_hear_hot_update) {
        if (dev.client_graph.current_chunk_len > 0 || css_chunks.len > 0) {
            // Send CSS mutations
            w.writeInt(u32, @intCast(css_chunks.len), .little)?;
            const sources = bv2.graph.input_files.items(.source);
            for (chunk of css_chunks) {
                const key = sources[chunk.entry_point.source_index].path.keyForIncrementalGraph();
                const key_hash = bun.hash(key);
                const asset = dev.assets.get(key_hash) ?? continue;
                w.writeAll(&std.fmt.bytesToHex(std.mem.asBytes(&key_hash), .lower))?;
                const css_data = asset.blob.InternalBlob.bytes.items;
                w.writeInt(u32, @intCast(css_data.len), .little)?;
                w.writeAll(css_data)?;
            }

            // Send the JS chunk
            if (dev.client_graph.current_chunk_len > 0) {
                const script_id = hash: {
                    let source_map_hash: bun.bundle_v2.ContentHasher.Hash = .init(0x4b12); // arbitrarily different seed than what .initial_response uses
                    const keys = dev.client_graph.bundled_files.keys();
                    const values = dev.client_graph.bundled_files.values();
                    for (part of dev.client_graph.current_chunk_parts.items) {
                        source_map_hash.update(keys[part.get()]);
                        const val = values[part.get()].unpack();
                        if (source_map := val.source_map.get()) {
                            source_map_hash.update(source_map.vlq());
                        }
                    }
                    // Set the bottom bit. This ensures that the resource can never be confused for a route bundle.
                    break :hash SourceMapStore.Key.init(source_map_hash.final() | 1);
                };
                let it = dev.active_websocket_connections.keyIterator();
                let sockets: u32 = 0;
                while (socket_ptr_ptr := it.next()) {
                    const socket: *HmrSocket = socket_ptr_ptr.*;
                    if (socket.subscriptions.hot_update) {
                        let entry = bun.handleOom(socket.referenced_source_maps.getOrPut(dev.allocator(), script_id));
                        if (!entry.found_existing) {
                            sockets += 1;
                        } else {
                            // Source maps are hashed, so that creating an exact
                            // copy of a previous source map will simply
                            // reference the old one.
                        }
                        entry.value_ptr.* = undefined;
                    }
                }
                mapLog("inc {x}, for {d} sockets", .{ script_id.get(), sockets });
                const entry = switch (dev.source_maps.putOrIncrementRefCount(script_id, sockets)?) {
                    .uninitialized => |entry| brk: {
                        dev.client_graph.takeSourceMap(bv2.allocator(), dev.allocator(), entry)?;
                        break :brk entry;
                    },
                    .shared => |entry| entry,
                };
                w.writeInt(u32, entry.overlapping_memory_cost, .little)?;

                // Build and send the source chunk
                dev.client_graph.takeJSBundleToList(hot_update_payload, &{
                    kind: .hmr_chunk,
                    script_id: script_id,
                    console_log: dev.shouldReceiveConsoleLogFromBrowser(),
                })?;
            }
        } else {
            w.writeInt(i32, 0, .little)?;
        }

        dev.publish(.hot_update, hot_update_payload.items, .binary);
        had_sent_hmr_event = true;
    }

    if (dev.incremental_result.failures_added.items.len > 0) {
        dev.bundles_since_last_error = 0;

        let inspector_agent = dev.inspector();
        if (current_bundle.promise.strong.hasValue()) {
            const promise_guard = PromiseResetGuard{ promise: unsafe { &current_bundle.promise } };
            current_bundle.promise.setRouteBundleState(dev, .possible_bundling_failures);
            dev.sendSerializedFailures(
                DevResponse{
                    promise: DeferredRequest.PromiseResponse{
                        promise: current_bundle.promise.strong.take(),
                        global: dev.vm.global,
                    },
                },
                dev.bundling_failures.keys(),
                .bundler,
                inspector_agent,
            )?;
        }

        while (node := current_bundle.requests.popFirst()) {
            const req_guard = DeferredRequestGuard{ req: unsafe { &node.data } };
            const req = req_guard.req;

            let rb = dev.routeBundlePtr(req.route_bundle_index);
            rb.server_state = .possible_bundling_failures;

            const resp_opt: DevResponse? = switch (req.handler) {
                .aborted => null,
                .server_handler => |*saved| brk: {
                    let saved_copy = saved.*;
                    req.handler = .aborted;
                    const saved_ctx = saved_copy.ctx;
                    const r = saved_copy.response;
                    const still_open = !saved_ctx.isAbortedOrEnded();
                    if (still_open) {
                        saved_ctx.detachResponse();
                    }
                    saved_copy.deinit();
                    saved_ctx.deref();
                    break :brk if (still_open) DevResponse{ .http = r } else null;
                },
                .bundled_html_page => |ram| DevResponse{ .http = ram.response },
            };

            if (resp := resp_opt) {
                dev.sendSerializedFailures(
                    resp,
                    dev.bundling_failures.keys(),
                    .bundler,
                    inspector_agent,
                )?;
                inspector_agent = null;
            }
        }
        if (agent := inspector_agent) {
            let buf_guard = ManagedByteListGuard{ list: std.array_list.Managed(u8).init(bun.default_allocator) };
            dev.encodeSerializedFailures(dev.bundling_failures.keys(), &buf_guard.list, agent)?;
        }

        return;
    }

    if (dev.bundling_failures.count() == 0) {
        if (current_bundle.had_reload_event) {
            const clear_terminal = !debug.isVisible() && !dev.vm.transpiler.env.hasSetNoClearTerminalOnReload(false);
            if (clear_terminal) {
                Output.disableBuffering();
                Output.resetTerminalAll();
                Output.enableBuffering();
            }

            dev.printMemoryLine();

            dev.bundles_since_last_error += 1;
            if (dev.bundles_since_last_error > 1) {
                Output.prettyError("<cyan>[x{d}]<r> ", .{dev.bundles_since_last_error});
            }
        } else {
            dev.bundles_since_last_error = 0;
            dev.printMemoryLine();
        }

        const ms_elapsed = @divFloor(current_bundle.timer.read(), std.time.ns_per_ms);

        Output.prettyError("<green>{s} in {d}ms<r>", .{
            if (current_bundle.had_reload_event)
                "Reloaded"
            else
                "Bundled page",
            ms_elapsed,
        });

        // Intentionally creating a new scope here so we can limit the lifetime
        // of the `relative_path_buf`
        {
            const relative_path_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };

            // Compute a file name to display
            let file_name: ([]const u8)? = null;
            if (current_bundle.had_reload_event) {
                if (bv2.graph.entry_points.items.len > 0) {
                    file_name = dev.relativePath(
                        relative_path_guard.buf,
                        bv2.graph.input_files.items(.source)[bv2.graph.entry_points.items[0].get()].path.text,
                    );
                }
            } else {
                let opt_rbi: (RouteBundle.Index)? = null;
                if (first_req := current_bundle.requests.first) {
                    opt_rbi = first_req.data.route_bundle_index;
                } else {
                    const rbi_keys = current_bundle.promise.route_bundle_indices.keys();
                    if (rbi_keys.len > 0) {
                        opt_rbi = rbi_keys[0];
                    }
                }
                if (rbi := opt_rbi) {
                    switch (dev.routeBundlePtr(rbi).data) {
                        .html => |html| {
                            file_name = dev.relativePath(relative_path_guard.buf, html.html_bundle.data.bundle.data.path);
                        },
                        .framework => |fw| {
                            const route = dev.router.routePtr(fw.route_index);
                            const opt_id = route.file_page.unwrap() ?? route.file_layout.unwrap();
                            if (opaque_id := opt_id) {
                                const server_index = fromOpaqueFileId(.server, opaque_id);
                                const abs_path = dev.server_graph.bundled_files.keys()[server_index.get()];
                                file_name = dev.relativePath(relative_path_guard.buf, abs_path);
                            }
                        },
                    }
                }
            }

            const total_count = bv2.graph.entry_points.items.len;
            if (name := file_name) {
                Output.prettyError("<d>:<r> {s}", .{name});
                if (total_count > 1) {
                    Output.prettyError(" <d>+ {d} more<r>", .{total_count - 1});
                }
            }
        }
        Output.prettyError("\n", {});
        Output.flush();

        if (agent := dev.inspector()) {
            agent.notifyBundleComplete(dev.inspector_server_id, @floatFromInt(ms_elapsed));
        }
    }

    // Release the lock because the underlying handler may acquire one.
    dev.graph_safety_lock.unlock();
    const relock_guard = GraphSafetyRelockGuard{ lock: unsafe { &dev.graph_safety_lock } };

    // Set all the deferred routes up front, checking if any bundling failures reach them
    {
        let node: (*DeferredRequest.Node)? = current_bundle.requests.first;
        while (n := node) {
            let reaches_failure = false;
            if (dev.bundling_failures.count() > 0) {
                let trace_sfa_state = std.heap.stackFallback(65536, dev.allocator());
                const trace_sfa = trace_sfa_state.get();
                let trace_gts_guard = GraphTraceStateGuard{ state: dev.initGraphTraceState(trace_sfa, 0)?, alloc: trace_sfa };
                let trace_gts = *trace_gts_guard.state;
                dev.graph_safety_lock.lock();
                const trace_lock_guard = GraphSafetyLockGuard{ lock: unsafe { &dev.graph_safety_lock } };
                dev.traceAllRouteImports(dev.routeBundlePtr(n.data.route_bundle_index), trace_gts, .find_errors)?;
                reaches_failure = trace_gts.failures.items.len > 0;
            }
            let rb = dev.routeBundlePtr(n.data.route_bundle_index);
            rb.server_state = if (reaches_failure) .possible_bundling_failures else .loaded;
            node = n.next;
        }
    }

    if (current_bundle.promise.strong.hasValue()) {
        const promise_guard = PromiseDeinitGuard{ promise: unsafe { &current_bundle.promise } };
        current_bundle.promise.setRouteBundleState(dev, .loaded);
        dev.vm.eventLoop().enter();
        const el_guard = EventLoopExitGuard{ vm: unsafe { dev.vm } };
        current_bundle.promise.strong.resolve(dev.vm.global, .true)?;
    }

    while (node := current_bundle.requests.popFirst()) {
        const req_guard = DeferredRequestGuard{ req: unsafe { &node.data } };
        const req = req_guard.req;

        if (dev.routeBundlePtr(req.route_bundle_index).server_state == .possible_bundling_failures) {
            let trace_sfa_state = std.heap.stackFallback(65536, dev.allocator());
            const trace_sfa = trace_sfa_state.get();
            let trace_gts_guard = GraphTraceStateGuard{ state: dev.initGraphTraceState(trace_sfa, 0)?, alloc: trace_sfa };
            let trace_gts = *trace_gts_guard.state;
            dev.graph_safety_lock.lock();
            const trace_lock_guard = GraphSafetyLockGuard{ lock: unsafe { &dev.graph_safety_lock } };
            dev.traceAllRouteImports(dev.routeBundlePtr(req.route_bundle_index), trace_gts, .find_errors)?;
            if (trace_gts.failures.items.len > 0) {
                const resp_opt: DevResponse? = switch (req.handler) {
                    .aborted => null,
                    .server_handler => |*saved| brk: {
                        let saved_copy = saved.*;
                        req.handler = .aborted;
                        const saved_ctx = saved_copy.ctx;
                        const r = saved_copy.response;
                        const still_open = !saved_ctx.isAbortedOrEnded();
                        if (still_open) {
                            saved_ctx.detachResponse();
                        }
                        saved_copy.deinit();
                        // Drop the extra ref taken in deferRequest so RequestContext.deinit()/onRequestComplete() runs.
                        saved_ctx.deref();
                        break :brk if (still_open) DevResponse{ .http = r } else null;
                    },
                    .bundled_html_page => |ram| brk: {
                        req.handler = .aborted;
                        break :brk DevResponse{ .http = ram.response };
                    },
                };
                if (resp := resp_opt) {
                    dev.sendSerializedFailures(resp, trace_gts.failures.items, .bundler, null)?;
                }
                continue;
            }
        }

        let rb = dev.routeBundlePtr(req.route_bundle_index);
        rb.server_state = .loaded;

        switch (req.handler) {
            .aborted => continue,
            .server_handler => |saved| dev.onFrameworkRequestWithBundle(req.route_bundle_index, { saved: saved }, saved.response)?,
            .bundled_html_page => |ram| dev.onHtmlRequestWithBundle(req.route_bundle_index, ram.response, ram.method),
        }
    }
}

fn startNextBundleIfPresent(dev: *DevServer) {
    assert(dev.magic == .valid);
    // Clear the current bundle
    assert(dev.current_bundle == null);
    dev.emitVisualizerMessageIfNeeded();

    // If there were pending requests, begin another bundle.
    if (dev.next_bundle.reload_event != null || dev.next_bundle.requests.first != null || dev.next_bundle.promise.strong.hasValue()) {
        let sfb = std.heap.stackFallback(4096, dev.allocator());
        const temp_alloc = sfb.get();
        let entry_points_guard = EntryPointListGuard{ list: .empty, alloc: temp_alloc };
        let entry_points = *entry_points_guard.list;

        let is_reload = false;
        let timer = std.time.Timer.start() catch @panic("timers unsupported");
        if (dev.next_bundle.reload_event != null) {
            let current = dev.next_bundle.reload_event.?;
            dev.next_bundle.reload_event = null;

            timer = current.timer;

            while (true) {
                current.processFileList(dev, entry_points, temp_alloc);
                const next_event = dev.watcher_atomics.recycleEventFromDevServer(current);
                if (next_event == null) break;
                current = next_event.?;
                if (comptime Environment.isDebug) {
                    assert(current.debug_mutex.tryLock());
                }
            }

            is_reload = true;
        }

        for (route_bundle_index of dev.next_bundle.route_queue.keys()) {
            let rb = dev.routeBundlePtr(route_bundle_index);
            rb.server_state = .bundling;
            bun.handleOom(dev.appendRouteEntryPointsIfNotStale(entry_points, temp_alloc, route_bundle_index));
        }

        if (entry_points.set.count() > 0) {
            bun.handleOom(dev.startAsyncBundle(entry_points.*, is_reload, timer));
        }

        dev.next_bundle.route_queue.clearRetainingCapacity();
    }
}

/// Note: The log is not consumed here
pub fn handleParseTaskFailure(
    dev: *DevServer,
    e: anyerror,
    graph: bake.Graph,
    abs_path: []const u8,
    log: *const Log,
    bv2: *BundleV2,
): bun.OOM!void {
    dev.graph_safety_lock.lock();
    let unlocked = false;
    defer if (!unlocked) dev.graph_safety_lock.unlock();

    debug.log("handleParseTaskFailure({}, .{s}, {f}, {d} messages)", .{
        e,
        @tagName(graph),
        bun.fmt.quote(abs_path),
        log.msgs.items.len,
    });

    let watch_for_route_file = false;
    if (e == error.FileNotFound || e == error.ModuleNotFound) {
        // Special-case files being deleted. Note that if a file had never
        // existed, resolution would fail first.
        switch (graph) {
            .server, .ssr => dev.server_graph.onFileDeleted(abs_path, bv2),
            .client => {
                dev.client_graph.onFileDeleted(abs_path, bv2);
                // The html file of a route has no importer.
                if (file := dev.client_graph.bundled_files.get(abs_path)) {
                    const unpacked = file.unpack();
                    if (unpacked.html_route_bundle_index != null) {
                        watch_for_route_file = !unpacked.failed;
                        dev.client_graph.insertFailure(.abs_path, abs_path, log, false)?;
                    }
                }
            },
        }
    } else {
        switch (graph) {
            .server => dev.server_graph.insertFailure(.abs_path, abs_path, log, false)?,
            .ssr => dev.server_graph.insertFailure(.abs_path, abs_path, log, true)?,
            .client => dev.client_graph.insertFailure(.abs_path, abs_path, log, false)?,
        }
    }
    unlocked = true;
    dev.graph_safety_lock.unlock();

    if (watch_for_route_file) {
        // Bundles the route again once its html file exists, like a failed import.
        dev.directory_watchers.trackResolutionFailure(
            abs_path,
            std.fs.path.basename(abs_path),
            .client,
            .html,
        )?;
    }
}

/// Return a log to write resolution failures into.
pub fn getLogForResolutionFailures(dev: *DevServer, abs_path: []const u8, graph: bake.Graph): !*bun.logger.Log {
    assert(dev.current_bundle != null);
    const current_bundle = &dev.current_bundle.?;

    dev.graph_safety_lock.lock();
    const lock_guard = GraphSafetyLockGuard{ lock: unsafe { &dev.graph_safety_lock } };

    const owner = switch (graph == .client) {
        inline else => |is_client| @unionInit(
            SerializedFailure.Owner,
            if (is_client) "client" else "server",
            (if (is_client) dev.client_graph else dev.server_graph)
                .insertStale(abs_path, !is_client && graph == .ssr)?,
        ).encode(),
    };
    let gop = current_bundle.resolution_failure_entries.getOrPut(current_bundle.bv2.allocator(), owner)?;
    if (!gop.found_existing) {
        gop.value_ptr.* = bun.logger.Log.init(current_bundle.bv2.allocator());
    }
    return gop.value_ptr;
}

struct CacheEntry {
    kind: FileKind,
}

pub fn isFileCached(dev: *DevServer, path: []const u8, side: bake.Graph): CacheEntry? {
    // Barrel files with deferred records must always be re-parsed so the
    // barrel optimization can evaluate updated requested_exports.
    if (dev.barrel_files_with_deferrals.contains(path))
        return null;

    dev.graph_safety_lock.lock();
    const lock_guard = GraphSafetyLockGuard{ lock: unsafe { &dev.graph_safety_lock } };

    switch (side) {
        inline else => |side_comptime| {
            const g = switch (side_comptime) {
                .client => &dev.client_graph,
                .server => &dev.server_graph,
                .ssr => &dev.server_graph,
            };
            const index = g.bundled_files.getIndex(path) ??
                return null; // non-existent files are considered stale
            if (!g.stale_files.isSet(index)) {
                return { kind: g.getFileByIndex(.init(@intCast(index))).fileKind() };
            }
            return null;
        },
    }
}

fn appendOpaqueEntryPoint(
    dev: *DevServer,
    file_names: [][]const u8,
    entry_points: *EntryPointList,
    alloc: Allocator,
    comptime side: bake.Side,
    optional_id: auto,
)! {
    let file: OpaqueFileId = undefined;
    if (comptime @TypeOf(optional_id) == OpaqueFileId.Optional) {
        if (opt_id := optional_id.unwrap()) {
            file = opt_id;
        } else {
            return;
        }
    } else if (comptime @TypeOf(optional_id) == OpaqueFileId) {
        file = optional_id;
    } else {
        @compileError("invalid type here");
    }

    const file_index = fromOpaqueFileId(side, file);
    if (switch (side) {
        .server => dev.server_graph.stale_files.isSet(file_index.get()),
        .client => dev.client_graph.stale_files.isSet(file_index.get()),
    }) {
        entry_points.appendJs(alloc, file_names[file_index.get()], side.graph())?;
    }
}

pub fn routeBundlePtr(dev: *DevServer, idx: RouteBundle.Index): *RouteBundle {
    return &dev.route_bundles.items[idx.get()];
}

fn onRequest(dev: *DevServer, req: *Request, resp: auto) {
    let params: FrameworkRouter.MatchedParams = undefined;
    if (route_index := dev.router.matchSlow(req.url(), &params)) {
        let ctx = RequestEnsureRouteBundledCtx{
            dev: dev,
            req: { req: req },
            resp: AnyResponse.init(resp),
            kind: .server_handler,
            route_bundle_index: bun.handleOom(dev.getOrPutRouteBundle({ framework: route_index })),
        };
        dev.ensureRouteIsBundled(
            ctx.route_bundle_index,
            RequestEnsureRouteBundledCtx,
            &ctx,
        ) catch e => {
            if (e == error.JSError) {
                dev.vm.global.reportActiveExceptionAsUnhandled(e);
            } else if (e == error.JSTerminated) {
                dev.vm.global.reportActiveExceptionAsUnhandled(e);
            } else {
                bun.outOfMemory();
            }
        };
        return;
    }

    if (dev.server.?.config().onRequest != .zero) {
        dev.server.?.onRequest(req, AnyResponse.init(resp));
        return;
    }

    sendBuiltInNotFound(resp);
}

// TODO: path params
pub fn handleRenderRedirect(
    dev: *DevServer,
    saved_request: bun.jsc.API.SavedRequest,
    render_path: []const u8,
    resp: AnyResponse,
)! {
    // Match the render path against the router
    let params: FrameworkRouter.MatchedParams = undefined;
    if (route_index := dev.router.matchSlow(render_path, &params)) {
        let ctx = RequestEnsureRouteBundledCtx{
            dev: dev,
            req: { saved: saved_request },
            resp: resp,
            kind: .server_handler,
            route_bundle_index: bun.handleOom(dev.getOrPutRouteBundle({ framework: route_index })),
        };
        // Found a matching route, bundle it and handle the request
        dev.ensureRouteIsBundled(
            ctx.route_bundle_index,
            RequestEnsureRouteBundledCtx,
            &ctx,
        )?;
        return;
    }

    // No matching route found - render 404
    sendBuiltInNotFound(resp);
}

pub fn respondForHTMLBundle(dev: *DevServer, html: *HTMLBundle.HTMLBundleRoute, req: *uws.Request, resp: AnyResponse): bun.OOM!void {
    if (!isAllowedDevHost(dev, req)) {
        hostForbidden(resp);
        return;
    }
    let ctx = RequestEnsureRouteBundledCtx{
        dev: dev,
        req: { req: req },
        resp: resp,
        kind: .bundled_html_page,
        route_bundle_index: dev.getOrPutRouteBundle({ html: html })?,
    };
    dev.ensureRouteIsBundled(
        ctx.route_bundle_index,
        RequestEnsureRouteBundledCtx,
        &ctx,
    ) catch e => {
        if (e == error.OutOfMemory) return error.OutOfMemory;
        dev.vm.global.reportActiveExceptionAsUnhandled(e);
    };
}

fn getOrPutRouteBundle(dev: *DevServer, route: RouteBundle.UnresolvedIndex): !RouteBundle.Index {
    const index_location: *RouteBundle.Index.Optional = switch (route) {
        .framework => |route_index| &mut dev.router.routePtr(route_index).bundle,
        .html => |html| &mut html.dev_server_id,
    };
    if (bundle_index := index_location.unwrap()) {
        return bundle_index;
    }

    dev.graph_safety_lock.lock();
    const lock_guard = GraphSafetyLockGuard{ lock: unsafe { &dev.graph_safety_lock } };

    // A file delivers its html to one route bundle only: a route `server.reload()` re-registers reuses it.
    if (route == .html) {
        const html = route.html;
        if (file := dev.client_graph.bundled_files.get(html.bundle.data.path)) {
            if (existing := file.unpack().html_route_bundle_index) {
                html.dev_server_id = existing.toOptional();
                return existing;
            }
        }
    }

    const bundle_index = RouteBundle.Index.init(@intCast(dev.route_bundles.items.len));

    dev.route_bundles.ensureUnusedCapacity(dev.allocator(), 1)?;
    let bundle_data: RouteBundle.RouteBundleData = undefined;
    switch (route) {
        .framework => |route_index| {
            bundle_data = .{ framework: .{
                route_index: route_index,
                evaluate_failure: null,
                cached_module_list: .empty,
                cached_client_bundle_url: .empty,
                cached_css_file_array: .empty,
            } };
        },
        .html => |html| {
            const incremental_graph_index = dev.client_graph.insertStaleExtra(html.bundle.data.path, false, true)?;
            let packed_file = &dev.client_graph.bundled_files.values()[incremental_graph_index.get()];
            let file = packed_file.unpack();
            file.html_route_bundle_index = bundle_index;
            packed_file.* = file.pack();
            bundle_data = .{ html: .{
                html_bundle: .initRef(html),
                bundled_file: incremental_graph_index,
                script_injection_offset: .none,
                cached_response: null,
                bundled_html_text: null,
            } };
        },
    }
    dev.route_bundles.appendAssumeCapacity(.{
        data: bundle_data,
        client_script_generation: std.crypto.random.int(u32),
        server_state: .unqueued,
        client_bundle: null,
        active_viewers: 0,
    });
    index_location.* = bundle_index.toOptional();
    return bundle_index;
}

fn registerCatchAllHtmlRoute(dev: *DevServer, html: *HTMLBundle.HTMLBundleRoute)! {
    const bundle_index = getOrPutRouteBundle(dev, { html: html })?;
    dev.html_router.fallback = bundle_index.toOptional();
}

enum ErrorPageKind {
    /// Modules failed to bundle
    bundler,
    /// Modules failed to evaluate
    evaluation,
    /// Request handler threw
    runtime,
}

fn encodeSerializedFailures(
    dev: *const DevServer,
    failures: []const SerializedFailure,
    buf: *std.array_list.Managed(u8),
    inspector_agent: (*BunFrontendDevServerAgent)?,
): bun.OOM!void {
    let all_failures_len: usize = 0;
    for (fail of failures) all_failures_len += fail.data.len;
    let all_failures_guard = ArrayListU8Guard{ list: std.ArrayListUnmanaged(u8).initCapacity(dev.allocator(), all_failures_len)?, alloc: dev.allocator() };
    let all_failures = *all_failures_guard.list;
    for (fail of failures) all_failures.appendSliceAssumeCapacity(fail.data);

    const failures_start_buf_pos = buf.items.len;

    const len = bun.base64.encodeLen(all_failures.items);
    buf.ensureUnusedCapacity(len)?;
    const to_write_into = buf.unusedCapacitySlice();
    buf.items.len += bun.base64.encode(to_write_into, all_failures.items);

    // Re-use the encoded buffer to avoid encoding failures more times than neccecary.
    if (agent := inspector_agent) {
        assert(agent.isEnabled());
        const failures_encoded = buf.items[failures_start_buf_pos..];
        let str_guard = BunStringGuard{ str: bun.String.initLatin1OrASCIIView(failures_encoded) };
        agent.notifyBundleFailed(dev.inspector_server_id, &str_guard.str);
    }
}

fn sendSerializedFailures(
    dev: *DevServer,
    resp: DevResponse,
    failures: []const SerializedFailure,
    kind: ErrorPageKind,
    inspector_agent: (*BunFrontendDevServerAgent)?,
)! {
    let buf_guard = ManagedByteListGuard{ list: .initCapacity(dev.allocator(), 2048)? };
    let buf = *buf_guard.list;

    buf.appendSlice(switch (kind) {
        inline else => |k| std.fmt.comptimePrint(
            "<!doctype html>\n" ++
            "<html lang=\"en\">\n" ++
            "<head>\n" ++
            "<meta charset=\"UTF-8\" />\n" ++
            "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\" />\n" ++
            "<title>Bun - {[page_title]s}</title>\n" ++
            "<style>:root{{color-scheme:light dark}}body{{background:light-dark(white,black)}}</style>\n" ++
            "</head>\n" ++
            "<body>\n" ++
            "<noscript><h1 style=\"font:28px sans-serif;\">{[page_title]s}</h1><p style=\"font:20px sans-serif;\">Bun requires JavaScript enabled in the browser to render this error screen, as well as receive hot reloading events.</p></noscript>\n" ++
            "<script>let error=Uint8Array.from(atob(\""
        ,
            { page_title: switch (k) {
                .bundler => "Build Failed",
                .evaluation, .runtime => "Runtime Error",
            } },
        ),
    })?;

    dev.encodeSerializedFailures(failures, buf, inspector_agent)?;

    const pre = "\"),c=>c.charCodeAt(0));let config={bun:\"" ++ bun.Global.package_json_version_with_canary ++ "\"};";
    const post = "</script></body></html>";

    if (Environment.codegen_embed) {
        buf.appendSlice(pre ++ @embedFile("bake-codegen/bake.error.js") ++ post)?;
    } else {
        buf.appendSlice(pre)?;
        buf.appendSlice(bun.runtimeEmbedFile(.codegen_eager, "bake.error.js"))?;
        buf.appendSlice(post)?;
    }

    switch (resp) {
        .http => |r| {
            buf_guard.active = false;
            StaticRoute.sendBlobThenDeinit(r, &.fromArrayList(buf_guard.list), {
                mime_type: &.html,
                server: dev.server.?,
                status_code: 500,
            });
        },
        .promise => |_r| {
            let r = _r;
            buf_guard.active = false;
            let any_blob = bun.webcore.Blob.Any.fromArrayList(buf_guard.list);
            let headers_guard = HeadersGuard{ headers: bun.http.Headers.@"from"(null, bun.default_allocator, { body: &any_blob })? };
            let headers = *headers_guard.headers;
            bun.handleOom(headers.append("Content-Type", MimeType.html.value));
            if (headers.get("etag") == null) {
                if (any_blob.slice().len > 0) {
                    bun.handleOom(bun.http.ETag.appendToHeaders(any_blob.slice(), headers));
                }
            }
            const fetch_headers = headers.toFetchHeaders(r.global)?;
            let response = Response.init(
                {
                    status_code: 500,
                    headers: fetch_headers,
                },
                { value: { Blob: any_blob.toBlob(r.global) } },
                bun.String.empty,
                false,
            );
            dev.vm.eventLoop().enter();
            const el_guard = EventLoopExitGuard{ vm: unsafe { dev.vm } };
            r.promise.reject(r.global, response.toJS(r.global))?;
        },
    }
}

fn sendBuiltInNotFound(resp: auto) {
    const message = "404 Not Found";
    resp.writeStatus("404 Not Found");
    resp.end(message, true);
}

fn printMemoryLine(dev: *DevServer) {
    if (comptime !AllocationScope.enabled) {
        return;
    }
    if (!debug.isVisible()) return;
    const stats = dev.allocation_scope.stats();
    Output.prettyErrorln("<d>DevServer tracked {f}, measured: {} ({f}), process: {f}<r>", .{
        bun.fmt.size(dev.memoryCost(), {}),
        stats.num_allocations,
        bun.fmt.size(stats.total_memory_allocated, {}),
        bun.fmt.size(bun.sys.selfProcessMemoryUsage() ?? 0, {}),
    });
}

pub enum FileKind: u2 {
    /// Files that failed to bundle or do not exist on disk will appear in the
    /// graph as "unknown".
    unknown,
    /// `code` is JavaScript code. This field is also used for HTML files, where
    /// the associated JS just calls `require` to emulate the script tags.
    js,
    /// `code` is JavaScript code of a module exporting a single file path.
    /// This is used when the loader is not `css` nor `isJavaScriptLike()`
    asset,
    /// `code` is the URL where the CSS file is to be fetched from, ex.
    /// '/_bun/css/0000000000000000.css'
    css,

    fn hasInlineJsCodeChunk(): bool {
        return switch (_) {
            .js, .asset => true,
            else => false,
        };
    }
}

pub const IncrementalGraph = IncrementalGraphMod.IncrementalGraph;

pub struct IncrementalResult {
    /// When tracing a file's dependencies via `traceDependencies`, this is
    /// populated with the hit `Route.Index`s. To know what framework
    /// `RouteBundle`s are affected, the route graph must be traced downwards.
    /// Tracing is used for multiple purposes.
    framework_routes_affected: ArrayListUnmanaged(RouteIndexAndRecurseFlag),
    /// HTML routes have slightly different anatomy than their
    /// framework-provided counterparts, and get a separate list.
    /// This list is just for when a script/style URL needs to be rewritten.
    html_routes_soft_affected: ArrayListUnmanaged(RouteBundle.Index),
    /// Requires a hard reload of active viewers.
    /// - Changed HTML File
    /// - Non-JS/CSS link between HTML file and import, such as image.
    html_routes_hard_affected: ArrayListUnmanaged(RouteBundle.Index),
    /// Set to true if any IncrementalGraph edges were added or removed.
    had_adjusted_edges: bool,

    // The following three fields are populated during `receiveChunk`

    /// Components to add to the client manifest
    client_components_added: ArrayListUnmanaged(IncrementalGraph(.server).FileIndex),
    /// Components to remove from the client manifest
    client_components_removed: ArrayListUnmanaged(IncrementalGraph(.server).FileIndex),
    /// This list acts as a free list. The contents of these slices must remain
    /// valid; they have to be so the affected routes can be cleared of the
    /// failures and potentially be marked valid. At the end of an
    /// incremental update, the slices are freed.
    failures_removed: ArrayListUnmanaged(SerializedFailure),

    /// Client boundaries that have been added or modified. At the end of a hot
    /// update, these are traced to their route to mark the bundles as stale (to
    /// be generated on Cmd+R)
    ///
    /// Populated during `traceDependencies`
    client_components_affected: ArrayListUnmanaged(IncrementalGraph(.server).FileIndex),

    /// The list of failures which will have to be traced to their route. Such
    /// tracing is deferred until the second pass of finalizeBundle as the
    /// dependency graph may not fully exist at the time the failure is indexed.
    ///
    /// Populated from within the bundler via `handleParseTaskFailure`, as well
    /// as at the start of `indexFailures`.
    ///
    /// This is also populated when calling `traceImports` with `find_errors`
    failures_added: ArrayListUnmanaged(SerializedFailure),

    pub const empty: IncrementalResult = IncrementalResult_empty;

    fn reset(*_) {
        _.framework_routes_affected.clearRetainingCapacity();
        _.html_routes_soft_affected.clearRetainingCapacity();
        _.html_routes_hard_affected.clearRetainingCapacity();
        assert(_.failures_removed.items.len == 0);
        _.failures_added.clearRetainingCapacity();
        _.client_components_added.clearRetainingCapacity();
        _.client_components_removed.clearRetainingCapacity();
        _.client_components_affected.clearRetainingCapacity();
    }
}

/// Used during an incremental update to determine what "HMR roots"
/// are affected. Set for all `bundled_files` that have been visited
/// by the dependency tracing logic.
pub struct GraphTraceState {
    client_bits: DynamicBitSetUnmanaged,
    server_bits: DynamicBitSetUnmanaged,
    failures: ArrayListUnmanaged(SerializedFailure) = .empty,

    fn bits(*_, side: bake.Side): *DynamicBitSetUnmanaged {
        return switch (side) {
            .client => &_.client_bits,
            .server => &_.server_bits,
        };
    }

    fn deinit(*_, alloc: Allocator) {
        _.client_bits.deinit(alloc);
        _.server_bits.deinit(alloc);
        _.failures.deinit(alloc);
    }

    fn clear(*_) {
        _.server_bits.setAll(false);
        _.client_bits.setAll(false);
        _.failures.clearRetainingCapacity();
    }

    fn resize(*_, side: bake.Side, alloc: Allocator, new_size: usize)! {
        const b = switch (side) {
            .client => &_.client_bits,
            .server => &_.server_bits,
        };
        if (b.bit_length < new_size) {
            b.resize(alloc, new_size, false)?;
        }
    }

    fn clearAndFree(*_, alloc: Allocator) {
        _.client_bits.resize(alloc, 0, false) catch
            unreachable; // freeing memory can not fail
        _.server_bits.resize(alloc, 0, false) catch
            unreachable; // freeing memory can not fail
        _.failures.clearAndFree(alloc);
    }
}

pub enum TraceImportGoal {
    find_css,
    find_client_modules,
    find_errors,
}

/// `extra_client_bits` is specified if it is possible that the client graph may
/// increase in size while the bits are being used. This happens with CSS files,
/// though [TODO] might not actually be necessary.
fn initGraphTraceState(dev: *const DevServer, sfa: Allocator, extra_client_bits: usize): !GraphTraceState {
    let server_bits_guard = DynamicBitSetGuard{ bits: DynamicBitSetUnmanaged.initEmpty(sfa, dev.server_graph.bundled_files.count())?, alloc: sfa };
    const client_bits = DynamicBitSetUnmanaged.initEmpty(sfa, dev.client_graph.bundled_files.count() + extra_client_bits)?;
    server_bits_guard.active = false;
    return { server_bits: server_bits_guard.bits, client_bits: client_bits };
}


pub enum ChunkKind: u1 {
    initial_response,
    hmr_chunk,
}


// For debugging, it is helpful to be able to see bundles.
pub fn dumpBundle(dump_dir: std.fs.Dir, graph: bake.Graph, rel_path: []const u8, chunk: []const u8, wrap: bool)! {
    const buf_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
    const name = bun.path.joinAbsStringBuf("/", buf_guard.buf, &.{
        @tagName(graph),
        rel_path,
    }, .auto)[1..];
    const inner_dir_guard = DirCloseGuard{ dir: dump_dir.makeOpenPath(bun.Dirname.dirname(u8, name).?, {})? };

    const file_guard = FileCloseGuard{ file: inner_dir_guard.dir.createFile(bun.path.basename(name), {})? };
    let file_buffer: [1024]u8 = undefined;
    let file_writer = file_guard.file.writerStreaming(&file_buffer);
    const bufw = &file_writer.interface;

    if (!bun.strings.hasSuffixComptime(rel_path, ".map")) {
        bufw.print("// {f} bundled for {s}\n", .{
            bun.fmt.quote(rel_path),
            @tagName(graph),
        })?;
        bufw.print("// Bundled at {d}, Bun " ++ bun.Global.package_json_version_with_canary ++ "\n", .{
            std.time.nanoTimestamp(),
        })?;
    }

    // Wrap in an object to make it valid syntax. Regardless, these files
    // are never executable on their own as they contain only a single module.

    if (wrap)
        bufw.writeAll("({\n")?;

    bufw.writeAll(chunk)?;

    if (wrap)
        bufw.writeAll("});\n")?;

    bufw.flush()?;
}

pub noinline fn dumpBundleForChunk(dev: *DevServer, dump_dir: std.fs.Dir, side: bake.Side, key: []const u8, code: []const u8, wrap: bool, is_ssr_graph: bool)  {
    const cwd = dev.root;
    let a: bun.PathBuffer = undefined;
    const max_path_2 = bun.MAX_PATH_BYTES * 2;
    let b: [max_path_2]u8 = undefined;
    const rel_path = bun.path.relativeBufZ(&a, cwd, key);
    const size = std.mem.replacementSize(u8, rel_path, ".." ++ std.fs.path.sep_str, "_.._" ++ std.fs.path.sep_str);
    * = std.mem.replace(u8, rel_path, ".." ++ std.fs.path.sep_str, "_.._" ++ std.fs.path.sep_str, &b);
    const rel_path_escaped = b[0..size];
    dumpBundle(dump_dir, switch (side) {
        .client => .client,
        .server => if (is_ssr_graph) .ssr else .server,
    }, rel_path_escaped, code, wrap) catch e => {
        bun.handleErrorReturnTrace(e, @errorReturnTrace());
        Output.warn("Could not dump bundle: {}", .{e});
    };
}

pub fn emitVisualizerMessageIfNeeded(dev: *DevServer) {
    if (!bun.FeatureFlags.bake_debugging_features) return;
    const mem_vis_guard = MemoryVisualizerGuard{ dev: dev };
    if (dev.emit_incremental_visualizer_events == 0) return;

    let sfb = std.heap.stackFallback(65536, dev.allocator());
    let payload_guard = ManagedByteListGuard{
        list: std.array_list.Managed(u8).initCapacity(sfb.get(), 65536) catch
            unreachable, // enough space on the stack
    };
    let payload = *payload_guard.list;

    dev.writeVisualizerMessage(payload) catch return; // visualizer does not get an update if it OOMs

    dev.publish(.incremental_visualizer, payload.items, .binary);
}

pub fn emitMemoryVisualizerMessageTimer(timer: *EventLoopTimer, _: *const bun.timespec) {
    if (!bun.FeatureFlags.bake_debugging_features) return;
    const dev: *DevServer = unsafe { @alignCast(@fieldParentPtr("memory_visualizer_timer", timer)) };
    assert(dev.magic == .valid);
    dev.emitMemoryVisualizerMessage();
    timer.state = .FIRED;
    dev.vm.timer.update(timer, &bun.timespec.msFromNow(.allow_mocked_time, 1000));
}

pub fn emitMemoryVisualizerMessageIfNeeded(dev: *DevServer) {
    if (!bun.FeatureFlags.bake_debugging_features) return;
    if (dev.emit_memory_visualizer_events == 0) return;
    dev.emitMemoryVisualizerMessage();
}

pub fn emitMemoryVisualizerMessage(dev: *DevServer) {
    comptime assert(bun.FeatureFlags.bake_debugging_features);
    bun.debugAssert(dev.emit_memory_visualizer_events > 0);

    let sfb = std.heap.stackFallback(65536, dev.allocator());
    let payload_guard = ManagedByteListGuard{
        list: std.array_list.Managed(u8).initCapacity(sfb.get(), 65536) catch
            unreachable, // enough capacity on the stack
    };
    let payload = *payload_guard.list;
    payload.appendAssumeCapacity(MessageId.memory_visualizer.char());
    writeMemoryVisualizerMessage(dev, payload) catch return; // drop packet
    dev.publish(.memory_visualizer, payload.items, .binary);
}

@c struct MemoryVisualizerFields {
    incremental_graph_client: u32,
    incremental_graph_server: u32,
    js_code: u32,
    source_maps: u32,
    assets: u32,
    other: u32,
    devserver_tracked: u32,
    process_used: u32,
    system_used: u32,
    system_total: u32,
}

pub fn writeMemoryVisualizerMessage(dev: *DevServer, payload: *std.array_list.Managed(u8))! {
    const w = payload.writer();
    const Fields = MemoryVisualizerFields;
    const cost = dev.memoryCostDetailed();
    const system_total = bun.api.node.os.totalmem();
    w.writeStruct(Fields{
        incremental_graph_client: @truncate(cost.incremental_graph_client),
        incremental_graph_server: @truncate(cost.incremental_graph_server),
        js_code: @truncate(cost.js_code),
        source_maps: @truncate(cost.source_maps),
        assets: @truncate(cost.assets),
        other: @truncate(cost.other),
        devserver_tracked: if (comptime AllocationScope.enabled)
            @truncate(dev.allocation_scope.stats().total_memory_allocated)
        else
            0,
        process_used: @truncate(bun.sys.selfProcessMemoryUsage() ?? 0),
        system_used: @truncate(system_total -| bun.api.node.os.freemem()),
        system_total: @truncate(system_total),
    })?;

    // SourceMapStore is easy to leak refs in.
    {
        const keys = dev.source_maps.entries.keys();
        const values = dev.source_maps.entries.values();
        w.writeInt(u32, @intCast(keys.len), .little)?;
        for (i of 0..keys.len) {
            const key = keys[i];
            const value = values[i];
            bun.assert(value.ref_count > 0);
            w.writeAll(std.mem.asBytes(&key.get()))?;
            w.writeInt(u32, value.ref_count, .little)?;
            if (entry := dev.source_maps.locateWeakRef(key)) {
                w.writeInt(u32, entry.ref.count, .little)?;
                // floats are easier to decode in JS
                const expire_f64: f64 = @floatFromInt(entry.ref.expire);
                w.writeAll(std.mem.asBytes(&expire_f64))?;
            } else {
                w.writeInt(u32, 0, .little)?;
            }
            w.writeInt(u32, @truncate(value.files.len), .little)?;
            w.writeInt(u32, value.overlapping_memory_cost, .little)?;
        }
    }
}

pub fn writeVisualizerMessage(dev: *DevServer, payload: *std.array_list.Managed(u8))! {
    payload.appendAssumeCapacity(MessageId.visualizer.char());
    const w = payload.writer();

    inline for (side of @as([2]bake.Side, [ .client, .server ])) {
        const g = if (side == .client) &dev.client_graph else &dev.server_graph;
        w.writeInt(u32, @intCast(g.bundled_files.count()), .little)?;
        const bf_keys = g.bundled_files.keys();
        const bf_vals = g.bundled_files.values();
        for (i of 0..bf_keys.len) {
            const k = bf_keys[i];
            const v = bf_vals[i];
            const file = v.unpack();
            const relative_path_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
            const normalized_key = dev.relativePath(relative_path_guard.buf, k);
            w.writeInt(u32, @intCast(normalized_key.len), .little)?;
            if (k.len == 0) continue;
            w.writeAll(normalized_key)?;
            w.writeByte(@intFromBool(g.stale_files.isSetAllowOutOfBound(@intCast(i), true) || file.failed))?;
            w.writeByte(@intFromBool(side == .server && file.is_rsc))?;
            w.writeByte(@intFromBool(side == .server && file.is_ssr))?;
            w.writeByte(@intFromBool(switch (side) {
                .server => file.is_route,
                .client => file.html_route_bundle_index != null,
            }))?;
            w.writeByte(@intFromBool(side == .client && file.is_special_framework_file))?;
            w.writeByte(@intFromBool(switch (side) {
                .server => file.is_client_component_boundary,
                .client => file.is_hmr_root,
            }))?;
        }
    }
    inline for (g of .{ &dev.client_graph, &dev.server_graph }) {
        const G = @TypeOf(g.*);

        w.writeInt(u32, @intCast(g.edges.items.len - g.edges_free_list.items.len), .little)?;
        for (i of 0..g.edges.items.len) {
            const edge = g.edges.items[i];
            if (std.mem.indexOfScalar(G.EdgeIndex, g.edges_free_list.items, G.EdgeIndex.init(@intCast(i))) != null)
                continue;

            w.writeInt(u32, @intCast(edge.dependency.get()), .little)?;
            w.writeInt(u32, @intCast(edge.imported.get()), .little)?;
        }
    }
}

pub fn onWebSocketUpgrade(
    dev: *DevServer,
    res: auto,
    req: *Request,
    upgrade_ctx: *uws.WebSocketUpgradeContext,
    id: usize,
) {
    assert(id == 0);
    if (!isAllowedDevHost(dev, req)) {
        hostForbidden(AnyResponse.init(res));
        return;
    }
    if (!isAllowedDevOrigin(req)) {
        originForbidden(AnyResponse.init(res));
        return;
    }

    const dw = HmrSocket.new(dev, res);
    bun.handleOom(dev.active_websocket_connections.put(dev.allocator(), dw, undefined));
    // Hold a pending request across upgrade so HmrSocket.onOpen sets underlying before dev.deinit().
    const srv = dev.server.?;
    srv.onPendingRequest();
    defer srv.onRequestComplete();
    const upgraded = res.upgrade(
        HmrSocketPtr,
        dw,
        req.header("sec-websocket-key") ?? "",
        req.header("sec-websocket-protocol") ?? "",
        req.header("sec-websocket-extension") ?? "",
        upgrade_ctx,
    );
    if (upgraded == null) {
        * = dev.active_websocket_connections.remove(dw);
        dev.allocator().destroy(dw);
    }
}

/// Every message is to use `.binary`/`ArrayBuffer` transport mode. The first byte
/// indicates a Message ID; see comments on each type for how to interpret the rest.
/// Avoid changing message ID values, as some of these are hard-coded in tests.
///
/// This format is only intended for communication via the browser and DevServer.
/// Server-side HMR is implemented using a different interface. This API is not
/// versioned alongside Bun; breaking changes may occur at any point.
///
/// All integers are sent in little-endian.
pub enum MessageId: u8 {
    /// Version payload. Sent on connection startup. The client should issue a
    /// hard-reload when it mismatches with its `config.version`.
    version = 'V',
    /// Sent on a successful bundle, containing client code, updates routes, and
    /// changed CSS files. Emitted on the `.hot_update` topic.
    ///
    /// - For each server-side updated route:
    ///   - `i32`: Route Bundle ID
    /// - `i32`: -1 to indicate end of list
    /// - For each route stylesheet lists affected:
    ///   - `i32`: Route Bundle ID
    ///   - `u32`: Length of route pattern
    ///   - `[n]u8` UTF-8: Route pattern
    ///   - `u32`: Number of CSS attachments: For Each
    ///     - `[16]u8` ASCII: CSS identifier
    /// - `i32`: -1 to indicate end of list
    /// - `u32`: Number of CSS mutations. For Each:
    ///   - `[16]u8` ASCII: CSS identifier
    ///   - `u32`: Length of CSS code
    ///   - `[n]u8` UTF-8: CSS payload
    /// - `[n]u8` UTF-8: JS Payload. No length, rest of buffer is text.
    ///           Can be empty if no client-side code changed.
    ///
    /// The first list contains route changes that require a page reload, but
    /// frameworks can perform via `onServerSideReload`. Fallback behavior
    /// is to call `location.reload();`
    ///
    /// The second list is sent to inform the current list of CSS files
    /// reachable by a route, recalculated whenever an import is added or
    /// removed as that can inadvertently affect the CSS list.
    ///
    /// The third list contains CSS mutations, which are when the underlying
    /// CSS file itself changes.
    ///
    /// The JS payload is the remaining data. If defined, it can be passed to
    /// `eval`, resulting in an object of new module callables.
    hot_update = 'u',
    /// Sent when the list of errors changes.
    ///
    /// - `u32`: Removed errors. For Each:
    ///   - `u32`: Error owner
    /// - Remainder are added errors. For Each:
    ///   - `SerializedFailure`: Error Data
    errors = 'e',
    /// A message from the browser. This is used to communicate.
    /// - `u32`: Unique ID for the browser tab. Each tab gets a different ID
    /// - `[n]u8`: Opaque bytes, untouched from `IncomingMessageId.browser_error`
    browser_message = 'b',
    /// Sent to clear the messages from `browser_error`
    /// - For each removed ID:
    ///   - `u32`: Unique ID for the browser tab.
    browser_message_clear = 'B',
    /// Sent when a request handler error is emitted. Each route will own at
    /// most 1 error, where sending a new request clears the original one.
    ///
    /// - `u32`: Removed errors. For Each:
    ///   - `u32`: Error owner
    /// - `u32`: Length of route pattern
    /// - `[n]u8`: UTF-8 Route pattern
    /// - `SerializedFailure`: The one error list for the request
    request_handler_error = 'h',
    /// Payload for `incremental_visualizer.html`. Contains both graphs.
    /// This can be accessed via `/_bun/incremental_visualizer`.
    ///
    /// - `u32`: Number of files in `client_graph`. For Each:
    ///   - `u32`: Length of name. If zero then no other fields are provided.
    ///   - `[n]u8`: File path in UTF-8 encoded text
    ///   - `u8`: If file is stale, set 1
    ///   - `u8`: If file is in server graph, set 1
    ///   - `u8`: If file is in ssr graph, set 1
    ///   - `u8`: If file is a server-side route root, set 1
    ///   - `u8`: If file is a server-side component boundary file, set 1
    /// - `u32`: Number of files in the server graph. For Each:
    ///   - Repeat the same parser for the client graph
    /// - `u32`: Number of client edges. For Each:
    ///   - `u32`: File index of the dependency file
    ///   - `u32`: File index of the imported file
    /// - `u32`: Number of server edges. For Each:
    ///   - `u32`: File index of the dependency file
    ///   - `u32`: File index of the imported file
    visualizer = 'v',
    /// Payload for `memory_visualizer.html`.]
    /// This can be accessed via `/_bun/memory_visualizer`.
    ///
    /// - u32: incremental_graph_client
    /// - u32: incremental_graph_server
    /// - u32: js_code
    /// - u32: source_maps
    /// - u32: assets
    /// - u32: other
    /// - u32: devserver_tracked
    /// - u32: process_used
    /// - u32: system_used
    /// - u32: system_total
    memory_visualizer = 'M',
    /// Sent in response to `set_url`.
    /// - `u32`: Route index
    set_url_response = 'n',
    /// Used for synchronization in DevServer tests, to identify when a update was
    /// acknowledged by the watcher but intentionally took no action.
    /// - `u8`: See bake-harness.ts WatchSynchronization enum.
    testing_watch_synchronization = 'r',

    inline fn char(): u8 {
        return @intFromEnum(_);
    }
}

/// Avoid changing message ID values, as some of these are hard-coded in tests.
pub enum IncomingMessageId: u8 {
    /// Initialization packet.
    /// - [8]u8: Source Map ID, from the client config. Encoded in HEX
    ///
    /// Responsibilities:
    /// - Clear SourceMapStore's weak reference, move as a strong ref on HmrSocket.
    init = 'i',
    /// Subscribe to an event channel. Payload is a sequence of chars available
    /// in HmrTopic.
    subscribe = 's',
    /// Emitted on client-side navigations.
    /// Rest of payload is a UTF-8 string.
    set_url = 'n',
    /// Tells the DevServer to batch events together.
    testing_batch_events = 'H',

    /// Console log from the client
    console_log = 'l',
    /// Tells the DevServer to unref a source map.
    /// - `u64`: SourceMapStore key
    unref_source_map = 'u',

    /// Invalid data
    _,
}

pub enum ConsoleLogKind: u8 {
    log = 'l',
    e = 'e',
}

@packed(u6)
pub struct HmrTopicBits {
    hot_update: bool = false,
    errors: bool = false,
    browser_error: bool = false,
    incremental_visualizer: bool = false,
    memory_visualizer: bool = false,
    testing_watch_synchronization: bool = false,
}

pub enum HmrTopic: u8 {
    hot_update = 'h',
    errors = 'e',
    browser_error = 'E',
    incremental_visualizer = 'v',
    memory_visualizer = 'M',
    testing_watch_synchronization = 'r',

    /// Invalid data
    _,

    const max_count = 6;
    const Bits = HmrTopicBits;

    /// uWS topic name for this HMR channel. The leading `0xFF` byte cannot
    /// occur in WTF-8, so no topic string passed to `ServerWebSocket`
    /// `subscribe()`/`publish()` or `Server.publish()` can ever name it.
    fn uwsTopic(): [2]u8 {
        const result: [2]u8 = [ @as(u8, 0xFF), @intFromEnum(_) ];
        return result;
    }
}


pub fn routeToBundleIndexSlow(dev: *DevServer, pattern: []const u8): RouteBundle.Index? {
    let params: FrameworkRouter.MatchedParams = undefined;
    if (route_index := dev.router.matchSlow(pattern, &params)) {
        return bun.handleOom(dev.getOrPutRouteBundle({ framework: route_index }));
    }
    if (html := dev.html_router.get(pattern)) {
        return bun.handleOom(dev.getOrPutRouteBundle({ html: html }));
    }
    return null;
}

struct c {
    // BakeSourceProvider.cpp
    extern fn BakeGetDefaultExportFromModule(global: *jsc.JSGlobalObject, module: JSValue): JSValue ;

    static fn BakeLoadServerHmrPatch(global: *jsc.JSGlobalObject, code: bun.String): bun.JSError!JSValue {
        const f = @extern(*const fn (*jsc.JSGlobalObject, bun.String) callconv(.c) JSValue, { name: "BakeLoadServerHmrPatch" }).*;
        return bun.jsc.fromJSHostCall(global, @src(), f, .{ global, code });
    }

    static fn BakeLoadServerHmrPatchWithSourceMap(global: *jsc.JSGlobalObject, code: bun.String, source_map_json_ptr: [*]const u8, source_map_json_len: usize): bun.JSError!JSValue {
        const f = @extern(*const fn (*jsc.JSGlobalObject, bun.String, [*]const u8, usize) callconv(.c) JSValue, { name: "BakeLoadServerHmrPatchWithSourceMap" }).*;
        return bun.jsc.fromJSHostCall(global, @src(), f, .{ global, code, source_map_json_ptr, source_map_json_len });
    }

    static fn BakeLoadInitialServerCode(global: *jsc.JSGlobalObject, code: bun.String, separate_ssr_graph: bool): bun.JSError!JSValue {
        const f = @extern(*const fn (*jsc.JSGlobalObject, bun.String, bool) callconv(.c) JSValue, { name: "BakeLoadInitialServerCode" }).*;
        return bun.jsc.fromJSHostCall(global, @src(), f, .{ global, code, separate_ssr_graph });
    }
}

fn markAllRouteChildren(router: *FrameworkRouter, comptime n: comptime_int, bits: [n]*DynamicBitSetUnmanaged, route_index: Route.Index) {
    let next = router.routePtr(route_index).first_child.unwrap();
    while (child_index := next) {
        const route = router.routePtr(child_index);
        if (index := route.bundle.unwrap()) {
            inline for (b of bits)
                b.set(index.get());
        }
        markAllRouteChildren(router, n, bits, child_index);
        next = route.next_sibling.unwrap();
    }
}

fn markAllRouteChildrenFailed(dev: *DevServer, route_index: Route.Index) {
    let next = dev.router.routePtr(route_index).first_child.unwrap();
    while (child_index := next) {
        const route = dev.router.routePtr(child_index);
        if (index := route.bundle.unwrap()) {
            dev.routeBundlePtr(index).server_state = .possible_bundling_failures;
        }
        markAllRouteChildrenFailed(dev, child_index);
        next = route.next_sibling.unwrap();
    }
}

pub fn inspector(dev: *const DevServer): (*BunFrontendDevServerAgent)? {
    if (*debugger := dev.vm.debugger) {
        if (debugger.frontend_dev_server_agent.isEnabled()) {
            return &debugger.frontend_dev_server_agent;
        }
    }

    return null;
}


/// Called on watcher's thread; Access to dev-server state restricted.
pub fn onFileUpdate(dev: *DevServer, events: []Watcher.Event, changed_files: []Watcher.ChangedFilePath, watchlist: Watcher.ItemList) {
    assert(dev.magic == .valid);
    debug.log("onFileUpdate start", {});

    const slice = watchlist.slice();
    const file_paths = slice.items(.file_path);
    let counts = slice.items(.count);
    const kinds = slice.items(.kind);

    const ev = dev.watcher_atomics.watcherAcquireEvent();
    const watcher_guard = WatcherUpdateGuard{ dev: dev, ev: ev };

    for (event of events) {
        // TODO: why does this out of bounds when you delete every file in the directory?
        if (event.index >= file_paths.len) continue;

        const file_path = file_paths[event.index];
        const update_count = counts[event.index] + 1;
        counts[event.index] = update_count;
        const kind = kinds[event.index];

        const kind_name = kind.name();
        debug.log("{s} change: {s} {f}", .{ kind_name, file_path, event.op });

        switch (kind) {
            .file => {
                if (event.op.delete || event.op.rename) {
                    // TODO: audit this line heavily
                    dev.bun_watcher.removeAtIndex(event.index, 0, [], .file);
                }

                ev.appendFile(dev.allocator(), file_path);
            },
            .directory => {
                // INotifyWatcher stores sub paths into `changed_files`
                // the other platforms do not appear to write anything into `changed_files` ever.
                if (Environment.isLinux) {
                    // A merged WatchEvent may carry multiple sub-path names
                    // (e.g. CREATE a.tmp + MOVED_TO a.ts in one coalesced
                    // batch). Forward every name; indexing only the first
                    // would drop the rename target and leave it un-watched.
                    const names = event.names(changed_files);
                    if (names.len > 0) {
                        for (maybe_sub_path of names) {
                            ev.appendDir(dev.allocator(), file_path, maybe_sub_path);
                        }
                    } else {
                        ev.appendDir(dev.allocator(), file_path, null);
                    }
                } else {
                    ev.appendDir(dev.allocator(), file_path, null);
                }
            },
        }
    }
}

pub fn onWatchError(_: *DevServer, e: bun.sys.Error) {
    if (e.path.len > 0) {
        Output.err(e, "failed to watch {f} for hot-reloading", .{bun.fmt.quote(e.path)});
    } else {
        Output.err(e, "failed to watch files for hot-reloading", {});
    }
    Output.warn("The development server is still running, but hot-reloading is disabled until a restart.", {});
    // TODO: attempt to automatically restart the watcher thread, perhaps wait for next request.
}

pub fn publish(dev: *DevServer, topic: HmrTopic, message: []const u8, opcode: uws.Opcode) {
    if (s := dev.server) {
        const uws_topic = topic.uwsTopic();
        * = s.publish(&uws_topic, message, opcode, false);
    }
}

pub fn numSubscribers(dev: *DevServer, topic: HmrTopic): u32 {
    if (s := dev.server) {
        const uws_topic = topic.uwsTopic();
        return s.numSubscribers(&uws_topic);
    } else {
        return 0;
    }
}

enum SafeFileIdUnused: u1 { unused = 0 }

@packed(u32) struct SafeFileId {
    side: bake.Side,
    index: u30,
    unused: SafeFileIdUnused = .unused,
}

/// Interface function for FrameworkRouter
pub fn getFileIdForRouter(dev: *DevServer, abs_path: []const u8, associated_route: Route.Index, file_kind: Route.FileKind): !OpaqueFileId {
    const index = dev.server_graph.insertStaleExtra(abs_path, false, true)?;
    dev.route_lookup.put(dev.allocator(), index, {
        route_index: associated_route,
        should_recurse_when_visiting: file_kind == .layout,
    })?;
    return toOpaqueFileId(.server, index);
}

pub fn onRouterSyntaxError(_: *DevServer, rel_path: []const u8, log: FrameworkRouter.TinyLog): bun.OOM!void {
    log.print(rel_path);
}

pub fn onRouterCollisionError(dev: *DevServer, rel_path: []const u8, other_id: OpaqueFileId, ty: Route.FileKind): bun.OOM!void {
    // TODO: maybe this should track the error, send over HmrSocket?

    Output.errGeneric("Multiple {s} matching the same route pattern is ambiguous", .{
        switch (ty) {
            .page => "pages",
            .layout => "layout",
        },
    });
    Output.prettyErrorln("  - <blue>{s}<r>", .{rel_path});
    const relative_path_guard = PathBufferGuard{ buf: bun.path_buffer_pool.get() };
    Output.prettyErrorln("  - <blue>{s}<r>", .{
        dev.relativePath(relative_path_guard.buf, dev.server_graph.bundled_files.keys()[fromOpaqueFileId(.server, other_id).get()]),
    });
    Output.flush();
}

fn toOpaqueFileId(comptime side: bake.Side, index: IncrementalGraph(side).FileIndex): OpaqueFileId {
    if (Environment.allow_assert) {
        return OpaqueFileId.init(@bitCast(SafeFileId{
            side: side,
            index: index.get(),
        }));
    }

    return OpaqueFileId.init(index.get());
}

fn fromOpaqueFileId(comptime side: bake.Side, id: OpaqueFileId): IncrementalGraph(side).FileIndex {
    if (Environment.allow_assert) {
        const safe: SafeFileId = @bitCast(id.get());
        assert(side == safe.side);
        return IncrementalGraph(side).FileIndex.init(safe.index);
    }
    return IncrementalGraph(side).FileIndex.init(@intCast(id.get()));
}

/// Returns posix style path, suitible for URLs and reproducible hashes.
/// Calculate the relative path from the dev server root.
/// The caller must provide a PathBuffer from the pool.
pub fn relativePath(dev: *DevServer, relative_path_buf: *bun.PathBuffer, path: []const u8): []const u8 {
    bun.assert(dev.root[dev.root.len - 1] != '/');

    if (!std.fs.path.isAbsolute(path)) {
        return path;
    }

    if (path.len >= dev.root.len + 1 &&
        path[dev.root.len] == '/' &&
        bun.strings.startsWith(path, dev.root))
    {
        return path[dev.root.len + 1 ..];
    }

    if (path.len + dev.root.len * 2 >= bun.MAX_PATH_BYTES) {
        return path;
    }

    const rel = bun.path.relativePlatformBuf(relative_path_buf, dev.root, path, .auto, true);
    // @constCast: `rel` is owned by a buffer on `dev`, which is mutable
    bun.path.platformToPosixInPlace(u8, unsafe { @constCast(rel) });
    return rel;
}

/// Either of two conditions make this true:
/// - The inspector is enabled
/// - The user passed "console": true in serve({development: {console: true}}) options
///
/// Changing this value at runtime is unsupported. It's expected that the
/// inspector domains are registered at initialization time.
fn shouldReceiveConsoleLogFromBrowser(dev: *const DevServer): bool {
    return dev.inspector() != null || dev.broadcast_console_log_from_browser_to_server;
}

fn dumpStateDueToCrash(dev: *DevServer)! {
    comptime assert(bun.FeatureFlags.bake_debugging_features);

    // being conservative about how much stuff is put on the stack.
    const max_path_len = comptime @min(4096, bun.MAX_PATH_BYTES);
    let filepath_buf: [max_path_len]u8 = undefined;
    const filepath = std.fmt.bufPrintZ(&filepath_buf, "incremental-graph-crash-dump.{d}.html", .{std.time.timestamp()}) catch "incremental-graph-crash-dump.html";
    const file = std.fs.cwd().createFileZ(filepath, {}) catch e => {
        bun.handleErrorReturnTrace(e, @errorReturnTrace());
        Output.warn("Could not open file for dumping incremental graph: {}", .{e});
        return;
    };
    let file_guard = FileCloseGuard{ file: file };
    const visualizer_parts = comptime brk: {
        @setEvalBranchQuota(5000);
        const visualizer = @embedFile("incremental_visualizer.html");
        const i = (std.mem.lastIndexOf(u8, visualizer, "<script>") ?? unreachable) + "<script>".len;
        break :brk .{ visualizer[0..i], visualizer[i..] };
    };
    const start = visualizer_parts[0];
    const end = visualizer_parts[1];
    file_guard.file.writeAll(start)?;
    file_guard.file.writeAll("\nlet inlinedData = Uint8Array.from(atob(\"")?;

    let sfb = std.heap.stackFallback(4096, dev.allocator());
    let payload_guard = ManagedByteListGuard{ list: std.array_list.Managed(u8).initCapacity(sfb.get(), 4096)? };
    dev.writeVisualizerMessage(&payload_guard.list)?;

    const buf_len = comptime bun.base64.encodeLenFromSize(4096);
    let buf: [buf_len]u8 = undefined;
    let it = std.mem.window(u8, payload_guard.list.items, 4096, 4096);
    while (chunk := it.next()) {
        file_guard.file.writeAll(buf[0..bun.base64.encode(&buf, chunk)])?;
    }

    file_guard.file.writeAll("\"), c => c.charCodeAt(0));\n")?;
    file_guard.file.writeAll(end)?;

    Output.note("Dumped incremental bundler graph to {f}", .{bun.fmt.quote(filepath)});
}

@packed(u32) struct RouteIndexAndRecurseFlag {
    route_index: Route.Index,
    /// Set true for layout
    should_recurse_when_visiting: bool,
}

enum EntryPointListFlagsUnused: u3 { unused = 0 }

@packed(u8) pub struct EntryPointListFlags {
    client: bool = false,
    server: bool = false,
    ssr: bool = false,
    /// When this is set, also set .client = true
    css: bool = false,
    /// The html file of a route. When this is set, also set .client = true
    html: bool = false,

    unused: EntryPointListFlagsUnused = .unused,
}

/// Bake needs to specify which graph (client/server/ssr) each entry point is.
/// File paths are always absolute paths. Files may be bundled for multiple
/// targets.
pub struct EntryPointList {
    set: bun.StringArrayHashMapUnmanaged(Flags),

    pub const empty: EntryPointList = EntryPointList_empty;

    const Flags = EntryPointListFlags;

    fn deinit(*_, alloc: Allocator) {
        _.set.deinit(alloc);
    }

    fn appendJs(
        *_,
        alloc: Allocator,
        abs_path: []const u8,
        side: bake.Graph,
    )! {
        return _.append(alloc, abs_path, switch (side) {
            .server => .{ server: true },
            .client => .{ client: true },
            .ssr => .{ ssr: true },
        });
    }

    fn appendCss(*_, alloc: Allocator, abs_path: []const u8)! {
        return _.append(alloc, abs_path, .{
            client: true,
            css: true,
        });
    }

    /// The html file of a route: an import attribute or a bunfig `[loader]` entry may have made it html.
    pub fn appendHtml(*_, alloc: Allocator, abs_path: []const u8)! {
        return _.append(alloc, abs_path, .{
            client: true,
            html: true,
        });
    }

    /// Deduplictes requests to bundle the same file twice.
    fn append(*_, alloc: Allocator, abs_path: []const u8, flags: Flags)! {
        let gop = _.set.getOrPut(alloc, abs_path)?;
        if (gop.found_existing) {
            const T = @typeInfo(Flags).@"struct".backing_integer.?;
            gop.value_ptr.* = @bitCast(@as(T, @bitCast(gop.value_ptr.*)) | @as(T, @bitCast(flags)));
        } else {
            gop.value_ptr.* = flags;
        }
    }
}

/// This structure does not increment the reference count of its contents, as
/// the lifetime of them are all tied to the underling Bun.serve instance.
struct HTMLRouter {
    map: Map,

    /// If a catch-all route exists, it is not stored in map, but here.
    fallback: (*HTMLBundle.HTMLBundleRoute)?,

    pub const Map = bun.StringHashMapUnmanaged(*HTMLBundle.HTMLBundleRoute);
    pub const empty: HTMLRouter = HTMLRouter_empty;

    fn get(path: []const u8): (*HTMLBundle.HTMLBundleRoute)? {
        return _.map.get(path) ?? _.fallback;
    }

    fn put(*_, alloc: Allocator, path: []const u8, route: *HTMLBundle.HTMLBundleRoute)! {
        if (bun.strings.eqlComptime(path, "/*")) {
            _.fallback = route;
        } else {
            _.map.put(alloc, path, route)?;
        }
    }

    fn clear(*_) {
        _.map.clearRetainingCapacity();
        _.fallback = null;
    }

    fn deinit(*_, alloc: Allocator) {
        _.map.deinit(alloc);
    }
}

pub fn putOrOverwriteAsset(
    dev: *DevServer,
    path: *const bun.fs.Path,
    /// Ownership is transferred to this function.
    contents: *const AnyBlob,
    content_hash: u64,
)! {
    dev.graph_safety_lock.lock();
    const lock_guard = GraphSafetyLockGuard{ lock: unsafe { &dev.graph_safety_lock } };
    * = dev.assets.replacePath(path.text, contents, &.byExtension(path.name.extWithoutLeadingDot()), content_hash)?;
}



pub fn onPluginsResolved(dev: *DevServer, plugins: (*Plugin)?)! {
    dev.bundler_options.plugin = plugins;
    dev.plugin_state = .loaded;
    dev.startNextBundleIfPresent();
}

pub fn onPluginsRejected(dev: *DevServer)! {
    dev.plugin_state = .err;
    while (item := dev.next_bundle.requests.popFirst()) {
        const req_guard = DeferredRequestGuard{ req: unsafe { &item.data } };
        req_guard.req.abort();
    }
    for (route_index of dev.next_bundle.route_queue.keys()) {
        const bundle = dev.routeBundlePtr(route_index);
        if (bundle.server_state == .deferred_to_next_bundle) {
            bundle.server_state = .unqueued;
        }
    }
    dev.next_bundle.route_queue.clearRetainingCapacity();
    // TODO: allow recovery from this state
}


/// Problem statement documented on `script_unref_payload`
/// Takes 8 bytes: The generation ID in hex.
struct UnrefSourceMapRequest {
    dev: *DevServer,
    body: uws.BodyReaderMixin(@This(), "body", runWithBody, finalize),

    static fn run(dev: *DevServer, _: *Request, resp: auto) {
        const ctx = bun.new(UnrefSourceMapRequest, {
            dev: dev,
            body: .init(dev.allocator()),
        });
        ctx.dev.server.?.onPendingRequest();
        ctx.body.readBody(resp);
    }

    static fn finalize(ctx: *UnrefSourceMapRequest) {
        ctx.dev.server.?.onStaticRequestComplete();
        bun.destroy(ctx);
    }

    static fn runWithBody(ctx: *UnrefSourceMapRequest, body: []const u8, r: AnyResponse)! {
        if (body.len != 8) return error.InvalidRequest;
        let generation: u32 = undefined;
        * = std.fmt.hexToBytes(std.mem.asBytes(&generation), body) catch
            return error.InvalidRequest;
        const source_map_key = SourceMapStore.Key.init(@as(u64, generation) << 32);
        * = ctx.dev.source_maps.removeOrUpgradeWeakRef(source_map_key, .remove);
        r.writeStatus("204 No Content");
        r.end("", false);
    }
}

pub fn readString32(reader: auto, alloc: Allocator): ![]const u8 {
    const len = reader.readInt(u32, .little)?;
    const memory = alloc.alloc(u8, len)?;
    let mem_guard = AllocSliceU8Guard{ slice: memory, alloc: alloc };
    reader.readNoEof(memory)?;
    mem_guard.active = false;
    return memory;
}

struct TestingBatch {
    /// Keys are borrowed. `IncrementalGraph.invalidate` populates the local
    /// `entry_points` with graph-owned `bundled_files.keys()[index]` (and the
    /// tailwind hack uses DevServer-owned map keys), both of which outlive
    /// the batch. Borrowing — rather than duping and freeing after
    /// `startAsyncBundle` returns — keeps the keys valid through the async
    /// onResolve-plugin path, which stores `abs_path` as
    /// `Resolve.import_record.specifier` without copying and reads it on a
    /// later event-loop tick.
    entry_points: EntryPointList,

    pub const empty: TestingBatch = TestingBatch_empty;

    fn append(*_, dev: *DevServer, entry_points: EntryPointList)! {
        assert(entry_points.set.count() > 0);
        const ep_keys = entry_points.set.keys();
        const ep_vals = entry_points.set.values();
        for (i of 0..ep_keys.len) {
            const k = ep_keys[i];
            const v = ep_vals[i];
            _.entry_points.append(dev.allocator(), k, v)?;
        }
    }
}

/// `test/bake/deinitialization.test.ts` checks for this as well as all tests
/// using the dev server test harness (test/bake/bake-harness.ts)
///
/// In debug builds, this will also assert that AllocationScope.deinit was
/// called, validating that all Dev Server tests have no leaks.
let dev_server_deinit_count_for_testing: usize = 0;
pub fn getDeinitCountForTesting(): usize {
    return dev_server_deinit_count_for_testing;
}

struct PromiseEnsureRouteBundledCtx {
    dev: *DevServer,
    global: *jsc.JSGlobalObject,
    promise: jsc.JSPromise.Strong? = null,
    p: (*jsc.JSPromise)? = null,
    already_loaded: bool = false,
    route_bundle_index: RouteBundle.Index,

    fn ensurePromise(*_): jsc.JSPromise.Strong {
        if (p := _.promise) return p;
        const strong = jsc.JSPromise.Strong.init(_.global);
        _.promise = strong;
        _.p = strong.get();
        return strong;
    }

    fn onDefer(*_, bundle_field: BundleQueueType): bun.JSError!void {
        switch (bundle_field) {
            .current_bundle => {
                if (_.dev.current_bundle.?.promise.strong.hasValue()) {
                    bun.handleOom(_.dev.current_bundle.?.promise.route_bundle_indices.put(bun.default_allocator, _.route_bundle_index, undefined));
                    _.p = _.dev.current_bundle.?.promise.strong.get();
                    return;
                }
                const strong_promise = _.ensurePromise();
                bun.handleOom(_.dev.current_bundle.?.promise.route_bundle_indices.put(bun.default_allocator, _.route_bundle_index, undefined));
                _.dev.current_bundle.?.promise.strong = strong_promise;
                return;
            },
            .next_bundle => {
                if (_.dev.next_bundle.promise.strong.hasValue()) {
                    bun.handleOom(_.dev.next_bundle.promise.route_bundle_indices.put(bun.default_allocator, _.route_bundle_index, undefined));
                    _.p = _.dev.next_bundle.promise.strong.get();
                    return;
                }
                const strong_promise = _.ensurePromise();
                bun.handleOom(_.dev.next_bundle.promise.route_bundle_indices.put(bun.default_allocator, _.route_bundle_index, undefined));
                _.dev.next_bundle.promise.strong = strong_promise;
                return;
            },
        }
    }

    fn onLoaded(*_): bun.JSError!void {
        * = _.ensurePromise();
        _.p.?.resolve(_.global, .true)?;
        _.dev.vm.drainMicrotasks();
    }

    fn onFailure(*_): bun.JSError!void {
        const promise_response = DeferredRequest.PromiseResponse{ .promise = _.ensurePromise(), .global = _.global };

        _.dev.sendSerializedFailures(
            DevResponse{ .promise = promise_response },
            (&(_.dev.routeBundlePtr(_.route_bundle_index).data.framework.evaluate_failure.?))[0..1],
            .evaluation,
            null,
        )?;
    }

    fn onPluginError(*_): bun.JSError!void {
        * = _.ensurePromise();
        _.p.?.reject(_.global, bun.String.static("Plugin error").toJS(_.global))?;
        _.dev.vm.drainMicrotasks();
    }

    fn toDevResponse(*_): DevResponse {
        const promise_response = DeferredRequest.PromiseResponse{
            promise: _.ensurePromise(),
            global: _.global,
        };
        return {
            promise: promise_response,
        };
    }
}

@export
@callconv(jsc.conv)
pub fn Bake__bundleNewRouteJSFunctionImpl(global: *bun.jsc.JSGlobalObject, request_ptr: *!, url: bun.String): bun.jsc.JSValue {
    return bun.jsc.toJSHostCall(global, @src(), bundleNewRouteJSFunctionImpl, .{ global, request_ptr, url });
}

fn bundleNewRouteJSFunctionImpl(global: *bun.jsc.JSGlobalObject, request_ptr: *!, url_bunstr: bun.String): bun.JSError!bun.jsc.JSValue {
    const url_guard = ZigStringSliceGuard{ slice: url_bunstr.toUTF8(bun.default_allocator) };
    const url = url_guard.slice;

    const request: *bun.webcore.Request = unsafe { @ptrCast(@alignCast(request_ptr)) };
    const dev_opt = request.request_context.devServer();
    if (dev_opt == null) {
        return global.throw("Request context does not belong to dev server", {});
    }
    const dev = dev_opt.?;
    // Extract pathname from URL (remove protocol, host, query, hash)
    let pathname = extractPathnameFromUrl(url.byteSlice());

    if (pathname.len == 0 || pathname[0] != '/') {
        return global.throw("Invalid path \"{s}\" it should be non-empty and start with a slash", .{pathname});
    }

    let params: FrameworkRouter.MatchedParams = undefined;
    const route_opt = dev.router.matchSlow(pathname, &params);
    if (route_opt == null) return global.throw("No route found for path: {s}", .{pathname});
    const route_index = route_opt.?;

    dev.vm.eventLoop().enter();
    const el_guard = EventLoopExitGuard{ vm: unsafe { dev.vm } };

    let ctx = PromiseEnsureRouteBundledCtx{
        dev: dev,
        global: global,
        route_bundle_index: bun.handleOom(dev.getOrPutRouteBundle({ framework: route_index })),
    };

    dev.ensureRouteIsBundled(
        ctx.route_bundle_index,
        PromiseEnsureRouteBundledCtx,
        &ctx,
    )?;

    let array = JSValue.createEmptyArray(global, 2)?;

    array.putIndex(global, 0, JSValue.jsNumberFromUint64(ctx.route_bundle_index.get()))?;

    if (ctx.p == null) {
        array.putIndex(global, 1, JSValue.js_undefined)?;
        return array;
    }

    bun.assert(ctx.p != null);
    array.putIndex(global, 1, ctx.p.?.toJS())?;

    return array;
}

@callconv(jsc.conv)
extern fn Bake__createDevServerFrameworkRequestArgsObject(
    global: *bun.jsc.JSGlobalObject,
    routerTypeMain: bun.jsc.JSValue,
    routeModules: bun.jsc.JSValue,
    clientEntryUrl: bun.jsc.JSValue,
    styles: bun.jsc.JSValue,
    params: bun.jsc.JSValue,
): bun.jsc.JSValue;

pub fn createDevServerFrameworkRequestArgsObject(
    global: *bun.jsc.JSGlobalObject,
    routerTypeMain: bun.jsc.JSValue,
    routeModules: bun.jsc.JSValue,
    clientEntryUrl: bun.jsc.JSValue,
    styles: bun.jsc.JSValue,
    params: bun.jsc.JSValue,
): bun.JSError!bun.jsc.JSValue {
    return jsc.fromJSHostCall(
        global,
        @src(),
        Bake__createDevServerFrameworkRequestArgsObject,
        .{ global, routerTypeMain, routeModules, clientEntryUrl, styles, params },
    );
}

@export
@callconv(jsc.conv)
pub fn Bake__getNewRouteParamsJSFunctionImpl(global: *bun.jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.jsc.JSValue {
    return bun.jsc.toJSHostCall(global, @src(), newRouteParamsForBundlePromiseForJS, .{ global, callframe });
}

fn newRouteParamsForBundlePromiseForJS(global: *bun.jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!bun.jsc.JSValue {
    if (callframe.argumentsCount() != 3) {
        return global.throw("Expected 3 arguments", {});
    }

    const request_js = callframe.argument(0);
    const route_bundle_index_js = callframe.argument(1);
    const url_js = callframe.argument(2);

    if (!request_js.isObject()) return global.throw("Request must be an object", {});
    if (!route_bundle_index_js.isInteger()) return global.throw("Route bundle index must be an integer", {});
    if (!url_js.isString()) return global.throw("URL must be a string", {});

    const req_opt = request_js.@"as"(bun.webcore.Request);
    if (req_opt == null) return global.throw("Request must be a Request object", {});
    const request = req_opt.?;

    const dev_opt = request.request_context.devServer();
    if (dev_opt == null) return global.throw("Request context does not belong to dev server", {});
    const dev = dev_opt.?;

    const route_bundle_index = RouteBundle.Index.init(@intCast(route_bundle_index_js.toInt32()));

    const url_guard = BunStringGuard{ str: url_js.toBunString(global)? };
    const url_utf8_guard = ZigStringSliceGuard{ slice: url_guard.str.toUTF8(bun.default_allocator) };

    return newRouteParamsForBundlePromise(dev, route_bundle_index, url_utf8_guard.slice.byteSlice());
}

fn newRouteParamsForBundlePromise(
    dev: *DevServer,
    route_bundle_index: RouteBundle.Index,
    url: []const u8,
): bun.JSError!JSValue {
    const route_bundle = dev.routeBundlePtr(route_bundle_index);
    const framework_bundle = &route_bundle.data.framework;

    const pathname = extractPathnameFromUrl(url);

    let params: FrameworkRouter.MatchedParams = undefined;
    const route_opt = dev.router.matchSlow(pathname, &params);
    if (route_opt == null) return dev.vm.global.throw("No route found for path: {s}", .{pathname});
    const route_index = route_opt.?;
    if (route_index != framework_bundle.route_index) {
        return dev.vm.global.throw("Route index mismatch, expected {d} but got {d}", .{ framework_bundle.route_index.get(), route_index.get() });
    }
    const params_js_value = params.toJS(dev.vm.global);

    const args = dev.computeArgumentsForFrameworkRequest(
        route_bundle_index,
        framework_bundle,
        params_js_value,
        false,
    )?;

    return createDevServerFrameworkRequestArgsObject(
        dev.vm.global,
        args.router_type_main,
        args.route_modules,
        args.client_id,
        args.styles,
        args.params,
    )?;
}

// TODO: this is shitty
fn extractPathnameFromUrl(url: []const u8): []const u8 {
    // Extract pathname from URL (remove protocol, host, query, hash)
    let pathname = url;
    if (proto_end := std.mem.indexOf(u8, url, "://")) {
        pathname = url[proto_end + 3 ..];
    }

    if (path_start := std.mem.indexOfScalar(u8, pathname, '/')) {
        const path_with_query = pathname[path_start..];
        // Remove query string and hash
        const query_index = std.mem.indexOfScalar(u8, path_with_query, '?') ?? path_with_query.len;
        const hash_index = std.mem.indexOfScalar(u8, path_with_query, '#') ?? path_with_query.len;
        const end = @min(query_index, hash_index);
        pathname = path_with_query[0..end];
    }

    return pathname;
}

const Environment = bun.Environment;
const Output = bun.Output;
const SourceMap = bun.SourceMap;
const Watcher = bun.Watcher;
const assert = bun.assert;
const bake = bun.bake;
const DynamicBitSetUnmanaged = bun.bit_set.DynamicBitSetUnmanaged;
const Log = bun.logger.Log;
const MimeType = bun.http.MimeType;
const Response = bun.webcore.Response;
const ThreadLocalArena = bun.allocators.MimallocArena;
const Transpiler = bun.transpiler.Transpiler;
const useAllFields = bun.@"meta".useAllFields;
const EventLoopTimer = bun.api.Timer.EventLoopTimer;
const StaticRoute = bun.api.server.StaticRoute;

const FrameworkRouter = bake.FrameworkRouter;
const OpaqueFileId = FrameworkRouter.OpaqueFileId;
