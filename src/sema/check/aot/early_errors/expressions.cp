// Source: bun-v1.5.0 src/sema/check/aot/early_errors/expressions.rs | Eco: standalone
//! AOT expression early error checks (super, new.target, private names, delete, nullish, regex, JSX, decorators).

pub type FileId = u32; pub type ExprId = u32; pub type JsxId = u32; pub type PropId = u32;
pub type CallId = u32; pub type NodeId = u32; pub type Atom = u32;
pub type OptU32 = u32?; pub type OptRelated = RelatedSpan?;

pub const EXPR_NONE: ExprId = 0xFFFF_FFFF; pub const ATOM_ARGUMENTS: Atom = 1;
pub const RARE_DEFAULT_IN_OBJECT: u32 = 1 << 0; pub const RARE_ODD_PRIVATE_NAME: u32 = 1 << 1;
pub const RARE_ODD_TARGET: u32 = 1 << 2; pub const RARE_SUSPENDS_IN_PARAMETERS: u32 = 1 << 3;
pub const RARE_DELETES_A_NAME: u32 = 1 << 4;
pub const EXPR_FLAG_PRIVATE_NAME: u32 = 1 << 0; pub const EXPR_FLAG_PARENTHESIZED: u32 = 1 << 1;

pub union(enum) Parent { None, Expr: ExprId, Other }
pub enum BinOp: u8 { Or, And, Nullish, Comma, Other }
pub enum UnOp: u8 { Delete, Other }
pub enum Chain: u8 { No, Optional, Continuing }
pub enum ExprTag: u8 {
    Super, NewTarget, Binary, Await, Yield, ImportCall, Regex,
    TaggedTemplate, Jsx, Dot, PrivateIdentifier, Unary, Object,
}
pub enum PropKind: u8 { Init, Spread, Other }
pub union(enum) PropKey { Name: Atom, Computed: ExprId, Other }
pub enum SyntaxKind: u8 {
    Unknown, SourceFile, Block, ArrowFunction, NewExpression, ClassStaticBlockDeclaration,
    PropertyAccess, ElementAccess, FunctionDeclaration, FunctionExpression, MethodDeclaration, Other,

    fn isAccessExpression(): bool { return _ == .PropertyAccess || _ == .ElementAccess; }
    fn isFunctionLike(): bool {
        return _ == .ArrowFunction || _ == .FunctionDeclaration || _ == .FunctionExpression || _ == .MethodDeclaration;
    }
}
pub union(enum) NodeData { Expr: ExprId, Other }

pub struct IdRange { start: u32 = 0, len: u32 = 0 }
pub struct BinaryData { op: BinOp = .Other, left: ExprId = EXPR_NONE, right: ExprId = EXPR_NONE }
pub struct DotData { obj: ExprId = EXPR_NONE, chain: Chain = .No }
pub struct IndexData { chain: Chain = .No }
pub struct UnaryData { op: UnOp = .Other, operand: ExprId = EXPR_NONE }
pub struct RegexData { flags: Atom = 0 }
pub union(enum) ExprKind {
    Super, NewTarget, Ident: Atom, Missing, Spread: ExprId, Binary: BinaryData, Dot: DotData,
    Index: IndexData, Call: CallId, NonNull: ExprId, TaggedTemplate: CallId, Regex: RegexData,
    Unary: UnaryData, Object: IdRange, ImportCall: IdRange, Jsx: JsxId, Other,
}
pub struct Expr { kind: ExprKind = .Other, pos: u32 = 0 }
pub struct CallNode { callee: ExprId = EXPR_NONE, chain: Chain = .No }
pub struct Prop {
    kind: PropKind = .Other, key: PropKey = .Other, value: ExprId = EXPR_NONE,
    postfix_token: u8 = 0, end: u32 = 0, is_proto_setter: bool = false,
}
pub struct JsxNode { attrs: IdRange = IdRange{} }
pub struct DecoratorEntry { target: u32 = 0, expr: ExprId = EXPR_NONE }
pub struct SpanLoc { file: FileId = 0, start: u32 = 0, end: u32 = 0 }
pub struct ByteSpan { start: u32 = 0, end: u32 = 0 }
pub struct RelatedSpan { from_pos: u32 = 0, to_pos: u32 = 0 }
pub struct DiagArg { bytes: []const u8 = "" }

pub struct HirFileView {
    ctx: *!? = null, rare_syntax: u32 = 0, has_prop_modifiers: bool = false,
    legacy_decorators: bool = false, has_parse_diagnostics: bool = false,
    exprs: []const Expr = [], calls: []const CallNode = [], props: []const Prop = [],
    jsx_nodes: []const JsxNode = [], id_pool: []const ExprId = [],
    keyword_identifiers: []const NodeId = [], decorators: []const DecoratorEntry = [],
    expr_flags_fn: *const fn (*!?, ExprId) u32, node_of_expr_fn: *const fn (*!?, ExprId) NodeId,
    parent_of_node_fn: *const fn (*!?, NodeId) NodeId, kind_of_node_fn: *const fn (*!?, NodeId) SyntaxKind,
    expr_of_node_fn: *const fn (*!?, NodeId) NodeId, text_of_node_fn: *const fn (*!?, NodeId) Atom,
    data_of_node_fn: *const fn (*!?, NodeId) NodeData, name_pos_fn: *const fn (*!?, ExprId) u32,
    skip_type_assertions_fn: *const fn (*!?, ExprId) ExprId,

    fn exprFlags(e: ExprId): u32 { return _.expr_flags_fn(_.ctx, e); }
    fn nodeOf(e: ExprId): NodeId { return _.node_of_expr_fn(_.ctx, e); }
    fn parentOf(n: NodeId): NodeId { return _.parent_of_node_fn(_.ctx, n); }
    fn kindOf(n: NodeId): SyntaxKind { return _.kind_of_node_fn(_.ctx, n); }
    fn exprOf(n: NodeId): NodeId { return _.expr_of_node_fn(_.ctx, n); }
    fn textOf(n: NodeId): Atom { return _.text_of_node_fn(_.ctx, n); }
    fn dataOf(n: NodeId): NodeData { return _.data_of_node_fn(_.ctx, n); }
    fn namePos(e: ExprId): u32 { return _.name_pos_fn(_.ctx, e); }
    fn skipTypeAssertions(e: ExprId): ExprId { return _.skip_type_assertions_fn(_.ctx, e); }
}

pub struct BoundView {
    ctx: *!? = null,
    parent_of_expr_fn: *const fn (*!?, ExprId) Parent,
    has_private_class_fn: *const fn (*!?, ExprId) bool,

    fn parentOfExpr(e: ExprId): Parent { return _.parent_of_expr_fn(_.ctx, e); }
    fn hasPrivateClass(e: ExprId): bool { return _.has_private_class_fn(_.ctx, e); }
}

pub fn isReached(bound: BoundView, e: ExprId): bool {
    return switch (bound.parentOfExpr(e)) { .None => false, else => true };
}

fn isParenthesized(hir: HirFileView, e: ExprId): bool {
    return (hir.exprFlags(e) & EXPR_FLAG_PARENTHESIZED) != 0;
}

fn isPrivateAccess(hir: HirFileView, e: ExprId): bool {
    const is_dot = switch (hir.exprs[@as(usize, @intCast(e))].kind) { .Dot => true, else => false };
    return is_dot && (hir.exprFlags(e) & EXPR_FLAG_PRIVATE_NAME) != 0;
}

fn logicalOperator(hir: HirFileView, e: ExprId): BinOp? {
    return switch (hir.exprs[@as(usize, @intCast(e))].kind) {
        .Binary b => if (b.op == .Or || b.op == .And) b.op else null,
        else => null,
    };
}

fn isOperandOfNew(hir: HirFileView, import_call: ExprId): bool {
    let node_child = hir.nodeOf(import_call);
    let parent = hir.parentOf(node_child);
    while (hir.kindOf(parent).isAccessExpression() && hir.exprOf(parent) == node_child) {
        node_child = parent;
        parent = hir.parentOf(parent);
    }
    return hir.kindOf(parent) == .NewExpression && hir.exprOf(parent) == node_child;
}

fn commaExpressionName(hir: HirFileView, key: PropKey): ExprId? {
    const expression: ExprId = switch (key) { .Computed e => e, else => return null };
    const is_comma = switch (hir.exprs[@as(usize, @intCast(expression))].kind) {
        .Binary b => b.op == .Comma,
        else => false,
    };
    if (is_comma && !isParenthesized(hir, expression)) return expression;
    return null;
}

fn mayHaveObjectLiteralEarlyErrors(hir: HirFileView): bool {
    const odd_syntax = RARE_DEFAULT_IN_OBJECT | RARE_ODD_PRIVATE_NAME | RARE_ODD_TARGET;
    if ((hir.rare_syntax & odd_syntax) != 0 || hir.has_prop_modifiers) return true;
    let proto_setters: u32 = 0;
    for (prop of hir.props) {
        if (prop.postfix_token != 0 || commaExpressionName(hir, prop.key) != null) return true;
        if (prop.is_proto_setter) proto_setters += 1;
    }
    return proto_setters > 1;
}

fn runsInStaticBlock(hir: HirFileView, node: NodeId): bool {
    let below = node;
    let above = hir.parentOf(node);
    while (true) {
        const kind = hir.kindOf(above);
        const is_in_body = hir.kindOf(below) == .Block || kind == .ArrowFunction;
        if (kind == .ClassStaticBlockDeclaration) return true;
        if (kind == .SourceFile || kind == .Unknown) return false;
        if (kind.isFunctionLike() && is_in_body) return false;
        below = above;
        above = hir.parentOf(above);
    }
}

fn operatorText(op: BinOp): []const u8 {
    return switch (op) { .Or => "||", .And => "&&", .Nullish => "??", .Comma => ",", .Other => "" };
}

fn isValidRegexFlag(flag: u8): bool {
    return flag == 'd' || flag == 'g' || flag == 'i' || flag == 'm'
        || flag == 's' || flag == 'u' || flag == 'v' || flag == 'y';
}

pub struct Checker {
    ctx: *!? = null,
    hir_fn: *const fn (*!?, FileId) HirFileView, bound_fn: *const fn (*!?, FileId) BoundView,
    exprs_by_tag_fn: *const fn (*!?, FileId, ExprTag) []const ExprId, is_compile_build_fn: *const fn (*!?, FileId) bool,
    atom_bytes_fn: *const fn (*!?, Atom) []const u8, span_of_expr_fn: *const fn (*!?, FileId, ExprId) SpanLoc,
    span_of_token_fn: *const fn (*!?, FileId, u32) SpanLoc, start_of_fn: *const fn (*!?, FileId, ExprId) u32,
    end_of_expr_fn: *const fn (*!?, FileId, ExprId) u32,
    early_error_at_fn: *const fn (*!?, SpanLoc, u32, []const DiagArg),
    early_error_on_node_fn: *const fn (*!?, FileId, ExprId, u32, []const DiagArg),
    early_grammar_error_at_fn: *const fn (*!?, SpanLoc, u32, []const DiagArg),
    early_grammar_error_on_node_fn: *const fn (*!?, FileId, ExprId, u32, []const DiagArg),
    early_error_with_related_fn: *const fn (*!?, SpanLoc, u32, SpanLoc, u32),
    check_target_fn: *const fn (*!?, FileId), check_await_fn: *const fn (*!?, FileId, ExprId),
    check_yield_fn: *const fn (*!?, FileId, ExprId), check_private_names_fn: *const fn (*!?, FileId),
    check_object_literal_fn: *const fn (*!?, FileId, ExprId, IdRange, bool),
    super_error_code_fn: *const fn (*!?, FileId, NodeId) OptU32, is_new_target_outside_fn: *const fn (*!?, FileId, ExprId) bool,
    is_in_class_init_fn: *const fn (*!?, FileId, NodeId) bool, has_enclosing_private_class_fn: *const fn (*!?, FileId, ExprId) bool,
    has_enclosing_class_fn: *const fn (*!?, FileId, ExprId) bool, decl_name_at_fn: *const fn (*!?, FileId, u32) []const u8,
    is_strict_mode_fn: *const fn (*!?, FileId, NodeId) bool, names_member_of_container_fn: *const fn (*!?, FileId, ExprId) bool,
    invalid_decorator_syntax_fn: *const fn (*!?, FileId, ExprId) OptRelated, decorator_pos_fn: *const fn (*!?, FileId, ExprId) ByteSpan,

    fn isAwaitRefusedAt(file: FileId, node: NodeId): bool {
        const hir = _.hir_fn(_.ctx, file);
        return _.is_compile_build_fn(_.ctx, file)
            && (hir.rare_syntax & RARE_SUSPENDS_IN_PARAMETERS) != 0
            && runsInStaticBlock(hir, node);
    }

    fn checkExpressionEarlyErrors(*_, file: FileId) {
        _.check_target_fn(_.ctx, file);
        _.checkArgumentsEarlyErrors(file);
        _.checkPrivateNameEarlyErrors(file);
        _.checkDeleteEarlyErrors(file);
        _.checkObjectLiteralEarlyErrors(file);
        _.checkDecoratorEarlyErrors(file);

        const hir = _.hir_fn(_.ctx, file);
        const bound = _.bound_fn(_.ctx, file);
        for (e of _.exprs_by_tag_fn(_.ctx, file, .Super)) if (isReached(bound, e)) _.checkSuperEarlyErrors(file, e);
        for (e of _.exprs_by_tag_fn(_.ctx, file, .NewTarget)) if (isReached(bound, e)) _.checkNewTargetEarlyErrors(file, e);
        for (e of _.exprs_by_tag_fn(_.ctx, file, .Binary)) {
            if (!isReached(bound, e)) continue;
            switch (hir.exprs[@as(usize, @intCast(e))].kind) {
                .Binary b => { if (b.op == .Nullish) _.checkMixedNullishOperators(file, e, b.left, b.right); },
                else => {},
            }
        }
        for (e of _.exprs_by_tag_fn(_.ctx, file, .Await)) if (isReached(bound, e)) _.check_await_fn(_.ctx, file, e);
        for (e of _.exprs_by_tag_fn(_.ctx, file, .Yield)) if (isReached(bound, e)) _.check_yield_fn(_.ctx, file, e);
        for (e of _.exprs_by_tag_fn(_.ctx, file, .ImportCall)) if (isReached(bound, e)) _.checkImportCallEarlyErrors(file, e);
        for (e of _.exprs_by_tag_fn(_.ctx, file, .Regex)) if (isReached(bound, e)) _.checkRegexpFlagEarlyErrors(file, e);
        for (e of _.exprs_by_tag_fn(_.ctx, file, .TaggedTemplate)) if (isReached(bound, e)) _.checkTagBehindAssertion(file, e);
        for (e of _.exprs_by_tag_fn(_.ctx, file, .Jsx)) {
            if (!isReached(bound, e)) continue;
            switch (hir.exprs[@as(usize, @intCast(e))].kind) {
                .Jsx j => _.checkJsxAttributeEarlyErrors(file, j),
                else => {},
            }
        }
    }

    fn checkSuperEarlyErrors(*_, file: FileId, e: ExprId) {
        const hir = _.hir_fn(_.ctx, file);
        const node = hir.nodeOf(e);
        const parent = hir.parentOf(node);
        const is_constructed = hir.kindOf(parent) == .NewExpression && hir.exprOf(parent) == node;
        const code: OptU32 = if (is_constructed) 1034 else _.super_error_code_fn(_.ctx, file, node);
        if (c := code) _.early_error_at_fn(_.ctx, _.span_of_expr_fn(_.ctx, file, e), c, []);
    }

    fn checkTagBehindAssertion(*_, file: FileId, e: ExprId) {
        const hir = _.hir_fn(_.ctx, file);
        let call_id: CallId = 0;
        switch (hir.exprs[@as(usize, @intCast(e))].kind) { .TaggedTemplate c => call_id = c, else => { return; } }
        const tag = hir.calls[@as(usize, @intCast(call_id))].callee;
        let operand: ExprId = EXPR_NONE;
        switch (hir.exprs[@as(usize, @intCast(tag))].kind) { .NonNull op => operand = op, else => { return; } }
        const chain: Chain = switch (hir.exprs[@as(usize, @intCast(operand))].kind) {
            .Dot d => d.chain, .Index idx => idx.chain,
            .Call c => hir.calls[@as(usize, @intCast(c))].chain, else => .No,
        };
        if (chain != .No && !isParenthesized(hir, operand) && !isParenthesized(hir, tag)) {
            _.early_error_at_fn(_.ctx, _.span_of_expr_fn(_.ctx, file, e), 1358, []);
        }
    }

    fn checkRegexpFlagEarlyErrors(*_, file: FileId, e: ExprId) {
        const hir = _.hir_fn(_.ctx, file);
        let flags_atom: Atom = 0;
        switch (hir.exprs[@as(usize, @intCast(e))].kind) { .Regex r => flags_atom = r.flags, else => { return; } }
        const flags = _.atom_bytes_fn(_.ctx, flags_atom);
        const sp = _.span_of_expr_fn(_.ctx, file, e);
        let index: usize = 0;
        while (index < flags.len) : (index += 1) {
            const flag = flags[index];
            let dup = false;
            let has_unicode = false;
            let k: usize = 0;
            while (k < index) : (k += 1) {
                if (flags[k] == flag) dup = true;
                if (flags[k] == 'u' || flags[k] == 'v') has_unicode = true;
            }
            const is_u = flag == 'u' || flag == 'v';
            let code: u32 = 0;
            if (!isValidRegexFlag(flag)) code = 1499
            else if (dup) code = 1500
            else if (is_u && has_unicode) code = 1502
            else continue;
            const start = sp.end - @as(u32, @intCast(flags.len - index));
            _.early_error_at_fn(_.ctx, SpanLoc{ file: file, start: start, end: start + 1 }, code, []);
        }
    }

    fn checkNewTargetEarlyErrors(*_, file: FileId, e: ExprId) {
        if (_.is_new_target_outside_fn(_.ctx, file, e)) {
            const args: [1]DiagArg = [DiagArg{ bytes: "new.target" }];
            _.early_error_on_node_fn(_.ctx, file, e, 17013, args[0..1]);
        }
    }

    fn checkArgumentsEarlyErrors(*_, file: FileId) {
        const hir = _.hir_fn(_.ctx, file);
        const bound = _.bound_fn(_.ctx, file);
        for (node of hir.keyword_identifiers) {
            if (hir.textOf(node) != ATOM_ARGUMENTS) continue;
            let e: ExprId = EXPR_NONE;
            switch (hir.dataOf(node)) { .Expr id => e = id, else => { continue; } }
            const is_ident = switch (hir.exprs[@as(usize, @intCast(e))].kind) { .Ident => true, else => false };
            if (is_ident && isReached(bound, e) && _.is_in_class_init_fn(_.ctx, file, node)) {
                _.early_error_at_fn(_.ctx, _.span_of_token_fn(_.ctx, file, hir.exprs[@as(usize, @intCast(e))].pos), 2815, []);
            }
        }
    }

    fn checkPrivateNameEarlyErrors(*_, file: FileId) {
        const hir = _.hir_fn(_.ctx, file);
        const bound = _.bound_fn(_.ctx, file);
        if ((hir.rare_syntax & RARE_ODD_PRIVATE_NAME) == 0) return;
        for (e of _.exprs_by_tag_fn(_.ctx, file, .Dot)) {
            if (!isReached(bound, e)) continue;
            let obj: ExprId = EXPR_NONE;
            switch (hir.exprs[@as(usize, @intCast(e))].kind) { .Dot d => obj = d.obj, else => { continue; } }
            if ((hir.exprFlags(e) & EXPR_FLAG_PRIVATE_NAME) == 0) continue;
            const is_on_super = switch (hir.exprs[@as(usize, @intCast(obj))].kind) { .Super => true, else => false };
            if (!is_on_super && _.isPrivateNameDeclared(file, e)) continue;
            const name_pos = hir.namePos(e);
            const at = _.span_of_token_fn(_.ctx, file, name_pos);
            if (is_on_super) {
                _.early_grammar_error_at_fn(_.ctx, at, 1034, []);
            } else if (!_.has_enclosing_private_class_fn(_.ctx, file, e)) {
                _.early_grammar_error_at_fn(_.ctx, at, 18016, []);
            } else {
                const args: [1]DiagArg = [DiagArg{ bytes: _.decl_name_at_fn(_.ctx, file, name_pos) }];
                _.early_grammar_error_at_fn(_.ctx, at, 1111, args[0..1]);
            }
        }
        _.check_private_names_fn(_.ctx, file);
        for (e of _.exprs_by_tag_fn(_.ctx, file, .PrivateIdentifier)) {
            if (!isReached(bound, e)) continue;
            if (!_.isPrivateNameDeclared(file, e) && _.has_enclosing_class_fn(_.ctx, file, e)) {
                const pos = hir.exprs[@as(usize, @intCast(e))].pos;
                const args: [1]DiagArg = [DiagArg{ bytes: _.decl_name_at_fn(_.ctx, file, pos) }];
                _.early_grammar_error_at_fn(_.ctx, SpanLoc{ file: file, start: pos, end: 0 }, 1111, args[0..1]);
            }
        }
    }

    fn isPrivateNameDeclared(file: FileId, e: ExprId): bool {
        return _.bound_fn(_.ctx, file).hasPrivateClass(e);
    }

    fn checkDeleteEarlyErrors(*_, file: FileId) {
        const hir = _.hir_fn(_.ctx, file);
        const bound = _.bound_fn(_.ctx, file);
        if ((hir.rare_syntax & RARE_DELETES_A_NAME) == 0) return;
        for (e of _.exprs_by_tag_fn(_.ctx, file, .Unary)) {
            if (!isReached(bound, e)) continue;
            let operand: ExprId = EXPR_NONE;
            switch (hir.exprs[@as(usize, @intCast(e))].kind) {
                .Unary u => { if (u.op == .Delete) operand = u.operand else continue; },
                else => { continue; },
            }
            const target = hir.skipTypeAssertions(operand);
            const is_ident = switch (hir.exprs[@as(usize, @intCast(target))].kind) { .Ident => true, else => false };
            if (isPrivateAccess(hir, target)) {
                _.early_error_at_fn(_.ctx, _.span_of_expr_fn(_.ctx, file, target), 18011, []);
            } else if (is_ident
                && (target != operand || isParenthesized(hir, operand))
                && _.is_strict_mode_fn(_.ctx, file, hir.nodeOf(e))
                && !_.names_member_of_container_fn(_.ctx, file, target))
            {
                const pos = hir.exprs[@as(usize, @intCast(target))].pos;
                _.early_error_at_fn(_.ctx, SpanLoc{ file: file, start: pos, end: 0 }, 1102, []);
            }
        }
    }

    fn checkObjectLiteralEarlyErrors(*_, file: FileId) {
        const hir = _.hir_fn(_.ctx, file);
        const bound = _.bound_fn(_.ctx, file);
        if (!mayHaveObjectLiteralEarlyErrors(hir)) return;
        for (e of _.exprs_by_tag_fn(_.ctx, file, .Object)) {
            if (!isReached(bound, e)) continue;
            switch (hir.exprs[@as(usize, @intCast(e))].kind) {
                .Object props => _.check_object_literal_fn(_.ctx, file, e, props, false),
                else => {},
            }
        }
    }

    fn checkMixedNullishOperators(*_, file: FileId, e: ExprId, left: ExprId, right: ExprId) {
        const hir = _.hir_fn(_.ctx, file);
        const bound = _.bound_fn(_.ctx, file);
        if (op := logicalOperator(hir, left)) {
            if (!isParenthesized(hir, left)) _.reportMixedOperators(file, left, op, .Nullish);
        }
        if (op := logicalOperator(hir, right)) {
            if (!isParenthesized(hir, right)) _.reportMixedOperators(file, right, .Nullish, op);
        }
        switch (bound.parentOfExpr(e)) {
            .Expr outer => {
                if (!isParenthesized(hir, e)) {
                    if (op := logicalOperator(hir, outer)) _.reportMixedOperators(file, e, .Nullish, op);
                }
            },
            else => {},
        }
    }

    fn reportMixedOperators(*_, file: FileId, operand: ExprId, first: BinOp, second: BinOp) {
        const at = SpanLoc{ file: file, start: _.start_of_fn(_.ctx, file, operand), end: _.end_of_expr_fn(_.ctx, file, operand) };
        const args: [2]DiagArg = [DiagArg{ bytes: operatorText(first) }, DiagArg{ bytes: operatorText(second) }];
        _.early_grammar_error_at_fn(_.ctx, at, 5076, args[0..2]);
    }

    fn checkImportCallEarlyErrors(*_, file: FileId, e: ExprId) {
        const hir = _.hir_fn(_.ctx, file);
        let args_range = IdRange{};
        switch (hir.exprs[@as(usize, @intCast(e))].kind) {
            .ImportCall a => args_range = a,
            else => { return; },
        }
        if (isOperandOfNew(hir, e)) {
            _.early_grammar_error_at_fn(_.ctx, SpanLoc{ file: file, start: hir.exprs[@as(usize, @intCast(e))].pos, end: 0 }, 1109, []);
        }
        const start: usize = @intCast(args_range.start);
        const len: usize = @intCast(args_range.len);
        const is_missing = len == 0 || switch (hir.exprs[@as(usize, @intCast(hir.id_pool[start]))].kind) {
            .Missing => true,
            else => false,
        };
        if (len > 2 || is_missing) {
            _.early_grammar_error_on_node_fn(_.ctx, file, e, 1450, []);
            return;
        }
        let i: usize = 0;
        while (i < len) : (i += 1) {
            const arg_id = hir.id_pool[start + i];
            const is_spread = switch (hir.exprs[@as(usize, @intCast(arg_id))].kind) { .Spread => true, else => false };
            if (is_spread) {
                const at = SpanLoc{ file: file, start: hir.exprs[@as(usize, @intCast(arg_id))].pos, end: _.end_of_expr_fn(_.ctx, file, arg_id) };
                _.early_grammar_error_at_fn(_.ctx, at, 1325, []);
                return;
            }
        }
    }

    fn checkJsxAttributeEarlyErrors(*_, file: FileId, j: JsxId) {
        const hir = _.hir_fn(_.ctx, file);
        const attrs = hir.jsx_nodes[@as(usize, @intCast(j))].attrs;
        const start: usize = @intCast(attrs.start);
        const end = start + @as(usize, @intCast(attrs.len));
        let i = start;
        while (i < end) : (i += 1) {
            const attr = hir.props[i];
            if (attr.kind != .Spread && attr.value != EXPR_NONE) {
                const is_missing = switch (hir.exprs[@as(usize, @intCast(attr.value))].kind) {
                    .Missing => true,
                    else => false,
                };
                if (is_missing) {
                    const at = SpanLoc{ file: file, start: hir.exprs[@as(usize, @intCast(attr.value))].pos, end: attr.end };
                    _.early_grammar_error_at_fn(_.ctx, at, 17000, []);
                }
            }
        }
    }

    fn checkDecoratorEarlyErrors(*_, file: FileId) {
        const hir = _.hir_fn(_.ctx, file);
        const bound = _.bound_fn(_.ctx, file);
        if (hir.legacy_decorators || hir.has_parse_diagnostics) return;
        for (entry of hir.decorators) {
            const decorator = entry.expr;
            if (isReached(bound, decorator) && !isParenthesized(hir, decorator)) {
                if (invalid := _.invalid_decorator_syntax_fn(_.ctx, file, decorator)) {
                    const w = _.decorator_pos_fn(_.ctx, file, decorator);
                    _.early_error_with_related_fn(_.ctx, SpanLoc{ file: file, start: w.start, end: w.end }, 1497,
                        SpanLoc{ file: file, start: invalid.from_pos, end: invalid.to_pos }, 1498);
                }
            }
        }
    }
}
