// Source: bun-v1.5.0 src/aot/report/outline/readings.rs | Eco: decouple

import blocks from "../blocks.cp";
import tree_mod from "./tree.cp";

pub const Blocks = blocks.Blocks;
pub const TextSpan = tree_mod.TextSpan;
pub const ExprId = tree_mod.ExprId;
pub const CallId = tree_mod.CallId;
pub const FnId = tree_mod.FnId;
pub const Atom = tree_mod.Atom;
pub const Tree = tree_mod.Tree;
pub const NONE_ID = tree_mod.NONE_ID;

pub const MAX_CALLERS_FOLLOWED: usize = 8;
pub const ELEMENT_STEP: u64 = std.math.maxInt(u64);

pub const FUNCTIONS_THAT_RETURN_DATA: [13][]const u8 = [
    "all", "deserialize", "entries", "exec", "fromEntries", "json", "keys",
    "match", "matchAll", "parse", "split", "structuredClone", "values",
];
const READINGS_METHODS_THAT_ADD: [4][]const u8 = [ "add", "push", "set", "unshift" ];
const READINGS_METHODS_THAT_REARRANGE: [8][]const u8 = [
    "clear", "delete", "fill", "pop", "reverse", "shift", "sort", "splice",
];
const READINGS_METHODS_THAT_KEEP: [6][]const u8 = [
    "entries", "filter", "slice", "toReversed", "toSorted", "values",
];
const READINGS_METHODS_THAT_READ: [10][]const u8 = [
    "at", "concat", "get", "has", "hasOwnProperty", "includes", "indexOf", "join", "keys", "lastIndexOf",
];

fn sliceContainsStr(list: []const []const u8, target: []const u8): bool {
    for (item of list) { if (std.mem.eql(u8, item, target)) return true; }
    return false;
}

/// How often an access gets to see the same value.
pub enum Pace: u8 { Unknown, Once, EachCall, EachPass, EachPassAmongCalls }

/// The engine can move an access out of the loops that don't change the value, and only says if it's still in one.
pub struct Paces {
    in_loop: Pace,
    out_of_loops: Pace,
    /// An inner loop steps to another value, and an outer one starts it again.
    steps_through_again: bool,

    static fn unknown(): Paces {
        return Paces{ in_loop: .Unknown, out_of_loops: .Unknown, steps_through_again: false };
    }
    fn atDepth(loop_depth: u32): Pace { return if (loop_depth == 0) _.out_of_loops else _.in_loop; }
    fn takeValueForUnchanged(): bool {
        return (_.in_loop != .Once && _.in_loop != .Unknown) || (_.out_of_loops != .Once && _.out_of_loops != .Unknown);
    }
    fn eql(other: Paces): bool {
        return _.in_loop == other.in_loop && _.out_of_loops == other.out_of_loops && _.steps_through_again == other.steps_through_again;
    }
}

pub enum SourceKind: u8 {
    Unknown, Expression, Global, ObjectLiteral, Data, Import, Argument, ArgumentOfCallback,
}

pub struct InCallback { call_at: u32, paces: Paces }
pub struct InNewList { call_range: TextSpan, paces: Paces }

pub struct Reading {
    reported_at: u32,
    /// Where the outermost value of `a.b[c].d` comes from.
    source: TextSpan,
    source_kind: SourceKind,
    paces: Paces,
    /// The call of `forEach()` or the like that passes the value on, and the paces since then.
    in_callback: InCallback?,
    /// The call of `filter()` or the like that the value has gone through, and the paces since then.
    in_new_list: InNewList?,
    /// The same for two accesses that take the same way from the same source.
    path: u64,
}

/// How much of what an access sees is made at a place.
pub union(enum) Share {
    All,
    OneAmongOthers,
    ManyAmongOthers,
    /// The access sees copies, but the `map()` that makes them is that of a list from the place.
    OnlyTheList: u32,
    Unknown,

    fn eql(other: Share): bool {
        return switch (_) {
            .All => switch (other) { .All => true, else => false },
            .OneAmongOthers => switch (other) { .OneAmongOthers => true, else => false },
            .ManyAmongOthers => switch (other) { .ManyAmongOthers => true, else => false },
            .OnlyTheList a => switch (other) { .OnlyTheList b => a == b, else => false },
            .Unknown => switch (other) { .Unknown => true, else => false },
        };
    }
}

pub enum RegionKind: u8 { Function, FunctionRunInPlace, FunctionRunPerElement, Loop, LoopHead }
pub struct OnlyCallInfo { at: u32, callee: ExprId }
pub struct RegionInfo {
    kind: RegionKind,
    range: TextSpan,
    parent: u32?,
    only_call: OnlyCallInfo?,
    may_be_in_loop: bool = false,
    may_run_other_code: bool = false,
}

pub union(enum) ValueSource { None, Unknown, Made: ExprId, Global: ExprId, Import, Argument: FnId }
pub struct CallbackInfo { function: FnId, call_at: u32, may_come_back: bool }
pub struct NewListInfo { call: ExprId, may_come_back: bool }
pub struct ValueView {
    source: ValueSource,
    loops: []const u32,
    fields: []const Atom,
    changes_out_of_sight: bool,
    may_come_back: bool,
    depends_on_this: bool,
    callback: CallbackInfo?,
    new_list: NewListInfo?,
}

pub struct MappedListInfo { call_at: u32, copies: bool }
pub union(enum) EntryKind { ObjectLiteral, Copy, Other, MappedList: MappedListInfo }
pub struct EntryItem { holder_start: u32, holder_end: u32, value: TextSpan, kind: EntryKind, is_repeated: bool }
pub struct ReliedField { reported_at: u32, name: Atom }

pub fn returnsData(tree: *const Tree, site: CallId): bool {
    const callee_expr = tree.callee(site);
    let name: []const u8 = "";
    if (m := tree.namedMember(callee_expr)) { name = m.name; } else { name = tree.identifier(callee_expr); }
    if (sliceContainsStr(&FUNCTIONS_THAT_RETURN_DATA, name) && tree.functionAt(callee_expr) == null) return true;
    return tree.isBlockingFunction(callee_expr);
}

/// `process.env.A` and the like.
pub fn isSettingOfProcess(tree: *const Tree, member_expr: ExprId): bool {
    let cur = member_expr;
    while (m := tree.namedMember(cur)) {
        const g = tree.global(m.object);
        if (std.mem.eql(u8, g, "Bun") || std.mem.eql(u8, g, "process")) {
            return std.mem.eql(u8, m.name, "argv") || std.mem.eql(u8, m.name, "env");
        }
        cur = m.object;
    }
    return false;
}

pub fn mayRunOtherCode(tree: *const Tree, expression: ExprId): bool {
    const tag = tree.kind(expression);
    if (tag == .Await || tag == .Yield || tag == .New || tag == .TaggedTemplate) return true;
    if (tag != .Call) return false;
    const callee_expr = tree.callee(tree.hir.exprs[expression.idx()].call_id);
    if (tree.isConversion(callee_expr)) return false;
    if (m := tree.namedMember(callee_expr)) {
        if (std.mem.eql(u8, tree.global(m.object), "Math") ||
            sliceContainsStr(&READINGS_METHODS_THAT_ADD, m.name) ||
            sliceContainsStr(&READINGS_METHODS_THAT_KEEP, m.name) ||
            sliceContainsStr(&READINGS_METHODS_THAT_READ, m.name)) return false;
    }
    return true;
}

fn containsU32(slice: []const u32, target: u32): bool {
    for (v of slice) { if (v == target) return true; }
    return false;
}

fn entriesSliceFor(entries: []const EntryItem, holder: TextSpan): []const EntryItem {
    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const e = entries[mid];
        if (e.holder_start < holder.start || (e.holder_start == holder.start && e.holder_end < holder.end)) { lo = mid + 1; } else { hi = mid; }
    }
    const first = lo;
    hi = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const e = entries[mid];
        if (e.holder_start == holder.start && e.holder_end == holder.end) { lo = mid + 1; } else { hi = mid; }
    }
    return entries[first..lo];
}

pub struct OutlineReadings {
    regions: std.array_list.Managed(RegionInfo),
    makers_of_data: std.array_list.Managed(u32),
    readings: std.array_list.Managed(Reading),
    readings_by_offset: Blocks,
    entries: std.array_list.Managed(EntryItem),
    fields_relied_on: std.array_list.Managed(ReliedField),
    changed_fields: std.array_list.Managed(Atom),

    static fn init(allocator: std.mem.Allocator): OutlineReadings {
        return OutlineReadings{
            regions: std.array_list.Managed(RegionInfo).init(allocator),
            makers_of_data: std.array_list.Managed(u32).init(allocator),
            readings: std.array_list.Managed(Reading).init(allocator),
            readings_by_offset: Blocks.initDefault(allocator),
            entries: std.array_list.Managed(EntryItem).init(allocator),
            fields_relied_on: std.array_list.Managed(ReliedField).init(allocator),
            changed_fields: std.array_list.Managed(Atom).init(allocator),
        };
    }

    ~init() {
        _.regions.deinit();
        _.makers_of_data.deinit();
        _.readings.deinit();
        _.readings_by_offset.~init();
        _.entries.deinit();
        _.fields_relied_on.deinit();
        _.changed_fields.deinit();
    }

    fn innermostRegionAt(offset: u32): u32? {
        let found: u32? = null;
        let idx: usize = 0;
        while (idx < _.regions.items.len) : (idx += 1) {
            if (_.regions.items[idx].range.contains(offset)) found = @as(u32, @intCast(idx));
        }
        return found;
    }

    fn scopeOf(offset: u32): u32? {
        let cur = _.innermostRegionAt(offset);
        while (idx := cur) {
            if (_.regions.items[@as(usize, idx)].kind != .LoopHead) return idx;
            cur = _.regions.items[@as(usize, idx)].parent;
        }
        return null;
    }

    fn isInScope(offset: u32, scope_idx: u32): bool {
        return @as(usize, scope_idx) < _.regions.items.len && _.regions.items[@as(usize, scope_idx)].range.contains(offset);
    }

    fn rangeOfFunction(tree: *const Tree, function: FnId): TextSpan {
        if (sc := _.scopeOf(tree.hir.fns[function.idx()].anchor)) return _.regions.items[@as(usize, sc)].range;
        return TextSpan.empty();
    }

    fn pacesOf(tree: *const Tree, value: *const ValueView, start_at: u32): Paces {
        let at = start_at;
        let made_at: u32? = null;
        switch (value.source) {
            .Made e => { made_at = tree.hir.exprs[e.idx()].pos; },
            .Argument f => { made_at = tree.hir.fns[f.idx()].anchor; },
            else => {},
        }
        const is_unknown_src = switch (value.source) { .Unknown => true, else => false };
        const once: Pace = if (value.may_come_back || is_unknown_src) .Unknown else .Once;
        let without_loops: Pace = .Unknown;
        let repeats = false;
        let repeats_for_sure = false;
        let repeats_around_function = false;
        let is_among_calls = false;
        let is_renewed = false;
        let has_left_function = false;

        let step: usize = 0;
        while (step < MAX_CALLERS_FOLLOWED) : (step += 1) {
            without_loops = once;
            let followed_caller = false;
            let cur = _.scopeOf(at);
            while (index := cur) {
                const region = _.regions.items[@as(usize, index)];
                if (m := made_at) {
                    if (_.isInScope(m, index)) {
                        is_renewed = is_renewed || region.may_be_in_loop;
                        break;
                    }
                }
                const renews = containsU32(value.loops, index);
                if (region.kind != .Loop) has_left_function = true;
                if (region.kind == .FunctionRunInPlace) {
                    // transparent
                } else if (region.kind == .Function) {
                    if (renews || value.depends_on_this) {
                        without_loops = .Unknown;
                        break;
                    } else if (call := region.only_call) {
                        at = call.at;
                        without_loops = .Unknown;
                        followed_caller = true;
                        break;
                    } else {
                        without_loops = .EachCall;
                        break;
                    }
                } else if (renews) {
                    is_renewed = true;
                } else {
                    repeats = true;
                    repeats_for_sure = repeats_for_sure || is_renewed;
                    repeats_around_function = repeats_around_function || has_left_function;
                    is_among_calls = is_among_calls || region.may_run_other_code;
                }
                cur = region.parent;
            }
            if (!followed_caller) break;
        }

        const each_pass: Pace = if (is_among_calls) .EachPassAmongCalls else .EachPass;
        let raw_in_loop: Pace = without_loops;
        if (repeats) raw_in_loop = if (repeats_for_sure || !is_renewed) each_pass else .Unknown;
        const raw_out: Pace = if (repeats_around_function) each_pass else without_loops;
        return Paces{
            in_loop: if (value.changes_out_of_sight && raw_in_loop != .Once) .Unknown else raw_in_loop,
            out_of_loops: if (value.changes_out_of_sight && raw_out != .Once) .Unknown else raw_out,
            steps_through_again: repeats_for_sure,
        };
    }

    fn buildReading(tree: *const Tree, reported_at: u32, object: *const ValueView, path: u64): Reading {
        let source = TextSpan.empty();
        let source_kind: SourceKind = .Unknown;
        switch (object.source) {
            .None, .Unknown => {},
            .Import => { source_kind = .Import; },
            .Made e => {
                source = tree.range(e);
                const tag = tree.kind(e);
                if (tag == .Object) { source_kind = .ObjectLiteral; } else if (tag == .Call && returnsData(tree, tree.hir.exprs[e.idx()].call_id)) { source_kind = .Data; } else if (tag == .Dot && isSettingOfProcess(tree, e)) { source_kind = .Data; } else { source_kind = .Expression; }
            },
            .Global e => {
                source = tree.range(e);
                const tag = tree.kind(e);
                if (tag == .Object) { source_kind = .ObjectLiteral; } else if (tag == .Call && returnsData(tree, tree.hir.exprs[e.idx()].call_id)) { source_kind = .Data; } else if (tag == .Dot && isSettingOfProcess(tree, e)) { source_kind = .Data; } else { source_kind = .Global; }
            },
            .Argument f => {
                source = _.rangeOfFunction(tree, f);
                source_kind = if (tree.isHandedOn(f)) .ArgumentOfCallback else .Argument;
            },
        }
        let in_cb: InCallback? = null;
        if (cb := object.callback) {
            const arg_view = ValueView{
                source: ValueSource{ .Argument = cb.function }, loops: object.loops, fields: object.fields,
                changes_out_of_sight: object.changes_out_of_sight, may_come_back: cb.may_come_back,
                depends_on_this: false, callback: object.callback, new_list: object.new_list,
            };
            in_cb = InCallback{ call_at: cb.call_at, paces: _.pacesOf(tree, &arg_view, reported_at) };
        }
        let in_nl: InNewList? = null;
        if (nl := object.new_list) {
            const part_view = ValueView{
                source: ValueSource{ .Made = nl.call }, loops: object.loops, fields: object.fields,
                changes_out_of_sight: object.changes_out_of_sight, may_come_back: nl.may_come_back,
                depends_on_this: false, callback: object.callback, new_list: object.new_list,
            };
            in_nl = InNewList{ call_range: tree.range(nl.call), paces: _.pacesOf(tree, &part_view, reported_at) };
        }
        return Reading{
            reported_at: reported_at, source: source, source_kind: source_kind,
            paces: _.pacesOf(tree, object, reported_at), in_callback: in_cb, in_new_list: in_nl, path: path,
        };
    }

    fn addEffectsOfCalls(*_, allocator: std.mem.Allocator, tree: *const Tree)! {
        let i: u32 = 0;
        while (@as(usize, i) < tree.hir.exprs.len) : (i += 1) {
            const eid = ExprId{ raw: i };
            if (tree.kind(eid) == .Call) {
                const site = tree.hir.exprs[eid.idx()].call_id;
                if (returnsData(tree, site)) {
                    const cnode = tree.hir.exprs[tree.callee(site).idx()];
                    _.makers_of_data.append(if (cnode.tag == .Dot) cnode.name_pos else cnode.pos)?;
                }
            }
            if (!mayRunOtherCode(tree, eid)) continue;
            let next = _.innermostRegionAt(tree.hir.exprs[eid.idx()].pos);
            while (idx := next) {
                if (_.regions.items[@as(usize, idx)].may_run_other_code) break;
                _.regions.items[@as(usize, idx)].may_run_other_code = true;
                next = _.regions.items[@as(usize, idx)].parent;
            }
        }
        if (_.makers_of_data.items.len > 1) {
            let offsets = std.array_list.Managed(u32).init(allocator);
            defer offsets.deinit();
            offsets.appendSlice(_.makers_of_data.items)?;
            let b = blocks.sortByOffset(u32, allocator, _.makers_of_data.items, offsets.items)?;
            b.~init();
        }
    }

    /// At the call of a function whose result only the caller has.
    fn makesData(offset: u32): bool {
        let lo: usize = 0;
        let hi: usize = _.makers_of_data.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.makers_of_data.items[mid] < offset) { lo = mid + 1; } else if (_.makers_of_data.items[mid] > offset) { hi = mid; } else { return true; }
        }
        return false;
    }

    fn recordReading(*_, reading: Reading, fields: []const Atom)! {
        let keep_relied = reading.paces.takeValueForUnchanged();
        if (cb := reading.in_callback) { if (cb.paces.takeValueForUnchanged()) keep_relied = true; }
        if (nl := reading.in_new_list) { if (nl.paces.takeValueForUnchanged()) keep_relied = true; }
        if (keep_relied) {
            for (name of fields) _.fields_relied_on.append(ReliedField{ reported_at: reading.reported_at, name: name })?;
        }
        if (!reading.paces.eql(Paces.unknown()) || reading.source_kind != .Unknown || reading.in_callback != null || reading.in_new_list != null) {
            _.readings.append(reading)?;
        }
    }

    fn finalizeReadings(*_, allocator: std.mem.Allocator)! {
        let offsets = std.array_list.Managed(u32).init(allocator);
        defer offsets.deinit();
        for (r of _.readings.items) offsets.append(r.reported_at)?;
        _.readings_by_offset.~init();
        _.readings_by_offset = blocks.sortByOffset(Reading, allocator, _.readings.items, offsets.items)?;
    }

    fn distrustFields(*_, changed: *const std.AutoHashMap(u32, void)) {
        for (rf of _.fields_relied_on.items) {
            if (!changed.contains(rf.name.raw)) continue;
            const rng = _.readings_by_offset.around(rf.reported_at);
            let idx = rng.start;
            while (idx < rng.end) : (idx += 1) {
                if (_.readings.items[idx].reported_at != rf.reported_at) continue;
                _.readings.items[idx].paces = Paces.unknown();
                if (cb := _.readings.items[idx].in_callback) {
                    _.readings.items[idx].in_callback = InCallback{ call_at: cb.call_at, paces: Paces.unknown() };
                }
                if (nl := _.readings.items[idx].in_new_list) {
                    _.readings.items[idx].in_new_list = InNewList{ call_range: nl.call_range, paces: Paces.unknown() };
                }
            }
        }
        _.fields_relied_on.clearRetainingCapacity();
    }

    fn findReadingAt(offset: u32): Reading? {
        const rng = _.readings_by_offset.around(offset);
        let idx = rng.start;
        while (idx < rng.end) : (idx += 1) {
            if (_.readings.items[idx].reported_at == offset) return _.readings.items[idx];
        }
        return null;
    }

    fn readingAt(offset: u32): Reading? {
        if (r := _.findReadingAt(offset)) return r;
        if (reg_idx := _.innermostRegionAt(offset)) {
            const reg = _.regions.items[@as(usize, reg_idx)];
            if (reg.kind == .LoopHead) return _.findReadingAt(reg.range.start);
        }
        return null;
    }

    fn shareOf(place: u32, reading: *const Reading): Share {
        const ents = entriesSliceFor(_.entries.items, reading.source);
        let value_count: usize = 0;
        let matched: EntryItem? = null;
        for (e of ents) {
            const is_mapped = switch (e.kind) { .MappedList => true, else => false };
            if (!is_mapped) value_count += 1;
            if (matched == null && e.value.contains(place)) matched = e;
        }
        if (entry := matched) {
            switch (entry.kind) {
                .MappedList ml => return if (ml.copies) Share{ .OnlyTheList = ml.call_at } else Share{ .All = {} },
                else => {
                    if (value_count == 1) return Share{ .All = {} };
                    return if (entry.is_repeated) Share{ .ManyAmongOthers = {} } else Share{ .OneAmongOthers = {} };
                },
            }
        }
        if (value_count == 0 && reading.source.contains(place)) return Share{ .All = {} };
        return Share{ .Unknown = {} };
    }

    /// The code puts values into the source.
    fn fillsSourceOf(reading: *const Reading): bool {
        for (e of entriesSliceFor(_.entries.items, reading.source)) {
            const is_mapped = switch (e.kind) { .MappedList => true, else => false };
            if (!is_mapped) return true;
        }
        return false;
    }

    fn seesObjectLiterals(reading: *const Reading): bool {
        if (reading.source_kind == .ObjectLiteral) return true;
        const ents = entriesSliceFor(_.entries.items, reading.source);
        if (ents.len == 0) return false;
        for (e of ents) {
            const is_obj = switch (e.kind) { .ObjectLiteral => true, else => false };
            if (!is_obj) return false;
        }
        return true;
    }
}
