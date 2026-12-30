// Source: bun-v1.5.0 src/runtime/webcore/FormData.rs | Eco: bun-only
import bun from "bun";
import {
    default_allocator,
    Output,
    strings,
    Semver,
    BabyList,
    http,
    JSError,
    JSTerminated,
    jsc,
} from "bun";
const Allocator = std.mem.Allocator;

fn dupeBytesManaged(allocator: Allocator, bytes: []const u8): []u8! {
    let list = std.array_list.Managed(u8).init(allocator);
    errdefer list.deinit();
    list.appendSlice(bytes)?;
    return list.toOwnedSlice()?;
}

fn freeBytesManaged(allocator: Allocator, bytes: []const u8) {
    let owned = std.array_list.Managed(u8).fromOwnedSlice(allocator, unsafe { @constCast(bytes) });
    owned.deinit();
}

const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const AnyPromise = jsc.AnyPromise;
const log = Output.scoped(.FormData, .visible);

struct DeinitGuard<T> {
    val: T,

    ~init() {
        _.val.deinit();
    }
}

struct DetachGuard<T> {
    val: T,

    ~init() {
        _.val.detach();
    }
}

struct OwnedBytesGuard {
    bytes: ([]u8)? = null,

    ~init() {
        if (b := _.bytes) freeBytesManaged(default_allocator, b);
    }
}

fn indexOfCaseInsensitiveASCII(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (haystack.len < needle.len) return null;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (strings.eqlCaseInsensitiveASCIIICheckLength(haystack[i .. i + needle.len], needle)) {
            return i;
        }
    }
    return null;
}

pub union(enum) _Encoding {
    URLEncoded: void,
    Multipart: []const u8,

    static fn get(content_type: []const u8): _Encoding? {
        if (indexOfCaseInsensitiveASCII(content_type, "application/x-www-form-urlencoded") != null)
            return _Encoding{ URLEncoded: undefined };

        if (indexOfCaseInsensitiveASCII(content_type, "multipart/form-data") == null) return null;

        const boundary = FormData.getBoundary(content_type) ?? return null;
        return {
            Multipart: boundary,
        };
    }
}

pub struct _AsyncFormData {
    encoding: _Encoding,
    allocator: Allocator,

    static fn init(allocator: Allocator, encoding: _Encoding): (*_AsyncFormData!)! {
        const enc: _Encoding = switch (encoding) {
            .Multipart => _Encoding{
                Multipart: dupeBytesManaged(allocator, encoding.Multipart)?,
            },
            else => encoding,
        };
        return bun.new(_AsyncFormData, _AsyncFormData{
            encoding: enc,
            allocator: allocator,
        });
    }

    fn deinit(*_) {
        if (_.encoding == .Multipart)
            freeBytesManaged(_.allocator, _.encoding.Multipart);
        bun.destroy(_);
    }

    fn toJS(*_, global: *JSGlobalObject, data: []const u8, promise_val: AnyPromise): JSTerminated!void {
        let promise = promise_val;
        if (_.encoding == .Multipart && _.encoding.Multipart.len == 0) {
            log("AsnycFormData.toJS -> promise.reject missing boundary", .{});
            promise.reject(global, jsc.ZigString.init("FormData missing boundary").toErrorInstance(global))?;
            return;
        }

        const js_value = FormData.toJS(
            global,
            data,
            _.encoding,
        ) catch e => {
            log("AsnycFormData.toJS -> failed ", .{});
            if (e == error.JSError) {
                if (exc := global.tryTakeException()) {
                    promise.reject(global, exc.toError() ?? exc)?;
                    return;
                }
            }
            promise.reject(global, global.createErrorInstance("FormData {s}", .{@errorName(e)}))?;
            return;
        };
        promise.resolve(global, js_value)?;
    }
}

pub union(enum) _FieldEntry {
    field: _Field,
    list: BabyList(_Field),
}

@c pub struct _FieldExternal {
    name: jsc.ZigString,
    value: jsc.ZigString,
    blob: (*jsc.WebCore.Blob)? = null,
}

pub struct _Field {
    value: []const u8 = "",
    filename: Semver.String = .{},
    content_type: Semver.String = .{},
    is_file: bool = false,
    zero_count: u8 = 0,

    pub const Entry = _FieldEntry;
    pub const External = _FieldExternal;
}

fn multipartFilenameExtension(filename: []const u8): []const u8 {
    const q = std.mem.indexOfScalar(u8, filename, '?') ?? filename.len;
    const path = filename[0..q];

    let segs: [32][]const u8 = undefined;
    let depth: usize = 0;
    let i: usize = 0;
    while (i < path.len) {
        while (i < path.len && (path[i] == '/' || path[i] == '\\')) : (i += 1) {}
        if (i >= path.len) break;
        const start = i;
        while (i < path.len && path[i] != '/' && path[i] != '\\') : (i += 1) {}
        const seg = path[start..i];
        if (std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            if (depth > 0) depth -= 1;
            continue;
        }
        if (depth < segs.len) {
            segs[depth] = seg;
            depth += 1;
        } else {
            segs[segs.len - 1] = seg;
        }
    }
    if (depth == 0) return "";
    let base = segs[depth - 1];

    if (colon := std.mem.indexOfScalar(u8, base, ':')) {
        const before = base[0..colon];
        const last_colon = std.mem.lastIndexOfScalar(u8, base, ':') ?? colon;
        const after = base[(last_colon + 1)..base.len];
        if (std.mem.indexOfScalar(u8, after, '.') != null) {
            base = after;
        } else {
            base = before;
        }
    }

    while (base.len > 0 && (base[base.len - 1] == '.' || base[base.len - 1] == ' ' || base[base.len - 1] == '\t')) {
        base = base[0..(base.len - 1)];
    }
    if (dot := std.mem.lastIndexOfScalar(u8, base, '.')) {
        return base[(dot + 1)..base.len];
    }
    return "";
}

fn isLegacyJsEssence(essence: []const u8): bool {
    return std.mem.eql(u8, essence, "application/javascript") ||
        std.mem.eql(u8, essence, "application/x-javascript") ||
        std.mem.eql(u8, essence, "application/ecmascript") ||
        std.mem.eql(u8, essence, "application/x-ecmascript") ||
        std.mem.eql(u8, essence, "text/x-javascript") ||
        std.mem.eql(u8, essence, "text/ecmascript") ||
        std.mem.eql(u8, essence, "text/x-ecmascript");
}

fn rawMimeHasMalformedParam(raw_trimmed: []const u8): bool {
    const semi = std.mem.indexOfScalar(u8, raw_trimmed, ';') ?? return false;
    let rest = raw_trimmed[(semi + 1)..raw_trimmed.len];
    while (rest.len > 0) {
        const next_semi = std.mem.indexOfScalar(u8, rest, ';') ?? rest.len;
        const part = std.mem.trim(u8, rest[0..next_semi], " \t\r\n");
        if (part.len > 0) {
            const eq = std.mem.indexOfScalar(u8, part, '=') ?? return true;
            if (eq == 0) return true;
        }
        if (next_semi >= rest.len) break;
        rest = rest[(next_semi + 1)..rest.len];
    }
    return false;
}

fn mimeHasNonUtf8Charset(serialized: []const u8): bool {
    const semi = std.mem.indexOfScalar(u8, serialized, ';') ?? return false;
    let rest = serialized[(semi + 1)..serialized.len];
    while (rest.len > 0) {
        const next_semi = std.mem.indexOfScalar(u8, rest, ';') ?? rest.len;
        const part = rest[0..next_semi];
        if (std.mem.startsWith(u8, part, "charset=")) {
            let val = part[8..part.len];
            if (val.len >= 2 && val[0] == '"' && val[val.len - 1] == '"') {
                val = val[1..(val.len - 1)];
            }
            return !std.ascii.eqlIgnoreCase(val, "utf-8");
        }
        if (next_semi >= rest.len) break;
        rest = rest[(next_semi + 1)..rest.len];
    }
    return false;
}

fn activeExtOverride(ext: []const u8, ext_mime_val: []const u8, essence: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, ext_mime_val, "text/html;charset=utf-8")) {
        if (!std.mem.eql(u8, essence, "text/html")) return "text/html;charset=utf-8";
    } else if (std.mem.eql(u8, ext_mime_val, "text/javascript;charset=utf-8")) {
        if (std.ascii.eqlIgnoreCase(ext, "ts") || std.ascii.eqlIgnoreCase(ext, "tsx")) return null;
        if (!std.mem.eql(u8, essence, "text/javascript")) return "text/javascript;charset=utf-8";
    } else if (std.mem.eql(u8, ext_mime_val, "image/svg+xml")) {
        if (!std.mem.eql(u8, essence, "image/svg+xml")) return "image/svg+xml";
    } else if (std.mem.eql(u8, ext_mime_val, "application/xhtml+xml")) {
        if (!std.mem.eql(u8, essence, "application/xhtml+xml")) return "application/xhtml+xml";
    } else if (std.mem.eql(u8, ext_mime_val, "application/xml")) {
        const is_xml = std.mem.eql(u8, essence, "application/xml") ||
            std.mem.eql(u8, essence, "text/xml") ||
            (std.mem.startsWith(u8, essence, "application/") && std.mem.endsWith(u8, essence, "+xml"));
        if (!is_xml) return "application/xml";
    }
    return null;
}

struct _MultipartWrapper {
    globalThis: *JSGlobalObject,
    form: *jsc.DOMFormData,

    fn onEntry(*_, name: Semver.String, field: _Field, buf: []const u8): JSError!void {
        const value_str = field.value;
        let key = jsc.ZigString.initUTF8(name.slice(buf));

        if (field.is_file) {
            const filename_str = field.filename.slice(buf);

            let blob_guard = DetachGuard<jsc.WebCore.Blob>{
                val: jsc.WebCore.Blob.create(value_str, default_allocator, _.globalThis, false),
            };
            blob_guard.val.is_jsdom_file = true;
            let filename = jsc.ZigString.initUTF8(filename_str);
            const raw_ct = field.content_type.slice(buf);
            const raw_trimmed = std.mem.trim(u8, raw_ct, " \t\r\n");
            const ext = multipartFilenameExtension(filename_str);
            const ext_mime = if (ext.len > 0) http.MimeType.byExtensionNoDefault(ext) else null;
            let was_set = false;
            let is_allocated = false;
            let content_type: []const u8 = "";

            if (raw_trimmed.len > 0) {
                const parsed = (http.MimeType.serializeMimeType(default_allocator, raw_trimmed) catch null);
                if (p := parsed) {
                    const essence_end = std.mem.indexOfScalar(u8, p, ';') ?? p.len;
                    const essence = p[0..essence_end];
                    if (std.mem.eql(u8, essence, "application/octet-stream")) {
                        default_allocator.free(p);
                        if (m := ext_mime) {
                            content_type = m.value;
                            was_set = false;
                            is_allocated = false;
                        } else if (m := http.MimeType.sniff(value_str)) {
                            content_type = m.value;
                            was_set = false;
                            is_allocated = false;
                        } else {
                            content_type = "application/octet-stream";
                            was_set = true;
                            is_allocated = false;
                        }
                    } else if (override_ct := (if (em := ext_mime) activeExtOverride(ext, em.value, essence) else null)) {
                        const non_utf8_js = std.mem.eql(u8, override_ct, "text/javascript;charset=utf-8") &&
                            isLegacyJsEssence(essence) && !mimeHasNonUtf8Charset(p);
                        default_allocator.free(p);
                        content_type = override_ct;
                        was_set = non_utf8_js;
                        is_allocated = false;
                    } else if (isLegacyJsEssence(essence)) {
                        default_allocator.free(p);
                        content_type = "text/javascript;charset=utf-8";
                        was_set = true;
                        is_allocated = false;
                    } else if (rawMimeHasMalformedParam(raw_trimmed)) {
                        for (*ch of p) {
                            ch = std.ascii.toLower(ch);
                        }
                        content_type = p;
                        was_set = false;
                        is_allocated = true;
                    } else {
                        default_allocator.free(p);
                        let duped = dupeBytesManaged(default_allocator, raw_trimmed) catch @panic("failed to allocate memory for blob content type");
                        for (*ch of duped) {
                            ch = std.ascii.toLower(ch);
                        }
                        content_type = duped;
                        was_set = true;
                        is_allocated = true;
                    }
                }
            }

            if (content_type.len == 0) {
                if (m := ext_mime) {
                    content_type = m.value;
                } else if (m := http.MimeType.sniff(value_str)) {
                    content_type = m.value;
                }
            }

            if (content_type.len > 0) {
                blob_guard.val.content_type = content_type;
                blob_guard.val.content_type_was_set = was_set;
                blob_guard.val.content_type_allocated = is_allocated;
            }

            if (!_.form.appendBlob(_.globalThis, &key, &blob_guard.val, &filename)) {
                return _.globalThis.throwOutOfMemory();
            }
        } else {
            let value = jsc.ZigString.initUTF8(value_str);
            if (!_.form.append(_.globalThis, &key, &value)) {
                return error.JSError;
            }
        }
    }
}

export class FormData {
    pub fields: Map;
    pub buffer: []const u8;

    pub const Map = std.ArrayHashMap(
        Semver.String,
        _FieldEntry,
        Semver.String.ArrayHashContext,
        false,
    );

    pub const Encoding = _Encoding;
    pub const AsyncFormData = _AsyncFormData;
    pub const Field = _Field;

    pub static fn getBoundary(content_type: []const u8): ([]const u8)? {
        const boundary_index = indexOfCaseInsensitiveASCII(content_type, "boundary=") ?? return null;
        const boundary_start = boundary_index + "boundary=".len;
        const begin = content_type[boundary_start..];
        if (begin.len == 0)
            return null;

        const boundary_end = strings.indexOfChar(begin, ';') ?? @as(u32, @truncate(begin.len));
        if (begin[0] == '"') {
            if (boundary_end > 1 && begin[boundary_end - 1] == '"') {
                return begin[1 .. boundary_end - 1];
            }
            return null;
        }

        return begin[0..boundary_end];
    }

    pub static fn toJS(globalThis: *JSGlobalObject, input: []const u8, encoding: _Encoding): !JSValue {
        switch (encoding) {
            .URLEncoded => {
                let str = jsc.ZigString.fromUTF8(strings.withoutUTF8BOM(input));
                const result = jsc.DOMFormData.createFromURLQuery(globalThis, &str);
                if (result == .zero) {
                    return error.JSError;
                }
                return result;
            },
            .Multipart boundary => return toJSFromMultipartData(globalThis, input, boundary),
        }
    }

    pub static fn fromMultipartData(
        globalThis: *JSGlobalObject,
        callframe: *jsc.CallFrame,
    ): JSError!JSValue {
        jsc.markBinding(@src());

        const args_ = callframe.arguments_old(2);
        const args = unsafe { args_.ptr[0..2] };

        const input_value = args[0];
        const boundary_value = args[1];
        let boundary_guard = DeinitGuard<jsc.ZigString.Slice>{ val: jsc.ZigString.Slice.empty };
        let boundary_copy_guard = OwnedBytesGuard{};

        let encoding = _Encoding{
            URLEncoded: undefined,
        };

        if (input_value.isEmptyOrUndefinedOrNull()) {
            return globalThis.throwInvalidArguments("input must not be empty", .{});
        }

        if (!boundary_value.isEmptyOrUndefinedOrNull()) {
            if (array_buffer := boundary_value.asArrayBuffer(globalThis)) {
                if (array_buffer.byteSlice().len > 0) {
                    const copied = dupeBytesManaged(default_allocator, array_buffer.byteSlice()) catch return globalThis.throwOutOfMemory();
                    boundary_copy_guard.bytes = copied;
                    encoding = .{ Multipart: copied };
                }
            } else if (boundary_value.isString()) {
                boundary_guard.val = boundary_value.toSliceOrNull(globalThis)?;
                if (boundary_guard.val.len > 0) {
                    encoding = .{ Multipart: boundary_guard.val.slice() };
                }
            } else {
                return globalThis.throwInvalidArguments("boundary must be a string or ArrayBufferView", .{});
            }
        }
        let input_guard = DeinitGuard<jsc.ZigString.Slice>{ val: jsc.ZigString.Slice{} };
        let input_copy_guard = OwnedBytesGuard{};
        let input: string = "";

        if (array_buffer := input_value.asArrayBuffer(globalThis)) {
            const copied = dupeBytesManaged(default_allocator, array_buffer.byteSlice()) catch return globalThis.throwOutOfMemory();
            input_copy_guard.bytes = copied;
            input = copied;
        } else if (input_value.isString()) {
            input_guard.val = input_value.toSliceOrNull(globalThis)?;
            input = input_guard.val.slice();
        } else if (blob := input_value.as(jsc.WebCore.Blob)) {
            input = blob.sharedView();
        } else {
            return globalThis.throwInvalidArguments("input must be a string or ArrayBufferView", .{});
        }

        return FormData.toJS(globalThis, input, encoding) catch e => {
            if (e == error.JSError) return error.JSError;
            if (e == error.JSTerminated) return error.JSTerminated;
            return globalThis.throwError(e, "while parsing FormData");
        };
    }

    pub static fn toJSFromMultipartData(
        globalThis: *JSGlobalObject,
        input: []const u8,
        boundary: []const u8,
    ): !JSValue {
        const form_data_value = jsc.DOMFormData.create(globalThis);
        form_data_value.ensureStillAlive();
        const form_opt = jsc.DOMFormData.fromJS(form_data_value);
        if (form_opt == null) {
            log("failed to create DOMFormData.fromJS", .{});
            return error.@"failed to parse multipart data";
        }
        const form = form_opt.?;

        {
            let wrap = _MultipartWrapper{
                globalThis: globalThis,
                form: form,
            };

            forEachMultipartEntry(input, boundary, *_MultipartWrapper, &wrap, _MultipartWrapper.onEntry) catch e => {
                log("failed to parse multipart data", .{});
                return e;
            };
        }

        return form_data_value;
    }

    static fn forEachMultipartEntry(
        input: []const u8,
        boundary: []const u8,
        comptime Ctx: type,
        ctx: Ctx,
        comptime iterator: fn (
            Ctx,
            Semver.String,
            _Field,
            []const u8,
        ): JSError!void,
    ): ! {
        let slice = input;
        let subslicer = Semver.SlicedString.init(input, input);

        let buf: [76]u8 = undefined;
        {
            const final_boundary = std.fmt.bufPrint(&buf, "--{s}--", .{boundary}) catch e => {
                if (e == error.NoSpaceLeft) {
                    return error.@"boundary is too long";
                }

                return e;
            };
            const final_boundary_index = strings.lastIndexOf(input, final_boundary);
            if (final_boundary_index == null) {
                return error.@"missing final boundary";
            }
            slice = slice[0..final_boundary_index.?];
        }

        const separator = std.fmt.bufPrint(&buf, "--{s}\r\n", .{boundary})?;
        let splitter = strings.split(slice, separator);
        * = splitter.next();

        while (chunk := splitter.next()) {
            let remain = chunk;
            const header_end = strings.indexOf(remain, "\r\n\r\n") ?? return error.@"is missing header end";
            const header = remain[0 .. header_end + 2];
            remain = remain[header_end + 4 ..];

            let field = _Field{};
            let name: Semver.String = .{};
            let filename: Semver.String? = null;
            let header_chunk = header;
            let is_file = false;
            while (header_chunk.len > 0) {
                const line_end = strings.indexOf(header_chunk, "\r\n") ?? return error.@"is missing header line end";
                const line = header_chunk[0..line_end];
                header_chunk = header_chunk[line_end + 2 ..];
                const colon = strings.indexOf(line, ":") ?? return error.@"is missing header colon separator";

                const key = line[0..colon];
                let value = if (line.len > colon + 1) line[colon + 1 ..] else "";
                if (strings.eqlCaseInsensitiveASCII(key, "content-disposition", true)) {
                    value = strings.trim(value, " \t");
                    if (strings.hasPrefixCaseInsensitive(value, "form-data")) {
                        const rest = value["form-data".len..];
                        if (rest.len == 0 || rest[0] == ';' || rest[0] == ' ' || rest[0] == '\t') {
                            value = strings.trim(rest, " \t;");
                        }
                    }

                    while (eql_start := strings.indexOf(value, "=")) {
                        const eql_key = strings.trim(value[0..eql_start], " ;");
                        value = value[eql_start + 1 ..];
                        if (strings.hasPrefixComptime(value, "\"")) {
                            value = value[1..];
                        }

                        let field_value = value;
                        {
                            let i: usize = 0;
                            while (i < field_value.len) : (i += 1) {
                                switch (field_value[i]) {
                                    '"' => {
                                        field_value = field_value[0..i];
                                        break;
                                    },
                                    '\\' => {
                                        i += @intFromBool(field_value.len > i + 1 && field_value[i + 1] == '"');
                                    },
                                    else => {},
                                }
                            }
                            value = value[@min(i + 1, value.len)..];
                        }

                        if (strings.eqlCaseInsensitiveASCII(eql_key, "name", true)) {
                            name = subslicer.sub(field_value).value();
                        } else if (strings.eqlCaseInsensitiveASCII(eql_key, "filename", true)) {
                            filename = subslicer.sub(field_value).value();
                            is_file = true;
                        }

                        if (!name.isEmpty() && filename != null) {
                            break;
                        }

                        if (semi_start := strings.indexOfChar(value, ';')) {
                            value = value[semi_start + 1 ..];
                        } else {
                            break;
                        }
                    }
                } else if (value.len > 0 && field.content_type.isEmpty() && strings.eqlCaseInsensitiveASCII(key, "content-type", true)) {
                    const trimmed = strings.trim(value, "; \t");
                    let valid_ct = true;
                    for (b of trimmed) {
                        if (!(b == '\t' || (b >= 0x20 && b <= 0x7E))) {
                            valid_ct = false;
                            break;
                        }
                    }
                    if (valid_ct) {
                        field.content_type = subslicer.sub(trimmed).value();
                    }
                }
            }

            if (name.len() + @as(usize, field.zero_count) == 0) {
                continue;
            }

            let body = remain;
            if (strings.endsWithComptime(body, "\r\n")) {
                body = body[0 .. body.len - 2];
            }
            field.value = body;
            if (fname := filename) {
                field.filename = fname;
            } else {
                field.filename = .{};
            }
            field.is_file = is_file;

            iterator(ctx, name, field, input)?;
        }
    }
}

comptime {
    const jsFunctionFromMultipartData = jsc.toJSHostFn(FormData.fromMultipartData);
    @export(&jsFunctionFromMultipartData, { name: "FormData__jsFunctionFromMultipartData" });
}
