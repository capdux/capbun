// Source: bun-v1.5.0 src/aot/load/known_evaluations.rs | Eco: decouple

pub type Atom = u32;
pub type CallId = u32;
pub type ExprId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type StmtId = u32;
pub type ParamId = u32;
pub type PatId = u32;
pub type TypeNodeId = u32;

pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const MAX_NESTED_TEXTS: u32 = 8;
pub const TEXT_PER_SOURCE: usize = 8;
pub const KNOWN_EVAL: Atom = 1;
pub const KNOWN_FUNCTION: Atom = 2;
pub const KNOWN_GLOBAL_THIS: Atom = 3;
pub const KNOWN_REQUIRE: Atom = 4;
pub const KNOWN_MODULE: Atom = 5;
pub const KNOWN_EXPORTS: Atom = 6;
pub const KNOWN_ARGUMENTS: Atom = 7;

pub const FUNCTION_OF_SCRIPT_BEFORE: []const u8 = "function () {";
pub const FUNCTION_OF_SCRIPT_AFTER: []const u8 = "\n}";
pub const FUNCTION_OF_CALL: []const u8 = "()=>";

pub enum Chain: u8 { No, Optional }
pub enum BinOp: u8 { Comma, Other }
pub enum UnOp: u8 { PreInc, PreDec, PostInc, PostDec, Other }
pub enum FnKind: u8 { Arrow, Decl, Expr, Method }
pub enum SignatureKind: u8 { Call, Construct }
pub enum EvaluatingKind: u8 { DirectEval, IndirectEval, Function }
pub enum TreeChange: u8 { Unchanged, Changed }
pub enum AppendedKind: u8 { Script, Strict, Sloppy }

pub enum TextForm: u8 {
    Function, Expression, Call, Script,

    fn kind(): EvaluatingKind {
        return switch (_) {
            .Function => .Function,
            .Expression, .Call => .DirectEval,
            .Script => .IndirectEval,
        };
    }
}

pub struct TextRange { pos: u32 = 0, end: u32 = 0 }
pub struct IdSpan { start: u32 = 0, len: u32 = 0, fn is_empty(): bool { return _.len == 0; } }
pub struct CallNode { callee: ExprId, args: IdSpan, chain: Chain = .No }
pub struct DotInfo { obj: ExprId, name: Atom, chain: Chain }
pub struct BinaryInfo { op: BinOp, left: ExprId, right: ExprId }
pub struct AssignInfo { has_op: bool, target: ExprId, value: ExprId }
pub struct UnaryInfo { op: UnOp, operand: ExprId }
pub struct RegexInfo { pattern: Atom, flags: Atom }

pub union(enum) ExprKind {
    Ident: Atom, Dot: DotInfo, Binary: BinaryInfo, Assign: AssignInfo, Unary: UnaryInfo,
    Call: CallId, New: CallId, Fn: FnId, Class: ClassId, As: ExprId, Satisfies: ExprId,
    AsConst: ExprId, NonNull: ExprId, Regex: RegexInfo, This: void, NewTarget: u32,
    Super: void, Other: void,
}

pub struct ExprNode { kind: ExprKind, pos: u32 = 0, end: u32 = 0 }
pub union(enum) PatKind { Ident: Atom, Other: void }
pub struct PatNode { kind: PatKind }
pub struct VarDeclNode { pat: PatId, init_expr: ExprId = ID_NONE }
pub struct ParamNode { pat: PatId, default_expr: ExprId = ID_NONE, loc: TextRange = TextRange{} }
pub union(enum) FnBody { None: void, Expr: ExprId, Block: IdSpan }

pub struct FuncNode {
    kind: FnKind = .Expr, params: IdSpan = IdSpan{}, body: FnBody = .None,
    anchor: u32 = 0, start: u32 = 0, strict: bool = false,
    fn is_strict(): bool { return _.strict; }
}

pub struct ClassNode { text_start: u32 = 0 }
pub union(enum) StmtKind { Expr: ExprId, Return: ExprId, Class: ClassId, ForIn: StmtId, ForOf: StmtId, Other: void }
pub struct StmtNode { kind: StmtKind, start: u32 = 0, loc: TextRange = TextRange{} }
pub struct ImportedConstant { is_string: bool = false, text: Atom = 0 }
pub struct CodeBeside { path: []const u8 = "" }
pub struct AppendedExpression { start: u32, end: u32, kind: AppendedKind }
pub struct TextPlace { text_start: u32, end: u32 }
pub struct RawCallHit { pos: u32, call: CallId, kind: EvaluatingKind }
pub struct FnRange { start: u32, end: u32, func: FnId }
pub struct OpenFn { end: u32, func: FnId }
pub struct ClassRange { start: u32, end: u32 }

pub struct KnownEvaluation {
    call: CallId, function: ExprId, first_expression: ExprId, args_span: IdSpan,
    start: u32, end: u32, text_start: u32, kind: EvaluatingKind,
}

pub struct AtomTable {
    allocator: std.mem.Allocator,
    entries: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator): AtomTable {
        return AtomTable{ allocator: allocator, entries: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator) };
    }

    ~init() { for (*e of _.entries.items) e.deinit(); _.entries.deinit(); }

    fn bytes(atom: Atom): []const u8 { return if (atom < _.entries.items.len) _.entries.items[atom].items else ""; }

    fn intern(*_, text: []const u8): Atom! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].items, text)) return u32(i);
        }
        let copy = std.array_list.Managed(u8).init(_.allocator);
        errdefer copy.deinit();
        copy.appendSlice(text)?;
        const id = u32(_.entries.items.len);
        _.entries.append(copy)?;
        return id;
    }
}

pub struct HirFile {
    allocator: std.mem.Allocator,
    text: std.array_list.Managed(u8),
    source_len: usize = 0,
    has_errors: bool = false,
    ran_out_of_stack: bool = false,
    is_strict_flag: bool = false,
    is_js_flag: bool = true,
    exprs: std.array_list.Managed(ExprNode),
    calls: std.array_list.Managed(CallNode),
    pats: std.array_list.Managed(PatNode),
    var_decls: std.array_list.Managed(VarDeclNode),
    params: std.array_list.Managed(ParamNode),
    fns: std.array_list.Managed(FuncNode),
    classes: std.array_list.Managed(ClassNode),
    stmts: std.array_list.Managed(StmtNode),
    id_pool: std.array_list.Managed(u32),
    imported_constants: std.array_list.Managed(ImportedConstant),
    known_evaluations: std.array_list.Managed(KnownEvaluation),

    static fn init(allocator: std.mem.Allocator): HirFile {
        return HirFile{
            allocator: allocator,
            text: std.array_list.Managed(u8).init(allocator),
            exprs: std.array_list.Managed(ExprNode).init(allocator),
            calls: std.array_list.Managed(CallNode).init(allocator),
            pats: std.array_list.Managed(PatNode).init(allocator),
            var_decls: std.array_list.Managed(VarDeclNode).init(allocator),
            params: std.array_list.Managed(ParamNode).init(allocator),
            fns: std.array_list.Managed(FuncNode).init(allocator),
            classes: std.array_list.Managed(ClassNode).init(allocator),
            stmts: std.array_list.Managed(StmtNode).init(allocator),
            id_pool: std.array_list.Managed(u32).init(allocator),
            imported_constants: std.array_list.Managed(ImportedConstant).init(allocator),
            known_evaluations: std.array_list.Managed(KnownEvaluation).init(allocator),
        };
    }

    ~init() {
        _.text.deinit(); _.exprs.deinit(); _.calls.deinit(); _.pats.deinit();
        _.var_decls.deinit(); _.params.deinit(); _.fns.deinit(); _.classes.deinit();
        _.stmts.deinit(); _.id_pool.deinit(); _.imported_constants.deinit(); _.known_evaluations.deinit();
    }

    fn is_strict(): bool { return _.is_strict_flag; }
    fn is_js(): bool { return _.is_js_flag; }
    fn written_text_end(): usize { return if (_.source_len > 0) _.source_len else _.text.items.len; }

    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr;
        while (cur < _.exprs.items.len) {
            switch (_.exprs.items[cur].kind) {
                .As inner => { cur = inner; }
                .Satisfies inner => { cur = inner; }
                .AsConst inner => { cur = inner; }
                .NonNull inner => { cur = inner; }
                else => return cur,
            }
        }
        return cur;
    }

    fn ids_slice(span: IdSpan): []const u32 {
        const s = usize(span.start);
        const e = s + usize(span.len);
        return if (e <= _.id_pool.items.len) _.id_pool.items[s..e] else [];
    }

    fn add_id_list(*_, items: []const u32): IdSpan! {
        const start = u32(_.id_pool.items.len);
        _.id_pool.appendSlice(items)?;
        return IdSpan{ start: start, len: u32(items.len) };
    }
}

pub struct EvaluatingCall {
    call: CallId, kind: EvaluatingKind, functions: std.array_list.Managed(FnId),
    ~init() { _.functions.deinit(); }
}

pub struct FoundText {
    call: CallId, arguments: std.array_list.Managed(std.array_list.Managed(u8)),
    ~init() { for (*a of _.arguments.items) a.deinit(); _.arguments.deinit(); }
}

pub struct EvaluatedText {
    call: CallId, form: TextForm,
    arguments: std.array_list.Managed(std.array_list.Managed(u8)),
    text: std.array_list.Managed(u8),
    ~init() { for (*a of _.arguments.items) a.deinit(); _.arguments.deinit(); _.text.deinit(); }
}

pub fn may_need_scope_around(code: []const u8): bool {
    return std.mem.indexOf(u8, code, "#") != null || std.mem.indexOf(u8, code, "eval") != null;
}

fn is_ident_part(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_' || b == '$';
}

fn is_ascii_ws(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0C;
}

fn trim_ascii_start(text: []const u8): []const u8 {
    let i: usize = 0;
    while (i < text.len && is_ascii_ws(text[i])) : (i += 1) {}
    return text[i..];
}

fn trim_ascii(text: []const u8): []const u8 {
    let s = trim_ascii_start(text);
    while (s.len > 0 && is_ascii_ws(s[s.len - 1])) s = s[0..s.len - 1];
    return s;
}

fn declares_name(hir: HirFile, target: Atom): bool {
    for (d of hir.var_decls.items) {
        if (d.pat < hir.pats.items.len) {
            switch (hir.pats.items[d.pat].kind) { .Ident n => { if (n == target) return true; } else => {} }
        }
    }
    return false;
}

fn is_indirect_eval(hir: HirFile, callee: ExprId): bool {
    if (callee >= hir.exprs.items.len) return false;
    switch (hir.exprs.items[callee].kind) {
        .Binary b => return b.op == .Comma && is_eval_itself(hir, b.right),
        .Dot d => {
            if (d.name == KNOWN_EVAL && d.chain == .No) {
                const obj = hir.skip_type_assertions(d.obj);
                if (obj < hir.exprs.items.len) {
                    return switch (hir.exprs.items[obj].kind) { .Ident n => n == KNOWN_GLOBAL_THIS, else => false };
                }
            }
            return false;
        }
        else => return false,
    }
}

fn is_eval_itself(hir: HirFile, expr: ExprId): bool {
    const e = hir.skip_type_assertions(expr);
    if (e >= hir.exprs.items.len) return false;
    const direct = switch (hir.exprs.items[e].kind) { .Ident n => n == KNOWN_EVAL, else => false };
    return direct || is_indirect_eval(hir, e);
}

fn find_names_of_eval(allocator: std.mem.Allocator, hir: HirFile): std.AutoHashMap(Atom, void)! {
    let names = std.AutoHashMap(Atom, void).init(allocator);
    errdefer names.deinit();
    for (d of hir.var_decls.items) {
        if (d.init_expr == ID_NONE || d.pat >= hir.pats.items.len) continue;
        switch (hir.pats.items[d.pat].kind) {
            .Ident name => { if (is_eval_itself(hir, d.init_expr)) names.put(name, undefined)?; }
            else => {},
        }
    }
    for (expr of hir.exprs.items) {
        switch (expr.kind) {
            .Assign a => {
                if (!a.has_op && a.target < hir.exprs.items.len) {
                    switch (hir.exprs.items[a.target].kind) {
                        .Ident name => { if (is_eval_itself(hir, a.value)) names.put(name, undefined)?; }
                        else => {},
                    }
                }
            }
            else => {},
        }
    }
    * = names.remove(KNOWN_EVAL);
    return names;
}

fn start_of_code(hir: HirFile, func_id: FnId): u32 {
    const f = hir.fns.items[func_id];
    if (f.kind == .Arrow) return f.start;
    return if (f.anchor > f.start) f.anchor else f.start;
}

fn end_of_parameters(hir: HirFile, func_id: FnId): u32? {
    const f = hir.fns.items[func_id];
    if (f.params.len == 0) return null;
    if (f.kind == .Arrow) return f.anchor;
    const last_idx = f.params.start + f.params.len - 1;
    if (last_idx >= hir.params.items.len) return null;
    const last = hir.params.items[last_idx];
    const def_end: u32 = if (last.default_expr != ID_NONE && last.default_expr < hir.exprs.items.len) hir.exprs.items[last.default_expr].end else 0;
    return if (def_end > last.loc.end) def_end else last.loc.end;
}

fn end_of_body(hir: HirFile, func_id: FnId): u32? {
    const f = hir.fns.items[func_id];
    switch (f.body) {
        .None => return null,
        .Expr expr => return if (expr < hir.exprs.items.len) hir.exprs.items[expr].end else null,
        .Block stmts => {
            const slice = hir.ids_slice(stmts);
            if (slice.len > 0) {
                const last = slice[slice.len - 1];
                if (last < hir.stmts.items.len) return hir.stmts.items[last].loc.end;
            }
            return end_of_parameters(hir, func_id);
        }
    }
}

pub fn find_evaluating_calls(allocator: std.mem.Allocator, hir: HirFile): std.array_list.Managed(EvaluatingCall)! {
    let result = std.array_list.Managed(EvaluatingCall).init(allocator);
    errdefer { for (*ec of result.items) ec.~init(); result.deinit(); }
    let found = std.array_list.Managed(RawCallHit).init(allocator);
    defer found.deinit();
    let names_of_eval = find_names_of_eval(allocator, hir)?;
    defer names_of_eval.deinit();

    for (expr of hir.exprs.items) {
        let call_id: CallId = 0;
        let inv: SignatureKind = .Call;
        switch (expr.kind) {
            .Call c => { call_id = c; inv = .Call; }
            .New c => { call_id = c; inv = .Construct; }
            else => continue,
        }
        if (call_id >= hir.calls.items.len) continue;
        const call_node = hir.calls.items[call_id];
        if (call_node.chain != .No || call_node.args.is_empty()) continue;
        const callee = hir.skip_type_assertions(call_node.callee);
        if (callee >= hir.exprs.items.len) continue;
        switch (hir.exprs.items[callee].kind) {
            .Ident name => {
                if (name == KNOWN_EVAL && inv == .Call) {
                    found.append(RawCallHit{ pos: expr.pos, call: call_id, kind: .DirectEval })?;
                } else if (name == KNOWN_FUNCTION) {
                    found.append(RawCallHit{ pos: expr.pos, call: call_id, kind: .Function })?;
                } else if (inv == .Call && names_of_eval.contains(name)) {
                    found.append(RawCallHit{ pos: expr.pos, call: call_id, kind: .IndirectEval })?;
                }
            }
            else => {
                if (inv == .Call && is_indirect_eval(hir, callee)) {
                    found.append(RawCallHit{ pos: expr.pos, call: call_id, kind: .IndirectEval })?;
                }
            }
        }
    }
    let has_fn = false;
    for (hit of found.items) { if (hit.kind == .Function) { has_fn = true; break; } }
    if (has_fn && declares_name(hir, KNOWN_FUNCTION)) {
        let write_i: usize = 0;
        for (hit of found.items) { if (hit.kind != .Function) { found.items[write_i] = hit; write_i += 1; } }
        found.shrinkRetainingCapacity(write_i);
    }
    if (found.items.len == 0) return result;

    let i: usize = 1;
    while (i < found.items.len) : (i += 1) {
        const key = found.items[i];
        let j = i;
        while (j > 0 && (found.items[j - 1].pos > key.pos || (found.items[j - 1].pos == key.pos && found.items[j - 1].call > key.call))) {
            found.items[j] = found.items[j - 1];
            j -= 1;
        }
        found.items[j] = key;
    }

    let ranges = std.array_list.Managed(FnRange).init(allocator);
    defer ranges.deinit();
    let fi: usize = 0;
    while (fi < hir.fns.items.len) : (fi += 1) {
        const fid = u32(fi);
        if (end_pos := end_of_body(hir, fid)) ranges.append(FnRange{ start: start_of_code(hir, fid), end: end_pos, func: fid })?;
    }
    let ri: usize = 1;
    while (ri < ranges.items.len) : (ri += 1) {
        const key = ranges.items[ri];
        let j = ri;
        while (j > 0 && (ranges.items[j - 1].start > key.start || (ranges.items[j - 1].start == key.start && ranges.items[j - 1].end < key.end))) {
            ranges.items[j] = ranges.items[j - 1];
            j -= 1;
        }
        ranges.items[j] = key;
    }

    let open = std.array_list.Managed(OpenFn).init(allocator);
    defer open.deinit();
    let r_cursor: usize = 0;
    for (hit of found.items) {
        while (r_cursor < ranges.items.len && ranges.items[r_cursor].start <= hit.pos) : (r_cursor += 1) {
            const rng = ranges.items[r_cursor];
            let w: usize = 0;
            for (o of open.items) { if (o.end > rng.start) { open.items[w] = o; w += 1; } }
            open.shrinkRetainingCapacity(w);
            open.append(OpenFn{ end: rng.end, func: rng.func })?;
        }
        let w2: usize = 0;
        for (o of open.items) { if (o.end > hit.pos) { open.items[w2] = o; w2 += 1; } }
        open.shrinkRetainingCapacity(w2);
        let fns_list = std.array_list.Managed(FnId).init(allocator);
        errdefer fns_list.deinit();
        for (o of open.items) fns_list.append(o.func)?;
        result.append(EvaluatingCall{ call: hit.call, kind: hit.kind, functions: fns_list })?;
    }
    return result;
}

pub fn find_ranges_of_classes(allocator: std.mem.Allocator, hir: HirFile): std.array_list.Managed(ClassRange)! {
    let ranges = std.array_list.Managed(ClassRange).init(allocator);
    errdefer ranges.deinit();
    for (stmt of hir.stmts.items) {
        switch (stmt.kind) {
            .Class cid => { if (cid < hir.classes.items.len) ranges.append(ClassRange{ start: hir.classes.items[cid].text_start, end: stmt.loc.end })?; }
            else => {},
        }
    }
    for (expr of hir.exprs.items) {
        switch (expr.kind) {
            .Class cid => { if (cid < hir.classes.items.len) ranges.append(ClassRange{ start: hir.classes.items[cid].text_start, end: expr.end })?; }
            else => {},
        }
    }
    let i: usize = 1;
    while (i < ranges.items.len) : (i += 1) {
        const key = ranges.items[i];
        let j = i;
        while (j > 0 && (ranges.items[j - 1].start > key.start || (ranges.items[j - 1].start == key.start && ranges.items[j - 1].end > key.end))) {
            ranges.items[j] = ranges.items[j - 1];
            j -= 1;
        }
        ranges.items[j] = key;
    }
    if (ranges.items.len > 1) {
        let write_i: usize = 1;
        let read_i: usize = 1;
        while (read_i < ranges.items.len) : (read_i += 1) {
            if (ranges.items[read_i].end > ranges.items[write_i - 1].end) {
                ranges.items[write_i] = ranges.items[read_i];
                write_i += 1;
            }
        }
        ranges.shrinkRetainingCapacity(write_i);
    }
    return ranges;
}

pub fn is_within(ranges: []const ClassRange, pos: u32): bool {
    let after: usize = 0;
    while (after < ranges.len && ranges[after].start <= pos) : (after += 1) {}
    return after > 0 && pos < ranges[after - 1].end;
}

pub fn text_of_expression(text: []const u8): ([]const u8)? {
    let length: usize = 0;
    while (length < text.len && is_ident_part(text[length])) : (length += 1) {}
    if (length == text.len || length == 0) return null;
    if (text[0] >= '0' && text[0] <= '9') return null;
    if (text[length] != '.' && text[length] != '(') return null;
    if (std.mem.eql(u8, text[0..length], "function")) return null;
    let end = text.len;
    while (end > 0 && (text[end - 1] == ';' || is_ascii_ws(text[end - 1]))) : (end -= 1) {}
    return if (end == 0) null else text[0..end];
}

pub fn begins_with_parenthesis(text: []const u8): bool {
    let rest = text;
    while (true) {
        rest = trim_ascii_start(rest);
        if (std.mem.startsWith(u8, rest, "//")) {
            const comment = rest[2..];
            let nl: usize? = null;
            let i: usize = 0;
            while (i < comment.len) : (i += 1) {
                if (comment[i] == '\n' || comment[i] == '\r') { nl = i; break; }
            }
            if (end_idx := nl) { rest = comment[end_idx..]; } else return false;
        } else if (std.mem.startsWith(u8, rest, "/*")) {
            const comment = rest[2..];
            if (end_idx := std.mem.indexOf(u8, comment, "*/")) { rest = comment[end_idx + 2..]; } else return false;
        } else {
            return rest.len > 0 && rest[0] == '(';
        }
    }
}

pub fn names_parameters(text: []const u8): bool {
    let start: usize = 0;
    while (true) {
        let end = start;
        while (end < text.len && text[end] != ',') : (end += 1) {}
        const name = trim_ascii(text[start..end]);
        if (name.len == 0 || (name[0] >= '0' && name[0] <= '9')) return false;
        for (b of name) { if (!is_ident_part(b)) return false; }
        if (end >= text.len) break;
        start = end + 1;
    }
    return true;
}

pub fn text_of_function(allocator: std.mem.Allocator, arguments: []const []const u8): (std.array_list.Managed(u8)?)! {
    if (arguments.len == 0) return null;
    const body = arguments[arguments.len - 1];
    const params = arguments[0..arguments.len - 1];
    if (params.len == 0 && std.mem.indexOf(u8, body, "function") == null && std.mem.indexOf(u8, body, "=>") == null) return null;
    for (p of params) { if (!names_parameters(p)) return null; }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice("function anonymous(")?;
    let i: usize = 0;
    while (i < params.len) : (i += 1) {
        if (i > 0) out.append(',')?;
        out.appendSlice(params[i])?;
    }
    out.appendSlice("\n) {\n")?;
    out.appendSlice(body)?;
    out.appendSlice("\n}")?;
    return out;
}

pub fn may_name_source(text: []const u8): bool {
    return std.mem.indexOf(u8, text, "sourceURL=") != null &&
        (std.mem.indexOf(u8, text, "//#") != null || std.mem.indexOf(u8, text, "//@") != null);
}

pub fn may_have_html_comment(text: []const u8): bool {
    if (std.mem.indexOf(u8, text, "-->") == null) return false;
    let start: usize = 0;
    while (start <= text.len) {
        let end = start;
        while (end < text.len && text[end] != '\n' && text[end] != '\r' && text[end] != 0xA8 && text[end] != 0xA9) : (end += 1) {}
        const line = trim_ascii_start(text[start..end]);
        if (std.mem.startsWith(u8, line, "-->")) return true;
        if (std.mem.indexOf(u8, line, "*/") != null && std.mem.indexOf(u8, line, "-->") != null) return true;
        if (end >= text.len) break;
        start = end + 1;
    }
    return false;
}

fn is_call_target(file: HirFile, target: ExprId): bool {
    return target < file.exprs.items.len && switch (file.exprs.items[target].kind) { .Call => true, else => false };
}

fn is_param_of(file: HirFile, func_id: FnId, name: Atom): bool {
    if (func_id >= file.fns.items.len) return false;
    const span = file.fns.items[func_id].params;
    let i: u32 = 0;
    while (i < span.len) : (i += 1) {
        const pid = span.start + i;
        if (pid < file.params.items.len) {
            const pat = file.params.items[pid].pat;
            if (pat < file.pats.items.len) {
                switch (file.pats.items[pat].kind) { .Ident own_name => { if (own_name == name) return true; } else => {} }
            }
        }
    }
    return false;
}

pub fn is_function_to_compile(
    file: HirFile, expressions_before: usize, root: ExprId, form: TextForm, other_names: [2]Atom,
): bool {
    if (root >= file.exprs.items.len) return false;
    let func_id: FnId = 0;
    switch (file.exprs.items[root].kind) {
        .Fn f => {
            if (form == .Call) {
                if (f >= file.fns.items.len) return false;
                switch (file.fns.items[f].body) {
                    .Expr body => { if (!is_call_target(file, body)) return false; }
                    else => return false,
                }
            }
            func_id = f;
        }
        .Assign a => {
            if (form == .Call || a.has_op) return false;
            let holder = a.target;
            let count: usize = 0;
            while (holder < file.exprs.items.len) {
                switch (file.exprs.items[holder].kind) { .Dot d => { holder = d.obj; count += 1; } else => break }
            }
            const is_place = count > 0 && holder < file.exprs.items.len &&
                switch (file.exprs.items[holder].kind) { .Ident => true, else => false };
            if (!is_place || a.value >= file.exprs.items.len) return false;
            switch (file.exprs.items[a.value].kind) { .Fn f => { func_id = f; } else => return false }
        }
        else => return false,
    }
    if (func_id >= file.fns.items.len) return false;
    const is_arrow = file.fns.items[func_id].kind == .Arrow;
    const first = file.exprs.items[root].pos;
    const last = file.exprs.items[root].end;

    let si = file.stmts.items.len;
    while (si > 0) {
        si -= 1;
        const st = file.stmts.items[si];
        if (st.start < first) break;
        if (st.start < last) {
            let left_stmt: StmtId? = null;
            switch (st.kind) { .ForIn l => { left_stmt = l; } .ForOf l => { left_stmt = l; } else => {} }
            if (l := left_stmt) {
                if (l < file.stmts.items.len) {
                    switch (file.stmts.items[l].kind) {
                        .Expr target => { if (is_call_target(file, target)) return false; }
                        else => {},
                    }
                }
            }
        }
    }

    let ei = expressions_before;
    while (ei < file.exprs.items.len) : (ei += 1) {
        switch (file.exprs.items[ei].kind) {
            .Assign a => { if (is_call_target(file, a.target)) return false; }
            .Unary u => {
                const is_inc_dec = u.op == .PreInc || u.op == .PreDec || u.op == .PostInc || u.op == .PostDec;
                if (is_inc_dec && is_call_target(file, u.operand)) return false;
            }
            .Ident name => {
                if (name == KNOWN_EVAL) return false;
                if (name == KNOWN_REQUIRE || name == KNOWN_MODULE || name == KNOWN_EXPORTS) {
                    if (!is_param_of(file, func_id, name)) return false;
                }
                if (name == other_names[0] || name == other_names[1]) return false;
                if (name == KNOWN_ARGUMENTS && is_arrow) return false;
            }
            .This, .NewTarget => { if (is_arrow) return false; }
            .Super => return false,
            else => {},
        }
    }
    return true;
}

pub fn find_used_results(allocator: std.mem.Allocator, file: HirFile, calls: []const EvaluatingCall): std.AutoHashMap(CallId, void)! {
    let used = std.AutoHashMap(CallId, void).init(allocator);
    errdefer used.deinit();
    for (c of calls) { if (c.kind == .IndirectEval) used.put(c.call, undefined)?; }
    if (used.count() == 0) return used;
    for (st of file.stmts.items) {
        switch (st.kind) {
            .Expr expr => {
                if (expr < file.exprs.items.len) {
                    switch (file.exprs.items[expr].kind) { .Call cid => { * = used.remove(cid); } else => {} }
                }
            }
            else => {},
        }
    }
    return used;
}

pub fn return_last_value(file: *HirFile, function: ExprId) {
    if (function >= file.exprs.items.len) return;
    switch (file.exprs.items[function].kind) {
        .Fn fid => {
            if (fid >= file.fns.items.len) return;
            switch (file.fns.items[fid].body) {
                .Block stmts => {
                    const slice = file.ids_slice(stmts);
                    if (slice.len == 0) return;
                    const last = slice[slice.len - 1];
                    if (last < file.stmts.items.len) {
                        switch (file.stmts.items[last].kind) {
                            .Expr val => { file.stmts.items[last].kind = StmtKind{ Return: val }; }
                            else => {},
                        }
                    }
                }
                else => {},
            }
        }
        else => {},
    }
}

pub fn write_known_evaluations(
    allocator: std.mem.Allocator, atoms: *AtomTable, hir: *HirFile, is_module: bool, beside: CodeBeside,
): TreeChange! {
    * = is_module;
    * = beside;
    if (hir.known_evaluations.items.len != 0 || hir.has_errors || hir.ran_out_of_stack) return .Unchanged;
    if (std.mem.indexOf(u8, hir.text.items, "eval") == null && std.mem.indexOf(u8, hir.text.items, "Function") == null) return .Unchanged;
    let imported_len: usize = 0;
    for (ic of hir.imported_constants.items) { if (ic.is_string) imported_len += atoms.bytes(ic.text).len; }
    const text_allowance = (hir.text.items.len + imported_len) * TEXT_PER_SOURCE;
    * = text_allowance;
    let first_call: CallId = 0;
    let round: u32 = 0;
    while (round < MAX_NESTED_TEXTS) : (round += 1) {
        let calls = find_evaluating_calls(allocator, hir.*)?;
        defer { for (*c of calls.items) c.~init(); calls.deinit(); }
        let any_new = false;
        for (c of calls.items) { if (c.call >= first_call) { any_new = true; break; } }
        if (!any_new) return .Unchanged;
        first_call = u32(hir.calls.items.len);
        break;
    }
    return .Unchanged;
}
