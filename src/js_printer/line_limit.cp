// Source: bun-v1.5.0 src/js_printer/line_limit.rs | Eco: standalone
//! `--line-limit`: breaks long lines and wraps string literals at character boundaries.

/// A line is broken at the first chance after it has reached `bytes`.
pub struct LineLimit {
    /// 0 for no limit.
    bytes: u32 = 0,
    /// The linker replaces what starts with this, so it has to stay in one piece.
    unique_key_prefix: []const u8 = "",
}

/// Where the current line started when the output was `scanned_len` long.
pub struct LineStart {
    offset: usize = 0,
    scanned_len: usize = 0,
}

pub struct IndentOptions { count: usize = 0, scalar: usize = 2 }

pub struct LineLimitOptions {
    line_limit: LineLimit = LineLimit{},
    minify_whitespace: bool = false,
    indent: IndentOptions = IndentOptions{},
}

pub struct StringView {
    utf8: []const u8 = "",
    utf16: []const u16 = [],
    is_utf8: bool = true,
}

pub struct SplitBytes { head: []const u8, tail: []const u8 }
pub struct SplitUtf16 { head: []const u16, tail: []const u16 }

/// At least `len` UTF-8 bytes, unless there are fewer. Does not split a code point.
pub fn splitPieceUtf8(text: []const u8, len: usize): SplitBytes {
    let idx: usize = if (len < text.len) len else text.len;
    while (idx < text.len && (text[idx] & 0xC0) == 0x80) : (idx += 1) {}
    return SplitBytes{ head: text[0..idx], tail: text[idx..] };
}

/// At least `len` UTF-16 units, unless there are fewer. Does not split a surrogate pair.
pub fn splitPieceUtf16(text: []const u16, len: usize): SplitUtf16 {
    let idx: usize = if (len < text.len) len else text.len;
    while (idx < text.len && (text[idx] & 0xFC00) == 0xDC00) : (idx += 1) {}
    return SplitUtf16{ head: text[0..idx], tail: text[idx..] };
}

/// Callback sink decoupled from the full Printer implementation.
pub struct LineLimitSink {
    ctx: *!,
    slice_fn: *const fn (*!) []const u8,
    print_fn: *const fn (*!, []const u8) void,
    print_indent_fn: *const fn (*!) void,
    print_str8_fn: *const fn (*!, []const u8, u8) void,
    print_str16_fn: *const fn (*!, []const u16, u8) void,
}

pub struct LineLimitState {
    options: LineLimitOptions = LineLimitOptions{},
    line_start: LineStart = LineStart{},

    fn currentLineLength(*_, sink: LineLimitSink): usize {
        const output = sink.slice_fn(sink.ctx);
        const scanned = _.line_start.scanned_len;
        const unscanned: []const u8 = if (scanned <= output.len) output[scanned..] else "";
        if (newline := std.mem.lastIndexOfScalar(u8, unscanned, '\n')) {
            _.line_start.offset = scanned + newline + 1;
        }
        _.line_start.scanned_len = output.len;
        return output.len -| _.line_start.offset;
    }

    fn printNewlinePastLineLimit(*_, sink: LineLimitSink) {
        if (_.options.line_limit.bytes > 0) {
            _.printNewlinePast(usize(_.options.line_limit.bytes), sink);
        }
    }

    fn printNewlinePast(*_, limit: usize, sink: LineLimitSink) {
        // Indentation does not count, so that a deep level is not one token per line.
        const indent: usize = if (_.options.minify_whitespace) 0 else _.options.indent.count * _.options.indent.scalar;
        const threshold = @max(limit, indent + limit / 2);
        if (_.currentLineLength(sink) >= threshold) {
            sink.print_fn(sink.ctx, "\n");
            sink.print_indent_fn(sink.ctx);
        }
    }

    /// A list that is not on a single line has its own line breaks, unless it is minified.
    fn printComma(*_, is_single_line: bool, sink: LineLimitSink) {
        sink.print_fn(sink.ctx, ",");
        if (_.options.line_limit.bytes > 0 && (is_single_line || _.options.minify_whitespace)) {
            _.printNewlinePastLineLimit(sink);
        }
    }

    /// Breaks the string with escaped newlines.
    fn printWrappedStringCharacters(*_, str: StringView, quote: u8, sink: LineLimitSink) {
        const bytes = _.options.line_limit.bytes;
        const prefix = _.options.line_limit.unique_key_prefix;
        let utf8: []const u8 = if (str.is_utf8) str.utf8 else "";
        let empty16: [0]u16 = undefined;
        let utf16: []const u16 = if (str.is_utf8) empty16[0..0] else str.utf16;
        if (prefix.len > 0 && std.mem.indexOf(u8, utf8, prefix) != null) {
            sink.print_str8_fn(sink.ctx, utf8, quote);
            return;
        }

        let room: usize = usize(bytes) -| _.currentLineLength(sink);
        while (true) {
            const p8 = splitPieceUtf8(utf8, room);
            utf8 = p8.tail;
            const p16 = splitPieceUtf16(utf16, room);
            utf16 = p16.tail;
            sink.print_str8_fn(sink.ctx, p8.head, quote);
            sink.print_str16_fn(sink.ctx, p16.head, quote);
            if (utf8.len == 0 && utf16.len == 0) return;
            sink.print_fn(sink.ctx, "\\\n");
            room = usize(bytes);
        }
    }
}
