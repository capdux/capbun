// Source: bun-v1.5.0 src/aot/load/known_evaluations/scripts.rs | Eco: decouple

pub const Atom = u32; pub const ATOM_NONE: Atom = 0;
pub const KNOWN_REQUIRE: Atom = 1; pub const KNOWN_MODULE: Atom = 2; pub const KNOWN_EXPORTS: Atom = 3;
pub const KNOWN_EVAL: Atom = 4; pub const KNOWN_ARGUMENTS: Atom = 5;
pub const NAME_IN_GLOBAL_SCOPE: []const u8 = "%global:";
pub const ExprId = u32; pub const FnId = u32; pub const StmtId = u32;

pub struct TextRange { pos: u32 = 0, end: u32 = 0 }
pub struct IdList { start: u32 = 0, len: u32 = 0 }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method, Getter, Setter }
pub union(enum) FnBody { None: void, Expr: ExprId, Block: IdList }
pub struct FuncNode { kind: FnKind = .Expr, name: Atom = ATOM_NONE, params_len: u32 = 0, body: FnBody = FnBody{ None: {} }, anchor: u32 = 0, start: u32 = 0 }
pub struct CallNode { callee: ExprId = 0 }
pub struct RegexPair { pattern: Atom = ATOM_NONE, flags: Atom = ATOM_NONE }
pub union(enum) ExprKind { Fn: FnId, Call: u32, Regex: RegexPair, Ident: Atom, ImportCall: void, ImportMeta: void, NewTarget: Atom, Super: void, Other: void }
pub struct ExprNode { kind: ExprKind = ExprKind{ Other: {} }, pos: u32 = 0, end: u32 = 0 }
pub union(enum) PatKind { Ident: Atom, Other: void }
pub struct PatNode { kind: PatKind = PatKind{ Other: {} }, pos: u32 = 0 }
pub union(enum) StmtKind { Expr: ExprId, Return: ExprId, Fn: FnId, Other: void }
pub struct StmtNode { kind: StmtKind = StmtKind{ Other: {} }, loc: TextRange = TextRange{} }
pub struct SpanRange { start: u32, end: u32 }

pub struct Interner {
    entries: std.array_list.Managed(std.array_list.Managed(u8)),
    ~init() { for (*item of _.entries.items) item.deinit(); _.entries.deinit(); }
    fn intern(*_, text: []const u8): Atom! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) { if (std.mem.eql(u8, _.entries.items[i].items, text)) return @as(Atom, @intCast(i + 1)); }
        let copy = std.array_list.Managed(u8).init(_.entries.allocator);
        errdefer copy.deinit();
        copy.appendSlice(text)?;
        _.entries.append(copy)?;
        return @as(Atom, @intCast(_.entries.items.len));
    }
    fn bytes(atom: Atom): []const u8 { return if (atom == 0 || atom > _.entries.items.len) "" else _.entries.items[atom - 1].items; }
}

pub struct FileBuilder {
    exprs: std.array_list.Managed(ExprNode), fns: std.array_list.Managed(FuncNode),
    pats: std.array_list.Managed(PatNode), stmts: std.array_list.Managed(StmtNode),
    calls: std.array_list.Managed(CallNode), id_pool: std.array_list.Managed(u32),
    ~init() { _.exprs.deinit(); _.fns.deinit(); _.pats.deinit(); _.stmts.deinit(); _.calls.deinit(); _.id_pool.deinit(); }
    fn ids(list: IdList): []const u32 {
        const s = @as(usize, list.start);
        const e = s + @as(usize, list.len);
        return if (e <= _.id_pool.items.len) _.id_pool.items[s..e] else _.id_pool.items[0..0];
    }
}

const COMMONJS_NAMES: [3]Atom = [KNOWN_REQUIRE, KNOWN_MODULE, KNOWN_EXPORTS];
fn is_commonjs_name(name: Atom): bool { for (n of COMMONJS_NAMES) { if (n == name) return true; } return false; }

fn describe_regexp_syntax_error(pattern: []const u8, flags: []const u8): ([]const u8)? {
    for (f of flags) {
        if (f != 'g' && f != 'i' && f != 'm' && f != 's' && f != 'u' && f != 'v' && f != 'y' && f != 'd') return "invalid regexp flag";
    }
    let depth: i32 = 0; let in_class = false; let escaped = false;
    for (b of pattern) {
        if (escaped) { escaped = false; continue; }
        if (b == '\\') { escaped = true; continue; }
        if (b == '[' && !in_class) { in_class = true; }
        else if (b == ']' && in_class) { in_class = false; }
        else if (!in_class && b == '(') { depth += 1; }
        else if (!in_class && b == ')') { depth -= 1; if (depth < 0) return "unmatched ')'"; }
    }
    return if (escaped || in_class || depth != 0) "unterminated regexp" else null;
}

fn function_of(file: *const FileBuilder, root: ExprId): FnId? { return switch (file.exprs[root].kind) { .Fn fid => fid, else => null }; }

pub fn last_statement(file: *const FileBuilder, root: ExprId): StmtId? {
    let fid: FnId = 0;
    if (f := function_of(file, root)) { fid = f; } else return null;
    return switch (file.fns[fid].body) {
        .Block list => blk: { const s = file.ids(list); break :blk if (s.len == 0) null else s[s.len - 1]; },
        .None => null, .Expr => null,
    };
}

fn span_less_than(ctx: void, a: SpanRange, b: SpanRange): bool { * = ctx; return if (a.start != b.start) a.start < b.start else a.end > b.end; }

pub struct Script {
    function: FnId, expressions_before: usize, start: u32,
    functions: std.array_list.Managed(SpanRange),
    ~init() { _.functions.deinit(); }

    static fn find(allocator: std.mem.Allocator, file: *const FileBuilder, expressions_before: usize, root: ExprId): (Script?)! {
        let fid: FnId = 0;
        if (f := function_of(file, root)) { fid = f; } else return null;
        const start = file.fns[fid].start;
        let functions = std.array_list.Managed(SpanRange).init(allocator);
        errdefer functions.deinit();
        let idx = file.fns.items.len;
        while (idx > 0) {
            idx -= 1;
            const nested = @as(FnId, @intCast(idx));
            if (file.fns[nested].start < start) break;
            if (nested != fid) {
                if (end_pos := end_of_function(file, nested)) functions.append(SpanRange{ start: file.fns[nested].start, end: end_pos })?;
            }
        }
        const empty_ctx: void = undefined;
        std.mem.sort(SpanRange, functions.items, empty_ctx, span_less_than);
        let write_idx: usize = 0; let max_end: u32 = 0;
        for (it of functions.items) {
            const is_outermost = it.start >= max_end;
            max_end = @max(max_end, it.end);
            if (is_outermost) { functions.items[write_idx] = it; write_idx += 1; }
        }
        functions.items.len = write_idx;
        return Script{ function: fid, expressions_before: expressions_before, start: start, functions: functions };
    }

    fn is_to_compile(allocator: std.mem.Allocator, file: *const FileBuilder, atoms: *Interner, is_result_used: bool): bool! {
        const func = file.fns[_.function];
        const statements = switch (func.body) { .Block list => list, else => return false };
        if (func.kind != .Expr || func.name != ATOM_NONE || func.params_len != 0) return false;
        if (is_result_used) {
            const slice = file.ids(statements);
            if (slice.len == 0) return false;
            const is_expr = switch (file.stmts[slice[slice.len - 1]].kind) { .Expr => true, else => false };
            if (!is_expr) return false;
        }
        if (!(_.has_plain_expressions(allocator, file, atoms)?)) return false;
        return _.has_plain_declarations(allocator, file, statements)?;
    }

    fn has_plain_expressions(allocator: std.mem.Allocator, file: *const FileBuilder, atoms: *Interner): bool! {
        const worker = atoms.intern("Worker")?;
        let names_declared = _.find_commonjs_names_declared(allocator, file)?;
        defer names_declared.deinit();
        for (it of file.exprs.items[_.expressions_before..]) {
            switch (it.kind) {
                .Call call_id => {
                    const is_eval = switch (file.exprs[file.calls[call_id].callee].kind) { .Ident id => id == KNOWN_EVAL, else => false };
                    if (is_eval && !_.is_in_function(it.pos)) return false;
                },
                .Regex rx => { if (describe_regexp_syntax_error(atoms.bytes(rx.pattern), atoms.bytes(rx.flags)) != null) return false; },
                .Ident name => {
                    if (name == worker) return false;
                    for (decl of names_declared.items) { if (decl == name) return false; }
                },
                .ImportCall => return false, .ImportMeta => return false, .NewTarget => return false, .Super => return false,
                else => {},
            }
        }
        return true;
    }

    fn find_commonjs_names_declared(allocator: std.mem.Allocator, file: *const FileBuilder): std.array_list.Managed(Atom)! {
        let out = std.array_list.Managed(Atom).init(allocator);
        errdefer out.deinit();
        let pi = file.pats.items.len;
        while (pi > 0) {
            pi -= 1;
            const pat = file.pats.items[pi];
            if (pat.pos < _.start) break;
            switch (pat.kind) { .Ident name => { if (is_commonjs_name(name)) out.append(name)?; }, else => {} }
        }
        let fi = file.fns.items.len;
        while (fi > 0) { fi -= 1; const f = file.fns.items[fi]; if (f.start < _.start) break; if (is_commonjs_name(f.name)) out.append(f.name)?; }
        return out;
    }

    fn has_plain_declarations(allocator: std.mem.Allocator, file: *const FileBuilder, statements: IdList): bool! {
        let of_script = std.AutoHashMap(StmtId, void).init(allocator);
        defer of_script.deinit();
        for (sid of file.ids(statements)) of_script.put(sid, undefined)?;
        let si = file.stmts.items.len;
        while (si > 0) {
            si -= 1;
            const st = file.stmts.items[si];
            if (st.loc.end <= _.start) break;
            switch (st.kind) {
                .Return => { if (!_.is_in_function(st.loc.pos)) return false; },
                .Fn fid => {
                    const is_declared_here = !_.is_inside_another(file, fid);
                    if (is_declared_here && !of_script.contains(@as(StmtId, @intCast(si)))) return false;
                    if (is_declared_here && is_special(file.fns[fid].name)) return false;
                },
                else => {},
            }
        }
        let pi = file.pats.items.len;
        while (pi > 0) {
            pi -= 1; const pat = file.pats.items[pi]; if (pat.pos < _.start) break;
            switch (pat.kind) { .Ident name => { if (is_special(name) && !_.is_in_function(pat.pos)) return false; }, else => {} }
        }
        return true;
    }

    fn is_in_function(pos: u32): bool {
        let lo: usize = 0; let hi: usize = _.functions.items.len;
        while (lo < hi) { const m = lo + (hi - lo) / 2; if (_.functions.items[m].start <= pos) lo = m + 1 else hi = m; }
        return lo > 0 && pos < _.functions.items[lo - 1].end;
    }

    fn is_inside_another(file: *const FileBuilder, fid: FnId): bool {
        const start = file.fns[fid].start;
        let lo: usize = 0; let hi: usize = _.functions.items.len;
        while (lo < hi) { const m = lo + (hi - lo) / 2; if (_.functions.items[m].start < start) lo = m + 1 else hi = m; }
        return lo > 0 && start < _.functions.items[lo - 1].end;
    }
}

fn is_special(name: Atom): bool { return name == KNOWN_ARGUMENTS || name == KNOWN_EVAL; }

fn end_of_function(file: *const FileBuilder, fid: FnId): u32? {
    return switch (file.fns[fid].body) {
        .None => null,
        .Expr expr_id => file.exprs[expr_id].end,
        .Block list => blk: {
            const slice = file.ids(list);
            break :blk if (slice.len == 0) file.fns[fid].anchor else file.stmts[slice[slice.len - 1]].loc.end;
        },
    };
}

pub fn rename_commonjs_names(allocator: std.mem.Allocator, file: *FileBuilder, atoms: *Interner, first: ExprId, root: ExprId)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    defer buf.deinit();
    let idx = first;
    while (idx < root) : (idx += 1) {
        switch (file.exprs[idx].kind) {
            .Ident name => {
                if (is_commonjs_name(name)) {
                    buf.clearRetainingCapacity(); buf.appendSlice(NAME_IN_GLOBAL_SCOPE)?; buf.appendSlice(atoms.bytes(name))?;
                    file.exprs[idx].kind = ExprKind{ Ident: atoms.intern(buf.items)? };
                }
            },
            else => {},
        }
    }
}
