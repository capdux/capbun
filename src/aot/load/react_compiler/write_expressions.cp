// Source: bun-v1.5.0 src/aot/load/react_compiler/write_expressions.rs | Eco: decouple

pub const Atom = u32; pub const ATOM_NONE: Atom = 0;
pub const KNOWN_GLOBAL_THIS: Atom = 1; pub const KNOWN_REQUIRE: Atom = 2; pub const KNOWN_MODULE: Atom = 3; pub const KNOWN_THIS: Atom = 4;
pub const ExprId = u32; pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const CallId = u32; pub const FnId = u32; pub const ParamId = u32; pub const PARAM_NONE: ParamId = 0xFFFF_FFFF;
pub const PatId = u32; pub const PropId = u32; pub const TypeNodeId = u32; pub const TYPE_NONE: TypeNodeId = 0xFFFF_FFFF;

pub const FLAG_ASYNC: u32 = 1 << 0; pub const FLAG_GENERATOR: u32 = 1 << 1;
pub const FN_FLAG_HAS_REST_ARG: u32 = 1 << 0; pub const FN_FLAG_IS_ASYNC: u32 = 1 << 1; pub const FN_FLAG_IS_GENERATOR: u32 = 1 << 2;
pub const PROP_FLAG_IS_METHOD: u32 = 1 << 0; pub const PROP_FLAG_IS_COMPUTED: u32 = 1 << 1; pub const PROP_FLAG_WAS_SHORTHAND: u32 = 1 << 2;
pub const UNARY_FLAG_DELETE_ORIG: u32 = 1 << 0; pub const UNARY_FLAG_TYPEOF_IDENT: u32 = 1 << 1;
pub const EXPR_FLAG_PARENTHESIZED: u32 = 1 << 0; pub const EXPR_FLAG_TEMPLATE_LITERAL: u32 = 1 << 1;
pub const EXPR_FLAG_OPTIONAL_CHAIN_LINK: u32 = 1 << 2;
pub const RARE_IMPORT_META: u32 = 1 << 0; pub const RARE_NEW_TARGET: u32 = 1 << 1;
pub const RARE_DELETES_A_NAME: u32 = 1 << 2; pub const RARE_ODD_TARGET: u32 = 1 << 3;

pub enum Level: u8 { Lowest = 0, Comma = 1, Spread = 2, Yield = 3, Assign = 4, Conditional = 5, Nullish = 6, LogicalOr = 7, LogicalAnd = 8, BitwiseOr = 9, BitwiseXor = 10, BitwiseAnd = 11, Equals = 12, Compare = 13, Shift = 14, Add = 15, Multiply = 16, Exponent = 17, Prefix = 18, Postfix = 19, New = 20, Call = 21, Member = 22 }
pub enum NodeShape: u8 { Call, New, Member, Function, Other }
pub enum Chain: u8 { No, Start, Continue }
pub enum OptionalChain: u8 { Start, Continuation }
pub enum CallUnwrap: u8 { Never, IfUnused, IfUnusedAndToStringSafe }
pub enum CallKind: u8 { Normal, DropsThis }
pub enum ImportPhase: u8 { Evaluation, Source, Defer }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method, Getter, Setter }
pub enum Strictness: u8 { Sloppy, Strict }
pub enum NameKind: u8 { Identifier, StringLiteral, NumericLiteral, ComputedString, ComputedNumber }
pub enum PropKind: u8 { Init, Method, Getter, Setter, Spread }
pub enum AstPropKind: u8 { Normal, Get, Set, Spread, Other }
pub enum SymbolOrigin: u8 { Source, Local, NamespaceMember, MemoCacheSentinel, EarlyReturnSentinel, RawTemplate, Other }

pub enum UnOp: u8 { Plus, Minus, BitNot, Not, Void, Typeof, Delete, PreDec, PreInc, PostDec, PostInc }
pub enum BinOp: u8 { Add, Sub, Mul, Div, Rem, Pow, Lt, Le, Gt, Ge, In, Instanceof, Shl, Shr, UShr, EqEq, NotEq, EqEqEq, NotEqEq, Nullish, Or, And, BitOr, BitAnd, BitXor, Comma }
pub enum OpCode: u8 {
    UnPos, UnNeg, UnCpl, UnNot, UnVoid, UnTypeof, UnDelete, UnPreDec, UnPreInc, UnPostDec, UnPostInc,
    BinAdd, BinSub, BinMul, BinDiv, BinRem, BinPow, BinLt, BinLe, BinGt, BinGe, BinIn, BinInstanceof,
    BinShl, BinShr, BinUShr, BinLooseEq, BinLooseNe, BinStrictEq, BinStrictNe, BinNullishCoalescing,
    BinLogicalOr, BinLogicalAnd, BinBitwiseOr, BinBitwiseAnd, BinBitwiseXor, BinComma,
    BinAssign, BinAddAssign, BinSubAssign, BinMulAssign, BinDivAssign, BinRemAssign, BinPowAssign,
    BinShlAssign, BinShrAssign, BinUShrAssign, BinBitwiseOrAssign, BinBitwiseAndAssign, BinBitwiseXorAssign,
    BinNullishCoalescingAssign, BinLogicalOrAssign, BinLogicalAndAssign,
}
union(enum) Operator { Unary: UnOp, Binary: BinOp, Assignment: BinOp? }

pub struct Loc { start: i32 = -1, fn is_empty(): bool { return _.start < 0; } }
pub struct LocRef { loc: Loc = Loc{}, ref_id: u32 = 0 }
pub struct Range { pos: u32 = 0, end: u32 = 0 }
pub struct IdList { start: u32 = 0, len: u32 = 0 }
pub struct Span { start: u32 = 0, len: u32 = 0 }
pub struct ListAt { start: u32 = 0, len: u32 = 0 }
pub struct Branches { yes: ExprId, no: ExprId }
pub struct TemplatePart { cooked: Atom?, raw: Atom }
pub struct ParenEntry { expr: ExprId, pos: u32, end: u32 }
pub struct TaggedTemplateEntry { call: CallId, literal: ExprId }
pub struct TemplateStartEntry { literal: ExprId, first_part: u32 }
pub struct BodyStartEntry { fn_id: FnId, pos: u32 }

pub union(enum) PropKey { None: void, Name: Atom, Computed: ExprId }
pub struct Prop { kind: PropKind, key: PropKey, name_kind: NameKind, value: ExprId, pos: u32, start: u32, end: u32, postfix_token: u32 }
pub struct Call { callee: ExprId, args: IdList, type_args: ListAt, close_pos: u32, chain: Chain, is_pure: bool }
pub struct Param { pat: PatId, ty: TypeNodeId, default_expr: ExprId, flags: u32, pos: u32, loc: Range }
pub struct Func {
    kind: FnKind, flags: u32, name: Atom, name_pos: u32, type_params: Span, params: Span,
    this_param: ParamId, ret: TypeNodeId, body: IdList, anchor: u32, start: u32, text_start: u32, strictness: Strictness,
}

pub struct AssignExpr { op: BinOp?, target: ExprId, value: ExprId }
pub union(enum) ExprKind {
    Ident: Atom, Null: void, True: void, False: void, This: void, Super: void, Missing: void,
    Number: f64, BigInt: Atom, String: Atom, Regex: struct { pattern: Atom, flags: Atom },
    Array: IdList, Object: Span, Spread: ExprId,
    Dot: struct { obj: ExprId, chain: Chain, name: Atom, name_pos: u32, end_pos: u32 },
    Index: struct { obj: ExprId, index: ExprId, chain: Chain },
    Call: CallId, New: CallId, TaggedTemplate: CallId,
    Unary: struct { op: UnOp, operand: ExprId },
    Binary: struct { op: BinOp, left: ExprId, right: ExprId },
    Assign: AssignExpr,
    Cond: struct { test_expr: ExprId, branches: u32 },
    Await: ExprId, Yield: struct { value: ExprId, star: bool }, Fn: FnId,
    ImportCall: struct { args: IdList, phase: ImportPhase }, ImportMeta: void, NewTarget: Atom,
    Template: IdList,
}
pub struct HirExpr { kind: ExprKind, pos: u32, end: u32, flags: u32 = 0 }

pub union(enum) TemplateContents { Cooked: []const u8, Raw: []const u8 }
pub struct AstTemplateTag { expr_idx: u32, kind: CallKind }
pub struct AstTemplatePart { value_idx: u32, tail: TemplateContents }
pub struct AstTemplate { tag: AstTemplateTag?, head: TemplateContents, parts: []const AstTemplatePart }
pub struct AstProp { kind: AstPropKind, flags: u32, key_idx: u32?, value_idx: u32?, initializer_idx: u32? }
pub struct AstDot { target_idx: u32, name: []const u8, optional_chain: OptionalChain? }
pub struct AstIndex { target_idx: u32, index_idx: u32, optional_chain: OptionalChain? }
pub struct AstCall { target_idx: u32, kind: CallKind, optional_chain: OptionalChain?, args: []const u32, close_paren_loc: Loc, unwrap: CallUnwrap, was_jsx_element: bool }
pub struct AstNew { target_idx: u32, args: []const u32, close_parens_loc: Loc, unwrap: CallUnwrap }
pub struct AstUnary { op: OpCode, value_idx: u32, flags: u32 }
pub struct AstBinary { op: OpCode, left_idx: u32, right_idx: u32 }
pub struct AstIf { test_idx: u32, yes_idx: u32, no_idx: u32 }
pub struct AstYield { value_idx: u32?, is_star: bool }
pub struct AstFn { name: LocRef?, flags: u32, param_count: u32, body_loc: Loc, body_stmts: []const u32 }
pub struct AstArrow { has_rest_arg: bool, is_async: bool, param_count: u32, body_loc: Loc, body_stmts: []const u32 }
pub struct AstImport { expr_idx: u32, import_record_index: u32?, options_idx: u32? }
pub struct AstRegExp { pattern: []const u8, flags: []const u8 }

pub union(enum) AstExprData {
    EIdentifier: u32, EImportIdentifier: u32, ECommonjsExportIdentifier: u32,
    EUndefined: void, ENull: void, EBoolean: bool, EBranchBoolean: bool, EThis: void, ESuper: void, EMissing: void,
    ENumber: f64, EBigInt: []const u8, EString: []const u8, ERegExp: AstRegExp, ETemplate: AstTemplate,
    EArray: []const u32, EObject: []const AstProp, ESpread: u32, EDot: AstDot, EIndex: AstIndex,
    ECall: AstCall, ENew: AstNew, EUnary: AstUnary, EBinary: AstBinary, EIf: AstIf, EAwait: u32, EYield: AstYield,
    EFunction: AstFn, EArrow: AstArrow, EImport: AstImport, EImportMeta: void, ENewTarget: void,
    EImportMetaMain: bool, ERequireCallTarget: void, ERequireResolveCallTarget: void, ERequireMain: void,
    EModuleExports: void, ERequireString: u32, ERequireResolveString: u32, EOther: []const u8,
}
pub struct AstExpr { data: AstExprData, loc: Loc }
pub err WriteExprError { UnsupportedNode, OutOfMemory }

pub struct ExprWriter {
    allocator: std.mem.Allocator, is_js: bool = false, rare_syntax: u32 = 0, strictness: Strictness = .Sloppy,
    depth: u32 = 0, max_depth: u32 = 256,
    ast_exprs: []const AstExpr, import_paths: []const []const u8,
    exprs: std.array_list.Managed(HirExpr), calls: std.array_list.Managed(Call),
    props: std.array_list.Managed(Prop), params: std.array_list.Managed(Param),
    fns: std.array_list.Managed(Func), branches: std.array_list.Managed(Branches),
    parens: std.array_list.Managed(ParenEntry), template_parts: std.array_list.Managed(TemplatePart),
    template_part_starts: std.array_list.Managed(TemplateStartEntry),
    tagged_templates: std.array_list.Managed(TaggedTemplateEntry),
    body_starts: std.array_list.Managed(BodyStartEntry), id_pool: std.array_list.Managed(u32),
    atoms_table: std.array_list.Managed(std.array_list.Managed(u8)),
    symbol_origins: std.AutoHashMap(u32, SymbolOrigin), symbol_namespaces: std.AutoHashMap(u32, u32),
    pat_count: u32 = 0, type_count: u32 = 0, last_error_node: []const u8 = "",

    ~init() {
        _.exprs.deinit(); _.calls.deinit(); _.props.deinit(); _.params.deinit(); _.fns.deinit();
        _.branches.deinit(); _.parens.deinit(); _.template_parts.deinit(); _.template_part_starts.deinit();
        _.tagged_templates.deinit(); _.body_starts.deinit(); _.id_pool.deinit();
        for (*a of _.atoms_table.items) a.deinit(); _.atoms_table.deinit();
        _.symbol_origins.deinit(); _.symbol_namespaces.deinit();
    }

    fn fail(*_, name: []const u8): WriteExprError { _.last_error_node = name; return error.UnsupportedNode; }

    fn intern(*_, text: []const u8): Atom! {
        let i: usize = 0;
        while (i < _.atoms_table.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.atoms_table.items[i].items, text)) return @as(Atom, @intCast(i + 10));
        }
        let copy = std.array_list.Managed(u8).init(_.allocator);
        errdefer copy.deinit();
        copy.appendSlice(text)?;
        _.atoms_table.append(copy)?;
        return @as(Atom, @intCast(_.atoms_table.items.len + 9));
    }

    fn range_of(loc: Loc): Range { const p: u32 = if (loc.start >= 0) @as(u32, @intCast(loc.start)) else 0; return Range{ pos: p, end: p }; }
    fn range_of_shape(loc: Loc, shape: NodeShape): Range { * = shape; return _.range_of(loc); }
    fn origin_of(ref_id: u32): SymbolOrigin { return _.symbol_origins.get(ref_id) ?? .Source; }
    fn name_of(ref_id: u32): Atom { return ref_id + 10; }
    fn list(*_, items: []const u32): IdList! { const s = @as(u32, @intCast(_.id_pool.items.len)); _.id_pool.appendSlice(items)?; return IdList{ start: s, len: @as(u32, @intCast(items.len)) }; }
    fn add_expression_at(*_, kind: ExprKind, range: Range): ExprId! { const id = @as(ExprId, @intCast(_.exprs.items.len)); _.exprs.append(HirExpr{ kind: kind, pos: range.pos, end: range.end })?; return id; }
    fn add_call(*_, c: Call): CallId! { const id = @as(CallId, @intCast(_.calls.items.len)); _.calls.append(c)?; return id; }

    fn write_expression(*_, expr_idx: u32): ExprId!WriteExprError {
        if (_.depth >= _.max_depth) return _.fail("nesting");
        _.depth += 1;
        defer _.depth -= 1;
        const expression = _.ast_exprs[expr_idx];
        const loc = expression.loc;
        const range = _.range_of(loc);
        const kind: ExprKind = switch (expression.data) {
            .EIdentifier r => return _.write_identifier(r, loc)?,
            .EImportIdentifier r => return _.write_identifier(r, loc)?,
            .ECommonjsExportIdentifier r => return _.write_identifier(r, loc)?,
            .EUndefined => ExprKind{ Unary: .{ .op = .Void, .operand = _.write_number_literal(0.0, range)? } },
            .ENull => ExprKind{ Null: {} },
            .EBoolean b => if (b) ExprKind{ True: {} } else ExprKind{ False: {} },
            .EBranchBoolean b => if (b) ExprKind{ True: {} } else ExprKind{ False: {} },
            .EThis => ExprKind{ This: {} },
            .ESuper => ExprKind{ Super: {} },
            .EMissing => ExprKind{ Missing: {} },
            .ENumber n => return _.write_number_literal(n, range)?,
            .EBigInt s => ExprKind{ BigInt: _.intern(s)? },
            .EString s => ExprKind{ String: _.intern(s)? },
            .ERegExp rx => ExprKind{ Regex: .{ .pattern = _.intern(rx.pattern)?, .flags = _.intern(rx.flags)? } },
            .ETemplate tpl => return _.write_template(&tpl, loc),
            .EArray items => ExprKind{ Array: _.write_expression_list(items)? },
            .EObject props_ast => blk: {
                const start_p = @as(u32, @intCast(_.props.items.len));
                for (p of props_ast) _.props.append(_.write_object_literal_property(&p)?)?;
                break :blk ExprKind{ Object: Span{ start: start_p, len: @as(u32, @intCast(props_ast.len)) } };
            },
            .ESpread val => ExprKind{ Spread: _.write_operand(val, .Comma)? },
            .EDot dot => return _.write_dot(&dot, loc),
            .EIndex acc => {
                const base = _.write_chain_base(acc.target_idx, acc.optional_chain)?;
                const idx_e = _.write_expression(acc.index_idx)?;
                const r = _.range_of_shape(loc, .Member);
                return _.add_expression_at(ExprKind{ Index: .{ .obj = base.expr, .index = idx_e, .chain = base.chain } }, r)?;
            },
            .ECall call => {
                if (_.is_call_of_raw_template(expr_idx)) return _.write_member_of_global(KNOWN_GLOBAL_THIS, "Object", range)?;
                const base = _.write_callee(call.target_idx, call.kind, call.optional_chain)?;
                const shape: NodeShape = if (call.was_jsx_element) .Other else .Call;
                const rec = _.write_call_record(base.expr, base.chain, call.args, call.close_paren_loc, call.unwrap, loc, shape)?;
                const written = _.add_expression_at(ExprKind{ Call: rec.call_id }, rec.range)?;
                if (base.chain == .Start) _.exprs.items[written].flags |= EXPR_FLAG_OPTIONAL_CHAIN_LINK;
                return written;
            },
            .ENew new_e => {
                const target = _.write_operand(new_e.target_idx, .New)?;
                const rec = _.write_call_record(target, .No, new_e.args, new_e.close_parens_loc, new_e.unwrap, loc, .New)?;
                return _.add_expression_at(ExprKind{ New: rec.call_id }, rec.range)?;
            },
            .EUnary u => _.write_unary(&u)?,
            .EBinary b => _.write_binary(&b)?,
            .EIf cond => blk: {
                const t = _.write_operand(cond.test_idx, .Conditional)?;
                const y = _.write_operand(cond.yes_idx, .Yield)?;
                const n = _.write_operand(cond.no_idx, .Yield)?;
                const bid = @as(u32, @intCast(_.branches.items.len));
                _.branches.append(Branches{ yes: y, no: n })?;
                break :blk ExprKind{ Cond: .{ .test_expr = t, .branches = bid } };
            },
            .EAwait val => ExprKind{ Await: _.write_operand(val, level_sub(.Prefix, 1))? },
            .EYield y => blk: {
                const v = if (vi := y.value_idx) _.write_operand(vi, .Yield)? else EXPR_NONE;
                break :blk ExprKind{ Yield: .{ .value = v, .star = y.is_star } };
            },
            .EFunction f => {
                const id = _.write_function_expression(&f, .Expr, loc)?;
                return _.add_expression_at(ExprKind{ Fn: id }, _.range_of_shape(loc, .Function))?;
            },
            .EArrow a => {
                let set: u32 = 0;
                if (a.has_rest_arg) set |= FN_FLAG_HAS_REST_ARG;
                if (a.is_async) set |= FN_FLAG_IS_ASYNC;
                const id = _.add_function(.Arrow, null, a.param_count, set, a.body_loc, a.body_stmts, loc)?;
                return _.add_expression_at(ExprKind{ Fn: id }, _.range_of_shape(loc, .Function))?;
            },
            .EImport imp => blk: {
                const spec = if (ri := imp.import_record_index) _.write_import_path(ri, range)? else _.write_operand(imp.expr_idx, .Comma)?;
                let args_list: IdList = IdList{};
                if (oi := imp.options_idx) {
                    const pair: [2]u32 = [spec, _.write_operand(oi, .Comma)?];
                    args_list = _.list(pair[0..])?;
                } else {
                    const single: [1]u32 = [spec];
                    args_list = _.list(single[0..])?;
                }
                break :blk ExprKind{ ImportCall: .{ .args = args_list, .phase = .Evaluation } };
            },
            .EImportMeta => blk: { _.rare_syntax |= RARE_IMPORT_META; break :blk ExprKind{ ImportMeta: {} }; },
            .ENewTarget => blk: { _.rare_syntax |= RARE_NEW_TARGET; break :blk ExprKind{ NewTarget: _.intern("target")? }; },
            .EImportMetaMain inverted => blk: {
                _.rare_syntax |= RARE_IMPORT_META;
                const meta = _.add_expression_at(ExprKind{ ImportMeta: {} }, range)?;
                const operand = _.write_member(meta, "main", range)?;
                if (!inverted) return operand;
                break :blk ExprKind{ Unary: .{ .op = .Not, .operand = operand } };
            },
            .ERequireCallTarget => ExprKind{ Ident: KNOWN_REQUIRE },
            .ERequireResolveCallTarget => return _.write_member_of_global(KNOWN_REQUIRE, "resolve", range)?,
            .ERequireMain => return _.write_member_of_global(KNOWN_REQUIRE, "main", range)?,
            .EModuleExports => return _.write_member_of_global(KNOWN_MODULE, "exports", range)?,
            .ERequireString idx => {
                const callee = _.add_expression_at(ExprKind{ Ident: KNOWN_REQUIRE }, range)?;
                return _.write_call_with_import_path(callee, idx, range);
            },
            .ERequireResolveString idx => {
                const callee = _.write_member_of_global(KNOWN_REQUIRE, "resolve", range)?;
                return _.write_call_with_import_path(callee, idx, range);
            },
            .EOther tag_name => return _.fail(tag_name),
        };
        return _.add_expression_at(kind, range)?;
    }

    fn write_function_expression(*_, function: *const AstFn, kind: FnKind, loc: Loc): FnId!WriteExprError {
        return _.add_function(kind, function.name, function.param_count, function.flags, function.body_loc, function.body_stmts, loc);
    }

    fn write_operand(*_, operand_idx: u32, outer: Level): ExprId!WriteExprError {
        const written = _.write_expression(operand_idx)?;
        if (@intFromEnum(outer) >= @intFromEnum(precedence(&_.ast_exprs[operand_idx]))) _.parenthesize(written)?;
        return written;
    }

    fn parenthesize(*_, expression: ExprId)! {
        const w = _.exprs.items[expression];
        _.parens.append(ParenEntry{ expr: expression, pos: w.pos, end: w.end })?;
        _.exprs.items[expression].flags |= EXPR_FLAG_PARENTHESIZED;
    }

    fn write_expression_list(*_, items: []const u32): IdList!WriteExprError {
        let written = std.array_list.Managed(u32).init(_.allocator);
        defer written.deinit();
        written.ensureTotalCapacity(items.len)?;
        for (item of items) written.append(_.write_operand(item, .Comma)?)?;
        return _.list(written.items)?;
    }

    fn write_identifier(*_, ref_id: u32, loc: Loc): ExprId! {
        const origin = _.origin_of(ref_id);
        if (origin == .MemoCacheSentinel) return _.write_sentinel(ref_id, loc, _.intern("react.memo_cache_sentinel")?);
        if (origin == .EarlyReturnSentinel) return _.write_sentinel(ref_id, loc, _.intern("react.early_return_sentinel")?);
        if (origin == .NamespaceMember) {
            const ns = _.symbol_namespaces.get(ref_id) ?? 0;
            const obj = _.add_expression_at(ExprKind{ Ident: _.name_of(ns) }, _.range_of(loc))?;
            const r = _.range_of_shape(loc, .Member);
            return _.add_expression_at(ExprKind{ Dot: .{ .obj = obj, .chain = .No, .name = _.name_of(ref_id), .name_pos = r.pos, .end_pos = r.end } }, r);
        }
        return _.add_expression_at(ExprKind{ Ident: _.name_of(ref_id) }, _.range_of(loc));
    }

    fn write_sentinel(*_, ref_id: u32, loc: Loc, key: Atom): ExprId! {
        const range = _.range_of(loc);
        const target = _.add_expression_at(ExprKind{ Ident: _.name_of(ref_id) }, range)?;
        const ctor = _.write_member_of_global(KNOWN_GLOBAL_THIS, "Symbol", range)?;
        const callee = _.write_member(ctor, "for", range)?;
        const key_expr = _.add_expression_at(ExprKind{ String: key }, range)?;
        const single: [1]u32 = [key_expr];
        const call_id = _.add_call(Call{ callee: callee, args: _.list(single[0..])?, type_args: ListAt{}, close_pos: range.end, chain: .No, is_pure: false })?;
        const val = _.add_expression_at(ExprKind{ Call: call_id }, range)?;
        const filled = _.add_expression_at(ExprKind{ Assign: AssignExpr{ op: .Nullish, target: target, value: val } }, range)?;
        _.parenthesize(filled)?;
        return filled;
    }

    fn write_member(*_, object: ExprId, name: []const u8, range: Range): ExprId! {
        const atom = _.intern(name)?;
        return _.add_expression_at(ExprKind{ Dot: .{ .obj = object, .chain = .No, .name = atom, .name_pos = range.pos, .end_pos = range.end } }, range);
    }

    fn write_member_of_global(*_, global: Atom, name: []const u8, range: Range): ExprId! {
        const obj = _.add_expression_at(ExprKind{ Ident: global }, range)?;
        return _.write_member(obj, name, range);
    }

    fn write_import_path(*_, import_record_index: u32, range: Range): ExprId!WriteExprError {
        if (import_record_index >= _.import_paths.len) return _.fail("import record");
        const path = _.intern(_.import_paths[import_record_index])?;
        return _.add_expression_at(ExprKind{ String: path }, range)?;
    }

    fn write_call_with_import_path(*_, callee: ExprId, import_record_index: u32, range: Range): ExprId!WriteExprError {
        const path = _.write_import_path(import_record_index, range)?;
        const single: [1]u32 = [path];
        const close_pos = @max(if (range.end > 0) range.end - 1 else 0, range.pos);
        const call_id = _.add_call(Call{ callee: callee, args: _.list(single[0..])?, type_args: ListAt{}, close_pos: close_pos, chain: .No, is_pure: false })?;
        return _.add_expression_at(ExprKind{ Call: call_id }, range)?;
    }

    fn write_number_literal(*_, value: f64, range: Range): ExprId! {
        const operand = _.add_expression_at(ExprKind{ Number: @abs(value) }, range)?;
        if (!is_negative(value)) return operand;
        return _.add_expression_at(ExprKind{ Unary: .{ .op = .Minus, .operand = operand } }, range);
    }

    fn is_call_of_raw_template(expr_idx: u32): bool {
        const call = switch (_.ast_exprs[expr_idx].data) { .ECall c => c, else => return false };
        return switch (_.ast_exprs[call.target_idx].data) {
            .EIdentifier r => _.origin_of(r) == .RawTemplate,
            .EImportIdentifier r => _.origin_of(r) == .RawTemplate,
            else => false,
        };
    }

    fn write_template(*_, tpl: *const AstTemplate, loc: Loc): ExprId!WriteExprError {
        let tag_expr: ExprId? = null;
        let is_raw = false;
        if (t := tpl.tag) {
            tag_expr = (_.write_callee(t.expr_idx, t.kind, null)?).expr;
            is_raw = _.is_call_of_raw_template(t.expr_idx);
        }
        const range = if (tag_expr != null && !is_raw) _.range_of_shape(loc, .Call) else _.range_of(loc);
        const head = _.write_template_text(tpl.head, tag_expr != null)?;
        let texts = std.array_list.Managed(Atom).init(_.allocator);
        defer texts.deinit();
        texts.append(head)?;
        let subs = std.array_list.Managed(u32).init(_.allocator);
        defer subs.deinit();
        for (part of tpl.parts) {
            subs.append(_.write_expression(part.value_idx)?)?;
            texts.append(_.write_template_text(part.tail, tag_expr != null)?)?;
        }
        if (tag_expr == null && subs.items.len == 0) {
            const lit = _.add_expression_at(ExprKind{ String: head }, range)?;
            _.exprs.items[lit].flags |= EXPR_FLAG_TEMPLATE_LITERAL;
            return lit;
        }
        const args = _.list(subs.items)?;
        * = _.list(texts.items)?;
        const first_part = @as(u32, @intCast(_.template_parts.items.len));
        for (txt of texts.items) _.template_parts.append(TemplatePart{ cooked: txt, raw: txt })?;
        const kind: ExprKind = if (texts.items.len == 1) ExprKind{ String: texts.items[0] } else ExprKind{ Template: args };
        const lit = _.add_expression_at(kind, range)?;
        if (subs.items.len == 0) _.exprs.items[lit].flags |= EXPR_FLAG_TEMPLATE_LITERAL;
        _.template_part_starts.append(TemplateStartEntry{ literal: lit, first_part: first_part })?;
        if (callee := tag_expr) {
            const call_id = _.add_call(Call{ callee: callee, args: args, type_args: ListAt{}, close_pos: 0xFFFF_FFFF, chain: .No, is_pure: false })?;
            _.tagged_templates.append(TaggedTemplateEntry{ call: call_id, literal: lit })?;
            return _.add_expression_at(ExprKind{ TaggedTemplate: call_id }, range)?;
        }
        return lit;
    }

    fn write_template_text(*_, contents: TemplateContents, is_tagged: bool): Atom!WriteExprError {
        switch (contents) {
            .Cooked text => { if (!is_tagged) return _.intern(text)?; },
            .Raw raw => {
                if (std.mem.indexOfScalar(u8, raw, '\\') == null) {
                    let norm = normalize_line_terminators(_.allocator, raw)?;
                    defer norm.deinit();
                    return _.intern(norm.items)?;
                }
            },
        }
        return _.fail("ETemplate");
    }

    fn write_object_literal_property(*_, prop: *const AstProp): Prop!WriteExprError {
        if (prop.kind == .Spread) return _.write_spread_property(prop);
        let is_method = false;
        let prop_kind: PropKind = .Init;
        let fn_kind: FnKind = .Method;
        switch (prop.kind) {
            .Normal => { if ((prop.flags & PROP_FLAG_IS_METHOD) != 0) { is_method = true; prop_kind = .Method; fn_kind = .Method; } },
            .Get => { is_method = true; prop_kind = .Getter; fn_kind = .Getter; },
            .Set => { is_method = true; prop_kind = .Setter; fn_kind = .Setter; },
            else => return _.fail("PropertyKind"),
        }
        let key_idx: u32 = 0; let val_idx: u32 = 0;
        if (k := prop.key_idx) { key_idx = k; } else return _.fail("EObject");
        if (v := prop.value_idx) { val_idx = v; } else return _.fail("EObject");
        const key_range = _.range_of(_.ast_exprs[key_idx].loc);
        const pk = _.write_property_key(key_idx, prop.flags)?;
        const value = if (is_method) _.write_method(val_idx, fn_kind, pk.key, key_range)?
            else _.write_property_value(val_idx, prop.initializer_idx)?;
        return Prop{
            kind: prop_kind, key: pk.key, name_kind: pk.name_kind, value: value,
            pos: key_range.pos, start: key_range.pos, end: _.exprs.items[value].end, postfix_token: 0,
        };
    }

    fn write_spread_property(*_, prop: *const AstProp): Prop!WriteExprError {
        let val_idx: u32 = 0;
        if (v := prop.value_idx) { val_idx = v; } else return _.fail("EObject");
        const value = _.write_operand(val_idx, .Comma)?;
        const w = _.exprs.items[value];
        return Prop{ kind: .Spread, key: PropKey{ None: {} }, name_kind: .Identifier, value: value, pos: w.pos, start: w.pos, end: w.end, postfix_token: 0 };
    }

    fn write_property_key(*_, key_idx: u32, prop_flags: u32): PropKeyRes!WriteExprError {
        const is_computed = (prop_flags & PROP_FLAG_IS_COMPUTED) != 0;
        const was_shorthand = (prop_flags & PROP_FLAG_WAS_SHORTHAND) != 0;
        switch (_.ast_exprs[key_idx].data) {
            .EString s => {
                const nk: NameKind = if (is_computed || was_shorthand) .ComputedString else .StringLiteral;
                return PropKeyRes{ key: PropKey{ Name: _.intern(s)? }, name_kind: nk };
            },
            .ENumber n => {
                if (!is_negative(n)) {
                    let buf: [64]u8 = undefined;
                    const txt = std.fmt.bufPrint(buf[0..], "{d}", .{n}) catch "0";
                    const nk: NameKind = if (is_computed) .ComputedNumber else .NumericLiteral;
                    return PropKeyRes{ key: PropKey{ Name: _.intern(txt)? }, name_kind: nk };
                }
            },
            else => {},
        }
        if (!is_computed) return _.fail("PropertyKey");
        return PropKeyRes{ key: PropKey{ Computed: _.write_operand(key_idx, .Comma)? }, name_kind: .Identifier };
    }

    fn write_property_value(*_, val_idx: u32, init_idx: u32?): ExprId!WriteExprError {
        const target = _.write_operand(val_idx, .Comma)?;
        if (ii := init_idx) {
            const value = _.write_operand(ii, .Comma)?;
            const r = Range{ pos: _.exprs.items[target].pos, end: _.exprs.items[value].end };
            return _.add_expression_at(ExprKind{ Assign: AssignExpr{ op: null, target: target, value: value } }, r)?;
        }
        return target;
    }

    fn write_method(*_, val_idx: u32, kind: FnKind, key: PropKey, key_range: Range): ExprId!WriteExprError {
        const f = switch (_.ast_exprs[val_idx].data) { .EFunction func => func, else => return _.fail("Method") };
        const id = _.write_function_expression(&f, kind, _.ast_exprs[val_idx].loc)?;
        _.fns.items[id].anchor = key_range.end;
        switch (key) { .Name n => { _.fns.items[id].name = n; _.fns.items[id].name_pos = key_range.pos; }, else => {} }
        return _.add_expression_at(ExprKind{ Fn: id }, _.range_of_shape(_.ast_exprs[val_idx].loc, .Function))?;
    }

    fn write_chain_base(*_, base_idx: u32, link: OptionalChain?): ChainBase!WriteExprError {
        const written = _.write_operand(base_idx, .Postfix)?;
        const base_chain: Chain = switch (_.exprs.items[written].kind) {
            .Dot d => d.chain, .Index i => i.chain, .Call c => _.calls.items[c].chain, else => .No,
        };
        let chain: Chain = .No;
        if (l := link) {
            if (l == .Start) { chain = .Start; }
            else if (base_chain == .Start || base_chain == .Continue) { chain = .Continue; }
        } else if (base_chain == .Start || base_chain == .Continue) {
            _.parenthesize(written)?;
        }
        return ChainBase{ expr: written, chain: chain };
    }

    fn write_callee(*_, callee_idx: u32, kind: CallKind, link: OptionalChain?): ChainBase!WriteExprError {
        const base = _.write_chain_base(callee_idx, link)?;
        if (kind != .DropsThis) return base;
        const w = _.exprs.items[base.expr];
        const left = _.write_number_literal(0.0, Range{ pos: w.pos, end: w.pos })?;
        const val = _.add_expression_at(ExprKind{ Binary: .{ .op = .Comma, .left = left, .right = base.expr } }, Range{ pos: w.pos, end: w.end })?;
        _.parenthesize(val)?;
        return ChainBase{ expr: val, chain: base.chain };
    }

    fn write_dot(*_, dot: *const AstDot, loc: Loc): ExprId!WriteExprError {
        const base = _.write_chain_base(dot.target_idx, dot.optional_chain)?;
        const r = _.range_of_shape(loc, .Member);
        const name = _.intern(dot.name)?;
        const nlen = @as(u32, @intCast(dot.name.len));
        const name_start = @max(if (r.end >= nlen) r.end - nlen else 0, r.pos);
        if (!is_identifier(dot.name)) {
            const idx_e = _.add_expression_at(ExprKind{ String: name }, Range{ pos: name_start, end: r.end })?;
            return _.add_expression_at(ExprKind{ Index: .{ .obj = base.expr, .index = idx_e, .chain = base.chain } }, r)?;
        }
        return _.add_expression_at(ExprKind{ Dot: .{ .obj = base.expr, .chain = base.chain, .name = name, .name_pos = name_start, .end_pos = r.end } }, r)?;
    }

    fn write_call_record(*_, callee: ExprId, chain: Chain, args_ast: []const u32, close: Loc, unwrap: CallUnwrap, loc: Loc, shape: NodeShape): CallRecordRes!WriteExprError {
        const args = _.write_expression_list(args_ast)?;
        const r = _.range_of_shape(loc, shape);
        const close_pos = if (close.is_empty()) @max(if (r.end > 0) r.end - 1 else 0, r.pos) else _.range_of(close).pos;
        const cid = _.add_call(Call{ callee: callee, args: args, type_args: ListAt{}, close_pos: close_pos, chain: chain, is_pure: unwrap != .Never })?;
        return CallRecordRes{ call_id: cid, range: r };
    }

    fn write_unary(*_, u: *const AstUnary): ExprKind!WriteExprError {
        const op = switch (operator_of(u.op)) { .Unary un => un, else => return _.fail("EUnary") };
        if (op == .Delete && (u.flags & UNARY_FLAG_DELETE_ORIG) == 0) return _.fail("EUnary");
        let operand = _.write_operand(u.value_idx, level_sub(op_level(u.op), 1))?;
        switch (_.ast_exprs[u.value_idx].data) {
            .EIdentifier r => {
                if (u.op == .UnTypeof && (u.flags & UNARY_FLAG_TYPEOF_IDENT) == 0 && _.origin_of(r) == .Source) {
                    const w = _.exprs.items[operand];
                    const left = _.write_number_literal(0.0, Range{ pos: w.pos, end: w.end })?;
                    operand = _.add_expression_at(ExprKind{ Binary: .{ .op = .Comma, .left = left, .right = operand } }, Range{ pos: w.pos, end: w.end })?;
                    _.parenthesize(operand)?;
                }
            },
            else => {},
        }
        if (op == .PreInc || op == .PreDec || op == .PostInc || op == .PostDec) {
            _.record_assignment_target(operand);
        } else if (op == .Delete) {
            const is_ident = switch (_.exprs.items[operand].kind) { .Ident => true, else => false };
            if (is_ident) _.rare_syntax |= RARE_DELETES_A_NAME;
        }
        return ExprKind{ Unary: .{ .op = op, .operand = operand } };
    }

    fn write_binary(*_, b: *const AstBinary): ExprKind!WriteExprError {
        const lvls = operand_levels(_.ast_exprs, b);
        const left = _.write_operand(b.left_idx, lvls.left)?;
        const right = _.write_operand(b.right_idx, lvls.right)?;
        return switch (operator_of(b.op)) {
            .Binary op => ExprKind{ Binary: .{ .op = op, .left = left, .right = right } },
            .Assignment op => blk: { _.record_assignment_target(left); break :blk ExprKind{ Assign: AssignExpr{ op: op, target: left, value: right } }; },
            .Unary => _.fail("EBinary"),
        };
    }

    fn record_assignment_target(*_, target: ExprId) {
        const is_plain = switch (_.exprs.items[target].kind) {
            .Ident => true, .Dot d => d.chain == .No, .Index i => i.chain == .No, else => false,
        };
        if (!is_plain) _.rare_syntax |= RARE_ODD_TARGET;
    }

    fn write_this_parameter(*_, kind: FnKind, first_expr: usize, position: u32): ParamId! {
        if (_.is_js || (kind != .Decl && kind != .Expr)) return PARAM_NONE;
        let has_this = false;
        for (e of _.exprs.items[first_expr..]) {
            const is_t = switch (e.kind) { .This => true, else => false };
            if (is_t) { has_this = true; break; }
        }
        if (!has_this) return PARAM_NONE;
        const pat = _.pat_count; _.pat_count += 1;
        const ty_id = _.type_count; _.type_count += 1;
        const pid = @as(ParamId, @intCast(_.params.items.len));
        _.params.append(Param{ pat: pat, ty: ty_id, default_expr: EXPR_NONE, flags: 0, pos: position, loc: Range{ pos: position, end: position } })?;
        return pid;
    }

    fn add_function(*_, kind: FnKind, name_opt: LocRef?, param_count: u32, set: u32, body_loc: Loc, body_stmts: []const u32, loc: Loc): FnId!WriteExprError {
        const first_expr = _.exprs.items.len;
        const params = Span{ start: @as(u32, @intCast(_.params.items.len)), len: param_count };
        const block = _.list(body_stmts)?;
        const start = _.range_of(loc).pos;
        let fn_name: Atom = ATOM_NONE;
        let name_pos: u32 = start;
        if (n := name_opt) { fn_name = _.name_of(n.ref_id); name_pos = _.range_of(n.loc).pos; }
        const this_param = _.write_this_parameter(kind, first_expr, start)?;
        const id = @as(FnId, @intCast(_.fns.items.len));
        _.fns.append(Func{
            kind: kind, flags: function_flags(set), name: fn_name, name_pos: name_pos,
            type_params: Span{}, params: params, this_param: this_param, ret: TYPE_NONE,
            body: block, anchor: start, start: start, text_start: start, strictness: _.strictness,
        })?;
        _.body_starts.append(BodyStartEntry{ fn_id: id, pos: _.range_of(body_loc).pos })?;
        return id;
    }
}

pub struct PropKeyRes { key: PropKey, name_kind: NameKind }
pub struct ChainBase { expr: ExprId, chain: Chain }
pub struct CallRecordRes { call_id: CallId, range: Range }
pub struct LevelPair { left: Level, right: Level }

fn level_sub(lvl: Level, n: u8): Level {
    const v = @intFromEnum(lvl);
    return @enumFromInt(if (v >= n) v - n else 0);
}

fn is_negative(value: f64): bool { return std.math.signbit(value) && !std.math.isNan(value); }

fn is_identifier(name: []const u8): bool {
    if (name.len == 0) return false;
    const c0 = name[0];
    if (!((c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z') || c0 == '_' || c0 == '$')) return false;
    for (b of name[1..]) {
        if (!((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_' || b == '$')) return false;
    }
    return true;
}

fn function_flags(set: u32): u32 {
    let out: u32 = 0;
    if ((set & FN_FLAG_IS_ASYNC) != 0) out |= FLAG_ASYNC;
    if ((set & FN_FLAG_IS_GENERATOR) != 0) out |= FLAG_GENERATOR;
    return out;
}

fn op_level(code: OpCode): Level {
    return switch (code) {
        .UnPostDec => .Postfix, .UnPostInc => .Postfix,
        .UnPos => .Prefix, .UnNeg => .Prefix, .UnCpl => .Prefix, .UnNot => .Prefix, .UnVoid => .Prefix, .UnTypeof => .Prefix, .UnDelete => .Prefix, .UnPreDec => .Prefix, .UnPreInc => .Prefix,
        .BinPow => .Exponent, .BinMul => .Multiply, .BinDiv => .Multiply, .BinRem => .Multiply,
        .BinAdd => .Add, .BinSub => .Add, .BinShl => .Shift, .BinShr => .Shift, .BinUShr => .Shift,
        .BinLt => .Compare, .BinLe => .Compare, .BinGt => .Compare, .BinGe => .Compare, .BinIn => .Compare, .BinInstanceof => .Compare,
        .BinLooseEq => .Equals, .BinLooseNe => .Equals, .BinStrictEq => .Equals, .BinStrictNe => .Equals,
        .BinBitwiseAnd => .BitwiseAnd, .BinBitwiseXor => .BitwiseXor, .BinBitwiseOr => .BitwiseOr,
        .BinLogicalAnd => .LogicalAnd, .BinLogicalOr => .LogicalOr, .BinNullishCoalescing => .Nullish,
        .BinComma => .Comma,
        else => .Assign,
    };
}

fn is_right_assoc(code: OpCode): bool {
    return code == .BinPow || @intFromEnum(code) >= @intFromEnum(OpCode.BinAssign);
}

fn precedence(expr: *const AstExpr): Level {
    return switch (expr.data) {
        .EBinary b => op_level(b.op),
        .EUnary u => op_level(u.op),
        .EIf => .Conditional,
        .EArrow => .Assign, .EYield => .Assign,
        .EAwait => .Prefix, .EUndefined => .Prefix,
        .ENumber n => if (is_negative(n)) .Prefix else .Member,
        .ECall => .New, .EImport => .New,
        .ENew => .Call,
        else => .Member,
    };
}

fn is_logical_and_or_or(expr: *const AstExpr): bool {
    return switch (expr.data) {
        .EBinary b => b.op == .BinLogicalAnd || b.op == .BinLogicalOr,
        else => false,
    };
}

fn operand_levels(ast_exprs: []const AstExpr, b: *const AstBinary): LevelPair {
    const lvl = op_level(b.op);
    const ra = is_right_assoc(b.op);
    let left: Level = if (ra) lvl else level_sub(lvl, 1);
    let right: Level = if (!ra) lvl else level_sub(lvl, 1);
    if (b.op == .BinNullishCoalescing) {
        if (is_logical_and_or_or(&ast_exprs[b.left_idx])) left = .Prefix;
        if (is_logical_and_or_or(&ast_exprs[b.right_idx])) right = .Prefix;
    }
    if (b.op == .BinPow && precedence(&ast_exprs[b.left_idx]) == .Prefix) left = .Call;
    return LevelPair{ left: left, right: right };
}

fn operator_of(code: OpCode): Operator {
    return switch (code) {
        .UnPos => Operator{ Unary: .Plus }, .UnNeg => Operator{ Unary: .Minus }, .UnCpl => Operator{ Unary: .BitNot },
        .UnNot => Operator{ Unary: .Not }, .UnVoid => Operator{ Unary: .Void }, .UnTypeof => Operator{ Unary: .Typeof },
        .UnDelete => Operator{ Unary: .Delete }, .UnPreDec => Operator{ Unary: .PreDec }, .UnPreInc => Operator{ Unary: .PreInc },
        .UnPostDec => Operator{ Unary: .PostDec }, .UnPostInc => Operator{ Unary: .PostInc },
        .BinAdd => Operator{ Binary: .Add }, .BinSub => Operator{ Binary: .Sub }, .BinMul => Operator{ Binary: .Mul },
        .BinDiv => Operator{ Binary: .Div }, .BinRem => Operator{ Binary: .Rem }, .BinPow => Operator{ Binary: .Pow },
        .BinLt => Operator{ Binary: .Lt }, .BinLe => Operator{ Binary: .Le }, .BinGt => Operator{ Binary: .Gt },
        .BinGe => Operator{ Binary: .Ge }, .BinIn => Operator{ Binary: .In }, .BinInstanceof => Operator{ Binary: .Instanceof },
        .BinShl => Operator{ Binary: .Shl }, .BinShr => Operator{ Binary: .Shr }, .BinUShr => Operator{ Binary: .UShr },
        .BinLooseEq => Operator{ Binary: .EqEq }, .BinLooseNe => Operator{ Binary: .NotEq },
        .BinStrictEq => Operator{ Binary: .EqEqEq }, .BinStrictNe => Operator{ Binary: .NotEqEq },
        .BinNullishCoalescing => Operator{ Binary: .Nullish }, .BinLogicalOr => Operator{ Binary: .Or }, .BinLogicalAnd => Operator{ Binary: .And },
        .BinBitwiseOr => Operator{ Binary: .BitOr }, .BinBitwiseAnd => Operator{ Binary: .BitAnd },
        .BinBitwiseXor => Operator{ Binary: .BitXor }, .BinComma => Operator{ Binary: .Comma },
        .BinAssign => Operator{ Assignment: null }, .BinAddAssign => Operator{ Assignment: .Add },
        .BinSubAssign => Operator{ Assignment: .Sub }, .BinMulAssign => Operator{ Assignment: .Mul },
        .BinDivAssign => Operator{ Assignment: .Div }, .BinRemAssign => Operator{ Assignment: .Rem },
        .BinPowAssign => Operator{ Assignment: .Pow }, .BinShlAssign => Operator{ Assignment: .Shl },
        .BinShrAssign => Operator{ Assignment: .Shr }, .BinUShrAssign => Operator{ Assignment: .UShr },
        .BinBitwiseOrAssign => Operator{ Assignment: .BitOr }, .BinBitwiseAndAssign => Operator{ Assignment: .BitAnd },
        .BinBitwiseXorAssign => Operator{ Assignment: .BitXor }, .BinNullishCoalescingAssign => Operator{ Assignment: .Nullish },
        .BinLogicalOrAssign => Operator{ Assignment: .Or }, .BinLogicalAndAssign => Operator{ Assignment: .And },
    };
}

pub fn normalize_line_terminators(allocator: std.mem.Allocator, raw: []const u8): std.array_list.Managed(u8)! {
    let text = std.array_list.Managed(u8).init(allocator);
    errdefer text.deinit();
    text.ensureTotalCapacity(raw.len)?;
    let rest = raw;
    while (at := std.mem.indexOfScalar(u8, rest, '\r')) {
        text.appendSlice(rest[0..at])?;
        text.append('\n')?;
        rest = rest[at + 1..];
        if (rest.len > 0 && rest[0] == '\n') rest = rest[1..];
    }
    text.appendSlice(rest)?;
    return text;
}
