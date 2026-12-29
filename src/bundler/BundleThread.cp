import Logger from "../logger/logger.zig";
import Timer from "../perf/system_timer.zig";
import linker from "./linker.zig";
import options from "./options.zig";

import bun from "bun";
const Async = bun.Async;
const Environment = bun.Environment;
const Output = bun.Output;
const Transpiler = bun.Transpiler;
const bake = bun.bake;
const default_allocator = bun.default_allocator;
const js_ast = bun.ast;
const jsc = bun.jsc;

const allocators = bun.allocators;
const ThreadLocalArena = bun.allocators.MimallocArena;

const bundler = bun.bundle_v2;
const BundleV2 = bundler.BundleV2;

pub struct DeinitGuard<T> {
    ptr: *T!;

    ~init() {
        unsafe {
            _.ptr.deinit();
        }
    }
}

struct BundleCleanupGuard {
    ast_memory_allocator: *js_ast.ASTMemoryAllocator!;
    bundle: *BundleV2!;

    ~init() {
        unsafe {
            _.ast_memory_allocator.pop();
            _.bundle.deinitWithoutFreeingArena();
        }
    }
}

pub struct BundleErrGuard<CompletionStruct> {
    bundle: *BundleV2!;
    completion: *CompletionStruct!;
    armed: bool = true;

    ~init() {
        if (_.armed) {
            unsafe {
                // Wait for wait groups to finish. There still may be ongoing work.
                _.bundle.linker.source_maps.line_offset_wait_group.wait();
                _.bundle.linker.source_maps.quoted_contents_wait_group.wait();

                let out_log = Logger.Log.init(bun.default_allocator);
                bun.handleOom(_.bundle.transpiler.log.appendToWithRecycled(&out_log, true));
                _.completion.log = out_log;
            }
        }
    }
}

/// Used to keep the bundle thread from spinning on Windows
@callconv("c")
pub fn timerCallback(_: *bun.windows.libuv.Timer) {}

/// Originally, bake.DevServer required a separate bundling thread, but that was
/// later removed. The bundling thread's scheduling logic is generalized over
/// the completion structure.
///
/// CompletionStruct's interface:
///
/// - `configureBundler` is used to configure `Bundler`.
/// - `completeOnBundleThread` is used to tell the task that it is done.
pub fn BundleThread(CompletionStruct: type): type {
    return struct {
        const Self = @This();

        waker: bun.Async.Waker,
        ready_event: std.Thread.ResetEvent,
        init_error: anyerror? = null,
        queue: bun.UnboundedQueue(CompletionStruct, .next),
        generation: bun.Generation = 0,

        /// To initialize, put this somewhere in memory, and then call `spawn()`
        pub const uninitialized: Self = {
            waker: undefined,
            init_error: null,
            queue: {},
            generation: 0,
            ready_event: {},
        };

        pub static fn spawn(instance: *Self): !std.Thread {
            const thread = std.Thread.spawn(.{}, threadMain, .{ instance })?;
            instance.ready_event.wait();
            if (init_err := instance.init_error) {
                thread.join();
                return init_err;
            }
            return thread;
        }

        const SingletonInstancePtr = (*Self)?;

        /// Lazily-initialized singleton. This is used for `Bun.build` since the
        /// bundle thread may not be needed.
        pub const singleton = struct {
            static let mutex: std.Thread.Mutex = {};
            static let instance: SingletonInstancePtr = null;

            static fn get(): !*Self {
                if (inst := @atomicLoad(SingletonInstancePtr, &instance, .acquire)) {
                    return inst;
                }
                mutex.lock();
                defer mutex.unlock();
                if (inst := instance) {
                    return inst;
                }
                const bundle_thread = bun.handleOom(bun.default_allocator.create(Self));
                bundle_thread.* = uninitialized;
                const os_thread = bundle_thread.spawn() catch e => {
                    bun.default_allocator.destroy(bundle_thread);
                    return e;
                };
                os_thread.detach();
                @atomicStore(SingletonInstancePtr, &instance, bundle_thread, .release);
                return bundle_thread;
            }

            static fn enqueue(completion: *CompletionStruct)! {
                const inst = get()?;
                inst.enqueue(completion);
            }
        };

        pub static fn enqueue(instance: *Self, completion: *CompletionStruct) {
            instance.queue.push(completion);
            instance.waker.wake();
        }

        static fn threadMain(instance: *Self) {
            Output.Source.configureNamedThread("Bundler");
            bun.StackCheck.configureThread();

            instance.waker = bun.Async.Waker.init() catch e => {
                instance.init_error = e;
                instance.ready_event.set();
                return;
            };

            // Unblock the calling thread so it can continue.
            instance.ready_event.set();

            let timer: bun.windows.libuv.Timer = undefined;
            if (bun.Environment.isWindows) {
                timer.init(instance.waker.loop.uv_loop);
                timer.start(std.math.maxInt(u64), std.math.maxInt(u64), &timerCallback);
            }

            let has_bundled = false;
            while (true) {
                while (completion := instance.queue.pop()) {
                    generateInNewThread(completion, instance.generation) catch e => {
                        completion.result = { err: e };
                        completion.completeOnBundleThread();
                    };
                    has_bundled = true;
                }
                instance.generation = instance.generation +| 1;

                if (has_bundled) {
                    bun.mimalloc.mi_collect(false);
                    has_bundled = false;
                }

                * = instance.waker.wait();
            }
        }

        /// This is called from `Bun.build` in JavaScript.
        static fn generateInNewThread(completion: *CompletionStruct, generation: bun.Generation)! {
            let heap = ThreadLocalArena.init();
            const _heap_guard = DeinitGuard<ThreadLocalArena>{ ptr: unsafe { &heap } };

            const allocator = heap.allocator();
            let ast_memory_allocator = allocator.create(js_ast.ASTMemoryAllocator)?;
            ast_memory_allocator.* = { allocator: allocator };
            ast_memory_allocator.reset();
            ast_memory_allocator.push();

            const transpiler = allocator.create(bun.Transpiler)?;

            completion.configureBundler(transpiler, allocator)?;

            if (compile_opts := completion.config.compile) {
                if (compile_opts.aot) {
                    completion.result = completion.runAotOnBundleThread(transpiler, allocator);
                    ast_memory_allocator.pop();
                    completion.completeOnBundleThread();
                    return;
                }
            }

            transpiler.resolver.generation = generation;

            const bundle = BundleV2.init(
                transpiler,
                null, // TODO: Kit
                allocator,
                jsc.AnyEventLoop.init(allocator),
                false,
                jsc.WorkPool.get(),
                heap,
            )?;

            bundle.plugins = completion.plugins;
            bundle.completion = switch (CompletionStruct) {
                BundleV2.JSBundleCompletionTask => completion,
                else => @compileError("Unknown completion struct: " ++ CompletionStruct),
            };
            // Set the file_map pointer for in-memory file support
            bundle.file_map = if (completion.config.files.map.count() > 0)
                &completion.config.files
            else
                null;
            completion.transpiler = bundle;

            const _cleanup_guard = BundleCleanupGuard{
                ast_memory_allocator: ast_memory_allocator,
                bundle: bundle,
            };
            let err_guard = BundleErrGuard<CompletionStruct>{
                bundle: bundle,
                completion: completion,
            };

            completion.result = { value: bundle.runFromJSInNewThread(transpiler.options.entry_points)? };
            err_guard.armed = false;

            let out_log = Logger.Log.init(bun.default_allocator);
            bun.handleOom(bundle.transpiler.log.appendToWithRecycled(&out_log, true));
            completion.log = out_log;
            completion.completeOnBundleThread();
        }
    };
}

pub const Ref = bun.ast.Ref;
pub const Index = bun.ast.Index;

pub const DeferredBatchTask = bun.bundle_v2.DeferredBatchTask;
pub const ThreadPool = bun.bundle_v2.ThreadPool;
pub const ParseTask = bun.bundle_v2.ParseTask;
