// Source: bun-v1.5.0 src/websocket/topics.rs | Eco: standalone
//! Publish and subscribe.

import frame from "./frame.cp";

const Opcode = frame.Opcode;
const MAX_QUEUED: usize = 32;
const INLINE_BYTES: usize = 16;

/// Small-buffer-optimized owned byte buffer (`SmallVec<[u8; 16]>` equivalent) with RAII cleanup.
pub struct SmallBytes {
    allocator: std.mem.Allocator,
    inline_buf: [INLINE_BYTES]u8 = undefined,
    heap_ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn fromSlice(allocator: std.mem.Allocator, data: []const u8): SmallBytes {
        let out = SmallBytes{ allocator: allocator, len_val: data.len, cap_val: 0 };
        if (data.len <= INLINE_BYTES) {
            if (data.len > 0) @memcpy(out.inline_buf[0..data.len], data);
            return out;
        }
        unsafe {
            const mem = allocator.alloc(u8, data.len) catch @panic("OutOfMemory");
            @memcpy(mem, data);
            out.heap_ptr = mem.ptr;
            out.cap_val = mem.len;
        }
        return out;
    }

    fn slice(): []const u8 {
        if (_.len_val == 0) return "";
        if (_.cap_val == 0) return _.inline_buf[0.._.len_val];
        return unsafe { _.heap_ptr[0.._.len_val] };
    }

    ~init() {
        if (_.cap_val != 0) {
            unsafe { _.allocator.free(_.heap_ptr[0.._.cap_val]); }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

pub struct TopicMessage {
    data: SmallBytes,
    opcode: Opcode,
    compress: bool,
    fn payload(): []const u8 { return _.data.slice(); }
    ~init() { _.data.~init(); }
}

/// Callback invoked when queued messages are drained to a subscriber (`Receiver` trait equivalent).
pub const ReceiveFn = *const fn (ctx: *!?, messages: []const TopicMessage, queue: []const u16);

pub struct Receiver {
    ctx: *!?,
    receive_fn: ReceiveFn,
    fn receive(messages: []const TopicMessage, queue: []const u16) { _.receive_fn(_.ctx, messages, queue); }
}

/// Non-zero 1-based slot identifier (`NonZeroU32` equivalent).
struct Id { raw: u32, fn index(): usize { return usize(_.raw - 1); } fn eql(other: Id): bool { return _.raw == other.raw; } }
pub struct TopicId { id: Id, fn eql(other: TopicId): bool { return _.id.eql(other.id); } }
pub struct SubscriberId { id: Id, fn eql(other: SubscriberId): bool { return _.id.eql(other.id); } }

/// Dynamic growable storage with RAII cleanup (allocator calls isolated in `unsafe {}`).
struct DynList<T> {
    allocator: std.mem.Allocator,
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(allocator: std.mem.Allocator): DynList<T> { return DynList<T>{ allocator: allocator }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    fn slice(): []const T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn sliceMut(*_): []T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
        while (new_cap < needed) new_cap *= 2;
        unsafe {
            const mem = if (_.cap_val == 0)
                _.allocator.alloc(T, new_cap) catch @panic("OutOfMemory")
            else
                _.allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OutOfMemory");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, item: T) { _.reserve(1); unsafe { _.ptr[_.len_val] = item; } _.len_val += 1; }
    fn pop(*_): T? { if (_.len_val == 0) return null; _.len_val -= 1; return unsafe { _.ptr[_.len_val] }; }
    fn swapRemove(*_, idx: usize): T {
        const item = unsafe { _.ptr[idx] };
        _.len_val -= 1;
        if (idx < _.len_val) unsafe { _.ptr[idx] = _.ptr[_.len_val]; }
        return item;
    }
    ~init() {
        if (_.cap_val != 0) { unsafe { _.allocator.free(_.ptr[0.._.cap_val]); } _.cap_val = 0; _.len_val = 0; }
    }
}

struct SubBinding { topic: TopicId, index: u32 }

struct Topic {
    name: SmallBytes,
    hash: u64,
    subscribers: DynList<SubscriberId>,
    ~init() { _.name.~init(); _.subscribers.~init(); }
}

struct Subscriber {
    receiver: Receiver,
    /// With its index among the subscribers of each topic.
    topics: DynList<SubBinding>,
    /// Indices into `messages`.
    queue: [MAX_QUEUED]u16 = [0] ** MAX_QUEUED,
    queued: u8 = 0,
    /// Into `waiting`, while `queued` is not 0.
    position: u32 = 0,

    fn findTopicIdx(topic: TopicId): usize? {
        const items = _.topics.slice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) { if (items[i].topic.eql(topic)) return i; }
        return null;
    }
    ~init() { _.topics.~init(); }
}

struct TopicSlot { alive: bool = false, value: Topic = undefined }
struct SubSlot { alive: bool = false, value: Subscriber = undefined }

pub struct Topics {
    allocator: std.mem.Allocator,
    by_name: DynList<TopicId>,
    topic_slots: DynList<TopicSlot>,
    topic_vacant: DynList<Id>,
    sub_slots: DynList<SubSlot>,
    sub_vacant: DynList<Id>,
    waiting: DynList<SubscriberId>,
    messages: DynList<TopicMessage>,

    static fn init(allocator: std.mem.Allocator): Topics {
        return Topics{
            allocator: allocator,
            by_name: DynList<TopicId>.init(allocator),
            topic_slots: DynList<TopicSlot>.init(allocator),
            topic_vacant: DynList<Id>.init(allocator),
            sub_slots: DynList<SubSlot>.init(allocator),
            sub_vacant: DynList<Id>.init(allocator),
            waiting: DynList<SubscriberId>.init(allocator),
            messages: DynList<TopicMessage>.init(allocator),
        };
    }

    fn find(name: []const u8): TopicId? {
        const hash = std.hash.Wyhash.hash(0, name);
        const slots = _.topic_slots.slice();
        for (tid of _.by_name.slice()) {
            const t = slots[tid.id.index()].value;
            if (t.hash == hash && std.mem.eql(u8, t.name.slice(), name)) return tid;
        }
        return null;
    }

    fn subscribers(topic: TopicId): []const SubscriberId {
        return _.topic_slots.slice()[topic.id.index()].value.subscribers.slice();
    }
    fn receiver(subscriber: SubscriberId): Receiver {
        return _.sub_slots.slice()[subscriber.id.index()].value.receiver;
    }
    fn topicCount(subscriber: SubscriberId): usize {
        return _.sub_slots.slice()[subscriber.id.index()].value.topics.len();
    }
    fn topicNameAt(subscriber: SubscriberId, idx: usize): []const u8 {
        const tid = _.sub_slots.slice()[subscriber.id.index()].value.topics.slice()[idx].topic;
        return _.topic_slots.slice()[tid.id.index()].value.name.slice();
    }
    fn isSubscribed(subscriber: SubscriberId, name: []const u8): bool {
        const tid = _.find(name) ?? return false;
        return _.sub_slots.slice()[subscriber.id.index()].value.findTopicIdx(tid) != null;
    }

    fn addSubscriber(*_, recv: Receiver): SubscriberId {
        let id = Id{ raw: 0 };
        if (vacant_id := _.sub_vacant.pop()) { id = vacant_id; } else {
            _.sub_slots.push(SubSlot{ alive: false, value: undefined });
            // A connection that fails for want of memory has to be able to leave.
            _.sub_vacant.reserve(_.sub_slots.len());
            id = Id{ raw: u32(_.sub_slots.len()) };
        }
        let slots = _.sub_slots.sliceMut();
        slots[id.index()] = SubSlot{
            alive: true,
            value: Subscriber{ receiver: recv, topics: DynList<SubBinding>.init(_.allocator) },
        };
        return SubscriberId{ id: id };
    }

    /// Drops what is queued for it.
    fn removeSubscriber(*_, id: SubscriberId) {
        let slots = _.sub_slots.sliceMut();
        const idx = id.id.index();
        std.debug.assert(slots[idx].alive);
        if (slots[idx].value.queued != 0) _.stopWaiting(slots[idx].value.position);
        let bindings = move slots[idx].value.topics;
        slots[idx].alive = false;
        _.sub_vacant.push(id.id);
        for (b of bindings.slice()) _.leave(b.topic, b.index);
        bindings.~init();
    }

    fn subscribe(*_, subscriber: SubscriberId, name: []const u8) {
        let topic = _.find(name) ?? TopicId{ id: Id{ raw: 0 } };
        if (topic.id.raw == 0) {
            const hash = std.hash.Wyhash.hash(0, name);
            let id = Id{ raw: 0 };
            if (vacant_id := _.topic_vacant.pop()) { id = vacant_id; } else {
                _.topic_slots.push(TopicSlot{ alive: false, value: undefined });
                _.topic_vacant.reserve(_.topic_slots.len());
                id = Id{ raw: u32(_.topic_slots.len()) };
            }
            let tslots = _.topic_slots.sliceMut();
            tslots[id.index()] = TopicSlot{
                alive: true,
                value: Topic{
                    name: SmallBytes.fromSlice(_.allocator, name),
                    hash: hash,
                    subscribers: DynList<SubscriberId>.init(_.allocator),
                },
            };
            topic = TopicId{ id: id };
            _.by_name.push(topic);
        }
        let sub_slots = _.sub_slots.sliceMut();
        if (sub_slots[subscriber.id.index()].value.findTopicIdx(topic) == null) {
            let tslots = _.topic_slots.sliceMut();
            tslots[topic.id.index()].value.subscribers.push(subscriber);
            const pos = u32(tslots[topic.id.index()].value.subscribers.len() - 1);
            sub_slots[subscriber.id.index()].value.topics.push(SubBinding{ topic: topic, index: pos });
        }
    }

    /// False if it was not subscribed.
    fn unsubscribe(*_, subscriber: SubscriberId, name: []const u8): bool {
        const topic = _.find(name) ?? return false;
        let sub_slots = _.sub_slots.sliceMut();
        const b_idx = sub_slots[subscriber.id.index()].value.findTopicIdx(topic) ?? return false;
        const removed = sub_slots[subscriber.id.index()].value.topics.swapRemove(b_idx);
        _.leave(topic, removed.index);
        return true;
    }

    fn leave(*_, id: TopicId, index: u32) {
        let tslots = _.topic_slots.sliceMut();
        const subs = &tslots[id.id.index()].value.subscribers;
        * = subs.swapRemove(usize(index));
        if (usize(index) < subs.len()) {
            const moved = subs.slice()[usize(index)];
            let sub_slots = _.sub_slots.sliceMut();
            const b_idx = sub_slots[moved.id.index()].value.findTopicIdx(id).?;
            sub_slots[moved.id.index()].value.topics.sliceMut()[b_idx].index = index;
        } else if (subs.isEmpty()) {
            tslots[id.id.index()].value.~init();
            tslots[id.id.index()].alive = false;
            _.topic_vacant.push(id.id);
            const names = _.by_name.slice();
            let i: usize = 0;
            while (i < names.len) : (i += 1) {
                if (names[i].eql(id)) { * = _.by_name.swapRemove(i); break; }
            }
        }
    }

    fn stopWaiting(*_, position: u32) {
        * = _.waiting.swapRemove(usize(position));
        if (usize(position) < _.waiting.len()) {
            const moved = _.waiting.slice()[usize(position)];
            _.sub_slots.sliceMut()[moved.id.index()].value.position = position;
        }
    }

    fn clearMessages(*_) {
        for (*m of _.messages.sliceMut()) m.~init();
        _.messages.clear();
    }

    fn deliverSub(*_, id: SubscriberId) {
        const sub = &_.sub_slots.sliceMut()[id.id.index()].value;
        const count = usize(sub.queued);
        sub.queued = 0;
        sub.receiver.receive(_.messages.slice(), sub.queue[0..count]);
    }

    /// Queues the message for all but `sender`. False if there is nobody else.
    fn publish(*_, topic: TopicId, sender: SubscriberId?, data: []const u8, opcode: Opcode, compress: bool): bool {
        if (_.messages.len() == usize(std.math.maxInt(u16))) _.drainAll();
        let is_queued = false;
        // `waiting` is drained from its end.
        const subs = _.topic_slots.slice()[topic.id.index()].value.subscribers.slice();
        let i: usize = subs.len;
        while (i > 0) {
            i -= 1;
            const id = subs[i];
            if (s := sender) { if (id.eql(s)) continue; }
            is_queued = true;
            if (usize(_.sub_slots.slice()[id.id.index()].value.queued) == MAX_QUEUED) _.drain(id);
            const sub = &_.sub_slots.sliceMut()[id.id.index()].value;
            if (sub.queued == 0) { sub.position = u32(_.waiting.len()); _.waiting.push(id); }
            sub.queue[usize(sub.queued)] = u16(_.messages.len());
            sub.queued += 1;
        }
        if (is_queued) {
            _.messages.push(TopicMessage{
                data: SmallBytes.fromSlice(_.allocator, data),
                opcode: opcode,
                compress: compress,
            });
        }
        return is_queued;
    }

    fn drain(*_, subscriber: SubscriberId) {
        if (_.waiting.isEmpty()) return;
        const queued = _.sub_slots.slice()[subscriber.id.index()].value.queued;
        if (queued != 0) {
            const position = _.sub_slots.slice()[subscriber.id.index()].value.position;
            _.deliverSub(subscriber);
            _.stopWaiting(position);
            if (_.waiting.isEmpty()) _.clearMessages();
        }
    }

    fn drainAll(*_) {
        if (_.messages.isEmpty()) return;
        while (id := _.waiting.pop()) _.deliverSub(id);
        _.clearMessages();
    }

    ~init() {
        for (*slot of _.topic_slots.sliceMut()) { if (slot.alive) slot.value.~init(); }
        for (*slot of _.sub_slots.sliceMut()) { if (slot.alive) slot.value.~init(); }
        _.clearMessages();
        _.messages.~init(); _.waiting.~init(); _.sub_vacant.~init(); _.sub_slots.~init();
        _.topic_vacant.~init(); _.topic_slots.~init(); _.by_name.~init();
    }
}
