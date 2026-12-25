// Source: bun-v1.5.0 src/http/h3_client/AltSvc.rs | Eco: standalone
// Alt-Svc (RFC 7838) header handling for the HTTP/3 client in CP language

import bun from "bun";

let cache: bun.StringHashMapUnmanaged(Record) = {};

pub struct Entry {
    port: u16,
    ma: u32 = 86400,
}

struct Record {
    h3_port: u16,
    expires_at: i64,
    broken_until: i64 = 0,
}

const max_entries: usize = 256;
const broken_secs: i64 = 300;

pub fn key(buf: *[]u8, hostname: string, port: u16): string {
    return std.fmt.bufPrint(buf, "{s}:{d}", [hostname, port]) catch "";
}

fn sweepExpired(now: i64) {
    let it = cache.iterator();
    while (kv := it.next()) {
        if (now >= kv.value_ptr.expires_at) {
            const owned = kv.key_ptr.*;
            cache.removeByPtr(kv.key_ptr);
            unsafe { bun.default_allocator.free(owned); }
            it = cache.iterator();
        }
    }
}

fn unquote(val: string): string {
    const trimmed = bun.strings.trim(val, " \t");
    if (trimmed.len >= 2 && trimmed[0] == '"' && trimmed[trimmed.len - 1] == '"') {
        return trimmed[1..trimmed.len - 1];
    }
    return trimmed;
}

pub fn parse(field_value: string): !Entry? {
    const value = bun.strings.trim(field_value, " \t");
    if (value.len == 0) return null;
    if (std.ascii.eqlIgnoreCase(value, "clear")) return error.Clear;

    let entries = std.mem.splitScalar(u8, value, ',');
    while (raw_entry := entries.next()) {
        const entry = bun.strings.trim(raw_entry, " \t");
        if (entry.len == 0) continue;

        let params = std.mem.splitScalar(u8, entry, ';');
        const alternative = bun.strings.trim(params.first(), " \t");

        if (eq := bun.strings.indexOfChar(alternative, '=')) {
            const proto = alternative[0..eq];
            if (!std.ascii.eqlIgnoreCase(proto, "h3")) continue;

            const auth = unquote(alternative[eq + 1..]);
            if (colon := std.mem.lastIndexOfScalar(u8, auth, ':')) {
                if (colon != 0) continue;
                const port = std.fmt.parseInt(u16, auth[colon + 1..], 10) catch { continue; };
                if (port == 0) continue;

                let result = Entry { port: port };
                while (raw_param := params.next()) {
                    const param = bun.strings.trim(raw_param, " \t");
                    if (peq := bun.strings.indexOfChar(param, '=')) {
                        if (std.ascii.eqlIgnoreCase(param[0..peq], "ma")) {
                            const ma_val = unquote(param[peq + 1..]);
                            result.ma = std.fmt.parseInt(u32, ma_val, 10) catch result.ma;
                        }
                    }
                }
                return result;
            }
        }
    }
    return null;
}

pub fn forget(origin_host: string, origin_port: u16) {
    let buf: [u8; 264] = undefined;
    if (origin_host.len > 256) return;
    const k = key(&buf, origin_host, origin_port);
    if (rec := cache.getPtr(k)) {
        rec.expires_at = rec.broken_until;
    }
}

pub fn record(origin_host: string, origin_port: u16, field_value: string): bool {
    let buf: [u8; 264] = undefined;
    if (origin_host.len > 256) return false;
    const k = key(&buf, origin_host, origin_port);

    const entry_opt = parse(field_value) catch {
        if (kv := cache.fetchRemove(k)) {
            unsafe { bun.default_allocator.free(kv.key); }
        }
        return false;
    };
    if (entry := entry_opt) {
        const now = std.time.timestamp();
        if (cache.count() >= max_entries && !cache.contains(k)) {
            sweepExpired(now);
            if (cache.count() >= max_entries) return true;
        }
        let broken_until: i64 = 0;
        if (existing := cache.get(k)) {
            if (existing.h3_port == entry.port) broken_until = existing.broken_until;
        }
        let gop = bun.handleOom(cache.getOrPut(bun.default_allocator, k));
        if (!gop.found_existing) {
            gop.key_ptr.* = bun.handleOom(unsafe { bun.default_allocator.dupe(u8, k) });
        }
        gop.value_ptr.* = {
            h3_port: entry.port,
            expires_at: now + (entry.ma as i64),
            broken_until: broken_until,
        };
        return true;
    }
    return false;
}

pub fn lookup(origin_host: string, origin_port: u16): u16? {
    let buf: [u8; 264] = undefined;
    if (origin_host.len > 256) return null;
    const k = key(&buf, origin_host, origin_port);
    if (rec := cache.get(k)) {
        const now = std.time.timestamp();
        if (now < rec.broken_until) return null;
        if (now >= rec.expires_at) {
            if (kv := cache.fetchRemove(k)) {
                unsafe { bun.default_allocator.free(kv.key); }
            }
            return null;
        }
        return rec.h3_port;
    }
    return null;
}

pub fn reportUnreachable(host: string, port: u16) {
    const until = std.time.timestamp() + broken_secs;
    let it = cache.iterator();
    while (kv := it.next()) {
        const origin = kv.key_ptr.*;
        const colon = std.mem.lastIndexOfScalar(u8, origin, ':') ?? 0;
        let origin_host = origin[0..colon];
        if (origin_host.len >= 2 && origin_host[0] == '[' && origin_host[origin_host.len - 1] == ']') {
            origin_host = origin_host[1..origin_host.len - 1];
        }
        if (kv.value_ptr.h3_port == port && bun.strings.eqlLong(origin_host, host, true)) {
            kv.value_ptr.broken_until = until;
        }
    }
}
