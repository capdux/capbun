// Source: bun-v1.5.0 src/aot/ir/parallel.rs | Eco: standalone

pub struct ParallelRunner {
    ctx: *!?,
    invoke: *const fn (*!?, usize, *!?, *const fn (*!?, usize)),
    static fn serial(): ParallelRunner { return ParallelRunner{ ctx: null, invoke: serialInvoke }; }
    fn run(count: usize, work_ctx: *!?, work_fn: *const fn (*!?, usize)) { _.invoke(_.ctx, count, work_ctx, work_fn); }
}

pub const InParallel = ParallelRunner;

fn serialInvoke(ctx: *!?, count: usize, work_ctx: *!?, work_fn: *const fn (*!?, usize)) {
    * = ctx;
    runSerially(count, work_ctx, work_fn);
}

pub fn runSerially(count: usize, work_ctx: *!?, work_fn: *const fn (*!?, usize)) {
    let index: usize = 0;
    while (index < count) : (index += 1) work_fn(work_ctx, index);
}

pub fn forEachMut(
    comptime T: type,
    items: []T,
    in_parallel: InParallel,
    ctx: auto,
    comptime work: fn (@TypeOf(ctx), *T),
) {
    const State = struct {
        items: []T,
        ctx: @TypeOf(ctx),

        fn step(raw: *!?, index: usize) {
            const st: *@This() = unsafe { @ptrCast(@alignCast(raw.?)) };
            work(st.ctx, &st.items[index]);
        }
    };
    let state = State{ items: items, ctx: ctx };
    in_parallel.run(items.len, unsafe { @ptrCast(&state) }, State.step);
}

pub fn mapEach(
    comptime T: type,
    comptime R: type,
    allocator: std.mem.Allocator,
    items: []const T,
    in_parallel: InParallel,
    ctx: auto,
    comptime work: fn (@TypeOf(ctx), T): R,
): (std.array_list.Managed(R))! {
    const Slot = struct {
        input: T,
        output: R?,
    };
    let slots = std.array_list.Managed(Slot).init(allocator);
    defer slots.deinit();
    slots.ensureTotalCapacity(items.len)?;
    for (item of items) {
        slots.appendAssumeCapacity(Slot{ input: item, output: null });
    }
    const Mapper = struct {
        ctx: @TypeOf(ctx),
        fn run(m: @This(), slot: *Slot) {
            slot.output = work(m.ctx, slot.input);
        }
    };
    forEachMut(Slot, slots.items, in_parallel, Mapper{ ctx: ctx }, Mapper.run);
    let results = std.array_list.Managed(R).init(allocator);
    errdefer results.deinit();
    results.ensureTotalCapacity(slots.items.len)?;
    for (slot of slots.items) {
        const out = slot.output ?? @panic("every task ran");
        results.appendAssumeCapacity(out);
    }
    return move results;
}

pub fn filterEach(
    comptime T: type,
    allocator: std.mem.Allocator,
    items: []const T,
    in_parallel: InParallel,
    ctx: auto,
    comptime is_wanted: fn (@TypeOf(ctx), T): bool,
): (std.array_list.Managed(T))! {
    const FilterState = struct {
        ctx: @TypeOf(ctx),
        fn collect(st: @This(), item: T, wanted: *std.array_list.Managed(T))! {
            if (is_wanted(st.ctx, item)) {
                wanted.append(item)?;
            }
        }
    };
    return collectFromEach(T, T, allocator, items, in_parallel, FilterState{ ctx: ctx }, FilterState.collect);
}

pub fn collectFromEach(
    comptime T: type,
    comptime R: type,
    allocator: std.mem.Allocator,
    items: []const T,
    in_parallel: InParallel,
    ctx: auto,
    comptime collect_fn: auto,
): (std.array_list.Managed(R))! {
    const CHUNK_LEN: usize = 256;
    const ChunkTask = struct {
        slice: []const T,
        out: std.array_list.Managed(R),
    };
    const chunk_count = (items.len + CHUNK_LEN - 1) / CHUNK_LEN;
    let tasks = std.array_list.Managed(ChunkTask).init(allocator);
    defer {
        for (*task of tasks.items) {
            task.out.deinit();
        }
        tasks.deinit();
    }
    tasks.ensureTotalCapacity(chunk_count)?;
    let start: usize = 0;
    while (start < items.len) : (start += CHUNK_LEN) {
        const end = @min(start + CHUNK_LEN, items.len);
        tasks.appendAssumeCapacity(ChunkTask{
            slice: items[start..end],
            out: std.array_list.Managed(R).init(allocator),
        });
    }
    const Runner = struct {
        ctx: @TypeOf(ctx),
        fn run(r: @This(), task: *ChunkTask) {
            for (item of task.slice) {
                collect_fn(r.ctx, item, &task.out) catch @panic("oom in collectFromEach");
            }
        }
    };
    forEachMut(ChunkTask, tasks.items, in_parallel, Runner{ ctx: ctx }, Runner.run);

    let total: usize = 0;
    for (task of tasks.items) {
        total += task.out.items.len;
    }
    let flattened = std.array_list.Managed(R).init(allocator);
    errdefer flattened.deinit();
    flattened.ensureTotalCapacity(total)?;
    for (task of tasks.items) {
        flattened.appendSliceAssumeCapacity(task.out.items);
    }
    return move flattened;
}

pub fn extendFromBoxes(
    comptime T: type,
    allocator: std.mem.Allocator,
    list: *std.array_list.Managed(T),
    boxes: []const T,
    in_parallel: InParallel,
)! {
    const count = boxes.len;
    const old_len = list.items.len;
    list.resize(old_len + count)?;
    const MoveTask = struct {
        dest: *T!,
        src: T,
    };
    let tasks = std.array_list.Managed(MoveTask).init(allocator);
    defer tasks.deinit();
    tasks.ensureTotalCapacity(count)?;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        tasks.appendAssumeCapacity(MoveTask{
            dest: &list.items[old_len + i],
            src: boxes[i],
        });
    }
    const Mover = struct {
        fn run(u: u8, task: *MoveTask) {
            * = u;
            unsafe {
                task.dest.* = task.src;
            }
        }
    };
    forEachMut(MoveTask, tasks.items, in_parallel, @as(u8, 0), Mover.run);
}

pub fn extendFromEach(
    comptime S: type,
    comptime T: type,
    allocator: std.mem.Allocator,
    list: *std.array_list.Managed(T),
    lists: []const std.array_list.Managed(S),
    in_parallel: InParallel,
    ctx: auto,
    comptime make_fn: fn (@TypeOf(ctx), S): T,
)! {
    let count: usize = 0;
    for (sub of lists) {
        count += sub.items.len;
    }
    const old_len = list.items.len;
    list.resize(old_len + count)?;
    const SliceTask = struct {
        dest: []T,
        src: []const S,
    };
    let tasks = std.array_list.Managed(SliceTask).init(allocator);
    defer tasks.deinit();
    tasks.ensureTotalCapacity(lists.len)?;
    let cursor = old_len;
    for (sub of lists) {
        const n = sub.items.len;
        tasks.appendAssumeCapacity(SliceTask{
            dest: list.items[cursor..(cursor + n)],
            src: sub.items,
        });
        cursor += n;
    }
    const Maker = struct {
        ctx: @TypeOf(ctx),
        fn run(m: @This(), task: *SliceTask) {
            let i: usize = 0;
            while (i < task.src.len) : (i += 1) {
                task.dest[i] = make_fn(m.ctx, task.src[i]);
            }
        }
    };
    forEachMut(SliceTask, tasks.items, in_parallel, Maker{ ctx: ctx }, Maker.run);
}

pub fn extendFromLists(
    comptime T: type,
    allocator: std.mem.Allocator,
    list: *std.array_list.Managed(T),
    lists: []const std.array_list.Managed(T),
    in_parallel: InParallel,
)! {
    const Identity = struct {
        fn id(u: u8, v: T): T { * = u; return v; }
    };
    extendFromEach(T, T, allocator, list, lists, in_parallel, @as(u8, 0), Identity.id)?;
}

pub fn dropEach(comptime T: type, items: *std.array_list.Managed(T), in_parallel: InParallel, comptime drop_fn: fn (*T)) {
    const Dropper = struct {
        fn run(u: u8, item: *T) { * = u; drop_fn(item); }
    };
    forEachMut(T, items.items, in_parallel, @as(u8, 0), Dropper.run);
    items.deinit();
}

pub fn runParallelSelfTests(allocator: std.mem.Allocator)! {
    let nums: [3]u32 = [ 1, 2, 3 ];
    const Mul = struct {
        fn step(u: u8, v: *u32) { * = u; v.* *= 10; }
    };
    forEachMut(u32, &nums, InParallel.serial(), @as(u8, 0), Mul.step);
    std.debug.assert(nums[0] == 10 && nums[1] == 20 && nums[2] == 30);
    let list = std.array_list.Managed(u32).init(allocator);
    defer list.deinit();
    list.append(1)?;
    list.append(2)?;
    const extra: [3]u32 = [ 3, 4, 5 ];
    extendFromBoxes(u32, allocator, &list, &extra, InParallel.serial())?;
    std.debug.assert(list.items.len == 5 && list.items[4] == 5);
}
