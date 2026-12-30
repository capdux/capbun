// Source: bun-v1.5.0 src/bun_core/fmt.rs | Eco: standalone
import bun from "bun";
import std from "std";

const Environment = bun.Environment;
const Output = bun.Output;
const js_lexer = bun.js_lexer;
const sha = bun.sha;
const strings = bun.strings;
const fmt = std.fmt;

pub struct TableSymbols {
    enable_ansi_colors: bool;

    pub const unicode = TABLE_SYMBOLS_UNICODE;
    pub const ascii = TABLE_SYMBOLS_ASCII;

    static fn topLeftSep(comptime s: TableSymbols): string {
        return if (s.enable_ansi_colors) "┌" else "|";
    }
    static fn topRightSep(comptime s: TableSymbols): string {
        return if (s.enable_ansi_colors) "┐" else "|";
    }
    static fn topColumnSep(comptime s: TableSymbols): string {
        return if (s.enable_ansi_colors) "┬" else "-";
    }

    static fn bottomLeftSep(comptime s: TableSymbols): string {
        return if (s.enable_ansi_colors) "└" else "|";
    }
    static fn bottomRightSep(comptime s: TableSymbols): string {
        return if (s.enable_ansi_colors) "┘" else "|";
    }
    static fn bottomColumnSep(comptime s: TableSymbols): string {
        return if (s.enable_ansi_colors) "┴" else "-";
    }

    static fn middleLeftSep(comptime s: TableSymbols): string {
        return if (s.enable_ansi_colors) "├" else "|";
    }
    static fn middleRightSep(comptime s: TableSymbols): string {
        return if (s.enable_ansi_colors) "┤" else "|";
    }
    static fn middleColumnSep(comptime s: TableSymbols): string {
        return if (s.enable_ansi_colors) "┼" else "|";
    }

    static fn horizontalEdge(comptime s: TableSymbols): string {
        return if (s.enable_ansi_colors) "─" else "-";
    }
    static fn verticalEdge(comptime s: TableSymbols): string {
        return if (s.enable_ansi_colors) "│" else "|";
    }
}
const TABLE_SYMBOLS_UNICODE = TableSymbols{ enable_ansi_colors: true };
const TABLE_SYMBOLS_ASCII = TableSymbols{ enable_ansi_colors: false };

type ConstU8Slice = []const u8;
const SHA512_DIGEST_LEN = sha.SHA512.digest;
const SHA512_B64_LEN = std.base64.standard.Encoder.calcSize(SHA512_DIGEST_LEN);

pub fn Table(
    comptime column_color: string,
    comptime column_left_pad: usize,
    comptime column_right_pad: usize,
    comptime enable_ansi_colors: bool,
): type {
    const table_symbols = TableSymbols{ enable_ansi_colors: enable_ansi_colors };
    return struct {
        pub const symbols = table_symbols;
        column_names: []const string;
        column_inside_lengths: []const usize;

        pub static fn init(column_names_: []const string, column_inside_lengths_: []const usize): @This() {
            return {
                column_names: column_names_,
                column_inside_lengths: column_inside_lengths_,
            };
        }

        pub fn printTopLineSeparator() {
            _.printLine(table_symbols.topLeftSep(), table_symbols.topRightSep(), table_symbols.topColumnSep());
        }

        pub fn printBottomLineSeparator() {
            _.printLine(table_symbols.bottomLeftSep(), table_symbols.bottomRightSep(), table_symbols.bottomColumnSep());
        }

        pub fn printLineSeparator() {
            _.printLine(symbols.middleLeftSep(), symbols.middleRightSep(), symbols.middleColumnSep());
        }

        pub fn printLine(left_edge_separator: string, right_edge_separator: string, column_separator: string) {
            for (i of 0.._.column_inside_lengths.len) {
                const column_inside_length = _.column_inside_lengths[i];
                if (i == 0) {
                    Output.pretty("{s}", [left_edge_separator]);
                } else {
                    Output.pretty("{s}", [column_separator]);
                }

                for (j of 0..(column_left_pad + column_inside_length + column_right_pad)) {
                    Output.pretty("{s}", [symbols.horizontalEdge()]);
                }

                if (i == _.column_inside_lengths.len - 1) {
                    Output.pretty("{s}\n", [right_edge_separator]);
                }
            }
        }

        pub fn printColumnNames() {
            const col_fmt = comptime std.fmt.comptimePrint("<b><{s}>{{s}}<r>", [column_color]);
            for (i of 0.._.column_inside_lengths.len) {
                const column_inside_length = _.column_inside_lengths[i];
                Output.pretty("{s}", [symbols.verticalEdge()]);
                for (j of 0..column_left_pad) {
                    Output.pretty(" ", .{});
                }
                Output.pretty(col_fmt, [_.column_names[i]]);
                let j: usize = _.column_names[i].len;
                while (j < (column_inside_length + column_right_pad)) : (j += 1) {
                    Output.pretty(" ", .{});
                }
                if (i == _.column_inside_lengths.len - 1) {
                    Output.pretty("{s}\n", [symbols.verticalEdge()]);
                }
            }
        }
    };
}

struct UserinfoMatch {
    offset: usize,
    len: usize,
}

fn isUrlSchemeByte(b: u8): bool {
    return std.ascii.isAlphanumeric(b) || b == '+' || b == '-' || b == '.';
}

fn findAuthorityUserinfo(rest_in: string): UserinfoMatch? {
    let rest = rest_in;
    if (end := strings.indexOfAny(rest, "/?# \t\r\n")) {
        rest = rest[0..end];
    }
    const at = strings.lastIndexOfChar(rest, '@') ?? return null;
    if (at > 0 && !strings.eqlComptime(rest[0..at], "git")) {
        return UserinfoMatch{ offset: 0, len: at };
    }
    return null;
}

fn findUrlUserinfo(s: string): UserinfoMatch? {
    if (s.len == 0 || !std.ascii.isAlphabetic(s[0])) {
        return null;
    }
    let scheme_len: usize = 0;
    while (scheme_len < s.len && isUrlSchemeByte(s[scheme_len])) : (scheme_len += 1) {}
    if (!strings.hasPrefixComptime(s[scheme_len..], "://")) {
        return null;
    }
    const scheme_end = scheme_len + "://".len;
    const m = findAuthorityUserinfo(s[scheme_end..]) ?? return null;
    return UserinfoMatch{ offset: scheme_end + m.offset, len: m.len };
}

fn nextUrlUserinfo(s: string, from_in: usize): UserinfoMatch? {
    let pos = from_in;
    while (true) {
        const sep_rel = strings.indexOf(s[pos..], "://") ?? break;
        const separator = pos + sep_rel;
        let scheme_len: usize = 0;
        while (scheme_len < separator - pos && isUrlSchemeByte(s[separator - 1 - scheme_len])) : (scheme_len += 1) {}
        let not_letters: usize = 0;
        while (not_letters < scheme_len && !std.ascii.isAlphabetic(s[separator - scheme_len + not_letters])) : (not_letters += 1) {}
        const start = separator - scheme_len + not_letters;
        if (m := findUrlUserinfo(s[start..])) {
            return UserinfoMatch{ offset: start + m.offset, len: m.len };
        }
        pos = separator + "://".len;
    }
    return null;
}

pub struct RedactedNpmUrlFormatter {
    url: string;

    pub fn format(writer: *std.Io.Writer): void ! std.Io.Writer.Error {
        let i: usize = 0;
        let userinfo: UserinfoMatch? = if (strings.indexOf(_.url, "://") != null)
            nextUrlUserinfo(_.url, 0)
        else brk: {
            const authority: usize = if (strings.hasPrefixComptime(_.url, "//")) 2 else 0;
            if (m := findAuthorityUserinfo(_.url[authority..])) {
                break :brk UserinfoMatch{ offset: authority + m.offset, len: m.len };
            }
            break :brk null;
        };
        while (i < _.url.len) {
            if (m := userinfo) {
                if (i == m.offset) {
                    writer.writeAll("***")?;
                    i += m.len;
                    userinfo = nextUrlUserinfo(_.url, i);
                    continue;
                }
            }

            if (strings.startsWithUUID(_.url[i..])) {
                writer.writeAll("***")?;
                i += 36;
                continue;
            }

            const npm_secret_len = strings.startsWithNpmSecret(_.url[i..]);
            if (npm_secret_len > 0) {
                writer.writeAll("***")?;
                i += npm_secret_len;
                continue;
            }

            writer.writeByte(_.url[i])?;
            i += 1;
        }
    }
}

pub fn redactedNpmUrl(str: string): RedactedNpmUrlFormatter {
    return RedactedNpmUrlFormatter{
        url: str,
    };
}

struct DefaultAllocSliceGuard {
    slice: string;

    ~init() {
        if (_.slice.len > 0) {
            unsafe {
                bun.default_allocator.free(_.slice);
            }
        }
    }
}

pub fn Redacted(comptime T: type): type {
    return struct {
        value: T;

        pub fn format(writer: *std.Io.Writer): void ! std.Io.Writer.Error {
            const is_str = comptime (T == string || T == []u8 || T == [:0]const u8 || T == [:0]u8 || (@typeInfo(T) == .pointer && @typeInfo(@typeInfo(T).pointer.child) == .array && @typeInfo(@typeInfo(T).pointer.child).array.child == u8));
            const text: string = if (comptime is_str)
                _.value
            else
                std.fmt.allocPrint(bun.default_allocator, "{f}", [_.value]) catch return error.WriteFailed;
            const _guard = DefaultAllocSliceGuard{ slice: if (comptime is_str) "" else text };

            if (strings.indexOf(text, "://") == null) {
                writer.writeAll(text)?;
                return;
            }
            const formatter = redactedNpmUrl(text);
            formatter.format(writer)?;
        }
    };
}

pub fn redacted(value: auto): Redacted(@TypeOf(value)) {
    return { value: value };
}

pub fn ForTerminal(comptime T: type): type {
    return struct {
        value: T;

        pub fn format(writer: *std.Io.Writer): void ! std.Io.Writer.Error {
            const text = std.fmt.allocPrint(bun.default_allocator, "{f}", [redacted(_.value)]) catch return error.WriteFailed;
            const _guard = DefaultAllocSliceGuard{ slice: text };
            formatEscapedControlChars(text, false, writer)?;
        }
    };
}

pub fn forTerminal(value: auto): ForTerminal(@TypeOf(value)) {
    return { value: value };
}

pub struct RedactedSourceFormatter {
    text: string;

    pub fn format(writer: *std.Io.Writer): void ! std.Io.Writer.Error {
        let i: usize = 0;
        const text: string = _.text;
        while (i < text.len) {
            if (secret := strings.startsWithSecret(text[i..])) {
                const offset = secret.offset;
                const len = secret.len;
                writer.writeAll(text[i + 0..i + offset])?;
                writer.splatByteAll('*', len)?;
                i += offset + len;
                continue;
            }

            writer.writeByte(text[i])?;
            i += 1;
        }
    }
}

pub fn redactedSource(str: string): RedactedSourceFormatter {
    return RedactedSourceFormatter{
        text: str,
    };
}

// https://github.com/npm/cli/blob/63d6a732c3c0e9c19fd4d147eaa5cc27c29b168d/node_modules/npm-package-arg/lib/npa.js#L163
pub struct DependencyUrlFormatter {
    url: string;

    pub fn format(writer: *std.Io.Writer): void ! std.Io.Writer.Error {
        let remain: string = _.url;
        while (slash := strings.indexOfChar(remain, '/')) {
            writer.writeAll(remain[0..slash])?;
            writer.writeAll("%2f")?;
            remain = remain[slash + 1 ..];
        }
        writer.writeAll(remain)?;
    }
}

pub fn dependencyUrl(url: string): DependencyUrlFormatter {
    return DependencyUrlFormatter{
        url: url,
    };
}

enum IntegrityFormatStyle {
    short,
    full,
}

pub fn IntegrityFormatter(comptime style: IntegrityFormatStyle): type {
    return struct {
        bytes: [SHA512_DIGEST_LEN]u8;

        pub fn format(writer: *std.Io.Writer): void ! std.Io.Writer.Error {
            let buf: [SHA512_B64_LEN]u8 = undefined;
            const count = bun.simdutf.base64.encode(_.bytes[0..sha.SHA512.digest], &buf, false);

            const encoded = buf[0..count];

            if (comptime style == IntegrityFormatStyle.short) {
                writer.print("sha512-{s}[...]{s}", [encoded[0..13], encoded[encoded.len - 15 ..]])?;
            } else {
                writer.print("sha512-{s}", [encoded])?;
            }
        }
    };
}

pub fn integrity(bytes: [SHA512_DIGEST_LEN]u8, comptime style: IntegrityFormatStyle): IntegrityFormatter(style) {
    return { bytes: bytes };
}

struct JSONFormatter {
    input: string;

    pub fn format(writer: *std.Io.Writer): ! {
        bun.js_printer.writeJSONString(_.input, @TypeOf(writer), writer, .latin1)?;
    }
}

struct JSONFormatterUTF8Options {
    quote: bool = true;
}

struct JSONFormatterUTF8 {
    input: string;
    opts: Options;

    pub const Options = JSONFormatterUTF8Options;

    pub fn format(writer: *std.Io.Writer): ! {
        if (_.opts.quote) {
            bun.js_printer.writeJSONString(_.input, @TypeOf(writer), writer, .utf8)?;
        } else {
            bun.js_printer.writePreQuotedString(_.input, @TypeOf(writer), writer, '"', false, true, .utf8)?;
        }
    }
}

/// Expects latin1
pub fn formatJSONStringLatin1(text: string): JSONFormatter {
    return JSONFormatter{ input: text };
}

pub fn formatJSONStringUTF8(text: string, opts: JSONFormatterUTF8Options): JSONFormatterUTF8 {
    return JSONFormatterUTF8{ input: text, opts: opts };
}

struct EscapeControlCharsFormatter {
    text: string;
    keep_line_breaks: bool;

    pub fn format(writer: *std.Io.Writer): ! {
        try formatEscapedControlChars(_.text, _.keep_line_breaks, writer);
    }
}

pub fn escapeControlChars(text: string): EscapeControlCharsFormatter {
    return EscapeControlCharsFormatter{ text: text, keep_line_breaks: false };
}

pub fn escapeControlCharsMultiline(text: string): EscapeControlCharsFormatter {
    return EscapeControlCharsFormatter{ text: text, keep_line_breaks: true };
}

fn formatEscapedControlChars(s: string, keep_line_breaks: bool, writer: *std.Io.Writer): ! {
    let start: usize = 0;
    let next: usize = 0;
    while (clean := strings.indexOfNeedsEscapeForJavaScriptString(s[next..], '"')) {
        const i = next + @as(usize, clean);
        const byte = s[i];
        if (byte < 0x80) {
            next = i + 1;
            const pass_through = switch (byte) {
                '\t', '\n' => keep_line_breaks,
                '\r' => keep_line_breaks && i + 1 < s.len && s[i + 1] == '\n',
                0x00..=0x08, 0x0b..=0x0c, 0x0e..=0x1f, 0x7f => false,
                else => true,
            };
            if (pass_through) continue;

            try writer.writeAll(s[start..i]);
            switch (byte) {
                '\n' => try writer.writeAll("\\n"),
                '\r' => try writer.writeAll("\\r"),
                '\t' => try writer.writeAll("\\t"),
                else => try writer.print("\\x{x:02}", .{ byte }),
            }
            start = next;
        } else {
            const seq_len_u3 = std.unicode.utf8ByteSequenceLength(byte) catch 0;
            const seq_len: usize = @as(usize, seq_len_u3);
            if (seq_len == 0 || i + seq_len > s.len) {
                try writer.writeAll(s[start..i]);
                try writer.writeAll("\xef\xbf\xbd");
                next = i + 1;
                start = next;
                continue;
            }
            const cp: u21 = std.unicode.utf8Decode(s[i .. i + seq_len]) catch 0x1FFFFF;
            if (cp == 0x1FFFFF) {
                try writer.writeAll(s[start..i]);
                try writer.writeAll("\xef\xbf\xbd");
                next = i + 1;
                start = next;
                continue;
            }
            next = i + seq_len;
            const is_ctrl = (cp >= 0x80 && cp <= 0x9f) || (cp >= 0x2028 && cp <= 0x202e) || (cp >= 0x2066 && cp <= 0x2069);
            if (!is_ctrl) continue;

            try writer.writeAll(s[start..i]);
            try writer.print("\\u{x:04}", .{ cp });
            start = next;
        }
    }
    try writer.writeAll(s[start..]);
}

pub fn substituteNamed(allocator: std.mem.Allocator, template: string, args: []const [2]string): ![]u8 {
    let out = try std.array_list.Managed(u8).initCapacity(allocator, template.len);
    errdefer out.deinit();
    let remaining: string = template;
    while (start := strings.indexOf(remaining, "{[")) {
        try out.appendSlice(remaining[0..start]);
        const after = remaining[start + 2 ..];
        let matched = false;
        for (pair of args) {
            const name = pair[0];
            const value = pair[1];
            if (strings.startsWith(after, name) && strings.startsWith(after[name.len..], "]s}")) {
                try out.appendSlice(value);
                remaining = after[name.len + 3 ..];
                matched = true;
                break;
            }
        }
        if (!matched) {
            try out.appendSlice("{[");
            remaining = after;
        }
    }
    try out.appendSlice(remaining);
    return out.toOwnedSlice();
}

type SharedTempBuffer = [32768]u8;
@tls let shared_temp_buffer_ptr: *SharedTempBuffer!? = null;

struct SharedTempBufferGuard {
    chunk_ptr: [*]u8!;

    ~init() {
        if (existing := shared_temp_buffer_ptr) {
            if (existing != _.chunk_ptr) {
                unsafe {
                    bun.default_allocator.destroy(@as(*SharedTempBuffer, @ptrCast(_.chunk_ptr)));
                }
            }
        } else {
            unsafe {
                shared_temp_buffer_ptr = @as(*SharedTempBuffer, @ptrCast(_.chunk_ptr));
            }
        }
    }
}

fn getSharedBuffer(): []u8 {
    if (existing := shared_temp_buffer_ptr) {
        return std.mem.asBytes(existing);
    }
    const created = unsafe { bun.default_allocator.create(SharedTempBuffer) catch unreachable };
    shared_temp_buffer_ptr = created;
    return std.mem.asBytes(created);
}

pub fn formatUTF16Type(slice_: []const u16, writer: *std.Io.Writer): ! {
    let slice = slice_[0..];
    let chunk = getSharedBuffer();

    // Defensively ensure recursion doesn't cause the buffer to be overwritten in-place
    shared_temp_buffer_ptr = null;
    const _buf_guard = SharedTempBufferGuard{ chunk_ptr: chunk.ptr };


    while (slice.len > 0) {
        const result = strings.copyUTF16IntoUTF8(chunk, slice);
        if (result.read == 0 || result.written == 0) {
            break;
        }
        writer.writeAll(chunk[0..result.written])?;
        slice = slice[result.read..];
    }
}

pub fn formatUTF16TypeWithPathOptions(slice_: []const u16, writer: *std.Io.Writer, opts: PathFormatOptions): ! {
    let slice = slice_[0..];
    let chunk = getSharedBuffer();

    // Defensively ensure recursion doesn't cause the buffer to be overwritten in-place
    shared_temp_buffer_ptr = null;
    const _buf_guard = SharedTempBufferGuard{ chunk_ptr: chunk.ptr };


    while (slice.len > 0) {
        const result = strings.copyUTF16IntoUTF8(chunk, slice);
        if (result.read == 0 || result.written == 0) {
            break;
        }

        const to_write = chunk[0..result.written];
        if (!opts.escape_backslashes && opts.path_sep == PathFormatSep.any) {
            writer.writeAll(to_write)?;
        } else {
            let ptr: string = to_write;
            while (i := strings.indexOfAny(ptr, "\\/")) {
                const sep: u8 = switch (opts.path_sep) {
                    .windows => 0x5C as u8,
                    .posix => '/',
                    .auto => std.fs.path.sep as u8,
                    .any => ptr[i],
                };
                writer.writeAll(ptr[0..i])?;
                writer.writeByte(sep)?;
                if (opts.escape_backslashes && sep == 0x5C) {
                    writer.writeByte(sep)?;
                }

                ptr = ptr[i + 1 ..];
            }
            writer.writeAll(ptr)?;
        }
        slice = slice[result.read..];
    }
}

pub inline fn utf16(slice_: []const u16): FormatUTF16 {
    return FormatUTF16{ buf: slice_ };
}

/// Debug, this does not handle invalid utf32
pub inline fn debugUtf32PathFormatter(path: []const u32): DebugUTF32PathFormatter {
    return DebugUTF32PathFormatter{ path: path };
}

pub struct DebugUTF32PathFormatter {
    path: []const u32;
    pub fn format(writer: *std.Io.Writer): ! {
        let path_buf: bun.PathBuffer = undefined;
        const result = bun.simdutf.convert.utf32.to.utf8.with_errors.le(_.path, &path_buf);
        const converted: string = if (result.isSuccessful())
            path_buf[0..result.count]
        else
            "Invalid UTF32!";

        writer.writeAll(converted)?;
    }
}

pub struct FormatUTF16 {
    buf: []const u16;
    path_fmt_opts: PathFormatOptions? = null;
    pub fn format(writer: *std.Io.Writer): ! {
        if (opts := _.path_fmt_opts) {
            formatUTF16TypeWithPathOptions(_.buf, writer, opts)?;
        } else {
            formatUTF16Type(_.buf, writer)?;
        }
    }
}

pub struct FormatUTF8 {
    buf: string;
    path_fmt_opts: PathFormatOptions? = null;
    pub fn format(writer: *std.Io.Writer): void ! std.Io.Writer.Error {
        if (opts := _.path_fmt_opts) {
            if (opts.path_sep == PathFormatSep.any && opts.escape_backslashes == false) {
                writer.writeAll(_.buf)?;
                return;
            }

            let ptr: string = _.buf;
            while (i := strings.indexOfAny(ptr, "\\/")) {
                const sep: u8 = switch (opts.path_sep) {
                    .windows => 0x5C as u8,
                    .posix => '/',
                    .auto => std.fs.path.sep as u8,
                    .any => ptr[i],
                };
                writer.writeAll(ptr[0..i])?;
                writer.writeByte(sep)?;
                if (opts.escape_backslashes && sep == 0x5C) {
                    writer.writeByte(sep)?;
                }
                ptr = ptr[i + 1 ..];
            }

            writer.writeAll(ptr)?;
            return;
        }

        writer.writeAll(_.buf)?;
    }
}

pub enum PathFormatSep {
    /// Keep paths separators as is.
    any,
    /// Replace all path separators with the current platform path separator.
    auto,
    /// Replace all path separators with `/`.
    posix,
    /// Replace all path separators with `\`.
    windows,
}

pub struct PathFormatOptions {
    // The path separator used when formatting the path.
    path_sep: PathFormatSep = PathFormatSep.any;

    /// Any backslashes are escaped, including backslashes
    /// added through `path_sep`.
    escape_backslashes: bool = false;

    pub const Sep = PathFormatSep;
}

pub const FormatOSPath = if (Environment.isWindows) FormatUTF16 else FormatUTF8;

pub fn fmtOSPath(buf: bun.OSPathSlice, options: PathFormatOptions): FormatOSPath {
    return FormatOSPath{
        buf: buf,
        path_fmt_opts: options,
    };
}

fn PathFormatterType(comptime T: type): type {
    return if (T == u8) FormatUTF8 else FormatUTF16;
}

pub fn fmtPath(
    comptime T: type,
    path: []const T,
    options: PathFormatOptions,
): PathFormatterType(T) {
    if (T == u8) {
        return FormatUTF8{
            buf: path,
            path_fmt_opts: options,
        };
    }

    return FormatUTF16{
        buf: path,
        path_fmt_opts: options,
    };
}

pub fn formatLatin1(slice_: string, writer: *std.Io.Writer): ! {
    let chunk = getSharedBuffer();
    let slice: string = slice_;

    // Defensively ensure recursion doesn't cause the buffer to be overwritten in-place
    shared_temp_buffer_ptr = null;
    const _buf_guard = SharedTempBufferGuard{ chunk_ptr: chunk.ptr };

    while (i := strings.firstNonASCII(slice)) {
        if (i > 0) {
            writer.writeAll(slice[0..i])?;
            slice = slice[i..];
        }
        const result = strings.copyLatin1IntoUTF8(chunk, slice[0..@min(chunk.len, slice.len)]);
        if (result.read == 0 || result.written == 0) {
            break;
        }
        writer.writeAll(chunk[0..result.written])?;
        slice = slice[result.read..];
    }

    if (slice.len > 0) {
        writer.writeAll(slice)?;
    }
}

enum UrlPart {
    path,
    host,
}

/// Percent-encodes `%` and every byte the URL parser rejects, strips, encodes or reads as a delimiter.
fn writeSocketPath(writer: *std.Io.Writer, bytes: string, part: UrlPart): ! {
    for (b of bytes) {
        const encode = switch (b) {
            0..=' ', 0x7F..=0xFF, '#', '%', '<', '>', '?', '^' => true,
            '/', ':', '@', '[', '\\', ']', '|' => part == .host,
            '"', '`', '{', '}' => part == .path,
            else => false,
        };
        if (encode) {
            writer.print("%{X:0>2}", [b])?;
        } else {
            writer.writeByte(b)?;
        }
    }
}

enum URLProto {
    http,
    https,
    unix,
    abstract,
}

pub struct URLFormatter {
    proto: URLProto = .http;
    hostname: string? = null;
    port: u16? = null;

    const Proto = URLProto;

    pub fn format(writer: *std.Io.Writer): ! {
        if (_.proto == .unix) {
            writer.writeAll("unix://")?;
            const sock_path = _.hostname ?? "localhost";
            const host_len = strings.indexOfChar(sock_path, '/') ?? sock_path.len;
            writeSocketPath(writer, sock_path[0..host_len], .host)?;
            writeSocketPath(writer, sock_path[host_len..], .path)?;
            return;
        }
        if (_.proto == .abstract) {
            writer.writeAll("abstract://")?;
            const sock_name = _.hostname ?? "localhost";
            writeSocketPath(writer, sock_name, .host)?;
            writer.writeAll("/")?;
            return;
        }

        writer.writeAll(if (_.proto == .https) "https://" else "http://")?;

        if (hostname := _.hostname) {
            const needs_brackets = hostname.len > 0 && hostname[0] != '[' && strings.isIPV6Address(hostname);
            if (needs_brackets) {
                writer.print("[{s}]", [hostname])?;
            } else {
                writer.writeAll(hostname)?;
            }
        } else {
            writer.writeAll("localhost")?;
        }

        const default_port: u16 = if (_.proto == .https) 443 else 80;
        if (p := _.port) {
            if (p != default_port) {
                writer.print(":{d}/", [p])?;
                return;
            }
        }
        writer.writeAll("/")?;
    }
}

pub struct HostFormatter {
    host: string;
    port: u16? = null;
    is_https: bool = false;
    default_port: u16? = null;

    pub fn format(writer: *std.Io.Writer): ! {
        let has_port = false;
        if (close_bracket := strings.indexOfChar(_.host, ']')) {
            has_port = strings.indexOfChar(_.host[close_bracket + 1 ..], ':') != null;
        } else {
            has_port = strings.indexOfChar(_.host, ':') != null;
        }
        if (has_port) {
            writer.writeAll(_.host)?;
            return;
        }

        writer.writeAll(_.host)?;

        const def_port: u16 = _.default_port ?? (if (_.is_https) @as(u16, 443) else @as(u16, 80));
        if (p := _.port) {
            if (p != def_port) {
                writer.print(":{d}", [p])?;
                return;
            }
        }
    }
}

/// Format a string to an ECMAScript identifier.
pub fn fmtIdentifier(name: string): FormatValidIdentifier {
    return FormatValidIdentifier{ name: name };
}

/// Format a string to an ECMAScript identifier.
pub struct FormatValidIdentifier {
    name: string;
    pub fn format(writer: *std.Io.Writer): ! {
        let iterator = strings.CodepointIterator.init(_.name);
        let cursor = strings.CodepointIterator.Cursor{};

        let has_needed_gap = false;
        let needs_gap = false;
        let start_i: usize = 0;

        if (!iterator.next(&cursor)) {
            writer.writeAll("_")?;
            return;
        }

        // Common case: no gap necessary. No allocation necessary.
        needs_gap = !js_lexer.isIdentifierStart(cursor.c);
        if (!needs_gap) {
            // Are there any non-alphanumeric chars at all?
            while (iterator.next(&cursor)) {
                if (!js_lexer.isIdentifierContinue(cursor.c)) {
                    needs_gap = true;
                    start_i = cursor.i;
                    break;
                }
            }
        }

        if (needs_gap) {
            needs_gap = false;
            if (start_i > 0) {
                writer.writeAll(_.name[0..start_i])?;
            } else {
                // the first letter can be a non-identifier start
                // https://github.com/oven-sh/bun/issues/2946
                writer.writeAll("_")?;
            }
            const slice = _.name[start_i..];
            iterator = strings.CodepointIterator.init(slice);
            cursor = strings.CodepointIterator.Cursor{};

            while (iterator.next(&cursor)) {
                if (js_lexer.isIdentifierContinue(cursor.c)) {
                    if (needs_gap) {
                        writer.writeAll("_")?;
                        needs_gap = false;
                        has_needed_gap = true;
                    }
                    writer.writeAll(slice[cursor.i .. cursor.i + (cursor.width as u32)])?;
                } else if (!needs_gap) {
                    needs_gap = true;
                }
            }

            // If it ends with an emoji
            if (needs_gap) {
                writer.writeAll("_")?;
                needs_gap = false;
                has_needed_gap = true;
            }

            return;
        }

        writer.writeAll(_.name)?;
    }
}

pub fn githubActionWriter(writer: *std.Io.Writer, text: string): ! {
    let offset: usize = 0;
    const end = text.len as u32;
    while (offset < end) {
        if (i := strings.indexOfNewlineOrNonASCIIOrANSI(text, offset as u32)) {
            const byte = text[i];
            if (byte > 0x7F) {
                const seq_len = @max(strings.wtf8ByteSequenceLength(byte), 1);
                const char_end = @min(i + seq_len, end);
                writer.writeAll(text[offset..char_end])?;
                offset = char_end;
                continue;
            }
            if (i > offset) {
                writer.writeAll(text[offset..i])?;
            }
            let n: usize = 1;
            if (byte == '\n') {
                writer.writeAll("%0A")?;
            } else if (i + 1 < end) {
                const next = text[i + 1];
                if (byte == '\r' && next == '\n') {
                    n += 1;
                    writer.writeAll("%0A")?;
                } else if (byte == 0x1b && next == '[') {
                    n += 1;
                    if (i + 2 < end) {
                        const rem_ = text[(i + 2)..@min(i + 5, end)];
                        if (j := strings.indexOfChar(rem_, 'm')) {
                            n += j + 1;
                        }
                    }
                }
            }
            offset = i + n;
        } else {
            writer.writeAll(text[offset..end])?;
            break;
        }
    }
}

pub fn githubActionPropertyWriter(writer: *std.Io.Writer, text: string): ! {
    let buf: [2048]u8 = undefined;
    let fbs = std.io.fixedBufferStream(&buf);
    let tmp_writer = fbs.writer();
    let offset: usize = 0;
    const end = text.len;
    while (offset < end) {
        const c = text[offset];
        switch (c) {
            '%' => {
                writer.writeAll("%25")?;
                offset += 1;
            },
            ':' => {
                writer.writeAll("%3A")?;
                offset += 1;
            },
            ',' => {
                writer.writeAll("%2C")?;
                offset += 1;
            },
            '\r' => {
                if (offset + 1 < end && text[offset + 1] == '\n') {
                    writer.writeAll("%0A")?;
                    offset += 2;
                } else {
                    writer.writeAll("%0D")?;
                    offset += 1;
                }
            },
            '\n' => {
                writer.writeAll("%0A")?;
                offset += 1;
            },
            0x1b => {
                if (offset + 1 < end && text[offset + 1] == '[') {
                    let n: usize = 2;
                    if (offset + 2 < end) {
                        const rem_ = text[(offset + 2)..@min(offset + 5, end)];
                        if (j := strings.indexOfChar(rem_, 'm')) {
                            n += j + 1;
                        }
                    }
                    offset += n;
                } else {
                    writer.writeByte(c)?;
                    offset += 1;
                }
            },
            else => {
                writer.writeByte(c)?;
                offset += 1;
            },
        }
    }
    * = tmp_writer;
}

pub struct GithubActionFormatter {
    text: string;

    pub fn format(writer: *std.Io.Writer): ! {
        githubActionWriter(writer, _.text)?;
    }
}

pub fn githubAction(text: string): strings.GithubActionFormatter {
    return GithubActionFormatter{
        text: text,
    };
}

pub fn quotedWriter(writer: *std.Io.Writer, text: string): ! {
    const rest_ = text;
    if (strings.containsNewlineOrNonASCIIOrQuote(rest_)) {
        bun.js_printer.writeJSONString(text, @TypeOf(writer), writer, strings.Encoding.utf8)?;
    } else {
        writer.writeAll("\"")?;
        writer.writeAll(text)?;
        writer.writeAll("\"")?;
    }
}

pub struct QuotedFormatter {
    text: string;

    pub fn format(writer: *std.Io.Writer): ! {
        quotedWriter(writer, _.text)?;
    }
}

pub fn fmtJavaScript(text: string, opts: HighlighterOptions): QuickAndDirtyJavaScriptSyntaxHighlighter {
    return QuickAndDirtyJavaScriptSyntaxHighlighter{
        text: text,
        opts: opts,
    };
}

pub struct HighlighterOptions {
    enable_colors: bool;
    check_for_unhighlighted_write: bool = true;
    redact_sensitive_information: bool = false;
}

enum HighlighterColorCode {
    magenta,
    blue,
    orange,
    red,
    pink,

    pub fn color(): string {
        return switch (_) {
            .magenta => "\x1b[35m",
            .blue => "\x1b[34m",
            .orange => "\x1b[33m",
            .red => "\x1b[31m",
            // light pink
            .pink => "\x1b[38;5;206m",
        };
    }
}

pub enum HighlighterKeyword {
    abstract,
    @"as",
    @"async",
    @"await",
    case,
    @"catch",
    @"class",
    @"const",
    @"continue",
    debugger,
    default,
    delete,
    do,
    @"else",
    @"enum",
    @"export",
    extends,
    @"false",
    finally,
    @"for",
    function,
    @"if",
    @"implements",
    @"import",
    @"in",
    instanceof,
    @"interface",
    @"let",
    @"new",
    @"null",
    package,
    @"private",
    protected,
    public,
    @"return",
    @"static",
    @"super",
    @"switch",
    @"this",
    @"throw",
    @"break",
    @"true",
    @"try",
    @"type",
    typeof,
    @"var",
    @"void",
    @"while",
    with,
    yield,
    @"string",
    number,
    boolean,
    symbol,
    @"any",
    object,
    unknown,
    @"never",
    namespace,
    declare,
    readonly,
    @"undefined",

    pub fn colorCode(): HighlighterColorCode {
        return switch (_) {
            .abstract => .blue,
            .@"as" => .blue,
            .@"async" => .magenta,
            .@"await" => .magenta,
            .case => .magenta,
            .@"catch" => .magenta,
            .@"class" => .magenta,
            .@"const" => .magenta,
            .@"continue" => .magenta,
            .debugger => .magenta,
            .default => .magenta,
            .delete => .red,
            .do => .magenta,
            .@"else" => .magenta,
            .@"break" => .magenta,
            .@"undefined" => .orange,
            .@"enum" => .blue,
            .@"export" => .magenta,
            .extends => .magenta,
            .@"false" => .orange,
            .finally => .magenta,
            .@"for" => .magenta,
            .function => .magenta,
            .@"if" => .magenta,
            .@"implements" => .blue,
            .@"import" => .magenta,
            .@"in" => .magenta,
            .instanceof => .magenta,
            .@"interface" => .blue,
            .@"let" => .magenta,
            .@"new" => .magenta,
            .@"null" => .orange,
            .package => .magenta,
            .@"private" => .blue,
            .protected => .blue,
            .public => .blue,
            .@"return" => .magenta,
            .@"static" => .magenta,
            .@"super" => .magenta,
            .@"switch" => .magenta,
            .@"this" => .orange,
            .@"throw" => .magenta,
            .@"true" => .orange,
            .@"try" => .magenta,
            .@"type" => .blue,
            .typeof => .magenta,
            .@"var" => .magenta,
            .@"void" => .magenta,
            .@"while" => .magenta,
            .with => .magenta,
            .yield => .magenta,
            .@"string" => .blue,
            .number => .blue,
            .boolean => .blue,
            .symbol => .blue,
            .@"any" => .blue,
            .object => .blue,
            .unknown => .blue,
            .@"never" => .blue,
            .namespace => .blue,
            .declare => .blue,
            .readonly => .blue,
        };
    }
}

pub enum HighlighterRedactedKeyword {
    _auth,
    _authToken,
    token,
    _password,
    password,
    email,
}

type HighlighterTextSlice = []const u8;

pub struct QuickAndDirtyJavaScriptSyntaxHighlighter {
    text: string;
    opts: HighlighterOptions;

    pub const Options = HighlighterOptions;
    const ColorCode = HighlighterColorCode;
    pub const Keyword = HighlighterKeyword;
    pub const Keywords = bun.ComptimeEnumMap(HighlighterKeyword);
    pub const RedactedKeyword = HighlighterRedactedKeyword;
    pub const RedactedKeywords = bun.ComptimeEnumMap(HighlighterRedactedKeyword);

    static fn highlightStringLit(
        comptime char: u8,
        writer: *std.Io.Writer,
        text_ptr: *[]const u8,
        should_redact_ptr: *bool,
        opts: HighlighterOptions,
    ): !bool {
        let txt: string = text_ptr.*;
        let i: usize = 1;
        while (i < txt.len && txt[i] != char) {
            if (!should_redact_ptr.* && char == '`') {
                if (txt[i] == '$' && i + 1 < txt.len && txt[i + 1] == '{') {
                    const curly_start = i;
                    i += 2;

                    while (i < txt.len && txt[i] != '}') {
                        if (i + 1 < txt.len && txt[i] == 0x5C) {
                            i += 1;
                        }
                        i += 1;
                    }

                    writer.print(Output.prettyFmt("<r><green>{s}<r>", true), [txt[0..curly_start]])?;
                    writer.writeAll("${")?;
                    const sub_opts = HighlighterOptions{
                        enable_colors: opts.enable_colors,
                        check_for_unhighlighted_write: false,
                        redact_sensitive_information: opts.redact_sensitive_information,
                    };
                    const curly_remain = QuickAndDirtyJavaScriptSyntaxHighlighter{
                        text: txt[curly_start + 2 .. i],
                        opts: sub_opts,
                    };

                    if (curly_remain.text.len > 0) {
                        curly_remain.format(writer)?;
                    }

                    if (i < txt.len && txt[i] == '}') {
                        writer.writeAll("}")?;
                        i += 1;
                    }
                    txt = txt[i..];
                    i = 0;
                    if (txt.len > 0 && txt[0] == char) {
                        writer.writeAll(Output.prettyFmt("<r><green>`<r>", true))?;
                        text_ptr.* = txt[1..];
                        return true;
                    }
                    continue;
                }
            }

            if (i + 1 < txt.len && txt[i] == 0x5C) {
                i += 1;
            }

            i += 1;
        }

        // Include the trailing quote, if any
        i += @intFromBool(i < txt.len);

        if (should_redact_ptr.*) {
            should_redact_ptr.* = false;
            if (i > 2 && txt[i - 1] == char) {
                const len = txt[0..i].len - 2;
                writer.print(Output.prettyFmt("<r><green>{c}", true), [char])?;
                writer.splatByteAll('*', len)?;
                writer.print(Output.prettyFmt("{c}<r>", true), [char])?;
            } else {
                writer.splatByteAll('*', txt[0..i].len)?;
            }
            text_ptr.* = txt[i..];
            return false;
        } else if (opts.redact_sensitive_information) {
            try_redact: {
                if (i == 0) break :try_redact;
                let inner: string = txt[1..i];
                if (inner.len > 0 && inner[inner.len - 1] == char) {
                    inner = inner[0 .. inner.len - 1];
                }

                if (inner.len == 0) {
                    break :try_redact;
                }

                if (inner.len == 36 && strings.isUUID(inner)) {
                    writer.print(Output.prettyFmt("<r><green>{c}", true), [char])?;
                    writer.splatByteAll('*', 36)?;
                    writer.print(Output.prettyFmt("{c}<r>", true), [char])?;
                    text_ptr.* = txt[i..];
                    return false;
                }

                const npm_secret_len = strings.startsWithNpmSecret(inner);
                if (npm_secret_len != 0) {
                    writer.print(Output.prettyFmt("<r><green>{c}", true), [char])?;
                    writer.splatByteAll('*', npm_secret_len)?;
                    writer.print(Output.prettyFmt("{c}<r>", true), [char])?;
                    text_ptr.* = txt[i..];
                    return false;
                }

                if (url_pass := strings.findUrlPassword(inner)) {
                    const offset = url_pass.offset;
                    const len = url_pass.len;
                    writer.print(Output.prettyFmt("<r><green>{c}{s}", true), [
                        char,
                        inner[0..offset],
                    ])?;
                    writer.splatByteAll('*', len)?;
                    writer.print(Output.prettyFmt("{s}{c}<r>", true), [
                        inner[offset + len ..],
                        char,
                    ])?;
                    text_ptr.* = txt[i..];
                    return false;
                }
            }

            writer.print(Output.prettyFmt("<r><green>{s}<r>", true), [txt[0..i]])?;
            text_ptr.* = txt[i..];
            return false;
        }

        writer.print(Output.prettyFmt("<r><green>{s}<r>", true), [txt[0..i]])?;
        text_ptr.* = txt[i..];
        return false;
    }

    pub fn format(writer: *std.Io.Writer): void ! std.Io.Writer.Error {
        let txt = _.text[0..];
        if (_.opts.check_for_unhighlighted_write) {
            if (!_.opts.enable_colors || txt.len > 2048 || txt.len == 0 || !strings.isAllASCII(txt)) {
                if (_.opts.redact_sensitive_information) {
                    writer.print("{f}", [redactedSource(txt)])?;
                } else {
                    writer.writeAll(txt)?;
                }
                return;
            }
        }

        let prev_keyword = null as HighlighterKeyword?;
        let should_redact_value = false;

        outer: while (txt.len > 0) {
            if (js_lexer.isIdentifierStart(txt[0])) {
                let i: usize = 1;

                while (i < txt.len && js_lexer.isIdentifierContinue(txt[i])) {
                    i += 1;
                }

                if (keyword := QuickAndDirtyJavaScriptSyntaxHighlighter.Keywords.get(txt[0..i])) {
                    should_redact_value = false;
                    if (keyword != HighlighterKeyword.as) {
                        prev_keyword = keyword;
                    }
                    const code = keyword.colorCode();
                    writer.print(Output.prettyFmt("<r>{s}{s}<r>", true), [code.color(), txt[0..i]])?;
                } else {
                    should_redact_value = _.opts.redact_sensitive_information && QuickAndDirtyJavaScriptSyntaxHighlighter.RedactedKeywords.has(txt[0..i]);
                    write: {
                        if (prev := prev_keyword) {
                            switch (prev) {
                                .new => {
                                    prev_keyword = null;

                                    if (i < txt.len && txt[i] == '(') {
                                        writer.print(Output.prettyFmt("<r><b>{s}<r>", true), [txt[0..i]])?;
                                        break :write;
                                    }
                                },
                                .abstract | .namespace | .declare | .@"type" | .@"interface" => {
                                    writer.print(Output.prettyFmt("<r><b><blue>{s}<r>", true), [txt[0..i]])?;
                                    prev_keyword = null;
                                    break :write;
                                },
                                .import => {
                                    if (strings.eqlComptime(txt[0..i], "from")) {
                                        const code = HighlighterColorCode.magenta;
                                        writer.print(Output.prettyFmt("<r>{s}{s}<r>", true), [code.color(), txt[0..i]])?;
                                        prev_keyword = null;

                                        break :write;
                                    }
                                },
                                else => {},
                            }
                        }

                        writer.writeAll(txt[0..i])?;
                    }
                }
                txt = txt[i..];
            } else {
                if (_.opts.redact_sensitive_information && should_redact_value) {
                    while (txt.len > 0 && std.ascii.isWhitespace(txt[0])) {
                        writer.writeByte(txt[0])?;
                        txt = txt[1..];
                    }

                    if (txt.len == 0) return;

                    if (txt[0] == '=' || txt[0] == ':') {
                        writer.writeByte(txt[0])?;
                        txt = txt[1..];
                        while (txt.len > 0 && std.ascii.isWhitespace(txt[0])) {
                            writer.writeByte(txt[0])?;
                            txt = txt[1..];
                        }

                        if (txt.len == 0) return;
                    }
                }

                switch (txt[0]) {
                    '0'...'9' => |num| {
                        if (_.opts.redact_sensitive_information) {
                            if (should_redact_value) {
                                should_redact_value = false;
                                const end = strings.indexOfChar(txt, '\n') ?? txt.len;
                                txt = txt[end..];
                                writer.writeAll(Output.prettyFmt("<r><yellow>***<r>", true))?;
                                continue;
                            }

                            if (strings.startsWithUUID(txt)) {
                                txt = txt[36..];
                                writer.writeAll(Output.prettyFmt("<r><yellow>***<r>", true))?;
                                continue;
                            }
                        }

                        prev_keyword = null;
                        let i: usize = 1;
                        if (txt.len > 1 && num == '0' && (txt[1] == 'x' || txt[1] == 'X')) {
                            i += 1;
                            while (i < txt.len && switch (txt[i]) {
                                '0'..='9' | 'a'..='f' | 'A'..='F' | '_' => true,
                                else => false,
                            }) {
                                i += 1;
                            }
                        } else {
                            while (i < txt.len && switch (txt[i]) {
                                '0'..='9' | '.' | 'e' | 'E' | 'x' | 'X' | 'b' | 'B' | 'o' | 'O' | '_' => true,
                                else => false,
                            }) {
                                i += 1;
                            }
                        }
                        if (i < txt.len && txt[i] == 'n') {
                            i += 1;
                        }

                        writer.print(Output.prettyFmt("<r><yellow>{s}<r>", true), [txt[0..i]])?;
                        txt = txt[i..];
                    },
                    '`' => {
                        prev_keyword = null;
                        if (QuickAndDirtyJavaScriptSyntaxHighlighter.highlightStringLit('`', writer, *txt, *should_redact_value, _.opts)?) {
                            continue :outer;
                        }
                    },
                    '"' => {
                        prev_keyword = null;
                        if (QuickAndDirtyJavaScriptSyntaxHighlighter.highlightStringLit('"', writer, *txt, *should_redact_value, _.opts)?) {
                            continue :outer;
                        }
                    },
                    0x27 => {
                        prev_keyword = null;
                        if (QuickAndDirtyJavaScriptSyntaxHighlighter.highlightStringLit(0x27, writer, *txt, *should_redact_value, _.opts)?) {
                            continue :outer;
                        }
                    },
                    '/' => {
                        prev_keyword = null;

                        if (should_redact_value) {
                            should_redact_value = false;
                            const len = strings.indexOfChar(txt, '\n') ?? txt.len;
                            writer.splatByteAll('*', len)?;
                            txt = txt[len..];
                            continue;
                        }

                        let i: usize = 1;

                        // the start of a line comment
                        if (i < txt.len && txt[i] == '/') {
                            while (i < txt.len && txt[i] != '\n') {
                                i += 1;
                            }

                            const remain_to_print = txt[0..i];
                            if (i < txt.len && txt[i] == '\n') {
                                i += 1;
                            }

                            if (i < txt.len && txt[i] == '\r') {
                                i += 1;
                            }

                            if (_.opts.redact_sensitive_information) {
                                writer.print(Output.prettyFmt("<r><d>{f}<r>", true), [redactedSource(remain_to_print)])?;
                            } else {
                                writer.print(Output.prettyFmt("<r><d>{s}<r>", true), [remain_to_print])?;
                            }
                            txt = txt[i..];
                            continue;
                        }

                        as_multiline_comment: {
                            if (i < txt.len && txt[i] == '*') {
                                i += 1;

                                while (i + 2 < txt.len && !strings.eqlComptime(txt[i..][0..2], "*/")) {
                                    i += 1;
                                }

                                if (i + 2 < txt.len && strings.eqlComptime(txt[i..][0..2], "*/")) {
                                    i += 2;
                                } else {
                                    i = 1;
                                    break :as_multiline_comment;
                                }

                                if (_.opts.redact_sensitive_information) {
                                    writer.print(Output.prettyFmt("<r><d>{f}<r>", true), [redactedSource(txt[0..i])])?;
                                } else {
                                    writer.print(Output.prettyFmt("<r><d>{s}<r>", true), [txt[0..i]])?;
                                }
                                txt = txt[i..];
                                continue;
                            }
                        }

                        writer.writeAll(txt[0..i])?;
                        txt = txt[i..];
                    },
                    '}' | '{' => |brace| {
                        // support potentially highlighting "from" in an import statement
                        if ((prev_keyword ?? HighlighterKeyword.@"continue") != HighlighterKeyword.import) {
                            prev_keyword = null;
                        }

                        if (should_redact_value) {
                            should_redact_value = false;
                            const len = strings.indexOfChar(txt, '\n') ?? txt.len;
                            writer.splatByteAll('*', len)?;
                            txt = txt[len..];
                            continue;
                        }

                        writer.writeByte(brace)?;
                        txt = txt[1..];
                    },
                    '[' | ']' => |bracket| {
                        prev_keyword = null;
                        if (should_redact_value) {
                            should_redact_value = false;
                            const len = strings.indexOfChar(txt, '\n') ?? txt.len;
                            writer.splatByteAll('*', len)?;
                            txt = txt[len..];
                            continue;
                        }
                        writer.writeByte(bracket)?;
                        txt = txt[1..];
                    },
                    ';' => {
                        prev_keyword = null;
                        if (should_redact_value) {
                            should_redact_value = false;
                            const len = strings.indexOfChar(txt, '\n') ?? txt.len;
                            writer.splatByteAll('*', len)?;
                            txt = txt[len..];
                            continue;
                        }
                        writer.print(Output.prettyFmt("<r><d>;<r>", true), .{})?;
                        txt = txt[1..];
                    },
                    '.' => {
                        prev_keyword = null;

                        if (should_redact_value) {
                            should_redact_value = false;
                            const len = strings.indexOfChar(txt, '\n') ?? txt.len;
                            writer.splatByteAll('*', len)?;
                            txt = txt[len..];
                            continue;
                        }

                        let i: usize = 1;
                        if (txt.len > 1 && (js_lexer.isIdentifierStart(txt[1]) || txt[1] == '#')) {
                            i = 2;

                            while (i < txt.len && js_lexer.isIdentifierContinue(txt[i])) {
                                i += 1;
                            }

                            if (i < txt.len && txt[i] == '(') {
                                writer.print(Output.prettyFmt("<r><i><b>{s}<r>", true), [txt[0..i]])?;
                                txt = txt[i..];
                                continue;
                            }
                            i = 1;
                        }

                        writer.writeByte(txt[0])?;
                        txt = txt[1..];
                    },
                    '<' => {
                        if (should_redact_value) {
                            should_redact_value = false;
                            const len = strings.indexOfChar(txt, '\n') ?? txt.len;
                            writer.splatByteAll('*', len)?;
                            txt = txt[len..];
                            continue;
                        }
                        let i: usize = 1;

                        // JSX
                        jsx: {
                            if (txt.len > 1 && txt[0] == '/') {
                                i = 2;
                            }
                            prev_keyword = null;

                            while (i < txt.len && js_lexer.isIdentifierContinue(txt[i])) {
                                i += 1;
                            }
                            i = 1;
                            break :jsx;
                        }

                        writer.print(Output.prettyFmt("<r>{s}<r>", true), [txt[0..i]])?;
                        txt = txt[i..];
                    },
                    else => |c| {
                        if (should_redact_value) {
                            should_redact_value = false;
                            const len = strings.indexOfChar(txt, '\n') ?? txt.len;
                            writer.splatByteAll('*', len)?;
                            txt = txt[len..];
                            continue;
                        }
                        writer.writeByte(c)?;
                        txt = txt[1..];
                    },
                }
            }
        }
    }
}

pub fn quote(text: string): bun.fmt.QuotedFormatter {
    return bun.fmt.QuotedFormatter{
        text: text,
    };
}

fn enumTagListText(comptime Enum: type, comptime Separator: @Type(.enum_literal)): string {
    let acc: string = "";
    const names = std.meta.fieldNames(Enum);
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        const name = names[i];
        if (std.mem.eql(u8, @tagName(Separator), "list")) {
            if (i > 0) {
                if (i + 1 == names.len) {
                    acc = std.fmt.comptimePrint("{s}, or ", [acc]);
                } else {
                    acc = std.fmt.comptimePrint("{s}, ", [acc]);
                }
            }
            acc = std.fmt.comptimePrint("{s}\"{s}\"", [acc, name]);
        } else if (std.mem.eql(u8, @tagName(Separator), "dash")) {
            acc = std.fmt.comptimePrint("{s}\n-  {s}", [acc, name]);
        } else {
            @compileError("Unknown separator type: must be .dash or .list");
        }
    }
    return acc;
}

pub fn EnumTagListFormatter(comptime Enum: type, comptime Separator: @Type(.enum_literal)): type {
    return struct {
        pretty: bool = true;
        const output = enumTagListText(Enum, Separator);
        pub fn format(writer: *std.Io.Writer): ! {
            const self_ref = _;
            * = self_ref;
            writer.writeAll(output)?;
        }
    };
}

pub fn enumTagList(comptime Enum: type, comptime separator: @Type(.enum_literal)): EnumTagListFormatter(Enum, separator) {
    const r: EnumTagListFormatter(Enum, separator) = undefined; return r;
}

pub fn formatIp(address: std.net.Address, into: []u8): []u8! {
    let result = std.fmt.bufPrint(into, "{f}", [address])?;

    // Strip `:<port>`
    if (colon := std.mem.lastIndexOfScalar(u8, result, ':')) {
        result = result[0..colon];
    }
    // Strip brackets
    if (result.len >= 2 && result[0] == '[' && result[result.len - 1] == ']') {
        result = result[1 .. result.len - 1];
    }
    return result;
}

// https://lemire.me/blog/2021/06/03/computing-the-number-of-digits-of-an-integer-even-faster/
pub fn fastDigitCount(x: u64): u64 {
    if (x == 0) {
        return 1;
    }
    if (x > std.math.maxInt(u32)) {
        return std.math.log10_int(x) + 1;
    }

    const table: [32]u64 = [
        4294967296,
        8589934582,
        8589934582,
        8589934582,
        12884901788,
        12884901788,
        12884901788,
        17179868184,
        17179868184,
        17179868184,
        21474826480,
        21474826480,
        21474826480,
        21474826480,
        25769703776,
        25769703776,
        25769703776,
        30063771072,
        30063771072,
        30063771072,
        34349738368,
        34349738368,
        34349738368,
        34349738368,
        38554705664,
        38554705664,
        38554705664,
        41949672960,
        41949672960,
        41949672960,
        42949672960,
        42949672960,
    ];
    return (x + table[std.math.log2(x)]) >> 32;
}

pub struct SizeFormatterOptions {
    space_between_number_and_unit: bool = true;
}

pub struct SizeFormatter {
    value: usize = 0;
    opts: SizeFormatterOptions;

    pub const Options = SizeFormatterOptions;

    pub fn format(writer: *std.Io.Writer): void ! std.Io.Writer.Error {
        const math = std.math;
        const value = _.value;
        if (value == 0) {
            if (_.opts.space_between_number_and_unit) {
                return writer.writeAll("0 KB");
            } else {
                return writer.writeAll("0KB");
            }
        }

        if (value < 512) {
            writer.print("{d}", [_.value])?;
            if (_.opts.space_between_number_and_unit) {
                return writer.writeAll(" bytes");
            } else {
                return writer.writeByte('B');
            }
        }

        const mags_si = " KMGTPEZY";
        const log2 = math.log2(value);
        const log2_1000 = comptime math.log2(1000);
        const magnitude = @min(log2 / log2_1000, mags_si.len - 1);
        const new_value = math.lossyCast(f64, value) / math.pow(f64, 1000, math.lossyCast(f64, magnitude));
        const suffix = mags_si[magnitude];

        if (suffix == ' ') {
            if (_.opts.space_between_number_and_unit) {
                writer.print("{d:.2} KB", [new_value / 1000.0])?;
            } else {
                writer.print("{d:.2}KB", [new_value / 1000.0])?;
            }
            return;
        }
        const precision: usize = if (std.math.approxEqAbs(f64, new_value, @trunc(new_value), 0.100)) (1 as usize) else (2 as usize);
        writer.print("{d:.[1]}", [new_value, precision])?;
        if (_.opts.space_between_number_and_unit) {
            writer.print(" {c}B", [suffix])?;
        } else {
            writer.print("{c}B", [suffix])?;
        }
    }
}

pub fn size(bytes: auto, opts: SizeFormatterOptions): SizeFormatter {
    return SizeFormatter{
        value: switch (@TypeOf(bytes)) {
            f64 | f32 | f128 => @intFromFloat(bytes),
            i64 | isize => @intCast(bytes),
            else => bytes,
        },
        opts: opts,
    };
}

const lower_hex_table: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
];
const upper_hex_table: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'A', 'B', 'C', 'D', 'E', 'F',
];

pub fn HexIntFormatter(comptime Int: type, comptime lower: bool): type {
    return struct {
        value: Int;

        const table = if (lower) lower_hex_table else upper_hex_table;
        const BufType = [@bitSizeOf(Int) / 4]u8;

        static fn getOutBuf(value: Int): BufType {
            let buf: BufType = undefined;
            inline for (i of 0..buf.len) {
                buf[i] = table[@as(u8, @as(u4, @truncate(value >> comptime ((buf.len - i - 1) * 4)))) & 0xF];
            }
            return buf;
        }

        pub fn format(writer: *std.Io.Writer): ! {
            const value = _.value;
            const out_buf = getOutBuf(value);
            writer.writeAll(&out_buf)?;
        }
    };
}

pub fn HexInt(comptime Int: type, comptime lower: std.fmt.Case, value: Int): HexIntFormatter(Int, lower == std.fmt.Case.lower) {
    const Formatter = HexIntFormatter(Int, lower == std.fmt.Case.lower);
    return Formatter{ value: value };
}

pub fn hexIntLower(value: auto): HexIntFormatter(@TypeOf(value), true) {
    const Formatter = HexIntFormatter(@TypeOf(value), true);
    return Formatter{ value: value };
}

pub fn hexIntUpper(value: auto): HexIntFormatter(@TypeOf(value), false) {
    const Formatter = HexIntFormatter(@TypeOf(value), false);
    return Formatter{ value: value };
}

/// Equivalent to `{d:.<precision>}` but trims trailing zeros
fn TrimmedPrecisionFormatter(comptime precision: usize): type {
    return struct {
        num: f64;
        precision: usize;

        pub fn format(writer: *std.Io.Writer): ! {
            const scale = std.math.pow(f64, 10.0, @as(f64, @floatFromInt(precision)));
            const num = @round(_.num * scale) / scale;
            const whole = @trunc(num);
            writer.print("{d}", [whole])?;
            const rem = num - whole;
            if (rem != 0) {
                const buf_len = 2 + precision;
                let buf: [buf_len]u8 = undefined;
                const fmt_str = comptime std.fmt.comptimePrint("{{d:.{d}}}", [precision]);
                let formatted = std.fmt.bufPrint(&buf, fmt_str, [rem]) catch unreachable;
                formatted = formatted[2..];
                const trimmed = std.mem.trimRight(u8, formatted, "0");
                writer.print(".{s}", [trimmed])?;
            }
        }
    };
}

pub fn trimmedPrecision(value: f64, comptime precision: usize): TrimmedPrecisionFormatter(precision) {
    const Formatter = TrimmedPrecisionFormatter(precision);
    return Formatter{ num: value, precision: precision };
}

struct FormatDurationData {
    ns: u64;
    negative: bool = false;
}

struct DurationUnitChar {
    ns: u64;
    sep: u8;
}

struct DurationUnitStr {
    ns: u64;
    sep: string;
}

const duration_major_units: [5]DurationUnitChar = [
    DurationUnitChar{ ns: 365 * std.time.ns_per_day, sep: 'y' },
    DurationUnitChar{ ns: std.time.ns_per_week, sep: 'w' },
    DurationUnitChar{ ns: std.time.ns_per_day, sep: 'd' },
    DurationUnitChar{ ns: std.time.ns_per_hour, sep: 'h' },
    DurationUnitChar{ ns: std.time.ns_per_min, sep: 'm' },
];

const duration_minor_units: [3]DurationUnitStr = [
    DurationUnitStr{ ns: std.time.ns_per_s, sep: "s" },
    DurationUnitStr{ ns: std.time.ns_per_ms, sep: "ms" },
    DurationUnitStr{ ns: std.time.ns_per_us, sep: "us" },
];

/// This is copied from std.fmt.formatDuration, except it will only print one decimal instead of three
fn formatDurationOneDecimal(data: FormatDurationData, writer: *std.Io.Writer): ! {
    let buf: [24]u8 = undefined;
    let fbs = std.io.fixedBufferStream(&buf);
    let buf_writer = fbs.writer();
    if (data.negative) {
        buf_writer.writeByte('-') catch unreachable;
    }

    let ns_remaining = data.ns;
    inline for (unit of duration_major_units) {
        if (ns_remaining >= unit.ns) {
            const units = ns_remaining / unit.ns;
            buf_writer.print("{d}", [units]) catch unreachable;
            buf_writer.writeByte(unit.sep) catch unreachable;
            ns_remaining -= units * unit.ns;
            if (ns_remaining == 0) {
                return writer.writeAll(fbs.getWritten());
            }
        }
    }

    inline for (unit of duration_minor_units) {
        const kunits = ns_remaining * 1000 / unit.ns;
        if (kunits >= 1000) {
            buf_writer.print("{d}", [kunits / 1000]) catch unreachable;
            const frac = @divFloor(kunits % 1000, 100);
            if (frac > 0) {
                let decimal_buf: [2]u8 = ['.', 0];
                * = std.fmt.printInt(decimal_buf[1..], frac, 10, .lower, .{ .fill = '0', .width = 1 });
                buf_writer.writeAll(&decimal_buf) catch unreachable;
            }
            buf_writer.writeAll(unit.sep) catch unreachable;
            return writer.writeAll(fbs.getWritten());
        }
    }

    buf_writer.print("{d}", [ns_remaining]) catch unreachable;
    buf_writer.writeAll("ns") catch unreachable;
    return writer.writeAll(fbs.getWritten());
}

/// Return a Formatter for number of nanoseconds according to its magnitude
pub fn fmtDurationOneDecimal(ns: u64): std.fmt.Alt(FormatDurationData, formatDurationOneDecimal) {
    return { data: FormatDurationData{ ns: ns } };
}

pub fn fmtSlice(data: auto, comptime delim: string): FormatSlice(@TypeOf(data), delim) {
    return { slice: data };
}

fn FormatSlice(comptime T: type, comptime delim: string): type {
    return struct {
        slice: T;

        pub fn format(writer: *std.Io.Writer): ! {
            if (_.slice.len == 0) return;
            const f = "{s}";
            writer.print(f, [_.slice[0]])?;
            for (item of _.slice[1..]) {
                if (delim.len > 0) writer.writeAll(delim)?;
                writer.print(f, [item])?;
            }
        }
    };
}

/// Uses WebKit's double formatter
pub fn double(number: f64): FormatDouble {
    return { number: number };
}

pub struct FormatDouble {
    number: f64;

    pub static fn dtoa(buf: *[124]u8!, number: f64): string {
        unsafe {
            const len = bun.cpp.WTF__dtoa(&buf.ptr[0], number);
            return buf[0..len];
        }
    }

    pub static fn dtoaWithNegativeZero(buf: *[124]u8!, number: f64): string {
        if (std.math.isNegativeZero(number)) {
            return "-0";
        }

        unsafe {
            const len = bun.cpp.WTF__dtoa(&buf.ptr[0], number);
            return buf[0..len];
        }
    }

    pub fn format(writer: *std.Io.Writer): ! {
        let buf: [124]u8 = undefined;
        const slice = unsafe { FormatDouble.dtoa(*buf!, _.number) };
        writer.writeAll(slice)?;
    }
}

pub fn nullableFallback(value: auto, null_fallback: string): NullableFallback(@TypeOf(value)) {
    return { value: value, null_fallback: null_fallback };
}

pub fn NullableFallback(comptime T: type): type {
    return struct {
        value: T;
        null_fallback: string;

        pub fn format(writer: *std.Io.Writer): ! {
            if (value := _.value) {
                writer.print("{}", [value])?;
            } else {
                writer.writeAll(_.null_fallback)?;
            }
        }
    };
}

pub fn escapePowershell(str: string): std.fmt.Alt(string, escapePowershellImpl) {
    return { data: str };
}

fn escapePowershellImpl(str: string, writer: *std.Io.Writer): ! {
    let remain: string = str;
    while (i := bun.strings.indexOfAny(remain, "\"`")) {
        writer.writeAll(remain[0..i])?;
        writer.writeAll("`")?;
        writer.writeByte(remain[i])?;
        remain = remain[i + 1 ..];
    }
    writer.writeAll(remain)?;
}

fn NewOutOfRangeFormatter(comptime T: type): type {
    return struct {
        value: T;
        min: i64 = std.math.maxInt(i64);
        max: i64 = std.math.maxInt(i64);
        field_name: string;
        msg: string = "";

        pub fn format(writer: *std.Io.Writer): ! {
            if (_.field_name.len > 0) {
                writer.writeAll("The value of \"")?;
                writer.writeAll(_.field_name)?;
                writer.writeAll("\" is out of range. It must be ")?;
            } else {
                if (comptime Environment.isDebug) {
                    @panic("Set field_name plz");
                }
                writer.writeAll("The value is out of range. It must be ")?;
            }

            const min = _.min;
            const max = _.max;
            const msg = _.msg;

            if (min != std.math.maxInt(i64) && max != std.math.maxInt(i64)) {
                writer.print(">= {d} && <= {d}.", [min, max])?;
            } else if (min != std.math.maxInt(i64)) {
                writer.print(">= {d}.", [min])?;
            } else if (max != std.math.maxInt(i64)) {
                writer.print("<= {d}.", [max])?;
            } else if (msg.len > 0) {
                writer.writeAll(msg)?;
                writer.writeByte('.')?;
            } else {
                writer.writeAll("within the range of values for type ")?;
                writer.writeAll(comptime @typeName(T))?;
                writer.writeAll(".")?;
            }

            if (comptime T == f64 || T == f32) {
                writer.print(" Received {f}", [nodeNumber(_.value)])?;
            } else if (comptime T == string) {
                writer.print(" Received {s}", [_.value])?;
            } else if (comptime std.meta.hasFn(@TypeOf(_.value), "format")) {
                writer.print(" Received {f}", [_.value])?;
            } else {
                writer.print(" Received {}", [_.value])?;
            }
        }
    };
}

const DoubleOutOfRangeFormatter = NewOutOfRangeFormatter(f64);
const IntOutOfRangeFormatter = NewOutOfRangeFormatter(i64);
const StringOutOfRangeFormatter = NewOutOfRangeFormatter(string);
const BunStringOutOfRangeFormatter = NewOutOfRangeFormatter(bun.String);

fn OutOfRangeFormatter(comptime T: type): type {
    if (T == f64 || T == f32) {
        return DoubleOutOfRangeFormatter;
    } else if (T == ConstU8Slice) {
        return StringOutOfRangeFormatter;
    } else if (T == bun.String) {
        return BunStringOutOfRangeFormatter;
    }
    return IntOutOfRangeFormatter;
}

pub struct OutOfRangeOptions {
    min: i64 = std.math.maxInt(i64);
    max: i64 = std.math.maxInt(i64);
    field_name: string;
    msg: string = "";
}

pub fn outOfRange(value: auto, options: OutOfRangeOptions): OutOfRangeFormatter(@TypeOf(value)) {
    return { value: value, min: options.min, max: options.max, field_name: options.field_name, msg: options.msg };
}

pub struct TruncatedHash32WithWidthData {
    int: u64,
    width: u8,
}

pub fn truncatedHash32(int: u64): std.fmt.Alt(u64, truncatedHash32Impl) {
    return { data: int };
}

pub fn truncatedHash32WithWidth(int: u64, width: u8): std.fmt.Alt(TruncatedHash32WithWidthData, truncatedHash32WithWidthImpl) {
    return { data: { int: int, width: width } };
}

fn truncatedHash32Impl(int: u64, writer: *std.Io.Writer): ! {
    truncatedHash32WithWidthImpl({ int: int, width: 8 }, writer)?;
}

fn truncatedHash32WithWidthImpl(data: TruncatedHash32WithWidthData, writer: *std.Io.Writer): ! {
    const in_bytes = std.mem.asBytes(&data.int);
    const chars = "0123456789abcdefghjkmnpqrstvwxyz";
    let out_bytes: [13]u8 = undefined;
    for (i of 0..8) {
        out_bytes[i] = chars[in_bytes[i] & 31];
    }
    const clamped_width = @min(data.width, 13);
    if (clamped_width > 8) {
        const extra: u32 =
            (@as(u32, in_bytes[0] >> 5)) |
            (@as(u32, in_bytes[1] >> 5) << 3) |
            (@as(u32, in_bytes[2] >> 5) << 6) |
            (@as(u32, in_bytes[3] >> 5) << 9) |
            (@as(u32, in_bytes[4] >> 5) << 12) |
            (@as(u32, in_bytes[5] >> 5) << 15) |
            (@as(u32, in_bytes[6] >> 5) << 18) |
            (@as(u32, in_bytes[7] >> 5) << 21);
        out_bytes[8] = chars[@as(usize, (extra >> 0) & 31)];
        out_bytes[9] = chars[@as(usize, (extra >> 5) & 31)];
        out_bytes[10] = chars[@as(usize, (extra >> 10) & 31)];
        out_bytes[11] = chars[@as(usize, (extra >> 15) & 31)];
        out_bytes[12] = chars[@as(usize, (extra >> 20) & 31)];
    }
    writer.writeAll(out_bytes[0..clamped_width])?;
}

fn hexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

pub fn hexPairValue(hi: u8, lo: u8): u8? {
    const h = hexNibble(hi) ?? return null;
    const l = hexNibble(lo) ?? return null;
    return (h << 4) | l;
}

/// Pairwise hex-decode of exactly 16 chars into native-endian u64.
pub fn parseHexToU64(slice: string): u64? {
    if (slice.len != 16) return null;
    let bytes: [8]u8 = undefined;
    for (i of 0..8) {
        bytes[i] = hexPairValue(slice[i * 2], slice[i * 2 + 1]) ?? return null;
    }
    return @bitCast(bytes);
}

/// A number as Node's `ERR_OUT_OF_RANGE` prints it: `-0`, and integers beyond 2**32 with `_` separators.
pub struct NodeNumber {
    value: f64;

    pub fn format(writer: *std.Io.Writer): ! {
        const number = _.value;
        if (number == 0.0 && std.math.signbit(number)) {
            writer.writeAll("-0")?;
            return;
        }
        let buf: [64]u8 = undefined;
        const digits = std.fmt.bufPrint(&buf, "{d}", [number]) catch {
            writer.print("{d}", [number])?;
            return;
        };
        const is_neg = number < 0.0;
        const sign: usize = if (is_neg) 1 else 0;
        const is_large = std.math.isFinite(number) && @trunc(number) == number && @abs(number) > 4294967296.0 && strings.indexOfChar(digits, '.') == null && strings.indexOfChar(digits, 'e') == null;
        if (!is_large || digits.len <= sign + 3) {
            writer.writeAll(digits)?;
            return;
        }
        const ungrouped = sign + (digits.len - sign - 1) % 3 + 1;
        writer.writeAll(digits[0..ungrouped])?;
        let pos = ungrouped;
        while (pos + 3 <= digits.len) : (pos += 3) {
            writer.writeByte('_')?;
            writer.writeAll(digits[pos .. pos + 3])?;
        }
    }
}

pub fn nodeNumber(value: f64): NodeNumber {
    return NodeNumber{ value: value };
}
