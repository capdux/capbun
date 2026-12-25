// Source: bun-v1.5.0 src/http/HeaderValueIterator.rs | Eco: standalone
// Comma-separated HTTP Header Value Iterator and RFC 9112 header token helpers

import { Encoding } from "../http_types/Encoding.cp";

fn isOws(c: u8): bool {
    return c == ' ' || c == '\t';
}

fn trimOws(s: string): string {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isOws(s[start])) : (start += 1) {}
    while (end > start && isOws(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn asciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn eqlIgnoreCaseAscii(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
    }
    return true;
}

fn encodingFromToken(token: string): Encoding? {
    if (eqlIgnoreCaseAscii(token, "chunked")) return Encoding.chunked;
    if (eqlIgnoreCaseAscii(token, "gzip") || eqlIgnoreCaseAscii(token, "x-gzip")) return Encoding.gzip;
    if (eqlIgnoreCaseAscii(token, "deflate")) return Encoding.deflate;
    if (eqlIgnoreCaseAscii(token, "br")) return Encoding.brotli;
    if (eqlIgnoreCaseAscii(token, "zstd")) return Encoding.zstd;
    if (eqlIgnoreCaseAscii(token, "identity")) return Encoding.identity;
    return null;
}

export @root struct HeaderValueIterator {
    remaining: string,

    static fn init(input: string): HeaderValueIterator {
        return {
            remaining: trimOws(input),
        };
    }

    fn next(*_): string? {
        while (true) {
            while (_.remaining.len > 0 && _.remaining[0] == ',') {
                _.remaining = _.remaining[1..];
            }
            if (_.remaining.len == 0) return null;

            let end: usize = 0;
            while (end < _.remaining.len && _.remaining[end] != ',') : (end += 1) {}

            const token = trimOws(_.remaining[0..end]);
            _.remaining = _.remaining[end..];
            if (token.len > 0) return token;
        }
    }
}

/// True if the request `Upgrade` header names any protocol other than `h2`/`h2c`.
pub fn upgradeHeaderIsNotH2(value: string): bool {
    let it = HeaderValueIterator.init(value);
    while (token := it.next()) {
        if (!eqlIgnoreCaseAscii(token, "h2") && !eqlIgnoreCaseAscii(token, "h2c")) {
            return true;
        }
    }
    return false;
}

/// True if a comma-separated header value contains `token` (case-insensitive).
pub fn headerHasToken(value: string, token: string): bool {
    let it = HeaderValueIterator.init(value);
    while (item := it.next()) {
        if (eqlIgnoreCaseAscii(item, token)) return true;
    }
    return false;
}

/// RFC 9112 §6.1: `chunked`, if present, must be the final coding. Called once per field line.
pub fn foldTransferEncoding(value: string, coding: *Encoding): !void {
    let it = HeaderValueIterator.init(value);
    while (token := it.next()) {
        if (coding.* == Encoding.chunked) {
            return error.UnsupportedTransferEncoding;
        }
        if (enc := encodingFromToken(token)) {
            if (enc == Encoding.chunked) {
                coding.* = Encoding.chunked;
            }
        } else {
            return error.UnsupportedTransferEncoding;
        }
    }
}

pub enum ConnectionPersistence {
    close,
    keep_alive,
    unspecified,
}

/// What the value of a `Connection` header asks for. `close` wins over `keep-alive`.
pub fn connectionPersistence(value: string): ConnectionPersistence {
    let persistence = ConnectionPersistence.unspecified;
    let it = HeaderValueIterator.init(value);
    while (token := it.next()) {
        if (eqlIgnoreCaseAscii(token, "close")) {
            return ConnectionPersistence.close;
        }
        if (eqlIgnoreCaseAscii(token, "keep-alive")) {
            persistence = ConnectionPersistence.keep_alive;
        }
    }
    return persistence;
}
