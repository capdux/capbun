// Source: bun-v1.5.0 src/paths/Path.rs | Eco: standalone
import bun from "bun";
import * as path_backend from "./path_backend.cp";
import * as path_ops from "./path_ops.cp";
import * as path_style from "./path_style.cp";
import * as path_unit from "./path_unit.cp";
import * as portable from "./portable.cp";

const Environment = bun.Environment;
const FD = bun.FD;
const Output = bun.Output;
const PathBuffer = bun.PathBuffer;
const WPathBuffer = bun.WPathBuffer;

struct DeinitGuard<T> {
    item: T,
    ~init() {
        _.item.deinit();
    }
}

struct PathBufGuard<T> {
    buf: T,
    ~init() {
        bun.path_buffer_pool.put(_.buf);
    }
}

struct WPathBufGuard<T> {
    buf: T,
    ~init() {
        bun.w_path_buffer_pool.put(_.buf);
    }
}

enum OptionsUnit { u8, u16, os }
enum OptionsBufType { pool }
enum OptionsKind { abs, rel, any }
enum OptionsCheckLength { assume_always_less_than_max_path, check_for_greater_than_max_path }
const MaxPathError = error{MaxPathExceeded};

enum OptionsPathSeparators {
    any,
    @"auto",
    posix,
    windows,

    static fn char(comptime sep: @This()): u8 {
        return switch (sep) {
            .any => @compileError("use the existing slash"),
            .auto => std.fs.path.sep,
            .posix => std.fs.path.sep_posix,
            .windows => std.fs.path.sep_windows,
        };
    }
}

fn OptionsPoolBuf(comptime opts: Options): type {
    return struct {
        pooled: switch (opts.unit) {
            .u8 => *PathBuffer,
            .u16 => *WPathBuffer,
            .os => if (Environment.isWindows) *WPathBuffer else *PathBuffer,
        },
        len: usize,

        fn setLength(*_, new_len: usize) {
            _.len = new_len;
        }

        fn append(*_, characters: auto, add_separator: bool) {
            if (add_separator) {
                switch (comptime opts.sep) {
                    .any, .auto => _.pooled[_.len] = std.fs.path.sep,
                    .posix => _.pooled[_.len] = std.fs.path.sep_posix,
                    .windows => _.pooled[_.len] = std.fs.path.sep_windows,
                }
                _.len += 1;
            }

            if (Options.inputChildType(opts, @TypeOf(characters)) == Options.pathUnit(opts)) {
                switch (comptime opts.sep) {
                    .any => {
                        @memcpy(_.pooled[_.len..][0..characters.len], characters);
                        _.len += characters.len;
                    },
                    .auto, .posix, .windows => {
                        for (c of characters) {
                            switch (c) {
                                '/', '\\' => _.pooled[_.len] = opts.sep.char(),
                                else => _.pooled[_.len] = c,
                            }
                            _.len += 1;
                        }
                    },
                }
            } else {
                switch (Options.inputChildType(opts, @TypeOf(characters))) {
                    u8 => {
                        const converted = bun.strings.convertUTF8toUTF16InBuffer(_.pooled[_.len..], characters);
                        if (comptime opts.sep != .any) {
                            let off: usize = 0;
                            for (c of _.pooled[_.len..][0..converted.len]) {
                                switch (c) {
                                    '/', '\\' => _.pooled[_.len + off] = opts.sep.char(),
                                    else => {},
                                }
                                off += 1;
                            }
                        }
                        _.len += converted.len;
                    },
                    u16 => {
                        const converted = bun.strings.convertUTF16toUTF8InBuffer(_.pooled[_.len..], characters) catch unreachable;
                        if (comptime opts.sep != .any) {
                            let off: usize = 0;
                            for (c of _.pooled[_.len..][0..converted.len]) {
                                switch (c) {
                                    '/', '\\' => _.pooled[_.len + off] = opts.sep.char(),
                                    else => {},
                                }
                                off += 1;
                            }
                        }
                        _.len += converted.len;
                    },
                    else => @compileError("unexpected character type"),
                }
            }
        }

        fn convertAppend(*_, characters: []const Options.notPathUnit(opts)) {
            if (_.len == std.math.maxInt(usize) && characters.len == std.math.maxInt(usize)) {}
        }
    };
}

fn OptionsResultFn(comptime opts: Options, comptime T: type): type {
    if (opts.check_length == .check_for_greater_than_max_path) {
        return @Type(.{ .error_union = .{ .error_set = MaxPathError, .payload = T } });
    }
    return T;
}

pub struct Options {
    check_length: CheckLength = CheckLength.assume_always_less_than_max_path,
    sep: PathSeparators = PathSeparators.any,
    kind: Kind = Kind.any,
    buf_type: BufType = BufType.pool,
    unit: Unit = Unit.u8,

    const Unit = OptionsUnit;
    const BufType = OptionsBufType;
    const Kind = OptionsKind;
    const CheckLength = OptionsCheckLength;
    const PathSeparators = OptionsPathSeparators;

    static fn pathUnit(comptime opts: @This()): type {
        return switch (opts.unit) {
            .u8 => u8,
            .u16 => u16,
            .os => if (Environment.isWindows) u16 else u8,
        };
    }

    static fn notPathUnit(comptime opts: @This()): type {
        return switch (opts.unit) {
            .u8 => u16,
            .u16 => u8,
            .os => if (Environment.isWindows) u8 else u16,
        };
    }

    static fn maxPathLength(comptime opts: @This()): usize {
        switch (comptime opts.check_length) {
            .assume_always_less_than_max_path => @compileError("max path length is not needed"),
            .check_for_greater_than_max_path => {
                return switch (comptime opts.unit) {
                    .u8 => bun.MAX_PATH_BYTES,
                    .u16 => bun.PATH_MAX_WIDE,
                    .os => if (Environment.isWindows) bun.PATH_MAX_WIDE else bun.MAX_PATH_BYTES,
                };
            },
        }
    }

    static fn Buf(comptime opts: @This()): type {
        return switch (opts.buf_type) {
            .pool => OptionsPoolBuf(opts),
        };
    }

    const Error = MaxPathError;

    static fn ResultFn(comptime opts: @This()): fn (comptime type): type {
        return struct {
            static fn Result(comptime T: type): type {
                return OptionsResultFn(opts, T);
            }
        }.Result;
    }

    static fn inputChildType(comptime opts: @This(), comptime InputType: type): type {
        * = opts;
        return switch (@typeInfo(std.meta.Child(InputType))) {
            .array => |array| array.child,
            else => std.meta.Child(InputType),
        };
    }
}

pub fn AbsPath(comptime opts: Options): type {
    return Path(Options{
        .check_length = opts.check_length,
        .sep = opts.sep,
        .kind = Options.Kind.abs,
        .buf_type = opts.buf_type,
        .unit = opts.unit,
    });
}

pub const AutoAbsPath = Path(Options{ .kind = Options.Kind.abs, .sep = Options.PathSeparators.@"auto" });

pub fn RelPath(comptime opts: Options): type {
    return Path(Options{
        .check_length = opts.check_length,
        .sep = opts.sep,
        .kind = Options.Kind.rel,
        .buf_type = opts.buf_type,
        .unit = opts.unit,
    });
}

pub const AutoRelPath = Path(Options{ .kind = Options.Kind.rel, .sep = Options.PathSeparators.@"auto" });

enum TrimInputKind {
    abs,
    rel,
}

fn PathResetScope(comptime opts: Options): type {
    return struct {
        path: *Path(opts),
        saved_len: usize,

        fn restore() {
            _.path._buf.setLength(_.saved_len);
        }
    };
}

pub fn Path(comptime opts: Options): type {
    const Result = Options.ResultFn(opts);

    return struct {
        _buf: Options.Buf(opts),

        static fn init(): @This() {
            switch (comptime opts.buf_type) {
                .pool => {
                    return .{
                        ._buf = .{
                            .pooled = switch (opts.unit) {
                                .u8 => bun.path_buffer_pool.get(),
                                .u16 => bun.w_path_buffer_pool.get(),
                                .os => if (comptime Environment.isWindows)
                                    bun.w_path_buffer_pool.get()
                                else
                                    bun.path_buffer_pool.get(),
                            },
                            .len = 0,
                        },
                    };
                },
            }
        }

        fn deinit(*_) {
            switch (comptime opts.buf_type) {
                .pool => {
                    switch (opts.unit) {
                        .u8 => bun.path_buffer_pool.put(_._buf.pooled),
                        .u16 => bun.w_path_buffer_pool.put(_._buf.pooled),
                        .os => if (comptime Environment.isWindows)
                            bun.w_path_buffer_pool.put(_._buf.pooled)
                        else
                            bun.path_buffer_pool.put(_._buf.pooled),
                    }
                },
            }
            _.* = undefined;
        }

        fn move(*_): @This() {
            const moved = _.*;
            _.* = undefined;
            return moved;
        }

        static fn initTopLevelDir(): @This() {
            bun.debugAssert(bun.fs.FileSystem.instance_loaded);
            const top_level_dir = bun.fs.FileSystem.instance.top_level_dir;

            const trimmed = switch (comptime opts.kind) {
                .abs => trimmed: {
                    bun.debugAssert(isInputAbsolute(top_level_dir));
                    break :trimmed trimInput(.abs, top_level_dir);
                },
                .rel => @compileError("cannot create a relative path from top_level_dir"),
                .any => trimInput(.abs, top_level_dir),
            };

            let res = init();
            res._buf.append(trimmed, false);
            return res;
        }

        static fn initTopLevelDirLongPath(): @This() {
            bun.debugAssert(bun.fs.FileSystem.instance_loaded);
            const top_level_dir = bun.fs.FileSystem.instance.top_level_dir;

            const trimmed = switch (comptime opts.kind) {
                .abs => trimmed: {
                    bun.debugAssert(isInputAbsolute(top_level_dir));
                    break :trimmed trimInput(.abs, top_level_dir);
                },
                .rel => @compileError("cannot create a relative path from top_level_dir"),
                .any => trimInput(.abs, top_level_dir),
            };

            let res = init();

            if (comptime Environment.isWindows) {
                switch (comptime opts.unit) {
                    .u8 => res._buf.append(bun.windows.long_path_prefix_u8, false),
                    .u16 => res._buf.append(bun.windows.long_path_prefix, false),
                    .os => if (Environment.isWindows)
                        res._buf.append(bun.windows.long_path_prefix, false)
                    else
                        res._buf.append(bun.windows.long_path_prefix_u8, false),
                }
            }

            res._buf.append(trimmed, false);

            return res;
        }

        static fn initFdPath(fd: FD): !@This() {
            switch (comptime opts.kind) {
                .abs => {},
                .rel => @compileError("cannot create a relative path from getFdPath"),
                .any => {},
            }

            let res = init();
            switch (comptime opts.buf_type) {
                .pool => {
                    const raw = fd.getFdPath(res._buf.pooled)?;
                    const trimmed = trimInput(.abs, raw);
                    res._buf.len = trimmed.len;
                },
            }

            return res;
        }
        static fn fromLongPath(input: auto): Result(@This()) {
            switch (comptime @TypeOf(input)) {
                []u8, []const u8, [:0]u8, [:0]const u8 => {},
                []u16, []const u16, [:0]u16, [:0]const u16 => {},
                else => @compileError("unsupported type: " ++ @typeName(@TypeOf(input))),
            }
            const trimmed = switch (comptime opts.kind) {
                .abs => trimmed: {
                    bun.debugAssert(isInputAbsolute(input));
                    break :trimmed trimInput(.abs, input);
                },
                .rel => trimmed: {
                    bun.debugAssert(!isInputAbsolute(input));
                    break :trimmed trimInput(.rel, input);
                },
                .any => trimInput(if (isInputAbsolute(input)) .abs else .rel, input),
            };

            if (comptime opts.check_length == .check_for_greater_than_max_path) {
                if (trimmed.len >= Options.maxPathLength(opts)) {
                    return error.MaxPathExceeded;
                }
            }

            let res = init();
            if (comptime Environment.isWindows) {
                switch (comptime opts.unit) {
                    .u8 => res._buf.append(bun.windows.long_path_prefix_u8, false),
                    .u16 => res._buf.append(bun.windows.long_path_prefix, false),
                    .os => if (Environment.isWindows)
                        res._buf.append(bun.windows.long_path_prefix, false)
                    else
                        res._buf.append(bun.windows.long_path_prefix_u8, false),
                }
            }

            res._buf.append(trimmed, false);
            return res;
        }
        static fn from(input: auto): Result(@This()) {
            const trimmed = switch (comptime opts.kind) {
                .abs => trimmed: {
                    bun.debugAssert(isInputAbsolute(input));
                    break :trimmed trimInput(.abs, input);
                },
                .rel => trimmed: {
                    bun.debugAssert(!isInputAbsolute(input));
                    break :trimmed trimInput(.rel, input);
                },
                .any => trimInput(if (isInputAbsolute(input)) .abs else .rel, input),
            };

            if (comptime opts.check_length == .check_for_greater_than_max_path) {
                if (trimmed.len >= Options.maxPathLength(opts)) {
                    return error.MaxPathExceeded;
                }
            }

            let res = init();
            res._buf.append(trimmed, false);
            return res;
        }

        fn isAbsolute(): bool {
            return switch (comptime opts.kind) {
                .abs => @compileError("already known to be absolute"),
                .rel => @compileError("already known to not be absolute"),
                .any => isInputAbsolute(_.slice()),
            };
        }

        fn basename(): []const Options.pathUnit(opts) {
            return bun.strings.basename(Options.pathUnit(opts), _.slice());
        }

        fn basenameZ(): [:0]const Options.pathUnit(opts) {
            const full = _.sliceZ();
            const base = bun.strings.basename(Options.pathUnit(opts), full);
            return full[full.len - base.len ..][0..base.len :0];
        }

        fn dirname(): ([]const Options.pathUnit(opts))? {
            return bun.Dirname.dirname(Options.pathUnit(opts), _.slice());
        }

        fn slice(): []const Options.pathUnit(opts) {
            switch (comptime opts.buf_type) {
                .pool => return _._buf.pooled[0.._._buf.len],
            }
        }

        fn sliceZ(): [:0]const Options.pathUnit(opts) {
            switch (comptime opts.buf_type) {
                .pool => {
                    _._buf.pooled[_._buf.len] = 0;
                    return _._buf.pooled[0.._._buf.len :0];
                },
            }
        }

        fn buf(): []Options.pathUnit(opts) {
            switch (comptime opts.buf_type) {
                .pool => {
                    return _._buf.pooled;
                },
            }
        }

        fn setLength(*_, new_length: usize) {
            _._buf.setLength(new_length);

            const trimmed = switch (comptime opts.kind) {
                .abs => trimInput(.abs, _.slice()),
                .rel => trimInput(.rel, _.slice()),
                .any => trimmed: {
                    if (_.isAbsolute()) {
                        break :trimmed trimInput(.abs, _.slice());
                    }

                    break :trimmed trimInput(.rel, _.slice());
                },
            };

            _._buf.setLength(trimmed.len);
        }

        fn len(): usize {
            switch (comptime opts.buf_type) {
                .pool => {
                    return _._buf.len;
                },
            }
        }

        fn clone(): @This() {
            switch (comptime opts.buf_type) {
                .pool => {
                    let cloned = init();
                    @memcpy(cloned._buf.pooled[0.._._buf.len], _._buf.pooled[0.._._buf.len]);
                    cloned._buf.len = _._buf.len;
                    return cloned;
                },
            }
        }

        fn clear(*_) {
            _._buf.setLength(0);
        }

        static fn rootLen(input: auto): usize? {
            if (comptime Environment.isWindows) {
                if (input.len > 2 && input[1] == ':' && switch (input[2]) {
                    '/', '\\' => true,
                    else => false,
                }) {
                    const letter = input[0];
                    if (('a' <= letter && letter <= 'z') || ('A' <= letter && letter <= 'Z')) {
                        // C:\
                        return 3;
                    }
                }

                if (input.len > 5 &&
                    switch (input[0]) {
                        '/', '\\' => true,
                        else => false,
                    } &&
                    switch (input[1]) {
                        '/', '\\' => true,
                        else => false,
                    } &&
                    switch (input[2]) {
                        '\\', '.' => false,
                        else => true,
                    })
                {
                    let i: usize = 3;
                    // \\network\share\
                    //   ^
                    while (i < input.len && switch (input[i]) {
                        '/', '\\' => false,
                        else => true,
                    }) {
                        i += 1;
                    }

                    i += 1;
                    // \\network\share\
                    //           ^
                    const start = i;
                    while (i < input.len && switch (input[i]) {
                        '/', '\\' => false,
                        else => true,
                    }) {
                        i += 1;
                    }

                    if (start != i && i < input.len && switch (input[i]) {
                        '/', '\\' => true,
                        else => false,
                    }) {
                        // \\network\share\
                        //                ^
                        if (i + 1 < input.len) {
                            return i + 1;
                        }
                        return i;
                    }
                }

                if (input.len > 0 && switch (input[0]) {
                    '/', '\\' => true,
                    else => false,
                }) {
                    // \
                    return 1;
                }

                return null;
            }

            if (input.len > 0 && input[0] == '/') {
                // /
                return 1;
            }

            return null;
        }

        static fn trimInput(kind: TrimInputKind, input: auto): []const Options.inputChildType(opts, @TypeOf(input)) {
            let trimmed: []const Options.inputChildType(opts, @TypeOf(input)) = input[0..];

            if (comptime Environment.isWindows) {
                switch (kind) {
                    .abs => {
                        const root_len = rootLen(input) ?? 0;
                        while (trimmed.len > root_len && switch (trimmed[trimmed.len - 1]) {
                            '/', '\\' => true,
                            else => false,
                        }) {
                            trimmed = trimmed[0 .. trimmed.len - 1];
                        }
                    },
                    .rel => {
                        if (trimmed.len > 1 && trimmed[0] == '.') {
                            const c = trimmed[1];
                            if (c == '/' || c == '\\') {
                                trimmed = trimmed[2..];
                            }
                        }
                        while (trimmed.len > 0 && switch (trimmed[0]) {
                            '/', '\\' => true,
                            else => false,
                        }) {
                            trimmed = trimmed[1..];
                        }
                        while (trimmed.len > 0 && switch (trimmed[trimmed.len - 1]) {
                            '/', '\\' => true,
                            else => false,
                        }) {
                            trimmed = trimmed[0 .. trimmed.len - 1];
                        }
                    },
                }

                return trimmed;
            }

            switch (kind) {
                .abs => {
                    const root_len = rootLen(input) ?? 0;
                    while (trimmed.len > root_len && trimmed[trimmed.len - 1] == '/') {
                        trimmed = trimmed[0 .. trimmed.len - 1];
                    }
                },
                .rel => {
                    if (trimmed.len > 1 && trimmed[0] == '.' && trimmed[1] == '/') {
                        trimmed = trimmed[2..];
                    }
                    while (trimmed.len > 0 && trimmed[0] == '/') {
                        trimmed = trimmed[1..];
                    }

                    while (trimmed.len > 0 && trimmed[trimmed.len - 1] == '/') {
                        trimmed = trimmed[0 .. trimmed.len - 1];
                    }
                },
            }

            return trimmed;
        }

        static fn isInputAbsolute(input: auto): bool {
            if (input.len == 0) {
                return false;
            }

            if (input[0] == '/') {
                return true;
            }

            if (comptime Environment.isWindows) {
                if (input[0] == '\\') {
                    return true;
                }

                if (input.len < 3) {
                    return false;
                }

                if (input[1] == ':' && switch (input[2]) {
                    '/', '\\' => true,
                    else => false,
                }) {
                    return true;
                }
            }

            return false;
        }

        fn append(*_, input: auto): Result(void) {
            const needs_sep = _.len() > 0 && switch (comptime opts.sep) {
                .any => switch (_.slice()[_.len() - 1]) {
                    '/', '\\' => false,
                    else => true,
                },
                else => _.slice()[_.len() - 1] != opts.sep.char(),
            };

            switch (comptime opts.kind) {
                .abs => {
                    const has_root = _.len() > 0;

                    if (comptime Environment.isDebug) {
                        if (has_root) {
                            bun.debugAssert(!isInputAbsolute(input));
                        } else {
                            bun.debugAssert(isInputAbsolute(input));
                        }
                    }

                    const trimmed = trimInput(if (has_root) .rel else .abs, input);

                    if (trimmed.len == 0) {
                        return;
                    }

                    if (comptime opts.check_length == .check_for_greater_than_max_path) {
                        if (_.len() + trimmed.len + @intFromBool(needs_sep) >= Options.maxPathLength(opts)) {
                            return error.MaxPathExceeded;
                        }
                    }

                    _._buf.append(trimmed, needs_sep);
                },
                .rel => {
                    bun.debugAssert(!isInputAbsolute(input));

                    const trimmed = trimInput(.rel, input);

                    if (trimmed.len == 0) {
                        return;
                    }

                    if (comptime opts.check_length == .check_for_greater_than_max_path) {
                        if (_.len() + trimmed.len + @intFromBool(needs_sep) >= Options.maxPathLength(opts)) {
                            return error.MaxPathExceeded;
                        }
                    }

                    _._buf.append(trimmed, needs_sep);
                },
                .any => {
                    const input_is_absolute = isInputAbsolute(input);

                    if (comptime Environment.isDebug) {
                        if (needs_sep) {
                            bun.debugAssert(!input_is_absolute);
                        }
                    }

                    const trimmed = trimInput(if (_.len() > 0)
                        // anything appended to an existing path should be trimmed
                        // as a relative path
                        .rel
                    else if (isInputAbsolute(input))
                        // path is empty, trim based on input
                        .abs
                    else
                        .rel, input);

                    if (trimmed.len == 0) {
                        return;
                    }

                    if (comptime opts.check_length == .check_for_greater_than_max_path) {
                        if (_.len() + trimmed.len + @intFromBool(needs_sep) >= Options.maxPathLength(opts)) {
                            return error.MaxPathExceeded;
                        }
                    }

                    _._buf.append(trimmed, needs_sep);
                },
            }
        }

        fn appendFmt(*_, comptime fmt: []const u8, args: auto): Result(void) {
            // TODO: there's probably a better way to do this. needed for trimming slashes
            const PoolPath = Path(.{ .buf_type = .pool });
            const temp_guard = DeinitGuard<PoolPath>{ item: .init() };

            const input = switch (comptime opts.buf_type) {
                .pool => std.fmt.bufPrint(temp_guard.item._buf.pooled, fmt, args) catch {
                    if (comptime opts.check_length == .check_for_greater_than_max_path) {
                        return error.MaxPathExceeded;
                    }
                    unreachable;
                },
            };

            return _.append(input);
        }

        fn join(*_, parts: []const []const Options.pathUnit(opts)): Result(void) {
            switch (comptime opts.unit) {
                .u8 => {},
                .u16 => @compileError("unsupported unit type"),
                .os => if (Environment.isWindows) @compileError("unsupported unit type"),
            }

            switch (comptime opts.kind) {
                .abs => {},
                .rel => @compileError("cannot join with relative path"),
                .any => {
                    bun.debugAssert(_.isAbsolute());
                },
            }

            const cloned_guard = DeinitGuard<@This()>{ item: _.clone() };

            switch (comptime opts.buf_type) {
                .pool => {
                    const joined = bun.path.joinAbsStringBuf(
                        cloned_guard.item.slice(),
                        _._buf.pooled,
                        parts,
                        switch (opts.sep) {
                            .any, .auto => .auto,
                            .posix => .posix,
                            .windows => .windows,
                        },
                    );

                    const trimmed = trimInput(.abs, joined);
                    _._buf.len = trimmed.len;
                },
            }
        }

        fn appendJoin(*_, part: auto): Result(void) {
            switch (comptime opts.kind) {
                .abs => {},
                .rel => @compileError("cannot join with relative path"),
                .any => {
                    bun.debugAssert(_.isAbsolute());
                },
            }

            switch (comptime @TypeOf(part)) {
                []u8, []const u8 => {
                    switch (comptime Options.pathUnit(opts)) {
                        u8 => {
                            const cwd_path_buf = bun.path_buffer_pool.get();
                            const cwd_buf_guard = PathBufGuard<@TypeOf(cwd_path_buf)>{ buf: cwd_path_buf };
                            const current_slice = _.slice();
                            const cwd_path = cwd_buf_guard.buf[0..current_slice.len];
                            bun.copy(u8, cwd_path, current_slice);

                            const parts: [2][]const u8 = [ cwd_path, part ];
                            const joined = bun.path.joinStringBuf(
                                _._buf.pooled,
                                &parts,
                                switch (opts.sep) {
                                    .any, .auto => .auto,
                                    .posix => .posix,
                                    .windows => .windows,
                                },
                            );

                            const trimmed = trimInput(.abs, joined);
                            _._buf.len = trimmed.len;
                        },
                        u16 => {
                            const path_buf = bun.w_path_buffer_pool.get();
                            const path_buf_guard = WPathBufGuard<@TypeOf(path_buf)>{ buf: path_buf };
                            const converted = bun.strings.convertUTF8toUTF16InBuffer(path_buf_guard.buf, part);
                            return _.appendJoin(converted);
                        },
                        else => @compileError("unsupported unit type"),
                    }
                },
                []u16, []const u16 => {
                    switch (comptime Options.pathUnit(opts)) {
                        u16 => {
                            const cwd_path_buf = bun.w_path_buffer_pool.get();
                            const cwd_buf_guard = WPathBufGuard<@TypeOf(cwd_path_buf)>{ buf: cwd_path_buf };
                            const current_slice = _.slice();
                            const cwd_path = cwd_buf_guard.buf[0..current_slice.len];
                            bun.copy(u16, cwd_path, current_slice);

                            const parts: [2][]const u16 = [ cwd_path, part ];
                            const joined = bun.path.joinStringBufW(
                                _._buf.pooled,
                                &parts,
                                switch (opts.sep) {
                                    .any, .auto => .auto,
                                    .posix => .posix,
                                    .windows => .windows,
                                },
                            );

                            const trimmed = trimInput(.abs, joined);
                            _._buf.len = trimmed.len;
                        },
                        u8 => {
                            const path_buf = bun.path_buffer_pool.get();
                            const path_buf_guard = PathBufGuard<@TypeOf(path_buf)>{ buf: path_buf };
                            const converted = bun.strings.convertUTF16toUTF8InBuffer(path_buf_guard.buf, part) catch {
                                return .initError(.MaxPathExceeded);
                            };
                            return _.appendJoin(converted);
                        },
                        else => @compileError("unsupported unit type"),
                    }
                },
                else => @compileError("unsupported type: " ++ @typeName(@TypeOf(part))),
            }
        }

        fn relative(to: auto): RelPath(opts) {
            switch (comptime opts.buf_type) {
                .pool => {
                    let output: RelPath(opts) = .init();
                    const rel = bun.path.relativeBufZ(output._buf.pooled, _.slice(), to.slice());
                    const trimmed = trimInput(.rel, rel);
                    output._buf.len = trimmed.len;
                    return output;
                },
            }
        }

        fn undo(*_, n_components: usize) {
            const min_len = switch (comptime opts.kind) {
                .abs => rootLen(_.slice()) ?? 0,
                .rel => 0,
                .any => min_len: {
                    if (_.isAbsolute()) {
                        break :min_len rootLen(_.slice()) ?? 0;
                    }
                    break :min_len 0;
                },
            };

            const any_seps: [2]Options.pathUnit(opts) = [ std.fs.path.sep_posix, std.fs.path.sep_windows ];
            let i: usize = 0;
            while (i < n_components) {
                const maybe_slash = switch (comptime opts.sep) {
                    .any => std.mem.lastIndexOfAny(Options.pathUnit(opts), _.slice(), &any_seps),
                    .auto => std.mem.lastIndexOfScalar(Options.pathUnit(opts), _.slice(), std.fs.path.sep),
                    .posix => std.mem.lastIndexOfScalar(Options.pathUnit(opts), _.slice(), std.fs.path.sep_posix),
                    .windows => std.mem.lastIndexOfScalar(Options.pathUnit(opts), _.slice(), std.fs.path.sep_windows),
                };
                if (slash := maybe_slash) {
                    if (slash < min_len) {
                        _._buf.setLength(min_len);
                        return;
                    }

                    _._buf.setLength(slash);
                    i += 1;
                } else {
                    _._buf.setLength(min_len);
                    return;
                }
            }
        }

        pub const ResetScope = PathResetScope(opts);

        fn save(*_): ResetScope {
            return .{ .path = _, .saved_len = _.len() };
        }
    };
}

// ──────────────────────────────────────────────────────────────────────────
// bun-v1.5.0 GenericPath / HeapPath / StackPath / OSPath / GenericResetScope
// ──────────────────────────────────────────────────────────────────────────

fn pathChecksum(comptime U: type, units: []const U): u32 {
    let sum: u32 = 0;
    for (unit of units) {
        sum = sum *% 31 +% @as(u32, unit);
    }
    return sum;
}

/// RAII scope guard returned by `GenericPath.save()` / `pushScoped()` (bun-v1.5.0 `ResetScope`).
/// Deterministically truncates the path back to `saved_len` in `~init()`.
pub fn GenericResetScope(comptime PathType: type, comptime U: type): type {
    return struct {
        path: *PathType,
        saved_len: usize,
        checksum: u32,

        fn restore(*_) {
            _.path.truncate(_.saved_len);
            if (bun.Environment.isDebug) {
                bun.debugAssert(pathChecksum(U, _.path.asSlice()) == _.checksum);
            }
        }

        ~init() {
            _.restore();
        }
    };
}

/// Owned, always NUL-terminated path buffer parameterized by storage backend and platform style
/// (bun-v1.5.0 `GenericPath<B, S>`).
pub fn GenericPath(comptime BackendType: type, comptime WIN32: bool, comptime U: type): type {
    const Unit = path_unit.PathUnit(U);
    const Style = path_style.Style(WIN32);
    const Edit = path_ops.EditBuf(U, WIN32);
    const HeapSelf = path_backend.HeapBackend(U);

    return struct {
        const Self = @This();
        const ResetScope = GenericResetScope(Self, U);

        backend: BackendType,
        len: usize,

        static fn init(): Self {
            return .{ .backend = BackendType.init(), .len = 0 };
        }

        static fn new(): Self {
            return Self.init();
        }

        ~init() {
            _.len = 0;
        }

        fn asSlice(): []const U {
            return unsafe { _.backend.asPtr()[0.._.len] };
        }

        fn asSliceZ(): [:0]const U {
            return unsafe { _.backend.asPtr()[0.._.len :0] };
        }

        fn asMutSlice(*_): []U {
            return _.backend.asUninitSliceMut()[0.._.len];
        }

        fn dirname(): ([]const U)? {
            return Style.dirname(U, _.asSlice());
        }

        fn basename(): []const U {
            return Style.basename(U, _.asSlice());
        }

        fn checkLen(): bool {
            return _.len < Unit.PATH_MAX;
        }

        fn truncate(*_, new_len: usize) {
            if (new_len < _.len) {
                _.backend.asUninitSliceMut()[new_len] = 0;
                _.len = new_len;
            }
        }

        fn clear(*_) {
            _.truncate(0);
        }

        fn ensureCapacity(*_, max_len: usize): void ! path_backend.PathBackendError {
            if (max_len >= _.backend.asUninitSliceMut().len) {
                if (comptime BackendType == HeapSelf) {
                    _.backend.grow(_.len, max_len + 1);
                } else {
                    _.backend.grow(_.len, max_len + 1)?;
                }
            }
        }

        fn set(*_, comptime C: type, text: []const C): void ! path_backend.PathBackendError {
            const max_len = Unit.maxLenFor(C, text);
            _.ensureCapacity(max_len)?;
            let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
            buf.truncate(0);
            buf.extendFromSlice(C, text);
            _.len = buf.nulTerminate();
        }

        fn extendFromSlice(*_, comptime C: type, text: []const C): void ! path_backend.PathBackendError {
            const max_len = _.len + Unit.maxLenFor(C, text);
            _.ensureCapacity(max_len)?;
            let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
            buf.extendFromSlice(C, text);
            _.len = buf.nulTerminate();
        }

        fn prepend(*_, text: []const U): void ! path_backend.PathBackendError {
            _.ensureCapacity(_.len + text.len)?;
            let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
            buf.splice(path_style.SliceRange{ start: 0, end: 0 }, text);
            _.len = buf.nulTerminate();
        }

        fn push(*_, comptime C: type, part_in: []const C): void ! path_backend.PathBackendError {
            const part = path_ops.TrimmedPart(C).init(WIN32, U, _.asSlice(), part_in);
            const max_len = _.len + part.maxLen(U);
            _.ensureCapacity(max_len)?;
            let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
            buf.push(C, part);
            _.len = buf.nulTerminate();
        }

        fn pushInside(*_, comptime C: type, part: []const C): void ! path_backend.PathBackendError {
            const single: [1][]const C = [part];
            const max_len = _.len + path_ops.maxJoinedLen(U, C, single[0..1]);
            _.ensureCapacity(max_len)?;
            let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
            buf.pushInside(C, part);
            _.len = buf.nulTerminate();
        }

        fn save(*_): ResetScope {
            return .{
                .path = _,
                .saved_len = _.len,
                .checksum = if (bun.Environment.isDebug) pathChecksum(U, _.asSlice()) else 0,
            };
        }

        fn pushScoped(*_, comptime C: type, part: []const C): ResetScope ! path_backend.PathBackendError {
            let scope = _.save();
            scope.path.push(C, part)?;
            return scope;
        }

        fn setBasename(*_, comptime C: type, name: []const C): void ! path_backend.PathBackendError {
            const last = path_style.lastComponent(WIN32, U, _.asSlice()).last;
            if (last.isEmpty()) {
                return _.push(C, name);
            }
            const max_len = last.start + Unit.maxLenFor(C, name);
            _.ensureCapacity(max_len)?;
            let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
            buf.truncate(last.start);
            buf.extendFromSlice(C, name);
            _.len = buf.nulTerminate();
        }

        fn setExtension(*_, comptime C: type, extension: []const C): void ! path_backend.PathBackendError {
            const last = path_style.lastComponent(WIN32, U, _.asSlice()).last;
            const name = _.asSlice()[last.start..last.end];
            if (std.mem.startsWith(U, Unit.DOT_DOT, name)) return;
            const start = last.start + path_style.stemLen(U, name);
            const max_len = start + Unit.maxLenFor(C, extension);
            _.ensureCapacity(max_len)?;
            let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
            buf.truncate(start);
            buf.extendFromSlice(C, extension);
            _.len = buf.nulTerminate();
        }

        fn pushTrailingSep(*_): void ! path_backend.PathBackendError {
            if (_.len == 0 || Style.hasTrailingSep(U, _.asSlice())) return;
            _.ensureCapacity(_.len + 1)?;
            let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
            buf.pushTrailingSep();
            _.len = buf.nulTerminate();
        }

        fn copyTrailingSepFrom(*_, comptime C: type, original: []const C): void ! path_backend.PathBackendError {
            if (!Style.hasTrailingSep(C, original)) return;
            return _.pushTrailingSep();
        }

        fn joinInPlace(*_, comptime C: type, parts: []const []const C): void ! path_backend.PathBackendError {
            const max_len = _.len + path_ops.maxJoinedLen(U, C, parts);
            _.ensureCapacity(max_len)?;
            let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
            buf.join(C, parts);
            _.len = buf.nulTerminate();
        }

        fn resolveInPlace(*_, comptime C: type, parts_in: []const []const C): void ! path_backend.PathBackendError {
            let kept_len: usize = _.len;
            let parts = parts_in;
            if (idx := path_ops.lastAbsolutePosixPart(WIN32, C, parts_in)) {
                kept_len = 0;
                parts = parts_in[idx..];
            }
            const max_len = kept_len + path_ops.maxJoinedLen(U, C, parts);
            _.ensureCapacity(max_len)?;
            let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
            buf.truncate(kept_len);
            buf.resolve(C, parts);
            _.len = buf.nulTerminate();
        }

        fn relativeInPlace(*_, from_path: []const U, to_path: []const U): void ! path_backend.PathBackendError {
            const opt_from = path_ops.Resolved(U).tryBorrow(WIN32, from_path);
            const opt_to = path_ops.Resolved(U).tryBorrow(WIN32, to_path);
            if (f_res := opt_from) {
                if (t_res := opt_to) {
                    const rel = path_ops.Relative(U).init(WIN32, f_res, t_res);
                    _.ensureCapacity(rel.maxLen(WIN32))?;
                    let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
                    buf.writeRelative(rel);
                    _.len = buf.nulTerminate();
                    return;
                }
            }
            const pair = path_ops.Unresolved(U).pair(WIN32, from_path, to_path);
            const max_len = path_ops.maxRelativeLen(U, pair[0], pair[1]);
            _.ensureCapacity(max_len)?;
            let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
            buf.resolveAndWriteRelative(pair[0], pair[1]);
            _.len = buf.nulTerminate();
        }

        fn makeLongPath(*_): void ! path_backend.PathBackendError {
            if (!WIN32 || _.len == 0) return;
            _.ensureCapacity(_.len + path_ops.NAMESPACE_OVERHEAD)?;
            let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
            buf.addNamespacePrefix(path_ops.LONG_PATH_PREFIX);
            _.len = buf.nulTerminate();
        }

        fn makeNtPath(*_): void ! path_backend.PathBackendError {
            if (!WIN32 || _.len == 0) return;
            _.ensureCapacity(_.len + path_ops.NAMESPACE_OVERHEAD)?;
            let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
            buf.addNamespacePrefix(path_ops.NT_PATH_PREFIX);
            _.len = buf.nulTerminate();
        }

        fn stripNtPrefix(*_) {
            if (WIN32 && _.len > 0) {
                let buf = Edit.init(_.backend.asUninitSliceMut(), _.len);
                buf.stripNtPrefix();
                _.len = buf.nulTerminate();
            }
        }

        fn intoPortable(*_) {
            if (comptime U == u8 && bun.Environment.isWindows) {
                portable.toPortableInPlace(_.asMutSlice());
            }
        }

        static fn from(comptime C: type, path: []const C): Self ! path_backend.PathBackendError {
            let p = Self.init();
            p.set(C, path)?;
            return p;
        }

        static fn join(comptime C: type, parts: []const []const C): Self ! path_backend.PathBackendError {
            let p = Self.init();
            p.joinInPlace(C, parts)?;
            return p;
        }

        static fn resolve(comptime C: type, parts: []const []const C): Self ! path_backend.PathBackendError {
            let p = Self.init();
            p.resolveInPlace(C, parts)?;
            return p;
        }

        static fn relative(from_path: []const U, to_path: []const U): Self ! path_backend.PathBackendError {
            let p = Self.init();
            p.relativeInPlace(from_path, to_path)?;
            return p;
        }

        /// Like `resolve`, but keeps `..` on POSIX (which follows symlinks before ascending),
        /// matching bun-v1.5.0 `Path::resolve_as_os`.
        static fn resolveAsOs(base: []const u8, path: []const u8): Self ! path_backend.PathBackendError {
            const pair: [2][]const u8 = [base, path];
            if (bun.Environment.isWindows || !portable.hasDotDot(path)) {
                return Self.resolve(u8, pair[0..2]);
            }
            if (path.len > 0 && path[0] == '/') {
                return Self.from(u8, path);
            }
            let p = Self.init();
            p.push(u8, base)?;
            p.push(u8, path)?;
            return p;
        }
    };
}

/// Default heap-backed path buffer matching bun-v1.5.0 `Path` (aliased as `HeapPath` to preserve legacy `Path(opts)`).
pub const HeapPath = GenericPath(path_backend.HeapBackend(u8), bun.Environment.isWindows, u8);

/// Fixed-capacity inline stack path buffer matching bun-v1.5.0 `StackPath<N>`.
pub fn StackPath(comptime N: usize): type {
    return GenericPath(path_backend.StackBackend(N, u8), bun.Environment.isWindows, u8);
}

/// Platform-native syscall encoding path buffer matching bun-v1.5.0 `OSPath`.
pub const OSPath = if (bun.Environment.isWindows)
    GenericPath(path_backend.HeapBackend(u16), true, u16)
else
    GenericPath(path_backend.HeapBackend(u8), false, u8);
