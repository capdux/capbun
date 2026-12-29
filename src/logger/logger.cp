import std from "std";
import bun from "bun";
import fs from "../resolver/fs.zig";
import import_record from "../options_types/import_record.zig";
import logger_jsc from "../logger_jsc/logger_jsc.zig";
import js_lexer from "../js_parser/lexer.zig";

const ImportKind = import_record.ImportKind;
const Environment = bun.Environment;
const OOM = bun.OOM;
const Output = bun.Output;
const StringBuilder = bun.StringBuilder;
const assert = bun.assert;
const strings = bun.strings;
const Index = bun.ast.Index;
const api = bun.schema.api;

struct FreeGuard<T> {
    alloc: std.mem.Allocator,
    slice: []const T,
    ~init() {
        _.alloc.free(_.slice);
    }
}

pub enum Kind: u8 {
    err = 0,
    warn = 1,
    note = 2,
    debug = 3,
    verbose = 4,

    @inline pub fn shouldPrint(other: LogLevel): bool {
        return switch (other) {
            .err => switch (_) {
                .err, .note => true,
                else => false,
            },
            .warn => switch (_) {
                .err, .warn, .note => true,
                else => false,
            },
            .info, .debug => _ != .verbose,
            .verbose => true,
        };
    }

    @inline pub fn string(): []const u8 {
        return switch (_) {
            .err => "error",
            .warn => "warn",
            .note => "note",
            .debug => "debug",
            .verbose => "verbose",
        };
    }

    @inline pub fn toAPI(): api.MessageLevel {
        return switch (_) {
            .err => .err,
            .warn => .warn,
            .note => .note,
            else => .debug,
        };
    }
}

// Do not mark these as packed
// https://github.com/ziglang/zig/issues/15715
pub struct Loc {
    start: i32 = -1,

    @inline pub fn toNullable(): Loc? {
        return if (_.start == -1) null else _;
    }

    @inline pub fn i(): usize {
        return usize(@max(_.start, 0));
    }

    pub const toUsize = i;

    pub const Empty = Loc{};

    @inline pub fn eql(other: Loc): bool {
        return _.start == other.start;
    }

    @inline pub fn isEmpty(): bool {
        return _.eql(Empty);
    }

    pub fn jsonStringify(writer: auto): void! {
        return writer.write(_.start)?;
    }
}

pub struct Location {
    file: string,
    namespace: string = "file",
    /// Text on the line, avoiding the need to refetch the source code
    line_text: string? = null,
    /// Number of bytes this location should highlight.
    /// 0 to just point at a single character
    length: usize = 0,
    offset: usize = 0,

    /// 1-based line number.
    /// Line <= 0 means there is no line and column information.
    line: i32,
    column: i32,

    pub fn memoryCost(): usize {
        let cost: usize = 0;
        cost += _.file.len;
        cost += _.namespace.len;
        if (text := _.line_text) cost += text.len;
        return cost;
    }

    pub fn count(builder: *StringBuilder) {
        builder.count(_.file);
        builder.count(_.namespace);
        if (text := _.line_text) builder.count(text);
    }

    pub fn clone(allocator: std.mem.Allocator): Location! {
        return Location{
            file: allocator.dupe(u8, _.file)?,
            namespace: if (_.namespace.len > 0) allocator.dupe(u8, _.namespace)? else "",
            line: _.line,
            column: _.column,
            length: _.length,
            line_text: if (_.line_text != null) allocator.dupe(u8, _.line_text.?)? else null,
            offset: _.offset,
        };
    }

    pub fn cloneWithBuilder(string_builder: *StringBuilder): Location {
        return Location{
            file: string_builder.append(_.file),
            namespace: string_builder.append(_.namespace),
            line: _.line,
            column: _.column,
            length: _.length,
            line_text: if (_.line_text != null) string_builder.append(_.line_text.?) else null,
            offset: _.offset,
        };
    }

    pub fn toAPI(): api.Location {
        return api.Location{
            file: _.file,
            namespace: _.namespace,
            line: _.line,
            column: _.column,
            line_text: _.line_text ?? "",
            offset: _.offset as u32,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
    }

    pub static fn init(file: string, namespace: string, line: i32, column: i32, length: u32, line_text: string?): Location {
        return Location{
            file: file,
            namespace: namespace,
            line: line,
            column: column,
            length: length,
            line_text: line_text,
            offset: length,
        };
    }

    pub static fn initOrNull(_source: (&Source)?, r: Range): Location? {
        return Location.initOrNullImpl(_source, r, null);
    }

    pub static fn initOrNullTracked(_source: (&Source)?, r: Range, tracker: *LineColumnTracker!): Location? {
        return Location.initOrNullImpl(_source, r, tracker);
    }

    static fn initOrNullImpl(_source: (&Source)?, r: Range, tracker: (*LineColumnTracker!)?): Location? {
        if (source := _source) {
            if (r.isEmpty()) {
                return Location{
                    file: source.path.text,
                    namespace: source.path.namespace,
                    line: -1,
                    column: -1,
                    length: 0,
                    line_text: "",
                    offset: 0,
                };
            }
            const data = if (t := tracker) unsafe { t.errorPosition(source, r.loc) } else source.initErrorPosition(r.loc);
            let full_line = source.contents[data.line_start..data.line_end];
            const offset = clampErrorOffset(source.contents, r.loc);
            const col_byte = @min(offset -| data.line_start, full_line.len);
            let col_count = data.column_count;
            if (full_line.len > 80 + col_byte) {
                let win_start = @max(col_byte, 40) - 40;
                let win_end = @min(col_byte + 40, full_line.len - 40) + 40;
                while (win_start > 0 && (full_line[win_start] & 0xC0) == 0x80) {
                    win_start -= 1;
                }
                while (win_end < full_line.len && (full_line[win_end] & 0xC0) == 0x80) {
                    win_end += 1;
                }
                col_count = (col_byte -| win_start) + 1;
                full_line = full_line[win_start..win_end];
            }

            return Location{
                file: source.path.text,
                namespace: source.path.namespace,
                line: usize2Loc(data.line_count).start,
                column: usize2Loc(col_count).start,
                length: if (r.len > -1) u32(r.len) else 1,
                line_text: std.mem.trimLeft(u8, full_line, "\n\r"),
                offset: usize(@max(r.loc.start, 0)),
            };
        }
        return null;
    }
}

pub struct Data {
    text: string,
    location: Location? = null,

    pub fn memoryCost(): usize {
        let cost: usize = 0;
        cost += _.text.len;
        if (loc := _.location) {
            cost += loc.memoryCost();
        }
        return cost;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (*loc := _.location) {
            loc.deinit(allocator);
        }

        allocator.free(_.text);
    }

    pub fn cloneLineText(should: bool, allocator: std.mem.Allocator): Data ! OOM {
        if (!should || _.location == null || _.location.?.line_text == null)
            return _.*;

        const new_line_text = allocator.dupe(u8, _.location.?.line_text.?)?;
        let new_location = _.location.?;
        new_location.line_text = new_line_text;
        return Data{
            text: _.text,
            location: new_location,
        };
    }

    pub fn clone(allocator: std.mem.Allocator): Data ! OOM {
        return Data{
            text: if (_.text.len > 0) allocator.dupe(u8, _.text)? else "",
            location: if (_.location != null) (_.location.?.clone(allocator)?) else null,
        };
    }

    pub fn cloneWithBuilder(builder: *StringBuilder): Data {
        return Data{
            text: if (_.text.len > 0) builder.append(_.text) else "",
            location: if (_.location != null) _.location.?.cloneWithBuilder(builder) else null,
        };
    }

    pub fn count(builder: *StringBuilder) {
        builder.count(_.text);
        if (loc := _.location) loc.count(builder);
    }

    pub fn toAPI(): api.MessageData {
        return api.MessageData{
            text: _.text,
            location: if (_.location != null) _.location.?.toAPI() else null,
        };
    }

    pub fn writeFormat(
        
        to: *std.Io.Writer,
        kind: Kind,
        redact_sensitive_information: bool,
        comptime enable_ansi_colors: bool,
    ): void! {
        if (_.text.len == 0) return;

        const message_color = switch (kind) {
            .err => comptime Output.color_map.get("b").?,
            .note => comptime Output.color_map.get("blue").?,
            else => comptime std.fmt.comptimePrint("{s}{s}", [Output.color_map.get("d").?, Output.color_map.get("b").?]),
        };

        const color_name: string = switch (kind) {
            .err => comptime Output.color_map.get("red").?,
            .note => comptime Output.color_map.get("blue").?,
            else => comptime Output.color_map.get("d").?,
        };

        if (location := _.location) {
            if (line_text_ := location.line_text) {
                const line_text_right_trimmed = std.mem.trimRight(u8, line_text_, " \r\n\t");
                const line_text = std.mem.trimLeft(u8, line_text_right_trimmed, "\n\r");
                if (location.column > 0 && line_text.len > 0) {
                    let line_offset_for_second_line: usize = 0;
                    let utf16_col: usize = usize(location.column - 1);
                    let iter_ = strings.CodepointIterator{
                        bytes: line_text,
                        i: 0,
                    };
                    let iter = strings.CodepointIterator.Cursor{};
                    while (utf16_col > 0 && iter_.next(&iter)) {
                        const units: usize = if (iter.c > 0xFFFF) 2 else 1;
                        utf16_col -|= units;
                        if (iter.c == '\t') {
                            line_offset_for_second_line += 1;
                        } else if (iter.c >= 0) {
                            line_offset_for_second_line += @as(usize, strings.visibleCodepointWidth(@intCast(iter.c), false));
                        }
                    }
                    line_offset_for_second_line += utf16_col;

                    if (location.line > -1) {
                        if (kind == .err || kind == .warn) {
                            to.print(comptime Output.prettyFmt("<b>{d} | <r>", enable_ansi_colors), [location.line])?;
                        } else {
                            to.print(comptime Output.prettyFmt("<d>{d} | <r>", enable_ansi_colors), [location.line])?;
                        }

                        line_offset_for_second_line += std.fmt.count("{d} | ", [location.line]);
                    }

                    if (std.mem.indexOfScalar(u8, line_text, 0x1b) != null) {
                        let start: usize = 0;
                        let idx: usize = 0;
                        while (idx < line_text.len) : (idx += 1) {
                            if (line_text[idx] == 0x1b) {
                                to.writeAll(line_text[start..idx])?;
                                to.writeAll("\\x1b")?;
                                start = idx + 1;
                            }
                        }
                        to.writeAll(line_text[start..])?;
                        to.writeByte('\n')?;
                    } else {
                        to.print("{f}\n", [bun.fmt.fmtJavaScript(line_text, {
                            enable_colors: enable_ansi_colors,
                            redact_sensitive_information: redact_sensitive_information,
                        })])?;
                    }

                    to.splatByteAll(' ', line_offset_for_second_line)?;
                    if ((comptime enable_ansi_colors) && message_color.len > 0) {
                        to.writeAll(message_color)?;
                        to.writeAll(color_name)?;
                        to.writeAll(comptime Output.color_map.get("b").?)?;
                        to.writeByte('^')?;
                        to.writeAll("\x1b[0m\n")?;
                    } else {
                        to.writeAll("^\n")?;
                    }
                }
            }
        }

        if (comptime enable_ansi_colors) {
            to.writeAll(color_name)?;
        }

        to.writeAll(kind.string())?;

        to.print(comptime Output.prettyFmt("<r><d>: <r>", enable_ansi_colors), {})?;

        if (comptime enable_ansi_colors) {
            to.writeAll(message_color)?;
        }

        to.print(comptime Output.prettyFmt("{s}<r>", enable_ansi_colors), [_.text])?;

        if (location := _.location) {
            if (location.file.len > 0) {
                to.writeAll("\n")?;
                to.splatByteAll(' ', (kind.string().len + ": ".len) - "at ".len)?;

                to.print(comptime Output.prettyFmt("<d>at <r><cyan>{s}<r>", enable_ansi_colors), [
                    location.file,
                ])?;

                if (location.line > 0 && location.column > -1) {
                    to.print(comptime Output.prettyFmt("<d>:<r><yellow>{d}<r><d>:<r><yellow>{d}<r>", enable_ansi_colors), [
                        location.line,
                        location.column,
                    ])?;
                } else if (location.line > -1) {
                    to.print(comptime Output.prettyFmt("<d>:<r><yellow>{d}<r>", enable_ansi_colors), [
                        location.line,
                    ])?;
                }

                if (Environment.isDebug) {
                    if ((comptime std.mem.indexOf(u8, @typeName(@TypeOf(to)), "fs.file") != null) && Output.enable_ansi_colors_stderr) {
                        to.print(comptime Output.prettyFmt(" <d>byte={d}<r>", enable_ansi_colors), [
                            location.offset,
                        ])?;
                    }
                }
            }
        }
    }
}

@packed(u32) pub struct BabyString {
    offset: u16,
    len: u16,

    pub static fn @"in"(parent: string, text: string): BabyString {
        return BabyString{
            offset: (std.mem.indexOf(u8, parent, text) ?? unreachable) as u16,
            len: text.len as u16,
        };
    }

    pub fn slice(container: string): string {
        return container[_.offset..][0.._.len];
    }
}

pub struct MsgMetadataResolve {
    specifier: BabyString,
    import_kind: ImportKind,
    err: anyerror = error.ModuleNotFound,
}

pub enum MsgMetadata {
    build,
    resolve: MsgMetadataResolve,

    pub const Resolve = MsgMetadataResolve;
}

const empty_notes_slice: []Data = [];

pub struct Msg {
    kind: Kind = Kind.err,
    data: Data,
    metadata: MsgMetadata = .build,
    notes: []Data = empty_notes_slice,
    redact_sensitive_information: bool = false,

    pub const Metadata = MsgMetadata;

    pub fn memoryCost(): usize {
        let cost: usize = 0;
        cost += _.data.memoryCost();
        for (note of _.notes) {
            cost += note.memoryCost();
        }
        return cost;
    }

    pub const fromJS = logger_jsc.msgFromJS;
    pub const toJS = logger_jsc.msgToJS;

    pub fn count(builder: *StringBuilder) {
        _.data.count(builder);
        for (note of _.notes) {
            note.count(builder);
        }
    }

    pub fn clone(allocator: std.mem.Allocator): Msg ! OOM {
        return Msg{
            kind: _.kind,
            data: _.data.clone(allocator)?,
            metadata: _.metadata,
            notes: bun.clone(_.notes, allocator)?,
        };
    }

    pub fn cloneWithBuilder(notes_buf: []Data, builder: *StringBuilder): Msg {
        return Msg{
            kind: _.kind,
            data: _.data.cloneWithBuilder(builder),
            metadata: _.metadata,
            notes: if (_.notes.len > 0) brk: {
                for (i of 0.._.notes.len) {
                    notes_buf[i] = _.notes[i].cloneWithBuilder(builder);
                }
                break :brk notes_buf[0.._.notes.len];
            } else empty_notes_slice,
        };
    }

    pub fn toAPI(allocator: std.mem.Allocator): api.Message ! OOM {
        let out_notes = allocator.alloc(
            api.MessageData,
            _.notes.len,
        )?;
        const resolve_str = switch (_.metadata) {
            .resolve r => r.specifier.slice(_.data.text),
            else => "",
        };
        const msg = api.Message{
            level: _.kind.toAPI(),
            data: _.data.toAPI(),
            notes: out_notes,
            on: api.MessageMeta{
                resolve: resolve_str,
                build: _.metadata == .build,
            },
        };

        for (i of 0.._.notes.len) {
            out_notes[i] = _.notes[i].toAPI();
        }

        return msg;
    }

    pub static fn toAPIFromList(comptime ListType: type, list: ListType, allocator: std.mem.Allocator): ([]api.Message) ! OOM {
        let out_list = allocator.alloc(api.Message, list.items.len)?;
        unsafe {
            for (i of 0..list.items.len) {
                out_list[i] = list.items[i].toAPI(allocator)?;
            }
        }

        return out_list;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.data.deinit(allocator);
        for (*note of _.notes) {
            note.deinit(allocator);
        }

        allocator.free(_.notes);

        _.notes = empty_notes_slice;
    }

    pub fn writeFormat(
        
        to: *std.Io.Writer,
        comptime enable_ansi_colors: bool,
    ): void! {
        _.data.writeFormat(to, _.kind, _.redact_sensitive_information, enable_ansi_colors)?;

        if (_.notes.len > 0) {
            to.writeAll("\n")?;
        }

        for (note of _.notes) {
            to.writeAll("\n")?;

            note.writeFormat(to, .note, _.redact_sensitive_information, enable_ansi_colors)?;
        }
    }

    pub fn formatWriter(
        *_,
        comptime Writer: type,
        writer: Writer,
        comptime enable_colors: bool,
    ): void! {
        * = enable_colors;
        if (location := _.data.location) {
            writer.print("{s}: {s}\n{s}\n{s}:{}:{} ({d})", [
                _.kind.string(),
                _.data.text,
                location.line_text ?? "",
                location.file,
                location.line,
                location.column,
                location.offset,
            ])?;
        } else {
            writer.print("{s}: {s}", [
                _.kind.string(),
                _.data.text,
            ])?;
        }
    }

    pub fn formatNoWriter(comptime formatterFunc: auto) {
        formatterFunc("\n\n{s}: {s}\n{s}\n{s}:{}:{} ({d})", [
            _.kind.string(),
            _.data.text,
            _.data.location.?.line_text,
            _.data.location.?.file,
            _.data.location.?.line,
            _.data.location.?.column,
            _.data.location.?.offset,
        ]);
    }
}

// Do not mark these as packed
// https://github.com/ziglang/zig/issues/15715
pub struct Range {
    loc: Loc = Loc.Empty,
    len: i32 = 0,

    pub const none = Range{};
    /// Deprecated: use .none
    pub const None = none;

    pub fn @"in"(buf: []const u8): []const u8 {
        if (_.loc.start < 0 || _.len <= 0) return "";
        const slice = buf[usize(_.loc.start)..];
        return slice[0..@min(usize(_.len), buf.len)];
    }

    pub fn contains(k: i32): bool {
        return k >= _.loc.start && k < _.loc.start + _.len;
    }

    pub fn isEmpty(): bool {
        return _.len == 0 && _.loc.start == Loc.Empty.start;
    }

    pub fn end(): Loc {
        return Loc{ start: _.loc.start + _.len };
    }

    pub fn endI(): usize {
        return std.math.lossyCast(usize, _.loc.start + _.len);
    }

    pub fn jsonStringify(writer: auto): void! {
        const arr: [2]i32 = [_.loc.start, _.len + _.loc.start];
        return writer.write(arr)?;
    }
}

pub enum LogLevel: i8 {
    verbose, // 0
    debug, // 1
    info, // 2
    warn, //  3
    err, // 4

    pub fn atLeast(other: LogLevel): bool {
        return @intFromEnum(_) <= @intFromEnum(other);
    }

    pub static fn makeLabel(): std.EnumArray(LogLevel, string) {
        let map = std.EnumArray(LogLevel, string).initFill("");
        map.set(LogLevel.verbose, "verbose");
        map.set(LogLevel.debug, "debug");
        map.set(LogLevel.info, "info");
        map.set(LogLevel.warn, "warn");
        map.set(LogLevel.err, "error");
        return map;
    }

    pub const label: std.EnumArray(LogLevel, string) = makeLabel();

    pub const Map = LogLevelMap;

    pub const fromJS = logger_jsc.levelFromJS;
}

const LogLevelMap = bun.ComptimeStringMap(LogLevel, [
    ["verbose", LogLevel.verbose],
    ["debug", LogLevel.debug],
    ["info", LogLevel.info],
    ["warn", LogLevel.warn],
    ["error", LogLevel.err],
]);

pub struct LogAddErrorOptions {
    source: (&Source)? = null,
    loc: Loc = Loc.Empty,
    len: i32 = 0,
    redact_sensitive_information: bool = false,
}

enum ResolveErrorKind {
    err,
    warn,
}

pub struct Log {
    warnings: u32 = 0,
    errors: u32 = 0,
    msgs: std.array_list.Managed(Msg),
    level: LogLevel = if (Environment.isDebug) LogLevel.info else LogLevel.warn,

    clone_line_text: bool = false,
    line_column_tracker: (*LineColumnTracker!)? = null,

    pub const Level = LogLevel;
    pub const AddErrorOptions = LogAddErrorOptions;

    pub fn memoryCost(): usize {
        let cost: usize = 0;
        for (msg of _.msgs.items) {
            cost += msg.memoryCost();
        }
        return cost;
    }

    @inline pub fn hasErrors(): bool {
        return _.errors > 0;
    }

    fn deinitTracker(*_) {
        if (tracker := _.line_column_tracker) {
            _.msgs.allocator.destroy(tracker);
            _.line_column_tracker = null;
        }
    }

    fn trackedRangeData(*_, source: (&Source)?, r: Range, text: string): Data {
        if (source != null) {
            if (_.line_column_tracker == null) {
                _.line_column_tracker = _.msgs.allocator.create(LineColumnTracker) catch null;
                if (tracker := _.line_column_tracker) {
                    unsafe {
                        tracker.* = LineColumnTracker{};
                    }
                }
            }
            if (tracker := _.line_column_tracker) {
                return Data{
                    text: text,
                    location: Location.initOrNullTracked(source, r, tracker),
                };
            }
        }
        return Data{
            text: text,
            location: Location.initOrNull(source, r),
        };
    }

    pub fn reset(*_) {
        _.msgs.clearRetainingCapacity();
        _.warnings = 0;
        _.errors = 0;
        _.deinitTracker();
    }

    pub static let default_log_level: LogLevel = LogLevel.warn;

    pub fn hasAny(): bool {
        return (_.warnings + _.errors) > 0;
    }

    pub fn toAPI(allocator: std.mem.Allocator): api.Log! {
        let warn_count: u32 = 0;
        let err_count: u32 = 0;
        for (msg of _.msgs.items) {
            err_count += u32(@intFromBool(msg.kind == .err));
            warn_count += u32(@intFromBool(msg.kind == .warn));
        }

        return api.Log{
            warnings: warn_count,
            errors: err_count,
            msgs: Msg.toAPIFromList(@TypeOf(_.msgs), _.msgs, allocator)?,
        };
    }

    pub static fn init(allocator: std.mem.Allocator): Log {
        return Log{
            msgs: std.array_list.Managed(Msg).init(allocator),
            level: default_log_level,
        };
    }

    pub static fn initComptime(allocator: std.mem.Allocator): Log {
        return Log{
            msgs: std.array_list.Managed(Msg).init(allocator),
        };
    }

    @inline pub fn addDebugFmt(*_, source: (&Source)?, l: Loc, allocator: std.mem.Allocator, comptime text: string, args: auto): void ! OOM {
        if (!Kind.shouldPrint(.debug, _.level)) return;
        return _.addFormattedMsg(.debug, source, Range{ loc: l }, allocPrint(allocator, text, args)?, [], true, false)?;
    }

    pub fn addVerbose(*_, source: (&Source)?, loc: Loc, text: string): void ! OOM {
        if (Kind.shouldPrint(.verbose, _.level)) {
            @branchHint(.cold);
            const data = _.trackedRangeData(source, Range{ loc: loc }, text);
            _.addMsg(Msg{
                kind: .verbose,
                data: data,
            })?;
        }
    }

    pub const toJS = logger_jsc.logToJS;
    pub const toJSAggregateError = logger_jsc.logToJSAggregateError;
    pub const toJSArray = logger_jsc.logToJSArray;

    pub fn cloneTo(*_, other: *Log): void ! OOM {
        let notes_count: usize = 0;

        for (msg_ of _.msgs.items) {
            const msg: Msg = msg_;
            for (note of msg.notes) {
                notes_count += usize(@intFromBool(note.text.len > 0));
            }
        }

        if (notes_count > 0) {
            let notes = other.msgs.allocator.alloc(Data, notes_count)?;
            let note_i: usize = 0;
            for (*msg_mut of _.msgs.items) {
                const start_note_i: usize = note_i;
                for (note of msg_mut.notes) {
                    notes[note_i] = note;
                    note_i += 1;
                }
                msg_mut.notes = notes[start_note_i..note_i];
            }
        }

        other.msgs.appendSlice(_.msgs.items)?;
        other.warnings += _.warnings;
        other.errors += _.errors;
    }

    pub fn appendTo(*_, other: *Log): void ! OOM {
        _.cloneTo(other)?;
        _.msgs.clearAndFree();
        _.deinitTracker();
    }

    pub fn cloneToWithRecycled(*_, other: *Log, recycled: bool): void ! OOM {
        other.msgs.appendSlice(_.msgs.items)?;
        other.warnings += _.warnings;
        other.errors += _.errors;

        if (recycled) {
            let string_builder = StringBuilder{};
            let notes_count: usize = 0;
            {
                for (msg of _.msgs.items) {
                    msg.count(&string_builder);
                    notes_count += msg.notes.len;
                }
            }

            string_builder.allocate(other.msgs.allocator)?;
            let notes_buf = other.msgs.allocator.alloc(Data, notes_count)?;
            let note_i: usize = 0;

            {
                const offset = other.msgs.items.len - _.msgs.items.len;
                for (i of 0.._.msgs.items.len) {
                    const msg = _.msgs.items[i];
                    const j = offset + @as(usize, @intCast(i));
                    other.msgs.items[j] = msg.cloneWithBuilder(notes_buf[note_i..], &string_builder);
                    note_i += msg.notes.len;
                }
            }
        }
    }

    pub fn appendToWithRecycled(*_, other: *Log, recycled: bool): void ! OOM {
        _.cloneToWithRecycled(other, recycled)?;
        _.msgs.clearAndFree();
        _.deinitTracker();
    }

    pub fn appendToMaybeRecycled(*_, other: *Log, source: &Source): void ! OOM {
        return _.appendToWithRecycled(other, source.contents_is_recycled)?;
    }

    pub fn deinit(*_) {
        _.msgs.clearAndFree();
        _.deinitTracker();
    }

    pub const clearAndFree = deinit;

    pub fn addVerboseWithNotes(*_, source: (&Source)?, loc: Loc, text: string, notes: []Data): void ! OOM {
        @branchHint(.cold);
        if (!Kind.shouldPrint(.verbose, _.level)) return;

        const data = _.trackedRangeData(source, Range{ loc: loc }, text);
        _.addMsg(Msg{
            kind: .verbose,
            data: data,
            notes: notes,
        })?;
    }

    @inline pub static fn allocPrint(allocator: std.mem.Allocator, comptime fmt: string, args: auto): string ! OOM {
        const fmtAlloc = std.fmt.allocPrint;
        if (Output.enable_ansi_colors_stderr) {
            return fmtAlloc(allocator, comptime Output.prettyFmt(fmt, true), args)?;
        } else {
            return fmtAlloc(allocator, comptime Output.prettyFmt(fmt, false), args)?;
        }
    }

    @noinline fn addFormattedMsg(
        *_,
        kind: Kind,
        source: (&Source)?,
        r: Range,
        text: string,
        notes: []Data,
        clone: bool,
        redact: bool,
    ): void ! OOM {
        @branchHint(.cold);
        switch (kind) {
            .err => _.errors += 1,
            .warn => _.warnings += 1,
            else => {},
        }
        let data = _.trackedRangeData(source, r, text);
        if (clone) data = data.cloneLineText(_.clone_line_text, _.msgs.allocator)?;
        _.addMsg(Msg{
            kind: kind,
            data: data,
            notes: notes,
            redact_sensitive_information: redact,
        })?;
    }

    @inline fn addResolveErrorWithLevel(
        *_,
        source: (&Source)?,
        r: Range,
        allocator: std.mem.Allocator,
        comptime fmt: string,
        args: auto,
        import_kind: ImportKind,
        comptime dupe_text: bool,
        comptime kind: ResolveErrorKind,
        err_val: anyerror,
    ): void ! OOM {
        const text = allocPrint(allocator, fmt, args)?;
        const first_arg = @field(args, std.fmt.comptimePrint("{}", [0]));
        const specifier = BabyString.in(text, first_arg);
        if (comptime kind == .err) {
            _.errors += 1;
        } else {
            _.warnings += 1;
        }

        const data = if (comptime dupe_text) brk: {
            let _data = _.trackedRangeData(source, r, text);
            if (_data.location != null) {
                if (line := _data.location.?.line_text) {
                    _data.location.?.line_text = allocator.dupe(u8, line)?;
                }
            }
            break :brk _data;
        } else _.trackedRangeData(source, r, text);

        const msg = Msg{
            kind: @field(Kind, @tagName(kind)),
            data: data,
            metadata: .resolve(MsgMetadataResolve{
                specifier: specifier,
                import_kind: import_kind,
                err: err_val,
            }),
        };

        _.addMsg(msg)?;
    }

    pub fn addResolveError(
        *_,
        source: (&Source)?,
        r: Range,
        allocator: std.mem.Allocator,
        comptime fmt: string,
        args: auto,
        import_kind: ImportKind,
        err_val: anyerror,
    ): void ! OOM {
        @branchHint(.cold);
        return _.addResolveErrorWithLevel(source, r, allocator, fmt, args, import_kind, true, .err, err_val)?;
    }

    pub fn addResolveErrorWithTextDupe(
        *_,
        source: (&Source)?,
        r: Range,
        allocator: std.mem.Allocator,
        comptime fmt: string,
        args: auto,
        import_kind: ImportKind,
    ): void ! OOM {
        @branchHint(.cold);
        return _.addResolveErrorWithLevel(source, r, allocator, fmt, args, import_kind, true, .err, error.ModuleNotFound)?;
    }

    pub fn addRangeError(*_, source: (&Source)?, r: Range, text: string): void ! OOM {
        @branchHint(.cold);
        _.errors += 1;
        const data = _.trackedRangeData(source, r, text);
        _.addMsg(Msg{
            kind: .err,
            data: data,
        })?;
    }

    @inline pub fn addRangeErrorFmt(*_, source: (&Source)?, r: Range, allocator: std.mem.Allocator, comptime text: string, args: auto): void ! OOM {
        return _.addFormattedMsg(.err, source, r, allocPrint(allocator, text, args)?, [], true, false)?;
    }

    @inline pub fn addRangeErrorFmtWithNotes(*_, source: (&Source)?, r: Range, allocator: std.mem.Allocator, notes: []Data, comptime fmt: string, args: auto): void ! OOM {
        return _.addFormattedMsg(.err, source, r, allocPrint(allocator, fmt, args)?, notes, true, false)?;
    }

    @inline pub fn addErrorFmt(*_, source: (&Source)?, l: Loc, allocator: std.mem.Allocator, comptime text: string, args: auto): void ! OOM {
        return _.addFormattedMsg(.err, source, Range{ loc: l }, allocPrint(allocator, text, args)?, [], true, false)?;
    }

    @inline pub fn addErrorFmtOpts(*_, allocator: std.mem.Allocator, comptime fmt: string, args: auto, opts: AddErrorOptions): void ! OOM {
        return _.addFormattedMsg(.err, opts.source, Range{ loc: opts.loc, len: opts.len }, allocPrint(allocator, fmt, args)?, [], true, opts.redact_sensitive_information)?;
    }

    pub fn addSysError(*_, alloc: std.mem.Allocator, e: bun.sys.Error, comptime fmt: string, args: auto): void ! OOM {
        if (pair := e.getErrorCodeTagName()) {
            const tag_name = @field(pair, "0");
            const sys_errno = @field(pair, "1");
            const prefix = bun.sys.coreutils_error_map.get(sys_errno) ?? tag_name;
            const msg_body = allocPrint(alloc, fmt, args)?;
            const _msg_guard = FreeGuard<u8>{ alloc: alloc, slice: msg_body };
            _.addErrorFmt(
                null,
                Loc.Empty,
                alloc,
                "{s}: {s}",
                [prefix, msg_body],
            )?;
        } else {
            _.addErrorFmt(null, Loc.Empty, alloc, fmt, args)?;
        }
    }

    pub fn addZigErrorWithNote(*_, allocator: std.mem.Allocator, err_val: anyerror, comptime noteFmt: string, args: auto): void ! OOM {
        @branchHint(.cold);
        _.errors += 1;

        let notes = allocator.alloc(Data, 1)?;
        notes[0] = rangeData(null, Range.None, allocPrint(allocator, noteFmt, args)?);

        _.addMsg(Msg{
            kind: .err,
            data: rangeData(null, Range.None, @errorName(err_val)),
            notes: notes,
        })?;
    }

    pub fn addRangeWarning(*_, source: (&Source)?, r: Range, text: string): void ! OOM {
        @branchHint(.cold);
        if (!Kind.shouldPrint(.warn, _.level)) return;
        _.warnings += 1;
        const data = _.trackedRangeData(source, r, text).cloneLineText(_.clone_line_text, _.msgs.allocator)?;
        _.addMsg(Msg{
            kind: .warn,
            data: data,
        })?;
    }

    @inline pub fn addWarningFmt(*_, source: (&Source)?, l: Loc, allocator: std.mem.Allocator, comptime text: string, args: auto): void ! OOM {
        if (!Kind.shouldPrint(.warn, _.level)) return;
        return _.addFormattedMsg(.warn, source, Range{ loc: l }, allocPrint(allocator, text, args)?, [], true, false)?;
    }

    pub fn addWarningFmtLineCol(*_, filepath: []const u8, line: u32, col: u32, allocator: std.mem.Allocator, comptime text: string, args: auto): void ! OOM {
        @branchHint(.cold);
        return _.addWarningFmtLineColWithNotes(filepath, line, col, allocator, text, args, [])?;
    }

    pub fn addWarningFmtLineColWithNotes(*_, filepath: []const u8, line: u32, col: u32, allocator: std.mem.Allocator, comptime text: string, args: auto, notes: []Data): void ! OOM {
        @branchHint(.cold);
        if (!Kind.shouldPrint(.warn, _.level)) return;
        _.warnings += 1;

        const raw_data = Data{
            text: allocPrint(allocator, text, args)?,
            location: Location{
                file: filepath,
                line: i32(line),
                column: i32(col),
            },
        };
        _.addMsg(Msg{
            kind: .warn,
            data: raw_data.cloneLineText(_.clone_line_text, allocator)?,
            notes: notes,
        })?;
    }

    @inline pub fn addRangeWarningFmt(*_, source: (&Source)?, r: Range, allocator: std.mem.Allocator, comptime text: string, args: auto): void ! OOM {
        if (!Kind.shouldPrint(.warn, _.level)) return;
        return _.addFormattedMsg(.warn, source, r, allocPrint(allocator, text, args)?, [], true, false)?;
    }

    pub fn addRangeWarningFmtWithNote(
        *_,
        source: (&Source)?,
        r: Range,
        allocator: std.mem.Allocator,
        comptime fmt: string,
        args: auto,
        comptime note_fmt: string,
        note_args: auto,
        note_range: Range,
    ): void ! OOM {
        @branchHint(.cold);
        if (!Kind.shouldPrint(.warn, _.level)) return;
        _.warnings += 1;

        let notes = allocator.alloc(Data, 1)?;
        notes[0] = _.trackedRangeData(source, note_range, allocPrint(allocator, note_fmt, note_args)?);

        const data = _.trackedRangeData(source, r, allocPrint(allocator, fmt, args)?);
        _.addMsg(Msg{
            kind: .warn,
            data: data,
            notes: notes,
        })?;
    }

    @inline pub fn addRangeWarningFmtWithNotes(*_, source: (&Source)?, r: Range, allocator: std.mem.Allocator, notes: []Data, comptime fmt: string, args: auto): void ! OOM {
        return _.addFormattedMsg(.warn, source, r, allocPrint(allocator, fmt, args)?, notes, true, false)?;
    }

    pub fn addRangeErrorFmtWithNote(
        *_,
        source: (&Source)?,
        r: Range,
        allocator: std.mem.Allocator,
        comptime fmt: string,
        args: auto,
        comptime note_fmt: string,
        note_args: auto,
        note_range: Range,
    ): void ! OOM {
        @branchHint(.cold);
        if (!Kind.shouldPrint(.err, _.level)) return;
        _.errors += 1;

        let notes = allocator.alloc(Data, 1)?;
        notes[0] = _.trackedRangeData(source, note_range, allocPrint(allocator, note_fmt, note_args)?);

        const data = _.trackedRangeData(source, r, allocPrint(allocator, fmt, args)?);
        _.addMsg(Msg{
            kind: .err,
            data: data,
            notes: notes,
        })?;
    }

    pub fn addWarning(*_, source: (&Source)?, l: Loc, text: string): void ! OOM {
        @branchHint(.cold);
        if (!Kind.shouldPrint(.warn, _.level)) return;
        _.warnings += 1;
        const data = _.trackedRangeData(source, Range{ loc: l }, text);
        _.addMsg(Msg{
            kind: .warn,
            data: data,
        })?;
    }

    pub fn addWarningWithNote(*_, source: (&Source)?, l: Loc, allocator: std.mem.Allocator, warn: string, comptime note_fmt: string, note_args: auto): void ! OOM {
        @branchHint(.cold);
        if (!Kind.shouldPrint(.warn, _.level)) return;
        _.warnings += 1;

        let notes = allocator.alloc(Data, 1)?;
        notes[0] = _.trackedRangeData(source, Range{ loc: l }, allocPrint(allocator, note_fmt, note_args)?);

        _.addMsg(Msg{
            kind: .warn,
            data: rangeData(null, Range.None, warn),
            notes: notes,
        })?;
    }

    pub fn addRangeDebug(*_, source: (&Source)?, r: Range, text: string): void ! OOM {
        @branchHint(.cold);
        if (!Kind.shouldPrint(.debug, _.level)) return;
        const data = _.trackedRangeData(source, r, text);
        _.addMsg(Msg{
            kind: .debug,
            data: data,
        })?;
    }

    pub fn addRangeDebugWithNotes(*_, source: (&Source)?, r: Range, text: string, notes: []Data): void ! OOM {
        @branchHint(.cold);
        if (!Kind.shouldPrint(.debug, _.level)) return;
        const data = _.trackedRangeData(source, r, text);
        _.addMsg(Msg{
            kind: Kind.debug,
            data: data,
            notes: notes,
        })?;
    }

    pub fn addRangeErrorWithNotes(*_, source: (&Source)?, r: Range, text: string, notes: []Data): void ! OOM {
        @branchHint(.cold);
        _.errors += 1;
        const data = _.trackedRangeData(source, r, text);
        _.addMsg(Msg{
            kind: Kind.err,
            data: data,
            notes: notes,
        })?;
    }

    pub fn addRangeWarningWithNotes(*_, source: (&Source)?, r: Range, text: string, notes: []Data): void ! OOM {
        @branchHint(.cold);
        if (!Kind.shouldPrint(.warn, _.level)) return;
        _.warnings += 1;
        const data = _.trackedRangeData(source, r, text);
        _.addMsg(Msg{
            kind: .warn,
            data: data,
            notes: notes,
        })?;
    }

    pub fn addMsg(*_, msg: Msg): void ! OOM {
        _.msgs.append(msg)?;
    }

    pub fn addError(*_, _source: (&Source)?, loc: Loc, text: string): void ! OOM {
        @branchHint(.cold);
        _.errors += 1;
        const data = _.trackedRangeData(_source, Range{ loc: loc }, text);
        _.addMsg(Msg{ kind: .err, data: data })?;
    }

    pub fn addErrorOpts(*_, text: string, opts: AddErrorOptions): void ! OOM {
        @branchHint(.cold);
        _.errors += 1;
        const data = _.trackedRangeData(opts.source, Range{ loc: opts.loc, len: opts.len }, text);
        _.addMsg(Msg{
            kind: .err,
            data: data,
            redact_sensitive_information: opts.redact_sensitive_information,
        })?;
    }

    pub fn addSymbolAlreadyDeclaredError(*_, allocator: std.mem.Allocator, source: &Source, name: string, new_loc: Loc, old_loc: Loc): void ! OOM {
        let notes = allocator.alloc(Data, 1)?;
        notes[0] = _.trackedRangeData(
            source,
            source.rangeOfIdentifier(old_loc),
            std.fmt.allocPrint(allocator, "\"{s}\" was originally declared here", [name])?,
        );

        _.addRangeErrorFmtWithNotes(
            source,
            source.rangeOfIdentifier(new_loc),
            allocator,
            notes,
            "\"{s}\" has already been declared",
            [name],
        )?;
    }

    pub fn print(to: *std.Io.Writer): void! {
        if (Output.enable_ansi_colors_stderr) {
            return _.printWithEnableAnsiColors(to, true)?;
        } else {
            return _.printWithEnableAnsiColors(to, false)?;
        }
    }

    pub fn printWithEnableAnsiColors(to: *std.Io.Writer, comptime enable_ansi_colors: bool): void! {
        let needs_newline = false;
        if (_.warnings > 0 && _.errors > 0) {
            for (msg of _.msgs.items) {
                if (msg.kind != .err) {
                    if (msg.kind.shouldPrint(_.level)) {
                        if (needs_newline) to.writeAll("\n\n")?;
                        msg.writeFormat(to, enable_ansi_colors)?;
                        needs_newline = true;
                    }
                }
            }

            for (msg of _.msgs.items) {
                if (msg.kind == .err) {
                    if (msg.kind.shouldPrint(_.level)) {
                        if (needs_newline) to.writeAll("\n\n")?;
                        msg.writeFormat(to, enable_ansi_colors)?;
                        needs_newline = true;
                    }
                }
            }
        } else {
            for (msg of _.msgs.items) {
                if (msg.kind.shouldPrint(_.level)) {
                    if (needs_newline) to.writeAll("\n\n")?;
                    msg.writeFormat(to, enable_ansi_colors)?;
                    needs_newline = true;
                }
            }
        }

        if (needs_newline) * = to.write("\n")?;
    }
}

@inline pub fn usize2Loc(loc: usize): Loc {
    return Loc{ start: i32(loc) };
}

pub struct SourceErrorPosition {
    line_start: usize,
    line_end: usize,
    column_count: usize,
    line_count: usize,
}

struct ErrorPositionState {
    line_start: usize = 0,
    line_count: usize = 1,
    column_number: usize = 1,
    prev_code_point: i32 = 0,

    fn advance(*_, contents: []const u8, start_offset: usize, end_offset: usize): bool {
        let iter_ = strings.CodepointIterator{
            bytes: contents[start_offset..end_offset],
            i: 0,
        };
        let iter = strings.CodepointIterator.Cursor{};
        let crossed_line_break = false;

        while (iter_.next(&iter)) {
            switch (iter.c) {
                '\n' => {
                    _.column_number = 1;
                    _.line_start = start_offset + iter.width + iter.i;
                    if (_.prev_code_point != '\r') {
                        _.line_count += 1;
                    }
                    crossed_line_break = true;
                },
                '\r' => {
                    _.column_number = 0;
                    _.line_start = start_offset + iter.width + iter.i;
                    _.line_count += 1;
                    crossed_line_break = true;
                },
                0x2028, 0x2029 => {
                    _.line_start = start_offset + iter.width + iter.i;
                    _.line_count += 1;
                    _.column_number = 1;
                    crossed_line_break = true;
                },
                else => {
                    _.column_number += if (iter.c > 0xFFFF) @as(usize, 2) else @as(usize, 1);
                },
            }

            _.prev_code_point = iter.c;
        }

        return crossed_line_break;
    }

    fn toErrorPosition(line_end: usize): SourceErrorPosition {
        return SourceErrorPosition{
            line_start: if (_.line_start > 0) _.line_start - 1 else _.line_start,
            line_end: line_end,
            line_count: _.line_count,
            column_count: _.column_number,
        };
    }
}

fn scanLineEnd(contents: []const u8, offset: usize): usize {
    let iter_ = strings.CodepointIterator{
        bytes: contents[offset..],
        i: 0,
    };
    let iter = strings.CodepointIterator.Cursor{};

    while (iter_.next(&iter)) {
        switch (iter.c) {
            '\r', '\n', 0x2028, 0x2029 => return offset + iter.i,
            else => {},
        }
    }

    return contents.len;
}

@inline fn clampErrorOffset(contents: []const u8, offset_loc: Loc): usize {
    return @min(usize(offset_loc.start), @max(contents.len, 1) - 1);
}

struct ScanCursor {
    offset: usize = 0,
    state: ErrorPositionState = ErrorPositionState{},
    line_end: usize? = null,
}

pub struct LineColumnTracker {
    contents_ptr: usize = 0,
    contents_len: usize = 0,
    path_ptr: usize = 0,
    path_len: usize = 0,
    cursors: [4]ScanCursor = [ScanCursor{}, ScanCursor{}, ScanCursor{}, ScanCursor{}],

    fn matches(source: &Source): bool {
        return unsafe {
            _.contents_ptr == @intFromPtr(source.contents.ptr) &&
                _.contents_len == source.contents.len &&
                _.path_ptr == @intFromPtr(source.path.text.ptr) &&
                _.path_len == source.path.text.len
        };
    }

    fn resetFor(*_, source: &Source) {
        unsafe {
            _.* = LineColumnTracker{
                contents_ptr: @intFromPtr(source.contents.ptr),
                contents_len: source.contents.len,
                path_ptr: @intFromPtr(source.path.text.ptr),
                path_len: source.path.text.len,
            };
        }
    }

    pub fn errorPosition(*_, source: &Source, offset_loc: Loc): SourceErrorPosition {
        assert(!offset_loc.isEmpty());
        const contents = source.contents;
        const offset = clampErrorOffset(contents, offset_loc);

        if (!_.matches(source)) {
            _.resetFor(source);
        }

        if (offset < contents.len && (contents[offset] & 0xC0) == 0x80) {
            return source.initErrorPosition(offset_loc);
        }

        let idx: usize = 0;
        while (idx < _.cursors.len) : (idx += 1) {
            if (_.cursors[idx].offset <= offset) break;
        }
        if (idx == _.cursors.len) {
            return source.initErrorPosition(offset_loc);
        }

        if (_.cursors[idx].state.advance(contents, _.cursors[idx].offset, offset)) {
            _.cursors[idx].line_end = null;
        }
        _.cursors[idx].offset = offset;

        let line_end: usize = 0;
        if (le := _.cursors[idx].line_end) {
            line_end = le;
        } else {
            line_end = scanLineEnd(contents, offset);
            _.cursors[idx].line_end = line_end;
        }

        return _.cursors[idx].state.toErrorPosition(line_end);
    }
}

pub struct Source {
    path: fs.Path,

    contents: string,
    contents_is_recycled: bool = false,

    /// Lazily-generated human-readable identifier name that is non-unique
    /// Avoid accessing this directly most of the  time
    identifier_name: string = "",

    index: Index = Index.source(0),

    pub const ErrorPosition = SourceErrorPosition;

    pub const MAX_PARSEABLE_LEN: usize = std.math.maxInt(i32);

    pub fn checkParseableLen(log: *Log, what: string): void! {
        if (_.contents.len <= MAX_PARSEABLE_LEN) return;
        log.addErrorFmt(&_, Loc.Empty, bun.default_allocator, "{s} is too large to parse (2 GiB maximum)", .{what}) catch {};
        return error.SyntaxError;
    }

    pub fn fmtIdentifier(): bun.fmt.FormatValidIdentifier {
        return _.path.name.fmtIdentifier();
    }

    pub fn identifierName(*_, allocator: std.mem.Allocator): string! {
        if (_.identifier_name.len > 0) {
            return _.identifier_name;
        }

        assert(_.path.text.len > 0);
        const name = _.path.name.nonUniqueNameString(allocator)?;
        _.identifier_name = name;
        return name;
    }

    pub fn rangeOfIdentifier(_: *const Source, loc: Loc): Range {
        return js_lexer.rangeOfIdentifier(_, loc);
    }

    pub fn isWebAssembly(): bool {
        if (_.contents.len < 4) return false;

        const bytes = @as(u32, @bitCast(_.contents[0..4].*));
        return bytes == 0x6d736100; // "\0asm"
    }

    pub static fn initEmptyFile(filepath: string): Source {
        const path = fs.Path.init(filepath);
        return Source{ path: path, contents: "" };
    }

    pub static fn initFile(file: fs.PathContentsPair, allocator: std.mem.Allocator): Source! {
        * = allocator;
        let source = Source{
            path: file.path,
            contents: file.contents,
        };
        source.path.namespace = "file";
        return source;
    }

    pub static fn initRecycledFile(file: fs.PathContentsPair, allocator: std.mem.Allocator): Source! {
        * = allocator;
        let source = Source{
            path: file.path,
            contents: file.contents,
            contents_is_recycled: true,
        };
        source.path.namespace = "file";

        return source;
    }

    pub static fn initPathString(pathString: string, contents: string): Source {
        const path = fs.Path.init(pathString);
        return Source{ path: path, contents: contents };
    }

    pub fn textForRange(r: Range): string {
        return _.contents[r.loc.i()..r.endI()];
    }

    pub fn rangeOfOperatorBefore(loc: Loc, op: string): Range {
        const text = _.contents[0..loc.i()];
        if (index := strings.lastIndexOf(text, op)) {
            return Range{
                loc: usize2Loc(index),
                len: i32(op.len),
            };
        }

        return Range{ loc: loc };
    }

    pub fn rangeOfString(loc: Loc): Range {
        if (loc.start < 0) return Range.None;

        const text = _.contents[loc.i()..];

        if (text.len == 0) {
            return Range.None;
        }

        const quote = text[0];

        if (quote == '"' || quote == '\'') {
            let i: usize = 1;
            let c: u8 = 0;
            while (i < text.len) {
                c = text[i];

                if (c == quote) {
                    return Range{ loc: loc, len: i32(i + 1) };
                } else if (c == '\\') {
                    i += 1;
                }
                i += 1;
            }
        }

        return Range{ loc: loc, len: 0 };
    }

    pub fn rangeOfOperatorAfter(loc: Loc, op: string): Range {
        const text = _.contents[loc.i()..];
        const index = strings.index(text, op);
        if (index >= 0) {
            return Range{
                loc: Loc{
                    start: loc.start + index,
                },
                len: i32(op.len),
            };
        }

        return Range{ loc: loc };
    }

    pub fn initErrorPosition(offset_loc: Loc): ErrorPosition {
        assert(!offset_loc.isEmpty());
        const contents = _.contents;
        const offset = clampErrorOffset(contents, offset_loc);

        let state = ErrorPositionState{};
        * = state.advance(contents, 0, offset);

        return state.toErrorPosition(scanLineEnd(contents, offset));
    }

    pub static fn lineColToByteOffset(source_contents: []const u8, start_line: usize, start_col: usize, line: usize, col: usize): usize? {
        let iter_ = strings.CodepointIterator{
            bytes: source_contents,
            i: 0,
        };
        let iter = strings.CodepointIterator.Cursor{};

        let line_count: usize = start_line;
        let column_number: usize = start_col;

        * = iter_.next(&iter);
        while (true) {
            const c = iter.c;
            if (!iter_.next(&iter)) break;
            switch (c) {
                '\n' => {
                    column_number = 1;
                    line_count += 1;
                },

                '\r' => {
                    column_number = 1;
                    line_count += 1;
                    if (iter.c == '\n') {
                        * = iter_.next(&iter);
                    }
                },

                0x2028, 0x2029 => {
                    line_count += 1;
                    column_number = 1;
                },
                else => {
                    if (c > 0xFFFF) {
                        column_number += 2;
                    } else {
                        column_number += 1;
                    }
                },
            }

            if (line_count == line && column_number == col) return iter.i;
            if (line_count > line) return null;
        }
        return null;
    }
}

pub fn rangeData(source: (&Source)?, r: Range, text: string): Data {
    return Data{ text: text, location: Location.initOrNull(source, r) };
}
