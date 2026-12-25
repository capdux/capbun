// Source: bun-v1.5.0 src/bundler/aot/data_values.rs | Eco: decouple
//! AST expression-to-DataValue conversion, cycle/size enforcement, and type-shape JSON emission.

import ism from "../input_source_map.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;
pub type Atom = u32;

pub const MAX_LINEAR_KEY_SEARCH: usize = 8;
pub const DEFAULT_MAX_DATA_NODES: usize = 65536;
pub const MAX_DATA_NODES_LIMIT_NAME: []const u8 = "max_data_nodes";

pub err NotDataError { Expression, Cyclic, TooLarge }
pub enum NotData: u8 { Expression = 0, Cyclic = 1, TooLarge = 2 }

pub fn notDataFromError(e: NotDataError): NotData {
    if (e == error.Cyclic) return .Cyclic;
    if (e == error.TooLarge) return .TooLarge;
    return .Expression;
}

pub struct DataLog {
    errors: usize = 0,
    messages: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    fn addError(*_, msg: []const u8) { _.errors += 1; _.messages.append(OwnedBytes.fromSlice(msg)); }
    fn lastMessage(): []const u8 {
        const items = _.messages.slice();
        return if (items.len == 0) "" else items[items.len - 1].slice();
    }
    ~init() { for (*m of _.messages.sliceMut()) { m.~init(); } _.messages.~init(); }
}

pub struct Interner {
    entries: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    static fn init(): Interner { return Interner{ entries: OwnedList<OwnedBytes>.init() }; }
    fn intern(*_, text: []const u8): Atom {
        const items = _.entries.slice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].slice(), text)) return @as(Atom, @intCast(i));
        }
        const id: Atom = @as(Atom, @intCast(items.len));
        _.entries.append(OwnedBytes.fromSlice(text));
        return id;
    }
    fn bytes(atom: Atom): []const u8 {
        const idx: usize = @as(usize, @intCast(atom));
        const items = _.entries.slice();
        return if (idx >= items.len) "" else items[idx].slice();
    }
    ~init() { for (*entry of _.entries.sliceMut()) { entry.~init(); } _.entries.~init(); }
}

pub enum DataValueKind: u8 { Undefined = 0, Null = 1, Boolean = 2, Number = 3, String = 4, BigInt = 5, Temporal = 6, Array = 7, Object = 8 }

pub struct DataValue {
    kind: DataValueKind = .Undefined, bool_val: bool = false, num_val: f64 = 0.0,
    atom_a: Atom = 0, atom_b: Atom = 0, span_start: usize = 0, span_len: usize = 0,
    static fn makeUndefined(): DataValue { return DataValue{ kind: .Undefined }; }
    static fn makeNull(): DataValue { return DataValue{ kind: .Null }; }
    static fn makeBool(v: bool): DataValue { return DataValue{ kind: .Boolean, bool_val: v }; }
    static fn makeNum(v: f64): DataValue { return DataValue{ kind: .Number, num_val: v }; }
    static fn makeStr(a: Atom): DataValue { return DataValue{ kind: .String, atom_a: a }; }
    static fn makeBigInt(a: Atom): DataValue { return DataValue{ kind: .BigInt, atom_a: a }; }
    static fn makeTemporal(cls: Atom, txt: Atom): DataValue { return DataValue{ kind: .Temporal, atom_a: cls, atom_b: txt }; }
    static fn makeArray(start: usize, len: usize): DataValue { return DataValue{ kind: .Array, span_start: start, span_len: len }; }
    static fn makeObject(start: usize, len: usize): DataValue { return DataValue{ kind: .Object, span_start: start, span_len: len }; }
}

pub struct DataProperty { key: Atom = 0, value: DataValue = DataValue.makeUndefined() }

pub struct DataArena {
    items: OwnedList<DataValue> = OwnedList<DataValue>.init(),
    props: OwnedList<DataProperty> = OwnedList<DataProperty>.init(),
    static fn init(): DataArena { return DataArena{ items: OwnedList<DataValue>.init(), props: OwnedList<DataProperty>.init() }; }
    fn allocItems(*_, src: []const DataValue): usize { const start = _.items.len(); for (v of src) { _.items.append(v); } return start; }
    fn allocProps(*_, src: []const DataProperty): usize { const start = _.props.len(); for (p of src) { _.props.append(p); } return start; }
    fn arraySlice(v: DataValue): []const DataValue {
        if (v.kind != .Array || v.span_len == 0) { let empty: [0]DataValue = undefined; return empty[0..0]; }
        return _.items.slice()[v.span_start..v.span_start + v.span_len];
    }
    fn objectSlice(v: DataValue): []const DataProperty {
        if (v.kind != .Object || v.span_len == 0) { let empty: [0]DataProperty = undefined; return empty[0..0]; }
        return _.props.slice()[v.span_start..v.span_start + v.span_len];
    }
    ~init() { _.items.~init(); _.props.~init(); }
}

pub fn dataValueEql(arena: DataArena, a: DataValue, b: DataValue): bool {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
        .Undefined, .Null => return true,
        .Boolean => return a.bool_val == b.bool_val,
        .Number => return (std.math.isNan(a.num_val) && std.math.isNan(b.num_val)) || a.num_val == b.num_val,
        .String, .BigInt => return a.atom_a == b.atom_a,
        .Temporal => return a.atom_a == b.atom_a && a.atom_b == b.atom_b,
        .Array => {
            const sa = arena.arraySlice(a);
            const sb = arena.arraySlice(b);
            if (sa.len != sb.len) return false;
            let i: usize = 0;
            while (i < sa.len) : (i += 1) { if (!dataValueEql(arena, sa[i], sb[i])) return false; }
            return true;
        },
        .Object => {
            const pa = arena.objectSlice(a);
            const pb = arena.objectSlice(b);
            if (pa.len != pb.len) return false;
            let i: usize = 0;
            while (i < pa.len) : (i += 1) {
                if (pa[i].key != pb[i].key || !dataValueEql(arena, pa[i].value, pb[i].value)) return false;
            }
            return true;
        },
    }
}

pub enum StrEncoding: u8 { Utf8 = 0, Latin1 = 1, Utf16 = 2 }
pub enum PropertyKind: u8 { Normal = 0, Get = 1, Set = 2, Spread = 3 }
pub enum TomlDateTimeKind: u8 { None = 0, OffsetDateTime = 1, LocalDateTime = 2, LocalDate = 3, LocalTime = 4 }

pub fn temporalClassName(kind: TomlDateTimeKind): []const u8 {
    switch (kind) {
        .OffsetDateTime => return "Instant",
        .LocalDateTime => return "PlainDateTime",
        .LocalDate => return "PlainDate",
        .LocalTime => return "PlainTime",
        .None => return "",
    }
}

pub enum ExprKind: u8 {
    Undefined = 0, Null = 1, Boolean = 2, BranchBoolean = 3, Number = 4, String = 5, BigInt = 6,
    InlinedEnum = 7, Array = 8, Object = 9, ObjectJson = 10, ArrayJson = 11, Missing = 12, Other = 13,
}

pub struct ExprProp {
    has_key: bool = false, key_idx: usize = 0, has_value: bool = false, value_idx: usize = 0,
    kind: PropertyKind = .Normal, has_initializer: bool = false,
}

pub struct ExprNode {
    kind: ExprKind = .Undefined, bool_val: bool = false, num_val: f64 = 0.0, text_idx: usize = 0,
    toml_kind: TomlDateTimeKind = .None, inner_idx: usize = 0, span_start: usize = 0, span_len: usize = 0,
    tape_encoding: StrEncoding = .Utf8,
}

pub enum JsonValKind: u8 { Null = 0, Boolean = 1, Number = 2, String = 3, Object = 4, Array = 5 }
pub struct JsonVal { kind: JsonValKind = .Null, bool_val: bool = false, num_val: f64 = 0.0, text_idx: usize = 0, span_start: usize = 0, span_len: usize = 0 }
pub struct JsonProp { key_text_idx: usize = 0, val_idx: usize = 0 }

pub struct ExprStore {
    nodes: OwnedList<ExprNode> = OwnedList<ExprNode>.init(),
    child_indices: OwnedList<usize> = OwnedList<usize>.init(),
    props: OwnedList<ExprProp> = OwnedList<ExprProp>.init(),
    strings: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    json_vals: OwnedList<JsonVal> = OwnedList<JsonVal>.init(),
    json_props: OwnedList<JsonProp> = OwnedList<JsonProp>.init(),
    static fn init(): ExprStore { return ExprStore{}; }
    fn addText(*_, text: []const u8): usize { const idx = _.strings.len(); _.strings.append(OwnedBytes.fromSlice(text)); return idx; }
    fn textAt(idx: usize): []const u8 { const s = _.strings.slice(); return if (idx >= s.len) "" else s[idx].slice(); }
    fn addNode(*_, node: ExprNode): usize { const idx = _.nodes.len(); _.nodes.append(node); return idx; }
    fn addUndefined(*_): usize { return _.addNode(ExprNode{ kind: .Undefined }); }
    fn addNull(*_): usize { return _.addNode(ExprNode{ kind: .Null }); }
    fn addBool(*_, v: bool): usize { return _.addNode(ExprNode{ kind: .Boolean, bool_val: v }); }
    fn addNumber(*_, v: f64): usize { return _.addNode(ExprNode{ kind: .Number, num_val: v }); }
    fn addMissing(*_): usize { return _.addNode(ExprNode{ kind: .Missing }); }
    fn addOther(*_): usize { return _.addNode(ExprNode{ kind: .Other }); }
    fn addString(*_, text: []const u8): usize { return _.addNode(ExprNode{ kind: .String, text_idx: _.addText(text) }); }
    fn addTemporal(*_, kind: TomlDateTimeKind, text: []const u8): usize { return _.addNode(ExprNode{ kind: .String, text_idx: _.addText(text), toml_kind: kind }); }
    fn addBigInt(*_, digits: []const u8): usize { return _.addNode(ExprNode{ kind: .BigInt, text_idx: _.addText(digits) }); }
    fn addArray(*_, elem_indices: []const usize): usize {
        const start = _.child_indices.len();
        for (idx of elem_indices) { _.child_indices.append(idx); }
        return _.addNode(ExprNode{ kind: .Array, span_start: start, span_len: elem_indices.len });
    }
    fn addObject(*_, entries: []const ExprProp): usize {
        const start = _.props.len();
        for (p of entries) { _.props.append(p); }
        return _.addNode(ExprNode{ kind: .Object, span_start: start, span_len: entries.len });
    }
    ~init() {
        for (*s of _.strings.sliceMut()) { s.~init(); }
        _.nodes.~init(); _.child_indices.~init(); _.props.~init();
        _.strings.~init(); _.json_vals.~init(); _.json_props.~init();
    }
}

pub enum PropertyKeyKind: u8 { String = 0, Number = 1, Boolean = 2, Null = 3, Array = 4, Object = 5 }
pub struct PropertyKey { kind: PropertyKeyKind = .Null, text_idx: usize = 0, num_val: f64 = 0.0, bool_val: bool = false, node_idx: usize = 0 }
enum StepKind: u8 { Expr = 0, Hole = 1, Json = 2, Key = 3, JsonKey = 4, EndArray = 5, EndObject = 6 }

struct Step {
    kind: StepKind = .Hole, idx: usize = 0, key: PropertyKey = PropertyKey{}, length: usize = 0, node_addr: usize? = null,
    fn isValue(): bool { return _.kind == .Expr || _.kind == .Hole || _.kind == .Json; }
}

pub const SinkVoidFn = *const fn (*!?) void;
pub const SinkBoolFn = *const fn (*!?, bool) void;
pub const SinkNumFn = *const fn (*!?, f64) void;
pub const SinkBytesFn = *const fn (*!?, []const u8) void;
pub const SinkTemporalFn = *const fn (*!?, []const u8, []const u8) void;
pub const SinkLenFn = *const fn (*!?, usize) void;

pub struct ValueSink {
    ctx: *!? = null,
    on_undefined: SinkVoidFn, on_null: SinkVoidFn, on_boolean: SinkBoolFn, on_number: SinkNumFn,
    on_string: SinkBytesFn, on_big_int: SinkBytesFn, on_temporal: SinkTemporalFn,
    on_array: SinkLenFn, on_key: SinkBytesFn, on_object: SinkLenFn,
}

pub fn formatNumberToBytes(value: f64): OwnedBytes {
    if (std.math.isNan(value)) return OwnedBytes.fromSlice("NaN");
    if (std.math.isInf(value)) return OwnedBytes.fromSlice(if (value < 0.0) "-Infinity" else "Infinity");
    if (value == 0.0) return OwnedBytes.fromSlice("0");
    let buf: [64]u8 = undefined;
    if (@trunc(value) == value && value >= -9007199254740991.0 && value <= 9007199254740991.0) {
        const iv = @as(i64, @intFromFloat(value));
        const s = std.fmt.bufPrint(buf[0..], "{d}", .{ iv }) catch "0";
        return OwnedBytes.fromSlice(s);
    }
    const s = std.fmt.bufPrint(buf[0..], "{d}", .{ value }) catch "0";
    return OwnedBytes.fromSlice(s);
}

pub fn toCanonicalWtf8(text: []const u8): OwnedBytes {
    if (std.unicode.utf8ValidateSlice(text)) return OwnedBytes.fromSlice(text);
    let out = OwnedBytes.init();
    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b < 0x80) { out.push(b); i += 1; continue; }
        const seq_len = std.unicode.utf8ByteSequenceLength(b) catch 0;
        if (seq_len > 0 && i + seq_len <= text.len) {
            const sub = text[i..i + seq_len];
            if ((std.unicode.utf8Decode(sub) catch 0) != 0) {
                out.appendSlice(sub);
                i += seq_len;
                continue;
            }
        }
        out.appendSlice("\xEF\xBF\xBD");
        i += 1;
    }
    return move out;
}

fn checkTapeEncoding(enc: StrEncoding)!NotDataError { if (enc != .Utf8) return error.Expression; }

fn propertyKey(store: ExprStore, node_idx: usize): PropertyKey!NotDataError {
    const node = store.nodes.slice()[node_idx];
    switch (node.kind) {
        .String => return PropertyKey{ kind: .String, text_idx: node.text_idx },
        .Number => return PropertyKey{ kind: .Number, num_val: node.num_val },
        .Boolean, .BranchBoolean => return PropertyKey{ kind: .Boolean, bool_val: node.bool_val },
        .Null => return PropertyKey{ kind: .Null },
        .Array => return PropertyKey{ kind: .Array, node_idx: node_idx },
        .Object => return PropertyKey{ kind: .Object },
        else => return error.Expression,
    }
}

fn containsUsize(list: []const usize, target: usize): bool {
    for (v of list) { if (v == target) return true; }
    return false;
}

fn removeUsize(list: *OwnedList<usize>, target: usize) {
    let items = list.sliceMut();
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (items[i] == target) {
            let j = i;
            while (j + 1 < items.len) : (j += 1) { items[j] = items[j + 1]; }
            * = list.pop();
            return;
        }
    }
}

fn joinItems(store: ExprStore, array_idx: usize, open: *OwnedList<usize>, text: *OwnedBytes)!NotDataError {
    if (containsUsize(open.slice(), array_idx)) return;
    open.append(array_idx);
    const node = store.nodes.slice()[array_idx];
    const children = store.child_indices.slice()[node.span_start..node.span_start + node.span_len];
    let i: usize = 0;
    while (i < children.len) : (i += 1) {
        if (i > 0) text.push(',');
        const cidx = children[i];
        const ck = store.nodes.slice()[cidx].kind;
        if (ck == .Missing || ck == .Undefined || ck == .Null) continue;
        const pk = propertyKey(store, cidx)?;
        if (pk.kind == .Array) joinItems(store, pk.node_idx, open, text)?
        else { const piece = propertyKeyText(store, pk)?; text.appendSlice(piece.slice()); }
    }
    * = open.pop();
}

pub fn propertyKeyText(store: ExprStore, key: PropertyKey): OwnedBytes!NotDataError {
    switch (key.kind) {
        .String => return toCanonicalWtf8(store.textAt(key.text_idx)),
        .Number => return formatNumberToBytes(key.num_val),
        .Boolean => return OwnedBytes.fromSlice(if (key.bool_val) "true" else "false"),
        .Null => return OwnedBytes.fromSlice("null"),
        .Object => return OwnedBytes.fromSlice("[object Object]"),
        .Array => { let text = OwnedBytes.init(); let open = OwnedList<usize>.init(); joinItems(store, key.node_idx, *open, *text)?; return move text; },
    }
}

fn openJsonObject(store: ExprStore, stack: *OwnedList<Step>, start: usize, len: usize) {
    stack.append(Step{ kind: .EndObject, length: len, node_addr: null });
    const jprops = store.json_props.slice()[start..start + len];
    let i = jprops.len;
    while (i > 0) { i -= 1; stack.append(Step{ kind: .JsonKey, idx: jprops[i].key_text_idx }); stack.append(Step{ kind: .Json, idx: jprops[i].val_idx }); }
}

fn openJsonArray(store: ExprStore, stack: *OwnedList<Step>, start: usize, len: usize) {
    stack.append(Step{ kind: .EndArray, length: len, node_addr: null });
    let i = len;
    while (i > 0) { i -= 1; stack.append(Step{ kind: .Json, idx: start + i }); }
}

pub fn writeExprWithLimit(store: ExprStore, root_idx: usize, sink: ValueSink, max_nodes: usize)!NotDataError {
    let stack = OwnedList<Step>.init();
    let open_nodes = OwnedList<usize>.init();
    stack.append(Step{ kind: .Expr, idx: root_idx });
    let value_count: usize = 0;

    while (step := stack.pop()) {
        if (step.isValue()) {
            value_count += 1;
            if (value_count > max_nodes) return error.TooLarge;
        }
        switch (step.kind) {
            .Hole => sink.on_undefined(sink.ctx),
            .Key => { const txt = propertyKeyText(store, step.key)?; sink.on_key(sink.ctx, txt.slice()); },
            .JsonKey => { const txt = toCanonicalWtf8(store.textAt(step.idx)); sink.on_key(sink.ctx, txt.slice()); },
            .EndArray => { if (addr := step.node_addr) removeUsize(*open_nodes, addr); sink.on_array(sink.ctx, step.length); },
            .EndObject => { if (addr := step.node_addr) removeUsize(*open_nodes, addr); sink.on_object(sink.ctx, step.length); },
            .Json => {
                const jv = store.json_vals.slice()[step.idx];
                switch (jv.kind) {
                    .Null => sink.on_null(sink.ctx),
                    .Boolean => sink.on_boolean(sink.ctx, jv.bool_val),
                    .Number => sink.on_number(sink.ctx, jv.num_val),
                    .String => { const txt = toCanonicalWtf8(store.textAt(jv.text_idx)); sink.on_string(sink.ctx, txt.slice()); },
                    .Object => openJsonObject(store, *stack, jv.span_start, jv.span_len),
                    .Array => openJsonArray(store, *stack, jv.span_start, jv.span_len),
                }
            },
            .Expr => {
                const node = store.nodes.slice()[step.idx];
                switch (node.kind) {
                    .Undefined => sink.on_undefined(sink.ctx),
                    .Null => sink.on_null(sink.ctx),
                    .Boolean, .BranchBoolean => sink.on_boolean(sink.ctx, node.bool_val),
                    .Number => sink.on_number(sink.ctx, node.num_val),
                    .String => {
                        const raw = store.textAt(node.text_idx);
                        if (node.toml_kind != .None) {
                            sink.on_temporal(sink.ctx, temporalClassName(node.toml_kind), raw);
                        } else {
                            const txt = toCanonicalWtf8(raw);
                            sink.on_string(sink.ctx, txt.slice());
                        }
                    },
                    .BigInt => {
                        const digits = store.textAt(node.text_idx);
                        for (b of digits) { if (b < '0' || b > '9') return error.Expression; }
                        sink.on_big_int(sink.ctx, digits);
                    },
                    .InlinedEnum => stack.append(Step{ kind: .Expr, idx: node.inner_idx }),
                    .Array => {
                        if (containsUsize(open_nodes.slice(), step.idx)) return error.Cyclic;
                        open_nodes.append(step.idx);
                        stack.append(Step{ kind: .EndArray, length: node.span_len, node_addr: step.idx });
                        const children = store.child_indices.slice()[node.span_start..node.span_start + node.span_len];
                        let i = children.len;
                        while (i > 0) {
                            i -= 1;
                            const cidx = children[i];
                            if (store.nodes.slice()[cidx].kind == .Missing) stack.append(Step{ kind: .Hole })
                            else stack.append(Step{ kind: .Expr, idx: cidx });
                        }
                    },
                    .Object => {
                        if (containsUsize(open_nodes.slice(), step.idx)) return error.Cyclic;
                        open_nodes.append(step.idx);
                        stack.append(Step{ kind: .EndObject, length: node.span_len, node_addr: step.idx });
                        const props = store.props.slice()[node.span_start..node.span_start + node.span_len];
                        let i = props.len;
                        while (i > 0) {
                            i -= 1;
                            const p = props[i];
                            if (!p.has_key || !p.has_value || p.kind != .Normal || p.has_initializer) return error.Expression;
                            const pk = propertyKey(store, p.key_idx)?;
                            stack.append(Step{ kind: .Key, key: pk });
                            stack.append(Step{ kind: .Expr, idx: p.value_idx });
                        }
                    },
                    .ObjectJson => { checkTapeEncoding(node.tape_encoding)?; openJsonObject(store, *stack, node.span_start, node.span_len); },
                    .ArrayJson => { checkTapeEncoding(node.tape_encoding)?; openJsonArray(store, *stack, node.span_start, node.span_len); },
                    else => return error.Expression,
                }
            },
        }
    }
}

pub fn writeExpr(store: ExprStore, root_idx: usize, sink: ValueSink)!NotDataError {
    writeExprWithLimit(store, root_idx, sink, DEFAULT_MAX_DATA_NODES)?;
}

pub fn reportNotData(log: *DataLog, path: []const u8, subject: []const u8, kind: NotData) {
    let msg = OwnedBytes.fromSlice(subject);
    msg.appendSlice(" of \"");
    msg.appendSlice(path);
    switch (kind) {
        .Expression => msg.appendSlice("\" is not a plain value"),
        .Cyclic => msg.appendSlice("\" contains a circular reference"),
        .TooLarge => {
            msg.appendSlice("\" has more than ");
            let buf: [32]u8 = undefined;
            const num_s = std.fmt.bufPrint(buf[0..], "{d}", .{ DEFAULT_MAX_DATA_NODES }) catch "65536";
            msg.appendSlice(num_s);
            msg.appendSlice(" values (");
            msg.appendSlice(MAX_DATA_NODES_LIMIT_NAME);
            msg.push(')');
        },
    }
    log.addError(msg.slice());
}

pub struct DataValueBuilder {
    arena: *DataArena!,
    atoms: *Interner!,
    values: OwnedList<DataValue> = OwnedList<DataValue>.init(),
    keys: OwnedList<Atom> = OwnedList<Atom>.init(),

    static fn init(arena: *DataArena!, atoms: *Interner!): DataValueBuilder {
        return DataValueBuilder{ arena: arena, atoms: atoms, values: OwnedList<DataValue>.init(), keys: OwnedList<Atom>.init() };
    }
    fn finish(move _): DataValue {
        const s = _.values.slice();
        if (s.len != 1) @panic("a finished sink holds one value");
        const val = s[0];
        _.values.~init();
        _.keys.~init();
        return val;
    }
    fn pushUndefined(*_) { _.values.append(DataValue.makeUndefined()); }
    fn pushNull(*_) { _.values.append(DataValue.makeNull()); }
    fn pushBool(*_, v: bool) { _.values.append(DataValue.makeBool(v)); }
    fn pushNum(*_, v: f64) { _.values.append(DataValue.makeNum(v)); }
    fn pushStr(*_, text: []const u8) { _.values.append(DataValue.makeStr(unsafe { _.atoms.intern(text) })); }
    fn pushBigInt(*_, digits: []const u8) { _.values.append(DataValue.makeBigInt(unsafe { _.atoms.intern(digits) })); }
    fn pushTemporal(*_, cls: []const u8, text: []const u8) {
        _.values.append(DataValue.makeTemporal(unsafe { _.atoms.intern(cls) }, unsafe { _.atoms.intern(text) }));
    }
    fn pushKey(*_, text: []const u8) { _.keys.append(unsafe { _.atoms.intern(text) }); }
    fn finishArray(*_, length: usize) {
        const start = _.values.len() - length;
        const span_start = unsafe { _.arena.allocItems(_.values.slice()[start..]) };
        let i: usize = 0;
        while (i < length) : (i += 1) { * = _.values.pop(); }
        _.values.append(DataValue.makeArray(span_start, length));
    }
    fn finishObject(*_, length: usize) {
        const val_start = _.values.len() - length;
        const key_start = _.keys.len() - length;
        const kslice = _.keys.slice()[key_start..];
        const vslice = _.values.slice()[val_start..];
        let merged = OwnedList<DataProperty>.init();
        let i: usize = 0;
        while (i < length) : (i += 1) {
            const k = kslice[i];
            const v = vslice[i];
            let found = false;
            for (*prop of merged.sliceMut()) { if (prop.key == k) { prop.value = v; found = true; break; } }
            if (!found) merged.append(DataProperty{ key: k, value: v });
        }
        const span_start = unsafe { _.arena.allocProps(merged.slice()) };
        const prop_len = merged.len();
        let j: usize = 0;
        while (j < length) : (j += 1) { * = _.values.pop(); * = _.keys.pop(); }
        _.values.append(DataValue.makeObject(span_start, prop_len));
    }
    ~init() { _.values.~init(); _.keys.~init(); }
}

fn bldUndefined(ctx: *!?) { unsafe { (ctx.? as *DataValueBuilder!).pushUndefined(); } }
fn bldNull(ctx: *!?) { unsafe { (ctx.? as *DataValueBuilder!).pushNull(); } }
fn bldBool(ctx: *!?, v: bool) { unsafe { (ctx.? as *DataValueBuilder!).pushBool(v); } }
fn bldNum(ctx: *!?, v: f64) { unsafe { (ctx.? as *DataValueBuilder!).pushNum(v); } }
fn bldStr(ctx: *!?, s: []const u8) { unsafe { (ctx.? as *DataValueBuilder!).pushStr(s); } }
fn bldBigInt(ctx: *!?, s: []const u8) { unsafe { (ctx.? as *DataValueBuilder!).pushBigInt(s); } }
fn bldTemporal(ctx: *!?, c: []const u8, s: []const u8) { unsafe { (ctx.? as *DataValueBuilder!).pushTemporal(c, s); } }
fn bldArray(ctx: *!?, n: usize) { unsafe { (ctx.? as *DataValueBuilder!).finishArray(n); } }
fn bldKey(ctx: *!?, s: []const u8) { unsafe { (ctx.? as *DataValueBuilder!).pushKey(s); } }
fn bldObject(ctx: *!?, n: usize) { unsafe { (ctx.? as *DataValueBuilder!).finishObject(n); } }

pub fn dataValueFromExprWithLimit(
    store: ExprStore, root_idx: usize, arena: *DataArena, atoms: *Interner, max_nodes: usize,
): DataValue!NotDataError {
    let builder = DataValueBuilder.init(unsafe { arena as *DataArena! }, unsafe { atoms as *Interner! });
    const sink = ValueSink{
        ctx: unsafe { &builder as *!? },
        on_undefined: &bldUndefined, on_null: &bldNull, on_boolean: &bldBool, on_number: &bldNum,
        on_string: &bldStr, on_big_int: &bldBigInt, on_temporal: &bldTemporal,
        on_array: &bldArray, on_key: &bldKey, on_object: &bldObject,
    };
    writeExprWithLimit(store, root_idx, sink, max_nodes)?;
    return builder.finish();
}

pub fn dataValueFromExpr(store: ExprStore, root_idx: usize, arena: *DataArena, atoms: *Interner): DataValue!NotDataError {
    return dataValueFromExprWithLimit(store, root_idx, arena, atoms, DEFAULT_MAX_DATA_NODES);
}

fn fnv1a64(bytes: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of bytes) { h ^= @as(u64, b); h *%= 0x100000001b3; }
    return h;
}

fn appendJsonQuoted(out: *OwnedBytes, text: []const u8) {
    out.push('"');
    for (b of text) {
        switch (b) {
            '"' => out.appendSlice("\\\""),
            '\\' => out.appendSlice("\\\\"),
            '\n' => out.appendSlice("\\n"),
            '\r' => out.appendSlice("\\r"),
            '\t' => out.appendSlice("\\t"),
            else => out.push(b),
        }
    }
    out.push('"');
}

pub fn writeJsonWithTypeOf(store: ExprStore, node_idx: usize, depth: u8, json: *OwnedBytes) {
    if (depth == 255) { json.appendSlice("{}"); return; }
    const node = store.nodes.slice()[node_idx];
    switch (node.kind) {
        .Null => json.appendSlice("null"),
        .Boolean => json.appendSlice("true"),
        .Number => json.push('0'),
        .String => json.appendSlice("\"\""),
        .Array => {
            json.push('[');
            let seen = OwnedList<u64>.init();
            const children = store.child_indices.slice()[node.span_start..node.span_start + node.span_len];
            for (cidx of children) {
                const start = json.len();
                writeJsonWithTypeOf(store, cidx, depth + 1, json);
                const hash = fnv1a64(json.slice()[start..]);
                let dup = false;
                for (h of seen.slice()) { if (h == hash) { dup = true; break; } }
                if (dup) json.len_val = start else { seen.append(hash); json.push(','); }
            }
            json.push(']');
        },
        .Object => {
            json.push('{');
            const props = store.props.slice()[node.span_start..node.span_start + node.span_len];
            for (p of props) {
                if (!p.has_key || !p.has_value) continue;
                const pk = propertyKey(store, p.key_idx) catch continue;
                const ktext = propertyKeyText(store, pk) catch continue;
                appendJsonQuoted(json, ktext.slice());
                json.push(':');
                writeJsonWithTypeOf(store, p.value_idx, depth + 1, json);
                json.push(',');
            }
            json.push('}');
        },
        else => json.appendSlice("{}"),
    }
}

pub fn verifyDataValues(): bool {
    let store = ExprStore.init();
    let arena = DataArena.init();
    let atoms = Interner.init();
    const k1 = store.addString("a");
    const props = [
        ExprProp{ has_key: true, key_idx: k1, has_value: true, value_idx: store.addNumber(1.0) },
        ExprProp{ has_key: true, key_idx: k1, has_value: true, value_idx: store.addBool(true) },
    ];
    const dv = dataValueFromExpr(store, store.addObject(props[0..]), *arena, *atoms) catch return false;
    if (dv.kind != .Object || dv.span_len != 1) return false;
    if (arena.objectSlice(dv)[0].value.kind != .Boolean || !arena.objectSlice(dv)[0].value.bool_val) return false;
    let shape = OwnedBytes.init();
    const arr_elems = [store.addNumber(1.0), store.addNumber(2.0)];
    writeJsonWithTypeOf(store, store.addArray(arr_elems[0..]), 0, *shape);
    if (!std.mem.eql(u8, shape.slice(), "[0,]")) return false;
    let log = DataLog{};
    reportNotData(*log, "config.BAD", "the --define value", .Expression);
    return log.errors == 1 && std.mem.eql(u8, log.lastMessage(), "the --define value of \"config.BAD\" is not a plain value");
}
