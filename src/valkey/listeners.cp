// Source: bun-v1.5.0 src/valkey/listeners.rs | Eco: decouple
//! Which `subscribe()` stored each listener that script holds.
import std from "std";
pub type Ticket = u64;
pub type Name = OwnedList(u8);
pub struct IndexRange { start: usize, end: usize, fn isEmpty(): bool { return _.start >= _.end; } fn contains(idx: usize): bool { return idx >= _.start && idx < _.end; } }
pub struct Undo { channel: Name, listeners: IndexRange }
pub struct ChannelEntry { name: Name, tickets: OwnedList(Ticket) }
/// Generic RAII growable list with deterministic `~init()` (mirrors Rust `Vec<T>` / `Box<[u8]>`).
pub fn OwnedList(comptime T: type): type {
    return struct {
        ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
        static fn init(): @This() { return @This(){ ptr: null, len_val: 0, cap_val: 0 }; }
        static fn fromSlice(items: []const T): @This() { let o = @This().init(); o.extendFromSlice(items); return move o; }
        fn len(): usize { return _.len_val; }
        fn isEmpty(): bool { return _.len_val == 0; }
        fn capacity(): usize { return _.cap_val; }
        fn asSlice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
        fn asMutSlice(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
        fn reserveExact(*_, additional: usize) {
            const needed = _.len_val + additional;
            if (needed <= _.cap_val) return;
            const mem = unsafe { std.heap.c_allocator.alloc(T, needed) } catch @panic("OOM");
            if (p := _.ptr) {
                if (_.len_val > 0) unsafe { @memcpy(mem[0.._.len_val], p[0.._.len_val]); }
                if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = mem.ptr; _.cap_val = needed;
        }
        fn reserve(*_, additional: usize) {
            const needed = _.len_val + additional;
            if (needed <= _.cap_val) return;
            _.reserveExact(@max(needed, if (_.cap_val == 0) @as(usize, 4) else _.cap_val * 2) - _.len_val);
        }
        fn push(*_, move item: T) { _.reserve(1); if (p := _.ptr) { let mp = p; unsafe { mp[_.len_val] = move item; } _.len_val += 1; } }
        fn extendFromSlice(*_, items: []const T) {
            if (items.len == 0) return;
            _.reserve(items.len);
            if (p := _.ptr) { unsafe { @memcpy(p[_.len_val.._.len_val + items.len], items); } _.len_val += items.len; }
        }
        fn pop(*_): T? { if (_.len_val == 0) return null; _.len_val -= 1; if (p := _.ptr) return unsafe { p[_.len_val] }; return null; }
        fn clone(): @This() { return @This().fromSlice(_.asSlice()); }
        fn clear(*_) { _.len_val = 0; }
        fn clearAndFree(*_) { if (p := _.ptr) { if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; } }
        ~init() { _.clearAndFree(); }
    };
}
pub struct Listeners {
    next: Ticket = 0, unanswered: Ticket = 0, channels: OwnedList(ChannelEntry) = OwnedList(ChannelEntry).init(),
    static fn default(): Listeners { return Listeners{ next: 0, unanswered: 0, channels: OwnedList(ChannelEntry).init() }; }
    fn isEmpty(): bool { return _.channels.isEmpty(); }
    fn findChannel(name: []const u8): usize? {
        const items = _.channels.asSlice(); let i: usize = 0;
        while (i < items.len) : (i += 1) { if (std.mem.eql(u8, items[i].name.asSlice(), name)) return i; }
        return null;
    }
    fn add(*_, names: []const []const u8): Ticket {
        const ticket = _.next; _.next += 1;
        for (raw of names) {
            if (idx := _.findChannel(raw)) { let items = _.channels.asMutSlice(); items[idx].tickets.push(ticket); }
            else { let list = OwnedList(Ticket).init(); list.push(ticket); _.channels.push(ChannelEntry{ name: Name.fromSlice(raw), tickets: move list }); }
        }
        return ticket;
    }
    fn confirm(*_, ticket: Ticket) { _.unanswered = ticket + 1; }
    fn refuse(*_, ticket: Ticket, names: []const Name): OwnedList(Undo) { return _.undo(names, ticket + 1); }
    fn abandon(*_, queued: Ticket?): OwnedList(Undo) {
        const end = queued ?? _.next;
        if (end == _.unanswered) return OwnedList(Undo).init();
        let all_names = OwnedList(Name).init();
        for (entry of _.channels.asSlice()) all_names.push(entry.name.clone());
        return _.undo(all_names.asSlice(), end);
    }
    fn undo(*_, names: []const Name, end: Ticket): OwnedList(Undo) {
        const start = _.unanswered; _.unanswered = end;
        let out = OwnedList(Undo).init();
        for (channel of names) {
            const idx = _.findChannel(channel.asSlice()) ?? continue;
            const tickets = _.channels.asSlice()[idx].tickets.asSlice();
            const range = IndexRange{ start: partitionPoint(tickets, start), end: partitionPoint(tickets, end) };
            if (range.isEmpty()) continue;
            _.retain(channel.asSlice(), range, excludeRange);
            out.push(Undo{ channel: channel.clone(), listeners: range });
        }
        return move out;
    }
    fn retain(*_, name: []const u8, ctx: auto, keep: auto) {
        const idx = _.findChannel(name) ?? return;
        let items = _.channels.asMutSlice(); let t_slice = items[idx].tickets.asMutSlice();
        let w: usize = 0; let r: usize = 0;
        while (r < t_slice.len) : (r += 1) { if (keep(ctx, r)) { t_slice[w] = t_slice[r]; w += 1; } }
        items[idx].tickets.len_val = w;
        if (w == 0) { const last = _.channels.len_val - 1; items[idx].name.~init(); items[idx].tickets.~init(); if (idx != last) items[idx] = items[last]; _.channels.len_val = last; }
    }
    fn clear(*_) { for (*entry of _.channels.asMutSlice()) { entry.name.~init(); entry.tickets.~init(); } _.channels.clear(); }
    fn confirmedChannels(): OwnedList(Name) {
        let out = OwnedList(Name).init();
        for (entry of _.channels.asSlice()) { const ts = entry.tickets.asSlice(); if (ts.len > 0 && ts[0] < _.unanswered) out.push(entry.name.clone()); }
        return move out;
    }
    ~init() { _.clear(); }
}
fn excludeRange(range: IndexRange, idx: usize): bool { return !range.contains(idx); }
fn partitionPoint(tickets: []const Ticket, target: Ticket): usize {
    let lo: usize = 0; let hi: usize = tickets.len;
    while (lo < hi) { const mid = lo + (hi - lo) / 2; if (tickets[mid] < target) lo = mid + 1 else hi = mid; }
    return lo;
}
