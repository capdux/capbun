// Source: bun-v1.5.0 src/valkey/command.rs | Eco: decouple
//! Valkey command encoding, reply classification, and subscription ACK helpers.

import std from "std";
import * as proto from "./valkey_protocol.cp";
import * as listeners from "./listeners.cp";

const RESPValue = proto.RESPValue;
pub type ByteBuf = listeners.OwnedList(u8);

/// What a command's promise resolves with.
pub enum Reply: u8 {
    Value,
    /// An integer reply, as `reply > 0`.
    Bool,
    /// Bulk and verbatim strings, as buffers.
    Binary,
    /// The same, but for the cursor that comes first.
    Page,
    /// Status replies and big numbers too.
    Buffer,

    fn keepsBytes(): bool {
        return switch (_) {
            .Value, .Bool => false,
            .Binary, .Page, .Buffer => true,
        };
    }

    /// The keys of an object are text.
    fn refuses(value: *const RESPValue): bool {
        return (_ == .Binary || _ == .Page) && hasBinaryKey(value);
    }
}

fn hasBinaryKey(value: *const RESPValue): bool {
    return switch (value.*) {
        .Map entries => {
            for (entry of entries) {
                if (!isText(&entry.key) || hasBinaryKey(&entry.value)) return true;
            }
            return false;
        },
        .Array items => {
            for (item of items) { if (hasBinaryKey(&item)) return true; }
            return false;
        },
        .Set items => {
            for (item of items) { if (hasBinaryKey(&item)) return true; }
            return false;
        },
        .Push push_val => {
            for (item of push_val.data) { if (hasBinaryKey(&item)) return true; }
            return false;
        },
        else => false,
    };
}

fn isText(key: *const RESPValue): bool {
    return switch (key.*) {
        .SimpleString bytes => std.unicode.utf8ValidateSlice(bytes),
        .BulkString maybe_bytes => if (bytes := maybe_bytes) std.unicode.utf8ValidateSlice(bytes) else true,
        .VerbatimString verb => std.unicode.utf8ValidateSlice(verb.content),
        .BigNumber bytes => std.unicode.utf8ValidateSlice(bytes),
        .Error bytes => std.unicode.utf8ValidateSlice(bytes),
        .Integer, .Double, .Boolean, .Null => true,
        else => false,
    };
}

/// For a reply that was refused: every map becomes an array of `[key, value]`.
pub fn mapsToPairs(value: *RESPValue, allocator: std.mem.Allocator) {
    switch (value.*) {
        .Map entries => {
            let pairs = unsafe { allocator.alloc(RESPValue, entries.len) } catch @panic("OOM");
            let i: usize = 0;
            while (i < entries.len) : (i += 1) {
                let pair = unsafe { allocator.alloc(RESPValue, 2) } catch @panic("OOM");
                const entry_key = entries[i].key;
                pair[0] = switch (entry_key) {
                    .SimpleString bytes => if (!std.unicode.utf8ValidateSlice(bytes)) RESPValue{ BulkString: bytes } else entry_key,
                    .BigNumber bytes => if (!std.unicode.utf8ValidateSlice(bytes)) RESPValue{ BulkString: bytes } else entry_key,
                    .Error bytes => if (!std.unicode.utf8ValidateSlice(bytes)) RESPValue{ BulkString: bytes } else entry_key,
                    else => entry_key,
                };
                pair[1] = entries[i].value;
                pairs[i] = RESPValue{ Array: pair };
            }
            unsafe { allocator.free(entries); }
            value.* = RESPValue{ Array: pairs };
        },
        else => {},
    }
    switch (value.*) {
        .Array items => { for (*item of items) mapsToPairs(item, allocator); },
        .Set items => { for (*item of items) mapsToPairs(item, allocator); },
        .Push push_val => { for (*item of push_val.data) mapsToPairs(item, allocator); },
        else => {},
    }
}

/// A subscription command, and the push of the same name that acknowledges it.
pub enum Ack: u8 {
    Subscribe,
    PSubscribe,
    SSubscribe,
    Unsubscribe,
    PUnsubscribe,
    SUnsubscribe,

    fn subscribes(): bool {
        return _ == .Subscribe || _ == .PSubscribe || _ == .SSubscribe;
    }

    static fn fromBytes(cmd: []const u8): Ack? {
        if (std.mem.eql(u8, cmd, "subscribe")) return .Subscribe;
        if (std.mem.eql(u8, cmd, "psubscribe")) return .PSubscribe;
        if (std.mem.eql(u8, cmd, "ssubscribe")) return .SSubscribe;
        if (std.mem.eql(u8, cmd, "unsubscribe")) return .Unsubscribe;
        if (std.mem.eql(u8, cmd, "punsubscribe")) return .PUnsubscribe;
        if (std.mem.eql(u8, cmd, "sunsubscribe")) return .SUnsubscribe;
        return null;
    }

    static fn fromBytesAsciiIgnoreCase(cmd: []const u8): Ack? {
        if (std.ascii.eqlIgnoreCase(cmd, "subscribe")) return .Subscribe;
        if (std.ascii.eqlIgnoreCase(cmd, "psubscribe")) return .PSubscribe;
        if (std.ascii.eqlIgnoreCase(cmd, "ssubscribe")) return .SSubscribe;
        if (std.ascii.eqlIgnoreCase(cmd, "unsubscribe")) return .Unsubscribe;
        if (std.ascii.eqlIgnoreCase(cmd, "punsubscribe")) return .PUnsubscribe;
        if (std.ascii.eqlIgnoreCase(cmd, "sunsubscribe")) return .SUnsubscribe;
        return null;
    }
}

pub fn canPipeline(cmd: []const u8): bool {
    const disallowed: [15][]const u8 = [
        "AUTH", "EXEC", "INFO", "QUIT", "MULTI",
        "WATCH", "SCRIPT", "SELECT", "CLUSTER", "DISCARD",
        "UNWATCH", "PIPELINE", "SUBSCRIBE", "PSUBSCRIBE", "UNSUBSCRIBE",
    ];
    for (item of disallowed) {
        if (std.mem.eql(u8, cmd, item)) return false;
    }
    return true;
}

/// Appends the command as a RESP array, growing `out` at most once.
pub fn encode(name: []const u8, args: []const []const u8, out: *ByteBuf) {
    let bulk_lens: usize = 0;
    for (arg of args) bulk_lens += bulkLen(arg);
    out.reserveExact(headerLen(1 + args.len) + bulkLen(name) + bulk_lens);
    writeHeader('*', 1 + args.len, out);
    writeBulk(name, out);
    for (arg of args) writeBulk(arg, out);
}

fn digitCount(n: usize): usize {
    let v = n;
    let d: usize = 1;
    while (v >= 10) : (v /= 10) d += 1;
    return d;
}

fn headerLen(count: usize): usize { return 1 + digitCount(count) + 2; }
fn bulkLen(bytes: []const u8): usize { return headerLen(bytes.len) + bytes.len + 2; }

fn writeHeader(kind: u8, count: usize, out: *ByteBuf) {
    out.push(kind);
    let buf: [24]u8 = undefined;
    const digits = std.fmt.bufPrint(&buf, "{d}", .{ count }) catch unreachable;
    out.extendFromSlice(digits);
    out.extendFromSlice("\r\n");
}

fn writeBulk(bytes: []const u8, out: *ByteBuf) {
    writeHeader('$', bytes.len, out);
    out.extendFromSlice(bytes);
    out.extendFromSlice("\r\n");
}
