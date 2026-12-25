// Source: bun-v1.5.0 src/exe_format/macho_symbols.rs | Eco: standalone
//! Appends compiled-code local symbols to a Mach-O 64-bit `__LINKEDIT` symbol table and shifts
//! the indirect symbol table, string table, and code signature accordingly.

import bun from "bun";
import * as macho_types from "./macho_types.cp";

const INDIRECT_SYMBOL_LOCAL_OR_ABS = macho_types.INDIRECT_SYMBOL_LOCAL_OR_ABS;
const LC = macho_types.LC;
const N_SECT = macho_types.N_SECT;
const DysymtabCmd = macho_types.dysymtab_command;
const LinkeditDataCmd = macho_types.linkedit_data_command;
const MachHeader64 = macho_types.mach_header_64;
const Nlist64 = macho_types.nlist_64;
const Section64 = macho_types.section_64;
const SegmentCmd64 = macho_types.segment_command_64;
const SymtabCmd = macho_types.symtab_command;
const LoadCommandIterator = macho_types.LoadCommandIterator;

const SYMBOL_ENTRY_SIZE: usize = @sizeOf(Nlist64);
const INDIRECT_ENTRY_SIZE: usize = @sizeOf(u32);
const STRINGS_ALIGNMENT: usize = 8;
const SIGNATURE_ALIGNMENT: usize = 16;
const SEGMENT_ALIGNMENT: u64 = 16 * 1024;
const SEG_LINKEDIT: []const u8 = "__LINKEDIT";
const PAYLOAD_SEGMENT: []const u8 = "__BUN";
const PAYLOAD_SECTION: []const u8 = "__bun";

const TABLE_HEADER_SIZE: usize = 16;
const TABLE_ENTRY_SIZE: usize = 12;
const PAYLOAD_LENGTH_PREFIX_SIZE: u64 = @sizeOf(u64);

pub err SymTestErr {
    AssertionFailed,
}

/// Owned RAII byte buffer isolating allocator operations in `unsafe {}` and `~init()`.
pub struct SymByteBuf {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): SymByteBuf {
        return SymByteBuf{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    static fn initCapacity(cap: usize): SymByteBuf {
        let buf = SymByteBuf.init();
        if (cap > 0) buf.reserve(cap);
        return buf;
    }

    static fn fromSlice(src: []const u8): SymByteBuf {
        let buf = SymByteBuf.initCapacity(src.len);
        buf.extendFromSlice(src);
        return buf;
    }

    fn len(): usize { return _.len_val; }

    fn slice(): []const u8 {
        if (_.len_val == 0) {
            let empty: [0]u8 = undefined;
            return empty[0..0];
        }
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

    fn push(*_, byte: u8) {
        _.reserve(_.len_val + 1);
        unsafe { _.ptr[_.len_val] = byte; }
        _.len_val += 1;
    }

    fn resize(*_, new_len: usize, fill_byte: u8) {
        if (new_len > _.len_val) {
            _.reserve(new_len);
            unsafe { @memset(_.ptr[_.len_val..new_len], fill_byte); }
        }
        _.len_val = new_len;
    }

    fn truncate(*_, new_len: usize) {
        if (new_len < _.len_val) _.len_val = new_len;
    }

    fn extendFromSlice(*_, src: []const u8) {
        if (src.len == 0) return;
        _.reserve(_.len_val + src.len);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + src.len], src); }
        _.len_val += src.len;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// Decoded entry in the standalone symbol table payload.
pub struct CompiledSymbol {
    offset: u32,
    size: u32,
    name_offset: u32,
}

/// Zero-copy view of the binary symbol table format shared with `elf_symbols`.
pub struct SymbolTable {
    code_offset: u32,
    code_size: u32,
    names: []const u8,
    entries: []const u8,

    static fn parse(table: []const u8): SymbolTable? {
        if (table.len < TABLE_HEADER_SIZE) return null;
        const count = readU32LE(table, 0);
        const names_size = readU32LE(table, 4);
        const code_offset = readU32LE(table, 8);
        const code_size = readU32LE(table, 12);
        const count_usize: usize = @intCast(count);
        const mul = @mulWithOverflow(count_usize, TABLE_ENTRY_SIZE);
        if (mul[1] != 0) return null;
        const entries_size = mul[0];
        const body = table[TABLE_HEADER_SIZE..];
        if (entries_size > body.len) return null;
        const entries = body[0..entries_size];
        const names_and_rest = body[entries_size..];
        const names_len: usize = @intCast(names_size);
        if (names_len > names_and_rest.len) return null;
        const names = names_and_rest[0..names_len];
        if (names.len > 0 && names[names.len - 1] != 0) return null;

        let i: usize = 0;
        while (i < count_usize) : (i += 1) {
            const base = i * TABLE_ENTRY_SIZE;
            const sym_off = readU32LE(entries, base);
            const sym_size = readU32LE(entries, base + 4);
            const name_off = readU32LE(entries, base + 8);
            if (@as(usize, @intCast(name_off)) >= names.len) return null;
            if (@as(u64, sym_off) + @as(u64, sym_size) > @as(u64, code_size)) return null;
        }
        return SymbolTable{
            code_offset: code_offset,
            code_size: code_size,
            names: names,
            entries: entries,
        };
    }

    fn len(): usize { return _.entries.len / TABLE_ENTRY_SIZE; }

    fn entryAt(index: usize): CompiledSymbol {
        const base = index * TABLE_ENTRY_SIZE;
        return CompiledSymbol{
            offset: readU32LE(_.entries, base),
            size: readU32LE(_.entries, base + 4),
            name_offset: readU32LE(_.entries, base + 8),
        };
    }

    fn codeAddress(payload_address: u64, image_offset: u64): u64? {
        const s1 = @addWithOverflow(payload_address, PAYLOAD_LENGTH_PREFIX_SIZE);
        if (s1[1] != 0) return null;
        const s2 = @addWithOverflow(s1[0], image_offset);
        if (s2[1] != 0) return null;
        const s3 = @addWithOverflow(s2[0], @as(u64, _.code_offset));
        if (s3[1] != 0) return null;
        return s3[0];
    }
}

struct LocatedSymtab { at: usize, cmd: SymtabCmd }
struct LocatedDysymtab { at: usize, cmd: DysymtabCmd }
struct LocatedSignature { at: usize, cmd: LinkeditDataCmd }
struct LocatedLinkedit { at: usize, cmd: SegmentCmd64 }

struct SymbolCommands {
    symtab: LocatedSymtab,
    dysymtab: LocatedDysymtab,
    signature: LocatedSignature?,
    linkedit: LocatedLinkedit,
    bun_ordinal: u8,
    bun_address: u64,
}

struct LinkeditLayout {
    symbols_at: usize,
    indirect_at: usize,
    indirect_end: usize,
    strings_at: usize,
    strings_end: usize,
    after_strings: usize,
}

fn writeCommand(comptime T: type, data: []u8, at: usize, command: T) {
    const size = @sizeOf(T);
    if (at > data.len || data.len - at < size) return;
    @memcpy(data[at..at + size], std.mem.asBytes(&command));
}

fn readPodAt(comptime T: type, data: []const u8, at: usize): T? {
    const size = @sizeOf(T);
    if (at > data.len || data.len - at < size) return null;
    let out: T = undefined;
    @memcpy(std.mem.asBytes(&out), data[at..at + size]);
    return out;
}

fn readU32LE(bytes: []const u8, offset: usize): u32 {
    return std.mem.readInt(u32, bytes[offset..offset + 4][0..4], .little);
}

fn appendU32LE(buf: *SymByteBuf, value: u32) {
    const bytes = std.mem.toBytes(std.mem.nativeToLittle(u32, value));
    buf.extendFromSlice(bytes[0..4]);
}

fn appendU64LE(buf: *SymByteBuf, value: u64) {
    const bytes = std.mem.toBytes(std.mem.nativeToLittle(u64, value));
    buf.extendFromSlice(bytes[0..8]);
}

fn alignUpU64(value: u64, alignment: u64): u64 {
    return (value + alignment - 1) & ~(alignment - 1);
}

fn nextMultipleUsize(value: usize, alignment: usize): usize {
    return ((value + alignment - 1) / alignment) * alignment;
}

fn segNameEql(seg: SegmentCmd64, expected: []const u8): bool {
    const len = macho_types.nameLen16(seg.segname);
    return std.mem.eql(u8, seg.segname[0..len], expected);
}

fn sectNameEql(sect: Section64, expected: []const u8): bool {
    const len = macho_types.nameLen16(sect.sectname);
    return std.mem.eql(u8, sect.sectname[0..len], expected);
}

fn findLdLayout(commands: SymbolCommands, length: usize): LinkeditLayout? {
    const symtab = commands.symtab.cmd;
    const dysymtab = commands.dysymtab.cmd;
    const linkedit = commands.linkedit.cmd;
    const signature = commands.signature;

    const symbols_at: usize = @intCast(symtab.symoff);
    const strings_at: usize = @intCast(symtab.stroff);
    const str_add = @addWithOverflow(strings_at, @as(usize, @intCast(symtab.strsize)));
    if (str_add[1] != 0) return null;
    const strings_end = str_add[0];

    const indirect_at: usize = if (dysymtab.nindirectsyms == 0)
        strings_at
    else
        @intCast(dysymtab.indirectsymoff);
    const ind_mul = @mulWithOverflow(INDIRECT_ENTRY_SIZE, @as(usize, @intCast(dysymtab.nindirectsyms)));
    if (ind_mul[1] != 0) return null;
    const ind_add = @addWithOverflow(indirect_at, ind_mul[0]);
    if (ind_add[1] != 0) return null;
    const indirect_end = ind_add[0];

    const after_strings: usize = if (sig := signature) @intCast(sig.cmd.dataoff) else length;
    const sym_mul = @mulWithOverflow(SYMBOL_ENTRY_SIZE, @as(usize, @intCast(symtab.nsyms)));
    if (sym_mul[1] != 0) return null;
    const sym_end = @addWithOverflow(symbols_at, sym_mul[0]);
    if (sym_end[1] != 0) return null;

    const le_end = @addWithOverflow(linkedit.fileoff, linkedit.filesize);
    if (le_end[1] != 0) return null;

    let sig_ok = true;
    if (sig := signature) {
        sig_ok = @as(u64, sig.cmd.dataoff) + @as(u64, sig.cmd.datasize) == @as(u64, @intCast(length));
    }

    const matches_ld_layout = dysymtab.ilocalsym == 0 &&
        dysymtab.iextdefsym == dysymtab.nlocalsym &&
        @as(u64, dysymtab.iundefsym) == @as(u64, dysymtab.iextdefsym) + @as(u64, dysymtab.nextdefsym) &&
        @as(u64, symtab.nsyms) == @as(u64, dysymtab.iundefsym) + @as(u64, dysymtab.nundefsym) &&
        dysymtab.nextrel == 0 &&
        dysymtab.nlocrel == 0 &&
        dysymtab.ntoc == 0 &&
        dysymtab.nmodtab == 0 &&
        dysymtab.nextrefsyms == 0 &&
        sym_end[0] == indirect_at &&
        indirect_end <= strings_at &&
        (strings_at - indirect_end) < STRINGS_ALIGNMENT &&
        strings_end <= after_strings &&
        (after_strings - strings_end) < SIGNATURE_ALIGNMENT &&
        after_strings <= length &&
        sig_ok &&
        le_end[0] == @as(u64, @intCast(length));

    if (!matches_ld_layout) return null;
    return LinkeditLayout{
        symbols_at: symbols_at,
        indirect_at: indirect_at,
        indirect_end: indirect_end,
        strings_at: strings_at,
        strings_end: strings_end,
        after_strings: after_strings,
    };
}

/// Owned Mach-O 64-bit buffer supporting in-place `__LINKEDIT` local symbol injection.
pub struct MachoSymbolWriter {
    header: MachHeader64,
    data: SymByteBuf,

    static fn fromBytes(bytes: []const u8): MachoSymbolWriter? {
        const hdr = readPodAt(MachHeader64, bytes, 0) ?? return null;
        return MachoSymbolWriter{
            header: hdr,
            data: SymByteBuf.fromSlice(bytes),
        };
    }

    fn findSymbolCommands(): SymbolCommands? {
        const lc_base = @sizeOf(MachHeader64);
        const seg_sz = @sizeOf(SegmentCmd64);
        const sect_sz = @sizeOf(Section64);
        const raw = _.data.slice();
        const cmds_end = lc_base + @as(usize, @intCast(_.header.sizeofcmds));
        if (cmds_end > raw.len) return null;

        let symtab: LocatedSymtab? = null;
        let dysymtab: LocatedDysymtab? = null;
        let signature: LocatedSignature? = null;
        let linkedit: LocatedLinkedit? = null;
        let bun_ordinal: u8? = null;
        let bun_address: u64 = 0;
        let ordinal: usize = 0;

        let iter = LoadCommandIterator.init(_.header.ncmds, raw[lc_base..cmds_end]);
        while (entry := iter.next()) {
            const at = lc_base + entry.offset;
            const cmd_tag = entry.hdr.cmd;
            if (cmd_tag == LC.SEGMENT_64) {
                const command = entry.cast(SegmentCmd64) ?? return null;
                const nsects: usize = @intCast(command.nsects);
                const s_mul = @mulWithOverflow(nsects, sect_sz);
                if (s_mul[1] != 0) return null;
                const s_add = @addWithOverflow(s_mul[0], seg_sz);
                if (s_add[1] != 0 || s_add[0] > entry.data.len) return null;
                const is_bun_segment = segNameEql(command, PAYLOAD_SEGMENT);
                let i: usize = 0;
                while (i < nsects) : (i += 1) {
                    ordinal += 1;
                    const sect = readPodAt(Section64, raw, at + seg_sz + i * sect_sz) ?? return null;
                    if (is_bun_segment && sectNameEql(sect, PAYLOAD_SECTION)) {
                        if (ordinal > std.math.maxInt(u8)) return null;
                        bun_ordinal = @intCast(ordinal);
                        bun_address = sect.addr;
                    }
                }
                if (segNameEql(command, SEG_LINKEDIT)) {
                    linkedit = LocatedLinkedit{ at: at, cmd: command };
                }
            } else if (cmd_tag == LC.SYMTAB) {
                const sc = entry.cast(SymtabCmd) ?? return null;
                symtab = LocatedSymtab{ at: at, cmd: sc };
            } else if (cmd_tag == LC.DYSYMTAB) {
                const dc = entry.cast(DysymtabCmd) ?? return null;
                dysymtab = LocatedDysymtab{ at: at, cmd: dc };
            } else if (cmd_tag == LC.CODE_SIGNATURE) {
                const lc_sig = entry.cast(LinkeditDataCmd) ?? return null;
                signature = LocatedSignature{ at: at, cmd: lc_sig };
            }
        }

        if (bun_ordinal == null || symtab == null || dysymtab == null || linkedit == null) {
            return null;
        }
        return SymbolCommands{
            symtab: symtab.?,
            dysymtab: dysymtab.?,
            signature: signature,
            linkedit: linkedit.?,
            bun_ordinal: bun_ordinal.?,
            bun_address: bun_address,
        };
    }

    /// Call before `writeSection`, which sizes the signature from the offsets this moves.
    fn addSymbols(*_, table: []const u8, image_offset: u64): bool {
        const commands = _.findSymbolCommands() ?? return false;
        const length = _.data.len();
        const layout = findLdLayout(commands, length) ?? return false;

        let symtab = commands.symtab.cmd;
        let dysymtab = commands.dysymtab.cmd;
        let linkedit = commands.linkedit.cmd;
        const locals_end = layout.symbols_at + SYMBOL_ENTRY_SIZE * @as(usize, @intCast(dysymtab.nlocalsym));

        const symbols = SymbolTable.parse(table) ?? return false;
        if (symbols.len() > std.math.maxInt(u32)) return false;
        const count: u32 = @intCast(symbols.len());
        const code = symbols.codeAddress(commands.bun_address, image_offset) ?? return false;

        const new_symbols_size = SYMBOL_ENTRY_SIZE * symbols.len();
        let tail = SymByteBuf.initCapacity(
            (length - layout.symbols_at) + new_symbols_size + symbols.names.len + SIGNATURE_ALIGNMENT,
        );
        const raw = _.data.slice();
        tail.extendFromSlice(raw[layout.symbols_at..locals_end]);

        let si: usize = 0;
        while (si < symbols.len()) : (si += 1) {
            const sym = symbols.entryAt(si);
            const strx_add = @addWithOverflow(symtab.strsize, sym.name_offset);
            if (strx_add[1] != 0) return false;
            const val_add = @addWithOverflow(code, @as(u64, sym.offset));
            if (val_add[1] != 0) return false;
            appendU32LE(*tail, strx_add[0]);
            const meta_bytes: [4]u8 = [N_SECT, commands.bun_ordinal, 0, 0];
            tail.extendFromSlice(meta_bytes[0..4]);
            appendU64LE(*tail, val_add[0]);
        }

        tail.extendFromSlice(raw[locals_end..layout.indirect_at]);
        const new_indirect_at = layout.symbols_at + tail.len();
        let ind_off = layout.indirect_at;
        while (ind_off + INDIRECT_ENTRY_SIZE <= layout.indirect_end) : (ind_off += INDIRECT_ENTRY_SIZE) {
            const idx_val = readU32LE(raw, ind_off);
            const moves = (idx_val & INDIRECT_SYMBOL_LOCAL_OR_ABS) == 0 && idx_val >= dysymtab.nlocalsym;
            const delta: u32 = if (moves) count else 0;
            const new_idx = @addWithOverflow(idx_val, delta);
            if (new_idx[1] != 0) return false;
            appendU32LE(*tail, new_idx[0]);
        }

        tail.extendFromSlice(raw[layout.indirect_end..layout.strings_at]);
        const new_strings_at = layout.symbols_at + tail.len();
        tail.extendFromSlice(raw[layout.strings_at..layout.strings_end]);
        tail.extendFromSlice(symbols.names);
        while (((layout.symbols_at + tail.len()) % SIGNATURE_ALIGNMENT) != 0) {
            tail.push(0);
        }
        const new_after_strings = layout.symbols_at + tail.len();
        tail.extendFromSlice(raw[layout.after_strings..]);
        if (new_after_strings < layout.after_strings) return false;
        const growth: u64 = @intCast(new_after_strings - layout.after_strings);

        const nsyms_add = @addWithOverflow(symtab.nsyms, count);
        if (nsyms_add[1] != 0) return false;
        symtab.nsyms = nsyms_add[0];
        if (new_strings_at > std.math.maxInt(u32)) return false;
        symtab.stroff = @intCast(new_strings_at);
        const new_strsize = new_after_strings - new_strings_at;
        if (new_strsize > std.math.maxInt(u32)) return false;
        symtab.strsize = @intCast(new_strsize);

        const nloc_add = @addWithOverflow(dysymtab.nlocalsym, count);
        if (nloc_add[1] != 0) return false;
        dysymtab.nlocalsym = nloc_add[0];
        const iext_add = @addWithOverflow(dysymtab.iextdefsym, count);
        if (iext_add[1] != 0) return false;
        dysymtab.iextdefsym = iext_add[0];
        const iund_add = @addWithOverflow(dysymtab.iundefsym, count);
        if (iund_add[1] != 0) return false;
        dysymtab.iundefsym = iund_add[0];
        if (dysymtab.nindirectsyms != 0) {
            if (new_indirect_at > std.math.maxInt(u32)) return false;
            dysymtab.indirectsymoff = @intCast(new_indirect_at);
        }

        let updated_sig: LocatedSignature? = null;
        if (sig := commands.signature) {
            if (new_after_strings > std.math.maxInt(u32)) return false;
            let sig_cmd = sig.cmd;
            sig_cmd.dataoff = @intCast(new_after_strings);
            updated_sig = LocatedSignature{ at: sig.at, cmd: sig_cmd };
        }

        linkedit.filesize += growth;
        linkedit.vmsize = alignUpU64(linkedit.filesize, SEGMENT_ALIGNMENT);

        _.data.truncate(layout.symbols_at);
        _.data.extendFromSlice(tail.slice());
        const out_mut = _.data.sliceMut();
        writeCommand(SymtabCmd, out_mut, commands.symtab.at, symtab);
        writeCommand(DysymtabCmd, out_mut, commands.dysymtab.at, dysymtab);
        writeCommand(SegmentCmd64, out_mut, commands.linkedit.at, linkedit);
        if (sig := updated_sig) {
            writeCommand(LinkeditDataCmd, out_mut, sig.at, sig.cmd);
        }
        return true;
    }
}

/// Convenience entry point for adding symbols directly to an owned `SymByteBuf`.
pub fn addSymbolsToBuffer(data: *SymByteBuf, table: []const u8, image_offset: u64): bool {
    const hdr = readPodAt(MachHeader64, data.slice(), 0) ?? return false;
    let writer = MachoSymbolWriter{ header: hdr, data: SymByteBuf.fromSlice(data.slice()) };
    if (!writer.addSymbols(table, image_offset)) return false;
    data.truncate(0);
    data.extendFromSlice(writer.data.slice());
    return true;
}

// ── Self-test suite mirroring `macho_symbols.rs #[cfg(test)] mod tests` ──

const TEST_N_EXT: u8 = 0x01;
const TEST_INDIRECT_SYMBOL_LOCAL: u32 = 0x8000_0000;
const TEST_SEG_CMD_SIZE: usize = @sizeOf(SegmentCmd64);
const TEST_SECT_SIZE: usize = @sizeOf(Section64);
const TEST_TEXT_CMD: usize = @sizeOf(MachHeader64);
const TEST_BUN_CMD: usize = TEST_TEXT_CMD + TEST_SEG_CMD_SIZE + TEST_SECT_SIZE;
const TEST_LINKEDIT_CMD: usize = TEST_BUN_CMD + TEST_SEG_CMD_SIZE + TEST_SECT_SIZE;
const TEST_SYMTAB_CMD: usize = TEST_LINKEDIT_CMD + TEST_SEG_CMD_SIZE;
const TEST_DYSYMTAB_CMD: usize = TEST_SYMTAB_CMD + @sizeOf(SymtabCmd);
const TEST_SIG_CMD: usize = TEST_DYSYMTAB_CMD + @sizeOf(DysymtabCmd);
const TEST_CMDS_END: usize = TEST_SIG_CMD + @sizeOf(LinkeditDataCmd);
const TEST_CMD_COUNT: u32 = 6;
const TEST_IMAGE_BASE: u64 = 0x1_0000_0000;
const TEST_SEGMENT_SIZE: usize = @intCast(SEGMENT_ALIGNMENT);
const TEST_BUN_OFFSET: usize = TEST_SEGMENT_SIZE;
const TEST_BUN_ORDINAL: u8 = 2;
const TEST_SYMBOLS_OFFSET: usize = 2 * TEST_SEGMENT_SIZE;
const TEST_IMAGE_OFFSET: u64 = 120;
const TEST_CODE_OFFSET: u32 = 0x200;
const TEST_OLD_STRINGS: []const u8 = "\x00_local_a\x00_local_b\x00_main\x00_malloc\x00";
const TEST_NEW_NAMES: []const u8 = "main\x00Parser.parse\x00";

fn testPaddedName(name: []const u8): [16]u8 {
    let out: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const n = @min(name.len, 16);
    @memcpy(out[0..n], name[0..n]);
    return out;
}

fn testEncodeTable(code_size: u32, syms: []const CompiledSymbol, names: []const u8): SymByteBuf {
    let buf = SymByteBuf.initCapacity(TABLE_HEADER_SIZE + syms.len * TABLE_ENTRY_SIZE + names.len);
    appendU32LE(*buf, @intCast(syms.len));
    appendU32LE(*buf, @intCast(names.len));
    appendU32LE(*buf, TEST_CODE_OFFSET);
    appendU32LE(*buf, code_size);
    for (s of syms) {
        appendU32LE(*buf, s.offset);
        appendU32LE(*buf, s.size);
        appendU32LE(*buf, s.name_offset);
    }
    buf.extendFromSlice(names);
    return buf;
}

fn testToyTable(): SymByteBuf {
    const syms: [2]CompiledSymbol = [
        CompiledSymbol{ offset: 0, size: 0x100, name_offset: 0 },
        CompiledSymbol{ offset: 0x100, size: 0x100, name_offset: 5 },
    ];
    return testEncodeTable(0x200, syms[0..2], TEST_NEW_NAMES);
}

fn testWriteSegment(
    file: []u8,
    at: usize,
    name: []const u8,
    section_name: ([]const u8)?,
    offset: usize,
    size: usize,
) {
    const section_count: usize = if (section_name != null) 1 else 0;
    let cmd = SegmentCmd64{};
    cmd.cmd = LC.SEGMENT_64;
    cmd.cmdsize = @intCast(TEST_SEG_CMD_SIZE + section_count * TEST_SECT_SIZE);
    cmd.segname = testPaddedName(name);
    cmd.vmaddr = TEST_IMAGE_BASE + @as(u64, @intCast(offset));
    cmd.vmsize = alignUpU64(@as(u64, @intCast(size)), SEGMENT_ALIGNMENT);
    cmd.fileoff = @intCast(offset);
    cmd.filesize = @intCast(size);
    cmd.nsects = @intCast(section_count);
    writeCommand(SegmentCmd64, file, at, cmd);
    if (sn := section_name) {
        let sect = Section64{};
        sect.sectname = testPaddedName(sn);
        sect.segname = testPaddedName(name);
        sect.addr = cmd.vmaddr;
        sect.size = @intCast(size);
        sect.offset = @intCast(offset);
        writeCommand(Section64, file, at + TEST_SEG_CMD_SIZE, sect);
    }
}

fn testToyMacho(indirect_table: []const u32): SymByteBuf {
    let file = SymByteBuf.initCapacity(TEST_SYMBOLS_OFFSET + 512);
    let off: usize = 0;
    while (off < TEST_SYMBOLS_OFFSET) : (off += 1) {
        file.push(@intCast(off % 251));
    }
    const old_syms: [4]Nlist64 = [
        Nlist64{ n_strx: 1, n_type: N_SECT, n_sect: 1, n_desc: 0, n_value: TEST_IMAGE_BASE + 0x1000 },
        Nlist64{ n_strx: 10, n_type: N_SECT, n_sect: 1, n_desc: 0, n_value: TEST_IMAGE_BASE + 0x1010 },
        Nlist64{ n_strx: 19, n_type: N_SECT | TEST_N_EXT, n_sect: 1, n_desc: 0, n_value: TEST_IMAGE_BASE + 0x1020 },
        Nlist64{ n_strx: 25, n_type: TEST_N_EXT, n_sect: 0, n_desc: 0, n_value: 0 },
    ];
    for (s of old_syms) {
        file.extendFromSlice(std.mem.asBytes(&s));
    }
    const indirect_offset = file.len();
    for (idx of indirect_table) {
        appendU32LE(*file, idx);
    }
    file.resize(nextMultipleUsize(file.len(), STRINGS_ALIGNMENT), 0);
    const strings_offset = file.len();
    file.extendFromSlice(TEST_OLD_STRINGS);
    const sig_offset = nextMultipleUsize(file.len(), SIGNATURE_ALIGNMENT);
    file.resize(sig_offset, 0);
    file.resize(sig_offset + 32, 0xfa);

    const header = MachHeader64{
        magic: macho_types.MH_MAGIC_64,
        cputype: macho_types.CPU_TYPE_ARM64,
        cpusubtype: 0,
        filetype: macho_types.MH_EXECUTE,
        ncmds: TEST_CMD_COUNT,
        sizeofcmds: @intCast(TEST_CMDS_END - TEST_TEXT_CMD),
        flags: 0,
        reserved: 0,
    };
    const symtab = SymtabCmd{
        cmd: LC.SYMTAB,
        cmdsize: @intCast(@sizeOf(SymtabCmd)),
        symoff: @intCast(TEST_SYMBOLS_OFFSET),
        nsyms: 4,
        stroff: @intCast(strings_offset),
        strsize: @intCast(TEST_OLD_STRINGS.len),
    };
    let dysymtab = DysymtabCmd{};
    dysymtab.cmd = LC.DYSYMTAB;
    dysymtab.cmdsize = @intCast(@sizeOf(DysymtabCmd));
    dysymtab.nlocalsym = 2;
    dysymtab.iextdefsym = 2;
    dysymtab.nextdefsym = 1;
    dysymtab.iundefsym = 3;
    dysymtab.nundefsym = 1;
    dysymtab.indirectsymoff = @intCast(indirect_offset);
    dysymtab.nindirectsyms = @intCast(indirect_table.len);
    const sig_cmd = LinkeditDataCmd{
        cmd: LC.CODE_SIGNATURE,
        cmdsize: @intCast(@sizeOf(LinkeditDataCmd)),
        dataoff: @intCast(sig_offset),
        datasize: 32,
    };

    const linkedit_size = file.len() - TEST_SYMBOLS_OFFSET;
    const raw = file.sliceMut();
    writeCommand(MachHeader64, raw, 0, header);
    testWriteSegment(raw, TEST_TEXT_CMD, "__TEXT", "__text", 0, TEST_SEGMENT_SIZE);
    testWriteSegment(raw, TEST_BUN_CMD, "__BUN", "__bun", TEST_BUN_OFFSET, TEST_SEGMENT_SIZE);
    testWriteSegment(raw, TEST_LINKEDIT_CMD, SEG_LINKEDIT, null, TEST_SYMBOLS_OFFSET, linkedit_size);
    writeCommand(SymtabCmd, raw, TEST_SYMTAB_CMD, symtab);
    writeCommand(DysymtabCmd, raw, TEST_DYSYMTAB_CMD, dysymtab);
    writeCommand(LinkeditDataCmd, raw, TEST_SIG_CMD, sig_cmd);
    return file;
}

fn testSymbolName(file: []const u8, index: usize): []const u8 {
    const symtab = readPodAt(SymtabCmd, file, TEST_SYMTAB_CMD).?;
    const sym_off = @as(usize, @intCast(symtab.symoff)) + index * SYMBOL_ENTRY_SIZE;
    const sym = readPodAt(Nlist64, file, sym_off).?;
    const name_off: usize = @intCast(symtab.stroff + sym.n_strx);
    return macho_types.sliceToNul(file[name_off..]);
}

fn testCheck(cond: bool): void!SymTestErr {
    if (!cond) return error.AssertionFailed;
}

pub fn runSymbolSelfTests(): void!SymTestErr {
    const default_ind: [2]u32 = [3, TEST_INDIRECT_SYMBOL_LOCAL];
    const old = testToyMacho(default_ind[0..2]);
    const table = testToyTable();

    // 1. adds_local_symbols & moves_tables_after_symbols
    let writer = MachoSymbolWriter.fromBytes(old.slice()) ?? return error.AssertionFailed;
    testCheck(writer.addSymbols(table.slice(), TEST_IMAGE_OFFSET))?;
    const new_bytes = writer.data.slice();
    const symtab = readPodAt(SymtabCmd, new_bytes, TEST_SYMTAB_CMD).?;
    const dysymtab = readPodAt(DysymtabCmd, new_bytes, TEST_DYSYMTAB_CMD).?;
    const sig = readPodAt(LinkeditDataCmd, new_bytes, TEST_SIG_CMD).?;
    const linkedit = readPodAt(SegmentCmd64, new_bytes, TEST_LINKEDIT_CMD).?;
    testCheck(symtab.nsyms == 6 && dysymtab.nlocalsym == 4 && dysymtab.iextdefsym == 4 && dysymtab.iundefsym == 5)?;
    testCheck(std.mem.eql(u8, testSymbolName(new_bytes, 2), "main"))?;
    testCheck(std.mem.eql(u8, testSymbolName(new_bytes, 3), "Parser.parse"))?;
    testCheck(std.mem.eql(u8, testSymbolName(new_bytes, 5), "_malloc"))?;
    testCheck(symtab.stroff + symtab.strsize == sig.dataoff)?;
    testCheck((@as(usize, @intCast(sig.dataoff)) % SIGNATURE_ALIGNMENT) == 0)?;
    testCheck(linkedit.fileoff + linkedit.filesize == @as(u64, @intCast(new_bytes.len)))?;

    // 2. keeps_padding_between_indirect_table_and_strings
    const odd_ind: [3]u32 = [3, TEST_INDIRECT_SYMBOL_LOCAL, 2];
    const old_pad = testToyMacho(odd_ind[0..3]);
    let w_pad = MachoSymbolWriter.fromBytes(old_pad.slice()) ?? return error.AssertionFailed;
    testCheck(w_pad.addSymbols(table.slice(), TEST_IMAGE_OFFSET))?;
    const pad_bytes = w_pad.data.slice();
    const pad_symtab = readPodAt(SymtabCmd, pad_bytes, TEST_SYMTAB_CMD).?;
    testCheck((@as(usize, @intCast(pad_symtab.stroff)) % STRINGS_ALIGNMENT) == 0)?;
    testCheck(std.mem.eql(u8, testSymbolName(pad_bytes, 3), "Parser.parse"))?;

    // 3. rejects_malformed_table & rejects_other_layouts
    let w_bad = MachoSymbolWriter.fromBytes(old.slice()) ?? return error.AssertionFailed;
    testCheck(!w_bad.addSymbols(table.slice()[0..table.len() - 1], TEST_IMAGE_OFFSET))?;
    let empty_u8: [0]u8 = undefined;
    testCheck(!w_bad.addSymbols(empty_u8[0..0], TEST_IMAGE_OFFSET))?;

    let bad_layout = SymByteBuf.fromSlice(old.slice());
    let bad_dys = readPodAt(DysymtabCmd, bad_layout.slice(), TEST_DYSYMTAB_CMD).?;
    bad_dys.nextrel = 1;
    writeCommand(DysymtabCmd, bad_layout.sliceMut(), TEST_DYSYMTAB_CMD, bad_dys);
    let w_rej = MachoSymbolWriter.fromBytes(bad_layout.slice()) ?? return error.AssertionFailed;
    testCheck(!w_rej.addSymbols(table.slice(), TEST_IMAGE_OFFSET))?;
}
