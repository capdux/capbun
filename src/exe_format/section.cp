// Source: bun-v1.5.0 src/exe_format/section.rs | Eco: standalone
//! Cross-platform executable section locator for ELF64-LE, Mach-O 64-bit, and PE/COFF.
//! Finds known Bun sections (`.bun`, `.bun_builtins`, `.bun_trim`, `.bun_features`,
//! `.note.bun.build-id`, `.bun_aot`) via a bounds-checked streaming reader.

import bun from "bun";
import elf from "./elf.cp";
import cut_model from "./cut_model.cp";

const Elf64_Ehdr = elf.Elf64_Ehdr;
const Elf64_Shdr = elf.Elf64_Shdr;
const ExecutableFormat = cut_model.ExecutableFormat;

pub const MAGIC_SIZE: usize = 4;
pub const MH_MAGIC_64: u32 = 0xfeed_facf;
pub const LC_SEGMENT_64: u32 = 0x19;
pub const LC_UUID: u32 = 0x1b;
pub const PE_SIGNATURE: u32 = 0x0000_4550;
pub const DOS_SIGNATURE: u16 = 0x5a4d;

pub err SectionErr {
    UnrecognizedExecutable,
    MissingSection,
    Invalid,
}

pub enum SectionError: u8 {
    UnrecognizedExecutable = 0,
    MissingSection = 1,
    Invalid = 2,

    fn name(): []const u8 {
        return switch (_) {
            .UnrecognizedExecutable => "UnrecognizedExecutable",
            .MissingSection => "MissingSection",
            .Invalid => "Invalid",
        };
    }

    fn toErr(): SectionErr {
        return switch (_) {
            .UnrecognizedExecutable => error.UnrecognizedExecutable,
            .MissingSection => error.MissingSection,
            .Invalid => error.Invalid,
        };
    }
}

pub enum KnownSection: u8 {
    Payload = 0,
    BuiltinModules = 1,
    TrimTable = 2,
    RemovableFeatureState = 3,
    BuildId = 4,
    RuntimeDescription = 5,

    fn names(): SectionNames {
        return switch (_) {
            .Payload => SectionNames{
                elf_name: ".bun",
                macho_segment: "__BUN",
                macho_section: "__bun",
                pe_name: [ '.', 'b', 'u', 'n', 0, 0, 0, 0 ],
            },
            .BuiltinModules => SectionNames{
                elf_name: ".bun_builtins",
                macho_segment: "__TEXT",
                macho_section: "__bun_builtins",
                pe_name: [ '.', 'b', 'u', 'n', 'b', 'l', 't', 0 ],
            },
            .TrimTable => SectionNames{
                elf_name: ".bun_trim",
                macho_segment: "__TEXT",
                macho_section: "__bun_trim",
                pe_name: [ '.', 'b', 'u', 'n', 't', 'r', 'i', 'm' ],
            },
            .RemovableFeatureState => SectionNames{
                elf_name: ".bun_features",
                macho_segment: "__TEXT",
                macho_section: "__bun_features",
                pe_name: [ '.', 'b', 'u', 'n', 'f', 'e', 'a', 't' ],
            },
            .BuildId => SectionNames{
                elf_name: ".note.bun.build-id",
                macho_segment: "__TEXT",
                macho_section: "__bun_build_id",
                pe_name: [ '.', 'b', 'u', 'n', 'i', 'd', 0, 0 ],
            },
            .RuntimeDescription => SectionNames{
                elf_name: ".bun_aot",
                macho_segment: "__TEXT",
                macho_section: "__bun_aot",
                pe_name: [ '.', 'b', 'u', 'n', 'a', 'o', 't', 0 ],
            },
        };
    }
}

pub struct SectionNames {
    elf_name: []const u8,
    macho_segment: []const u8,
    macho_section: []const u8,
    pe_name: [8]u8,
}

pub struct SectionLocation {
    address: u64 = 0,
    file_offset: u64 = 0,
    size: u64 = 0,

    fn eql(other: SectionLocation): bool {
        return _.address == other.address &&
            _.file_offset == other.file_offset &&
            _.size == other.size;
    }
}

// --- On-disk Mach-O 64-bit & PE/COFF headers ---

@c pub struct MachHeader64 {
    magic: u32 = 0,
    cputype: i32 = 0,
    cpusubtype: i32 = 0,
    filetype: u32 = 0,
    ncmds: u32 = 0,
    sizeofcmds: u32 = 0,
    flags: u32 = 0,
    reserved: u32 = 0,
}

@c pub struct SegmentCommand64 {
    cmd: u32 = 0,
    cmdsize: u32 = 0,
    segname: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    vmaddr: u64 = 0,
    vmsize: u64 = 0,
    fileoff: u64 = 0,
    filesize: u64 = 0,
    maxprot: i32 = 0,
    initprot: i32 = 0,
    nsects: u32 = 0,
    flags: u32 = 0,
}

@c pub struct Section64 {
    sectname: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    segname: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    addr: u64 = 0,
    size: u64 = 0,
    offset: u32 = 0,
    @"align": u32 = 0,
    reloff: u32 = 0,
    nreloc: u32 = 0,
    flags: u32 = 0,
    reserved1: u32 = 0,
    reserved2: u32 = 0,
    reserved3: u32 = 0,

    fn sectNameEql(target: []const u8): bool {
        let local: [16]u8 = _.sectname;
        return std.mem.eql(u8, elf.sliceToNul(local[0..16]), target);
    }

    fn segNameEql(target: []const u8): bool {
        let local: [16]u8 = _.segname;
        return std.mem.eql(u8, elf.sliceToNul(local[0..16]), target);
    }
}

@c pub struct DosHeader {
    e_magic: u16 = 0,
    e_cblp: u16 = 0,
    e_cp: u16 = 0,
    e_crlc: u16 = 0,
    e_cparhdr: u16 = 0,
    e_minalloc: u16 = 0,
    e_maxalloc: u16 = 0,
    e_ss: u16 = 0,
    e_sp: u16 = 0,
    e_csum: u16 = 0,
    e_ip: u16 = 0,
    e_cs: u16 = 0,
    e_lfarlc: u16 = 0,
    e_ovno: u16 = 0,
    e_res: [4]u16 = [0, 0, 0, 0],
    e_oemid: u16 = 0,
    e_oeminfo: u16 = 0,
    e_res2: [10]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    e_lfanew: u32 = 0,
}

@c pub struct PeHeader {
    signature: u32 = 0,
    machine: u16 = 0,
    number_of_sections: u16 = 0,
    time_date_stamp: u32 = 0,
    pointer_to_symbol_table: u32 = 0,
    number_of_symbols: u32 = 0,
    size_of_optional_header: u16 = 0,
    characteristics: u16 = 0,
}

@c pub struct PeSectionHeader {
    name: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0],
    virtual_size: u32 = 0,
    virtual_address: u32 = 0,
    size_of_raw_data: u32 = 0,
    pointer_to_raw_data: u32 = 0,
    pointer_to_relocations: u32 = 0,
    pointer_to_line_numbers: u32 = 0,
    number_of_relocations: u16 = 0,
    number_of_line_numbers: u16 = 0,
    characteristics: u32 = 0,
}

// --- Format sniffing & streaming Image reader ---

pub fn detectExecutableFormat(magic: []const u8): ExecutableFormat? {
    if (magic.len >= 4 && std.mem.eql(u8, magic[0..4], elf.ELF_MAGIC)) {
        return .Elf;
    }
    if (magic.len >= 4) {
        const m = std.mem.readInt(u32, magic[0..4], .little);
        if (m == MH_MAGIC_64) return .MachO;
    }
    if (magic.len >= 2 && magic[0] == 'M' && magic[1] == 'Z') {
        return .Pe;
    }
    return null;
}

pub fn readBytesAt(bytes: []const u8, offset: usize, out: []u8): bool {
    if (offset > bytes.len || out.len > bytes.len - offset) return false;
    @memcpy(out, bytes[offset..offset + out.len]);
    return true;
}

pub const SectionReadFn = *const fn (ctx: *!?, offset: usize, out: []u8) bool;

/// Bounds-checked streaming executable image reader (analogous to Rust `builtins::Image`).
pub struct SectionImage {
    len: usize,
    ctx: *!?,
    read_fn: SectionReadFn,

    fn checkRange(offset: usize, count: usize): void!SectionErr {
        const res = @addWithOverflow(offset, count);
        if (res[1] != 0 || res[0] > _.len) return error.Invalid;
    }

    fn readBytes(*_, offset: usize, count: usize): elf.ElfByteBuf!SectionErr {
        _.checkRange(offset, count)?;
        let buf = elf.ElfByteBuf.initZeroed(count);
        if (!_.read_fn(_.ctx, offset, buf.sliceMut())) {
            return error.Invalid;
        }
        return buf;
    }

    fn readStructAt(*_, comptime T: type, offset: usize): T!SectionErr {
        const buf = _.readBytes(offset, @sizeOf(T))?;
        return elf.readStruct(T, buf.slice());
    }
}

fn u32At(bytes: []const u8, offset: usize): u32 {
    return std.mem.readInt(u32, bytes[offset..offset + 4][0..4], .little);
}

fn toUsize(v: u64): usize!SectionErr {
    if (v > @as(u64, std.math.maxInt(usize))) return error.Invalid;
    return @intCast(v);
}

/// Locates a known Bun section in an ELF64-LE, Mach-O 64-bit, or PE/COFF image.
pub fn findKnownSection(file: *SectionImage, section: KnownSection): SectionLocation!SectionErr {
    const names = section.names();
    const magic_len = @min(file.len, MAGIC_SIZE);
    const magic = file.readBytes(0, magic_len)?;
    const fmt = detectExecutableFormat(magic.slice()) ?? return error.UnrecognizedExecutable;
    return switch (fmt) {
        .Elf => findElf(file, names),
        .MachO => findMacho(file, names),
        .Pe => findPe(file, names),
    };
}

fn readElfShdr(file: *SectionImage, shoff: u64, index: usize): Elf64_Shdr!SectionErr {
    const base = toUsize(shoff)?;
    const prod = @mulWithOverflow(index, @sizeOf(Elf64_Shdr));
    if (prod[1] != 0) return error.Invalid;
    const off = @addWithOverflow(base, prod[0]);
    if (off[1] != 0) return error.Invalid;
    return file.readStructAt(Elf64_Shdr, off[0]);
}

fn findElf(file: *SectionImage, names: SectionNames): SectionLocation!SectionErr {
    if (file.len < @sizeOf(Elf64_Ehdr)) return error.UnrecognizedExecutable;
    const ehdr = file.readStructAt(Elf64_Ehdr, 0)?;
    if (ehdr.e_ident[4] != elf.ELFCLASS64 || ehdr.e_ident[5] != elf.ELFDATA2LSB) {
        return error.UnrecognizedExecutable;
    }
    if (ehdr.e_shstrndx >= ehdr.e_shnum) return error.MissingSection;

    const strtab_hdr = readElfShdr(file, ehdr.e_shoff, @as(usize, ehdr.e_shstrndx))?;
    const strtab_buf = file.readBytes(toUsize(strtab_hdr.sh_offset)?, toUsize(strtab_hdr.sh_size)?)?;
    const strtab = strtab_buf.slice();

    let i: usize = 0;
    const shnum: usize = @as(usize, ehdr.e_shnum);
    while (i < shnum) : (i += 1) {
        const s = readElfShdr(file, ehdr.e_shoff, i)?;
        const name_off: usize = @as(usize, s.sh_name);
        if (name_off >= strtab.len) continue;
        if (std.mem.eql(u8, elf.sliceToNul(strtab[name_off..]), names.elf_name)) {
            if (s.sh_type == elf.SHT_NOBITS) return error.Invalid;
            file.checkRange(toUsize(s.sh_offset)?, toUsize(s.sh_size)?)?;
            return SectionLocation{
                address: s.sh_addr,
                file_offset: s.sh_offset,
                size: s.sh_size,
            };
        }
    }
    return error.MissingSection;
}

fn findMacho(file: *SectionImage, names: SectionNames): SectionLocation!SectionErr {
    const header = file.readStructAt(MachHeader64, 0)?;
    let offset: usize = @sizeOf(MachHeader64);
    let c: u32 = 0;
    while (c < header.ncmds) : (c += 1) {
        const cmd_buf = file.readBytes(offset, 8)?;
        const cmd = u32At(cmd_buf.slice(), 0);
        const cmdsize: usize = @as(usize, u32At(cmd_buf.slice(), 4));
        if (cmdsize < 8) return error.Invalid;

        if (cmd == LC_SEGMENT_64) {
            const seg = file.readStructAt(SegmentCommand64, offset)?;
            let sect_offset = offset + @sizeOf(SegmentCommand64);
            let s_idx: u32 = 0;
            while (s_idx < seg.nsects) : (s_idx += 1) {
                if (sect_offset + @sizeOf(Section64) > offset + cmdsize) {
                    return error.Invalid;
                }
                const sect = file.readStructAt(Section64, sect_offset)?;
                if (sect.sectNameEql(names.macho_section) && sect.segNameEql(names.macho_segment)) {
                    file.checkRange(@as(usize, sect.offset), toUsize(sect.size)?)?;
                    return SectionLocation{
                        address: sect.addr,
                        file_offset: @as(u64, sect.offset),
                        size: sect.size,
                    };
                }
                sect_offset += @sizeOf(Section64);
            }
        }
        const next_off = @addWithOverflow(offset, cmdsize);
        if (next_off[1] != 0) return error.Invalid;
        offset = next_off[0];
    }
    return error.MissingSection;
}

fn findPe(file: *SectionImage, names: SectionNames): SectionLocation!SectionErr {
    const dos = file.readStructAt(DosHeader, 0)?;
    const pe_offset: usize = @as(usize, dos.e_lfanew);
    const pe = file.readStructAt(PeHeader, pe_offset)?;
    if (pe.signature != PE_SIGNATURE) return error.UnrecognizedExecutable;

    const hdr_plus_opt = @sizeOf(PeHeader) + @as(usize, pe.size_of_optional_header);
    const off_res = @addWithOverflow(pe_offset, hdr_plus_opt);
    if (off_res[1] != 0) return error.Invalid;
    let offset: usize = off_res[0];

    let i: u16 = 0;
    while (i < pe.number_of_sections) : (i += 1) {
        const s = file.readStructAt(PeSectionHeader, offset)?;
        if (std.mem.eql(u8, s.name[0..8], names.pe_name[0..8])) {
            const len: u32 = if (s.virtual_size != 0)
                @min(s.virtual_size, s.size_of_raw_data)
            else
                s.size_of_raw_data;
            file.checkRange(@as(usize, s.pointer_to_raw_data), @as(usize, len))?;
            return SectionLocation{
                address: @as(u64, s.virtual_address),
                file_offset: @as(u64, s.pointer_to_raw_data),
                size: @as(u64, len),
            };
        }
        offset += @sizeOf(PeSectionHeader);
    }
    return error.MissingSection;
}

// --- Slice-backed convenience wrapper & self-verification helpers ---

struct SliceReaderCtx {
    bytes: []const u8,
    readable_limit: usize,
}

fn sliceReaderCallback(raw_ctx: *!?, offset: usize, out: []u8): bool {
    const ctx_ptr = raw_ctx ?? return false;
    const ctx: *const SliceReaderCtx! = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    const limit = unsafe { ctx.readable_limit };
    const bytes = unsafe { ctx.bytes };
    return offset < limit && readBytesAt(bytes, offset, out);
}

pub fn findKnownSectionInBytes(bytes: []const u8, section: KnownSection): SectionLocation!SectionErr {
    return findKnownSectionWithLimit(bytes, std.math.maxInt(usize), section);
}

pub fn findKnownSectionWithLimit(
    bytes: []const u8,
    readable_limit: usize,
    section: KnownSection,
): SectionLocation!SectionErr {
    let ctx = SliceReaderCtx{ bytes: bytes, readable_limit: readable_limit };
    let img = SectionImage{
        len: bytes.len,
        ctx: unsafe { @ptrCast(&ctx) },
        read_fn: sliceReaderCallback,
    };
    return findKnownSection(&img, section);
}

// --- Toy image builders mirroring `section.rs::tests` ---

const TOY_FILE_SIZE: usize = 0x3000;
const ELF_STRTAB_OFFSET: usize = 0x800;
const MACHO_UUID_OFFSET: usize = @sizeOf(MachHeader64);
const MACHO_UUID_SIZE: usize = 24;
const PE_HEADER_OFFSET: usize = 0x80;
const PE_OPT_HEADER_SIZE: usize = 240;
const PE_SECT_TABLE_OFFSET: usize = PE_HEADER_OFFSET + @sizeOf(PeHeader) + PE_OPT_HEADER_SIZE;
const PE_FILE_ALIGN: u64 = 0x200;

struct ToySectionSpec {
    section: KnownSection,
    location: SectionLocation,
}

const TOY_SPECS: [4]ToySectionSpec = [
    ToySectionSpec{
        section: .BuiltinModules,
        location: SectionLocation{ address: 0x40_5000, file_offset: 0x1000, size: 0x320 },
    },
    ToySectionSpec{
        section: .TrimTable,
        location: SectionLocation{ address: 0x40_6000, file_offset: 0x1400, size: 0x1f8 },
    },
    ToySectionSpec{
        section: .RemovableFeatureState,
        location: SectionLocation{ address: 0x40_7000, file_offset: 0x1800, size: 0x218 },
    },
    ToySectionSpec{
        section: .Payload,
        location: SectionLocation{ address: 0x40_9000, file_offset: 0x2000, size: 0x18 },
    },
];

fn padMachoName(name: []const u8): [16]u8 {
    let padded: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const n = @min(name.len, 16);
    @memcpy(padded[0..n], name[0..n]);
    return padded;
}

fn buildToyElf(specs: []const ToySectionSpec): elf.ElfByteBuf {
    let bytes = elf.ElfByteBuf.initZeroed(TOY_FILE_SIZE);
    let data = bytes.sliceMut();
    let names = elf.ElfByteBuf.init();
    names.appendSlice("\x00");

    let sh_idx: usize = 1;
    for (spec of specs) {
        let sh = Elf64_Shdr.zeroed();
        sh.sh_name = @intCast(names.len());
        sh.sh_type = elf.SHT_PROGBITS;
        sh.sh_addr = spec.location.address;
        sh.sh_offset = spec.location.file_offset;
        sh.sh_size = spec.location.size;
        const off = @sizeOf(Elf64_Ehdr) + sh_idx * @sizeOf(Elf64_Shdr);
        elf.writeStruct(Elf64_Shdr, data[off..off + @sizeOf(Elf64_Shdr)], sh);
        names.appendSlice(spec.section.names().elf_name);
        names.appendSlice("\x00");
        sh_idx += 1;
    }

    let strtab_sh = Elf64_Shdr.zeroed();
    strtab_sh.sh_name = @intCast(names.len());
    names.appendSlice(".shstrtab\x00");
    strtab_sh.sh_type = elf.SHT_STRTAB;
    strtab_sh.sh_offset = ELF_STRTAB_OFFSET;
    strtab_sh.sh_size = @as(u64, names.len());
    const str_off = @sizeOf(Elf64_Ehdr) + sh_idx * @sizeOf(Elf64_Shdr);
    elf.writeStruct(Elf64_Shdr, data[str_off..str_off + @sizeOf(Elf64_Shdr)], strtab_sh);

    let ehdr = Elf64_Ehdr.zeroed();
    @memcpy(ehdr.e_ident[0..6], "\x7fELF\x02\x01");
    ehdr.e_shoff = @sizeOf(Elf64_Ehdr);
    ehdr.e_shentsize = @sizeOf(Elf64_Shdr);
    ehdr.e_shnum = @intCast(sh_idx + 1);
    ehdr.e_shstrndx = @intCast(sh_idx);
    elf.writeStruct(Elf64_Ehdr, data, ehdr);
    @memcpy(data[ELF_STRTAB_OFFSET..ELF_STRTAB_OFFSET + names.len()], names.slice());
    return bytes;
}

fn buildToyMacho(specs: []const ToySectionSpec): elf.ElfByteBuf {
    let bytes = elf.ElfByteBuf.initZeroed(TOY_FILE_SIZE);
    let data = bytes.sliceMut();

    std.mem.writeInt(u32, data[MACHO_UUID_OFFSET..MACHO_UUID_OFFSET + 4], LC_UUID, .little);
    std.mem.writeInt(u32, data[MACHO_UUID_OFFSET + 4..MACHO_UUID_OFFSET + 8], MACHO_UUID_SIZE, .little);

    const seg_off = MACHO_UUID_OFFSET + MACHO_UUID_SIZE;
    const sect_base = seg_off + @sizeOf(SegmentCommand64);
    const cmd_size = @sizeOf(SegmentCommand64) + specs.len * @sizeOf(Section64);
    let cmd = SegmentCommand64{};
    cmd.cmd = LC_SEGMENT_64;
    cmd.cmdsize = @intCast(cmd_size);
    cmd.segname = padMachoName("__TEXT");
    cmd.nsects = @intCast(specs.len);
    elf.writeStruct(SegmentCommand64, data[seg_off..seg_off + @sizeOf(SegmentCommand64)], cmd);

    let idx: usize = 0;
    for (spec of specs) {
        const sn = spec.section.names();
        let sect = Section64{};
        sect.sectname = padMachoName(sn.macho_section);
        sect.segname = padMachoName(sn.macho_segment);
        sect.addr = spec.location.address;
        sect.size = spec.location.size;
        sect.offset = @intCast(spec.location.file_offset);
        const s_off = sect_base + idx * @sizeOf(Section64);
        elf.writeStruct(Section64, data[s_off..s_off + @sizeOf(Section64)], sect);
        idx += 1;
    }

    let hdr = MachHeader64{};
    hdr.magic = MH_MAGIC_64;
    hdr.ncmds = 2;
    hdr.sizeofcmds = @intCast(MACHO_UUID_SIZE + cmd_size);
    elf.writeStruct(MachHeader64, data, hdr);
    return bytes;
}

fn buildToyPe(specs: []const ToySectionSpec): elf.ElfByteBuf {
    let bytes = elf.ElfByteBuf.initZeroed(TOY_FILE_SIZE);
    let data = bytes.sliceMut();

    let dos = DosHeader{};
    dos.e_magic = DOS_SIGNATURE;
    dos.e_lfanew = PE_HEADER_OFFSET;
    elf.writeStruct(DosHeader, data, dos);

    let pe = PeHeader{};
    pe.signature = PE_SIGNATURE;
    pe.number_of_sections = @intCast(specs.len);
    pe.size_of_optional_header = PE_OPT_HEADER_SIZE;
    elf.writeStruct(PeHeader, data[PE_HEADER_OFFSET..PE_HEADER_OFFSET + @sizeOf(PeHeader)], pe);

    let idx: usize = 0;
    for (spec of specs) {
        let sh = PeSectionHeader{};
        sh.name = spec.section.names().pe_name;
        sh.virtual_size = @intCast(spec.location.size);
        sh.virtual_address = @intCast(spec.location.address);
        sh.size_of_raw_data = @intCast(elf.alignUp(spec.location.size, PE_FILE_ALIGN));
        sh.pointer_to_raw_data = @intCast(spec.location.file_offset);
        const off = PE_SECT_TABLE_OFFSET + idx * @sizeOf(PeSectionHeader);
        elf.writeStruct(PeSectionHeader, data[off..off + @sizeOf(PeSectionHeader)], sh);
        idx += 1;
    }
    return bytes;
}

/// Verifies ELF64, Mach-O 64, and PE/COFF section discovery on all known Bun sections.
pub fn verifySectionLocatorAllFormats(): bool {
    const elf_img = buildToyElf(TOY_SPECS[0..4]);
    const macho_img = buildToyMacho(TOY_SPECS[0..4]);
    const pe_img = buildToyPe(TOY_SPECS[0..4]);

    for (spec of TOY_SPECS) {
        const e_loc = findKnownSectionInBytes(elf_img.slice(), spec.section) catch return false;
        if (!e_loc.eql(spec.location)) return false;
        const m_loc = findKnownSectionInBytes(macho_img.slice(), spec.section) catch return false;
        if (!m_loc.eql(spec.location)) return false;
        const p_loc = findKnownSectionInBytes(pe_img.slice(), spec.section) catch return false;
        if (!p_loc.eql(spec.location)) return false;
    }

    let short_invalid = false;
    * = findKnownSectionWithLimit(elf_img.slice(), 1, .TrimTable) catch e => {
        short_invalid = (e == error.Invalid);
        SectionLocation{}
    };
    if (!short_invalid) return false;

    let script_unrec = false;
    * = findKnownSectionInBytes("#!/bin/sh\n", .TrimTable) catch e => {
        script_unrec = (e == error.UnrecognizedExecutable);
        SectionLocation{}
    };
    return script_unrec;
}
