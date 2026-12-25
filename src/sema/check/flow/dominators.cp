// Source: bun-v1.5.0 src/sema/check/flow/dominators.rs | Eco: standalone
//! Control-flow dominator tree, narrowing-test index, and fast skip-to-dominator queries.

pub type FileId = u32;
pub type FlowId = u32;
pub type ExprId = u32;
pub type VarDeclId = u32;
pub type PatId = u32;
pub type StmtId = u32;
pub type CallId = u32;
pub type TypeId = u32;
pub type Atom = u32;

pub const U32_MAX: u32 = 0xFFFF_FFFF;
pub const FLOW_NONE: FlowId = 0xFFFF_FFFF;
pub const WORTHWHILE_FAR_SKIP: u32 = 32;

pub struct VecList<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn mutSlice(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
        while (nc < needed) nc *= 2;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, item: T) {
        if (_.len_val == _.cap_val) _.reserve(1);
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        unsafe { if (p := _.ptr) return p[_.len_val]; }
        return null;
    }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        unsafe { if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; } }
    }
}

pub struct DominatedNode { dominator: u32 = 0, jump: u32 = 0, depth: u32 = 0, start: u32 = 0 }
pub struct BelowNode { last: u32 = 0, count: u32 = 0, most_invocations: u32 = 0, longest_turn: u32 = 0 }
pub struct OpenLoop { label: u32 = 0, last: u32 = 0, most_invocations: u32 = 0, longest_turn_inside: u32 = 0 }
pub struct RootPair { root: u32 = 0, first: u32 = 0 }
pub struct PairEntry { start: u32 = 0, node: u32 = 0 }
pub struct TestEntry { root: u32 = 0, start: u32 = 0, node: u32 = 0 }
pub struct PropTestEntry { root: u32 = 0, first: u32 = 0, start: u32 = 0, node: u32 = 0 }
pub struct PairU32 { first: u32 = 0, second: u32 = 0 }
pub struct AntecedentsResult { count: usize = 0, deeper: u32 = 0 }
pub struct SkipResult { arrived_at: FlowId = 0, passed: u32 = 0 }

pub struct TestRoots {
    roots: VecList<RootPair> = VecList<RootPair>{},
    concerns_anything: bool = false,

    fn add(*_, root: u32, first: u32) {
        if (root == 0) _.concerns_anything = true
        else _.roots.push(RootPair{ root: root, first: first });
    }
    fn bailsOnComputedKey(*_): bool { _.concerns_anything = true; return true; }
    fn addUnion(*_) {}
    ~init() { _.roots.~init(); }
}

fn pairLe(a: PairEntry, b: PairEntry): bool { return if (a.start != b.start) a.start < b.start else a.node <= b.node; }
fn testLe(a: TestEntry, b: TestEntry): bool {
    if (a.root != b.root) return a.root < b.root;
    if (a.start != b.start) return a.start < b.start;
    return a.node <= b.node;
}
fn propTestLe(a: PropTestEntry, b: PropTestEntry): bool {
    if (a.root != b.root) return a.root < b.root;
    if (a.first != b.first) return a.first < b.first;
    if (a.start != b.start) return a.start < b.start;
    return a.node <= b.node;
}

fn sortPairs(items: []PairEntry) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && !pairLe(items[j - 1], key)) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
}

fn sortTests(items: []TestEntry) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && !testLe(items[j - 1], key)) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
}

fn sortPropTests(items: []PropTestEntry) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && !propTestLe(items[j - 1], key)) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
}

fn binarySearchU32(items: []const u32, target: u32): bool {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid] == target) return true;
        if (items[mid] < target) lo = mid + 1 else hi = mid;
    }
    return false;
}

fn maxU32(a: u32, b: u32): u32 { return if (a >= b) a else b; }
fn minU32(a: u32, b: u32): u32 { return if (a <= b) a else b; }
fn satSubU32(a: u32, b: u32): u32 { return if (a >= b) a - b else 0; }

pub struct DominatorIndex {
    nodes: VecList<DominatedNode> = VecList<DominatedNode>{},
    enclosing_loop: VecList<u32> = VecList<u32>{},
    starts_of_many: VecList<u32> = VecList<u32>{},
    tests: VecList<TestEntry> = VecList<TestEntry>{},
    tests_by_property: VecList<PropTestEntry> = VecList<PropTestEntry>{},
    about_anything: VecList<PairEntry> = VecList<PairEntry>{},
    conditions_ready: bool = false,
    conditions: VecList<PairEntry> = VecList<PairEntry>{},
    calls: VecList<PairEntry> = VecList<PairEntry>{},
    below: VecList<BelowNode> = VecList<BelowNode>{},
    ascending_edges_end: VecList<u32> = VecList<u32>{},
    invocations_up_to: VecList<u32> = VecList<u32>{},

    fn add(*_, node: u32, dominator: u32?) {
        std.debug.assert(usize(node) == _.nodes.len());
        if (dominator == null) {
            _.nodes.push(DominatedNode{ dominator: node, jump: node, depth: 0, start: node });
            return;
        }
        const up = dominator.?;
        const ns = _.nodes.slice();
        const above = ns[usize(up)];
        const near = above.jump;
        const far = ns[usize(near)].jump;
        const is_doubled = (ns[usize(up)].depth - ns[usize(near)].depth) == (ns[usize(near)].depth - ns[usize(far)].depth);
        _.nodes.push(DominatedNode{
            dominator: up,
            jump: if (is_doubled) far else up,
            depth: above.depth + 1,
            start: above.start,
        });
    }

    fn findCommon(a_in: u32, b_in: u32): u32? {
        const ns = _.nodes.slice();
        let a = a_in;
        let b = b_in;
        while (a != b) {
            if (ns[usize(a)].depth < ns[usize(b)].depth) { const tmp = a; a = b; b = tmp; }
            if (ns[usize(a)].depth > ns[usize(b)].depth) {
                const far = ns[usize(a)].jump;
                a = if (ns[usize(far)].depth >= ns[usize(b)].depth) far else ns[usize(a)].dominator;
            } else if (ns[usize(a)].depth == 0) {
                return null;
            } else if (ns[usize(a)].jump != ns[usize(b)].jump) {
                a = ns[usize(a)].jump;
                b = ns[usize(b)].jump;
            } else {
                a = ns[usize(a)].dominator;
                b = ns[usize(b)].dominator;
            }
        }
        return a;
    }

    fn findHighestFrom(node_in: u32, least: u32): u32 {
        const ns = _.nodes.slice();
        let node = node_in;
        while (true) {
            const here = ns[usize(node)];
            const up = here.dominator;
            if (up == node || up < least) return node;
            node = if (here.jump >= least) here.jump else up;
        }
    }

    fn findLastTestAbout(root: u32, start: u32, up_to: u32): u32 {
        const items = _.tests.slice();
        const target = TestEntry{ root: root, start: start, node: up_to };
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (testLe(items[mid], target)) lo = mid + 1 else hi = mid;
        }
        if (lo > 0 && items[lo - 1].root == root && items[lo - 1].start == start) return items[lo - 1].node;
        return 0;
    }

    fn findLastTestAboutProperty(root: u32, first: u32, start: u32, up_to: u32): u32 {
        const items = _.tests_by_property.slice();
        const target = PropTestEntry{ root: root, first: first, start: start, node: up_to };
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (propTestLe(items[mid], target)) lo = mid + 1 else hi = mid;
        }
        if (lo > 0) {
            const it = items[lo - 1];
            if (it.root == root && it.first == first && it.start == start) return it.node;
        }
        return 0;
    }

    fn findLastAboutAnything(start: u32, up_to: u32): u32 {
        return DominatorIndex.findLastOf(_.about_anything.slice(), start, up_to);
    }

    fn findFirstTestAboutAfter(root: u32, start: u32, after: u32): u32 {
        const items = _.tests.slice();
        const target = TestEntry{ root: root, start: start, node: after };
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (testLe(items[mid], target)) lo = mid + 1 else hi = mid;
        }
        if (lo < items.len && items[lo].root == root && items[lo].start == start) return items[lo].node;
        return U32_MAX;
    }

    static fn findFirstAfter(nodes: []const PairEntry, start: u32, after: u32): u32 {
        const target = PairEntry{ start: start, node: after };
        let lo: usize = 0;
        let hi: usize = nodes.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (pairLe(nodes[mid], target)) lo = mid + 1 else hi = mid;
        }
        if (lo < nodes.len && nodes[lo].start == start) return nodes[lo].node;
        return U32_MAX;
    }

    static fn findLastOf(nodes: []const PairEntry, start: u32, up_to: u32): u32 {
        const target = PairEntry{ start: start, node: up_to };
        let lo: usize = 0;
        let hi: usize = nodes.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (pairLe(nodes[mid], target)) lo = mid + 1 else hi = mid;
        }
        if (lo > 0 && nodes[lo - 1].start == start) return nodes[lo - 1].node;
        return 0;
    }

    fn findTestsAndCallsAround(root: u32, start: u32, flow: u32): PairU32 {
        const last = maxU32(
            maxU32(_.findLastTestAbout(root, start, flow), _.findLastAboutAnything(start, flow)),
            DominatorIndex.findLastOf(_.calls.slice(), start, flow),
        );
        const next = minU32(
            minU32(_.findFirstTestAboutAfter(root, start, flow), DominatorIndex.findFirstAfter(_.about_anything.slice(), start, flow)),
            DominatorIndex.findFirstAfter(_.calls.slice(), start, flow),
        );
        return PairU32{ first: last, second: next };
    }

    ~init() {
        _.nodes.~init(); _.enclosing_loop.~init(); _.starts_of_many.~init();
        _.tests.~init(); _.tests_by_property.~init(); _.about_anything.~init();
        _.conditions.~init(); _.calls.~init(); _.below.~init();
        _.ascending_edges_end.~init(); _.invocations_up_to.~init();
    }
}

pub struct FlowDominators {
    file: FileId? = null,
    index: DominatorIndex = DominatorIndex{},
    last_busy_call: VecList<u32> = VecList<u32>{},
    ~init() { _.index.~init(); _.last_busy_call.~init(); }
}

pub enum AssignmentKind: u8 { Simple, Compound }
pub union(enum) FlowTarget { Pat: PatId, Var: VarDeclId, Expr: ExprId }
pub struct AssignFlow { before: FlowId = FLOW_NONE, target: FlowTarget = FlowTarget{ Pat: 0 } }
pub struct CallFlow { before: FlowId = FLOW_NONE, call: CallId = 0 }
pub struct CondFlow { before: FlowId = FLOW_NONE, expr: ExprId = 0 }
pub struct EdgeSpan { start: u32 = 0, len: u32 = 0 }
pub union(enum) Flow { Unreachable: void, Start: void, StartInvoked: void, Assign: AssignFlow, ArrayMutation: FlowId, Call: CallFlow, Cond: CondFlow, Switch: FlowId, Reduce: FlowId, Label: EdgeSpan, Loop: EdgeSpan }
pub union(enum) AccessedName { Some: Atom, None: void, Unresolved: u32 }
pub struct Reference { file: FileId = 0, root_key: u32 = 0, unresolved: u32 = 0, path_empty: bool = true, first_name: AccessedName? = null }
pub struct Walk { reference: Reference = Reference{}, reduced_empty: bool = true, declared: TypeId = 0 }
pub struct EffectsResult { has_signature: bool = false, is_cached: bool = false }

pub struct DominatorsHost {
    ctx: *!? = null,
    flow_nodes: *const fn (*!?, FileId) []const Flow,
    flow_edges: *const fn (*!?, FileId) []const FlowId,
    is_var_of_for_in: *const fn (*!?, FileId, VarDeclId) bool,
    assignment_target_kind: *const fn (*!?, FileId, ExprId) AssignmentKind,
    note_test: *const fn (*!?, FileId, ExprId, *TestRoots),
    is_idle_call: *const fn (*!?, FileId, FlowId) bool,
    effects_signature_and_is_cached: *const fn (*!?, FileId, CallId) EffectsResult,
    note_settled_call: *const fn (*!?, FileId, FlowId, bool),
    task_file: *const fn (*!?) FileId?,
    is_automatic_type: *const fn (*!?, TypeId) bool,
    ensure_runs_indexed: *const fn (*!?, FileId),
    runs_nodes_about: *const fn (*!?, u32, Reference, FlowId) PairU32,
    runs_keys_around: *const fn (*!?, Reference, FlowId) PairU32,
    runs_last_mutation_about: *const fn (*!?, u32, u32) u32,
    find_last_unsettled_key: *const fn (*!?, FileId, u32) u32,
}

fn closeOpenLoop(open: *VecList<OpenLoop>, index: DominatorIndex, turns: []u32) {
    const c_opt = open.pop();
    if (c_opt == null) return;
    const closed = c_opt.?;
    const at_label = index.invocations_up_to.slice()[usize(closed.label)];
    const turn = satSubU32(closed.most_invocations, at_label) + 1 + closed.longest_turn_inside;
    turns[usize(closed.label)] = turn;
    if (open.len() > 0) {
        let s = open.mutSlice();
        const top = s.len - 1;
        s[top].most_invocations = maxU32(s[top].most_invocations, closed.most_invocations);
        s[top].longest_turn_inside = maxU32(s[top].longest_turn_inside, turn);
    }
}

pub struct DominatorChecker {
    host: DominatorsHost,
    dominators: FlowDominators = FlowDominators{},
    far_walk: u32? = null,
    walks_every_reference: bool = false,
    flow_invocation_count: u64 = 0,

    fn setFarWalk(*_, steps: u32) { _.far_walk = steps; }
    fn walkEveryReference(*_) { _.walks_every_reference = true; }
    fn countWalks(): u64 { return _.flow_invocation_count; }

    fn indexFlowDominators(*_, file: FileId) {
        let idx = _.createIndexOfDominators(file);
        const call_count = idx.calls.len();
        let last_busy = VecList<u32>{};
        last_busy.reserve(call_count);
        let i: usize = 0;
        while (i < call_count) : (i += 1) last_busy.push(0);
        _.dominators.~init();
        _.dominators = FlowDominators{ file: file, index: move idx, last_busy_call: move last_busy };
    }

    fn createIndexOfDominators(file: FileId): DominatorIndex {
        const flow = _.host.flow_nodes(_.host.ctx, file);
        const all_edges = _.host.flow_edges(_.host.ctx, file);
        const count = flow.len;
        let index = DominatorIndex{};
        index.nodes.reserve(count);
        index.enclosing_loop.reserve(count);
        index.invocations_up_to.reserve(count);
        let turns = VecList<u32>{};
        turns.reserve(count);
        let ti: usize = 0;
        while (ti < count) : (ti += 1) turns.push(0);
        let open = VecList<OpenLoop>{};

        let i: usize = 0;
        while (i < count) : (i += 1) {
            const iu = u32(i);
            const node = flow[i];
            while (open.len() > 0 && open.slice()[open.len() - 1].last < iu) {
                closeOpenLoop(*open, index, turns.mutSlice());
            }
            const enc: u32 = if (open.len() > 0) open.slice()[open.len() - 1].label else 0;
            index.enclosing_loop.push(enc);

            const inv: u32 = switch (node) {
                .Start => 0,
                .StartInvoked => 0,
                .Assign a => switch (a.target) {
                    .Pat _ => 0,
                    .Var d => if (_.host.is_var_of_for_in(_.host.ctx, file, d)) 1 else 0,
                    .Expr e => if (_.host.assignment_target_kind(_.host.ctx, file, e) == .Compound) 1 else 0,
                },
                else => 1,
            };

            let up_to: u32 = 1;
            switch (node) {
                .Label sp => {
                    for (bef of all_edges[usize(sp.start)..usize(sp.start + sp.len)]) {
                        if (bef != FLOW_NONE && bef < iu) up_to = maxU32(up_to, index.invocations_up_to.slice()[usize(bef)] + inv);
                    }
                },
                .Loop sp => {
                    for (bef of all_edges[usize(sp.start)..usize(sp.start + sp.len)]) {
                        if (bef != FLOW_NONE && bef < iu) up_to = maxU32(up_to, index.invocations_up_to.slice()[usize(bef)] + inv);
                    }
                },
                .Assign a => { if (a.before != FLOW_NONE && a.before < iu) up_to = maxU32(up_to, index.invocations_up_to.slice()[usize(a.before)] + inv); },
                .ArrayMutation bef => { if (bef != FLOW_NONE && bef < iu) up_to = maxU32(up_to, index.invocations_up_to.slice()[usize(bef)] + inv); },
                .Call c => { if (c.before != FLOW_NONE && c.before < iu) up_to = maxU32(up_to, index.invocations_up_to.slice()[usize(c.before)] + inv); },
                .Cond c => { if (c.before != FLOW_NONE && c.before < iu) up_to = maxU32(up_to, index.invocations_up_to.slice()[usize(c.before)] + inv); },
                .Switch bef => { if (bef != FLOW_NONE && bef < iu) up_to = maxU32(up_to, index.invocations_up_to.slice()[usize(bef)] + inv); },
                .Reduce bef => { if (bef != FLOW_NONE && bef < iu) up_to = maxU32(up_to, index.invocations_up_to.slice()[usize(bef)] + inv); },
                else => {},
            }
            index.invocations_up_to.push(up_to);
            if (open.len() > 0) {
                let os = open.mutSlice();
                os[os.len - 1].most_invocations = maxU32(os[os.len - 1].most_invocations, up_to);
            }

            let dom: u32? = null;
            switch (node) {
                .Unreachable => {}, .Start => {}, .StartInvoked => {},
                .Assign a => { if (a.before < iu) dom = a.before; },
                .ArrayMutation bef => { if (bef < iu) dom = bef; },
                .Call c => { if (c.before < iu) dom = c.before; },
                .Cond c => { if (c.before < iu) dom = c.before; },
                .Switch bef => { if (bef < iu) dom = bef; },
                .Reduce bef => { if (bef < iu) dom = bef; },
                .Label sp => {
                    let common: u32? = null;
                    let has_first = false;
                    for (edge of all_edges[usize(sp.start)..usize(sp.start + sp.len)]) {
                        if (edge >= iu) continue;
                        if (!has_first) { common = edge; has_first = true; }
                        else if (c := common) common = index.findCommon(c, edge);
                    }
                    dom = common;
                },
                .Loop sp => {
                    const edges = all_edges[usize(sp.start)..usize(sp.start + sp.len)];
                    let last_edge: u32 = iu;
                    for (edge of edges) { if (edge != FLOW_NONE && edge > last_edge) last_edge = edge; }
                    open.push(OpenLoop{ label: iu, last: last_edge, most_invocations: up_to, longest_turn_inside: 0 });
                    let common: u32? = null;
                    let has_first = false;
                    for (edge of edges) {
                        if (edge >= iu) continue;
                        if (!has_first) { common = edge; has_first = true; }
                        else if (c := common) common = index.findCommon(c, edge);
                    }
                    dom = common;
                },
            }
            index.add(iu, dom);
        }
        while (!open.isEmpty()) closeOpenLoop(*open, index, turns.mutSlice());

        let counts = VecList<u32>{};
        counts.reserve(count);
        let ci: usize = 0;
        while (ci < count) : (ci += 1) counts.push(0);
        let cs = counts.mutSlice();
        for (nd of index.nodes.slice()) cs[usize(nd.start)] += 1;
        const far_walk: u32 = if (_.far_walk != null) _.far_walk.? else WORTHWHILE_FAR_SKIP;
        let si: usize = 0;
        while (si < count) : (si += 1) { if (cs[si] > far_walk) index.starts_of_many.push(u32(si)); }

        let fi: usize = 0;
        while (fi < count) : (fi += 1) {
            const start = index.nodes.slice()[fi].start;
            if (cs[usize(start)] <= far_walk) continue;
            const iu = u32(fi);
            switch (flow[fi]) {
                .Call _ => index.calls.push(PairEntry{ start: start, node: iu }),
                .Switch _ => index.about_anything.push(PairEntry{ start: start, node: iu }),
                .Reduce _ => index.about_anything.push(PairEntry{ start: start, node: iu }),
                .Cond c => {
                    let about = TestRoots{};
                    _.host.note_test(_.host.ctx, file, c.expr, *about);
                    for (rp of about.roots.slice()) {
                        index.tests.push(TestEntry{ root: rp.root, start: start, node: iu });
                        index.tests_by_property.push(PropTestEntry{ root: rp.root, first: rp.first, start: start, node: iu });
                    }
                    if (about.concerns_anything) index.about_anything.push(PairEntry{ start: start, node: iu });
                },
                else => {},
            }
        }
        sortTests(index.tests.mutSlice());
        sortPropTests(index.tests_by_property.mutSlice());
        sortPairs(index.about_anything.mutSlice());
        sortPairs(index.calls.mutSlice());

        index.below.reserve(count);
        let bi: usize = 0;
        while (bi < count) : (bi += 1) {
            index.below.push(BelowNode{ last: u32(bi), count: 1, most_invocations: index.invocations_up_to.slice()[bi], longest_turn: 0 });
        }
        let bslice = index.below.mutSlice();
        const tslice = turns.slice();
        let rev: usize = count;
        while (rev > 0) {
            rev -= 1;
            const up = usize(index.nodes.slice()[rev].dominator);
            if (up != rev) {
                const inner = bslice[rev];
                bslice[up].last = maxU32(bslice[up].last, inner.last);
                bslice[up].count += inner.count;
                bslice[up].most_invocations = maxU32(bslice[up].most_invocations, inner.most_invocations);
                bslice[up].longest_turn = maxU32(maxU32(bslice[up].longest_turn, inner.longest_turn), tslice[rev]);
            }
        }

        index.ascending_edges_end.reserve(all_edges.len);
        let ei: usize = 0;
        while (ei < all_edges.len) : (ei += 1) index.ascending_edges_end.push(0);
        let asc = index.ascending_edges_end.mutSlice();
        let ae: usize = all_edges.len;
        while (ae > 0) {
            ae -= 1;
            if (ae + 1 < all_edges.len && all_edges[ae] != FLOW_NONE && all_edges[ae + 1] != FLOW_NONE && all_edges[ae] < all_edges[ae + 1]) {
                asc[ae] = asc[ae + 1];
            } else {
                asc[ae] = u32(ae + 1);
            }
        }
        return index;
    }

    fn findLastCondition(*_, file: FileId, start: u32, up_to: u32): u32 {
        if (!_.dominators.index.conditions_ready) {
            const flow = _.host.flow_nodes(_.host.ctx, file);
            const nodes = _.dominators.index.nodes.slice();
            const many = _.dominators.index.starts_of_many.slice();
            let i: usize = 0;
            while (i < flow.len && i < nodes.len) : (i += 1) {
                const is_cond = switch (flow[i]) { .Cond _ => true, else => false };
                if (is_cond && binarySearchU32(many, nodes[i].start)) {
                    _.dominators.index.conditions.push(PairEntry{ start: nodes[i].start, node: u32(i) });
                }
            }
            sortPairs(_.dominators.index.conditions.mutSlice());
            _.dominators.index.conditions_ready = true;
        }
        return DominatorIndex.findLastOf(_.dominators.index.conditions.slice(), start, up_to);
    }

    fn findLastCallNotKnownToBeIdle(*_, file: FileId, start: u32, least: u32, start_from: u32): u32 {
        let at = start_from;
        let found: u32 = U32_MAX;
        while (true) {
            const known = _.dominators.last_busy_call.slice()[usize(at)] ^ at;
            if (known == U32_MAX) { found = U32_MAX; break; }
            if (known != at) { at = known; continue; }
            const entry = _.dominators.index.calls.slice()[usize(at)];
            if (entry.start != start || entry.node <= least || !_.host.is_idle_call(_.host.ctx, file, entry.node)) {
                found = at;
                break;
            }
            if (at == 0) { found = U32_MAX; break; }
            at -= 1;
        }
        let cur = start_from;
        let lbc_mut = _.dominators.last_busy_call.mutSlice();
        while (cur != found) {
            const prev = lbc_mut[usize(cur)];
            lbc_mut[usize(cur)] = found ^ cur;
            const known = prev ^ cur;
            std.debug.assert(found == U32_MAX || (known != U32_MAX && found <= known));
            if (known == U32_MAX || (known == cur && cur == 0)) break;
            cur = if (known == cur) cur - 1 else known;
        }
        return found;
    }

    fn findLastBusyCallBetween(*_, file: FileId, start: u32, least: u32, up_to: u32): u32 {
        const flow = _.host.flow_nodes(_.host.ctx, file);
        const calls = _.dominators.index.calls.slice();
        const target = PairEntry{ start: start, node: up_to };
        let lo: usize = 0;
        let hi: usize = calls.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (pairLe(calls[mid], target)) lo = mid + 1 else hi = mid;
        }
        if (lo == 0) return 0;
        const start_from = u32(lo - 1);
        while (true) {
            const found = _.findLastCallNotKnownToBeIdle(file, start, least, start_from);
            const cur_calls = _.dominators.index.calls.slice();
            if (found == U32_MAX || usize(found) >= cur_calls.len) return 0;
            const entry = cur_calls[usize(found)];
            if (entry.start != start) return 0;
            const node = entry.node;
            const call_id = switch (flow[usize(node)]) { .Call c => c.call, else => return node };
            if (node <= least) return node;
            const eff = _.host.effects_signature_and_is_cached(_.host.ctx, file, call_id);
            if (eff.is_cached) _.host.note_settled_call(_.host.ctx, file, node, !eff.has_signature);
            if (_.dominators.file == null || _.dominators.file.? != file) return U32_MAX;
            if (!_.host.is_idle_call(_.host.ctx, file, node)) return node;
        }
    }

    fn countAntecedentsBelowDominatorWithTypeOf(*_, walk: Walk, at: u32, end: u32): AntecedentsResult {
        if (res := _.findAntecedentsBelowDominatorWithTypeOf(walk, at, end)) return res;
        return AntecedentsResult{ count: 0, deeper: 0 };
    }

    fn aroundNode(root: u32, reference: Reference, start: u32, flow: u32): PairU32 {
        const assign = _.host.runs_nodes_about(_.host.ctx, root, reference, flow);
        const keys = _.host.runs_keys_around(_.host.ctx, reference, flow);
        const tc = _.dominators.index.findTestsAndCallsAround(root, start, flow);
        return PairU32{
            first: maxU32(maxU32(tc.first, assign.first), keys.first),
            second: minU32(minU32(tc.second, assign.second), keys.second),
        };
    }

    fn findAntecedentsBelowDominatorWithTypeOf(*_, walk: Walk, at: u32, end_in: u32): AntecedentsResult? {
        const reference = walk.reference;
        const file = reference.file;
        const root = reference.root_key;
        const tf = _.host.task_file(_.host.ctx);
        const same_file = tf != null && tf.? == file;
        if (root == 0 || reference.unresolved != 0 || !same_file || !walk.reduced_empty || _.host.is_automatic_type(_.host.ctx, walk.declared)) {
            return null;
        }
        _.host.ensure_runs_indexed(_.host.ctx, file);
        if (_.dominators.file == null || _.dominators.file.? != file) _.indexFlowDominators(file);
        const flow = _.host.flow_nodes(_.host.ctx, file);
        const all_edges = _.host.flow_edges(_.host.ctx, file);
        const end = minU32(_.dominators.index.ascending_edges_end.slice()[usize(at)], end_in);
        if (end <= at + 1) return null;
        const edge = all_edges[usize(at)];
        const later = all_edges[usize(at + 1)..usize(end)];
        const start = _.dominators.index.nodes.slice()[usize(edge)].start;
        if (!binarySearchU32(_.dominators.index.starts_of_many.slice(), start)) return null;

        const ar = _.aroundNode(root, reference, start, edge);
        let least = ar.first;
        const next = ar.second;
        let label = _.dominators.index.enclosing_loop.slice()[usize(edge)];
        while (label > least) {
            const sp = switch (flow[usize(label)]) { .Loop s => s, else => return null };
            let max_edge = label;
            for (le of all_edges[usize(sp.start)..usize(sp.start + sp.len)]) {
                if (le != FLOW_NONE && le > max_edge) max_edge = le;
            }
            if (_.aroundNode(root, reference, start, max_edge).first > label) { least = label; break; }
            label = _.dominators.index.enclosing_loop.slice()[usize(label)];
        }
        let limit = next;
        if (next != U32_MAX) {
            let l2 = _.dominators.index.enclosing_loop.slice()[usize(next)];
            while (l2 > edge) { limit = l2; l2 = _.dominators.index.enclosing_loop.slice()[usize(l2)]; }
        }
        const dom = usize(_.dominators.index.findHighestFrom(edge, least));
        const below = _.dominators.index.below.slice()[dom];
        if (below.last - u32(dom) + 1 != below.count) return null;
        const deeper = satSubU32(below.most_invocations, _.dominators.index.invocations_up_to.slice()[usize(edge)]) + below.longest_turn;
        let lo: usize = 0;
        let hi: usize = later.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (later[mid] < limit && later[mid] <= below.last) lo = mid + 1 else hi = mid;
        }
        return AntecedentsResult{ count: lo, deeper: deeper };
    }

    fn countInvocationsPassedBySkip(flow: FlowId, arrived_at: FlowId): PairU32 {
        const up_to = _.dominators.index.invocations_up_to.slice();
        return PairU32{
            first: satSubU32(up_to[usize(flow)], up_to[usize(arrived_at)]),
            second: _.dominators.index.below.slice()[usize(arrived_at)].longest_turn,
        };
    }

    fn skipToDominator(*_, walk: *Walk, flow: FlowId): SkipResult? {
        const reference = walk.reference;
        const file = reference.file;
        const root = reference.root_key;
        const tf = _.host.task_file(_.host.ctx);
        if (root == 0 || reference.unresolved != 0 || tf == null || tf.? != file || !walk.reduced_empty) return null;
        _.host.ensure_runs_indexed(_.host.ctx, file);
        const nodes = _.host.flow_nodes(_.host.ctx, file);
        const all_edges = _.host.flow_edges(_.host.ctx, file);
        let up_to = flow;
        switch (nodes[usize(flow)]) {
            .Loop sp => {
                for (e of all_edges[usize(sp.start)..usize(sp.start + sp.len)]) {
                    if (e != FLOW_NONE && e > up_to) up_to = e;
                }
            },
            else => {},
        }
        let last_assignment = _.host.runs_nodes_about(_.host.ctx, root, reference, up_to).first;
        if (!reference.path_empty) {
            last_assignment = maxU32(last_assignment, _.host.find_last_unsettled_key(_.host.ctx, file, up_to));
        }
        const is_automatic = _.host.is_automatic_type(_.host.ctx, walk.declared);
        const last_change = if (is_automatic) maxU32(last_assignment, _.host.runs_last_mutation_about(_.host.ctx, root, up_to)) else last_assignment;
        const worthwhile: u32 = if (_.far_walk != null) _.far_walk.? else WORTHWHILE_FAR_SKIP;
        if (is_automatic && satSubU32(flow, last_change) <= worthwhile) return null;
        if (_.dominators.file == null || _.dominators.file.? != file) _.indexFlowDominators(file);
        const start = _.dominators.index.nodes.slice()[usize(flow)].start;
        if (!binarySearchU32(_.dominators.index.starts_of_many.slice(), start)) return null;

        let last_test: u32 = 0;
        if (fnm := reference.first_name) {
            last_test = switch (fnm) {
                .Some name => maxU32(
                    _.dominators.index.findLastTestAboutProperty(root, 0, start, up_to),
                    _.dominators.index.findLastTestAboutProperty(root, name +% 1, start, up_to),
                ),
                else => _.dominators.index.findLastTestAboutProperty(root, 0, start, up_to),
            };
        } else {
            last_test = _.dominators.index.findLastTestAbout(root, start, up_to);
        }
        let least = maxU32(
            maxU32(last_change, _.dominators.index.enclosing_loop.slice()[usize(flow)]),
            maxU32(last_test, _.dominators.index.findLastAboutAnything(start, up_to)),
        );
        if (is_automatic) least = maxU32(least, _.findLastCondition(file, start, up_to));
        if (_.dominators.index.nodes.slice()[usize(flow)].dominator < least || least > flow) return null;
        least = maxU32(least, _.findLastBusyCallBetween(file, start, least, up_to));
        if (least > flow || _.dominators.file == null || _.dominators.file.? != file) return null;
        const arrived_at = _.dominators.index.findHighestFrom(flow, least);
        if (arrived_at == flow) return null;
        const passed = _.dominators.index.nodes.slice()[usize(flow)].depth - _.dominators.index.nodes.slice()[usize(arrived_at)].depth;
        return SkipResult{ arrived_at: arrived_at, passed: passed };
    }

    ~init() { _.dominators.~init(); }
}
