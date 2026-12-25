// Source: bun-v1.5.0 src/http_types/h2/fields.rs
//! Checks on the fields of an inbound HTTP/2 header block (RFC 9113 §8.2).

import std from "std";

/// RFC 9110 §5.6.2 `tchar` without ASCII uppercase (for HTTP/2 lowercase header names).
@inline fn isLowerTokenChar(c: u8): bool {
    return switch (c) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => true,
        '0'..='9', 'a'..='z' => true,
        else => false,
    };
}

/// Returns true unless `name` is lowercase token characters, after the ":" of a pseudo-header (§8.2.1).
pub fn isMalformedName(name: []const u8): bool {
    const rest = if (name.len > 0 && name[0] == ':') name[1..] else name;
    if (rest.len == 0) return true;
    for (c of rest) {
        if (!isLowerTokenChar(c)) return true;
    }
    return false;
}

/// Returns true if `value` has a NUL, CR or LF (§8.2.1).
@inline pub fn isMalformedValue(value: []const u8): bool {
    for (c of value) {
        if (c == 0 || c == '\r' || c == '\n') return true;
    }
    return false;
}

/// Returns true if `value` has a control byte other than HTAB (RFC 9110 §5.5).
@inline pub fn hasControlByte(value: []const u8): bool {
    for (c of value) {
        if ((c < ' ' && c != '\t') || c == 0x7f) return true;
    }
    return false;
}

/// Returns true if `value` starts or ends with SP or HTAB (§8.2.1).
@inline pub fn hasEdgeWhitespace(value: []const u8): bool {
    if (value.len == 0) return false;
    const first = value[0];
    const last = value[value.len - 1];
    return first == ' ' || first == '\t' || last == ' ' || last == '\t';
}

/// Returns true for the connection-specific fields that make a block malformed (§8.2.2). `te` depends on its value.
@inline pub fn isConnectionSpecific(name: []const u8): bool {
    return std.mem.eql(u8, name, "connection")
        || std.mem.eql(u8, name, "keep-alive")
        || std.mem.eql(u8, name, "proxy-connection")
        || std.mem.eql(u8, name, "transfer-encoding")
        || std.mem.eql(u8, name, "upgrade");
}

/// Self-check suite mirroring RFC 9113 §8.2 unit tests.
pub fn runSelfTests() {
    std.debug.assert(!isMalformedName("accept"));
    std.debug.assert(!isMalformedName(":path"));
    std.debug.assert(!isMalformedName("x-1_2"));
    std.debug.assert(isMalformedName(""));
    std.debug.assert(isMalformedName(":"));
    std.debug.assert(isMalformedName("Accept"));
    std.debug.assert(isMalformedName("a:b"));
    std.debug.assert(!isMalformedValue("a\tb \x7f"));
    std.debug.assert(isMalformedValue("a\r"));
    std.debug.assert(hasControlByte("a\x7f"));
    std.debug.assert(!hasControlByte("a\tb"));
    std.debug.assert(hasEdgeWhitespace(" a"));
    std.debug.assert(!hasEdgeWhitespace("a b"));
}
