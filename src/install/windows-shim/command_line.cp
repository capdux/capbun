// Source: bun-v1.5.0 src/install/windows-shim/command_line.rs | Eco: standalone
//! Parses the `.bunx` file and builds the command line.

import * as shim_mod from "./BinLinkingShim.cp";

pub type Flags = shim_mod.Flags;

pub const QUOTE: u16 = @as(u16, '"');
const SPACE: u16 = @as(u16, ' ');
const BACKSLASH: u16 = @as(u16, '\\');

/// `null` if `parts` do not fit in `buf`.
pub fn tryConcatInto(buf: []u16, parts: []const []const u16): ([]u16)? {
    let pos: usize = 0;
    for (part of parts) {
        if (buf.len - pos < part.len) {
            return null;
        }
        @memcpy(buf[pos .. pos + part.len], part);
        pos += part.len;
    }
    return buf[0..pos];
}

/// Has a leading space, like ' arg arg2', or is empty.
pub fn userArguments(command_line: []const u16): []const u16 {
    // https://stackoverflow.com/questions/7760545/escape-double-quotes-in-parameter
    let in_quote: bool = false;
    let i: usize = 0;
    while (i < command_line.len) {
        const cur = command_line[i];
        if (cur == QUOTE) {
            if (in_quote && i + 1 < command_line.len && command_line[i + 1] == QUOTE) {
                // 'quote directly follows closer - acts as plain unwrapped text: "'
                in_quote = false;
                i += 2;
            } else {
                in_quote = !in_quote;
                i += 1;
            }
        } else if (cur == SPACE && !in_quote && i + 1 < command_line.len && command_line[i + 1] != SPACE) {
            return command_line[i..];
        } else {
            i += 1;
        }
    }
    return command_line[command_line.len..];
}

/// 'C:\project\node_modules\' for 'C:\project\node_modules\.bin\hello.exe'.
pub fn nodeModulesPath(shim_path: []const u16): ([]const u16)? {
    const up = upToLastBackslash(shim_path) ?? return null;
    if (up.len == 0) return null;
    const bin_directory = up[0 .. up.len - 1];
    return upToLastBackslash(bin_directory);
}

fn upToLastBackslash(path: []const u16): ([]const u16)? {
    let i: usize = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == BACKSLASH) {
            return path[0 .. i + 1];
        }
    }
    return null;
}

pub err InvalidShim {
    Validation,
    Bounds,
}

pub struct SplitLauncherResult {
    rest: []const u16,
    launcher: []const u16,
}

/// The contents of a `.bunx` file. `BinLinkingShim.cp` has the format.
pub struct Metadata {
    flags: Flags,
    /// The last unit is not checked.
    bin_path_and_quote: []const u16,
    /// Empty if there is no shebang.
    launcher: []const u16,

    static fn parse(file: []const u16): Metadata ! InvalidShim {
        if (file.len == 0) return error.Validation;
        const raw_flags = file[file.len - 1];
        const rest_after_flags = file[0 .. file.len - 1];
        const parsed_flags: Flags = @bitCast(raw_flags);
        if (!parsed_flags.isValid()) {
            return error.Validation;
        }

        let rest = rest_after_flags;
        let empty_u16: [0]u16 = undefined;
        let launcher_slice: []const u16 = empty_u16[0..0];

        if (parsed_flags.has_shebang) {
            const split = Metadata.splitLauncher(rest) ?? return error.Bounds;
            rest = split.rest;
            launcher_slice = split.launcher;
        }
        if (rest.len == 0) return error.Bounds;
        const bin_path = rest[0 .. rest.len - 1];

        return Metadata{
            flags: parsed_flags,
            bin_path_and_quote: bin_path,
            launcher: launcher_slice,
        }
    }

    static fn splitLauncher(file: []const u16): SplitLauncherResult? {
        if (file.len < 4) return null;
        const tail = file[file.len - 4 ..];
        const rest = file[0 .. file.len - 4];
        const bin_low: usize = @as(usize, tail[0]);
        const bin_high: usize = @as(usize, tail[1]);
        const args_low: usize = @as(usize, tail[2]);
        const args_high: usize = @as(usize, tail[3]);

        const bin_path_len_bytes = (bin_high << 16) | bin_low;
        const args_len_bytes = (args_high << 16) | args_low;

        const split_at = bin_path_len_bytes / 2 + 2;
        if (split_at > rest.len) return null;
        const left = rest[0..split_at];
        const launcher = rest[split_at..];

        if ((bin_path_len_bytes & 1) != 0) return null;
        if (launcher.len == 0) return null;
        if (launcher.len * 2 != args_len_bytes) return null;
        return SplitLauncherResult{ rest: left, launcher: launcher }
    }
}

/// Ends with a NUL.
pub struct CommandLine {
    units: []u16,

    /// 'node "C:\project\node_modules\my-cli\src\app.js" --flags'. `null` if it does not fit in `buf`.
    static fn init(
        buf: []u16,
        metadata: Metadata,
        bin_path_base: []const u16,
        arguments: []const u16,
    ): CommandLine? {
        const quote_arr: [1]u16 = [QUOTE];
        const nul_arr: [1]u16 = [0];
        const parts: [6][]const u16 = [
            metadata.launcher,
            quote_arr[0..1],
            bin_path_base,
            metadata.bin_path_and_quote,
            arguments,
            nul_arr[0..1],
        ];
        const filled = tryConcatInto(buf, parts[0..6]) ?? return null;
        return CommandLine{ units: filled }
    }

    fn asMutPtr(*_): [*]u16! {
        return _.units.ptr;
    }

    /// Without the NUL.
    fn asSlice(): []const u16 {
        if (_.units.len == 0) {
            let empty_u16: [0]u16 = undefined;
            return empty_u16[0..0];
        }
        return _.units[0 .. _.units.len - 1];
    }

    /// Up to the first space.
    fn program(): []const u16 {
        const s = _.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i] == SPACE) {
                return s[0..i];
            }
        }
        return s;
    }

    /// 'node ...' becomes 'nbun ...', and then starts one unit later. `false` if it is too short.
    fn replaceNodeWithBun(*_): bool {
        if (_.units.len < 5) return false;
        _.units[1] = @as(u16, 'b');
        _.units[2] = @as(u16, 'u');
        _.units[3] = @as(u16, 'n');
        _.units = _.units[1..];
        return true;
    }
}

// --- Self-test helpers mirroring upstream unit tests ---

const TEST_VALID: u16 = 5478 << 3;
const TEST_NODE_OR_BUN: u16 = 0b001;
const TEST_SHEBANG: u16 = 0b100;

fn asciiToUtf16(out: []u16, text: []const u8): []u16 {
    let i: usize = 0;
    while (i < text.len && i < out.len) : (i += 1) {
        out[i] = @as(u16, text[i]);
    }
    return out[0..i];
}

fn utf16EqlAscii(units: []const u16, expected: []const u8): bool {
    if (units.len != expected.len) return false;
    let i: usize = 0;
    while (i < units.len) : (i += 1) {
        if (units[i] != @as(u16, expected[i])) return false;
    }
    return true;
}

fn buildShebangFile(out: []u16, bin_path: []const u8, launcher: []const u8, bin_bytes: u32, args_bytes: u32): []u16 {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < bin_path.len) : (i += 1) {
        out[pos] = @as(u16, bin_path[i]);
        pos += 1;
    }
    out[pos] = QUOTE;
    pos += 1;
    out[pos] = 0;
    pos += 1;
    i = 0;
    while (i < launcher.len) : (i += 1) {
        out[pos] = @as(u16, launcher[i]);
        pos += 1;
    }
    out[pos] = @as(u16, @truncate(bin_bytes));
    out[pos + 1] = @as(u16, @truncate(bin_bytes >> 16));
    out[pos + 2] = @as(u16, @truncate(args_bytes));
    out[pos + 3] = @as(u16, @truncate(args_bytes >> 16));
    out[pos + 4] = TEST_VALID | TEST_SHEBANG | TEST_NODE_OR_BUN;
    return out[0 .. pos + 5];
}

fn testUserArgumentsCases(): bool {
    let buf: [64]u16 = undefined;
    if (!utf16EqlAscii(userArguments(asciiToUtf16(buf[0..], "")), "")) return false;
    if (!utf16EqlAscii(userArguments(asciiToUtf16(buf[0..], "a.exe")), "")) return false;
    if (!utf16EqlAscii(userArguments(asciiToUtf16(buf[0..], "a.exe ")), "")) return false;
    if (!utf16EqlAscii(userArguments(asciiToUtf16(buf[0..], "a.exe b")), " b")) return false;
    if (!utf16EqlAscii(userArguments(asciiToUtf16(buf[0..], "a.exe   b  c ")), " b  c ")) return false;
    if (!utf16EqlAscii(userArguments(asciiToUtf16(buf[0..], "\"a b.exe\" c")), " c")) return false;
    if (!utf16EqlAscii(userArguments(asciiToUtf16(buf[0..], "\"a\"\" b")), " b")) return false;
    if (!utf16EqlAscii(userArguments(asciiToUtf16(buf[0..], " a")), " a")) return false;
    return true;
}

fn testNodeModulesPathCases(): bool {
    let buf: [64]u16 = undefined;
    const p1 = nodeModulesPath(asciiToUtf16(buf[0..], "C:\\p\\node_modules\\.bin\\a.exe")) ?? return false;
    if (!utf16EqlAscii(p1, "C:\\p\\node_modules\\")) return false;
    const p2 = nodeModulesPath(asciiToUtf16(buf[0..], "C:\\bin\\a.exe")) ?? return false;
    if (!utf16EqlAscii(p2, "C:\\")) return false;
    if (nodeModulesPath(asciiToUtf16(buf[0..], "C:\\a.exe")) != null) return false;
    if (nodeModulesPath(asciiToUtf16(buf[0..], "a.exe")) != null) return false;
    return true;
}

fn testParseAndCommandLine(): bool {
    let file_buf: [128]u16 = undefined;
    const file = buildShebangFile(file_buf[0..], "a.js", "node ", 8, 10);
    const meta = Metadata.parse(file) catch return false;
    if (!utf16EqlAscii(meta.bin_path_and_quote, "a.js\"")) return false;
    if (!utf16EqlAscii(meta.launcher, "node ")) return false;

    let base_buf: [16]u16 = undefined;
    let args_buf: [16]u16 = undefined;
    let cmd_buf: [64]u16 = undefined;
    const base = asciiToUtf16(base_buf[0..], "C:\\m\\");
    const args = asciiToUtf16(args_buf[0..], " -x");
    let cmd = CommandLine.init(cmd_buf[0..], meta, base, args) ?? return false;
    if (!utf16EqlAscii(cmd.asSlice(), "node \"C:\\m\\a.js\" -x")) return false;
    if (!utf16EqlAscii(cmd.program(), "node")) return false;
    if (!cmd.replaceNodeWithBun()) return false;
    if (!utf16EqlAscii(cmd.asSlice(), "bun \"C:\\m\\a.js\" -x")) return false;
    return true;
}
