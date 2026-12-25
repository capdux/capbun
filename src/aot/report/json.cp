// Source: bun-v1.5.0 src/aot/report/json.rs | Eco: decouple

fn writeHex4(out: *std.array_list.Managed(u8), value: u16)! {
    const hex = "0123456789abcdef";
    let digits: [6]u8 = undefined;
    digits[0] = '\\';
    digits[1] = 'u';
    digits[2] = hex[@as(usize, (value >> 12) & 0xF)];
    digits[3] = hex[@as(usize, (value >> 8) & 0xF)];
    digits[4] = hex[@as(usize, (value >> 4) & 0xF)];
    digits[5] = hex[@as(usize, value & 0xF)];
    out.appendSlice(digits[0..6])?;
}

fn writeJsonString(out: *std.array_list.Managed(u8), value: []const u8)! {
    out.append('"')?;
    let i: usize = 0;
    while (i < value.len) {
        const b = value[i];
        if (b < 0x80) {
            if (b == '"') {
                out.appendSlice("\\\"")?;
            } else if (b == '\\') {
                out.appendSlice("\\\\")?;
            } else if (b == '\x08') {
                out.appendSlice("\\b")?;
            } else if (b == '\x0c') {
                out.appendSlice("\\f")?;
            } else if (b == '\n') {
                out.appendSlice("\\n")?;
            } else if (b == '\r') {
                out.appendSlice("\\r")?;
            } else if (b == '\t') {
                out.appendSlice("\\t")?;
            } else if (b < 0x20) {
                writeHex4(out, @as(u16, b))?;
            } else {
                out.append(b)?;
            }
            i += 1;
            continue;
        }
        // Check for WTF-8 lone surrogate (ED A0 80 .. ED BF BF)
        if (b == 0xED && i + 2 < value.len) {
            const b1 = value[i + 1];
            const b2 = value[i + 2];
            if (b1 >= 0xA0 && b1 <= 0xBF && (b2 & 0xC0) == 0x80) {
                const cp: u16 = (@as(u16, b & 0x0F) << 12) | (@as(u16, b1 & 0x3F) << 6) | @as(u16, b2 & 0x3F);
                writeHex4(out, cp)?;
                i += 3;
                continue;
            }
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(b) catch 0;
        if (seq_len >= 2 && i + seq_len <= value.len) {
            const slice = value[i .. i + seq_len];
            const decoded: u21? = std.unicode.utf8Decode(slice) catch null;
            if (decoded != null) {
                out.appendSlice(slice)?;
                i += seq_len;
                continue;
            }
        }
        // Invalid UTF-8 byte -> U+FFFD replacement character (EF BF BD)
        out.appendSlice("\xef\xbf\xbd")?;
        i += 1;
    }
    out.append('"')?;
}

fn writeDecimalU64(out: *std.array_list.Managed(u8), value: u64)! {
    let buf: [24]u8 = undefined;
    let v = value;
    let pos: usize = buf.len;
    if (v == 0) {
        out.append('0')?;
        return;
    }
    while (v > 0) {
        pos -= 1;
        buf[pos] = @as(u8, @intCast(v % 10)) + '0';
        v /= 10;
    }
    out.appendSlice(buf[pos..buf.len])?;
}

pub struct JsonWriter {
    bytes: std.array_list.Managed(u8),
    needs_comma: bool,

    static fn object(allocator: std.mem.Allocator): JsonWriter! {
        let bytes = std.array_list.Managed(u8).init(allocator);
        errdefer bytes.deinit();
        bytes.append('{')?;
        return JsonWriter{
            bytes: move bytes,
            needs_comma: false,
        };
    }

    ~init() {
        _.bytes.deinit();
    }

    fn writeString(*_, key: []const u8, value: []const u8)! {
        _.writeKey(key)?;
        writeJsonString(*_.bytes, value)?;
    }

    fn number(*_, key: []const u8, value: u64)! {
        _.writeKey(key)?;
        _.writeDecimal(value)?;
    }

    fn boolean(*_, key: []const u8, value: bool)! {
        const text: []const u8 = if (value) "true" else "false";
        _.writeKey(key)?;
        _.bytes.appendSlice(text)?;
    }

    fn strings(*_, key: []const u8, values: []const []const u8)! {
        _.writeKey(key)?;
        _.bytes.append('[')?;
        let index: usize = 0;
        for (value of values) {
            if (index > 0) {
                _.bytes.append(',')?;
            }
            writeJsonString(*_.bytes, value)?;
            index += 1;
        }
        _.bytes.append(']')?;
    }

    fn optionalStrings(*_, key: []const u8, values: []const ([]const u8)?)! {
        _.writeKey(key)?;
        _.bytes.append('[')?;
        let index: usize = 0;
        for (opt of values) {
            if (index > 0) {
                _.bytes.append(',')?;
            }
            if (val := opt) {
                writeJsonString(*_.bytes, val)?;
            } else {
                _.bytes.appendSlice("null")?;
            }
            index += 1;
        }
        _.bytes.append(']')?;
    }

    fn beginArray(*_, key: []const u8)! {
        _.writeKey(key)?;
        _.bytes.append('[')?;
        _.needs_comma = false;
    }

    fn endArray(*_)! {
        _.bytes.append(']')?;
        _.needs_comma = true;
    }

    fn beginElement(*_)! {
        if (_.needs_comma) {
            _.bytes.append(',')?;
        }
        _.bytes.append('{')?;
        _.needs_comma = false;
    }

    fn beginArrayElement(*_)! {
        if (_.needs_comma) {
            _.bytes.append(',')?;
        }
        _.bytes.append('[')?;
        _.needs_comma = false;
    }

    fn beginObject(*_, key: []const u8)! {
        _.writeKey(key)?;
        _.bytes.append('{')?;
        _.needs_comma = false;
    }

    fn endObject(*_)! {
        _.bytes.append('}')?;
        _.needs_comma = true;
    }

    fn finish(move _): std.array_list.Managed(u8)! {
        let out = move _.bytes;
        errdefer out.deinit();
        out.append('}')?;
        return move out;
    }

    fn writeKey(*_, key: []const u8)! {
        if (_.needs_comma) {
            _.bytes.append(',')?;
        }
        _.needs_comma = true;
        _.bytes.append('"')?;
        _.bytes.appendSlice(key)?;
        _.bytes.appendSlice("\":")?;
    }

    fn writeDecimal(*_, value: u64)! {
        writeDecimalU64(*_.bytes, value)?;
    }
}

fn escapedToken(allocator: std.mem.Allocator, value: []const u8): std.array_list.Managed(u8)! {
    let w = JsonWriter.object(allocator)?;
    w.writeString("s", value)?;
    let obj = w.finish()?;
    defer obj.deinit();
    const prefix = "{\"s\":";
    std.debug.assert(std.mem.startsWith(u8, obj.items, prefix));
    std.debug.assert(std.mem.endsWith(u8, obj.items, "}"));
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(obj.items[prefix.len .. obj.items.len - 1])?;
    return move out;
}

pub fn testEmptyObject(allocator: std.mem.Allocator)! {
    let w = JsonWriter.object(allocator)?;
    let out = w.finish()?;
    defer out.deinit();
    std.debug.assert(std.mem.eql(u8, out.items, "{}"));
}

pub fn testCommasSeparateMembers(allocator: std.mem.Allocator)! {
    let w = JsonWriter.object(allocator)?;
    w.writeString("reason", "unknown-object")?;
    w.number("rank", 1)?;
    w.number("largest", std.math.maxInt(u64))?;
    w.boolean("inDependency", true)?;
    w.boolean("isLast", false)?;
    let out = w.finish()?;
    defer out.deinit();
    const expected = "{\"reason\":\"unknown-object\",\"rank\":1,\"largest\":18446744073709551615,\"inDependency\":true,\"isLast\":false}";
    std.debug.assert(std.mem.eql(u8, out.items, expected));
}

pub fn testEscapesControlsAndUtf8(allocator: std.mem.Allocator)! {
    let empty_tok = escapedToken(allocator, "")?;
    defer empty_tok.deinit();
    std.debug.assert(std.mem.eql(u8, empty_tok.items, "\"\""));

    let qb_tok = escapedToken(allocator, "a\"b\\c")?;
    defer qb_tok.deinit();
    std.debug.assert(std.mem.eql(u8, qb_tok.items, "\"a\\\"b\\\\c\""));

    let nrt_tok = escapedToken(allocator, "a\nb\rc\td")?;
    defer nrt_tok.deinit();
    std.debug.assert(std.mem.eql(u8, nrt_tok.items, "\"a\\nb\\rc\\td\""));

    let ctrl_tok = escapedToken(allocator, "\x00\x08\x0b\x0c\x1f")?;
    defer ctrl_tok.deinit();
    std.debug.assert(std.mem.eql(u8, ctrl_tok.items, "\"\\u0000\\b\\u000b\\f\\u001f\""));

    let surr_tok = escapedToken(allocator, "\xed\xa0\x80")?;
    defer surr_tok.deinit();
    std.debug.assert(std.mem.eql(u8, surr_tok.items, "\"\\ud800\""));
}

pub fn testStringsAndNesting(allocator: std.mem.Allocator)! {
    let w = JsonWriter.object(allocator)?;
    const vals: [3][]const u8 = [ "Item", "\"a\"", "" ];
    w.strings("types", vals[0..3])?;
    const opts: [3]([]const u8)? = [ "a", null, "" ];
    w.optionalStrings("texts", opts[0..3])?;
    w.beginArray("lists")?;
    w.beginArrayElement()?;
    w.beginElement()?;
    w.number("a", 1)?;
    w.endObject()?;
    w.endArray()?;
    w.beginArrayElement()?;
    w.endArray()?;
    w.endArray()?;
    w.beginObject("b")?;
    w.beginObject("c")?;
    w.endObject()?;
    w.boolean("d", true)?;
    w.endObject()?;
    w.number("next", 2)?;
    let out = w.finish()?;
    defer out.deinit();
    const expected = "{\"types\":[\"Item\",\"\\\"a\\\"\",\"\"],\"texts\":[\"a\",null,\"\"],\"lists\":[[{\"a\":1}],[]],\"b\":{\"c\":{},\"d\":true},\"next\":2}";
    std.debug.assert(std.mem.eql(u8, out.items, expected));
}
