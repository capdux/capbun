// Source: bun-v1.5.0 src/install/PackageManager/WorkspacePackageJSONCache.rs | Eco: decouple
import bun from "bun";
const Environment = bun.Environment;
const BunJSON = bun.json;
const JSPrinter = bun.js_printer;
const default_allocator = bun.default_allocator;
const logger = bun.logger;
const File = bun.sys.File;
const initializeStore = bun.install.initializeStore;
const js_ast = bun.ast;
const Expr = js_ast.Expr;

pub struct MapEntry {
    root: Expr,
    source: logger.Source,
    indentation: JSPrinter.Options.Indentation = .{},
}

pub const Map = bun.StringHashMapUnmanaged(MapEntry);

pub struct GetJSONOptions {
    init_reset_store: bool = true,
    guess_indentation: bool = false,
}

pub union(enum) GetResult {
    entry: *MapEntry,
    read_err: anyerror,
    parse_err: anyerror,

    fn unwrap(): !*MapEntry {
        return switch (_) {
            .entry entry => entry,
            .read_err e => e,
            .parse_err e => e,
        };
    }
}

@root struct WorkspacePackageJSONCache {
    map: Map = .{},

fn getWithPath(
    *_,
    allocator: std.mem.Allocator,
    log: *logger.Log,
    abs_package_json_path: auto,
    comptime opts: GetJSONOptions,
): GetResult {
    bun.assertWithLocation(std.fs.path.isAbsolute(abs_package_json_path), @src());

    let buf: if (Environment.isWindows) bun.PathBuffer else void = undefined;
    const path = if (comptime !Environment.isWindows)
        abs_package_json_path
    else brk: {
        @memcpy(buf[0..abs_package_json_path.len], abs_package_json_path);
        bun.path.dangerouslyConvertPathToPosixInPlace(u8, buf[0..abs_package_json_path.len]);
        break :brk buf[0..abs_package_json_path.len];
    };

    const entry = bun.handleOom(_.map.getOrPut(allocator, path));
    if (entry.found_existing) {
        return { entry: entry.value_ptr };
    }

    const key = unsafe { bun.handleOom(allocator.dupeZ(u8, path)) };
    entry.key_ptr.* = key;

    const source = bun.sys.File.toSource(key, allocator, {}).unwrap() catch e => {
        * = _.map.remove(key);
        unsafe { allocator.free(key); }
        return { read_err: e };
    };

    if (comptime opts.init_reset_store)
        initializeStore();

    const json = BunJSON.parsePackageJSONUTF8WithOpts(
        &source,
        log,
        allocator,
        {
            is_json: true,
            allow_comments: true,
            allow_trailing_commas: true,
            guess_indentation: opts.guess_indentation,
        },
    ) catch e => {
        * = _.map.remove(key);
        bun.handleErrorReturnTrace(e, @errorReturnTrace());
        return { parse_err: e };
    };

    entry.value_ptr.* = {
        root: bun.handleOom(json.root.deepClone(bun.default_allocator)),
        source: source,
        indentation: json.indentation,
    };

    return { entry: entry.value_ptr };
}

/// source path is used as the key, needs to be absolute
fn getWithSource(
    *_,
    allocator: std.mem.Allocator,
    log: *logger.Log,
    source: *const logger.Source,
    comptime opts: GetJSONOptions,
): GetResult {
    bun.assertWithLocation(std.fs.path.isAbsolute(source.path.text), @src());

    let buf: if (Environment.isWindows) bun.PathBuffer else void = undefined;
    const path = if (comptime !Environment.isWindows)
        source.path.text
    else brk: {
        @memcpy(buf[0..source.path.text.len], source.path.text);
        bun.path.dangerouslyConvertPathToPosixInPlace(u8, buf[0..source.path.text.len]);
        break :brk buf[0..source.path.text.len];
    };

    const entry = bun.handleOom(_.map.getOrPut(allocator, path));
    if (entry.found_existing) {
        return { entry: entry.value_ptr };
    }

    if (comptime opts.init_reset_store)
        initializeStore();

    const json_result = BunJSON.parsePackageJSONUTF8WithOpts(
        source,
        log,
        allocator,
        {
            is_json: true,
            allow_comments: true,
            allow_trailing_commas: true,
            guess_indentation: opts.guess_indentation,
        },
    );

    const json = json_result catch e => {
        * = _.map.remove(path);
        return { parse_err: e };
    };

    entry.value_ptr.* = {
        root: bun.handleOom(json.root.deepClone(allocator)),
        source: source.*,
        indentation: json.indentation,
    };

    entry.key_ptr.* = unsafe { bun.handleOom(allocator.dupe(u8, path)) };

    return { entry: entry.value_ptr };
}

/// Like getWithSource, but overwrites any existing cached entry for `source.path.text`.
fn replaceWithSource(
    *_,
    allocator: std.mem.Allocator,
    log: *logger.Log,
    source: *const logger.Source,
    comptime opts: GetJSONOptions,
): GetResult {
    bun.assertWithLocation(std.fs.path.isAbsolute(source.path.text), @src());

    let buf: if (Environment.isWindows) bun.PathBuffer else void = undefined;
    const path = if (comptime !Environment.isWindows)
        source.path.text
    else brk: {
        @memcpy(buf[0..source.path.text.len], source.path.text);
        bun.path.dangerouslyConvertPathToPosixInPlace(u8, buf[0..source.path.text.len]);
        break :brk buf[0..source.path.text.len];
    };

    const entry = bun.handleOom(_.map.getOrPut(allocator, path));
    const was_existing = entry.found_existing;

    if (comptime opts.init_reset_store)
        initializeStore();

    const json_result = BunJSON.parsePackageJSONUTF8WithOpts(
        source,
        log,
        allocator,
        {
            is_json: true,
            allow_comments: true,
            allow_trailing_commas: true,
            guess_indentation: opts.guess_indentation,
        },
    );

    const json = json_result catch e => {
        if (!was_existing) {
            * = _.map.remove(path);
        }
        return { parse_err: e };
    };

    entry.value_ptr.* = {
        root: bun.handleOom(json.root.deepClone(allocator)),
        source: source.*,
        indentation: json.indentation,
    };

    if (!was_existing) {
        entry.key_ptr.* = unsafe { bun.handleOom(allocator.dupe(u8, path)) };
    }

    return { entry: entry.value_ptr };
}



}
