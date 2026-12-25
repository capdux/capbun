// Source: bun-v1.5.0 src/test_schedule/lib.rs | Eco: standalone
//! Which test file each worker slot of `bun test --parallel` runs, and which one it gets next.

pub struct TestFile {
    path: []const u8,
    /// Megabytes by which its worker grew in an earlier compiled run.
    growth: u64,
}

pub fn isHeavy(growth: u64): bool { return growth > 1024; }

pub struct IndexRange {
    start: usize,
    end: usize,
    fn isEmpty(): bool { return _.start >= _.end; }
    fn len(): usize { return if (_.end <= _.start) 0 else _.end - _.start; }
    fn next(*_): usize? {
        if (_.start >= _.end) return null;
        const val = _.start;
        _.start += 1;
        return val;
    }
}

/// What a slot that has run out of files takes from another.
pub enum Steal {
    /// Of the longest queue. Neighbours share imports, so both keep a contiguous range.
    back_half,
    /// The next file of the queue with the most time left. Queues are sorted slowest first.
    slowest: []u64,
}

pub struct RunningInfo { file: usize, since_ms: i64 }

pub enum Phase {
    starting,
    running: RunningInfo,
    /// Only heavy files are left for it, and there is no room for one.
    waiting_for_room,
    /// Between two files. It stays so once its `FreeSlot` is spent on a shutdown or dropped.
    idle,

    /// The file, and when it was handed out.
    fn runningInfo(): RunningInfo? {
        switch (_) {
            .running => |info| return info,
            else => return null,
        }
    }

    fn fileIndex(): usize? {
        if (info := _.runningInfo()) return info.file;
        return null;
    }

    fn eql(other: Phase): bool {
        switch (_) {
            .starting => return other == .starting,
            .waiting_for_room => return other == .waiting_for_room,
            .idle => return other == .idle,
            .running => |a| {
                switch (other) {
                    .running => |b| return a.file == b.file && a.since_ms == b.since_ms,
                    else => return false,
                }
            },
        }
    }
}

/// A slot that has just come free. No other can be given a file.
pub struct FreeSlot {
    index: usize,
    fn slot(): usize { return _.index; }
}

pub struct FinishResult { free: FreeSlot, since_ms: i64 }

pub enum NextAction { run: usize, wait, shut_down }

pub struct Slot {
    phase: Phase,
    /// Of `files`. None of them has been handed out, so their order is free.
    queue: IndexRange,
}

pub struct Schedule {
    files: []TestFile,
    slots: []Slot,
    steal: Steal,
    /// A run needs room for its heaviest file, so heavy files that took no more together may run at once.
    room_for_heavy: u64,
    /// What the other slots take together where each runs an average file.
    room_beside_heavy: u64,
    /// One that a thief begins its half with is not chosen, so it stays in the count.
    heavy_files_to_choose: usize,
    alloc: std.mem.Allocator,

    /// One queue per slot. Together they hold each of `files` once.
    static fn init(alloc: std.mem.Allocator, files: []TestFile, queues: []const IndexRange, steal: Steal): Schedule! {
        let max_growth: u64 = 0;
        let sum_growth: u64 = 0;
        let heavy_count: usize = 0;
        for (f of files) {
            if (f.growth > max_growth) max_growth = f.growth;
            sum_growth += f.growth;
            if (isHeavy(f.growth)) heavy_count += 1;
        }
        const other_slots: u64 = if (queues.len > 0) @intCast(queues.len - 1) else 0;
        const denom: u64 = if (files.len > 1) @intCast(files.len) else 1;
        let slots = unsafe { alloc.alloc(Slot, queues.len)? };
        let i: usize = 0;
        while (i < queues.len) : (i += 1) {
            slots[i] = Slot{ phase: .starting, queue: queues[i] };
        }
        return Schedule{
            files: files,
            slots: slots,
            steal: steal,
            room_for_heavy: max_growth,
            room_beside_heavy: (sum_growth * other_slots) / denom,
            heavy_files_to_choose: heavy_count,
            alloc: alloc,
        };
    }

    ~init() {
        unsafe { _.alloc.free(_.slots); }
    }

    fn path(file: usize): []const u8 { return _.files[file].path; }
    fn phase(slot: usize): Phase { return _.slots[slot].phase; }

    fn hasQueued(): bool {
        for (s of _.slots) { if (!s.queue.isEmpty()) return true; }
        return false;
    }

    /// For a run that cannot go on: the next file that nobody will run.
    fn giveUpQueued(*_): usize? {
        for (*s of _.slots) { if (next_file := s.queue.next()) return next_file; }
        return null;
    }

    fn ready(*_, slot: usize): FreeSlot? { return _.freeSlot(slot, .starting); }
    fn askAgain(*_, slot: usize): FreeSlot? { return _.freeSlot(slot, .waiting_for_room); }

    /// With the time at which `file` was handed out. `null` unless `slot` runs it.
    fn finish(*_, slot: usize, file: usize): FinishResult? {
        const info = _.phase(slot).runningInfo() ?? return null;
        const expected = Phase{ running: RunningInfo{ file: file, since_ms: info.since_ms } };
        const free = _.freeSlot(slot, expected) ?? return null;
        return FinishResult{ free: free, since_ms: info.since_ms };
    }

    fn freeSlot(*_, slot: usize, expected: Phase): FreeSlot? {
        if (_.slots[slot].phase.eql(expected)) {
            _.slots[slot].phase = .idle;
            return FreeSlot{ index: slot };
        }
        return null;
    }

    /// The process of `slot` is gone. The caller accounts for what it was at.
    fn vacate(*_, slot: usize): Phase {
        const prev = _.slots[slot].phase;
        _.slots[slot].phase = .starting;
        return prev;
    }

    fn assign(*_, move free_slot: FreeSlot, since_ms: i64): NextAction {
        const slot = free_slot.slot();
        std.debug.assert(_.phase(slot) == .idle);
        const owner: usize = if (!_.slots[slot].queue.isEmpty()) slot else (_.victim() ?? return .shut_down);
        let chosen: usize? = null;
        switch (_.steal) {
            .back_half => { chosen = if (owner != slot) _.stealBackHalf(slot, owner) else _.takeFrom(owner); },
            .slowest => { chosen = _.takeFrom(owner); },
        }
        if (file := chosen) {
            _.slots[slot].phase = Phase{ running: RunningInfo{ file: file, since_ms: since_ms } };
            return NextAction{ run: file };
        }
        _.slots[slot].phase = .waiting_for_room;
        return .wait;
    }

    /// The first file of the half, whatever its growth.
    fn stealBackHalf(*_, thief: usize, victim_idx: usize): usize? {
        const q = _.slots[victim_idx].queue;
        const mid = q.start + q.len() / 2;
        _.slots[victim_idx].queue.end = mid;
        _.slots[thief].queue = IndexRange{ start: mid, end: q.end };
        return _.slots[thief].queue.next();
    }

    /// The first of the slots that have the most left. It need not have a process yet.
    fn victim(): usize? {
        let best_slot: usize? = null;
        let best_score: u64 = 0;
        let i: usize = 0;
        while (i < _.slots.len) : (i += 1) {
            const q = _.slots[i].queue;
            if (q.isEmpty()) continue;
            let score: u64 = 0;
            switch (_.steal) {
                .back_half => { score = @intCast(q.len()); },
                .slowest => |costs| {
                    let k = q.start;
                    while (k < q.end) : (k += 1) { score += costs[k]; }
                },
            }
            if (best_slot == null || score > best_score) { best_slot = i; best_score = score; }
        }
        return best_slot;
    }

    fn takeFrom(*_, owner: usize): usize? {
        if (isHeavy(_.room_for_heavy)) {
            const q = _.slots[owner].queue;
            const next_idx = _.chooseByGrowth(q) ?? return null;
            if (isHeavy(_.files[next_idx].growth) && _.heavy_files_to_choose > 0) {
                _.heavy_files_to_choose -= 1;
            }
            const tmp = _.files[q.start];
            _.files[q.start] = _.files[next_idx];
            _.files[next_idx] = tmp;
            switch (_.steal) {
                .slowest => |costs| {
                    const c = costs[q.start];
                    costs[q.start] = costs[next_idx];
                    costs[next_idx] = c;
                },
                .back_half => {},
            }
        }
        return _.slots[owner].queue.next();
    }

    /// While heavy files run or are left: one that has room, else the first that fits beside them, else the lightest unless it is heavy.
    fn chooseByGrowth(queue: IndexRange): usize? {
        let heavy: u64 = 0;
        let beside: u64 = 0;
        for (s of _.slots) {
            if (info := s.phase.runningInfo()) {
                const g = _.files[info.file].growth;
                if (isHeavy(g)) { heavy += g; } else { beside += g; }
            }
        }
        if (heavy == 0 && _.heavy_files_to_choose == 0) {
            return if (queue.isEmpty()) null else queue.start;
        }
        let i = queue.start;
        while (i < queue.end) : (i += 1) {
            const g = _.files[i].growth;
            if (isHeavy(g) && heavy + g <= _.room_for_heavy) return i;
        }
        i = queue.start;
        while (i < queue.end) : (i += 1) {
            const g = _.files[i].growth;
            if (!isHeavy(g) && beside + g <= _.room_beside_heavy) return i;
        }
        let lightest_idx: usize? = null;
        let lightest_growth: u64 = std.math.maxInt(u64);
        i = queue.start;
        while (i < queue.end) : (i += 1) {
            const g = _.files[i].growth;
            if (!isHeavy(g) && g < lightest_growth) { lightest_growth = g; lightest_idx = i; }
        }
        return lightest_idx;
    }
}
