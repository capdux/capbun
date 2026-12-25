// Source: bun-v1.5.0 src/sys/windows_format/command_line.rs | Eco: standalone
//! Program lookup and command lines for `CreateProcessW`. Strings are not NUL-terminated.

const BACKSLASH: u16 = '\\';
const COLON: u16 = ':';
const DOT: u16 = '.';
const QUOTE: u16 = '"';
const SPACE: u16 = ' ';
const PERCENT: u16 = '%';
const EQUALS: u16 = '=';
const SEMICOLON: u16 = ';';

const CMD_PREFIX: [29]u16 = [
    'c', 'm', 'd', '.', 'e', 'x', 'e', ' ', '/', 'd', ' ', '/', 'e', ':', 'O', 'N',
    ' ', '/', 'v', ':', 'O', 'F', 'F', ' ', '/', 's', ' ', '/', 'c',
];
const CMD_PREFIX_TAIL: [2]u16 = [' ', '"'];
const CMD_PERCENT_ESCAPE: [7]u16 = ['%', 'c', 'd', ':', '~', ',', '%'];
const VERBATIM_PREFIX: [4]u16 = ['\\', '\\', '?', '\\'];
const VERBATIM_UNC_PREFIX: [7]u16 = ['\\', '\\', '?', '\\', 'U', 'N', 'C'];
const EXT_BAT: [4]u16 = ['.', 'b', 'a', 't'];
const EXT_CMD: [4]u16 = ['.', 'c', 'm', 'd'];
const EXT_COM: [3]u16 = ['c', 'o', 'm'];
const EXT_EXE: [3]u16 = ['e', 'x', 'e'];
const VERBATIM_UNC_CHECK: [6]u16 = ['?', '\\', 'u', 'n', 'c', '\\'];

/// RAII owned UTF-16 buffer with deterministic `~init()` cleanup.
pub struct WideBuf {
    ptr: [*]u16! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): WideBuf { return WideBuf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    static fn withCapacity(cap: usize): WideBuf {
        let b = WideBuf.init();
        b.reserve(cap);
        return move b;
    }
    static fn fromSlice(src: []const u16): WideBuf {
        let b = WideBuf.withCapacity(src.len);
        b.appendSlice(src);
        return move b;
    }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const u16 {
        if (_.len_val == 0) { let empty: [0]u16 = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 32 else _.cap_val * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(u16, new_cap) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, unit: u16) { _.reserve(1); unsafe { _.ptr[_.len_val] = unit; } _.len_val += 1; }
    fn pushRepeat(*_, unit: u16, count: usize) {
        if (count == 0) return;
        _.reserve(count);
        let i: usize = 0;
        while (i < count) : (i += 1) {
            unsafe { _.ptr[_.len_val + i] = unit; }
        }
        _.len_val += count;
    }
    fn appendSlice(*_, src: []const u16) {
        if (src.len == 0) return;
        _.reserve(src.len);
        unsafe { @memcpy(_.ptr[_.len_val .. _.len_val + src.len], src); }
        _.len_val += src.len;
    }
    fn truncate(*_, new_len: usize) {
        if (new_len < _.len_val) { _.len_val = new_len; }
    }
    ~init() {
        if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; }
    }
}

/// An argument that cannot be represented on the command line.
pub err CommandLineError {
    InvalidArgument,
}

fn isSep(unit: u16): bool {
    return unit == '/' || unit == '\\';
}

fn isOneOf(unit: u16, set: []const u8): bool {
    for (byte of set) {
        if (@as(u16, byte) == unit) return true;
    }
    return false;
}

fn containsAny(text: []const u16, set: []const u8): bool {
    for (unit of text) {
        if (isOneOf(unit, set)) return true;
    }
    return false;
}

fn toLowerAscii(unit: u16): u16 {
    if (unit >= 'A' && unit <= 'Z') return unit + 32;
    return unit;
}

fn eqIgnoreAsciiCase(a: []const u16, b: []const u16): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}

fn hasPrefixIgnoreAsciiCaseBytes(text: []const u16, prefix: []const u8): bool {
    if (text.len < prefix.len) return false;
    let i: usize = 0;
    while (i < prefix.len) : (i += 1) {
        if (toLowerAscii(text[i]) != toLowerAscii(prefix[i])) return false;
    }
    return true;
}

fn isAlphanumericU16(unit: u16): bool {
    if (unit < 0x80) {
        return (unit >= '0' && unit <= '9') || (unit >= 'A' && unit <= 'Z') || (unit >= 'a' && unit <= 'z');
    }
    if (unit < 0x100) {
        return unit == 0xAA || unit == 0xB2 || unit == 0xB3 || unit == 0xB5 ||
            unit == 0xB9 || unit == 0xBA || (unit >= 0xBC && unit <= 0xBE) ||
            (unit >= 0xC0 && unit <= 0xD6) || (unit >= 0xD8 && unit <= 0xF6) || (unit >= 0xF8 && unit <= 0xFF);
    }
    if (unit >= 0xD800 && unit <= 0xDFFF) return false;
    return (unit >= 0x0100 && unit <= 0x02AF) ||
        (unit >= 0x0370 && unit <= 0x052F) ||
        (unit >= 0x0531 && unit <= 0x06FF) ||
        (unit >= 0x0900 && unit <= 0x109F) ||
        (unit >= 0x1100 && unit <= 0x1FFF) ||
        (unit >= 0x3041 && unit <= 0x30FF) ||
        (unit >= 0x3400 && unit <= 0x4DBF) ||
        (unit >= 0x4E00 && unit <= 0x9FFF) ||
        (unit >= 0xAC00 && unit <= 0xD7AF) ||
        (unit >= 0xF900 && unit <= 0xFAFF);
}

/// Quotes `argument` for the C runtime's command line parser.
pub fn pushArgument(out: *WideBuf, argument: []const u16) {
    if (argument.len > 0 && !containsAny(argument, " \t\"")) {
        out.appendSlice(argument);
        return;
    }
    out.push(QUOTE);
    let backslash_count: usize = 0;
    for (unit of argument) {
        if (unit == QUOTE) {
            out.pushRepeat(BACKSLASH, backslash_count + 1);
        }
        backslash_count = if (unit == BACKSLASH) backslash_count + 1 else 0;
        out.push(unit);
    }
    out.pushRepeat(BACKSLASH, backslash_count);
    out.push(QUOTE);
}

pub fn joinVerbatim(arguments: []const []const u16): WideBuf {
    let out = WideBuf.init();
    let i: usize = 0;
    while (i < arguments.len) : (i += 1) {
        if (i > 0) out.push(SPACE);
        out.appendSlice(arguments[i]);
    }
    return move out;
}

pub fn join(arguments: []const []const u16): WideBuf ! CommandLineError {
    if (arguments.len == 0) return WideBuf.init();
    let cap: usize = 0;
    for (arg of arguments) { cap += arg.len + 3; }
    let out = WideBuf.withCapacity(cap);
    const program = arguments[0];
    if (containsAny(program, "\"")) return error.InvalidArgument;
    pushArgument(*out, program);
    let i: usize = 1;
    while (i < arguments.len) : (i += 1) {
        out.push(SPACE);
        pushArgument(*out, arguments[i]);
    }
    return move out;
}

/// `full_path` is the output of `GetFullPathNameW`.
pub fn isBatchFile(full_path: []const u16): bool {
    if (full_path.len < 4) return false;
    const ext = full_path[full_path.len - 4 ..];
    return eqIgnoreAsciiCase(ext, EXT_BAT[0..]) || eqIgnoreAsciiCase(ext, EXT_CMD[0..]);
}

fn canOmitCmdQuotes(argument: []const u16): bool {
    if (argument.len == 0) return false;
    let last_in_seg: u16 = 0;
    for (unit of argument) {
        if (!isAlphanumericU16(unit) && !isOneOf(unit, "#$*+-./:=?@\\_")) {
            return false;
        }
        if (unit == EQUALS) {
            if (last_in_seg == BACKSLASH) return false;
            last_in_seg = 0;
        } else {
            last_in_seg = unit;
        }
    }
    return last_in_seg != BACKSLASH;
}

fn pushCmdArgument(out: *WideBuf, argument: []const u16, should_quote: bool) ! CommandLineError {
    if (containsAny(argument, "\"\r\n")) return error.InvalidArgument;
    if (should_quote) out.push(QUOTE);
    for (unit of argument) {
        out.push(unit);
        if (unit == PERCENT) {
            // `%cd:~,%` expands to an empty string and keeps the preceding `%` literal.
            out.appendSlice(CMD_PERCENT_ESCAPE[0..]);
        }
    }
    if (should_quote) {
        let backslash_count: usize = 0;
        let idx = argument.len;
        while (idx > 0 && argument[idx - 1] == BACKSLASH) {
            backslash_count += 1;
            idx -= 1;
        }
        out.pushRepeat(BACKSLASH, backslash_count);
        out.push(QUOTE);
    }
}

/// The `cmd.exe` command line that runs a batch file. `arguments` excludes the program name.
pub fn buildBatchCommand(full_path: []const u16, arguments: []const []const u16, is_verbatim: bool): WideBuf ! CommandLineError {
    let out = WideBuf.init();
    out.appendSlice(CMD_PREFIX[0..]);
    out.appendSlice(CMD_PREFIX_TAIL[0..]);
    // `cmd.exe` does not support the `\\?\` prefix.
    const stripped = stripVerbatimPrefix(full_path);
    pushCmdArgument(*out, stripped.slice(), true)?;
    for (argument of arguments) {
        out.push(SPACE);
        if (is_verbatim) {
            out.appendSlice(argument);
        } else {
            pushCmdArgument(*out, argument, !canOmitCmdQuotes(argument))?;
        }
    }
    out.push(QUOTE);
    return move out;
}

pub fn addVerbatimPrefix(full_path: []const u16): WideBuf {
    if (full_path.len >= 2 && full_path[1] == COLON) {
        let out = WideBuf.withCapacity(VERBATIM_PREFIX.len + full_path.len);
        out.appendSlice(VERBATIM_PREFIX[0..]);
        out.appendSlice(full_path);
        return move out;
    }
    if (full_path.len >= 4 && full_path[0] == BACKSLASH && full_path[1] == BACKSLASH &&
        isOneOf(full_path[2], "?.") && full_path[3] == BACKSLASH)
    {
        return WideBuf.fromSlice(full_path);
    }
    if (full_path.len >= 1 && full_path[0] == BACKSLASH) {
        let out = WideBuf.withCapacity(VERBATIM_UNC_PREFIX.len + full_path.len - 1);
        out.appendSlice(VERBATIM_UNC_PREFIX[0..]);
        out.appendSlice(full_path[1..]);
        return move out;
    }
    return WideBuf.fromSlice(full_path);
}

pub fn stripVerbatimPrefix(path: []const u16): WideBuf {
    if (path.len >= VERBATIM_PREFIX.len && std.mem.eql(u16, path[0..4], VERBATIM_PREFIX[0..])) {
        const rest = path[4..];
        if (rest.len >= 3 && rest[1] == COLON && rest[2] == BACKSLASH) {
            return WideBuf.fromSlice(rest);
        }
        if (hasPrefixIgnoreAsciiCaseBytes(rest, "UNC\\")) {
            let out = WideBuf.withCapacity(2 + rest.len - 4);
            out.appendSlice(path[0..2]);
            out.appendSlice(rest[4..]);
            return move out;
        }
    }
    return WideBuf.fromSlice(path);
}

/// The root of an absolute path without its separator: `C:` or `\\server\share`.
fn volume(path: []const u16): []const u16 {
    if (path.len < 2 || !isSep(path[0]) || !isSep(path[1])) {
        const n = if (path.len < 2) path.len else 2;
        return path[0..n];
    }
    const is_verbatim_unc = path.len >= 8 && eqIgnoreAsciiCase(path[2..8], VERBATIM_UNC_CHECK[0..]);
    const target_nth: usize = if (is_verbatim_unc) 5 else 3;
    let sep_seen: usize = 0;
    let i: usize = 0;
    while (i < path.len) : (i += 1) {
        if (isSep(path[i])) {
            if (sep_seen == target_nth) return path[0..i];
            sep_seen += 1;
        }
    }
    return path;
}

fn pushDirectory(out: *WideBuf, directory: []const u16) {
    out.appendSlice(directory);
    if (directory.len > 0 && !isOneOf(directory[directory.len - 1], "\\/:")) {
        out.push(BACKSLASH);
    }
}

/// A file name can be appended directly to the result.
fn resolveDirectory(cwd: []const u16, directory: []const u16): WideBuf {
    let out = WideBuf.init();
    let append_full_dir = true;
    if (directory.len >= 3 && isSep(directory[0]) && isSep(directory[1])) {
        // UNC path
    } else if (directory.len >= 1 && isSep(directory[0])) {
        out.appendSlice(volume(cwd));
    } else if (directory.len >= 3 && directory[1] == COLON && isSep(directory[2])) {
        // Drive-absolute path
    } else if (directory.len >= 2 && directory[1] == COLON) {
        if (cwd.len >= 2 && eqIgnoreAsciiCase(cwd[0..2], directory[0..2])) {
            pushDirectory(*out, cwd);
            pushDirectory(*out, directory[2..]);
            append_full_dir = false;
        }
    } else {
        pushDirectory(*out, cwd);
    }
    if (append_full_dir) {
        pushDirectory(*out, directory);
    }
    return move out;
}

/// Iterator over `PATH` entries; a quoted entry may contain `;`.
pub struct PathSplitter {
    remaining: []const u16,

    static fn init(path_env: []const u16): PathSplitter {
        return PathSplitter{ remaining: path_env };
    }

    fn next(*_): ([]const u16)? {
        while (_.remaining.len > 0) {
            const first = _.remaining[0];
            let quoted_len: usize = 0;
            if (isOneOf(first, "\"'")) {
                let close_pos: usize = 1;
                while (close_pos < _.remaining.len && _.remaining[close_pos] != first) : (close_pos += 1) {}
                quoted_len = close_pos;
            }
            let semi_pos = quoted_len;
            while (semi_pos < _.remaining.len && _.remaining[semi_pos] != SEMICOLON) : (semi_pos += 1) {}
            let entry = _.remaining[0..semi_pos];
            if (semi_pos < _.remaining.len) {
                _.remaining = _.remaining[semi_pos + 1 ..];
            } else {
                let empty: [0]u16 = undefined;
                _.remaining = empty[0..0];
            }
            if (entry.len > 0 && isOneOf(entry[0], "\"'")) {
                entry = entry[1..];
            }
            if (entry.len > 0 && isOneOf(entry[entry.len - 1], "\"'")) {
                entry = entry[0 .. entry.len - 1];
            }
            if (entry.len > 0) return entry;
        }
        return null;
    }
}

pub struct SearchOptions {
    /// Absolute working directory of the new process.
    cwd: []const u16,
    path_env: []const u16,
    should_check_cwd: bool,
}

pub type IsFileFn = *const fn (*WideBuf) bool;

fn searchDirectory(cwd: []const u16, directory: []const u16, name: []const u16, has_extension: bool, is_file: IsFileFn): WideBuf? {
    let candidate = resolveDirectory(cwd, directory);
    candidate.appendSlice(name);
    let found = has_extension && is_file(*candidate);
    if (!found) {
        if (name.len > 0 && name[name.len - 1] != DOT) {
            candidate.push(DOT);
        }
        const extension_start = candidate.len();
        candidate.appendSlice(EXT_COM[0..]);
        found = is_file(*candidate);
        if (!found) {
            candidate.truncate(extension_start);
            candidate.appendSlice(EXT_EXE[0..]);
            found = is_file(*candidate);
        }
    }
    if (found) return move candidate;
    return null;
}

/// Uses the same search order as Node.js.
pub fn findProgram(file: []const u16, options: SearchOptions, is_file: IsFileFn): WideBuf? {
    let split_at: usize = 0;
    let i = file.len;
    while (i > 0) {
        i -= 1;
        if (isOneOf(file[i], "\\/:")) {
            split_at = i + 1;
            break;
        }
    }
    const directory = file[0..split_at];
    const name = file[split_at..];

    let all_dot_or_space = true;
    for (unit of name) {
        if (!isOneOf(unit, ". ")) {
            all_dot_or_space = false;
            break;
        }
    }
    if (all_dot_or_space) return null;

    let has_extension = false;
    let d: usize = 0;
    while (d < name.len) : (d += 1) {
        if (name[d] == DOT) {
            has_extension = d + 1 < name.len;
            break;
        }
    }

    if (directory.len > 0) {
        return searchDirectory(options.cwd, directory, name, has_extension, is_file);
    }
    if (options.should_check_cwd) {
        let empty_dir: [0]u16 = undefined;
        if (found := searchDirectory(options.cwd, empty_dir[0..0], name, has_extension, is_file)) {
            return move found;
        }
    }
    let splitter = PathSplitter.init(options.path_env);
    while (dir := splitter.next()) {
        if (found := searchDirectory(options.cwd, dir, name, has_extension, is_file)) {
            return move found;
        }
    }
    return null;
}
