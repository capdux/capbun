// Source: bun-v1.5.0 src/aot/known_helpers/wrappers.rs | Eco: decouple

import canonical from "./canonical.cp";
import quiet from "./quiet.cp";
import table_mod from "./table.cp";

pub const Atom = quiet.Atom;
pub const KNOWN_CALL = quiet.KNOWN_CALL;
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
pub const Chain = quiet.Chain;
pub const Flags = quiet.Flags;
pub const FnBody = quiet.FnBody;
pub const FnKind = quiet.FnKind;
pub const PropKey = quiet.PropKey;
pub const PropKind = quiet.PropKind;
pub const VarKind = quiet.VarKind;
pub const HirFile = quiet.HirFile;
pub const has_fixed_binding = quiet.has_fixed_binding;
pub const is_global_undefined = quiet.is_global_undefined;
pub const is_global_name = quiet.is_global_name;
pub const plain_member = quiet.plain_member;

pub const CanonicalBody = canonical.CanonicalBody;
pub const CanonicalFunction = canonical.CanonicalFunction;
pub const Decl = canonical.Decl;
pub const FindInput = canonical.FindInput;
pub const OuterName = canonical.OuterName;
pub const canonical_body = canonical.canonical_body;

pub const WrapperKind = table_mod.WrapperKind;
pub const AfterThrow = table_mod.AfterThrow;
pub const WrapperArgument = table_mod.WrapperArgument;
pub const Wrapper = table_mod.Wrapper;
pub const Reference = table_mod.Reference;
pub const Shape = table_mod.Shape;
pub const TableEntry = table_mod.TableEntry;

const PATH_OBJECT_KEYS: [2]([]const u8) = ["Object", "keys"];
const PATH_OBJECT_GET_OWN_PROPERTY_NAMES: [2]([]const u8) = ["Object", "getOwnPropertyNames"];
const GET_OWN_PROPERTY_NAMES: Reference = Reference{ Global: &PATH_OBJECT_GET_OWN_PROPERTY_NAMES };
const MAX_RECURSION_DEPTH: u32 = 128;

pub union(enum) Value {
    Undefined: void, Null: void, Boolean: bool, Number: f64,
    /// What the wrapper takes: the body, or a literal that holds it.
    Wrapped: void, BodyInLiteral: void, NamesOfLiteral: void, NameOfBody: void,
    Module: void, FirstExports: void, Exports: void, AnswerOfBody: void,
    Thrown: void, ListOfThrown: void, Function: FnId,

    fn eql(other: Value): bool {
        return switch (_) {
            .Undefined => switch (other) { .Undefined => true, else => false },
            .Null => switch (other) { .Null => true, else => false },
            .Boolean a => switch (other) { .Boolean b => a == b, else => false },
            .Number a => switch (other) { .Number b => a == b, else => false },
            .Wrapped => switch (other) { .Wrapped => true, else => false },
            .BodyInLiteral => switch (other) { .BodyInLiteral => true, else => false },
            .NamesOfLiteral => switch (other) { .NamesOfLiteral => true, else => false },
            .NameOfBody => switch (other) { .NameOfBody => true, else => false },
            .Module => switch (other) { .Module => true, else => false },
            .FirstExports => switch (other) { .FirstExports => true, else => false },
            .Exports => switch (other) { .Exports => true, else => false },
            .AnswerOfBody => switch (other) { .AnswerOfBody => true, else => false },
            .Thrown => switch (other) { .Thrown => true, else => false },
            .ListOfThrown => switch (other) { .ListOfThrown => true, else => false },
            .Function a => switch (other) { .Function b => a.eql(b), else => false },
        };
    }
}

union(enum) EvalResult { Ok: Value, Throw: Value, Unknown: void }
union(enum) StmtEvalResult { Ok: Value?, Throw: Value, Unknown: void }
union(enum) BoolEvalResult { Ok: bool, Unknown: void }
union(enum) UnitEvalResult { Ok: void, Unknown: void }
struct MemberEvalPair { object: Value, member: Value }
union(enum) MemberEvalResult { Ok: MemberEvalPair, Throw: Value, Unknown: void }

union(enum) RunAnswer {
    Ok: Value, Thrown: Value,
    fn eql(other: RunAnswer): bool {
        return switch (_) {
            .Ok a => switch (other) { .Ok b => a.eql(b), .Thrown => false },
            .Thrown a => switch (other) { .Thrown b => a.eql(b), .Ok => false },
        };
    }
}

struct VarEntry {
    symbol: SymbolId, value: Value,
    fn eql(other: VarEntry): bool { return _.symbol.eql(other.symbol) && _.value.eql(other.value); }
}

enum EndOfBody: u8 { Returns, Throws }
/// A body that the run calls once.
struct CalledBody { end: EndOfBody, has_made_module: bool }

struct CallOfBody {
    is_in_literal: bool,
    arguments: std.array_list.Managed(Value),
    variables: std.array_list.Managed(VarEntry),
    ~init() { _.arguments.deinit(); _.variables.deinit(); }
}

struct Run {
    answer: RunAnswer,
    variables: std.array_list.Managed(VarEntry),
    call: CallOfBody?,
    ~init() {
        _.variables.deinit();
        if (_.call != null) { let c = move _.call.?; c.~init(); _.call = null; }
    }
}

pub struct WrapperFound {
    entry: TableEntry,
    canonical_fn: CanonicalFunction,
    ~init() { _.entry.~init(); _.canonical_fn.~init(); }
}

fn vars_eql(a: []const VarEntry, b: []const VarEntry): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (!a[i].eql(b[i])) return false; }
    return true;
}

fn values_eql(a: []const Value, b: []const Value): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (!a[i].eql(b[i])) return false; }
    return true;
}

fn names_global(file: *const FindInput, expression: ExprId, path: []const ([]const u8)): bool {
    if (path.len == 0) return false;
    let cur = file.hir.skip_type_assertions(expression);
    let idx = path.len;
    while (idx > 1) {
        idx -= 1;
        const pm = plain_member(file.hir, cur) ?? return false;
        if (!std.mem.eql(u8, file.atoms.bytes(pm.name), path[idx])) return false;
        cur = file.hir.skip_type_assertions(pm.object);
    }
    if (cur.is_none() || cur.idx() >= file.hir.exprs.len) return false;
    return switch (file.hir.exprs[cur.idx()].kind) {
        .Ident name => std.mem.eql(u8, file.atoms.bytes(name), path[0]) && is_global_name(file.bound, cur),
        else => false,
    };
}

fn bound_declared_symbol(bound: *const quiet.Bound, decl: Decl): SymbolId {
    return switch (decl) {
        .Fn f => if (f.idx() < bound.declared_fn_symbols.len) bound.declared_fn_symbols[f.idx()] else SymbolId.NONE,
        .Param p => if (p.idx() < bound.declared_pat_symbols.len) bound.declared_pat_symbols[p.idx()] else SymbolId.NONE,
        .Var p => if (p.idx() < bound.declared_pat_symbols.len) bound.declared_pat_symbols[p.idx()] else SymbolId.NONE,
    };
}

fn is_plain_function(hir: *const HirFile, function: FnId): bool {
    const record = hir.fns[function.idx()];
    return (record.kind == .Decl || record.kind == .Expr || record.kind == .Arrow)
        && !record.flags.intersects(Flags.ASYNC | Flags.GENERATOR);
}

pub fn may_wrap_modules(hir: *const HirFile, function: FnId): bool {
    let returned_expr: ExprId = ExprId.NONE;
    switch (canonical_body(hir, function)) {
        .Missing => return false,
        .Expression val => { returned_expr = val; },
        .Statements stmts => {
            const slice = hir.stmt_slice(stmts);
            if (slice.len == 0) return false;
            switch (hir.stmts[slice[slice.len - 1].idx()].kind) {
                .Return val => { if (!val.is_some()) return false; returned_expr = val; },
                else => return false,
            }
        },
    }
    const skipped = hir.skip_type_assertions(returned_expr);
    if (skipped.is_none() || skipped.idx() >= hir.exprs.len) return false;
    let returned: FnId = undefined;
    switch (hir.exprs[skipped.idx()].kind) { .Fn f => { returned = f; }, else => return false }
    return !hir.fns[function.idx()].params.is_empty() && hir.fns[returned.idx()].params.is_empty()
        && is_plain_function(hir, function) && is_plain_function(hir, returned);
}

fn is_true(value: Value): BoolEvalResult {
    return switch (value) {
        .Undefined, .Null => BoolEvalResult{ Ok: false },
        .Boolean b => BoolEvalResult{ Ok: b },
        .Number num => BoolEvalResult{ Ok: num != 0.0 && !std.math.isNan(num) },
        .Wrapped, .BodyInLiteral, .NamesOfLiteral, .Module, .ListOfThrown, .Function => BoolEvalResult{ Ok: true },
        .NameOfBody, .FirstExports, .Exports, .AnswerOfBody, .Thrown => BoolEvalResult{ Unknown: {} },
    };
}

fn is_nullish(value: Value): BoolEvalResult {
    return switch (value) {
        .Undefined, .Null => BoolEvalResult{ Ok: true },
        .Boolean, .Number, .NameOfBody => BoolEvalResult{ Ok: false },
        else => switch (is_true(value)) { .Ok => BoolEvalResult{ Ok: false }, .Unknown => BoolEvalResult{ Unknown: {} } },
    };
}

fn is_primitive_value(value: Value): bool { return switch (value) { .Undefined, .Null, .Boolean, .Number => true, else => false }; }
fn is_null_or_undef(value: Value): bool { return switch (value) { .Undefined, .Null => true, else => false }; }

fn is_equal(left: Value, right: Value, is_strict: bool): BoolEvalResult {
    if (is_null_or_undef(left) || is_null_or_undef(right)) {
        const ln = switch (is_nullish(left)) { .Ok b => b, .Unknown => return BoolEvalResult{ Unknown: {} } };
        const rn = switch (is_nullish(right)) { .Ok b => b, .Unknown => return BoolEvalResult{ Unknown: {} } };
        return BoolEvalResult{ Ok: (ln && rn) && (!is_strict || left.eql(right)) };
    }
    if (is_strict && is_primitive_value(left) && is_primitive_value(right)) return BoolEvalResult{ Ok: left.eql(right) };
    return BoolEvalResult{ Unknown: {} };
}

struct Evaluator {
    allocator: std.mem.Allocator,
    file: *const FindInput,
    variables: std.array_list.Managed(VarEntry),
    variables_of_wrapper: usize,
    body: CalledBody?,
    call: CallOfBody?,
    exports: Atom?,
    outer_names: std.array_list.Managed(OuterName),
    globals: std.array_list.Managed(ExprId),
    depth: u32,

    ~init() {
        _.variables.deinit();
        if (_.call != null) { let c = move _.call.?; c.~init(); _.call = null; }
        _.outer_names.deinit();
        _.globals.deinit();
    }

    fn call_wrapper(*_, function: FnId): FnId? {
        const hir = _.file.hir;
        const params = hir.fns[function.idx()].params;
        let idx: u32 = 0;
        while (idx < params.len) : (idx += 1) {
            const param = hir.params[usize(params.start + idx)];
            if (param.flags.contains(Flags.REST) || param.default_expr.is_some()) return null;
            const val = if (idx == 0) Value{ Wrapped: {} } else Value{ Undefined: {} };
            switch (_.declare(Decl{ Param: param.pat }, param.pat, val)) { .Ok => {}, .Unknown => return null }
        }
        const ret_res = switch (hir.fns[function.idx()].body) {
            .None => return null,
            .Expr val => _.evaluate(val),
            .Block stmts => switch (_.run_statements(stmts)) {
                .Ok opt => EvalResult{ Ok: opt ?? Value{ Undefined: {} } },
                .Throw t => EvalResult{ Throw: t },
                .Unknown => EvalResult{ Unknown: {} },
            },
        };
        return switch (ret_res) {
            .Ok v => switch (v) { .Function returned => { _.variables_of_wrapper = _.variables.items.len; return returned; }, else => null },
            else => null,
        };
    }

    fn describe(*_, returned: FnId): Wrapper? {
        let before = std.array_list.Managed(VarEntry).init(_.allocator);
        defer before.deinit();
        before.appendSlice(_.variables.items) catch return null;
        let first_opt = _.run(returned, before.items, .Returns);
        if (first_opt == null) return null;
        let first = move first_opt.?; defer first.~init();
        if (first.call == null) return null;
        let call = move first.call.?; first.call = null; defer call.~init();
        let is_commonjs = false;
        for (arg of call.arguments.items) {
            switch (arg) { .Module, .FirstExports => { is_commonjs = true; break; }, else => {} }
        }
        const kind: WrapperKind = if (is_commonjs) .CommonJs else .Esm;
        const answer = if (is_commonjs) Value{ Exports: {} } else Value{ AnswerOfBody: {} };
        const answer_of_half = if (kind == .CommonJs) Value{ Exports: {} } else Value{ Undefined: {} };
        let keeps_exports = false;
        for (ent of first.variables.items) { if (ent.value.eql(Value{ Exports: {} })) { keeps_exports = true; break; } }
        if (!first.answer.eql(RunAnswer{ Ok: answer }) || keeps_exports
            || !_.only_answers(returned, first.variables.items, RunAnswer{ Ok: answer })
            || !_.only_answers(returned, call.variables.items, RunAnswer{ Ok: answer_of_half })) return null;
        let thrown_opt = _.run(returned, before.items, .Throws);
        if (thrown_opt == null) return null;
        let thrown = move thrown_opt.?; defer thrown.~init();
        if (!thrown.answer.eql(RunAnswer{ Thrown: Value{ Thrown: {} } })) return null;
        let after_throw: AfterThrow = .ReturnsPartialExports;
        if (_.only_answers(returned, thrown.variables.items, RunAnswer{ Ok: answer_of_half })) {
            after_throw = .ReturnsPartialExports;
        } else if (_.only_answers(returned, thrown.variables.items, RunAnswer{ Thrown: Value{ Thrown: {} } })) {
            after_throw = .ThrowsAgain;
        } else if (_.starts_anew(returned, thrown.variables.items, &first, &call)) {
            after_throw = .RunsBodyAgain;
        } else return null;
        let arguments: [3]WrapperArgument = [.Undefined, .Undefined, .Undefined];
        if (is_commonjs) {
            if (call.arguments.items.len > arguments.len) return null;
            let ai: usize = 0;
            while (ai < call.arguments.items.len) : (ai += 1) {
                arguments[ai] = switch (call.arguments.items[ai]) {
                    .Undefined => .Undefined, .FirstExports => .Exports, .Module => .Module, else => return null,
                };
            }
        }
        return Wrapper{ kind: kind, takes_literal: call.is_in_literal, after_throw: after_throw, exports: _.exports, arguments: arguments };
    }

    fn run(*_, returned: FnId, before: []const VarEntry, end: EndOfBody?): Run? {
        _.variables.clearRetainingCapacity();
        _.variables.appendSlice(before) catch return null;
        _.body = if (e := end) CalledBody{ end: e, has_made_module: false } else null;
        if (_.call != null) { let old = move _.call.?; old.~init(); _.call = null; }
        const evaluated = switch (_.file.hir.fns[returned.idx()].body) {
            .None => return null,
            .Expr val => _.evaluate(val),
            .Block stmts => switch (_.run_statements(stmts)) {
                .Ok opt => EvalResult{ Ok: opt ?? Value{ Undefined: {} } },
                .Throw t => EvalResult{ Throw: t },
                .Unknown => EvalResult{ Unknown: {} },
            },
        };
        const answer = switch (evaluated) { .Ok v => RunAnswer{ Ok: v }, .Throw t => RunAnswer{ Thrown: t }, .Unknown => return null };
        if (_.variables_of_wrapper < _.variables.items.len) _.variables.shrinkRetainingCapacity(_.variables_of_wrapper);
        let vars_copy = std.array_list.Managed(VarEntry).init(_.allocator);
        vars_copy.appendSlice(_.variables.items) catch { vars_copy.deinit(); return null; };
        let taken_call: CallOfBody? = null;
        if (_.call != null) { taken_call = move _.call.?; _.call = null; }
        return Run{ answer: answer, variables: move vars_copy, call: move taken_call };
    }

    fn only_answers(*_, returned: FnId, vars: []const VarEntry, answer: RunAnswer): bool {
        let r_opt = _.run(returned, vars, null);
        if (r_opt == null) return false;
        let r = move r_opt.?; defer r.~init();
        return r.answer.eql(answer) && vars_eql(r.variables.items, vars);
    }

    fn starts_anew(*_, returned: FnId, vars: []const VarEntry, first: *const Run, call: *const CallOfBody): bool {
        for (ent of vars) {
            switch (ent.value) { .Module, .FirstExports, .Exports, .AnswerOfBody => return false, else => {} }
        }
        let again_opt = _.run(returned, vars, .Returns);
        if (again_opt == null) return false;
        let again = move again_opt.?; defer again.~init();
        if (!again.answer.eql(first.answer) || !vars_eql(again.variables.items, first.variables.items) || again.call == null) return false;
        const ac = again.call.?;
        if (ac.is_in_literal != call.is_in_literal || !values_eql(ac.arguments.items, call.arguments.items) || !vars_eql(ac.variables.items, call.variables.items)) return false;
        let throw_opt = _.run(returned, vars, .Throws);
        if (throw_opt == null) return false;
        let tr = move throw_opt.?; defer tr.~init();
        return tr.answer.eql(RunAnswer{ Thrown: Value{ Thrown: {} } }) && vars_eql(tr.variables.items, vars);
    }

    fn declare(*_, decl: Decl, pattern: PatId, value: Value): UnitEvalResult {
        switch (_.file.hir.pats[pattern.idx()].kind) { .Ident => {}, else => return UnitEvalResult{ Unknown: {} } }
        const sym = bound_declared_symbol(_.file.bound, decl);
        if (sym.is_none() || _.file.bound.is_visible_to_eval(sym)) return UnitEvalResult{ Unknown: {} };
        for (*ent of _.variables.items) { if (ent.symbol.eql(sym)) { ent.value = value; return UnitEvalResult{ Ok: {} }; } }
        _.variables.append(VarEntry{ symbol: sym, value: value }) catch return UnitEvalResult{ Unknown: {} };
        return UnitEvalResult{ Ok: {} };
    }

    fn holds_variable(pattern: PatId): bool {
        const sym = bound_declared_symbol(_.file.bound, Decl{ Var: pattern });
        for (ent of _.variables.items) { if (ent.symbol.eql(sym)) return true; }
        return false;
    }

    fn run_statements(*_, stmts: IdList): StmtEvalResult {
        for (stmt of _.file.hir.stmt_slice(stmts)) {
            switch (_.run_statement(stmt)) {
                .Ok opt => { if (ret := opt) return StmtEvalResult{ Ok: ret }; },
                .Throw t => return StmtEvalResult{ Throw: t },
                .Unknown => return StmtEvalResult{ Unknown: {} },
            }
        }
        return StmtEvalResult{ Ok: null };
    }

    fn run_statement(*_, stmt: StmtId): StmtEvalResult {
        if (_.depth >= MAX_RECURSION_DEPTH) return StmtEvalResult{ Unknown: {} };
        _.depth += 1; defer _.depth -= 1;
        const hir = _.file.hir;
        return switch (hir.stmts[stmt.idx()].kind) {
            .Empty => StmtEvalResult{ Ok: null },
            .Expr val => switch (_.evaluate(val)) { .Ok => StmtEvalResult{ Ok: null }, .Throw t => StmtEvalResult{ Throw: t }, .Unknown => StmtEvalResult{ Unknown: {} } },
            .Return val => {
                if (val.is_none()) return StmtEvalResult{ Ok: Value{ Undefined: {} } };
                return switch (_.evaluate(val)) { .Ok v => StmtEvalResult{ Ok: v }, .Throw t => StmtEvalResult{ Throw: t }, .Unknown => StmtEvalResult{ Unknown: {} } };
            },
            .Throw val => switch (_.evaluate(val)) { .Ok v => StmtEvalResult{ Throw: v }, .Throw t => StmtEvalResult{ Throw: t }, .Unknown => StmtEvalResult{ Unknown: {} } },
            .Block stmts => _.run_statements(stmts),
            .If d => {
                const tv = switch (_.evaluate(d.test)) { .Ok v => v, .Throw t => return StmtEvalResult{ Throw: t }, .Unknown => return StmtEvalResult{ Unknown: {} } };
                const cond = switch (is_true(tv)) { .Ok b => b, .Unknown => return StmtEvalResult{ Unknown: {} } };
                if (cond) return _.run_statement(d.yes);
                return if (d.no.is_some()) _.run_statement(d.no) else StmtEvalResult{ Ok: null };
            },
            .Var decls => {
                let i: u32 = 0;
                while (i < decls.len) : (i += 1) {
                    const decl = hir.var_decls[usize(decls.start + i)];
                    let val = Value{ Undefined: {} };
                    if (decl.init.is_some()) {
                        val = switch (_.evaluate(decl.init)) { .Ok v => v, .Throw t => return StmtEvalResult{ Throw: t }, .Unknown => return StmtEvalResult{ Unknown: {} } };
                    } else if (decl.kind == .Var && _.holds_variable(decl.pat)) continue;
                    switch (_.declare(Decl{ Var: decl.pat }, decl.pat, val)) { .Ok => {}, .Unknown => return StmtEvalResult{ Unknown: {} } }
                }
                return StmtEvalResult{ Ok: null };
            },
            .Try d => {
                if (!d.handler.is_some() || !d.finalizer.is_none()) return StmtEvalResult{ Unknown: {} };
                const res = _.run_statement(d.block);
                return switch (res) {
                    .Throw thrown => {
                        switch (_.bind_thrown(d.param, thrown)) { .Ok => {}, .Unknown => return StmtEvalResult{ Unknown: {} } }
                        return _.run_statement(d.handler);
                    },
                    else => res,
                };
            },
            else => StmtEvalResult{ Unknown: {} },
        };
    }

    fn bind_thrown(*_, param: VarDeclId, thrown: Value): UnitEvalResult {
        if (param.is_none()) return UnitEvalResult{ Ok: {} };
        const pattern = _.file.hir.var_decls[param.idx()].pat;
        return _.declare(Decl{ Var: pattern }, pattern, thrown);
    }

    fn find_variable_index(name: ExprId): usize? {
        const bound = _.file.bound;
        if (!has_fixed_binding(bound, name)) return null;
        switch (bound.binding(name)) {
            .Symbol sym => {
                let i: usize = 0;
                while (i < _.variables.items.len) : (i += 1) { if (_.variables.items[i].symbol.eql(sym)) return i; }
                return null;
            },
            else => return null,
        }
    }

    fn evaluate(*_, expr_in: ExprId): EvalResult {
        if (_.depth >= MAX_RECURSION_DEPTH) return EvalResult{ Unknown: {} };
        _.depth += 1; defer _.depth -= 1;
        const hir = _.file.hir;
        const expr = hir.skip_type_assertions(expr_in);
        switch (_.file.decisions.decision(expr)) {
            .Unknown => {},
            .Constant c => return switch (c) {
                .Undefined => EvalResult{ Ok: Value{ Undefined: {} } },
                .Null => EvalResult{ Ok: Value{ Null: {} } },
                .Boolean b => EvalResult{ Ok: Value{ Boolean: b } },
                .Number n => EvalResult{ Ok: Value{ Number: n } },
                .Other => EvalResult{ Unknown: {} },
            },
            .Other => return EvalResult{ Unknown: {} },
        }
        if (is_global_undefined(hir, _.file.bound, expr)) return EvalResult{ Ok: Value{ Undefined: {} } };
        return switch (hir.exprs[expr.idx()].kind) {
            .Null => EvalResult{ Ok: Value{ Null: {} } },
            .True => EvalResult{ Ok: Value{ Boolean: true } },
            .False => EvalResult{ Ok: Value{ Boolean: false } },
            .Number idx => EvalResult{ Ok: Value{ Number: hir.numbers[usize(idx)] } },
            .Fn f => EvalResult{ Ok: Value{ Function: f } },
            .Ident => if (vi := _.find_variable_index(expr)) EvalResult{ Ok: _.variables.items[vi].value } else EvalResult{ Unknown: {} },
            .Object props => {
                if (props.len != 1) return EvalResult{ Unknown: {} };
                const prop = hir.props[usize(props.start)];
                let prop_name: Atom = undefined;
                switch (prop.key) { .Name n => { prop_name = n; }, else => return EvalResult{ Unknown: {} } }
                const val_is_empty_obj = switch (hir.exprs[prop.value.idx()].kind) { .Object held => held.is_empty(), else => false };
                const is_plain = prop.kind == .Init && !prop.is_proto_setter_flag && val_is_empty_obj;
                let is_first = false;
                if (_.call == null && _.body != null) {
                    let b = _.body.?;
                    if (!b.has_made_module) { b.has_made_module = true; _.body = b; is_first = true; }
                }
                let holds_module = false;
                for (ent of _.variables.items) { if (ent.value.eql(Value{ Module: {} })) { holds_module = true; break; } }
                if (!is_plain || !is_first || holds_module) return EvalResult{ Unknown: {} };
                if (exp := _.exports) { if (!exp.eql(prop_name)) return EvalResult{ Unknown: {} }; } else { _.exports = prop_name; }
                return EvalResult{ Ok: Value{ Module: {} } };
            },
            .Array elems => {
                const slice = hir.expr_slice(elems);
                if (slice.len != 1) return EvalResult{ Unknown: {} };
                const v = switch (_.evaluate(slice[0])) { .Ok val => val, .Throw t => return EvalResult{ Throw: t }, .Unknown => return EvalResult{ Unknown: {} } };
                return switch (v) { .Thrown => EvalResult{ Ok: Value{ ListOfThrown: {} } }, else => EvalResult{ Unknown: {} } };
            },
            .Unary u => {
                if (u.op == .Not) {
                    const ov = switch (_.evaluate(u.operand)) { .Ok v => v, .Throw t => return EvalResult{ Throw: t }, .Unknown => return EvalResult{ Unknown: {} } };
                    const tr = switch (is_true(ov)) { .Ok b => b, .Unknown => return EvalResult{ Unknown: {} } };
                    return EvalResult{ Ok: Value{ Boolean: !tr } };
                } else if (u.op == .Void) {
                    return switch (_.evaluate(u.operand)) { .Ok => EvalResult{ Ok: Value{ Undefined: {} } }, .Throw t => EvalResult{ Throw: t }, .Unknown => EvalResult{ Unknown: {} } };
                }
                return EvalResult{ Unknown: {} };
            },
            .Binary b => _.evaluate_binary(b.op, b.left, b.right),
            .Cond c => {
                const br = hir.branches(c.branches);
                const tv = switch (_.evaluate(c.test)) { .Ok v => v, .Throw t => return EvalResult{ Throw: t }, .Unknown => return EvalResult{ Unknown: {} } };
                const cond = switch (is_true(tv)) { .Ok b => b, .Unknown => return EvalResult{ Unknown: {} } };
                return if (cond) _.evaluate(br.yes) else _.evaluate(br.no);
            },
            .Assign a => {
                const vi = _.find_variable_index(a.target) ?? return EvalResult{ Unknown: {} };
                const held = _.variables.items[vi].value;
                let is_stored = true;
                if (op := a.op) {
                    if (op == .Or) { is_stored = switch (is_true(held)) { .Ok b => !b, .Unknown => return EvalResult{ Unknown: {} } }; }
                    else if (op == .And) { is_stored = switch (is_true(held)) { .Ok b => b, .Unknown => return EvalResult{ Unknown: {} } }; }
                    else if (op == .Nullish) { is_stored = switch (is_nullish(held)) { .Ok b => b, .Unknown => return EvalResult{ Unknown: {} } }; }
                    else return EvalResult{ Unknown: {} };
                }
                if (!is_stored) return EvalResult{ Ok: held };
                const val = switch (_.evaluate(a.value)) { .Ok v => v, .Throw t => return EvalResult{ Throw: t }, .Unknown => return EvalResult{ Unknown: {} } };
                const vi2 = _.find_variable_index(a.target) ?? return EvalResult{ Unknown: {} };
                _.variables.items[vi2].value = val;
                return EvalResult{ Ok: val };
            },
            .Dot d => if (d.chain != .No) EvalResult{ Unknown: {} } else switch (_.evaluate_member(expr)) { .Ok pair => EvalResult{ Ok: pair.member }, .Throw t => EvalResult{ Throw: t }, .Unknown => EvalResult{ Unknown: {} } },
            .Index d => if (d.chain != .No) EvalResult{ Unknown: {} } else switch (_.evaluate_member(expr)) { .Ok pair => EvalResult{ Ok: pair.member }, .Throw t => EvalResult{ Throw: t }, .Unknown => EvalResult{ Unknown: {} } },
            .Call c => _.evaluate_call(c),
            else => EvalResult{ Unknown: {} },
        };
    }

    fn evaluate_binary(*_, op: BinOp, left: ExprId, right: ExprId): EvalResult {
        const held = switch (_.evaluate(left)) { .Ok v => v, .Throw t => return EvalResult{ Throw: t }, .Unknown => return EvalResult{ Unknown: {} } };
        if (op == .Comma) return _.evaluate(right);
        if (op == .And) { const tr = switch (is_true(held)) { .Ok b => b, .Unknown => return EvalResult{ Unknown: {} } }; return if (!tr) EvalResult{ Ok: held } else _.evaluate(right); }
        if (op == .Or) { const tr = switch (is_true(held)) { .Ok b => b, .Unknown => return EvalResult{ Unknown: {} } }; return if (tr) EvalResult{ Ok: held } else _.evaluate(right); }
        if (op == .Nullish) { const nu = switch (is_nullish(held)) { .Ok b => b, .Unknown => return EvalResult{ Unknown: {} } }; return if (!nu) EvalResult{ Ok: held } else _.evaluate(right); }
        if (op == .EqEq || op == .EqEqEq || op == .NotEq || op == .NotEqEq) {
            const compared = switch (_.evaluate(right)) { .Ok v => v, .Throw t => return EvalResult{ Throw: t }, .Unknown => return EvalResult{ Unknown: {} } };
            const is_strict = op == .EqEqEq || op == .NotEqEq;
            const is_negated = op == .NotEq || op == .NotEqEq;
            const is_same = switch (is_equal(held, compared, is_strict)) { .Ok b => b, .Unknown => return EvalResult{ Unknown: {} } };
            return EvalResult{ Ok: Value{ Boolean: is_same != is_negated } };
        }
        return EvalResult{ Unknown: {} };
    }

    /// The object and the member.
    fn evaluate_member(*_, member: ExprId): MemberEvalResult {
        const hir = _.file.hir;
        const mk = hir.member_key(member) ?? return MemberEvalResult{ Unknown: {} };
        const obj = switch (_.evaluate(mk.object)) { .Ok v => v, .Throw t => return MemberEvalResult{ Throw: t }, .Unknown => return MemberEvalResult{ Unknown: {} } };
        switch (obj) {
            .Module => switch (mk.key) {
                .Name name => {
                    if (exp := _.exports) {
                        if (exp.eql(name)) {
                            const found = if (_.body != null && _.call == null) Value{ FirstExports: {} } else Value{ Exports: {} };
                            return MemberEvalResult{ Ok: MemberEvalPair{ object: obj, member: found } };
                        }
                    }
                    return MemberEvalResult{ Unknown: {} };
                },
                else => return MemberEvalResult{ Unknown: {} },
            },
            .Wrapped, .NamesOfLiteral, .ListOfThrown => {
                let idx_expr: ExprId = ExprId.NONE;
                switch (hir.exprs[member.idx()].kind) { .Index d => { idx_expr = d.index; }, else => return MemberEvalResult{ Unknown: {} } }
                const iv = switch (_.evaluate(idx_expr)) { .Ok v => v, .Throw t => return MemberEvalResult{ Throw: t }, .Unknown => return MemberEvalResult{ Unknown: {} } };
                if (obj.eql(Value{ Wrapped: {} }) && iv.eql(Value{ NameOfBody: {} })) return MemberEvalResult{ Ok: MemberEvalPair{ object: obj, member: Value{ BodyInLiteral: {} } } };
                if (obj.eql(Value{ NamesOfLiteral: {} }) && iv.eql(Value{ Number: 0.0 })) return MemberEvalResult{ Ok: MemberEvalPair{ object: obj, member: Value{ NameOfBody: {} } } };
                if (obj.eql(Value{ ListOfThrown: {} }) && iv.eql(Value{ Number: 0.0 })) return MemberEvalResult{ Ok: MemberEvalPair{ object: obj, member: Value{ Thrown: {} } } };
                return MemberEvalResult{ Unknown: {} };
            },
            else => return MemberEvalResult{ Unknown: {} },
        }
    }

    fn lists_names(*_, callee: ExprId): bool {
        const hir = _.file.hir;
        const bound = _.file.bound;
        switch (hir.exprs[callee.idx()].kind) {
            .Ident => {
                if (_.find_variable_index(callee) != null) return false;
                switch (bound.binding(callee)) {
                    .Symbol sym => {
                        if (!has_fixed_binding(bound, callee)) return false;
                        const name = OuterName{ Symbol: sym };
                        for (existing of _.outer_names.items) { if (existing.eql(name)) return true; }
                        _.outer_names.append(name) catch return false;
                        return true;
                    },
                    else => return false,
                }
            },
            .Dot d => {
                const is_list = names_global(_.file, callee, &PATH_OBJECT_KEYS)
                    || names_global(_.file, callee, &PATH_OBJECT_GET_OWN_PROPERTY_NAMES);
                if (is_list) {
                    let found = false;
                    for (g of _.globals.items) { if (g.raw == d.obj.raw) { found = true; break; } }
                    if (!found) _.globals.append(d.obj) catch return false;
                }
                return is_list;
            },
            else => return false,
        }
    }

    fn evaluate_call(*_, call_id: CallId): EvalResult {
        const hir = _.file.hir;
        const site = hir.calls[call_id.idx()];
        const callee = hir.skip_type_assertions(site.callee);
        if (site.chain != .No) return EvalResult{ Unknown: {} };
        let called_val: Value? = null;
        let takes_receiver = false;
        switch (hir.exprs[callee.idx()].kind) {
            .Dot d => {
                if (d.name.eql(KNOWN_CALL) && d.chain == .No) {
                    called_val = switch (_.evaluate(d.obj)) { .Ok v => v, .Throw t => return EvalResult{ Throw: t }, .Unknown => return EvalResult{ Unknown: {} } };
                    takes_receiver = true;
                }
            },
            .Ident => { if (vi := _.find_variable_index(callee)) called_val = _.variables.items[vi].value; },
            else => {
                called_val = switch (_.evaluate(callee)) { .Ok v => v, .Throw t => return EvalResult{ Throw: t }, .Unknown => return EvalResult{ Unknown: {} } };
            },
        }
        let arguments = std.array_list.Managed(Value).init(_.allocator);
        errdefer arguments.deinit();
        for (arg of hir.expr_slice(site.args)) {
            switch (hir.exprs[arg.idx()].kind) { .Spread => { arguments.deinit(); return EvalResult{ Unknown: {} }; }, else => {} }
            const av = switch (_.evaluate(arg)) {
                .Ok v => v,
                .Throw t => { arguments.deinit(); return EvalResult{ Throw: t }; },
                .Unknown => { arguments.deinit(); return EvalResult{ Unknown: {} }; },
            };
            arguments.append(av) catch { arguments.deinit(); return EvalResult{ Unknown: {} }; };
        }
        if (called_val == null) {
            const ok = arguments.items.len == 1 && arguments.items[0].eql(Value{ Wrapped: {} }) && _.lists_names(callee);
            arguments.deinit();
            return if (ok) EvalResult{ Ok: Value{ NamesOfLiteral: {} } } else EvalResult{ Unknown: {} };
        }
        if (takes_receiver && arguments.items.len > 0) * = arguments.orderedRemove(0);
        let is_in_literal = false;
        switch (called_val.?) {
            .Wrapped => { is_in_literal = false; },
            .BodyInLiteral => { is_in_literal = true; },
            else => { arguments.deinit(); return EvalResult{ Unknown: {} }; },
        }
        if (_.body == null || _.call != null) { arguments.deinit(); return EvalResult{ Unknown: {} }; }
        const end = _.body.?.end;
        let vars_copy = std.array_list.Managed(VarEntry).init(_.allocator);
        const keep = @min(_.variables_of_wrapper, _.variables.items.len);
        vars_copy.appendSlice(_.variables.items[0..keep]) catch { vars_copy.deinit(); arguments.deinit(); return EvalResult{ Unknown: {} }; };
        _.call = CallOfBody{ is_in_literal: is_in_literal, arguments: move arguments, variables: move vars_copy };
        return switch (end) { .Returns => EvalResult{ Ok: Value{ AnswerOfBody: {} } }, .Throws => EvalResult{ Throw: Value{ Thrown: {} } } };
    }
}

pub fn find_wrapper(allocator: std.mem.Allocator, file: *const FindInput, function: FnId): WrapperFound? {
    if (!may_wrap_modules(file.hir, function)) return null;
    let evaluator = Evaluator{
        allocator: allocator,
        file: file,
        variables: std.array_list.Managed(VarEntry).init(allocator),
        variables_of_wrapper: 0xFFFF_FFFF,
        body: null,
        call: null,
        exports: null,
        outer_names: std.array_list.Managed(OuterName).init(allocator),
        globals: std.array_list.Managed(ExprId).init(allocator),
        depth: 0,
    };
    const returned = evaluator.call_wrapper(function) ?? return null;
    if (!file.hir.fns[returned.idx()].params.is_empty() || !is_plain_function(file.hir, returned)) return null;
    const wrapper = evaluator.describe(returned) ?? return null;
    let refs = std.array_list.Managed(Reference).init(allocator);
    let ri: usize = 0;
    while (ri < evaluator.outer_names.items.len) : (ri += 1) {
        refs.append(GET_OWN_PROPERTY_NAMES) catch { refs.deinit(); return null; };
    }
    let entry = TableEntry{ shape: Shape{ Wrapper: wrapper }, references: move refs };
    let found = CanonicalFunction.initDefault(allocator);
    found.outer_names.appendSlice(evaluator.outer_names.items) catch { entry.~init(); found.~init(); return null; };
    found.inner_functions.append(function) catch { entry.~init(); found.~init(); return null; };
    found.inner_functions.append(returned) catch { entry.~init(); found.~init(); return null; };
    found.globals.appendSlice(evaluator.globals.items) catch { entry.~init(); found.~init(); return null; };
    return WrapperFound{ entry: move entry, canonical_fn: move found };
}
