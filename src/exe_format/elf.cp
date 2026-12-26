// Source: bun-v1.5.0 src/exe_format/elf.rs | Eco: standalone
//! ELF file manipulation for `bun build --compile` on Linux.
//!
//! Finds the `.bun` ELF section and normalizes Nix/Guix `PT_INTERP` paths to
//! portable FHS paths. Must work on any host platform (macOS, Windows, Linux)
//! for cross-compilation.

import bun from "bun";
import builtin from "builtin";

// --- ELF64 constants (defined locally for cross-platform use) ---

pub const EI_CLASS: usize = 4;
pub const EI_DATA: usize = 5;
pub const ELFCLASS64: u8 = 2;
pub const ELFDATA2LSB: u8 = 1;

pub const PT_NULL: u32 = 0;
pub const PT_LOAD: u32 = 1;
pub const PT_DYNAMIC: u32 = 2;
pub const PT_INTERP: u32 = 3;
pub const PT_NOTE: u32 = 4;
pub const PT_PHDR: u32 = 6;

pub const PF_X: u32 = 1;
pub const PF_W: u32 = 2;
pub const PF_R: u32 = 4;

pub const SHT_NULL: u32 = 0;
pub const SHT_PROGBITS: u32 = 1;
pub const SHT_SYMTAB: u32 = 2;
pub const SHT_STRTAB: u32 = 3;
pub const SHT_RELA: u32 = 4;
pub const SHT_DYNAMIC: u32 = 6;
pub const SHT_NOTE: u32 = 7;
pub const SHT_NOBITS: u32 = 8;
pub const SHT_RELR: u32 = 19;

pub const SHN_LORESERVE: usize = 0xff00;
pub const STT_FUNC: u8 = 2;
pub const SHF_WRITE: u64 = 0x1;
pub const SHF_ALLOC: u64 = 0x2;
pub const SHF_EXECINSTR: u64 = 0x4;
pub const SHF_TLS: u64 = 0x400;

pub const EM_PPC64: u16 = 21;
pub const EM_X86_64: u16 = 62;
pub const EM_AARCH64: u16 = 183;

pub const ELF_MAGIC = "\x7fELF";
pub const BUN_PAYLOAD_SECTION = ".bun";
const INTERP_SECTION_NAME = ".interp";
const NIX_STORE_PREFIX = "/nix/store/";
const GNU_STORE_PREFIX = "/gnu/store/";

// --- Error definitions ---

pub err ElfErr {
    InvalidElfFile,
    Not64Bit,
    NotLittleEndian,
    BunSectionNotFound,
    NoWritableLoadSegment,
    NewVaddrCollides,
    BunSectionAlreadyWritten,
}

pub enum ElfError: u8 {
    InvalidElfFile = 0,
    Not64Bit = 1,
    NotLittleEndian = 2,
    BunSectionNotFound = 3,
    NoWritableLoadSegment = 4,
    NewVaddrCollides = 5,
    BunSectionAlreadyWritten = 6,

    fn name(): []const u8 {
        return switch (_) {
            .InvalidElfFile => "InvalidElfFile",
            .Not64Bit => "Not64Bit",
            .NotLittleEndian => "NotLittleEndian",
            .BunSectionNotFound => "BunSectionNotFound",
            .NoWritableLoadSegment => "NoWritableLoadSegment",
            .NewVaddrCollides => "NewVaddrCollides",
            .BunSectionAlreadyWritten => "BunSectionAlreadyWritten",
        };
    }

    fn toErr(): ElfErr {
        return switch (_) {
            .InvalidElfFile => error.InvalidElfFile,
            .Not64Bit => error.Not64Bit,
            .NotLittleEndian => error.NotLittleEndian,
            .BunSectionNotFound => error.BunSectionNotFound,
            .NoWritableLoadSegment => error.NoWritableLoadSegment,
            .NewVaddrCollides => error.NewVaddrCollides,
            .BunSectionAlreadyWritten => error.BunSectionAlreadyWritten,
        };
    }
}

// --- ELF64 on-disk C-ABI structures ---

@c pub struct Elf64_Ehdr {
    e_ident: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    e_type: u16 = 0,
    e_machine: u16 = 0,
    e_version: u32 = 0,
    e_entry: u64 = 0,
    e_phoff: u64 = 0,
    e_shoff: u64 = 0,
    e_flags: u32 = 0,
    e_ehsize: u16 = 0,
    e_phentsize: u16 = 0,
    e_phnum: u16 = 0,
    e_shentsize: u16 = 0,
    e_shnum: u16 = 0,
    e_shstrndx: u16 = 0,

    static fn zeroed(): Elf64_Ehdr {
        return std.mem.zeroes(Elf64_Ehdr);
    }
}

@c pub struct Elf64_Phdr {
    p_type: u32 = 0,
    p_flags: u32 = 0,
    p_offset: u64 = 0,
    p_vaddr: u64 = 0,
    p_paddr: u64 = 0,
    p_filesz: u64 = 0,
    p_memsz: u64 = 0,
    p_align: u64 = 0,

    static fn zeroed(): Elf64_Phdr {
        return std.mem.zeroes(Elf64_Phdr);
    }
}

@c pub struct Elf64_Shdr {
    sh_name: u32 = 0,
    sh_type: u32 = 0,
    sh_flags: u64 = 0,
    sh_addr: u64 = 0,
    sh_offset: u64 = 0,
    sh_size: u64 = 0,
    sh_link: u32 = 0,
    sh_info: u32 = 0,
    sh_addralign: u64 = 0,
    sh_entsize: u64 = 0,

    static fn zeroed(): Elf64_Shdr {
        return std.mem.zeroes(Elf64_Shdr);
    }
}

/// Information describing the `.bun` payload section inside an ELF binary.
pub struct BunSectionInfo {
    /// File offset of the .bun section's data (sh_offset).
    file_offset: u64 = 0,
    /// Virtual address of the .bun section (sh_addr).
    vaddr: u64 = 0,
    /// Size of the .bun section (sh_size).
    size: u64 = 0,
    /// Index of the .bun section in the section header table.
    section_index: u16 = 0,
}

/// Owned RAII byte buffer isolating raw allocator calls inside `unsafe {}` and `~init()`.
pub struct ElfByteBuf {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ElfByteBuf {
        return ElfByteBuf{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    static fn fromSlice(src: []const u8): ElfByteBuf {
        let buf = ElfByteBuf.init();
        if (src.len > 0) {
            buf.reserve(src.len);
            unsafe { @memcpy(buf.ptr[0..src.len], src); }
            buf.len_val = src.len;
        }
        return buf;
    }

    static fn initZeroed(count: usize): ElfByteBuf {
        let buf = ElfByteBuf.init();
        if (count > 0) {
            buf.reserve(count);
            unsafe { @memset(buf.ptr[0..count], 0); }
            buf.len_val = count;
        }
        return buf;
    }

    fn len(): usize { return _.len_val; }

    fn slice(): []const u8 {
        if (_.len_val == 0) return "";
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn sliceMut(*_): []u8 {
        if (_.len_val == 0) {
            let empty: [0]u8 = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val;
        while (new_cap < needed) {
            new_cap = @max(new_cap * 2, needed);
        }
        unsafe {
            const mem = if (_.cap_val == 0)
                bun.handleOom(bun.default_allocator.alloc(u8, new_cap))
            else
                bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }

    fn appendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        _.reserve(_.len_val + data.len);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + data.len], data); }
        _.len_val += data.len;
    }

    fn resizeZeroed(*_, new_len: usize) {
        if (new_len > _.len_val) {
            _.reserve(new_len);
            unsafe { @memset(_.ptr[_.len_val..new_len], 0); }
        }
        _.len_val = new_len;
    }

    pub fn deinit(*_) {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

// --- POD & byte helpers ---

pub fn readStruct(comptime T: type, bytes: []const u8): T {
    let out: T = undefined;
    const dst = std.mem.asBytes(&out);
    @memcpy(dst, bytes[0..@sizeOf(T)]);
    return out;
}

pub fn writeStruct(comptime T: type, bytes: []u8, value: T) {
    let tmp = value;
    const src = std.mem.asBytes(&tmp);
    @memcpy(bytes[0..@sizeOf(T)], src);
}

pub fn readEhdr(data: []const u8): Elf64_Ehdr {
    return readStruct(Elf64_Ehdr, data[0..@sizeOf(Elf64_Ehdr)]);
}

pub fn writeU64Le(bytes: []u8, value: u64) {
    std.mem.writeInt(u64, bytes[0..8], value, .little);
}

pub fn readU64Le(bytes: []const u8): u64 {
    return std.mem.readInt(u64, bytes[0..8], .little);
}

pub fn sliceToNul(bytes: []const u8): []const u8 {
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        if (bytes[i] == 0) return bytes[0..i];
    }
    return bytes;
}

pub fn alignUp(value: u64, alignment: u64): u64 {
    if (alignment <= 1) return value;
    const rem = value % alignment;
    if (rem == 0) return value;
    return value + (alignment - rem);
}

/// Full ELF64-LE header validation (magic + class + endian).
/// Strict check used before parsing program/section headers — NOT a format sniff.
pub fn validateElf64Le(data: []const u8): void!ElfErr {
    if (data.len < @sizeOf(Elf64_Ehdr)) {
        return error.InvalidElfFile;
    }
    if (!std.mem.eql(u8, data[0..4], ELF_MAGIC)) {
        return error.InvalidElfFile;
    }
    if (data[EI_CLASS] != ELFCLASS64) {
        return error.Not64Bit;
    }
    if (data[EI_DATA] != ELFDATA2LSB) {
        return error.NotLittleEndian;
    }
}

struct InterpEntry {
    basename: []const u8,
    fhs_path: []const u8,
}

const INTERP_MAP: [4]InterpEntry = [
    InterpEntry{ basename: "ld-linux-x86-64.so.2", fhs_path: "/lib64/ld-linux-x86-64.so.2" },
    InterpEntry{ basename: "ld-linux-aarch64.so.1", fhs_path: "/lib/ld-linux-aarch64.so.1" },
    InterpEntry{ basename: "ld-musl-x86_64.so.1", fhs_path: "/lib/ld-musl-x86_64.so.1" },
    InterpEntry{ basename: "ld-musl-aarch64.so.1", fhs_path: "/lib/ld-musl-aarch64.so.1" },
];

fn lookupFhsInterp(basename: []const u8): ([]const u8)? {
    for (entry of INTERP_MAP) {
        if (std.mem.eql(u8, basename, entry.basename)) {
            return entry.fhs_path;
        }
    }
    return null;
}

fn lastIndexOfByte(haystack: []const u8, needle: u8): usize? {
    let i: usize = haystack.len;
    while (i > 0) {
        i -= 1;
        if (haystack[i] == needle) return i;
    }
    return null;
}

fn hasNixOrGnuPrefix(path: []const u8): bool {
    return std.mem.startsWith(u8, path, NIX_STORE_PREFIX) ||
        std.mem.startsWith(u8, path, GNU_STORE_PREFIX);
}

// --- Nix/Guix host interpreter detection (cached atomic tristate) ---

const TRISTATE_UNKNOWN: u8 = 0;
const TRISTATE_NO: u8 = 1;
const TRISTATE_YES: u8 = 2;

let g_nix_host_tristate: std.atomic.Value(u8) = std.atomic.Value(u8).init(TRISTATE_UNKNOWN);

fn selfInterpIsNixStore(): bool {
    let buf: [4096]u8 = undefined;
    const file = std.fs.openFileAbsolute("/proc/self/exe", .{}) catch return false;
    defer file.close();
    const n = file.read(&buf) catch return false;
    const data = buf[0..n];
    validateElf64Le(data) catch return false;

    const ehdr = readEhdr(data);
    const phdr_size: u64 = @sizeOf(Elf64_Phdr);
    const phdr_bytes = @as(u64, ehdr.e_phnum) *| phdr_size;
    const table_end = ehdr.e_phoff +| phdr_bytes;
    if (table_end > @as(u64, data.len)) return false;

    let i: usize = 0;
    const phnum: usize = @as(usize, ehdr.e_phnum);
    const phdr_sz: usize = @sizeOf(Elf64_Phdr);
    while (i < phnum) : (i += 1) {
        const off: usize = @as(usize, @intCast(ehdr.e_phoff)) + i * phdr_sz;
        const phdr = readStruct(Elf64_Phdr, data[off..off + phdr_sz]);
        if (phdr.p_type != PT_INTERP) continue;

        if (phdr.p_offset > @as(u64, data.len) || phdr.p_filesz > @as(u64, data.len) - phdr.p_offset) {
            return false;
        }
        const interp_off: usize = @intCast(phdr.p_offset);
        const interp_sz: usize = @intCast(phdr.p_filesz);
        const interp = sliceToNul(data[interp_off..interp_off + interp_sz]);
        return hasNixOrGnuPrefix(interp);
    }
    return false;
}

fn checkPathExists(path: []const u8): bool {
    std.fs.accessAbsolute(path, .{}) catch return false;
    return true;
}

fn checkDirExists(path: []const u8): bool {
    let dir = std.fs.openDirAbsolute(path, .{}) catch return false;
    dir.close();
    return true;
}

fn checkNixHost(): bool {
    if (val := std.posix.getenv("BUN_DEBUG_FORCE_NIX_HOST")) {
        if (val.len > 0 && !std.mem.eql(u8, val, "0") && !std.mem.eql(u8, val, "false")) {
            return true;
        }
    }
    if (selfInterpIsNixStore()) return true;
    if (checkPathExists("/etc/NIXOS")) return true;
    if (checkDirExists("/gnu/store")) return true;
    return false;
}

/// True iff the host bun is running on is managed by Nix or Guix.
/// Always `false` on non-Linux/Android hosts so cross-compilation normalizes for portability.
pub fn hostUsesNixStoreInterpreter(): bool {
    if (builtin.os.tag != .linux) {
        return false;
    }
    const cached = g_nix_host_tristate.load(.acquire);
    if (cached == TRISTATE_NO) return false;
    if (cached == TRISTATE_YES) return true;

    const result = checkNixHost();
    g_nix_host_tristate.store(if (result) TRISTATE_YES else TRISTATE_NO, .release);
    return result;
}

// --- ElfFile owner ---

pub struct ElfFile {
    data: ElfByteBuf,

    /// Validates `bytes` as ELF64-LE and clones them into an owned `ElfFile`.
    static fn init(bytes: []const u8): ElfFile!ElfErr {
        validateElf64Le(bytes)?;
        return ElfFile{ data: ElfByteBuf.fromSlice(bytes) };
    }

    /// Validates and takes ownership of an existing `ElfByteBuf` without copying.
    static fn initOwned(move buf: ElfByteBuf): ElfFile!ElfErr {
        validateElf64Le(buf.slice())?;
        return ElfFile{ data: move buf };
    }

    fn slice(): []const u8 { return _.data.slice(); }
    fn len(): usize { return _.data.len(); }
    fn dataMut(*_): []u8 { return _.data.sliceMut(); }

    /// If `PT_INTERP` points into a Nix/Guix store path, rewrite it in-place to the
    /// standard FHS path unless the host itself runs on Nix/Guix.
    fn normalizeInterpreter(*_) {
        if (hostUsesNixStoreInterpreter()) return;

        const data_len = _.data.len();
        if (data_len < @sizeOf(Elf64_Ehdr)) return;
        const ehdr = readEhdr(_.data.slice());
        const phdr_size: usize = @sizeOf(Elf64_Phdr);

        const phdr_table_end = ehdr.e_phoff +| (@as(u64, ehdr.e_phnum) *| @as(u64, phdr_size));
        if (phdr_table_end > @as(u64, data_len)) return;

        let i: usize = 0;
        const phnum: usize = @as(usize, ehdr.e_phnum);
        while (i < phnum) : (i += 1) {
            const phdr_offset: usize = @as(usize, @intCast(ehdr.e_phoff)) + i * phdr_size;
            const phdr = readStruct(Elf64_Phdr, _.data.slice()[phdr_offset..phdr_offset + phdr_size]);
            if (phdr.p_type != PT_INTERP) continue;

            if (phdr.p_offset > @as(u64, data_len) || phdr.p_filesz > @as(u64, data_len) - phdr.p_offset) {
                return;
            }
            const interp_offset: usize = @intCast(phdr.p_offset);
            const interp_filesz: usize = @intCast(phdr.p_filesz);

            const current = sliceToNul(_.data.slice()[interp_offset..interp_offset + interp_filesz]);
            if (!hasNixOrGnuPrefix(current)) return;

            const last_slash = lastIndexOfByte(current, '/') ?? return;
            const basename = current[last_slash + 1..];
            const replacement = lookupFhsInterp(basename) ?? return;

            if (replacement.len + 1 > interp_filesz) return;

            const mut_data = _.data.sliceMut();
            const interp_region = mut_data[interp_offset..interp_offset + interp_filesz];
            @memcpy(interp_region[0..replacement.len], replacement);
            @memset(interp_region[replacement.len..], 0);

            const new_size: u64 = @as(u64, replacement.len) + 1;
            // p_filesz @ +32, p_memsz @ +40 in Elf64_Phdr
            writeU64Le(mut_data[phdr_offset + 32..phdr_offset + 40], new_size);
            writeU64Le(mut_data[phdr_offset + 40..phdr_offset + 48], new_size);

            _.updateInterpSectionSize(ehdr, new_size);
            return;
        }
    }

    /// Best-effort: keep the `.interp` section header's `sh_size` consistent with
    /// the rewritten `PT_INTERP` so `readelf -S` shows accurate metadata.
    fn updateInterpSectionSize(*_, ehdr: Elf64_Ehdr, new_size: u64) {
        const shdr_size: usize = @sizeOf(Elf64_Shdr);
        const shnum = ehdr.e_shnum;
        const data_len = _.data.len();
        if (shnum == 0 || ehdr.e_shstrndx >= shnum) return;

        const shdr_table_end = ehdr.e_shoff +| (@as(u64, shnum) *| @as(u64, shdr_size));
        if (shdr_table_end > @as(u64, data_len)) return;

        const strtab_shdr = _.readShdr(ehdr.e_shoff, ehdr.e_shstrndx);
        const strtab_end = strtab_shdr.sh_offset +| strtab_shdr.sh_size;
        if (strtab_end > @as(u64, data_len)) return;

        const strtab_off: usize = @intCast(strtab_shdr.sh_offset);
        const strtab_len: usize = @intCast(strtab_shdr.sh_size);

        let i: u16 = 0;
        while (i < shnum) : (i += 1) {
            const shdr = _.readShdr(ehdr.e_shoff, i);
            if (@as(usize, shdr.sh_name) >= strtab_len) continue;
            const strtab = _.data.slice()[strtab_off..strtab_off + strtab_len];
            const name = sliceToNul(strtab[@as(usize, shdr.sh_name)..]);
            if (!std.mem.eql(u8, name, INTERP_SECTION_NAME)) continue;

            // sh_size @ +32 in Elf64_Shdr
            const shdr_offset: usize = @as(usize, @intCast(ehdr.e_shoff)) + @as(usize, i) * shdr_size;
            const mut_data = _.data.sliceMut();
            writeU64Le(mut_data[shdr_offset + 32..shdr_offset + 40], new_size);
            return;
        }
    }

    /// Returns the file offset, vaddr, size, and section index of the `.bun` section.
    fn findBunSection(ehdr: Elf64_Ehdr): BunSectionInfo!ElfErr {
        const shdr_size: usize = @sizeOf(Elf64_Shdr);
        const shdr_table_offset = ehdr.e_shoff;
        const shnum = ehdr.e_shnum;
        const data_len = _.data.len();

        if (shnum == 0) return error.BunSectionNotFound;

        const table_size = @as(u64, shnum) * @as(u64, shdr_size);
        if (shdr_table_offset > @as(u64, data_len) || table_size > @as(u64, data_len) - shdr_table_offset || ehdr.e_shstrndx >= shnum) {
            return error.InvalidElfFile;
        }

        const shstrtab_shdr = _.readShdr(shdr_table_offset, ehdr.e_shstrndx);
        const strtab_offset = shstrtab_shdr.sh_offset;
        const strtab_size = shstrtab_shdr.sh_size;
        if (strtab_offset > @as(u64, data_len) || strtab_size > @as(u64, data_len) - strtab_offset) {
            return error.InvalidElfFile;
        }

        const strtab_off: usize = @intCast(strtab_offset);
        const strtab_len: usize = @intCast(strtab_size);
        const strtab = _.data.slice()[strtab_off..strtab_off + strtab_len];

        let i: u16 = 0;
        while (i < shnum) : (i += 1) {
            const shdr = _.readShdr(shdr_table_offset, i);
            const name_offset: usize = @as(usize, shdr.sh_name);
            if (name_offset < strtab.len) {
                const name = sliceToNul(strtab[name_offset..]);
                if (std.mem.eql(u8, name, BUN_PAYLOAD_SECTION)) {
                    return BunSectionInfo{
                        file_offset: shdr.sh_offset,
                        vaddr: shdr.sh_addr,
                        size: shdr.sh_size,
                        section_index: i,
                    };
                }
            }
        }
        return error.BunSectionNotFound;
    }

    fn readShdr(table_offset: u64, index: u16): Elf64_Shdr {
        const shdr_size: usize = @sizeOf(Elf64_Shdr);
        const offset: usize = @as(usize, @intCast(table_offset)) + @as(usize, index) * shdr_size;
        return readStruct(Elf64_Shdr, _.data.slice()[offset..offset + shdr_size]);
    }

    fn writeEhdrShoff(*_, new_shoff: u64) {
        // e_shoff is at offset 40 in Elf64_Ehdr
        const mut_data = _.data.sliceMut();
        writeU64Le(mut_data[40..48], new_shoff);
    }

    /// Appends the `.bun` section payload into the extended writable `PT_LOAD` segment.
    pub fn writeBunSection(*_, payload: []const u8): void!ElfErr {
        const ehdr = readEhdr(_.data.slice());
        const bun_section = _.findBunSection(ehdr)?;
        const bun_section_offset: usize = @intCast(bun_section.file_offset);
        const page_size = pageSize(ehdr);

        const header_size: u64 = @sizeOf(u64);
        const new_content_size: u64 = header_size + @as(u64, @intCast(payload.len));
        const aligned_new_size = alignUp(new_content_size, page_size);

        const phdr_size: usize = @sizeOf(Elf64_Phdr);
        let rw_phdr_index: usize? = null;
        let rw_phdr: Elf64_Phdr = undefined;
        let max_vaddr_end: u64 = 0;
        let pi: usize = 0;
        while (pi < @as(usize, ehdr.e_phnum)) : (pi += 1) {
            const phdr_offset: usize = @as(usize, @intCast(ehdr.e_phoff)) + pi * phdr_size;
            const phdr = readStruct(Elf64_Phdr, _.data.slice()[phdr_offset..phdr_offset + phdr_size]);
            if (phdr.p_type != PT_LOAD) continue;
            const vaddr_end = phdr.p_vaddr + phdr.p_memsz;
            if (vaddr_end > max_vaddr_end) max_vaddr_end = vaddr_end;
            if ((phdr.p_flags & PF_W) != 0 && rw_phdr_index == null) {
                rw_phdr_index = pi;
                rw_phdr = phdr;
            }
        }
        const rw_index = rw_phdr_index ?? return error.NoWritableLoadSegment;

        const new_vaddr = alignUp(max_vaddr_end, page_size);
        const offset_in_segment = new_vaddr - rw_phdr.p_vaddr;
        const new_file_offset = rw_phdr.p_offset + offset_in_segment;
        if (new_vaddr < rw_phdr.p_vaddr + rw_phdr.p_memsz) return error.NewVaddrCollides;

        const old_rw_file_end = rw_phdr.p_offset + rw_phdr.p_filesz;
        const old_file_size: u64 = @intCast(_.data.len());
        if (old_rw_file_end > old_file_size) return error.InvalidElfFile;

        const move_src_start: usize = @intCast(old_rw_file_end);
        const move_src_end: usize = @intCast(old_file_size);
        const moved_tail_size = move_src_end - move_src_start;
        const move_dst_start: usize = @intCast(new_file_offset + aligned_new_size);
        const move_dst_end = move_dst_start + moved_tail_size;
        const new_file_off_usize: usize = @intCast(new_file_offset);

        _.data.resizeZeroed(move_dst_end);
        const buf = _.data.sliceMut();
        if (moved_tail_size != 0) {
            bun.memmove(buf[move_dst_start..move_dst_end], buf[move_src_start..move_src_end]);
        }
        @memset(buf[move_src_start..new_file_off_usize], 0);
        writeU64Le(buf[new_file_off_usize..new_file_off_usize + 8], @intCast(payload.len));
        const pay_off = new_file_off_usize + @as(usize, @intCast(header_size));
        @memcpy(buf[pay_off..pay_off + payload.len], payload);
        const payload_end: usize = @intCast(new_file_offset + new_content_size);
        if (move_dst_start > payload_end) {
            @memset(buf[payload_end..move_dst_start], 0);
        }
        writeU64Le(buf[bun_section_offset..bun_section_offset + 8], new_vaddr);

        const old_shdr_offset: u64 = ehdr.e_shoff;
        const shdr_table_size: u64 = @as(u64, ehdr.e_shnum) * @as(u64, @sizeOf(Elf64_Shdr));
        if (old_shdr_offset < old_rw_file_end || old_shdr_offset + shdr_table_size > old_file_size) {
            return error.InvalidElfFile;
        }
        const new_shdr_offset: u64 = old_shdr_offset + (@as(u64, @intCast(move_dst_start)) - old_rw_file_end);
        _.writeEhdrShoff(new_shdr_offset);

        const shdr_size: usize = @sizeOf(Elf64_Shdr);
        let si: u16 = 0;
        while (si < ehdr.e_shnum) : (si += 1) {
            const shdr_file_offset: usize = @intCast(new_shdr_offset + @as(u64, si) * @as(u64, shdr_size));
            const shdr_bytes = _.data.sliceMut()[shdr_file_offset..shdr_file_offset + shdr_size];
            let shdr = readStruct(Elf64_Shdr, shdr_bytes);
            if (si == bun_section.section_index) {
                shdr.sh_offset = new_file_offset;
                shdr.sh_size = new_content_size;
                shdr.sh_addr = new_vaddr;
            } else if (shdr.sh_type != SHT_NOBITS && shdr.sh_offset >= old_rw_file_end && shdr.sh_offset < old_file_size) {
                shdr.sh_offset += @as(u64, @intCast(move_dst_start)) - old_rw_file_end;
            }
            writeStruct(Elf64_Shdr, shdr_bytes, shdr);
        }

        const new_segment_size = offset_in_segment + aligned_new_size;
        const extended = Elf64_Phdr{
            p_type: rw_phdr.p_type,
            p_flags: rw_phdr.p_flags,
            p_offset: rw_phdr.p_offset,
            p_vaddr: rw_phdr.p_vaddr,
            p_paddr: rw_phdr.p_paddr,
            p_filesz: new_segment_size,
            p_memsz: new_segment_size,
            p_align: rw_phdr.p_align,
        };
        const ext_off: usize = @as(usize, @intCast(ehdr.e_phoff)) + rw_index * phdr_size;
        writeStruct(Elf64_Phdr, _.data.sliceMut()[ext_off..ext_off + phdr_size], extended);
    }

    pub fn deinit(*_) {
        _.data.deinit();
    }

    static fn pageSize(ehdr: Elf64_Ehdr): u64 {
        return switch (ehdr.e_machine) {
            EM_AARCH64, EM_PPC64 => 0x10000,
            else => 0x1000,
        };
    }
}

/// Self-verification mirroring `elf.rs::tests::interpreter_range_overflow_is_ignored`.
pub fn verifyInterpreterRangeOverflowIgnored(): bool {
    const total = @sizeOf(Elf64_Ehdr) + @sizeOf(Elf64_Phdr);
    let buf = ElfByteBuf.initZeroed(total);
    let bytes = buf.sliceMut();
    @memcpy(bytes[0..4], ELF_MAGIC);
    bytes[EI_CLASS] = ELFCLASS64;
    bytes[EI_DATA] = ELFDATA2LSB;

    let ehdr = readEhdr(bytes);
    ehdr.e_phoff = @sizeOf(Elf64_Ehdr);
    ehdr.e_phnum = 1;
    writeStruct(Elf64_Ehdr, bytes, ehdr);

    let interp = Elf64_Phdr.zeroed();
    interp.p_type = PT_INTERP;
    interp.p_offset = std.math.maxInt(u64) - 15;
    interp.p_filesz = 32;
    writeStruct(Elf64_Phdr, bytes[@sizeOf(Elf64_Ehdr)..], interp);

    let file = ElfFile.init(bytes) catch return false;
    file.normalizeInterpreter();
    return std.mem.eql(u8, file.slice(), bytes);
}
