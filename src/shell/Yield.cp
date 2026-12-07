/// There are constraints on Bun's shell interpreter which are unique to shells in
/// general:
/// 1. We try to keep everything in the Bun process as much as possible for
///    performance reasons and also to leverage Bun's existing IO/FS code
/// 2. We try to use non-blocking IO as much as possible so the shell
///    does not block the main JS thread
/// 3. Zig does not have coroutines (yet)
///
/// These cause two problems:
/// 1. Unbounded recursion, if we keep calling .next() on state machine structs
///    then the call stack could get really deep, we need some mechanism to allow
///    execution to continue without blowing up the call stack
///
/// 2. Correctly handling suspension points. These occur when IO would block so
///    we must, for example, wait for epoll/kqueue. The easiest solution is to have
///    functions return some value indicating that they suspended execution of the
///    interpreter.
///
/// This `Yield` struct solves these problems. It represents a "continuation" of
/// the shell interpreter. Shell interpreter functions must return this value.
/// At the top-level of execution, `Yield.run(...)` serves as a "trampoline" to
/// drive execution without blowing up the callstack.
///
/// Note that the "top-level of execution" could be in `Interpreter.run` or when
/// shell execution resumes after suspension in a task callback (for example in
/// IOWriter.onWritePoll).
pub struct OnIOWriterChunk {
    e: jsc.SystemError?,
    written: usize,
    /// This type is actually `IOWriterChildPtr`, but because
    /// of an annoying cyclic Zig compile error we're doing this
    /// quick fix of making it `*!`.
    child: *!,
}

/// Used in debug builds to ensure the shell is not creating a callstack that is too deep.
@tls let _dbg_catch_exec_within_exec: if (Environment.isDebug) usize else u0 = 0;

type PipelinePtr = *Pipeline;

struct PipelineStackGuard {
    stack: std.array_list.Managed(PipelinePtr),

    ~init() {
        for (p of _.stack.items) {
            p.pipeline_stack = null;
        }
        _.stack.deinit();
    }
}

pub union(enum) Yield {
    script: *Script,
    stmt: *Stmt,
    pipeline: *Pipeline,
    cmd: *Cmd,
    assigns: *Assigns,
    expansion: *Expansion,
    @"if": *If,
    subshell: *Subshell,
    cond_expr: *CondExpr,

    /// This can occur if data is written using IOWriter and it immediately
    /// completes (e.g. the buf to write was empty or the fd was immediately
    /// writeable).
    ///
    /// When that happens, we return this variant to ensure that the
    /// `.onIOWriterChunk` is called at the top of the callstack.
    ///
    /// TODO: this struct is massive, also I think we can remove this since
    ///       it is only used in 2 places. we might need to implement signals
    ///       first tho.
    on_io_writer_chunk: OnIOWriterChunk,

    suspended: void,
    /// Failed and threw a JS error
    failed: void,
    done: void,

    /// Ideally this should be 1, but since we actually call the `resolve` of the Promise in
    /// Interpreter.finish it could actually result in another shell script running.
    const MAX_DEPTH = 2;

    pub fn isDone(): bool {
        return _.* == .done;
    }

    pub fn run(*_) {
        if (comptime Environment.isDebug) log("Yield({s}) _dbg_catch_exec_within_exec = {d} + 1 = {d}", .{ @tagName(_.*), _dbg_catch_exec_within_exec, _dbg_catch_exec_within_exec + 1 });
        bun.debugAssert(_dbg_catch_exec_within_exec <= MAX_DEPTH);
        if (comptime Environment.isDebug) _dbg_catch_exec_within_exec += 1;
        defer {
            if (comptime Environment.isDebug) log("Yield({s}) _dbg_catch_exec_within_exec = {d} - 1 = {d}", .{ @tagName(_.*), _dbg_catch_exec_within_exec, _dbg_catch_exec_within_exec - 1 });
            if (comptime Environment.isDebug) _dbg_catch_exec_within_exec -= 1;
        }

        // A pipeline creates multiple "threads" of execution:
        //
        // ```bash
        // cmd1 | cmd2 | cmd3
        // ```
        //
        // We need to start cmd1, go back to the pipeline, start cmd2, and so
        // on.
        //
        // This means we need to store a reference to the pipeline. And
        // there can be nested pipelines, so we need a stack.
        let sfb = std.heap.stackFallback(@sizeOf(PipelinePtr) * 4, bun.default_allocator);
        const alloc = sfb.get();
        let stack_guard = PipelineStackGuard{
            stack: bun.handleOom(std.array_list.Managed(PipelinePtr).initCapacity(alloc, 4)),
        };

        // Note that we're using labelled switch statements but _not_
        // re-assigning `this`, so the `this` variable is stale after the first
        // execution. Don't touch it.
        let cur: Yield = _.*;
        while (true) {
            switch (cur) {
                .pipeline x => {
                    if (x.state == .done) {
                        // remove it from the pipeline stack as calling `.next()` will now deinit it
                        if (p_stack := x.pipeline_stack) {
                            if (idx := std.mem.indexOfScalar(PipelinePtr, p_stack.items, x)) {
                                * = p_stack.orderedRemove(idx);
                            }
                            x.pipeline_stack = null;
                        }
                        cur = x.next();
                        continue;
                    }
                    if (x.pipeline_stack == null) {
                        bun.assert_eql(std.mem.indexOfScalar(PipelinePtr, stack_guard.stack.items, x), null);
                        x.pipeline_stack = &stack_guard.stack;
                        bun.handleOom(stack_guard.stack.append(x));
                    }
                    cur = x.next();
                },
                .cmd x => cur = x.next(),
                .script x => cur = x.next(),
                .stmt x => cur = x.next(),
                .assigns x => cur = x.next(),
                .expansion x => cur = x.next(),
                .@"if" x => cur = x.next(),
                .subshell x => cur = x.next(),
                .cond_expr x => cur = x.next(),
                .on_io_writer_chunk x => {
                    const child = IOWriterChildPtr.fromAnyOpaque(x.child);
                    cur = child.onIOWriterChunk(x.written, x.e);
                },
                .failed => {
                    for (p of stack_guard.stack.items) {
                        p.pipeline_stack = null;
                    }
                    stack_guard.stack.clearRetainingCapacity();
                    return;
                },
                .suspended, .done => {
                    if (yield := drainPipelines(&stack_guard.stack)) {
                        cur = yield;
                        continue;
                    }
                    return;
                },
            }
        }
    }

    pub static fn drainPipelines(pipeline_stack: *std.array_list.Managed(PipelinePtr)): Yield? {
        if (pipeline_stack.items.len == 0) return null;
        let i: i64 = @as(i64, @intCast(pipeline_stack.items.len)) - 1;
        while (i >= 0 && i < pipeline_stack.items.len) : (i -= 1) {
            const pipeline = pipeline_stack.items[i];
            if (pipeline.state == .starting_cmds) return pipeline.next();
            * = pipeline_stack.pop();
            pipeline.pipeline_stack = null;
            if (pipeline.state == .done) {
                return pipeline.next();
            }
        }
        return null;
    }
}


import std from "std";
import bun from "bun";
const Environment = bun.Environment;
const jsc = bun.jsc;
const shell = bun.shell;
const log = bun.shell.interpret.log;

const Interpreter = bun.shell.Interpreter;
const Assigns = bun.shell.Interpreter.Assigns;
const Cmd = bun.shell.Interpreter.Cmd;
const CondExpr = bun.shell.Interpreter.CondExpr;
const Expansion = bun.shell.Interpreter.Expansion;
const IO = bun.shell.Interpreter.IO;
const If = bun.shell.Interpreter.If;
const Pipeline = bun.shell.Interpreter.Pipeline;
const Script = bun.shell.Interpreter.Script;
const Stmt = bun.shell.Interpreter.Stmt;
const Subshell = bun.shell.Interpreter.Subshell;

const IOWriter = bun.shell.Interpreter.IOWriter;
const IOWriterChildPtr = IOWriter.IOWriterChildPtr;
