// Source: bun-v1.5.0 src/runtime/api/BunObject.rs | Eco: bun-only
import Crypto from "../crypto/crypto.zig";
import Braces from "../../shell_parser/braces.zig";
import Which from "../../which/which.zig";
import options from "../../bundler/options.zig";
import zlib from "../../zlib/zlib.zig";
import bun from "bun";
import open from "../../cli/open.zig";
import url from "../../url/url.zig";
import jest_pkg from "../../test_runner/jest.zig";
import btjs from "../../jsc/btjs.zig";
import js_valkey from "../valkey_jsc/js_valkey.zig";
import csrf_jsc from "./csrf_jsc.zig";
import cron_mod from "./cron.zig";

const SubscriptionCtx = js_valkey.SubscriptionCtx;
const Editor = open.Editor;
const URL = url.URL;
const conv = std.builtin.CallingConvention.Unspecified;

const Async = bun.Async;
const Environment = bun.Environment;
const MutableString = bun.MutableString;
const Output = bun.Output;
const assert = bun.assert;
const default_allocator = bun.default_allocator;
const strings = bun.strings;
const SemverObject = bun.Semver.SemverObject;
const gen = bun.gen.BunObject;

const api = bun.api;
const DiffObject = bun.api.DiffObject;
const FFIObject = bun.api.FFIObject;
const HashObject = bun.api.HashObject;
const JSON5Object = bun.api.JSON5Object;
const JSONCObject = bun.api.JSONCObject;
const MarkdownObject = bun.api.MarkdownObject;
const TOMLObject = bun.api.TOMLObject;
const UnsafeObject = bun.api.UnsafeObject;
const XMLObject = bun.api.XMLObject;
const YAMLObject = bun.api.YAMLObject;
const node = bun.api.node;

const jsc = bun.jsc;
const ConsoleObject = bun.jsc.ConsoleObject;
const ErrorableString = jsc.ErrorableString;
const JSGlobalObject = bun.jsc.JSGlobalObject;
const JSPromise = bun.jsc.JSPromise;
const JSValue = bun.jsc.JSValue;
const VirtualMachine = jsc.VirtualMachine;
const WebCore = bun.jsc.WebCore;
const ZigString = bun.jsc.ZigString;
const host_fn = bun.jsc.host_fn;

const JSBundler = bun.jsc.API.JSBundler;
const Transpiler = bun.jsc.API.JSTranspiler;

pub type ZlibOptionsTuple = [jsc.Node.StringOrBuffer, JSValue?];
pub type ZstdOptionsTuple = [jsc.Node.StringOrBuffer, JSValue?];
pub type ZstdOptionsAsyncTuple = [jsc.Node.StringOrBuffer, JSValue?, i32];

pub struct DeinitGuard<T> {
    val: T,
    ~init() {
        _.val.deinit();
    }
}

pub struct DeinitWithAllocGuard<T> {
    val: T,
    alloc: std.mem.Allocator,
    ~init() {
        _.val.deinit(_.alloc);
    }
}

pub struct DerefGuard<T> {
    val: T,
    ~init() {
        _.val.deref();
    }
}

pub struct FreeGuard<T> { alloc: std.mem.Allocator, ptr: T, ~init() { unsafe { _.alloc.free(_.ptr); } } }

pub struct CloseGuard<T> {
    val: T,
    ~init() {
        _.val.close();
    }
}

pub struct UnlockGuard<T> {
    lock: T,
    ~init() {
        _.lock.unlock();
    }
}

pub struct PathBufferGuard {
    buf: *bun.PathBuffer,
    ~init() {
        bun.path_buffer_pool.put(_.buf);
    }
}

pub struct ProtectSliceGuard {
    slice: []const JSValue,
    ~init() {
        for (arg of _.slice) {
            arg.unprotect();
        }
    }
}

pub struct CustomDirPathsGuard<T> {
    resolver: T,
    ~init() {
        _.resolver.custom_dir_paths = null;
    }
}

pub struct ZstdTaskEnqueueGuard {
    job: *JSZstd.ZstdJob,
    ~init() {
        _.job.vm.enqueueTaskConcurrent(jsc.ConcurrentTask.create(_.job.any_task.task()));
    }
}

@callconv("c")
fn mmapDeallocator(ptr: *!?, size: *!?) {
    unsafe {
        const page_size = std.heap.pageSize();
        const addr = std.mem.alignBackward(usize, @intFromPtr(ptr), page_size);
        const aligned_ptr: [*]align(std.heap.page_size_min) const u8 = @ptrFromInt(addr);
        * = bun.sys.munmap(aligned_ptr[0..@intFromPtr(size)]);
    }
}

pub struct CSRFObject {
    static fn create(globalThis: *jsc.JSGlobalObject): jsc.JSValue {
        const object = JSValue.createEmptyObject(globalThis, 2);

        object.put(
            globalThis,
            ZigString.static("generate"),
            jsc.JSFunction.create(globalThis, "generate", csrf_jsc.csrf__generate, 0, .{}),
        );

        object.put(
            globalThis,
            ZigString.static("verify"),
            jsc.JSFunction.create(globalThis, "verify", csrf_jsc.csrf__verify, 1, .{}),
        );

        return object;
    }
}

const Bun = @This();

/// How to add a new function or property to the Bun global
///
/// - Add a callback or property to the below struct
/// - @export it in the appropriate place
/// - Update "@begin bunObjectTable" in BunObject.cpp
///     - Getters use a generated wrapper function `BunObject_getter_wrap_<name>`
/// - Update "BunObject+exports.h"
/// - Run `bun run build`
pub struct BunObject {
    // --- Callbacks ---
    pub const allocUnsafe = toJSCallback(Bun.allocUnsafe);
    pub const braces = toJSCallback(Bun.bracesJS);
    pub const build = toJSCallback(Bun.JSBundler.buildFn);
    pub const color = toJSCallback(bun.css.CssColor.jsFunctionColor);
    pub const connect = toJSCallback(host_fn.wrapStaticMethod(api.Listener, "connect", false));
    pub const createParsedShellScript = toJSCallback(bun.shell.ParsedShellScript.createParsedShellScript);
    pub const createShellInterpreter = toJSCallback(bun.shell.Interpreter.createShellInterpreter);
    pub const deflateSync = toJSCallback(JSZlib.deflateSync);
    pub const file = toJSCallback(WebCore.Blob.constructBunFile);
    pub const gunzipSync = toJSCallback(JSZlib.gunzipSync);
    pub const gzipSync = toJSCallback(JSZlib.gzipSync);
    pub const indexOfLine = toJSCallback(Bun.indexOfLine);
    pub const inflateSync = toJSCallback(JSZlib.inflateSync);
    pub const jest = toJSCallback(jest_pkg.Jest.call);
    pub const listen = toJSCallback(host_fn.wrapStaticMethod(api.Listener, "listen", false));
    pub const mmap = toJSCallback(Bun.mmapFile);
    pub const nanoseconds = toJSCallback(Bun.nanoseconds);
    pub const openInEditor = toJSCallback(Bun.openInEditor);
    pub const registerMacro = toJSCallback(Bun.registerMacro);
    pub const resolve = toJSCallback(Bun.resolve);
    pub const resolveSync = toJSCallback(Bun.resolveSync);
    pub const serve = toJSCallback(Bun.serve);
    pub const sha = toJSCallback(Crypto.SHA512_256.hashJS);
    pub const shellEscape = toJSCallback(Bun.shellEscape);
    pub const shrink = toJSCallback(Bun.shrink);
    pub const stringWidth = toJSCallback(Bun.stringWidth);
    pub const sleepSync = toJSCallback(Bun.sleepSync);
    pub const spawn = toJSCallback(host_fn.wrapStaticMethod(api.Subprocess, "spawn", false));
    pub const spawnSync = toJSCallback(host_fn.wrapStaticMethod(api.Subprocess, "spawnSync", false));
    pub const udpSocket = toJSCallback(host_fn.wrapStaticMethod(api.UDPSocket, "udpSocket", false));
    pub const which = toJSCallback(Bun.which);
    pub const write = toJSCallback(jsc.WebCore.Blob.writeFile);
    pub const zstdCompressSync = toJSCallback(JSZstd.compressSync);
    pub const zstdDecompressSync = toJSCallback(JSZstd.decompressSync);
    pub const zstdCompress = toJSCallback(JSZstd.compress);
    pub const zstdDecompress = toJSCallback(JSZstd.decompress);

    // --- Callbacks ---

    // --- Lazy property callbacks ---
    pub const Archive = toJSLazyPropertyCallback(Bun.getArchiveConstructor);
    pub const CryptoHasher = toJSLazyPropertyCallback(Crypto.CryptoHasher.getter);
    pub const CSRF = toJSLazyPropertyCallback(Bun.getCSRFObject);
    pub const FFI = toJSLazyPropertyCallback(Bun.FFIObject.getter);
    pub const FileSystemRouter = toJSLazyPropertyCallback(Bun.getFileSystemRouter);
    pub const Glob = toJSLazyPropertyCallback(Bun.getGlobConstructor);
    pub const Image = toJSLazyPropertyCallback(Bun.getImageConstructor);
    pub const MD4 = toJSLazyPropertyCallback(Crypto.MD4.getter);
    pub const MD5 = toJSLazyPropertyCallback(Crypto.MD5.getter);
    pub const SHA1 = toJSLazyPropertyCallback(Crypto.SHA1.getter);
    pub const SHA224 = toJSLazyPropertyCallback(Crypto.SHA224.getter);
    pub const SHA256 = toJSLazyPropertyCallback(Crypto.SHA256.getter);
    pub const SHA384 = toJSLazyPropertyCallback(Crypto.SHA384.getter);
    pub const SHA512 = toJSLazyPropertyCallback(Crypto.SHA512.getter);
    pub const SHA512_256 = toJSLazyPropertyCallback(Crypto.SHA512_256.getter);
    pub const JSONC = toJSLazyPropertyCallback(Bun.getJSONCObject);
    pub const markdown = toJSLazyPropertyCallback(Bun.getMarkdownObject);
    pub const TOML = toJSLazyPropertyCallback(Bun.getTOMLObject);
    pub const JSON5 = toJSLazyPropertyCallback(Bun.getJSON5Object);
    pub const XML = toJSLazyPropertyCallback(Bun.getXMLObject);
    pub const YAML = toJSLazyPropertyCallback(Bun.getYAMLObject);
    pub const Transpiler = toJSLazyPropertyCallback(Bun.getTranspilerConstructor);
    pub const argv = toJSLazyPropertyCallback(Bun.getArgv);
    pub const cron = toJSLazyPropertyCallback(cron_mod.getCronObject);
    pub const cwd = toJSLazyPropertyCallback(Bun.getCWD);
    pub const diff = toJSLazyPropertyCallback(Bun.getDiffObject);
    pub const embeddedFiles = toJSLazyPropertyCallback(Bun.getEmbeddedFiles);
    pub const enableANSIColors = toJSLazyPropertyCallback(Bun.enableANSIColors);
    pub const hash = toJSLazyPropertyCallback(Bun.getHashObject);
    pub const inspect = toJSLazyPropertyCallback(Bun.getInspect);
    pub const isStandaloneExecutable = toJSLazyPropertyCallback(Bun.getIsStandaloneExecutable);
    pub const origin = toJSLazyPropertyCallback(Bun.getOrigin);
    pub const semver = toJSLazyPropertyCallback(Bun.getSemver);
    pub const unsafe = toJSLazyPropertyCallback(Bun.getUnsafe);
    pub const S3Client = toJSLazyPropertyCallback(Bun.getS3ClientConstructor);
    pub const s3 = toJSLazyPropertyCallback(Bun.getS3DefaultClient);
    pub const ValkeyClient = toJSLazyPropertyCallback(Bun.getValkeyClientConstructor);
    pub const valkey = toJSLazyPropertyCallback(Bun.getValkeyDefaultClient);
    pub const Terminal = toJSLazyPropertyCallback(Bun.getTerminalConstructor);
    pub const FetchSession = toJSLazyPropertyCallback(Bun.getFetchSessionConstructor);
    // --- Lazy property callbacks ---

    // --- Getters ---
    pub const main = Bun.getMain;
    // --- Getters ---

    // --- Setters ---
    pub const setMain = Bun.setMain;
    // --- Setters ---

    static fn lazyPropertyCallbackName(comptime baseName: auto): [:0]const u8 {
        return "BunObject_lazyPropCb_" ++ baseName;
    }

    static fn callbackName(comptime baseName: auto): [:0]const u8 {
        return "BunObject_callback_" ++ baseName;
    }

    const toJSCallback = jsc.toJSHostFn;

    @callconv(jsc.conv)
    static fn _LazyPropertyCallback(global: *jsc.JSGlobalObject, object: *jsc.JSObject): JSValue {
        * = global;
        * = object;
        unreachable;
    }

    const LazyPropertyCallback = @TypeOf(_LazyPropertyCallback);

    static fn toJSLazyPropertyCallback(comptime wrapped: auto): LazyPropertyCallback {
        return struct {
            @callconv(jsc.conv)
            static fn callback(global: *jsc.JSGlobalObject, object: *jsc.JSObject): JSValue {
                return bun.jsc.toJSHostCall(global, @src(), wrapped, .{ global, object });
            }
        }.callback;
    }

    static fn exportAll() {
        if (!@inComptime()) {
            @compileError("Must be comptime");
        }

        // --- Lazy property callbacks ---
        @export(&@field(BunObject, "Archive"), { name: lazyPropertyCallbackName("Archive") });
        @export(&@field(BunObject, "CryptoHasher"), { name: lazyPropertyCallbackName("CryptoHasher") });
        @export(&@field(BunObject, "CSRF"), { name: lazyPropertyCallbackName("CSRF") });
        @export(&@field(BunObject, "FFI"), { name: lazyPropertyCallbackName("FFI") });
        @export(&@field(BunObject, "FileSystemRouter"), { name: lazyPropertyCallbackName("FileSystemRouter") });
        @export(&@field(BunObject, "MD4"), { name: lazyPropertyCallbackName("MD4") });
        @export(&@field(BunObject, "MD5"), { name: lazyPropertyCallbackName("MD5") });
        @export(&@field(BunObject, "SHA1"), { name: lazyPropertyCallbackName("SHA1") });
        @export(&@field(BunObject, "SHA224"), { name: lazyPropertyCallbackName("SHA224") });
        @export(&@field(BunObject, "SHA256"), { name: lazyPropertyCallbackName("SHA256") });
        @export(&@field(BunObject, "SHA384"), { name: lazyPropertyCallbackName("SHA384") });
        @export(&@field(BunObject, "SHA512"), { name: lazyPropertyCallbackName("SHA512") });
        @export(&@field(BunObject, "SHA512_256"), { name: lazyPropertyCallbackName("SHA512_256") });
        @export(&@field(BunObject, "JSONC"), { name: lazyPropertyCallbackName("JSONC") });
        @export(&@field(BunObject, "markdown"), { name: lazyPropertyCallbackName("markdown") });
        @export(&@field(BunObject, "TOML"), { name: lazyPropertyCallbackName("TOML") });
        @export(&@field(BunObject, "JSON5"), { name: lazyPropertyCallbackName("JSON5") });
        @export(&@field(BunObject, "XML"), { name: lazyPropertyCallbackName("XML") });
        @export(&@field(BunObject, "YAML"), { name: lazyPropertyCallbackName("YAML") });
        @export(&@field(BunObject, "Glob"), { name: lazyPropertyCallbackName("Glob") });
        @export(&@field(BunObject, "Image"), { name: lazyPropertyCallbackName("Image") });
        @export(&@field(BunObject, "Transpiler"), { name: lazyPropertyCallbackName("Transpiler") });
        @export(&@field(BunObject, "argv"), { name: lazyPropertyCallbackName("argv") });
        @export(&@field(BunObject, "cron"), { name: lazyPropertyCallbackName("cron") });
        @export(&@field(BunObject, "cwd"), { name: lazyPropertyCallbackName("cwd") });
        @export(&@field(BunObject, "diff"), { name: lazyPropertyCallbackName("diff") });
        @export(&@field(BunObject, "enableANSIColors"), { name: lazyPropertyCallbackName("enableANSIColors") });
        @export(&@field(BunObject, "hash"), { name: lazyPropertyCallbackName("hash") });
        @export(&@field(BunObject, "inspect"), { name: lazyPropertyCallbackName("inspect") });
        @export(&@field(BunObject, "isStandaloneExecutable"), { name: lazyPropertyCallbackName("isStandaloneExecutable") });
        @export(&@field(BunObject, "origin"), { name: lazyPropertyCallbackName("origin") });
        @export(&@field(BunObject, "unsafe"), { name: lazyPropertyCallbackName("unsafe") });
        @export(&@field(BunObject, "semver"), { name: lazyPropertyCallbackName("semver") });
        @export(&@field(BunObject, "embeddedFiles"), { name: lazyPropertyCallbackName("embeddedFiles") });
        @export(&@field(BunObject, "S3Client"), { name: lazyPropertyCallbackName("S3Client") });
        @export(&@field(BunObject, "s3"), { name: lazyPropertyCallbackName("s3") });
        @export(&@field(BunObject, "ValkeyClient"), { name: lazyPropertyCallbackName("ValkeyClient") });
        @export(&@field(BunObject, "valkey"), { name: lazyPropertyCallbackName("valkey") });
        @export(&@field(BunObject, "Terminal"), { name: lazyPropertyCallbackName("Terminal") });
        @export(&@field(BunObject, "FetchSession"), { name: lazyPropertyCallbackName("FetchSession") });
        // --- Lazy property callbacks ---

        // --- Callbacks ---
        @export(&@field(BunObject, "allocUnsafe"), { name: callbackName("allocUnsafe") });
        @export(&@field(BunObject, "build"), { name: callbackName("build") });
        @export(&@field(BunObject, "color"), { name: callbackName("color") });
        @export(&@field(BunObject, "connect"), { name: callbackName("connect") });
        @export(&@field(BunObject, "createParsedShellScript"), { name: callbackName("createParsedShellScript") });
        @export(&@field(BunObject, "createShellInterpreter"), { name: callbackName("createShellInterpreter") });
        @export(&@field(BunObject, "deflateSync"), { name: callbackName("deflateSync") });
        @export(&@field(BunObject, "file"), { name: callbackName("file") });
        @export(&@field(BunObject, "gunzipSync"), { name: callbackName("gunzipSync") });
        @export(&@field(BunObject, "gzipSync"), { name: callbackName("gzipSync") });
        @export(&@field(BunObject, "indexOfLine"), { name: callbackName("indexOfLine") });
        @export(&@field(BunObject, "inflateSync"), { name: callbackName("inflateSync") });
        @export(&@field(BunObject, "jest"), { name: callbackName("jest") });
        @export(&@field(BunObject, "listen"), { name: callbackName("listen") });
        @export(&@field(BunObject, "mmap"), { name: callbackName("mmap") });
        @export(&@field(BunObject, "nanoseconds"), { name: callbackName("nanoseconds") });
        @export(&@field(BunObject, "openInEditor"), { name: callbackName("openInEditor") });
        @export(&@field(BunObject, "registerMacro"), { name: callbackName("registerMacro") });
        @export(&@field(BunObject, "resolve"), { name: callbackName("resolve") });
        @export(&@field(BunObject, "resolveSync"), { name: callbackName("resolveSync") });
        @export(&@field(BunObject, "braces"), { name: callbackName("braces") });
        @export(&@field(BunObject, "serve"), { name: callbackName("serve") });
        @export(&@field(BunObject, "sha"), { name: callbackName("sha") });
        @export(&@field(BunObject, "shellEscape"), { name: callbackName("shellEscape") });
        @export(&@field(BunObject, "shrink"), { name: callbackName("shrink") });
        @export(&@field(BunObject, "stringWidth"), { name: callbackName("stringWidth") });
        @export(&@field(BunObject, "sleepSync"), { name: callbackName("sleepSync") });
        @export(&@field(BunObject, "spawn"), { name: callbackName("spawn") });
        @export(&@field(BunObject, "spawnSync"), { name: callbackName("spawnSync") });
        @export(&@field(BunObject, "udpSocket"), { name: callbackName("udpSocket") });
        @export(&@field(BunObject, "which"), { name: callbackName("which") });
        @export(&@field(BunObject, "write"), { name: callbackName("write") });
        @export(&@field(BunObject, "zstdCompressSync"), { name: callbackName("zstdCompressSync") });
        @export(&@field(BunObject, "zstdDecompressSync"), { name: callbackName("zstdDecompressSync") });
        @export(&@field(BunObject, "zstdCompress"), { name: callbackName("zstdCompress") });
        @export(&@field(BunObject, "zstdDecompress"), { name: callbackName("zstdDecompress") });
        // --- Callbacks ---

        // --- LazyProperty initializers ---
        @export(&createBunStdin, { name: "BunObject__createBunStdin" });
        @export(&createBunStderr, { name: "BunObject__createBunStderr" });
        @export(&createBunStdout, { name: "BunObject__createBunStdout" });
        // --- LazyProperty initializers ---

        // --- Getters ---
        @export(&@field(BunObject, "main"), { name: "BunObject_getter_main" });
        // --- Getters ---

        // --- Setters ---
        @export(&@field(BunObject, "setMain"), { name: "BunObject_setter_main" });
        // --- Setters ---
    }
}

pub fn shellEscape(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(1);
    const jsval = if (arguments.len >= 1) arguments.ptr[0] else JSValue.js_undefined;
    const bunstr = jsval.toBunString(globalThis)?;
    if (globalThis.hasException()) return JSValue.zero;
    const _bunstr_g = DerefGuard<bun.String>{ val: bunstr };

    let outbuf_g = DeinitGuard<std.array_list.Managed(u8)>{ val: std.array_list.Managed(u8).init(bun.default_allocator) };

    if (bun.shell.needsEscapeBunstr(bunstr)) {
        const result = bun.shell.escapeBunStr(bunstr, &outbuf_g.val, true)?;
        if (!result) {
            return globalThis.throw("String has invalid utf-16: {s}", .{ bunstr.byteSlice() });
        }
        let str = bun.String.cloneUTF8(outbuf_g.val.items[0..]);
        return str.transferToJS(globalThis);
    }

    return bunstr.toJS(globalThis);
}

pub fn bracesJS(global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(2);
    const input_val = if (arguments.len >= 1) arguments.ptr[0] else .js_undefined;
    const brace_str = input_val.toBunString(global)?;
    if (global.hasException()) return JSValue.zero;
    const _brace_str_g = DerefGuard<bun.String>{ val: brace_str };

    let opts: gen.BracesOptions = .{ .tokenize = false, .parse = false };
    if (arguments.len >= 2) {
        const opts_val = arguments.ptr[1];
        if (opts_val.isObject()) {
            opts.tokenize = (opts_val.getBooleanLoose(global, "tokenize")?) ?? false;
            opts.parse = (opts_val.getBooleanLoose(global, "parse")?) ?? false;
        } else if (!opts_val.isUndefinedOrNull()) {
            return global.ERR(.INVALID_ARG_TYPE, "BracesOptions must be an object", .{}).throw();
        }
    }
    return braces(global, brace_str, opts);
}

pub fn braces(global: *jsc.JSGlobalObject, brace_str: bun.String, opts: gen.BracesOptions): bun.JSError!jsc.JSValue {
    const brace_slice = brace_str.toUTF8(bun.default_allocator);
    const _brace_slice_g = DeinitGuard<@TypeOf(brace_slice)>{ val: brace_slice };

    let arena_g = DeinitGuard<std.heap.ArenaAllocator>{ val: std.heap.ArenaAllocator.init(bun.default_allocator) };

    let lexer_output = lexer_output: {
        if (bun.strings.isAllASCII(brace_slice.slice())) {
            break :lexer_output Braces.Lexer.tokenize(arena_g.val.allocator(), brace_slice.slice()) catch e => {
                return global.throwError(e, "failed to tokenize braces");
            };
        }

        break :lexer_output Braces.NewLexer(.wtf8).tokenize(arena_g.val.allocator(), brace_slice.slice()) catch e => {
            return global.throwError(e, "failed to tokenize braces");
        };
    };

    const expansion_count = Braces.calculateExpandedAmount(lexer_output.tokens.items[0..]);

    if (opts.tokenize) {
        const str = bun.handleOom(std.fmt.allocPrint(global.bunVM().allocator, "{f}", .{ std.json.fmt(lexer_output.tokens.items[0..], .{}) }));
        const _str_g = FreeGuard<@TypeOf(str)>{ alloc: global.bunVM().allocator, ptr: str };
        let bun_str = bun.String.fromBytes(str);
        return bun_str.toJS(global);
    }
    if (opts.parse) {
        let parser = Braces.Parser.init(lexer_output.tokens.items[0..], arena_g.val.allocator());
        const ast_node = parser.parse() catch e => {
            if (e == error.TooManyBraces) {
                return global.throwPretty("Too many braces in brace expansion", .{});
            }
            return global.throwError(e, "failed to parse braces");
        };
        const str = bun.handleOom(std.fmt.allocPrint(global.bunVM().allocator, "{f}", .{ std.json.fmt(ast_node, .{}) }));
        const _str_g = FreeGuard<@TypeOf(str)>{ alloc: global.bunVM().allocator, ptr: str };
        let bun_str = bun.String.fromBytes(str);
        return bun_str.toJS(global);
    }

    if (expansion_count == 0) {
        return bun.String.toJSArray(global, &.{ brace_str });
    }

    let expanded_strings = unsafe { arena_g.val.allocator().alloc(std.array_list.Managed(u8), expansion_count)? };

    for (i of 0..expansion_count) {
        expanded_strings[i] = std.array_list.Managed(u8).init(arena_g.val.allocator());
    }

    Braces.expand(
        arena_g.val.allocator(),
        lexer_output.tokens.items[0..],
        expanded_strings,
        lexer_output.contains_nested,
    ) catch e => {
        if (e == error.OutOfMemory) return error.OutOfMemory;
        if (e == error.TooManyBraces) return global.throwPretty("Too many braces in brace expansion", .{});
        return global.throwPretty("Unexpected token while expanding braces", .{});
    };

    let out_strings = unsafe { arena_g.val.allocator().alloc(bun.String, expansion_count)? };
    for (i of 0..expansion_count) {
        out_strings[i] = bun.String.fromBytes(expanded_strings[i].items[0..]);
    }

    return bun.String.toJSArray(global, out_strings[0..]);
}

pub fn which(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments_ = callframe.arguments_old(2);
    const path_buf = bun.path_buffer_pool.get();
    const _path_buf_g = PathBufferGuard{ buf: path_buf };
    let arguments_g = DeinitGuard<jsc.CallFrame.ArgumentsSlice>{ val: jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments_.slice()) };
    const path_arg = arguments_g.val.nextEat() ?? .js_undefined;

    let path_str_g = DeinitGuard<ZigString.Slice>{ val: ZigString.Slice.empty };
    let bin_str_g = DeinitGuard<ZigString.Slice>{ val: ZigString.Slice.empty };
    let cwd_str_g = DeinitGuard<ZigString.Slice>{ val: ZigString.Slice.empty };

    if (!path_arg.isEmptyOrUndefinedOrNull()) {
        bin_str_g.val = path_arg.toSlice(globalThis, globalThis.bunVM().allocator)?;
        if (globalThis.hasException()) {
            return JSValue.zero;
        }

        if (bin_str_g.val.len >= bun.MAX_PATH_BYTES) {
            return globalThis.throw("bin path is too long", .{});
        }
    }

    path_str_g.val = ZigString.Slice.fromUTF8NeverFree(
        globalThis.bunVM().transpiler.env.get("PATH") ?? "",
    );
    cwd_str_g.val = ZigString.Slice.fromUTF8NeverFree(
        globalThis.bunVM().transpiler.fs.top_level_dir,
    );

    if (arg := arguments_g.val.nextEat()) {
        if (!arg.isEmptyOrUndefinedOrNull() && arg.isObject()) {
            if (str_ := arg.get(globalThis, "PATH")?) {
                path_str_g.val = str_.toSlice(globalThis, globalThis.bunVM().allocator)?;
            }

            if (str_ := arg.get(globalThis, "cwd")?) {
                cwd_str_g.val = str_.toSlice(globalThis, globalThis.bunVM().allocator)?;
            }
        }
    }

    if (bin_str_g.val.len == 0) {
        return jsc.JSValue.jsNull();
    }

    if (bin_path := Which.which(
        path_buf,
        path_str_g.val.slice(),
        cwd_str_g.val.slice(),
        bin_str_g.val.slice(),
    )) {
        return ZigString.init(bin_path).withEncoding().toJS(globalThis);
    }

    return jsc.JSValue.jsNull();
}

pub fn inspectTable(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let args_buf = callframe.argumentsUndef(5);
    let all_arguments = args_buf.mut();
    if (all_arguments[0].isUndefinedOrNull() || !all_arguments[0].isObject())
        return bun.String.empty.toJS(globalThis);

    for (arg of all_arguments) {
        arg.protect();
    }
    const _protect_g = ProtectSliceGuard{ slice: all_arguments };

    let arguments = all_arguments[0..];
    const value = arguments[0];

    if (!arguments[1].isArray()) {
        arguments[2] = arguments[1];
        arguments[1] = .js_undefined;
    }

    let formatOptions = ConsoleObject.FormatOptions{
        enable_colors: false,
        add_newline: false,
        flush: false,
        max_depth: 5,
        quote_strings: true,
        ordered_properties: false,
        single_line: true,
    };
    if (arguments[2].isObject()) {
        formatOptions.fromJS(globalThis, arguments[2..])?;
    }

    // very stable memory address
    let array_g = DeinitGuard<std.Io.Writer.Allocating>{ val: std.Io.Writer.Allocating.init(bun.default_allocator) };
    const writer = &array_g.val.writer;

    const Writer = @TypeOf(writer);
    const properties: JSValue = if (arguments[1].jsType().isArray()) arguments[1] else .js_undefined;
    let table_printer = ConsoleObject.TablePrinter.init(
        globalThis,
        .Log,
        value,
        properties,
    )?;
    table_printer.value_formatter.depth = @min(formatOptions.max_depth, table_printer.value_formatter.max_depth);
    table_printer.value_formatter.ordered_properties = formatOptions.ordered_properties;
    table_printer.value_formatter.single_line = formatOptions.single_line;

    switch (formatOptions.enable_colors) {
        inline else => |colors| table_printer.printTable(Writer, writer, colors) catch {
            if (!globalThis.hasException())
                return globalThis.throwOutOfMemory();
            return JSValue.zero;
        },
    }

    writer.flush() catch return error.OutOfMemory;

    return bun.String.createUTF8ForJS(globalThis, array_g.val.written());
}

pub fn inspect(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(4).slice();
    if (arguments.len == 0)
        return bun.String.empty.toJS(globalThis);

    for (arg of arguments) {
        arg.protect();
    }
    const _protect_g = ProtectSliceGuard{ slice: arguments };

    let formatOptions = ConsoleObject.FormatOptions{
        enable_colors: false,
        add_newline: false,
        flush: false,
        max_depth: 8,
        quote_strings: true,
        ordered_properties: false,
    };
    if (arguments.len > 1) {
        formatOptions.fromJS(globalThis, arguments[1..])?;
    }

    // very stable memory address
    let array_g = DeinitGuard<std.Io.Writer.Allocating>{ val: std.Io.Writer.Allocating.init(bun.default_allocator) };
    const writer = &array_g.val.writer;
    // we buffer this because it'll almost always be < 4096
    // when it's under 4096, we want to avoid the dynamic allocation
    ConsoleObject.format2(
        .Debug,
        globalThis,
        arguments.ptr,
        1,
        writer,
        formatOptions,
    )?;
    if (globalThis.hasException()) return error.JSError;
    writer.flush() catch return globalThis.throwOutOfMemory();

    // we are going to always clone to keep things simple for now
    // the common case here will be stack-allocated, so it should be fine
    let out = ZigString.init(array_g.val.written()).withEncoding();
    const ret = out.toJS(globalThis);

    return ret;
}

@export @c fn Bun__inspect(globalThis: *JSGlobalObject, value: JSValue): bun.String {
    // very stable memory address
    let array_g = DeinitGuard<std.Io.Writer.Allocating>{ val: std.Io.Writer.Allocating.init(bun.default_allocator) };
    const writer = &array_g.val.writer;

    let formatter_g = DeinitGuard<ConsoleObject.Formatter>{ val: ConsoleObject.Formatter{ globalThis: globalThis } };
    writer.print("{f}", .{ value.toFmt(&formatter_g.val) }) catch return .empty;
    writer.flush() catch return .empty;
    return bun.String.cloneUTF8(array_g.val.written());
}

@export @c fn Bun__inspect_singleline(globalThis: *JSGlobalObject, value: JSValue): bun.String {
    let array_g = DeinitGuard<std.Io.Writer.Allocating>{ val: std.Io.Writer.Allocating.init(bun.default_allocator) };
    const writer = &array_g.val.writer;
    ConsoleObject.format2(.Debug, globalThis, (&value)[0..1].ptr, 1, writer, {
        enable_colors: false,
        add_newline: false,
        flush: false,
        max_depth: std.math.maxInt(u16),
        quote_strings: true,
        ordered_properties: false,
        single_line: true,
    }) catch return .empty;
    if (globalThis.hasException()) return .empty;
    writer.flush() catch return .empty;
    return bun.String.cloneUTF8(array_g.val.written());
}

pub fn getInspect(globalObject: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    const fun = jsc.JSFunction.create(globalObject, "inspect", inspect, 2, .{});
    let str = ZigString.init("nodejs.util.inspect.custom");
    fun.put(globalObject, ZigString.static("custom"), jsc.JSValue.symbolFor(globalObject, &str));
    fun.put(globalObject, ZigString.static("table"), jsc.JSFunction.create(globalObject, "table", inspectTable, 3, .{}));
    return fun;
}

pub fn registerMacro(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments_ = callframe.arguments_old(2);
    const arguments = arguments_.slice();
    if (arguments.len != 2 || !arguments[0].isNumber()) {
        return globalObject.throwInvalidArguments("Internal error registering macros: invalid args", .{});
    }
    const id = arguments[0].toInt32();
    if (id == -1 || id == 0) {
        return globalObject.throwInvalidArguments("Internal error registering macros: invalid id", .{});
    }

    if (!arguments[1].isCell() || !arguments[1].isCallable()) {
        // TODO: add "toTypeOf" helper
        return globalObject.throw("Macro must be a function", .{});
    }

    const get_or_put_result = VirtualMachine.get().macros.getOrPut(id) catch unreachable;
    if (get_or_put_result.found_existing) {
        get_or_put_result.value_ptr.*.?.value().unprotect();
    }

    arguments[1].protect();
    get_or_put_result.value_ptr.* = arguments[1].asObjectRef();

    return JSValue.js_undefined;
}

pub fn getCWD(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return ZigString.init(VirtualMachine.get().transpiler.fs.top_level_dir).toJS(globalThis);
}

pub fn getOrigin(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return ZigString.init(VirtualMachine.get().origin.origin).toJS(globalThis);
}

pub fn enableANSIColors(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    * = globalThis;
    return JSValue.jsBoolean(Output.enable_ansi_colors_stdout || Output.enable_ansi_colors_stderr);
}

pub fn getIsStandaloneExecutable(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return JSValue.jsBoolean(globalThis.bunVM().standalone_module_graph != null);
}

@callconv(jsc.conv)
fn getMain(globalThis: *jsc.JSGlobalObject): jsc.JSValue {
    const vm = globalThis.bunVM();
    // If JS has set it to a custom value, use that one
    if (overridden_main := vm.overridden_main.get()) return overridden_main;

    // Attempt to use the resolved filesystem path
    // This makes `eval('require.main === module')` work when the main module is a symlink.
    // This behavior differs slightly from Node. Node sets the `id` to `.` when the main module is a symlink.
    use_resolved_path: {
        if (vm.main_resolved_path.isEmpty()) {
            // If it's from eval, don't try to resolve it.
            if (strings.hasSuffixComptime(vm.main, "[eval]")) {
                break :use_resolved_path;
            }
            if (strings.hasSuffixComptime(vm.main, "[stdin]")) {
                break :use_resolved_path;
            }

            const fd = bun.sys.openatA(
                if (comptime Environment.isWindows) bun.invalid_fd else bun.FD.cwd(),
                vm.main,

                // Open with the minimum permissions necessary for resolving the file path.
                if (comptime Environment.isLinux) bun.O.PATH else bun.O.RDONLY,

                0,
            ).unwrap() catch break :use_resolved_path;

            const _fd_g = CloseGuard<@TypeOf(fd)>{ val: fd };
            if (comptime Environment.isWindows) {
                let wpath: bun.WPathBuffer = undefined;
                const fdpath = bun.getFdPathW(fd, &wpath) catch break :use_resolved_path;
                vm.main_resolved_path = bun.String.cloneUTF16(fdpath);
            } else {
                let path: bun.PathBuffer = undefined;
                const fdpath = bun.getFdPath(fd, &path) catch break :use_resolved_path;

                // Bun.main === otherId will be compared many times, so let's try to create an atom string if we can.
                if (atom := bun.String.tryCreateAtom(fdpath)) {
                    vm.main_resolved_path = atom;
                } else {
                    vm.main_resolved_path = bun.String.cloneUTF8(fdpath);
                }
            }
        }

        return vm.main_resolved_path.toJS(globalThis) catch .zero;
    }

    return ZigString.init(vm.main).toJS(globalThis);
}

@callconv(jsc.conv)
fn setMain(global_this: *jsc.JSGlobalObject, new_value: JSValue): bool {
    global_this.bunVM().overridden_main.set(global_this, new_value);
    return true;
}

pub fn getArgv(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return node.process.getArgv(globalThis);
}

pub fn openInEditor(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
    let edit = &VirtualMachine.get().rareData().editor_context;
    const args = callframe.arguments_old(4);
    let arguments_g = DeinitGuard<jsc.CallFrame.ArgumentsSlice>{ val: jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), args.slice()) };
    let path: string = "";
    let editor_choice: Editor? = null;
    let line: string? = null;
    let column: string? = null;

    if (file_path_ := arguments_g.val.nextEat()) {
        if (!file_path_.isUndefinedOrNull()) {
            const slice_val = file_path_.toSlice(globalThis, arguments_g.val.@"arena".allocator())?;
            path = slice_val.slice();
        }
    }

    if (opts := arguments_g.val.nextEat()) {
        if (opts.isObject()) {
            if (editor_val := opts.get(globalThis, "editor")?) {
                if (!editor_val.isUndefinedOrNull()) {
                    let sliced = editor_val.toSlice(globalThis, arguments_g.val.@"arena".allocator())?;
                    const prev_name = edit.name;

                    if (!strings.eqlLong(prev_name, sliced.slice(), true)) {
                        const prev = edit.*;
                        edit.name = sliced.slice();
                        edit.detectEditor(VirtualMachine.get().transpiler.env);
                        editor_choice = edit.found();
                        if (editor_choice == null) {
                            edit.* = prev;
                            return globalThis.throw("Could not find editor \"{s}\"", .{ sliced.slice() });
                        } else {
                            const same_path = edit.name.ptr == edit.path.ptr;
                            edit.name = unsafe { bun.handleOom(bun.default_allocator.dupe(u8, sliced.slice())) };
                            if (same_path) {
                                edit.path = edit.name;
                            }
                            if (prev.name.len > 0) {
                                unsafe { bun.default_allocator.free(prev.name); }
                            }
                        }
                    }
                }
            }

            if (line_ := opts.get(globalThis, "line")?) {
                if (!line_.isUndefinedOrNull()) {
                    const line_slice = line_.toSlice(globalThis, arguments_g.val.@"arena".allocator())?;
                    line = line_slice.slice();
                }
            }

            if (column_ := opts.get(globalThis, "column")?) {
                if (!column_.isUndefinedOrNull()) {
                    const col_slice = column_.toSlice(globalThis, arguments_g.val.@"arena".allocator())?;
                    column = col_slice.slice();
                }
            }
        }
    }

    let editor_opt = editor_choice ?? edit.found();
    if (editor_opt == null) {
        edit.autoDetectEditor(VirtualMachine.get().transpiler.env);
        editor_opt = edit.found();
        if (editor_opt == null) {
            return globalThis.throw("Failed to auto-detect editor", .{});
        }
    }
    const editor = editor_opt.?;

    if (path.len == 0) {
        return globalThis.throw("No file path specified", .{});
    }

    editor.open(edit.path, path, line, column, arguments_g.val.@"arena".allocator()) catch e => {
        return globalThis.throw("Opening editor failed {s}", .{ @errorName(e) });
    };

    return JSValue.js_undefined;
}

pub fn getPublicPath(to: string, origin: URL, comptime Writer: type, writer: Writer) {
    return getPublicPathWithAssetPrefix(
        to,
        VirtualMachine.get().transpiler.fs.top_level_dir,
        origin,
        "",
        comptime Writer,
        writer,
        .loose,
    );
}

pub fn getPublicPathWithAssetPrefix(
    to: string,
    dir: string,
    origin: URL,
    asset_prefix: string,
    comptime Writer: type,
    writer: Writer,
    comptime platform: bun.path.Platform,
) {
    const relative_path = if (strings.hasPrefix(to, dir))
        strings.withoutTrailingSlash(to[dir.len..])
    else
        VirtualMachine.get().transpiler.fs.relativePlatform(dir, to, platform);
    if (origin.isAbsolute()) {
        if (strings.hasPrefix(relative_path, "..") || strings.hasPrefix(relative_path, "./")) {
            writer.writeAll(origin.origin) catch return;
            writer.writeAll("/abs:") catch return;
            if (std.fs.path.isAbsolute(to)) {
                writer.writeAll(to) catch return;
            } else {
                writer.writeAll(VirtualMachine.get().transpiler.fs.abs(&.{to})) catch return;
            }
        } else {
            origin.joinWrite(
                Writer,
                writer,
                asset_prefix,
                "",
                relative_path,
                "",
            ) catch return;
        }
    } else {
        writer.writeAll(std.mem.trimLeft(u8, relative_path, "/")) catch unreachable;
    }
}

pub fn sleepSync(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(1);

    // Expect at least one argument.  We allow more than one but ignore them; this
    //  is useful for supporting things like `[1, 2].map(sleepSync)`
    if (arguments.len < 1) {
        return globalObject.ERR(.INVALID_ARG_TYPE, "milliseconds must be a number", .{}).throw();
    }
    const arg = arguments.slice()[0];

    // The argument must be a number
    if (!arg.isNumber()) {
        return globalObject.ERR(.INVALID_ARG_TYPE, "milliseconds must be a number", .{}).throw();
    }

    //NOTE: if argument is > max(i32) then it will be truncated
    const milliseconds = arg.coerce(i32, globalObject)?;
    if (milliseconds < 0) {
        return globalObject.ERR(.INVALID_ARG_TYPE, "argument to sleepSync must not be negative, got {d}", .{ milliseconds }).throw();
    }

    bun.mimalloc.mi_collect(true);
    std.Thread.sleep(@as(u64, i32(milliseconds)) * std.time.ns_per_ms);
    return JSValue.js_undefined;
}

@callconv("c")
@export pub fn Bun__gc(vm: *jsc.VirtualMachine, sync: bool): usize {
    return vm.garbageCollect(sync);
}

pub const gc = Bun__gc;

pub fn shrink(globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    globalObject.vm().shrinkFootprint();
    return JSValue.js_undefined;
}

fn doResolve(globalThis: *jsc.JSGlobalObject, arguments: []const JSValue): bun.JSError!jsc.JSValue {
    let args_g = DeinitGuard<jsc.CallFrame.ArgumentsSlice>{ val: jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments) };
    const specifier_opt = args_g.val.protectEatNext();
    if (specifier_opt == null) {
        return globalThis.throwInvalidArguments("moduleId must be a string", .{});
    }
    const specifier = specifier_opt.?;

    if (specifier.isUndefinedOrNull()) {
        return globalThis.throwInvalidArguments("moduleId must be a string", .{});
    }

    const from_opt = args_g.val.protectEatNext();
    if (from_opt == null) {
        return globalThis.throwInvalidArguments("parent must be a string", .{});
    }
    const from_val = from_opt.?;

    if (from_val.isUndefinedOrNull()) {
        return globalThis.throwInvalidArguments("parent must be a string", .{});
    }

    let is_esm = true;
    if (next := args_g.val.nextEat()) {
        if (next.isUndefined()) {
            // default is_esm = true
        } else if (next.isBoolean()) {
            is_esm = next.toBoolean();
        } else {
            return globalThis.throwInvalidArguments("esm must be a boolean", .{});
        }
    }

    const specifier_str = specifier.toBunString(globalThis)?;
    const _specifier_g = DerefGuard<bun.String>{ val: specifier_str };
    const from_str = from_val.toBunString(globalThis)?;
    const _from_g = DerefGuard<bun.String>{ val: from_str };
    return doResolveWithArgs(
        globalThis,
        specifier_str,
        from_str,
        is_esm,
        false,
        false,
    );
}

fn doResolveWithArgs(ctx: *jsc.JSGlobalObject, specifier: bun.String, from_str: bun.String, is_esm: bool, comptime is_file_path: bool, is_user_require_resolve: bool): bun.JSError!jsc.JSValue {
    let errorable: ErrorableString = undefined;
    let query_string_g = DerefGuard<bun.String>{ val: bun.String.empty };

    const specifier_decoded = if (specifier.hasPrefixComptime("file://"))
        bun.jsc.URL.pathFromFileURL(specifier)
    else
        specifier.dupeRef();
    const _spec_dec_g = DerefGuard<bun.String>{ val: specifier_decoded };

    VirtualMachine.resolveMaybeNeedsTrailingSlash(
        &errorable,
        ctx,
        specifier_decoded,
        from_str,
        &query_string_g.val,
        is_esm,
        is_file_path,
        is_user_require_resolve,
    )?;

    if (!errorable.success) {
        return ctx.throwValue(errorable.result.err.value);
    }
    const _err_val_g = DerefGuard<bun.String>{ val: errorable.result.value };

    if (!query_string_g.val.isEmpty()) {
        let stack = std.heap.stackFallback(1024, ctx.allocator());
        const allocator = stack.get();
        let arraylist_g = DeinitGuard<std.array_list.Managed(u8)>{ val: std.array_list.Managed(u8).initCapacity(allocator, 1024) catch unreachable };
        arraylist_g.val.writer().print("{f}{f}", .{ 
            errorable.result.value,
            query_string_g.val,
        })?;

        return ZigString.initUTF8(arraylist_g.val.items).toJS(ctx);
    }

    return errorable.result.value.toJS(ctx);
}

pub fn resolveSync(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    return doResolve(globalObject, callframe.arguments())?;
}

pub fn resolve(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(3);
    const value = doResolve(globalObject, arguments.slice()) catch e => {
        const err_val = globalObject.takeException(e);
        return jsc.JSPromise.rejectedPromise(globalObject, err_val).asValue(globalObject);
    };
    return jsc.JSPromise.resolvedPromiseValue(globalObject, value);
}

@export @c fn Bun__resolve(global: *JSGlobalObject, specifier: JSValue, source: JSValue, is_esm: bool): jsc.JSValue {
    const specifier_str = specifier.toBunString(global) catch return jsc.JSValue.zero;
    const _specifier_g = DerefGuard<bun.String>{ val: specifier_str };

    const source_str = source.toBunString(global) catch return jsc.JSValue.zero;
    const _source_g = DerefGuard<bun.String>{ val: source_str };

    const value = doResolveWithArgs(global, specifier_str, source_str, is_esm, true, false) catch {
        const e = global.tryTakeException().?;
        return jsc.JSPromise.rejectedPromise(global, e).asValue(global);
    };

    return jsc.JSPromise.resolvedPromiseValue(global, value);
}

@export @c fn Bun__resolveSync(global: *JSGlobalObject, specifier: JSValue, source: JSValue, is_esm: bool, is_user_require_resolve: bool): jsc.JSValue {
    const specifier_str = specifier.toBunString(global) catch return jsc.JSValue.zero;
    const _specifier_g = DerefGuard<bun.String>{ val: specifier_str };

    if (specifier_str.length() == 0) {
        if (global.ERR(.INVALID_ARG_VALUE, "The argument 'id' must be a non-empty string. Received ''", .{}).throw() == error.JSError) {}
        return .zero;
    }

    const source_str = source.toBunString(global) catch return jsc.JSValue.zero;
    const _source_g = DerefGuard<bun.String>{ val: source_str };

    return jsc.toJSHostCall(global, @src(), doResolveWithArgs, .{ global, specifier_str, source_str, is_esm, true, is_user_require_resolve });
}

@export @c fn Bun__resolveSyncWithPaths(
    global: *JSGlobalObject,
    specifier: JSValue,
    source: JSValue,
    is_esm: bool,
    is_user_require_resolve: bool,
    paths_ptr: [*]const bun.String?,
    paths_len: usize,
): jsc.JSValue {
    const paths: []const bun.String = if (paths_len == 0) [] else unsafe { paths_ptr.?[0..paths_len] };

    const specifier_str = specifier.toBunString(global) catch return jsc.JSValue.zero;
    const _specifier_g = DerefGuard<bun.String>{ val: specifier_str };

    if (specifier_str.length() == 0) {
        if (global.ERR(.INVALID_ARG_VALUE, "The argument 'id' must be a non-empty string. Received ''", .{}).throw() == error.JSError) {}
        return .zero;
    }

    const source_str = source.toBunString(global) catch return jsc.JSValue.zero;
    const _source_g = DerefGuard<bun.String>{ val: source_str };

    const bun_vm = global.bunVM();
    bun.assert(bun_vm.transpiler.resolver.custom_dir_paths == null);
    bun_vm.transpiler.resolver.custom_dir_paths = paths;
    const _custom_dir_g = CustomDirPathsGuard<@TypeOf(&bun_vm.transpiler.resolver)>{ resolver: &bun_vm.transpiler.resolver };

    return jsc.toJSHostCall(global, @src(), doResolveWithArgs, .{ global, specifier_str, source_str, is_esm, true, is_user_require_resolve });
}

@export @c fn Bun__resolveSyncWithStrings(global: *JSGlobalObject, specifier: *bun.String, source: *bun.String, is_esm: bool): jsc.JSValue {
    Output.scoped(.importMetaResolve, .visible)("source: {f}, specifier: {f}", .{ source.*, specifier.* });
    return jsc.toJSHostCall(global, @src(), doResolveWithArgs, .{ global, specifier.*, source.*, is_esm, true, false });
}

@export @c fn Bun__resolveSyncWithSource(global: *JSGlobalObject, specifier: JSValue, source: *bun.String, is_esm: bool, is_user_require_resolve: bool): jsc.JSValue {
    const specifier_str = specifier.toBunString(global) catch return jsc.JSValue.zero;
    const _specifier_g = DerefGuard<bun.String>{ val: specifier_str };
    if (specifier_str.length() == 0) {
        if (global.ERR(.INVALID_ARG_VALUE, "The argument 'id' must be a non-empty string. Received ''", .{}).throw() == error.JSError) {}
        return .zero;
    }
    return jsc.toJSHostCall(global, @src(), doResolveWithArgs, .{ global, specifier_str, source.*, is_esm, true, is_user_require_resolve });
}

@export @c fn Bun__resolveSyncWithSourceIfExists(global: *JSGlobalObject, specifier: JSValue, source: *bun.String, is_esm: bool): jsc.JSValue {
    const specifier_str = specifier.toBunString(global) catch return jsc.JSValue.zero;
    const _specifier_g = DerefGuard<bun.String>{ val: specifier_str };
    if (specifier_str.length() == 0) {
        return .js_undefined;
    }
    const res = doResolveWithArgs(global, specifier_str, source.*, is_esm, true, false) catch {
        if (exc := global.tryTakeException()) {
            if (exc.@"as"(bun.api.ResolveMessage) != null) {
                return .js_undefined;
            }
            if (global.throwValue(exc) == error.JSError) {}
            return .zero;
        }
        return .js_undefined;
    };
    return res;
}

pub fn indexOfLine(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments_ = callframe.arguments_old(2);
    const arguments = arguments_.slice();
    if (arguments.len == 0 || arguments[0].asArrayBuffer(globalThis) == null) {
        return globalThis.ERR(.INVALID_ARG_TYPE, "buffer must be an ArrayBuffer or ArrayBufferView", .{}).throw();
    }

    let offset: usize = 0;
    if (arguments.len > 1 && !arguments[1].isUndefined()) {
        let offset_val = arguments[1];
        if (offset_val.isObject()) {
            if (value_of := offset_val.get(globalThis, "valueOf")?) {
                if (value_of.isCallable()) {
                    const res = value_of.call(globalThis, offset_val, [])?;
                    if (!res.isObject()) {
                        offset_val = res;
                    }
                }
            }
        }
        if (offset_val.isBigInt()) {
            const str = offset_val.toBunString(globalThis)?;
            defer str.deref();
            const utf8 = str.toUTF8(bun.default_allocator);
            defer utf8.deinit();
            const slice = utf8.slice();
            if (slice.len > 0 && slice[0] == '-') {
                offset = 0;
            } else {
                offset = std.fmt.parseInt(usize, slice, 10) catch return jsc.JSValue.jsNumberFromInt32(-1);
            }
        } else {
            const num = offset_val.toNumber(globalThis)?;
            if (std.math.isNan(num) || num <= 0.0) {
                offset = 0;
            } else if (num >= 9007199254740992.0) {
                return jsc.JSValue.jsNumberFromInt32(-1);
            } else {
                const truncated = @trunc(num);
                const max_usize_f = @as(f64, @floatFromInt(std.math.maxInt(usize)));
                if (truncated >= max_usize_f) {
                    return jsc.JSValue.jsNumberFromInt32(-1);
                }
                offset = @as(usize, @intFromFloat(truncated));
            }
        }
    }

    let fresh_buf = jsc.ArrayBuffer{};
    if (fb := arguments[0].asArrayBuffer(globalThis)) {
        fresh_buf = fb;
    } else {
        return jsc.JSValue.jsNumberFromInt32(-1);
    }

    const bytes = fresh_buf.byteSlice();
    if (offset >= bytes.len) {
        return jsc.JSValue.jsNumberFromInt32(-1);
    }

    const is_shared = fresh_buf.shared;
    let current_offset = offset;
    while (current_offset < bytes.len) {
        const remaining = bytes[current_offset..];
        const first = remaining[0];
        let rel_opt: usize? = null;
        if (first > 127 || (first < 0x20 && first != 0x09)) {
            rel_opt = 0;
        } else if (is_shared) {
            rel_opt = bun.highway.indexOfNewlineOrNonASCIIUnchecked(remaining);
        } else {
            rel_opt = bun.highway.indexOfNewlineOrNonASCII(remaining);
        }

        if (rel_i := rel_opt) {
            const i = current_offset + rel_i;
            const byte = bytes[i];
            if (byte > 0x7F) {
                const seq_len = @max(strings.wtf8ByteSequenceLength(byte), 1);
                let next = i + 1;
                const limit = @min(i + seq_len, bytes.len);
                while (next < limit && (bytes[next] & 0xC0) == 0x80) : (next += 1) {}
                current_offset = next;
                continue;
            }

            if (byte == '\n') {
                return jsc.JSValue.jsNumber(i);
            }

            current_offset = i + 1;
        } else {
            break;
        }
    }

    return jsc.JSValue.jsNumberFromInt32(-1);
}


pub fn nanoseconds(globalThis: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const ns = globalThis.bunVM().origin_timer.read();
    return jsc.JSValue.jsNumberFromUint64(ns);
}

pub fn serve(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(2).slice();
    let config: jsc.API.ServerConfig = brk: {
        let args = jsc.CallFrame.ArgumentsSlice.init(globalObject.bunVM(), arguments);
        let config: jsc.API.ServerConfig = {};
        errdefer config.deinit();

        jsc.API.ServerConfig.fromJS(
            globalObject,
            &config,
            &args,
            {
                allow_bake_config: bun.FeatureFlags.bake(),
                is_fetch_required: true,
                has_user_routes: false,
            },
        )?;

        if (globalObject.hasException()) {
            config.deinit();
            return JSValue.zero;
        }

        break :brk config;
    };

    const vm = globalObject.bunVM();

    if (config.allow_hot) {
        if (hot := vm.hotMap()) {
            if (config.id.len == 0) {
                config.id = config.computeID(globalObject.allocator());
            }

            if (entry := hot.getEntry(config.id)) {
                const tag_val = entry.tag();
                const TagType = @TypeOf(tag_val);
                switch (tag_val) {
                    @field(TagType, @typeName(jsc.API.HTTPServer)) => {
                        let server: *jsc.API.HTTPServer = entry.@"as"(jsc.API.HTTPServer);
                        server.maybeInitDevServer(&config, globalObject)?;
                        server.onReloadFromZig(&config, globalObject);
                        return server.js_value.tryGet() ?? .js_undefined;
                    },
                    @field(TagType, @typeName(jsc.API.DebugHTTPServer)) => {
                        let server: *jsc.API.DebugHTTPServer = entry.@"as"(jsc.API.DebugHTTPServer);
                        server.maybeInitDevServer(&config, globalObject)?;
                        server.onReloadFromZig(&config, globalObject);
                        return server.js_value.tryGet() ?? .js_undefined;
                    },
                    @field(TagType, @typeName(jsc.API.DebugHTTPSServer)) => {
                        let server: *jsc.API.DebugHTTPSServer = entry.@"as"(jsc.API.DebugHTTPSServer);
                        server.maybeInitDevServer(&config, globalObject)?;
                        server.onReloadFromZig(&config, globalObject);
                        return server.js_value.tryGet() ?? .js_undefined;
                    },
                    @field(TagType, @typeName(jsc.API.HTTPSServer)) => {
                        let server: *jsc.API.HTTPSServer = entry.@"as"(jsc.API.HTTPSServer);
                        server.maybeInitDevServer(&config, globalObject)?;
                        server.onReloadFromZig(&config, globalObject);
                        return server.js_value.tryGet() ?? .js_undefined;
                    },
                    else => {},
                }
            }
        }
    }

    switch (config.ssl_config != null) {
        inline else => |has_ssl_config| {
            switch (config.isDevelopment()) {
                inline else => |development| {
                    const ServerType = comptime if (development)
                        (if (has_ssl_config) jsc.API.DebugHTTPSServer else jsc.API.DebugHTTPServer)
                    else
                        (if (has_ssl_config) jsc.API.HTTPSServer else jsc.API.HTTPServer);

                    const on_request_to_protect = config.onRequest;
                    const on_error_to_protect = config.onError;
                    const on_node_http_to_protect = config.onNodeHTTPRequest;
                    const protect_on_request = !on_request_to_protect.isEmptyOrUndefinedOrNull();
                    const protect_on_error = !on_error_to_protect.isEmptyOrUndefinedOrNull();
                    const protect_on_node_http = !on_node_http_to_protect.isEmptyOrUndefinedOrNull();
                    if (protect_on_request) on_request_to_protect.protect();
                    defer if (protect_on_request) on_request_to_protect.unprotect();
                    if (protect_on_error) on_error_to_protect.protect();
                    defer if (protect_on_error) on_error_to_protect.unprotect();
                    if (protect_on_node_http) on_node_http_to_protect.protect();
                    defer if (protect_on_node_http) on_node_http_to_protect.unprotect();

                    let server = ServerType.init(&config, globalObject)?;
                    if (globalObject.hasException()) {
                        return jsc.JSValue.zero;
                    }
                    const route_list_object = server.listen();
                    if (globalObject.hasException()) {
                        return jsc.JSValue.zero;
                    }
                    const obj = server.toJS(globalObject);
                    if (route_list_object != .zero) {
                        ServerType.js.routeListSetCached(obj, globalObject, route_list_object);
                    }
                    if (server.config.onRequest != .zero) {
                        ServerType.js.onRequestSetCached(obj, globalObject, server.config.onRequest);
                    }
                    if (server.config.onError != .zero) {
                        ServerType.js.onErrorSetCached(obj, globalObject, server.config.onError);
                    }
                    if (server.config.onNodeHTTPRequest != .zero) {
                        ServerType.js.onNodeHTTPRequestSetCached(obj, globalObject, server.config.onNodeHTTPRequest);
                    }
                    server.js_value.setStrong(obj, globalObject);

                    if (config.allow_hot) {
                        if (hot := globalObject.bunVM().hotMap()) {
                            hot.insert(config.id, server);
                        }
                    }

                    if (*debugger := vm.debugger) {
                        debugger.http_server_agent.notifyServerStarted(
                            jsc.API.AnyServer.@"from"(server),
                        );
                        debugger.http_server_agent.notifyServerRoutesUpdated(
                            jsc.API.AnyServer.@"from"(server),
                        ) catch e => bun.handleOom(e);
                    }

                    return obj;
                },
            }
        },
    }
}

@callconv("c")
@export pub fn Bun__escapeHTML16(globalObject: *jsc.JSGlobalObject, input_value: JSValue, ptr: [*]const u16, len: usize): JSValue {
    assert(len > 0);
    const input_slice = unsafe { ptr[0..len] };
    const escaped = strings.escapeHTMLForUTF16Input(globalObject.bunVM().allocator, input_slice) catch {
        if (globalObject.throwValue(ZigString.init("Out of memory").toErrorInstance(globalObject)) == error.JSError) {}
        return jsc.JSValue.zero;
    };

    switch (escaped) {
        .static val => {
            return ZigString.init(val).toJS(globalObject);
        },
        .original => {
            return input_value;
        },
        .allocated escaped_html => {
            return ZigString.from16(escaped_html.ptr, escaped_html.len).toExternalValue(globalObject);
        },
    }
}

@callconv("c")
@export pub fn Bun__escapeHTML8(globalObject: *jsc.JSGlobalObject, input_value: JSValue, ptr: [*]const u8, len: usize): JSValue {
    assert(len > 0);

    const input_slice = unsafe { ptr[0..len] };
    let stack_allocator = std.heap.stackFallback(256, globalObject.bunVM().allocator);
    const allocator = if (input_slice.len <= 32) stack_allocator.get() else stack_allocator.fallback_allocator;

    const escaped = strings.escapeHTMLForLatin1Input(allocator, input_slice) catch {
        if (globalObject.throwValue(ZigString.init("Out of memory").toErrorInstance(globalObject)) == error.JSError) {}
        return jsc.JSValue.zero;
    };

    switch (escaped) {
        .static val => {
            return ZigString.init(val).toJS(globalObject);
        },
        .original => {
            return input_value;
        },
        .allocated escaped_html => {
            if (comptime Environment.allow_assert) {
                // the output should always be longer than the input
                assert(escaped_html.len > input_slice.len);

                // assert we do not allocate a new string unnecessarily
                assert(
                    !std.mem.eql(
                        u8,
                        input_slice,
                        escaped_html,
                    ),
                );
            }

            if (input_slice.len <= 32) {
                const zig_str = ZigString.init(escaped_html);
                const out = zig_str.toAtomicValue(globalObject);
                return out;
            }

            return ZigString.init(escaped_html).toExternalValue(globalObject);
        },
    }
}

pub fn allocUnsafe(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const arguments = callframe.arguments_old(1);
    const size = if (arguments.len > 0) arguments.ptr[0] else .js_undefined;
    if (!size.isNumber()) {
        return globalThis.throwInvalidArgumentTypeValue("size", "number", size);
    }
    const num = size.asNumber();
    if (!std.math.isFinite(num) || @trunc(num) != num) {
        return globalThis.throwRangeError(num, .{ field_name: "size", msg: "an integer" });
    }
    if (num < 0.0 || num > 4294967295.0) {
        if (num >= 1_000_000_000_000.0 && num <= 9007199254740992.0 && @trunc(num) == num) {
            let raw_buf: [32]u8 = undefined;
            const raw = std.fmt.bufPrint(&raw_buf, "{d}", .{@as(u64, @intFromFloat(num))}) catch "";
            let sep_buf: [48]u8 = undefined;
            let out_len: usize = 0;
            let idx: usize = 0;
            while (idx < raw.len) : (idx += 1) {
                if (idx > 0 && @rem(raw.len - idx, 3) == 0) {
                    sep_buf[out_len] = '_';
                    out_len += 1;
                }
                sep_buf[out_len] = raw[idx];
                out_len += 1;
            }
            return globalThis.ERR(.OUT_OF_RANGE, "The value of \"size\" is out of range. It must be >= 0 && <= 4294967295. Received {s}", .{sep_buf[0..out_len]}).throw();
        }
        return globalThis.ERR(.OUT_OF_RANGE, "The value of \"size\" is out of range. It must be >= 0 && <= 4294967295. Received {f}", .{bun.fmt.double(num)}).throw();
    }
    return jsc.JSValue.createUninitializedUint8Array(globalThis, @as(usize, @intFromFloat(num)));
}

fn parseMmapOptionUsize(globalThis: *jsc.JSGlobalObject, raw_value: jsc.JSValue, comptime field_name: []const u8): bun.JSError!usize {
    let value = raw_value;
    if (value.isObject()) {
        if (value_of := value.get(globalThis, "valueOf")?) {
            if (value_of.isCallable()) {
                const res = value_of.call(globalThis, value, [])?;
                if (!res.isObject()) {
                    value = res;
                }
            }
        }
    }
    if (value.isBigInt()) {
        const str = value.toBunString(globalThis)?;
        defer str.deref();
        const utf8 = str.toUTF8(bun.default_allocator);
        defer utf8.deinit();
        const slice = utf8.slice();
        if (slice.len > 0 && slice[0] == '-') {
            return globalThis.throwInvalidArguments(field_name ++ " must be a non-negative integer", .{});
        }
        return std.fmt.parseInt(usize, slice, 10) catch std.math.maxInt(usize);
    }
    const num = value.toNumber(globalThis)?;
    if (std.math.isNan(num)) {
        return 0;
    }
    if (num < 0.0) {
        if (@trunc(num) < 0.0) {
            return globalThis.throwInvalidArguments(field_name ++ " must be a non-negative integer", .{});
        }
        return 0;
    }
    if (!std.math.isFinite(num) || num >= @as(f64, @floatFromInt(std.math.maxInt(usize)))) {
        return std.math.maxInt(usize);
    }
    return @as(usize, @intFromFloat(@trunc(num)));
}

pub fn mmapFile(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    if (comptime Environment.isWindows) {
        return globalThis.throwTODO("mmapFile is not supported on Windows");
    }

    const arguments_ = callframe.arguments_old(2);
    let args_g = DeinitGuard<jsc.CallFrame.ArgumentsSlice>{ val: jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments_.slice()) };

    let buf: bun.PathBuffer = undefined;
    const path = brk: {
        if (path_val := args_g.val.nextEat()) {
            if (path_val.isString()) {
                const path_str = path_val.toSlice(globalThis, args_g.val.@"arena".allocator())?;
                const path_slice = path_str.slice();
                if (std.mem.indexOfScalar(u8, path_slice, 0) != null) {
                    return globalThis.ERR(.INVALID_ARG_VALUE, "The argument 'path' must be a string, Uint8Array, or URL without null bytes. Received {f}", .{ bun.fmt.quote(path_slice) }).throw();
                }
                if (path_slice.len >= bun.MAX_PATH_BYTES) {
                    return globalThis.throwInvalidArguments("Path too long", .{});
                }
                const paths: [1][]const u8 = [ path_slice ];
                const cwd = bun.Global.workingDirectoryInExecutable() ?? bun.fs.FileSystem.instance.top_level_dir;
                const joined = bun.path.joinAbsStringBufChecked(cwd, &buf, &paths, .auto) ?? {
                    return globalThis.throwInvalidArguments("Path too long", .{});
                };
                if (joined.len >= bun.MAX_PATH_BYTES) {
                    return globalThis.throwInvalidArguments("Path too long", .{});
                }
                break :brk joined;
            }
        }
        return globalThis.ERR(.INVALID_ARG_TYPE, "path must be a string", .{}).throw();
    };

    buf[path.len] = 0;

    const buf_z: [:0]const u8 = buf[0..path.len :0];

    let flags: std.c.MAP = { TYPE: .SHARED };

    // Conforming applications must specify either MAP_PRIVATE or MAP_SHARED.
    let offset: usize = 0;
    let map_size: usize? = null;

    if (opts := args_g.val.nextEat()) {
        if (opts.isObject()) {
            flags.TYPE = if ((opts.getBooleanLoose(globalThis, "shared")?) ?? true)
                .SHARED
            else
                .PRIVATE;

            if (@hasField(std.c.MAP, "SYNC")) {
                if ((opts.getBooleanLoose(globalThis, "sync")?) ?? false) {
                    flags.TYPE = .SHARED_VALIDATE;
                    flags.SYNC = true;
                }
            }

            if (value := opts.get(globalThis, "size")?) {
                map_size = parseMmapOptionUsize(globalThis, value, "size")?;
            }

            if (value := opts.get(globalThis, "offset")?) {
                offset = parseMmapOptionUsize(globalThis, value, "offset")?;
            }
        } else if (!opts.isUndefinedOrNull()) {
            return globalThis.ERR(.INVALID_ARG_TYPE, "MMapOptions must be an object", .{}).throw();
        }
    }

    const page_size = std.heap.pageSize();
    const page_offset = std.mem.alignBackwardAnyAlign(usize, offset, page_size);
    const delta = offset - page_offset;
    const wanted_size: usize? = if (s := map_size) (if (s == 0) 0 else std.math.add(usize, delta, s) catch std.math.maxInt(usize)) else null;

    const map = switch (bun.sys.mmapFile(buf_z, flags, wanted_size, page_offset)) {
        .result => |map| map,

        .err => |e| {
            return globalThis.throwValue(e.toJS(globalThis)?);
        },
    };

    if (delta >= map.len) {
        * = bun.sys.munmap(map);
        return globalThis.throwValue(bun.sys.Error.fromCode(.INVAL, .mmap).toJS(globalThis)?);
    }

    errdefer * = bun.sys.munmap(map);
    return bun.jsc.array_buffer.makeTypedArrayWithBytesNoCopy(globalThis, .TypeUint8, unsafe { map.ptr + delta }, map.len - delta, mmapDeallocator, unsafe { @ptrFromInt(map.len) });
}

pub fn getTranspilerConstructor(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return jsc.API.JSTranspiler.js.getConstructor(globalThis);
}

pub fn getFileSystemRouter(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return jsc.API.FileSystemRouter.js.getConstructor(globalThis);
}

pub fn getHashObject(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return HashObject.create(globalThis);
}

pub fn getJSONCObject(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return JSONCObject.create(globalThis);
}
pub fn getMarkdownObject(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return MarkdownObject.create(globalThis);
}
pub fn getTOMLObject(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return TOMLObject.create(globalThis);
}

pub fn getJSON5Object(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return JSON5Object.create(globalThis);
}

pub fn getXMLObject(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return XMLObject.create(globalThis);
}

pub fn getDiffObject(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return DiffObject.create(globalThis);
}

pub fn getYAMLObject(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return YAMLObject.create(globalThis);
}

pub fn getArchiveConstructor(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return jsc.API.Archive.js.getConstructor(globalThis);
}

pub fn getGlobConstructor(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return jsc.API.Glob.js.getConstructor(globalThis);
}

pub fn getImageConstructor(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return jsc.API.Image.js.getConstructor(globalThis);
}

pub fn getS3ClientConstructor(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return jsc.WebCore.S3Client.js.getConstructor(globalThis);
}

pub fn getS3DefaultClient(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return globalThis.bunVM().rareData().s3DefaultClient(globalThis);
}

pub fn getTLSDefaultCiphers(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return globalThis.bunVM().rareData().tlsDefaultCiphers();
}

pub fn setTLSDefaultCiphers(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject, ciphers: jsc.JSValue): jsc.JSValue {
    globalThis.bunVM().rareData().setTLSDefaultCiphers(ciphers);
    return JSValue.js_undefined;
}

pub fn getValkeyDefaultClient(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    let valkey = jsc.API.Valkey.createNoJsNoPubsub(globalThis, &.{ .js_undefined }) catch e => {
        if (e != error.JSError) {
            if (globalThis.throwError(e, "Failed to create Redis client") == error.JSError) {}
            return JSValue.zero;
        }
        return JSValue.zero;
    };

    const as_js = valkey.toJS(globalThis);

    valkey.this_value = jsc.JSRef.initWeak(as_js);
    valkey._subscription_ctx = SubscriptionCtx.init(valkey) catch e => {
        if (e != error.JSError) {
            if (globalThis.throwError(e, "Failed to create Redis client") == error.JSError) {}
            return JSValue.zero;
        }
        return JSValue.zero;
    };

    return as_js;
}

pub fn getValkeyClientConstructor(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return jsc.API.Valkey.js.getConstructor(globalThis);
}

pub fn getTerminalConstructor(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return api.Terminal.js.getConstructor(globalThis);
}

pub fn getFetchSessionConstructor(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return WebCore.FetchSession.js.getConstructor(globalThis);
}

pub fn getEmbeddedFiles(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): bun.JSError!jsc.JSValue {
    const vm = globalThis.bunVM();
    const graph_opt = vm.standalone_module_graph;
    if (graph_opt == null) {
        return (jsc.JSValue.createEmptyArray(globalThis, 0))?;
    }
    const graph = graph_opt.?;

    const unsorted_files = graph.files.values();
    let sort_indices_g = DeinitGuard<std.array_list.Managed(u32)>{ val: bun.handleOom(std.array_list.Managed(u32).initCapacity(bun.default_allocator, unsorted_files.len)) };
    for (index of 0..unsorted_files.len) {
        // Some % of people using `bun build --compile` want to obscure the source code
        // We don't really do that right now, but exposing the output source
        // code here as an easily accessible Blob is even worse for them.
        // So let's omit any source code files from the list.
        if (!unsorted_files[index].appearsInEmbeddedFilesArray()) continue;
        sort_indices_g.val.appendAssumeCapacity(@as(u32, @intCast(index)));
    }

    let i: u32 = 0;
    let array = jsc.JSValue.createEmptyArray(globalThis, sort_indices_g.val.items.len)?;
    std.mem.sort(u32, sort_indices_g.val.items, unsorted_files, bun.StandaloneModuleGraph.File.lessThanByIndex);
    for (index of sort_indices_g.val.items) {
        const file = &unsorted_files[index];
        const blob = file.blob(globalThis);
        array.putIndex(globalThis, i, blob.toJS(globalThis))?;
        i += 1;
    }

    return array;
}

pub fn getSemver(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return SemverObject.create(globalThis);
}

pub fn getUnsafe(globalThis: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return UnsafeObject.create(globalThis);
}

pub fn stringWidth(globalObject: *jsc.JSGlobalObject, callFrame: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    return bun.String.jsGetStringWidth(globalObject, callFrame);
}

/// EnvironmentVariables is runtime defined.
/// Also, you can't iterate over process.env normally since it only exists at build-time otherwise
pub fn getCSRFObject(globalObject: *jsc.JSGlobalObject, _: *jsc.JSObject): jsc.JSValue {
    return CSRFObject.create(globalObject);
}

// This is aliased to Bun.env
type EnvKeySlice = []const u8;
pub struct EnvironmentVariables {
    @export @c static fn Bun__getEnvCount(globalObject: *jsc.JSGlobalObject, ptr: *[*]EnvKeySlice): usize {
        const bunVM = globalObject.bunVM();
        ptr.* = bunVM.transpiler.env.map.map.keys().ptr;
        return bunVM.transpiler.env.map.map.unmanaged.entries.len;
    }

    @export @c static fn Bun__getEnvKey(ptr: [*]EnvKeySlice, i: usize, data_ptr: *[*]const u8): usize {
        const item = unsafe { ptr[i] };
        data_ptr.* = item.ptr;
        return item.len;
    }

    @export @c static fn Bun__getEnvValue(globalObject: *jsc.JSGlobalObject, name: *ZigString, value: *ZigString): bool {
        if (val := getEnvValue(globalObject, name.*)) {
            value.* = val;
            return true;
        }

        return false;
    }

    /// BunString variant of Bun__getEnvValue. The returned value borrows from
    /// the env map; caller must copy before the map can mutate.
    @export @c static fn Bun__getEnvValueBunString(globalObject: *jsc.JSGlobalObject, name: *bun.String, value: *bun.String): bool {
        const vm = globalObject.bunVM();
        let name_slice = name.toUTF8(bun.default_allocator);
        const _name_g = DeinitGuard<@TypeOf(name_slice)>{ val: name_slice };
        const val_opt = vm.transpiler.env.get(name_slice.slice());
        if (val_opt == null) return false;
        const val = val_opt.?;
        value.* = bun.String.borrowUTF8(val);
        return true;
    }

    /// Sync a process.env write back to the Zig-side env map so that Zig
    /// consumers (e.g. fetch's proxy resolution via env.getHttpProxyFor)
    /// observe the updated value. Used by custom setters for proxy-related
    /// env vars (HTTP_PROXY, HTTPS_PROXY, NO_PROXY and lowercase variants).
    ///
    /// Values are ref-counted in RareData.proxy_env_storage so that
    /// worker_threads share the parent's strings (refcount bumped at spawn)
    /// rather than cloning. A worker only allocates its own value if it
    /// writes to that var. Parent deref'ing on overwrite won't free the
    /// bytes while a worker still holds a ref.
    @export @c static fn Bun__setEnvValue(globalObject: *jsc.JSGlobalObject, name: *bun.String, value: *bun.String) {
        const vm = globalObject.bunVM();
        let name_slice = name.toUTF8(bun.default_allocator);
        const _name_g = DeinitGuard<@TypeOf(name_slice)>{ val: name_slice };

        const storage = &vm.proxy_env_storage;

        // Synchronize the slot swap + env.map.put against a concurrently
        // spawning worker's cloneFrom + env.map.cloneWithAllocator. Without
        // this, the worker could load the slot pointer between our deref
        // (refcount → 0 → free) and the null write below, then call ref()
        // on freed memory.
        storage.lock.lock();
        const _lock_g = UnlockGuard<@TypeOf(&storage.lock)>{ lock: &storage.lock };

        const slot_opt = storage.slot(name_slice.slice());
        if (slot_opt == null) return;
        const slot = slot_opt.?;

        // Deref our previous value. If a worker still holds a ref, the
        // bytes stay alive; if not, they're freed now.
        if (old := slot.ptr.*) {
            old.deref();
            slot.ptr.* = null;
        }

        if (value.isEmpty()) {
            // Store a static empty string rather than removing, so that
            // process.env.X reads back as "" (Node.js semantics) instead
            // of undefined. isNoProxy treats empty strings the same as
            // absent — no bypass.
            bun.handleOom(vm.transpiler.env.map.put(slot.key, ""));
            return;
        }

        let value_slice = value.toUTF8(bun.default_allocator);
        const _val_g = DeinitGuard<@TypeOf(value_slice)>{ val: value_slice };
        const new_val = unsafe { bun.handleOom(bun.default_allocator.create(jsc.RareData.RefCountedEnvValue)) };
        new_val.* = jsc.RareData.RefCountedEnvValue{
            ref_count: 1,
            bytes: unsafe { bun.handleOom(bun.default_allocator.dupe(u8, value_slice.slice())) },
        };
        slot.ptr.* = new_val;
        // slot.key is a static-lifetime string literal (the struct field
        // name); value bytes live in the ref-counted wrapper. map.put
        // stores both slice headers without duping.
        bun.handleOom(vm.transpiler.env.map.put(slot.key, new_val.bytes));
    }

    static fn getEnvNames(globalObject: *jsc.JSGlobalObject, names: []ZigString): usize {
        let vm = globalObject.bunVM();
        const keys = vm.transpiler.env.map.map.keys();
        const len = @min(names.len, keys.len);
        for (i of 0..len) {
            names[i] = ZigString.initUTF8(keys[i]);
        }
        return len;
    }

    static fn getEnvValue(globalObject: *jsc.JSGlobalObject, name: ZigString): ZigString? {
        let vm = globalObject.bunVM();
        let sliced = name.toSlice(vm.allocator);
        const _sliced_g = DeinitGuard<@TypeOf(sliced)>{ val: sliced };
        const value_opt = vm.transpiler.env.get(sliced.slice());
        if (value_opt == null) return null;
        const value = value_opt.?;
        return ZigString.initUTF8(value);
    }
}

@export @c fn Bun__reportError(globalObject: *JSGlobalObject, e: jsc.JSValue) {
    * = jsc.VirtualMachine.get().uncaughtException(globalObject, e, false);
}

@export @c fn reader_deallocator(_: *!?, ctx: *!?) {
    let reader: *zlib.ZlibReaderArrayList = bun.cast(*zlib.ZlibReaderArrayList, ctx.?);
    reader.list.deinit(reader.allocator);
    reader.deinit();
}
@export @c fn global_deallocator(_: *!?, ctx: *!?) {
    bun.allocators.freeWithoutSize(ctx);
}
@export @c fn compressor_deallocator(_: *!?, ctx: *!?) {
    let compressor: *zlib.ZlibCompressorArrayList = bun.cast(*zlib.ZlibCompressorArrayList, ctx.?);
    compressor.list.deinit(compressor.allocator);
    compressor.deinit();
}

pub enum JSZlibLibrary {
    zlib,
    libdeflate,

    pub const map = bun.ComptimeEnumMap(JSZlibLibrary);
}

fn parseBigIntI64(globalThis: *jsc.JSGlobalObject, numeric: jsc.JSValue): bun.JSError!(i64?) {
    const str = numeric.toBunString(globalThis)?;
    defer str.deref();
    const utf8 = str.toUTF8(bun.default_allocator);
    defer utf8.deinit();
    return std.fmt.parseInt(i64, utf8.slice(), 10) catch null;
}

pub struct JSZlib {
    pub const Library = JSZlibLibrary;

    static fn validateDataArg(globalThis: *JSGlobalObject, buffer_value: JSValue): bun.JSError!void {
        if (!buffer_value.isString() && buffer_value.asArrayBuffer(globalThis) == null) {
            return globalThis.ERR(.INVALID_ARG_TYPE, "data must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }
    }

    static fn coerceInt32Checked(globalThis: *JSGlobalObject, val: JSValue): bun.JSError!i32 {
        const numeric = val.toNumeric(globalThis)?;
        if (numeric.isBigInt()) {
            if (parsed := parseBigIntI64(globalThis, numeric)?) {
                if (parsed >= std.math.minInt(i32) && parsed <= std.math.maxInt(i32)) {
                    return @as(i32, @intCast(parsed));
                }
            }
            return std.math.maxInt(i32);
        }
        const num = numeric.asNumber();
        if (!std.math.isFinite(num) || num < @as(f64, @floatFromInt(std.math.minInt(i32))) || num > @as(f64, @floatFromInt(std.math.maxInt(i32)))) {
            return std.math.maxInt(i32);
        }
        return @as(i32, @intFromFloat(@trunc(num)));
    }

    // This has to be `inline` due to the callframe.
    static inline fn getOptionArgs(globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError![JSValue, JSValue?] {
        const arguments = callframe.arguments_old(2).slice();
        const buffer_value: JSValue = if (arguments.len > 0) arguments[0] else .js_undefined;
        validateDataArg(globalThis, buffer_value)?;
        const options_val: JSValue? =
            if (arguments.len > 1 && arguments[1].isObject())
                arguments[1]
            else if (arguments.len > 1 && !arguments[1].isUndefined()) {
                return globalThis.throwInvalidArguments("Expected options to be an object", .{});
            } else null;

        return .{ buffer_value, options_val };
    }

    static fn gzipSync(globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        const opts = (getOptionArgs(globalThis, callframe))?;
        return gzipOrDeflateSync(globalThis, opts[0], opts[1], true);
    }

    static fn inflateSync(globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        const opts = (getOptionArgs(globalThis, callframe))?;
        return gunzipOrInflateSync(globalThis, opts[0], opts[1], false);
    }

    static fn deflateSync(globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        const opts = (getOptionArgs(globalThis, callframe))?;
        return gzipOrDeflateSync(globalThis, opts[0], opts[1], false);
    }

    static fn gunzipSync(globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        const opts = (getOptionArgs(globalThis, callframe))?;
        return gunzipOrInflateSync(globalThis, opts[0], opts[1], true);
    }

    static fn gunzipOrInflateSync(globalThis: *JSGlobalObject, buffer_value: JSValue, options_val_: JSValue?, is_gzip: bool): bun.JSError!JSValue {
        let opts = zlib.Options{
            gzip: is_gzip,
            windowBits: if (is_gzip) 31 else -15,
        };

        let library: Library = .zlib;
        if (options_val := options_val_) {
            if (window := options_val.get(globalThis, "windowBits")?) {
                opts.windowBits = coerceInt32Checked(globalThis, window)?;
                library = .zlib;
            }

            if (level := options_val.get(globalThis, "level")?) {
                opts.level = coerceInt32Checked(globalThis, level)?;
            }

            if (memLevel := options_val.get(globalThis, "memLevel")?) {
                opts.memLevel = coerceInt32Checked(globalThis, memLevel)?;
                library = .zlib;
            }

            if (strategy := options_val.get(globalThis, "strategy")?) {
                opts.strategy = coerceInt32Checked(globalThis, strategy)?;
                library = .zlib;
            }

            if (library_value := options_val.getTruthy(globalThis, "library")?) {
                if (!library_value.isString()) {
                    return globalThis.throwInvalidArguments("Expected library to be a string", .{});
                }

                if (lib_opt := (Library.map.fromJS(globalThis, library_value))?) {
                    library = lib_opt;
                } else {
                    return globalThis.throwInvalidArguments("Expected library to be one of 'zlib' or 'libdeflate'", .{});
                }
            }
        }

        if (globalThis.hasException()) return JSValue.zero;

        const buffer = (jsc.Node.StringOrBuffer.fromJS(globalThis, bun.default_allocator, buffer_value)?) ??
            return globalThis.ERR(.INVALID_ARG_TYPE, "data must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        const _buf_g = DeinitGuard<jsc.Node.StringOrBuffer>{ val: buffer };

        const compressed = buffer.slice();
        const allocator = jsc.VirtualMachine.get().allocator;

        let list = brk: {
            if (is_gzip && compressed.len > 64) {
                //   0   1   2   3   4   5   6   7
                //  +---+---+---+---+---+---+---+---+
                //  |     CRC32     |     ISIZE     |
                //  +---+---+---+---+---+---+---+---+
                const estimated_size: u32 = @bitCast(compressed[compressed.len - 4 ..][0..4].*);
                // If it's > 256 MB, let's rely on dynamic allocation to minimize the risk of OOM.
                if (estimated_size > 0 && estimated_size < 256 * 1024 * 1024) {
                    break :brk std.array_list.Managed(u8).initCapacity(allocator, @max(estimated_size, 64))?;
                }
            }

            break :brk std.array_list.Managed(u8).initCapacity(allocator, if (compressed.len > 512) compressed.len else 32)?;
        };

        switch (library) {
            .zlib => {
                let ulist = list.moveToUnmanaged();
                const window_bits: c_int = if (opts.windowBits >= -15 && opts.windowBits <= -8)
                    -15
                else if (opts.windowBits >= 24 && opts.windowBits <= 31)
                    31
                else
                    opts.windowBits;
                let reader = zlib.ZlibReaderArrayList.initWithOptions(compressed, &ulist, allocator, {
                    windowBits: window_bits,
                    level: opts.level,
                }) catch e => {
                    ulist.deinit(allocator);
                    if (e == error.InvalidArgument) {
                        return globalThis.throw("Zlib error: Invalid argument", .{});
                    }

                    return globalThis.throwError(e, "Zlib error");
                };

                reader.readAll(true) catch {
                    const _reader_g = DeinitGuard<@TypeOf(reader)>{ val: reader };
                    return globalThis.throwValue(ZigString.init(reader.errorMessage() ?? "Zlib returned an error").toErrorInstance(globalThis));
                };
                reader.list = { items: reader.list.items };
                reader.list.capacity = reader.list.items.len;
                reader.list_ptr = &reader.list;

                let array_buffer = jsc.ArrayBuffer.fromBytes(reader.list.items, .Uint8Array);
                return array_buffer.toJSWithContext(globalThis, reader, reader_deallocator);
            },
            .libdeflate => {
                const is_shared = switch (buffer) {
                    .buffer b => b.buffer.shared,
                    else => false,
                };
                let shared_snapshot: ([]u8)? = null;
                if (is_shared && compressed.len > 0) {
                    shared_snapshot = unsafe { allocator.dupe(u8, compressed) catch {
                        list.deinit();
                        return globalThis.throwOutOfMemory();
                    } };
                }
                defer { if (snap := shared_snapshot) unsafe { allocator.free(snap); } }
                const input = shared_snapshot ?? compressed;

                const decompressor_opt = bun.libdeflate.Decompressor.alloc();
                if (decompressor_opt == null) {
                    list.deinit();
                    return globalThis.throwOutOfMemory();
                }
                let decompressor: *bun.libdeflate.Decompressor = decompressor_opt.?;
                const _decomp_g = DeinitGuard<*bun.libdeflate.Decompressor>{ val: decompressor };
                const max_output: usize = std.math.maxInt(i32);
                let in_offset: usize = 0;
                let out_offset: usize = 0;
                while (true) {
                    const result = decompressor.decompress(input[in_offset..], list.allocatedSlice()[out_offset..], if (is_gzip) .gzip else .deflate);
                    if (result.status == .insufficient_space) {
                        if (list.capacity >= max_output) { list.deinit(); return globalThis.throwOutOfMemory(); }
                        const new_cap = @min(@max(list.capacity *| 2, out_offset +| 64), max_output);
                        list.ensureTotalCapacityPrecise(new_cap) catch { list.deinit(); return globalThis.throwOutOfMemory(); };
                        list.items.len = out_offset;
                        continue;
                    }
                    if (result.status == .success) {
                        in_offset += result.read;
                        out_offset += result.written;
                        if (out_offset > max_output) { list.deinit(); return globalThis.throwOutOfMemory(); }
                        list.items.len = out_offset;
                        if (is_gzip && in_offset + 1 < input.len && input[in_offset] == 0x1f && input[in_offset + 1] == 0x8b) {
                            if (out_offset >= list.capacity) {
                                if (list.capacity >= max_output) { list.deinit(); return globalThis.throwOutOfMemory(); }
                                const new_cap = @min(@max(list.capacity *| 2, out_offset +| 64), max_output);
                                list.ensureTotalCapacityPrecise(new_cap) catch { list.deinit(); return globalThis.throwOutOfMemory(); };
                            }
                            continue;
                        }
                        break;
                    }
                    list.deinit();
                    if (is_gzip) return globalThis.throw("Zlib returned an error", .{});
                    return globalThis.throw("libdeflate returned an error: {s}", .{ @tagName(result.status) });
                }

                let array_buffer = jsc.ArrayBuffer.fromBytes(list.items, .Uint8Array);
                return array_buffer.toJSWithContext(globalThis, list.items.ptr, global_deallocator);
            },
        }
    }

    static fn gzipOrDeflateSync(
        globalThis: *JSGlobalObject,
        buffer_value: JSValue,
        options_val_: JSValue?,
        is_gzip: bool,
    ): bun.JSError!JSValue {
        let level: i32? = null;
        let library: Library = .zlib;
        let windowBits: i32 = 0;
        let memLevel: c_int = 8;
        let strategy: c_int = 0;

        if (options_val := options_val_) {
            if (window := options_val.get(globalThis, "windowBits")?) {
                windowBits = coerceInt32Checked(globalThis, window)?;
                library = .zlib;
            }

            if (mem_level_val := options_val.get(globalThis, "memLevel")?) {
                if (!mem_level_val.isUndefined()) {
                    if (!mem_level_val.isNumber()) {
                        return globalThis.ERR(.INVALID_ARG_TYPE, "The \"options.memLevel\" property must be of type number", .{}).throw();
                    }
                    const num = mem_level_val.asNumber();
                    if (!std.math.isFinite(num) || @trunc(num) != num || num < 1.0 || num > 9.0) {
                        return globalThis.ERR(.OUT_OF_RANGE, "The value of \"options.memLevel\" is out of range. It must be >= 1 and <= 9", .{}).throw();
                    }
                    memLevel = @as(c_int, @intFromFloat(num));
                }
            }

            if (strategy_val := options_val.get(globalThis, "strategy")?) {
                if (!strategy_val.isUndefined()) {
                    if (!strategy_val.isNumber()) {
                        return globalThis.ERR(.INVALID_ARG_TYPE, "The \"options.strategy\" property must be of type number", .{}).throw();
                    }
                    const num = strategy_val.asNumber();
                    if (!std.math.isFinite(num) || @trunc(num) != num || num < 0.0 || num > 4.0) {
                        return globalThis.ERR(.OUT_OF_RANGE, "The value of \"options.strategy\" is out of range. It must be >= 0 and <= 4", .{}).throw();
                    }
                    strategy = @as(c_int, @intFromFloat(num));
                }
            }

            if (library_value := options_val.getTruthy(globalThis, "library")?) {
                if (!library_value.isString()) {
                    return globalThis.throwInvalidArguments("Expected library to be a string", .{});
                }

                if (lib_opt := (Library.map.fromJS(globalThis, library_value))?) {
                    library = lib_opt;
                } else {
                    return globalThis.throwInvalidArguments("Expected library to be one of 'zlib' or 'libdeflate'", .{});
                }
            }

            if (level_value := options_val.get(globalThis, "level")?) {
                level = coerceInt32Checked(globalThis, level_value)?;
                if (globalThis.hasException()) return JSValue.zero;
            }
        }

        if (globalThis.hasException()) return JSValue.zero;

        const buffer = (jsc.Node.StringOrBuffer.fromJS(globalThis, bun.default_allocator, buffer_value)?) ??
            return globalThis.ERR(.INVALID_ARG_TYPE, "data must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        const _buf_g = DeinitGuard<jsc.Node.StringOrBuffer>{ val: buffer };

        const compressed = buffer.slice();
        const allocator = bun.default_allocator;

        switch (library) {
            .zlib => {
                let mlist = std.array_list.Managed(u8).initCapacity(allocator, if (compressed.len > 512) compressed.len else 32)?;
                let list = mlist.moveToUnmanaged();

                let reader = zlib.ZlibCompressorArrayList.init(compressed, &list, allocator, {
                    windowBits: if (windowBits != 0) windowBits else 15,
                    gzip: is_gzip,
                    level: level ?? 6,
                    memLevel: memLevel,
                    strategy: strategy,
                }) catch e => {
                    list.deinit(allocator);
                    if (e == error.InvalidArgument) {
                        return globalThis.throw("Zlib error: Invalid argument", .{});
                    }
                    return globalThis.throwError(e, "Zlib error");
                };

                reader.readAll() catch {
                    const _reader_g = DeinitGuard<@TypeOf(reader)>{ val: reader };
                    return globalThis.throwValue(ZigString.init(reader.errorMessage() ?? "Zlib returned an error").toErrorInstance(globalThis));
                };
                reader.list = { items: bun.handleOom(reader.list.toOwnedSlice(allocator)) };
                reader.list.capacity = reader.list.items.len;
                reader.list_ptr = &reader.list;

                let array_buffer = jsc.ArrayBuffer.fromBytes(reader.list.items, .Uint8Array);
                return array_buffer.toJSWithContext(globalThis, reader, reader_deallocator);
            },
            .libdeflate => {
                const lvl = level ?? 6;
                if (lvl < 0 || lvl > 12) {
                    return globalThis.throwInvalidArguments("Compression level must be between 0 and 12", .{});
                }
                const compressor_opt = bun.libdeflate.Compressor.alloc(lvl);
                if (compressor_opt == null) {
                    return globalThis.throwOutOfMemory();
                }
                let compressor: *bun.libdeflate.Compressor = compressor_opt.?;
                const encoding: bun.libdeflate.Encoding = if (is_gzip) .gzip else .deflate;
                const _comp_g = DeinitGuard<*bun.libdeflate.Compressor>{ val: compressor };

                const is_buffer = switch (buffer) {
                    .buffer => true,
                    else => false,
                };
                let shared_snapshot: ([]u8)? = null;
                if (is_buffer && compressed.len > 0) {
                    shared_snapshot = unsafe { allocator.dupe(u8, compressed)? };
                }
                defer { if (snap := shared_snapshot) unsafe { allocator.free(snap); } }
                const input = shared_snapshot ?? compressed;

                let list = std.array_list.Managed(u8).initCapacity(allocator, compressor.maxBytesNeeded(input, encoding))?;

                while (true) {
                    const result = compressor.compress(input, list.allocatedSlice(), encoding);
                    list.items.len = result.written;
                    if (result.status == .success) {
                        list.items.len = result.written;
                        break;
                    }
                    list.deinit();
                    return globalThis.throw("libdeflate error: {s}", .{ @tagName(result.status) });
                }

                let array_buffer = jsc.ArrayBuffer.fromBytes(list.items, .Uint8Array);
                return array_buffer.toJSWithContext(globalThis, list.items.ptr, global_deallocator);
            },
        }
    }
}

pub struct JSZstdJob {
    buffer: jsc.Node.StringOrBuffer = jsc.Node.StringOrBuffer.empty,
    copied_input: []u8 = [],
    is_compress: bool = true,
    level: i32 = 3,
    task: jsc.WorkPoolTask = { callback: &runTask },
    promise: jsc.JSPromise.Strong = {},
    vm: *jsc.VirtualMachine,
    output: []u8 = [],
    error_message: ([]const u8)? = null,
    any_task: jsc.AnyTask.AnyTask = undefined,
    poll: Async.KeepAlive = {},

    pub const new = bun.TrivialNew(@This());

    static fn runTask(task: *jsc.WorkPoolTask) {
        const job: *JSZstdJob = @fieldParentPtr("task", task);
        const _enqueue_g = ZstdTaskEnqueueGuard{ job: job };

        const input = if (job.copied_input.len > 0) job.copied_input else job.buffer.slice();
        const allocator = bun.default_allocator;

        if (job.is_compress) {
            // Compression path
            // Calculate max compressed size
            const max_size = bun.zstd.compressBound(input.len);
            job.output = unsafe { allocator.alloc(u8, max_size) catch {
                job.error_message = "Out of memory";
                return;
            } };

            // Perform compression
            job.output = switch (bun.zstd.compress(job.output, input, job.level)) {
                .success size => blk: {
                    // Resize to actual compressed size
                    if (size < job.output.len) {
                        break :blk unsafe { allocator.realloc(job.output, size) catch {
                            job.error_message = "Out of memory";
                            return;
                        } };
                    }
                    break :blk job.output;
                },
                .err e => {
                    unsafe { allocator.free(job.output); }
                    job.output = [];
                    job.error_message = e;
                    return;
                },
            };
        } else {
            // Decompression path
            job.output = bun.zstd.decompressAlloc(allocator, input) catch e => {
                job.error_message = if (e == err.OutOfMemory) "Out of memory" else "Decompression failed";
                return;
            };
        }
    }

    fn runFromJS(*_): bun.JSTerminated!void {
        const _self_g = DeinitGuard<*JSZstdJob>{ val: _ };

        if (_.vm.isShuttingDown()) {
            return;
        }

        const globalThis = _.vm.global;
        const promise = _.promise.swap();

        if (err_msg := _.error_message) {
            promise.rejectWithAsyncStack(globalThis, globalThis.ERR(.ZSTD, "{s}", .{ err_msg }).toJS())?;
            return;
        }

        const output_slice = _.output;
        const buffer_value = jsc.JSValue.createBuffer(globalThis, output_slice);
        _.output = [];
        promise.resolve(globalThis, buffer_value)?;
    }

    fn deinit(*_) {
        _.poll.unref(_.vm);
        _.buffer.deinitAndUnprotect();
        unsafe {
            if (_.copied_input.len > 0) bun.default_allocator.free(_.copied_input);
            _.promise.deinit();
            bun.default_allocator.free(_.output);
        }
        bun.destroy(_);
    }

    static fn create(vm: *jsc.VirtualMachine, globalThis: *jsc.JSGlobalObject, buffer: jsc.Node.StringOrBuffer, is_compress: bool, level: i32): bun.JSError!*JSZstdJob {
        let actual_buffer = buffer;
        let copied_input: []u8 = [];
        switch (actual_buffer) {
            .buffer b => {
                if (b.buffer.resizable && !b.buffer.shared) {
                    const src = b.slice();
                    if (src.len > 0) {
                        copied_input = unsafe { bun.default_allocator.dupe(u8, src) catch {
                            actual_buffer.deinitAndUnprotect();
                            return globalThis.throwOutOfMemory();
                        } };
                    }
                    actual_buffer.deinitAndUnprotect();
                    actual_buffer = jsc.Node.StringOrBuffer.empty;
                }
            },
            else => {},
        }

        let job = JSZstdJob.new({
            buffer: actual_buffer,
            copied_input: copied_input,
            is_compress: is_compress,
            level: level,
            vm: vm,
            any_task: undefined,
        });

        job.promise = jsc.JSPromise.Strong.init(globalThis);
        job.any_task = jsc.AnyTask.AnyTask.New(@This(), &runFromJS).init(job);
        job.poll.ref(vm);
        jsc.WorkPool.schedule(&job.task);

        return job;
    }
}

pub struct JSZstd {
    pub const ZstdJob = JSZstdJob;
    @export @c static fn deallocator(_: *!?, ctx: *!?) {
        bun.allocators.freeWithoutSize(ctx);
    }

    static fn validateDataArg(globalThis: *JSGlobalObject, buffer_value: JSValue): bun.JSError!void {
        if (!buffer_value.isString() && buffer_value.asArrayBuffer(globalThis) == null) {
            return globalThis.ERR(.INVALID_ARG_TYPE, "data must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        }
    }

    static fn getLevel(globalThis: *JSGlobalObject, options_val: JSValue?): bun.JSError!i32 {
        if (option_obj := options_val) {
            if (level_val := option_obj.get(globalThis, "level")?) {
                const numeric = level_val.toNumeric(globalThis)?;
                if (numeric.isBigInt()) {
                    if (parsed := parseBigIntI64(globalThis, numeric)?) {
                        if (parsed >= 1 && parsed <= 22) {
                            return @as(i32, @intCast(parsed));
                        }
                    }
                    return globalThis.throwInvalidArguments("Compression level must be between 1 and 22", .{});
                }

                const num = numeric.asNumber();
                if (!std.math.isFinite(num) || num < 1.0 || num > 22.0) {
                    return globalThis.throwInvalidArguments("Compression level must be between 1 and 22", .{});
                }

                return @as(i32, @intFromFloat(@trunc(num)));
            }
        }

        return 3;
    }

    static inline fn getOptionsAsync(globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!ZstdOptionsAsyncTuple {
        const arguments = callframe.arguments();
        const buffer_value: JSValue = if (arguments.len > 0) arguments[0] else .js_undefined;
        validateDataArg(globalThis, buffer_value)?;
        const options_val: JSValue? =
            if (arguments.len > 1 && arguments[1].isObject())
                arguments[1]
            else if (arguments.len > 1 && !arguments[1].isUndefined()) {
                return globalThis.throwInvalidArguments("Expected options to be an object", .{});
            } else null;

        const level = getLevel(globalThis, options_val)?;

        const allow_string_object = true;
        if (buffer := jsc.Node.StringOrBuffer.fromJSMaybeAsync(globalThis, bun.default_allocator, buffer_value, true, allow_string_object)?) {
            return .{ buffer, options_val, level };
        }

        return globalThis.ERR(.INVALID_ARG_TYPE, "data must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
    }

    static fn compressSync(globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        const arguments = callframe.arguments();
        const buffer_value: JSValue = if (arguments.len > 0) arguments[0] else .js_undefined;
        validateDataArg(globalThis, buffer_value)?;
        const options_val: JSValue? =
            if (arguments.len > 1 && arguments[1].isObject())
                arguments[1]
            else if (arguments.len > 1 && !arguments[1].isUndefined()) {
                return globalThis.throwInvalidArguments("Expected options to be an object", .{});
            } else null;

        const level = getLevel(globalThis, options_val)?;

        const buffer = (jsc.Node.StringOrBuffer.fromJS(globalThis, bun.default_allocator, buffer_value)?) ??
            return globalThis.ERR(.INVALID_ARG_TYPE, "data must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        const _buf_g = DeinitGuard<jsc.Node.StringOrBuffer>{ val: buffer };

        const input = buffer.slice();
        const allocator = bun.default_allocator;

        // Calculate max compressed size
        const max_size = bun.zstd.compressBound(input.len);
        let output = unsafe { allocator.alloc(u8, max_size)? };

        // Perform compression with context
        const compressed_size = switch (bun.zstd.compress(output, input, level)) {
            .success size => size,
            .err e => {
                unsafe { allocator.free(output); }
                return globalThis.ERR(.ZSTD, "{s}", .{ e }).throw();
            },
        };

        // Resize to actual compressed size
        if (compressed_size < output.len) {
            output = unsafe { allocator.realloc(output, compressed_size)? };
        }

        return jsc.JSValue.createBuffer(globalThis, output);
    }

    static fn decompressSync(globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        const arguments = callframe.arguments();
        const buffer_value: JSValue = if (arguments.len > 0) arguments[0] else .js_undefined;
        validateDataArg(globalThis, buffer_value)?;

        const buffer = (jsc.Node.StringOrBuffer.fromJS(globalThis, bun.default_allocator, buffer_value)?) ??
            return globalThis.ERR(.INVALID_ARG_TYPE, "data must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
        const _buf_g = DeinitGuard<jsc.Node.StringOrBuffer>{ val: buffer };

        const input = buffer.slice();
        const allocator = bun.default_allocator;

        const output = bun.zstd.decompressAlloc(allocator, input) catch e => {
            if (e == err.OutOfMemory) {
                return globalThis.throwOutOfMemory();
            }
            return globalThis.ERR(.ZSTD, "Decompression failed: {s}", .{ @errorName(e) }).throw();
        };

        return jsc.JSValue.createBuffer(globalThis, output);
    }

    // --- Async versions --- (ZstdJob hoisted to JSZstdJob)

    static fn compress(globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        const opts = (getOptionsAsync(globalThis, callframe))?;
        const buffer = opts[0];
        const level = opts[2];

        const vm = globalThis.bunVM();
        let job = ZstdJob.create(vm, globalThis, buffer, true, level)?;
        return job.promise.value();
    }

    static fn decompress(globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
        const arguments = callframe.arguments();
        const buffer_value: JSValue = if (arguments.len > 0) arguments[0] else .js_undefined;
        validateDataArg(globalThis, buffer_value)?;

        const allow_string_object = true;
        if (buffer := jsc.Node.StringOrBuffer.fromJSMaybeAsync(globalThis, bun.default_allocator, buffer_value, true, allow_string_object)?) {
            const vm = globalThis.bunVM();
            let job = ZstdJob.create(vm, globalThis, buffer, false, 0)?; // level is ignored for decompression
            return job.promise.value();
        }

        return globalThis.ERR(.INVALID_ARG_TYPE, "data must be a string, ArrayBuffer or ArrayBufferView", .{}).throw();
    }
}

// LazyProperty initializers for stdin/stderr/stdout
@callconv("c")
pub fn createBunStdin(globalThis: *jsc.JSGlobalObject): jsc.JSValue {
    let rare_data = globalThis.bunVM().rareData();
    let store = rare_data.stdin();
    store.ref();
    let blob = jsc.WebCore.Blob.new(
        jsc.WebCore.Blob.initWithStore(store, globalThis),
    );
    return blob.toJS(globalThis);
}

@callconv("c")
pub fn createBunStderr(globalThis: *jsc.JSGlobalObject): jsc.JSValue {
    let rare_data = globalThis.bunVM().rareData();
    let store = rare_data.stderr();
    store.ref();
    let blob = jsc.WebCore.Blob.new(
        jsc.WebCore.Blob.initWithStore(store, globalThis),
    );
    return blob.toJS(globalThis);
}

@callconv("c")
pub fn createBunStdout(globalThis: *jsc.JSGlobalObject): jsc.JSValue {
    let rare_data = globalThis.bunVM().rareData();
    let store = rare_data.stdout();
    store.ref();
    let blob = jsc.WebCore.Blob.new(
        jsc.WebCore.Blob.initWithStore(store, globalThis),
    );
    return blob.toJS(globalThis);
}

comptime {
    * = Bun.Bun__escapeHTML8;
    * = Bun.Bun__escapeHTML16;
    * = Bun.Bun__reportError;
    * = Bun.EnvironmentVariables.Bun__getEnvCount;
    * = Bun.EnvironmentVariables.Bun__getEnvKey;
    * = Bun.EnvironmentVariables.Bun__getEnvValue;
    * = Bun.EnvironmentVariables.Bun__getEnvValueBunString;
    * = Bun.EnvironmentVariables.Bun__setEnvValue;
    * = Crypto.JSPasswordObject.JSPasswordObject__create;
    * = btjs.dumpBtjsTrace;
    Bun.BunObject.exportAll();
}