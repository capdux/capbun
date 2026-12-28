// Source: bun-v1.5.0 src/exe_format/identity.rs | Eco: standalone
//! Executable build-ID / UUID / PDB GUID extraction and runtime description records across ELF, Mach-O, and PE.
import std from "std";
import builtins from "./builtins.zig";
import elf_ph from "./elf_program_headers.zig";
import macho_types from "./macho_types.zig";
import section from "./section.zig";

const NT_GNU_BUILD_ID: u32 = 3;
const GNU_NOTE_NAME: [4]u8 = [ 'G', 'N', 'U', 0 ];
const PE32_PLUS_MAGIC: u16 = 0x020b;
const IMAGE_DIRECTORY_ENTRY_DEBUG: usize = 6;
const IMAGE_DEBUG_TYPE_CODEVIEW: u32 = 2;
const CODE_VIEW_RSDS: [4]u8 = [ 'R', 'S', 'D', 'S' ];
const MAX_HEADER_BYTES: usize = 1 << 20;
const MAX_DESCRIPTION_BYTES: u64 = 1 << 20;
const DESCRIPTION_RECORD_HEAD: usize = 12;

pub err IdentityError {
    NoBuildId,
    UnrecognizedExecutable,
    Malformed,
}

pub fn identityErrorName(e: IdentityError): []const u8 {
    if (e == error.NoBuildId) return "NoBuildId";
    if (e == error.UnrecognizedExecutable) return "UnrecognizedExecutable";
    return "Malformed";
}

enum PeAddressing: u8 {
    file_offset,
    mapped_rva,
}

@c struct UuidCommand {
    cmd: u32,
    cmdsize: u32,
    uuid: [16]u8,
}

@packed struct DebugDirectoryEntry {
    characteristics: u32,
    time_date_stamp: u32,
    major_version: u16,
    minor_version: u16,
    kind: u32,
    size_of_data: u32,
    address_of_raw_data: u32,
    pointer_to_raw_data: u32,
}

@c struct CodeViewRecord {
    signature: [4]u8,
    guid: [16]u8,
    age: u32,
}

pub struct ByteRange {
    start: usize,
    end: usize,
}

pub const ExecFormat = enum(u8) {
    elf,
    macho,
    pe,
};

pub fn detectFormat(magic: []const u8): ExecFormat? {
    if (magic.len < 4) return null;
    if (magic[0] == 0x7f && magic[1] == 'E' && magic[2] == 'L' && magic[3] == 'F') return .elf;
    if (magic[0] == 'M' && magic[1] == 'Z') return .pe;
    const m32 = std.mem.readInt(u32, magic[0..4], .little);
    if (m32 == 0xFEEDFACF || m32 == 0xCFFAEDFE) return .macho;
    return null;
}

pub fn findFileIdentity(file: *builtins.ImageReader): ([16]u8)!IdentityError {
    let magic_buf = file.readBytes(0, 4) catch return error.UnrecognizedExecutable;
    const fmt = detectFormat(magic_buf.slice()) ?? return error.UnrecognizedExecutable;
    const id = switch (fmt) {
        .elf => findElfFileIdentity(file)?,
        .macho => findMachoFileIdentity(file)?,
        .pe => findCodeViewGuid(file, .file_offset)?,
    };
    return checkIdentity(id);
}

pub fn readRuntimeDescription(file: *builtins.ImageReader): RuntimeDescription!IdentityError {
    let img = section.SectionImage{ len: file.len, ctx: file.ctx, read_fn: file.read_fn };
    const loc = section.findKnownSection(&img, .RuntimeDescription) catch return error.Malformed;
    if (loc.size > MAX_DESCRIPTION_BYTES) return error.Malformed;
    const off = toUsize(loc.file_offset)?;
    const sz = toUsize(loc.size)?;
    let raw = file.readBytes(off, sz) catch return error.Malformed;
    return RuntimeDescription.fromBytes(move raw);
}

/// Owned runtime description section bytes with deterministic RAII cleanup.
pub struct RuntimeDescription {
    section_bytes: builtins.ImageBytes,

    const ENGINE: [8]u8 = [ 'B', 'U', 'N', 'A', 'O', 'T', 'R', 'T' ];
    const HOST: [8]u8 = [ 'B', 'U', 'N', 'A', 'O', 'T', 'H', 'O' ];
    const BUILTIN_TABLE: [8]u8 = [ 'B', 'U', 'N', 'A', 'O', 'T', 'T', 'B' ];
    const LEFT_OUT: [8]u8 = [ 'B', 'U', 'N', 'A', 'O', 'T', 'L', 'O' ];

    static fn fromBytes(move raw: builtins.ImageBytes): RuntimeDescription {
        return RuntimeDescription{ section_bytes: move raw };
    }

    fn imageFormTag(): u8? {
        const eng = _.record(ENGINE) ?? return null;
        if (eng.len <= 26) return null;
        const tag = eng[26];
        return if (tag == 0 || tag == 1) tag else null;
    }

    fn record(kind: [8]u8): ([]const u8)? {
        let rest = _.section_bytes.slice();
        while (rest.len >= DESCRIPTION_RECORD_HEAD) {
            // AddressSanitizer leaves a red zone behind each record, zeros in the file.
            let all_zero = true;
            let zi: usize = 0;
            while (zi < 8) : (zi += 1) {
                if (rest[zi] != 0) { all_zero = false; break; }
            }
            if (all_zero) {
                rest = rest[8..];
                continue;
            }
            const size = @as(usize, builtins.u32At(rest, 8));
            if (size < DESCRIPTION_RECORD_HEAD || size > rest.len) return null;
            if (std.mem.eql(u8, rest[0..8], kind[0..8])) {
                return rest[0..size];
            }
            const next_off = (size + 7) & ~@as(usize, 7);
            if (next_off > rest.len) return null;
            rest = rest[next_off..];
        }
        return null;
    }

    ~init() {
        _.section_bytes.~init();
    }
}

@c pub struct HostDescription {
    kind: [8]u8,
    size: u32,
    reserved: u32,
    revision: [40]u8,

    static fn init(rev: []const u8): HostDescription {
        let padded: [40]u8 = [0; 40];
        const copy_len = @min(rev.len, 40);
        if (copy_len > 0) @memcpy(padded[0..copy_len], rev[0..copy_len]);
        return HostDescription{
            kind: RuntimeDescription.HOST,
            size: @sizeOf(HostDescription),
            reserved: 0,
            revision: padded,
        };
    }

    static fn revisionIn(record: []const u8): ([]const u8)? {
        const off = @offsetOf(HostDescription, "revision");
        if (record.len < off + 40) return null;
        const rev = record[off .. off + 40];
        const length = std.mem.indexOfScalar(u8, rev, 0) ?? 40;
        return rev[0..length];
    }
}

pub struct LeftOutOfBuild {
    bits: u32 = 0,

    const FOREIGN_CALLS: u32 = 1 << 0;
    const CODE_FROM_STRINGS: u32 = 1 << 1;

    static fn read(record: []const u8): LeftOutOfBuild? {
        if (record.len < DESCRIPTION_RECORD_HEAD + 4) return null;
        return LeftOutOfBuild{ bits: builtins.u32At(record, DESCRIPTION_RECORD_HEAD) };
    }

    fn hasForeignCalls(): bool {
        return (_.bits & FOREIGN_CALLS) == 0;
    }

    fn hasCodeFromStrings(): bool {
        return (_.bits & CODE_FROM_STRINGS) == 0;
    }
}

// Sixteen zeros are the identity of the jsc shell and testaot, whose images Bun must not accept.
pub fn checkIdentity(id: [16]u8): ([16]u8)!IdentityError {
    let all_zero = true;
    for (b of id) {
        if (b != 0) { all_zero = false; break; }
    }
    if (all_zero) return error.NoBuildId;
    return id;
}

fn toUsize(value: u64): usize!IdentityError {
    if (value > @as(u64, std.math.maxInt(usize))) return error.Malformed;
    return @as(usize, @intCast(value));
}

fn readHeaders(file: *builtins.ImageReader, offset: usize, size: usize): builtins.ImageBytes!IdentityError {
    if (size > MAX_HEADER_BYTES) return error.Malformed;
    return file.readBytes(offset, size) catch return error.Malformed;
}

fn readPod(comptime T: type, bytes: []const u8): T {
    let out: T = undefined;
    @memcpy(std.mem.asBytes(&out), bytes[0..@sizeOf(T)]);
    return out;
}

fn readStructAt(comptime T: type, file: *builtins.ImageReader, offset: usize): T!IdentityError {
    let buf = readHeaders(file, offset, @sizeOf(T))?;
    return readPod(T, buf.slice());
}

fn noteAlignment(p_align: u64): usize {
    return if (p_align == 8) 8 else 4;
}

fn alignUpUsize(v: usize, a: usize): usize {
    return (v + a - 1) & ~(a - 1);
}

fn findNoteDescriptor(notes: []const u8, alignment: usize, want_name: []const u8, want_type: u32): ByteRange? {
    let off: usize = 0;
    while (off + 12 <= notes.len) {
        const namesz = @as(usize, builtins.u32At(notes, off));
        const descsz = @as(usize, builtins.u32At(notes, off + 4));
        const ntype = builtins.u32At(notes, off + 8);
        const name_start = off + 12;
        const name_end = name_start +| namesz;
        if (name_end > notes.len) return null;
        const desc_start = alignUpUsize(name_end, alignment);
        const desc_end = desc_start +| descsz;
        if (desc_end > notes.len) return null;
        if (ntype == want_type && std.mem.eql(u8, notes[name_start..name_end], want_name)) {
            return ByteRange{ start: desc_start, end: desc_end };
        }
        off = alignUpUsize(desc_end, alignment);
    }
    return null;
}

fn findBuildId(notes: []const u8, alignment: usize): ([16]u8)? {
    const desc = findNoteDescriptor(notes, alignment, GNU_NOTE_NAME[0..4], NT_GNU_BUILD_ID) ?? return null;
    if (desc.end - desc.start < 16) return null;
    let id: [16]u8 = undefined;
    @memcpy(id[0..16], notes[desc.start .. desc.start + 16]);
    return id;
}

fn findElfFileIdentity(file: *builtins.ImageReader): ([16]u8)!IdentityError {
    let ehdr_buf = readHeaders(file, 0, 64)?;
    const eh = ehdr_buf.slice();
    if (eh[4] != 2 || eh[5] != 1) return error.UnrecognizedExecutable;
    const e_phoff = std.mem.readInt(u64, eh[32..40], .little);
    const e_phentsize = std.mem.readInt(u16, eh[54..56], .little);
    const e_phnum = std.mem.readInt(u16, eh[56..58], .little);
    if (e_phnum > 0 && e_phentsize != 56) return error.Malformed;
    const ph_off = toUsize(e_phoff)?;
    let table = readHeaders(file, ph_off, @as(usize, e_phnum) * 56)?;
    const ts = table.slice();
    let i: usize = 0;
    while (i < @as(usize, e_phnum)) : (i += 1) {
        const seg = ts[i * 56 .. i * 56 + 56];
        const p_type = std.mem.readInt(u32, seg[0..4], .little);
        if (p_type != 4) continue;
        const p_offset = toUsize(std.mem.readInt(u64, seg[8..16], .little))?;
        const p_filesz = toUsize(std.mem.readInt(u64, seg[32..40], .little))?;
        const p_align = std.mem.readInt(u64, seg[48..56], .little);
        let notes = readHeaders(file, p_offset, p_filesz)?;
        if (found := findBuildId(notes.slice(), noteAlignment(p_align))) {
            return found;
        }
    }
    return error.NoBuildId;
}

/// Where an ELF file has the bytes of its GNU build ID that the 16-byte identity leaves out.
pub fn findRestOfGnuBuildId(file: *builtins.ImageReader): ByteRange? {
    let magic = file.readBytes(0, 4) catch return null;
    if (detectFormat(magic.slice()) != .elf) return null;
    let ehdr_buf = readHeaders(file, 0, 64) catch return null;
    const eh = ehdr_buf.slice();
    if (eh[4] != 2 || eh[5] != 1) return null;
    const e_phoff = toUsize(std.mem.readInt(u64, eh[32..40], .little)) catch return null;
    const e_phentsize = std.mem.readInt(u16, eh[54..56], .little);
    const e_phnum = std.mem.readInt(u16, eh[56..58], .little);
    if (e_phnum > 0 && e_phentsize != 56) return null;
    let table = readHeaders(file, e_phoff, @as(usize, e_phnum) * 56) catch return null;
    const ts = table.slice();
    let i: usize = 0;
    while (i < @as(usize, e_phnum)) : (i += 1) {
        const seg = ts[i * 56 .. i * 56 + 56];
        if (std.mem.readInt(u32, seg[0..4], .little) != 4) continue;
        const p_offset = toUsize(std.mem.readInt(u64, seg[8..16], .little)) catch return null;
        const p_filesz = toUsize(std.mem.readInt(u64, seg[32..40], .little)) catch return null;
        const p_align = std.mem.readInt(u64, seg[48..56], .little);
        let notes = readHeaders(file, p_offset, p_filesz) catch return null;
        if (desc := findNoteDescriptor(notes.slice(), noteAlignment(p_align), GNU_NOTE_NAME[0..4], NT_GNU_BUILD_ID)) {
            if (desc.end > desc.start + 16) {
                return ByteRange{ start: p_offset + desc.start + 16, end: p_offset + desc.end };
            }
        }
    }
    return null;
}

fn findMachoFileIdentity(file: *builtins.ImageReader): ([16]u8)!IdentityError {
    let hdr_buf = readHeaders(file, 0, 32)?;
    const hb = hdr_buf.slice();
    const ncmds = std.mem.readInt(u32, hb[16..20], .little);
    const sizeofcmds = @as(usize, std.mem.readInt(u32, hb[20..24], .little));
    let cmds = readHeaders(file, 32, sizeofcmds)?;
    return findUuid(ncmds, cmds.slice());
}

pub fn findUuid(command_count: u32, commands: []const u8): ([16]u8)!IdentityError {
    let visited: u32 = 0;
    let off: usize = 0;
    while (visited < command_count && off + 8 <= commands.len) {
        const cmd = std.mem.readInt(u32, commands[off..][0..4], .little);
        const cmdsize = @as(usize, std.mem.readInt(u32, commands[off + 4 ..][0..4], .little));
        if (cmdsize < 8 || off + cmdsize > commands.len) break;
        visited += 1;
        if (cmd == 0x1B && cmdsize >= @sizeOf(UuidCommand)) {
            const u = readPod(UuidCommand, commands[off .. off + @sizeOf(UuidCommand)]);
            return u.uuid;
        }
        off += cmdsize;
    }
    if (visited < command_count) return error.Malformed;
    return error.NoBuildId;
}

fn findCodeViewGuid(pe: *builtins.ImageReader, addressing: PeAddressing): ([16]u8)!IdentityError {
    let dos_buf = readHeaders(pe, 0, 64)?;
    const pe_off = @as(usize, std.mem.readInt(u32, dos_buf.slice()[60..64], .little));
    let pe_buf = readHeaders(pe, pe_off, 24)?;
    const ph = pe_buf.slice();
    if (!std.mem.eql(u8, ph[0..4], "PE\x00\x00")) return error.UnrecognizedExecutable;
    const num_sections = @as(usize, std.mem.readInt(u16, ph[6..8], .little));
    const opt_size = @as(usize, std.mem.readInt(u16, ph[20..22], .little));
    if (opt_size < 240) return error.UnrecognizedExecutable;
    const opt_off = pe_off + 24;
    let opt_buf = readHeaders(pe, opt_off, opt_size)?;
    const opt = opt_buf.slice();
    if (std.mem.readInt(u16, opt[0..2], .little) != PE32_PLUS_MAGIC) return error.UnrecognizedExecutable;
    const num_rva = @as(usize, std.mem.readInt(u32, opt[108..112], .little));
    const dir_base = 112 + IMAGE_DIRECTORY_ENTRY_DEBUG * 8;
    if (num_rva <= IMAGE_DIRECTORY_ENTRY_DEBUG || dir_base + 8 > opt.len) return error.NoBuildId;
    const dir_rva = std.mem.readInt(u32, opt[dir_base..][0..4], .little);
    const dir_size = @as(usize, std.mem.readInt(u32, opt[dir_base + 4 ..][0..4], .little));
    if (dir_size == 0) return error.NoBuildId;

    const dir_off: usize = switch (addressing) {
        .mapped_rva => @as(usize, dir_rva),
        .file_offset => {
            let secs = readHeaders(pe, opt_off + opt_size, num_sections * 40)?;
            findFileOffset(secs.slice(), dir_rva)?
        },
    };
    let entries_buf = readHeaders(pe, dir_off, dir_size)?;
    const entries = entries_buf.slice();
    const esize = @sizeOf(DebugDirectoryEntry);
    let eoff: usize = 0;
    while (eoff + esize <= entries.len) : (eoff += esize) {
        const entry = readPod(DebugDirectoryEntry, entries[eoff .. eoff + esize]);
        if (entry.kind != IMAGE_DEBUG_TYPE_CODEVIEW || @as(usize, entry.size_of_data) < @sizeOf(CodeViewRecord)) {
            continue;
        }
        const rec_off: usize = switch (addressing) {
            .mapped_rva => @as(usize, entry.address_of_raw_data),
            .file_offset => @as(usize, entry.pointer_to_raw_data),
        };
        const rec = readStructAt(CodeViewRecord, pe, rec_off)?;
        if (std.mem.eql(u8, rec.signature[0..4], CODE_VIEW_RSDS[0..4])) {
            return rec.guid;
        }
    }
    return error.NoBuildId;
}

fn findFileOffset(sections: []const u8, rva: u32): usize!IdentityError {
    let off: usize = 0;
    while (off + 40 <= sections.len) : (off += 40) {
        const s = sections[off .. off + 40];
        const v_size = std.mem.readInt(u32, s[8..12], .little);
        const v_addr = std.mem.readInt(u32, s[12..16], .little);
        const raw_size = std.mem.readInt(u32, s[16..20], .little);
        const raw_ptr = std.mem.readInt(u32, s[20..24], .little);
        if (rva >= v_addr) {
            const delta = rva - v_addr;
            if (delta < @max(v_size, raw_size)) {
                return @as(usize, raw_ptr) + @as(usize, delta);
            }
        }
    }
    return error.Malformed;
}
