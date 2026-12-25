// Source: bun-v1.5.0 src/hpack/encoder.rs | Eco: standalone

import * as static_table from "./static_table.cp";
import * as integer from "./integer.cp";
import * as huffman from "./huffman.cp";
import * as dt from "./dynamic_table.cp";

pub type ByteBuf = dt.ByteBuf;
pub type Name = dt.Name;

/// The peer may allow more.
const MAX_TABLE_SIZE: usize = dt.DEFAULT_TABLE_SIZE;

pub enum Indexing {
    /// As the encoder sees fit.
    allowed,
    /// The field stays out of the table of this connection.
    without,
    /// The field stays out of the tables of later hops too (RFC 7541 §6.2.3).
    never,
}

/// Chains the entries of a bucket, from the newest on. Evicted entries drop out as their numbers no longer lead anywhere.
pub struct Links {
    field_hash: u32,
    name_hash: u32,
    older_by_field: u16,
    older_by_name: u16,
}

pub type EncoderTable = dt.DynamicTable<Links>;

/// A third of the most entries that a table can have, which is about how many it usually has.
fn historyLen(table_size: usize): usize {
    return table_size / dt.entrySize(0, 0) / 3;
}

const HISTORY_CAP: usize = historyLen(MAX_TABLE_SIZE);

/// The hashes of the latest fields.
struct History {
    hashes: [HISTORY_CAP]u32,
    len: usize,
    next: usize,
    is_full: bool,

    static fn init(table_size: usize): History {
        return History{
            hashes: [@as(u32, 0); HISTORY_CAP],
            len: historyLen(table_size),
            next: 0,
            is_full: false,
        };
    }

    fn add(*_, hash: u32) {
        if (_.len == 0) return;
        _.hashes[_.next] = hash;
        _.next += 1;
        if (_.next >= _.len) {
            _.next = 0;
            _.is_full = _.len != 0;
        }
    }

    /// Returns whether to index the field.
    fn addAndJudge(*_, hash: u32): bool {
        let is_repeated = false;
        let i: usize = 0;
        while (i < HISTORY_CAP) : (i += 1) {
            if (_.hashes[i] == hash) {
                is_repeated = true;
            }
        }
        _.add(hash);
        return is_repeated || !_.is_full;
    }
}

struct FieldName {
    bytes: []const u8,
    /// Of the first entry with this name, or 0.
    static_index: u8,
    hash: u32,
}

/// The state of one direction of a connection.
pub struct Encoder {
    table: EncoderTable,
    next_number: u16,
    newest_by_field: [128]u16,
    /// Without the names of the static table.
    newest_by_name: [32]u16,
    /// Of those that the peer has asked for since the last block.
    smallest_size: u32?,
    history: History?,

    /// Indexes every field that it may.
    static fn init(allocator: std.mem.Allocator): Encoder {
        return Encoder{
            table: EncoderTable.init(allocator),
            // Far from the zeros below.
            next_number: 0x8000,
            newest_by_field: [@as(u16, 0); 128],
            newest_by_name: [@as(u16, 0); 32],
            smallest_size: null,
            history: null,
        };
    }

    /// After the first few fields, indexes only those that it has recently seen.
    static fn withHistory(allocator: std.mem.Allocator): Encoder {
        let enc = Encoder.init(allocator);
        enc.history = History.init(MAX_TABLE_SIZE);
        return move enc;
    }

    ~init() {
        _.table.~init();
    }

    /// For when the peer sends a `SETTINGS_HEADER_TABLE_SIZE`.
    fn setMaxTableSize(*_, max_table_size: u32) {
        const smallest: u32 = _.smallest_size ?? @as(u32, @intCast(MAX_TABLE_SIZE));
        _.smallest_size = @min(smallest, max_table_size);
        const size = @min(MAX_TABLE_SIZE, usize(max_table_size));
        if (_.history != null && size != _.table.maxSize()) {
            _.history = History.init(size);
        }
        _.table.setMaxSize(size);
    }

    /// Starts a header block, which is appended to `out`.
    fn block(*_, out: *ByteBuf): Block {
        if (smallest_u32 := _.smallest_size) {
            _.smallest_size = null;
            const smallest = usize(smallest_u32);
            integer.write(0x20, 5, smallest, out);
            if (smallest < _.table.maxSize()) {
                integer.write(0x20, 5, _.table.maxSize(), out);
            }
        }
        return Block{
            encoder: unsafe { _ as *Encoder! },
            out: unsafe { out as *ByteBuf! },
        };
    }

    fn findField(name: FieldName, val: []const u8, hash: u32): usize? {
        let number: u16 = _.newest_by_field[usize(hash) & 127];
        let last_distance: usize = 0;
        while (true) {
            const distance = usize(_.next_number -% number);
            if (distance <= last_distance) return null;
            const entry = _.table.get(distance - 1) ?? return null;
            if (entry.links.field_hash == hash && entry.place.static_index == name.static_index) {
                if (std.mem.eql(u8, _.table.value(entry.place), val)) {
                    if (name.static_index != 0 || std.mem.eql(u8, _.table.name(entry.place.name()), name.bytes)) {
                        return static_table.LEN + distance;
                    }
                }
            }
            number = entry.links.older_by_field;
            last_distance = distance;
        }
    }

    fn findName(name: FieldName): usize? {
        if (name.static_index != 0) {
            return usize(name.static_index);
        }
        let number: u16 = _.newest_by_name[usize(name.hash) & 31];
        let last_distance: usize = 0;
        while (true) {
            const distance = usize(_.next_number -% number);
            if (distance <= last_distance) return null;
            const entry = _.table.get(distance - 1) ?? return null;
            if (entry.links.name_hash == name.hash && std.mem.eql(u8, _.table.name(entry.place.name()), name.bytes)) {
                return static_table.LEN + distance;
            }
            number = entry.links.older_by_name;
            last_distance = distance;
        }
    }

    fn insert(*_, name: FieldName, val: []const u8, field_hash: u32) {
        const number = _.next_number;
        _.next_number = number +% 1;
        const field_slot = usize(field_hash) & 127;
        const older_by_field = _.newest_by_field[field_slot];
        _.newest_by_field[field_slot] = number;

        let table_name = Name{ fresh: name.bytes };
        let older_by_name: u16 = number;
        if (name.static_index == 0) {
            const name_slot = usize(name.hash) & 31;
            older_by_name = _.newest_by_name[name_slot];
            _.newest_by_name[name_slot] = number;
        } else {
            table_name = Name{ static: name.static_index };
        }
        const links = Links{
            field_hash: field_hash,
            name_hash: name.hash,
            older_by_field: older_by_field,
            older_by_name: older_by_name,
        };
        * = _.table.insert(table_name, val, links);
    }
}

/// A header block in the making. The peer has to get all of them, in order.
pub struct Block {
    encoder: *Encoder!,
    out: *ByteBuf!,

    fn field(*_, name_bytes: []const u8, val: []const u8, indexing: Indexing) {
        const same_name = static_table.find(name_bytes);
        const name_hash: u32 = if (same_name.start == 0)
            @as(u32, @truncate(std.hash.Wyhash.hash(0, name_bytes)))
        else
            u32(same_name.start);
        const name = FieldName{
            bytes: name_bytes,
            static_index: same_name.start,
            hash: name_hash,
        };

        let to_insert: u32? = null;
        if (indexing != .never) {
            let idx: u8 = same_name.start;
            while (idx < same_name.end) : (idx += 1) {
                if (std.mem.eql(u8, static_table.value(idx), val)) {
                    unsafe {
                        if (_.encoder.history != null) {
                            _.encoder.history.?.add(0);
                        }
                        _.out.push(0x80 | idx);
                    }
                    return;
                }
            }
            const max_sz = unsafe { _.encoder.table.maxSize() };
            if (dt.entrySize(name.bytes.len, val.len) <= max_sz) {
                const hash: u32 = @truncate(std.hash.Wyhash.hash(u64(name.hash), val));
                const found_field = unsafe { _.encoder.findField(name, val, hash) };
                if (found_idx := found_field) {
                    unsafe {
                        if (_.encoder.history != null) {
                            _.encoder.history.?.add(hash);
                        }
                        integer.write(0x80, 7, found_idx, _.out);
                    }
                    return;
                }
                let is_worth_it = true;
                unsafe {
                    if (_.encoder.history != null) {
                        is_worth_it = _.encoder.history.?.addAndJudge(hash);
                    }
                }
                if (is_worth_it && indexing == .allowed) {
                    to_insert = hash;
                }
            }
        }

        let pattern: u8 = 0x00;
        let prefix_bits: u32 = 4;
        if (to_insert != null) {
            pattern = 0x40;
            prefix_bits = 6;
        } else if (indexing == .never) {
            pattern = 0x10;
            prefix_bits = 4;
        }

        const found_name = unsafe { _.encoder.findName(name) };
        if (name_idx := found_name) {
            unsafe {
                integer.write(pattern, prefix_bits, name_idx, _.out);
            }
        } else {
            unsafe {
                _.out.push(pattern);
                writeLiteral(name.bytes, _.out);
            }
        }
        unsafe {
            writeLiteral(val, _.out);
        }
        if (hash := to_insert) {
            unsafe {
                _.encoder.insert(name, val, hash);
            }
        }
    }
}

struct SliceSink {
    buf: []u8,
    at: usize,

    fn push(*_, byte: u8) {
        _.buf[_.at] = byte;
        _.at += 1;
    }
}

/// A string literal (RFC 7541 §5.2).
fn writeLiteral(text: []const u8, out: *ByteBuf!) {
    const SHORT_ROOM: [64]u8 = [@as(u8, 0); 64];
    const start = unsafe { out.len() };
    const text_start = start + integer.writtenLen(7, text.len);
    const end = text_start + text.len + huffman.SLACK;
    if (end - start <= SHORT_ROOM.len) {
        unsafe { out.extendFromSlice(SHORT_ROOM[0..]); }
    } else {
        unsafe { out.resize(end, 0); }
    }
    const room = unsafe { out.sliceMut()[text_start..end] };
    const encoded = huffman.encode(text, room);
    if (len := encoded) {
        if (len >= 1) {
            unsafe { out.truncate(text_start + len); }
            let sink = SliceSink{
                buf: unsafe { out.sliceMut() },
                at: start,
            };
            integer.write(0x80, 7, len, *sink);
            if (sink.at < text_start) {
                unsafe { out.drainRange(sink.at, text_start); }
            }
            return;
        }
    }
    unsafe {
        out.truncate(start);
        integer.write(0x00, 7, text.len, out);
        out.extendFromSlice(text);
    }
}
