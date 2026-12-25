// Source: bun-v1.5.0 src/exe_format/build_id.rs | Eco: standalone
//! The name of an executable that holds a compiled program.
import bun from "bun";

pub const SIZE: usize = 16;
const OFFSET_IN_SECTION: usize = 16;
const CHUNK_SIZE: usize = 4 << 20;

const ELF_MAGIC = "\x7fELF";
const PT_NOTE: u32 = 4;
const NT_GNU_BUILD_ID: u32 = 3;
const MH_MAGIC_64: u32 = 0xfeedfacf;
const LC_UUID: u32 = 0x1b;

/// Owned RAII growable buffer isolating raw allocator calls inside `unsafe {}` and `~init()`.
struct OwnedBuf<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedBuf<T> { return OwnedBuf<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val;
        while (new_cap < needed) { new_cap = @max(new_cap * 2, needed); }
        unsafe {
            const buf = if (_.cap_val == 0) bun.handleOom(bun.default_allocator.alloc(T, new_cap))
                else bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
            _.ptr = buf.ptr;
            _.cap_val = buf.len;
        }
    }
    fn push(*_, item: T) {
        _.reserve(_.len_val + 1);
        unsafe { _.ptr[_.len_val] = item; }
        _.len_val += 1;
    }
    fn appendSlice(*_, data: []const T) {
        if (data.len == 0) return;
        _.reserve(_.len_val + data.len);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + data.len], data); }
        _.len_val += data.len;
    }
    fn clear(*_) { _.len_val = 0; }
    fn asRawBytes(): []const u8 {
        if (_.len_val == 0) return "";
        const byte_len = _.len_val * @sizeOf(T);
        return unsafe { const raw: [*]const u8! = @ptrCast(_.ptr); raw[0..byte_len] };
    }
    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

fn sha256Bytes(data: []const u8): [32]u8 {
    let out: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(data, &out, .{});
    return out;
}

/// The name of the payload that `parts` are, one behind the other. It does not tell where a part ends.
/// The same bytes give the same name, regardless of part boundaries.
pub fn computeOfParts(parts: []const []const u8): [SIZE]u8 {
    let digests = OwnedBuf<[32]u8>.init();
    let carry = OwnedBuf<u8>.init();

    for (part of parts) {
        let rest = part;
        if (carry.len() > 0) {
            const take = @min(CHUNK_SIZE - carry.len(), rest.len);
            carry.appendSlice(rest[0..take]);
            rest = rest[take..];
            if (carry.len() == CHUNK_SIZE) {
                digests.push(sha256Bytes(carry.slice()));
                carry.clear();
            }
        }
        while (rest.len >= CHUNK_SIZE) {
            digests.push(sha256Bytes(rest[0..CHUNK_SIZE]));
            rest = rest[CHUNK_SIZE..];
        }
        if (rest.len > 0) carry.appendSlice(rest);
    }
    if (carry.len() > 0) digests.push(sha256Bytes(carry.slice()));

    const final_digest = sha256Bytes(digests.asRawBytes());
    let id: [SIZE]u8 = undefined;
    @memcpy(id[0..SIZE], final_digest[0..SIZE]);
    return id;
}

/// Convenience helper for a single contiguous payload.
pub fn compute(payload: []const u8): [SIZE]u8 {
    let single: [1][]const u8 = [ payload ];
    return computeOfParts(single[0..1]);
}

/// Writes `id` into the known BuildId section at `section_file_offset` and updates GNU build ID / Mach-O LC_UUID if present.
pub fn writeAtOffset(template: []u8, section_file_offset: u64, id: [SIZE]u8): bool {
    if (section_file_offset > @as(u64, template.len)) return false;
    const base: usize = @intCast(section_file_offset);
    if (base > template.len || template.len - base < OFFSET_IN_SECTION + SIZE) return false;
    const start = base + OFFSET_IN_SECTION;
    @memcpy(template[start..start + SIZE], id[0..SIZE]);
    * = writeIntoGnuBuildId(template, id);
    return true;
}

/// Updates ELF `.note.gnu.build-id` or Mach-O `LC_UUID` in-place when present so perf/gdb/coredump distinguish outputs.
pub fn writeIntoGnuBuildId(template: []u8, id: [SIZE]u8): bool {
    if (off := findGnuBuildIdOffset(template)) {
        const avail = @min(SIZE, template.len - off);
        @memcpy(template[off..off + avail], id[0..avail]);
        return true;
    }
    if (off := findMachoUuidOffset(template)) {
        @memcpy(template[off..off + SIZE], id[0..SIZE]);
        return true;
    }
    return false;
}

fn readU16Le(data: []const u8, off: usize): u16? { return if (off + 2 <= data.len) std.mem.readInt(u16, data[off..off + 2][0..2], .little) else null; }
fn readU32Le(data: []const u8, off: usize): u32? { return if (off + 4 <= data.len) std.mem.readInt(u32, data[off..off + 4][0..4], .little) else null; }
fn readU64Le(data: []const u8, off: usize): u64? { return if (off + 8 <= data.len) std.mem.readInt(u64, data[off..off + 8][0..8], .little) else null; }

/// Locates the payload byte offset of ELF64 `NT_GNU_BUILD_ID` inside `PT_NOTE` segments.
pub fn findGnuBuildIdOffset(data: []const u8): usize? {
    if (data.len < 64 || !std.mem.eql(u8, data[0..4], ELF_MAGIC) || data[4] != 2 || data[5] != 1) return null;
    const phoff_opt = readU64Le(data, 32);
    const phent_opt = readU16Le(data, 54);
    const phnum_opt = readU16Le(data, 56);
    if (phoff_opt == null || phent_opt == null || phnum_opt == null) return null;
    const phoff_u64 = phoff_opt.?;
    const phentsize = phent_opt.?;
    const phnum = phnum_opt.?;
    if (phentsize < 56 || phoff_u64 > @as(u64, data.len)) return null;
    const phoff: usize = @intCast(phoff_u64);
    let i: usize = 0;
    while (i < phnum) : (i += 1) {
        const ent = phoff + i * @as(usize, phentsize);
        const p_type = readU32Le(data, ent) ?? break;
        if (p_type != PT_NOTE) continue;
        const note_off_u64 = readU64Le(data, ent + 8) ?? continue;
        const note_sz_u64 = readU64Le(data, ent + 32) ?? continue;
        if (note_off_u64 > @as(u64, data.len) || note_sz_u64 > @as(u64, data.len) - note_off_u64) continue;
        let cur: usize = @intCast(note_off_u64);
        const end: usize = cur + @as(usize, @intCast(note_sz_u64));
        while (cur + 12 <= end) {
            const namesz = readU32Le(data, cur) ?? break;
            const descsz = readU32Le(data, cur + 4) ?? break;
            const ntype = readU32Le(data, cur + 8) ?? break;
            const name_aligned = (@as(usize, namesz) + 3) & ~@as(usize, 3);
            const desc_aligned = (@as(usize, descsz) + 3) & ~@as(usize, 3);
            const desc_off = cur + 12 + name_aligned;
            if (desc_off + @as(usize, descsz) > end) break;
            if (ntype == NT_GNU_BUILD_ID && namesz == 4 && std.mem.eql(u8, data[cur + 12..cur + 16], "GNU\x00") && descsz >= SIZE) {
                return desc_off;
            }
            cur = desc_off + desc_aligned;
        }
    }
    return null;
}

/// Locates the 16-byte UUID payload offset of Mach-O 64-bit `LC_UUID`.
pub fn findMachoUuidOffset(data: []const u8): usize? {
    if (data.len < 32) return null;
    const magic_opt = readU32Le(data, 0);
    const ncmds_opt = readU32Le(data, 16);
    if (magic_opt == null || ncmds_opt == null || magic_opt.? != MH_MAGIC_64) return null;
    let cur: usize = 32;
    let i: u32 = 0;
    while (i < ncmds_opt.? && cur + 8 <= data.len) : (i += 1) {
        const cmd = readU32Le(data, cur) ?? break;
        const cmdsize = readU32Le(data, cur + 4) ?? break;
        if (cmdsize < 8 || cur + @as(usize, cmdsize) > data.len) break;
        if (cmd == LC_UUID && cmdsize >= 24) return cur + 8;
        cur += @as(usize, cmdsize);
    }
    return null;
}
