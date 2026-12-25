// Source: bun-v1.5.0 src/aot/load/top_level_constants.rs | Eco: decouple

pub type SymbolId = u32;
pub type VarDeclId = u32;
pub type ExprId = u32;
pub type PatId = u32;
pub type StmtId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type Atom = u32;

pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const FLAG_STATIC: u32 = 1 << 0;
pub const FLAG_INITIALIZED_FIRST: u32 = 1 << 1;

pub enum TreeChange: u8 { Unchanged, Changed }
pub enum VarKind: u8 { Var, Let, Const }
pub enum BinOp: u8 { Other, Or }
pub enum MemberKind: u8 { Property, Method, Getter, Setter, Constructor, StaticBlock, Other }

pub enum Binding { Free, Symbol: SymbolId }
pub enum Decl { Var: PatId, Fn: FnId, Cls: ClassId }
pub enum PropKey { Name: Atom, Computed }

pub struct TextRange { start: u32 = 0, end: u32 = 0 }
pub struct IdSpan { start: u32 = 0, len: u32 = 0 }

pub enum PatKind { Ident: Atom, Object: IdSpan, Other }
pub struct PatNode { kind: PatKind }

pub struct ObjPropPat { key: PropKey, value: PatId, is_rest: bool, has_default: bool }

pub enum ExprKind { Ident: Atom, This, Binary: struct { op: BinOp, left: ExprId, right: ExprId }, Fn: FnId, Cls: ClassId, Other }
pub struct ExprNode { kind: ExprKind, pos: u32, end: u32 }
pub struct VarDecl { pat: PatId, init: ExprId, kind: VarKind, has_type: bool, flags: u32, loc: TextRange }
pub enum StmtKind { Fn: FnId, Cls: ClassId, Var: IdSpan, Labeled: StmtId, Other }
pub struct StmtNode { kind: StmtKind, start: u32, loc: TextRange, moved_to_file_start: bool }
pub struct MemberNode { kind: MemberKind, flags: u32, init: ExprId?, func: FnId?, loc: TextRange }
pub struct FuncNode { anchor: u32 }
pub struct ClassNode { members: IdSpan }

pub struct HirFile {
    is_js_flag: bool, has_errors: bool, ran_out_of_stack: bool,
    has_script_for_project: bool, has_with_bodies: bool, has_known_evaluations: bool, has_decorators: bool,
    body: []const StmtId, stmts: []const StmtNode, exprs: []const ExprNode, pats: []const PatNode,
    obj_props: []const ObjPropPat, var_decls: []VarDecl, fns: []const FuncNode,
    classes: []const ClassNode, members: []const MemberNode, export_spec_count: u32,
}

pub struct SymbolInfo {
    decls: []const Decl, parent: SymbolId?, refused_declarations: bool,
    stored_by_function_of_block: bool, stable_binding: bool,
}

pub struct BoundInfo {
    runtime_computed: bool, has_eval_scopes: bool, symbols: []const SymbolInfo,
    expr_bindings: []const Binding, export_bindings: []const Binding,
    implicit_bindings: []const Binding, redeclared_commonjs: []const SymbolId,

    fn symbol(id: SymbolId): SymbolInfo { return _.symbols[id]; }
    fn binding(expr: ExprId): Binding { return _.expr_bindings[expr]; }
    fn exported_binding(spec: u32): Binding { return _.export_bindings[spec]; }
    fn declared_symbol(decl: Decl): SymbolId? {
        let i: u32 = 0;
        while (i < _.symbols.len) : (i += 1) {
            for (d of _.symbols[i].decls) { if (std.meta.eql(d, decl)) return i; }
        }
        return null;
    }
    fn is_exported_by_container(decl: Decl): bool { * = decl; return false; }
}

pub fn may_name_lexical_binding(name: Atom): bool { return name != 0; }

struct Variable { declaration: VarDeclId, statement: u32, end: u32 }
struct FunctionEntry { symbol: SymbolId?, created_by: u32, runs_at_once: bool, start: u32, end: u32 }
struct StmtSpan { start: u32, end: u32 }
struct RunTask { statement: u32, index: usize }
enum Place { Statement: u32, Function: usize, Unknown }

struct Finder {
    allocator: std.mem.Allocator, hir: *const HirFile, bound: *const BoundInfo,
    statements: std.array_list.Managed(StmtSpan), moved_to_start: std.AutoHashMap(u32, void),
    variables: std.AutoHashMap(SymbolId, Variable), functions: std.array_list.Managed(FunctionEntry),
    names_of_functions: std.AutoHashMap(SymbolId, void), seen_outside: std.AutoHashMap(SymbolId, void),

    static fn init(allocator: std.mem.Allocator, hir: *const HirFile, bound: *const BoundInfo): Finder {
        return Finder{
            allocator: allocator, hir: hir, bound: bound,
            statements: std.array_list.Managed(StmtSpan).init(allocator),
            moved_to_start: std.AutoHashMap(u32, void).init(allocator),
            variables: std.AutoHashMap(SymbolId, Variable).init(allocator),
            functions: std.array_list.Managed(FunctionEntry).init(allocator),
            names_of_functions: std.AutoHashMap(SymbolId, void).init(allocator),
            seen_outside: std.AutoHashMap(SymbolId, void).init(allocator),
        };
    }

    ~init() {
        _.statements.deinit(); _.moved_to_start.deinit(); _.variables.deinit();
        _.functions.deinit(); _.names_of_functions.deinit(); _.seen_outside.deinit();
    }

    fn add_function(*_, func: FunctionEntry)! {
        if (sym := func.symbol) _.names_of_functions.put(sym, undefined)?;
        _.functions.append(func)?;
    }

    fn may_be_constant(pattern: PatId): SymbolId? {
        const name: Atom = switch (_.hir.pats[pattern].kind) { .Ident n => n, else => return null };
        if (!may_name_lexical_binding(name)) return null;
        const symbol = _.bound.declared_symbol(Decl{ Var: pattern }) ?? return null;
        const info = _.bound.symbol(symbol);
        const once = info.decls.len == 1 && !info.refused_declarations && !info.stored_by_function_of_block;
        if (once && info.stable_binding && info.parent == null
            && !_.bound.is_exported_by_container(Decl{ Var: pattern }) && !_.seen_outside.contains(symbol))
        {
            return symbol;
        }
        return null;
    }

    fn may_all_be_constants(pattern: PatId, out: *std.array_list.Managed(SymbolId)): bool! {
        out.clearRetainingCapacity();
        const pat = _.hir.pats[pattern];
        switch (pat.kind) {
            .Object span => {
                let i: u32 = 0;
                while (i < span.len) : (i += 1) {
                    const prop = _.hir.obj_props[span.start + i];
                    const is_name = switch (prop.key) { .Name => true, .Computed => false };
                    if (!is_name || prop.is_rest || prop.has_default) return false;
                    if (sym := _.may_be_constant(prop.value)) {
                        out.append(sym)?;
                    } else {
                        return false;
                    }
                }
                return out.items.len > 0;
            },
            else => {
                if (sym := _.may_be_constant(pattern)) {
                    out.append(sym)?;
                    return true;
                }
                return false;
            },
        }
    }

    fn prefers_member_of_this(value: ExprId): bool {
        let cur = value;
        switch (_.hir.exprs[cur].kind) {
            .Binary b => {
                if (b.op != .Or) return false;
                cur = b.left;
            },
            else => return false,
        }
        while (true) {
            switch (_.hir.exprs[cur].kind) {
                .Binary b => cur = b.left,
                .This => return true,
                else => return false,
            }
        }
    }

    fn add_declared_function(*_, statement: u32, func: FnId)! {
        const span = _.statements.items[statement];
        _.add_function(FunctionEntry{ symbol: _.bound.declared_symbol(Decl{ Fn: func }), created_by: 0, runs_at_once: false, start: span.start, end: span.end })?;
    }

    fn add_class(*_, created_by: u32, cls: ClassId, symbol: SymbolId?)! {
        const members_span = _.hir.classes[cls].members;
        let runs_at_once = _.hir.has_decorators;
        if (!runs_at_once) {
            let i: u32 = 0;
            while (i < members_span.len) : (i += 1) {
                const m = _.hir.members[members_span.start + i];
                if (m.kind == .StaticBlock || (m.kind == .Property && (m.flags & FLAG_STATIC) != 0 && m.init != null)) {
                    runs_at_once = true;
                    break;
                }
            }
        }
        let i: u32 = 0;
        while (i < members_span.len) : (i += 1) {
            const member = _.hir.members[members_span.start + i];
            let start_pos: u32? = null;
            switch (member.kind) {
                .Property => {
                    if ((member.flags & FLAG_STATIC) == 0) {
                        if (val := member.init) start_pos = _.hir.exprs[val].pos;
                    }
                },
                .Method, .Getter, .Setter, .Constructor => {
                    if (f := member.func) start_pos = _.hir.fns[f].anchor;
                },
                else => {},
            }
            if (start := start_pos) {
                _.add_function(FunctionEntry{
                    symbol: symbol, created_by: created_by, runs_at_once: runs_at_once, start: start, end: member.loc.end,
                })?;
            }
        }
    }

    fn add_statements(*_): bool! {
        let symbols_buf = std.array_list.Managed(SymbolId).init(_.allocator);
        defer symbols_buf.deinit();
        let pending = std.array_list.Managed(struct { sym: SymbolId, decl: VarDeclId, end: u32 }).init(_.allocator);
        defer pending.deinit();

        let idx: u32 = 0;
        while (idx < _.hir.body.len) : (idx += 1) {
            const id = _.hir.body[idx];
            const statement = _.hir.stmts[id];
            if (_.statements.items.len > 0) {
                const prev = _.statements.items[_.statements.items.len - 1];
                if (!(prev.start < statement.start && prev.end <= statement.start)) return false;
            }
            _.statements.append(StmtSpan{ start: statement.start, end: statement.loc.end })?;
            if (statement.moved_to_file_start) _.moved_to_start.put(idx, undefined)?;

            let unlabeled = statement.kind;
            while (true) {
                switch (unlabeled) {
                    .Labeled inner => unlabeled = _.hir.stmts[inner].kind,
                    else => break,
                }
            }
            switch (unlabeled) {
                .Fn func => _.add_declared_function(idx, func)?,
                else => {},
            }
            switch (statement.kind) {
                .Cls cls => {
                    const symbol = _.bound.declared_symbol(Decl{ Cls: cls });
                    _.add_class(0, cls, symbol)?;
                },
                .Var decl_span => {
                    pending.clearRetainingCapacity();
                    let are_all_constants = true;
                    let j: u32 = 0;
                    while (j < decl_span.len) : (j += 1) {
                        const decl_id: VarDeclId = decl_span.start + j;
                        const written = _.hir.var_decls[decl_id];
                        if (written.init == EXPR_NONE || !_.may_all_be_constants(written.pat, *symbols_buf)?) {
                            are_all_constants = false;
                            continue;
                        }
                        const is_ident_pat = switch (_.hir.pats[written.pat].kind) { .Ident => true, else => false };
                        const first_sym: SymbolId? = if (is_ident_pat && symbols_buf.items.len > 0) symbols_buf.items[0] else null;
                        const value = _.hir.exprs[written.init];
                        switch (value.kind) {
                            .Fn => _.add_function(FunctionEntry{
                                symbol: first_sym, created_by: idx, runs_at_once: false, start: value.pos, end: value.end,
                            })?,
                            .Cls cls => _.add_class(idx, cls, first_sym)?,
                            else => {},
                        }
                        if (written.kind == .Var && !written.has_type && !_.prefers_member_of_this(written.init)) {
                            for (sym of symbols_buf.items) {
                                pending.append(.{ sym: sym, decl: decl_id, end: written.loc.end })?;
                            }
                        } else {
                            are_all_constants = false;
                        }
                    }
                    if (are_all_constants) {
                        for (item of pending.items) {
                            _.variables.put(item.sym, Variable{ declaration: item.decl, statement: idx, end: item.end })?;
                        }
                    }
                },
                else => {},
            }
        }
        return true;
    }

    fn find_place(position: u32): Place {
        let lo: usize = 0;
        let hi: usize = _.functions.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.functions.items[mid].start <= position) lo = mid + 1 else hi = mid;
        }
        if (lo > 0 && position < _.functions.items[lo - 1].end) {
            return Place{ Function: lo - 1 };
        }
        lo = 0;
        hi = _.statements.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.statements.items[mid].start <= position) lo = mid + 1 else hi = mid;
        }
        if (lo > 0) {
            const idx: u32 = @intCast(lo - 1);
            if (position < _.statements.items[lo - 1].end && !_.moved_to_start.contains(idx)) {
                return Place{ Statement: idx };
            }
        }
        return .Unknown;
    }

    fn may_run_from_outside(func: SymbolId): bool {
        if (_.seen_outside.contains(func)) return true;
        for (d of _.bound.symbol(func).decls) {
            if (_.bound.is_exported_by_container(d)) return true;
        }
        return false;
    }

    fn find_seen_outside(*_)! {
        let i: u32 = 0;
        while (i < _.hir.export_spec_count) : (i += 1) {
            switch (_.bound.exported_binding(i)) {
                .Symbol sym => _.seen_outside.put(sym, undefined)?,
                .Free => {},
            }
        }
        for (b of _.bound.implicit_bindings) {
            switch (b) { .Symbol sym => _.seen_outside.put(sym, undefined)?, .Free => {} }
        }
        for (sym of _.bound.redeclared_commonjs) {
            _.seen_outside.put(sym, undefined)?;
        }
    }

    fn find_statements_to_leave(): std.AutoHashMap(u32, void)! {
        let mentions = std.AutoHashMap(SymbolId, std.array_list.Managed(u32)).init(_.allocator);
        defer {
            let it = mentions.valueIterator();
            while (list := it.next()) list.deinit();
            mentions.deinit();
        }
        let ei: u32 = 0;
        while (ei < _.hir.exprs.len) : (ei += 1) {
            const is_ident = switch (_.hir.exprs[ei].kind) { .Ident => true, else => false };
            if (!is_ident) continue;
            switch (_.bound.binding(ei)) {
                .Symbol sym => {
                    if (_.variables.contains(sym) || _.names_of_functions.contains(sym)) {
                        const gop = mentions.getOrPut(sym)?;
                        if (!gop.found_existing) gop.value_ptr.* = std.array_list.Managed(u32).init(_.allocator);
                        gop.value_ptr.append(_.hir.exprs[ei].pos)?;
                    }
                },
                .Free => {},
            }
        }
        const fn_count = _.functions.items.len;
        let first_runs = std.array_list.Managed(u32).init(_.allocator);
        defer first_runs.deinit();
        first_runs.appendNTimes(std.math.maxInt(u32), fn_count)?;

        let named_by = std.array_list.Managed(std.array_list.Managed(usize)).init(_.allocator);
        defer { for (*l of named_by.items) l.deinit(); named_by.deinit(); }
        let fi: usize = 0;
        while (fi < fn_count) : (fi += 1) {
            named_by.append(std.array_list.Managed(usize).init(_.allocator))?;
        }
        let waiting = std.array_list.Managed(RunTask).init(_.allocator);
        defer waiting.deinit();

        fi = 0;
        while (fi < fn_count) : (fi += 1) {
            const func = _.functions.items[fi];
            if (sym := func.symbol) {
                if (pos_list := mentions.get(sym)) {
                    for (pos of pos_list.items) {
                        switch (_.find_place(pos)) {
                            .Statement st => waiting.append(RunTask{ statement: st, index: fi })?,
                            .Function around => named_by.items[around].append(fi)?,
                            .Unknown => waiting.append(RunTask{ statement: 0, index: fi })?,
                        }
                    }
                }
            }
            if (func.runs_at_once || func.symbol == null || _.may_run_from_outside(func.symbol.?)) {
                waiting.append(RunTask{ statement: 0, index: fi })?;
            }
        }
        while (waiting.items.len > 0) {
            let best: usize = 0;
            let k: usize = 1;
            while (k < waiting.items.len) : (k += 1) {
                if (waiting.items[k].statement < waiting.items[best].statement) best = k;
            }
            const task = waiting.swapRemove(best);
            const run = @max(task.statement, _.functions.items[task.index].created_by);
            if (run < first_runs.items[task.index]) {
                first_runs.items[task.index] = run;
                for (named of named_by.items[task.index].items) {
                    waiting.append(RunTask{ statement: run, index: named })?;
                }
            }
        }
        let left = std.AutoHashMap(u32, void).init(_.allocator);
        errdefer left.deinit();
        let vit = _.variables.iterator();
        while (entry := vit.next()) {
            const variable = entry.value_ptr.*;
            if (pos_list := mentions.get(entry.key_ptr.*)) {
                let all_behind = true;
                for (pos of pos_list.items) {
                    const behind = switch (_.find_place(pos)) {
                        .Statement => pos >= variable.end,
                        .Function around => first_runs.items[around] > variable.statement,
                        .Unknown => false,
                    };
                    if (!behind) { all_behind = false; break; }
                }
                if (!all_behind) left.put(variable.statement, undefined)?;
            }
        }
        return left;
    }
}

pub fn declare_constants(allocator: std.mem.Allocator, hir: *HirFile, bound: *const BoundInfo): TreeChange! {
    if (!hir.is_js_flag || hir.has_errors || hir.ran_out_of_stack || hir.has_script_for_project
        || hir.has_with_bodies || hir.has_known_evaluations || !bound.runtime_computed || bound.has_eval_scopes)
    {
        return .Unchanged;
    }
    let finder = Finder.init(allocator, hir, bound);
    finder.find_seen_outside()?;
    if (!finder.add_statements()? || finder.variables.count() == 0) return .Unchanged;
    let left = finder.find_statements_to_leave()?;
    defer left.deinit();
    let change: TreeChange = .Unchanged;
    let vit = finder.variables.valueIterator();
    while (variable := vit.next()) {
        if (!left.contains(variable.statement)) {
            hir.var_decls[variable.declaration].kind = .Const;
            const val_id = hir.var_decls[variable.declaration].init;
            switch (hir.exprs[val_id].kind) {
                .Fn => hir.var_decls[variable.declaration].flags |= FLAG_INITIALIZED_FIRST,
                else => {},
            }
            change = .Changed;
        }
    }
    return change;
}
