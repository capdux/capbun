// Source: bun-v1.5.0 src/sys/windows_format/open_flags.rs | Eco: standalone

//! Translates `open` flags into `NtCreateFile` parameters.

pub type Mode = u32;

// Fixed octal open flag constants matching Bun's cross-platform `O` definitions.
pub const O_RDONLY: i32 = 0;
pub const O_WRONLY: i32 = 1;
pub const O_RDWR: i32 = 2;
pub const O_CREAT: i32 = 0o100;
pub const O_EXCL: i32 = 0o200;
pub const O_TRUNC: i32 = 0o1000;
pub const O_APPEND: i32 = 0o2000;

// Only `fromUv` sets these two.
const WRITE_THROUGH: i32 = 0o10000;
const DIRECT: i32 = 0o40000;

/// Cache hint for sequential access.
pub const SEQUENTIAL: i32 = 0o100000;

struct UvFlagPair {
    uv_flag: i32,
    flag: i32,
}

/// The values of `fs.constants` and the flags they map to.
const UV_FLAGS: [9]UvFlagPair = [
    UvFlagPair{ uv_flag: 0x0001, flag: O_WRONLY },
    UvFlagPair{ uv_flag: 0x0002, flag: O_RDWR },
    UvFlagPair{ uv_flag: 0x0008, flag: O_APPEND },
    UvFlagPair{ uv_flag: 0x0100, flag: O_CREAT },
    UvFlagPair{ uv_flag: 0x0200, flag: O_TRUNC },
    UvFlagPair{ uv_flag: 0x0400, flag: O_EXCL },
    UvFlagPair{ uv_flag: 0x0200_0000, flag: DIRECT },
    UvFlagPair{ uv_flag: 0x0400_0000, flag: WRITE_THROUGH },
    UvFlagPair{ uv_flag: 0x0800_0000, flag: WRITE_THROUGH },
];

/// Drops flags that have no effect.
pub fn fromUv(flags: i32): i32 {
    let result: i32 = 0;
    for (pair of UV_FLAGS) {
        if ((flags & pair.uv_flag) != 0) {
            result |= pair.flag;
        }
    }
    return result;
}

pub fn toUv(flags: i32): i32 {
    let result: i32 = 0;
    for (pair of UV_FLAGS) {
        if ((flags & pair.flag) != 0) {
            result |= pair.uv_flag;
        }
    }
    return result;
}

const FILE_WRITE_DATA: u32 = 0x0002;
const FILE_APPEND_DATA: u32 = 0x0004;
const FILE_READ_ATTRIBUTES: u32 = 0x0080;
const FILE_GENERIC_READ: u32 = 0x0012_0089;
const FILE_GENERIC_WRITE: u32 = 0x0012_0116;

const FILE_OPEN: u32 = 1;
const FILE_CREATE: u32 = 2;
const FILE_OPEN_IF: u32 = 3;
const FILE_OVERWRITE_IF: u32 = 5;

const FILE_WRITE_THROUGH: u32 = 0x0002;
const FILE_SEQUENTIAL_ONLY: u32 = 0x0004;
const FILE_NO_INTERMEDIATE_BUFFERING: u32 = 0x0008;
const FILE_SYNCHRONOUS_IO_NONALERT: u32 = 0x0020;
const FILE_NON_DIRECTORY_FILE: u32 = 0x0040;
const FILE_OPEN_FOR_BACKUP_INTENT: u32 = 0x4000;
const FILE_OPEN_REPARSE_POINT: u32 = 0x0020_0000;

const FILE_ATTRIBUTE_READONLY: u32 = 0x0001;
const FILE_ATTRIBUTE_NORMAL: u32 = 0x0080;

pub struct CreateParams {
    access: u32,
    disposition: u32,
    options: u32,
    attributes: u32,
    /// The caller truncates the file after opening it.
    should_truncate: bool,

    fn eql(other: CreateParams): bool {
        return _.access == other.access
            && _.disposition == other.disposition
            && _.options == other.options
            && _.attributes == other.attributes
            && _.should_truncate == other.should_truncate;
    }
}

fn hasFlag(flags: i32, flag: i32): bool {
    return (flags & flag) != 0;
}

/// `mode` already has the umask applied. `null` for an invalid combination of flags.
pub fn translate(flags: i32, mode: Mode): CreateParams? {
    const wronly = hasFlag(flags, O_WRONLY);
    const rdwr = hasFlag(flags, O_RDWR);
    let access: u32 = 0;
    if (!wronly && !rdwr) {
        access = FILE_GENERIC_READ;
    } else if (wronly && !rdwr) {
        access = FILE_GENERIC_WRITE | FILE_READ_ATTRIBUTES;
    } else if (!wronly && rdwr) {
        access = FILE_GENERIC_READ | FILE_GENERIC_WRITE;
    } else {
        return null;
    }

    if (hasFlag(flags, O_APPEND)) {
        access = (access & ~FILE_WRITE_DATA) | FILE_APPEND_DATA;
    }

    let options: u32 = FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT;
    const creat = hasFlag(flags, O_CREAT);
    const excl = hasFlag(flags, O_EXCL);
    const trunc = hasFlag(flags, O_TRUNC);
    let disposition: u32 = FILE_OPEN;
    if (!creat) {
        disposition = FILE_OPEN;
    } else if (!excl && !trunc) {
        disposition = FILE_OPEN_IF;
    } else if (!excl && trunc) {
        disposition = FILE_OVERWRITE_IF;
    } else {
        options |= FILE_OPEN_REPARSE_POINT;
        disposition = FILE_CREATE;
    }

    const should_truncate = trunc && !creat;
    if (should_truncate) {
        if ((access & FILE_WRITE_DATA) == 0) {
            return null;
        }
        options |= FILE_NON_DIRECTORY_FILE;
    }

    if (hasFlag(flags, DIRECT)) {
        if (hasFlag(flags, O_APPEND)) {
            return null;
        }
        access &= ~FILE_APPEND_DATA;
        options |= FILE_NO_INTERMEDIATE_BUFFERING;
    }
    if (hasFlag(flags, SEQUENTIAL)) {
        options |= FILE_SEQUENTIAL_ONLY;
    }
    if (hasFlag(flags, WRITE_THROUGH)) {
        options |= FILE_WRITE_THROUGH;
    }

    let attributes: u32 = FILE_ATTRIBUTE_NORMAL;
    if (creat && (mode & 0o200) == 0) {
        attributes |= FILE_ATTRIBUTE_READONLY;
    }
    return CreateParams{
        access: access,
        disposition: disposition,
        options: options,
        attributes: attributes,
        should_truncate: should_truncate,
    };
}
