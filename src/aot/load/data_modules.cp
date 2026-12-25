// Source: bun-v1.5.0 src/aot/load/data_modules.rs | Eco: decouple

pub type Atom = u32;
pub type ExprId = u32;
pub type PropId = u32;
pub type StmtId = u32;

pub const FILE_NAMESPACE: []const u8 = "file";
pub const WASM_MAGIC: []const u8 = "\x00asm\x01\x00\x00\x00";

pub enum Loader: u8 { Js, Ts, Json, Toml, Wasm, File, Base64, Text }
pub enum LogKind: u8 { Err, Warn, Info }
pub enum DataFailure: u8 { InvalidText, Other }
pub enum PropKind: u8 { Init, Get, Set, Spread }
pub enum UnOp: u8 { Minus, Plus, BitNot, Not, Typeof, Void, Delete, PreInc, PreDec, PostInc, PostDec }

pub struct Location {
    file: std.array_list.Managed(u8),
    line: u32 = 0,
    column: u32 = 0,

    static fn init_with_file(allocator: std.mem.Allocator, file: []const u8): Location! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(file)?;
        return Location{ file: buf };
    }

    fn clone(allocator: std.mem.Allocator): Location! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(_.file.items)?;
        return Location{ file: buf, line: _.line, column: _.column };
    }

    ~init() { _.file.deinit(); }
}

pub struct LogMessage {
    kind: LogKind,
    text: std.array_list.Managed(u8),
    location: Location? = null,

    ~init() {
        _.text.deinit();
        if (_.location != null) _.location.?.~init();
    }
}

pub struct Log {
    allocator: std.mem.Allocator,
    msgs: std.array_list.Managed(LogMessage),
    errors: usize = 0,
    warnings: usize = 0,

    static fn init(allocator: std.mem.Allocator): Log {
        return Log{
            allocator: allocator,
            msgs: std.array_list.Managed(LogMessage).init(allocator),
        };
    }

    ~init() {
        for (*m of _.msgs.items) m.~init();
        _.msgs.deinit();
    }

    fn add_error(*_, text: []const u8, loc: Location?)! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        _.msgs.append(LogMessage{ kind: .Err, text: buf, location: loc })?;
        _.errors += 1;
    }
}

pub struct SourceFile {
    namespace: []const u8 = FILE_NAMESPACE,
    path: []const u8 = "",
    contents: []const u8 = "",
    loader: Loader = .Json,
}

pub struct IdSpan {
    start: u32 = 0,
    len: u32 = 0,
}

pub union(enum) PropKey {
    Name: Atom,
    Computed: ExprId,
    None: void,

    fn name(): Atom? {
        return switch (_) { .Name n => n, else => null };
    }
}

pub struct PropNode {
    kind: PropKind,
    key: PropKey,
    value: ExprId,
}

pub struct UnaryInfo {
    op: UnOp,
    operand: ExprId,
}

pub union(enum) ExprKind {
    Null: void,
    True: void,
    False: void,
    Number: u32,
    String: Atom,
    Unary: UnaryInfo,
    Array: IdSpan,
    Object: IdSpan,
    Other: void,
}

pub struct ExprNode {
    kind: ExprKind,
}

pub union(enum) StmtKind {
    ExportAssign: ExprId,
    ExportDefault: ExprId,
    Expr: ExprId,
    Other: void,
}

pub struct StmtNode {
    kind: StmtKind,
}

pub struct HirFile {
    allocator: std.mem.Allocator,
    has_errors: bool = false,
    has_parse_diagnostics: bool = false,
    body: IdSpan = IdSpan{},
    exprs: std.array_list.Managed(ExprNode),
    numbers: std.array_list.Managed(f64),
    props: std.array_list.Managed(PropNode),
    stmts: std.array_list.Managed(StmtNode),
    id_pool: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator): HirFile {
        return HirFile{
            allocator: allocator,
            exprs: std.array_list.Managed(ExprNode).init(allocator),
            numbers: std.array_list.Managed(f64).init(allocator),
            props: std.array_list.Managed(PropNode).init(allocator),
            stmts: std.array_list.Managed(StmtNode).init(allocator),
            id_pool: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() {
        _.exprs.deinit();
        _.numbers.deinit();
        _.props.deinit();
        _.stmts.deinit();
        _.id_pool.deinit();
    }

    fn ids_slice(span: IdSpan): []const u32 {
        const s = usize(span.start);
        const e = s + usize(span.len);
        if (e <= _.id_pool.items.len) return _.id_pool.items[s..e];
        return [];
    }
}

pub struct DataEntry {
    key: Atom,
    value_idx: usize,
}

pub struct DataSlice {
    start: usize = 0,
    len: usize = 0,
}

pub union(enum) DataValue {
    Undefined: void,
    Null: void,
    Boolean: bool,
    Number: f64,
    String: Atom,
    Array: DataSlice,
    Object: DataSlice,
}

pub struct DataPool {
    allocator: std.mem.Allocator,
    values: std.array_list.Managed(DataValue),
    array_items: std.array_list.Managed(usize),
    object_entries: std.array_list.Managed(DataEntry),

    static fn init(allocator: std.mem.Allocator): DataPool {
        return DataPool{
            allocator: allocator,
            values: std.array_list.Managed(DataValue).init(allocator),
            array_items: std.array_list.Managed(usize).init(allocator),
            object_entries: std.array_list.Managed(DataEntry).init(allocator),
        };
    }

    ~init() {
        _.values.deinit();
        _.array_items.deinit();
        _.object_entries.deinit();
    }

    fn push_value(*_, val: DataValue): usize! {
        const idx = _.values.items.len;
        _.values.append(val)?;
        return idx;
    }

    fn push_array(*_, items: []const usize): usize! {
        const start = _.array_items.items.len;
        _.array_items.appendSlice(items)?;
        return _.push_value(DataValue{ Array: DataSlice{ start: start, len: items.len } });
    }

    fn push_object(*_, entries: []const DataEntry): usize! {
        const start = _.object_entries.items.len;
        _.object_entries.appendSlice(entries)?;
        return _.push_value(DataValue{ Object: DataSlice{ start: start, len: entries.len } });
    }

    fn nesting_depth(root_idx: usize): usize {
        let depth: usize = 0;
        let cur = root_idx;
        while (cur < _.values.items.len) {
            switch (_.values.items[cur]) {
                .Array sl => {
                    depth += 1;
                    if (sl.len == 0 || sl.start >= _.array_items.items.len) break;
                    cur = _.array_items.items[sl.start];
                }
                else => break,
            }
        }
        return depth;
    }
}

pub struct HostValueBinding {
    expr: ExprId,
    data_idx: usize,
}

pub union(enum) DataModule {
    Value: usize,
    RuntimeRequire: Atom,
}

pub struct ParsedDataModule {
    hir: HirFile,
    host_values: std.array_list.Managed(HostValueBinding),
    web_assembly: std.array_list.Managed(u8)? = null,
    failure: std.array_list.Managed(u8)? = null,
    failed_at: Location? = null,

    ~init() {
        _.hir.~init();
        _.host_values.deinit();
        if (_.web_assembly != null) _.web_assembly.?.deinit();
        if (_.failure != null) _.failure.?.deinit();
        if (_.failed_at != null) _.failed_at.?.~init();
    }
}

pub fn skip_trivia(text: []const u8, start: usize): usize {
    let i = start;
    while (i < text.len) {
        const b = text[i];
        if (b == ' ' || b == '\t' || b == '\n' || b == '\r') {
            i += 1;
            continue;
        }
        if (b == '/' && i + 1 < text.len) {
            if (text[i + 1] == '/') {
                i += 2;
                while (i < text.len && text[i] != '\n' && text[i] != '\r') : (i += 1) {}
                continue;
            }
            if (text[i + 1] == '*') {
                i += 2;
                while (i + 1 < text.len && !(text[i] == '*' && text[i + 1] == '/')) : (i += 1) {}
                if (i + 1 < text.len) { i += 2; continue; }
                return text.len;
            }
        }
        break;
    }
    return i;
}

fn computed_value(values: []const usize?, expr: ExprId): usize? {
    if (expr < values.len) return values[expr];
    return null;
}

fn collect_array_items(
    allocator: std.mem.Allocator,
    hir: HirFile,
    items: IdSpan,
    values: []const usize?,
    pool: *DataPool,
): (usize?)! {
    const slice = hir.ids_slice(items);
    let item_values = std.array_list.Managed(usize).init(allocator);
    defer item_values.deinit();
    for (item of slice) {
        if (v := computed_value(values, item)) {
            item_values.append(v)?;
        } else {
            return null;
        }
    }
    const idx = pool.push_array(item_values.items)?;
    return idx;
}

fn collect_object_entries(
    allocator: std.mem.Allocator,
    hir: HirFile,
    props: IdSpan,
    values: []const usize?,
    pool: *DataPool,
): (usize?)! {
    let entries = std.array_list.Managed(DataEntry).init(allocator);
    defer entries.deinit();
    let entry_indexes = std.AutoHashMap(Atom, usize).init(allocator);
    defer entry_indexes.deinit();

    let i: u32 = 0;
    while (i < props.len) : (i += 1) {
        const pid = props.start + i;
        if (pid >= hir.props.items.len) return null;
        const prop = hir.props.items[pid];
        if (prop.kind != .Init) return null;
        const key_opt = prop.key.name();
        if (key_opt == null) return null;
        const key = key_opt.?;
        const val_opt = computed_value(values, prop.value);
        if (val_opt == null) return null;
        const val = val_opt.?;
        const gop = entry_indexes.getOrPut(key)?;
        if (gop.found_existing) {
            entries.items[gop.value_ptr.*].value_idx = val;
        } else {
            gop.value_ptr.* = entries.items.len;
            entries.append(DataEntry{ key: key, value_idx: val })?;
        }
    }
    const idx = pool.push_object(entries.items)?;
    return idx;
}

pub fn compute_json_value(
    allocator: std.mem.Allocator,
    hir: HirFile,
    pool: *DataPool,
): (usize?)! {
    let root_opt: ExprId? = null;
    for (stmt_id of hir.ids_slice(hir.body)) {
        if (stmt_id < hir.stmts.items.len) {
            switch (hir.stmts.items[stmt_id].kind) {
                .ExportAssign v => { root_opt = v; break; }
                .Expr v => { root_opt = v; break; }
                else => {},
            }
        }
    }
    if (root_opt == null) return null;
    const root = root_opt.?;

    let values = std.array_list.Managed(usize?).init(allocator);
    defer values.deinit();
    for (expr of hir.exprs.items) {
        let val: usize? = null;
        switch (expr.kind) {
            .Null => { val = pool.push_value(.Null)?; }
            .True => { val = pool.push_value(DataValue{ Boolean: true })?; }
            .False => { val = pool.push_value(DataValue{ Boolean: false })?; }
            .Number num_idx => {
                if (num_idx < hir.numbers.items.len) {
                    val = pool.push_value(DataValue{ Number: hir.numbers.items[num_idx] })?;
                }
            }
            .String text => { val = pool.push_value(DataValue{ String: text })?; }
            .Unary u => {
                if (u.op == .Minus) {
                    if (op_idx := computed_value(values.items, u.operand)) {
                        if (op_idx < pool.values.items.len) {
                            switch (pool.values.items[op_idx]) {
                                .Number n => { val = pool.push_value(DataValue{ Number: -n })?; }
                                else => {},
                            }
                        }
                    }
                }
            }
            .Array items => { val = collect_array_items(allocator, hir, items, values.items, pool)?; }
            .Object props => { val = collect_object_entries(allocator, hir, props, values.items, pool)?; }
            .Other => {},
        }
        values.append(val)?;
    }
    return computed_value(values.items, root);
}

pub fn parse_json_from_hir(
    allocator: std.mem.Allocator,
    text: []const u8,
    hir: HirFile,
    pool: *DataPool,
): (usize?)! {
    if (skip_trivia(text, 0) == text.len) return null;
    if (hir.has_errors || hir.has_parse_diagnostics) return null;
    return compute_json_value(allocator, hir, pool);
}

pub fn build_parsed_data_module(
    allocator: std.mem.Allocator,
    source: SourceFile,
    provider_ok: bool,
    provider_failure: DataFailure?,
    log: *Log,
    pool: *DataPool,
): ParsedDataModule! {
    let failure: std.array_list.Managed(u8)? = null;
    let failed_at: Location? = null;

    if (!provider_ok && provider_failure != null && provider_failure.? == .InvalidText) {
        let first_err: usize? = null;
        let i: usize = 0;
        while (i < log.msgs.items.len) : (i += 1) {
            if (log.msgs.items[i].kind == .Err) { first_err = i; break; }
        }
        if (idx := first_err) {
            let msg_copy = std.array_list.Managed(u8).init(allocator);
            errdefer msg_copy.deinit();
            msg_copy.appendSlice(log.msgs.items[idx].text.items)?;
            failure = msg_copy;
            if (loc := log.msgs.items[idx].location) {
                failed_at = loc.clone(allocator)?;
            }
            for (*m of log.msgs.items) {
                if (m.kind == .Err) m.kind = .Warn;
            }
            log.warnings += log.errors;
            log.errors = 0;
        }
    }

    for (*m of log.msgs.items) {
        if (m.location == null) {
            m.location = Location.init_with_file(allocator, source.path)?;
        }
    }

    let hir = HirFile.init(allocator);
    errdefer hir.~init();
    let host_values = std.array_list.Managed(HostValueBinding).init(allocator);
    errdefer host_values.deinit();

    if (!provider_ok) {
        const undef_idx = pool.push_value(.Undefined)?;
        const zero_idx = u32(hir.numbers.items.len);
        hir.numbers.append(0.0)?;
        const num_expr = u32(hir.exprs.items.len);
        hir.exprs.append(ExprNode{ kind: ExprKind{ Number: zero_idx } })?;
        const void_expr = u32(hir.exprs.items.len);
        hir.exprs.append(ExprNode{ kind: ExprKind{ Unary: UnaryInfo{ op: .Void, operand: num_expr } } })?;
        const stmt_id = u32(hir.stmts.items.len);
        hir.stmts.append(StmtNode{ kind: StmtKind{ ExportDefault: void_expr } })?;
        const start = u32(hir.id_pool.items.len);
        hir.id_pool.append(stmt_id)?;
        hir.body = IdSpan{ start: start, len: 1 };
        host_values.append(HostValueBinding{ expr: void_expr, data_idx: undef_idx })?;
    }

    let is_wasm = false;
    if (provider_ok) {
        if (source.loader == .Wasm) {
            is_wasm = true;
        } else if (source.loader == .File) {
            is_wasm = std.mem.startsWith(u8, source.contents, WASM_MAGIC);
        }
    }

    let web_assembly: std.array_list.Managed(u8)? = null;
    if (is_wasm) {
        let wasm_buf = std.array_list.Managed(u8).init(allocator);
        errdefer wasm_buf.deinit();
        wasm_buf.appendSlice(source.contents)?;
        web_assembly = wasm_buf;
    }

    return ParsedDataModule{
        hir: hir,
        host_values: host_values,
        web_assembly: web_assembly,
        failure: failure,
        failed_at: failed_at,
    };
}
