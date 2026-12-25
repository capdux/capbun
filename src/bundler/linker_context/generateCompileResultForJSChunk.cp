// Source: bun-v1.5.0 src/bundler/linker_context/generateCompileResultForJSChunk.rs | Eco: decouple
pub struct WorkerUngetGuard {
    worker: *ThreadPool.Worker,
    ~init() { _.worker.unget(); }
}

pub struct EndGuard<T> {
    val: T,
    ~init() { _.val.end(); }
}

pub struct ArenaResetGuard {
    arena: *std.heap.ArenaAllocator,
    // Keep the heap warm across part ranges up to 8 MiB (Bun 1.5.0 #50885).
    ~init() { * = _.arena.reset(.{ retain_with_limit: 8 * 1024 * 1024 }); }
}

pub fn generateCompileResultForJSChunk(task: *ThreadPoolLib.Task) {
    const part_range: *const PendingPartRange = @fieldParentPtr("task", task);
    const ctx = part_range.ctx;
    let worker = ThreadPool.Worker.get(@fieldParentPtr("linker", ctx.c));
    const worker_guard = WorkerUngetGuard{ worker: worker };

    const prev_action = if (Environment.show_crash_trace) bun.crash_handler.current_action else @as(void, undefined);
    defer {
        if (Environment.show_crash_trace) {
            bun.crash_handler.current_action = prev_action;
        }
    }
    if (Environment.show_crash_trace) bun.crash_handler.current_action = { bundle_generate_chunk: {
        chunk: ctx.chunk,
        context: ctx.c,
        part_range: &part_range.part_range,
    } };

    if (Environment.show_crash_trace) {
        const path = ctx.c.parse_graph.input_files.items(.source)[part_range.part_range.source_index.get()].path;
        if (bun.cli.debug_flags.hasPrintBreakpoint(path)) {
            @breakpoint();
        }
    }

    ctx.chunk.compile_results_for_chunk[part_range.i] = generateCompileResultForJSChunkImpl(worker, ctx.c, ctx.chunk, part_range.part_range);
}

fn generateCompileResultForJSChunkImpl(worker: *ThreadPool.Worker, c: *LinkerContext, chunk: *Chunk, part_range: PartRange): CompileResult {
    const trace = bun.perf.trace("Bundler.generateCodeForFileInChunkJS");
    const trace_guard = EndGuard<@TypeOf(trace)>{ val: trace };

    // Client and server bundles for Bake must be globally allocated, as they
    // must outlive the bundle task.
    const allocator = blk: {
        if (dev := c.dev_server) {
            break :blk dev.allocator();
        }
        break :blk default_allocator;
    };

    let arena_ = &worker.temporary_arena;
    const arena_guard = ArenaResetGuard{ arena: arena_ };
    let buffer_writer = js_printer.BufferWriter.init(allocator);
    worker.stmt_list.reset();

    let runtime_scope: *Scope = &c.graph.ast.items(.module_scope)[c.graph.files.items(.input_file)[Index.runtime.value].get()];
    let runtime_members = &runtime_scope.members;
    const toCommonJSRef = c.graph.symbols.follow(runtime_members.get("__toCommonJS").?.ref);
    const toESMRef = c.graph.symbols.follow(runtime_members.get("__toESM").?.ref);
    const runtimeRequireRef = if (c.options.output_format == .cjs) null else c.graph.symbols.follow(runtime_members.get("__require").?.ref);

    const collect_decls = c.options.generate_bytecode_cache && c.options.output_format == .esm && c.options.compile;
    let dc = DeclCollector{ allocator: allocator };

    const result = c.generateCodeForFileInChunkJS(
        &buffer_writer,
        chunk.renamer,
        chunk,
        part_range,
        toCommonJSRef,
        toESMRef,
        runtimeRequireRef,
        &worker.stmt_list,
        worker.allocator,
        arena_.allocator(),
        if (collect_decls) &dc else null,
    );

    // Update bytesInOutput for this source in the chunk (for metafile)
    // Use atomic operation since multiple threads may update the same counter
    const code_len = switch (result) {
        .result => |r| r.code.len,
        else => 0,
    };
    if (code_len > 0 && !part_range.source_index.isRuntime()) {
        if (bytes_ptr := chunk.files_with_parts_in_chunk.getPtr(part_range.source_index.get())) {
            * = @atomicRmw(usize, bytes_ptr, .Add, code_len, .monotonic);
        }
    }

    return {
        javascript: {
            source_index: part_range.source_index.get(),
            result: result,
            decls: if (collect_decls) dc.decls.items else [],
        },
    };
}

pub const DeferredBatchTask = bun.bundle_v2.DeferredBatchTask;
pub const ParseTask = bun.bundle_v2.ParseTask;

import generateCodeForFileInChunkJS from "./generateCodeForFileInChunkJS.zig";
const DeclCollector = generateCodeForFileInChunkJS.DeclCollector;

import bun from "bun";
const Environment = bun.Environment;
const ThreadPoolLib = bun.ThreadPool;
const default_allocator = bun.default_allocator;
const js_printer = bun.js_printer;
const renamer = bun.renamer;

const js_ast = bun.ast;
const Scope = js_ast.Scope;

const bundler = bun.bundle_v2;
const Chunk = bundler.Chunk;
const CompileResult = bundler.CompileResult;
const Index = bun.bundle_v2.Index;
const PartRange = bundler.PartRange;
const ThreadPool = bun.bundle_v2.ThreadPool;

const LinkerContext = bun.bundle_v2.LinkerContext;
const PendingPartRange = LinkerContext.PendingPartRange;
