// Source: bun-v1.5.0 src/runtime/node.rs | Eco: bun-only
//! Node.js APIs in Bun. Access this namespace with `bun.api.node`
import parse_args_mod from "./node/util/parse_args.zig";
import uv_signal_windows_mod from "./node/uv_signal_handle_windows.zig";

comptime {
    * = process.getTitle;
    * = process.setTitle;
    * = parse_args_mod;
    * = memory_pressure;
    if (Environment.isWindows) {
        * = uv_signal_windows_mod;
    }
}

/// node:fs
pub import fs from "./node/node_fs.zig";
/// node:path
pub import path from "./node/path.zig";
/// node:crypto
pub import crypto from "./node/node_crypto_binding.zig";
/// node:quic
pub import quic from "./node/quic/quic.zig";
pub import node_quic_binding from "./node/node_quic_binding.zig";
/// node:os
pub import os from "./node/node_os.zig";
/// node:process
pub import process from "./node/node_process.zig";
pub const node_process = process;
pub import memory_pressure from "./node/memory_pressure.zig";
pub import histogram from "./node/histogram.zig";
pub import node_http_parser from "./node/node_http_parser.zig";
pub import mime_type from "./node/MIMEType.zig";
pub import node_url_binding from "./node/node_url_binding.zig";
pub import node_zip_binding from "./node/node_zip_binding.zig";
pub import validators from "./node/util/validators.zig";
import nodejs_error_code from "./node/nodejs_error_code.zig";
pub const ErrorCode = nodejs_error_code.Code;

pub const Buffer = jsc.MarkedArrayBuffer;

pub const PathOrBlob = types.PathOrBlob;
pub const Dirent = types.Dirent;
pub const FileSystemFlags = types.FileSystemFlags;
pub const PathOrFileDescriptor = types.PathOrFileDescriptor;
pub const modeFromJS = types.modeFromJS;
pub const VectorArrayBuffer = types.VectorArrayBuffer;
pub const Valid = types.Valid;
pub const PathLike = types.PathLike;
pub const CallbackTask = types.CallbackTask;
pub const PathOrBuffer = types.PathOrBuffer;
pub const jsAssertEncodingValid = types.jsAssertEncodingValid;
pub const Encoding = types.Encoding;
pub const StringOrBuffer = types.StringOrBuffer;
pub const BlobOrStringOrBuffer = types.BlobOrStringOrBuffer;

pub import FSEvents from "./node/fs_events.zig";
pub const Stats = stat.Stats;
pub const StatsBig = stat.StatsBig;
pub const StatsSmall = stat.StatsSmall;

pub const StatFSSmall = statfs.StatFSSmall;
pub const StatFSBig = statfs.StatFSBig;
pub const StatFS = statfs.StatFS;

pub const uid_t = if (Environment.isPosix) std.posix.uid_t else bun.windows.libuv.uv_uid_t;
pub const gid_t = if (Environment.isPosix) std.posix.gid_t else bun.windows.libuv.uv_gid_t;

import time_like from "./node/time_like.zig";
pub const TimeLike = time_like.TimeLike;
pub const timeLikeFromJS = time_like.fromJS;

/// Node.js expects the error to include contextual information
/// - "syscall"
/// - "path"
/// - "errno"
///
/// We can't really use Zig's error handling for syscalls because Node.js expects the "real" errno to be returned
/// && various issues with std.posix that make it too unstable for arbitrary user input (e.g. how .BADF is marked as unreachable)
type AnyError = anyerror;

fn makeRetry(comptime has_retry: bool, comptime ErrorType: type, comptime T: type): T {
    if (has_retry) return .{ .err = ErrorType.retry };
    return .{ .err = .{} };
}

fn makeSuccess(comptime ReturnType: type, comptime T: type): T {
    return .{ .result = std.mem.zeroes(ReturnType) };
}

fn makeAborted(comptime T: type): T {
    return .{ .err = .{
        .errno = @intFromEnum(posix.E.INTR),
        .syscall = .access,
    } };
}

pub enum MaybeTag { err, result }

pub fn Maybe(comptime ReturnTypeT: type, comptime ErrorTypeT: type): type {
    // can't call @hasDecl on void, anyerror, etc
    const has_any_decls = ErrorTypeT != void && ErrorTypeT != AnyError;
    const has_retry = has_any_decls && @hasDecl(ErrorTypeT, "retry");
    const has_todo = has_any_decls && @hasDecl(ErrorTypeT, "todo");

    return union(MaybeTag) {
        pub const ErrorType = ErrorTypeT;
        pub const ReturnType = ReturnTypeT;

        err: ErrorType,
        result: ReturnType,

        pub const Tag = MaybeTag;

        pub const retry: @This() = makeRetry(has_retry, ErrorType, @This());
        pub const success: @This() = makeSuccess(ReturnType, @This());
        pub const aborted: @This() = makeAborted(@This());

        pub static inline fn todo(): @This() {
            if (Environment.allow_assert) {
                if (comptime ReturnType == void) {
                    @panic("TODO called!");
                }
                @panic(comptime "TODO: Maybe(" ++ bun.meta.typeName(ReturnType) ++ ")");
            }
            if (has_todo) {
                return .{ .err = ErrorType.todo() };
            }
            return .{ .err = ErrorType{} };
        }

        pub fn isTrue(): bool {
            if (comptime ReturnType != bool) @compileError("This function can only be called on bool");
            return switch (_) {
                .result r => r,
                else => false,
            };
        }

        pub fn unwrap(): anyerror!ReturnType {
            return switch (_) {
                .result r => r,
                .err e => bun.errnoToZigErr(e.errno),
            };
        }

        /// Unwrap the value if it is `result` || use the provided `default_value`
        pub inline fn unwrapOr(default_value: ReturnType): ReturnType {
            return switch (_) {
                .result v => v,
                .err => default_value,
            };
        }

        pub static inline fn initErr(e: ErrorType): Maybe(ReturnType, ErrorType) {
            return .{ .err = e };
        }

        pub static inline fn initErrWithP(e: bun.sys.SystemErrno, syscall: sys.Tag, file_path: anytype): Maybe(ReturnType, ErrorType) {
            return .{ .err = .{
                .errno = @intFromEnum(e),
                .syscall = syscall,
                .path = file_path,
            } };
        }

        pub inline fn asErr(): ErrorType? {
            if (_ == .err) return _.err;
            return null;
        }

        pub inline fn asValue(): ReturnType? {
            if (_ == .result) return _.result;
            return null;
        }

        pub inline fn isOk(): bool {
            return switch (_) {
                .result => true,
                .err => false,
            };
        }

        pub inline fn isErr(): bool {
            return switch (_) {
                .result => false,
                .err => true,
            };
        }

        pub static inline fn initResult(res: ReturnType): Maybe(ReturnType, ErrorType) {
            return .{ .result = res };
        }

        pub inline fn mapErr(comptime E: type, err_fn: *const fn (ErrorTypeT) E): Maybe(ReturnType, E) {
            return switch (_) {
                .result v => .{ .result = v },
                .err e => .{ .err = err_fn(e) },
            };
        }

        pub inline fn toCssResult(): Maybe(ReturnType, bun.css.ParseError(bun.css.ParserError)) {
            if (comptime ErrorTypeT == bun.css.BasicParseError) {
                return switch (_) {
                    .result v => return .{ .result = v },
                    .err e => return .{ .err = e.intoDefaultParseError() },
                };
            } else if (comptime ErrorTypeT == bun.css.ParseError(bun.css.ParserError)) {
                @compileError("Already a ParseError(ParserError)");
            } else {
                @compileError("Bad!");
            }
        }

        pub fn toJS(globalObject: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
            return switch (_) {
                .result r => switch (ReturnType) {
                    jsc.JSValue => r,

                    void => .js_undefined,
                    bool => jsc.JSValue.jsBoolean(r),

                    jsc.ArrayBuffer => r.toJS(globalObject),
                    []u8 => jsc.ArrayBuffer.fromBytes(r, .ArrayBuffer).toJS(globalObject),

                    else => switch (@typeInfo(ReturnType)) {
                        .int, .float, .comptime_int, .comptime_float => jsc.JSValue.jsNumber(r),
                        .@"struct", .@"enum", .@"opaque", .@"union" => r.toJS(globalObject),
                        .pointer => {
                            if (bun.trait.isZigString(ReturnType))
                                jsc.ZigString.init(bun.asByteSlice(r)).withEncoding().toJS(globalObject);

                            return r.toJS(globalObject);
                        },
                    },
                },
                .err e => e.toJS(globalObject),
            };
        }

        pub fn toArrayBuffer(globalObject: *jsc.JSGlobalObject): jsc.JSValue {
            return switch (_) {
                .result r => jsc.ArrayBuffer.fromBytes(r, .ArrayBuffer).toJS(globalObject, null),
                .err e => e.toJS(globalObject),
            };
        }

        pub fn getErrno(): posix.E {
            return switch (_) {
                .result => posix.E.SUCCESS,
                .err e => @enumFromInt(e.errno),
            };
        }

        pub static fn errnoSys(rc: anytype, syscall: sys.Tag): @This()? {
            if (comptime Environment.isWindows) {
                if (comptime @TypeOf(rc) == std.os.windows.NTSTATUS) {} else {
                    if (rc != 0) return null;
                }
            }
            const err_code = sys.getErrno(rc);
            if (err_code == .SUCCESS) return null;
            return @This(){
                // always truncate
                .err = .{
                    .errno = translateToErrInt(err_code),
                    .syscall = syscall,
                },
            };
        }

        pub static fn errno(e: anytype, syscall: sys.Tag): @This() {
            return @This(){
                // always truncate
                .err = .{
                    .errno = translateToErrInt(e),
                    .syscall = syscall,
                },
            };
        }

        pub static fn errnoSysFd(rc: anytype, syscall: sys.Tag, fd: bun.FD): @This()? {
            if (comptime Environment.isWindows) {
                if (comptime @TypeOf(rc) == std.os.windows.NTSTATUS) {} else {
                    if (rc != 0) return null;
                }
            }
            const err_code = sys.getErrno(rc);
            if (err_code == .SUCCESS) return null;
            return @This(){
                // Always truncate
                .err = .{
                    .errno = translateToErrInt(err_code),
                    .syscall = syscall,
                    .fd = fd,
                },
            };
        }

        pub static fn errnoSysP(rc: anytype, syscall: sys.Tag, file_path: anytype): @This()? {
            if (bun.meta.Item(@TypeOf(file_path)) == u16) {
                @compileError("Do not pass WString path to errnoSysP, it needs the path encoded as utf8");
            }
            if (comptime Environment.isWindows) {
                if (comptime @TypeOf(rc) == std.os.windows.NTSTATUS) {} else {
                    if (rc != 0) return null;
                }
            }
            const err_code = sys.getErrno(rc);
            if (err_code == .SUCCESS) return null;
            return @This(){
                // Always truncate
                .err = .{
                    .errno = translateToErrInt(err_code),
                    .syscall = syscall,
                    .path = bun.asByteSlice(file_path),
                },
            };
        }

        pub static fn errnoSysFP(rc: anytype, syscall: sys.Tag, fd: bun.FD, file_path: anytype): @This()? {
            if (comptime Environment.isWindows) {
                if (comptime @TypeOf(rc) == std.os.windows.NTSTATUS) {} else {
                    if (rc != 0) return null;
                }
            }
            const err_code = sys.getErrno(rc);
            if (err_code == .SUCCESS) return null;
            return @This(){
                // Always truncate
                .err = .{
                    .errno = translateToErrInt(err_code),
                    .syscall = syscall,
                    .fd = fd,
                    .path = bun.asByteSlice(file_path),
                },
            };
        }

        pub static fn errnoSysPD(rc: anytype, syscall: sys.Tag, file_path: anytype, dest: anytype): @This()? {
            if (bun.meta.Item(@TypeOf(file_path)) == u16) {
                @compileError("Do not pass WString path to errnoSysPD, it needs the path encoded as utf8");
            }
            if (comptime Environment.isWindows) {
                if (comptime @TypeOf(rc) == std.os.windows.NTSTATUS) {} else {
                    if (rc != 0) return null;
                }
            }
            const err_code = sys.getErrno(rc);
            if (err_code == .SUCCESS) return null;
            return @This(){
                // Always truncate
                .err = .{
                    .errno = translateToErrInt(err_code),
                    .syscall = syscall,
                    .path = bun.asByteSlice(file_path),
                    .dest = bun.asByteSlice(dest),
                },
            };
        }

        pub fn format(writer: *std.Io.Writer)! {
            return switch (_) {
                .result => writer.print("Result(...)", .{})?,
                .err e => writer.print("Error(" ++ bun.deprecated.autoFormatLabelFallback(ErrorType, "{any}") ++ ")", .{e})?,
            };
        }
    };
}

fn translateToErrInt(e: anytype): bun.sys.Error.Int {
    if (comptime @TypeOf(e) == bun.windows.NTSTATUS) {
        return @intFromEnum(bun.windows.translateNTStatusToErrno(e));
    }
    return @truncate(@intFromEnum(e));
}

import stat from "./node/Stat.zig";
import statfs from "./node/StatFS.zig";
import types from "./node/types.zig";

import bun from "bun";
const Environment = bun.Environment;
const jsc = bun.jsc;
const meta = bun.meta;
const sys = bun.sys;
const windows = bun.windows;

import std from "std";
const posix = std.posix;
