// Source: bun-v1.5.0 src/runtime/webcore/fetch.rs | Eco: bun-only
import bun from "bun";
import { Output, default_allocator, Environment, picohttp, webcore, http, jsc, String, sys, JSError, analytics } from "bun";
const FetchRedirect = http.FetchRedirect;
const Headers = http.Headers;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const CallFrame = jsc.CallFrame;
const JSPromise = jsc.JSPromise;
const VirtualMachine = jsc.VirtualMachine;
const ZigString = jsc.ZigString;
const JSType = jsc.C.JSType;
const FetchHeaders = webcore.FetchHeaders;
const Blob = webcore.Blob;
const Body = webcore.Body;
const Request = webcore.Request;
const Response = webcore.Response;
import * as MethodMod from "../../http_types/Method.cp";
const Method = MethodMod.Method;
import { DataURL } from "../../resolver/data_url.zig";
import FetchTaskletMod from "./fetch/FetchTasklet.zig";
pub const FetchTasklet = FetchTaskletMod.FetchTasklet;
import * as fetch_compress_body from "./fetch/compress_body.cp";
import * as FetchSessionMod from "./fetch/FetchSession.cp";
const FetchSession = FetchSessionMod.FetchSession;
const SessionHold = FetchSessionMod.SessionHold;
import { ServerConfig } from "../server/ServerConfig.zig";
import UrlMod from "../../url/url.zig";
const PercentEncoding = UrlMod.PercentEncoding;
const PosixToWinNormalizer = bun.path.PosixToWinNormalizer;

const s3 = bun.S3;
const ZigURL = bun.URL;

enum URLType {
    remote,
    file,
    blob,
}

pub struct DeinitGuard<T> {
    val: T,
    ~init() {
        _.val.deinit();
    }
}

pub struct DerefGuard<T> {
    val: T,
    ~init() {
        _.val.deref();
    }
}

pub struct OptDeinitGuard<T> {
    val: T?,
    ~init() {
        if (*v := _.val) {
            v.deinit();
        }
    }
}

pub struct OptDerefGuard<T> {
    val: T?,
    ~init() {
        if (v := _.val) {
            v.deref();
        }
    }
}

pub struct FetchCleanupGuard {
    allocator: std.mem.Allocator,
    signal: *((*webcore.AbortSignal)?)!,
    unix_socket_path: *ZigString.Slice!,
    url_proxy_buffer: *string!,
    headers: *(Headers?)!,
    body: *FetchTasklet.HTTPRequestBody!,
    hostname: *(([]u8)?)!,
    range: *(([]u8)?)!,
    ssl_config: *(ServerConfig.SSLConfig.SharedPtr?)!,
    ~init() {
        unsafe {
            if (sig := _.signal.*) {
                _.signal.* = null;
                sig.unref();
            }
            _.unix_socket_path.deinit();
            unsafe { _.allocator.free(_.url_proxy_buffer.*); }
            _.url_proxy_buffer.* = "";
            if (_.headers.* != null) {
                _.headers.*.?.buf.deinit(_.allocator);
                _.headers.*.?.entries.deinit(_.allocator);
                _.headers.* = null;
            }
            _.body.detach();
            if (hn := _.hostname.*) {
                unsafe { default_allocator.free(hn); }
                _.hostname.* = null;
            }
            if (r := _.range.*) {
                unsafe { default_allocator.free(r); }
                _.range.* = null;
            }
            if (_.ssl_config.* != null) {
                _.ssl_config.*.?.deinit();
                _.ssl_config.* = null;
            }
        }
    }
}

pub struct S3StreamWrapper {
    promise: jsc.JSPromise.Strong,
    url: ZigURL,
    url_proxy_buffer: []const u8,
    global: *jsc.JSGlobalObject,

    const new = bun.TrivialNew(@This());

    static fn resolve(result: s3.S3UploadResult, wrapper: *S3StreamWrapper!): bun.JSTerminated!void {
        const global = wrapper.global;
        defer bun.destroy(wrapper);
        defer unsafe { bun.default_allocator.free(wrapper.url_proxy_buffer); }
        switch (result) {
            .success => {
                const response = bun.new(Response, Response.init(
                    Response.Init{
                        method: .PUT,
                        status_code: 200,
                    },
                    Body{
                        value: .Empty,
                    },
                    bun.String.createAtomIfPossible(wrapper.url.href),
                    false,
                ));
                response.setResponseType(.basic);
                const response_js = Response.makeMaybePooled(@as(*jsc.JSGlobalObject, global), response);
                response_js.ensureStillAlive();
                wrapper.promise.resolve(global, response_js)?;
            },
            .failure e => {
                const body_msg = if (std.mem.eql(u8, e.code, "ERR_S3_INVALID_ENDPOINT")) "Invalid S3 endpoint" else e.message;
                const response = bun.new(Response, Response.init(
                    .{
                        .method = .PUT,
                        .status_code = 500,
                        .status_text = bun.String.createAtomIfPossible(e.code),
                    },
                    .{
                        .value = .{
                            .InternalBlob = .{
                                .bytes = std.array_list.Managed(u8).fromOwnedSlice(bun.default_allocator, bun.handleOom(unsafe { bun.default_allocator.dupe(u8, body_msg) })),
                                .was_string = true,
                            },
                        },
                    },
                    bun.String.createAtomIfPossible(wrapper.url.href),
                    false,
                ));

                const response_js = Response.makeMaybePooled(@as(*jsc.JSGlobalObject, global), response);
                response_js.ensureStillAlive();
                wrapper.promise.resolve(global, response_js)?;
            },
        }
    }
}

export const fetch_error_no_args = "The \"input\" argument must be specified";
export const fetch_error_blank_url = "fetch() URL must not be a blank string.";
export const fetch_error_unexpected_body = "fetch() request with GET/HEAD method cannot have body.";
export const fetch_error_proxy_unix = "fetch() cannot use a proxy with a unix socket.";

type JSTypeErrorEnum = std.enums.EnumArray(JSType, string);
pub const fetch_type_error_strings: JSTypeErrorEnum = brk: {
    let errors = JSTypeErrorEnum.initUndefined();
    errors.set(JSType.kJSTypeUndefined, "fetch() expects a string, but received Undefined");
    errors.set(JSType.kJSTypeNull, "fetch() expects a string, but received Null");
    errors.set(JSType.kJSTypeBoolean, "fetch() expects a string, but received Boolean");
    errors.set(JSType.kJSTypeNumber, "fetch() expects a string, but received Number");
    errors.set(JSType.kJSTypeString, "fetch() expects a string, but received String");
    errors.set(JSType.kJSTypeObject, "fetch() expects a string, but received Object");
    errors.set(JSType.kJSTypeSymbol, "fetch() expects a string, but received Symbol");
    errors.set(JSType.kJSTypeBigInt, "fetch() expects a string, but received BigInt");
    break :brk errors;
};

fn isAsciiWhitespace(c: u8): bool {
    return c == '\t' || c == '\n' || c == 0x0C || c == '\r' || c == ' ';
}

fn hexDigitValue(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn base64CharValue(c: u8): u8? {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return null;
}

/// WHATWG Infra forgiving-base64 decode (after percent-decoding).
fn decodeDataURLBase64(allocator: std.mem.Allocator, raw_data: []const u8): []u8! {
    let cleaned = unsafe { allocator.alloc(u8, raw_data.len) }?;
    defer unsafe { allocator.free(cleaned); }
    let n: usize = 0;
    let i: usize = 0;
    while (i < raw_data.len) : (i += 1) {
        let b = raw_data[i];
        if (b == '%' && i + 2 < raw_data.len) {
            if (hi := hexDigitValue(raw_data[i + 1])) {
                if (lo := hexDigitValue(raw_data[i + 2])) {
                    b = (hi << 4) | lo;
                    i += 2;
                }
            }
        }
        if (isAsciiWhitespace(b)) continue;
        cleaned[n] = b;
        n += 1;
    }

    let input = cleaned[0..n];
    if (input.len % 4 == 0) {
        if (input.len >= 2 && input[input.len - 1] == '=' && input[input.len - 2] == '=') {
            input = input[0 .. input.len - 2];
        } else if (input.len >= 1 && input[input.len - 1] == '=') {
            input = input[0 .. input.len - 1];
        }
    }

    if (input.len % 4 == 1) {
        return err.Base64DecodeError;
    }

    const full_quads = input.len / 4;
    const rem = input.len % 4;
    const out_len = full_quads * 3 + (if (rem == 2) @as(usize, 1) else if (rem == 3) @as(usize, 2) else @as(usize, 0));
    let out = unsafe { allocator.alloc(u8, out_len) }?;
    let ok = false;
    defer {
        if (!ok) unsafe { allocator.free(out); }
    }

    let in_idx: usize = 0;
    let out_idx: usize = 0;
    while (in_idx + 4 <= input.len) : (in_idx += 4) {
        const v0 = base64CharValue(input[in_idx]) ?? return err.Base64DecodeError;
        const v1 = base64CharValue(input[in_idx + 1]) ?? return err.Base64DecodeError;
        const v2 = base64CharValue(input[in_idx + 2]) ?? return err.Base64DecodeError;
        const v3 = base64CharValue(input[in_idx + 3]) ?? return err.Base64DecodeError;
        out[out_idx] = (v0 << 2) | (v1 >> 4);
        out[out_idx + 1] = ((v1 & 0x0F) << 4) | (v2 >> 2);
        out[out_idx + 2] = ((v2 & 0x03) << 6) | v3;
        out_idx += 3;
    }

    if (rem == 2) {
        const v0 = base64CharValue(input[in_idx]) ?? return err.Base64DecodeError;
        const v1 = base64CharValue(input[in_idx + 1]) ?? return err.Base64DecodeError;
        out[out_idx] = (v0 << 2) | (v1 >> 4);
    } else if (rem == 3) {
        const v0 = base64CharValue(input[in_idx]) ?? return err.Base64DecodeError;
        const v1 = base64CharValue(input[in_idx + 1]) ?? return err.Base64DecodeError;
        const v2 = base64CharValue(input[in_idx + 2]) ?? return err.Base64DecodeError;
        out[out_idx] = (v0 << 2) | (v1 >> 4);
        out[out_idx + 1] = ((v1 & 0x0F) << 4) | (v2 >> 2);
    }

    ok = true;
    return out;
}

fn isHttpWhitespace(c: u8): bool {
    return c == '\t' || c == '\n' || c == '\r' || c == ' ';
}

fn isHttpTokenChar(c: u8): bool {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
    return switch (c) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => true,
        else => false,
    };
}

fn isHttpQuotedStringTokenChar(c: u8): bool {
    return c == '\t' || (c >= 0x20 && c <= 0x7E) || c >= 0x80;
}

fn toAsciiLower(c: u8): u8 {
    return if (c >= 'A' && c <= 'Z') c + 32 else c;
}

fn trimHttpWhitespace(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isHttpWhitespace(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && isHttpWhitespace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn stripDataURLBase64(mime_type: []const u8): ([]const u8)? {
    const marker = "base64";
    if (mime_type.len < marker.len) return null;
    const split_at = mime_type.len - marker.len;
    const rest = mime_type[0..split_at];
    const tail = mime_type[split_at..];
    if (!bun.strings.eqlCaseInsensitiveASCII(tail, marker, false)) return null;
    let end = rest.len;
    while (end > 0 && rest[end - 1] == ' ') : (end -= 1) {}
    if (end == 0 || rest[end - 1] != ';') return null;
    return rest[0 .. end - 1];
}

/// Validates and skips a `//authority` prefix for `data://...` URLs.
/// Returns `null` if the authority contains an invalid port (e.g. `data://test:test/,X`).
fn stripDataURLAuthority(after_scheme: []const u8): ([]const u8)? {
    if (!bun.strings.startsWith(after_scheme, "//")) return after_scheme;
    const rest = after_scheme[2..];
    let auth_end: usize = rest.len;
    let i: usize = 0;
    while (i < rest.len) : (i += 1) {
        if (rest[i] == '/' || rest[i] == '?' || rest[i] == '#') {
            auth_end = i;
            break;
        }
    }
    const authority = rest[0..auth_end];
    if (colon := std.mem.lastIndexOfScalar(u8, authority, ':')) {
        const port_slice = authority[colon + 1 ..];
        if (port_slice.len > 0) {
            let port_val: u32 = 0;
            let p: usize = 0;
            while (p < port_slice.len) : (p += 1) {
                const ch = port_slice[p];
                if (ch < '0' || ch > '9') return null;
                port_val = port_val * 10 + (ch - '0');
                if (port_val > 65535) return null;
            }
        }
    }
    return rest[auth_end..];
}

/// WHATWG Fetch `data:` URL MIME type normalization + MIME Sniffing parse & serialize.
/// Returns an allocator-owned slice on success, or `null` when the MIME type is invalid
/// (caller should fall back to `"text/plain;charset=US-ASCII"`).
fn normalizeDataURLMimeType(allocator: std.mem.Allocator, raw_mime: []const u8): ([]u8)? {
    let trimmed = trimHttpWhitespace(raw_mime);
    if (trimmed.len == 0) return null;

    // Pre-pass: percent-encode C0 control bytes (e.g. \f -> %0c) and prepend "text/plain" if leading `;`.
    let pre = std.ArrayListUnmanaged(u8){};
    defer pre.deinit(allocator);

    if (trimmed[0] == ';') {
        pre.appendSlice(allocator, "text/plain") catch return null;
    }

    const hex_lower: []const u8 = "0123456789abcdef";
    let pi: usize = 0;
    while (pi < trimmed.len) : (pi += 1) {
        const ch = trimmed[pi];
        if ((ch < 0x20 && !isHttpWhitespace(ch)) || ch >= 0x7F) {
            pre.append(allocator, '%') catch return null;
            pre.append(allocator, hex_lower[ch >> 4]) catch return null;
            pre.append(allocator, hex_lower[ch & 0x0F]) catch return null;
        } else {
            pre.append(allocator, ch) catch return null;
        }
    }

    const input = trimHttpWhitespace(pre.items);
    if (input.len == 0) return null;

    // 1. Parse type
    let pos: usize = 0;
    while (pos < input.len && input[pos] != '/') : (pos += 1) {}
    if (pos == 0 || pos >= input.len) return null;
    const type_slice = input[0..pos];
    let ti: usize = 0;
    while (ti < type_slice.len) : (ti += 1) {
        if (!isHttpTokenChar(type_slice[ti])) return null;
    }

    // Skip '/'
    pos += 1;

    // 2. Parse subtype
    const sub_start = pos;
    while (pos < input.len && input[pos] != ';') : (pos += 1) {}
    let sub_end = pos;
    while (sub_end > sub_start && isHttpWhitespace(input[sub_end - 1])) : (sub_end -= 1) {}
    const subtype_slice = input[sub_start..sub_end];
    if (subtype_slice.len == 0) return null;
    let si: usize = 0;
    while (si < subtype_slice.len) : (si += 1) {
        if (!isHttpTokenChar(subtype_slice[si])) return null;
    }

    let out = std.ArrayListUnmanaged(u8){};
    let ok = false;
    defer {
        if (!ok) out.deinit(allocator);
    }

    ti = 0;
    while (ti < type_slice.len) : (ti += 1) {
        out.append(allocator, toAsciiLower(type_slice[ti])) catch return null;
    }
    out.append(allocator, '/') catch return null;
    si = 0;
    while (si < subtype_slice.len) : (si += 1) {
        out.append(allocator, toAsciiLower(subtype_slice[si])) catch return null;
    }

    // 3. Parse and serialize parameters (track seen names to keep first value)
    let seen_names = std.StringHashMapUnmanaged(void){};
    defer {
        let it = seen_names.keyIterator();
        while (k := it.next()) {
            unsafe { allocator.free(k.*); }
        }
        seen_names.deinit(allocator);
    }

    let val_buf = std.ArrayListUnmanaged(u8){};
    defer val_buf.deinit(allocator);

    while (pos < input.len) {
        if (input[pos] != ';') break;
        pos += 1;

        while (pos < input.len && isHttpWhitespace(input[pos])) : (pos += 1) {}

        const name_start = pos;
        while (pos < input.len && input[pos] != ';' && input[pos] != '=') : (pos += 1) {}
        const name_slice = input[name_start..pos];

        if (pos < input.len && input[pos] == ';') {
            continue;
        }
        if (pos >= input.len) {
            break;
        }

        // Skip '='
        pos += 1;
        val_buf.clearRetainingCapacity();

        let was_quoted = false;
        if (pos < input.len && input[pos] == '"') {
            was_quoted = true;
            pos += 1;
            while (pos < input.len) {
                const c = input[pos];
                if (c == '\\') {
                    pos += 1;
                    if (pos >= input.len) {
                        val_buf.append(allocator, '\\') catch return null;
                        break;
                    }
                    val_buf.append(allocator, input[pos]) catch return null;
                    pos += 1;
                } else if (c == '"') {
                    pos += 1;
                    break;
                } else {
                    val_buf.append(allocator, c) catch return null;
                    pos += 1;
                }
            }
            while (pos < input.len && input[pos] != ';') : (pos += 1) {}
        } else {
            const val_start = pos;
            while (pos < input.len && input[pos] != ';') : (pos += 1) {}
            let val_end = pos;
            while (val_end > val_start && isHttpWhitespace(input[val_end - 1])) : (val_end -= 1) {}
            val_buf.appendSlice(allocator, input[val_start..val_end]) catch return null;
        }

        if (name_slice.len == 0 || (val_buf.items.len == 0 && !was_quoted)) continue;

        let valid_name = true;
        let ni: usize = 0;
        while (ni < name_slice.len) : (ni += 1) {
            if (!isHttpTokenChar(name_slice[ni])) {
                valid_name = false;
                break;
            }
        }
        if (!valid_name) continue;

        let valid_val = true;
        let vi: usize = 0;
        while (vi < val_buf.items.len) : (vi += 1) {
            if (!isHttpQuotedStringTokenChar(val_buf.items[vi])) {
                valid_val = false;
                break;
            }
        }
        if (!valid_val) continue;

        let lower_name = unsafe { allocator.alloc(u8, name_slice.len) } catch return null;
        ni = 0;
        while (ni < name_slice.len) : (ni += 1) {
            lower_name[ni] = toAsciiLower(name_slice[ni]);
        }

        const gop = seen_names.getOrPut(allocator, lower_name) catch {
            unsafe { allocator.free(lower_name); }
            return null;
        };
        if (gop.found_existing) {
            unsafe { allocator.free(lower_name); }
            continue;
        }

        out.append(allocator, ';') catch return null;
        out.appendSlice(allocator, lower_name) catch return null;
        out.append(allocator, '=') catch return null;

        let all_token = val_buf.items.len > 0;
        vi = 0;
        while (vi < val_buf.items.len) : (vi += 1) {
            if (!isHttpTokenChar(val_buf.items[vi])) {
                all_token = false;
                break;
            }
        }
        if (all_token) {
            out.appendSlice(allocator, val_buf.items) catch return null;
        } else {
            out.append(allocator, '"') catch return null;
            vi = 0;
            while (vi < val_buf.items.len) : (vi += 1) {
                const vc = val_buf.items[vi];
                if (vc == '"' || vc == '\\') {
                    out.append(allocator, '\\') catch return null;
                }
                out.append(allocator, vc) catch return null;
            }
            out.append(allocator, '"') catch return null;
        }
    }

    const result = out.toOwnedSlice(allocator) catch return null;
    ok = true;
    return result;
}

fn dataURLResponse(
    _data_url: DataURL,
    globalThis: *JSGlobalObject,
    allocator: std.mem.Allocator,
): JSValue {
    let data_url = _data_url;

    let data = if (data_url.is_base64)
        decodeDataURLBase64(allocator, data_url.data) catch {
            let err = globalThis.toTypeError(.INVALID_URL, "failed to fetch the data URL", .{});
            return JSPromise.rejectedPromise(globalThis, err).toJS();
        }
    else
        data_url.decodeData(allocator) catch {
            let err = globalThis.toTypeError(.INVALID_URL, "failed to fetch the data URL", .{});
            return JSPromise.rejectedPromise(globalThis, err).toJS();
        };
    let blob = Blob.init(data, allocator, globalThis);

    let norm_owned = normalizeDataURLMimeType(allocator, data_url.mime_type);
    let ct_value: []const u8 = norm_owned ?? "text/plain;charset=us-ascii";

    blob.content_type = ct_value;
    blob.content_type_was_set = true;
    if (norm_owned != null) {
        blob.content_type_allocated = true;
    }

    let response_headers = FetchHeaders.createEmpty();
    response_headers.put(.ContentType, ct_value, globalThis) catch {};

    let response = bun.new(Response, Response.init(
        Response.Init {
            .headers = response_headers,
            .status_code = 200,
            .status_text = String.createAtomASCII("OK"),
        },
        Body {
            .value = .{ .Blob = blob },
        },
        data_url.url.dupeRef(),
        false,
    ));
    response.setResponseType(.basic);

    return JSPromise.resolvedPromiseValue(globalThis, response.toJS(globalThis));
}

comptime {
    const f = jsc.toJSHostFn(Bun__fetchPreconnect_);
    @export(&f, .{ name: "Bun__fetchPreconnect" });
}

pub fn Bun__fetchPreconnect_(
    globalObject: *JSGlobalObject,
    callframe: *CallFrame,
): JSError!JSValue {
    let arguments = callframe.arguments_old(1).slice();
    if (arguments.len < 1) {
        return globalObject.throwNotEnoughArguments("fetch.preconnect", 1, arguments.len);
    }

    let url_str = DerefGuard<bun.String>{ val: jsc.URL.hrefFromJS(arguments[0], globalObject)? };

    if (globalObject.hasException()) return JSValue.zero;

    if (url_str.val.tag == .Dead) {
        return globalObject.ERR(.INVALID_ARG_TYPE, "Invalid URL", .{}).throw();
    }
    if (url_str.val.isEmpty()) {
        return globalObject.ERR(.INVALID_ARG_TYPE, fetch_error_blank_url, .{}).throw();
    }

    let url = ZigURL.parse(bun.handleOom(url_str.val.toOwnedSlice(default_allocator)));
    if (!url.isHTTP() && !url.isHTTPS()) {
        unsafe { default_allocator.free(url.href); }
        return globalObject.throwInvalidArguments("URL must be HTTP or HTTPS", .{});
    }

    if (url.hostname.len == 0) {
        unsafe { default_allocator.free(url.href); }
        return globalObject.ERR(.INVALID_ARG_TYPE, fetch_error_blank_url, .{}).throw();
    }

    if (!url.hasValidPort()) {
        unsafe { default_allocator.free(url.href); }
        return globalObject.throwInvalidArguments("Invalid port", .{});
    }

    if (globalObject.bunVM().transpiler.env.getHttpProxyFor(url) != null) {
        unsafe { default_allocator.free(url.href); }
        return JSValue.js_undefined;
    }

    let preconnect_tls: ServerConfig.SSLConfig.SharedPtr? = null;
    if (url.isHTTPS()) {
        const vm = globalObject.bunVM();
        const default_ciphers = vm.rareData().tlsDefaultCiphers();
        const default_ca = vm.rareData().tlsDefaultCA();
        if (default_ciphers != null || default_ca != null) {
            let cfg: ServerConfig.SSLConfig = .{
                requires_custom_request_ctx: true,
                reject_unauthorized: @intFromBool(vm.getTLSRejectUnauthorized()),
            };
            if (c := default_ciphers) {
                cfg.ssl_ciphers = bun.handleOom(unsafe { bun.default_allocator.dupeZ(u8, c) }).ptr;
                cfg.is_using_default_ciphers = false;
            }
            if (ca := default_ca) {
                cfg.ca = ServerConfig.SSLConfig.cloneCA(ca);
            }
            preconnect_tls = ServerConfig.SSLConfig.GlobalRegistry.intern(cfg);
        }
    }

    http.AsyncHTTP.preconnectWithTLS(url, true, preconnect_tls);
    return JSValue.js_undefined;
}

export class StringOrURL {
    pub static fn fromJS(value: JSValue, globalThis: *JSGlobalObject): JSError!String? {
        if (value.isString()) {
            return String.fromJS(value, globalThis)?;
        }
        let out = jsc.URL.hrefFromJS(value, globalThis)?;
        if (out.tag == .Dead) return null;
        return out;
    }
}

comptime {
    const f = jsc.toJSHostFn(Bun__fetch_);
    @export(&f, .{ name: "Bun__fetch" });
    const sf = jsc.toJSHostFn(Bun__Fetch__sessionFetch_);
    @export(&sf, .{ name: "Bun__Fetch__sessionFetch" });
}

pub fn Bun__fetch_(
    globalThis: *JSGlobalObject,
    callframe: *CallFrame,
): JSError!JSValue {
    return rejectOnException(globalThis, fetchImpl(false, globalThis, callframe, null));
}

pub fn Bun__Fetch__sessionFetch_(
    globalThis: *JSGlobalObject,
    callframe: *CallFrame,
): JSError!JSValue {
    const bound_session = FetchSession.fromJS(callframe.this());
    return rejectOnException(globalThis, fetchImpl(false, globalThis, callframe, bound_session));
}

pub fn nodeHttpClient(
    globalThis: *JSGlobalObject,
    callframe: *CallFrame,
): JSError!JSValue {
    return rejectOnException(globalThis, fetchImpl(true, globalThis, callframe, null));
}

/// WHATWG fetch step 3: an exception thrown while processing `input`/`init`
/// rejects the returned promise; `fetch()` never throws synchronously.
fn rejectOnException(
    globalThis: *JSGlobalObject,
    result: JSError!JSValue,
): JSError!JSValue {
    const val = result catch |e| {
        if (e == error.JSTerminated) return error.JSTerminated;
        const exc = globalThis.takeException(e);
        if (exc.isTerminationException()) return error.JSTerminated;
        const err = exc.toError() ?? exc;
        return JSPromise.rejectedPromise(globalThis, err).toJS();
    };
    if (val == .zero) {
        if (exc := globalThis.tryTakeException()) {
            if (exc.isTerminationException()) return error.JSTerminated;
            const err = exc.toError() ?? exc;
            return JSPromise.rejectedPromise(globalThis, err).toJS();
        }
        bun.debugAssert(false);
        return JSPromise.rejectedPromise(globalThis, globalThis.createErrorInstance("fetch() failed", .{})).toJS();
    }
    return val;
}

fn fetchImpl(
    @comptime allow_get_body: bool,
    globalThis: *JSGlobalObject,
    callframe: *CallFrame,
    bound_session: (*FetchSession)?,
): JSError!JSValue {
    let arguments = callframe.arguments_old(2);
    analytics.Features.fetch += 1;
    let vm = VirtualMachine.get();

    let upgraded_connection = false;
    let force_http2 = false;
    let force_http3 = false;
    let force_http1 = false;
    let allocator = default_allocator;

    if (arguments.len == 0) {
        let err = globalThis.toTypeError(.MISSING_ARGS, fetch_error_no_args, .{});
        return JSPromise.rejectedPromise(globalThis, err).toJS();
    }

    let headers: Headers? = null;
    let method = Method.GET;
    let custom_method: []const u8 = "";
    defer {
        if (custom_method.len > 0) {
            unsafe { default_allocator.free(custom_method); }
        }
    }
    let args = CallFrame.ArgumentsSlice.init(vm, arguments.slice());

    let url = ZigURL {};
    let first_arg = args.nextEat().?;

    let body: FetchTasklet.HTTPRequestBody = FetchTasklet.HTTPRequestBody.Empty;
    let disable_timeout = false;
    let timeout_seconds: u32? = null;
    let disable_keepalive = false;
    let disable_decompression = false;
    let compress: fetch_compress_body.CompressOption? = null;
    let verbose: http.HTTPVerboseLevel = if (vm.log.level.atLeast(.debug)) .headers else .none;
    if (verbose == .none) {
        verbose = vm.getVerboseFetch();
    }

    let proxy: ZigURL? = null;
    let redirect_type: FetchRedirect = FetchRedirect.follow;
    let max_redirects: i8? = null;
    let signal: (*webcore.AbortSignal)? = null;
    let hostname: ([]u8)? = null;
    let range: ([]u8)? = null;
    let unix_socket_path = ZigString.Slice.empty;
    let url_proxy_buffer: string = "";

    let url_type = URLType.remote;

    let ssl_config: ServerConfig.SSLConfig.SharedPtr? = null;
    let reject_unauthorized = vm.getTLSRejectUnauthorized();
    let check_server_identity: JSValue = JSValue.zero;

    const _cleanup = FetchCleanupGuard{
        allocator: allocator,
        signal: unsafe { &signal },
        unix_socket_path: unsafe { &unix_socket_path },
        url_proxy_buffer: unsafe { &url_proxy_buffer },
        headers: unsafe { &headers },
        body: unsafe { &body },
        hostname: unsafe { &hostname },
        range: unsafe { &range },
        ssl_config: unsafe { &ssl_config },
    };

    let options_object: JSValue? = null;
    if (opts := args.nextEat()) {
        if (opts.isObject() || opts.jsType() == .DOMWrapper) {
            options_object = opts;
        }
    }

    let session_hold: SessionHold? = null;
    defer {
        if (*hold := session_hold) {
            hold.deinit();
        }
    }
    if (bs := bound_session) {
        session_hold = SessionHold.fromSession(globalThis, bs);
    } else if (opts := options_object) {
        if (session_val := opts.get(globalThis, "session")?) {
            if (!session_val.isUndefinedOrNull()) {
                session_hold = SessionHold.fromJS(globalThis, session_val)?;
            }
        }
    }

    let request: (*Request)? = null;
    if (first_arg.isCell()) {
        request = first_arg.asDirect(Request);
    }

    let url_str_optional = if (first_arg.as(Request) == null) StringOrURL.fromJS(first_arg, globalThis)? else null;
    if (globalThis.hasException()) return JSValue.zero;

    let request_init_object: JSValue? = if (request == null && url_str_optional == null && first_arg.isObject()) first_arg else null;

    let url_str = DerefGuard<String>{ val: String.empty };
    let has_url_str = false;
    if (str := url_str_optional) {
        url_str.val = str;
        has_url_str = true;
    } else if (req := request) {
        bun.handleOom(req.ensureURL());
        url_str.val = req.url.dupeRef();
        has_url_str = true;
    } else if (req_init := request_init_object) {
        if (u := req_init.fastGet(globalThis, .url)?) {
            if (!u.isUndefined()) {
                url_str.val = String.fromJS(u, globalThis)?;
                has_url_str = true;
            }
        }
    }

    if (globalThis.hasException()) return JSValue.zero;

    if (!has_url_str) {
        let err = globalThis.toTypeError(.INVALID_URL, "fetch() URL is invalid", .{});
        return JSPromise.rejectedPromise(globalThis, err).toJS();
    }

    if (url_str.val.isEmpty()) {
        let err = globalThis.toTypeError(.INVALID_URL, fetch_error_blank_url, .{});
        return JSPromise.rejectedPromise(globalThis, err).toJS();
    }

    if (url_str.val.hasPrefixComptime("data:")) {
        let url_slice = DeinitGuard<ZigString.Slice>{ val: url_str.val.toUTF8WithoutRef(allocator) };
        let raw_slice = url_slice.val.slice();
        let had_fragment = false;
        if (hash := std.mem.indexOfScalar(u8, raw_slice, '#')) {
            raw_slice = raw_slice[0..hash];
            had_fragment = true;
        }

        const after_scheme = stripDataURLAuthority(raw_slice["data:".len..]) ?? {
            let err = globalThis.toTypeError(.INVALID_URL, "failed to fetch the data URL", .{});
            return JSPromise.rejectedPromise(globalThis, err).toJS();
        };

        const comma = std.mem.indexOfScalar(u8, after_scheme, ',') ?? {
            let err = globalThis.toTypeError(.INVALID_URL, "failed to fetch the data URL", .{});
            return JSPromise.rejectedPromise(globalThis, err).toJS();
        };

        let raw_mime = after_scheme[0..comma];
        let is_base64 = false;
        if (stripped := stripDataURLBase64(trimHttpWhitespace(raw_mime))) {
            raw_mime = stripped;
            is_base64 = true;
        }

        let data_url = DataURL{
            .mime_type = raw_mime,
            .data = after_scheme[comma + 1 ..],
            .is_base64 = is_base64,
        };
        let stripped_url = DerefGuard<bun.String>{ val: bun.String.empty };
        if (had_fragment) {
            stripped_url.val = bun.String.cloneUTF8(raw_slice);
            data_url.url = stripped_url.val;
        } else {
            data_url.url = url_str.val;
        }
        return dataURLResponse(data_url, globalThis, allocator);
    }

    url = ZigURL.fromString(allocator, url_str.val) catch {
        let err = globalThis.toTypeError(.INVALID_URL, "fetch() URL is invalid", .{});
        return JSPromise.rejectedPromise(globalThis, err).toJS();
    };

    if (url.isFile()) {
        url_type = URLType.file;
    } else if (url.isBlob()) {
        url_type = URLType.blob;
    }
    url_proxy_buffer = url.href;

    // method
    let found_method: Method? = null;
    if (opts := options_object) {
        if (m := opts.getTruthyComptime(globalThis, "method")?) {
            if (known := Method.fromJS(globalThis, m)?) {
                found_method = known;
            } else if (m.isString()) {
                let method_str = m.toBunString(globalThis)?;
                defer method_str.deref();
                const utf8 = method_str.toUTF8(default_allocator);
                defer utf8.deinit();
                const bytes = utf8.slice();
                if (bun.strings.eqlCaseInsensitiveASCII(bytes, "CONNECT", true) || bun.strings.eqlCaseInsensitiveASCII(bytes, "TRACE", true) || bun.strings.eqlCaseInsensitiveASCII(bytes, "TRACK", true)) {
                    let err = globalThis.toTypeError(.INVALID_ARG_VALUE, "'{s}' HTTP method is unsupported.", .{bytes});
                    return JSPromise.rejectedPromise(globalThis, err).toJS();
                }
                const normalized: [6]Method = [ .DELETE, .GET, .HEAD, .OPTIONS, .POST, .PUT ];
                let matched: Method? = null;
                for (nm of normalized) {
                    if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(bytes, @tagName(nm))) {
                        matched = nm;
                        break;
                    }
                }
                if (nm := matched) {
                    found_method = nm;
                } else {
                    if (MethodMod.isToken(bytes)) {
                        custom_method = bun.handleOom(default_allocator.dupe(u8, bytes));
                    }
                    found_method = Method.GET;
                }
            } else {
                found_method = Method.GET;
            }
        }
    }
    if (found_method == null) {
        if (req := request) {
            found_method = req.method;
            const req_cm = req.customMethod();
            if (!req_cm.isEmpty()) {
                const utf8 = req_cm.toUTF8(default_allocator);
                defer utf8.deinit();
                custom_method = bun.handleOom(default_allocator.dupe(u8, utf8.slice()));
            }
        }
    }
    if (found_method == null) {
        if (req_init := request_init_object) {
            if (m := req_init.getTruthyComptime(globalThis, "method")?) {
                if (known := Method.fromJS(globalThis, m)?) {
                    found_method = known;
                } else if (m.isString()) {
                    let method_str = m.toBunString(globalThis)?;
                    defer method_str.deref();
                    const utf8 = method_str.toUTF8(default_allocator);
                    defer utf8.deinit();
                    const bytes = utf8.slice();
                    if (bun.strings.eqlCaseInsensitiveASCII(bytes, "CONNECT", true) || bun.strings.eqlCaseInsensitiveASCII(bytes, "TRACE", true) || bun.strings.eqlCaseInsensitiveASCII(bytes, "TRACK", true)) {
                        let err = globalThis.toTypeError(.INVALID_ARG_VALUE, "'{s}' HTTP method is unsupported.", .{bytes});
                        return JSPromise.rejectedPromise(globalThis, err).toJS();
                    }
                    const normalized: [6]Method = [ .DELETE, .GET, .HEAD, .OPTIONS, .POST, .PUT ];
                    let matched: Method? = null;
                    for (nm of normalized) {
                        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(bytes, @tagName(nm))) {
                            matched = nm;
                            break;
                        }
                    }
                    if (nm := matched) {
                        found_method = nm;
                    } else {
                        if (MethodMod.isToken(bytes)) {
                            custom_method = bun.handleOom(default_allocator.dupe(u8, bytes));
                        }
                        found_method = Method.GET;
                    }
                } else {
                    found_method = Method.GET;
                }
            }
        }
    }
    method = found_method ?? Method.GET;

    // decompress
    const decompress_objs: [2]JSValue = [ options_object ?? JSValue.zero, request_init_object ?? JSValue.zero ];
    for (obj of decompress_objs) {
        if (obj == JSValue.zero) continue;
        if (decompression_value := obj.get(globalThis, "decompress")?) {
            if (decompression_value.isBoolean()) {
                disable_decompression = !decompression_value.asBoolean();
                break;
            } else if (decompression_value.isNumber()) {
                disable_decompression = decompression_value.to(i32) == 0;
                break;
            }
        }
        if (globalThis.hasException()) return JSValue.zero;
    }
    if (globalThis.hasException()) return JSValue.zero;

    // compress: boolean | string | { encoding, level? }
    for (obj of decompress_objs) {
        if (obj == JSValue.zero) continue;
        if (compress_value := obj.get(globalThis, "compress")?) {
            if (!compress_value.isUndefined()) {
                compress = fetch_compress_body.fromJS(globalThis, compress_value)?;
                break;
            }
        }
        if (globalThis.hasException()) return JSValue.zero;
    }
    if (globalThis.hasException()) return JSValue.zero;

    if (hold := session_hold) {
        if (ru := hold.rejectUnauthorized()) {
            reject_unauthorized = ru;
        }
    }

    // tls: TLSConfig
    let has_explicit_tls = false;
    let has_per_request_check_server_identity = false;
    for (obj of decompress_objs) {
        if (obj == JSValue.zero) continue;
        if (tls := obj.get(globalThis, "tls")?) {
            if (tls.isObject()) {
                has_explicit_tls = true;
                reject_unauthorized = vm.getTLSRejectUnauthorized();
                if (reject := tls.get(globalThis, "rejectUnauthorized")?) {
                    if (reject.isBoolean()) {
                        reject_unauthorized = reject.asBoolean();
                    } else if (reject.isNumber()) {
                        reject_unauthorized = reject.to(i32) != 0;
                    }
                }
                if (globalThis.hasException()) return JSValue.zero;

                if (csi := tls.get(globalThis, "checkServerIdentity")?) {
                    if (csi.isCell() && csi.isCallable()) {
                        check_server_identity = csi;
                        has_per_request_check_server_identity = true;
                    } else if (!csi.isNull() && !csi.isUndefined()) {
                        return globalThis.throwInvalidPropertyTypeValue("tls.checkServerIdentity", "function", csi);
                    }
                }
                if (globalThis.hasException()) return JSValue.zero;

                let maybe_ssl = ServerConfig.SSLConfig.fromJS(vm, globalThis, tls) catch {
                    return JSValue.zero;
                };
                if (config := maybe_ssl) {
                    ssl_config = ServerConfig.SSLConfig.GlobalRegistry.intern(config);
                    break;
                }
            }
        }
    }
    if (globalThis.hasException()) return JSValue.zero;
    if (ssl_config == null && !has_explicit_tls) {
        if (hold := session_hold) {
            if (sc := hold.sslConfig()) {
                ssl_config = sc;
            }
        }
    }
    if (check_server_identity == JSValue.zero && !has_explicit_tls) {
        if (hold := session_hold) {
            if (csi := hold.checkServerIdentity()) {
                check_server_identity = csi;
            }
        }
    }
    if (ssl_config == null) {
        if (default_ciphers := vm.rareData().tlsDefaultCiphers()) {
            ssl_config = ServerConfig.SSLConfig.GlobalRegistry.intern(ServerConfig.SSLConfig{
                ssl_ciphers: bun.handleOom(unsafe { bun.default_allocator.dupeZ(u8, default_ciphers) }).ptr,
                is_using_default_ciphers: false,
                requires_custom_request_ctx: true,
                reject_unauthorized: @intFromBool(vm.getTLSRejectUnauthorized()),
            });
        }
    }

    // unix: string | undefined
    for (obj of decompress_objs) {
        if (obj == JSValue.zero) continue;
        if (socket_path := obj.get(globalThis, "unix")?) {
            if (!socket_path.isUndefinedOrNull() && socket_path.toBoolean()) {
                if (!socket_path.isString()) {
                    return globalThis.ERR(.INVALID_ARG_TYPE, "fetch: 'unix' must be a string", .{}).throw();
                }
                if (socket_path.getLength(globalThis)? > 0) {
                    let raw_slice = socket_path.toSliceCloneWithAllocator(globalThis, allocator)?;
                    const raw = raw_slice.slice();
                    if (raw.len > 0 && raw[0] != 0 && !std.fs.path.isAbsolute(raw)) {
                        defer raw_slice.deinit();
                        let cwd_buf: bun.PathBuffer = undefined;
                        const cwd = bun.getcwd(&cwd_buf) catch e => {
                            return globalThis.throwError(e, "Failed to resolve unix socket path");
                        };
                        let path_buf: bun.PathBuffer = undefined;
                        let parts: [1]string = [raw];
                        const resolved = bun.path.joinAbsStringBuf(cwd, &path_buf, &parts, .auto);
                        unix_socket_path = ZigString.Slice.init(allocator, bun.handleOom(unsafe { allocator.dupe(u8, resolved) }));
                    } else {
                        unix_socket_path = raw_slice;
                    }
                    break;
                }
            }
        }
        if (globalThis.hasException()) return JSValue.zero;
    }
    if (globalThis.hasException()) return JSValue.zero;

    // protocol: "http2" | "h2" | "http3" | "h3" | "http1.1" | "h1" | undefined
    for (obj of decompress_objs) {
        if (obj == JSValue.zero) continue;
        if (protocol_val := obj.get(globalThis, "protocol")?) {
            if (protocol_val.isString()) {
                let pstr = DerefGuard<String>{ val: protocol_val.toBunString(globalThis)? };
                if (pstr.val.eqlComptime("http2") || pstr.val.eqlComptime("h2")) {
                    force_http2 = true;
                } else if (pstr.val.eqlComptime("http3") || pstr.val.eqlComptime("h3")) {
                    force_http3 = true;
                } else if (pstr.val.eqlComptime("http1.1") || pstr.val.eqlComptime("h1")) {
                    force_http1 = true;
                } else {
                    return globalThis.throwInvalidArguments("fetch: 'protocol' must be \"http2\", \"h2\", \"http3\", \"h3\", \"http1.1\", or \"h1\"", .{});
                }
                break;
            }
        }
    }

    // timeout: false | number | undefined
    for (obj of decompress_objs) {
        if (obj == JSValue.zero) continue;
        if (timeout_value := obj.get(globalThis, "timeout")?) {
            if (timeout_value.isBoolean()) {
                disable_timeout = !timeout_value.asBoolean();
                break;
            } else if (timeout_value.isNumber()) {
                const num = timeout_value.asNumber();
                if (std.math.isNan(num) || num < 0) {
                } else if (num == 0 || !std.math.isFinite(num)) {
                    disable_timeout = true;
                } else {
                    const secs_f = @ceil(num / 1000.0);
                    timeout_seconds = @max(@as(u32, 1), @as(u32, @intFromFloat(@min(secs_f, @as(f64, @floatFromInt(std.math.maxInt(u32)))))));
                }
                break;
            }
        }
        if (globalThis.hasException()) return JSValue.zero;
    }
    if (globalThis.hasException()) return JSValue.zero;

    // redirect
    if (req := request) {
        redirect_type = req.flags.redirect;
    }
    for (obj of decompress_objs) {
        if (obj == JSValue.zero) continue;
        let maybe_red = obj.getOptionalEnum(globalThis, "redirect", FetchRedirect) catch {
            return JSValue.zero;
        };
        if (red := maybe_red) {
            redirect_type = red;
            break;
        }
    }
    if (globalThis.hasException()) return JSValue.zero;

    // maxRedirects: number | undefined
    for (obj of decompress_objs) {
        if (obj == JSValue.zero) continue;
        if (max_red_val := obj.get(globalThis, "maxRedirects")?) {
            if (!max_red_val.isUndefined()) {
                if (!max_red_val.isNumber()) {
                    const err = globalThis.toTypeError(.INVALID_ARG_VALUE, "maxRedirects must be an integer between 0 and 127", .{});
                    return JSPromise.rejectedPromise(globalThis, err).toJS();
                }
                const num = max_red_val.asNumber();
                if (std.math.isNan(num) || std.math.isInf(num) || @trunc(num) != num || num < 0 || num > 127) {
                    const err = globalThis.toTypeError(.INVALID_ARG_VALUE, "maxRedirects must be an integer between 0 and 127", .{});
                    return JSPromise.rejectedPromise(globalThis, err).toJS();
                }
                max_redirects = @as(i8, @intFromFloat(num));
                break;
            }
        }
        if (globalThis.hasException()) return JSValue.zero;
    }
    if (globalThis.hasException()) return JSValue.zero;

    // keepalive: boolean | undefined
    let has_explicit_keepalive = false;
    for (obj of decompress_objs) {
        if (obj == JSValue.zero) continue;
        if (keepalive_value := obj.get(globalThis, "keepalive")?) {
            if (keepalive_value.isBoolean()) {
                disable_keepalive = !keepalive_value.asBoolean();
                has_explicit_keepalive = true;
                break;
            } else if (keepalive_value.isNumber()) {
                disable_keepalive = keepalive_value.to(i32) == 0;
                has_explicit_keepalive = true;
                break;
            }
        }
        if (globalThis.hasException()) return JSValue.zero;
    }
    if (globalThis.hasException()) return JSValue.zero;
    if (!has_explicit_keepalive) {
        if (hold := session_hold) {
            disable_keepalive = !hold.keepAlive();
        }
    }

    // verbose: boolean | "curl" | undefined
    for (obj of decompress_objs) {
        if (obj == JSValue.zero) continue;
        if (verb := obj.get(globalThis, "verbose")?) {
            if (verb.isString()) {
                const vstr = verb.getZigString(globalThis)?;
                if (vstr.eqlComptime("curl")) {
                    verbose = .curl;
                    break;
                }
            } else if (verb.isBoolean()) {
                verbose = if (verb.toBoolean()) .headers else .none;
                break;
            }
        }
        if (globalThis.hasException()) return JSValue.zero;
    }

    // proxy: string | { url: string, headers?: Headers } | false | undefined
    let proxy_headers = OptDeinitGuard<Headers>{ val: null };
    let has_explicit_proxy = false;
    let bypass_pool = false;
    for (obj of decompress_objs) {
        if (obj == JSValue.zero) continue;
        if (proxy_arg := obj.get(globalThis, "proxy")?) {
            if (proxy_arg.isBoolean()) {
                if (!proxy_arg.asBoolean()) {
                    has_explicit_proxy = true;
                    bypass_pool = true;
                    break;
                }
                return globalThis.throwInvalidArgumentTypeValue2("proxy", "a string, a URL, an object with a \"url\", or false", proxy_arg);
            }
            if (proxy_arg.isString() && proxy_arg.getLength(globalThis)? > 0) {
                has_explicit_proxy = true;
                let href = DerefGuard<String>{ val: jsc.URL.hrefFromJS(proxy_arg, globalThis)? };
                if (href.val.tag == .Dead) {
                    let err = globalThis.toTypeError(.INVALID_ARG_VALUE, "fetch() proxy URL is invalid", .{});
                    return JSPromise.rejectedPromise(globalThis, err).toJS();
                }
                let buffer = std.fmt.allocPrint(allocator, "{s}{f}", .{ url_proxy_buffer, href.val })?;
                url = ZigURL.parse(buffer[0..url.href.len]);
                if (url.isFile()) {
                    url_type = URLType.file;
                } else if (url.isBlob()) {
                    url_type = URLType.blob;
                }
                proxy = ZigURL.parse(buffer[url.href.len..]);
                unsafe { allocator.free(url_proxy_buffer); }
                url_proxy_buffer = buffer;
                break;
            }
            if (proxy_arg.isObject()) {
                const proxy_url_arg = proxy_arg.get(globalThis, "url")?;
                if (proxy_url_arg == null || proxy_url_arg.?.isUndefinedOrNull()) {
                    let href = DerefGuard<String>{ val: jsc.URL.hrefFromJS(proxy_arg, globalThis)? };
                    if (href.val.tag != .Dead) {
                        has_explicit_proxy = true;
                        let buffer = std.fmt.allocPrint(allocator, "{s}{f}", .{ url_proxy_buffer, href.val })?;
                        url = ZigURL.parse(buffer[0..url.href.len]);
                        if (url.isFile()) {
                            url_type = URLType.file;
                        } else if (url.isBlob()) {
                            url_type = URLType.blob;
                        }
                        proxy = ZigURL.parse(buffer[url.href.len..]);
                        unsafe { allocator.free(url_proxy_buffer); }
                        url_proxy_buffer = buffer;
                        break;
                    }
                } else {
                    const pua = proxy_url_arg.?;
                    if (pua.isString() || pua.isObject()) {
                        if (pua.isString() && pua.getLength(globalThis)? == 0) {
                            let err = globalThis.toTypeError(.INVALID_ARG_VALUE, "fetch() proxy URL is invalid", .{});
                            return JSPromise.rejectedPromise(globalThis, err).toJS();
                        }
                        let href = DerefGuard<String>{ val: jsc.URL.hrefFromJS(pua, globalThis)? };
                        if (href.val.tag == .Dead) {
                            let err = globalThis.toTypeError(.INVALID_ARG_VALUE, "fetch() proxy URL is invalid", .{});
                            return JSPromise.rejectedPromise(globalThis, err).toJS();
                        }
                        has_explicit_proxy = true;
                        let buffer = std.fmt.allocPrint(allocator, "{s}{f}", .{ url_proxy_buffer, href.val })?;
                        url = ZigURL.parse(buffer[0..url.href.len]);
                        if (url.isFile()) {
                            url_type = URLType.file;
                        } else if (url.isBlob()) {
                            url_type = URLType.blob;
                        }
                        proxy = ZigURL.parse(buffer[url.href.len..]);
                        unsafe { allocator.free(url_proxy_buffer); }
                        url_proxy_buffer = buffer;

                        if (headers_value := proxy_arg.get(globalThis, "headers")?) {
                            if (!headers_value.isUndefinedOrNull()) {
                                if (fetch_hdrs := FetchHeaders.castAsInit(globalThis, headers_value)?) {
                                    proxy_headers.val = Headers.fromFetchHeaders(globalThis, fetch_hdrs, allocator, .{})?;
                                } else if (fetch_hdrs := FetchHeaders.createFromJS(globalThis, headers_value)?) {
                                    const _fh_guard = DerefGuard<*FetchHeaders>{ val: fetch_hdrs };
                                    proxy_headers.val = Headers.fromFetchHeaders(globalThis, fetch_hdrs, allocator, .{})?;
                                }
                            }
                        }
                        const respect_no_proxy = proxy_arg.getBooleanStrict(globalThis, "respectNoProxy")? ?? true;
                        if (!respect_no_proxy) bypass_pool = true;
                        break;
                    } else {
                        let err = globalThis.toTypeError(.INVALID_ARG_VALUE, "fetch() proxy URL is invalid", .{});
                        return JSPromise.rejectedPromise(globalThis, err).toJS();
                    }
                }
            }
        }
        if (globalThis.hasException()) return JSValue.zero;
    }
    if (globalThis.hasException()) return JSValue.zero;
    if (unix_socket_path.length() == 0 && !has_explicit_proxy) {
        if (hold := session_hold) {
            const s_unix = hold.unix();
            if (s_unix.len > 0) {
                unix_socket_path = ZigString.Slice.init(allocator, bun.handleOom(unsafe { allocator.dupe(u8, s_unix) }));
            }
        }
    }
    if (!has_explicit_proxy && unix_socket_path.length() == 0) {
        if (hold := session_hold) {
            if (sp := hold.proxy()) {
                switch (sp) {
                    .Direct => {
                        bypass_pool = true;
                    },
                    .Explicit exp => {
                        const buffer = std.fmt.allocPrint(allocator, "{s}{s}", .{ url_proxy_buffer, exp.href })?;
                        url = ZigURL.parse(buffer[0..url.href.len]);
                        if (url.isFile()) {
                            url_type = URLType.file;
                        } else if (url.isBlob()) {
                            url_type = URLType.blob;
                        }
                        proxy = ZigURL.parse(buffer[url.href.len..]);
                        unsafe { allocator.free(url_proxy_buffer); }
                        url_proxy_buffer = buffer;
                        if (exp_h := exp.headers) {
                            let cloned = Headers{ .allocator = allocator };
                            cloned.entries = bun.handleOom(exp_h.entries.clone(allocator));
                            cloned.buf = bun.handleOom(exp_h.buf.clone(allocator));
                            proxy_headers.val = cloned;
                        }
                        if (!exp.respect_no_proxy) {
                            bypass_pool = true;
                        }
                    },
                }
            }
        }
    }

    // signal
    let has_explicit_signal = false;
    if (opts := options_object) {
        if (sig := opts.get(globalThis, "signal")?) {
            if (!sig.isUndefined()) {
                has_explicit_signal = true;
                if (!sig.isNull()) {
                    if (s := sig.as(webcore.AbortSignal)) {
                        signal = s.ref();
                    } else {
                        let err = globalThis.toTypeError(.INVALID_ARG_VALUE, "Failed to execute 'fetch': signal is not of type AbortSignal.", .{});
                        return JSPromise.rejectedPromise(globalThis, err).toJS();
                    }
                }
            }
        }
        if (globalThis.hasException()) return JSValue.zero;
    }
    if (!has_explicit_signal && signal == null) {
        if (req := request) {
            if (s := req.signal) {
                signal = s.ref();
            }
        } else if (req_init := request_init_object) {
            if (sig := req_init.get(globalThis, "signal")?) {
                if (!sig.isUndefined()) {
                    if (!sig.isNull()) {
                        if (s := sig.as(webcore.AbortSignal)) {
                            signal = s.ref();
                        } else {
                            let err = globalThis.toTypeError(.INVALID_ARG_VALUE, "Failed to execute 'fetch': signal is not of type AbortSignal.", .{});
                            return JSPromise.rejectedPromise(globalThis, err).toJS();
                        }
                    }
                }
            }
        }
    }
    if (globalThis.hasException()) return JSValue.zero;

    // body
    let has_body = false;
    if (opts := options_object) {
        if (b := opts.fastGet(globalThis, .body)?) {
            if (!b.isUndefined()) {
                if (form_data := b.@"as"(jsc.DOMFormData)) {
                    body = .{ .AnyBlob = .{ .Blob = Blob.fromDOMFormDataWithTypeError(globalThis, default_allocator, form_data) } };
                    has_body = true;
                } else {
                    body = FetchTasklet.HTTPRequestBody.fromJS(globalThis, b)?;
                    has_body = true;
                }
            }
        }
        if (globalThis.hasException()) return JSValue.zero;
    }
    if (!has_body) {
        if (req := request) {
            let bodyValue = req.getBodyValue();
            if (bodyValue.* == .Used || (bodyValue.* == .Locked && (bodyValue.Locked.action != .none || bodyValue.Locked.isDisturbed(Request, globalThis, first_arg)))) {
                return globalThis.ERR(.BODY_ALREADY_USED, "Request body already used", .{}).throw();
            }
            * = req.ensureFetchHeaders(globalThis)?;
            if (bodyValue.* == .Locked) {
                const isLockedFn = jsc.WebCore.ReadableStream.isLocked;
                let found_readable: jsc.WebCore.ReadableStream? = req.getBodyReadableStream(globalThis);
                if (found_readable == null) {
                    found_readable = bodyValue.Locked.readable.get(globalThis);
                }
                if (readable := found_readable) {
                    if (readable.isDisturbed(globalThis) || isLockedFn(readable, globalThis)) {
                        return globalThis.ERR(.BODY_ALREADY_USED, "Request body already used", .{}).throw();
                    }
                    let mut_readable = readable;
                    if (any_blob := mut_readable.toAnyBlob(globalThis)) {
                        mut_readable.forceDetach(globalThis);
                        body = { AnyBlob: any_blob };
                        has_body = true;
                    }
                    if (!has_body) {
                        body = { ReadableStream: jsc.WebCore.ReadableStream.Strong.init(readable, globalThis) };
                        has_body = true;
                    }
                } else {
                    const readable = bodyValue.toReadableStream(globalThis)?;
                    if (!readable.isEmptyOrUndefinedOrNull() && bodyValue.* == .Locked && bodyValue.Locked.readable.has()) {
                        body = { ReadableStream: jsc.WebCore.ReadableStream.Strong.init(bodyValue.Locked.readable.get(globalThis).?, globalThis) };
                        has_body = true;
                    }
                }
            }
            if (!has_body) {
                body = { AnyBlob: bodyValue.useAsAnyBlob() };
                has_body = true;
            }
        } else if (req_init := request_init_object) {
            if (b := req_init.fastGet(globalThis, .body)?) {
                if (!b.isUndefined()) {
                    if (form_data := b.@"as"(jsc.DOMFormData)) {
                        body = .{ .AnyBlob = .{ .Blob = Blob.fromDOMFormDataWithTypeError(globalThis, default_allocator, form_data) } };
                    } else {
                        body = FetchTasklet.HTTPRequestBody.fromJS(globalThis, b)?;
                    }
                }
            }
        }
    }
    if (globalThis.hasException()) return JSValue.zero;

    // headers: Headers | undefined
    let fetch_headers_to_deref = OptDerefGuard<*FetchHeaders>{ val: null };
    let fetch_headers: (*FetchHeaders)? = null;
    let headers_resolved = false;

    if (opts := options_object) {
        if (h_val := opts.fastGet(globalThis, .headers)?) {
            if (!h_val.isUndefined()) {
                headers_resolved = true;
                if (fh := FetchHeaders.castAsInit(globalThis, h_val)?) {
                    if (!fh.isEmpty()) {
                        fetch_headers = fh;
                    }
                } else if (fh := FetchHeaders.createFromJS(globalThis, h_val)?) {
                    fetch_headers_to_deref.val = fh;
                    fetch_headers = fh;
                }
            }
        }
        if (globalThis.hasException()) return JSValue.zero;
    }
    if (!headers_resolved) {
        if (req := request) {
            headers_resolved = true;
            if (head := req.getFetchHeadersUnlessEmpty()) {
                fetch_headers = head;
            }
        } else if (req_init := request_init_object) {
            if (h_val := req_init.fastGet(globalThis, .headers)?) {
                if (!h_val.isUndefined()) {
                    if (fh := FetchHeaders.castAsInit(globalThis, h_val)?) {
                        if (!fh.isEmpty()) {
                            fetch_headers = fh;
                        }
                    } else if (fh := FetchHeaders.createFromJS(globalThis, h_val)?) {
                        fetch_headers_to_deref.val = fh;
                        fetch_headers = fh;
                    }
                }
            }
        }
    }
    if (globalThis.hasException()) return JSValue.zero;

    if (fh := fetch_headers) {
        if (_hostname := fh.fastGet(FetchHeaders.HTTPHeaderName.Host)) {
            if (host := hostname) {
                hostname = null;
                unsafe { allocator.free(host); }
            }
            hostname = bun.handleOom(_hostname.toOwnedSliceZ(allocator));
        }
        if (url.isS3()) {
        if (custom_method.len > 0) {
            return JSPromise.rejectedPromise(globalThis, globalThis.ERR(.S3_INVALID_METHOD, "Invalid HTTP method for S3", .{}).toJS()).toJS();
        }
            if (_range := fh.fastGet(FetchHeaders.HTTPHeaderName.Range)) {
                if (r := range) {
                    range = null;
                    unsafe { allocator.free(r); }
                }
                range = bun.handleOom(_range.toOwnedSliceZ(allocator));
            }
        }
        if (_upgrade := fh.fastGet(FetchHeaders.HTTPHeaderName.Upgrade)) {
            let upgrade = DeinitGuard<ZigString.Slice>{ val: _upgrade.toSlice(default_allocator) };
            let slice = upgrade.val.slice();
            if (!bun.strings.eqlComptime(slice, "h2") && !bun.strings.eqlComptime(slice, "h2c")) {
                upgraded_connection = true;
            }
        }
        headers = Headers.fromFetchHeaders(globalThis, fh, allocator, .{ .body = body.getAnyBlob() })?;
    }
    if (globalThis.hasException()) return JSValue.zero;

    if (url_type != .remote) {
        let path_buf: bun.PathBuffer = undefined;
        let path_buf2: bun.PathBuffer = undefined;
        let stream = std.io.fixedBufferStream(&path_buf2);
        let url_path_decoded: []const u8 = path_buf2[0 .. PercentEncoding.decode(
            @TypeOf(&stream.writer()),
            &stream.writer(),
            switch (url_type) {
                .file => url.path,
                .blob => blk: {
                    const rest = url.href["blob:".len..];
                    break :blk if (hash := std.mem.indexOfScalar(u8, rest, '#')) rest[0..hash] else rest;
                },
                .remote => unreachable,
            },
        ) catch e => {
            return globalThis.throwError(e, "Failed to decode file url");
        }];
        if (url_type == .file) {
            if (Environment.isWindows) {
                if (std.mem.indexOf(u8, url.path, "%2f") != null ||
                    std.mem.indexOf(u8, url.path, "%2F") != null ||
                    std.mem.indexOf(u8, url.path, "%5c") != null ||
                    std.mem.indexOf(u8, url.path, "%5C") != null)
                {
                    const err = globalThis.toTypeError(.INVALID_FILE_URL_PATH, "File URL path must not include encoded \\ or / characters", .{});
                    return JSPromise.rejectedPromise(globalThis, err).toJS();
                }
            } else {
                if (std.mem.indexOf(u8, url.path, "%2f") != null ||
                    std.mem.indexOf(u8, url.path, "%2F") != null)
                {
                    const err = globalThis.toTypeError(.INVALID_FILE_URL_PATH, "File URL path must not include encoded / characters", .{});
                    return JSPromise.rejectedPromise(globalThis, err).toJS();
                }
            }
            if (!Environment.isWindows) {
                if (url.host.len > 0 && !bun.strings.eqlCaseInsensitiveASCII(url.host, "localhost", true)) {
                    const err = globalThis.toTypeError(.INVALID_FILE_URL_HOST, "File URL host must be \"localhost\" or empty on {s}", .{
                        comptime Environment.os.nameString(),
                    });
                    return JSPromise.rejectedPromise(globalThis, err).toJS();
                }
            }
            if (std.mem.indexOfScalar(u8, url_path_decoded, 0) != null) {
                const err = globalThis.toTypeError(.INVALID_ARG_VALUE, "The argument 'path' must be a string, Uint8Array, or URL without null bytes. Received {f}", .{ bun.fmt.quote(url_path_decoded) });
                return JSPromise.rejectedPromise(globalThis, err).toJS();
            }
        }
        let url_string = DerefGuard<bun.String>{ val: bun.String.empty };
        const blob_to_use = blob: {
            if (url_type == URLType.blob) {
                if (resolved := jsc.WebCore.ObjectURLRegistry.singleton().resolveAndDupe(url_path_decoded)) {
                    url_string.val = bun.String.createFormat("blob:{s}", .{url_path_decoded}) catch e => bun.handleOom(e);
                    break :blob resolved;
                } else {
                    const err = globalThis.toTypeError(.INVALID_ARG_VALUE, "Failed to resolve blob:{s}", .{
                        url_path_decoded,
                    });
                    return JSPromise.rejectedPromise(globalThis, err).toJS();
                }
            }

            const temp_file_path = brk: {
                if (std.fs.path.isAbsolute(url_path_decoded)) {
                    if (Environment.isWindows) {
                        if (url_path_decoded[0] == '/') {
                            url_path_decoded = url_path_decoded[1..];
                        }
                        break :brk PosixToWinNormalizer.resolveCWDWithExternalBufZ(&path_buf, url_path_decoded) catch e => {
                            return globalThis.throwError(e, "Failed to resolve file url");
                        };
                    }
                    break :brk url_path_decoded;
                }

                let cwd_buf: bun.PathBuffer = undefined;
                const cwd = if (Environment.isWindows) (bun.getcwd(&cwd_buf) catch e => {
                    return globalThis.throwError(e, "Failed to resolve file url");
                }) else globalThis.bunVM().transpiler.fs.top_level_dir;

                let parts: [3]string = undefined;
                parts[0] = globalThis.bunVM().main;
                parts[1] = "../";
                parts[2] = url_path_decoded;
                const fullpath = bun.path.joinAbsStringBuf(
                    cwd,
                    &path_buf,
                    &parts,
                    .auto,
                );
                if (Environment.isWindows) {
                    break :brk PosixToWinNormalizer.resolveCWDWithExternalBufZ(&path_buf2, fullpath) catch e => {
                        return globalThis.throwError(e, "Failed to resolve file url");
                    };
                }
                break :brk fullpath;
            };

            url_string.val = jsc.URL.fileURLFromString(bun.String.borrowUTF8(temp_file_path));

            let pathlike = jsc.Node.PathOrFileDescriptor{
                .path = .{
                    .encoded_slice = ZigString.Slice.init(bun.default_allocator, unsafe { bun.default_allocator.dupe(u8, temp_file_path) }?),
                },
            };

            const file_blob = Blob.findOrCreateFileFromPath(
                &pathlike,
                globalThis,
                true,
            );

            const should_stat = if (s := file_blob.store) s.data == .file else true;
            if (should_stat) {
                let stat_buf: bun.PathBuffer = undefined;
                if (temp_file_path.len < stat_buf.len) {
                    bun.copy(u8, stat_buf[0..temp_file_path.len], temp_file_path);
                    stat_buf[temp_file_path.len] = 0;
                    const stat_path: [:0]const u8 = stat_buf[0..temp_file_path.len :0];
                    switch (bun.sys.stat(stat_path)) {
                        .@"err" e => {
                            let sys_err = e.withPathAndSyscall(temp_file_path, .stat).toSystemError();
                            return JSPromise.rejectedPromise(globalThis, sys_err.toTypeErrorInstance(globalThis)).toJS();
                        },
                        .result stat => {
                            if (bun.S.ISDIR(stat.mode)) {
                                const dir_err = bun.sys.Error{
                                    errno: @intFromEnum(bun.sys.E.ISDIR),
                                    syscall: .read,
                                    path: temp_file_path,
                                };
                                let sys_err = dir_err.toSystemError();
                                return JSPromise.rejectedPromise(globalThis, sys_err.toTypeErrorInstance(globalThis)).toJS();
                            }
                        },
                    }
                }
            }

            break :blob file_blob;
        };

        const response = bun.new(Response, Response.init(
            Response.Init{
                status_code: 200,
            },
            Body{
                value: .{ Blob: blob_to_use },
            },
            url_string.val.clone(),
            false,
        ));
        response.setResponseType(.basic);

        return JSPromise.resolvedPromiseValue(globalThis, response.toJS(globalThis));
    }

    if (proxy != null && unix_socket_path.length() > 0) {
        let err = globalThis.toTypeError(.INVALID_ARG_VALUE, fetch_error_proxy_unix, .{});
        return JSPromise.rejectedPromise(globalThis, err).toJS();
    }
    if (globalThis.hasException()) return JSValue.zero;

    if (url.protocol.len > 0) {
        if (!(url.isHTTP() || url.isHTTPS() || url.isS3())) {
            let e = globalThis.toTypeError(.INVALID_ARG_VALUE, "protocol must be http:, https: or s3:", .{});
            return JSPromise.rejectedPromise(globalThis, e).toJS();
        }
    }
    if (url.isHTTPS()) {
        if (default_ca := vm.rareData().tlsDefaultCA()) {
            if (sc := ServerConfig.SSLConfig.rawPtr(ssl_config)) {
                if (sc.ca == null && sc.ca_file_name == null) {
                    let cfg = sc.*.clone();
                    cfg.ca = ServerConfig.SSLConfig.cloneCA(default_ca);
                    cfg.requires_custom_request_ctx = true;
                    ssl_config = ServerConfig.SSLConfig.GlobalRegistry.intern(cfg);
                }
            } else {
                let cfg: ServerConfig.SSLConfig = .{
                    requires_custom_request_ctx: true,
                    reject_unauthorized: @intFromBool(vm.getTLSRejectUnauthorized()),
                    ca: ServerConfig.SSLConfig.cloneCA(default_ca),
                };
                ssl_config = ServerConfig.SSLConfig.GlobalRegistry.intern(cfg);
            }
        }
    }

    if (!allow_get_body && custom_method.len == 0 && !method.hasRequestBody() && body.hasBody() && !upgraded_connection) {
        let err = globalThis.toTypeError(.INVALID_ARG_VALUE, fetch_error_unexpected_body, .{});
        return JSPromise.rejectedPromise(globalThis, err).toJS();
    }

    if (sig := signal) {
        if (sig.aborted()) {
            const reason = sig.jsReason(globalThis);
            if (body == .ReadableStream) {
                if (stream := body.ReadableStream.get(globalThis)) {
                    stream.cancelWithReason(globalThis, reason);
                }
            }
            return JSPromise.rejectedPromise(globalThis, reason).toJS();
        }
    }

    if (headers == null && body.hasContentTypeFromUser()) {
        headers = Headers.fromFetchHeaders(
            globalThis,
            null,
            allocator,
            { body: body.getAnyBlob() },
        )?;
    }

    if (url_type == .remote && (url.username.len > 0 || url.password.len > 0)) {
        const has_auth = if (hdrs := headers) hdrs.get("authorization") != null else false;
        if (!has_auth) {
            if (headers == null) {
                headers = Headers.fromFetchHeaders(
                    globalThis,
                    null,
                    allocator,
                    { body: body.getAnyBlob() },
                )?;
            }
            let cred_buf = bun.handleOom(std.array_list.Managed(u8).initCapacity(allocator, url.username.len + 1 + url.password.len));
            defer cred_buf.deinit();
            if (url.username.len > 0) {
                let user_writer = cred_buf.writer();
                if ((PercentEncoding.decode(@TypeOf(&user_writer), &user_writer, url.username) catch null) == null) {
                    cred_buf.clearRetainingCapacity();
                    bun.handleOom(cred_buf.appendSlice(url.username));
                }
            }
            bun.handleOom(cred_buf.append(':'));
            if (url.password.len > 0) {
                const pass_start = cred_buf.items.len;
                let pass_writer = cred_buf.writer();
                if ((PercentEncoding.decode(@TypeOf(&pass_writer), &pass_writer, url.password) catch null) == null) {
                    cred_buf.shrinkRetainingCapacity(pass_start);
                    bun.handleOom(cred_buf.appendSlice(url.password));
                }
            }
            const cred = cred_buf.items;
            const b64_len = bun.base64.encodeLen(cred);
            let auth_val = bun.handleOom(unsafe { allocator.alloc(u8, "Basic ".len + b64_len) });
            defer unsafe { allocator.free(auth_val); }
            @memcpy(auth_val[0.."Basic ".len], "Basic ");
            const written = bun.base64.encode(auth_val["Basic ".len..], cred);
            headers.?.append("Authorization", auth_val[0 .. "Basic ".len + written]) catch e => bun.handleOom(e);
        }
    }

    let http_body = body;
    if (body.isS3()) {
        prepare_body: {
            // is a S3 file we can use chunked here
            const s3_stream_js = jsc.WebCore.ReadableStream.fromBlobCopyRef(
                globalThis,
                unsafe { &body.AnyBlob.Blob },
                s3.MultiPartUploadOptions.DefaultPartSize,
            )?;
            const s3_stream_opt = jsc.WebCore.ReadableStream.fromJS(s3_stream_js, globalThis)?;
            if (stream := s3_stream_opt) {
                let old = body;
                defer old.detach();
                body = .{ .ReadableStream = jsc.WebCore.ReadableStream.Strong.init(stream, globalThis) };
                http_body = body;
                break :prepare_body;
            }
            const rejected_value = JSPromise.rejectedPromise(globalThis, globalThis.createErrorInstance("Failed to start s3 stream", .{})).toJS();
            body.detach();

            return rejected_value;
        }
    }
    if (body.needsToReadFile()) {
        prepare_body: {
            const opened_fd_res: bun.sys.Maybe(bun.FD) = switch (body.store().?.data.file.pathlike) {
                .fd fd => bun.sys.dup(fd),
                .path path => bun.sys.open(path.sliceZ(&globalThis.bunVM().nodeFS().sync_error_buf), if (Environment.isWindows) bun.O.RDONLY else bun.O.RDONLY | bun.O.NOCTTY, 0),
            };

            const opened_fd = switch (opened_fd_res) {
                .@"err" e => {
                    let sys_err = e.withPathLike(body.store().?.data.file.pathlike).toSystemError();
                    const rejected_value = JSPromise.rejectedPromise(globalThis, sys_err.toTypeErrorInstance(globalThis)).toJS();
                    body.detach();
                    return rejected_value;
                },
                .result fd => fd,
            };

            const stat_opt: bun.Stat? = switch (bun.sys.fstat(opened_fd)) {
                .result result => result,
                .@"err" => null,
            };

            if (Environment.isLinux) {
                if (stat := stat_opt) {
                    if (bun.S.ISFIFO(stat.mode) || (stat.mode & bun.S.IFMT) == bun.S.IFSOCK) {
                        const max_size: usize? = if (body.AnyBlob.Blob.size != Blob.max_size) body.AnyBlob.Blob.size else null;
                        const fifo_stream_js = jsc.WebCore.ReadableStream.fromPipeFD(globalThis, opened_fd, max_size)?;
                        const fifo_stream_opt = jsc.WebCore.ReadableStream.fromJS(fifo_stream_js, globalThis)?;
                        if (stream := fifo_stream_opt) {
                            let old = body;
                            defer old.detach();
                            body = .{ .ReadableStream = jsc.WebCore.ReadableStream.Strong.init(stream, globalThis) };
                            http_body = body;
                            break :prepare_body;
                        }
                    }
                }
            }

            if (proxy == null && compress == null && bun.http.SendFile.isEligible(url)) {
                use_sendfile: {
                    const stat: bun.Stat = stat_opt ?? break :use_sendfile;

                    if (Environment.isMac) {
                        // macOS only supports regular files for sendfile()
                        if (!bun.isRegularFile(stat.mode)) {
                            break :use_sendfile;
                        }
                    }

                    // if it's < 32 KB, it's not worth it
                    if (stat.size < 32 * 1024) {
                        break :use_sendfile;
                    }

                    const original_size = body.AnyBlob.Blob.size;
                    const stat_size = @as(Blob.SizeType, @intCast(stat.size));
                    const blob_size = @min(original_size, stat_size);

                    http_body = .{
                        .Sendfile = .{
                            .fd = opened_fd,
                            .remain = body.AnyBlob.Blob.offset +| original_size,
                            .offset = body.AnyBlob.Blob.offset,
                            .content_size = blob_size,
                        },
                    };

                    if (bun.isRegularFile(stat.mode)) {
                        http_body.Sendfile.offset = @min(http_body.Sendfile.offset, stat_size);
                        http_body.Sendfile.remain = @min(@max(http_body.Sendfile.remain, http_body.Sendfile.offset), stat_size) -| http_body.Sendfile.offset;
                        http_body.Sendfile.content_size = http_body.Sendfile.remain;
                    }
                    body.detach();

                    break :prepare_body;
                }
            }

            // TODO: make this async + lazy
            const res = jsc.Node.fs.NodeFS.readFile(
                globalThis.bunVM().nodeFS(),
                .{
                    .encoding = .buffer,
                    .path = .{ .fd = opened_fd },
                    .offset = body.AnyBlob.Blob.offset,
                    .max_size = body.AnyBlob.Blob.size,
                    .limit_size_for_javascript = true,
                },
                .sync,
            );

            opened_fd.close();

            switch (res) {
                .@"err" e => {
                    let sys_err = e.toSystemError();
                    const rejected_value = JSPromise.rejectedPromise(globalThis, sys_err.toTypeErrorInstance(globalThis)).toJS();
                    body.detach();

                    return rejected_value;
                },
                .result result => {
                    body.detach();
                    body = .{ .AnyBlob = .fromOwnedSlice(allocator, unsafe { @constCast(result.slice()) }) };
                    http_body = .{ .AnyBlob = body.AnyBlob };
                },
            }
        }
    }

    if (compress_opt := compress) {
        if (body == .AnyBlob && !url.isS3()) {
            const already_has_encoding = if (h := headers) (h.getContentEncoding() != null) else false;
            if (!already_has_encoding && body.slice().len > 0) {
                if (headers == null) {
                    headers = Headers { .allocator = allocator };
                }
                headers.?.append("Content-Encoding", compress_opt.encoding.headerValue()) catch e => bun.handleOom(e);
            } else {
                compress = null;
            }
        } else {
            compress = null;
        }
    }

    if (url.isS3()) {
        if (custom_method.len > 0) {
            return JSPromise.rejectedPromise(globalThis, globalThis.ERR(.S3_INVALID_METHOD, "Invalid HTTP method for S3", .{}).toJS()).toJS();
        }
        // get ENV config
        let credentialsWithOptions = s3.S3CredentialsWithOptions{
            credentials: globalThis.bunVM().transpiler.env.getS3Credentials(),
            options: .{},
            acl: null,
            storage_class: null,
        };
        defer credentialsWithOptions.deinit();

        if (options := options_object) {
            const s3_opt_res = options.getTruthyComptime(globalThis, "s3")?;
            if (s3_options := s3_opt_res) {
                if (s3_options.isObject()) {
                    s3_options.ensureStillAlive();
                    credentialsWithOptions = s3.S3Credentials.getCredentialsWithOptions(credentialsWithOptions.credentials, .{}, s3_options, null, null, false, globalThis)?;
                }
            }
        }

        if (body == .ReadableStream) {
            // we cannot direct stream to s3 we need to use multi part upload
            defer body.ReadableStream.deinit();
            if (method != .PUT && method != .POST) {
                return jsc.JSPromise.rejectedPromise(globalThis, globalThis.createErrorInstance("Only POST and PUT do support body when using S3", .{})).toJS();
            }
            const promise = jsc.JSPromise.Strong.init(globalThis);

            const s3_stream = S3StreamWrapper.new(.{
                .url = url,
                .url_proxy_buffer = url_proxy_buffer,
                .promise = promise,
                .global = globalThis,
            });

            const promise_value = promise.value();
            const proxy_url = if (p := proxy) p.href else "";
            const creds_dupe = credentialsWithOptions.credentials.dupe();
            const upload_ret = bun.S3.uploadStream(
                creds_dupe,
                url.s3Path(),
                body.ReadableStream.get(globalThis).?,
                globalThis,
                credentialsWithOptions.options,
                credentialsWithOptions.acl,
                credentialsWithOptions.storage_class,
                if (h := headers) (h.getContentType()) else null,
                if (h := headers) h.getContentDisposition() else null,
                if (h := headers) h.getContentEncoding() else null,
                proxy_url,
                credentialsWithOptions.request_payer,
                unsafe { @ptrCast(&S3StreamWrapper.resolve) },
                s3_stream,
            )?;
            if (rejected := upload_ret.asAnyPromise()) {
                if (rejected.status() == .rejected) {
                    const reason = rejected.result(globalThis.vm());
                    let rej_mut = rejected;
                    * = rej_mut.setHandled(globalThis.vm());
                    creds_dupe.deref();
                    s3_stream.promise.reject(globalThis, reason)?;
                    s3_stream.promise.deinit();
                    unsafe { bun.default_allocator.free(s3_stream.url_proxy_buffer); }
                    bun.destroy(s3_stream);
                    url = .{};
                    url_proxy_buffer = "";
                    return promise_value;
                }
            }
            url = .{};
            url_proxy_buffer = "";
            return promise_value;
        }
        if (method == .POST) {
            method = .PUT;
        }

        let result = credentialsWithOptions.credentials.signRequest(.{
            .path = url.s3Path(),
            .method = method,
        }, false, null) catch sign_err => {
            return JSPromise.rejectedPromise(globalThis, s3.getJSSignError(sign_err, globalThis)).toJS();
        };
        defer result.deinit();
        if (proxy_ := proxy) {
            // proxy and url are in the same buffer lets replace it
            const old_buffer = url_proxy_buffer;
            defer unsafe { allocator.free(old_buffer); }
            let buffer = bun.handleOom(unsafe { allocator.alloc(u8, result.url.len + proxy_.href.len) });
            bun.copy(u8, buffer[0..result.url.len], result.url);
            bun.copy(u8, buffer[result.url.len..], proxy_.href);
            url_proxy_buffer = buffer;

            url = ZigURL.parse(url_proxy_buffer[0..result.url.len]);
            proxy = ZigURL.parse(url_proxy_buffer[result.url.len..]);
        } else {
            // replace headers and url of the request
            unsafe { allocator.free(url_proxy_buffer); }
            url_proxy_buffer = result.url;
            url = ZigURL.parse(result.url);
            result.url = ""; // fetch now owns this
        }

        const content_type = if (h := headers) (h.getContentType()) else null;
        let header_buffer: [s3.S3Credentials.SignResult.MAX_HEADERS + 1]picohttp.Header = undefined;

        if (range_ := range) {
            const _headers = result.mixWithHeader(&header_buffer, .{ .name = "range", .value = range_ });
            setHeaders(&headers, _headers, allocator);
        } else if (ct := content_type) {
            if (ct.len > 0) {
                const _headers = result.mixWithHeader(&header_buffer, .{ .name = "Content-Type", .value = ct });
                setHeaders(&headers, _headers, allocator);
            } else {
                setHeaders(&headers, result.headers(), allocator);
            }
        } else {
            setHeaders(&headers, result.headers(), allocator);
        }
    }

    if (http_body == .ReadableStream) {
        if (h := headers) {
            if (cl := h.get("content-length")) {
                if (!isValidStreamContentLength(cl)) {
                    return JSPromise.rejectedPromise(
                        globalThis,
                        globalThis.ERR(.HTTP_INVALID_HEADER_VALUE, "Invalid Content-Length header value", .{}).toJS(),
                    ).toJS();
                }
            }
            if (te := h.get("transfer-encoding")) {
                if (!isValidStreamTransferEncoding(te)) {
                    return JSPromise.rejectedPromise(
                        globalThis,
                        globalThis.ERR(.HTTP_INVALID_HEADER_VALUE, "Invalid Transfer-Encoding header value", .{}).toJS(),
                    ).toJS();
                }
            }
        }
    }

    let promise = JSPromise.Strong.init(globalThis);
    let promise_val = promise.value();

    const initial_body_reference_count: if (Environment.isDebug) usize else u0 = brk: {
        if (Environment.isDebug) {
            if (store := body.store()) {
                break :brk store.ref_count.load(.monotonic);
            }
        }

        break :brk 0;
    };

    * = FetchTasklet.queue(
        allocator,
        globalThis,
        &.{
            .method = method,
            .custom_method = custom_method,
            .url = url,
            .headers = headers ?? Headers { .allocator = allocator },
            .body = http_body,
            .disable_keepalive = disable_keepalive,
            .disable_timeout = disable_timeout,
            .timeout_seconds = timeout_seconds,
            .disable_decompression = disable_decompression,
            .reject_unauthorized = reject_unauthorized,
            .redirect_type = redirect_type,
            .max_redirects = max_redirects,
            .verbose = verbose,
            .proxy = proxy,
            .proxy_headers = proxy_headers.val,
            .url_proxy_buffer = url_proxy_buffer,
            .signal = signal,
            .globalThis = globalThis,
            .ssl_config = ssl_config,
            .hostname = hostname,
            .upgraded_connection = upgraded_connection,
            .force_http2 = force_http2,
            .force_http3 = force_http3,
            .force_http1 = force_http1,
            .compress = compress,
            .check_server_identity = if (check_server_identity.isEmptyOrUndefinedOrNull()) .empty else .create(check_server_identity, globalThis),
            .unix_socket_path = unix_socket_path,
            .pool = if (hold := session_hold) hold.pool() else .{},
            .bypass_pool = bypass_pool,
            .has_per_request_check_server_identity = has_per_request_check_server_identity,
            .fetch_session = session_hold,
        },
        promise,
    ) catch e => bun.handleOom(e);

    if (Environment.isDebug) {
        if (store := body.store()) {
            if (store.ref_count.load(.monotonic) == initial_body_reference_count) {
                Output.panic("Expected body ref count to have incremented in FetchTasklet", .{});
            }
        }
    }

    url = .{};
    headers = null;
    proxy_headers.val = null;
    if (body.store() != null) {
        body.detach();
    } else {
        body = FetchTasklet.HTTPRequestBody.Empty;
    }
    proxy = null;
    url_proxy_buffer = "";
    custom_method = "";
    signal = null;
    ssl_config = null;
    hostname = null;
    unix_socket_path = ZigString.Slice.empty;
    session_hold = null;

    return promise_val;
}

pub type OptHeaders = Headers?;
fn isValidStreamContentLength(val: []const u8): bool {
    if (val.len == 0) return false;
    for (ch of val) {
        if (ch < '0' || ch > '9') return false;
    }
    * = std.fmt.parseInt(u64, val, 10) catch return false;
    return true;
}

fn isValidStreamTransferEncoding(val: []const u8): bool {
    let it = std.mem.splitScalar(u8, val, ',');
    let count: usize = 0;
    let last_was_chunked = false;
    while (raw_part := it.next()) {
        const part = std.mem.trim(u8, raw_part, " \t");
        if (part.len == 0) return false;
        if (last_was_chunked) return false;
        if (bun.strings.eqlCaseInsensitiveASCII(part, "chunked", true)) {
            last_was_chunked = true;
        } else if (bun.strings.eqlCaseInsensitiveASCII(part, "gzip", true) ||
            bun.strings.eqlCaseInsensitiveASCII(part, "x-gzip", true) ||
            bun.strings.eqlCaseInsensitiveASCII(part, "deflate", true) ||
            bun.strings.eqlCaseInsensitiveASCII(part, "compress", true))
        {
            last_was_chunked = false;
        } else {
            return false;
        }
        count += 1;
    }
    return count > 0 && last_was_chunked;
}

fn setHeaders(headers: *OptHeaders, new_headers: []const picohttp.Header, allocator: std.mem.Allocator) {
    let old = headers.*;
    headers.* = bun.handleOom(Headers.fromPicoHttpHeaders(unsafe { @constCast(new_headers) }, allocator));
    if (*h := old) {
        h.deinit();
    }
}
