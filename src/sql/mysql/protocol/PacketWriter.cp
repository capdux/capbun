// Source: bun-v1.5.0 src/sql/mysql/protocol/PacketWriter.rs | Eco: decouple
import PacketHeader from "./PacketHeader.cp";
import EncodeInt from "./EncodeInt.cp";

/// RAII dynamic byte buffer isolating allocator calls inside `unsafe`.
pub struct ByteBuf {
    ptr: [*]u8!? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn init(): ByteBuf { return ByteBuf{}; }
    static fn fromSlice(data: []const u8): ByteBuf! { let b = ByteBuf{}; b.append(data)?; return b; }

    ~init() {
        if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }

    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len] }; return ""; }
    fn isEmpty(): bool { return _.len == 0; }
    fn sliceMut(*_): []u8 {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }
    fn ensure(*_, extra: usize)! {
        const needed = _.len + extra;
        if (needed <= _.cap) return;
        let next_cap = if (_.cap == 0) @as(usize, 64) else _.cap * 2;
        while (next_cap < needed) next_cap *= 2;
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, next_cap)?;
            if (p := _.ptr) { if (_.len > 0) @memcpy(mem[0.._.len], p[0.._.len]); std.heap.c_allocator.free(p[0.._.cap]); }
            _.ptr = mem.ptr; _.cap = next_cap;
        }
    }
    fn push(*_, b: u8)! { _.ensure(1)?; if (p := _.ptr) { let q = p; unsafe { q[_.len] = b; } _.len += 1; } }
    fn append(*_, data: []const u8)! {
        if (data.len == 0) return;
        _.ensure(data.len)?;
        if (p := _.ptr) { unsafe { @memcpy(p[_.len .. _.len + data.len], data); } _.len += data.len; }
    }
    fn resizeZero(*_, new_len: usize)! {
        if (new_len > _.len) { _.ensure(new_len - _.len)?; if (p := _.ptr) unsafe { @memset(p[_.len..new_len], 0); } }
        _.len = new_len;
    }
    fn copyWithin(*_, src_start: usize, src_end: usize, dst: usize) {
        const count = src_end - src_start;
        if (count == 0 || src_start == dst) return;
        if (p := _.ptr) unsafe { std.mem.copyBackwards(u8, p[dst .. dst + count], p[src_start..src_end]); }
    }
}

/// Appends one MySQL packet to a ByteBuf. Header bytes are backfilled on `end`.
pub struct PacketWriter {
    buffer: *ByteBuf!,
    start_offset: usize,
    sequence_id: u8,

    static fn start(buffer: *ByteBuf, sequence_id: u8): PacketWriter! {
        const start_offset = buffer.len;
        const z: u8 = 0;
        const zeros: [4]u8 = [z, z, z, z];
        buffer.append(&zeros)?;
        return PacketWriter{ buffer: unsafe { buffer as *ByteBuf! }, start_offset: start_offset, sequence_id: sequence_id };
    }

    /// A payload of `MAX` bytes or more goes on in further packets, the last one shorter, empty if need be.
    fn end(move _)! {
        const MAX: usize = PacketHeader.MAX_PAYLOAD_LENGTH;
        const payload = _.start_offset + PacketHeader.size;
        const buf = unsafe { _.buffer };
        const length = buf.len - payload;
        const extra_packets = length / MAX;
        buf.resizeZero(buf.len + extra_packets * PacketHeader.size)?;
        let idx: usize = extra_packets + 1;
        while (idx > 0) {
            idx -= 1;
            const chunk_start = idx * MAX;
            const chunk_end = @min(length, (idx + 1) * MAX);
            const header = PacketHeader{ length: @intCast(chunk_end - chunk_start), sequence_id: _.sequence_id +% @as(u8, @intCast(idx & 0xff)) };
            const header_offset = _.start_offset + idx * (PacketHeader.size + MAX);
            if (idx > 0) buf.copyWithin(payload + chunk_start, payload + chunk_end, header_offset + PacketHeader.size);
            const encoded = header.encode();
            @memcpy(buf.sliceMut()[header_offset .. header_offset + PacketHeader.size], &encoded);
        }
    }

    @inline fn write(*_, data: []const u8)! { unsafe { _.buffer.append(data)?; } }
    @inline fn writeLengthEncodedInt(*_, data: u64)! { const enc = EncodeInt.encodeLengthInt(data); _.write(enc.slice())?; }
    @inline fn writeLengthEncodedString(*_, data: []const u8)! { _.writeLengthEncodedInt(@intCast(data.len))?; _.write(data)?; }
    fn int4(*_, value: i32)! { let b: [4]u8 = undefined; std.mem.writeInt(i32, &b, value, .little); _.write(&b)?; }
    fn int1(*_, value: u8)! { unsafe { _.buffer.push(value)?; } }
    fn writeZ(*_, value: []const u8)! { _.write(value)?; if (value.len == 0 || value[value.len - 1] != 0) _.int1(0)?; }
}
