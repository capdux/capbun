// Source: bun-v1.5.0 src/event_loop/DeferredTaskQueue.rs | Eco: decouple
//! DeferredTaskQueue drains after microtasks and before other tasks.
//! `run()` tolerates re-entrant mutation of the map during callbacks (bun-v1.5.0).

import bun from "bun";

pub type RawContext = *!?;
pub type TaskContext = *!;
pub const DeferredRepeatingTask = *const fn (TaskContext) bool;

@root struct DeferredTaskQueue {
    map: std.AutoArrayHashMapUnmanaged(RawContext, DeferredRepeatingTask) = .{},
    posted_since_run: bool = false,
    cursor: usize = 0,
    passes_count: u32 = 0,

    fn postTask(*_, ctx: RawContext, task: DeferredRepeatingTask): bool {
        const entry = bun.handleOom(_.map.getOrPut(bun.default_allocator, ctx));
        if (entry.found_existing) return true;
        entry.value_ptr.* = task;
        _.posted_since_run = true;
        return false;
    }

    fn unregisterTask(*_, ctx: RawContext): bool {
        if (index := _.map.getIndex(ctx)) {
            if (index < _.cursor) {
                _.countAsPosted();
            }
            _.map.swapRemoveAt(index);
            return true;
        }
        return false;
    }

    fn countAsPosted(*_) {
        _.posted_since_run = true;
    }

    fn mayHaveUnrunTasks(): bool {
        return _.posted_since_run && _.map.count() > 0;
    }

    fn passes(): u32 {
        return _.passes_count;
    }

    fn run(*_) {
        _.passes_count +%= 1;
        _.posted_since_run = false;
        const outer_cursor = _.cursor;
        let i: usize = 0;
        let remaining: usize = _.map.count();
        while (remaining > 0 && i < _.map.count()) {
            remaining -= 1;
            const key = _.map.keys()[i];
            if (nn := key) {
                const task_fn = _.map.values()[i];
                _.cursor = i;
                const keep = task_fn(nn);
                if (!keep) {
                    * = _.map.swapRemove(key);
                } else if (i < _.map.count() && _.map.keys()[i] == key) {
                    i += 1;
                }
            } else {
                _.map.swapRemoveAt(i);
            }
        }
        _.cursor = outer_cursor;
    }

    fn deinit(*_) {
        _.map.deinit(bun.default_allocator);
    }

    ~init() {
        _.deinit();
    }
}
