// Source: bun-v1.5.0 src/aot/load/react_compiler/writer.rs | Eco: decouple

pub const Atom = u32; pub const ATOM_NONE: Atom = 0;
pub const CaseId = u32; pub const ExprId = u32; pub const FnId = u32; pub const FN_NONE: FnId = 0xFFFF_FFFF;
pub const ModuleId = u32; pub const StmtId = u32; pub const STMT_NONE: StmtId = 0xFFFF_FFFF;
pub const TypeNodeId = u32;

pub const FLAG_ASYNC: u32 = 1 << 0; pub const FLAG_GENERATOR: u32 = 1 << 1; pub const FLAG_REPLACED_BODY: u32 = 1 << 2;
pub const EXPR_FLAG_REPLACED_BY_PARSER: u32 = 1 << 0;
pub const FN_FLAG_IS_ASYNC: u32 = 1 << 0; pub const FN_FLAG_IS_GENERATOR: u32 = 1 << 1;

pub enum Strictness: u8 { Sloppy, Strict }
pub enum ModuleFormat: u8 { Esm, CommonJs }
pub enum SymbolOrigin: u8 { Source, Local, NamespaceMember, ImportItem, JsxImport, MemoCacheSentinel, EarlyReturnSentinel, Outlined, ImportNamespace, RawTemplate }
pub enum NodeShape: u8 { Call, New, Member, Function, Other }
pub struct Loc { start: i32 = -1 }
pub struct TextRange { pos: u32 = 0, end: u32 = 0 }
pub struct IdList { start: u32 = 0, len: u32 = 0 }
pub struct ListAt { start: u32 = 0, len: u32 = 0, fn is_empty(): bool { return _.len == 0; } }
pub struct RangePair { start: u32, end: u32 }
pub struct BodyStartEntry { fn_id: FnId, pos: u32 }
pub struct SourceRangeEntry { start: u32, shape: NodeShape, end: u32 }
pub struct ObservedSymbol { ref_index: u32, name: []const u8, origin: SymbolOrigin }
pub struct AddedImport { path: []const u8, imported: []const u8, local_ref: u32 }
pub struct CompiledFunction {
    flags: u32, symbols: []const ObservedSymbol, import_paths: []const []const u8,
    param_count: u32, body_stmts: []const u32, outlined_stmts: []const u32,
}
pub struct SymbolBinding { name: Atom, origin: SymbolOrigin }
pub struct RangeKey { start: u32, shape: NodeShape }
pub struct TypeArgKey { pos: u32, end: u32 }
pub struct OutlinedEntry { holder: ListHolder, after_stmt: StmtId, decl: StmtId }
pub struct HolderStmtKey { holder: ListHolder, stmt: StmtId }

pub union(enum) FnBody { None: void, Expr: ExprId, Block: IdList }
pub struct HirFn { flags: u32 = 0, body: FnBody = FnBody{ None: {} }, start: u32 = 0, strictness: Strictness = .Sloppy, params: IdList = IdList{}, this_param: u32 = 0xFFFF_FFFF }
pub struct HirCase { test_expr: ExprId = 0xFFFF_FFFF, body: IdList = IdList{} }
pub struct HirModule { body: IdList = IdList{} }
pub struct HirCall { type_args: ListAt = ListAt{} }
pub union(enum) ExprKind { Ident: Atom, Call: u32, New: u32, TaggedTemplate: u32, Dot: void, Index: void, Fn: FnId, Other: void }
pub struct HirExpr { kind: ExprKind = ExprKind{ Other: {} }, pos: u32 = 0, end: u32 = 0, flags: u32 = 0 }
pub struct HirForStmt { head: StmtId = STMT_NONE, body: StmtId = STMT_NONE }
pub struct HirTryStmt { param: u32 = 0xFFFF_FFFF }
pub union(enum) StmtKind {
    Block: IdList, For: HirForStmt, ForIn: HirForStmt, ForOf: HirForStmt,
    Try: HirTryStmt, Return: ExprId, Var: void, Other: void,
}
pub struct HirStmt { kind: StmtKind = StmtKind{ Other: {} }, start: u32 = 0, loc: TextRange = TextRange{} }

pub struct FileBuilder {
    allocator: std.mem.Allocator, body: IdList = IdList{},
    exprs: std.array_list.Managed(HirExpr), stmts: std.array_list.Managed(HirStmt),
    cases: std.array_list.Managed(HirCase), fns: std.array_list.Managed(HirFn),
    modules: std.array_list.Managed(HirModule), calls: std.array_list.Managed(HirCall),
    id_pool: std.array_list.Managed(u32), body_starts: std.array_list.Managed(BodyStartEntry),
    var_locs: std.array_list.Managed(TextRange), type_count: u32 = 0,

    ~init() {
        _.exprs.deinit(); _.stmts.deinit(); _.cases.deinit(); _.fns.deinit();
        _.modules.deinit(); _.calls.deinit(); _.id_pool.deinit(); _.body_starts.deinit(); _.var_locs.deinit();
    }

    fn ids(l: IdList): []const u32 { const s = @as(usize, l.start); const e = s + @as(usize, l.len); return if (e <= _.id_pool.items.len) _.id_pool.items[s..e] else _.id_pool.items[0..0]; }
    fn list(*_, items: []const u32): IdList! { const s = @as(u32, @intCast(_.id_pool.items.len)); _.id_pool.appendSlice(items)?; return IdList{ start: s, len: @as(u32, @intCast(items.len)) }; }
    fn expr(*_, kind: ExprKind, pos: u32, end: u32): ExprId! { const id = @as(ExprId, @intCast(_.exprs.items.len)); _.exprs.append(HirExpr{ kind: kind, pos: pos, end: end })?; return id; }
    fn add_stmt_node(*_, node: HirStmt): StmtId! { const id = @as(StmtId, @intCast(_.stmts.items.len)); _.stmts.append(node)?; return id; }
    fn add_flags(*_, id: ExprId, f: u32) { _.exprs.items[id].flags |= f; }
}

pub struct UnsupportedNode { label: []const u8 }
pub err WriterError { UnsupportedNode, OutOfMemory }

pub struct FunctionContext {
    allocator: std.mem.Allocator,
    names: std.AutoHashMap(u32, SymbolBinding),
    import_paths: std.array_list.Managed(std.array_list.Managed(u8)),
    used_ranges: std.AutoHashMap(RangeKey, usize),
    has_unknown_symbol: bool = false,
    fallback_position: u32 = 0,
    last_position: u32 = 0,
    strictness: Strictness = .Sloppy,

    static fn init(allocator: std.mem.Allocator): FunctionContext {
        return FunctionContext{
            allocator: allocator,
            names: std.AutoHashMap(u32, SymbolBinding).init(allocator),
            import_paths: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            used_ranges: std.AutoHashMap(RangeKey, usize).init(allocator),
        };
    }

    ~init() {
        _.names.deinit();
        for (*p of _.import_paths.items) p.deinit();
        _.import_paths.deinit();
        _.used_ranges.deinit();
    }
}

pub union(enum) ListHolder { Block: StmtId, Case: CaseId, Function: FnId, Namespace: ModuleId }

pub union(enum) Place {
    BehindStatement: struct { holder: ListHolder, stmt: StmtId },
    TestOfCase: CaseId,
    ExpressionOfFunction: struct { fn_id: FnId, body: ExprId },
    OnlyStatementOfLoop: struct { loop_stmt: StmtId, body: StmtId },
    Head: FnId,
}

pub struct PlaceInFile { start: u32, end: u32, place: Place, around: u32 }

fn place_less_than(ctx: void, a: PlaceInFile, b: PlaceInFile): bool { * = ctx; return a.start < b.start; }
fn body_start_less_than(ctx: void, a: BodyStartEntry, b: BodyStartEntry): bool { * = ctx; return a.fn_id < b.fn_id; }
fn range_pos_less_than(ctx: void, a: TextRange, b: TextRange): bool { * = ctx; return a.pos < b.pos; }

pub struct Places {
    entries: std.array_list.Managed(PlaceInFile),
    static const NOTHING_AROUND: u32 = 0xFFFF_FFFF;

    ~init() { _.entries.deinit(); }

    static fn init(allocator: std.mem.Allocator, file: *const FileBuilder): Places! {
        let entries = std.array_list.Managed(PlaceInFile).init(allocator);
        errdefer entries.deinit();
        const na = Places.NOTHING_AROUND;
        let bi: usize = 0;
        while (bi < file.stmts.items.len) : (bi += 1) {
            const holder = ListHolder{ Block: @as(StmtId, @intCast(bi)) };
            for (st of file.ids(list_of(file, holder))) {
                const r = file.stmts.items[st].loc;
                if (r.pos < r.end) entries.append(PlaceInFile{ start: r.pos, end: r.end, place: Place{ BehindStatement: .{ .holder = holder, .stmt = st } }, around: na })?;
            }
        }
        let ci: usize = 0;
        while (ci < file.cases.items.len) : (ci += 1) {
            const cid = @as(CaseId, @intCast(ci));
            const holder = ListHolder{ Case: cid };
            const te = file.cases.items[ci].test_expr;
            if (te != 0xFFFF_FFFF) {
                const t = file.exprs.items[te];
                if (t.pos < t.end) entries.append(PlaceInFile{ start: t.pos, end: t.end, place: Place{ TestOfCase: cid }, around: na })?;
            }
            for (st of file.ids(list_of(file, holder))) {
                const r = file.stmts.items[st].loc;
                if (r.pos < r.end) entries.append(PlaceInFile{ start: r.pos, end: r.end, place: Place{ BehindStatement: .{ .holder = holder, .stmt = st } }, around: na })?;
            }
        }
        let fi: usize = 0;
        while (fi < file.fns.items.len) : (fi += 1) {
            const fid = @as(FnId, @intCast(fi));
            const holder = ListHolder{ Function: fid };
            for (st of file.ids(list_of(file, holder))) {
                const r = file.stmts.items[st].loc;
                if (r.pos < r.end) entries.append(PlaceInFile{ start: r.pos, end: r.end, place: Place{ BehindStatement: .{ .holder = holder, .stmt = st } }, around: na })?;
            }
            switch (file.fns.items[fi].body) {
                .Expr body => {
                    const b = file.exprs.items[body];
                    if (b.pos < b.end) entries.append(PlaceInFile{ start: b.pos, end: b.end, place: Place{ ExpressionOfFunction: .{ .fn_id = fid, .body = body } }, around: na })?;
                },
                else => {},
            }
            const head_end: u32 = switch (file.fns.items[fi].body) {
                .Expr body => file.exprs.items[body].pos,
                .Block => find_body_start(file.body_starts.items, fid, file.fns.items[fi].start),
                .None => file.fns.items[fi].start,
            };
            if (file.fns.items[fi].start < head_end) {
                entries.append(PlaceInFile{ start: file.fns.items[fi].start, end: head_end, place: Place{ Head: fid }, around: na })?;
            }
        }
        let mi: usize = 0;
        while (mi < file.modules.items.len) : (mi += 1) {
            const holder = ListHolder{ Namespace: @as(ModuleId, @intCast(mi)) };
            for (st of file.ids(list_of(file, holder))) {
                const r = file.stmts.items[st].loc;
                if (r.pos < r.end) entries.append(PlaceInFile{ start: r.pos, end: r.end, place: Place{ BehindStatement: .{ .holder = holder, .stmt = st } }, around: na })?;
            }
        }
        let si: usize = 0;
        while (si < file.stmts.items.len) : (si += 1) {
            const st = file.stmts.items[si];
            switch (st.kind) {
                .For f => {
                    const is_blk = switch (file.stmts.items[f.body].kind) { .Block => true, else => false };
                    if (!is_blk) {
                        const br = file.stmts.items[f.body].loc;
                        if (br.pos < br.end) entries.append(PlaceInFile{ start: br.pos, end: br.end, place: Place{ OnlyStatementOfLoop: .{ .loop_stmt = @as(StmtId, @intCast(si)), .body = f.body } }, around: na })?;
                    }
                    if (f.head != STMT_NONE) {
                        const is_var = switch (file.stmts.items[f.head].kind) { .Var => true, else => false };
                        if (is_var && st.loc.pos < file.stmts.items[f.body].loc.pos) {
                            entries.append(PlaceInFile{ start: st.loc.pos, end: file.stmts.items[f.body].loc.pos, place: Place{ Head: FN_NONE }, around: na })?;
                        }
                    }
                },
                .ForIn f => {
                    const is_blk = switch (file.stmts.items[f.body].kind) { .Block => true, else => false };
                    if (!is_blk) {
                        const br = file.stmts.items[f.body].loc;
                        if (br.pos < br.end) entries.append(PlaceInFile{ start: br.pos, end: br.end, place: Place{ OnlyStatementOfLoop: .{ .loop_stmt = @as(StmtId, @intCast(si)), .body = f.body } }, around: na })?;
                    }
                    if (f.head != STMT_NONE) {
                        const is_var = switch (file.stmts.items[f.head].kind) { .Var => true, else => false };
                        if (is_var && st.loc.pos < file.stmts.items[f.body].loc.pos) {
                            entries.append(PlaceInFile{ start: st.loc.pos, end: file.stmts.items[f.body].loc.pos, place: Place{ Head: FN_NONE }, around: na })?;
                        }
                    }
                },
                .ForOf f => {
                    const is_blk = switch (file.stmts.items[f.body].kind) { .Block => true, else => false };
                    if (!is_blk) {
                        const br = file.stmts.items[f.body].loc;
                        if (br.pos < br.end) entries.append(PlaceInFile{ start: br.pos, end: br.end, place: Place{ OnlyStatementOfLoop: .{ .loop_stmt = @as(StmtId, @intCast(si)), .body = f.body } }, around: na })?;
                    }
                    if (f.head != STMT_NONE) {
                        const is_var = switch (file.stmts.items[f.head].kind) { .Var => true, else => false };
                        if (is_var && st.loc.pos < file.stmts.items[f.body].loc.pos) {
                            entries.append(PlaceInFile{ start: st.loc.pos, end: file.stmts.items[f.body].loc.pos, place: Place{ Head: FN_NONE }, around: na })?;
                        }
                    }
                },
                .Try t => {
                    if (t.param != 0xFFFF_FFFF && t.param < file.var_locs.items.len) {
                        const pr = file.var_locs.items[t.param];
                        if (pr.pos < pr.end) entries.append(PlaceInFile{ start: pr.pos, end: pr.end, place: Place{ Head: FN_NONE }, around: na })?;
                    }
                },
                else => {},
            }
        }
        const empty_ctx: void = undefined;
        std.mem.sort(PlaceInFile, entries.items, empty_ctx, place_less_than);
        let open = std.array_list.Managed(u32).init(allocator);
        defer open.deinit();
        let idx: usize = 0;
        while (idx < entries.items.len) : (idx += 1) {
            const start = entries.items[idx].start;
            while (open.items.len > 0 && entries.items[open.items[open.items.len - 1]].end <= start) {
                * = open.pop();
            }
            entries.items[idx].around = if (open.items.len > 0) open.items[open.items.len - 1] else na;
            open.append(@as(u32, @intCast(idx)))?;
        }
        return Places{ entries: entries };
    }

    fn find_innermost_around(function: FnId, position: u32): usize? {
        let lo: usize = 0; let hi: usize = _.entries.items.len;
        while (lo < hi) { const m = lo + (hi - lo) / 2; if (_.entries.items[m].start <= position) lo = m + 1 else hi = m; }
        if (lo == 0) return null;
        let at: usize = lo - 1;
        while (true) {
            const found = _.entries.items[at];
            const is_own_head = switch (found.place) { .Head of_fn => of_fn == function, else => false };
            if (position < found.end && !is_own_head) return at;
            if (found.around == Places.NOTHING_AROUND) return null;
            at = found.around;
        }
    }
}

fn find_body_start(starts: []const BodyStartEntry, fid: FnId, fallback: u32): u32 {
    let lo: usize = 0; let hi: usize = starts.len;
    while (lo < hi) {
        const m = lo + (hi - lo) / 2;
        if (starts[m].fn_id < fid) lo = m + 1 else if (starts[m].fn_id > fid) hi = m else return starts[m].pos;
    }
    return fallback;
}

fn list_of(file: *const FileBuilder, holder: ListHolder): IdList {
    return switch (holder) {
        .Block b => switch (file.stmts.items[b].kind) { .Block l => l, else => IdList{} },
        .Case c => file.cases.items[c].body,
        .Function f => switch (file.fns.items[f].body) { .Block l => l, else => IdList{} },
        .Namespace n => file.modules.items[n].body,
    };
}

fn source_range_less_than(ctx: void, a: SourceRangeEntry, b: SourceRangeEntry): bool {
    * = ctx;
    if (a.start != b.start) return a.start < b.start;
    const sa = @intFromEnum(a.shape); const sb = @intFromEnum(b.shape);
    if (sa != sb) return sa < sb;
    return a.end < b.end;
}

pub struct SourceRanges {
    ranges: std.array_list.Managed(SourceRangeEntry),
    ~init() { _.ranges.deinit(); }

    static fn init(allocator: std.mem.Allocator, file: *const FileBuilder): SourceRanges! {
        let ranges = std.array_list.Managed(SourceRangeEntry).init(allocator);
        errdefer ranges.deinit();
        ranges.ensureTotalCapacity(file.exprs.items.len)?;
        for (expr of file.exprs.items) {
            const shape: NodeShape = switch (expr.kind) {
                .Call => .Call, .TaggedTemplate => .Call, .New => .New,
                .Dot => .Member, .Index => .Member, .Fn => .Function, else => .Other,
            };
            ranges.append(SourceRangeEntry{ start: expr.pos, shape: shape, end: expr.end })?;
        }
        const empty_ctx: void = undefined;
        std.mem.sort(SourceRangeEntry, ranges.items, empty_ctx, source_range_less_than);
        return SourceRanges{ ranges: ranges };
    }

    fn not_before(start: u32, shape: NodeShape): []const SourceRangeEntry {
        const target_shape = @intFromEnum(shape);
        let lo: usize = 0; let hi: usize = _.ranges.items.len;
        while (lo < hi) {
            const m = lo + (hi - lo) / 2;
            const r = _.ranges.items[m];
            const rs = @intFromEnum(r.shape);
            if (r.start < start || (r.start == start && rs < target_shape)) lo = m + 1 else hi = m;
        }
        return _.ranges.items[lo..];
    }

    fn first_starting_at(start: u32, shape: NodeShape): SourceRangeEntry? {
        const rest = _.not_before(start, shape);
        if (rest.len > 0 && rest[0].start == start && rest[0].shape == shape) return rest[0];
        return null;
    }

    fn starting_at(start: u32, shape: NodeShape): []const SourceRangeEntry {
        const rest = _.not_before(start, shape);
        let len: usize = 0;
        while (len < rest.len && rest[len].start == start && rest[len].shape == shape) : (len += 1) {}
        return rest[0..len];
    }
}

fn top_level_statements_by_position(allocator: std.mem.Allocator, file: *const FileBuilder): std.array_list.Managed(TextRange)! {
    let ranges = std.array_list.Managed(TextRange).init(allocator);
    errdefer ranges.deinit();
    for (id of file.ids(file.body)) ranges.append(file.stmts.items[id].loc)?;
    const empty_ctx: void = undefined;
    std.mem.sort(TextRange, ranges.items, empty_ctx, range_pos_less_than);
    return ranges;
}

fn find_written_type_arguments(allocator: std.mem.Allocator, file: *const FileBuilder): std.AutoHashMap(TypeArgKey, ListAt)! {
    let found = std.AutoHashMap(TypeArgKey, ListAt).init(allocator);
    errdefer found.deinit();
    for (expr of file.exprs.items) {
        const cid_opt: u32? = switch (expr.kind) { .Call c => c, .New c => c, .TaggedTemplate c => c, else => null };
        if (cid := cid_opt) {
            const ta = file.calls.items[cid].type_args;
            if (!ta.is_empty()) found.put(TypeArgKey{ pos: expr.pos, end: expr.end }, ta)?;
        }
    }
    return found;
}

pub struct TreeWriter {
    allocator: std.mem.Allocator,
    file: FileBuilder,
    function: FunctionContext,
    written_type_arguments: std.AutoHashMap(TypeArgKey, ListAt),
    source_ranges: SourceRanges,
    item_names: std.AutoHashMap(u32, Atom),
    top_level_statements: std.array_list.Managed(TextRange),
    places: Places? = null,
    outlined_top_level: std.array_list.Managed(StmtId),
    outlined_into_lists: std.array_list.Managed(OutlinedEntry),
    new_body_starts: std.array_list.Managed(BodyStartEntry),
    next_atom: Atom = 1,
    last_error_node: []const u8 = "",

    static fn init(allocator: std.mem.Allocator, move file: FileBuilder): TreeWriter! {
        let wta = find_written_type_arguments(allocator, &file)?;
        errdefer wta.deinit();
        let sr = SourceRanges.init(allocator, &file)?;
        errdefer sr.~init();
        let tls = top_level_statements_by_position(allocator, &file)?;
        errdefer tls.deinit();
        return TreeWriter{
            allocator: allocator, file: file, function: FunctionContext.init(allocator),
            written_type_arguments: wta, source_ranges: sr,
            item_names: std.AutoHashMap(u32, Atom).init(allocator),
            top_level_statements: tls,
            outlined_top_level: std.array_list.Managed(StmtId).init(allocator),
            outlined_into_lists: std.array_list.Managed(OutlinedEntry).init(allocator),
            new_body_starts: std.array_list.Managed(BodyStartEntry).init(allocator),
        };
    }

    ~init() {
        _.file.~init(); _.function.~init(); _.written_type_arguments.deinit();
        _.source_ranges.~init(); _.item_names.deinit(); _.top_level_statements.deinit();
        if (p := _.places) p.~init();
        _.outlined_top_level.deinit(); _.outlined_into_lists.deinit(); _.new_body_starts.deinit();
    }

    fn replace_function(*_, function: FnId, compiled: *const CompiledFunction): void!WriterError {
        let new_ctx = _.create_function_context(function, compiled)?;
        _.function.~init();
        _.function = new_ctx;
        let statements = std.array_list.Managed(StmtId).init(_.allocator);
        defer statements.deinit();
        statements.appendSlice(compiled.body_stmts)?;
        for (decl of compiled.outlined_stmts) {
            const placed_opt = _.write_outlined_function(decl, function)?;
            if (placed := placed_opt) statements.append(placed)?;
        }
        const body = _.file.list(statements.items)?;
        if (_.function.has_unknown_symbol) { _.last_error_node = "symbol without a name"; return error.UnsupportedNode; }
        _.add_body_start(function)?;
        const is_async = (compiled.flags & FN_FLAG_IS_ASYNC) != 0;
        const is_generator = (compiled.flags & FN_FLAG_IS_GENERATOR) != 0;
        let flags = _.file.fns.items[function].flags;
        if (is_async) flags |= FLAG_ASYNC else flags &= ~FLAG_ASYNC;
        if (is_generator) flags |= FLAG_GENERATOR else flags &= ~FLAG_GENERATOR;
        flags |= FLAG_REPLACED_BODY;
        _.file.fns.items[function].flags = flags;
        _.file.fns.items[function].body = FnBody{ Block: body };
    }

    fn finish(*_, format: ModuleFormat)! {
        * = format;
        _.lay_outlined_functions_into_lists()?;
        _.file.body_starts.appendSlice(_.new_body_starts.items)?;
        _.new_body_starts.clearRetainingCapacity();
        const empty_ctx: void = undefined;
        std.mem.sort(BodyStartEntry, _.file.body_starts.items, empty_ctx, body_start_less_than);
    }

    fn type_arguments_of_call(range: RangePair): ListAt {
        return _.written_type_arguments.get(TypeArgKey{ pos: range.start, end: range.end }) ?? ListAt{};
    }

    fn name_of(*_, ref_index: u32): Atom {
        if (entry := _.function.names.get(ref_index)) {
            if (entry.name != ATOM_NONE) return entry.name;
        }
        _.function.has_unknown_symbol = true;
        return ATOM_NONE;
    }

    fn origin_of(ref_index: u32): SymbolOrigin {
        if (entry := _.function.names.get(ref_index)) return entry.origin;
        return .Source;
    }

    fn range_of(*_, loc: Loc): RangePair! { return _.range_of_shape(loc, .Other); }

    fn range_of_shape(*_, loc: Loc, shape: NodeShape): RangePair! {
        const fb = _.function.fallback_position;
        const r = _.source_range_of(loc, shape)?;
        return r ?? RangePair{ start: fb, end: fb };
    }

    fn identifier(*_, ref_index: u32, loc: Loc): ExprId! {
        const last = _.function.last_position;
        const r = (_.source_range_of(loc, .Other)?) ?? RangePair{ start: last, end: last };
        const name = _.name_of(ref_index);
        const id = _.file.expr(ExprKind{ Ident: name }, r.start, r.end)?;
        _.file.add_flags(id, EXPR_FLAG_REPLACED_BY_PARSER);
        return id;
    }

    fn any_type(*_, position: u32): TypeNodeId { * = position; const id = _.file.type_count; _.file.type_count += 1; return id; }

    fn source_range_of(*_, loc: Loc, shape: NodeShape): (RangePair?)! {
        if (loc.start < 0) return null;
        const start = @as(u32, @intCast(loc.start));
        let found: SourceRangeEntry? = null;
        switch (shape) {
            .Call => {
                const ranges = _.source_ranges.starting_at(start, shape);
                const key = RangeKey{ start: start, shape: shape };
                const used = (_.function.used_ranges.get(key) ?? 0) + 1;
                _.function.used_ranges.put(key, used)?;
                if (ranges.len > 0) found = ranges[@min(used - 1, ranges.len - 1)];
            },
            .New => {
                const ranges = _.source_ranges.starting_at(start, shape);
                const key = RangeKey{ start: start, shape: shape };
                const used = (_.function.used_ranges.get(key) ?? 0) + 1;
                _.function.used_ranges.put(key, used)?;
                if (ranges.len > 0) found = ranges[@min(used - 1, ranges.len - 1)];
            },
            .Member => {
                const ranges = _.source_ranges.starting_at(start, shape);
                const key = RangeKey{ start: start, shape: shape };
                const used = (_.function.used_ranges.get(key) ?? 0) + 1;
                _.function.used_ranges.put(key, used)?;
                if (ranges.len > 0) found = ranges[@min(used - 1, ranges.len - 1)];
            },
            .Function => { found = _.source_ranges.first_starting_at(start, shape); },
            .Other => { found = _.source_ranges.first_starting_at(start, shape); },
        }
        return RangePair{ start: start, end: if (r := found) r.end else start };
    }

    fn create_function_context(*_, function: FnId, compiled: *const CompiledFunction): FunctionContext! {
        const record = _.file.fns.items[function];
        let ctx = FunctionContext.init(_.allocator);
        errdefer ctx.~init();
        for (sym of compiled.symbols) {
            const name = _.resolve_symbol_name(sym)?;
            ctx.names.put(sym.ref_index, SymbolBinding{ name: name, origin: sym.origin })?;
        }
        for (p of compiled.import_paths) {
            let copy = std.array_list.Managed(u8).init(_.allocator);
            errdefer copy.deinit();
            copy.appendSlice(p)?;
            ctx.import_paths.append(copy)?;
        }
        ctx.last_position = _.last_position_of_top_level_statement_at(record.start);
        ctx.fallback_position = record.start;
        ctx.strictness = record.strictness;
        return ctx;
    }

    fn last_position_of_top_level_statement_at(position: u32): u32 {
        const stmts = _.top_level_statements.items;
        let lo: usize = 0; let hi: usize = stmts.len;
        while (lo < hi) { const m = lo + (hi - lo) / 2; if (stmts[m].end <= position) lo = m + 1 else hi = m; }
        if (lo < stmts.len && stmts[lo].pos <= position && stmts[lo].end > 0) return stmts[lo].end - 1;
        return position;
    }

    fn resolve_symbol_name(*_, symbol: ObservedSymbol): Atom! {
        switch (symbol.origin) {
            .Source => { const a = _.next_atom; _.next_atom += 1; return a; },
            .Local => { const a = _.next_atom; _.next_atom += 1; return a; },
            .NamespaceMember => { const a = _.next_atom; _.next_atom += 1; return a; },
            else => {
                if (existing := _.item_names.get(symbol.ref_index)) return existing;
                const a = _.next_atom;
                _.next_atom += 1;
                _.item_names.put(symbol.ref_index, a)?;
                return a;
            },
        }
    }

    fn write_outlined_function(*_, declaration: StmtId, outlined_from: FnId): (StmtId?)! {
        const place_opt = _.find_place_around(outlined_from)?;
        if (place := place_opt) {
            switch (place) {
                .Head => return declaration,
                .TestOfCase cid => _.outlined_into_lists.append(OutlinedEntry{ holder: ListHolder{ Case: cid }, after_stmt: STMT_NONE, decl: declaration })?,
                .BehindStatement bs => _.outlined_into_lists.append(OutlinedEntry{ holder: bs.holder, after_stmt: bs.stmt, decl: declaration })?,
                else => unreachable,
            }
            return null;
        }
        _.outlined_top_level.append(declaration)?;
        return null;
    }

    fn find_place_around(*_, function: FnId): (Place?)! {
        if (_.places == null) _.places = Places.init(_.allocator, &_.file)?;
        if (*p := _.places) {
            const at_opt = p.find_innermost_around(function, _.file.fns.items[function].start);
            if (at := at_opt) {
                switch (p.entries.items[at].place) {
                    .ExpressionOfFunction ef => {
                        _.add_body_start(ef.fn_id)?;
                        const e = _.file.exprs.items[ef.body];
                        const returned = _.file.add_stmt_node(HirStmt{ kind: StmtKind{ Return: ef.body }, start: e.pos, loc: TextRange{ pos: e.pos, end: e.end } })?;
                        const single: [1]u32 = [returned];
                        _.file.fns.items[ef.fn_id].body = FnBody{ Block: _.file.list(single[0..])? };
                        p.entries.items[at].place = Place{ BehindStatement: .{ .holder = ListHolder{ Function: ef.fn_id }, .stmt = returned } };
                    },
                    .OnlyStatementOfLoop ol => {
                        const single: [1]u32 = [ol.body];
                        const written = _.file.stmts.items[ol.body];
                        const blk = _.file.add_stmt_node(HirStmt{ kind: StmtKind{ Block: _.file.list(single[0..])? }, start: written.start, loc: written.loc })?;
                        switch (_.file.stmts.items[ol.loop_stmt].kind) {
                            .For f => { let nf = f; nf.body = blk; _.file.stmts.items[ol.loop_stmt].kind = StmtKind{ For: nf }; },
                            .ForIn f => { let nf = f; nf.body = blk; _.file.stmts.items[ol.loop_stmt].kind = StmtKind{ ForIn: nf }; },
                            .ForOf f => { let nf = f; nf.body = blk; _.file.stmts.items[ol.loop_stmt].kind = StmtKind{ ForOf: nf }; },
                            else => unreachable,
                        }
                        p.entries.items[at].place = Place{ BehindStatement: .{ .holder = ListHolder{ Block: blk }, .stmt = ol.body } };
                    },
                    else => {},
                }
                return p.entries.items[at].place;
            }
        }
        return null;
    }

    fn lay_outlined_functions_into_lists(*_)! {
        let holders = std.array_list.Managed(ListHolder).init(_.allocator);
        defer holders.deinit();
        let seen = std.AutoHashMap(ListHolder, void).init(_.allocator);
        defer seen.deinit();
        let outlined = std.AutoHashMap(HolderStmtKey, std.array_list.Managed(StmtId)).init(_.allocator);
        defer {
            let it = outlined.valueIterator();
            while (v := it.next()) v.deinit();
            outlined.deinit();
        }
        for (entry of _.outlined_into_lists.items) {
            if (!seen.contains(entry.holder)) {
                seen.put(entry.holder, undefined)?;
                holders.append(entry.holder)?;
            }
            const key = HolderStmtKey{ holder: entry.holder, stmt: entry.after_stmt };
            const gop = outlined.getOrPut(key)?;
            if (!gop.found_existing) gop.value_ptr.* = std.array_list.Managed(StmtId).init(_.allocator);
            gop.value_ptr.append(entry.decl)?;
        }
        _.outlined_into_lists.clearRetainingCapacity();
        for (holder of holders.items) {
            let stmts = std.array_list.Managed(StmtId).init(_.allocator);
            defer stmts.deinit();
            if (front := outlined.get(HolderStmtKey{ holder: holder, stmt: STMT_NONE })) stmts.appendSlice(front.items)?;
            for (st of _.file.ids(list_of(&_.file, holder))) {
                stmts.append(st)?;
                if (behind := outlined.get(HolderStmtKey{ holder: holder, stmt: st })) stmts.appendSlice(behind.items)?;
            }
            const list_id = _.file.list(stmts.items)?;
            switch (holder) {
                .Block b => _.file.stmts.items[b].kind = StmtKind{ Block: list_id },
                .Case c => _.file.cases.items[c].body = list_id,
                .Function f => _.file.fns.items[f].body = FnBody{ Block: list_id },
                .Namespace n => _.file.modules.items[n].body = list_id,
            }
        }
    }

    fn add_body_start(*_, function: FnId)! {
        switch (_.file.fns.items[function].body) {
            .Expr expr_id => _.new_body_starts.append(BodyStartEntry{ fn_id: function, pos: _.file.exprs.items[expr_id].pos })?,
            else => {},
        }
    }
}
