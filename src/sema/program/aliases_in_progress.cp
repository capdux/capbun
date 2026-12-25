// Source: bun-v1.5.0 src/sema/program/aliases_in_progress.rs | Eco: standalone
//! Tracks in-progress type alias resolutions and detects/merges cyclic alias ranges.

pub struct Sym {
    file: u32 = 0,
    id: u32 = 0,

    fn eql(other: Sym): bool { return _.file == other.file && _.id == other.id; }
}

pub struct IndexRange { start: usize = 0, end: usize = 0 }

pub struct AliasesInProgress {
    alias_ptr: ([*]Sym!)? = null,
    alias_len: usize = 0,
    alias_cap: usize = 0,
    cycle_ptr: ([*]IndexRange!)? = null,
    cycle_len: usize = 0,
    cycle_cap: usize = 0,

    static fn init(): AliasesInProgress { return AliasesInProgress{}; }

    fn len(): usize { return _.alias_len; }

    fn aliases(): []const Sym {
        if (p := _.alias_ptr) return unsafe { p[0.._.alias_len] };
        return [];
    }

    fn placeOf(alias: Sym): usize? {
        const items = _.aliases();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (items[i].eql(alias)) return i;
        }
        return null;
    }

    fn push(*_, alias: Sym) {
        if (_.alias_len == _.alias_cap) {
            const new_cap: usize = if (_.alias_cap == 0) 8 else _.alias_cap * 2;
            unsafe {
                const mem = if (p := _.alias_ptr)
                    std.heap.c_allocator.realloc(p[0.._.alias_cap], new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.alloc(Sym, new_cap) catch @panic("OOM");
                _.alias_ptr = mem.ptr;
                _.alias_cap = mem.len;
            }
        }
        unsafe { _.alias_ptr.?[_.alias_len] = alias; }
        _.alias_len += 1;
    }

    fn noteCycleFrom(*_, start_in: usize) {
        let start = start_in;
        while (_.cycle_len > 0) {
            const top = unsafe { _.cycle_ptr.?[_.cycle_len - 1] };
            if (top.end < start) break;
            _.cycle_len -= 1;
            if (top.start < start) start = top.start;
        }
        if (_.cycle_len == _.cycle_cap) {
            const new_cap: usize = if (_.cycle_cap == 0) 4 else _.cycle_cap * 2;
            unsafe {
                const mem = if (p := _.cycle_ptr)
                    std.heap.c_allocator.realloc(p[0.._.cycle_cap], new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.alloc(IndexRange, new_cap) catch @panic("OOM");
                _.cycle_ptr = mem.ptr;
                _.cycle_cap = mem.len;
            }
        }
        unsafe { _.cycle_ptr.?[_.cycle_len] = IndexRange{ start: start, end: _.alias_len }; }
        _.cycle_len += 1;
    }

    fn pop(*_): bool {
        if (_.alias_len > 0) _.alias_len -= 1;
        const left = _.alias_len;
        if (_.cycle_len == 0) return false;
        const last_idx = _.cycle_len - 1;
        const last = unsafe { _.cycle_ptr.?[last_idx] };
        if (last.end <= left) return false;
        unsafe { _.cycle_ptr.?[last_idx].end = left; }
        if (last.start == left) _.cycle_len -= 1;
        return true;
    }

    ~init() {
        if (p := _.alias_ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.alias_cap]); }
            _.alias_ptr = null; _.alias_len = 0; _.alias_cap = 0;
        }
        if (p := _.cycle_ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cycle_cap]); }
            _.cycle_ptr = null; _.cycle_len = 0; _.cycle_cap = 0;
        }
    }
}

pub enum StepKind: u8 { Push, Pop, CycleFrom }
pub struct Step { kind: StepKind = .Push, start: usize = 0 }
pub struct PopResult { alias_num: usize = 0, in_cycle: bool = false }

fn makeAlias(number: usize): Sym { return Sym{ file: 0, id: number as u32 }; }

/// Verifies `AliasesInProgress` against a per-alias boolean cycle-flag reference model.
pub fn verifySteps(steps: []const Step): bool {
    let stretches = AliasesInProgress.init();
    let flag_ptr: ([*]PopResult!)? = null;
    let flag_len: usize = 0;
    let flag_cap: usize = 0;
    defer {
        if (p := flag_ptr) unsafe { std.heap.c_allocator.free(p[0..flag_cap]); }
    }
    let pushed: usize = 0;
    let idx: usize = 0;
    const total = steps.len * 2;
    while (idx < total) : (idx += 1) {
        const step = if (idx < steps.len) steps[idx] else Step{ kind: .Pop, start: 0 };
        switch (step.kind) {
            .Push => {
                stretches.push(makeAlias(pushed));
                if (flag_len == flag_cap) {
                    const nc: usize = if (flag_cap == 0) 8 else flag_cap * 2;
                    unsafe {
                        const mem = if (p := flag_ptr)
                            std.heap.c_allocator.realloc(p[0..flag_cap], nc) catch @panic("OOM")
                        else
                            std.heap.c_allocator.alloc(PopResult, nc) catch @panic("OOM");
                        flag_ptr = mem.ptr; flag_cap = mem.len;
                    }
                }
                unsafe { flag_ptr.?[flag_len] = PopResult{ alias_num: pushed, in_cycle: false }; }
                flag_len += 1; pushed += 1;
            },
            .Pop => {
                if (flag_len > 0) {
                    flag_len -= 1;
                    const last = unsafe { flag_ptr.?[flag_len] };
                    const place = stretches.placeOf(makeAlias(last.alias_num));
                    if (place == null || place.? != flag_len) return false;
                    if (stretches.pop() != last.in_cycle) return false;
                    if (stretches.placeOf(makeAlias(last.alias_num)) != null) return false;
                }
            },
            .CycleFrom => {
                stretches.noteCycleFrom(step.start);
                let i = step.start;
                while (i < flag_len) : (i += 1) { unsafe { flag_ptr.?[i].in_cycle = true; } }
            },
        }
        if (stretches.len() != flag_len) return false;
    }
    return true;
}
