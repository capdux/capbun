// Source: bun-v1.5.0 src/aot/known_helpers/canonical.rs | Eco: decouple

import quiet from "./quiet.cp";

pub const Atom = quiet.Atom;
pub const Interner = quiet.Interner;
pub const KNOWN_UNDEFINED = quiet.KNOWN_UNDEFINED;
pub const SymbolId = quiet.SymbolId;
pub const ExprId = quiet.ExprId;
pub const StmtId = quiet.StmtId;
pub const FnId = quiet.FnId;
pub const CallId = quiet.CallId;
pub const PatId = quiet.PatId;
pub const VarDeclId = quiet.VarDeclId;
pub const IdList = quiet.IdList;
pub const BinOp = quiet.BinOp;
pub const UnOp = quiet.UnOp;
pub const Flags = quiet.Flags;
pub const FnBody = quiet.FnBody;
pub const FnKind = quiet.FnKind;
pub const PropKey = quiet.PropKey;
pub const PropKind = quiet.PropKind;
pub const VarKind = quiet.VarKind;
pub const HirFile = quiet.HirFile;
pub const Bound = quiet.Bound;
pub const Decisions = quiet.Decisions;
pub const ResolvedBuiltins = quiet.ResolvedBuiltins;
pub const has_fixed_binding = quiet.has_fixed_binding;

pub union(enum) Decl { Fn: FnId, Param: PatId, Var: PatId }
pub union(enum) CodeUnit { Function: FnId, File: void, FieldInitializer: u32 }

pub struct FindInput {
    atoms: *const Interner,
    hir: *const HirFile,
    bound: *const Bound,
    decisions: *const Decisions,
    builtins: *const ResolvedBuiltins,
}

pub union(enum) OuterName {
    Symbol: SymbolId,
    Free: Atom,
    fn eql(other: OuterName): bool {
        return switch (_) {
            .Symbol s => switch (other) { .Symbol os => s.eql(os), .Free => false },
            .Free a => switch (other) { .Free oa => a.eql(oa), .Symbol => false },
        };
    }
}

pub struct CanonicalFunction {
    bytes: std.array_list.Managed(u8),
    outer_names: std.array_list.Managed(OuterName),
    inner_functions: std.array_list.Managed(FnId),
    globals: std.array_list.Managed(ExprId),

    static fn initDefault(allocator: std.mem.Allocator): CanonicalFunction {
        return CanonicalFunction{
            bytes: std.array_list.Managed(u8).init(allocator),
            outer_names: std.array_list.Managed(OuterName).init(allocator),
            inner_functions: std.array_list.Managed(FnId).init(allocator),
            globals: std.array_list.Managed(ExprId).init(allocator),
        };
    }

    ~init() { _.bytes.deinit(); _.outer_names.deinit(); _.inner_functions.deinit(); _.globals.deinit(); }
}

pub struct CanonicalInput {
    file: *const FindInput,
    max_bytes: usize,
    is_outer_name: *const fn (Atom) bool,
    /// The only functions of interest, in ascending order.
    known: ([]const ([]const u8))?,
}

pub union(enum) CanonicalBody { Missing: void, Expression: ExprId, Statements: IdList }

fn declares_in_its_block(hir: *const HirFile, statement: StmtId): bool {
    return switch (hir.stmts[statement.idx()].kind) {
        .Var decls => {
            let i: u32 = 0;
            while (i < decls.len) : (i += 1) { if (hir.var_decls[usize(decls.start + i)].kind != .Var) return true; }
            return false;
        },
        .Fn, .Class => true,
        .Labeled lb => declares_in_its_block(hir, lb.body),
        else => false,
    };
}

pub fn canonical_statement(hir: *const HirFile, statement: StmtId): StmtId {
    let cur = statement;
    while (true) {
        switch (hir.stmts[cur.idx()].kind) {
            .Block stmts => {
                const slice = hir.stmt_slice(stmts);
                if (slice.len != 1) break;
                const only = slice[0];
                if (declares_in_its_block(hir, only)) break;
                cur = only;
            },
            else => break,
        }
    }
    return cur;
}

pub fn canonical_body(hir: *const HirFile, function: FnId): CanonicalBody {
    const record = hir.fns[function.idx()];
    let statements: IdList = undefined;
    switch (record.body) {
        .None => return CanonicalBody{ Missing: {} },
        .Expr body => return CanonicalBody{ Expression: body },
        .Block stmts => { statements = stmts; },
    }
    const slice = hir.stmt_slice(statements);
    if (record.kind != .Arrow || slice.len != 1) return CanonicalBody{ Statements: statements };
    const only = canonical_statement(hir, slice[0]);
    return switch (hir.stmts[only.idx()].kind) {
        .Return value => if (value.is_some()) CanonicalBody{ Expression: value } else CanonicalBody{ Statements: statements },
        else => CanonicalBody{ Statements: statements },
    };
}

enum Tag: u8 {
    None = 0, Local = 1, Outer = 2, Global = 3, Undefined = 4, Arguments = 5, CommonJs = 6,
    End = 7, Expression = 8, Statement = 9, Pattern = 10, Function = 11, Property = 12, Declaration = 13, Case = 14,
}

const USUAL_BYTES: usize = 256;

/// Those of `CanonicalInput::known` that begin with the first `compared` bytes.
struct Candidates { known: []const ([]const u8), compared: usize }
enum PatternOf: u8 { Variable, Parameter }

fn bound_declared_symbol(bound: *const Bound, decl: Decl): SymbolId {
    return switch (decl) {
        .Fn f => if (f.idx() < bound.declared_fn_symbols.len) bound.declared_fn_symbols[f.idx()] else SymbolId.NONE,
        .Param p => if (p.idx() < bound.declared_pat_symbols.len) bound.declared_pat_symbols[p.idx()] else SymbolId.NONE,
        .Var p => if (p.idx() < bound.declared_pat_symbols.len) bound.declared_pat_symbols[p.idx()] else SymbolId.NONE,
    };
}

fn bound_symbol_code_unit(bound: *const Bound, symbol: SymbolId): CodeUnit {
    if (usize(symbol.raw) < bound.symbol_code_unit_fn.len) {
        if (f := bound.symbol_code_unit_fn[usize(symbol.raw)]) return CodeUnit{ Function: f };
    }
    return CodeUnit{ File: {} };
}

struct Writer {
    input: *const CanonicalInput,
    locals: std.array_list.Managed(SymbolId),
    labels: std.array_list.Managed(Atom),
    found: CanonicalFunction,
    root: FnId,
    is_unsupported: bool,
    candidates: Candidates?,

    ~init() { _.locals.deinit(); _.labels.deinit(); _.found.~init(); }

    fn is_stopped(*_): bool {
        if (_.found.bytes.items.len > _.input.max_bytes || !_.may_become_known()) _.is_unsupported = true;
        return _.is_unsupported;
    }

    fn may_become_known(*_): bool {
        if (_.candidates == null) return true;
        let cand = _.candidates.?;
        const known = cand.known;
        const from_pos = cand.compared;
        const written = _.found.bytes.items[from_pos..];
        if (written.len == 0) return known.len > 0;
        let lo: usize = 0;
        let hi: usize = known.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const tail = if (from_pos <= known[mid].len) known[mid][from_pos..] else known[mid][known[mid].len..];
            if (std.mem.order(u8, tail, written) == .lt) { lo = mid + 1; } else { hi = mid; }
        }
        const start = lo;
        lo = start;
        hi = known.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const tail = if (from_pos <= known[mid].len) known[mid][from_pos..] else known[mid][known[mid].len..];
            if (std.mem.startsWith(u8, tail, written)) { lo = mid + 1; } else { hi = mid; }
        }
        const count = lo - start;
        cand.known = known[start .. start + count];
        cand.compared = _.found.bytes.items.len;
        _.candidates = cand;
        return count != 0;
    }

    fn tag(*_, t: Tag) { _.found.bytes.append(@intFromEnum(t)) catch { _.is_unsupported = true; }; }
    fn byte(*_, b: u8) { _.found.bytes.append(b) catch { _.is_unsupported = true; }; }

    fn number(*_, num: u32) {
        let buf: [4]u8 = undefined;
        std.mem.writeInt(u32, &buf, num, .little);
        _.found.bytes.appendSlice(&buf) catch { _.is_unsupported = true; };
    }

    fn text(*_, txt: Atom) {
        if (txt.eql(Atom.NONE)) { _.number(0xFFFF_FFFF); return; }
        const bytes = _.input.file.atoms.bytes(txt);
        _.number(u32(bytes.len));
        _.found.bytes.appendSlice(bytes) catch { _.is_unsupported = true; };
    }

    fn declare(*_, decl: Decl) {
        const sym = bound_declared_symbol(_.input.file.bound, decl);
        if (sym.is_none()) { _.is_unsupported = true; return; }
        _.symbol(sym);
    }

    fn symbol(*_, sym: SymbolId) {
        const bound = _.input.file.bound;
        let is_declared_inside = false;
        switch (bound_symbol_code_unit(bound, sym)) {
            .Function f => { for (inner of _.found.inner_functions.items) { if (inner.eql(f)) { is_declared_inside = true; break; } } },
            .File, .FieldInitializer => {},
        }
        if (is_declared_inside || sym.eql(bound_declared_symbol(bound, Decl{ Fn: _.root }))) {
            let idx: usize? = null;
            let i: usize = 0;
            while (i < _.locals.items.len) : (i += 1) { if (_.locals.items[i].eql(sym)) { idx = i; break; } }
            let index: usize = 0;
            if (known_idx := idx) { index = known_idx; } else {
                _.locals.append(sym) catch { _.is_unsupported = true; return; };
                index = _.locals.items.len - 1;
            }
            _.tag(.Local);
            _.number(u32(index));
            return;
        }
        _.outer(OuterName{ Symbol: sym });
    }

    fn outer(*_, name: OuterName) {
        let idx: usize? = null;
        let i: usize = 0;
        while (i < _.found.outer_names.items.len) : (i += 1) { if (_.found.outer_names.items[i].eql(name)) { idx = i; break; } }
        let index: usize = 0;
        if (known_idx := idx) { index = known_idx; } else {
            _.found.outer_names.append(name) catch { _.is_unsupported = true; return; };
            index = _.found.outer_names.items.len - 1;
        }
        _.tag(.Outer);
        _.number(u32(index));
    }

    fn identifier(*_, expr: ExprId, name: Atom) {
        const bound = _.input.file.bound;
        if (!has_fixed_binding(bound, expr)) { _.is_unsupported = true; return; }
        switch (bound.binding(expr)) {
            .Symbol sym => _.symbol(sym),
            .Arguments => _.tag(.Arguments),
            .CommonJs variable => { _.tag(.CommonJs); _.byte(@intFromEnum(variable)); },
            .Free => {
                if (_.input.is_outer_name(name)) {
                    _.outer(OuterName{ Free: name });
                } else if (name.eql(KNOWN_UNDEFINED)) {
                    _.tag(.Undefined);
                } else {
                    _.found.globals.append(expr) catch { _.is_unsupported = true; return; };
                    _.tag(.Global);
                    _.text(name);
                }
            },
        }
    }

    fn label(*_, lbl: Atom) {
        if (lbl.eql(Atom.NONE)) { _.number(0xFFFF_FFFF); return; }
        let i = _.labels.items.len;
        while (i > 0) {
            i -= 1;
            if (_.labels.items[i].eql(lbl)) { _.number(u32(i)); return; }
        }
        _.is_unsupported = true;
    }

    fn function(*_, func: FnId) {
        if (_.is_stopped()) return;
        const hir = _.input.file.hir;
        const record = hir.fns[func.idx()];
        const kind: u8 = switch (record.kind) {
            .Decl, .Expr => 0, .Arrow => 1, .Method => 2, .Getter => 3, .Setter => 4,
            else => { _.is_unsupported = true; return; },
        };
        _.found.inner_functions.append(func) catch { _.is_unsupported = true; return; };
        _.tag(.Function);
        _.byte(kind);
        _.byte(if (record.flags.contains(Flags.ASYNC)) 1 else 0);
        _.byte(if (record.flags.contains(Flags.GENERATOR)) 1 else 0);
        const has_own_name = !record.name.eql(Atom.NONE) && kind == 0;
        if (!func.eql(_.root)) {
            _.byte(if (has_own_name) 1 else 0);
            if (has_own_name) _.declare(Decl{ Fn: func });
        }
        _.number(record.params.len);
        let pi: u32 = 0;
        while (pi < record.params.len) : (pi += 1) {
            const param = hir.params[usize(record.params.start + pi)];
            _.byte(if (param.flags.contains(Flags.REST)) 1 else 0);
            _.pattern(param.pat, .Parameter);
            _.expression(param.default_expr);
        }
        const saved_label_len = _.labels.items.len;
        let saved_labels = std.array_list.Managed(Atom).init(_.labels.allocator);
        defer saved_labels.deinit();
        saved_labels.appendSlice(_.labels.items) catch { _.is_unsupported = true; return; };
        _.labels.clearRetainingCapacity();
        switch (canonical_body(hir, func)) {
            .Missing => { _.is_unsupported = true; },
            .Expression body => { _.byte(0); _.expression(body); },
            .Statements stmts => { _.byte(1); _.statements(stmts); },
        }
        _.labels.clearRetainingCapacity();
        _.labels.appendSlice(saved_labels.items[0..saved_label_len]) catch { _.is_unsupported = true; };
    }

    fn statements(*_, stmts: IdList) {
        _.number(stmts.len);
        for (stmt of _.input.file.hir.stmt_slice(stmts)) _.statement(stmt);
    }

    fn pattern(*_, pat: PatId, pat_of: PatternOf) {
        if (_.is_stopped()) return;
        const hir = _.input.file.hir;
        _.tag(.Pattern);
        switch (hir.pats[pat.idx()].kind) {
            .Missing => _.byte(0),
            .Ident => {
                _.byte(1);
                _.declare(if (pat_of == .Parameter) Decl{ Param: pat } else Decl{ Var: pat });
            },
            .Object props => {
                _.byte(2); _.number(props.len);
                let i: u32 = 0;
                while (i < props.len) : (i += 1) {
                    const prop = hir.pat_props[usize(props.start + i)];
                    _.byte(if (prop.is_rest) 1 else 0);
                    _.property_key(prop.key);
                    _.pattern(prop.value, pat_of);
                    _.expression(prop.default_expr);
                }
            },
            .Array elems => {
                _.byte(3); _.number(elems.len);
                let i: u32 = 0;
                while (i < elems.len) : (i += 1) {
                    const elem = hir.pat_elems[usize(elems.start + i)];
                    _.byte(if (elem.is_rest) 1 else 0);
                    _.pattern(elem.pat, pat_of);
                    _.expression(elem.default_expr);
                }
            },
        }
    }

    fn property_key(*_, key: PropKey) {
        switch (key) {
            .None => _.byte(0),
            .Name name => { const arr: [1]Atom = [name]; _.texts(1, &arr); },
            .Private => { _.is_unsupported = true; },
            .Computed expr => { const h: [1]u8 = [2]; const es: [1]ExprId = [expr]; const ss: [0]StmtId = undefined; _.node(&h, &es, ss[0..0]); },
        }
    }

    fn declaration(*_, decl_id: VarDeclId) {
        const decl = _.input.file.hir.var_decls[decl_id.idx()];
        _.tag(.Declaration);
        _.byte(@intFromEnum(decl.kind));
        _.pattern(decl.pat, .Variable);
        _.expression(decl.init);
    }

    fn texts(*_, code: u8, items: []const Atom) { _.byte(code); for (txt of items) _.text(txt); }

    fn node(*_, head: []const u8, exprs: []const ExprId, stmts: []const StmtId) {
        for (b of head) _.byte(b);
        for (e of exprs) _.expression(e);
        for (s of stmts) _.statement(s);
    }

    fn statement(*_, stmt: StmtId) {
        if (stmt.is_none()) { _.tag(.None); return; }
        if (_.is_stopped()) return;
        const hir = _.input.file.hir;
        const empty_e: [0]ExprId = undefined;
        const empty_s: [0]StmtId = undefined;
        _.tag(.Statement);
        switch (hir.stmts[canonical_statement(hir, stmt).idx()].kind) {
            .Empty => _.byte(0),
            .Debugger => _.byte(1),
            .Expr expr => { const h: [1]u8 = [2]; const es: [1]ExprId = [expr]; _.node(&h, &es, empty_s[0..0]); },
            .Var decls => {
                _.byte(3); _.number(decls.len);
                let i: u32 = 0;
                while (i < decls.len) : (i += 1) _.declaration(VarDeclId{ raw: decls.start + i });
            },
            .Fn func => { _.byte(4); _.function(func); },
            .Return value => { const h: [1]u8 = [5]; const es: [1]ExprId = [value]; _.node(&h, &es, empty_s[0..0]); },
            .If d => { const h: [1]u8 = [6]; const es: [1]ExprId = [d.test]; const ss: [2]StmtId = [d.yes, d.no]; _.node(&h, &es, &ss); },
            .For d => { const h: [1]u8 = [7]; const es: [2]ExprId = [d.test, d.update]; const ss: [2]StmtId = [d.init, d.body]; _.node(&h, &es, &ss); },
            .ForIn d => { const h: [1]u8 = [8]; const es: [1]ExprId = [d.expr]; const ss: [2]StmtId = [d.left, d.body]; _.node(&h, &es, &ss); },
            .ForOf d => { const aw: u8 = if (d.is_await) 1 else 0; const h: [2]u8 = [9, aw]; const es: [1]ExprId = [d.expr]; const ss: [2]StmtId = [d.left, d.body]; _.node(&h, &es, &ss); },
            .While d => { const h: [1]u8 = [10]; const es: [1]ExprId = [d.test]; const ss: [1]StmtId = [d.body]; _.node(&h, &es, &ss); },
            .DoWhile d => { const h: [1]u8 = [11]; const es: [1]ExprId = [d.test]; const ss: [1]StmtId = [d.body]; _.node(&h, &es, &ss); },
            .Block stmts => { if (stmts.is_empty()) { _.byte(0); } else { _.byte(12); _.statements(stmts); } },
            .Switch d => {
                const h: [1]u8 = [13]; const es: [1]ExprId = [d.expr]; _.node(&h, &es, empty_s[0..0]);
                _.number(d.cases.len);
                let i: u32 = 0;
                while (i < d.cases.len) : (i += 1) {
                    const c = hir.switch_cases[usize(d.cases.start + i)];
                    _.tag(.Case); _.expression(c.test); _.statements(c.body);
                }
            },
            .Try d => {
                const h: [1]u8 = [14]; const ss: [3]StmtId = [d.block, d.handler, d.finalizer]; _.node(&h, empty_e[0..0], &ss);
                if (d.param.is_some()) { _.declaration(d.param); } else { _.tag(.None); }
            },
            .Throw value => { const h: [1]u8 = [15]; const es: [1]ExprId = [value]; _.node(&h, &es, empty_s[0..0]); },
            .Break lbl => { _.byte(16); _.label(lbl); },
            .Continue lbl => { _.byte(17); _.label(lbl); },
            .Labeled d => {
                _.byte(18);
                _.labels.append(d.label) catch { _.is_unsupported = true; return; };
                _.statement(d.body);
                * = _.labels.pop();
            },
            .Directive raw => { const arr: [1]Atom = [raw]; _.texts(19, &arr); },
            else => { _.is_unsupported = true; },
        }
    }

    fn expressions(*_, exprs: IdList) {
        _.number(exprs.len);
        for (expr of _.input.file.hir.expr_slice(exprs)) _.expression(expr);
    }

    fn unary(*_, op: UnOp, operand: ExprId) {
        const hir = _.input.file.hir;
        const skipped = hir.skip_type_assertions(operand);
        let num_opt: f64? = null;
        if (!skipped.is_none() && skipped.idx() < hir.exprs.len) {
            switch (hir.exprs[skipped.idx()].kind) { .Number idx => { num_opt = hir.numbers[usize(idx)]; }, else => {} }
        }
        if (op == .Not && num_opt != null) {
            _.byte(if (num_opt.? == 0.0) 4 else 5);
        } else if (op == .Void && num_opt != null) {
            _.byte(1); _.tag(.Undefined);
        } else {
            const h: [2]u8 = [18, @intFromEnum(op)]; const es: [1]ExprId = [operand]; const empty_s: [0]StmtId = undefined;
            _.node(&h, &es, empty_s[0..0]);
        }
    }

    fn compares_type_name(left: ExprId, right: ExprId): bool {
        const hir = _.input.file.hir;
        const lk = hir.exprs[hir.skip_type_assertions(left).idx()].kind;
        const rk = hir.exprs[hir.skip_type_assertions(right).idx()].kind;
        const l_typeof = switch (lk) { .Unary u => u.op == .Typeof, else => false };
        const r_typeof = switch (rk) { .Unary u => u.op == .Typeof, else => false };
        const l_str = switch (lk) { .String => true, else => false };
        const r_str = switch (rk) { .String => true, else => false };
        return (l_typeof && r_str) || (l_str && r_typeof);
    }

    /// `"symbol" == kind` is `kind == "symbol"`: bundlers write either for the other.
    fn is_constant_compared_from_the_left(left: ExprId, right: ExprId): bool {
        return _.is_constant(left) && !_.is_constant(right);
    }

    fn is_constant(expr_in: ExprId): bool {
        const hir = _.input.file.hir;
        const expr = hir.skip_type_assertions(expr_in);
        if (expr.is_none() || expr.idx() >= hir.exprs.len) return false;
        return switch (hir.exprs[expr.idx()].kind) {
            .Null, .True, .False, .Number, .String => true,
            .Unary u => {
                if (u.op != .Void && u.op != .Not && u.op != .Minus) return false;
                const inner = hir.skip_type_assertions(u.operand);
                if (inner.is_none() || inner.idx() >= hir.exprs.len) return false;
                return switch (hir.exprs[inner.idx()].kind) { .Number => true, else => false };
            },
            .Ident name => name.eql(KNOWN_UNDEFINED) && switch (_.input.file.bound.binding(expr)) { .Free => true, else => false },
            else => false,
        };
    }

    fn call(*_, code: u8, call_id: CallId) {
        const c = _.input.file.hir.calls[call_id.idx()];
        const h: [2]u8 = [code, @intFromEnum(c.chain)]; const es: [1]ExprId = [c.callee]; const empty_s: [0]StmtId = undefined;
        _.node(&h, &es, empty_s[0..0]);
        _.expressions(c.args);
    }

    fn expression(*_, expr_in: ExprId) {
        if (expr_in.is_none()) { _.tag(.None); return; }
        if (_.is_stopped()) return;
        const hir = _.input.file.hir;
        const expr = hir.skip_type_assertions(expr_in);
        const empty_s: [0]StmtId = undefined;
        _.tag(.Expression);
        switch (hir.exprs[expr.idx()].kind) {
            .Missing => _.byte(0),
            .Ident name => { _.byte(1); _.identifier(expr, name); },
            .This => _.byte(2),
            .Null => _.byte(3),
            .True => _.byte(4),
            .False => _.byte(5),
            .Number idx => {
                _.byte(6);
                const bits = @as(u64, @bitCast(hir.numbers[usize(idx)]));
                let buf: [8]u8 = undefined;
                std.mem.writeInt(u64, &buf, bits, .little);
                _.found.bytes.appendSlice(&buf) catch { _.is_unsupported = true; };
            },
            .String txt => { const arr: [1]Atom = [txt]; _.texts(7, &arr); },
            .BigInt digits => { const arr: [1]Atom = [digits]; _.texts(8, &arr); },
            .Regex r => { const arr: [2]Atom = [r.pattern, r.flags]; _.texts(9, &arr); },
            .Template exprs => {
                _.byte(10); _.number(u32(hir.template_atom_ids.len));
                for (txt of hir.template_atom_ids) _.text(txt);
                _.expressions(exprs);
            },
            .Array elements => { _.byte(11); _.expressions(elements); },
            .Object props => {
                _.byte(12); _.number(props.len);
                let i: u32 = 0;
                while (i < props.len) : (i += 1) {
                    const prop = hir.props[usize(props.start + i)];
                    _.tag(.Property);
                    const pk: u8 = switch (prop.kind) { .Init, .Shorthand => 0, .Spread => 1, .Method => 2, .Getter => 3, .Setter => 4 };
                    _.byte(pk); _.property_key(prop.key); _.expression(prop.value);
                }
            },
            .Fn func => { _.byte(13); _.function(func); },
            .Dot d => { const h: [2]u8 = [14, @intFromEnum(d.chain)]; const es: [1]ExprId = [d.obj]; _.node(&h, &es, empty_s[0..0]); _.text(d.name); },
            .Index d => { const h: [2]u8 = [15, @intFromEnum(d.chain)]; const es: [2]ExprId = [d.obj, d.index]; _.node(&h, &es, empty_s[0..0]); },
            .Call c => _.call(16, c),
            .New c => _.call(17, c),
            .Unary u => _.unary(u.op, u.operand),
            .Binary b => {
                let op = b.op;
                if (op == .EqEq && _.compares_type_name(b.left, b.right)) { op = .EqEqEq; }
                else if (op == .NotEq && _.compares_type_name(b.left, b.right)) { op = .NotEqEq; }
                const swap = (op == .EqEq || op == .NotEq || op == .EqEqEq || op == .NotEqEq) && _.is_constant_compared_from_the_left(b.left, b.right);
                const h: [2]u8 = [19, @intFromEnum(op)];
                const es: [2]ExprId = if (swap) [b.right, b.left] else [b.left, b.right];
                _.node(&h, &es, empty_s[0..0]);
            },
            .Assign a => {
                const op_b: u8 = if (op := a.op) @intFromEnum(op) else 0xFF;
                const h: [2]u8 = [20, op_b]; const es: [2]ExprId = [a.target, a.value]; _.node(&h, &es, empty_s[0..0]);
            },
            .Cond c => { const br = hir.branches(c.branches); const h: [1]u8 = [21]; const es: [3]ExprId = [c.test, br.yes, br.no]; _.node(&h, &es, empty_s[0..0]); },
            .Spread operand => { const h: [1]u8 = [22]; const es: [1]ExprId = [operand]; _.node(&h, &es, empty_s[0..0]); },
            .Await operand => { const h: [1]u8 = [23]; const es: [1]ExprId = [operand]; _.node(&h, &es, empty_s[0..0]); },
            .Yield y => { const st: u8 = if (y.star) 1 else 0; const h: [2]u8 = [24, st]; const es: [1]ExprId = [y.value]; _.node(&h, &es, empty_s[0..0]); },
            .NewTarget => _.byte(25),
            else => { _.is_unsupported = true; },
        }
        _.tag(.End);
    }
}

pub fn canonical_function(allocator: std.mem.Allocator, input: *const CanonicalInput, func: FnId): CanonicalFunction? {
    let found = CanonicalFunction.initDefault(allocator);
    found.bytes.ensureTotalCapacity(USUAL_BYTES) catch {};
    let writer = Writer{
        input: input,
        locals: std.array_list.Managed(SymbolId).init(allocator),
        labels: std.array_list.Managed(Atom).init(allocator),
        found: move found,
        root: func,
        is_unsupported: false,
        candidates: if (k := input.known) Candidates{ known: k, compared: 0 } else null,
    };
    writer.function(func);
    if (writer.is_unsupported) return null;
    let result = CanonicalFunction.initDefault(allocator);
    result.bytes.appendSlice(writer.found.bytes.items) catch return null;
    result.outer_names.appendSlice(writer.found.outer_names.items) catch return null;
    result.inner_functions.appendSlice(writer.found.inner_functions.items) catch return null;
    result.globals.appendSlice(writer.found.globals.items) catch return null;
    return result;
}
