// Source: bun-v1.5.0 src/sys/windows_format/path_syntax.rs | Eco: standalone

//! Lexical operations on Win32 paths and NT names.

const BACKSLASH: u16 = '\\';
const SLASH: u16 = '/';
const COLON: u16 = ':';
const DOT: u16 = '.';
const QUESTION_MARK: u16 = '?';
const SEMICOLON: u16 = ';';

const CONSOLE_CON: [7]u16 = ['\\', '\\', '.', '\\', 'C', 'O', 'N'];
const CONSOLE_CONIN: [10]u16 = ['\\', '\\', '.', '\\', 'C', 'O', 'N', 'I', 'N', '$'];
const CONSOLE_CONOUT: [11]u16 = ['\\', '\\', '.', '\\', 'C', 'O', 'N', 'O', 'U', 'T', '$'];

fn psIsSepU16(unit: u16): bool {
    return unit == BACKSLASH || unit == SLASH;
}

fn psIsSepU8(byte: u8): bool {
    return byte == '\\' || byte == '/';
}

fn psToLowerAsciiU16(unit: u16): u16 {
    if (unit >= 'A' && unit <= 'Z') return unit + 32;
    return unit;
}

fn psToLowerAsciiU8(byte: u8): u8 {
    if (byte >= 'A' && byte <= 'Z') return byte + 32;
    return byte;
}

fn psEqlCaseInsensitive(wide: []const u16, ascii: []const u8): bool {
    if (wide.len != ascii.len) return false;
    let i: usize = 0;
    while (i < wide.len) : (i += 1) {
        if (psToLowerAsciiU16(wide[i]) != u16(psToLowerAsciiU8(ascii[i]))) return false;
    }
    return true;
}

fn psHasPrefixCaseInsensitive(wide: []const u16, ascii: []const u8): bool {
    if (wide.len < ascii.len) return false;
    return psEqlCaseInsensitive(wide[0..ascii.len], ascii);
}

fn psStartsWithAscii(wide: []const u16, ascii: []const u8): bool {
    if (wide.len < ascii.len) return false;
    let i: usize = 0;
    while (i < ascii.len) : (i += 1) {
        if (wide[i] != u16(ascii[i])) return false;
    }
    return true;
}

fn psStripPrefixAscii(wide: []const u16, ascii: []const u8): ([]const u16)? {
    if (!psStartsWithAscii(wide, ascii)) return null;
    return wide[ascii.len..];
}

fn psLastIndexOfU16(wide: []const u16, target: u16): usize? {
    let i: usize = wide.len;
    while (i > 0) {
        i -= 1;
        if (wide[i] == target) return i;
    }
    return null;
}

fn psContainsAnyByte(haystack: []const u8, needles: []const u8): bool {
    for (b of haystack) {
        for (n of needles) {
            if (b == n) return true;
        }
    }
    return false;
}

fn isVolumeDevice(path: []const u16): bool {
    if (path.len < 4) return false;
    if (!(psIsSepU16(path[0]) && psIsSepU16(path[1]) && (path[2] == DOT || path[2] == QUESTION_MARK) && psIsSepU16(path[3]))) {
        return false;
    }
    const device = path[4..];
    let component_count: usize = 1;
    for (unit of device) {
        if (psIsSepU16(unit)) {
            component_count += 1;
        }
    }
    return (psHasPrefixCaseInsensitive(device, "Volume{") && component_count == 1)
        || (psHasPrefixCaseInsensitive(device, "GLOBALROOT") && component_count == 3);
}

/// Length of the Win32 path without one trailing separator. A volume root keeps its separator.
pub fn lenWithoutTrailingSep(path: []const u16): usize {
    if (path.len >= 2 && psIsSepU16(path[path.len - 1]) && path[path.len - 2] != COLON) {
        const len = path.len - 1;
        if (isVolumeDevice(path[0..len])) {
            return path.len;
        }
        return len;
    }
    return path.len;
}

fn isAnyOf(component: []const u16, names: []const []const u8): bool {
    for (name of names) {
        if (psEqlCaseInsensitive(component, name)) return true;
    }
    return false;
}

struct BackslashSplitIter {
    rest: ([]const u16)?,

    static fn init(slice: []const u16): BackslashSplitIter {
        return BackslashSplitIter{ rest: slice };
    }

    fn next(*_): ([]const u16)? {
        if (cur := _.rest) {
            let i: usize = 0;
            while (i < cur.len) : (i += 1) {
                if (cur[i] == BACKSLASH) {
                    _.rest = cur[i + 1..];
                    return cur[0..i];
                }
            }
            _.rest = null;
            return cur;
        }
        return null;
    }
}

const OBJECT_DIRECTORIES: [6][]const u8 = [
    "Global",
    "GLOBALROOT",
    "Device",
    "??",
    "GLOBAL??",
    "DosDevices",
];
const PIPE_DEVICES: [2][]const u8 = ["pipe", "NamedPipe"];
const UNC_DEVICES: [3][]const u8 = ["UNC", "Mup", "LanmanRedirector"];
const PIPE_SHARES: [2][]const u8 = ["pipe", "IPC$"];

/// Whether `nt_name` is a pipe, or a device that is not a drive and has no path below it.
pub fn isDeviceName(nt_name: []const u16): bool {
    const name = psStripPrefixAscii(nt_name, "\\??\\") ?? return false;
    let iter = BackslashSplitIter.init(name);

    let empty_wide: [0]u16 = undefined;
    let device: []const u16 = empty_wide[0..0];
    while (comp := iter.next()) {
        if (!isAnyOf(comp, OBJECT_DIRECTORIES[0..6])) {
            device = comp;
            break;
        }
    }

    if (device.len >= 2 && device[1] == COLON) {
        return false;
    }

    if (isAnyOf(device, PIPE_DEVICES[0..2])) {
        return true;
    }

    let check_empty = iter;
    let all_empty = true;
    while (comp := check_empty.next()) {
        if (comp.len > 0) {
            all_empty = false;
            break;
        }
    }
    if (all_empty) {
        return true;
    }

    let non_provider_index: usize = 0;
    let share: ([]const u16)? = null;
    let skipping_providers = true;
    while (comp := iter.next()) {
        if (skipping_providers && comp.len > 0 && comp[0] == SEMICOLON) {
            continue;
        }
        skipping_providers = false;
        if (non_provider_index == 1) {
            share = comp;
            break;
        }
        non_provider_index += 1;
    }

    if (!isAnyOf(device, UNC_DEVICES[0..3])) {
        return false;
    }
    if (s := share) {
        return isAnyOf(s, PIPE_SHARES[0..2]);
    }
    return false;
}

/// Maps the NT name of a console device to its Win32 path.
pub fn toConsolePath(nt_name: []const u16): ([]const u16)? {
    const device = psStripPrefixAscii(nt_name, "\\??\\") ?? return null;
    return findConsoleDevice(device);
}

fn findConsoleDevice(device: []const u16): ([]const u16)? {
    if (psEqlCaseInsensitive(device, "CON")) return CONSOLE_CON[0..7];
    if (psEqlCaseInsensitive(device, "CONIN$")) return CONSOLE_CONIN[0..10];
    if (psEqlCaseInsensitive(device, "CONOUT$")) return CONSOLE_CONOUT[0..11];
    return null;
}

/// Whether the Win32 path starts with `\\.\`, `\\?\` or `\??\`, or has no directory and no extension.
pub fn isDevicePathOrStem(path: []const u8): bool {
    if (path.len >= 4 && psIsSepU8(path[0]) && psIsSepU8(path[1]) && (path[2] == '.' || path[2] == '?') && psIsSepU8(path[3])) {
        return true;
    }
    if (path.len >= 4 && path[0] == '\\' && path[1] == '?' && path[2] == '?' && path[3] == '\\') {
        return true;
    }
    return !psContainsAnyByte(path, "\\/.");
}

/// `X:\a` for `\\?\X:\a`, and `\\s\t` for `\\?\UNC\s\t`.
pub fn stripVerbatimPrefix(path: []u16): ([]const u16)? {
    if (psStartsWithAscii(path, "\\\\?\\UNC\\")) {
        path[6] = BACKSLASH;
        return path[6..];
    }
    return psStripPrefixAscii(path, "\\\\?\\");
}

/// Includes the trailing separator.
pub fn parent(nt_name: []const u16): ([]const u16)? {
    if (idx := psLastIndexOfU16(nt_name, BACKSLASH)) {
        return nt_name[0..idx + 1];
    }
    return null;
}

pub struct SplitFileName {
    directory: []const u16,
    file_name: []const u16,
}

fn psIsForbiddenPatternUnit(unit: u16): bool {
    return unit == '*' || unit == '?' || unit == '<' || unit == '>' || unit == '"' || unit == ':';
}

/// The `parent`, and a file name that matches only itself as a directory query pattern.
pub fn splitFileName(nt_name: []const u16): SplitFileName? {
    const dir = parent(nt_name) ?? return null;
    const file_name = nt_name[dir.len..];
    if (file_name.len == 0) return null;
    for (unit of file_name) {
        if (psIsForbiddenPatternUnit(unit)) return null;
    }
    return SplitFileName{ directory: dir, file_name: file_name };
}
