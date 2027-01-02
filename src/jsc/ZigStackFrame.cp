// Source: bun-v1.5.0 src/jsc/ZigStackFrame.rs | Eco: bun-only
type string = []const u8;

import bun from "bun";
const Output = bun.Output;
const String = bun.String;
const strings = bun.strings;
const api = bun.schema.api;

const jsc = bun.jsc;
const ZigStackFrameCode = jsc.ZigStackFrameCode;
const ZigStackFramePosition = jsc.ZigStackFramePosition;

import url from "../url/url.zig";
const ZigURL = url.URL;

pub struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deinit(); }
    }
}

struct SourceURLFormatterImpl {
    source_url: bun.String,
    position: ZigStackFramePosition,
    enable_color: bool,
    origin: (*const ZigURL)?,
    exclude_line_column: bool = false,
    remapped: bool = false,
    root_path: string = "",

    fn format(writer: *std.Io.Writer)! {
        if (_.enable_color) {
            writer.writeAll(Output.prettyFmt("<r><cyan>", true))?;
        }

        let source_slice_ = _.source_url.toUTF8(bun.default_allocator);
        const _slice_guard = DeinitGuard<@TypeOf(source_slice_)>{ ptr: unsafe { &source_slice_ } };
        let source_slice = source_slice_.slice();

        if (!_.remapped) {
            if (origin := _.origin) {
                writer.writeAll(origin.displayProtocol())?;
                writer.writeAll("://")?;
                writer.writeAll(origin.displayHostname())?;
                writer.writeAll(":")?;
                writer.writeAll(origin.port)?;
                writer.writeAll("/blob:")?;

                if (strings.startsWith(source_slice, _.root_path)) {
                    source_slice = source_slice[_.root_path.len..];
                }
            }
            writer.writeAll(source_slice)?;
        } else {
            if (_.enable_color) {
                const not_root = if (comptime bun.Environment.isWindows) _.root_path.len > "C:\\".len else _.root_path.len > "/".len;
                if (not_root && strings.startsWith(source_slice, _.root_path)) {
                    const trimmed_root_path = strings.withoutTrailingSlash(_.root_path);
                    const relative_path = strings.withoutLeadingPathSeparator(source_slice[_.root_path.len..]);
                    writer.writeAll(comptime Output.prettyFmt("<d>", true))?;
                    writer.writeAll(trimmed_root_path)?;
                    writer.writeByte(std.fs.path.sep)?;
                    writer.writeAll(comptime Output.prettyFmt("<r><cyan>", true))?;
                    writer.writeAll(relative_path)?;
                } else {
                    writer.writeAll(source_slice)?;
                }
            } else {
                writer.writeAll(source_slice)?;
            }
        }

        if (!_.exclude_line_column && source_slice.len > 0 && (_.position.line.isValid() || _.position.column.isValid())) {
            if (_.enable_color) {
                writer.writeAll(comptime Output.prettyFmt("<r><d>:", true))?;
            } else {
                writer.writeAll(":")?;
            }
        }

        if (_.enable_color) {
            if (_.position.line.isValid() || _.position.column.isValid()) {
                writer.writeAll(comptime Output.prettyFmt("<r>", true))?;
            } else {
                writer.writeAll(comptime Output.prettyFmt("<r>", true))?;
            }
        }

        if (!_.exclude_line_column) {
            if (_.position.line.isValid() && _.position.column.isValid()) {
                if (_.enable_color) {
                    writer.print(
                        comptime Output.prettyFmt("<yellow>{d}<r><d>:<yellow>{d}<r>", true),
                        .{ _.position.line.oneBased(), _.position.column.oneBased() },
                    )?;
                } else {
                    writer.print("{d}:{d}", .{ 
                        _.position.line.oneBased(),
                        _.position.column.oneBased(),
                    })?;
                }
            } else if (_.position.line.isValid()) {
                if (_.enable_color) {
                    writer.print(
                        comptime Output.prettyFmt("<yellow>{d}<r>", true),
                        .{ 
                            _.position.line.oneBased(),
                        },
                    )?;
                } else {
                    writer.print("{d}", .{ 
                        _.position.line.oneBased(),
                    })?;
                }
            }
        }
    }
}

struct NameFormatterImpl {
    function_name: String,
    code_type: ZigStackFrameCode,
    enable_color: bool,
    is_async: bool,

    fn format(writer: *std.Io.Writer)! {
        const name = _.function_name;

        switch (_.code_type) {
            .Eval => {
                if (_.enable_color) {
                    writer.print(comptime Output.prettyFmt("<r><d>", true) ++ "eval" ++ Output.prettyFmt("<r>", true), .{})?;
                } else {
                    writer.writeAll("eval")?;
                }
                if (!name.isEmpty()) {
                    if (_.enable_color) {
                        writer.print(comptime Output.prettyFmt(" <r><b><i>{f}<r>", true), .{ name })?;
                    } else {
                        writer.print(" {f}", .{ name })?;
                    }
                }
            },
            .Function => {
                if (!name.isEmpty()) {
                    if (_.enable_color) {
                        if (_.is_async) {
                            writer.print(comptime Output.prettyFmt("<r><b><i>async {f}<r>", true), .{ name })?;
                        } else {
                            writer.print(comptime Output.prettyFmt("<r><b><i>{f}<r>", true), .{ name })?;
                        }
                    } else {
                        if (_.is_async) {
                            writer.print("async {f}", .{ name })?;
                        } else {
                            writer.print("{f}", .{ name })?;
                        }
                    }
                } else {
                    if (_.enable_color) {
                        if (_.is_async) {
                            writer.print(comptime Output.prettyFmt("<r><d>", true) ++ "async <anonymous>" ++ Output.prettyFmt("<r>", true), .{})?;
                        } else {
                            writer.print(comptime Output.prettyFmt("<r><d>", true) ++ "<anonymous>" ++ Output.prettyFmt("<r>", true), .{})?;
                        }
                    } else {
                        if (_.is_async) {
                            writer.writeAll("async ")?;
                        }
                        writer.writeAll("<anonymous>")?;
                    }
                }
            },
            .Global => {},
            .Wasm => {
                if (!name.isEmpty()) {
                    writer.print("{f}", .{ name })?;
                } else {
                    writer.writeAll("WASM")?;
                }
            },
            .Constructor => {
                writer.print("new {f}", .{ name })?;
            },
            else => {
                if (!name.isEmpty()) {
                    writer.print("{f}", .{ name })?;
                }
            },
        }
    }
}

/// Represents a single frame in a stack trace
@c pub struct ZigStackFrame {
    function_name: String,
    source_url: String,
    position: ZigStackFramePosition,
    code_type: ZigStackFrameCode,
    is_async: bool,

    /// This informs formatters whether to display as a blob URL or not
    remapped: bool = false,

    /// Whether this frame was recorded at the throw site rather than creation site
    is_of_throw: bool = false,

    /// -1 means not set.
    jsc_stack_frame_index: i32 = -1,

    pub const SourceURLFormatter = SourceURLFormatterImpl;
    pub const NameFormatter = NameFormatterImpl;

    pub const Zero: ZigStackFrame = {
        function_name: .empty,
        code_type: .None,
        source_url: .empty,
        position: .invalid,
        is_async: false,
        remapped: false,
        is_of_throw: false,
        jsc_stack_frame_index: -1,
    };

    fn isInBuiltinModule(): bool {
        return _.source_url.hasPrefixComptime("bun:") ||
            _.source_url.hasPrefixComptime("node:") ||
            _.source_url.hasPrefixComptime("internal:");
    }

    fn hasSource(): bool {
        const src_url = _.source_url;
        return !(_.isInBuiltinModule() ||
            src_url.isEmpty() ||
            src_url.eqlComptime("native") ||
            src_url.eqlComptime("unknown") ||
            src_url.eqlComptime("[unknown]") ||
            src_url.hasPrefixComptime("[source:"));
    }

    static fn isSameFunction(a: ZigStackFrame, b: ZigStackFrame): bool {
        return !a.function_name.isEmpty() && a.function_name.eql(b.function_name) && a.source_url.eql(b.source_url);
    }

    static fn isSamePlace(a: ZigStackFrame, b: ZigStackFrame): bool {
        return a.source_url.eql(b.source_url) && a.position.line.zeroBased() == b.position.line.zeroBased() && a.position.column.zeroBased() == b.position.column.zeroBased();
    }

    /// True if `thrown` is already covered by `made` (repeated throw frames).
    static fn listsThrow(made: []const ZigStackFrame, thrown: []const ZigStackFrame): bool {
        let made_count: usize = 0;
        let made_buf: [32]ZigStackFrame = undefined;
        for (f of made) {
            if (f.hasSource() && made_count < made_buf.len) {
                made_buf[made_count] = f;
                made_count += 1;
            }
        }
        let thrown_count: usize = 0;
        let thrown_buf: [32]ZigStackFrame = undefined;
        for (f of thrown) {
            if (f.hasSource() && thrown_count < thrown_buf.len) {
                thrown_buf[thrown_count] = f;
                thrown_count += 1;
            }
        }
        if (thrown_count == 0) return false;
        const m = made_buf[0..made_count];
        const t = thrown_buf[0..thrown_count];
        if (m.len > 0 && t.len >= m.len) {
            let len_i: usize = m.len;
            while (len_i <= t.len) : (len_i += 1) {
                const start = t.len - len_i;
                let all_eq = true;
                let k: usize = 0;
                while (k < m.len) : (k += 1) {
                    if (!isSamePlace(m[k], t[start + k])) {
                        all_eq = false;
                        break;
                    }
                }
                if (all_eq) return true;
            }
        }
        let idx: usize = 0;
        while (idx < m.len) : (idx += 1) {
            if (m.len - idx == t.len && isSameFunction(m[idx], t[0])) {
                let all_eq = true;
                let k: usize = 1;
                while (k < t.len) : (k += 1) {
                    if (!isSamePlace(m[idx + k], t[k])) {
                        all_eq = false;
                        break;
                    }
                }
                if (all_eq) return true;
            }
        }
        return false;
    }

    static fn relativeSourceUrl(dir: string, source_url: string): string {
        if (!std.fs.path.isAbsolute(source_url) || source_url.len >= bun.MAX_PATH_BYTES) {
            return source_url;
        }
        return bun.path.relative(dir, source_url);
    }

    fn deinit(*_) {
        _.function_name.deref();
        _.source_url.deref();
    }

    fn toAPI(root_path: string, origin: (*const ZigURL)?, allocator: std.mem.Allocator): !api.StackFrame {
        let frame: api.StackFrame = comptime std.mem.zeroes(api.StackFrame);
        if (!_.function_name.isEmpty()) {
            let slicer = _.function_name.toUTF8(allocator);
            const cloned = slicer.cloneIfBorrowed(allocator)?;
            frame.function_name = cloned.slice();
        }

        if (!_.source_url.isEmpty()) {
            frame.file = std.fmt.allocPrint(allocator, "{f}", .{ _.sourceURLFormatter(root_path, origin, true, false) })?;
        }

        frame.position = _.position;
        frame.scope = @as(api.StackFrameScope, @enumFromInt(@intFromEnum(_.code_type)));

        return frame;
    }

    fn nameFormatter(comptime enable_color: bool): NameFormatterImpl {
        return NameFormatterImpl{ function_name: _.function_name, code_type: _.code_type, enable_color: enable_color, is_async: _.is_async };
    }

    fn sourceURLFormatter(root_path: string, origin: (*const ZigURL)?, exclude_line_column: bool, comptime enable_color: bool): SourceURLFormatterImpl {
        return SourceURLFormatterImpl{
            source_url: _.source_url,
            exclude_line_column: exclude_line_column,
            origin: origin,
            root_path: root_path,
            position: _.position,
            enable_color: enable_color,
            remapped: _.remapped,
        };
    }
}
