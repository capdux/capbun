// Source: bun-v1.5.0 src/dns/client/name.rs | Eco: standalone
//! Domain names, as text and on the wire (RFC 1035 §4.1.4, §5.1).

import system from "./system.cp";
const ByteBuf = system.ByteBuf;

/// On the wire, with the lengths of the labels and the root.
pub const MAX_LEN: usize = 255;
const MAX_LABEL_LEN: u8 = 63;
/// More than a name has labels.
const MAX_POINTERS: usize = 128;
const POINTER: u8 = 0xc0;
/// Behind the header.
const FIRST_IN_MESSAGE: usize = 12;

pub fn isHostnameByte(byte: u8): bool {
    return std.ascii.isAlphanumeric(byte) || byte == '-' || byte == '.' || byte == '_' || byte == '/' || byte == '*';
}

pub fn isHostname(text: []const u8): bool {
    for (byte of text) { if (!isHostnameByte(byte)) return false; }
    return true;
}

/// RFC 7686 §2: no server is asked about these. `wire` is from `encode`.
pub fn isOnion(wire: []const u8): bool {
    if (wire.len < 8) return false;
    const tail = wire[wire.len - 7 .. wire.len];
    if (tail[0] != 5 && tail[0] != '.') return false;
    return std.ascii.eqlIgnoreCase(tail[1..7], "onion\x00");
}

/// Returns the part of `wire` that it takes.
pub fn encode(text: []const u8, wire: *[MAX_LEN]u8): ([]const u8)? {
    const src: []const u8 = if (std.mem.eql(u8, text, ".")) "" else text;
    let src_pos: usize = 0; let label_pos: usize = 0; let room_pos: usize = 1;
    wire[0] = 0;
    while (src_pos < src.len) {
        let byte = src[src_pos]; src_pos += 1;
        if (byte == '.' && wire[label_pos] > 0) {
            if (room_pos >= MAX_LEN) return null;
            label_pos = room_pos; room_pos += 1; wire[label_pos] = 0;
            continue;
        }
        if (byte == '.' || wire[label_pos] == MAX_LABEL_LEN) return null;
        if (byte == '\\') {
            if (unescaped := unescape(src, *src_pos)) { byte = unescaped; } else return null;
        }
        if (!isHostnameByte(byte) || room_pos >= MAX_LEN) return null;
        wire[room_pos] = byte; room_pos += 1; wire[label_pos] += 1;
    }
    if (wire[label_pos] > 0) {
        if (room_pos >= MAX_LEN) return null;
        wire[room_pos] = 0; room_pos += 1;
    }
    return wire[0..room_pos];
}

pub fn canEncode(text: []const u8): bool {
    let wire: [MAX_LEN]u8 = std.mem.zeroes([MAX_LEN]u8);
    return encode(text, *wire) != null;
}

/// What follows a backslash: a byte that stands for itself, or three digits.
fn unescape(src: []const u8, pos: *usize): u8? {
    if (pos.* >= src.len) return null;
    const first = src[pos.*]; pos.* += 1;
    if (!std.ascii.isDigit(first)) return first;
    let value: u16 = @as(u16, first - @as(u8, '0'));
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        if (pos.* >= src.len) return null;
        const ch = src[pos.*]; pos.* += 1;
        if (!std.ascii.isDigit(ch)) return null;
        value = value * 10 + @as(u16, ch - @as(u8, '0'));
        if (value > 255) return null;
    }
    return @intCast(value);
}

/// How many of `bytes` the name at their start takes, up to a pointer.
pub fn lenInPlace(bytes: []const u8): usize? {
    let total: usize = 0;
    while (true) {
        if (total >= bytes.len) return null;
        const tag = bytes[total];
        if (tag == 0) return total + 1;
        if (tag >= 1 && tag <= MAX_LABEL_LEN) { total += 1 + @as(usize, tag); }
        else if (tag >= POINTER) { return total + 2; }
        else return null;
    }
}

/// Calls `visit` with each label of the name at `start`.
fn walk(message: []const u8, start: usize, ctx: auto, comptime visit: fn (@TypeOf(ctx), []const u8) void): bool {
    let at = start; let lowest = start; let total_len: usize = 1; let pointers: usize = 0;
    while (true) {
        if (at >= message.len) return false;
        const tag = message[at];
        if (tag == 0) return true;
        if (tag >= 1 && tag <= MAX_LABEL_LEN) {
            const next = at + 1 + @as(usize, tag);
            total_len += next - at;
            if (total_len > MAX_LEN || next > message.len) return false;
            visit(ctx, message[at + 1 .. next]);
            at = next;
        } else if (tag >= POINTER) {
            if (at + 1 >= message.len) return false;
            const target: usize = (@as(usize, tag & ~POINTER) << 8) | @as(usize, message[at + 1]);
            pointers += 1;
            if (target < FIRST_IN_MESSAGE || target >= lowest || pointers > MAX_POINTERS) return false;
            at = target; lowest = target;
        } else return false;
    }
}

struct CheckState { result: bool, is_first: bool, allow_alias: bool }

fn checkLabel(state: *CheckState, label: []const u8) {
    const first = state.is_first; state.is_first = false;
    for (byte of label) {
        const ok = if (state.allow_alias) (isHostnameByte(byte) && byte != '.')
            else (std.ascii.isAlphanumeric(byte) || byte == '-' || byte == '_');
        if (!ok) state.result = false;
    }
    if (first && label.len > 0 && label[0] == '-') state.result = false;
}

fn noopVisit(ctx: *u8, label: []const u8) { * = ctx; * = label; }

fn writeLabel(text: *ByteBuf, label: []const u8) {
    if (!text.isEmpty()) text.push('.');
    for (byte of label) {
        if (byte == '"' || byte == '.' || byte == ';' || byte == '\\' || byte == '(' || byte == ')' || byte == '@' || byte == '$') {
            const esc: [2]u8 = [ @as(u8, '\\'), byte ];
            text.extendFromSlice(esc[0..2]);
        } else if (byte >= ' ' && byte <= '~') {
            text.push(byte);
        } else {
            const zero: u8 = '0';
            const oct: [4]u8 = [ @as(u8, '\\'), zero + byte / 100, zero + (byte / 10) % 10, zero + byte % 10 ];
            text.extendFromSlice(oct[0..4]);
        }
    }
}

/// A name in a reply.
pub struct Name {
    message: []const u8,
    start: usize,

    fn isValid(): bool {
        let dummy: u8 = 0;
        return walk(_.message, _.start, *dummy, noopVisit);
    }

    /// As `res_hnok(3)`
    fn isHostname(): bool {
        let state = CheckState{ result: true, is_first: true, allow_alias: false };
        * = walk(_.message, _.start, *state, checkLabel);
        return state.result;
    }

    /// It can also be a wildcard or part of a network (RFC 2317 §4).
    fn isAliasTarget(): bool {
        let state = CheckState{ result: true, is_first: true, allow_alias: true };
        * = walk(_.message, _.start, *state, checkLabel);
        return state.result;
    }

    /// Replaces what is in `text` with printable ASCII. The root is empty.
    fn writeTo(text: *ByteBuf) {
        text.clear();
        * = walk(_.message, _.start, text, writeLabel);
    }
}
