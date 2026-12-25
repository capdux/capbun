// Source: bun-v1.5.0 src/aot/load/import_functions.rs | Eco: decouple

pub type Atom = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type PatId = u32;
pub type ParamId = u32;
pub type TypeNodeId = u32;
pub type FnId = u32;
pub type CallId = u32;

pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const TYPE_NONE: TypeNodeId = 0xFFFF_FFFF;
pub const PARAM_NONE: ParamId = 0xFFFF_FFFF;
pub const ATOM_EVAL: Atom = 1;
pub const ATOM_FUNCTION: Atom = 2;

pub enum TreeChange: u8 { Unchanged, Changed }
pub enum SignatureKind: u8 { Call, Construct }
pub enum Chain: u8 { No, Optional }
pub enum BinOp: u8 { Other, Comma }
pub enum ImportPhase: u8 { Evaluation, Source, Defer }
pub enum SpecifierKind: u8 { Import, ImportCall, Require }
pub enum ResolutionMode: u8 { None, Import, Require }
pub enum FnKind: u8 { Decl, Expr, Arrow }
pub enum Strictness: u8 { Sloppy, Strict, ByModuleFormat }
pub enum Keyword: u8 { Any, Unknown, Void }

pub struct TextRange { start: u32 = 0, end: u32 = 0 }
pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub struct CallNode { callee: ExprId, args: IdSpan, chain: Chain }

pub enum PatKind { Ident: Atom, Other }
pub struct PatNode { kind: PatKind, pos: u32, end: u32 }
pub struct ParamNode { pat: PatId, ty: TypeNodeId, default_expr: ExprId, flags: u32, pos: u32, loc: TextRange }
pub enum TypeNodeKind { Keyword: Keyword, Other }
pub struct TypeNode { kind: TypeNodeKind, pos: u32, end: u32 }
pub enum ModuleName { Ident: Atom, String: Atom }
pub struct ImportDecl { default_name: Atom, namespace_name: Atom }
pub struct ImportSpec { local: Atom }
pub struct ImportEquals { name: Atom }
pub struct ModuleDecl { name: ModuleName }
pub struct NamedDecl { name: Atom }

pub struct SpecifierUse { spec: Atom, pos: u32, kind: SpecifierKind, mode: ResolutionMode }
pub struct FunctionWrittenByLoader { func: FnId, text: u32, start_in_text: u32, end_in_text: u32 }
pub struct TextWrittenByLoader { start: u32, end: u32, text: Atom }
pub struct ReplacedEvaluation { expression: ExprId, invocation: SignatureKind, arguments: IdSpan }

pub struct FuncNode {
    kind: FnKind, flags: u32, name: Atom, name_pos: u32, params: IdSpan, this_param: ParamId,
    ret: TypeNodeId, body_stmts: IdSpan, anchor: u32, start: u32, text_start: u32, strictness: Strictness,
}

pub enum ExprKind {
    Ident: Atom, Number: f64, String: Atom, Call: CallId, New: CallId, Fn: FnId,
    Binary: struct { op: BinOp, left: ExprId, right: ExprId },
    As: struct { expr: ExprId, ty: TypeNodeId },
    ImportCall: struct { args: IdSpan, phase: ImportPhase },
    Other,
}

pub struct ExprNode { kind: ExprKind, pos: u32, end: u32 }
pub enum StmtKind { Return: ExprId, With, Other }
pub struct StmtNode { kind: StmtKind, pos: u32 }

pub struct Interner {
    allocator: std.mem.Allocator,
    entries: std.array_list.Managed(std.array_list.Managed(u8)),
    map: std.StringHashMap(Atom),

    static fn init(allocator: std.mem.Allocator): Interner {
        return Interner{
            allocator: allocator,
            entries: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            map: std.StringHashMap(Atom).init(allocator),
        };
    }
    ~init() { for (*e of _.entries.items) e.deinit(); _.entries.deinit(); _.map.deinit(); }
    fn intern(*_, text: []const u8): Atom! {
        if (existing := _.map.get(text)) return existing;
        const id: Atom = @intCast(_.entries.items.len);
        let buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        const key = buf.items;
        _.entries.append(buf)?;
        _.map.put(key, id)?;
        return id;
    }
    fn bytes(atom: Atom): []const u8 { return _.entries.items[atom].items; }
}

pub struct HirFile {
    allocator: std.mem.Allocator, is_js_flag: bool, strictness: Strictness, text: []const u8,
    exprs: std.array_list.Managed(ExprNode), calls: std.array_list.Managed(CallNode),
    stmts: std.array_list.Managed(StmtNode), pats: std.array_list.Managed(PatNode),
    params: std.array_list.Managed(ParamNode), types: std.array_list.Managed(TypeNode),
    fns: std.array_list.Managed(FuncNode), classes: []const NamedDecl, enums: []const NamedDecl,
    imports: []const ImportDecl, import_specs: []const ImportSpec, import_equals: []const ImportEquals,
    modules: []const ModuleDecl, ids: std.array_list.Managed(u32),
    specifier_uses: std.array_list.Managed(SpecifierUse),
    functions_written_by_loader: std.array_list.Managed(FunctionWrittenByLoader),
    texts_written_by_loader: std.array_list.Managed(TextWrittenByLoader),
    replaced_evaluations: std.array_list.Managed(ReplacedEvaluation),

    ~init() {
        _.exprs.deinit(); _.calls.deinit(); _.stmts.deinit(); _.pats.deinit();
        _.params.deinit(); _.types.deinit(); _.fns.deinit(); _.ids.deinit();
        _.specifier_uses.deinit(); _.functions_written_by_loader.deinit();
        _.texts_written_by_loader.deinit(); _.replaced_evaluations.deinit();
    }
    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr;
        while (true) { switch (_.exprs.items[cur].kind) { .As a => cur = a.expr, else => return cur } }
    }
    fn add_expr(*_, kind: ExprKind, pos: u32, end: u32): ExprId! {
        const id: ExprId = @intCast(_.exprs.items.len); _.exprs.append(ExprNode{ kind: kind, pos: pos, end: end })?; return id;
    }
    fn add_ty(*_, kind: TypeNodeKind, pos: u32, end: u32): TypeNodeId! {
        const id: TypeNodeId = @intCast(_.types.items.len); _.types.append(TypeNode{ kind: kind, pos: pos, end: end })?; return id;
    }
    fn add_pat(*_, kind: PatKind, pos: u32, end: u32): PatId! {
        const id: PatId = @intCast(_.pats.items.len); _.pats.append(PatNode{ kind: kind, pos: pos, end: end })?; return id;
    }
    fn add_stmt(*_, kind: StmtKind, pos: u32): StmtId! {
        const id: StmtId = @intCast(_.stmts.items.len); _.stmts.append(StmtNode{ kind: kind, pos: pos })?; return id;
    }
    fn add_list(*_, items: []const u32): IdSpan! {
        const start: u32 = @intCast(_.ids.items.len); _.ids.appendSlice(items)?; return IdSpan{ start: start, len: @intCast(items.len) };
    }
    fn add_param(*_, param: ParamNode): IdSpan! {
        const start: u32 = @intCast(_.params.items.len); _.params.append(param)?; return IdSpan{ start: start, len: 1 };
    }
    fn add_fn(*_, func: FuncNode): FnId! {
        const id: FnId = @intCast(_.fns.items.len); _.fns.append(func)?; return id;
    }
}

enum Argument { Parameter: Atom, Specifier: Atom }
struct FunctionParts { parameter: Atom?, body: Atom }
struct EvaluatedImport { expression: ExprId, invocation: SignatureKind, func: FunctionParts?, text: Atom, argument: Argument }
struct SkipResult { rest: []const u8, ends_line: bool }

fn trim_ascii_end(text: []const u8): []const u8 {
    let end = text.len;
    while (end > 0 && std.ascii.isWhitespace(text[end - 1])) end -= 1;
    return text[0..end];
}

fn trim_ascii_start(text: []const u8): []const u8 {
    let start: usize = 0;
    while (start < text.len && std.ascii.isWhitespace(text[start])) start += 1;
    return text[start..];
}

pub fn trim_end_of_written_text(input: []const u8): []const u8 {
    let text = input;
    while (true) {
        const trimmed = trim_ascii_end(text);
        if (trimmed.len >= 2 && trimmed[trimmed.len - 2] == '\\') {
            const c = trimmed[trimmed.len - 1];
            if (c == 'n' || c == 'r' || c == 't' || c == 'v' || c == 'f') {
                text = trimmed[0..trimmed.len - 2];
                continue;
            }
        }
        if (trimmed.len >= 1 && trimmed[trimmed.len - 1] == '\\' && trimmed.len < text.len) {
            text = trimmed[0..trimmed.len - 1];
            continue;
        }
        if (trimmed.len >= 2 && trimmed[trimmed.len - 2] == '*' && trimmed[trimmed.len - 1] == '/') {
            const rest = trimmed[0..trimmed.len - 2];
            if (start := std.mem.lastIndexOf(u8, rest, "/*")) {
                text = rest[0..start];
                continue;
            }
            return trimmed;
        }
        return trimmed;
    }
}

pub fn may_hold_import_in_string(text: []const u8): bool {
    let rest = text;
    let before: usize = 0;
    while (at := std.mem.indexOf(u8, rest, "import")) {
        const start = before + at;
        before = start + 6;
        rest = text[before..];
        const after = trim_ascii_start(rest);
        if (after.len == 0 || (after[0] != '(' && after[0] != '\\' && after[0] != '/')) continue;
        let pre = trim_end_of_written_text(text[0..start]);
        if (std.mem.endsWith(u8, pre, "return")) {
            pre = trim_end_of_written_text(pre[0..pre.len - 6]);
        }
        if (pre.len > 0) {
            const last = pre[pre.len - 1];
            if (last == '"' || last == '\'' || last == '`') return true;
        }
    }
    return false;
}

pub fn skip_spaces(input: []const u8): SkipResult? {
    let text = input;
    let ends_line = false;
    while (true) {
        if (text.len == 0) return SkipResult{ rest: text, ends_line: ends_line };
        if (text[0] == '\n' || text[0] == '\r') {
            ends_line = true;
            text = text[1..];
        } else if (text.len >= 3 && text[0] == 0xE2 && text[1] == 0x80 && (text[2] == 0xA8 || text[2] == 0xA9)) {
            ends_line = true;
            text = text[3..];
        } else if (text[0] == ' ' || text[0] == '\t' || text[0] == 0x0B || text[0] == 0x0C) {
            text = text[1..];
        } else if (text.len >= 2 && text[0] == 0xC2 && text[1] == 0xA0) {
            text = text[2..];
        } else if (text.len >= 3 && text[0] == 0xEF && text[1] == 0xBB && text[2] == 0xBF) {
            text = text[3..];
        } else if (text.len >= 2 && text[0] == '/' && text[1] == '*') {
            const comment = text[2..];
            const end = std.mem.indexOf(u8, comment, "*/") ?? return null;
            for (b of comment[0..end]) {
                if (b == '\n' || b == '\r' || b == 0xE2) { ends_line = true; break; }
            }
            text = comment[end + 2..];
        } else {
            return SkipResult{ rest: text, ends_line: ends_line };
        }
    }
}

const RESERVED_WORDS = [
    "await", "arguments", "eval", "break", "case", "catch", "class", "const", "continue",
    "debugger", "default", "delete", "do", "else", "enum", "export", "extends", "false",
    "finally", "for", "function", "if", "implements", "import", "in", "instanceof", "interface",
    "let", "new", "null", "package", "private", "protected", "public", "return", "static",
    "super", "switch", "this", "throw", "true", "try", "typeof", "var", "void", "while", "with", "yield",
];

pub fn is_identifier(name: []const u8): bool {
    if (name.len == 0 || std.ascii.isDigit(name[0])) return false;
    for (b of name) {
        if (!std.ascii.isAlphanumeric(b) && b != '_' && b != '$') return false;
    }
    for (kw of RESERVED_WORDS) {
        if (std.mem.eql(u8, name, kw)) return false;
    }
    return true;
}

pub fn read_import(text: []const u8): ([]const u8)? {
    const s1 = skip_spaces(text) ?? return null;
    if (!std.mem.startsWith(u8, s1.rest, "import")) return null;
    const s2 = skip_spaces(s1.rest[6..]) ?? return null;
    if (!std.mem.startsWith(u8, s2.rest, "(")) return null;
    const s3 = skip_spaces(s2.rest[1..]) ?? return null;
    const arg = s3.rest;
    if (arg.len == 0) return null;
    let length: usize = 0;
    if (arg[0] == '"' || arg[0] == '\'') {
        const quote = arg[0];
        let i: usize = 1;
        let found = false;
        while (i < arg.len) : (i += 1) {
            const b = arg[i];
            if (b == quote || b == '\\' || b == '\n' || b == '\r') {
                if (b != quote) return null;
                length = i + 1;
                found = true;
                break;
            }
        }
        if (!found) return null;
    } else {
        let i: usize = 0;
        while (i < arg.len && (std.ascii.isAlphanumeric(arg[i]) || arg[i] == '_' || arg[i] == '$')) : (i += 1) {}
        if (i == arg.len) return null;
        length = i;
    }
    const s4 = skip_spaces(arg[length..]) ?? return null;
    if (!std.mem.startsWith(u8, s4.rest, ")")) return null;
    let rest_s = skip_spaces(s4.rest[1..]) ?? return null;
    let rest = rest_s.rest;
    while (std.mem.startsWith(u8, rest, ";")) {
        rest_s = skip_spaces(rest[1..]) ?? return null;
        rest = rest_s.rest;
    }
    if (rest.len != 0) return null;
    return arg[0..length];
}

pub fn read_plain_string(text: []const u8): ([]const u8)? {
    if (text.len >= 2 && (text[0] == '"' || text[0] == '\'')) return text[1..text.len - 1];
    return null;
}

fn read_function_body(atoms: *Interner, parameter: Atom?, body: Atom): Argument?! {
    const s1 = skip_spaces(atoms.bytes(body)) ?? return null;
    if (!std.mem.startsWith(u8, s1.rest, "return")) return null;
    const after_ret = s1.rest[6..];
    const s2 = skip_spaces(after_ret) ?? return null;
    if (s2.ends_line || s2.rest.len == after_ret.len) return null;
    const argument = read_import(s2.rest) ?? return null;
    if (p := parameter) {
        if (std.mem.eql(u8, atoms.bytes(p), argument)) {
            return Argument{ Parameter: p };
        }
    }
    const plain = read_plain_string(argument) ?? return null;
    return Argument{ Specifier: atoms.intern(plain)? };
}

fn find_evaluated_import(hir: *const HirFile, atoms: *Interner, expression: ExprId): EvaluatedImport?! {
    let call_id: CallId = 0;
    let invocation: SignatureKind = .Call;
    switch (hir.exprs.items[expression].kind) {
        .New c => { call_id = c; invocation = .Construct; },
        .Call c => { call_id = c; invocation = .Call; },
        else => return null,
    }
    const call = hir.calls.items[call_id];
    const callee_expr = hir.skip_type_assertions(call.callee);
    let callee: Atom = 0;
    switch (hir.exprs.items[callee_expr].kind) {
        .Ident id => callee = id,
        .Binary b => {
            const left_num = switch (hir.exprs.items[b.left].kind) { .Number => true, else => false };
            const right_eval = switch (hir.exprs.items[b.right].kind) { .Ident id => id == ATOM_EVAL, else => false };
            if (b.op == .Comma && left_num && right_eval) callee = ATOM_EVAL else return null;
        },
        else => return null,
    }
    if (call.chain != .No || call.args.len == 0 || call.args.len > 2) return null;
    const arg0 = hir.skip_type_assertions(hir.ids.items[call.args.start]);
    const first: Atom = switch (hir.exprs.items[arg0].kind) { .String s => s, else => return null };
    let second: Atom? = null;
    if (call.args.len == 2) {
        const arg1 = hir.skip_type_assertions(hir.ids.items[call.args.start + 1]);
        second = switch (hir.exprs.items[arg1].kind) { .String s => s, else => return null };
    }
    const callee_bytes = atoms.bytes(callee);
    if (std.mem.eql(u8, callee_bytes, "Function")) {
        const parameter: Atom? = if (second != null) first else null;
        const body: Atom = second ?? first;
        if (p := parameter) {
            if (!is_identifier(atoms.bytes(p))) return null;
        }
        const arg = read_function_body(atoms, parameter, body)? ?? return null;
        return EvaluatedImport{
            expression: expression, invocation: invocation,
            func: FunctionParts{ parameter: parameter, body: body },
            text: body, argument: arg,
        };
    }
    if (std.mem.eql(u8, callee_bytes, "eval") && invocation == .Call && second == null) {
        const imp_arg = read_import(atoms.bytes(first)) ?? return null;
        const spec = read_plain_string(imp_arg) ?? return null;
        return EvaluatedImport{
            expression: expression, invocation: invocation, func: null,
            text: first, argument: Argument{ Specifier: atoms.intern(spec)? },
        };
    }
    return null;
}

pub fn declares(hir: *const HirFile, name: Atom): bool {
    for (pat of hir.pats.items) { switch (pat.kind) { .Ident id => { if (id == name) return true; }, else => {} } }
    for (f of hir.fns.items) { if (f.name == name) return true; }
    for (c of hir.classes) { if (c.name == name) return true; }
    for (e of hir.enums) { if (e.name == name) return true; }
    for (imp of hir.imports) { if (imp.default_name == name || imp.namespace_name == name) return true; }
    for (sp of hir.import_specs) { if (sp.local == name) return true; }
    for (eq of hir.import_equals) { if (eq.name == name) return true; }
    for (m of hir.modules) { switch (m.name) { .Ident id => { if (id == name) return true; }, .String => {} } }
    for (st of hir.stmts.items) { if (st.kind == .With) return true; }
    return false;
}

struct Writer {
    file: *HirFile,
    atoms: *Interner,
    pos: u32 = 0,
    end: u32 = 0,
    written: std.array_list.Managed(u8),

    ~init() { _.written.deinit(); }

    fn make_import(*_, argument: Argument): ExprKind! {
        let arg_expr: ExprId = 0;
        switch (argument) {
            .Parameter p => arg_expr = _.file.add_expr(ExprKind{ Ident: p }, _.pos, _.end)?,
            .Specifier s => {
                _.file.specifier_uses.append(SpecifierUse{ spec: s, pos: _.pos, kind: .ImportCall, mode: .None })?;
                arg_expr = _.file.add_expr(ExprKind{ String: s }, _.pos, _.end)?;
            },
        }
        const single: [1]u32 = [ arg_expr ];
        const args = _.file.add_list(&single)?;
        return ExprKind{ ImportCall: .{ args: args, phase: .Evaluation } };
    }

    fn make_function(*_, parts: FunctionParts, argument: Argument): ExprKind! {
        let params = IdSpan{};
        if (name := parts.parameter) {
            const ty = if (_.file.is_js_flag) TYPE_NONE else _.file.add_ty(TypeNodeKind{ Keyword: .Any }, _.pos, _.end)?;
            const pat = _.file.add_pat(PatKind{ Ident: name }, _.pos, _.end)?;
            params = _.file.add_param(ParamNode{ pat: pat, ty: ty, default_expr: EXPR_NONE, flags: 0, pos: _.pos, loc: TextRange{} })?;
        }
        const imp_kind = _.make_import(argument)?;
        const imp_expr = _.file.add_expr(imp_kind, _.pos, _.end)?;
        const ret_stmt = _.file.add_stmt(StmtKind{ Return: imp_expr }, _.pos)?;
        const single: [1]u32 = [ ret_stmt ];
        const body = _.file.add_list(&single)?;
        const anon = _.atoms.intern("anonymous")?;
        const fn_id = _.file.add_fn(FuncNode{
            kind: .Expr, flags: 0, name: anon, name_pos: _.pos, params: params,
            this_param: PARAM_NONE, ret: TYPE_NONE, body_stmts: body,
            anchor: _.pos, start: _.pos, text_start: _.pos, strictness: _.file.strictness,
        })?;
        const start_in_text: u32 = @intCast(_.written.items.len);
        _.written.appendSlice("function anonymous(")?;
        if (name := parts.parameter) _.written.appendSlice(_.atoms.bytes(name))?;
        _.written.appendSlice("\n) {\n")?;
        _.written.appendSlice(_.atoms.bytes(parts.body))?;
        _.written.appendSlice("\n}")?;
        _.file.functions_written_by_loader.append(FunctionWrittenByLoader{
            func: fn_id, text: 0, start_in_text: start_in_text, end_in_text: @intCast(_.written.items.len),
        })?;
        return ExprKind{ Fn: fn_id };
    }

    fn write_entry(*_, found: EvaluatedImport)! {
        const orig = _.file.exprs.items[found.expression];
        _.pos = orig.pos;
        _.end = orig.end;
        const kind = if (parts := found.func) _.make_function(parts, found.argument)? else _.make_import(found.argument)?;
        let expr_id = found.expression;
        if (_.file.is_js_flag) {
            _.file.exprs.items[found.expression].kind = kind;
        } else {
            const inner = _.file.add_expr(kind, _.pos, _.end)?;
            const ty = _.file.add_ty(TypeNodeKind{ Keyword: .Any }, _.pos, _.end)?;
            _.file.exprs.items[found.expression].kind = ExprKind{ As: .{ expr: inner, ty: ty } };
            expr_id = inner;
        }
        let arg_buf: [2]u32 = [ 0, 0 ];
        let arg_len: usize = 0;
        if (parts := found.func) {
            if (p := parts.parameter) { arg_buf[arg_len] = p; arg_len += 1; }
        }
        arg_buf[arg_len] = found.text;
        arg_len += 1;
        const arguments = _.file.add_list(arg_buf[0..arg_len])?;
        _.file.replaced_evaluations.append(ReplacedEvaluation{
            expression: expr_id, invocation: found.invocation, arguments: arguments,
        })?;
    }
}

pub fn write_import_functions(allocator: std.mem.Allocator, atoms: *Interner, hir: *HirFile): TreeChange! {
    if (hir.texts_written_by_loader.items.len > 0 || !may_hold_import_in_string(hir.text)) {
        return .Unchanged;
    }
    let found = std.array_list.Managed(EvaluatedImport).init(allocator);
    defer found.deinit();
    let ei: u32 = 0;
    while (ei < hir.exprs.items.len) : (ei += 1) {
        if (ev := find_evaluated_import(hir, atoms, ei)?) found.append(ev)?;
    }
    const declares_fn = declares(hir, atoms.intern("Function")?);
    const declares_eval = declares(hir, atoms.intern("eval")?);
    let write_idx: usize = 0;
    for (item of found.items) {
        const keep = if (item.func != null) !declares_fn else !declares_eval;
        if (keep) { found.items[write_idx] = item; write_idx += 1; }
    }
    found.items.len = write_idx;
    if (found.items.len == 0) return .Unchanged;
    let writer = Writer{ file: hir, atoms: atoms, written: std.array_list.Managed(u8).init(allocator) };
    for (item of found.items) writer.write_entry(item)?;
    const end_of_file: u32 = @intCast(hir.text.len);
    hir.texts_written_by_loader.append(TextWrittenByLoader{
        start: end_of_file, end: end_of_file, text: atoms.intern(writer.written.items)?,
    })?;
    return .Changed;
}
