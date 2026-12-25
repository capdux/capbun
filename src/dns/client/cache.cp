// Source: bun-v1.5.0 src/dns/client/cache.rs | Eco: standalone
//! Replies that still hold.

import system from "./system.cp";
const System = system.System; const OwnedList = system.OwnedList; const ByteBuf = system.ByteBuf;

const MAX_LIFETIME: u32 = 3600;
const MAX_BYTES: usize = 16 * 1024 * 1024;

pub struct Question {
    bytes: []const u8, hash: u64,
    fn matches(other: []const u8): bool { return std.ascii.eqlIgnoreCase(_.bytes, other); }
}

pub struct DnsMessage {
    bytes: ByteBuf, question_len: usize, lifetime: u32, age: u32,
    ~init() { _.bytes.~init(); }
    fn len(): usize { return _.bytes.len(); }
    fn question(): []const u8 { return _.bytes.asSlice()[0.._.question_len]; }
    fn clone(): DnsMessage { return DnsMessage{ bytes: _.bytes.clone(), question_len: _.question_len, lifetime: _.lifetime, age: _.age }; }
}

/// Times are in whole seconds.
struct Entry {
    hash: u64, message: DnsMessage, stored: u64, expires: u64, stored_wall_clock: i64,
    fn byteSize(): usize { return @sizeOf(Entry) + _.message.len(); }
    ~init() { _.message.~init(); }
}

struct ExpiryKey {
    expires: u64, hash: u64,
    fn lessThan(other: ExpiryKey): bool { return if (_.expires != other.expires) _.expires < other.expires else _.hash < other.hash; }
}

pub struct Cache {
    entries: OwnedList(Entry),
    /// `expires` and `hash` of each entry, and of those that `get` removed early.
    expiries: OwnedList(ExpiryKey),
    bytes: usize,

    static fn init(): Cache { return Cache{ entries: OwnedList(Entry).init(), expiries: OwnedList(ExpiryKey).init(), bytes: 0 }; }
    ~init() { for (*entry of _.entries.asMutSlice()) entry.~init(); _.entries.~init(); _.expiries.~init(); }
    fn reset(*_) { for (*entry of _.entries.asMutSlice()) entry.~init(); _.entries.clear(); _.expiries.clear(); _.bytes = 0; }

    fn heapPush(*_, key: ExpiryKey) {
        _.expiries.push(key);
        let items = _.expiries.asMutSlice(); let i = items.len - 1;
        while (i > 0) {
            const p = (i - 1) / 2;
            if (!items[i].lessThan(items[p])) break;
            const tmp = items[i]; items[i] = items[p]; items[p] = tmp; i = p;
        }
    }

    fn heapPop(*_): ExpiryKey? {
        if (_.expiries.isEmpty()) return null;
        const top = _.expiries.swapRemove(0);
        let items = _.expiries.asMutSlice(); let i: usize = 0;
        while (true) {
            let best = i; const l = i * 2 + 1; const r = i * 2 + 2;
            if (l < items.len && items[l].lessThan(items[best])) best = l;
            if (r < items.len && items[r].lessThan(items[best])) best = r;
            if (best == i) break;
            const tmp = items[i]; items[i] = items[best]; items[best] = tmp; i = best;
        }
        return top;
    }

    fn removeAt(*_, idx: usize) {
        let removed = _.entries.swapRemove(idx);
        _.bytes -= removed.byteSize(); removed.~init();
    }

    fn dropExpired(*_, now: u64) {
        while (!_.expiries.isEmpty()) {
            if (_.expiries.asSlice()[0].expires > now) break;
            const key = _.heapPop().?;
            const items = _.entries.asSlice(); let i: usize = 0;
            while (i < items.len) : (i += 1) {
                if (items[i].expires == key.expires && items[i].hash == key.hash) { _.removeAt(i); break; }
            }
        }
    }

    fn findIndex(question: Question): usize? {
        const items = _.entries.asSlice(); let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (items[i].hash == question.hash && question.matches(items[i].message.question())) return i;
        }
        return null;
    }

    fn get(*_, question: Question, now_secs: u64, sys: System): DnsMessage? {
        _.dropExpired(now_secs);
        const idx = _.findIndex(question) ?? return null;
        const entry = _.entries.asSlice()[idx];
        const raw_wall_age = sys.wallClock() -| entry.stored_wall_clock;
        // The two clocks do not start their seconds together.
        const wall_clock_age: u64 = if (raw_wall_age > 1) @intCast(raw_wall_age - 1) else 0;
        const age = @max(wall_clock_age, now_secs -| entry.stored);
        if ((entry.stored +| age) >= entry.expires) { _.removeAt(idx); return null; }
        let msg = entry.message.clone();
        msg.age = @intCast(@min(age, std.math.maxInt(u32)));
        return move msg;
    }

    fn insert(*_, question: Question, message: DnsMessage, now_secs: u64, sys: System) {
        _.dropExpired(now_secs);
        if (message.lifetime == 0 || _.findIndex(question) != null) return;
        const ttl: u64 = @as(u64, @min(message.lifetime, MAX_LIFETIME));
        let entry = Entry{ hash: question.hash, message: message.clone(), stored: now_secs, expires: now_secs + ttl, stored_wall_clock: sys.wallClock() };
        const entry_bytes = entry.byteSize();
        // What is in use comes back, however short its life is.
        if (_.bytes + entry_bytes > MAX_BYTES) _.reset();
        _.bytes += entry_bytes;
        _.heapPush(ExpiryKey{ expires: entry.expires, hash: entry.hash });
        _.entries.push(move entry);
    }
}
