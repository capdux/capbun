// Source: bun-v1.5.0 src/aot/report/outline/values.rs | Eco: decouple

import blocks from "../blocks.cp";
import tree_mod from "./tree.cp";
import calls_mod from "./calls.cp";
import readings_mod from "./readings.cp";

pub const TextSpan = tree_mod.TextSpan;
pub const ExprId = tree_mod.ExprId;
pub const StmtId = tree_mod.StmtId;
pub const CallId = tree_mod.CallId;
pub const FnId = tree_mod.FnId;
pub const PatId = tree_mod.PatId;
pub const VarDeclId = tree_mod.VarDeclId;
pub const SymbolId = tree_mod.SymbolId;
pub const Atom = tree_mod.Atom;
pub const Node = tree_mod.Node;
pub const Way = tree_mod.Way;
pub const Tree = tree_mod.Tree;
pub const NONE_ID = tree_mod.NONE_ID;
pub const OutlineReadings = readings_mod.OutlineReadings;
pub const CallAnalysisCtx = calls_mod.CallAnalysisCtx;

pub const MAX_DEPTH: u32 = 24;
pub const MAX_STEPS_FOR_EXPRESSION: usize = 64;
pub const MAX_DEFINITIONS: usize = 16;
pub const MAX_USES_LOOKED_AT: usize = 256;
pub const ELEMENT: u64 = std.math.maxInt(u64);

pub const METHODS_THAT_ADD: [4][]const u8 = [ "add", "push", "set", "unshift" ];
pub const METHODS_THAT_REARRANGE: [8][]const u8 = [ "clear", "delete", "fill", "pop", "reverse", "shift", "sort", "splice" ];
pub const METHODS_THAT_KEEP_ELEMENTS: [6][]const u8 = [ "entries", "filter", "slice", "toReversed", "toSorted", "values" ];
pub const METHODS_THAT_ONLY_READ: [10][]const u8 = [
    "at", "concat", "get", "has", "hasOwnProperty", "includes", "indexOf", "join", "keys", "lastIndexOf",
];

fn strInList(list: []const []const u8, target: []const u8): bool {
    for (s of list) { if (std.mem.eql(u8, s, target)) return true; }
    return false;
}

/// A value that is put into a list, a map or an object.
pub struct Entry { holder_start: u32, holder_end: u32, value: TextSpan, kind: EntryKind, is_repeated: bool }
pub struct MappedListEntry { call_at: u32, copies: bool }

pub union(enum) EntryKind {
    ObjectLiteral,
    /// The result of `new` or of a conversion.
    Copy,
    Other,
    /// Not an entry, but the list whose `map()` has made the holder.
    MappedList: MappedListEntry,
    fn isOther(): bool { return switch (_) { .Other => true, else => false }; }
    fn isMapped(): bool { return switch (_) { .MappedList => true, else => false }; }
}

struct EntryEndSortCtx {}
fn entryEndLess(_ctx: EntryEndSortCtx, a: Entry, b: Entry): bool { return a.holder_end < b.holder_end; }

pub fn sortEntries(allocator: std.mem.Allocator, entries: []Entry)! {
    if (entries.len <= 1) return;
    let starts = std.array_list.Managed(u32).init(allocator);
    defer starts.deinit();
    for (e of entries) starts.append(e.holder_start)?;
    let b = blocks.sortByOffset(Entry, allocator, entries, starts.items)?;
    b.~init();
    let i: usize = 0;
    while (i < entries.len) {
        let j = i + 1;
        while (j < entries.len && entries[j].holder_start == entries[i].holder_start) : (j += 1) {}
        if (j - i > 1) {
            let sorted = true;
            let k = i + 1;
            while (k < j) : (k += 1) {
                if (entries[k - 1].holder_end > entries[k].holder_end) { sorted = false; break; }
            }
            if (!sorted) std.sort.pdq(Entry, entries[i..j], EntryEndSortCtx{}, entryEndLess);
        }
        i = j;
    }
}

pub fn entriesOf(entries: []const Entry, holder: TextSpan): []const Entry {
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

pub union(enum) Source {
    None,
    Unknown,
    Made: ExprId,
    Global: ExprId,
    Import,
    Argument: FnId,
    fn eql(other: Source): bool {
        return switch (_) {
            .None => switch (other) { .None => true, else => false },
            .Unknown => switch (other) { .Unknown => true, else => false },
            .Made a => switch (other) { .Made b => a.eql(b), else => false },
            .Global a => switch (other) { .Global b => a.eql(b), else => false },
            .Import => switch (other) { .Import => true, else => false },
            .Argument a => switch (other) { .Argument b => a.eql(b), else => false },
        };
    }
    fn isNone(): bool { return switch (_) { .None => true, else => false }; }
}

pub enum Depth: u8 {
    Outermost = 0, Inside = 1, InField = 2,
    fn maxWith(other: Depth): Depth { return if (@intFromEnum(_) >= @intFromEnum(other)) _ else other; }
}

pub struct Callback { function: FnId, call_at: u32, may_come_back: bool }
pub struct NewList { call: ExprId, may_come_back: bool }

pub struct Value {
    source: Source,
    path: u64,
    depth_in_source: Depth,
    loops: std.array_list.Managed(u32),
    loops_that_touch: std.array_list.Managed(u32),
    fields: std.array_list.Managed(Atom),
    changes_out_of_sight: bool,
    is_touched_out_of_sight: bool,
    may_come_back: bool,
    depends_on_this: bool,
    callback: Callback?,
    new_list: NewList?,

    static fn initDefault(allocator: std.mem.Allocator): Value {
        return Value{
            source: Source{ .None = {} }, path: 0, depth_in_source: .Inside,
            loops: std.array_list.Managed(u32).init(allocator),
            loops_that_touch: std.array_list.Managed(u32).init(allocator),
            fields: std.array_list.Managed(Atom).init(allocator),
            changes_out_of_sight: false, is_touched_out_of_sight: false,
            may_come_back: false, depends_on_this: false, callback: null, new_list: null,
        };
    }
    static fn from(allocator: std.mem.Allocator, source: Source, path: u64): Value {
        let v = Value.initDefault(allocator);
        v.source = source;
        v.path = path;
        v.depth_in_source = .Outermost;
        return move v;
    }
    static fn unknown(allocator: std.mem.Allocator): Value {
        let v = Value.from(allocator, Source{ .Unknown = {} }, 0);
        v.changes_out_of_sight = true;
        v.may_come_back = true;
        return move v;
    }
    fn clone(allocator: std.mem.Allocator): Value! {
        let loops = std.array_list.Managed(u32).init(allocator);
        errdefer loops.deinit();
        loops.appendSlice(_.loops.items)?;
        let ltt = std.array_list.Managed(u32).init(allocator);
        errdefer ltt.deinit();
        ltt.appendSlice(_.loops_that_touch.items)?;
        let flds = std.array_list.Managed(Atom).init(allocator);
        errdefer flds.deinit();
        flds.appendSlice(_.fields.items)?;
        return Value{
            source: _.source, path: _.path, depth_in_source: _.depth_in_source,
            loops: move loops, loops_that_touch: move ltt, fields: move flds,
            changes_out_of_sight: _.changes_out_of_sight, is_touched_out_of_sight: _.is_touched_out_of_sight,
            may_come_back: _.may_come_back, depends_on_this: _.depends_on_this,
            callback: _.callback, new_list: _.new_list,
        };
    }
    ~init() { _.loops.deinit(); _.loops_that_touch.deinit(); _.fields.deinit(); }

    fn asArgumentOf(allocator: std.mem.Allocator, cb: Callback): Value! {
        let v = _.clone(allocator)?;
        v.source = Source{ .Argument = cb.function };
        v.may_come_back = cb.may_come_back;
        v.depends_on_this = false;
        return move v;
    }
    fn asPartOf(allocator: std.mem.Allocator, list: NewList): Value! {
        let v = _.clone(allocator)?;
        v.source = Source{ .Made = list.call };
        v.may_come_back = list.may_come_back;
        v.depends_on_this = false;
        return move v;
    }
    fn varyWith(*_, other: *const Value)! {
        if (nl := _.new_list) _.new_list = NewList{ call: nl.call, may_come_back: nl.may_come_back || other.may_come_back };
        const other_mcb = if (ocb := other.callback) ocb.may_come_back else other.may_come_back;
        if (cb := _.callback) {
            _.callback = Callback{ function: cb.function, call_at: cb.call_at, may_come_back: cb.may_come_back || other_mcb };
        } else {
            _.callback = other.callback;
        }
        addAllU32(*_.loops, other.loops.items)?;
        addAllAtom(*_.fields, other.fields.items)?;
        _.changes_out_of_sight = _.changes_out_of_sight || other.changes_out_of_sight;
        _.may_come_back = _.may_come_back || other.may_come_back;
        _.depends_on_this = _.depends_on_this || other.depends_on_this;
    }
    fn stepInPlace(*_, step_val: u64)! {
        _.path = (std.math.rotl(u64, _.path, 26) ^ step_val) *% 0x9E37_79B9_7F4A_7C15;
        _.depth_in_source = _.depth_in_source.maxWith(.Inside);
        addAllU32(*_.loops, _.loops_that_touch.items)?;
        _.changes_out_of_sight = _.changes_out_of_sight || _.is_touched_out_of_sight;
    }
    fn fieldInPlace(*_, name: Atom)! {
        _.fields.append(name)?;
        _.depth_in_source = .InField;
        _.stepInPlace(@as(u64, name.raw))?;
    }
    fn elementInPlace(*_, scope_idx: u32?)! {
        if (sc := scope_idx) _.loops.append(sc)?;
        _.stepInPlace(ELEMENT)?;
    }
    fn intoKeyInPlace(*_) {
        const is_data = !_.source.isNone();
        _.may_come_back = _.may_come_back || is_data;
        if (cb := _.callback) _.callback = Callback{ function: cb.function, call_at: cb.call_at, may_come_back: cb.may_come_back || is_data };
        _.source = Source{ .None = {} };
        _.new_list = null;
    }
}

fn addAllU32(to: *std.array_list.Managed(u32), items: []const u32)! {
    for (item of items) {
        let found = false;
        for (existing of to.items) { if (existing == item) { found = true; break; } }
        if (!found) to.append(item)?;
    }
}

fn addAllAtom(to: *std.array_list.Managed(Atom), items: []const Atom)! {
    for (item of items) {
        let found = false;
        for (existing of to.items) { if (existing.eql(item)) { found = true; break; } }
        if (!found) to.append(item)?;
    }
}

pub enum DefinitionTag: u8 { Declaration, Assignment, LoopHead }
pub struct Definition { tag: DefinitionTag, id: u32 }
pub struct VarKey { symbol: u32, def_tag: DefinitionTag, def_id: u32, reach_end: u32 }
pub struct HolderKey { expr: u32, symbol: u32 }
pub enum BindingKind: u8 { Import, Const, Let, Var, Parameter, Class, Other }
pub enum StoreKind: u8 { Assign, ForIn, ForOf, Update, CompoundAddSub, Other }
pub struct SymbolStore { kind: StoreKind, target: ExprId }
pub enum PropKind: u8 { Init, Shorthand, Spread, Getter, Setter, Method }
pub struct PropNode { kind: PropKind, key_is_name: bool, key_atom: Atom, value: ExprId, pos: u32 }
pub struct PatPropNode { key_is_name: bool, key_atom: Atom, is_rest: bool, pos: u32 }
pub struct VarDeclFull { init_expr: ExprId, ty_id: u32, pat: PatId }
pub struct ParamFull { pos: u32, pat: PatId, ty_id: u32, is_rest: bool, is_param_prop: bool, fn_id: FnId, index_in_fn: usize }
pub struct DeclEntry { is_var_param_req: bool, pat: PatId }
pub struct SymbolTraceMeta { kind: BindingKind, visible_to_eval: bool, decls_start: u32, decls_len: u32, stores_start: u32, stores_len: u32 }
pub struct LoopsBetweenResult {
    loops: std.array_list.Managed(u32),
    in_other_function: bool,
    ~init() { _.loops.deinit(); }
}
pub struct DefReach { definition: Definition, reach: TextSpan }
pub struct AssignPair { assign_expr: ExprId, value: ExprId }

pub struct TracerMeta {
    call_ctx: *const CallAnalysisCtx,
    symbol_meta: []const SymbolTraceMeta,
    decls: []const DeclEntry,
    stores: []const SymbolStore,
    props: []const PropNode,
    pat_props: []const PatPropNode,
    pat_pos: []const u32,
    var_decls: []const VarDeclFull,
    params: []const ParamFull,
    for_head_stmts: []const bool,
    stmt_for_left: []const StmtId,
}

pub struct Tracer {
    allocator: std.mem.Allocator,
    tree: *const Tree,
    outline: *const OutlineReadings,
    meta: *const TracerMeta,
    variables: std.AutoHashMap(VarKey, Value),
    only_value_of_symbol: std.array_list.Managed(u32),
    only_values: std.array_list.Managed(Value),
    in_progress: std.array_list.Managed(SymbolId),
    values_of_properties: std.AutoHashMap(u32, Value),
    steps_left: usize,
    entries: std.array_list.Managed(Entry),
    names_of_holders: std.AutoHashMap(HolderKey, void),

    static fn init(allocator: std.mem.Allocator, tree: *const Tree, outline: *const OutlineReadings, meta: *const TracerMeta): Tracer! {
        let only_sym = std.array_list.Managed(u32).init(allocator);
        errdefer only_sym.deinit();
        only_sym.appendNTimes(NONE_ID, tree.bound.symbols.len)?;
        return Tracer{
            allocator: allocator, tree: tree, outline: outline, meta: meta,
            variables: std.AutoHashMap(VarKey, Value).init(allocator),
            only_value_of_symbol: move only_sym,
            only_values: std.array_list.Managed(Value).init(allocator),
            in_progress: std.array_list.Managed(SymbolId).init(allocator),
            values_of_properties: std.AutoHashMap(u32, Value).init(allocator),
            steps_left: tree.hir.exprs.len * MAX_STEPS_FOR_EXPRESSION,
            entries: std.array_list.Managed(Entry).init(allocator),
            names_of_holders: std.AutoHashMap(HolderKey, void).init(allocator),
        };
    }

    ~init() {
        let vit = _.variables.valueIterator();
        while (v := vit.next()) v.~init();
        _.variables.deinit();
        _.only_value_of_symbol.deinit();
        for (*v of _.only_values.items) v.~init();
        _.only_values.deinit();
        _.in_progress.deinit();
        let pit = _.values_of_properties.valueIterator();
        while (v := pit.next()) v.~init();
        _.values_of_properties.deinit();
        _.entries.deinit();
        _.names_of_holders.deinit();
    }

    fn functionOf(offset: u32): u32? {
        let cur = _.outline.scopeOf(offset);
        while (idx := cur) {
            const reg = _.outline.regions.items[@as(usize, idx)];
            if (reg.kind == .Function || reg.kind == .FunctionRunInPlace || reg.kind == .FunctionRunPerElement) return idx;
            cur = reg.parent;
        }
        return null;
    }

    /// The loops around `offset` that `other` isn't in, and whether there is a function in between.
    fn loopsBetween(offset: u32, other: u32?): LoopsBetweenResult! {
        let loops = std.array_list.Managed(u32).init(_.allocator);
        errdefer loops.deinit();
        let in_other_fn = false;
        let cur = _.outline.scopeOf(offset);
        while (idx := cur) {
            if (o := other) { if (_.outline.isInScope(o, idx)) break; }
            const reg = _.outline.regions.items[@as(usize, idx)];
            if (reg.kind == .Function) { in_other_fn = true; break; }
            if (reg.kind != .FunctionRunInPlace) loops.append(idx)?;
            cur = reg.parent;
        }
        return LoopsBetweenResult{ loops: move loops, in_other_function: in_other_fn };
    }

    fn madeBy(expression: ExprId): Value! {
        const at = _.tree.hir.exprs[expression.idx()].pos;
        let value = Value.from(_.allocator, Source{ .Made = expression }, @as(u64, at));
        errdefer value.~init();
        let lb = _.loopsBetween(at, null)?;
        defer lb.~init();
        value.loops.appendSlice(lb.loops.items)?;
        if (f := _.functionOf(at)) value.loops.append(f)?;
        return move value;
    }

    fn isEmptyOrConstant(expression: ExprId): bool {
        const node = _.tree.hir.exprs[_.tree.hir.skipTypeAssertions(expression).idx()];
        if (node.tag == .Array || node.tag == .Object) return node.list_len == 0;
        if (node.tag == .Null || node.tag == .Number || node.tag == .String || node.tag == .True || node.tag == .False) return true;
        return std.mem.eql(u8, _.tree.global(expression), "undefined");
    }

    fn trace(*_, expression: ExprId, depth: u32): Value! {
        if (depth > MAX_DEPTH || _.steps_left == 0) return Value.unknown(_.allocator);
        _.steps_left -= 1;
        const expr = _.tree.hir.skipTypeAssertions(expression);
        const next_depth = depth + 1;
        const node = _.tree.hir.exprs[expr.idx()];
        switch (node.tag) {
            .Ident => {
                if (sym := _.tree.symbolOf(expr)) return _.variable(sym, expr, next_depth);
                return Value.from(_.allocator, Source{ .Global = expr }, @as(u64, node.atom.raw));
            },
            .This => {
                let v = Value.from(_.allocator, Source{ .Unknown = {} }, ELEMENT);
                v.depends_on_this = true;
                return move v;
            },
            .Null, .True, .False, .Number, .String, .BigInt => return Value.initDefault(_.allocator),
            .Array, .Object => {
                _.addWrittenEntries(expr, next_depth)?;
                return _.madeBy(expr);
            },
            .Await => return _.trace(node.inner_expr, next_depth),
            .Assign => return if (!node.has_assign_op) _.trace(node.inner_expr, next_depth) else _.madeBy(expr),
            .Dot, .Index => return _.member(expr, next_depth),
            .Call => return _.result(expr, node.call_id, next_depth),
            .Unary => {
                let v = _.trace(node.inner_expr, next_depth)?;
                v.intoKeyInPlace();
                return move v;
            },
            .Binary => {
                if ((node.bin_op == .Nullish || node.bin_op == .Or) && _.isEmptyOrConstant(node.index_expr)) {
                    return _.trace(node.obj, next_depth);
                }
                if (node.bin_op == .And || node.bin_op == .Comma || node.bin_op == .Nullish || node.bin_op == .Or) {
                    return _.madeBy(expr);
                }
                let val = _.trace(node.obj, next_depth)?;
                errdefer val.~init();
                val.intoKeyInPlace();
                let rhs = _.trace(node.index_expr, next_depth)?;
                defer rhs.~init();
                rhs.intoKeyInPlace();
                val.varyWith(&rhs)?;
                if (node.bin_op != .Add && node.bin_op != .Mul && node.bin_op != .Sub) val.may_come_back = true;
                return move val;
            },
            else => return _.madeBy(expr),
        }
    }

    fn member(*_, mem_expr: ExprId, depth: u32): Value! {
        const node = _.tree.hir.exprs[mem_expr.idx()];
        let object = ExprId.none();
        let name = Atom.none();
        if (node.tag == .Dot) {
            object = node.obj;
            name = node.atom;
        } else if (node.tag == .Index) {
            const idx_node = _.tree.hir.exprs[node.index_expr.idx()];
            if (idx_node.tag == .String) {
                object = node.obj;
                name = idx_node.atom;
            } else {
                return _.element(node.obj, node.index_expr, depth);
            }
        } else {
            return Value.unknown(_.allocator);
        }
        const chain = Source{ .Global = _.tree.hir.skipTypeAssertions(object) };
        let obj_val = _.trace(object, depth)?;
        errdefer obj_val.~init();
        if (written := _.valueOfProperty(&obj_val, name)) {
            let val = _.traceProperty(written, depth)?;
            errdefer val.~init();
            val.fields.append(name)?;
            addAllU32(*val.loops, obj_val.loops_that_touch.items)?;
            obj_val.~init();
            return move val;
        }
        obj_val.fieldInPlace(name)?;
        if (obj_val.source.eql(chain)) obj_val.source = Source{ .Global = mem_expr };
        return move obj_val;
    }

    fn traceProperty(*_, written: ExprId, depth: u32): Value! {
        if (known := _.values_of_properties.get(written.raw)) return known.clone(_.allocator);
        let val = _.trace(written, depth)?;
        errdefer val.~init();
        let copy = val.clone(_.allocator)?;
        errdefer copy.~init();
        _.values_of_properties.put(written.raw, move copy)?;
        return move val;
    }

    fn valueOfProperty(object: *const Value, name: Atom): ExprId? {
        if (object.depth_in_source != .Outermost) return null;
        const literal = switch (object.source) { .Made e => e, else => return null };
        const node = _.tree.hir.exprs[literal.idx()];
        if (node.tag != .Object) return null;
        const ps = @as(usize, node.list_start);
        let idx = ps + @as(usize, node.list_len);
        while (idx > ps) {
            idx -= 1;
            const p = _.meta.props[idx];
            if ((p.key_is_name && p.key_atom.eql(name)) || p.kind == .Spread) {
                return if (p.kind == .Init || p.kind == .Shorthand) p.value else null;
            }
        }
        return null;
    }

    fn element(*_, list: ExprId, key: ExprId, depth: u32): Value! {
        let val = _.trace(list, depth)?;
        errdefer val.~init();
        val.stepInPlace(ELEMENT)?;
        let kval = _.trace(key, depth)?;
        defer kval.~init();
        kval.intoKeyInPlace();
        val.varyWith(&kval)?;
        return move val;
    }

    fn result(*_, call: ExprId, site: CallId, depth: u32): Value! {
        const m_opt = _.tree.namedMember(_.tree.callee(site));
        if (m_opt == null) return _.madeBy(call);
        const m = m_opt.?;
        const g = _.tree.global(m.object);
        const arg0 = _.tree.argument(site, 0);
        if (_.tree.hir.calls[site.idx()].args_len == 1 && arg0 != null) {
            const is_ov = std.mem.eql(u8, g, "Object") && (std.mem.eql(u8, m.name, "entries") || std.mem.eql(u8, m.name, "values"));
            const is_af = std.mem.eql(u8, g, "Array") && std.mem.eql(u8, m.name, "from");
            if (is_ov || is_af) {
                let val = _.trace(arg0.?, depth)?;
                _.putInNewList(*val, call);
                return move val;
            }
        }
        if (g.len == 0) {
            if (std.mem.eql(u8, m.name, "at") && arg0 != null) return _.element(m.object, arg0.?, depth);
            if (std.mem.eql(u8, m.name, "get") && arg0 != null && _.isMap(m.object, depth)?) return _.element(m.object, arg0.?, depth);
            if ((std.mem.eql(u8, m.name, "pop") || std.mem.eql(u8, m.name, "shift")) && arg0 == null) {
                let val = _.trace(m.object, depth)?;
                errdefer val.~init();
                val.stepInPlace(ELEMENT)?;
                let made = _.madeBy(call)?;
                defer made.~init();
                val.varyWith(&made)?;
                return move val;
            }
            if (std.mem.eql(u8, m.name, "map") && arg0 != null) {
                const hk = HolderKey{ expr: call.raw, symbol: NONE_ID };
                if (!_.names_of_holders.contains(hk)) {
                    _.names_of_holders.put(hk, {})?;
                    _.addMappedEntries(call, site, m.object, arg0.?, depth)?;
                }
                return _.madeBy(call);
            }
            if (strInList(&METHODS_THAT_KEEP_ELEMENTS, m.name)) {
                let val = _.trace(m.object, depth)?;
                errdefer val.~init();
                for (arg of _.tree.hir.callArgs(site)) {
                    if (_.tree.kind(arg) != .Fn) {
                        let aval = _.trace(arg, depth)?;
                        defer aval.~init();
                        addAllU32(*val.loops, aval.loops.items)?;
                    }
                }
                _.putInNewList(*val, call);
                return move val;
            }
        }
        return _.madeBy(call);
    }

    fn putInNewList(val: *Value, call: ExprId) {
        let replace = true;
        if (nl := val.new_list) replace = _.tree.range(call).contains(_.tree.hir.exprs[nl.call.idx()].pos);
        if (replace) val.new_list = NewList{ call: call, may_come_back: false };
    }

    fn isMap(*_, object: ExprId, depth: u32): bool! {
        let val = _.trace(object, depth)?;
        defer val.~init();
        if (val.depth_in_source != .Outermost) return false;
        const made = switch (val.source) { .Made e => e, else => return false };
        const node = _.tree.hir.exprs[made.idx()];
        if (node.tag != .New) return false;
        const g = _.tree.global(_.tree.callee(node.call_id));
        return std.mem.eql(u8, g, "Map") || std.mem.eql(u8, g, "WeakMap");
    }

    fn targetOf(def: Definition): Node? {
        if (def.tag == .Assignment) return Node{ .Expr = ExprId{ raw: def.id } };
        if (def.tag == .LoopHead) return Node{ .Stmt = StmtId{ raw: def.id } };
        const root = _.tree.rootOfPattern(PatId{ raw: def.id });
        if (root.tag == .Var && @as(usize, root.id) < _.tree.bound.var_stmt.len) {
            if (st := _.tree.bound.var_stmt[@as(usize, root.id)].some()) return Node{ .Stmt = st };
        }
        return null;
    }

    /// The code from the definition to the end of the first node that holds both, if there's no way around the definition.
    fn reachOf(def: Definition, at: u32): TextSpan? {
        const target = _.targetOf(def);
        if (target == null) return TextSpan{ start: 0, end: std.math.maxInt(u32) };
        let node = target.?;
        const start = _.tree.rangeOfNode(node).start;
        while (true) {
            const rng = _.tree.rangeOfNode(node);
            if (rng.contains(at)) return TextSpan{ start: start, end: rng.end };
            if (step := _.tree.above(node)) {
                if (step.way.eql(Way{ .Always = {} })) { node = step.node; continue; }
                if (step.way.eql(Way{ .Repeatedly = {} })) {
                    let is_head = false;
                    switch (node) {
                        .Expr below => switch (step.node) {
                            .Stmt st => {
                                const snode = _.tree.hir.stmts[st.idx()];
                                if ((snode.tag == .While || snode.tag == .For) && snode.expr.eql(below)) is_head = true;
                            },
                            .Expr => {},
                        },
                        .Stmt below => {
                            if (below.idx() < _.meta.for_head_stmts.len && _.meta.for_head_stmts[below.idx()]) is_head = true;
                        },
                    }
                    if (is_head) {
                        const arng = _.tree.rangeOfNode(step.node);
                        return if (arng.contains(at)) TextSpan{ start: start, end: arng.end } else null;
                    }
                }
                const branch = _.tree.rangeOfBranch(step.node, node);
                return if (branch.contains(at)) TextSpan{ start: start, end: branch.end } else null;
            }
            if (!_.tree.isAtTop(node)) return null;
            if (func := _.functionOf(start)) { if (!_.outline.isInScope(at, func)) return null; }
            return TextSpan{ start: start, end: std.math.maxInt(u32) };
        }
    }

    fn startsWith(expression: ExprId, symbol: SymbolId): bool {
        let cur = expression;
        while (true) {
            cur = _.tree.hir.skipTypeAssertions(cur);
            const node = _.tree.hir.exprs[cur.idx()];
            if (node.tag == .Dot) { cur = node.obj; } else if (node.tag == .Binary && (node.bin_op == .Add || node.bin_op == .Sub)) { cur = node.obj; } else {
                const sym = _.tree.symbolOf(cur);
                return sym != null && sym.?.eql(symbol);
            }
        }
    }

    fn assignmentTo(target: ExprId): AssignPair? {
        const u = _.tree.userOf(target);
        if (user := u.user) {
            const node = _.tree.hir.exprs[user.idx()];
            if (node.tag == .Assign && node.obj.eql(u.outer)) return AssignPair{ assign_expr: user, value: node.inner_expr };
        }
        return null;
    }

    fn loopThatStoresTo(target: ExprId): StmtId? {
        const p = _.tree.bound.parentOfExpr(target);
        if (p.tag != .Stmt || p.id == NONE_ID) return null;
        const p2 = _.tree.bound.parentOfStmt(StmtId{ raw: p.id });
        return if (p2.tag == .Stmt && p2.id != NONE_ID) StmtId{ raw: p2.id } else null;
    }

    fn definitionAt(symbol: SymbolId, decls: []const DeclEntry, stores: []const SymbolStore, at: u32): DefReach? {
        if (decls.len + stores.len > MAX_DEFINITIONS) return null;
        let first_def: Definition? = null;
        let best_pos: u32 = 0;
        let best: DefReach? = null;
        for (d of decls) {
            if (!d.is_var_param_req) continue;
            const def = Definition{ tag: .Declaration, id: d.pat.raw };
            if (first_def == null) first_def = def;
            const pos = if (d.pat.idx() < _.meta.pat_pos.len) _.meta.pat_pos[d.pat.idx()] else 0;
            if (pos <= at) {
                if (reach := _.reachOf(def, at)) {
                    if (best == null || pos >= best_pos) { best_pos = pos; best = DefReach{ definition: def, reach: reach }; }
                }
            }
        }
        if (first_def == null) return null;
        for (st of stores) {
            let def_opt: Definition? = null;
            if (st.kind == .Assign) {
                if (ap := _.assignmentTo(st.target)) {
                    if (_.tree.hir.exprs[ap.assign_expr.idx()].end <= at && !_.startsWith(ap.value, symbol)) {
                        def_opt = Definition{ tag: .Assignment, id: ap.assign_expr.raw };
                    }
                }
            } else if (st.kind == .ForIn || st.kind == .ForOf) {
                if (lp := _.loopThatStoresTo(st.target)) def_opt = Definition{ tag: .LoopHead, id: lp.raw };
            }
            if (def := def_opt) {
                const pos = _.tree.hir.exprs[st.target.idx()].pos;
                if (pos <= at) {
                    if (reach := _.reachOf(def, at)) {
                        if (best == null || pos >= best_pos) { best_pos = pos; best = DefReach{ definition: def, reach: reach }; }
                    }
                }
            }
        }
        if (best != null) return best;
        if (decls.len == 1) return DefReach{ definition: first_def.?, reach: TextSpan{ start: 0, end: std.math.maxInt(u32) } };
        return null;
    }

    fn variable(*_, symbol: SymbolId, reference: ExprId, depth: u32): Value! {
        if (symbol.idx() < _.only_value_of_symbol.items.len) {
            const ov = _.only_value_of_symbol.items[symbol.idx()];
            if (ov != NONE_ID && @as(usize, ov) < _.only_values.items.len) return _.only_values.items[@as(usize, ov)].clone(_.allocator);
        }
        if (symbol.idx() >= _.meta.symbol_meta.len) return Value.unknown(_.allocator);
        const smeta = _.meta.symbol_meta[symbol.idx()];
        if (smeta.kind == .Import) return Value.from(_.allocator, Source{ .Import = {} }, @as(u64, symbol.raw));
        if (smeta.kind != .Const && smeta.kind != .Let && smeta.kind != .Var && smeta.kind != .Parameter) return Value.unknown(_.allocator);
        if (_.in_progress.items.len > 0 && _.in_progress.items[_.in_progress.items.len - 1].eql(symbol)) return Value.initDefault(_.allocator);
        for (ip of _.in_progress.items) { if (ip.eql(symbol)) return Value.unknown(_.allocator); }
        if (smeta.visible_to_eval) return Value.unknown(_.allocator);

        const decls = _.meta.decls[@as(usize, smeta.decls_start)..@as(usize, smeta.decls_start + smeta.decls_len)];
        const stores = _.meta.stores[@as(usize, smeta.stores_start)..@as(usize, smeta.stores_start + smeta.stores_len)];
        const dr_opt = _.definitionAt(symbol, decls, stores, _.tree.hir.exprs[reference.idx()].pos);
        if (dr_opt == null) return Value.unknown(_.allocator);
        const dr = dr_opt.?;

        const vkey = VarKey{ symbol: symbol.raw, def_tag: dr.definition.tag, def_id: dr.definition.id, reach_end: dr.reach.end };
        if (known := _.variables.get(vkey)) return known.clone(_.allocator);

        _.in_progress.append(symbol)?;
        let val = Value.initDefault(_.allocator);
        let defined_at: u32 = 0;
        if (dr.definition.tag == .Declaration) {
            val.~init();
            val = _.boundTo(PatId{ raw: dr.definition.id }, depth)?;
            defined_at = if (@as(usize, dr.definition.id) < _.meta.pat_pos.len) _.meta.pat_pos[@as(usize, dr.definition.id)] else 0;
        } else if (dr.definition.tag == .Assignment) {
            val.~init();
            val = _.trace(ExprId{ raw: dr.definition.id }, depth)?;
            defined_at = _.tree.hir.exprs[@as(usize, dr.definition.id)].pos;
        } else {
            val.~init();
            val = _.nextIn(StmtId{ raw: dr.definition.id }, depth)?;
            defined_at = _.tree.hir.stmts[@as(usize, dr.definition.id)].start;
        }
        errdefer val.~init();
        _.addStores(*val, symbol, stores, defined_at, dr.reach, depth)?;
        _.addUses(*val, symbol, defined_at, depth)?;
        * = _.in_progress.pop();

        let copy = val.clone(_.allocator)?;
        errdefer copy.~init();
        if (stores.len == 0 && decls.len == 1) {
            _.only_value_of_symbol.items[symbol.idx()] = @as(u32, @intCast(_.only_values.items.len));
            _.only_values.append(move copy)?;
        } else {
            _.variables.put(vkey, move copy)?;
        }
        return move val;
    }

    fn addStores(*_, val: *Value, symbol: SymbolId, stores: []const SymbolStore, defined_at: u32, reach: TextSpan, depth: u32)! {
        const func = _.functionOf(defined_at);
        for (st of stores) {
            const at = _.tree.hir.exprs[st.target.idx()].pos;
            let is_def = at == defined_at;
            if (!is_def) {
                if (lp := _.loopThatStoresTo(st.target)) {
                    if (_.tree.hir.stmts[lp.idx()].start == defined_at) is_def = true;
                }
            }
            let same_fn = false;
            if (f1 := _.functionOf(at)) {
                if (f2 := func) same_fn = (f1 == f2);
            } else {
                same_fn = (func == null);
            }
            if (is_def || (!reach.contains(at) && same_fn)) continue;
            let lb = _.loopsBetween(at, defined_at)?;
            defer lb.~init();
            addAllU32(*val.loops, lb.loops.items)?;
            val.changes_out_of_sight = val.changes_out_of_sight || lb.in_other_function;
            let stored: ExprId? = null;
            if (ap := _.assignmentTo(st.target)) stored = ap.value;
            let moves_on = st.kind == .Update || st.kind == .CompoundAddSub;
            if (!moves_on && st.kind == .Assign) {
                if (sv := stored) moves_on = _.startsWith(sv, symbol);
            }
            if (!moves_on) {
                val.may_come_back = true;
                val.new_list = null;
                if (!val.source.isNone() || stored == null) val.source = Source{ .Unknown = {} };
            }
            if (sv := stored) {
                let sval = _.trace(sv, depth)?;
                defer sval.~init();
                addAllU32(*val.loops, sval.loops.items)?;
            }
        }
    }

    /// What the code does with a list or an object, other than to read from it.
    fn addUses(*_, val: *Value, symbol: SymbolId, defined_at: u32, depth: u32)! {
        if (val.source.isNone()) return;
        let holder_opt: ExprId? = null;
        let is_result = false;
        switch (val.source) {
            .Made e => {
                if (val.depth_in_source == .Outermost) holder_opt = e;
                is_result = _.tree.kind(e) == .Call;
            },
            else => {},
        }
        if (h := holder_opt) {
            const hk = HolderKey{ expr: h.raw, symbol: symbol.raw };
            if (_.names_of_holders.contains(hk)) { holder_opt = null; } else { _.names_of_holders.put(hk, {})?; }
        }
        const uses = _.tree.referencesTo(symbol);
        if (uses.len > MAX_USES_LOOKED_AT) val.is_touched_out_of_sight = true;
        const limit = if (uses.len < MAX_USES_LOOKED_AT) uses.len else MAX_USES_LOOKED_AT;
        let ui: usize = 0;
        while (ui < limit) : (ui += 1) {
            const usage = uses[ui].expr;
            const mem = _.tree.memberOf(usage);
            let call_site: CallId? = null;
            let call_name: []const u8 = "";
            let stored_val: ExprId? = null;
            if (m := mem) {
                if (cs := _.tree.callOf(m)) {
                    if (nm := _.tree.namedMember(m)) { call_site = cs; call_name = nm.name; }
                }
                if (_.tree.kind(m) == .Index) { if (ap := _.assignmentTo(m)) stored_val = ap.value; }
            }
            let touches = false;
            if (cs := call_site) {
                touches = strInList(&METHODS_THAT_REARRANGE, call_name) ||
                    (!strInList(&METHODS_THAT_KEEP_ELEMENTS, call_name) &&
                     !strInList(&METHODS_THAT_ONLY_READ, call_name) &&
                     _.meta.call_ctx.listLoopedOver(cs, 0) == null);
            } else {
                touches = stored_val != null || (!is_result && _.isHandedOver(usage));
            }
            if (!touches) continue;
            const at = _.tree.hir.exprs[usage.idx()].pos;
            let lb = _.loopsBetween(at, defined_at)?;
            defer lb.~init();
            addAllU32(*val.loops_that_touch, lb.loops.items)?;
            val.is_touched_out_of_sight = val.is_touched_out_of_sight || lb.in_other_function;
            if (holder := holder_opt) {
                let lb2 = _.loopsBetween(at, _.tree.hir.exprs[holder.idx()].pos)?;
                defer lb2.~init();
                const rep = lb2.in_other_function || lb2.loops.items.len > 0;
                if (cs := call_site) {
                    if (strInList(&METHODS_THAT_ADD, call_name)) {
                        const args = _.tree.hir.callArgs(cs);
                        let ai: usize = if (std.mem.eql(u8, call_name, "set")) 1 else 0;
                        while (ai < args.len) : (ai += 1) * = _.addEntry(holder, args[ai], rep, depth)?;
                    }
                }
                if (sv := stored_val) * = _.addEntry(holder, sv, rep, depth)?;
            }
        }
    }

    fn isHandedOver(argument: ExprId): bool {
        if (cw := _.tree.callWith(argument)) {
            const ce = _.tree.callee(cw.site);
            let obj = ce;
            if (nm := _.tree.namedMember(ce)) obj = nm.object;
            return _.tree.global(obj).len == 0;
        }
        return false;
    }

    fn addWrittenEntries(*_, holder: ExprId, depth: u32)! {
        const hk = HolderKey{ expr: holder.raw, symbol: NONE_ID };
        if (_.names_of_holders.contains(hk)) return;
        _.names_of_holders.put(hk, {})?;
        const node = _.tree.hir.exprs[holder.idx()];
        const s = @as(usize, node.list_start);
        const count = if (@as(usize, node.list_len) < MAX_USES_LOOKED_AT) @as(usize, node.list_len) else MAX_USES_LOOKED_AT;
        let i: usize = 0;
        if (node.tag == .Array) {
            while (i < count) : (i += 1) * = _.addEntry(holder, _.tree.hir.expr_ids[s + i], false, depth)?;
        } else if (node.tag == .Object) {
            while (i < count) : (i += 1) * = _.addEntry(holder, _.meta.props[s + i].value, _.meta.props[s + i].kind == .Spread, depth)?;
        }
    }

    fn addEntry(*_, holder: ExprId, entry_in: ExprId, is_rep_in: bool, depth: u32): EntryKind! {
        if (!entry_in.isSome()) return EntryKind{ .Other = {} };
        let entry = entry_in;
        let is_repeated = is_rep_in;
        const etag = _.tree.kind(entry);
        if (etag == .Missing) return EntryKind{ .Other = {} };
        if (etag == .Spread) { entry = _.tree.hir.exprs[entry.idx()].inner_expr; is_repeated = true; }
        let val = _.trace(entry, depth)?;
        defer val.~init();
        const written: ExprId = switch (val.source) { .Made e => e, .Global e => e, else => entry };
        let kind: EntryKind = EntryKind{ .Other = {} };
        if (val.depth_in_source == .Outermost) {
            const wnode = _.tree.hir.exprs[written.idx()];
            if (wnode.tag == .Object) { kind = EntryKind{ .ObjectLiteral = {} }; } else if (wnode.tag == .New) { kind = EntryKind{ .Copy = {} }; } else if (wnode.tag == .Call && _.tree.isConversion(_.tree.callee(wnode.call_id))) { kind = EntryKind{ .Copy = {} }; }
        }
        const hnode = _.tree.hir.exprs[holder.idx()];
        _.entries.append(Entry{ holder_start: hnode.pos, holder_end: hnode.end, value: _.tree.range(written), kind: kind, is_repeated: is_repeated })?;
        return kind;
    }

    fn addMappedEntries(*_, call: ExprId, site: CallId, list: ExprId, callback: ExprId, depth: u32)! {
        const func_opt = _.tree.functionAt(callback);
        let copies = func_opt != null || _.tree.isConversion(callback);
        if (func := func_opt) {
            let results = _.tree.resultsOf(_.allocator, func)?;
            defer results.deinit();
            const limit = if (results.items.len < MAX_DEFINITIONS) results.items.len else MAX_DEFINITIONS;
            let ri: usize = 0;
            while (ri < limit) : (ri += 1) {
                const k = _.addEntry(call, results.items[ri], true, depth)?;
                if (k.isOther()) copies = false;
            }
        }
        let lval = _.trace(list, depth)?;
        defer lval.~init();
        const is_made = switch (lval.source) { .Made => true, else => false };
        const written_opt: ExprId? = switch (lval.source) { .Made e => e, .Global e => e, else => null };
        if (written := written_opt) {
            const cnode = _.tree.hir.exprs[call.idx()];
            const ce_node = _.tree.hir.exprs[_.tree.callee(site).idx()];
            const call_at = if (ce_node.tag == .Dot) ce_node.name_pos else ce_node.pos;
            _.entries.append(Entry{
                holder_start: cnode.pos, holder_end: cnode.end, value: _.tree.range(written),
                kind: EntryKind{ .MappedList = MappedListEntry{ call_at: call_at, copies: copies && is_made } },
                is_repeated: true,
            })?;
        }
    }

    /// What the head of a `for...in` or a `for...of` gets.
    fn nextIn(*_, statement: StmtId, depth: u32): Value! {
        const snode = _.tree.hir.stmts[statement.idx()];
        const scope_idx = _.outline.scopeOf(snode.start);
        let holder = ExprId.none();
        if (snode.tag == .ForIn) {
            holder = snode.expr;
        } else if (snode.tag == .ForOf) {
            const inner = _.tree.hir.skipTypeAssertions(snode.expr);
            let keys_holder: ExprId? = null;
            if (_.tree.kind(inner) == .Call) {
                const site = _.tree.hir.exprs[inner.idx()].call_id;
                if (nm := _.tree.namedMember(_.tree.callee(site))) {
                    if (std.mem.eql(u8, nm.name, "keys")) {
                        if (a0 := _.tree.argument(site, 0)) { keys_holder = a0; } else { keys_holder = nm.object; }
                    }
                }
            }
            if (kh := keys_holder) {
                holder = kh;
            } else {
                let val = _.trace(snode.expr, depth)?;
                errdefer val.~init();
                val.elementInPlace(scope_idx)?;
                return move val;
            }
        } else {
            return Value.unknown(_.allocator);
        }
        let val = _.trace(holder, depth)?;
        errdefer val.~init();
        val.elementInPlace(scope_idx)?;
        val.source = Source{ .None = {} };
        val.new_list = null;
        return move val;
    }

    fn boundTo(*_, pattern: PatId, depth: u32): Value! {
        if (pattern.idx() >= _.tree.bound.pat_parent.len) return Value.unknown(_.allocator);
        const pp = _.tree.bound.pat_parent[pattern.idx()];
        switch (pp.tag) {
            .Var => return _.initialValue(VarDeclId{ raw: pp.id }, depth),
            .Param => return _.argumentFor(pp.id, depth),
            .Prop => return _.propertyOf(pp.outer, pp.id, depth),
            .Elem => {
                let val = _.boundTo(pp.outer, depth + 1)?;
                errdefer val.~init();
                val.stepInPlace((~@as(u64, pp.id)) << 32)?;
                return move val;
            },
            .None => return Value.unknown(_.allocator),
        }
    }

    fn propertyOf(*_, pattern: PatId, prop_id: u32, depth: u32): Value! {
        if (@as(usize, prop_id) >= _.meta.pat_props.len) return Value.unknown(_.allocator);
        const pp = _.meta.pat_props[@as(usize, prop_id)];
        if (pp.key_is_name && depth <= MAX_DEPTH && !pp.is_rest) {
            let val = _.boundTo(pattern, depth + 1)?;
            errdefer val.~init();
            val.fieldInPlace(pp.key_atom)?;
            return move val;
        }
        return Value.unknown(_.allocator);
    }

    fn initialValue(*_, decl_id: VarDeclId, depth: u32): Value! {
        if (decl_id.idx() < _.meta.var_decls.len && _.meta.var_decls[decl_id.idx()].init_expr.isSome()) {
            return _.trace(_.meta.var_decls[decl_id.idx()].init_expr, depth);
        }
        if (decl_id.idx() < _.tree.bound.var_stmt.len) {
            if (head := _.tree.bound.var_stmt[decl_id.idx()].some()) {
                const p = _.tree.bound.parentOfStmt(head);
                if (p.tag == .Stmt && p.id != NONE_ID) {
                    const st_id = StmtId{ raw: p.id };
                    const st = _.tree.hir.stmts[st_id.idx()];
                    if ((st.tag == .ForIn || st.tag == .ForOf) && st_id.idx() < _.meta.stmt_for_left.len && _.meta.stmt_for_left[st_id.idx()].eql(head)) {
                        return _.nextIn(st_id, depth);
                    }
                }
            }
        }
        return Value.from(_.allocator, Source{ .Unknown = {} }, 0);
    }

    fn argumentFor(*_, param_id: u32, depth: u32): Value! {
        if (@as(usize, param_id) >= _.meta.params.len) return Value.unknown(_.allocator);
        const param = _.meta.params[@as(usize, param_id)];
        if (!param.is_rest) {
            const found = _.findArgument(param.fn_id, param.index_in_fn, depth)?;
            if (val := found) return move val;
        }
        let val = Value.from(_.allocator, Source{ .Argument = param.fn_id }, @as(u64, param.pos));
        errdefer val.~init();
        if (sc := _.outline.scopeOf(_.tree.hir.fns[param.fn_id.idx()].anchor)) val.loops.append(sc)?;
        return move val;
    }

    fn findArgument(*_, function: FnId, index: usize, depth: u32): Value?! {
        const sc_opt = _.outline.scopeOf(_.tree.hir.fns[function.idx()].anchor);
        if (sc_opt == null) return null;
        const scope_idx = sc_opt.?;
        const reg = _.outline.regions.items[@as(usize, scope_idx)];
        let written_opt: ExprId? = null;
        if (function.idx() < _.tree.bound.fns.len) {
            const info = _.tree.bound.fns[function.idx()];
            if (info.owner_tag == .Expr && info.owner_expr.isSome()) written_opt = info.owner_expr;
        }
        if (reg.kind == .FunctionRunPerElement) {
            if (written_opt == null) return null;
            const cw_opt = _.tree.callWith(written_opt.?);
            if (cw_opt == null) return null;
            const cw = cw_opt.?;
            const ll_opt = _.meta.call_ctx.listLoopedOver(cw.site, cw.index);
            if (ll_opt == null) return null;
            const ll = ll_opt.?;
            const first: usize = if (std.mem.startsWith(u8, ll.name, "reduce")) 1 else 0;
            if (index < first) return null;
            const rel = index - first;
            let val = Value.initDefault(_.allocator);
            errdefer val.~init();
            if (std.mem.eql(u8, ll.name, "sort") || std.mem.eql(u8, ll.name, "toSorted")) {
                val.~init();
                val = _.trace(ll.list, depth)?;
                val.elementInPlace(null)?;
            } else if (rel == 0) {
                val.~init();
                val = _.trace(ll.list, depth)?;
                val.elementInPlace(scope_idx)?;
            } else if (rel == 1) {
                val.elementInPlace(scope_idx)?;
            } else {
                val.~init();
                return null;
            }
            const ce_node = _.tree.hir.exprs[_.tree.callee(cw.site).idx()];
            val.callback = Callback{ function: function, call_at: if (ce_node.tag == .Dot) ce_node.name_pos else ce_node.pos, may_come_back: false };
            return move val;
        }
        if (reg.kind == .FunctionRunInPlace) {
            if (written_opt == null) return null;
            if (site := _.tree.callOf(written_opt.?)) {
                if (arg := _.tree.argument(site, index)) return _.trace(arg, depth);
                return null;
            }
            if (cw := _.tree.callWith(written_opt.?)) {
                if (nm := _.tree.namedMember(_.tree.callee(cw.site))) {
                    if (std.mem.eql(u8, nm.name, "then")) return _.madeBy(nm.object);
                }
            }
            return null;
        }
        if (oc := reg.only_call) {
            if (site := _.tree.callOf(oc.callee)) {
                if (arg := _.tree.argument(site, index)) return _.trace(arg, depth);
            }
        }
        return null;
    }
}
