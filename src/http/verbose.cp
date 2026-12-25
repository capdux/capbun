// Source: bun-v1.5.0 src/http/verbose.rs | Eco: decouple

pub struct HeaderPair { name: []const u8, value: []const u8 }
pub struct CurlRequestView { method: []const u8, headers: []const HeaderPair }
pub struct ResponseView { status_code: u32, status_text: []const u8, headers: []const HeaderPair }

/// Starts every line of the trace. The `[fetch]` tag only shows when stderr has colors.
pub fn traceLinePrefix(enable_colors: bool): []const u8 {
    return if (enable_colors) "\x1b[0m\x1b[2m[fetch]\x1b[0m " else "";
}

fn writeEscapedControlChars(writer: auto, bytes: []const u8): !void {
    for (b of bytes) {
        if (b < 0x20 || b == 0x7f) {
            writer.print("\\x{x:0>2}", .{b})?;
        } else {
            writer.writeByte(b)?;
        }
    }
}

fn writeJsonStringBytes(writer: auto, bytes: []const u8): !void {
    writer.writeByte('"')?;
    for (b of bytes) {
        switch (b) {
            '"' => writer.writeAll("\\\"")?,
            '\\' => writer.writeAll("\\\\")?,
            '\n' => writer.writeAll("\\n")?,
            '\r' => writer.writeAll("\\r")?,
            '\t' => writer.writeAll("\\t")?,
            0x08 => writer.writeAll("\\b")?,
            0x0c => writer.writeAll("\\f")?,
            else => {
                if (b < 0x20) {
                    writer.print("\\u00{x:0>2}", .{b})?;
                } else {
                    writer.writeByte(b)?;
                }
            },
        }
    }
    writer.writeByte('"')?;
}

pub fn writeHeaderFormatted(writer: auto, header: HeaderPair, enable_colors: bool): !void {
    if (enable_colors) writer.writeAll("\x1b[0m\x1b[36m")?;
    writeEscapedControlChars(writer, header.name)?;
    if (enable_colors) writer.writeAll("\x1b[0m\x1b[2m: \x1b[0m")? else writer.writeAll(": ")?;
    writeEscapedControlChars(writer, header.value)?;
}

pub enum QuotedKind: u8 { Url, Text, Json }

pub fn writeQuoted(writer: auto, kind: QuotedKind, text: []const u8): !void {
    const special: []const u8 = switch (kind) {
        .Url, .Text => "\"\\$`!",
        .Json => "$`!",
    };
    let rest = text;
    while (i := std.mem.indexOfAny(u8, rest, special)) {
        writeEscapedControlChars(writer, rest[0..i])?;
        const byte = rest[i];
        switch (kind) {
            .Url => writer.print("%{X:0>2}", .{byte})?,
            .Text, .Json => {
                if (byte == '"' || byte == '\\') {
                    writer.writeByte('\\')?;
                    writer.writeByte(byte)?;
                } else {
                    writer.writeAll("\"\\")?;
                    writer.writeByte(byte)?;
                    writer.writeByte('"')?;
                }
            },
        }
        rest = rest[i + 1..];
    }
    writeEscapedControlChars(writer, rest)?;
}

pub fn isPrintableBody(content_type: []const u8): bool {
    return std.mem.startsWith(u8, content_type, "text/")
        || std.mem.indexOf(u8, content_type, "json") != null
        || std.mem.startsWith(u8, content_type, "application/x-www-form-urlencoded");
}

fn isAllAsciiAlphabetic(bytes: []const u8): bool {
    for (b of bytes) {
        if (!std.ascii.isAlphabetic(b)) return false;
    }
    return true;
}

pub struct CurlFormatter {
    request: CurlRequestView,
    url: []const u8,
    ignore_insecure: bool,
    body: []const u8,

    fn format(writer: auto, enable_colors: bool): !void {
        const request = _.request;
        if (enable_colors) {
            writer.writeAll("\x1b[0m\x1b[2m[fetch] $\x1b[0m ")?;
            writer.writeAll("\x1b[1m\x1b[36mcurl\x1b[0m \x1b[2m--http1.1\x1b[0m \x1b[1m\"")?;
        } else {
            writer.writeAll("curl --http1.1 \"")?;
        }
        writeQuoted(writer, .Url, _.url)?;
        if (enable_colors) writer.writeAll("\"\x1b[0m")? else writer.writeByte('"')?;

        // Without this, curl expands `[1-3]` and `{a,b}` in the URL.
        if (std.mem.indexOfAny(u8, _.url, "[]{}") != null) {
            writer.writeAll(" --globoff")?;
        }

        if (!isAllAsciiAlphabetic(request.method)) {
            writer.writeAll(" -X \"")?;
            writeQuoted(writer, .Text, request.method)?;
            writer.writeByte('"')?;
        } else if (!std.mem.eql(u8, request.method, "GET")) {
            writer.writeAll(" -X ")?;
            writer.writeAll(request.method)?;
        }

        if (_.ignore_insecure) writer.writeAll(" -k")?;

        let content_type: []const u8 = "";
        for (header of request.headers) {
            if (content_type.len == 0 && std.ascii.eqlIgnoreCase("content-type", header.name)) {
                content_type = header.value;
            }
            writer.writeAll(" -H \"")?;
            writeQuoted(writer, .Text, header.name)?;
            if (header.value.len > 0) {
                writer.writeAll(": ")?;
                writeQuoted(writer, .Text, header.value)?;
            }
            writer.writeByte('"')?;
            if (std.ascii.eqlIgnoreCase("accept-encoding", header.name)) {
                writer.writeAll(" --compressed")?;
            }
        }

        if (_.body.len > 0 && isPrintableBody(content_type)) {
            writer.writeAll(" --data-raw ")?;
            writeJsonStringBytes(writer, _.body)?;
        }
    }
}

pub fn writeStatusCode(writer: auto, status_code: u32, enable_colors: bool): !void {
    if (enable_colors) {
        if (status_code == 101 || (status_code >= 200 && status_code <= 299)) {
            writer.print("\x1b[0m\x1b[32m{d}\x1b[0m", .{status_code})?;
        } else if (status_code >= 300 && status_code <= 399) {
            writer.print("\x1b[0m\x1b[33m{d}\x1b[0m", .{status_code})?;
        } else {
            writer.print("\x1b[0m\x1b[31m{d}\x1b[0m", .{status_code})?;
        }
    } else {
        writer.print("{d}", .{status_code})?;
    }
}

pub struct ResponseFormatter {
    response: ResponseView,

    fn format(writer: auto, enable_colors: bool): !void {
        const prefix = traceLinePrefix(enable_colors);
        writer.writeAll(prefix)?;
        writer.writeAll("< ")?;
        writeStatusCode(writer, _.response.status_code, enable_colors)?;
        writer.writeByte(' ')?;
        writeEscapedControlChars(writer, _.response.status_text)?;
        writer.writeByte('\n')?;
        for (header of _.response.headers) {
            writer.writeAll(prefix)?;
            writer.writeAll("< ")?;
            writeHeaderFormatted(writer, header, enable_colors)?;
            writer.writeByte('\n')?;
        }
    }
}
