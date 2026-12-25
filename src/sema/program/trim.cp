// Source: bun-v1.5.0 src/sema/program/trim.rs | Eco: standalone
//! Gives back the memory of a checked file's `PrivateBodies`. Every node keeps its id.

pub type FileId = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type FnId = u32;
pub type FlowId = u32;

pub struct Run { start: u32 = 0, len: u32 = 0 }
pub struct ByteRange { start: usize = 0, end: usize = 0 }

pub enum TrimListKind: u8 {
    HirExprs,
    HirExprFlags,
    BoundExprParent,
    BoundExprSymbolShort,
    BoundExprFlowShort,
    HirStmts,
    BoundStmtParent,
    BoundStmtScopeShort,
    BoundStmtFlowShort,
    HirProps,
    HirCalls,
    BoundFlow,
}

/// What a trimmed file needs to be parsed again.
pub struct Reparser {
    host: *!? = null,
    /// Runs callback on another thread when the checker has next to no stack left.
    with_more_stack: *const fn (*!?, *const fn (*!?), *!?),
}

pub struct Kept {
    exprs: []const Run = [],
    stmts: []const Run = [],
    props: []const Run = [],
    calls: []const Run = [],
    flow: []const Run = [],

    fn runs_for(kind: TrimListKind): []const Run {
        return switch (kind) {
            .HirExprs, .HirExprFlags, .BoundExprParent, .BoundExprSymbolShort, .BoundExprFlowShort => _.exprs,
            .HirStmts, .BoundStmtParent, .BoundStmtScopeShort, .BoundStmtFlowShort => _.stmts,
            .HirProps => _.props,
            .HirCalls => _.calls,
            .BoundFlow => _.flow,
        };
    }
}

pub struct OwnedBools {
    items: []bool = [],
    ~init() {
        if (_.items.len > 0) {
            unsafe { std.heap.c_allocator.free(_.items); }
            _.items = [];
        }
    }
}

pub struct OwnedFlowIds {
    items: []FlowId = [],
    len: usize = 0,

    fn push(*_, id: FlowId)! {
        if (_.len == _.items.len) {
            const new_cap: usize = if (_.items.len == 0) 64 else _.items.len * 2;
            const next = unsafe { std.heap.c_allocator.alloc(FlowId, new_cap)? };
            if (_.len > 0) {
                @memcpy(next[0.._.len], _.items[0.._.len]);
                unsafe { std.heap.c_allocator.free(_.items); }
            }
            _.items = next;
        }
        _.items[_.len] = id;
        _.len += 1;
    }

    fn pop(*_): FlowId? {
        if (_.len == 0) return null;
        _.len -= 1;
        return _.items[_.len];
    }

    ~init() {
        if (_.items.len > 0) {
            unsafe { std.heap.c_allocator.free(_.items); }
            _.items = [];
            _.len = 0;
        }
    }
}

pub struct OwnedRanges {
    items: []ByteRange = [],
    len: usize = 0,

    fn push(*_, r: ByteRange)! {
        if (_.len == _.items.len) {
            const new_cap: usize = if (_.items.len == 0) 16 else _.items.len * 2;
            const next = unsafe { std.heap.c_allocator.alloc(ByteRange, new_cap)? };
            if (_.len > 0) {
                @memcpy(next[0.._.len], _.items[0.._.len]);
                unsafe { std.heap.c_allocator.free(_.items); }
            }
            _.items = next;
        }
        _.items[_.len] = r;
        _.len += 1;
    }

    fn sort_and_coalesce(*_) {
        if (_.len <= 1) return;
        std.mem.sort(ByteRange, _.items[0.._.len], {}, less_byte_range);
        let write: usize = 0;
        let i: usize = 1;
        while (i < _.len) : (i += 1) {
            if (_.items[write].end == _.items[i].start) {
                _.items[write].end = _.items[i].end;
            } else {
                write += 1;
                _.items[write] = _.items[i];
            }
        }
        _.len = write + 1;
    }

    fn slice(): []const ByteRange { return _.items[0.._.len]; }

    ~init() {
        if (_.items.len > 0) {
            unsafe { std.heap.c_allocator.free(_.items); }
            _.items = [];
            _.len = 0;
        }
    }
}

fn less_byte_range(_: void, a: ByteRange, b: ByteRange): bool { return a.start < b.start; }

pub struct Whole {
    files_ctx: *!? = null,
    file: FileId = 0,
    reparser: Reparser = Reparser{ host: null, with_more_stack: noop_more_stack },
    parsed: *!? = null,
    parse_fn: *const fn (*!?, FileId, Reparser) *!?,
    oom_fn: *const fn (*!?),

    fn get(*_): *!? {
        if (_.parsed != null) return _.parsed;
        _.parsed = _.parse_fn(_.files_ctx, _.file, _.reparser);
        if (_.parsed == null) {
            _.reparser.with_more_stack(_.reparser.host, run_whole_parse, unsafe { &_ });
        }
        if (_.parsed == null) _.oom_fn(_.files_ctx);
        return _.parsed;
    }
}

fn noop_more_stack(_: *!?, _: *const fn (*!?), _: *!?) {}

fn run_whole_parse(raw: *!?) {
    if (raw == null) return;
    unsafe {
        const w: *Whole! = @ptrCast(@alignCast(raw));
        w.parsed = w.parse_fn(w.files_ctx, w.file, w.reparser);
    }
}

/// For each flow node: whether control flow analysis can get there from one of `starts`.
pub fn reachable_flow(
    bound_ctx: *!?,
    flow_len: usize,
    antecedents_fn: *const fn (*!?, FlowId) []const FlowId,
    starts: []const FlowId,
): OwnedBools! {
    let pending = OwnedFlowIds{};
    for (s of starts) pending.push(s)?;
    const reached_buf = unsafe { std.heap.c_allocator.alloc(bool, flow_len)? };
    @memset(reached_buf, false);
    let is_reached = OwnedBools{ items: reached_buf };
    while (flow := pending.pop()) {
        const idx: usize = @intCast(flow);
        if (idx < is_reached.items.len && !is_reached.items[idx]) {
            is_reached.items[idx] = true;
            for (ant of antecedents_fn(bound_ctx, flow)) pending.push(ant)?;
        }
    }
    return move is_reached;
}

/// Standalone hooks for `Files::trim_bodies` and `Kept::outside`.
pub struct TrimFiles {
    ctx: *!? = null,
    can_discard_pages: bool = true,
    page_size: u32 = 4096,
    can_trim_file_fn: *const fn (*!?, FileId, u32) bool,
    private_bodies_bytes_fn: *const fn (*!?, FileId) u32?,
    compute_kept_fn: *const fn (*!?, FileId) Kept,
    alloc_whole_fn: *const fn (*!?, FileId, Reparser) *Whole!,
    clone_trees_shared_lazy_fn: *const fn (*!?, FileId) *!?,
    list_room_in_block_fn: *const fn (*!?, *!?, TrimListKind) ByteRange?,
    trim_list_fn: *const fn (*!?, *!?, TrimListKind, []const Run, *Whole!),
    read_from_now_on_fn: *const fn (*!?, FileId, *!?),
    discard_after_tasks_fn: *const fn (*!?, []const ByteRange),

    /// Gives back memory of `file`'s `PrivateBodies` once currently running tasks finish.
    fn trim_bodies(*_, file: FileId, reparser: Reparser, is_any_size: bool)! {
        const min_bytes: u32 = if (is_any_size) 0 else if (_.can_discard_pages) _.page_size else return;
        if (!_.can_trim_file_fn(_.ctx, file, min_bytes)) return;
        const body_bytes = _.private_bodies_bytes_fn(_.ctx, file) ?? 0;
        if (body_bytes < min_bytes) return;

        const kept = _.compute_kept_fn(_.ctx, file);
        const whole = _.alloc_whole_fn(_.ctx, file, reparser);
        const copy = _.clone_trees_shared_lazy_fn(_.ctx, file);

        let unused = OwnedRanges{};
        const all_lists: [12]TrimListKind = [
            .HirExprs, .HirExprFlags, .BoundExprParent,
            .BoundExprSymbolShort, .BoundExprFlowShort,
            .HirStmts, .BoundStmtParent,
            .BoundStmtScopeShort, .BoundStmtFlowShort,
            .HirProps, .HirCalls, .BoundFlow,
        ];
        for (kind of all_lists) {
            if (room := _.list_room_in_block_fn(_.ctx, copy, kind)) {
                unused.push(room)?;
            }
            _.trim_list_fn(_.ctx, copy, kind, kept.runs_for(kind), whole);
        }
        _.read_from_now_on_fn(_.ctx, file, copy);
        unused.sort_and_coalesce();
        _.discard_after_tasks_fn(_.ctx, unused.slice());
    }
}
