// Source: bun-v1.5.0 src/hpack/decoder.rs | Eco: standalone

import * as err_mod from "./error.cp";
import * as static_table from "./static_table.cp";
import * as integer from "./integer.cp";
import * as huffman from "./huffman.cp";
import * as dt from "./dynamic_table.cp";

pub type HpackError = err_mod.Error;
pub type ByteBuf = dt.ByteBuf;
pub type Place = dt.Place;
pub type Name = dt.Name;

/// Of a name and its value together, for a `Decoder`.
pub const MAX_FIELD_LEN: usize = 65536;

const MIN_SCRATCH_LEN: usize = 256;
const MAX_SCRATCH_LEN: usize = MAX_FIELD_LEN + huffman.SLACK;

pub struct EmptyLinks {}

pub type DecoderTable = dt.DynamicTable<EmptyLinks>;

/// The state of one direction of a connection. After an error it is out of step with the peer.
pub struct Decoder {
    table: DecoderTable,
    /// What the peer may raise the size of the table to.
    size_limit: usize,

    static fn init(allocator: std.mem.Allocator): Decoder {
        return Decoder{
            table: DecoderTable.init(allocator),
            size_limit: dt.DEFAULT_TABLE_SIZE,
        };
    }

    ~init() {
        _.table.~init();
    }

    /// For when the peer acknowledges a `SETTINGS_HEADER_TABLE_SIZE`.
    fn setMaxTableSize(*_, max_table_size: u32) {
        _.size_limit = usize(max_table_size);
        _.table.setMaxSize(_.size_limit);
    }

    /// Accepts size updates up to `max_table_size` ahead of that.
    fn allowTableSize(*_, max_table_size: u32) {
        _.size_limit = @max(_.size_limit, usize(max_table_size));
    }

    /// `block` is a whole header block. `scratch` is only of use during it, so decoders can share one.
    fn decode(*_, block: []const u8, scratch: *ByteBuf): Fields {
        let rest: []const u8 = block;
        if (block.len > 0 && block[0] >= 0x20 && block[0] < 0x40) {
            rest = _.readSizeUpdates(block);
        }
        return Fields{
            table: unsafe { &_.table },
            scratch: unsafe { scratch as *ByteBuf! },
            block: block,
            rest: rest,
        };
    }

    /// Returns what follows them.
    fn readSizeUpdates(*_, rest_in: []const u8): []const u8 {
        let rest = rest_in;
        let smallest: usize = std.math.maxInt(usize);
        let last: usize = _.table.maxSize();
        while (rest.len > 0 && rest[0] >= 0x20 && rest[0] < 0x40) {
            const first = rest[0];
            let after = rest[1..];
            const size = integer.read(first, 5, *after) catch break;
            if (size > _.size_limit) break;
            smallest = @min(smallest, size);
            last = size;
            rest = after;
        }
        _.table.setMaxSize(@min(smallest, last));
        _.table.setMaxSize(last);
        return rest;
    }
}

pub struct Field {
    /// Not empty.
    name: []const u8,
    value: []const u8,
    never_index: bool,
    /// Of an entry with this name if the peer referred to it, or 0.
    static_index: u8,
}

/// A string literal (RFC 7541 §5.2).
struct HuffmanLiteral {
    bytes: []const u8,
    /// The block as far as the end of `bytes`.
    context: []const u8,
}

union(enum) Literal {
    raw: []const u8,
    huffman: HuffmanLiteral,

    /// The most that `decode` needs.
    fn room(): usize {
        switch (_) {
            .raw => return 0,
            .huffman h => return huffman.maxDecodedLen(h.bytes.len) + huffman.SLACK,
        }
    }

    /// Takes what it fills off `room_buf`.
    fn decode(room_buf: *ScratchRoom): ([]const u8)!HpackError {
        switch (_) {
            .raw bytes => return bytes,
            .huffman h => {
                const len = huffman.decode(h.bytes, h.context, room_buf.buf)?;
                const out = room_buf.buf[0..len];
                room_buf.buf = room_buf.buf[len..];
                return out;
            },
        }
    }
}

struct ScratchRoom {
    buf: []u8,
}

/// The fields of a header block, all of which have to be read.
pub struct Fields {
    table: *DecoderTable!,
    scratch: *ByteBuf!,
    block: []const u8,
    rest: []const u8,

    fn next(*_): (Field?)!HpackError {
        if (_.rest.len == 0) return null;
        const first = _.rest[0];
        _.rest = _.rest[1..];
        if (first < 0x80) {
            const f = _.readLiteral(first)?;
            return f;
        }
        const index = integer.read(first, 7, *_.rest)?;
        let field_name: []const u8 = "";
        let field_value: []const u8 = "";
        let static_index: u8 = 0;
        if (index >= 1 && index <= static_table.LEN) {
            const idx_u8: u8 = @intCast(index);
            field_name = static_table.name(idx_u8);
            field_value = static_table.value(idx_u8);
            static_index = idx_u8;
        } else {
            const place = _.entry(index)?;
            field_name = unsafe { _.table.name(place.name()) };
            field_value = unsafe { _.table.value(place) };
            static_index = place.static_index;
        }
        return Field{
            name: field_name,
            value: field_value,
            never_index: false,
            static_index: static_index,
        };
    }

    fn entry(index: usize): Place!HpackError {
        const age = index -% (static_table.LEN + 1);
        const ent = unsafe { _.table.get(age) };
        if (e := ent) {
            return e.place;
        }
        return error.Malformed;
    }

    fn readString(*_): Literal!HpackError {
        if (_.rest.len == 0) return error.Malformed;
        const first = _.rest[0];
        _.rest = _.rest[1..];
        const len = integer.read(first, 7, *_.rest)?;
        if (len > _.rest.len) return error.Malformed;
        const bytes = _.rest[0..len];
        _.rest = _.rest[len..];
        if (first < 0x80) {
            return Literal{ raw: bytes };
        }
        const ctx_len = _.block.len - _.rest.len;
        return Literal{ huffman: HuffmanLiteral{ bytes: bytes, context: _.block[0..ctx_len] } };
    }

    fn readLiteral(*_, first: u8): Field!HpackError {
        let index: usize = 0;
        if (first >= 0x40) {
            index = integer.read(first, 6, *_.rest)?;
        } else if (first >= 0x20) {
            return error.Malformed;
        } else {
            index = integer.read(first, 4, *_.rest)?;
        }
        if (index == 0) {
            return _.readNameAndValue(first);
        }
        if (index <= static_table.LEN) {
            return _.readValue(first, Name{ static: @intCast(index) });
        }
        const place = _.entry(index)?;
        return _.readValue(first, place.name());
    }

    fn readNameAndValue(*_, first: u8): Field!HpackError {
        const name_lit = _.readString()?;
        const value_lit = _.readString()?;
        let room_buf = ScratchRoom{ buf: unsafe { ensureRoom(_.scratch, name_lit.room() + value_lit.room()) } };
        const decoded_name = name_lit.decode(&room_buf)?;
        if (decoded_name.len == 0) return error.Malformed;
        const decoded_value = value_lit.decode(&room_buf)?;
        return unsafe { makeField(_.table, first, Name{ fresh: decoded_name }, decoded_value) };
    }

    fn readValue(*_, first: u8, name: Name): Field!HpackError {
        const value_lit = _.readString()?;
        let room_buf = ScratchRoom{ buf: unsafe { ensureRoom(_.scratch, value_lit.room()) } };
        const decoded_value = value_lit.decode(&room_buf)?;
        return unsafe { makeField(_.table, first, name, decoded_value) };
    }
}

fn makeField(table: *DecoderTable!, first: u8, name_in: Name, val: []const u8): Field!HpackError {
    let name_cur = name_in;
    const cur_name_len = unsafe { table.name(name_cur).len };
    if (cur_name_len + val.len > MAX_FIELD_LEN) {
        return error.FieldTooLong;
    }
    if (first >= 0x40) {
        const inserted = unsafe { table.insert(name_cur, val, EmptyLinks{}) };
        if (place := inserted) {
            switch (name_cur) {
                .stored => {
                    name_cur = place.name();
                },
                else => {},
            }
        }
    }
    return Field{
        name: unsafe { table.name(name_cur) },
        value: val,
        never_index: first >= 0x10 && first < 0x20,
        static_index: name_cur.staticIndex(),
    };
}

fn ensureRoom(scratch: *ByteBuf, len: usize): []u8 {
    const capped = @min(len, MAX_SCRATCH_LEN);
    const cur_len = unsafe { scratch.len() };
    if (cur_len < capped) {
        const grown = @max(len, 2 * cur_len);
        const clamped = @min(@max(grown, MIN_SCRATCH_LEN), MAX_SCRATCH_LEN);
        unsafe {
            scratch.clear();
            scratch.resize(clamped, 0);
        }
    }
    return unsafe { scratch.sliceMut() };
}
