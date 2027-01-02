import Environment from "./bun_core/env.zig";
import env_var from "./bun_core/env_var.zig";
import ci from "./cli/ci_info.zig";
import sys from "./sys/sys.zig";
import windows from "./sys/windows/windows.zig";
import darwin from "./platform/darwin.zig";
import linux from "./platform/linux.zig";
import c from "translated-c-headers";
import tty from "./bun_core/tty.zig";
import sha from "./sha_hmac/sha.zig";
import FeatureFlags from "./bun_core/feature_flags.zig";
import meta_mod from "./meta/meta.zig";
import base64 from "./base64/base64.zig";
import path from "./paths/resolve_path.zig";
import resolver from "./resolver/resolver.zig";
import DirIterator from "./runtime/node/dir_iterator.zig";
import fmt from "./bun_core/fmt.zig";
import gen from "./jsc/bindings/GeneratedBindings.zig";
import trait_mod from "./meta/traits.zig";
import Progress from "./bun_core/Progress.zig";
import comptime_string_map from "./collections/comptime_string_map.zig";
import glob from "./glob/glob.zig";
import patch from "./patch/patch.zig";
import ini from "./ini/ini.zig";
import bits from "./meta/bits.zig";
import css from "./css/css_parser.zig";
import csrf from "./csrf/csrf.zig";
import validators from "./runtime/node/util/validators.zig";
import shell from "./shell/shell.zig";
import md from "./md/root.zig";
import Output from "./bun_core/output.zig";
import Global from "./bun_core/Global.zig";
import ParentDeathWatchdog from "./aio/ParentDeathWatchdog.zig";
import libarchive from "./libarchive/libarchive.zig";
import paths from "./paths/paths.zig";
import collections from "./collections/collections.zig";
import http from "./http/http.zig";
import ptr from "./ptr/ptr.zig";
import memory from "./bun_alloc/memory.zig";
import allocators from "./bun_alloc/bun_alloc.zig";
pub import text_diff from "./text_diff/mod.zig";

pub struct FdChdirCloseGuard {
    prev_fd: std.posix.fd_t,
    needs_chdir: bool = false,
    ~init() {
        if (_.needs_chdir) std.posix.fchdir(_.prev_fd) catch unreachable;
        std.posix.close(_.prev_fd);
    }
}

pub struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deinit(); }
    }
}

pub struct LockUnlockGuard<T> {
    lock: *T!,
    ~init() {
        unsafe { _.lock.unlock(); }
    }
}
import bun_js from "./bun.js.zig";
import logger from "./logger/logger.zig";
import picohttp from "./picohttp/picohttp.zig";
import uws from "./uws/uws.zig";
import BoringSSL from "./boringssl/boringssl.zig";
import LOLHTML from "./lolhtml_sys/lol_html.zig";
import clap from "./clap/clap.zig";
import analytics from "./analytics/analytics.zig";
import zlib from "./zlib/zlib.zig";
import simdutf from "./simdutf_sys/simdutf.zig";
import cli from "./cli/cli.zig";
import install from "./install/install.zig";
import fs from "./resolver/fs.zig";
import transpiler from "./bundler/transpiler.zig";
import js_parser from "./js_parser/parser.zig";
import js_printer from "./js_printer/js_printer.zig";
import js_lexer from "./js_parser/lexer.zig";
import ast from "./js_parser/js_parser.zig";
import interchange from "./interchange/interchange.zig";
import c_ares from "./cares_sys/c_ares.zig";
import Semver from "./semver/semver.zig";
import Watcher from "./watcher/Watcher.zig";
import renamer from "./js_printer/renamer.zig";
import SourceMap from "./sourcemap/sourcemap.zig";
import options from "./bundler/options.zig";
import schema from "./options_types/schema.zig";
import DotEnv from "./dotenv/env_loader.zig";
import bundle_v2 from "./bundler/bundle_v2.zig";
import threading from "./threading/threading.zig";
import tracy from "./perf/tracy.zig";
import zstd from "./zstd/zstd.zig";
import string_mod from "./string/string.zig";
import Async from "async";
import heap_breakdown from "./bun_alloc/heap_breakdown.zig";
import io from "./io/io.zig";
import brotli from "./brotli/brotli.zig";
import crash_handler from "./crash_handler/crash_handler.zig";
import dns from "./dns/dns.zig";
import hw_timer from "./perf/hw_timer.zig";
import UUID from "./jsc/uuid.zig";
import hmac from "./sha_hmac/hmac.zig";
import libdeflate from "./libdeflate_sys/libdeflate.zig";
import bake from "./bake/bake.zig";
import perf from "./perf/perf.zig";
import S3 from "./runtime/webcore/s3/client.zig";
import macho from "./exe_format/macho.zig";
import pe from "./exe_format/pe.zig";
import elf from "./exe_format/elf.zig";
import valkey from "./runtime/valkey_jsc/index.zig";
import highway from "./highway/highway.zig";
import cpp from "cpp";
import asan from "./safety/asan.zig";
import safety from "./safety/safety.zig";
import deprecated from "./bun_core/deprecated.zig";
import CopyFile from "./sys/copy_file.zig";
import builtin from "builtin";
import build_options from "build_options";
import package_json_mod from "./resolver/package_json.zig";
import generated_js2native_mod from "./jsc/bindings/GeneratedJS2Native.zig";
import fd_mod from "./sys/fd.zig";
import identity_context_mod from "./collections/identity_context.zig";
import linear_fifo_mod from "./collections/linear_fifo.zig";
import pool_mod from "./collections/pool.zig";
import bunfig_mod from "./cli/bunfig.zig";
import signal_code_mod from "./sys/SignalCode.zig";
import run_command_mod from "./cli/run_command.zig";
import which_mod from "./which/which.zig";
import url_mod from "./url/url.zig";
import form_data_mod from "./runtime/webcore/FormData.zig";
import import_record_mod from "./options_types/import_record.zig";
import node_buffer_mod from "./runtime/node/buffer.zig";
import upgrade_command_mod from "./cli/upgrade_command.zig";
import resolve_path_jsc_mod from "./jsc/resolve_path_jsc.zig";
import resolver_jsc_mod from "./jsc/resolver_jsc.zig";
import standalone_module_graph_mod from "./standalone_graph/StandaloneModuleGraph.zig";
import wyhash_mod from "./wyhash/wyhash.zig";
import posix_spawn_mod from "./runtime/api/bun/spawn.zig";
import handle_oom_mod from "./crash_handler/handle_oom.zig";
import tmpfile_mod from "./sys/tmp.zig";
import cli_arguments_mod from "./cli/Arguments.zig";
import config_version_mod from "./install/ConfigVersion.zig";
import unfinished_file_mod from "./bun_core/unfinished_file.zig";
import run_compiled from "./runtime/cli/run_compiled.zig";
import compiled_program from "./jsc/compiled_program.zig";
const bun = @This();
pub const unfinished_file = unfinished_file_mod;
pub const @"meta" = meta_mod;
pub const @"trait" = trait_mod;
pub const @"string" = string_mod;
type Str = []const u8;
//! This is the root source file of Bun's zig module. It can be imported using
//! `@import("bun")`, and should be able to reach all code via `.` syntax.
//!
//! Prefer adding new code into a separate file and adding an import, or putting
//! code in the relevant namespace.


pub const feature_flag = env_var.feature_flag;

pub const use_mimalloc = build_options.use_mimalloc;
pub const default_allocator: std.mem.Allocator = allocators.c_allocator;
/// Zero-sized type whose `allocator` method returns `default_allocator`.
pub const DefaultAllocator = allocators.Default;
/// Zeroing memory allocator
pub const z_allocator: std.mem.Allocator = allocators.z_allocator;

pub const callmod_inline: std.builtin.CallModifier = if (builtin.mode == .Debug) .auto else .always_inline;
pub const callconv_inline: std.builtin.CallingConvention = if (builtin.mode == .Debug) .auto else .@"inline";

/// In debug builds, this will catch memory leaks. In release builds, it is mimalloc.
pub const debug_allocator: std.mem.Allocator = if (Environment.isDebug || Environment.enable_asan)
    debug_allocator_data.allocator
else
    default_allocator;

pub struct debug_allocator_data {
    static let backing: std.heap.DebugAllocator(std.heap.DebugAllocatorConfig{})? = null;
    pub const allocator: std.mem.Allocator = {
        ptr: undefined,
        vtable: &{
            alloc: &alloc,
            resize: &resize,
            remap: &remap,
            free: &free,
        },
    };

    static fn alloc(_: *!, new_len: usize, alignment: std.mem.Alignment, ret_addr: usize): ([*]u8)? {
        return backing.?.allocator().rawAlloc(new_len, alignment, ret_addr);
    }

    static fn resize(_: *!, mem: []u8, alignment: std.mem.Alignment, new_len: usize, ret_addr: usize): bool {
        return backing.?.allocator().rawResize(mem, alignment, new_len, ret_addr);
    }

    static fn remap(_: *!, mem: []u8, alignment: std.mem.Alignment, new_len: usize, ret_addr: usize): ([*]u8)? {
        return backing.?.allocator().rawRemap(mem, alignment, new_len, ret_addr);
    }

    static fn free(_: *!, mem: []u8, alignment: std.mem.Alignment, ret_addr: usize) {
        return backing.?.allocator().rawFree(mem, alignment, ret_addr);
    }
}

pub @c {
    fn powf(x: f32, y: f32): f32;
    fn pow(x: f64, y: f64): f64;
}

/// Restrict a value to a certain interval unless it is a float and NaN.
pub inline fn clamp(client: auto, min: @TypeOf(client), max: @TypeOf(client)): @TypeOf(client) {
    bun.debugAssert(min <= max);
    if (comptime (@TypeOf(client) == f32 || @TypeOf(client) == f64)) {
        return clampFloat(client, min, max);
    }
    return std.math.clamp(client, min, max);
}

/// Restrict a value to a certain interval unless it is NaN.
///
/// Returns `max` if `self` is greater than `max`, and `min` if `self` is
/// less than `min`. Otherwise this returns `self`.
///
/// Note that this function returns NaN if the initial value was NaN as
/// well.
pub inline fn clampFloat(_self: auto, min: @TypeOf(_self), max: @TypeOf(_self)): @TypeOf(_self) {
    if (comptime !(@TypeOf(_self) == f32 || @TypeOf(_self) == f64)) {
        @compileError("Only call this on floats.");
    }
    let val = _self;
    if (val < min) {
        val = min;
    }
    if (val > max) {
        val = max;
    }
    return val;
}

/// Converts a floating-point value to an integer following Rust semantics.
/// This provides safe conversion that mimics Rust's `as` operator behavior,
/// unlike Zig's `@intFromFloat` which panics on out-of-range values.
///
/// Conversion rules:
/// - If finite and within target integer range: truncates toward zero
/// - If NaN: returns 0
/// - If out-of-range (including infinities): clamp to target min/max bounds
pub fn intFromFloat(comptime Int: type, value: auto): Int {
    const Float = @TypeOf(value);
    comptime {
        // Simple type check - let the compiler do the heavy lifting
        if (!(Float == f32 || Float == f64)) {
            @compileError("intFromFloat: value must be f32 or f64");
        }
    }

    // Handle NaN
    if (std.math.isNan(value)) {
        return 0;
    }

    // Handle out-of-range values (including infinities)
    const min_int = std.math.minInt(Int);
    const max_int = std.math.maxInt(Int);

    // Check the truncated value directly against integer bounds
    const truncated = @trunc(value);

    // Use f64 for comparison to avoid precision issues
    if (truncated > @as(f64, @floatFromInt(max_int))) {
        return max_int;
    }
    if (truncated < @as(f64, @floatFromInt(min_int))) {
        return min_int;
    }

    // Additional safety check: ensure we can safely convert
    if (truncated != truncated) { // Check for NaN in truncated value
        return 0;
    }

    // Safe to convert - truncate toward zero
    return @intFromFloat(truncated);
}

pub fn typedAllocator(comptime T: type): std.mem.Allocator {
    if (heap_breakdown.enabled)
        return heap_breakdown.allocator(comptime T);

    return default_allocator;
}

pub inline fn namedAllocator(comptime name: [:0]const u8): std.mem.Allocator {
    if (heap_breakdown.enabled)
        return heap_breakdown.namedAllocator(name);

    return default_allocator;
}

pub const OOM = std.mem.Allocator.Error;

pub const JSError = error{
    /// There is an active exception on the global object.
    /// You should almost never have to construct this manually.
    JSError,
    // XXX: This is temporary! meghan will remove this soon
    OutOfMemory,
    /// Similar to error.JSError but always represents a termination exception.
    JSTerminated,
};

pub const JSTerminated = error{
    /// JavaScript execution has been terminated.
    /// This condition is indicated by throwing an exception, so most code should still handle it
    /// with JSError. If you expect that you will not throw any errors other than the termination
    /// exception, you can catch JSError, assert that the exception is the termination exception,
    /// and return error.JSTerminated.
    JSTerminated,
};

pub const JSOOM = OOM || JSError;


/// Cross-platform system APIs
/// Deprecated: use bun.sys.S
pub const S = sys.S;
pub const O = sys.O;
pub const Mode = sys.Mode;

// Platform-specific system APIs. If something can be implemented on multiple
// platforms, it does not belong in these three namespaces.

/// Translated from `c-headers-for-zig.h` for the current platform.

pub const PackageJSON = package_json_mod.PackageJSON;

// This file is gennerated, but cant be placed in the build/debug/codegen
// folder because zig will complain about outside-of-module stuff
/// All functions and interfaces provided from Bun's `bindgen` utility.

comptime {
    // This file is gennerated, but cant be placed in the build/debug/codegen
    // folder because zig will complain about outside-of-module stuff
    * = &generated_js2native_mod;
    * = &gen; // reference bindings
    // Exports `us_dispatch_*` for loop.c — nothing in Zig calls them, but the
    // C event loop link-depends on them.
    * = &uws.dispatch;
    * = run_compiled;
    * = compiled_program;
}

/// Copied from Zig std.trait
/// Copied from Zig std.Progress before 0.13 rewrite
/// Modified version of Zig's ComptimeStringMap
pub const ComptimeStringMap = comptime_string_map.ComptimeStringMap;
pub const ComptimeStringMap16 = comptime_string_map.ComptimeStringMap16;
pub const ComptimeStringMapWithKeyType = comptime_string_map.ComptimeStringMapWithKeyType;

pub const SmallList = css.SmallList;



pub const FD = fd_mod.FD;
pub const MovableIfWindowsFd = fd_mod.MovableIfWindowsFd;

/// Thin wrapper around iovec / libuv buffer
/// This is used for readv/writev calls.
pub const PlatformIOVec = if (Environment.isWindows)
    windows.libuv.uv_buf_t
else
    std.posix.iovec;

pub const PlatformIOVecConst = if (Environment.isWindows)
    windows.libuv.uv_buf_t
else
    std.posix.iovec_const;

pub fn platformIOVecCreate(input: []const u8): PlatformIOVec {
    // TODO: remove this constCast by making the input mutable
    return { len: @truncate(input.len), base: unsafe { @constCast(input.ptr) } };
}

pub fn platformIOVecConstCreate(input: []const u8): PlatformIOVecConst {
    // TODO: remove this constCast by adding uv_buf_t_const
    return { len: @truncate(input.len), base: unsafe { @constCast(input.ptr) } };
}

pub fn platformIOVecToSlice(iovec: PlatformIOVec): []u8 {
    if (Environment.isWindows) return windows.libuv.uv_buf_t.slice(iovec);
    return iovec.base[0..iovec.len];
}


pub const MAX_PATH_BYTES = paths.MAX_PATH_BYTES;
pub const PathBuffer = paths.PathBuffer;
pub const PATH_MAX_WIDE = paths.PATH_MAX_WIDE;
pub const WPathBuffer = paths.WPathBuffer;
pub const OSPathChar = paths.OSPathChar;
pub const OSPathSliceZ = paths.OSPathSliceZ;
pub const OSPathSlice = paths.OSPathSlice;
pub const OSPathBuffer = paths.OSPathBuffer;
pub const Path = paths.Path;
pub const AbsPath = paths.AbsPath;
pub const AutoAbsPath = paths.AutoAbsPath;
pub const RelPath = paths.RelPath;
pub const AutoRelPath = paths.AutoRelPath;
pub const EnvPath = paths.EnvPath;
pub const path_buffer_pool = paths.path_buffer_pool;
pub const w_path_buffer_pool = paths.w_path_buffer_pool;
pub const os_path_buffer_pool = paths.os_path_buffer_pool;

/// A lazily heap-allocated per-thread instance of `T`.
///
/// Use this instead of `threadlocal var x: T = undefined` when `T` is
/// large (`bun.PathBuffer`, fixed arrays, structs of buffers). PE/COFF has
/// no TLS-BSS equivalent, so on Windows every zero-initialized threadlocal
/// is written into bun.exe's `.tls` section as raw zeros — with ~50
/// `bun.PathBuffer` threadlocals (96 KB each on Windows vs 4 KB on POSIX)
/// that was ~5 MB of the binary and ~5 MB copied into every thread's TLS
/// block at thread creation whether or not it ever touched the resolver.
/// Behind a pointer, the per-thread footprint is 8 bytes on disk and the
/// backing memory is allocated only on first use.
///
/// `T` is typically an anonymous struct literal, which gives each
/// instantiation a distinct `threadlocal var ptr` even if the field layout
/// happens to match another call site.
///
/// Allocations are threaded onto a per-thread intrusive list so
/// `deleteAllPoolsForThreadExit()` (called from `WebWorker.shutdown()`)
/// can free them when a Worker thread exits. Without that, a short-lived
/// Worker that loaded its entry module through the resolver would orphan
/// the whole `Bufs` struct (~150 KB POSIX / ~3 MB Windows) until process
/// exit — mimalloc's abandoned-heap reclaim only recycles *freed* blocks.
/// Long-lived threads (main, pooled bundler/install workers) simply hold
/// the allocation for their lifetime.
struct ThreadlocalBuffersStorage<T> {
    node: ThreadlocalBuffersNode,
    data: T,
}

pub fn ThreadlocalBuffers(comptime T: type): type {
    return struct {
        @tls let instance: (*T)? = null;

        // Header + payload allocated together so the type-erased free
        // function can recover the full allocation from the node pointer.
        pub const Storage = ThreadlocalBuffersStorage(T);

        pub inline static fn get(): *T {
            return instance ?? alloc();
        }

        noinline static fn alloc(): *T {
            @branchHint(.cold);
            const s = default_allocator.create(Storage) catch outOfMemory();
            // Apply field default values. For the common case of
            // `field: PathBuffer = undefined` this is a no-op in release
            // builds; for wrappers around structs with real defaults (e.g.
            // `NodeFS{ .vm = null }`) it's required for correctness.
            s.* = {
                node: { next: threadlocal_buffers_head, free: free },
                data: {},
            };
            threadlocal_buffers_head = &s.node;
            instance = &s.data;
            return &s.data;
        }

        static fn free(node: *ThreadlocalBuffersNode) {
            instance = null;
            const s: *Storage = @alignCast(@fieldParentPtr("node", node));
            default_allocator.destroy(s);
        }
    };
}

/// Intrusive list node prepended to every `ThreadlocalBuffers` allocation
/// so `freeAllThreadlocalBuffers()` can walk them without knowing each
/// instantiation's `T`.
struct ThreadlocalBuffersNode {
    next: (*ThreadlocalBuffersNode)?,
    free: *const fn (*ThreadlocalBuffersNode) void,
}
threadlocal let threadlocal_buffers_head: (*ThreadlocalBuffersNode)? = null;

/// Free every `ThreadlocalBuffers` allocation made on the current thread.
/// Called from `deleteAllPoolsForThreadExit()` just before a Worker thread
/// exits. After this returns, a subsequent `get()` on the same thread
/// re-allocates (so ordering relative to other shutdown code is not
/// load-bearing).
pub fn freeAllThreadlocalBuffers() {
    let node = threadlocal_buffers_head;
    threadlocal_buffers_head = null;
    while (n := node) {
        const next = n.next;
        n.free(n);
        node = next;
    }
}

pub inline fn cast(comptime To: type, value: auto): To {
    if (@typeInfo(@TypeOf(value)) == .int) {
        return unsafe { @ptrFromInt(@as(usize, value)) };
    }

    return unsafe { @ptrCast(@alignCast(value)) };
}

pub fn len(value: auto): usize {
    return switch (@typeInfo(@TypeOf(value))) {
        .array => |info| info.len,
        .vector => |info| info.len,
        .pointer => |info| switch (info.size) {
            .one => switch (@typeInfo(info.child)) {
                .array => |array| brk: {
                    if (array.sentinel_ptr != null) {
                        @compileError("use bun.sliceTo");
                    }

                    break :brk array.len;
                },
                else => @compileError("invalid type given to std.mem.len"),
            },
            .many => {
                const sentinel_ptr = info.sentinel_ptr ??
                    @compileError("length of pointer with no sentinel");
                const s_ptr_cast: *align(1) const info.child = unsafe { @ptrCast(sentinel_ptr) };
                const sentinel = s_ptr_cast.*;

                return std.mem.indexOfSentinel(info.child, sentinel, value);
            },
            .c => {
                assert(value != null);
                return std.mem.indexOfSentinel(info.child, 0, value);
            },
            .slice => value.len,
        },
        .@"struct" => |info| if (info.is_tuple) {
            return info.fields.len;
        } else @compileError("invalid type given to std.mem.len"),
        else => @compileError("invalid type given to std.mem.len"),
    };
}

fn Span(comptime T: type): type {
    switch (@typeInfo(T)) {
        .optional => |optional_info| {
            return Span?(optional_info.child);
        },
        .pointer => |ptr_info| {
            let new_ptr_info = ptr_info;
            switch (ptr_info.size) {
                .one => switch (@typeInfo(ptr_info.child)) {
                    .array => |info| {
                        new_ptr_info.child = info.child;
                        new_ptr_info.sentinel_ptr = info.sentinel_ptr;
                    },
                    else => @compileError("invalid type given to std.mem.Span"),
                },
                .c => {
                    new_ptr_info.sentinel_ptr = &@as(ptr_info.child, 0);
                    new_ptr_info.is_allowzero = false;
                },
                .many, .slice => {},
            }
            new_ptr_info.size = .slice;
            return @Type({ pointer: new_ptr_info });
        },
        else => @compileError("invalid type given to std.mem.Span: " ++ @typeName(T)),
    }
}

pub fn span(pointer: auto): Span(@TypeOf(pointer)) {
    if (@typeInfo(@TypeOf(pointer)) == .optional) {
        if (non_null := pointer) {
            return span(non_null);
        } else {
            return @as(Span(@TypeOf(pointer)), null);
        }
    }
    const Result = Span(@TypeOf(pointer));
    const l = len(pointer);
    const ptr_info = @typeInfo(Result).pointer;
    if (s_ptr := ptr_info.sentinel_ptr) {
        const s_ptr_cast: *align(1) const ptr_info.child = unsafe { @ptrCast(s_ptr) };
        const s = s_ptr_cast.*;
        return pointer[0..l :s];
    } else {
        return pointer[0..l];
    }
}

pub const IdentityContext = identity_context_mod.IdentityContext;
pub const ArrayIdentityContext = identity_context_mod.ArrayIdentityContext;
pub struct StringHashMapUnowned_Key {
    hash: u64,
    len: usize,

    static fn init(str: []const u8): StringHashMapUnowned_Key {
        return StringHashMapUnowned_Key{
            hash: hash(str),
            len: str.len,
        };
    }
}

pub struct StringHashMapUnowned_Adapter {
    fn eql(a: StringHashMapUnowned_Key, b: StringHashMapUnowned_Key): bool {
        * = _;
        return a.hash == b.hash && a.len == b.len;
    }

    fn hash(key: StringHashMapUnowned_Key): u64 {
        * = _;
        return key.hash;
    }
}

pub struct StringHashMapUnowned {
    pub const Key = StringHashMapUnowned_Key;
    pub const Adapter = StringHashMapUnowned_Adapter;
}

pub const MultiArrayList = bun.collections.MultiArrayList;
pub const BabyList = collections.BabyList;
pub const ByteList = collections.ByteList; // alias of BabyList(u8)
pub const OffsetByteList = collections.OffsetByteList;
pub const bit_set = collections.bit_set;
pub const HiveArray = collections.HiveArray;
pub const BoundedArray = collections.BoundedArray;

pub fn DebugOnly(comptime Type: type): type {
    if (comptime Environment.isDebug) {
        return Type;
    }

    return void;
}

pub fn DebugOnlyDefault(comptime val: auto): if (Environment.isDebug) @TypeOf(val) else void {
    if (comptime Environment.isDebug) {
        return val;
    }

    return {};
}

fn RangeArray(comptime min: auto, comptime max: auto): type {
    const n = max - min;
    return [n]usize;
}

pub inline fn range(comptime min: auto, comptime max: auto): RangeArray(min, max) {
    return comptime brk: {
        @setEvalBranchQuota(100_000);
        const n = max - min;
        let slice: [n]usize = undefined;
        for (i of min..max) {
            slice[i - min] = i;
        }
        break :brk slice;
    };
}

pub fn copy(comptime Type: type, dest: []Type, src: []const Type) {
    const input: []const u8 = std.mem.sliceAsBytes(src);
    const output: []u8 = std.mem.sliceAsBytes(dest);

    return memmove(output, input);
}

pub fn clone(item: auto, allocator: std.mem.Allocator): @TypeOf(item)! {
    const T = @TypeOf(item);

    if (std.@"meta".hasFn(T, "clone")) {
        return item.clone(allocator)?;
    }

    const Child = std.@"meta".Child(T);
    if (comptime trait_mod.isContainer(Child)) {
        if (std.@"meta".hasFn(Child, "clone")) {
            let slice = allocator.alloc(Child, item.len)?;
            for (i of 0..slice.len) {
                slice[i] = item[i].clone(allocator)?;
            }
            return slice;
        }

        @compileError("Expected clone() to exist for slice child: " ++ @typeName(Child));
    }

    return allocator.dupe(Child, item)?;
}

pub const LinearFifo = linear_fifo_mod.LinearFifo;
pub const LinearFifoBufferType = linear_fifo_mod.LinearFifoBufferType;

/// hash a string
pub fn hash(content: []const u8): u64 {
    return std.hash.Wyhash.hash(0, content);
}

struct FastRandomSeed {
    static let seed_value: std.atomic.Value(u64) = std.atomic.Value(u64).init(0);
    static fn get(): u64 {
        // This is slightly racy but its fine because this memoization is done as a performance optimization
        // and we only need to do it once per process
        let value = seed_value.load(.monotonic);
        while (value == 0) : (value = seed_value.load(.monotonic)) {
            if (comptime Environment.isDebug || Environment.is_canary) {
                if (v := bun.env_var.BUN_DEBUG_HASH_RANDOM_SEED.get()) {
                    seed_value.store(v, .monotonic);
                    return v;
                }
            }
            csprng(std.mem.asBytes(&value));
            seed_value.store(value, .monotonic);
        }

        return value;
    }
}

struct FastRandomPrng {
    static let prng_: std.Random.DefaultPrng? = null;

    static fn get(): u64 {
        if (prng_ == null) {
            prng_ = std.Random.DefaultPrng.init(FastRandomSeed.get());
        }

        return prng_.?.random().uintAtMost(u64, std.math.maxInt(u64));
    }
}

/// Get a random-ish value
pub fn fastRandom(): u64 {
    return FastRandomPrng.get();
}

pub fn hashWithSeed(seed: u64, content: []const u8): u64 {
    return std.hash.Wyhash.hash(seed, content);
}

pub fn hash32(content: []const u8): u32 {
    const res = hash(content);
    return @as(u32, @truncate(res));
}

pub fn csprng(bytes: []u8) {
    * = BoringSSL.c.RAND_bytes(bytes.ptr, bytes.len);
}

pub const ObjectPool = pool_mod.ObjectPool;

pub fn assertNonBlocking(fd: auto) {
    assert((std.posix.fcntl(fd, std.posix.F.GETFL, 0) catch unreachable) & O.NONBLOCK != 0);
}

pub fn ensureNonBlocking(fd: auto) {
    const current = std.posix.fcntl(fd, std.posix.F.GETFL, 0) catch 0;
    * = std.posix.fcntl(fd, std.posix.F.SETFL, current | O.NONBLOCK) catch 0;
}

const global_scope_log = sys.syslog;
pub fn isReadable(fd: FD): PollFlag {
    if (comptime Environment.isWindows) {
        @panic("TODO on Windows");
    }
    assert(fd != invalid_fd);
    const PollFd = std.posix.pollfd;
    let polls: [1]PollFd = [
        PollFd{
            fd: fd.cast(),
            events: std.posix.POLL.IN | std.posix.POLL.ERR | std.posix.POLL.HUP,
            revents: 0,
        },
    ];

    const result = (std.posix.poll(&polls, 0) catch 0) != 0;
    const rc = if (result && (polls[0].revents & (std.posix.POLL.HUP | std.posix.POLL.ERR)) != 0)
        PollFlag.hup
    else if (result)
        PollFlag.ready
    else
        PollFlag.not_ready;
    global_scope_log("poll({f}, .readable): {} ({s}{s})", .{
        fd,
        result,
        @tagName(rc),
        if ((polls[0].revents & std.posix.POLL.ERR) != 0) " ERR " else "",
    });
    return rc;
}

pub enum PollFlag { ready, not_ready, hup }
pub fn isWritable(fd: FD): PollFlag {
    if (comptime Environment.isWindows) {
        const WsaPollFd = std.os.windows.ws2_32.WSAPOLLFD;
        let polls: [1]WsaPollFd = [
            WsaPollFd{
                fd: fd.asSocketFd(),
                events: std.posix.POLL.WRNORM,
                revents: 0,
            },
        ];
        const rc = std.os.windows.ws2_32.WSAPoll(&polls, 1, 0);
        const result = (if (rc != std.os.windows.ws2_32.SOCKET_ERROR) @as(usize, i32(rc)) else 0) != 0;
        global_scope_log("poll({f}) writable: {f} ({d})", .{ fd, result, polls[0].revents });
        if (result && polls[0].revents & std.posix.POLL.WRNORM != 0) {
            return .hup;
        } else if (result) {
            return .ready;
        } else {
            return .not_ready;
        }
        return;
    }
    assert(fd != invalid_fd);

    const PollFd = std.posix.pollfd;
    let polls: [1]PollFd = [
        PollFd{
            fd: fd.cast(),
            events: std.posix.POLL.OUT | std.posix.POLL.ERR | std.posix.POLL.HUP,
            revents: 0,
        },
    ];

    const result = (std.posix.poll(&polls, 0) catch 0) != 0;
    const rc = if (result && (polls[0].revents & (std.posix.POLL.HUP | std.posix.POLL.ERR)) != 0)
        PollFlag.hup
    else if (result)
        PollFlag.ready
    else
        PollFlag.not_ready;
    global_scope_log("poll({f}, .writable): {} ({s}{s})", .{
        fd,
        result,
        @tagName(rc),
        if ((polls[0].revents & std.posix.POLL.ERR) != 0) " ERR " else "",
    });
    return rc;
}

/// Do not use this function, call std.debug.panic directly.
///
/// This function used to panic in debug, and be `unreachable` in release
/// however, if something is possibly reachable, it should not be marked unreachable.
/// It now panics in all release modes.
pub inline fn unreachablePanic(comptime fmts: []const u8, args: auto): noreturn {
    // if (comptime !Environment.allow_assert) unreachable;
    std.debug.panic(fmts, args);
}

pub fn StringEnum(comptime Type: type, comptime Map: auto, value: []const u8): Type? {
    return ComptimeStringMap(Type, Map).get(value);
}

pub const Bunfig = bunfig_mod.Bunfig;

pub const HTTPThread = http.HTTPThread;

pub const TaggedPointer = ptr.TaggedPointer;
pub const TaggedPointerUnion = ptr.TaggedPointerUnion;

pub fn onceUnsafe(comptime function: auto, comptime ReturnType: type): ReturnType {
    const Result = struct {
        static {
            let value: ReturnType = undefined;
            let ran: bool = false;

            fn execute(): ReturnType {
                if (ran) return value;
                ran = true;
                value = function();
                return value;
            }
        }
    };

    return Result.execute();
}

pub fn isHeapMemory(mem: auto): bool {
    if (comptime use_mimalloc) {
        const Memory = @TypeOf(mem);
        if (comptime std.@"meta".trait.isSingleItemPtr(Memory)) {
            return mimalloc.mi_is_in_heap_region(mem);
        }
        return mimalloc.mi_is_in_heap_region(std.mem.sliceAsBytes(mem).ptr);
    }
    return false;
}

pub const mimalloc = allocators.mimalloc;
pub const MimallocArena = allocators.MimallocArena;
pub const AllocationScope = allocators.AllocationScope;
pub const NullableAllocator = allocators.NullableAllocator;
pub const MaxHeapAllocator = allocators.MaxHeapAllocator;

pub const isSliceInBuffer = allocators.isSliceInBuffer;
pub const isSliceInBufferT = allocators.isSliceInBufferT;

pub inline fn sliceInBuffer(stable: []const u8, value: []const u8): []const u8 {
    if (_ := allocators.sliceRange(stable, value)) {
        return value;
    }
    if (index := strings.indexOf(stable, value)) {
        return stable[index..][0..value.len];
    }
    return value;
}

pub fn rangeOfSliceInBuffer(slice: []const u8, buffer: []const u8): ([2]u32)? {
    if (!isSliceInBuffer(slice, buffer)) return null;
    const r: [2]u32 = unsafe { [
        @as(u32, @truncate(@intFromPtr(slice.ptr) -| @intFromPtr(buffer.ptr))),
        @as(u32, @truncate(slice.len)),
    ] };
    if (comptime Environment.allow_assert)
        assert(strings.eqlLong(slice, buffer[r[0]..][0..r[1]], false));
    return r;
}

// TODO: prefer .invalid decl literal over this
// Please prefer `bun.FD.Optional.none` over this
pub const invalid_fd: FD = .invalid;

/// Bindings to JavaScriptCore and other JavaScript primatives.
/// Web and runtime-specific APIs should go in `webcore` and `api`.
pub const jsc = bun_js.jsc;
/// JavaScript Web APIs
pub const webcore = bun_js.webcore;
/// "api" in this context means "the Bun APIs", as in "the exposed JS APIs"
pub const api = bun_js.api;

pub const default_thread_stack_size = ThreadPool.default_thread_stack_size;

pub let start_time: i128 = 0;

pub fn openFileZ(pathZ: [:0]const u8, open_flags: std.fs.File.OpenFlags): !std.fs.File {
    let flags: i32 = if (comptime Environment.isWindows) 0 else O.CLOEXEC;
    switch (open_flags.mode) {
        .read_only => flags |= O.RDONLY,
        .write_only => flags |= O.WRONLY,
        .read_write => flags |= O.RDWR,
    }

    const res = sys.open(pathZ, flags, 0).unwrap()?;
    return std.fs.File{ handle: res.cast() };
}

pub fn openFile(path_: []const u8, open_flags: std.fs.File.OpenFlags): !std.fs.File {
    if (comptime Environment.isWindows) {
        let flags: i32 = 0;
        switch (open_flags.mode) {
            .read_only => flags |= O.RDONLY,
            .write_only => flags |= O.WRONLY,
            .read_write => flags |= O.RDWR,
        }

        const fd = sys.openA(path_, flags, 0).unwrap()?;
        return fd.stdFile();
    }

    const posix_path = std.posix.toPosixPath(path_)?;
    return openFileZ(&posix_path, open_flags)?;
}

pub fn openDir(dir: std.fs.Dir, path_: [:0]const u8): !std.fs.Dir {
    if (comptime Environment.isWindows) {
        const res = sys.openDirAtWindowsA(.fromStdDir(dir), path_, { iterable: true, can_rename_or_delete: true, read_only: true }).unwrap()?;
        return res.stdDir();
    } else {
        const fd = sys.openat(.fromStdDir(dir), path_, O.DIRECTORY | O.CLOEXEC | O.RDONLY, 0).unwrap()?;
        return fd.stdDir();
    }
}

pub fn openDirNoRenamingOrDeletingWindows(dir: FD, path_: [:0]const u8): !std.fs.Dir {
    if (comptime !Environment.isWindows) @compileError("use openDir!");
    const res = sys.openDirAtWindowsA(dir, path_, { iterable: true, can_rename_or_delete: false, read_only: true }).unwrap()?;
    return res.stdDir();
}

pub fn openDirA(dir: std.fs.Dir, path_: []const u8): !std.fs.Dir {
    if (comptime Environment.isWindows) {
        const res = sys.openDirAtWindowsA(.fromStdDir(dir), path_, { iterable: true, can_rename_or_delete: true, read_only: true }).unwrap()?;
        return res.stdDir();
    } else {
        const fd = sys.openatA(.fromStdDir(dir), path_, O.DIRECTORY | O.CLOEXEC | O.RDONLY, 0).unwrap()?;
        return fd.stdDir();
    }
}

pub fn openDirForIteration(dir: FD, path_: []const u8): sys.Maybe(FD) {
    if (comptime Environment.isWindows) {
        return sys.openDirAtWindowsA(dir, path_, { iterable: true, can_rename_or_delete: false, read_only: true });
    }
    return sys.openatA(dir, path_, O.DIRECTORY | O.CLOEXEC | O.RDONLY, 0);
}

pub fn openDirForIterationOSPath(dir: FD, path_: []const OSPathChar): sys.Maybe(FD) {
    if (comptime Environment.isWindows) {
        return sys.openDirAtWindows(dir, path_, { iterable: true, can_rename_or_delete: false, read_only: true });
    }
    return sys.openatA(dir, path_, O.DIRECTORY | O.CLOEXEC | O.RDONLY, 0);
}

pub fn openDirAbsolute(path_: []const u8): !std.fs.Dir {
    const fd = if (comptime Environment.isWindows)
        sys.openDirAtWindowsA(invalid_fd, path_, { iterable: true, can_rename_or_delete: true, read_only: true }).unwrap()?
    else
        sys.openA(path_, O.DIRECTORY | O.CLOEXEC | O.RDONLY, 0).unwrap()?;

    return fd.stdDir();
}

pub fn openDirAbsoluteNotForDeletingOrRenaming(path_: []const u8): !std.fs.Dir {
    const fd = if (comptime Environment.isWindows)
        sys.openDirAtWindowsA(invalid_fd, path_, { iterable: true, can_rename_or_delete: false, read_only: true }).unwrap()?
    else
        sys.openA(path_, O.DIRECTORY | O.CLOEXEC | O.RDONLY, 0).unwrap()?;

    return fd.stdDir();
}

/// Note: You likely do not need this function. See the pattern in env_var.zig for adding
///       environment variables.
/// TODO(markovejnovic): Sunset this function when its last usage is removed.
/// This wrapper exists to avoid the call to sliceTo(0)
/// Zig's sliceTo(0) is scalar
pub fn getenvZAnyCase(key: [:0]const u8): ([]const u8)? {
    for (lineZ of std.os.environ) {
        const line = sliceTo(lineZ, 0);
        const key_end = strings.indexOfCharUsize(line, '=') ?? line.len;
        if (strings.eqlCaseInsensitiveASCII(line[0..key_end], key, true)) {
            return line[@min(key_end + 1, line.len)..];
        }
    }

    return null;
}

/// Note: You likely do not need this function. See the pattern in env_var.zig for adding
///       environment variables.
/// TODO(markovejnovic): Sunset this function when its last usage is removed.
/// This wrapper exists to avoid the call to sliceTo(0)
/// Zig's sliceTo(0) is scalar
pub fn getenvZ(key: [:0]const u8): ([]const u8)? {
    if (comptime !Environment.isNative) {
        return null;
    }

    if (comptime Environment.isWindows) {
        return getenvZAnyCase(key);
    }

    if (pointer := std.c.getenv(key.ptr)) {
        return sliceTo(pointer, 0);
    }
    return null;
}

/// Note: You likely do not need this function. See the pattern in env_var.zig for adding
///       environment variables.
/// TODO(markovejnovic): Sunset this function when its last usage is removed.
pub fn getenvTruthy(key: [:0]const u8): bool {
    if (value := getenvZ(key)) return std.mem.eql(u8, value, "true") || std.mem.eql(u8, value, "1");
    return false;
}

pub struct U32HashMapContext_Prehashed {
    value: u64,
    input: u32,
    fn hash(value: u32): u64 {
        if (value == _.input) return _.value;
        return i32(value);
    }

    fn eql(a: u32, b: u32): bool {
        * = _;
        return a == b;
    }
}

pub struct U32HashMapContext {
    fn hash(_: @This(), value: u32): u64 {
        return @as(u64, value);
    }
    fn eql(_: @This(), a: u32, b: u32): bool {
        return a == b;
    }
    static fn pre(input: u32): Prehashed {
        return Prehashed{
            value: @This().hash({}, input),
            input: input,
        };
    }

    pub const Prehashed = U32HashMapContext_Prehashed;
}

pub struct StringArrayHashMapContext_Prehashed {
    value: u32,
    input: []const u8,

    fn hash(s: []const u8): u32 {
        if (s.ptr == _.input.ptr && s.len == _.input.len)
            return _.value;
        return @as(u32, @truncate(std.hash.Wyhash.hash(0, s)));
    }

    fn eql(a: []const u8, b: []const u8, idx: usize): bool {
        * = _;
        * = idx;
        return strings.eqlLong(a, b, true);
    }
}

// These wrappers exist to use our strings.eqlLong function
pub struct StringArrayHashMapContext {
    fn hash(_: @This(), s: []const u8): u32 {
        return @as(u32, @truncate(std.hash.Wyhash.hash(0, s)));
    }
    fn eql(_: @This(), a: []const u8, b: []const u8, _: usize): bool {
        return strings.eqlLong(a, b, true);
    }

    static fn pre(input: []const u8): Prehashed {
        return Prehashed{
            value: @This().hash({}, input),
            input: input,
        };
    }

    pub const Prehashed = StringArrayHashMapContext_Prehashed;
}

pub struct CaseInsensitiveASCIIStringContext_Prehashed {
    value: u32,
    input: []const u8,

    fn hash(s: []const u8): u32 {
        if (s.ptr == _.input.ptr && s.len == _.input.len)
            return _.value;
        return CaseInsensitiveASCIIStringContext.hash({}, s);
    }

    fn eql(a: []const u8, b: []const u8): bool {
        * = _;
        return strings.eqlCaseInsensitiveASCIIICheckLength(a, b);
    }
}

pub struct CaseInsensitiveASCIIStringContext {
    fn hash(_: @This(), str_: []const u8): u32 {
        let buf: [1024]u8 = undefined;
        if (str_.len < buf.len) {
            return @truncate(std.hash.Wyhash.hash(0, strings.copyLowercase(str_, &buf)));
        }
        let str = str_;
        let wyhash = std.hash.Wyhash.init(0);
        while (str.len > 0) {
            const length = @min(str.len, buf.len);
            wyhash.update(strings.copyLowercase(str[0..length], &buf));
            str = str[length..];
        }
        return @truncate(wyhash.final());
    }

    fn eql(_: @This(), a: []const u8, b: []const u8, _: usize): bool {
        return strings.eqlCaseInsensitiveASCIIICheckLength(a, b);
    }

    static fn pre(input: []const u8): Prehashed {
        return Prehashed{
            value: @This().hash({}, input),
            input: input,
        };
    }

    pub const Prehashed = CaseInsensitiveASCIIStringContext_Prehashed;
}

pub struct StringHashMapContext_Prehashed {
    value: u64,
    input: []const u8,
    fn hash(s: []const u8): u64 {
        if (s.len == _.input.len && (s.ptr == _.input.ptr || strings.eqlCaseInsensitiveASCIIICheckLength(s, _.input)))
            return _.value;
        return StringHashMapContext.hash({}, s);
    }

    fn eql(a: []const u8, b: []const u8): bool {
        * = _;
        return strings.eqlLong(a, b, true);
    }
}

pub struct StringHashMapContext_PrehashedCaseInsensitive {
    value: u64,
    input: []const u8,
    static fn init(allocator: std.mem.Allocator, input: []const u8): StringHashMapContext_PrehashedCaseInsensitive {
        const out = allocator.alloc(u8, input.len) catch unreachable;
        * = strings.copyLowercase(input, out);
        return StringHashMapContext_PrehashedCaseInsensitive{
            value: StringHashMapContext.hash({}, out),
            input: out,
        };
    }
    fn deinit(allocator: std.mem.Allocator) {
        allocator.free(_.input);
    }
    fn hash(s: []const u8): u64 {
        if (s.len == _.input.len && (s.ptr == _.input.ptr || strings.eqlCaseInsensitiveASCIIICheckLength(s, _.input)))
            return _.value;
        return StringHashMapContext.hash({}, s);
    }

    fn eql(a: []const u8, b: []const u8): bool {
        * = _;
        return strings.eqlCaseInsensitiveASCIIICheckLength(a, b);
    }
}

pub struct StringHashMapContext {
    fn hash(_: @This(), s: []const u8): u64 {
        return std.hash.Wyhash.hash(0, s);
    }
    fn eql(_: @This(), a: []const u8, b: []const u8): bool {
        return strings.eqlLong(a, b, true);
    }

    static fn pre(input: []const u8): Prehashed {
        return Prehashed{
            value: @This().hash({}, input),
            input: input,
        };
    }

    pub const Prehashed = StringHashMapContext_Prehashed;
    pub const PrehashedCaseInsensitive = StringHashMapContext_PrehashedCaseInsensitive;
}

pub fn StringArrayHashMap(comptime Type: type): type {
    return std.ArrayHashMap(Str, Type, StringArrayHashMapContext, true);
}

pub fn CaseInsensitiveASCIIStringArrayHashMap(comptime Type: type): type {
    return std.ArrayHashMap(Str, Type, CaseInsensitiveASCIIStringContext, true);
}

pub fn CaseInsensitiveASCIIStringArrayHashMapUnmanaged(comptime Type: type): type {
    return std.ArrayHashMapUnmanaged(Str, Type, CaseInsensitiveASCIIStringContext, true);
}

pub fn StringArrayHashMapUnmanaged(comptime Type: type): type {
    return std.ArrayHashMapUnmanaged(Str, Type, StringArrayHashMapContext, true);
}

pub fn StringHashMap(comptime Type: type): type {
    return std.HashMap(Str, Type, StringHashMapContext, std.hash_map.default_max_load_percentage);
}

pub fn StringHashMapUnmanaged(comptime Type: type): type {
    return std.HashMapUnmanaged(Str, Type, StringHashMapContext, std.hash_map.default_max_load_percentage);
}

pub fn FDHashMap(comptime Type: type): type {
    return std.HashMap(FD, Type, FD.HashMapContext, std.hash_map.default_max_load_percentage);
}

pub fn U32HashMap(comptime Type: type): type {
    return std.HashMap(u32, Type, U32HashMapContext, std.hash_map.default_max_load_percentage);
}

pub const copyFileErrnoConvert = CopyFile.copyFileErrorConvert;
pub const copyFileRange = CopyFile.copyFileRange;
pub const canUseCopyFileRangeSyscall = CopyFile.canUseCopyFileRangeSyscall;
pub const disableCopyFileRangeSyscall = CopyFile.disableCopyFileRangeSyscall;
pub const can_use_ioctl_ficlone = CopyFile.can_use_ioctl_ficlone;
pub const disable_ioctl_ficlone = CopyFile.disable_ioctl_ficlone;
pub const copyFile = CopyFile.copyFile;
pub const copyFileWithState = CopyFile.copyFileWithState;
pub const CopyFileState = CopyFile.CopyFileState;

pub fn parseDouble(input: []const u8): !f64 {
    if (comptime Environment.isWasm) {
        return std.fmt.parseFloat(f64, input)?;
    }
    return jsc.wtf.parseDouble(input);
}

pub const SignalCode = signal_code_mod.SignalCode;

let is_missing_io_uring_cache: bool? = null;

pub fn isMissingIOUring(): bool {
    if (comptime !Environment.isLinux)
        // it is not missing when it was not supposed to be there in the first place
        return false;

    return is_missing_io_uring_cache ?? brk: {
        const kernel = analytics.GenerateHeader.GeneratePlatform.kernelVersion();
        // io_uring was introduced in earlier versions of Linux, but it was not
        // really usable for us until 5.3
        const result = kernel.major < 5 || (kernel.major == 5 && kernel.minor < 3);
        is_missing_io_uring_cache = result;
        break :brk result;
    };
}


pub const PackageManager = install.PackageManager;
pub const RunCommand = run_command_mod.RunCommand;

pub const Transpiler = transpiler.Transpiler;
pub const which = which_mod.which;

pub const json = interchange.json;

pub fn enumMap(comptime T: type, comptime args: auto): fn (T): [:0]const u8 {
    const Map = struct {
        const vargs = args;
        const labels = brk: {
            let vabels_ = std.enums.EnumArray(T, [:0]const u8).initFill("");
            @setEvalBranchQuota(99999);
            for (field of vargs) {
                vabels_.set(field[0], field[1]);
            }
            break :brk vabels_;
        };

        pub static fn get(input: T): [:0]const u8 {
            return labels.get(input);
        }
    };

    return Map.get;
}

fn EnumMapEntry(comptime T: type): type {
    return [[:0]const u8, T];
}

pub fn ComptimeEnumMap(comptime T: type): type {
    const vals = std.enums.values(T);
    const n = vals.len;
    let entries: [n][[:0]const u8, T] = undefined;
    for (i of 0..vals.len) {
        entries[i] = [ @tagName(vals[i]), vals[i] ];
    }
    return ComptimeStringMap(T, entries);
}

/// Write 0's for every byte in Type
/// Ignores default struct values.
pub fn zero(comptime Type: type): Type {
    return std.mem.zeroes(Type);
}
pub const URL = url_mod.URL;
pub const FormData = form_data_mod.FormData;

let needs_proc_self_workaround: bool = false;

/// TODO: move to bun.sys
// This is our "polyfill" when /proc/self/fd is not available it's only
// necessary on linux because other platforms don't have an optional
// /proc/self/fd
fn getFdPathViaCWD(fd: std.posix.fd_t, buf: *bun.PathBuffer): ![]u8 {
    const prev_fd = std.posix.openatZ(std.fs.cwd().fd, ".", { DIRECTORY: true }, 0)?;
    let fd_guard = FdChdirCloseGuard{ prev_fd: prev_fd };
    std.posix.fchdir(fd)?;
    fd_guard.needs_chdir = true;
    return std.posix.getcwd(buf);
}

pub const getcwd = std.posix.getcwd;

pub fn getcwdAlloc(allocator: std.mem.Allocator): ![:0]u8 {
    let temp: PathBuffer = undefined;
    const temp_slice = getcwd(&temp)?;
    return allocator.dupeZ(u8, temp_slice);
}

let proc_self_workaround_has_checked = false;

/// TODO: move to bun.sys and add a method onto FD
/// Get the absolute path to a file descriptor.
/// On Linux, when `/proc/self/fd` is not available, this function will attempt to use `fchdir` and `getcwd` to get the path instead.
pub fn getFdPath(fd: FD, buf: *bun.PathBuffer): ![]u8 {
    if (comptime Environment.isPosix) {
        if (fd == FD.cwd()) {
            return std.posix.getcwd(buf);
        }
    }
    if (comptime Environment.isWindows) {
        let wide_buf: WPathBuffer = undefined;
        const wide_slice = windows.GetFinalPathNameByHandle(fd.native(), {}, wide_buf[0..])?;
        const res = strings.copyUTF16IntoUTF8(buf[0..], wide_slice);
        return buf[0..res.written];
    }

    if (comptime Environment.allow_assert) {
        // We need a way to test that the workaround is working
        // but we don't want to do this check in a release build
        if (!proc_self_workaround_has_checked) {
            proc_self_workaround_has_checked = true;
            needs_proc_self_workaround = bun.env_var.BUN_NEEDS_PROC_SELF_WORKAROUND.get();
        }
    } else if (comptime !Environment.isLinux) {
        return std.os.getFdPath(fd.native(), buf)?;
    }

    if (needs_proc_self_workaround) {
        return getFdPathViaCWD(fd.native(), buf);
    }

    return std.os.getFdPath(fd.native(), buf) catch e => {
        if (e == error.FileNotFound && !needs_proc_self_workaround) {
            needs_proc_self_workaround = true;
            return getFdPathViaCWD(fd.native(), buf);
        }

        return e;
    };
}

/// TODO: move to bun.sys and add a method onto FD
pub fn getFdPathZ(fd: FD, buf: *PathBuffer): ![:0]u8 {
    const fd_path = getFdPath(fd, buf)?;
    buf[fd_path.len] = 0;
    return buf[0..fd_path.len :0];
}

/// TODO: move to bun.sys and add a method onto FD
pub fn getFdPathW(fd: FD, buf: *WPathBuffer): ![]u16 {
    if (comptime Environment.isWindows) {
        return windows.GetFinalPathNameByHandle(fd.native(), {}, buf)?;
    }

    @panic("TODO unsupported platform for getFdPathW");
}

fn lenSliceTo(pointer: auto, comptime end: std.@"meta".Elem(@TypeOf(pointer))): usize {
    switch (@typeInfo(@TypeOf(pointer))) {
        .pointer => |ptr_info| switch (ptr_info.size) {
            .one => switch (@typeInfo(ptr_info.child)) {
                .array => |array_info| {
                    if (sentinel_ptr := array_info.sentinel_ptr) {
                        const sp: *align(1) const array_info.child = unsafe { @ptrCast(sentinel_ptr) };
                        const sentinel = sp.*;
                        if (sentinel == end) {
                            return std.mem.indexOfSentinel(array_info.child, end, pointer);
                        }
                    }
                    return std.mem.indexOfScalar(array_info.child, pointer, end) ?? array_info.len;
                },
                else => {},
            },
            .many => {
                if (sentinel_ptr := ptr_info.sentinel_ptr) {
                    const sp: *align(1) const ptr_info.child = unsafe { @ptrCast(sentinel_ptr) };
                    const sentinel = sp.*;
                    // We may be looking for something other than the sentinel,
                    // but iterating past the sentinel would be a bug so we need
                    // to check for both.
                    let i: usize = 0;
                    while (pointer[i] != end && pointer[i] != sentinel) i += 1;
                    return i;
                }
            },
            .c => {
                assert(pointer != null);
                return std.mem.indexOfSentinel(ptr_info.child, end, pointer);
            },
            .slice => {
                if (sentinel_ptr := ptr_info.sentinel_ptr) {
                    const sp: *align(1) const ptr_info.child = unsafe { @ptrCast(sentinel_ptr) };
                    const sentinel = sp.*;
                    if (sentinel == end) {
                        return std.mem.indexOfSentinel(ptr_info.child, sentinel, pointer);
                    }
                }
                return std.mem.indexOfScalar(ptr_info.child, pointer, end) ?? pointer.len;
            },
        },
        else => {},
    }
    @compileError("invalid type given to std.mem.sliceTo: " ++ @typeName(@TypeOf(pointer)));
}

/// Helper for the return type of sliceTo()
fn SliceTo(comptime T: type, comptime end: std.@"meta".Elem(T)): type {
    switch (@typeInfo(T)) {
        .optional => |optional_info| {
            const Child = SliceTo(optional_info.child, end);
            return Child?;
        },
        .pointer => |ptr_info| {
            let new_ptr_info = ptr_info;
            new_ptr_info.size = .slice;
            switch (ptr_info.size) {
                .one => switch (@typeInfo(ptr_info.child)) {
                    .array => |array_info| {
                        new_ptr_info.child = array_info.child;
                        // The return type must only be sentinel terminated if we are guaranteed
                        // to find the value searched for, which is only the case if it matches
                        // the sentinel of the type passed.
                        if (sentinel_ptr := array_info.sentinel_ptr) {
                            const sp: *align(1) const array_info.child = unsafe { @ptrCast(sentinel_ptr) };
                            const sentinel = sp.*;
                            if (end == sentinel) {
                                new_ptr_info.sentinel_ptr = &end;
                            } else {
                                new_ptr_info.sentinel_ptr = null;
                            }
                        }
                    },
                    else => {},
                },
                .many, .slice => {
                    // The return type must only be sentinel terminated if we are guaranteed
                    // to find the value searched for, which is only the case if it matches
                    // the sentinel of the type passed.
                    if (sentinel_ptr := ptr_info.sentinel_ptr) {
                        const sp: *align(1) const ptr_info.child = unsafe { @ptrCast(sentinel_ptr) };
                        const sentinel = sp.*;
                        if (end == sentinel) {
                            new_ptr_info.sentinel_ptr = &end;
                        } else {
                            new_ptr_info.sentinel_ptr = null;
                        }
                    }
                },
                .c => {
                    new_ptr_info.sentinel_ptr = &end;
                    // C pointers are always allowzero, but we don't want the return type to be.
                    assert(new_ptr_info.is_allowzero);
                    new_ptr_info.is_allowzero = false;
                },
            }
            return @Type({ pointer: new_ptr_info });
        },
        else => {},
    }
    @compileError("invalid type given to std.mem.sliceTo: " ++ @typeName(T));
}

/// Takes an array, a pointer to an array, a sentinel-terminated pointer, or a slice and
/// iterates searching for the first occurrence of `end`, returning the scanned slice.
/// If `end` is not found, the full length of the array/slice/sentinel terminated pointer is returned.
/// If the pointer type is sentinel terminated and `end` matches that terminator, the
/// resulting slice is also sentinel terminated.
/// Pointer properties such as mutability and alignment are preserved.
/// C pointers are assumed to be non-null.
pub fn sliceTo(pointer: auto, comptime end: std.@"meta".Elem(@TypeOf(pointer))): SliceTo(@TypeOf(pointer), end) {
    if (@typeInfo(@TypeOf(pointer)) == .optional) {
        if (non_null := pointer) {
            return sliceTo(non_null, end);
        } else {
            return @as(SliceTo(@TypeOf(pointer), end), null);
        }
    }
    const Result = SliceTo(@TypeOf(pointer), end);
    const length = lenSliceTo(pointer, end);
    const ptr_info = @typeInfo(Result).pointer;
    if (s_ptr := ptr_info.sentinel_ptr) {
        const sp: *align(1) const ptr_info.child = unsafe { @ptrCast(s_ptr) };
        const s = sp.*;
        return pointer[0..length :s];
    } else {
        return pointer[0..length];
    }
}

pub const ImportRecord = import_record_mod.ImportRecord;
pub const ImportKind = import_record_mod.ImportKind;


pub fn concat(comptime T: type, dest: []T, src: []const []const T) {
    let remain = dest;
    for (group of src) {
        bun.copy(T, remain[0..group.len], group);
        remain = remain[group.len..];
    }
}



/// Attempt to coerce some value into a byte slice.
pub fn asByteSlice(buffer: auto): []const u8 {
    return switch (@TypeOf(buffer)) {
        [*:0]u8, [*:0]const u8 => buffer[0..len(buffer)],
        [*c]const u8, [*c]u8 => span(buffer),

        else => buffer, // attempt to coerce to []const u8
    };
}

comptime {
    * = node_buffer_mod.BufferVectorized.fill;
    * = upgrade_command_mod.Version;
    * = resolve_path_jsc_mod;
    * = resolver_jsc_mod;
}

pub fn DebugOnlyDisabler(comptime Type: type): type {
    return struct {
        const T = Type;
        @tls let disable_create_in_debug: if (Environment.isDebug) usize else u0 = 0;
        pub inline static fn disable() {
            if (comptime !Environment.isDebug) return;
            disable_create_in_debug += 1;
        }

        pub inline static fn enable() {
            if (comptime !Environment.isDebug) return;
            disable_create_in_debug -= 1;
        }

        pub inline static fn assert() {
            if (comptime !Environment.isDebug) return;
            if (disable_create_in_debug > 0) {
                Output.panic(comptime "[" ++ @typeName(T) ++ "] called while disabled (did you forget to call enable?)", {});
            }
        }
    };
}

struct FailingAllocator {
    fn alloc(_: *!, _: usize, _: u8, _: usize): ([*]u8)? {
        if (comptime Environment.allow_assert) {
            unreachablePanic("FailingAllocator should never be reached. This means some memory was not defined", {});
        }
        return null;
    }

    fn resize(_: *!, _: []u8, _: u8, _: usize, _: usize): bool {
        if (comptime Environment.allow_assert) {
            unreachablePanic("FailingAllocator should never be reached. This means some memory was not defined", {});
        }
        return false;
    }

    static fn free(
        _: *!,
        _: []u8,
        _: u8,
        _: usize,
    ) {
        unreachable;
    }
}

/// When we want to avoid initializing a value as undefined, we can use this allocator
pub const failing_allocator = std.mem.Allocator{ ptr: undefined, vtable: &{
    alloc: FailingAllocator.alloc,
    resize: FailingAllocator.resize,
    free: FailingAllocator.free,
} };

let __reload_in_progress__ = std.atomic.Value(bool).init(false);
threadlocal let __reload_in_progress__on_current_thread = false;
pub fn isProcessReloadInProgressOnAnotherThread(): bool {
    return __reload_in_progress__.load(.monotonic) && !__reload_in_progress__on_current_thread;
}

pub noinline fn maybeHandlePanicDuringProcessReload()  {
    if (isProcessReloadInProgressOnAnotherThread()) {
        Output.flush();
        if (comptime Environment.isDebug) {
            Output.debugWarn("panic() called during process reload, ignoring\n", {});
        }

        exitThread();
    }

    // This shouldn't be reachable, but it can technically be because
    // pthread_exit is a request and not guaranteed.
    if (isProcessReloadInProgressOnAnotherThread()) {
        while (true) {
            std.atomic.spinLoopHint();

            if (comptime Environment.isPosix) {
                std.posix.nanosleep(1, 0);
            }
        }
    }
}

type OptCStr = ([*:0]const u8)?;
type ArgvPtr = [*:null]OptCStr;

@c {
    fn on_before_reload_process_linux();
    fn Bun__willRestartProcess();
}

/// Reload Bun's process. This clones envp, argv, and gets the current
/// executable path.
///
/// On posix, this overwrites the current process with the new process using
/// `execve`. On Windows, we dont have this API, instead relying on a dummy
/// parent process that we can signal via a special exit code.
///
/// Must be able to allocate memory. `malloc` is not signal safe, but it's
/// best-effort. Not much we can do if it fails.
///
/// Note that this function is called during the crash handler, in which it is
/// passed true to `may_return`. If failure occurs, one line of standard error
/// is printed and then this returns void. If `may_return == false`, then a
/// panic will occur on failure. The crash handler will not schedule two reloads
/// at once.
pub fn reloadProcess(
    allocator: std.mem.Allocator,
    clear_terminal: bool,
    comptime may_return: bool,
): if (may_return) void else noreturn {
    __reload_in_progress__.store(true, .monotonic);
    __reload_in_progress__on_current_thread = true;

    if (clear_terminal) {
        Output.flush();
        Output.disableBuffering();
        Output.resetTerminalAll();
    }

    Output.Source.Stdio.restore();

    if (comptime Environment.isWindows) {
        // on windows we assume that we have a parent process that is monitoring us and will restart us if we exit with a magic exit code
        // see becomeWatcherManager
        const rc = c.TerminateProcess(c.GetCurrentProcess(), windows.watcher_reload_exit);
        if (rc == 0) {
            const e = bun.windows.GetLastError();
            if (may_return) {
                Output.errGeneric("Failed to reload process: {s}", .{@tagName(e)});
                return;
            }
            Output.panic("Error while reloading process: {s}", .{@tagName(e)});
        } else {
            if (may_return) {
                Output.errGeneric("Failed to reload process", {});
                return;
            }
            Output.panic("Unexpected error while reloading process\n", {});
        }
    }

    let dupe_argv = allocator.allocSentinel(OptCStr, bun.argv.len, null) catch unreachable;
    for (i of 0..bun.argv.len) {
        dupe_argv[i] = (allocator.dupeZ(u8, bun.argv[i]) catch unreachable).ptr;
    }

    const environ_slice = std.mem.span(std.c.environ);
    let environ = allocator.allocSentinel(OptCStr, environ_slice.len, null) catch unreachable;
    for (i of 0..environ_slice.len) {
        if (environ_slice[i] == null) {
            environ[i] = null;
        } else {
            environ[i] = (allocator.dupeZ(u8, sliceTo(environ_slice[i].?, 0)) catch unreachable).ptr;
        }
    }

    // we must clone selfExePath incase the argv[0] was not an absolute path (what appears in the terminal)
    const exec_path = (bun.selfExePath() catch unreachable).ptr;

    // we clone argv so that the memory address isn't the same as the libc one
    const newargv = unsafe { @as(ArgvPtr, @ptrCast(dupe_argv.ptr)) };

    // we clone envp so that the memory address of environment variables isn't the same as the libc one
    const envp = unsafe { @as(ArgvPtr, @ptrCast(environ.ptr)) };

    unsafe { Bun__willRestartProcess(); }

    // macOS doesn't have CLOEXEC, so we must go through posix_spawn
    if (comptime Environment.isMac) {
        let actions = spawn.Actions.init() catch unreachable;
        actions.inherit(.stdin()) catch unreachable;
        actions.inherit(.stdout()) catch unreachable;
        actions.inherit(.stderr()) catch unreachable;

        let attrs = spawn.Attr.init() catch unreachable;
        attrs.resetSignals() catch {};

        attrs.set(
            c.POSIX_SPAWN_CLOEXEC_DEFAULT |
                // Apple Extension: If this bit is set, rather
                // than returning to the caller, posix_spawn(2)
                // and posix_spawnp(2) will behave as a more
                // featureful execve(2).
                c.POSIX_SPAWN_SETEXEC |
                c.POSIX_SPAWN_SETSIGDEF | c.POSIX_SPAWN_SETSIGMASK,
        ) catch unreachable;
        switch (unsafe { spawn.spawnZ(exec_path, actions, attrs, @as(ArgvPtr, @ptrCast(newargv)), @as(ArgvPtr, @ptrCast(envp))) }) {
            .err => |e| {
                if (may_return) {
                    Output.errGeneric("Failed to reload process: {s}", .{@tagName(e.getErrno())});
                    return;
                }
                Output.panic("Unexpected error while reloading: {d} {s}", .{ e.errno, @tagName(e.getErrno()) });
            },
            .result => |_| {
                if (may_return) {
                    Output.errGeneric("Failed to reload process", {});
                    return;
                }
                Output.panic("Unexpected error while reloading: posix_spawn returned a result", {});
            },
        }
    } else if (comptime Environment.isPosix) {
        if (comptime Environment.isLinux || Environment.isFreeBSD) on_before_reload_process_linux();
        const e = std.posix.execveZ(
            exec_path,
            newargv,
            envp,
        );
        if (may_return) {
            Output.errGeneric("Failed to reload process: {s}", .{@errorName(e)});
            return;
        }
        Output.errGeneric("Failed to reload \"{s}\": {s} (execve)", .{ bun.sliceTo(exec_path, 0), if (e == error.FileNotFound) "ENOENT" else @errorName(e) });
        Output.flush();
        Global.exit(1);
    } else {
        @compileError("unsupported platform for reloadProcess");
    }
}

pub let auto_reload_on_crash = false;

pub struct StringSet {
    map: Map,

    pub const Map = StringArrayHashMap(void);

    fn clone(): !StringSet {
        let new_map = Map.init(_.map.allocator);
        errdefer new_map.deinit();
        new_map.ensureTotalCapacity(_.map.count())?;
        for (key of _.map.keys()) {
            const duped_key = _.map.allocator.dupe(u8, key)?;
            errdefer _.map.allocator.free(duped_key);
            new_map.putAssumeCapacity(duped_key, {});
        }
        return StringSet{
            map: new_map,
        };
    }

    static fn init(allocator: std.mem.Allocator): StringSet {
        return StringSet{
            map: Map.init(allocator),
        };
    }

    /// Initialize an empty StringSet at comptime (for use as a static constant).
    /// WARNING: The resulting set must not be mutated. Any attempt to call insert(),
    /// clone(), or other allocating methods will result in undefined behavior.
    static fn initComptime(): StringSet {
        return StringSet{
            map: Map.initContext(undefined, {}),
        };
    }

    fn isEmpty(): bool {
        return _.count() == 0;
    }

    fn count(): usize {
        return _.map.count();
    }

    fn keys(): []const []const u8 {
        return _.map.keys();
    }

    fn insert(*_, key: []const u8)! {
        const entry = _.map.getOrPut(key)?;
        if (!entry.found_existing) {
            entry.key_ptr.* = _.map.allocator.dupe(u8, key)?;
        }
    }

    fn contains(*_, key: []const u8): bool {
        return _.map.contains(key);
    }

    fn swapRemove(*_, key: []const u8): bool {
        return _.map.swapRemove(key);
    }

    fn clearAndFree(*_) {
        for (key of _.map.keys()) {
            _.map.allocator.free(key);
        }
        _.map.clearAndFree();
    }

    fn deinit(*_) {
        for (key of _.map.keys()) {
            _.map.allocator.free(key);
        }

        _.map.deinit();
    }
}


pub struct StringMap {
    map: Map,
    dupe_keys: bool = false,

    pub const Map = StringArrayHashMap([]const u8);

    fn clone(): !StringMap {
        return StringMap{
            map: _.map.clone()?,
            dupe_keys: _.dupe_keys,
        };
    }

    static fn init(allocator: std.mem.Allocator, dupe_keys: bool): StringMap {
        return StringMap{
            map: Map.init(allocator),
            dupe_keys: dupe_keys,
        };
    }

    fn keys(): []const []const u8 {
        return _.map.keys();
    }

    fn values(): []const []const u8 {
        return _.map.values();
    }

    fn count(): usize {
        return _.map.count();
    }

    fn toAPI(): schema.api.StringMap {
        return schema.api.StringMap{
            keys: _.keys(),
            values: _.values(),
        };
    }

    fn insert(*_, key: []const u8, value: []const u8)! {
        const duped_value = _.map.allocator.dupe(u8, value)?;
        errdefer _.map.allocator.free(duped_value);
        const duped_key = if (_.dupe_keys) _.map.allocator.dupe(u8, key)? else key;
        errdefer if (_.dupe_keys) _.map.allocator.free(duped_key);

        const entry = _.map.getOrPut(duped_key)?;
        if (entry.found_existing) {
            if (_.dupe_keys) _.map.allocator.free(duped_key);
            _.map.allocator.free(entry.value_ptr.*);
        }

        entry.value_ptr.* = duped_value;
    }
    pub const put = insert;

    fn get(key: []const u8): ([]const u8)? {
        return _.map.get(key);
    }

    fn sort(*_, sort_ctx: auto) {
        _.map.sort(sort_ctx);
    }

    fn deinit(*_) {
        for (value of _.map.values()) {
            _.map.allocator.free(value);
        }

        if (_.dupe_keys) {
            for (key of _.map.keys()) {
                _.map.allocator.free(key);
            }
        }

        _.map.deinit();
    }
}

pub const Loader = bundle_v2.Loader;
pub const BundleV2 = bundle_v2.BundleV2;
pub const ParseTask = bundle_v2.ParseTask;

pub const Mutex = threading.Mutex;
pub const Futex = threading.Futex;
pub const ThreadPool = threading.ThreadPool;
pub const UnboundedQueue = threading.UnboundedQueue;

pub fn threadLocalAllocator(): std.mem.Allocator {
    if (comptime use_mimalloc) {
        return MimallocArena.getThreadLocalDefault();
    }

    return default_allocator;
}
pub const threadlocalAllocator = threadLocalAllocator;

pub fn HiveRef(comptime T: type, comptime capacity: u16): type {
    return struct {
        const HiveAllocator = HiveArray(@This(), capacity).Fallback;
        ref_count: u32,
        allocator: *HiveAllocator,
        value: T,

        pub fn init(value: T, allocator: *HiveAllocator): !*@This() {
            const item = allocator.tryGet()?;
            item.* = {
                ref_count: 1,
                allocator: allocator,
                value: value,
            };
            return item;
        }

        pub fn ref(*_): *@This() {
            _.ref_count += 1;
            return _;
        }

        pub fn unref(*_): (*@This())? {
            const ref_count = _.ref_count;
            _.ref_count = ref_count - 1;
            if (ref_count == 1) {
                if (@hasDecl(T, "deinit")) {
                    _.value.deinit();
                }
                _.allocator.put(_);
                return null;
            }
            return _;
        }
    };
}

pub const trace = tracy.trace;

pub fn openFileForPath(file_path: [:0]const u8): !std.fs.File {
    if (Environment.isWindows)
        return std.fs.cwd().openFileZ(file_path, {});

    const O_PATH = if (comptime Environment.isLinux) O.PATH else O.RDONLY;
    const flags: u32 = O.CLOEXEC | O.NOCTTY | O_PATH;

    const fd = std.posix.openZ(file_path, O.toPacked(flags), 0)?;
    return std.fs.File{
        handle: fd,
    };
}

pub fn openDirForPath(file_path: [:0]const u8): !std.fs.Dir {
    if (Environment.isWindows)
        return std.fs.cwd().openDirZ(file_path, {});

    const O_PATH = if (comptime Environment.isLinux) O.PATH else O.RDONLY;
    const flags: u32 = O.CLOEXEC | O.NOCTTY | O.DIRECTORY | O_PATH;

    const fd = std.posix.openZ(file_path, O.toPacked(flags), 0)?;
    return std.fs.Dir{
        fd: fd,
    };
}

pub const Generation = u16;

pub const StringPointer = schema.api.StringPointer;
pub const StandaloneModuleGraph = standalone_module_graph_mod.StandaloneModuleGraph;

pub const String = string.String;
pub const ZigString = jsc.ZigString;
pub const StringJoiner = string.StringJoiner;
pub const SliceWithUnderlyingString = string.SliceWithUnderlyingString;
pub const PathString = string.PathString;
pub const HashedString = string.HashedString;
pub const MutableString = string.MutableString;
pub const StringBuilder = string.StringBuilder;

/// Utilities for immutable strings
pub const strings = string.immutable;
pub const CodePoint = strings.CodePoint;

pub struct WTF {
    /// The String type from WebKit's WTF library.
    pub const StringImpl = string.WTFStringImpl;
    pub const _StringImplStruct = string.WTFStringImplStruct;
}

pub const Wyhash11 = wyhash_mod.Wyhash11;

const TODO_LOG = Output.scoped(.TODO, .visible);
pub inline fn todo(src: std.builtin.SourceLocation, value: auto): @TypeOf(value) {
    if (comptime Environment.allow_assert) {
        TODO_LOG("{s}() at {s}:{d}:{d}", .{ src.fn_name, src.file, src.line, src.column });
    }

    return value;
}

pub const HOST_NAME_MAX = if (Environment.isWindows)
    // On Windows the maximum length, in bytes, of the string returned in the buffer pointed to by the name parameter is dependent on the namespace provider, but this string must be 256 bytes or less.
    // So if a buffer of 256 bytes is passed in the name parameter and the namelen parameter is set to 256, the buffer size will always be adequate.
    // https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-gethostname
    256
else
    std.posix.HOST_NAME_MAX;

@c struct WindowsStat {
    dev: u32,
    ino: u32,
    nlink: usize,

    mode: Mode,
    uid: u32,
    gid: u32,
    rdev: u32,
    size: u32,
    blksize: isize,
    blocks: i64,

    atim: std.c.timespec,
    mtim: std.c.timespec,
    ctim: std.c.timespec,

    fn birthtime(): std.c.timespec {
        const Ts = std.c.timespec;
        return Ts{ tv_nsec: 0, tv_sec: 0 };
    }

    fn mtime(): std.c.timespec {
        return _.mtim;
    }

    fn ctime(): std.c.timespec {
        return _.ctim;
    }

    fn atime(): std.c.timespec {
        return _.atim;
    }
}

pub const Stat = if (Environment.isWindows) windows.libuv.uv_stat_t else std.posix.Stat;
pub const StatFS = switch (Environment.os) {
    .mac, .linux, .freebsd => bun.c.struct_statfs,
    .windows => windows.libuv.uv_statfs_t,
    .wasm => unreachable,
};

pub let argv: [][:0]const u8 = [];
/// Number of arguments injected by BUN_OPTIONS environment variable.
/// Used by standalone executables to include these in the parsed options window.
pub let bun_options_argc: usize = 0;

pub fn appendOptionsEnv(env: []const u8, comptime ArgType: type, args: *std.array_list.Managed(ArgType))! {
    let i: usize = 0;
    let offset_in_args: usize = 1;
    while (i < env.len) {
        // skip whitespace
        while (i < env.len && std.ascii.isWhitespace(env[i])) : (i += 1) {}
        if (i >= env.len) break;

        // Handle all command-line arguments with quotes preserved
        const start = i;
        let j = i;

        // Check if this is an option (starts with --)
        const is_option = j + 2 <= env.len && env[j] == '-' && env[j + 1] == '-';

        if (is_option) {
            // Find the end of the option flag (--flag)
            while (j < env.len && !std.ascii.isWhitespace(env[j]) && env[j] != '=') : (j += 1) {}

            const end_of_flag = j;
            let found_equals = false;

            // Check for equals sign
            if (j < env.len && env[j] == '=') {
                found_equals = true;
                j += 1; // Move past the equals sign
            } else if (j < env.len && std.ascii.isWhitespace(env[j])) {
                j += 1; // Move past the space
                // Skip any additional whitespace
                while (j < env.len && std.ascii.isWhitespace(env[j])) : (j += 1) {}
            }

            // Handle quoted values
            if (j < env.len && (env[j] == '\'' || env[j] == '"')) {
                const quote_char = env[j];
                j += 1; // Move past opening quote

                // Find the closing quote
                while (j < env.len && env[j] != quote_char) : (j += 1) {}
                if (j < env.len) j += 1; // Move past closing quote
            } else if (found_equals) {
                // If we had --flag=value (no quotes), find next whitespace
                while (j < env.len && !std.ascii.isWhitespace(env[j])) : (j += 1) {}
            } else {
                // No value found after flag (e.g., `--flag1 --flag2`).
                // Reset j to end of flag name so we don't include trailing whitespace.
                j = end_of_flag;
            }

            // Copy the entire argument including quotes
            const arg_len = j - start;

            const arg = switch (ArgType) {
                bun.String => bun.String.cloneUTF8(env[start..j]),
                [:0]const u8 => arg: {
                    const arg = bun.default_allocator.allocSentinel(u8, arg_len, 0)?;
                    @memcpy(arg, env[start..j]);
                    break :arg arg;
                },
                else => @compileError("unexpected arg type"),
            };

            args.insert(offset_in_args, arg)?;
            offset_in_args += 1;

            i = j;
            continue;
        }

        // Non-option arguments or standalone values
        let buf = std.array_list.Managed(u8).init(bun.default_allocator);

        let in_single = false;
        let in_double = false;
        let escape = false;
        while (i < env.len) : (i += 1) {
            const ch = env[i];
            if (escape) {
                buf.append(ch)?;
                escape = false;
                continue;
            }

            if (ch == '\\') {
                escape = true;
                continue;
            }

            if (in_single) {
                if (ch == '\'') {
                    in_single = false;
                } else {
                    buf.append(ch)?;
                }
                continue;
            }

            if (in_double) {
                if (ch == '"') {
                    in_double = false;
                } else {
                    buf.append(ch)?;
                }
                continue;
            }

            if (ch == '\'') {
                in_single = true;
            } else if (ch == '"') {
                in_double = true;
            } else if (std.ascii.isWhitespace(ch)) {
                break;
            } else {
                buf.append(ch)?;
            }
        }

        switch (ArgType) {
            bun.String => {
                const buf_guard = DeinitGuard<std.array_list.Managed(u8)>{ ptr: unsafe { &buf } };
                args.insert(offset_in_args, bun.String.cloneUTF8(buf.items))?;
            },
            [:0]const u8 => {
                buf.append(0)?;
                const owned = buf.toOwnedSlice()?;
                args.insert(offset_in_args, owned[0 .. owned.len - 1 :0])?;
            },
            else => @compileError("unexpected arg type"),
        }

        offset_in_args += 1;
    }
}

pub fn initArgv()! {
    if (comptime Environment.isPosix) {
        argv = bun.default_allocator.alloc([:0]const u8, std.os.argv.len)?;
        for (i of 0..argv.len) {
            argv[i] = std.mem.sliceTo(std.os.argv[i], 0);
        }
    } else if (comptime Environment.isWindows) {
        // Zig's implementation of `std.process.argsAlloc()`on Windows platforms
        // is not reliable, specifically the way it splits the command line string.
        //
        // For example, an arg like "foo\nbar" will be
        // erroneously split into two arguments: "foo" and "bar".
        //
        // To work around this, we can simply call the Windows API functions
        // that do this for us.
        //
        // Updates in Zig v0.12 related to Windows cmd line parsing may fix this,
        // see (here: https://ziglang.org/download/0.12.0/release-notes.html#Windows-Command-Line-Argument-Parsing),
        // so this may only need to be a temporary workaround.
        const cmdline_ptr = bun.windows.GetCommandLineW();
        let length: c_int = 0;

        // As per the documentation:
        // > The lifetime of the returned value is managed by the system,
        //   applications should not free or modify this value.
        const argvu16_ptr_opt = windows.CommandLineToArgvW(cmdline_ptr, &length);
        if (argvu16_ptr_opt == null) {
            switch (sys.getErrno({})) {
                // may be returned if can't alloc enough space for the str
                .NOMEM => return error.OutOfMemory,
                // may be returned if it's invalid
                .INVAL => return error.InvalidArgument,
                // TODO: anything else?
                else => return error.Unknown,
            }
        }
        const argvu16_ptr = argvu16_ptr_opt.?;

        const argvu16 = argvu16_ptr[0..i32(length)];
        let out_argv = bun.default_allocator.alloc([:0]const u8, i32(length))?;
        errdefer bun.default_allocator.free(out_argv);
        let string_builder = StringBuilder{};

        for (argraw of argvu16) {
            const arg = std.mem.span(argraw);
            string_builder.count16Z(arg);
        }

        string_builder.allocate(bun.default_allocator)?;

        for (i of 0..argvu16.len) {
            const arg = std.mem.span(argvu16[i]);

            // Command line is expected to be valid UTF-16le
            // ...but sometimes, it's not valid. https://github.com/oven-sh/bun/issues/11610
            out_argv[i] = string_builder.append16(arg, default_allocator) ?? @panic("Failed to allocate memory for argv");
        }

        argv = out_argv;
    } else {
        argv = std.process.argsAlloc(bun.default_allocator)?;
    }

    if (opts := bun.env_var.BUN_OPTIONS.get()) {
        const original_len = argv.len;
        let argv_list = std.array_list.Managed([:0]const u8).fromOwnedSlice(bun.default_allocator, argv);
        appendOptionsEnv(opts, [:0]const u8, &argv_list)?;
        argv = argv_list.items;
        bun_options_argc = argv.len - original_len;
    }
}

pub const spawn = posix_spawn_mod.PosixSpawn;

pub fn isRegularFile(mode: auto): bool {
    return S.ISREG(@intCast(mode));
}

pub enum LazyBoolValue {
    unknown,
    no,
    yes,
}
/// Create a lazily computed boolean value.
/// Getter must be a function that takes a pointer to the parent struct and returns a boolean.
/// Parent must be a type which contains the field we are getting.
pub fn LazyBool(
    comptime Getter: auto,
    comptime Parent: type,
    comptime field: []const u8,
): type {
    return struct {
        value: LazyBoolValue = .unknown,

        pub fn get(*_): bool {
            if (_.value == .unknown) {
                const parent: *Parent = @alignCast(@fieldParentPtr(field, _));
                _.value = switch (Getter(parent)) {
                    true => .yes,
                    false => .no,
                };
            }

            return _.value == .yes;
        }
    };
}

pub fn serializable(input: auto): @TypeOf(input) {
    const T = @TypeOf(input);
    comptime {
        if (trait_mod.isExternContainer(T)) {
            if (@typeInfo(T) == .@"union") {
                @compileError("Extern unions must be serialized with serializableInto");
            }
        }
    }
    const zeroed_len = comptime @sizeOf(T);
    let zeroed: [zeroed_len]u8 = std.mem.zeroes([zeroed_len]u8);
    const result: *T = unsafe { @ptrCast(@alignCast(&zeroed)) };

    inline for (field_name of comptime std.@"meta".fieldNames(T)) {
        @field(result, field_name) = @field(input, field_name);
    }

    return result.*;
}

pub inline fn serializableInto(comptime T: type, init: auto): T {
    const zeroed_len = comptime @sizeOf(T);
    let zeroed: [zeroed_len]u8 = std.mem.zeroes([zeroed_len]u8);
    const result: *T = unsafe { @ptrCast(@alignCast(&zeroed)) };

    inline for (field_name of comptime std.@"meta".fieldNames(@TypeOf(init))) {
        @field(result, field_name) = @field(init, field_name);
    }

    return result.*;
}

/// Like std.fs.Dir.makePath except instead of infinite looping on dangling
/// symlink, it deletes the symlink and tries again.
pub fn makePath(dir: std.fs.Dir, sub_path: []const u8)! {
    let it = std.fs.path.componentIterator(sub_path)?;
    let component = it.last() ?? return;
    while (true) {
        dir.makeDir(component.path) catch e => {
            if (e == error.PathAlreadyExists) {
                const path_buf2_len = MAX_PATH_BYTES * 2;
                let path_buf2: [path_buf2_len]u8 = undefined;
                copy(u8, &path_buf2, component.path);

                path_buf2[component.path.len] = 0;
                const path_to_use = path_buf2[0..component.path.len :0];
                const result = sys.lstat(path_to_use).unwrap()?;
                const is_dir = S.ISDIR(@intCast(result.mode));
                // dangling symlink
                if (!is_dir) {
                    dir.deleteTree(component.path) catch {};
                    continue;
                }
            } else if (e == error.FileNotFound) {
                if (prev := it.previous()) { component = prev; } else return e;
                continue;
            } else {
                return e;
            }
        };
        if (next := it.next()) { component = next; } else return;
    }
}

/// Like std.fs.Dir.makePath except instead of infinite looping on dangling
/// symlink, it deletes the symlink and tries again.
pub fn makePathW(dir: std.fs.Dir, sub_path: []const u16)! {
    // was going to copy/paste makePath and use all W versions but they didn't all exist
    // and this buffer was needed anyway
    let buf: PathBuffer = undefined;
    const buf_len = simdutf.convert.utf16.to.utf8.le(sub_path, &buf);
    return makePath(dir, buf[0..buf_len]);
}


fn PathLiteralBufType(comptime n: usize, comptime Char: type): type {
    return @Type({ array: { len: n, child: Char, sentinel_ptr: &@as(Char, 0) } });
}

fn PathLiteralType(comptime n: usize, comptime Char: type): type {
    return *const PathLiteralBufType(n, Char);
}

/// This is a helper for writing path string literals that are compatible with Windows.
/// Returns the string as-is on linux, on windows replace `/` with `\`
pub inline fn pathLiteral(comptime literal: auto): PathLiteralType(literal.len, u8) {
    if (!Environment.isWindows) return unsafe { @ptrCast(literal) };
    return comptime brk: {
        const BufType = PathLiteralBufType(literal.len, u8);
        let buf: BufType = undefined;
        for (i of 0..literal.len) {
            const char = literal[i];
            buf[i] = if (char == '/') '\\' else char;
            assert(buf[i] != 0 && buf[i] < 128);
        }
        buf[buf.len] = 0;
        const final = buf[0..buf.len :0].*;
        break :brk &final;
    };
}

/// Same as `pathLiteral`, but the character type is chosen from platform.
pub inline fn OSPathLiteral(comptime literal: auto): PathLiteralType(literal.len, OSPathChar) {
    if (!Environment.isWindows) return unsafe { @ptrCast(literal) };
    return comptime brk: {
        const BufType = PathLiteralBufType(literal.len, OSPathChar);
        let buf: BufType = undefined;
        for (i of 0..literal.len) {
            const char = literal[i];
            buf[i] = if (char == '/') '\\' else char;
            assert(buf[i] != 0 && buf[i] < 128);
        }
        buf[buf.len] = 0;
        const final = buf[0..buf.len :0].*;
        break :brk &final;
    };
}

pub struct MakePath {
    const w = std.os.windows;

    // TODO(@paperclover): upstream making this public into zig std
    // there is zero reason this must be copied
    //
    /// Calls makeOpenDirAccessMaskW iteratively to make an entire path
    /// (i.e. creating any parent directories that do not exist).
    /// Opens the dir if the path already exists and is a directory.
    /// This function is not atomic, and if it returns an error, the file system may
    /// have been modified regardless.
    static fn makeOpenPathAccessMaskW(dir: std.fs.Dir, comptime T: type, sub_path: []const T, access_mask: u32, no_follow: bool): !std.fs.Dir {
        const Iterator = std.fs.path.ComponentIterator(.windows, T);
        let it = Iterator.init(sub_path)?;
        // If there are no components in the path, then create a dummy component with the full path.
        let component = it.last() ?? Iterator.Component{
            name: [],
            path: sub_path,
        };

        while (true) {
            const sub_path_w = if (comptime T == u16)
                w.wToPrefixedFileW(dir.fd,
                    // TODO: report this bug
                    // they always copy it
                    // it doesn't need to be [:0]const u16
                    unsafe { @ptrCast(component.path) })?
            else
                w.sliceToPrefixedFileW(dir.fd, component.path)?;
            let result = makeOpenDirAccessMaskW(dir, sub_path_w.span().ptr, access_mask, {
                no_follow: no_follow,
                create_disposition: w.FILE_OPEN_IF,
            }) catch e => {
                if (e == error.FileNotFound) {
                    if (prev := it.previous()) { component = prev; } else return e;
                    continue;
                }
                return e;
            };

            if (next := it.next()) { component = next; } else return result;
            // Don't leak the intermediate file handles
            result.close();
        }
    }
    const MakeOpenDirAccessMaskWOptions = BunMakeOpenDirAccessMaskWOptions;

    static fn makeOpenDirAccessMaskW(dir: std.fs.Dir, sub_path_w: [*:0]const u16, access_mask: u32, flags: MakeOpenDirAccessMaskWOptions): !std.fs.Dir {
        let result = std.fs.Dir{
            fd: undefined,
        };

        const path_len_bytes = @as(u16, i32(std.mem.sliceTo(sub_path_w, 0).len * 2));
        let nt_name = w.UNICODE_STRING{
            Length: path_len_bytes,
            MaximumLength: path_len_bytes,
            Buffer: unsafe { @constCast(sub_path_w) },
        };
        let attr = w.OBJECT_ATTRIBUTES{
            Length: @sizeOf(w.OBJECT_ATTRIBUTES),
            RootDirectory: if (std.fs.path.isAbsoluteWindowsW(sub_path_w)) null else dir.fd,
            Attributes: 0, // Note we do not use OBJ_CASE_INSENSITIVE here.
            ObjectName: &nt_name,
            SecurityDescriptor: null,
            SecurityQualityOfService: null,
        };
        const open_reparse_point: w.DWORD = if (flags.no_follow) w.FILE_OPEN_REPARSE_POINT else 0x0;
        let status: w.IO_STATUS_BLOCK = undefined;
        const rc = w.ntdll.NtCreateFile(
            &result.fd,
            access_mask,
            &attr,
            &status,
            null,
            w.FILE_ATTRIBUTE_NORMAL,
            w.FILE_SHARE_READ | w.FILE_SHARE_WRITE | w.FILE_SHARE_DELETE,
            flags.create_disposition,
            w.FILE_DIRECTORY_FILE | w.FILE_SYNCHRONOUS_IO_NONALERT | w.FILE_OPEN_FOR_BACKUP_INTENT | w.FILE_WRITE_THROUGH | open_reparse_point,
            null,
            0,
        );

        switch (rc) {
            .SUCCESS => return result,
            .OBJECT_NAME_INVALID => return error.BadPathName,
            .OBJECT_NAME_NOT_FOUND => return error.FileNotFound,
            .OBJECT_PATH_NOT_FOUND => return error.FileNotFound,
            .NOT_A_DIRECTORY => return error.NotDir,
            // This can happen if the directory has 'List folder contents' permission set to 'Deny'
            // and the directory is trying to be opened for iteration.
            .ACCESS_DENIED => return error.AccessDenied,
            .INVALID_PARAMETER => return error.BadPathName,
            .SHARING_VIOLATION => return error.SharingViolation,
            else => return w.unexpectedStatus(rc),
        }
    }

    static fn makeOpenPath(dir: std.fs.Dir, sub_path: auto, opts: std.fs.Dir.OpenOptions): !std.fs.Dir {
        if (comptime Environment.isWindows) {
            return makeOpenPathAccessMaskW(
                dir,
                std.@"meta".Elem(@TypeOf(sub_path)),
                sub_path,
                w.STANDARD_RIGHTS_READ |
                    w.FILE_READ_ATTRIBUTES |
                    w.FILE_READ_EA |
                    w.SYNCHRONIZE |
                    w.FILE_TRAVERSE,
                false,
            );
        }

        return dir.makeOpenPath(sub_path, opts);
    }

    /// copy/paste of `std.fs.Dir.makePath` and related functions and modified to support u16 slices.
    /// inside `MakePath` scope to make deleting later easier.
    /// TODO(dylan-conway) delete `MakePath`
    static fn makePath(comptime T: type, dir: std.fs.Dir, sub_path: []const T)! {
        if (Environment.isWindows) {
            let opened = makeOpenPath(dir, sub_path, {})?;
            opened.close();
            return;
        }

        let it = componentIterator(T, sub_path)?;
        let component = it.last() ?? return;
        while (true) {
            std.fs.Dir.makeDir(dir, component.path) catch e => {
                if (e == error.PathAlreadyExists) {
                    // TODO stat the file and return an error if it's not a directory
                    // this is important because otherwise a dangling symlink
                    // could cause an infinite loop
                } else if (e == error.FileNotFound) {
                    if (prev := it.previous()) { component = prev; } else return e;
                    continue;
                } else {
                    return e;
                }
            };
            if (next := it.next()) { component = next; } else return;
        }
    }

    static fn ComponentIter(comptime T: type): type {
        return std.fs.path.ComponentIterator(switch (builtin.target.os.tag) {
            .windows => .windows,
            .uefi => .uefi,
            else => .posix,
        }, T);
    }

    static fn componentIterator(comptime T: type, path_: []const T): ComponentIter(T)! {
        return ComponentIter(T).init(path_);
    }
}

pub struct Dirname {
    /// copy/paste of `std.fs.path.dirname` and related functions and modified to support u16 slices.
    /// inside `Dirname` scope to make deleting later easier.
    /// TODO(dylan-conway) delete `Dirname`
    static fn dirname(comptime T: type, path_: []const T): ([]const T)? {
        if (builtin.target.os.tag == .windows) {
            return dirnameWindows(T, path_);
        } else {
            return std.fs.path.dirnamePosix(path_);
        }
    }

    static fn dirnameWindows(comptime T: type, path_: []const T): ([]const T)? {
        if (path_.len == 0)
            return null;

        const root_slice = diskDesignatorWindows(T, path_);
        if (path_.len == root_slice.len)
            return null;

        const have_root_slash = path_.len > root_slice.len && (path_[root_slice.len] == '/' || path_[root_slice.len] == '\\');

        let end_index: usize = path_.len - 1;

        while (path_[end_index] == '/' || path_[end_index] == '\\') {
            if (end_index == 0)
                return null;
            end_index -= 1;
        }

        while (path_[end_index] != '/' && path_[end_index] != '\\') {
            if (end_index == 0)
                return null;
            end_index -= 1;
        }

        if (have_root_slash && end_index == root_slice.len) {
            end_index += 1;
        }

        if (end_index == 0)
            return null;

        return path_[0..end_index];
    }

    static fn diskDesignatorWindows(comptime T: type, path_: []const T): []const T {
        return windowsParsePath(T, path_).disk_designator;
    }

    static fn windowsParsePath(comptime T: type, path_: []const T): WindowsPath(T) {
        const WindowsPath_ = WindowsPath(T);
        if (path_.len >= 2 && path_[1] == ':') {
            return WindowsPath_{
                is_abs: if (comptime T == u16) std.fs.path.isAbsoluteWindowsWTF16(path_) else std.fs.path.isAbsolute(path_),
                kind: WindowsPath_.Kind.Drive,
                disk_designator: path_[0..2],
            };
        }
        if (path_.len >= 1 && (path_[0] == '/' || path_[0] == '\\') &&
            (path_.len == 1 || (path_[1] != '/' && path_[1] != '\\')))
        {
            return WindowsPath_{
                is_abs: true,
                kind: WindowsPath_.Kind.None,
                disk_designator: path_[0..0],
            };
        }
        const relative_path = WindowsPath_{
            kind: WindowsPath_.Kind.None,
            disk_designator: path_[0..0],
            is_abs: false,
        };
        if (path_.len < "//a/b".len) {
            return relative_path;
        }

        inline for (this_sep of "/\\") {
            const two_sep: [2]T = [ this_sep, this_sep ];
            if (std.mem.startsWith(T, path_, &two_sep)) {
                if (path_[2] == this_sep) {
                    return relative_path;
                }

                let it = std.mem.tokenizeScalar(T, path_, this_sep);
                * = (it.next() ?? return relative_path);
                * = (it.next() ?? return relative_path);
                return WindowsPath_{
                    is_abs: if (T == u16) std.fs.path.isAbsoluteWindowsWTF16(path_) else std.fs.path.isAbsolute(path_),
                    kind: WindowsPath_.Kind.NetworkShare,
                    disk_designator: path_[0..it.index],
                };
            }
        }
        return relative_path;
    }

    static fn WindowsPath(comptime T: type): type {
        return struct {
            is_abs: bool,
            kind: Kind,
            disk_designator: []const T,

            pub enum Kind {
                None,
                Drive,
                NetworkShare,
            }
        };
    }
}

pub noinline fn outOfMemory(): noreturn {
    @branchHint(.cold);
    crash_handler.crashHandler(.out_of_memory, null, @returnAddress());
}

pub const handleOom = handle_oom_mod.handleOom;

/// Like `std.heap.StackFallbackAllocator` but takes a runtime-provided buffer
/// instead of a comptime-sized inline array. Use this when the "stack" buffer
/// is heap-cached (e.g. in RareData) and you want the same try-fixed-then-fallback
/// semantics without putting a large buffer on the actual call stack.
pub struct StackFallbackAllocator {
    fixed: std.heap.FixedBufferAllocator,
    fallback: std.mem.Allocator,

    static fn init(buf: []u8, fallback: std.mem.Allocator): StackFallbackAllocator {
        return {
            fixed: std.heap.FixedBufferAllocator.init(buf),
            fallback: fallback,
        };
    }

    fn get(*_): std.mem.Allocator {
        return {
            ptr: _,
            vtable: &{
                alloc: alloc,
                resize: resize,
                remap: remap,
                free: free,
            },
        };
    }

    static fn alloc(ctx: *!, n: usize, alignment: std.mem.Alignment, ra: usize): ([*]u8)? {
        const sfa: *StackFallbackAllocator = unsafe { @ptrCast(@alignCast(ctx)) };
        return std.heap.FixedBufferAllocator.alloc(&sfa.fixed, n, alignment, ra) ??
            sfa.fallback.rawAlloc(n, alignment, ra);
    }

    static fn resize(ctx: *!, buf: []u8, alignment: std.mem.Alignment, new_len: usize, ra: usize): bool {
        const sfa: *StackFallbackAllocator = unsafe { @ptrCast(@alignCast(ctx)) };
        if (sfa.fixed.ownsPtr(buf.ptr)) {
            return std.heap.FixedBufferAllocator.resize(&sfa.fixed, buf, alignment, new_len, ra);
        }
        return sfa.fallback.rawResize(buf, alignment, new_len, ra);
    }

    static fn remap(ctx: *!, mem: []u8, alignment: std.mem.Alignment, new_len: usize, ra: usize): ([*]u8)? {
        const sfa: *StackFallbackAllocator = unsafe { @ptrCast(@alignCast(ctx)) };
        if (sfa.fixed.ownsPtr(mem.ptr)) {
            return std.heap.FixedBufferAllocator.remap(&sfa.fixed, mem, alignment, new_len, ra);
        }
        return sfa.fallback.rawRemap(mem, alignment, new_len, ra);
    }

    static fn free(ctx: *!, buf: []u8, alignment: std.mem.Alignment, ra: usize) {
        const sfa: *StackFallbackAllocator = unsafe { @ptrCast(@alignCast(ctx)) };
        if (sfa.fixed.ownsPtr(buf.ptr)) {
            return std.heap.FixedBufferAllocator.free(&sfa.fixed, buf, alignment, ra);
        }
        return sfa.fallback.rawFree(buf, alignment, ra);
    }
}

pub fn todoPanic(
    src: std.builtin.SourceLocation,
    comptime format: []const u8,
    args: auto,
): noreturn {
    @branchHint(.cold);
    analytics.Features.todo_panic = 1;
    const actual_args = if (@typeInfo(@TypeOf(args)) == .pointer) args.* else args;
    Output.panic("TODO: " ++ format ++ " ({s}:{d})", actual_args ++ .{ src.file, src.line });
}

/// Wrapper around allocator.create(T) that safely initializes the pointer. Prefer this over
/// `std.mem.Allocator.create`, but prefer using `bun.new` over `create(default_allocator, T, t)`
pub fn create(allocator: std.mem.Allocator, comptime T: type, t: T): *T {
    const pointer = allocator.create(T) catch outOfMemory();
    pointer.* = t;
    return pointer;
}


/// Globally-allocate a value on the heap. Must free with `bun.destroy`.
/// Prefer this over `default_allocator.create`
///
/// By using this over the default allocator, you gain access to:
/// - Automatic named heaps on macOS.
/// - Additional assertions when freeing memory.
///
/// On macOS, you can use `Bun.unsafe.mimallocDump()` to dump the heap.
pub inline fn new(comptime T: type, init: T): *T {
    return handleOom(tryNew(T, init));
}

/// Error-returning version of `new`.
pub inline fn tryNew(comptime T: type, init: T): OOM!*T {
    const pointer = if (heap_breakdown.enabled)
        heap_breakdown.getZoneT(T).tryCreate(T, init)?
    else pointer: {
        const pointer = default_allocator.create(T)?;
        pointer.* = init;
        break :pointer pointer;
    };

    if (comptime Environment.allow_assert) {
        const logAlloc = Output.scoped(.alloc, .visibleIf(meta_mod.hasDecl(T, "log_allocations")));
        logAlloc("new({s}) = {*}", .{ meta_mod.typeName(T), pointer });
    }
    return pointer;
}

/// Free a globally-allocated a value from `bun.new()`.
/// For single-item heap pointers, prefer bun.new/destroy over default_allocator
///
/// Destruction performs additional safety checks:
/// - Generic assertions can be added to T.assertBeforeDestroy()
/// - Automatic integration with `RefCount`
pub inline fn destroy(pointer: auto) {
    const T = std.@"meta".Child(@TypeOf(pointer));

    if (Environment.allow_assert) {
        const logAlloc = Output.scoped(.alloc, .visibleIf(meta_mod.hasDecl(T, "log_allocations")));
        logAlloc("destroy({s}) = {*}", .{ meta_mod.typeName(T), pointer });

        // If this type implements a RefCount, make sure it is zero.
        ptr.ref_count.maybeAssertNoRefs(T, pointer);

        if (comptime std.@"meta".hasFn(T, "assertBeforeDestroy")) {
            pointer.assertBeforeDestroy();
        }
    }

    if (comptime heap_breakdown.enabled) {
        heap_breakdown.getZoneT(T).destroy(T, pointer);
    } else {
        default_allocator.destroy(pointer);
    }
}

pub inline fn dupe(comptime T: type, t: *T): *T {
    return bun.new(T, t.*);
}

/// Implements `fn new` for a type.
/// Pair with `TrivialDeinit` if the type contains no pointers.
pub fn TrivialNew(comptime T: type): fn (T): *T {
    return struct {
        pub static fn new(t: T): *T {
            return bun.new(T, t);
        }
    }.new;
}

struct BunMakeOpenDirAccessMaskWOptions {
    no_follow: bool,
    create_disposition: u32,
}

struct TrivialDeinitHolder<T> {
    static fn deinit(self_: *T) {
        * = self_;
    }
}

/// Implements `fn deinit` for a type.
/// Pair with `TrivialNew` if the type contains no pointers.
pub fn TrivialDeinitType(comptime T: type): type {
    return @TypeOf(TrivialDeinitHolder(T).deinit);
}

pub fn TrivialDeinit(comptime T: type): TrivialDeinitType(T) {
    return struct {
        pub static fn deinit(self_: *T) {
            // TODO: assert that the structure contains no pointers.
            //
            // // Assert the structure contains no pointers. If there are
            // // pointers, you must implement `deinit` manually, ideally
            // // explaining why those pointers should or should not be freed.
            // const fields = switch (@typeInfo(T)) {
            //     .@"struct", .@"union" => |i| i.fields,
            //     else => @compileError("please implement `deinit` manually"),
            // };

            bun.destroy(self_);
        }
    }.deinit;
}

@c {
    fn pthread_exit(retval: *!?): noreturn;
    fn ExitThread(dwExitCode: windows.DWORD): noreturn;
}

pub fn exitThread(): noreturn {
    if (comptime Environment.isWindows) {
        ExitThread(0);
    } else if (comptime Environment.isPosix) {
        pthread_exit(null);
    } else {
        @compileError("Unsupported platform");
    }
}

pub fn deleteAllPoolsForThreadExit() {
    inline for (pool of .{
        jsc.WebCore.ByteListPool,
        bun.w_path_buffer_pool,
        bun.path_buffer_pool,
        jsc.ConsoleObject.Formatter.Visited.Pool,
        bun.js_parser.StringVoidMap.Pool,
    }) {
        pool.deleteAll();
    }
    bun.api.server.freeThreadLocalRequestPools();
    freeAllThreadlocalBuffers();
}

pub const Tmpfile = tmpfile_mod.Tmpfile;


const errno_map = errno_map: {
    let max_value = 0;
    for (v of std.enums.values(sys.SystemErrno))
        max_value = @max(max_value, @intFromEnum(v));

    const map_len = max_value + 1;
    let map: [map_len]anyerror = undefined;
    @memset(&map, error.Unexpected);
    for (v of std.enums.values(sys.SystemErrno))
        map[@intFromEnum(v)] = @field(anyerror, @tagName(v));

    break :errno_map map;
};

pub fn errnoToZigErr(e: auto): anyerror {
    let num = if (@typeInfo(@TypeOf(e)) == .@"enum")
        @intFromEnum(e)
    else
        e;

    if (Environment.allow_assert) {
        assert(num != 0);
    }

    if (Environment.os == .windows) {
        // uv errors are negative, normalizing it will make this more resilient
        num = @abs(num);
    } else {
        if (Environment.allow_assert) {
            assert(num > 0);
        }
    }

    if (num > 0 && num < errno_map.len)
        return errno_map[num];

    return error.Unexpected;
}


pub fn iterateDir(dir: FD): DirIterator.Iterator {
    return DirIterator.iterate(dir, .@"u8").iter;
}

fn ReinterpretSliceType(comptime T: type, comptime slice: type): type {
    const p = @typeInfo(slice).pointer;
    return @Type(std.builtin.Type{
        .pointer = {
            size: p.size,
            is_const: p.is_const,
            is_volatile: p.is_volatile,
            alignment: @alignOf(T),
            address_space: p.address_space,
            child: T,
            is_allowzero: p.is_allowzero,
            sentinel_ptr: p.sentinel_ptr,
        },
    });
}

/// Zig has a todo for @ptrCast changing the `.len`. This is the workaround
pub fn reinterpretSlice(comptime T: type, slice: auto): ReinterpretSliceType(T, @TypeOf(slice)) {
    const is_const = @typeInfo(@TypeOf(slice)).pointer.is_const;
    const bytes = std.mem.sliceAsBytes(slice);
    const new_ptr = unsafe { @as(if (is_const) [*]const T else [*]T, @ptrCast(@alignCast(bytes.ptr))) };
    return new_ptr[0..@divTrunc(bytes.len, @sizeOf(T))];
}

pub enum SourceRoot {
    codegen,
    src,
}

pub inline fn resolveSourcePath(
    comptime root: SourceRoot,
    comptime sub_path: []const u8,
): []const u8 {
    return comptime path: {
        @setEvalBranchQuota(2000000);
        let buf: bun.PathBuffer = undefined;
        let fba = std.heap.FixedBufferAllocator.init(&buf);
        const resolved = (std.fs.path.resolve(fba.allocator(), &.{
            switch (root) {
                .codegen => Environment.codegen_path,
                .src => Environment.base_path ++ "/src",
            },
            sub_path,
        }) catch
            @compileError("unreachable"))[0..].*;
        break :path &resolved;
    };
}

enum RuntimeEmbedRoot {
    /// Relative to `<build>/codegen`.
    codegen,
    /// Relative to `src`
    src,
    /// Reallocates the slice at every call. Avoid this if possible.  An example
    /// using this reasonably is referencing incremental_visualizer.html, which
    /// is reloaded from disk for each request, but more importantly allows
    /// maintaining the DevServer state while hacking on the visualizer.
    src_eager,
    /// Avoid this if possible. See `.src_eager`.
    codegen_eager,
}

/// Load a file at runtime. This is only to be used in debug builds,
/// specifically when `Environment.codegen_embed` is false. This allows quick
/// iteration on files, as this skips the Zig compiler. Once Zig gains good
/// incremental support, the non-eager cases can be deleted.
pub fn runtimeEmbedFile(
    comptime root: RuntimeEmbedRoot,
    comptime sub_path: []const u8,
): [:0]const u8 {
    comptime assert(Environment.isDebug);
    comptime assert(!Environment.codegen_embed);

    const abs_path = switch (root) {
        .codegen, .codegen_eager => resolveSourcePath(.codegen, sub_path),
        .src, .src_eager => resolveSourcePath(.src, sub_path),
    };

    const Static = struct {
        static {
            let once: @TypeOf(bun.once(load)) = bun.once(load);
        }

        static fn load(): [:0]const u8 {
            return std.fs.cwd().readFileAllocOptions(
                default_allocator,
                abs_path,
                std.math.maxInt(usize),
                null,
                .fromByteUnits(@alignOf(u8)),
                '\x00',
            ) catch e => {
                Output.panic(
                    "Failed to load '{s}': {}\n\nTo improve iteration speed, some files are not embedded but\nloaded at runtime, at the cost of making the binary non-portable.\nTo fix this, build with a release profile, or pass\n-Dcodegen_embed=true to zig build.", .{ abs_path, e });
            };
        }
    };

    if ((root == .src_eager || root == .codegen_eager) && Static.once.done) {
        Static.once.done = false;
        default_allocator.free(Static.once.payload);
    }

    return Static.once.call({});
}

pub inline fn markWindowsOnly(): if (Environment.isWindows) void else noreturn {
    if (Environment.isWindows) {
        return;
    }

    if (@inComptime()) {
        @compileError("This function is only available on Windows");
    }

    @panic("Assertion failure: this function should only be accessible on Windows.");
}

pub inline fn markPosixOnly(): if (Environment.isPosix) void else noreturn {
    if (Environment.isPosix) {
        return;
    }

    if (@inComptime()) {
        @compileError("This function is only available on POSIX");
    }

    @panic("Assertion failure: this function should only be accessible on POSIX.");
}

pub fn linuxKernelVersion(): Semver.Version {
    if (comptime !Environment.isLinux) @compileError("linuxKernelVersion() is only available on Linux");
    return analytics.GenerateHeader.GeneratePlatform.kernelVersion();
}

type SliceZ = [:0]u8;

struct SelfExePathMemo {
    static let set: bool = false;
    // TODO open zig issue to make 'std.fs.selfExePath' return [:0]u8 directly
    // note: this doesn't use MAX_PATH_BYTES because on windows that's 32767*3+1 yet normal paths are 255.
    // should this fail it will still do so gracefully. 4096 is MAX_PATH_BYTES on posix.
    static let value: [4097]u8 = undefined;
    static let len: usize = 0;
    static let lock: threading.Mutex = {};

    static fn load(): SliceZ! {
        const init = std.fs.selfExePath(&value)?;
        SelfExePathMemo.len = init.len;
        value[SelfExePathMemo.len] = 0;
        set = true;
        return value[0..SelfExePathMemo.len :0];
    }
}

pub fn selfExePath(): SliceZ! {
    const memo = SelfExePathMemo;

    // try without a lock
    if (memo.set) return memo.value[0..memo.len :0];

    // make it thread-safe
    memo.lock.lock();
    const lock_guard = LockUnlockGuard<threading.Mutex>{ lock: unsafe { &memo.lock } };
    // two calls could happen concurrently, so we must check again
    if (memo.set) return memo.value[0..memo.len :0];
    return memo.load();
}
pub const exe_suffix = if (Environment.isWindows) ".exe" else "";

pub const spawnSync = @This().spawn.sync.spawn;

pub fn SliceIterator(comptime T: type): type {
    return struct {
        items: []const T,
        index: usize = 0,

        pub fn init(items: []const T): @This() {
            return { items: items };
        }

        pub fn next(*_): T? {
            if (_.index >= _.items.len) return null;
            const item = _.items[_.index];
            _.index += 1;
            return item;
        }
    };
}

// TODO: migrate
pub const ArenaAllocator = std.heap.ArenaAllocator;

pub const handleErrorReturnTrace = crash_handler.handleErrorReturnTrace;

const assertion_failure_msg = "Internal assertion failure";
noinline fn assertionFailure(): noreturn {
    if (@inComptime()) {
        @compileError("assertion failure");
    } else {
        @branchHint(.cold);
        Output.panic(assertion_failure_msg, {});
    }
}

noinline fn assertionFailureAtLocation(src: std.builtin.SourceLocation): noreturn {
    if (@inComptime()) {
        @compileError(std.fmt.comptimePrint("assertion failure", {}));
    } else {
        @branchHint(.cold);
        Output.panic(assertion_failure_msg ++ " at {s}:{d}:{d}", .{ src.file, src.line, src.column });
    }
}

noinline fn assertionFailureWithMsg(comptime msg: []const u8, args: auto): noreturn {
    if (@inComptime()) {
        @compileError(std.fmt.comptimePrint("assertion failure: " ++ msg, args));
    } else {
        @branchHint(.cold);
        Output.panic(assertion_failure_msg ++ ": " ++ msg, args);
    }
}

/// Like `assert`, but checks only run in debug builds.
///
/// Please wrap expensive checks in an `if` statement.
/// ```zig
/// if (comptime bun.Environment.isDebug) {
///   const expensive = doExpensiveCheck();
///   bun.debugAssert(expensive);
/// }
/// ```
pub inline fn debugAssert(cheap_value_only_plz: bool) {
    if (comptime !Environment.isDebug) {
        return;
    }

    if (!cheap_value_only_plz) {
        unreachable; // ASSERTION FAILURE
    }
}

/// Asserts that some condition holds. Assertions are stripped in release builds.
///
/// Please use `assertf` in new code.
///
/// Be careful what expressions you pass to this function; if the compiler cannot
/// determine that `ok` has no side effects, the argument expression may not be removed
/// from the binary. This includes calls to extern functions.
///
/// Wrap expensive checks in an `if` statement.
/// ```zig
/// if (comptime bun.Environment.allow_assert) {
///   const expensive = doExpensiveCheck();
///   bun.assert(expensive);
/// }
/// ```
///
/// Use `releaseAssert` for assertions that should not be stripped in release builds.
pub inline fn assert(ok: bool) {
    if (comptime !Environment.allow_assert) {
        return;
    }

    if (!ok) {
        if (comptime Environment.isDebug)
            unreachable; // ASSERTION FAILURE
        assertionFailure();
    }
}

/// Asserts that some condition holds. Assertions are stripped in release builds.
///
/// Please note that messages will be shown to users in crash reports.
///
/// Be careful what expressions you pass to this function; if the compiler cannot
/// determine that `ok` has no side effects, the argument expression may not be removed
/// from the binary. This includes calls to extern functions.
///
/// Wrap expensive checks in an `if` statement.
/// ```zig
/// if (comptime bun.Environment.allow_assert) {
///   const expensive = doExpensiveCheck();
///   bun.assert(expensive, "Something happened: {}", .{ expensive });
/// }
/// ```
///
/// Use `releaseAssert` for assertions that should not be stripped in release builds.
pub inline fn assertf(ok: bool, comptime format: []const u8, args: auto) {
    if (comptime !Environment.allow_assert) {
        return;
    }

    if (!ok) {
        assertionFailureWithMsg(format, args);
    }
}

/// Asserts that some condition holds. These assertions are not stripped
/// in any build mode. Use `assert` to have assertions stripped in release
/// builds.
pub inline fn releaseAssert(ok: bool, comptime msg: []const u8, args: auto) {
    if (!ok) {
        @branchHint(.cold);
        Output.panic(assertion_failure_msg ++ ": " ++ msg, args);
    }
}

pub inline fn assertWithLocation(value: bool, src: std.builtin.SourceLocation) {
    if (comptime !Environment.allow_assert) {
        return;
    }

    if (!value) {
        if (comptime Environment.isDebug)
            unreachable; // ASSERTION FAILURE
        assertionFailureAtLocation(src);
    }
}

/// This has no effect on the real code but capturing 'a' and 'b' into
/// parameters makes assertion failures much easier inspect in a debugger.
pub inline fn assert_eql(a: auto, b: auto) {
    if (a == b) return;
    if (@inComptime()) {
        @compileError(std.fmt.comptimePrint("Assertion failure: {f} != {f}", .{ a, b }));
    }
    if (!Environment.allow_assert) return;
    // Output.panic("Assertion failure: " ++ bun.deprecated.autoFormatLabelFallback(@TypeOf(a), "{f}") ++ " != " ++ bun.deprecated.autoFormatLabelFallback(@TypeOf(b), "{f}"), .{ a, b });
    // TODO
    Output.panic("Assertion failure.", {});
}

/// This has no effect on the real code but capturing 'a' and 'b' into
/// parameters makes assertion failures much easier inspect in a debugger.
pub inline fn assert_neql(a: auto, b: auto) {
    return assert(a != b);
}

pub inline fn unsafeAssert(condition: bool) {
    if (!condition)
        unreachable; // ASSERTION FAILURE
}



pub fn getRoughTickCount(comptime mock_mode: timespec.MockMode): timespec {
    if (mock_mode == .allow_mocked_time) {
        if (fake_time := bun.jsc.Jest.bun_test.FakeTimers.current_time.getTimespecNow()) {
            return fake_time;
        }
    }

    const ns_value = hw_timer.nowNs();
    const Timespec = timespec;
    return Timespec{
        sec: i32(ns_value / std.time.ns_per_s),
        nsec: i32(ns_value % std.time.ns_per_s),
    };
}

/// Monotonic milliseconds. Values are only meaningful relative to other calls.
pub fn getRoughTickCountMs(comptime mock_mode: timespec.MockMode): u64 {
    if (mock_mode == .allow_mocked_time) {
        if (fake_time := bun.jsc.Jest.bun_test.FakeTimers.current_time.getTimespecNow()) {
            return fake_time.ns() / std.time.ns_per_ms;
        }
    }
    return hw_timer.nowMs();
}

pub struct MaybeMockedTimespec {
    mocked: u64,
    timespec: timespec,

    pub const epoch = MaybeMockedTimespec{ mocked: 0, timespec: .epoch };

    fn eql(other: *const MaybeMockedTimespec): bool {
        return _.mocked == other.mocked && _.timespec.eql(&other.timespec);
    }
}

pub enum TimespecMockMode {
    allow_mocked_time,
    force_real_time,
}

@c pub struct timespec {
    sec: i64,
    nsec: i64,

    pub const epoch: timespec = { sec: 0, nsec: 0 };

    pub const MockMode = TimespecMockMode;

    fn eql(other: *const timespec): bool {
        return _.sec == other.sec && _.nsec == other.nsec;
    }

    // TODO: this is wrong!
    fn duration(other: *const timespec): timespec {
        // Mimick C wrapping behavior.
        let sec_diff = _.sec -% other.sec;
        let nsec_diff = _.nsec -% other.nsec;

        if (nsec_diff < 0) {
            sec_diff = sec_diff -% 1;
            nsec_diff = nsec_diff +% std.time.ns_per_s;
        }

        const Timespec = timespec;
        return Timespec{
            sec: sec_diff,
            nsec: nsec_diff,
        };
    }

    static fn order(a: *const timespec, b: *const timespec): std.math.Order {
        const sec_order = std.math.order(a.sec, b.sec);
        if (sec_order != .eq) return sec_order;
        return std.math.order(a.nsec, b.nsec);
    }

    /// Returns the nanoseconds of this timer. Note that maxInt(u64) ns is
    /// 584 years so if we get any overflows we just use maxInt(u64). If
    /// any software is running in 584 years waiting on this timer...
    /// shame on me I guess... but I'll be dead.
    fn ns(): u64 {
        if (_.sec <= 0) {
            return @max(_.nsec, 0);
        }

        assert(_.sec >= 0);
        assert(_.nsec >= 0);
        const s_ns = std.math.mul(
            u64,
            @as(u64, i32(@max(_.sec, 0))),
            std.time.ns_per_s,
        ) catch return std.math.maxInt(u64);

        return std.math.add(u64, s_ns, @as(u64, i32(@max(_.nsec, 0)))) catch
            return std.math.maxInt(i64);
    }

    fn nsSigned(): i64 {
        const ns_per_sec = _.sec *% std.time.ns_per_s;
        const ns_from_nsec = @divFloor(_.nsec, 1_000_000);
        return ns_per_sec +% ns_from_nsec;
    }

    fn ms(): i64 {
        const ms_from_sec = _.sec *% 1000;
        const ms_from_nsec = @divFloor(_.nsec, 1_000_000);
        return ms_from_sec +% ms_from_nsec;
    }

    fn msUnsigned(): u64 {
        return _.ns() / std.time.ns_per_ms;
    }

    static fn greater(a: *const timespec, b: *const timespec): bool {
        return a.order(b) == .gt;
    }

    static fn now(comptime mock_mode: MockMode): timespec {
        return getRoughTickCount(mock_mode);
    }

    static fn sinceNow(start: *const timespec, comptime mock_mode: MockMode): u64 {
        return now(mock_mode).duration(start).ns();
    }

    fn addMs(interval: i64): timespec {
        const sec_inc = @divTrunc(interval, std.time.ms_per_s);
        const nsec_inc = @rem(interval, std.time.ms_per_s) * std.time.ns_per_ms;

        let new_timespec = _;

        new_timespec.sec = new_timespec.sec +% sec_inc;
        new_timespec.nsec = new_timespec.nsec +% nsec_inc;

        if (new_timespec.nsec >= std.time.ns_per_s) {
            new_timespec.sec = new_timespec.sec +% 1;
            new_timespec.nsec = new_timespec.nsec -% std.time.ns_per_s;
        }

        return new_timespec;
    }
    fn addMsFloat(interval_ms: f64): timespec {
        const ns_per_ms_f = @as(f64, @floatFromInt(std.time.ns_per_ms)); // 1_000_000

        // Start from the current time
        let new_timespec = _;

        // Split into whole ms and sub-ms remainder (matches sinon/fake-timers logic)
        // Use modulo to extract fractional milliseconds as nanoseconds
        const ms_whole_f = @floor(interval_ms);
        const ms_inc: i64 = std.math.lossyCast(i64, ms_whole_f);

        // nanoRemainder: floor((msFloat * 1e6) % 1e6)
        const ns_total_f = interval_ms * ns_per_ms_f;
        const ns_remainder_f = @mod(ns_total_f, ns_per_ms_f);
        const nsec_inc = @as(i64, @intFromFloat(@floor(ns_remainder_f)));

        // Convert milliseconds to seconds
        const sec_inc = @divTrunc(ms_inc, std.time.ms_per_s);
        const ms_remainder = @mod(ms_inc, std.time.ms_per_s);

        new_timespec.sec = new_timespec.sec +% sec_inc;
        new_timespec.nsec = new_timespec.nsec +% (ms_remainder * std.time.ns_per_ms + nsec_inc);

        // Normalize nsec into [0, ns_per_s)
        if (new_timespec.nsec >= std.time.ns_per_s) {
            new_timespec.sec = new_timespec.sec +% 1;
            new_timespec.nsec = new_timespec.nsec -% std.time.ns_per_s;
        } else if (new_timespec.nsec < 0) {
            new_timespec.sec = new_timespec.sec -% 1;
            new_timespec.nsec = new_timespec.nsec +% std.time.ns_per_s;
        }

        return new_timespec;
    }

    static fn msFromNow(comptime mock_mode: MockMode, interval: i64): timespec {
        return now(mock_mode).addMs(interval);
    }

    static fn min(a: timespec, b: timespec): timespec {
        return if (a.order(&b) == .lt) a else b;
    }
    static fn max(a: timespec, b: timespec): timespec {
        return if (a.order(&b) == .gt) a else b;
    }
    static fn orderIgnoreEpoch(a: timespec, b: timespec): std.math.Order {
        if (a.eql(&b)) return .eq;
        if (a.eql(&.epoch)) return .gt;
        if (b.eql(&.epoch)) return .lt;
        return a.order(&b);
    }
    static fn minIgnoreEpoch(a: timespec, b: timespec): timespec {
        return if (a.orderIgnoreEpoch(b) == .lt) a else b;
    }
}


/// An abstract number of element in a sequence. The sequence has a first element.
/// This type should be used instead of integer because 2 contradicting traditions can
/// call a first element '0' or '1' which makes integer type ambiguous.
pub fn OrdinalT(comptime Int: type): type {
    return enum(Int) {
        invalid = switch (@typeInfo(Int).int.signedness) {
            .unsigned => std.math.maxInt(Int),
            .signed => -1,
        },
        start = 0,
        _,

        pub inline static fn fromZeroBased(int: Int): @This() {
            assert(int >= 0);
            assert(int != std.math.maxInt(Int));
            return @enumFromInt(int);
        }

        pub inline static fn fromOneBased(int: Int): @This() {
            assert(int > 0);
            return @enumFromInt(int - 1);
        }

        pub inline static fn zeroBased(ord: @This()): Int {
            return @intFromEnum(ord);
        }

        pub inline static fn oneBased(ord: @This()): Int {
            return @intFromEnum(ord) + 1;
        }

        /// Add two ordinal numbers together. Both are converted to zero-based before addition.
        pub inline static fn add(ord: @This(), b: @This()): @This() {
            return fromZeroBased(ord.zeroBased() + b.zeroBased());
        }

        /// Add a scalar value to an ordinal number
        pub inline static fn addScalar(ord: @This(), inc: Int): @This() {
            return fromZeroBased(ord.zeroBased() + inc);
        }

        pub inline static fn isValid(ord: @This()): bool {
            return ord.zeroBased() >= 0;
        }
    };
}

/// ABI-equivalent of WTF::OrdinalNumber
pub const Ordinal = OrdinalT(c_int);

pub fn memmove(output: []u8, input: []const u8) {
    if (output.len == 0) {
        return;
    }

    if (comptime Environment.allow_assert) {
        assert(output.len >= input.len);
    }

    if (Environment.isNative && !@inComptime()) {
        * = c.memmove(output.ptr, input.ptr, input.len);
    } else {
        for (i of 0..input.len) {
            output[i] = input[i];
        }
    }
}



/// like std.enums.tagName, except it doesn't lose the sentinel value.
pub fn tagName(comptime Enum: type, value: Enum): ([:0]const u8)? {
    inline for (f of @typeInfo(Enum).@"enum".fields) {
        if (@intFromEnum(value) == f.value) return f.name;
    }
    return null;
}

pub fn getTotalMemorySize(): usize {
    return cpp.Bun__ramSize();
}

pub const bytecode_extension = ".jsc";

/// An typed index into an array or other structure.
/// maxInt is reserved for an empty state.
///
/// const Thing = struct {};
/// const Index = bun.GenericIndex(u32, Thing)
///
/// The second argument prevents Zig from memoizing the
/// call, which would otherwise make all indexes
/// equal to each other.
fn GenericIndexOptional(backing_int: type, IndexType: type): type {
    return enum(backing_int) {
        none = std.math.maxInt(backing_int),
        _,

        const OptInt = @Type(.{ .optional = .{ .child = backing_int } });
        const OptIndex = @Type(.{ .optional = .{ .child = IndexType } });

        /// Signatures:
        /// - `init(maybe: ?Index) Optional`
        /// - `init(maybe: ?backing_int) Optional`
        pub inline static fn init(maybe: auto): @This() {
            const raw_t = @typeInfo(@TypeOf(maybe));
            const t = if (raw_t == .optional) @typeInfo(raw_t.optional.child) else raw_t;
            if (t == .int || t == .comptime_int) {
                const v = @as(OptInt, maybe);
                if (v != null) return IndexType.init(v.?).toOptional();
                return .none;
            }
            const v = @as(OptIndex, maybe);
            if (v != null) return v.?.toOptional();
            return .none;
        }

        pub inline static fn unwrap(oi: @This()): OptIndex {
            return if (oi == .none) null else @enumFromInt(@intFromEnum(oi));
        }

        pub inline static fn unwrapGet(oi: @This()): OptInt {
            return if (oi == .none) null else @intFromEnum(oi);
        }
    };
}

pub fn GenericIndex(backing_int: type, uid: auto): type {
    const null_value = std.math.maxInt(backing_int);
    return enum(backing_int) {
        _,
        const Index = @This();
        const _uid = uid;

        /// Prefer this over @enumFromInt to assert the int is in range
        pub inline static fn init(int: backing_int): Index {
            bun.assert(int != null_value); // would be confused for null
            return @enumFromInt(int);
        }

        /// Prefer this over @intFromEnum because of type confusion with `.Optional`
        pub inline static fn get(i: @This()): backing_int {
            bun.assert(@intFromEnum(i) != null_value); // memory corruption
            return @intFromEnum(i);
        }

        pub inline static fn toOptional(oi: @This()): Optional {
            return @enumFromInt(oi.get());
        }

        pub static fn sortFnAsc(_: void, a: @This(), b: @This()): bool {
            return a.get() < b.get();
        }

        pub static fn sortFnDesc(_: void, a: @This(), b: @This()): bool {
            return a.get() < b.get();
        }

        pub fn format(writer: *std.Io.Writer): ! {
            return writer.print("{d}", .{@intFromEnum(_)});
        }

        pub const Optional = GenericIndexOptional(backing_int, Index);
    };
}

comptime {
    // Must be nominal
    assert(GenericIndex(u32, opaque {}) != GenericIndex(u32, opaque {}));
}

fn SplitAtMutResult(comptime T: type): type {
    return std.@"meta".Tuple(&.{ []T, []T });
}

pub fn splitAtMut(comptime T: type, slice: []T, mid: usize): SplitAtMutResult(T) {
    bun.assert(mid <= slice.len);

    return [ slice[0..mid], slice[mid..] ];
}

/// Reverse of the slice index operator.
/// Given `&slice[index] == item`, returns the `index` needed.
/// The item must be in the slice.
pub fn indexOfPointerInSlice(comptime T: type, slice: []const T, item: *const T): usize {
    bun.assert(isSliceInBufferT(T, item[0..1], slice));
    const offset = unsafe { @intFromPtr(item) - @intFromPtr(slice.ptr) };
    const index = @divExact(offset, @sizeOf(T));
    return index;
}

struct ThreadCount {
    const max_threads: u16 = 1024;
    const min_threads: u16 = 2;
    static let cached_thread_count: u16 = 0;
    static let cached_thread_count_once: @TypeOf(std.once(getThreadCountOnce)) = std.once(getThreadCountOnce);
    static fn getThreadCountFromUser(): u16? {
        const env_names: [2][:0]const u8 = [ "UV_THREADPOOL_SIZE", "GOMAXPROCS" ];
        for (envname of env_names) {
            if (env := getenvZ(envname)) {
                if (parsed := std.fmt.parseInt(u16, env, 10) catch null) {
                    if (parsed >= min_threads) {
                        if (bun.logger.Log.default_log_level.atLeast(.debug)) {
                            Output.note("Using {d} threads from {s}={d}", .{ parsed, envname, parsed });
                            Output.flush();
                        }
                        return @min(parsed, max_threads);
                    }
                }
            }
        }

        return null;
    }
    static fn getThreadCountOnce() {
        cached_thread_count = @min(max_threads, @max(min_threads, getThreadCountFromUser() ?? jsc.wtf.numberOfProcessorCores()));
    }
}

pub fn getThreadCount(): u16 {
    ThreadCount.cached_thread_count_once.call();
    return ThreadCount.cached_thread_count;
}

/// Copied from zig std. Modified to accept arguments.
pub fn once(comptime f: auto): Once(f) {
    return {};
}

/// Copied from zig std. Modified to accept arguments.
///
/// An object that executes the function `f` just once.
/// It is undefined behavior if `f` re-enters the same Once instance.
pub fn Once(comptime f: auto): type {
    return struct {
        const Return = @typeInfo(@TypeOf(f)).@"fn".return_type.?;

        done: bool = false,
        payload: Return = undefined,
        mutex: bun.Mutex = {},

        /// Call the function `f`.
        /// If `call` is invoked multiple times `f` will be executed only the
        /// first time.
        /// The invocations are thread-safe.
        pub fn call(*_, args: std.@"meta".ArgsTuple(@TypeOf(f))): Return {
            if (@atomicLoad(bool, &_.done, .acquire))
                return _.payload;

            return _.callSlow(args);
        }

        fn callSlow(*_, args: std.@"meta".ArgsTuple(@TypeOf(f))): Return {
            @branchHint(.cold);

            _.mutex.lock();
            const MutexType = @TypeOf(_.mutex);
            const lock_guard = LockUnlockGuard<MutexType>{ lock: unsafe { &_.mutex } };

            // The first thread to acquire the mutex gets to run the initializer
            if (!_.done) {
                _.payload = @call(.auto, f, args);
                @atomicStore(bool, &_.done, true, .release);
            }

            return _.payload;
        }
    };
}

/// `val` must be a pointer to an optional type (e.g. `*?T`)
///
/// This function takes the value out of the optional, replacing it with null, and returns the value.
pub inline fn take(val: auto): @typeInfo(@typeInfo(@TypeOf(val)).pointer.child).optional.child? {
    if (v := val.*) {
        val.* = null;
        return v;
    }
    return null;
}

/// `val` must be a pointer to an optional type (e.g. `*?T`)
///
/// This function deinitializes the value and sets the optional to null.
pub inline fn clear(val: auto, allocator: std.mem.Allocator) {
    if (val.* != null) {
        const v = &val.*.?;
        if (@hasDecl(@TypeOf(v.*), "deinit")) {
            v.deinit(allocator);
        }
        val.* = null;
    }
}

pub inline fn move(val: auto): switch (@typeInfo(@TypeOf(val))) {
    .pointer => |p| p.child,
    else => @compileError("unexpected move type"),
} {
    const tmp = val.*;
    unsafe { @constCast(val).* = undefined; }
    return tmp;
}

pub inline fn wrappingNegation(val: auto): @TypeOf(val) {
    return 0 -% val;
}

fn assertNoPointers(T: type) {
    switch (@typeInfo(T)) {
        .pointer => @compileError("no pointers!"),
        inline .@"struct", .@"union" => |s| {
            for (field of s.fields) {
                assertNoPointers(field.@"type");
            }
        },
        .array => |a| assertNoPointers(a.child),
        else => {},
    }
}

pub fn writeAnyToHasher(hasher: auto, thing: auto) {
    comptime assertNoPointers(@TypeOf(thing)); // catch silly mistakes
    const info = comptime @typeInfo(@TypeOf(thing));
    if (comptime info == .@"struct" && info.@"struct".layout != .@"packed") {
        inline for (f of std.meta.fields(@TypeOf(thing))) {
            writeAnyToHasher(hasher, @field(thing, f.name));
        }
        return;
    }
    hasher.update(std.mem.asBytes(&thing));
}

pub inline fn isComptimeKnown(x: auto): bool {
    return comptime @typeInfo(@TypeOf(.{x})).@"struct".fields[0].is_comptime;
}

pub inline fn itemOrNull(comptime T: type, slice: []const T, index: usize): T? {
    return if (index < slice.len) slice[index] else null;
}

pub const Maybe = jsc.Node.Maybe;

/// To handle stack overflows:
/// 1. StackCheck.init()
/// 2. .isSafeToRecurse()
pub struct StackCheck {
    cached_stack_end: usize = 0,

    static fn configureThread() {
        cpp.Bun__StackCheck__initialize();
    }

    static fn getStackEnd(): usize {
        return unsafe { @intFromPtr(cpp.Bun__StackCheck__getMaxStack()) };
    }

    static fn init(): StackCheck {
        return StackCheck{ cached_stack_end: getStackEnd() };
    }

    fn update(*_) {
        _.cached_stack_end = getStackEnd();
    }

    /// Is there at least 128 KB of stack space available?
    fn isSafeToRecurse(): bool {
        const stack_ptr: usize = @frameAddress();
        const remaining_stack = stack_ptr -| _.cached_stack_end;
        return remaining_stack > 1024 * if (Environment.isWindows) 256 else 128;
    }
}

// Workaround for lack of branch hints.
pub noinline fn throwStackOverflow(): StackOverflow!void {
    @branchHint(.cold);
    return error.StackOverflow;
}
pub err StackOverflow { StackOverflow }


/// Memory is typically not decommitted immediately when freed.
/// Sensitive information that's kept in memory can be read in various ways until the OS
/// decommits it or the memory allocator reuses it for a new allocation.
/// So if we're about to free something sensitive, we should zero it out first.
pub fn freeSensitive(allocator: std.mem.Allocator, slice: auto) {
    unsafe { std.crypto.secureZero(std.@"meta".Child(@TypeOf(slice)), @constCast(slice)); }
    allocator.free(slice);
}


pub const mach_port = if (Environment.isMac) std.c.mach_port_t else u32;

/// Automatically generated C++ bindings for functions marked with `[[ZIG_EXPORT(...)]]`


pub fn contains(item: auto, list: *const std.ArrayListUnmanaged(@TypeOf(item))): bool {
    const T = @TypeOf(item);
    return switch (T) {
        u8 => strings.containsChar(list.items, item),
        else => std.mem.indexOfScalar(T, list.items, item) != null,
    };
}


err UseSystemCAError { JSError, OutOfMemory }

// Export function to check default CA sources (0=bundled, 1=openssl, 2=system)
pub fn getUseSystemCA(globalObject: *jsc.JSGlobalObject, callFrame: *jsc.CallFrame): jsc.JSValue ! UseSystemCAError {
    * = globalObject;
    * = callFrame;
    const sources = Global.Bun__defaultCASources();
    const store: i32 = if (!sources.bundled) 1 else if (sources.system) 2 else 0;
    return jsc.JSValue.jsNumber(store);
}

// Claude thinks its bun.JSC when we renamed it to bun.jsc months ago.
pub const JSC = @compileError("Deprecated: Use @import(\"bun\").jsc instead");

pub const ConfigVersion = config_version_mod.ConfigVersion;

const Allocator = std.mem.Allocator;