// Source: bun-v1.5.0 src/exe_format/elf_relocations.rs | Eco: standalone
//! Drops ELF64 relative relocations (RELA and RELR packed bitmaps) whose
//! target falls within removed address ranges so the dynamic loader does not
//! dirty cut pages at startup.

import bun from "bun";
import elf from "./elf.cp";
import cut_model from "./cut_model.cp";
import elf_ranges from "./elf_ranges.cp";

const Elf64_Ehdr = elf.Elf64_Ehdr;
const Elf64_Phdr = elf.Elf64_Phdr;
const Elf64_Shdr = elf.Elf64_Shdr;
const AddressRange = cut_model.AddressRange;
const ImageErr = elf_ranges.ImageErr;
const ProgramHeaderTable = elf_ranges.ProgramHeaderTable;

const PT_DYNAMIC: u32 = elf.PT_DYNAMIC;
const DT_NULL: u64 = 0;
const DT_RELA: u64 = 7;
const DT_RELASZ: u64 = 8;
const DT_RELACOUNT: u64 = 0x6fff_fff9;
const DT_RELRSZ: u64 = 35;
const DT_RELR: u64 = 36;
const SHT_RELA: u32 = elf.SHT_RELA;
const SHT_RELR: u32 = elf.SHT_RELR;
const R_X86_64_RELATIVE: u32 = 8;
const R_AARCH64_RELATIVE: u32 = 1027;
const DYNAMIC_ENTRY_SIZE: usize = 16;
const RELOCATION_SIZE: usize = 24;
const WORD_SIZE: u64 = 8;
const WORD_SIZE_USIZE: usize = 8;
const WORDS_IN_A_BITMAP: u64 = 63;

/// Owned RAII growable list for relocation words/addresses.
pub struct RelocList<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): RelocList<T> {
        return RelocList<T>{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    fn len(): usize { return _.len_val; }

    fn slice(): []const T {
        if (_.len_val == 0) {
            let empty: [0]T = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val;
        while (new_cap < needed) {
            new_cap = @max(new_cap * 2, needed);
        }
        unsafe {
            const mem = if (_.cap_val == 0)
                bun.handleOom(bun.default_allocator.alloc(T, new_cap))
            else
                bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }

    fn push(*_, item: T) {
        _.reserve(_.len_val + 1);
        unsafe { _.ptr[_.len_val] = item; }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

fn readU64(bytes: []const u8, offset: usize): u64!ImageErr {
    if (offset > bytes.len || bytes.len - offset < 8) {
        return error.MalformedHeaders;
    }
    return std.mem.readInt(u64, bytes[offset..offset + 8][0..8], .little);
}

fn writeU64(bytes: []u8, offset: usize, value: u64) {
    std.mem.writeInt(u64, bytes[offset..offset + 8][0..8], value, .little);
}

/// Binary-search check whether `[address, address + WORD_SIZE)` lies inside a removed range.
pub fn isRemoved(removed: []const AddressRange, address: u64): bool {
    let lo: usize = 0;
    let hi: usize = removed.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (removed[mid].start <= address) lo = mid + 1 else hi = mid;
    }
    return lo > 0 && address +| WORD_SIZE <= removed[lo - 1].end;
}

/// Unpacks RELR relative-relocation words into flat target virtual addresses.
pub fn unpackRelr(words: []const u64): RelocList<u64> {
    let addresses = RelocList<u64>.init();
    let next: u64 = 0;
    for (word of words) {
        if ((word & 1) == 0) {
            addresses.push(word);
            next = word +% WORD_SIZE;
            continue;
        }
        let bit: u64 = 0;
        while (bit < WORDS_IN_A_BITMAP) : (bit += 1) {
            const shift: u6 = @intCast(bit + 1);
            if (((word >> shift) & 1) != 0) {
                addresses.push(next +% (bit * WORD_SIZE));
            }
        }
        next = next +% (WORDS_IN_A_BITMAP * WORD_SIZE);
    }
    return addresses;
}

/// Packs sorted target virtual addresses into RELR words (even address words + odd bitmap words).
pub fn packRelr(addresses: []const u64): RelocList<u64> {
    let words = RelocList<u64>.init();
    let at: usize = 0;
    while (at < addresses.len) {
        words.push(addresses[at]);
        let base = addresses[at] +% WORD_SIZE;
        at += 1;
        while (true) {
            let bitmap: u64 = 0;
            while (at < addresses.len) {
                const distance = addresses[at] -% base;
                if (distance >= WORDS_IN_A_BITMAP * WORD_SIZE || (distance % WORD_SIZE) != 0) {
                    break;
                }
                const shift: u6 = @intCast(distance / WORD_SIZE);
                bitmap |= (@as(u64, 1) << shift);
                at += 1;
            }
            if (bitmap == 0) break;
            words.push((bitmap << 1) | 1);
            base = base +% (WORDS_IN_A_BITMAP * WORD_SIZE);
        }
    }
    return words;
}

fn isSortedU64(items: []const u64): bool {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        if (items[i] < items[i - 1]) return false;
    }
    return true;
}

struct RelocTable {
    address: u64,
    size_entry: usize,
    start: usize,
    end: usize,

    fn shrink(elf_bytes: []u8, ehdr: Elf64_Ehdr, section_type: u32, kept_end: usize) {
        @memset(elf_bytes[kept_end.._.end], 0);
        writeU64(elf_bytes, _.size_entry, @as(u64, kept_end - _.start));
        const shdr_sz: usize = @sizeOf(Elf64_Shdr);
        let index: usize = 0;
        const shnum: usize = @as(usize, ehdr.e_shnum);
        while (index < shnum) : (index += 1) {
            const at: usize = @as(usize, @intCast(ehdr.e_shoff)) + index * shdr_sz;
            if (at + shdr_sz > elf_bytes.len) break;
            let section = elf.readStruct(Elf64_Shdr, elf_bytes[at..at + shdr_sz]);
            if (section.sh_type == section_type && section.sh_addr == _.address) {
                section.sh_size = @as(u64, kept_end - _.start);
                elf.writeStruct(Elf64_Shdr, elf_bytes[at..at + shdr_sz], section);
            }
        }
    }
}

fn locateRelocTable(
    elf_bytes: []const u8,
    headers: []const Elf64_Phdr,
    address: u64,
    size_entry: usize,
    entry_size: usize,
): RelocTable!ImageErr {
    const size = readU64(elf_bytes, size_entry)?;
    const end_addr_res = @addWithOverflow(address, size);
    if (end_addr_res[1] != 0) return error.MalformedHeaders;
    const end_addr = end_addr_res[0];

    for (load of headers) {
        if (load.p_type != elf.PT_LOAD) continue;
        const load_end_res = @addWithOverflow(load.p_vaddr, load.p_filesz);
        if (load_end_res[1] != 0) continue;
        if (load.p_vaddr <= address && end_addr <= load_end_res[0]) {
            const start: usize = @intCast(load.p_offset + (address - load.p_vaddr));
            const size_usize: usize = @intCast(size);
            const end_res = @addWithOverflow(start, size_usize);
            if (end_res[1] != 0 || end_res[0] > elf_bytes.len || (size_usize % entry_size) != 0) {
                return error.MalformedHeaders;
            }
            return RelocTable{
                address: address,
                size_entry: size_entry,
                start: start,
                end: end_res[0],
            };
        }
    }
    return error.MalformedHeaders;
}

fn removePackedRelocations(
    elf_bytes: []u8,
    ehdr: Elf64_Ehdr,
    table: RelocTable,
    removed: []const AddressRange,
): u64!ImageErr {
    let words = RelocList<u64>.init();
    let at: usize = table.start;
    while (at < table.end) : (at += WORD_SIZE_USIZE) {
        words.push(readU64(elf_bytes, at)?);
    }
    const all = unpackRelr(words.slice());
    if (!isSortedU64(all.slice())) return 0;

    let kept = RelocList<u64>.init();
    for (addr of all.slice()) {
        if (!isRemoved(removed, addr)) kept.push(addr);
    }
    const packed_words = packRelr(kept.slice());
    if (kept.len() == all.len() || packed_words.len() > words.len()) return 0;

    let idx: usize = 0;
    for (w of packed_words.slice()) {
        writeU64(elf_bytes, table.start + idx * WORD_SIZE_USIZE, w);
        idx += 1;
    }
    table.shrink(elf_bytes, ehdr, SHT_RELR, table.start + packed_words.len() * WORD_SIZE_USIZE);
    return @as(u64, all.len() - kept.len());
}

/// Drops the relative relocations whose target is in `removed` (sorted, disjoint),
/// so the loader does not dirty those pages.
pub fn removeRelativeRelocations(elf_bytes: []u8, removed: []const AddressRange): u64!ImageErr {
    const ehdr = elf_ranges.readHeader(elf_bytes)?;
    const relative: u32 = switch (ehdr.e_machine) {
        elf.EM_X86_64 => R_X86_64_RELATIVE,
        elf.EM_AARCH64 => R_AARCH64_RELATIVE,
        else => return 0,
    };
    const ph_table = ProgramHeaderTable.read(elf_bytes, ehdr)?;
    const headers = ph_table.headers.slice();

    let dyn_phdr: Elf64_Phdr? = null;
    for (h of headers) {
        if (h.p_type == PT_DYNAMIC) {
            dyn_phdr = h;
            break;
        }
    }
    const dynamic = dyn_phdr ?? return 0;

    let rela_table: u64? = null;
    let rela_size_entry: usize? = null;
    let rela_count_entry: usize? = null;
    let relr_table: u64? = null;
    let relr_size_entry: usize? = null;

    const dynamic_start: usize = @intCast(dynamic.p_offset);
    const dynamic_end: usize = dynamic_start + @as(usize, @intCast(dynamic.p_filesz));
    let entry: usize = dynamic_start;
    while (entry + DYNAMIC_ENTRY_SIZE <= dynamic_end) : (entry += DYNAMIC_ENTRY_SIZE) {
        const tag = readU64(elf_bytes, entry)?;
        if (tag == DT_NULL) break;
        if (tag == DT_RELA) {
            rela_table = readU64(elf_bytes, entry + 8)?;
        } else if (tag == DT_RELASZ) {
            rela_size_entry = entry + 8;
        } else if (tag == DT_RELACOUNT) {
            rela_count_entry = entry + 8;
        } else if (tag == DT_RELR) {
            relr_table = readU64(elf_bytes, entry + 8)?;
        } else if (tag == DT_RELRSZ) {
            relr_size_entry = entry + 8;
        }
    }

    let removed_from_packed: u64 = 0;
    if (relr_addr := relr_table) {
        if (relr_sz_entry := relr_size_entry) {
            const tbl = locateRelocTable(elf_bytes, headers, relr_addr, relr_sz_entry, WORD_SIZE_USIZE)?;
            removed_from_packed = removePackedRelocations(elf_bytes, ehdr, tbl, removed)?;
        }
    }

    if (rela_table == null || rela_size_entry == null) {
        return removed_from_packed;
    }
    const table = locateRelocTable(elf_bytes, headers, rela_table.?, rela_size_entry.?, RELOCATION_SIZE)?;
    let kept_end: usize = table.start;
    let relocation: usize = table.start;
    while (relocation < table.end) : (relocation += RELOCATION_SIZE) {
        const kind: u32 = @truncate(readU64(elf_bytes, relocation + 8)?);
        const target = readU64(elf_bytes, relocation)?;
        if (kind == relative && isRemoved(removed, target)) continue;
        if (kept_end != relocation) {
            std.mem.copyForwards(
                u8,
                elf_bytes[kept_end..kept_end + RELOCATION_SIZE],
                elf_bytes[relocation..relocation + RELOCATION_SIZE],
            );
        }
        kept_end += RELOCATION_SIZE;
    }

    const removed_count: u64 = @as(u64, (table.end - kept_end) / RELOCATION_SIZE);
    if (removed_count == 0) return removed_from_packed;

    table.shrink(elf_bytes, ehdr, SHT_RELA, kept_end);
    if (count_entry := rela_count_entry) {
        const count = readU64(elf_bytes, count_entry)?;
        writeU64(elf_bytes, count_entry, count -| removed_count);
    }
    return removed_count + removed_from_packed;
}

// --- Self-verification helpers mirroring `elf_relocations.rs::tests` ---

fn slicesEqlU64(a: []const u64, b: []const u64): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

/// Verifies RELR pack/unpack round-trips on edge cases (single, sparse, 63-word boundary, dense).
pub fn verifyPackUnpackAgree(): bool {
    let single: [1]u64 = [ 0x1000 ];
    const p1 = packRelr(single[0..1]);
    if (!slicesEqlU64(p1.slice(), single[0..1])) return false;

    let triple: [3]u64 = [ 0x1000, 0x1008, 0x1018 ];
    let exp2: [2]u64 = [ 0x1000, (0b101 << 1) | 1 ];
    const p2 = packRelr(triple[0..3]);
    if (!slicesEqlU64(p2.slice(), exp2[0..2])) return false;

    let boundary: [3]u64 = [ 0x1000, 0x1000 + 63 * 8, 0x1000 + 64 * 8 ];
    const high_bit: u64 = (@as(u64, 1) << 63) | 1;
    let exp3: [3]u64 = [ 0x1000, high_bit, (0b1 << 1) | 1 ];
    const p3 = packRelr(boundary[0..3]);
    if (!slicesEqlU64(p3.slice(), exp3[0..3])) return false;

    let dense = RelocList<u64>.init();
    let quad = RelocList<u64>.init();
    let i: u64 = 0;
    while (i < 500) : (i += 1) {
        dense.push(0x2000 + i * 8);
        quad.push(0x2000 + i * i * 8);
    }
    const pd = packRelr(dense.slice());
    const ud = unpackRelr(pd.slice());
    if (!slicesEqlU64(ud.slice(), dense.slice())) return false;

    const pq = packRelr(quad.slice());
    const uq = unpackRelr(pq.slice());
    if (!slicesEqlU64(uq.slice(), quad.slice())) return false;

    return true;
}

/// Verifies `isRemoved` boundary semantics on sorted disjoint address ranges.
pub fn verifyIsRemovedBoundaries(): bool {
    let removed: [2]AddressRange = [
        AddressRange{ start: 0x2000, end: 0x3000 },
        AddressRange{ start: 0x5000, end: 0x6000 },
    ];
    if (isRemoved(removed[0..2], 0x1000)) return false;
    if (!isRemoved(removed[0..2], 0x2000)) return false;
    if (!isRemoved(removed[0..2], 0x2ff8)) return false;
    if (isRemoved(removed[0..2], 0x2ffc)) return false;
    if (isRemoved(removed[0..2], 0x3000)) return false;
    if (!isRemoved(removed[0..2], 0x5008)) return false;
    return true;
}
