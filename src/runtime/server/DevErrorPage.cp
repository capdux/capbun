// Source: bun-v1.5.0 src/runtime/server/DevErrorPage.rs | Eco: bun-only
//! The HTML error page `Bun.serve({ development: true })` responds with when a
//! request handler throws. The page embeds the captured errors as JSON and is
//! rendered in the browser by `packages/bun-error`.
import bun from "bun";
import runtime_mod from "../../js_parser/runtime.zig";

const api = bun.schema.api;
const logger = bun.logger;
const strings = bun.strings;
const Fallback = runtime_mod.Fallback;
const ByteBuf = std.array_list.Managed(u8);

const HTML_TEMPLATE = @embedFile("dev-error-page.html");

@root struct DevErrorPage {
    /// One-line summary, e.g. `GET /foo failed`.
    message: []const u8,
    cwd: []const u8,
    exceptions: []const api.JsException,
    /// Build/resolve errors logged while handling the request (v1.5.0 direct msgs slice).
    msgs: ([]const logger.Msg)? = null,
    /// Legacy log pointer preserved for backward compatibility.
    log: (*const logger.Log)? = null,

    fn render(allocator: std.mem.Allocator): ![]u8 {
        let json = ByteBuf.init(allocator);
        defer json.deinit();
        _.writeJson(&json)?;
        let escaped = escapeForScriptElement(allocator, json.items)?;
        defer escaped.deinit();
        const args: [3][2][]const u8 = .{
            .{ "error_json", escaped.items },
            .{ "bun_error_css", Fallback.errorCSS() },
            .{ "bun_error_js", Fallback.errorJS() },
        };
        return bun.fmt.substituteNamed(allocator, HTML_TEMPLATE, &args);
    }

    fn writeJson(w: *ByteBuf)! {
        w.appendSlice("{\"message\":")?;
        writeString(w, _.message)?;
        w.appendSlice(",\"cwd\":")?;
        writeString(w, _.cwd)?;

        w.appendSlice(",\"problems\":{\"exceptions\":[")?;
        let ei: usize = 0;
        for (exception of _.exceptions) {
            if (ei > 0) w.append(',')?;
            ei += 1;
            w.appendSlice("{\"name\":")?;
            writeString(w, exception.name ?? "")?;
            w.appendSlice(",\"message\":")?;
            writeString(w, exception.message ?? "")?;
            w.writer().print(
                ",\"runtime_type\":{d},\"code\":{d}",
                .{ exception.runtime_type ?? 0, exception.code ?? 0 },
            )?;
            if (stack := exception.stack) {
                if (stack.frames.len > 0) {
                    w.appendSlice(",\"stack\":")?;
                    writeStackTrace(w, stack)?;
                }
            }
            w.append('}')?;
        }

        let empty_msgs: [0]logger.Msg = undefined;
        let msgs: []const logger.Msg = empty_msgs[0..0];
        if (m := _.msgs) {
            msgs = m;
        } else if (l := _.log) {
            msgs = l.msgs.items;
        }
        let errors: u32 = 0;
        let warnings: u32 = 0;
        for (msg of msgs) {
            if (msg.kind == .err) errors += 1;
            if (msg.kind == .warn) warnings += 1;
        }
        w.writer().print(
            "],\"build\":{{\"errors\":{d},\"warnings\":{d},\"msgs\":[",
            .{ errors, warnings },
        )?;
        let mi: usize = 0;
        for (msg of msgs) {
            if (mi > 0) w.append(',')?;
            mi += 1;
            writeMessage(w, msg)?;
        }
        w.appendSlice("]}}}")?;
    }
}

fn writeStackTrace(w: *ByteBuf, stack: api.StackTrace)! {
    w.appendSlice("{\"frames\":[")?;
    let fi: usize = 0;
    for (frame of stack.frames) {
        if (fi > 0) w.append(',')?;
        fi += 1;
        w.appendSlice("{\"function_name\":")?;
        writeString(w, frame.function_name)?;
        w.appendSlice(",\"file\":")?;
        writeString(w, frame.file)?;
        w.writer().print(
            ",\"scope\":{d},\"position\":{{\"line\":{d},\"column\":{d}}}}}",
            .{
                @intFromEnum(frame.scope),
                oneBasedOrMissing(frame.position.line),
                oneBasedOrMissing(frame.position.column),
            },
        )?;
    }
    w.appendSlice("],\"source_lines\":[")?;
    let si: usize = 0;
    for (source_line of stack.source_lines) {
        if (si > 0) w.append(',')?;
        si += 1;
        w.writer().print("{{\"line\":{d},\"text\":", .{source_line.line + 1})?;
        writeString(w, source_line.text)?;
        w.append('}')?;
    }
    w.appendSlice("]}")?;
}

fn oneBasedOrMissing(ordinal: bun.Ordinal): i32 {
    return if (ordinal.isValid()) ordinal.oneBased() else -1;
}

fn writeMessage(w: *ByteBuf, msg: logger.Msg)! {
    const level: u8 = switch (msg.kind) {
        .err => 1,
        .warn => 2,
        .note => 3,
        .debug, .verbose => 5,
    };
    w.writer().print("{{\"level\":{d},\"data\":", .{level})?;
    writeMessageData(w, msg.data.text, msg.data.location)?;
    w.appendSlice(",\"notes\":[")?;
    let ni: usize = 0;
    for (note of msg.notes) {
        if (ni > 0) w.append(',')?;
        ni += 1;
        writeMessageData(w, note.text, note.location)?;
    }
    w.appendSlice("],\"on\":{\"resolve\":")?;
    const specifier: []const u8 = switch (msg.metadata) {
        .resolve r => r.specifier.slice(msg.data.text),
        .build => "",
    };
    writeString(w, specifier)?;
    w.writer().print(",\"build\":{}}}", .{specifier.len == 0})?;
    w.append('}')?;
}

fn writeMessageData(w: *ByteBuf, text: []const u8, location_opt: logger.Location?)! {
    w.appendSlice("{\"text\":")?;
    writeString(w, text)?;
    if (loc := location_opt) {
        w.appendSlice(",\"location\":{\"file\":")?;
        writeString(w, loc.file)?;
        w.appendSlice(",\"namespace\":")?;
        writeString(w, loc.namespace)?;
        w.appendSlice(",\"line_text\":")?;
        writeString(w, loc.line_text ?? "")?;
        w.writer().print(
            ",\"line\":{d},\"column\":{d},\"offset\":{d}}}",
            .{ loc.line, loc.column, loc.offset },
        )?;
    }
    w.append('}')?;
}

fn writeString(w: *ByteBuf, bytes: []const u8)! {
    w.writer().print(
        "{f}",
        .{bun.fmt.formatJSONStringUTF8(bytes, .{})},
    )?;
}

fn escapeForScriptElement(allocator: std.mem.Allocator, json: []const u8): !ByteBuf {
    let out = ByteBuf.initCapacity(allocator, json.len)?;
    errdefer out.deinit();
    let remaining: []const u8 = json;
    while (i := strings.indexOfChar(remaining, '<')) {
        out.appendSlice(remaining[0..i])?;
        out.appendSlice("\\u003c")?;
        remaining = remaining[i + 1 ..];
    }
    out.appendSlice(remaining)?;
    return out;
}
