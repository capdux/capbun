// Source: bun-v1.5.0 src/uws_sys/hpack.rs | Eco: decouple
//! HPACK for packages/bun-uws/src/Http2Context.h.

import * as hpack_mod from "../hpack/mod.cp";
import header_mod from "./quic/Header.cp";

pub type Decoder = hpack_mod.Decoder;
pub type Encoder = hpack_mod.Encoder;
pub type Indexing = hpack_mod.Indexing;
pub type ByteBuf = hpack_mod.ByteBuf;
pub type Header = header_mod.Header;

/// `": "` and the line end, so that the limits are those of HTTP/1.
pub const FIELD_OVERHEAD: usize = 4;

@c {
    fn malloc(size: usize): *!?;
    fn free(ptr: *!?);
}

pub struct Hpack {
    encoder: Encoder,
    decoder: Decoder,

    static fn init(allocator: std.mem.Allocator): Hpack {
        return Hpack{ encoder: Encoder.withHistory(allocator), decoder: Decoder.init(allocator) };
    }

    ~init() {
        _.encoder.~init();
        _.decoder.~init();
    }

    fn setPeerTableSize(*_, size: u32) {
        _.encoder.setMaxTableSize(size);
    }
}

/// Owned growable array of `Header` entries with deterministic RAII cleanup.
pub struct HeaderVec {
    ptr: ([*]Header!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    ~init() {
        if (p := _.ptr) {
            unsafe { free(@ptrCast(p)); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }

    fn len(): usize { return _.len_val; }
    fn clear(*_) { _.len_val = 0; }
    fn asPtr(): ([*]const Header!)? { if (p := _.ptr) return p; return null; }

    fn push(*_, item: Header) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            const raw = unsafe { malloc(new_cap * @sizeOf(Header)) } ?? @panic("OOM");
            let new_ptr: [*]Header! = unsafe { @ptrCast(@alignCast(raw)) };
            if (old := _.ptr) {
                unsafe {
                    @memcpy(new_ptr[0.._.len_val], old[0.._.len_val]);
                    free(@ptrCast(old));
                }
            }
            _.ptr = new_ptr;
            _.cap_val = new_cap;
        }
        if (p := _.ptr) {
            let mut_p = p;
            unsafe { mut_p[_.len_val] = item; }
            _.len_val += 1;
        }
    }
}

/// What the result of a call points into, until the next call.
pub struct HpackBuffer {
    bytes: ByteBuf,
    fields: HeaderVec,
    scratch: ByteBuf,

    static fn init(allocator: std.mem.Allocator): HpackBuffer {
        return HpackBuffer{
            bytes: ByteBuf.init(allocator),
            fields: HeaderVec{},
            scratch: ByteBuf.init(allocator),
        };
    }

    ~init() {
        _.bytes.~init();
        _.fields.~init();
        _.scratch.~init();
    }

    fn decode(*_, decoder: *Decoder, block: []const u8, limits: Limits): Status {
        _.bytes.resize(limits.size, 0);
        _.fields.clear();
        let room = CopyRoom{ slice: _.bytes.sliceMut() };
        let size: usize = 0;
        let count: usize = 0;
        let fields_iter = decoder.decode(block, *_.scratch);
        while (true) {
            const next_opt = fields_iter.next() catch |e| {
                if (e == error.FieldTooLong) return .OverHardLimit;
                return .Malformed;
            };
            if (next_opt == null) {
                return if (count == _.fields.len()) .Complete else .OverLimit;
            }
            const field = next_opt.?;
            size += field.name.len + field.value.len + FIELD_OVERHEAD;
            count += 1;
            if (size > limits.hard_size || count > limits.hard_fields) return .OverHardLimit;
            if (size <= limits.size && count <= limits.fields) {
                const name = if (field.static_index == 0)
                    copyTo(&room, field.name)
                else
                    hpack_mod.staticName(field.static_index);
                let hdr = Header.init(name, copyTo(&room, field.value), null);
                hdr.qpack_index = @as(i32, field.static_index);
                _.fields.push(hdr);
            }
        }
    }

    fn encode(*_, encoder: *Encoder, bytes: []const u8, fields: []const HeaderRef, indexing: Indexing) {
        _.bytes.clear();
        let blk = encoder.block(*_.bytes);
        for (field of fields) {
            const ns = @as(usize, field.name_offset);
            const vs = @as(usize, field.value_offset);
            blk.field(bytes[ns .. ns + @as(usize, field.name_len)], bytes[vs .. vs + @as(usize, field.value_len)], indexing);
        }
    }
}

@c pub struct HeaderRef { name_offset: u32, name_len: u32, value_offset: u32, value_len: u32 }
@c pub struct Limits { size: usize, fields: usize, hard_size: usize, hard_fields: usize }
pub enum Status: u8 { Complete = 0, OverLimit = 1, OverHardLimit = 2, Malformed = 3 }
@c pub struct Decoded { fields: ([*]const Header!)?, count: u32, status: Status }
@c pub struct Encoded { bytes: ([*]const u8!)?, len: usize }

struct CopyRoom {
    slice: []u8,
}

fn copyTo(room: *CopyRoom, bytes: []const u8): []const u8 {
    const cur = room.slice;
    const copy = cur[0..bytes.len];
    @memcpy(copy, bytes);
    room.slice = cur[bytes.len..];
    return copy;
}

fn sliceFromRaw(comptime T: type, ptr: ([*]const T!)?, len: usize): []const T {
    if (len == 0) return [];
    if (p := ptr) return unsafe { p[0..len] };
    return [];
}

@callconv(.c)
pub fn Bun__Hpack__create(): *Hpack! {
    const raw = unsafe { malloc(@sizeOf(Hpack)) } ?? @panic("OOM");
    let ptr: *Hpack! = unsafe { @ptrCast(@alignCast(raw)) };
    unsafe { ptr.* = Hpack.init(std.heap.c_allocator); }
    return ptr;
}

@callconv(.c)
pub fn Bun__Hpack__destroy(hpack: (*Hpack!)?) {
    if (p := hpack) {
        let mut_p = p;
        unsafe { mut_p.~init(); free(@ptrCast(mut_p)); }
    }
}

@callconv(.c)
pub fn Bun__HpackBuffer__create(): *HpackBuffer! {
    const raw = unsafe { malloc(@sizeOf(HpackBuffer)) } ?? @panic("OOM");
    let ptr: *HpackBuffer! = unsafe { @ptrCast(@alignCast(raw)) };
    unsafe { ptr.* = HpackBuffer.init(std.heap.c_allocator); }
    return ptr;
}

@callconv(.c)
pub fn Bun__HpackBuffer__destroy(buffer: (*HpackBuffer!)?) {
    if (p := buffer) {
        let mut_p = p;
        unsafe { mut_p.~init(); free(@ptrCast(mut_p)); }
    }
}

@callconv(.c)
pub fn Bun__Hpack__setPeerTableSize(hpack: *Hpack!, size: u32) {
    let mut_h = hpack;
    unsafe { mut_h.setPeerTableSize(size); }
}

/// Safety: `block` points to `len` bytes. It may be null if there are none.
@callconv(.c)
pub fn Bun__Hpack__decode(hpack: *Hpack!, buffer: *HpackBuffer!, block: ([*]const u8!)?, len: usize, limits: *const Limits!): Decoded {
    let mut_h = hpack;
    let mut_b = buffer;
    const status = unsafe { mut_b.decode(*mut_h.decoder, sliceFromRaw(u8, block, len), limits.*) };
    if (status != .Complete) unsafe { mut_b.fields.clear(); }
    return Decoded{ fields: unsafe { mut_b.fields.asPtr() }, count: @intCast(unsafe { mut_b.fields.len() }), status: status };
}

/// Safety: `bytes` points to `len` bytes and `fields` to `count` items. Either may be null if empty.
@callconv(.c)
pub fn Bun__Hpack__encode(hpack: *Hpack!, buffer: *HpackBuffer!, bytes: ([*]const u8!)?, len: usize, fields: ([*]const HeaderRef!)?, count: usize, may_index: bool): Encoded {
    let mut_h = hpack;
    let mut_b = buffer;
    const indexing: Indexing = if (may_index) .allowed else .without;
    unsafe { mut_b.encode(*mut_h.encoder, sliceFromRaw(u8, bytes, len), sliceFromRaw(HeaderRef, fields, count), indexing); }
    const out = unsafe { mut_b.bytes.slice() };
    return Encoded{ bytes: if (out.len == 0) null else out.ptr, len: out.len };
}

comptime {
    const f_create = Bun__Hpack__create;
    const f_destroy = Bun__Hpack__destroy;
    const f_buf_create = Bun__HpackBuffer__create;
    const f_buf_destroy = Bun__HpackBuffer__destroy;
    const f_set_table = Bun__Hpack__setPeerTableSize;
    const f_decode = Bun__Hpack__decode;
    const f_encode = Bun__Hpack__encode;
    @export(&f_create, .{ name: "Bun__Hpack__create" });
    @export(&f_destroy, .{ name: "Bun__Hpack__destroy" });
    @export(&f_buf_create, .{ name: "Bun__HpackBuffer__create" });
    @export(&f_buf_destroy, .{ name: "Bun__HpackBuffer__destroy" });
    @export(&f_set_table, .{ name: "Bun__Hpack__setPeerTableSize" });
    @export(&f_decode, .{ name: "Bun__Hpack__decode" });
    @export(&f_encode, .{ name: "Bun__Hpack__encode" });
}
