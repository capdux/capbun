// Source: bun-v1.5.0 src/aot/load/copied_factories/copier.rs | Eco: decouple

pub type Atom = u32;
pub type ExprId = u32;
pub type CallId = u32;
pub type CaseId = u32;
pub type ClassId = u32;
pub type FnId = u32;
pub type MemberId = u32;
pub type ParamId = u32;
pub type PatId = u32;
pub type PropId = u32;
pub type StmtId = u32;
pub type TypeNodeId = u32;
pub type VarDeclId = u32;

pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const ATOM_NONE: Atom = 0;
pub const U32_MAX: u32 = 0xFFFF_FFFF;
pub const INCOMPLETE_TEMPLATE: u32 = 0xFFFF_FFFE;
pub const FAR: u8 = 1;
pub const FAR_IN_BRACKETS: u8 = 2;
pub const EXPR_FLAG_PARENTHESIZED: u32 = 1 << 0;
pub const EXPR_FLAG_PASSED_LITERAL: u32 = 1 << 1;
pub const FLAG_EXPORT: u32 = 1 << 0;
pub const FLAG_DEFAULT: u32 = 1 << 1;
pub const FLAG_AMBIENT: u32 = 1 << 2;
pub const FLAG_ABSTRACT: u32 = 1 << 3;

pub err CopyError { NotCopied, OutOfMemory }

pub struct StackCheck {
    max_depth: u32 = 512,
    depth: u32 = 0,
    fn is_safe_to_recurse(): bool { return _.depth < _.max_depth; }
}

pub struct TextRange { pos: u32 = 0, end: u32 = 0 }
pub struct IdList { start: u32 = 0, len: u32 = 0 }
pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub struct Branches { yes: ExprId, no: ExprId }
pub struct ParenEntry { expr: ExprId, start: u32, end: u32 }
pub struct FarNameEntry { expr: ExprId, pos: u32 }
pub struct BodyStartEntry { func: FnId, start: u32 }
pub struct TemplatePart { raw: Atom, cooked: Atom }
pub struct TemplatePartStart { expr: ExprId, first: u32 }
pub struct DotData { obj: ExprId, name: Atom, chain: u8, name_before_end: u8 }
pub struct IndexData { obj: ExprId, index: ExprId, chain: u8 }
pub struct UnaryData { op: u8, operand: ExprId }
pub struct BinaryData { op: u8, left: ExprId, right: ExprId }
pub struct AssignData { op: u8, target: ExprId, value: ExprId }
pub struct CondData { test_expr: ExprId, branches: u32 }
pub struct YieldData { value: ExprId, star: bool }
pub struct RegexData { pattern: Atom, flags: Atom }

pub union(enum) ExprKind {
    Missing: void, Ident: Atom, PrivateIdentifier: Atom, This: void, Super: void,
    Null: void, True: void, False: void, Number: u32, String: Atom, BigInt: Atom,
    Regex: RegexData, NewTarget: u32, Template: IdList, Array: IdList, Object: IdSpan,
    Fn: FnId, Class: ClassId, Dot: DotData, Index: IndexData, Call: CallId, New: CallId,
    Unary: UnaryData, Binary: BinaryData, Assign: AssignData, Cond: CondData,
    Spread: ExprId, Await: ExprId, Yield: YieldData, As: ExprId, Satisfies: ExprId,
    AsConst: ExprId, NonNull: ExprId, Instantiation: ExprId, TaggedTemplate: CallId,
    Jsx: u32, JsxText: Atom, ImportCall: ExprId, ImportMeta: void,
}

pub struct Expr { kind: ExprKind, pos: u32 = 0, end: u32 = 0 }
pub struct Call { callee: ExprId, args: IdList, type_args: IdList = IdList{}, close_pos: u32 = U32_MAX, chain: u8 = 0, is_pure: bool = false }
pub union(enum) PropKey { None: void, Name: Atom, Private: Atom, Computed: ExprId }
pub struct Prop { key: PropKey, value: ExprId = ID_NONE, pos: u32 = 0, start: u32 = 0, end: u32 = 0, postfix_token: u32 = 0, kind: u8 = 0 }
pub struct PatProp { key: PropKey, value: PatId, default_val: ExprId = ID_NONE, pos: u32 = 0, key_pos: u32 = 0, end: u32 = 0 }
pub struct PatElem { pat: PatId, default_val: ExprId = ID_NONE, start: u32 = 0, end: u32 = 0 }
pub union(enum) PatKind { Missing: void, Ident: Atom, Object: IdSpan, Array: IdSpan }
pub struct Pat { kind: PatKind, pos: u32 = 0, end: u32 = 0 }
pub struct VarDecl { pat: PatId, ty: TypeNodeId = ID_NONE, init_expr: ExprId = ID_NONE, loc: TextRange = TextRange{}, kind: u8 = 0 }
pub struct IfStmtData { test_expr: ExprId, yes: StmtId, no: StmtId }
pub struct ForStmtData { init_stmt: StmtId, test_expr: ExprId, update: ExprId, body: StmtId }
pub struct ForInData { left: StmtId, expr: ExprId, body: StmtId }
pub struct ForOfData { left: StmtId, expr: ExprId, body: StmtId, is_await: bool }
pub struct WhileData { test_expr: ExprId, body: StmtId }
pub struct SwitchData { expr: ExprId, cases: IdSpan }
pub struct TryData { block: StmtId, param: VarDeclId, handler: StmtId, finalizer: StmtId }
pub struct LabeledData { label: Atom, body: StmtId }
pub struct DirectiveData { expr: ExprId, raw: Atom }

pub union(enum) StmtKind {
    Empty: void, Debugger: void, Break: Atom, Continue: Atom, Interface: u32, TypeAlias: u32,
    Expr: ExprId, Var: IdSpan, Fn: FnId, Class: ClassId, Return: ExprId, If: IfStmtData,
    For: ForStmtData, ForIn: ForInData, ForOf: ForOfData, While: WhileData, DoWhile: WhileData,
    Block: IdList, Switch: SwitchData, Try: TryData, Throw: ExprId, Labeled: LabeledData,
    Directive: DirectiveData, Unsupported: void,
}

pub struct Stmt { kind: StmtKind, start: u32 = 0, loc: TextRange = TextRange{} }
pub struct Case { test_expr: ExprId, body: IdList, pos: u32 = 0, end: u32 = 0 }
pub struct Param { pat: PatId, ty: TypeNodeId = ID_NONE, default_val: ExprId = ID_NONE, flags: u32 = 0, pos: u32 = 0, loc: TextRange = TextRange{} }
pub enum FnKind: u8 { Arrow, Decl, Expr, Method, Other }
pub union(enum) FnBody { None: void, Block: IdList, Expr: ExprId }

pub struct Func {
    kind: FnKind = .Expr, flags: u32 = 0, name: Atom = ATOM_NONE, name_pos: u32 = 0,
    type_params: IdSpan = IdSpan{}, params: IdSpan = IdSpan{}, this_param: ParamId = ID_NONE,
    ret: TypeNodeId = ID_NONE, body: FnBody = .None, anchor: u32 = 0, start: u32 = 0,
    text_start: u32 = 0, strictness: u8 = 0,
}

pub enum MemberKind: u8 {
    Property, Method, Getter, Setter, Constructor, StaticBlock,
    CallSignature, ConstructSignature, IndexSignature,
}

pub struct Member {
    kind: MemberKind = .Property, flags: u32 = 0, key: PropKey = .None, ty: TypeNodeId = ID_NONE,
    init_expr: ExprId = ID_NONE, func: FnId = ID_NONE, name_pos: u32 = 0, start: u32 = 0,
    loc: TextRange = TextRange{}, modifiers: IdSpan = IdSpan{},
}

pub struct ClassNode {
    name: Atom = ATOM_NONE, name_pos: u32 = 0, flags: u32 = 0, type_params: IdSpan = IdSpan{},
    extends_expr: ExprId = ID_NONE, extends_args: IdList = IdList{}, other_extends: IdList = IdList{},
    implements: IdList = IdList{}, other_implements: IdList = IdList{}, members: IdSpan = IdSpan{},
    start: u32 = 0, text_start: u32 = 0, modifiers: IdSpan = IdSpan{},
}

fn has_body(func: Func): bool { return switch (func.body) { .None => false, else => true }; }

pub struct FileBuilder {
    allocator: std.mem.Allocator,
    exprs: std.array_list.Managed(Expr),
    expr_flags: std.array_list.Managed(u32),
    parens: std.array_list.Managed(ParenEntry),
    far_names: std.array_list.Managed(FarNameEntry),
    branches_pool: std.array_list.Managed(Branches),
    calls: std.array_list.Managed(Call),
    props: std.array_list.Managed(Prop),
    pats: std.array_list.Managed(Pat),
    pat_props: std.array_list.Managed(PatProp),
    pat_elems: std.array_list.Managed(PatElem),
    var_decls: std.array_list.Managed(VarDecl),
    stmts: std.array_list.Managed(Stmt),
    cases: std.array_list.Managed(Case),
    params: std.array_list.Managed(Param),
    fns: std.array_list.Managed(Func),
    classes: std.array_list.Managed(ClassNode),
    members: std.array_list.Managed(Member),
    id_pool: std.array_list.Managed(u32),
    template_parts: std.array_list.Managed(TemplatePart),
    template_part_starts: std.array_list.Managed(TemplatePartStart),
    body_starts: std.array_list.Managed(BodyStartEntry),

    static fn init(allocator: std.mem.Allocator): FileBuilder {
        return FileBuilder{
            allocator: allocator,
            exprs: std.array_list.Managed(Expr).init(allocator),
            expr_flags: std.array_list.Managed(u32).init(allocator),
            parens: std.array_list.Managed(ParenEntry).init(allocator),
            far_names: std.array_list.Managed(FarNameEntry).init(allocator),
            branches_pool: std.array_list.Managed(Branches).init(allocator),
            calls: std.array_list.Managed(Call).init(allocator),
            props: std.array_list.Managed(Prop).init(allocator),
            pats: std.array_list.Managed(Pat).init(allocator),
            pat_props: std.array_list.Managed(PatProp).init(allocator),
            pat_elems: std.array_list.Managed(PatElem).init(allocator),
            var_decls: std.array_list.Managed(VarDecl).init(allocator),
            stmts: std.array_list.Managed(Stmt).init(allocator),
            cases: std.array_list.Managed(Case).init(allocator),
            params: std.array_list.Managed(Param).init(allocator),
            fns: std.array_list.Managed(Func).init(allocator),
            classes: std.array_list.Managed(ClassNode).init(allocator),
            members: std.array_list.Managed(Member).init(allocator),
            id_pool: std.array_list.Managed(u32).init(allocator),
            template_parts: std.array_list.Managed(TemplatePart).init(allocator),
            template_part_starts: std.array_list.Managed(TemplatePartStart).init(allocator),
            body_starts: std.array_list.Managed(BodyStartEntry).init(allocator),
        };
    }

    ~init() {
        _.exprs.deinit(); _.expr_flags.deinit(); _.parens.deinit(); _.far_names.deinit();
        _.branches_pool.deinit(); _.calls.deinit(); _.props.deinit(); _.pats.deinit();
        _.pat_props.deinit(); _.pat_elems.deinit(); _.var_decls.deinit(); _.stmts.deinit();
        _.cases.deinit(); _.params.deinit(); _.fns.deinit(); _.classes.deinit();
        _.members.deinit(); _.id_pool.deinit(); _.template_parts.deinit();
        _.template_part_starts.deinit(); _.body_starts.deinit();
    }

    fn get_expr_flags(id: ExprId): u32 { return if (id < _.expr_flags.items.len) _.expr_flags.items[id] else 0; }

    fn add_expr(*_, kind: ExprKind, pos: u32, end: u32): ExprId! {
        const id = u32(_.exprs.items.len);
        _.exprs.append(Expr{ kind: kind, pos: pos, end: end })?;
        _.expr_flags.append(0)?;
        return id;
    }

    fn add_id_list(*_, items: []const u32): IdList! {
        const start = u32(_.id_pool.items.len);
        _.id_pool.appendSlice(items)?;
        return IdList{ start: start, len: u32(items.len) };
    }

    fn ids_slice(list: IdList): []const u32 {
        const s = usize(list.start);
        const e = s + usize(list.len);
        return if (e <= _.id_pool.items.len) _.id_pool.items[s..e] else [];
    }

    fn name_pos(expr: ExprId): u32 {
        for (entry of _.far_names.items) { if (entry.expr == expr) return entry.pos; }
        return 0;
    }

    fn store_branches(*_, b: Branches): u32! { const i = u32(_.branches_pool.items.len); _.branches_pool.append(b)?; return i; }
    fn add_call(*_, c: Call): CallId! { const i = u32(_.calls.items.len); _.calls.append(c)?; return i; }
    fn add_props(*_, items: []const Prop): IdSpan! { const s = u32(_.props.items.len); _.props.appendSlice(items)?; return IdSpan{ start: s, len: u32(items.len) }; }
    fn add_pat(*_, kind: PatKind, pos: u32, end: u32): PatId! { const i = u32(_.pats.items.len); _.pats.append(Pat{ kind: kind, pos: pos, end: end })?; return i; }
    fn add_pat_props(*_, items: []const PatProp): IdSpan! { const s = u32(_.pat_props.items.len); _.pat_props.appendSlice(items)?; return IdSpan{ start: s, len: u32(items.len) }; }
    fn add_pat_elems(*_, items: []const PatElem): IdSpan! { const s = u32(_.pat_elems.items.len); _.pat_elems.appendSlice(items)?; return IdSpan{ start: s, len: u32(items.len) }; }
    fn add_var_decl(*_, d: VarDecl): VarDeclId! { const i = u32(_.var_decls.items.len); _.var_decls.append(d)?; return i; }
    fn add_var_decls(*_, items: []const VarDecl): IdSpan! { const s = u32(_.var_decls.items.len); _.var_decls.appendSlice(items)?; return IdSpan{ start: s, len: u32(items.len) }; }
    fn add_stmt_node(*_, s: Stmt): StmtId! { const i = u32(_.stmts.items.len); _.stmts.append(s)?; return i; }
    fn add_cases(*_, items: []const Case): IdSpan! { const s = u32(_.cases.items.len); _.cases.appendSlice(items)?; return IdSpan{ start: s, len: u32(items.len) }; }
    fn add_params(*_, items: []const Param): IdSpan! { const s = u32(_.params.items.len); _.params.appendSlice(items)?; return IdSpan{ start: s, len: u32(items.len) }; }
    fn add_fn(*_, f: Func): FnId! { const i = u32(_.fns.items.len); _.fns.append(f)?; return i; }
    fn add_members(*_, items: []const Member): IdSpan! { const s = u32(_.members.items.len); _.members.appendSlice(items)?; return IdSpan{ start: s, len: u32(items.len) }; }
    fn add_class(*_, c: ClassNode): ClassId! { const i = u32(_.classes.items.len); _.classes.append(c)?; return i; }
}

pub ref struct FunctionCopier {
    file: *FileBuilder,
    distance: u32,
    literals: *std.AutoHashMap(ExprId, ExprId),
    stack: *StackCheck,

    fn moved(position: u32): u32 { return position + _.distance; }
    fn moved_if_recorded(position: u32): u32 { return if (position == 0 || position == U32_MAX) position else position + _.distance; }
    fn moved_range(range: TextRange): TextRange { return TextRange{ pos: _.moved(range.pos), end: _.moved_if_recorded(range.end) }; }

    fn push(*_, written: ExprId, kind: ExprKind): ExprId!CopyError {
        const w = _.file.exprs.items[written];
        const flags = _.file.get_expr_flags(written);
        const copy = _.file.add_expr(kind, _.moved(w.pos), _.moved(w.end)) catch return CopyError.OutOfMemory;
        _.file.expr_flags.items[copy] = flags;
        if ((flags & EXPR_FLAG_PARENTHESIZED) != 0) {
            let first: usize = 0;
            while (first < _.file.parens.items.len && _.file.parens.items[first].expr < written) first += 1;
            let count: usize = 0;
            while (first + count < _.file.parens.items.len && _.file.parens.items[first + count].expr == written) count += 1;
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const e = _.file.parens.items[first + i];
                _.file.parens.append(ParenEntry{ expr: copy, start: _.moved(e.start), end: _.moved(e.end) }) catch return CopyError.OutOfMemory;
            }
        }
        return copy;
    }

    fn expressions(*_, list: IdList): std.array_list.Managed(ExprId)!CopyError {
        const alloc = _.file.allocator;
        let written = std.array_list.Managed(ExprId).init(alloc);
        defer written.deinit();
        written.appendSlice(_.file.ids_slice(list)) catch return CopyError.OutOfMemory;
        let copies = std.array_list.Managed(ExprId).init(alloc);
        errdefer copies.deinit();
        for (expr of written.items) {
            const c = _.expression(expr)?;
            copies.append(c) catch return CopyError.OutOfMemory;
        }
        return copies;
    }

    fn expression_list(*_, list: IdList): IdList!CopyError {
        let copies = _.expressions(list)?;
        defer copies.deinit();
        return _.file.add_id_list(copies.items) catch return CopyError.OutOfMemory;
    }

    fn expression_or_none(*_, written: ExprId): ExprId!CopyError {
        return if (written == ID_NONE) ID_NONE else _.expression(written)?;
    }

    fn literal(*_, written: ExprId, lit: ExprId): ExprId!CopyError {
        let kind = _.file.exprs.items[lit].kind;
        switch (kind) {
            .Unary u => {
                const w = _.file.exprs.items[written];
                const op_kind = _.file.exprs.items[u.operand].kind;
                const operand = _.file.add_expr(op_kind, _.moved(w.pos), _.moved(w.end)) catch return CopyError.OutOfMemory;
                kind = ExprKind{ Unary: UnaryData{ op: u.op, operand: operand } };
            }
            else => {},
        }
        const copy = _.push(written, kind)?;
        _.file.expr_flags.items[copy] |= EXPR_FLAG_PASSED_LITERAL;
        return copy;
    }

    fn expression(*_, written: ExprId): ExprId!CopyError {
        if (!_.stack.is_safe_to_recurse()) return CopyError.NotCopied;
        _.stack.depth += 1;
        defer _.stack.depth -= 1;
        if (lit := _.literals.get(written)) return _.literal(written, lit);
        const orig_kind = _.file.exprs.items[written].kind;
        let kind: ExprKind = .Missing;
        switch (orig_kind) {
            .Missing, .Ident, .PrivateIdentifier, .This, .Super, .Null, .True, .False,
            .Number, .String, .BigInt, .Regex, .NewTarget => { kind = orig_kind; }
            .Template exprs => return _.template(written, exprs),
            .Array list => { kind = ExprKind{ Array: _.expression_list(list)? }; }
            .Object props => { kind = ExprKind{ Object: _.properties(props)? }; }
            .Fn f => { kind = ExprKind{ Fn: _.function(f)? }; }
            .Class c => { kind = ExprKind{ Class: _.copy_class(c)? }; }
            .Dot d => {
                const obj = _.expression(d.obj)?;
                if (d.name_before_end == FAR_IN_BRACKETS) * = _.expression(written - 1)?;
                if (d.name_before_end == FAR || d.name_before_end == FAR_IN_BRACKETS) {
                    const npos = _.moved(_.file.name_pos(written));
                    const next = u32(_.file.exprs.items.len);
                    _.file.far_names.append(FarNameEntry{ expr: next, pos: npos }) catch return CopyError.OutOfMemory;
                }
                kind = ExprKind{ Dot: DotData{ obj: obj, name: d.name, chain: d.chain, name_before_end: d.name_before_end } };
            }
            .Index ix => {
                kind = ExprKind{ Index: IndexData{ obj: _.expression(ix.obj)?, index: _.expression(ix.index)?, chain: ix.chain } };
            }
            .Call c => { kind = ExprKind{ Call: _.call(c)? }; }
            .New c => { kind = ExprKind{ New: _.call(c)? }; }
            .Unary u => { kind = ExprKind{ Unary: UnaryData{ op: u.op, operand: _.expression(u.operand)? } }; }
            .Binary b => { kind = ExprKind{ Binary: BinaryData{ op: b.op, left: _.expression(b.left)?, right: _.expression(b.right)? } }; }
            .Assign a => { kind = ExprKind{ Assign: AssignData{ op: a.op, target: _.expression(a.target)?, value: _.expression(a.value)? } }; }
            .Cond c => {
                const br = _.file.branches_pool.items[c.branches];
                const test_expr = _.expression(c.test_expr)?;
                const yes = _.expression(br.yes)?;
                const no = _.expression(br.no)?;
                const branches = _.file.store_branches(Branches{ yes: yes, no: no }) catch return CopyError.OutOfMemory;
                kind = ExprKind{ Cond: CondData{ test_expr: test_expr, branches: branches } };
            }
            .Spread op => { kind = ExprKind{ Spread: _.expression(op)? }; }
            .Await op => { kind = ExprKind{ Await: _.expression(op)? }; }
            .Yield y => { kind = ExprKind{ Yield: YieldData{ value: _.expression_or_none(y.value)?, star: y.star } }; }
            .As expr => return _.expression(expr),
            .Satisfies expr => return _.expression(expr),
            .AsConst expr => return _.expression(expr),
            .NonNull expr => return _.expression(expr),
            .Instantiation expr => return _.expression(expr),
            .TaggedTemplate, .Jsx, .JsxText, .ImportCall, .ImportMeta => return CopyError.NotCopied,
        }
        return _.push(written, kind);
    }

    fn template(*_, written: ExprId, exprs: IdList): ExprId!CopyError {
        const texts_list = IdList{ start: exprs.start + exprs.len, len: exprs.len + 1 };
        let texts = std.array_list.Managed(u32).init(_.file.allocator);
        defer texts.deinit();
        texts.appendSlice(_.file.ids_slice(texts_list)) catch return CopyError.OutOfMemory;
        let copies = _.expressions(exprs)?;
        defer copies.deinit();
        const new_exprs = _.file.add_id_list(copies.items) catch return CopyError.OutOfMemory;
        * = _.file.add_id_list(texts.items) catch return CopyError.OutOfMemory;
        return _.push(written, ExprKind{ Template: new_exprs });
    }

    fn call(*_, written: CallId): CallId!CopyError {
        const w = _.file.calls.items[written];
        const callee = _.expression(w.callee)?;
        const args = _.expression_list(w.args)?;
        const close_pos = if (w.close_pos == U32_MAX || w.close_pos == INCOMPLETE_TEMPLATE) w.close_pos else _.moved(w.close_pos);
        return _.file.add_call(Call{
            callee: callee, args: args, type_args: IdList{}, close_pos: close_pos, chain: w.chain, is_pure: w.is_pure,
        }) catch return CopyError.OutOfMemory;
    }

    fn key(*_, k: PropKey): PropKey!CopyError {
        return switch (k) { .Computed expr => PropKey{ Computed: _.expression(expr)? }, else => k };
    }

    fn properties(*_, props: IdSpan): IdSpan!CopyError {
        let copies = std.array_list.Managed(Prop).init(_.file.allocator);
        defer copies.deinit();
        let i: u32 = 0;
        while (i < props.len) : (i += 1) {
            const w = _.file.props.items[props.start + i];
            copies.append(Prop{
                key: _.key(w.key)?, value: _.expression_or_none(w.value)?, pos: _.moved(w.pos),
                start: _.moved(w.start), end: _.moved_if_recorded(w.end),
                postfix_token: _.moved_if_recorded(w.postfix_token), kind: w.kind,
            }) catch return CopyError.OutOfMemory;
        }
        return _.file.add_props(copies.items) catch return CopyError.OutOfMemory;
    }

    fn pattern(*_, written: PatId): PatId!CopyError {
        if (!_.stack.is_safe_to_recurse()) return CopyError.NotCopied;
        _.stack.depth += 1;
        defer _.stack.depth -= 1;
        const w = _.file.pats.items[written];
        let kind: PatKind = .Missing;
        switch (w.kind) {
            .Missing, .Ident => { kind = w.kind; }
            .Object props => {
                let copies = std.array_list.Managed(PatProp).init(_.file.allocator);
                defer copies.deinit();
                let i: u32 = 0;
                while (i < props.len) : (i += 1) {
                    const p = _.file.pat_props.items[props.start + i];
                    copies.append(PatProp{
                        key: _.key(p.key)?, value: _.pattern(p.value)?, default_val: _.expression_or_none(p.default_val)?,
                        pos: _.moved(p.pos), key_pos: _.moved(p.key_pos), end: _.moved(p.end),
                    }) catch return CopyError.OutOfMemory;
                }
                kind = PatKind{ Object: _.file.add_pat_props(copies.items) catch return CopyError.OutOfMemory };
            }
            .Array elems => {
                let copies = std.array_list.Managed(PatElem).init(_.file.allocator);
                defer copies.deinit();
                let i: u32 = 0;
                while (i < elems.len) : (i += 1) {
                    const e = _.file.pat_elems.items[elems.start + i];
                    copies.append(PatElem{
                        pat: _.pattern(e.pat)?, default_val: _.expression_or_none(e.default_val)?,
                        start: _.moved(e.start), end: _.moved(e.end),
                    }) catch return CopyError.OutOfMemory;
                }
                kind = PatKind{ Array: _.file.add_pat_elems(copies.items) catch return CopyError.OutOfMemory };
            }
        }
        return _.file.add_pat(kind, _.moved(w.pos), _.moved(w.end)) catch return CopyError.OutOfMemory;
    }

    fn declaration(*_, written: VarDeclId): VarDecl!CopyError {
        const w = _.file.var_decls.items[written];
        return VarDecl{
            pat: _.pattern(w.pat)?, ty: ID_NONE, init_expr: _.expression_or_none(w.init_expr)?,
            loc: _.moved_range(w.loc), kind: w.kind,
        };
    }

    fn statements(*_, list: IdList): IdList!CopyError {
        let written = std.array_list.Managed(StmtId).init(_.file.allocator);
        defer written.deinit();
        written.appendSlice(_.file.ids_slice(list)) catch return CopyError.OutOfMemory;
        let copies = std.array_list.Managed(StmtId).init(_.file.allocator);
        defer copies.deinit();
        for (stmt of written.items) {
            const c = _.statement(stmt)?;
            copies.append(c) catch return CopyError.OutOfMemory;
        }
        return _.file.add_id_list(copies.items) catch return CopyError.OutOfMemory;
    }

    fn statement_or_none(*_, written: StmtId): StmtId!CopyError {
        return if (written == ID_NONE) ID_NONE else _.statement(written)?;
    }

    fn statement(*_, written: StmtId): StmtId!CopyError {
        if (!_.stack.is_safe_to_recurse()) return CopyError.NotCopied;
        _.stack.depth += 1;
        defer _.stack.depth -= 1;
        const w = _.file.stmts.items[written];
        let kind: StmtKind = .Empty;
        switch (w.kind) {
            .Empty, .Debugger, .Break, .Continue => { kind = w.kind; }
            .Interface, .TypeAlias => { kind = .Empty; }
            .Expr expr => { kind = StmtKind{ Expr: _.expression(expr)? }; }
            .Var decls => {
                let copies = std.array_list.Managed(VarDecl).init(_.file.allocator);
                defer copies.deinit();
                let i: u32 = 0;
                while (i < decls.len) : (i += 1) {
                    const d = _.declaration(decls.start + i)?;
                    copies.append(d) catch return CopyError.OutOfMemory;
                }
                kind = StmtKind{ Var: _.file.add_var_decls(copies.items) catch return CopyError.OutOfMemory };
            }
            .Fn f => { kind = if (!has_body(_.file.fns.items[f])) .Empty else StmtKind{ Fn: _.function(f)? }; }
            .Class c => { kind = StmtKind{ Class: _.copy_class(c)? }; }
            .Return val => { kind = StmtKind{ Return: _.expression_or_none(val)? }; }
            .If info => {
                kind = StmtKind{ If: IfStmtData{ test_expr: _.expression(info.test_expr)?, yes: _.statement(info.yes)?, no: _.statement_or_none(info.no)? } };
            }
            .For info => {
                kind = StmtKind{ For: ForStmtData{ init_stmt: _.statement_or_none(info.init_stmt)?, test_expr: _.expression_or_none(info.test_expr)?, update: _.expression_or_none(info.update)?, body: _.statement(info.body)? } };
            }
            .ForIn info => {
                kind = StmtKind{ ForIn: ForInData{ left: _.statement(info.left)?, expr: _.expression(info.expr)?, body: _.statement(info.body)? } };
            }
            .ForOf info => {
                kind = StmtKind{ ForOf: ForOfData{ left: _.statement(info.left)?, expr: _.expression(info.expr)?, body: _.statement(info.body)?, is_await: info.is_await } };
            }
            .While info => { kind = StmtKind{ While: WhileData{ test_expr: _.expression(info.test_expr)?, body: _.statement(info.body)? } }; }
            .DoWhile info => { kind = StmtKind{ DoWhile: WhileData{ test_expr: _.expression(info.test_expr)?, body: _.statement(info.body)? } }; }
            .Block list => { kind = StmtKind{ Block: _.statements(list)? }; }
            .Switch info => { kind = StmtKind{ Switch: SwitchData{ expr: _.expression(info.expr)?, cases: _.copy_cases(info.cases)? } }; }
            .Try info => {
                const block = _.statement(info.block)?;
                let param: VarDeclId = ID_NONE;
                if (info.param != ID_NONE) {
                    const c = _.declaration(info.param)?;
                    param = _.file.add_var_decl(c) catch return CopyError.OutOfMemory;
                }
                kind = StmtKind{ Try: TryData{ block: block, param: param, handler: _.statement_or_none(info.handler)?, finalizer: _.statement_or_none(info.finalizer)? } };
            }
            .Throw val => { kind = StmtKind{ Throw: _.expression(val)? }; }
            .Labeled info => { kind = StmtKind{ Labeled: LabeledData{ label: info.label, body: _.statement(info.body)? } }; }
            .Directive info => { kind = StmtKind{ Directive: DirectiveData{ expr: _.expression(info.expr)?, raw: info.raw } }; }
            .Unsupported => return CopyError.NotCopied,
        }
        return _.file.add_stmt_node(Stmt{ kind: kind, start: _.moved(w.start), loc: _.moved_range(w.loc) }) catch return CopyError.OutOfMemory;
    }

    fn copy_cases(*_, cases: IdSpan): IdSpan!CopyError {
        let copies = std.array_list.Managed(Case).init(_.file.allocator);
        defer copies.deinit();
        let i: u32 = 0;
        while (i < cases.len) : (i += 1) {
            const w = _.file.cases.items[cases.start + i];
            copies.append(Case{ test_expr: _.expression_or_none(w.test_expr)?, body: _.statements(w.body)?, pos: _.moved(w.pos), end: _.moved(w.end) }) catch return CopyError.OutOfMemory;
        }
        return _.file.add_cases(copies.items) catch return CopyError.OutOfMemory;
    }

    fn parameters(*_, params: IdSpan): IdSpan!CopyError {
        let copies = std.array_list.Managed(Param).init(_.file.allocator);
        defer copies.deinit();
        let i: u32 = 0;
        while (i < params.len) : (i += 1) {
            const w = _.file.params.items[params.start + i];
            copies.append(Param{
                pat: _.pattern(w.pat)?, ty: ID_NONE, default_val: _.expression_or_none(w.default_val)?,
                flags: w.flags, pos: _.moved(w.pos), loc: _.moved_range(w.loc),
            }) catch return CopyError.OutOfMemory;
        }
        return _.file.add_params(copies.items) catch return CopyError.OutOfMemory;
    }

    fn function(*_, written: FnId): FnId!CopyError {
        const f = _.file.fns.items[written];
        return _.function_as(written, f.kind, f.flags, f.name);
    }

    fn function_expression(*_, written: FnId): FnId!CopyError {
        const f = _.file.fns.items[written];
        const kind: FnKind = switch (f.kind) {
            .Arrow => .Arrow,
            .Decl, .Expr, .Method => .Expr,
            .Other => return CopyError.NotCopied,
        };
        return _.function_as(written, kind, f.flags & ~(FLAG_EXPORT | FLAG_DEFAULT), ATOM_NONE);
    }

    fn function_as(*_, func_id: FnId, kind: FnKind, flags: u32, name: Atom): FnId!CopyError {
        const w = _.file.fns.items[func_id];
        const params = _.parameters(w.params)?;
        let body: FnBody = .None;
        switch (w.body) {
            .None => { body = .None; }
            .Block list => { body = FnBody{ Block: _.statements(list)? }; }
            .Expr val => { body = FnBody{ Expr: _.expression(val)? }; }
        }
        const copy = _.file.add_fn(Func{
            kind: kind, flags: flags, name: name, name_pos: _.moved_if_recorded(w.name_pos),
            type_params: IdSpan{}, params: params, this_param: ID_NONE, ret: ID_NONE, body: body,
            anchor: _.moved(w.anchor), start: _.moved(w.start), text_start: _.moved(w.text_start), strictness: w.strictness,
        }) catch return CopyError.OutOfMemory;
        for (entry of _.file.body_starts.items) {
            if (entry.func == func_id) {
                _.file.body_starts.append(BodyStartEntry{ func: copy, start: _.moved(entry.start) }) catch return CopyError.OutOfMemory;
                break;
            }
        }
        return copy;
    }

    fn copy_class(*_, cls_id: ClassId): ClassId!CopyError {
        const w = _.file.classes.items[cls_id];
        const ext = _.expression_or_none(w.extends_expr)?;
        let members = std.array_list.Managed(Member).init(_.file.allocator);
        defer members.deinit();
        let i: u32 = 0;
        while (i < w.members.len) : (i += 1) {
            const mem_opt = _.copy_member(w.members.start + i)?;
            if (copy := mem_opt) members.append(copy) catch return CopyError.OutOfMemory;
        }
        const span = _.file.add_members(members.items) catch return CopyError.OutOfMemory;
        return _.file.add_class(ClassNode{
            name: w.name, name_pos: _.moved_if_recorded(w.name_pos), flags: w.flags,
            type_params: IdSpan{}, extends_expr: ext, members: span,
            start: _.moved(w.start), text_start: _.moved(w.text_start),
        }) catch return CopyError.OutOfMemory;
    }

    fn copy_member(*_, member_id: MemberId): (Member?)!CopyError {
        const w = _.file.members.items[member_id];
        const has_code = switch (w.kind) {
            .Property => (w.flags & (FLAG_AMBIENT | FLAG_ABSTRACT)) == 0,
            .Method, .Getter, .Setter, .Constructor, .StaticBlock => w.func != ID_NONE && has_body(_.file.fns.items[w.func]),
            .CallSignature, .ConstructSignature, .IndexSignature => false,
        };
        if (!has_code) return null;
        return Member{
            kind: w.kind, flags: w.flags, key: _.key(w.key)?, ty: ID_NONE,
            init_expr: _.expression_or_none(w.init_expr)?,
            func: if (w.func != ID_NONE) _.function(w.func)? else ID_NONE,
            name_pos: _.moved(w.name_pos), start: _.moved(w.start),
            loc: _.moved_range(w.loc), modifiers: IdSpan{},
        };
    }
}
