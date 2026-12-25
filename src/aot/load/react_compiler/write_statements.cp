// Source: bun-v1.5.0 src/aot/load/react_compiler/write_statements.rs | Eco: decouple

pub const Atom = u32; pub const ATOM_NONE: Atom = 0;
pub const ExprId = u32; pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const FnId = u32; pub const PatId = u32;
pub const StmtId = u32; pub const STMT_NONE: StmtId = 0xFFFF_FFFF;
pub const TypeNodeId = u32; pub const TYPE_NONE: TypeNodeId = 0xFFFF_FFFF;
pub const VarDeclId = u32; pub const VAR_DECL_NONE: VarDeclId = 0xFFFF_FFFF;

pub const RARE_FOR_AWAIT: u32 = 1 << 0;
pub const RARE_DECLARATION_AS_BODY: u32 = 1 << 1;
pub const RARE_ODD_JUMP: u32 = 1 << 2;

pub struct Loc { start: i32 = -1 }
pub struct LocRef { loc: Loc = Loc{}, ref_id: u32 = 0 }
pub struct TextRange { pos: u32 = 0, end: u32 = 0 }
pub struct IdList { start: u32 = 0, len: u32 = 0 }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method, Getter, Setter }
pub enum VarKind: u8 { Var, Let, Const }
pub enum LocalKind: u8 { KVar, KLet, KConst, KUsing, KAwaitUsing }
pub enum SymbolOrigin: u8 { Source, Local, Other }
enum TypeAnnotation: u8 { Allowed, Forbidden }

pub struct AstDecl { binding_is_ident: bool, binding_ref: u32, binding_loc: Loc, value_expr: u32? }
pub struct AstLocal { kind: LocalKind, decls: []const AstDecl }
pub struct AstIf { test_expr: u32, yes_stmt: u32, no_stmt: u32? }
pub struct AstFor { init_stmt: u32?, test_expr: u32?, update_expr: u32?, body_stmt: u32 }
pub struct AstForIn { init_stmt: u32, value_expr: u32, body_stmt: u32 }
pub struct AstForOf { init_stmt: u32, value_expr: u32, body_stmt: u32, is_await: bool }
pub struct AstWhile { test_expr: u32, body_stmt: u32 }
pub struct AstCase { value_expr: u32?, body: []const u32, loc: Loc }
pub struct AstSwitch { test_expr: u32, cases: []const AstCase }
pub struct AstCatch { binding_loc: Loc?, body: []const u32, body_loc: Loc }
pub struct AstFinally { stmts: []const u32, loc: Loc }
pub struct AstTry { body: []const u32, body_loc: Loc, catch_clause: AstCatch?, finally_clause: AstFinally? }
pub struct AstLabel { name: LocRef, stmt: u32 }
pub struct AstDirective { value: []const u8 }
pub struct AstFnStmt { fn_index: u32 }

pub union(enum) StmtData {
    SEmpty: void, SDebugger: void, SDirective: AstDirective, SExpr: u32, SLocal: AstLocal,
    SReturn: u32?, SThrow: u32, SIf: AstIf, SBlock: []const u32, SFor: AstFor,
    SForIn: AstForIn, SForOf: AstForOf, SWhile: AstWhile, SDoWhile: AstWhile, SSwitch: AstSwitch,
    STry: AstTry, SLabel: AstLabel, SBreak: LocRef?, SContinue: LocRef?, SFunction: AstFnStmt, SOther: []const u8,
}
pub struct AstStmt { data: StmtData, loc: Loc }

pub struct HirCase { test_expr: ExprId, body: IdList, pos: u32, end: u32 }
pub struct VarDecl { pat: PatId, ty: TypeNodeId, init: ExprId, kind: VarKind, flags: u32, loc: TextRange }
pub struct HirDirective { expr: ExprId, raw: Atom }
pub struct HirIf { test_expr: ExprId, yes: StmtId, no: StmtId }
pub struct HirFor { init: StmtId, test_expr: ExprId, update: ExprId, body: StmtId }
pub struct HirForIn { left: StmtId, expr: ExprId, body: StmtId }
pub struct HirForOf { left: StmtId, expr: ExprId, body: StmtId, is_await: bool }
pub struct HirWhile { test_expr: ExprId, body: StmtId }
pub struct HirSwitch { expr: ExprId, cases: IdList }
pub struct HirTry { block: StmtId, param: VarDeclId, handler: StmtId, finalizer: StmtId }
pub struct HirLabeled { label: Atom, body: StmtId }
pub union(enum) StmtKind {
    Empty: void, Debugger: void, Directive: HirDirective, Expr: ExprId, Var: IdList,
    Return: ExprId, Throw: ExprId, If: HirIf, Block: IdList, For: HirFor, ForIn: HirForIn,
    ForOf: HirForOf, While: HirWhile, DoWhile: HirWhile, Switch: HirSwitch, Try: HirTry,
    Labeled: HirLabeled, Break: Atom, Continue: Atom, Fn: FnId,
}
pub struct HirStmt { kind: StmtKind, start: u32, loc: TextRange }
pub err WriteStmtError { UnsupportedNode, OutOfMemory }

pub struct StmtWriter {
    allocator: std.mem.Allocator, is_js: bool = false, rare_syntax: u32 = 0, depth: u32 = 0, max_depth: u32 = 256,
    ast_stmts: []const AstStmt, stmts: std.array_list.Managed(HirStmt), cases: std.array_list.Managed(HirCase),
    var_decls: std.array_list.Managed(VarDecl), id_pool: std.array_list.Managed(u32),
    expr_count: u32 = 0, pat_count: u32 = 0, type_count: u32 = 0, fn_count: u32 = 0,
    last_error_node: []const u8 = "",

    ~init() { _.stmts.deinit(); _.cases.deinit(); _.var_decls.deinit(); _.id_pool.deinit(); }

    fn fail(*_, name: []const u8): WriteStmtError { _.last_error_node = name; return error.UnsupportedNode; }
    fn range_of(loc: Loc): TextRange { const p: u32 = if (loc.start >= 0) @as(u32, @intCast(loc.start)) else 0; return TextRange{ pos: p, end: p }; }
    fn name_of(ref_id: u32): Atom { return ref_id + 1; }
    fn origin_of(ref_id: u32): SymbolOrigin { * = ref_id; return .Local; }
    fn any_type(*_, pos: u32): TypeNodeId { * = pos; const id = _.type_count; _.type_count += 1; return id; }
    fn list(*_, items: []const StmtId): IdList! { const s = @as(u32, @intCast(_.id_pool.items.len)); _.id_pool.appendSlice(items)?; return IdList{ start: s, len: @as(u32, @intCast(items.len)) }; }
    fn write_expression(*_, expr_idx: u32): ExprId!WriteStmtError { * = expr_idx; const id = _.expr_count; _.expr_count += 1; return id; }
    fn write_binding(*_, loc: Loc): PatId!WriteStmtError { * = loc; const id = _.pat_count; _.pat_count += 1; return id; }
    fn write_function_expression(*_, fn_index: u32, kind: FnKind, loc: Loc): FnId!WriteStmtError { * = fn_index; * = kind; * = loc; const id = _.fn_count; _.fn_count += 1; return id; }

    fn write_statement_list(*_, stmt_indices: []const u32): IdList!WriteStmtError {
        let ids = std.array_list.Managed(StmtId).init(_.allocator);
        defer ids.deinit();
        ids.ensureTotalCapacity(stmt_indices.len)?;
        for (idx of stmt_indices) {
            const is_dir = switch (_.ast_stmts[idx].data) { .SDirective => true, else => false };
            if (is_dir) ids.append(_.write_statement(&_.ast_stmts[idx])?)?;
        }
        for (idx of stmt_indices) {
            const is_dir = switch (_.ast_stmts[idx].data) { .SDirective => true, else => false };
            if (!is_dir) ids.append(_.write_statement(&_.ast_stmts[idx])?)?;
        }
        return _.list(ids.items)?;
    }

    fn write_statement(*_, statement: *const AstStmt): StmtId!WriteStmtError {
        if (_.depth >= _.max_depth) return _.fail("nesting");
        _.depth += 1;
        defer _.depth -= 1;
        const loc = statement.loc;
        const kind: StmtKind = switch (statement.data) {
            .SEmpty => StmtKind{ Empty: {} },
            .SDebugger => StmtKind{ Debugger: {} },
            .SDirective dir => blk: {
                const raw: Atom = @as(Atom, @intCast(dir.value.len));
                const expr = _.expr_count;
                _.expr_count += 1;
                break :blk StmtKind{ Directive: HirDirective{ expr: expr, raw: raw } };
            },
            .SExpr e => StmtKind{ Expr: _.write_expression(e)? },
            .SLocal local => return _.write_local(&local, loc, .Allowed),
            .SReturn ret => StmtKind{ Return: _.write_expression_or_none(ret)? },
            .SThrow thrown => StmtKind{ Throw: _.write_expression(thrown)? },
            .SIf s_if => blk: {
                const test_expr = _.write_expression(s_if.test_expr)?;
                const yes = _.write_block_or_statement(&_.ast_stmts[s_if.yes_stmt])?;
                const no = if (n := s_if.no_stmt) _.write_block_or_statement(&_.ast_stmts[n])? else STMT_NONE;
                break :blk StmtKind{ If: HirIf{ test_expr: test_expr, yes: yes, no: no } };
            },
            .SBlock stmts => StmtKind{ Block: _.write_statement_list(stmts)? },
            .SFor s_for => blk: {
                const init_s = if (h := s_for.init_stmt) _.write_for_head(&_.ast_stmts[h], .Allowed)? else STMT_NONE;
                const test_e = _.write_expression_or_none(s_for.test_expr)?;
                const upd_e = _.write_expression_or_none(s_for.update_expr)?;
                const body = _.write_block_or_statement(&_.ast_stmts[s_for.body_stmt])?;
                break :blk StmtKind{ For: HirFor{ init: init_s, test_expr: test_e, update: upd_e, body: body } };
            },
            .SForIn s_in => blk: {
                const left = _.write_for_head(&_.ast_stmts[s_in.init_stmt], .Forbidden)?;
                const expr = _.write_expression(s_in.value_expr)?;
                const body = _.write_block_or_statement(&_.ast_stmts[s_in.body_stmt])?;
                break :blk StmtKind{ ForIn: HirForIn{ left: left, expr: expr, body: body } };
            },
            .SForOf s_of => blk: {
                if (s_of.is_await) _.rare_syntax |= RARE_FOR_AWAIT;
                const left = _.write_for_head(&_.ast_stmts[s_of.init_stmt], .Forbidden)?;
                const expr = _.write_expression(s_of.value_expr)?;
                const body = _.write_block_or_statement(&_.ast_stmts[s_of.body_stmt])?;
                break :blk StmtKind{ ForOf: HirForOf{ left: left, expr: expr, body: body, is_await: s_of.is_await } };
            },
            .SWhile s_w => StmtKind{ While: HirWhile{ test_expr: _.write_expression(s_w.test_expr)?, body: _.write_block_or_statement(&_.ast_stmts[s_w.body_stmt])? } },
            .SDoWhile s_dw => blk: {
                const body = _.write_block_or_statement(&_.ast_stmts[s_dw.body_stmt])?;
                const test_expr = _.write_expression(s_dw.test_expr)?;
                break :blk StmtKind{ DoWhile: HirWhile{ test_expr: test_expr, body: body } };
            },
            .SSwitch sw => blk: {
                const expr = _.write_expression(sw.test_expr)?;
                const start_case = @as(u32, @intCast(_.cases.items.len));
                for (c of sw.cases) {
                    const test_e = _.write_expression_or_none(c.value_expr)?;
                    const body = _.write_statement_list(c.body)?;
                    const r = _.range_of(c.loc);
                    _.cases.append(HirCase{ test_expr: test_e, body: body, pos: r.pos, end: r.end })?;
                }
                break :blk StmtKind{ Switch: HirSwitch{ expr: expr, cases: IdList{ start: start_case, len: @as(u32, @intCast(sw.cases.len)) } } };
            },
            .STry s_try => _.write_try(&s_try)?,
            .SLabel lbl => blk: {
                const body = _.write_block_or_statement(&_.ast_stmts[lbl.stmt])?;
                break :blk StmtKind{ Labeled: HirLabeled{ label: _.resolve_label(lbl.name), body: body } };
            },
            .SBreak jump => StmtKind{ Break: _.resolve_optional_label(jump) },
            .SContinue jump => StmtKind{ Continue: _.resolve_optional_label(jump) },
            .SFunction func => return _.write_function_declaration(func.fn_index, loc),
            .SOther tag_name => return _.fail(tag_name),
        };
        return _.add_statement(kind, loc)?;
    }

    fn write_function_declaration(*_, fn_index: u32, loc: Loc): StmtId!WriteStmtError {
        const id = _.write_function_expression(fn_index, .Decl, loc)?;
        return _.add_statement(StmtKind{ Fn: id }, loc)?;
    }

    fn add_statement(*_, kind: StmtKind, loc: Loc): StmtId! {
        const r = _.range_of(loc);
        const id = @as(StmtId, @intCast(_.stmts.items.len));
        _.stmts.append(HirStmt{ kind: kind, start: r.pos, loc: r })?;
        return id;
    }

    fn write_expression_or_none(*_, expr_idx: u32?): ExprId!WriteStmtError {
        if (idx := expr_idx) return _.write_expression(idx);
        return EXPR_NONE;
    }

    fn write_local(*_, local: *const AstLocal, loc: Loc, annotation: TypeAnnotation): StmtId!WriteStmtError {
        const kind: VarKind = switch (local.kind) {
            .KVar => .Var, .KLet => .Let, .KConst => .Const,
            .KUsing => return _.fail("using"), .KAwaitUsing => return _.fail("using"),
        };
        const start_decl = @as(u32, @intCast(_.var_decls.items.len));
        for (decl of local.decls) {
            const pat = _.write_binding(decl.binding_loc)?;
            const init_e = _.write_expression_or_none(decl.value_expr)?;
            const r = _.range_of(decl.binding_loc);
            const ty_id = if (annotation == .Allowed && _.needs_any_annotation(&decl)) _.any_type(r.end) else TYPE_NONE;
            _.var_decls.append(VarDecl{ pat: pat, ty: ty_id, init: init_e, kind: kind, flags: 0, loc: TextRange{ pos: r.pos, end: r.pos } })?;
        }
        const decls = IdList{ start: start_decl, len: @as(u32, @intCast(local.decls.len)) };
        return _.add_statement(StmtKind{ Var: decls }, loc)?;
    }

    fn needs_any_annotation(decl: *const AstDecl): bool {
        const declares_local = decl.binding_is_ident && _.origin_of(decl.binding_ref) == .Local;
        return !_.is_js && decl.value_expr == null && declares_local;
    }

    fn write_block_or_statement(*_, statement: *const AstStmt): StmtId!WriteStmtError {
        switch (statement.data) { .SLocal => _.rare_syntax |= RARE_DECLARATION_AS_BODY, .SFunction => _.rare_syntax |= RARE_DECLARATION_AS_BODY, else => {} }
        return _.write_statement(statement);
    }

    fn write_block_statement(*_, stmts: []const u32, loc: Loc): StmtId!WriteStmtError {
        const list_id = _.write_statement_list(stmts)?;
        return _.add_statement(StmtKind{ Block: list_id }, loc)?;
    }

    fn write_for_head(*_, head: *const AstStmt, annotation: TypeAnnotation): StmtId!WriteStmtError {
        switch (head.data) {
            .SLocal local => return _.write_local(&local, head.loc, annotation),
            .SExpr e => {
                const expr = _.write_expression(e)?;
                return _.add_statement(StmtKind{ Expr: expr }, head.loc)?;
            },
            .SOther tag_name => return _.fail(tag_name),
            else => return _.fail("for head"),
        }
    }

    fn write_try(*_, try_stmt: *const AstTry): StmtKind!WriteStmtError {
        const block = _.write_block_statement(try_stmt.body, try_stmt.body_loc)?;
        let param: VarDeclId = VAR_DECL_NONE;
        let handler: StmtId = STMT_NONE;
        if (c := try_stmt.catch_clause) {
            if (b_loc := c.binding_loc) {
                const pat = _.write_binding(b_loc)?;
                const r = _.range_of(b_loc);
                param = @as(VarDeclId, @intCast(_.var_decls.items.len));
                _.var_decls.append(VarDecl{ pat: pat, ty: TYPE_NONE, init: EXPR_NONE, kind: .Let, flags: 0, loc: r })?;
            }
            handler = _.write_block_statement(c.body, c.body_loc)?;
        }
        let finalizer: StmtId = STMT_NONE;
        if (f := try_stmt.finally_clause) {
            finalizer = _.write_block_statement(f.stmts, f.loc)?;
        }
        return StmtKind{ Try: HirTry{ block: block, param: param, handler: handler, finalizer: finalizer } };
    }

    fn resolve_label(*_, label: LocRef): Atom {
        _.rare_syntax |= RARE_ODD_JUMP;
        return _.name_of(label.ref_id);
    }

    fn resolve_optional_label(*_, label: LocRef?): Atom {
        if (l := label) return _.resolve_label(l);
        return ATOM_NONE;
    }
}
