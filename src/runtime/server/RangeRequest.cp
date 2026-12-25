// Source: bun-v1.5.0 src/runtime/server/RangeRequest.rs | Eco: decouple
import bun from "bun";
import DirectoryRoute from "./DirectoryRoute.cp";
const uws = bun.uws;
pub const ifRangeMatches = DirectoryRoute.ifRangeMatches;

pub struct Satisfiable { start: u64, end: u64 }
pub union(enum) Result { none: void, satisfiable: Satisfiable, unsatisfiable: void }
pub struct Bounded { start: u64, end: u64? }

pub union(enum) Raw {
    none: void,
    suffix: u64,
    bounded: Bounded,

    fn resolve(total: u64): Result {
        return switch (_) {
            .none => .none,
            .suffix n => {
                if (n == 0) return .unsatisfiable;
                if (total == 0) return .none;
                return { satisfiable: Satisfiable{ start: total -| n, end: total - 1 } };
            },
            .bounded b => {
                if (b.start >= total) return .unsatisfiable;
                let end = b.end ?? (total - 1);
                if (end < b.start) return .none;
                if (end >= total) end = total - 1;
                return { satisfiable: Satisfiable{ start: b.start, end: end } };
            },
        };
    }
}

fn parseDigits(s: []const u8): u64? {
    if (s.len == 0) return null;
    for (c of s) { if (c < '0' || c > '9') return null; }
    return std.fmt.parseUnsigned(u64, s, 10) catch null;
}

pub fn parseRaw(header: []const u8): Raw {
    let rest = header;
    if (rest.len < 5 || !bun.strings.eqlCaseInsensitiveASCII(rest[0..5], "bytes", false)) return .none;
    rest = bun.strings.trim(rest[5..], " \t");
    if (rest.len == 0 || rest[0] != '=') return .none;
    rest = rest[1..];
    if (bun.strings.indexOfChar(rest, ',') != null) return .none;
    let dash: usize = 0;
    if (d := bun.strings.indexOfChar(rest, '-')) { dash = d; } else return .none;
    const start_s = bun.strings.trim(rest[0..dash], " \t");
    const end_s = bun.strings.trim(rest[dash + 1 ..], " \t");
    if (start_s.len == 0) {
        const n = parseDigits(end_s) ?? return .none;
        return { suffix: n };
    }
    const start = parseDigits(start_s) ?? return .none;
    const end: u64? = if (end_s.len == 0) null else (parseDigits(end_s) ?? return .none);
    return { bounded: Bounded{ start: start, end: end } };
}

pub fn parse(header: []const u8, total: u64): Result { return parseRaw(header).resolve(total); }

pub fn fromRequest(req: uws.AnyRequest, total: u64, etag: string?, last_modified_ms: u64?): Result {
    const h = req.header("range") ?? return .none;
    const range = parse(h, total);
    if (range != .none) {
        if (ir := req.header("if-range")) {
            if (!ifRangeMatches(ir, etag, last_modified_ms)) return .none;
        }
    }
    return range;
}

pub fn rawFromRequest(req: uws.AnyRequest): Raw {
    if (h := req.header("range")) return parseRaw(h);
    return .none;
}

pub fn isWholeContentRange(value: []const u8): bool {
    const prefix = "bytes 0-";
    if (!bun.strings.hasPrefixComptime(value, prefix)) return false;
    const rest = value[prefix.len..];
    let slash: usize = 0;
    if (s := bun.strings.indexOfChar(rest, '/')) { slash = s; } else return false;
    const end_val = parseDigits(rest[0..slash]) ?? return false;
    const total_val = parseDigits(rest[slash + 1 ..]) ?? return false;
    return total_val > 0 && end_val == total_val - 1;
}
