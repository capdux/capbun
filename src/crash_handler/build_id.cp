// Source: bun-v1.5.0 src/crash_handler/build_id.rs | Eco: standalone
// The name that `bun build --compile --aot` gives an executable: 16 bytes made of the
// compiled program and of this build of Bun.

import builtin from "builtin";

const NOTE_SIZE: usize = 32;
const ID_OFFSET: usize = 16;
const HEX_DIGITS: string = "0123456789abcdef";

/// Platform section name holding the 32-byte build ID note (`Bun__buildIdNote`).
pub const BUILD_ID_SECTION: string = if (builtin.os.tag == .macos)
    "__TEXT,__bun_build_id"
else if (builtin.os.tag == .windows)
    ".bunid"
else
    ".note.bun.build-id";

/// Canonical 16-byte ELF/Mach-O/COFF note header: namesz=4, descsz=16, type=1, name="Bun\0".
pub const NOTE_HEADER: [16]u8 = [
    4, 0, 0, 0,
    16, 0, 0, 0,
    1, 0, 0, 0,
    'B', 'u', 'n', 0,
];

extern const Bun__buildIdNote: [NOTE_SIZE]u8;

fn readNote(): [NOTE_SIZE]u8 {
    // SAFETY: Bun__buildIdNote is defined by the executable's build-id note section with
    // size NOTE_SIZE, and nothing mutates it after the executable is built.
    let out: [NOTE_SIZE]u8 = [0; NOTE_SIZE];
    unsafe {
        let i: usize = 0;
        while (i < NOTE_SIZE) : (i += 1) {
            out[i] = Bun__buildIdNote[i];
        }
    }
    return out;
}

/// `--aot-program-file`: the name of the program in the file.
let name_of_program_file: [2]std.atomic.Value(u64) = [
    std.atomic.Value(u64).init(0),
    std.atomic.Value(u64).init(0),
];

pub fn setNameOfProgramFile(id: [16]u8) {
    const endian = builtin.cpu.arch.endian();
    const lo = std.mem.readInt(u64, id[0..8], endian);
    const hi = std.mem.readInt(u64, id[8..16], endian);
    name_of_program_file[0].store(lo, .monotonic);
    name_of_program_file[1].store(hi, .monotonic);
}

fn isZeroId(id: [16]u8): bool {
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        if (id[i] != 0) return false;
    }
    return true;
}

/// `null` in an executable that holds no compiled program.
pub fn buildId(): ([16]u8)? {
    const endian = builtin.cpu.arch.endian();
    let id: [16]u8 = [0; 16];
    const lo = name_of_program_file[0].load(.monotonic);
    const hi = name_of_program_file[1].load(.monotonic);
    std.mem.writeInt(u64, id[0..8], lo, endian);
    std.mem.writeInt(u64, id[8..16], hi, endian);

    if (isZeroId(id)) {
        const note_bytes = readNote();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            id[i] = note_bytes[ID_OFFSET + i];
        }
    }
    if (isZeroId(id)) return null;
    return id;
}

pub export fn Bun__buildId(out: *[16]u8!) {
    const zero: [16]u8 = [0; 16];
    const resolved = buildId() ?? zero;
    unsafe {
        let dst = out;
        dst.* = resolved;
    }
}

/// The build ID as a UUID: the debug ID that ties an external source map to this executable.
pub fn writeUuid(id: [16]u8): [36]u8 {
    const digits = writeHexadecimal(id[0..16]);
    let text: [36]u8 = ['-'; 36];
    const groups: [5][3]usize = [
        [0, 8, 0],
        [8, 4, 9],
        [12, 4, 14],
        [16, 4, 19],
        [20, 12, 24],
    ];
    let g: usize = 0;
    while (g < 5) : (g += 1) {
        const src_start = groups[g][0];
        const count = groups[g][1];
        const dst_start = groups[g][2];
        let j: usize = 0;
        while (j < count) : (j += 1) {
            text[dst_start + j] = digits[src_start + j];
        }
    }
    return text;
}

pub fn writeHexadecimal(id: []const u8): [32]u8 {
    let text: [32]u8 = ['0'; 32];
    const limit = if (id.len < 16) id.len else 16;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        const b = id[i];
        text[i * 2] = HEX_DIGITS[usize(b >> 4)];
        text[i * 2 + 1] = HEX_DIGITS[usize(b & 15)];
    }
    return text;
}
