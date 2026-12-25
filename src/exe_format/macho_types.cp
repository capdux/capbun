// Source: bun-v1.5.0 src/exe_format/macho_types.rs | Eco: standalone
//! Mach-O type definitions needed by `macho.cp`. All structs are `@c`
//! POD matching the on-disk Mach-O 64-bit format so they can be read/written via
//! `readPod` / `writePod` at any alignment.

pub type cpu_type_t = i32;
pub type cpu_subtype_t = i32;
pub type vm_prot_t = i32;

pub const CPU_TYPE_ARM64: cpu_type_t = 0x0100_000C;
pub const MH_MAGIC_64: u32 = 0xfeed_facf;
pub const MH_EXECUTE: u32 = 0x2;
pub const CPU_TYPE_X86_64: cpu_type_t = 0x0100_0007;

pub const SG_READ_ONLY: u32 = 0x10;

pub const S_REGULAR: u32 = 0x0;
pub const SECTION_TYPE: u32 = 0x0000_00ff;
pub const S_ZEROFILL: u32 = 0x1;
pub const S_CSTRING_LITERALS: u32 = 0x2;
pub const S_4BYTE_LITERALS: u32 = 0x3;
pub const S_8BYTE_LITERALS: u32 = 0x4;
pub const S_GB_ZEROFILL: u32 = 0xc;
pub const S_16BYTE_LITERALS: u32 = 0xe;
pub const S_THREAD_LOCAL_ZEROFILL: u32 = 0x12;
pub const S_ATTR_NO_DEAD_STRIP: u32 = 0x1000_0000;
pub const S_ATTR_SOME_INSTRUCTIONS: u32 = 0x400;
pub const N_SECT: u8 = 0x0e;
pub const N_STAB: u8 = 0xe0;
pub const N_TYPE: u8 = 0x0e;
pub const INDIRECT_SYMBOL_LOCAL_OR_ABS: u32 = 0xc000_0000;

pub const LC_REQ_DYLD: u32 = 0x8000_0000;
pub const LC_SEGMENT_64: u32 = 0x19;

/// On-disk load commands can carry arbitrary tag values, so model them as bare `u32`
/// constants instead of a closed enum (avoiding UB on unknown discriminants).
pub struct LC {
    static const SEGMENT_64: u32 = LC_SEGMENT_64;
    static const SYMTAB: u32 = 0x2;
    static const DYSYMTAB: u32 = 0xb;
    static const CODE_SIGNATURE: u32 = 0x1d;
    static const FUNCTION_STARTS: u32 = 0x26;
    static const DATA_IN_CODE: u32 = 0x29;
    static const DYLIB_CODE_SIGN_DRS: u32 = 0x2B;
    static const LINKER_OPTIMIZATION_HINT: u32 = 0x2E;
    static const DYLD_INFO: u32 = 0x22;
    static const DYLD_INFO_ONLY: u32 = 0x22 | LC_REQ_DYLD;
    static const DYLD_EXPORTS_TRIE: u32 = 0x33 | LC_REQ_DYLD;
    static const DYLD_CHAINED_FIXUPS: u32 = 0x34 | LC_REQ_DYLD;
    static const LOAD_DYLIB: u32 = 0xc;
    static const LOAD_DYLINKER: u32 = 0xe;
    static const UUID: u32 = 0x1b;
    static const SEGMENT_SPLIT_INFO: u32 = 0x1e;
    static const VERSION_MIN_MACOSX: u32 = 0x24;
    static const DYLD_ENVIRONMENT: u32 = 0x27;
    static const SOURCE_VERSION: u32 = 0x2a;
    static const BUILD_VERSION: u32 = 0x32;
    static const ATOM_INFO: u32 = 0x36;
    static const LOAD_WEAK_DYLIB: u32 = 0x18 | LC_REQ_DYLD;
    static const RPATH: u32 = 0x1c | LC_REQ_DYLD;
    static const MAIN: u32 = 0x28 | LC_REQ_DYLD;
}

pub enum CommandKind: u8 {
    Segment = 0,
    SymbolTable = 1,
    DynamicSymbolTable = 2,
    LinkeditData = 3,
    DyldInfo = 4,
    NoFileOffsets = 5,
    Unknown = 6,
}

pub fn commandKind(cmd: u32): CommandKind {
    return switch (cmd) {
        LC.SEGMENT_64 => .Segment,
        LC.SYMTAB => .SymbolTable,
        LC.DYSYMTAB => .DynamicSymbolTable,
        LC.CODE_SIGNATURE,
        LC.SEGMENT_SPLIT_INFO,
        LC.FUNCTION_STARTS,
        LC.DATA_IN_CODE,
        LC.DYLIB_CODE_SIGN_DRS,
        LC.LINKER_OPTIMIZATION_HINT,
        LC.DYLD_EXPORTS_TRIE,
        LC.DYLD_CHAINED_FIXUPS,
        LC.ATOM_INFO => .LinkeditData,
        LC.DYLD_INFO, LC.DYLD_INFO_ONLY => .DyldInfo,
        LC.UUID,
        LC.LOAD_DYLINKER,
        LC.LOAD_DYLIB,
        LC.LOAD_WEAK_DYLIB,
        LC.RPATH,
        LC.MAIN,
        LC.BUILD_VERSION,
        LC.VERSION_MIN_MACOSX,
        LC.SOURCE_VERSION,
        LC.DYLD_ENVIRONMENT => .NoFileOffsets,
        else => .Unknown,
    };
}

pub struct PROT {
    static const READ: vm_prot_t = 0x01;
    static const WRITE: vm_prot_t = 0x02;
    static const EXECUTE: vm_prot_t = 0x04;
}

/// `<mach-o/loader.h> mach_header_64`. Layout matches libc's `mach_header_64`.
@c pub struct mach_header_64 {
    magic: u32 = 0,
    cputype: cpu_type_t = 0,
    cpusubtype: cpu_subtype_t = 0,
    filetype: u32 = 0,
    ncmds: u32 = 0,
    sizeofcmds: u32 = 0,
    flags: u32 = 0,
    reserved: u32 = 0,
}

/// `<mach-o/loader.h> load_command` — common header preceding every load command.
@c pub struct load_command {
    cmd: u32 = 0,
    cmdsize: u32 = 0,
}

/// `<mach-o/loader.h> segment_command_64`.
@c pub struct segment_command_64 {
    cmd: u32 = 0,
    cmdsize: u32 = 0,
    segname: [16]u8 = undefined,
    vmaddr: u64 = 0,
    vmsize: u64 = 0,
    fileoff: u64 = 0,
    filesize: u64 = 0,
    maxprot: vm_prot_t = 0,
    initprot: vm_prot_t = 0,
    nsects: u32 = 0,
    flags: u32 = 0,

    fn segNameLen(): usize { return nameLen16(_.segname); }
}

@c pub struct section_64 {
    sectname: [16]u8 = undefined,
    segname: [16]u8 = undefined,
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

    fn sectNameLen(): usize { return nameLen16(_.sectname); }
    fn segNameLen(): usize { return nameLen16(_.segname); }
}

@c pub struct linkedit_data_command { cmd: u32 = 0, cmdsize: u32 = 0, dataoff: u32 = 0, datasize: u32 = 0 }

@c pub struct symtab_command {
    cmd: u32 = 0, cmdsize: u32 = 0, symoff: u32 = 0, nsyms: u32 = 0, stroff: u32 = 0, strsize: u32 = 0,
}

@c pub struct dysymtab_command {
    cmd: u32 = 0,
    cmdsize: u32 = 0,
    ilocalsym: u32 = 0,
    nlocalsym: u32 = 0,
    iextdefsym: u32 = 0,
    nextdefsym: u32 = 0,
    iundefsym: u32 = 0,
    nundefsym: u32 = 0,
    tocoff: u32 = 0,
    ntoc: u32 = 0,
    modtaboff: u32 = 0,
    nmodtab: u32 = 0,
    extrefsymoff: u32 = 0,
    nextrefsyms: u32 = 0,
    indirectsymoff: u32 = 0,
    nindirectsyms: u32 = 0,
    extreloff: u32 = 0,
    nextrel: u32 = 0,
    locreloff: u32 = 0,
    nlocrel: u32 = 0,
}

@c pub struct dyld_info_command {
    cmd: u32 = 0,
    cmdsize: u32 = 0,
    rebase_off: u32 = 0,
    rebase_size: u32 = 0,
    bind_off: u32 = 0,
    bind_size: u32 = 0,
    weak_bind_off: u32 = 0,
    weak_bind_size: u32 = 0,
    lazy_bind_off: u32 = 0,
    lazy_bind_size: u32 = 0,
    export_off: u32 = 0,
    export_size: u32 = 0,
}

@c pub struct nlist_64 {
    n_strx: u32 = 0,
    n_type: u8 = 0,
    n_sect: u8 = 0,
    n_desc: u16 = 0,
    n_value: u64 = 0,
}

@c pub struct dyld_chained_fixups_header {
    fixups_version: u32 = 0,
    starts_offset: u32 = 0,
    imports_offset: u32 = 0,
    symbols_offset: u32 = 0,
    imports_count: u32 = 0,
    imports_format: u32 = 0,
    symbols_format: u32 = 0,
}

@c pub struct dyld_chained_starts_in_segment {
    size: u32 = 0,
    page_size: u16 = 0,
    pointer_format: u16 = 0,
    segment_offset: u64 = 0,
    max_valid_pointer: u32 = 0,
    page_count: u16 = 0,
    first_page_start: u16 = 0,
}

pub const DYLD_CHAINED_PTR_START_NONE: u16 = 0xffff;
pub const DYLD_CHAINED_PTR_START_MULTI: u16 = 0x8000;

// ── code-signing blobs ────────────────────────────────────────────────────

/// Tailored at version 0x20400.
@c pub struct CodeDirectory {
    magic: u32 = 0,
    length: u32 = 0,
    version: u32 = 0,
    flags: u32 = 0,
    hash_offset: u32 = 0,
    ident_offset: u32 = 0,
    n_special_slots: u32 = 0,
    n_code_slots: u32 = 0,
    code_limit: u32 = 0,
    hash_size: u8 = 0,
    hash_type: u8 = 0,
    platform: u8 = 0,
    page_size: u8 = 0,
    spare2: u32 = 0,
    scatter_offset: u32 = 0,
    team_offset: u32 = 0,
    spare3: u32 = 0,
    code_limit_64: u64 = 0,
    exec_seg_base: u64 = 0,
    exec_seg_limit: u64 = 0,
    exec_seg_flags: u64 = 0,
}

@c pub struct BlobIndex { type_: u32 = 0, offset: u32 = 0 }
@c pub struct SuperBlob { magic: u32 = 0, length: u32 = 0, count: u32 = 0 }

/// Reads a POD struct from the prefix of `bytes` at any alignment.
pub fn readPod(comptime T: type, bytes: []const u8): T? {
    const size = @sizeOf(T);
    if (bytes.len < size) return null;
    let out: T = undefined;
    @memcpy(std.mem.asBytes(&out), bytes[0..size]);
    return out;
}

/// Writes a POD struct into the prefix of `dst` at any alignment.
pub fn writePod(comptime T: type, dst: []u8, value: T): bool {
    const size = @sizeOf(T);
    if (dst.len < size) return false;
    @memcpy(dst[0..size], std.mem.asBytes(&value));
    return true;
}

/// One parsed load command: header + bytes (header included).
pub struct LoadCommand {
    hdr: load_command,
    data: []const u8,
    offset: usize,

    fn cmd(): u32 { return _.hdr.cmd; }
    fn cast(comptime T: type): T? { return readPod(T, _.data); }
}

/// Walks the load-command region that immediately follows a `mach_header_64`.
pub struct LoadCommandIterator {
    ncmds: u32,
    rest: []const u8,
    offset: usize,

    static fn init(ncmds: u32, buffer: []const u8): LoadCommandIterator {
        return LoadCommandIterator{ ncmds: ncmds, rest: buffer, offset: 0 };
    }

    /// Ends at a malformed header as it does after the last command.
    fn next(*_): LoadCommand? {
        if (_.ncmds == 0) return null;
        _.ncmds -= 1;
        const hdr = readPod(load_command, _.rest) ?? return null;
        const cmdsize: usize = @intCast(hdr.cmdsize);
        if (cmdsize < @sizeOf(load_command) || cmdsize > _.rest.len) return null;
        const data = _.rest[0..cmdsize];
        const off = _.offset;
        _.rest = _.rest[cmdsize..];
        _.offset += cmdsize;
        return LoadCommand{ hdr: hdr, data: data, offset: off };
    }
}

/// Returns the offset of `address` from the start of the image's executable code.
pub fn offsetInCode(ncmds: u32, commands: []const u8, address: u64): u64? {
    let iter = LoadCommandIterator.init(ncmds, commands);
    let code_start: u64? = null;
    while (lc := iter.next()) {
        if (lc.cmd() != LC.SEGMENT_64) continue;
        if (seg := lc.cast(segment_command_64)) {
            if ((seg.initprot & PROT.EXECUTE) == 0) continue;
            if (code_start == null) code_start = seg.vmaddr;
            if (address -% seg.vmaddr < seg.vmsize) {
                return address -% code_start.?;
            }
        }
    }
    return null;
}

/// Returns the length before the first NUL byte in a 16-byte Mach-O name field.
pub fn nameLen16(name: [16]u8): usize {
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        if (name[i] == 0) return i;
    }
    return 16;
}

/// Returns the slice up to the first NUL byte.
pub fn sliceToNul(bytes: []const u8): []const u8 {
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        if (bytes[i] == 0) return bytes[0..i];
    }
    return bytes;
}
