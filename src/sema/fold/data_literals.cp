// Source: bun-v1.5.0 src/sema/fold/data_literals.rs | Eco: standalone
//! Tracks pure data literals (arrays/objects) and materializes them iteratively into DataValue.

pub type Atom = u32; pub type ExprId = u32; pub type PropId = u32;
pub const ATOM_UNDEFINED: Atom = 1; pub const MAX_LINEAR_SEARCH_KEYS: usize = 8;

pub enum PropKind: u8 { Init, Shorthand, Spread, Method, Getter, Setter }
pub enum Effects: u8 { None, Unknown, LeftOutUnderMinifySyntax, LeftOutByBunRun, TypeTest, DeadZoneCheck, MemberRead }
pub enum ValueKind: u8 { Known, Unknown }

pub struct IdSpan { start: u32, len: u32 }
pub struct PropInfo { kind: PropKind = .Init, value: ExprId = 0, is_proto_setter: bool = false }
pub struct FoldedRes { value: ValueKind = .Unknown, effects: Effects = .Unknown }
pub struct DataEntry { key: Atom, value: DataValue }

pub union(enum) PropKey { Name: Atom, Computed: ExprId, None: void, Private: void }
pub union(enum) DataKey { Unknown: void, Name: Atom, Computed: ExprId }
pub union(enum) Constant { Undefined: void, Null: void, Boolean: bool, Number: f64, String: Atom, BigInt: Atom }
pub union(enum) DataValue { Constant: Constant, Array: []const DataValue, Object: []const DataEntry }
pub union(enum) FoldedData { Unknown: void, Known: DataValue }
pub union(enum) FoldedValue { Constant: Constant, ConstantOutsideDeadZone: Constant, Unknown: void }
pub union(enum) Decision { Constant: Constant, Data: DataValue, GlobalPath: void, DeferredData: void, Unknown: void }
pub union(enum) ExprKind { Wrapper: ExprId, Array: IdSpan, Object: IdSpan, Other: void }
pub union(enum) Composite { Array: IdSpan, Object: IdSpan }
pub union(enum) Visited { Value: DataValue, Composite: Composite }

pub struct PositionSet {
    ptr: ([*]u64!)? = null,
    words_len: usize = 0,
    static fn init(count: usize): PositionSet {
        const words = (count + 63) / 64;
        if (words == 0) return PositionSet{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u64, words) catch @panic("OOM");
            @memset(mem, 0);
            return PositionSet{ ptr: mem.ptr, words_len: mem.len };
        }
    }
    fn contains(idx: usize): bool {
        const w = idx / 64;
        if (w >= _.words_len) return false;
        if (p := _.ptr) { const sh: u6 = @intCast(idx % 64); return unsafe { ((p[w] >> sh) & 1) != 0 }; }
        return false;
    }
    fn insert(*_, idx: usize) {
        const w = idx / 64;
        if (w >= _.words_len || _.ptr == null) return;
        const sh: u6 = @intCast(idx % 64);
        unsafe { let p = _.ptr.?; p[w] |= (@as(u64, 1) << sh); }
    }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.words_len]); } _.ptr = null; _.words_len = 0; }
}

pub struct DataLiteralCtx {
    ctx: *!? = null,
    exprs: []const ExprKind = [],
    props: []const PropInfo = [],
    id_at: *const fn (*!?, IdSpan, usize) ExprId,
    runtime_prop_key: *const fn (*!?, PropId) PropKey,
    folded_of: *const fn (*!?, ExprId) FoldedRes,
    decision_of: *const fn (*!?, ExprId) Decision,
    constant_of: *const fn (*!?, ExprId) FoldedValue,
    skip_type_assertions: *const fn (*!?, ExprId) ExprId,
    intern_bytes: *const fn (*!?, []const u8) Atom,
    alloc_values: *const fn (*!?, []const DataValue) []const DataValue,
    alloc_entries: *const fn (*!?, []const DataEntry) []const DataEntry,
}

pub struct DataLiteralFolder {
    c: DataLiteralCtx,
    data_literals: PositionSet,

    static fn init(c: DataLiteralCtx): DataLiteralFolder {
        return DataLiteralFolder{ c: c, data_literals: PositionSet.init(c.exprs.len) };
    }
    fn noteArrayLiteral(*_, e: ExprId, items: IdSpan) {
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (!_.isDataPart(_.c.id_at(_.c.ctx, items, i))) return;
        }
        _.data_literals.insert(e);
    }
    fn noteObjectLiteral(*_, e: ExprId, props: IdSpan) {
        let i: u32 = 0;
        while (i < props.len) : (i += 1) {
            if (!_.isDataProperty(props.start + i)) return;
        }
        _.data_literals.insert(e);
    }
    fn isDataPart(e: ExprId): bool {
        const is_lit = e < _.c.exprs.len && _.data_literals.contains(e);
        return is_lit || _.isPureConstant(e);
    }
    fn isDataProperty(prop: PropId): bool {
        const ok = switch (findDataKey(_.c, prop)) {
            .Unknown => false,
            .Name _ => true,
            .Computed key => _.isPureConstant(key),
        };
        return ok && _.isDataPart(_.c.props[prop].value);
    }
    fn isPureConstant(e: ExprId): bool {
        const f = _.c.folded_of(_.c.ctx, e);
        return f.value == .Known && f.effects == .None;
    }
}

fn findDataKey(c: DataLiteralCtx, prop: PropId): DataKey {
    const info = c.props[prop];
    if (info.kind != .Init && info.kind != .Shorthand) return .Unknown;
    return switch (c.runtime_prop_key(c.ctx, prop)) {
        .Name name => if (info.is_proto_setter) .Unknown else DataKey{ Name: name },
        .Computed key => DataKey{ Computed: key },
        .None, .Private => .Unknown,
    };
}

fn constantToKey(constant: Constant, c: DataLiteralCtx): Atom {
    return switch (constant) {
        .Undefined => ATOM_UNDEFINED,
        .Null => c.intern_bytes(c.ctx, "null"),
        .Boolean b => c.intern_bytes(c.ctx, if (b) "true" else "false"),
        .Number num => {
            let buf: [64]u8 = undefined;
            const text = std.fmt.bufPrint(buf[0..], "{d}", .{num}) catch "";
            return c.intern_bytes(c.ctx, text);
        },
        .String text, .BigInt text => text,
    };
}

struct Frame {
    composite: Composite,
    next_child: usize = 0,
    values_start: usize = 0,
    fn takeChild(*_, c: DataLiteralCtx): ExprId? {
        const idx = _.next_child;
        _.next_child += 1;
        return switch (_.composite) {
            .Array items => if (idx < items.len) c.id_at(c.ctx, items, idx) else null,
            .Object props => if (idx < props.len) c.props[props.start + @as(u32, @intCast(idx))].value else null,
        };
    }
}

struct FrameList {
    ptr: ([*]Frame!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    fn push(*_, item: Frame) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(Frame, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    fn pop(*_) { if (_.len_val > 0) _.len_val -= 1; }
    fn lastTakeChild(*_, c: DataLiteralCtx): ExprId? {
        if (_.len_val == 0) return null;
        if (p := _.ptr) return unsafe { p[_.len_val - 1].takeChild(c) };
        return null;
    }
    fn lastFrame(): Frame? {
        if (_.len_val == 0) return null;
        if (p := _.ptr) return unsafe { p[_.len_val - 1] };
        return null;
    }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

struct ValueList {
    ptr: ([*]DataValue!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    fn slice(): []const DataValue { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]DataValue = undefined; return e[0..0]; }
    fn push(*_, item: DataValue) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(DataValue, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    fn pop(*_): DataValue? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        if (p := _.ptr) return unsafe { p[_.len_val] };
        return null;
    }
    fn truncate(*_, n: usize) { if (n < _.len_val) _.len_val = n; }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub fn dataValueOf(c: DataLiteralCtx, root: ExprId): FoldedData {
    const reader = DataReader{ c: c };
    if (v := reader.read(root)) return FoldedData{ Known: v };
    return .Unknown;
}

struct DataReader {
    c: DataLiteralCtx,

    fn read(root: ExprId): DataValue? {
        let frames = FrameList{};
        let values = ValueList{};
        let part = root;
        while (true) {
            const vis = _.visit(part) ?? return null;
            switch (vis) {
                .Value v => values.push(v),
                .Composite comp => frames.push(Frame{ composite: comp, next_child: 0, values_start: values.len_val }),
            }
            while (true) {
                const frame = frames.lastFrame() ?? return values.pop();
                if (next_expr := frames.lastTakeChild(_.c)) {
                    part = next_expr;
                    break;
                }
                frames.pop();
                const done = _.finish(frame.composite, values.slice()[frame.values_start..]) ?? return null;
                values.truncate(frame.values_start);
                values.push(done);
            }
        }
    }

    fn visit(part: ExprId): Visited? {
        let e = part;
        while (true) {
            switch (_.c.decision_of(_.c.ctx, e)) {
                .Constant k => return Visited{ Value: DataValue{ Constant: k } },
                .Data d => return Visited{ Value: d },
                .GlobalPath, .DeferredData => return null,
                .Unknown => {},
            }
            switch (_.c.constant_of(_.c.ctx, e)) {
                .Constant k, .ConstantOutsideDeadZone k => return Visited{ Value: DataValue{ Constant: k } },
                .Unknown => {},
            }
            if (e >= _.c.exprs.len) return null;
            switch (_.c.exprs[e]) {
                .Wrapper inner => e = inner,
                .Array items => return Visited{ Composite: Composite{ Array: items } },
                .Object props => return _.visitObject(props),
                .Other => return null,
            }
        }
    }

    fn visitObject(props: IdSpan): Visited? {
        let i: u32 = 0;
        while (i < props.len) : (i += 1) {
            if (switch (findDataKey(_.c, props.start + i)) { .Unknown => true, else => false }) return null;
        }
        return Visited{ Composite: Composite{ Object: props } };
    }

    fn finish(comp: Composite, vals: []const DataValue): DataValue? {
        return switch (comp) {
            .Array _ => DataValue{ Array: _.c.alloc_values(_.c.ctx, vals) },
            .Object props => _.finishObject(props, vals),
        };
    }

    fn finishObject(props: IdSpan, vals: []const DataValue): DataValue? {
        const linear = props.len <= MAX_LINEAR_SEARCH_KEYS;
        let entries: []DataEntry = unsafe { std.heap.c_allocator.alloc(DataEntry, props.len) catch @panic("OOM") };
        defer unsafe { std.heap.c_allocator.free(entries); }
        let count: usize = 0;
        let map = std.AutoHashMap(Atom, usize).init(std.heap.c_allocator);
        defer map.deinit();
        let i: usize = 0;
        while (i < props.len && i < vals.len) : (i += 1) {
            const prop_id: PropId = props.start + @as(u32, @intCast(i));
            const key: Atom = switch (findDataKey(_.c, prop_id)) {
                .Unknown => return null,
                .Name name => name,
                .Computed ke => switch (_.findKeyConstant(ke)) {
                    .Unknown => return null,
                    .Constant k, .ConstantOutsideDeadZone k => constantToKey(k, _.c),
                },
            };
            let idx: usize = count;
            if (linear) {
                let j: usize = 0;
                while (j < count) : (j += 1) { if (entries[j].key == key) { idx = j; break; } }
            } else {
                if (existing := map.get(key)) {
                    idx = existing;
                } else {
                    map.put(key, count) catch @panic("OOM");
                }
            }
            if (idx < count) {
                entries[idx].value = vals[i];
            } else {
                entries[count] = DataEntry{ key: key, value: vals[i] };
                count += 1;
            }
        }
        return DataValue{ Object: _.c.alloc_entries(_.c.ctx, entries[0..count]) };
    }

    fn findKeyConstant(key: ExprId): FoldedValue {
        const unwrapped = _.c.skip_type_assertions(_.c.ctx, key);
        return _.c.constant_of(_.c.ctx, unwrapped);
    }
}
