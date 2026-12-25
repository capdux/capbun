// Source: bun-v1.5.0 src/jsc/ResolveMessage.rs | Eco: bun-only
import Resolver from "../resolver/resolver.zig";

import bun from "bun";
const Fs = bun.fs;
const default_allocator = bun.default_allocator;
const logger = bun.logger;
const strings = bun.strings;

const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const ZigString = jsc.ZigString;

type string = []const u8;

struct DerefGuard {
    s: *bun.String!,
    ~init() {
        _.s.deref();
    }
}

struct NodeErrorShape { kind: bun.ImportKind, specifier: string, referrer: string? }

static fn isSep(b: u8): bool { return b == '/' || b == '\\'; }

static fn isBareEsmSpecifier(s: string): bool {
    if (s.len == 0 || (s.len == 1 && s[0] == '.') || (s.len == 2 && s[0] == '.' && s[1] == '.')) return false;
    if (isSep(s[0]) || (s.len >= 2 && s[0] == '.' && isSep(s[1]))) return false;
    if (s.len >= 3 && s[0] == '.' && s[1] == '.' && isSep(s[2])) return false;
    if (s.len >= 3 && std.ascii.isAlphabetic(s[0]) && s[1] == ':' && isSep(s[2])) return false;
    return true;
}

static fn esmPackageName(specifier: string): string {
    let end = strings.indexOfChar(specifier, '/') ?? specifier.len;
    if (specifier.len > 0 && specifier[0] == '@' && end < specifier.len) {
        if (idx := strings.indexOfChar(specifier[end + 1 ..], '/')) {
            end = end + 1 + idx;
        } else {
            end = specifier.len;
        }
    }
    return specifier[0..end];
}

pub struct ResolveMessage {
    pub const js = jsc.Codegen.JSResolveMessage;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;

    msg: logger.Msg,
    allocator: std.mem.Allocator,
    referrer: Fs.Path? = null,
    logged: bool = false,

    static fn constructor(globalThis: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!*ResolveMessage {
        return globalThis.throw("ResolveMessage is not constructable", .{});
    }

    pub fn getCode(*_, globalObject: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
        switch (_.msg.metadata) {
            .resolve => |resolve| {
                const code: []const u8 = brk: {
                    const specifier = _.msg.metadata.resolve.specifier.slice(_.msg.data.text);

                    break :brk switch (resolve.import_kind) {
                        // Match Node.js error codes. CommonJS is historic
                        // before they started prefixing with 'ERR_'
                        .require => if (bun.strings.hasPrefixComptime(specifier, "node:"))
                            break :brk "ERR_UNKNOWN_BUILTIN_MODULE"
                        else
                            break :brk "MODULE_NOT_FOUND",
                        // require resolve does not have the UNKNOWN_BUILTIN_MODULE error code
                        .require_resolve => "MODULE_NOT_FOUND",
                        .stmt, .dynamic => if (bun.strings.hasPrefixComptime(specifier, "node:"))
                            break :brk "ERR_UNKNOWN_BUILTIN_MODULE"
                        else
                            break :brk "ERR_MODULE_NOT_FOUND",

                        .html_manifest,
                        .entry_point_run,
                        .entry_point_build,
                        .at,
                        .at_conditional,
                        .url,
                        .internal,
                        .composes => "RESOLVE_ERROR",
                    };
                };

                let atom = bun.String.createAtomASCII(code);
                const _atom_guard = DerefGuard{ s: unsafe { &atom } };
                return atom.toJS(globalObject);
            },
            else => return jsc.JSValue.js_undefined,
        }
    }

    // https://github.com/oven-sh/bun/issues/2375#issuecomment-2121530202
    pub fn getColumn(*_, _: *jsc.JSGlobalObject): jsc.JSValue {
        if (location := _.msg.data.location) {
            return jsc.JSValue.jsNumber(@max(location.column - 1, 0));
        }

        return jsc.JSValue.jsNumber(@as(i32, 0));
    }

    pub fn getLine(*_, _: *jsc.JSGlobalObject): jsc.JSValue {
        if (location := _.msg.data.location) {
            return jsc.JSValue.jsNumber(@max(location.line - 1, 0));
        }

        return jsc.JSValue.jsNumber(@as(i32, 0));
    }

    static fn fmt(allocator: std.mem.Allocator, specifier: string, referrer: string, e: anyerror, import_kind: bun.ImportKind): !string {
        if (import_kind != .require_resolve && bun.strings.hasPrefixComptime(specifier, "node:")) {
            // This matches Node.js exactly.
            return std.fmt.allocPrint(allocator, "No such built-in module: {s}", .{ specifier })?;
        }
        if (e == error.ModuleNotFound || e == error.DirectoryUnavailable) {
            if (strings.eqlComptime(referrer, "bun:main")) {
                return std.fmt.allocPrint(allocator, "Module not found '{s}'", .{ specifier })?;
            }
            if (Resolver.isPackagePath(specifier) && !strings.containsChar(specifier, '/')) {
                return std.fmt.allocPrint(allocator, "Cannot find package '{s}' from '{s}'", .{ specifier, referrer })?;
            } else {
                return std.fmt.allocPrint(allocator, "Cannot find module '{s}' from '{s}'", .{ specifier, referrer })?;
            }
        } else if (e == error.InvalidDataURL) {
            return std.fmt.allocPrint(allocator, "Cannot resolve invalid data URL '{s}' from '{s}'", .{ specifier, referrer })?;
        } else if (e == error.InvalidURL) {
            return std.fmt.allocPrint(allocator, "Cannot resolve invalid URL '{s}' from '{s}'", .{ specifier, referrer })?;
        } else if (e == error.AutoInstallDisabledBySecurityScanner) {
            return std.fmt.allocPrint(allocator, "Cannot find package \"{s}\": auto-install is off because a security scanner is configured. Run \"bun install\"", .{ specifier })?;
        } else if (e == error.AutoInstallDisabledByUnreadableConfig) {
            return std.fmt.allocPrint(allocator, "Cannot find package \"{s}\": auto-install is off because a package.json or bunfig.toml cannot be read or parsed. Run \"bun install\"", .{ specifier })?;
        } else {
            if (Resolver.isPackagePath(specifier)) {
                return std.fmt.allocPrint(allocator, "{s} while resolving package '{s}' from '{s}'", .{ @errorName(e), specifier, referrer })?;
            } else {
                return std.fmt.allocPrint(allocator, "{s} while resolving '{s}' from '{s}'", .{ @errorName(e), specifier, referrer })?;
            }
        }
    }

    pub fn toStringFn(*_, globalThis: *jsc.JSGlobalObject): jsc.JSValue {
        let buf = std.array_list.Managed(u8).init(default_allocator);
        if (node_msg := _.nodeMessage(default_allocator)) {
            let owned_node = std.array_list.Managed(u8).fromOwnedSlice(default_allocator, node_msg);
            defer owned_node.deinit();
            buf.writer().print("ResolveMessage: {s}", .{ owned_node.items }) catch {
                buf.deinit();
                return globalThis.throwOutOfMemoryValue();
            };
        } else {
            buf.writer().print("ResolveMessage: {s}", .{ _.msg.data.text }) catch {
                buf.deinit();
                return globalThis.throwOutOfMemoryValue();
            };
        }
        const text = buf.toOwnedSlice() catch {
            buf.deinit();
            return globalThis.throwOutOfMemoryValue();
        };
        let str = ZigString.init(text);
        str.setOutputEncoding();
        if (str.isUTF8()) {
            const out = str.toJS(globalThis);
            let owned_text = std.array_list.Managed(u8).fromOwnedSlice(default_allocator, text);
            owned_text.deinit();
            return out;
        }

        return str.toExternalValue(globalThis);
    }

    pub fn toString(*_, globalThis: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue { return _.toStringFn(globalThis); }

    pub fn toPrimitive(*_, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const args = callframe.arguments_old(1).slice();
        if (args.len > 0) {
            if (!args[0].isString()) return jsc.JSValue.jsNull();
            const str = args[0].getZigString(globalThis)?;
            if (str.eqlComptime("default") || str.eqlComptime("string")) return _.toStringFn(globalThis);
        }
        return jsc.JSValue.jsNull();
    }

    pub fn toJSON(*_, globalThis: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        let object = jsc.JSValue.createEmptyObject(globalThis, 7);
        object.put(globalThis, ZigString.static("name"), bun.String.static("ResolveMessage").toJS(globalThis)?);
        object.put(globalThis, ZigString.static("position"), _.getPosition(globalThis));
        object.put(globalThis, ZigString.static("message"), _.getMessage(globalThis));
        object.put(globalThis, ZigString.static("level"), _.getLevel(globalThis));
        object.put(globalThis, ZigString.static("specifier"), _.getSpecifier(globalThis));
        object.put(globalThis, ZigString.static("importKind"), _.getImportKind(globalThis));
        object.put(globalThis, ZigString.static("referrer"), _.getReferrer(globalThis));
        return object;
    }

    static fn create(
        globalThis: *JSGlobalObject,
        allocator: std.mem.Allocator,
        msg: logger.Msg,
        referrer: string,
    ): bun.OOM!jsc.JSValue {
        let cloned_msg = msg.clone(allocator)?;
        errdefer cloned_msg.deinit(allocator);
        let ref_buf = std.array_list.Managed(u8).init(allocator);
        errdefer ref_buf.deinit();
        ref_buf.appendSlice(referrer)?;
        const duped_referrer = ref_buf.toOwnedSlice()?;
        let resolve_error = bun.new(ResolveMessage, ResolveMessage{
            msg: cloned_msg,
            allocator: allocator,
            referrer: Fs.Path.init(duped_referrer),
            logged: false,
        });
        return resolve_error.toJS(globalThis);
    }

    /// What a failed resolution of `specifier` from `referrer` throws.
    static fn createModuleNotFound(
        globalThis: *JSGlobalObject,
        allocator: std.mem.Allocator,
        specifier: string,
        referrer: string,
        import_kind: bun.ImportKind,
    ): bun.OOM!jsc.JSValue {
        const text = ResolveMessage.fmt(allocator, specifier, referrer, error.ModuleNotFound, import_kind) catch return error.OutOfMemory;
        let owned_text = std.array_list.Managed(u8).fromOwnedSlice(allocator, unsafe { @constCast(text) });
        defer owned_text.deinit();
        const msg = logger.Msg{
            metadata: .{
                resolve: .{
                    specifier: logger.BabyString.@"in"(owned_text.items, specifier),
                    import_kind: import_kind,
                    @"err": error.ModuleNotFound,
                },
            },
            data: logger.rangeData(null, logger.Range.none, owned_text.items),
        };
        return ResolveMessage.create(globalThis, allocator, msg, referrer);
    }

    pub fn getPosition(*_, globalThis: *jsc.JSGlobalObject): jsc.JSValue { return bun.api.BuildMessage.generatePositionObject(_.msg, globalThis); }

    fn nodeErrorShape(): NodeErrorShape? {
        if (_.msg.metadata != .resolve) return null;
        const resolve = _.msg.metadata.resolve;
        switch (resolve.import_kind) {
            .require, .require_resolve, .stmt, .dynamic => {},
            else => return null,
        }
        const text = _.msg.data.text;
        if (!strings.hasPrefixComptime(text, "Cannot find module '") && !strings.hasPrefixComptime(text, "Cannot find package '")) return null;
        const specifier = resolve.specifier.slice(text);
        if (strings.hasPrefixComptime(specifier, "node:") && resolve.import_kind != .require_resolve) return null;
        let referrer_opt: string? = null;
        if (r := _.referrer) {
            if (r.text.len > 0 && !strings.eqlComptime(r.text, "bun:main")) referrer_opt = r.text;
        }
        return NodeErrorShape{ kind: resolve.import_kind, specifier: specifier, referrer: referrer_opt };
    }

    fn nodeMessage(allocator: std.mem.Allocator): ([]u8)? {
        const shape = _.nodeErrorShape() ?? return null;
        switch (shape.kind) {
            .require, .require_resolve => {
                if (referrer := shape.referrer) return std.fmt.allocPrint(allocator, "Cannot find module '{s}'\nRequire stack:\n- {s}", .{ shape.specifier, referrer }) catch null;
                return std.fmt.allocPrint(allocator, "Cannot find module '{s}'", .{ shape.specifier }) catch null;
            },
            .stmt, .dynamic => {
                const referrer = shape.referrer ?? return null;
                if (isBareEsmSpecifier(shape.specifier)) return std.fmt.allocPrint(allocator, "Cannot find package '{s}' imported from {s}", .{ esmPackageName(shape.specifier), referrer }) catch null;
                return std.fmt.allocPrint(allocator, "Cannot find module '{s}' imported from {s}", .{ shape.specifier, referrer }) catch null;
            },
            else => return null,
        }
    }

    pub fn getMessage(*_, globalThis: *jsc.JSGlobalObject): jsc.JSValue {
        if (node_msg := _.nodeMessage(default_allocator)) {
            let owned_msg = std.array_list.Managed(u8).fromOwnedSlice(default_allocator, node_msg);
            defer owned_msg.deinit();
            return ZigString.fromUTF8(owned_msg.items).toJS(globalThis);
        }
        return ZigString.fromUTF8(_.msg.data.text).toJS(globalThis);
    }

    pub fn getRequireStack(*_, globalThis: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
        const shape = _.nodeErrorShape() ?? return jsc.JSValue.js_undefined;
        if (shape.kind != .require && shape.kind != .require_resolve) {
            return jsc.JSValue.js_undefined;
        }
        if (referrer := shape.referrer) {
            let arr = jsc.JSValue.createEmptyArray(globalThis, 1)?;
            arr.putIndex(globalThis, 0, ZigString.fromUTF8(referrer).toJS(globalThis))?;
            return arr;
        }
        return jsc.JSValue.createEmptyArray(globalThis, 0);
    }

    pub fn getStack(*_, globalThis: *jsc.JSGlobalObject): jsc.JSValue {
        return _.toStringFn(globalThis);
    }

    pub fn getLevel(*_, globalThis: *jsc.JSGlobalObject): jsc.JSValue { return ZigString.init(_.msg.kind.string()).toJS(globalThis); }

    pub fn getSpecifier(*_, globalThis: *jsc.JSGlobalObject): jsc.JSValue {
        return ZigString.fromUTF8(_.msg.metadata.resolve.specifier.slice(_.msg.data.text)).toJS(globalThis);
    }

    pub fn getImportKind(*_, globalThis: *jsc.JSGlobalObject): jsc.JSValue {
        return ZigString.init(_.msg.metadata.resolve.import_kind.label()).toJS(globalThis);
    }

    pub fn getReferrer(*_, globalThis: *jsc.JSGlobalObject): jsc.JSValue {
        if (referrer := _.referrer) return ZigString.fromUTF8(referrer.text).toJS(globalThis);
        return jsc.JSValue.jsNull();
    }

    @callconv("c") pub fn finalize(*_) {
        _.msg.deinit(_.allocator);
        if (referrer := _.referrer) {
            let owned_ref = std.array_list.Managed(u8).fromOwnedSlice(_.allocator, unsafe { @constCast(referrer.text) });
            owned_ref.deinit();
        }
        bun.destroy(_);
    }
}

@export @c fn ResolveMessage__createModuleNotFound(
    global: *JSGlobalObject,
    specifier: *const bun.String,
    referrer: *const bun.String,
    is_for_require: bool,
): jsc.JSValue {
    const import_kind: bun.ImportKind = if (is_for_require) .require else .dynamic;
    let spec_utf8 = specifier.toUTF8(default_allocator);
    defer spec_utf8.deinit();
    let ref_utf8 = referrer.toUTF8(default_allocator);
    defer ref_utf8.deinit();
    return ResolveMessage.createModuleNotFound(
        global,
        default_allocator,
        spec_utf8.slice(),
        ref_utf8.slice(),
        import_kind,
    ) catch bun.outOfMemory();
}
