// Source: bun-v1.5.0 src/sema/standalone/questions.rs | Eco: standalone
//! What TypeScript's test harness asks the checker before the check, for `// @checkOrder: typesfirst` and `editorfirst`.
//!
//! No baseline has the answers. The check finds what was resolved and reported on the way to them, so they are computed
//! and printed in the same order, and dropped.

pub type FileId = u32; pub type ExprId = u32; pub type PropId = u32; pub type FnId = u32;
pub type ParamId = u32; pub type MapperId = u32; pub type TypeId = u32; pub type SigId = u32;
pub type Sym = u32; pub type Atom = u32; pub type ScopeId = u32; pub type Node = u32;
pub type TypeNodeId = u32; pub type Decl = u32; pub type SymbolRef = u32;

pub const NODE_NONE: Node = 0; pub const NODE_FILE: Node = 1;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const TYPE_UNRESOLVED: TypeId = 0; pub const TYPE_ANY: TypeId = 1;
pub const ATOM_INFINITY: Atom = 10; pub const ATOM_NAN: Atom = 11; pub const ATOM_UNDEFINED: Atom = 12;

pub const SYM_FLAG_VALUE: u32 = 1 << 0; pub const SYM_FLAG_EXPORT_VALUE: u32 = 1 << 1;
pub const SYM_FLAG_VARIABLE: u32 = 1 << 2; pub const SYM_FLAG_ALIAS: u32 = 1 << 3;
pub const SYM_FLAG_TYPE: u32 = 1 << 4; pub const SYM_FLAG_NAMESPACE: u32 = 1 << 5;
pub const SYM_FLAG_PROPERTY: u32 = 1 << 6; pub const SYM_FLAG_ACCESSOR: u32 = 1 << 7;
pub const SYM_FLAG_ENUM_MEMBER: u32 = 1 << 8; pub const SYM_FLAG_FUNCTION: u32 = 1 << 9;
pub const SYM_FLAG_METHOD: u32 = 1 << 10; pub const SYM_FLAG_CLASS: u32 = 1 << 11;
pub const SYM_FLAG_TYPE_PARAMETER: u32 = 1 << 12; pub const SYM_FLAG_TYPE_ALIAS: u32 = 1 << 13;
pub const SYM_FLAG_ALL: u32 = 0xFFFF_FFFF;

pub const CHECK_MODE_TYPE_ONLY: u32 = 1 << 0;
pub const PRINT_USE_ALIAS_OUTSIDE: u32 = 1 << 0;
pub const PRINT_IN_TYPE_ALIAS: u32 = 1 << 1;

pub struct VecBuf<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }

    fn push(*_, item: T) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = std.heap.page_allocator.alloc(T, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(T, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr; _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }

    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }

    fn reverseRange(*_, start: usize) {
        if (start >= _.len_val) return;
        let lo = start;
        let hi = _.len_val - 1;
        while (lo < hi) {
            unsafe { const tmp = _.ptr.?[lo]; _.ptr.?[lo] = _.ptr.?[hi]; _.ptr.?[hi] = tmp; }
            lo += 1; hi -= 1;
        }
    }

    fn clone(): VecBuf<T> { let out = VecBuf<T>{}; for (item of _.slice()) out.push(item); return move out; }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null; _.len_val = 0; _.cap_val = 0;
        }
    }
}

pub enum Stage: u8 { NotBegun, InProgress, Answered }
pub enum AskMode: u8 { TypesFirst, EditorFirst }

pub struct FileExprKey { file: FileId = 0, expr: ExprId = 0 }
pub struct FilePropKey { file: FileId = 0, prop: PropId = 0 }
pub struct FileFnKey { file: FileId = 0, func: FnId = 0 }
pub struct FileParamMapperKey { file: FileId = 0, param: ParamId = 0, mapper: MapperId = 0 }
pub struct FileDeclKey { file: FileId = 0, decl: Decl = 0 }

pub struct LiteralMemberEntry { key: FilePropKey = FilePropKey{}, ty: TypeId = TYPE_UNRESOLVED }
pub struct WithoutSigEntry { key: FileFnKey = FileFnKey{}, is_checked: bool = false }
pub struct InstParamEntry { key: FileParamMapperKey = FileParamMapperKey{}, resolved: bool = false }
pub struct VisibilityEntry { key: FileDeclKey = FileDeclKey{}, visible: bool = false }
pub struct FlowTypeEntry { key: FileExprKey = FileExprKey{}, ty: TypeId = TYPE_UNRESOLVED }
pub struct TypeOrderEntry { ty: TypeId = 0, order: u32 = 0 }

/// What the questions leave in a checker.
pub struct Questions {
    stage: Stage = .NotBegun,
    deferred_nodes: VecBuf<FileExprKey> = VecBuf<FileExprKey>{},
    literal_members: VecBuf<LiteralMemberEntry> = VecBuf<LiteralMemberEntry>{},
    without_signature: VecBuf<WithoutSigEntry> = VecBuf<WithoutSigEntry>{},
    instantiated_parameters: VecBuf<InstParamEntry> = VecBuf<InstParamEntry>{},
    visibility: VecBuf<VisibilityEntry> = VecBuf<VisibilityEntry>{},
    functions_around_call: VecBuf<FileFnKey> = VecBuf<FileFnKey>{},
    signature_help_request: u32 = 0,
    apparent_argument_count: usize? = null,
    skips_return_type_at: usize? = null,
    candidates: VecBuf<SigId> = VecBuf<SigId>{},

    fn haveBegun(): bool { return _.stage != .NotBegun; }
    fn areInProgress(): bool { return _.stage == .InProgress; }

    fn hasInstantiatedUnresolved(file: FileId, p: ParamId, mapper: MapperId): bool {
        for (entry of _.instantiated_parameters.slice()) {
            if (entry.key.file == file && entry.key.param == p && entry.key.mapper == mapper) return !entry.resolved;
        }
        return false;
    }

    fn isCheckedWithoutSignature(*_, file: FileId, func: FnId): bool {
        for (*entry of _.without_signature.sliceMut()) {
            if (entry.key.file == file && entry.key.func == func) { entry.is_checked = true; return true; }
        }
        return false;
    }

    fn lookupLiteralMember(file: FileId, prop: PropId): TypeId? {
        for (entry of _.literal_members.slice()) {
            if (entry.key.file == file && entry.key.prop == prop) return entry.ty;
        }
        return null;
    }

    fn insertLiteralMember(*_, file: FileId, prop: PropId, ty: TypeId) {
        for (*entry of _.literal_members.sliceMut()) {
            if (entry.key.file == file && entry.key.prop == prop) { entry.ty = ty; return; }
        }
        _.literal_members.push(LiteralMemberEntry{ key: FilePropKey{ file: file, prop: prop }, ty: ty });
    }

    fn insertInstParamIfAbsent(*_, file: FileId, p: ParamId, mapper: MapperId, resolved: bool) {
        for (entry of _.instantiated_parameters.slice()) {
            if (entry.key.file == file && entry.key.param == p && entry.key.mapper == mapper) return;
        }
        _.instantiated_parameters.push(InstParamEntry{
            key: FileParamMapperKey{ file: file, param: p, mapper: mapper }, resolved: resolved,
        });
    }

    fn removeWithoutSig(*_, file: FileId, func: FnId) {
        let write: usize = 0;
        let read: usize = 0;
        while (read < _.without_signature.len_val) : (read += 1) {
            const cur = unsafe { _.without_signature.ptr.?[read] };
            if (!(cur.key.file == file && cur.key.func == func && !cur.is_checked)) {
                unsafe { _.without_signature.ptr.?[write] = cur; }
                write += 1;
            }
        }
        _.without_signature.len_val = write;
    }

    fn containsFunctionAroundCall(file: FileId, func: FnId): bool {
        for (k of _.functions_around_call.slice()) {
            if (k.file == file && k.func == func) return true;
        }
        return false;
    }

    ~init() {
        _.deferred_nodes.~init(); _.literal_members.~init(); _.without_signature.~init();
        _.instantiated_parameters.~init(); _.visibility.~init();
        _.functions_around_call.~init(); _.candidates.~init();
    }
}

// ============================================================================
// Standalone HIR / Type / Checker Domain Types
// ============================================================================

pub enum FileKind: u8 { Source, Declaration, Json }
pub enum VarKind: u8 { Var, Let, Const }
pub enum MemberKind: u8 { Property, Method, Getter, Setter }
pub enum PropKind: u8 { Assignment, Method, Shorthand, Spread }
pub enum SignatureKind: u8 { Call, Construct }
pub enum AssignmentKind: u8 { None, Definite, Compound }
pub enum Ordering: i8 { Less = -1, Equal = 0, Greater = 1 }
pub enum ExprTag: u8 { Other, Ident, Call, New, Unary, BinaryInstanceof, Spread, Fn, Dot }

pub enum SyntaxKind: u8 {
    Unknown, SourceFile, Identifier, OmittedExpression,
    NumericLiteral, BigIntLiteral, StringLiteral, RegularExpressionLiteral, NoSubstitutionTemplateLiteral,
    TemplateExpression, TrueKeyword, FalseKeyword, NullKeyword,
    PrefixUnaryExpression, BinaryExpression, CallExpression, NewExpression,
    TaggedTemplateExpression, JsxSelfClosingElement, PropertyAccessExpression, ObjectLiteralExpression,
    AsExpression, TypeAssertionExpression, DeleteExpression,
    FunctionDeclaration, FunctionExpression, ArrowFunction, MethodDeclaration, MethodSignature,
    Constructor, GetAccessor, SetAccessor,
    ClassDeclaration, ClassExpression, InterfaceDeclaration, TypeAliasDeclaration, TypeParameter,
    EnumDeclaration, EnumMember, ModuleDeclaration, QualifiedName,
    VariableDeclaration, PropertyDeclaration,
    ExportAssignment, ExportSpecifier, ImportSpecifier, ImportClause, ImportEqualsDeclaration,
    TypeQuery, TypeRef,

    fn isFunctionLike(): bool {
        return _ == .FunctionDeclaration || _ == .FunctionExpression || _ == .ArrowFunction
            || _ == .MethodDeclaration || _ == .MethodSignature
            || _ == .Constructor || _ == .GetAccessor || _ == .SetAccessor;
    }
    fn isFunctionLikeDeclaration(): bool { return _.isFunctionLike(); }
    fn isClassLike(): bool { return _ == .ClassDeclaration || _ == .ClassExpression; }
    fn isTypeNode(): bool { return _ == .TypeQuery || _ == .TypeRef; }
}

pub union(enum) NodeData { None: void, Expr: ExprId, Prop: PropId, VarDecl: u32, Member: u32, EnumMember: u32 }
pub struct HirExpr { tag: ExprTag = .Other, ident: Atom = 0, operand: ExprId = EXPR_NONE, func: FnId = 0, args: []const ExprId = [], node: Node = NODE_NONE }
pub struct HirProp { kind: PropKind = .Assignment, value: ExprId = EXPR_NONE }
pub struct HirVarDecl { kind: VarKind = .Let, init_expr: ExprId = EXPR_NONE, has_type: bool = false }
pub struct HirMember { kind: MemberKind = .Property, init_expr: ExprId = EXPR_NONE, has_type: bool = false }
pub struct HirEnumMember { has_init: bool = false }
pub struct HirParam { pat: u32 = 0, has_type: bool = false, default_expr: ExprId = EXPR_NONE, node: Node = NODE_NONE }
pub struct HirFn { params: []const ParamId = [], has_type_params: bool = false, has_ret: bool = false, has_body: bool = true }

pub struct HirNode {
    kind: SyntaxKind = .Unknown, parent: Node = NODE_NONE, data: NodeData = NodeData{ None: {} },
    children: []const Node = [], name_node: Node = NODE_NONE, expr_node: Node = NODE_NONE,
    func: FnId = 0, start: u32 = 0, end: u32 = 0, text_atom: Atom = 0,
    is_decl_name: bool = false, is_expr_node: bool = false, in_jsdoc: bool = false, in_with: bool = false, part_of_type: bool = false,
}

pub struct HirFile {
    kind: FileKind = .Source, text: []const u8 = "", nodes: []const HirNode = [],
    exprs: []const HirExpr = [], props: []const HirProp = [], var_decls: []const HirVarDecl = [],
    members: []const HirMember = [], enum_members: []const HirEnumMember = [],
    params: []const HirParam = [], fns: []const HirFn = [],

    fn kindOf(n: Node): SyntaxKind { return if (@as(usize, n) < _.nodes.len) _.nodes[n].kind else .Unknown; }
    fn parentOf(n: Node): Node { return if (@as(usize, n) < _.nodes.len) _.nodes[n].parent else NODE_NONE; }
    fn dataOf(n: Node): NodeData { return if (@as(usize, n) < _.nodes.len) _.nodes[n].data else NodeData{ None: {} }; }
    fn childrenOf(n: Node): []const Node { return if (@as(usize, n) < _.nodes.len) _.nodes[n].children else []; }
    fn nameOf(n: Node): Node { return if (@as(usize, n) < _.nodes.len) _.nodes[n].name_node else NODE_NONE; }
    fn expressionOf(n: Node): Node { return if (@as(usize, n) < _.nodes.len) _.nodes[n].expr_node else NODE_NONE; }
    fn functionOf(n: Node): FnId { return if (@as(usize, n) < _.nodes.len) _.nodes[n].func else 0; }
    fn startOf(n: Node): u32 { return if (@as(usize, n) < _.nodes.len) _.nodes[n].start else 0; }
    fn textAtomOf(n: Node): Atom { return if (@as(usize, n) < _.nodes.len) _.nodes[n].text_atom else 0; }
    fn isDeclarationName(n: Node): bool { return @as(usize, n) < _.nodes.len && _.nodes[n].is_decl_name; }
    fn isExpressionNode(n: Node): bool { return @as(usize, n) < _.nodes.len && _.nodes[n].is_expr_node; }
    fn isInJsdoc(n: Node): bool { return @as(usize, n) < _.nodes.len && _.nodes[n].in_jsdoc; }
    fn isInWith(n: Node): bool { return @as(usize, n) < _.nodes.len && _.nodes[n].in_with; }
    fn isPartOfTypeNode(n: Node): bool { return @as(usize, n) < _.nodes.len && _.nodes[n].part_of_type; }
    fn nodeOfExpr(e: ExprId): Node { return if (@as(usize, e) < _.exprs.len) _.exprs[e].node else NODE_NONE; }

    fn findAncestorFuncLike(n: Node): Node {
        let cur = n;
        while (cur != NODE_NONE) { if (_.kindOf(cur).isFunctionLikeDeclaration()) return cur; cur = _.parentOf(cur); }
        return NODE_NONE;
    }

    fn findAncestorTypeNode(n: Node): Node {
        let cur = n;
        while (cur != NODE_NONE) { if (_.kindOf(cur).isTypeNode()) return cur; cur = _.parentOf(cur); }
        return NODE_NONE;
    }
}

pub struct NodeRef { file: FileId = 0, node: Node = NODE_NONE }
pub struct Enclosing { file: FileId = 0, scope: ScopeId = 0, node: Node = NODE_NONE }
pub struct ResolvedCall { sig: SigId? = null, ret: TypeId = TYPE_UNRESOLVED }
pub struct CallState { candidates: []const SigId = [] }
pub struct DiagnosticEntry { file: FileId = 0, start: u32 = 0, end: u32 = 0, code: u32 = 0, by_another_node: bool = false }
pub struct UnresolvedIdent { file: FileId = 0, expr: ExprId = EXPR_NONE, name: Atom = 0 }
pub struct ProgramOptions { emits_first: bool = false, emits_declarations: bool = false, no_emit: bool = false }
pub struct SynthShape { mapper: MapperId = 0, has_instantiation_expr: bool = false }
pub struct IndexedAccessData { obj: TypeId = 0, index: TypeId = 0 }
pub union(enum) TypeData { Primitive: void, TypeParam: u32, Anon: MapperId, Synth: SynthShape, IndexedAccess: IndexedAccessData }
pub struct SavedCallEntry { key: FileExprKey = FileExprKey{}, sig: SigId? = null, ret: TypeId? = null, diag_count: u32 = 0 }
pub struct SavedFnEntry { key: FileFnKey = FileFnKey{}, had_context: bool = false, ret: TypeId? = null }
pub union(enum) VisitedKind { Expression: ExprId, AccessName: ExprId, JsxIntrinsicTagName: ExprId, MemberName: u32, Other: void }
pub struct IndexSigFound { of_type: TypeId = 0, readonly: bool = false, value_type: TypeId = 0 }
pub union(enum) FoundSymbol { Direct: SymbolRef, IndexSignature: IndexSigFound }
pub struct TupleInfo { min_length: u32 = 0, fixed_length: u32 = 0 }
pub struct CommentRange { start: usize = 0, end: usize = 0 }
pub struct JsdocLink { name: []const u8 = "", start_of_name: usize = 0 }
pub struct CallOrNew { expr: ExprId = EXPR_NONE, args: []const ExprId = [] }

pub struct Checker {
    questions: Questions = Questions{},
    options: ProgramOptions = ProgramOptions{},
    file_order: []const FileId = [],
    hirs: []const HirFile = [],
    commits: bool = true,
    emits_first_flag: bool = false,
    flow_analysis_disabled: bool = false,
    flow_invocation_count: u32 = 0,
    context_free_level: usize = 0,
    inference_depth: usize = 0,
    recheck_depth: u32 = 0,
    stack_depth: usize = 0,
    type_only_node: FileExprKey? = null,
    reported: VecBuf<DiagnosticEntry> = VecBuf<DiagnosticEntry>{},
    task_diagnostics: VecBuf<DiagnosticEntry> = VecBuf<DiagnosticEntry>{},
    unresolved_identifiers: VecBuf<UnresolvedIdent> = VecBuf<UnresolvedIdent>{},
    flow_types_outside: VecBuf<FlowTypeEntry> = VecBuf<FlowTypeEntry>{},
    visibility_links: VecBuf<VisibilityEntry> = VecBuf<VisibilityEntry>{},
    creation_order: VecBuf<TypeOrderEntry> = VecBuf<TypeOrderEntry>{},
    has_creation_order: bool = false,
    rechecked_exprs: VecBuf<FileExprKey> = VecBuf<FileExprKey>{},
    rechecked_members: VecBuf<FilePropKey> = VecBuf<FilePropKey>{},
    signature_links: VecBuf<SigId> = VecBuf<SigId>{},
    type_data: []const TypeData = [],

    fn hir(file: FileId): HirFile { return _.hirs[@as(usize, file)]; }
    fn emitsFirst(): bool { return _.emits_first_flag; }
    fn isStackLow(): bool { return _.stack_depth > 256; }
    fn reportsSemanticErrors(file: FileId): bool { * = file; return true; }

    fn beginAsking(*_) {
        _.questions.stage = .InProgress;
        _.has_creation_order = true;
        _.creation_order.clear();
    }

    fn runScriptTransformers(*_, file: FileId) { * = file; }
    fn emitDeclarationFile(*_, file: FileId) { * = file; }

    fn runDeclarationTransformer(*_, file: FileId) {
        if (_.options.emits_declarations && !(_.emitsFirst() && _.options.no_emit)) {
            let saved = _.reported.clone();
            _.reported.clear();
            _.emitDeclarationFile(file);
            _.reported.clear();
            for (d of saved.slice()) _.reported.push(d);
        }
    }

    /// `emitInOrder`, if the program emits first, and `getCheckerDiagnostics` up to `GetSemanticDiagnostics`.
    fn askAndEmit(*_, mode: AskMode) {
        if (_.questions.haveBegun() || !_.commits || (_.options.emits_first && !_.emitsFirst())) return;
        _.beginAsking();
        _.askAboutCheckedFiles(mode);
        _.questions.visibility.~init();
        _.questions.visibility = _.visibility_links.clone();
        if (_.emitsFirst()) {
            let i = _.file_order.len;
            while (i > 0) {
                i -= 1;
                const f = _.file_order[i];
                _.runScriptTransformers(f);
                _.runDeclarationTransformer(f);
            }
            _.askAboutCheckedFiles(mode);
        }
        _.questions.stage = .Answered;
    }

    pub fn leaveUnchecked(*_) {
        if (!_.questions.haveBegun()) {
            _.beginAsking();
            let i = _.file_order.len;
            while (i > 0) { i -= 1; _.runDeclarationTransformer(_.file_order[i]); }
        }
    }

    fn askAboutCheckedFiles(*_, mode: AskMode) {
        const reported_start = _.reported.len();
        const logged_start = _.task_diagnostics.len();
        let i = _.file_order.len;
        while (i > 0) {
            i -= 1;
            const file = _.file_order[i];
            if (_.hir(file).kind == .Json || !_.reportsSemanticErrors(file)) continue;
            let svc = Services{ file: file, flow_analysis_was_disabled: false };
            const prev_flow = _.flow_analysis_disabled;
            _.flow_analysis_disabled = svc.flow_analysis_was_disabled;
            svc.flow_analysis_was_disabled = prev_flow;
            if (mode == .TypesFirst) { svc.queryNodes(_); } else { svc.makeEditorRequests(_); }
            const after_flow = _.flow_analysis_disabled;
            _.flow_analysis_disabled = svc.flow_analysis_was_disabled;
            svc.flow_analysis_was_disabled = after_flow;
        }
        let pending = _.unresolved_identifiers.clone();
        _.unresolved_identifiers.clear();
        for (u of pending.slice()) {
            _.reportUnresolvedIdentifierIf(u.file, u.expr, u.name, true);
            _.reportUnresolvedIdentifierIf(u.file, u.expr, u.name, false);
        }
        let r_idx = reported_start;
        while (r_idx < _.reported.len()) : (r_idx += 1) unsafe { _.reported.ptr.?[r_idx].by_another_node = true; }
        let l_idx = logged_start;
        while (l_idx < _.task_diagnostics.len()) : (l_idx += 1) unsafe { _.task_diagnostics.ptr.?[l_idx].by_another_node = true; }
    }

    fn reportUnresolvedIdentifierIf(*_, file: FileId, expr: ExprId, name: Atom, first_pass: bool) {
        * = file; * = expr; * = name; * = first_pass;
    }

    fn reportIfNoValue(*_, file: FileId, location: Node, scope: ScopeId, name: Atom) {
        if (!_.hasValueSymbol(file, scope, name)) {
            const start = _.hir(file).startOf(location);
            _.reported.push(DiagnosticEntry{ file: file, start: start, end: start, code: 2304, by_another_node: false });
        }
    }

    fn hasValueSymbol(file: FileId, scope: ScopeId, name: Atom): bool { * = file; * = scope; return name != 0; }

    fn lookupFlowType(file: FileId, expr: ExprId): TypeId? {
        for (entry of _.flow_types_outside.slice()) {
            if (entry.key.file == file && entry.key.expr == expr) return entry.ty;
        }
        return null;
    }

    fn insertFlowType(*_, file: FileId, expr: ExprId, ty: TypeId) {
        for (*entry of _.flow_types_outside.sliceMut()) {
            if (entry.key.file == file && entry.key.expr == expr) { entry.ty = ty; return; }
        }
        _.flow_types_outside.push(FlowTypeEntry{ key: FileExprKey{ file: file, expr: expr }, ty: ty });
    }

    /// `getTypeOfExpression`, while the questions are asked, or if one has left the type in `flowTypeCache`.
    pub fn askedTypeOfExpression(*_, file: FileId, e: ExprId): TypeId? {
        if (!_.questions.haveBegun()) return null;
        const cached = _.lookupFlowType(file, e);
        if (cached != null || !_.questions.areInProgress()) return cached;

        const saved_level = _.context_free_level;
        _.context_free_level = _.inference_depth;
        _.recheck_depth += 1;
        const quick = _.quickTypeOfExpr(file, e);
        _.recheck_depth -= 1;
        _.context_free_level = saved_level;
        if (q := quick) return q;

        const start_count = _.flow_invocation_count;
        const outside = _.type_only_node;
        _.type_only_node = FileExprKey{ file: file, expr: e };
        const saved_level2 = _.context_free_level;
        _.context_free_level = _.inference_depth;
        _.recheck_depth += 1;
        const ty = _.checkExpressionEx(file, e, CHECK_MODE_TYPE_ONLY);
        _.recheck_depth -= 1;
        _.context_free_level = saved_level2;
        _.type_only_node = outside;

        const node = _.hir(file).nodeOfExpr(e);
        if (_.flow_invocation_count != start_count || _.readsAVariable(file, node)) {
            _.insertFlowType(file, e, ty);
        }
        return ty;
    }

    fn quickTypeOfExpr(*_, file: FileId, e: ExprId): TypeId? { * = file; * = e; return null; }
    fn checkExpressionEx(*_, file: FileId, e: ExprId, mode: u32): TypeId { * = file; * = e; * = mode; return TYPE_ANY; }

    fn readsAVariable(*_, file: FileId, node: Node): bool {
        const f_hir = _.hir(file);
        switch (f_hir.dataOf(node)) {
            .Expr e => {
                if (@as(usize, e) < f_hir.exprs.len && f_hir.exprs[e].tag == .Ident) {
                    return _.isVariableIdent(file, e, f_hir.exprs[e].ident) && _.targetKind(file, e) != .Definite;
                }
            },
            else => {},
        }
        const k = f_hir.kindOf(node);
        if (k.isFunctionLike() || k.isClassLike() || k.isTypeNode() || _.isStackLow()) return false;
        for (ch of f_hir.childrenOf(node)) { if (_.readsAVariable(file, ch)) return true; }
        return false;
    }

    fn isVariableIdent(file: FileId, e: ExprId, name: Atom): bool { * = file; * = e; return name != 0; }
    fn targetKind(file: FileId, e: ExprId): AssignmentKind { * = file; * = e; return .None; }

    pub fn askedTypeOfLiteralMember(*_, file: FileId, p: PropId, fallback_ty: TypeId): TypeId? {
        const cached = _.questions.lookupLiteralMember(file, p);
        if (cached != null || !_.questions.areInProgress()) return cached;
        const f_hir = _.hir(file);
        if (@as(usize, p) < f_hir.props.len && f_hir.props[p].kind == .Method) {
            const val_e = f_hir.props[p].value;
            if (@as(usize, val_e) < f_hir.exprs.len && f_hir.exprs[val_e].tag == .Fn) {
                return _.typeOfFunctionExpressionSymbol(file, f_hir.exprs[val_e].func);
            }
        }
        const saved_level = _.context_free_level;
        _.context_free_level = _.inference_depth;
        _.recheck_depth += 1;
        const ty = fallback_ty;
        _.recheck_depth -= 1;
        _.context_free_level = saved_level;
        _.questions.insertLiteralMember(file, p, ty);
        return ty;
    }

    fn typeOfFunctionExpressionSymbol(*_, file: FileId, func: FnId): TypeId { * = file; * = func; return TYPE_ANY; }

    pub fn resolveContextsOfTypeQueries(*_, file: FileId, node: Node) {
        const f_hir = _.hir(file);
        const function_node = f_hir.findAncestorFuncLike(node);
        if (function_node == NODE_NONE) return;
        const func = f_hir.functionOf(function_node);
        if (!_.isContextSensitiveFn(file, func)) return;
        let desc = descendants(&f_hir, node);
        for (d of desc.slice()) {
            if (f_hir.kindOf(d) == .TypeQuery) { _.assignedContextualSignature(file, func); return; }
        }
    }

    fn isContextSensitiveFn(file: FileId, func: FnId): bool { * = file; * = func; return false; }
    fn assignedContextualSignature(*_, file: FileId, func: FnId) { * = file; * = func; }

    pub fn createSignaturesAround(*_, file: FileId, decl_node: Node) {
        const f_hir = _.hir(file);
        let funcs = VecBuf<Node>{};
        let cur = decl_node;
        while (cur != NODE_NONE) {
            if (isFunctionExpressionOrArrowFunction(&f_hir, cur)) funcs.push(cur);
            cur = f_hir.parentOf(cur);
        }
        let i = funcs.len();
        while (i > 0) {
            i -= 1;
            const fn_id = f_hir.functionOf(funcs.slice()[i]);
            if (_.isContextSensitiveFn(file, fn_id)) {
                _.questions.without_signature.push(WithoutSigEntry{ key: FileFnKey{ file: file, func: fn_id }, is_checked: false });
                * = _.isUntypedSignatureInJsFile(file, fn_id);
                _.questions.removeWithoutSig(file, fn_id);
            }
        }
    }

    fn isUntypedSignatureInJsFile(*_, file: FileId, func: FnId): bool { * = file; * = func; return false; }

    pub fn noteParametersInstantiated(*_, file: FileId, func: FnId, mapper: MapperId) {
        const f_hir = _.hir(file);
        if (@as(usize, func) >= f_hir.fns.len) return;
        for (p of f_hir.fns[func].params) {
            _.questions.insertInstParamIfAbsent(file, p, mapper, _.isPatTypeResolved(file, f_hir.params[p].pat));
        }
    }

    fn isPatTypeResolved(file: FileId, pat: u32): bool { * = file; * = pat; return false; }

    pub fn mapperForSignatureHelp(*_, file: FileId, func: FnId, mapper: MapperId): MapperId {
        if (!_.questions.containsFunctionAroundCall(file, func)) return mapper;
        return mapper ^ (_.questions.signature_help_request + 1);
    }

    pub fn clonedForSignatureHelp(*_, sig: SigId, function: ExprId): SigId {
        if (_.questions.apparent_argument_count == null) return sig;
        * = function;
        return sig;
    }

    pub fn resolvedSignatureWithoutReturnType(*_, file: FileId, call: ExprId): ResolvedCall {
        const outer = _.questions.skips_return_type_at;
        _.questions.skips_return_type_at = _.stack_depth + 1;
        const resolved = _.resolvedSignature(file, call);
        _.questions.skips_return_type_at = outer;
        return resolved;
    }

    fn resolvedSignature(*_, file: FileId, call: ExprId): ResolvedCall {
        * = file; * = call;
        return ResolvedCall{ sig: null, ret: TYPE_UNRESOLVED };
    }

    pub fn compareIds(a: TypeId, b: TypeId): Ordering {
        const oa = _.creationOrderOf(a);
        const ob = _.creationOrderOf(b);
        if (oa != null && ob != null) {
            if (oa.? < ob.?) return .Less;
            if (oa.? > ob.?) return .Greater;
        } else if (oa == null && ob != null) { return .Less; }
        else if (oa != null && ob == null) { return .Greater; }
        if (a < b) return .Less;
        if (a > b) return .Greater;
        return .Equal;
    }

    fn creationOrderOf(ty: TypeId): u32? {
        if (!_.has_creation_order) return null;
        for (entry of _.creation_order.slice()) { if (entry.ty == ty) return entry.order; }
        return null;
    }

    pub fn differOnlyById(a: TypeId, b: TypeId): bool {
        if (@as(usize, a) >= _.type_data.len || @as(usize, b) >= _.type_data.len) return false;
        const da = _.type_data[a];
        const db = _.type_data[b];
        switch (da) {
            .TypeParam => return switch (db) { .TypeParam => true, else => false },
            .IndexedAccess ia => return switch (db) { .IndexedAccess ib => ia.obj == ib.obj && ia.index == ib.index, else => false },
            else => {},
        }
        const ma = mapperOfTypeData(da);
        const mb = mapperOfTypeData(db);
        return ma != null && ma == mb;
    }

    pub fn signatureForSignatureHelp(*_, s: *const CallState, chosen: SigId?): SigId {
        const sig = chosen ?? _.pickLongestCandidateSignature(s);
        _.questions.candidates.clear();
        let replaced = false;
        for (cand of s.candidates) {
            if (!replaced && cand == sig) { _.questions.candidates.push(sig); replaced = true; }
            else { _.questions.candidates.push(cand); }
        }
        return sig;
    }

    fn pickLongestCandidateSignature(s: *const CallState): SigId { return if (s.candidates.len > 0) s.candidates[0] else 0; }

    fn candidatesForSignatureHelp(*_, file: FileId, call: ExprId, argument_count: usize): VecBuf<SigId> {
        _.runWithoutResolvedSignatureCaching(file, call, argument_count);
        let out = _.questions.candidates.clone();
        _.questions.candidates.clear();
        return move out;
    }

    fn runWithoutResolvedSignatureCaching(*_, file: FileId, call: ExprId, argument_count: usize) {
        const f_hir = _.hir(file);
        let calls = VecBuf<SavedCallEntry>{};
        let functions = VecBuf<SavedFnEntry>{};
        let outermost: Node = NODE_NONE;
        let cur = f_hir.nodeOfExpr(call);
        while (cur != NODE_NONE) {
            if (isCallLikeExpression(&f_hir, cur)) {
                switch (f_hir.dataOf(cur)) {
                    .Expr e => { calls.push(SavedCallEntry{ key: FileExprKey{ file: file, expr: e } }); outermost = cur; },
                    else => {},
                }
            } else if (isFunctionExpressionOrArrowFunction(&f_hir, cur)) {
                functions.push(SavedFnEntry{ key: FileFnKey{ file: file, func: f_hir.functionOf(cur) } });
                outermost = cur;
            }
            cur = f_hir.parentOf(cur);
        }
        _.forgetTypesOfExpressions(file, outermost);
        _.questions.functions_around_call.clear();
        for (f of functions.slice()) _.questions.functions_around_call.push(f.key);
        _.questions.signature_help_request += 1;

        _.questions.apparent_argument_count = argument_count;
        * = _.resolvedSignatureWithoutReturnType(file, call);
        _.questions.apparent_argument_count = null;

        _.questions.functions_around_call.clear();
        _.forgetTypesOfExpressions(file, outermost);
    }

    fn forgetTypesOfExpressions(*_, file: FileId, node: Node) {
        _.signature_links.clear();
        if (node == NODE_NONE) return;
        const f_hir = _.hir(file);
        let desc = descendants(&f_hir, node);
        * = desc.len();
    }

    fn typeToString(*_, ty: TypeId) { * = ty; }
    fn signatureToStringWith(*_, sig: SigId, enclosing: Enclosing?, flags: u32) { * = sig; * = enclosing; * = flags; }
    fn enumMemberValue(*_, file: FileId, m: u32) { * = file; * = m; }
    fn typeOfParam(*_, file: FileId, p: ParamId): TypeId { * = file; * = p; return TYPE_ANY; }
    fn sigOfFn(*_, file: FileId, func: FnId): SigId { * = file; * = func; return 0; }
    fn sigReturn(*_, sig: SigId): TypeId { * = sig; return TYPE_ANY; }
    fn nonNullable(ty: TypeId): TypeId { return ty; }
    fn endOfTokenBefore(file: FileId, pos: u32): u32 { * = file; return pos; }

    ~init() {
        _.questions.~init(); _.reported.~init(); _.task_diagnostics.~init();
        _.unresolved_identifiers.~init(); _.flow_types_outside.~init();
        _.visibility_links.~init(); _.creation_order.~init();
        _.rechecked_exprs.~init(); _.rechecked_members.~init(); _.signature_links.~init();
    }
}

/// `typesfirst`
pub fn askForTypes(checker: *Checker) { checker.askAndEmit(.TypesFirst); }

/// `editorfirst`
pub fn askLikeAnEditor(checker: *Checker) { checker.askAndEmit(.EditorFirst); }

fn mapperOfTypeData(d: TypeData): MapperId? {
    return switch (d) {
        .Anon m => m,
        .Synth s => if (!s.has_instantiation_expr) s.mapper else null,
        else => null,
    };
}

// ============================================================================
// Free HIR Traversal & Classification Helpers
// ============================================================================

pub fn isFunctionExpressionOrArrowFunction(hir: *const HirFile, node: Node): bool {
    const k = hir.kindOf(node);
    return k == .FunctionExpression || k == .ArrowFunction;
}

/// `root` and the nodes in it, each before its children.
pub fn descendants(hir: *const HirFile, root: Node): VecBuf<Node> {
    if (root == NODE_NONE) return VecBuf<Node>{};
    let nodes = VecBuf<Node>{};
    let work = VecBuf<Node>{};
    work.push(root);
    while (node := work.pop()) {
        nodes.push(node);
        const first_child = work.len();
        for (ch of hir.childrenOf(node)) work.push(ch);
        work.reverseRange(first_child);
    }
    return move nodes;
}

/// `fuzzNodes`, the last one first.
pub fn expressionsAndNames(hir: *const HirFile): VecBuf<Node> {
    let all = descendants(hir, NODE_FILE);
    let out = VecBuf<Node>{};
    let i = all.len();
    while (i > 0) {
        i -= 1;
        const n = all.slice()[i];
        const keep = if (hir.isDeclarationName(n)) !hir.isInJsdoc(n) else (hir.isExpressionNode(n) || hir.kindOf(n) == .Identifier);
        if (keep) out.push(n);
    }
    return move out;
}

pub fn isCallLikeExpression(hir: *const HirFile, node: Node): bool {
    const k = hir.kindOf(node);
    if (k == .CallExpression || k == .NewExpression || k == .TaggedTemplateExpression || k == .JsxSelfClosingElement) return true;
    return switch (hir.dataOf(node)) {
        .Expr e => @as(usize, e) < hir.exprs.len && hir.exprs[e].tag == .BinaryInstanceof,
        else => false,
    };
}

pub fn asCallOrNew(hir: *const HirFile, node: Node): CallOrNew? {
    return switch (hir.dataOf(node)) {
        .Expr e => {
            if (@as(usize, e) >= hir.exprs.len) return null;
            const expr = hir.exprs[e];
            return if (expr.tag == .Call || expr.tag == .New) CallOrNew{ expr: e, args: expr.args } else null;
        },
        else => null,
    };
}

pub fn getCallOrNewExpression(hir: *const HirFile, raw_node: Node): Node? {
    let node = raw_node;
    const parent = hir.parentOf(node);
    if (hir.kindOf(parent) == .PropertyAccessExpression && hir.nameOf(parent) == node) node = parent;
    const call = hir.parentOf(node);
    return if (asCallOrNew(hir, call) != null && hir.expressionOf(call) == node) call else null;
}

fn isLiteralExpr(hir: *const HirFile, e: ExprId): bool {
    if (e == EXPR_NONE || @as(usize, e) >= hir.exprs.len) return false;
    const k = hir.kindOf(hir.exprs[e].node);
    if (k == .NumericLiteral || k == .BigIntLiteral || k == .StringLiteral
        || k == .RegularExpressionLiteral || k == .NoSubstitutionTemplateLiteral) return true;
    return hir.exprs[e].tag == .Ident && (hir.exprs[e].ident == ATOM_INFINITY || hir.exprs[e].ident == ATOM_NAN);
}

pub fn isHintableInitializer(hir: *const HirFile, initializer: ExprId): bool {
    if (initializer == EXPR_NONE || @as(usize, initializer) >= hir.exprs.len) return true;
    const expr = hir.exprs[initializer];
    const k = hir.kindOf(expr.node);
    if (k == .PrefixUnaryExpression && expr.tag == .Unary) return !isLiteralExpr(hir, expr.operand);
    if (k == .TrueKeyword || k == .FalseKeyword || k == .NullKeyword || k == .TemplateExpression
        || k == .NewExpression || k == .ObjectLiteralExpression || k == .AsExpression || k == .TypeAssertionExpression) return false;
    if (expr.tag == .Ident && expr.ident == ATOM_UNDEFINED) return false;
    return !isLiteralExpr(hir, initializer);
}

// ============================================================================
// Services (typesfirst / editorfirst queries)
// ============================================================================

pub struct Services {
    file: FileId = 0,
    flow_analysis_was_disabled: bool = false,

    fn at(node: Node): NodeRef { return NodeRef{ file: _.file, node: node }; }

    fn queryNodes(*_, c: *Checker) {
        const hir = c.hir(_.file);
        let nodes = expressionsAndNames(&hir);
        for (node of nodes.slice()) {
            if (hir.kindOf(node) != .OmittedExpression) {
                const ty = _.askForType(c, node);
                c.typeToString(ty);
                if (ctx_ty := _.contextualType(c, _.at(node))) c.typeToString(ctx_ty);
            }
            if (!hir.isDeclarationName(node)) * = _.askForSymbol(c, node);
            if (isCallLikeExpression(&hir, node)) {
                if (sig := _.resolvedSignatureAt(c, _.at(node))) c.signatureToStringWith(sig, null, 0);
            }
            c.rechecked_exprs.clear();
            c.rechecked_members.clear();
        }
    }

    fn askForType(*_, c: *Checker, node: Node): TypeId {
        const at_ref = _.at(node);
        if (vk := _.visitedKind(c, at_ref)) {
            switch (vk) {
                .JsxIntrinsicTagName elem => {
                    * = elem;
                    c.reportIfNoValue(at_ref.file, node, 0, c.hir(at_ref.file).textAtomOf(node));
                },
                else => {},
            }
        }
        return _.typeAtLocationUncached(c, at_ref);
    }

    fn askForSymbol(*_, c: *Checker, node: Node): SymbolRef? {
        const hir = c.hir(_.file);
        if (hir.isInWith(node)) return null;
        const vk = _.visitedKind(c, _.at(node)) ?? return null;
        const found = _.findSymbolAtVisitedNode(c, vk) ?? return null;
        switch (vk) {
            .Expression e => _.handleSymbolSideEffects(c, e, found),
            .AccessName e => _.handleSymbolSideEffects(c, e, found),
            else => {},
        }
        return switch (found) { .Direct s => s, .IndexSignature => 0 };
    }

    fn handleSymbolSideEffects(*_, c: *Checker, e: ExprId, found: FoundSymbol) {
        const hir = c.hir(_.file);
        if (@as(usize, e) >= hir.exprs.len) return;
        const expr = hir.exprs[e];
        if (expr.tag == .Dot) {
            switch (found) {
                .IndexSignature idx_sig => {
                    if (hir.kindOf(hir.parentOf(expr.node)) == .DeleteExpression && idx_sig.readonly) {
                        const start = hir.startOf(expr.node);
                        c.reported.push(DiagnosticEntry{ file: _.file, start: start, end: start, code: 2704, by_another_node: false });
                    }
                },
                else => {},
            }
        }
    }

    fn makeEditorRequests(*_, c: *Checker) {
        const hir = c.hir(_.file);
        let nodes = expressionsAndNames(&hir);
        for (node of nodes.slice()) {
            const parent = hir.parentOf(node);
            if (hir.expressionOf(parent) != node) _.provideSignatureHelp(c, parent);
        }
        let all_desc = descendants(&hir, NODE_FILE);
        for (node of all_desc.slice()) {
            if (hir.findAncestorTypeNode(node) == NODE_NONE) _.provideInlayHints(c, node);
        }
        for (node of nodes.slice()) {
            if (hir.kindOf(node) == .Identifier) _.provideHover(c, node);
        }
    }

    fn printType(*_, c: *Checker, ty: TypeId, enclosing: NodeRef?) { * = enclosing; c.typeToString(ty); }
    fn printSignature(*_, c: *Checker, signature: SigId, enclosing: NodeRef) {
        c.signatureToStringWith(signature, _.enclosingDeclaration(enclosing), PRINT_USE_ALIAS_OUTSIDE);
    }
    fn enclosingDeclaration(at_ref: NodeRef): Enclosing? { return Enclosing{ file: at_ref.file, scope: 0, node: at_ref.node }; }

    fn provideSignatureHelp(*_, c: *Checker, node: Node) {
        const hir = c.hir(_.file);
        const call_info = asCallOrNew(&hir, node) ?? return;
        let count: usize = 0;
        for (arg of call_info.args) count += _.spreadElementCount(c, arg) ?? 1;
        let candidates = c.candidatesForSignatureHelp(_.file, call_info.expr, count);
        if (!candidates.isEmpty()) * = _.askForSymbol(c, hir.expressionOf(node));
        for (cand of candidates.slice()) _.printSignature(c, cand, _.at(node));
    }

    fn spreadElementCount(*_, c: *Checker, argument: ExprId): usize? {
        const hir = c.hir(_.file);
        if (@as(usize, argument) >= hir.exprs.len || hir.exprs[argument].tag != .Spread) return null;
        const ty = _.askForType(c, hir.nodeOfExpr(hir.exprs[argument].operand));
        if (info := _.tupleInfo(c, ty)) {
            return @as(usize, if (info.min_length < info.fixed_length) info.min_length else info.fixed_length);
        }
        return 0;
    }

    fn provideInlayHints(*_, c: *Checker, node: Node) {
        const hir = c.hir(_.file);
        let has_type_hint = false;
        switch (hir.dataOf(node)) {
            .VarDecl d => {
                const vd = hir.var_decls[d];
                has_type_hint = vd.init_expr != EXPR_NONE && !vd.has_type
                    && hir.kindOf(hir.nameOf(node)) == .Identifier
                    && (vd.kind != .Const || isHintableInitializer(&hir, vd.init_expr));
            },
            .Member m => {
                if (hir.kindOf(node) == .PropertyDeclaration) {
                    const mem = hir.members[m];
                    has_type_hint = (mem.init_expr != EXPR_NONE || _.askForType(c, node) != TYPE_ANY) && !mem.has_type;
                }
            },
            .EnumMember m => { if (!hir.enum_members[m].has_init) c.enumMemberValue(_.file, m); },
            else => {},
        }
        if (has_type_hint) {
            _.printType(c, _.askForType(c, node), null);
        } else if (call_info := asCallOrNew(&hir, node)) {
            if (call_info.args.len > 0) {
                * = c.resolvedSignatureWithoutReturnType(_.file, call_info.expr);
                for (arg of call_info.args) * = _.spreadElementCount(c, arg);
            }
        } else if (hir.kindOf(node).isFunctionLikeDeclaration()) {
            _.provideInlayHintsOfFunction(c, node);
        }
    }

    fn provideInlayHintsOfFunction(*_, c: *Checker, node: Node) {
        const hir = c.hir(_.file);
        const func = hir.functionOf(node);
        if (@as(usize, func) >= hir.fns.len) return;
        const function = hir.fns[func];
        for (p of function.params) {
            const param = hir.params[p];
            if (!function.has_type_params && !param.has_type && isHintableInitializer(&hir, param.default_expr)) {
                _.printType(c, c.typeOfParam(_.file, p), null);
            }
        }
        let lacks_parens = false;
        if (function.params.len > 0 && hir.kindOf(node) == .ArrowFunction) {
            const before = c.endOfTokenBefore(_.file, hir.startOf(hir.params[function.params[0]].node));
            const start = hir.startOf(node);
            if (before <= start || (@as(usize, before) <= hir.text.len && hir.text[@as(usize, before) - 1] != '(')) {
                lacks_parens = true;
            }
        }
        const k = hir.kindOf(node);
        if (k == .Constructor || k == .SetAccessor || lacks_parens || function.has_ret || !function.has_body) return;
        const sig = c.sigOfFn(_.file, func);
        _.printType(c, c.sigReturn(sig), null);
    }

    fn provideHover(*_, c: *Checker, node: Node) {
        const hir = c.hir(_.file);
        const at_ref = _.at(node);
        let cont = hir.parentOf(node);
        while (cont != NODE_NONE) {
            const k = hir.kindOf(cont);
            if (k == .SourceFile || k == .MethodDeclaration || k == .MethodSignature
                || k == .FunctionDeclaration || k == .FunctionExpression
                || k == .GetAccessor || k == .SetAccessor || k == .ClassDeclaration
                || k == .InterfaceDeclaration || k == .EnumDeclaration || k == .ModuleDeclaration) break;
            cont = hir.parentOf(cont);
        }
        const container = _.at(cont);
        if (vk := _.visitedKind(c, at_ref)) {
            switch (vk) {
                .MemberName m => {
                    const member_ref = _.at(hir.parentOf(node));
                    if (@as(usize, m) < hir.members.len && hir.members[m].kind != .Method) {
                        _.printType(c, _.askForType(c, node), container);
                    } else if (sig := _.signatureFromDeclaration(c, member_ref)) {
                        _.printSignature(c, sig, container);
                    }
                    _.resolveLinksInDocumentation(c, member_ref);
                    return;
                },
                else => {},
            }
        }
        const sym_opt = _.symbolForQuickInfo(c, node);
        if (sym_opt == null) { _.printType(c, _.askForType(c, node), container); return; }
        _.printQuickInfo(c, sym_opt.?, node, container);
        if (call := getCallOrNewExpression(&hir, node)) * = _.resolvedSignatureAt(c, _.at(call));
        _.resolveLinksInDocumentation(c, container);
    }

    fn symbolForQuickInfo(*_, c: *Checker, node: Node): SymbolRef? {
        const hir = c.hir(_.file);
        const element = hir.parentOf(node);
        const literal = hir.parentOf(element);
        if (hir.kindOf(literal) == .ObjectLiteralExpression && hir.nameOf(element) == node) {
            if (ctx_ty := _.contextualType(c, _.at(literal))) * = c.nonNullable(ctx_ty);
        }
        return _.askForSymbol(c, node);
    }

    fn printQuickInfo(*_, c: *Checker, symbol: SymbolRef, node: Node, container: NodeRef) {
        const hir = c.hir(_.file);
        const parent = hir.parentOf(node);
        const pk = hir.kindOf(parent);
        let meaning: u32 = SYM_FLAG_VALUE;
        if (pk == .ExportAssignment || pk == .ExportSpecifier || pk == .ImportSpecifier
            || pk == .ImportClause || pk == .ImportEqualsDeclaration
            || pk == .ClassDeclaration || pk == .EnumDeclaration || pk == .EnumMember)
        {
            meaning = SYM_FLAG_ALL;
        } else if (pk == .InterfaceDeclaration || pk == .TypeAliasDeclaration || pk == .TypeParameter || hir.isPartOfTypeNode(node)) {
            meaning = SYM_FLAG_TYPE;
        } else if ((pk == .ModuleDeclaration || pk == .QualifiedName) && !hir.isExpressionNode(parent)) {
            meaning = SYM_FLAG_NAMESPACE;
        }
        let flags = _.symbolFlagsOf(c, symbol);
        if ((flags & meaning) != 0) flags &= meaning;

        let call_ref: NodeRef? = null;
        if (call_n := getCallOrNewExpression(&hir, node)) call_ref = _.at(call_n);
        const is_var_like = (flags & (SYM_FLAG_VARIABLE | SYM_FLAG_PROPERTY | SYM_FLAG_ACCESSOR | SYM_FLAG_ENUM_MEMBER)) != 0;
        const is_fn = (flags & (SYM_FLAG_FUNCTION | SYM_FLAG_METHOD)) != 0;

        let sigs = VecBuf<SigId>{};
        if (is_var_like && call_ref != null) {
            if (s := _.resolvedSignatureAt(c, call_ref.?)) sigs.push(s);
        } else if (is_fn && pk.isFunctionLike() && hir.nameOf(parent) == node) {
            if (s := _.signatureFromDeclaration(c, _.at(parent))) sigs.push(s);
        } else if (is_fn) {
            _.signaturesAtLocation(c, symbol, .Call, call_ref, *sigs);
        } else if ((flags & SYM_FLAG_CLASS) != 0 && call_ref != null) {
            _.signaturesAtLocation(c, symbol, .Construct, call_ref, *sigs);
        }
        const shown: usize = if (sigs.len() >= 5) 3 else sigs.len();
        let i: usize = 0;
        while (i < shown) : (i += 1) _.printSignature(c, sigs.slice()[i], container);
        if (is_var_like && call_ref == null) _.printType(c, _.typeAtLocationUncached(c, _.at(node)), container);
        if ((flags & SYM_FLAG_TYPE) != 0 && sigs.isEmpty() && (flags & SYM_FLAG_TYPE_ALIAS) != 0) {
            c.typeToString(_.typeAtLocationUncached(c, _.at(node)));
        }
    }

    fn signaturesAtLocation(*_, c: *Checker, symbol: SymbolRef, kind: SignatureKind, call: NodeRef?, out: *VecBuf<SigId>) {
        * = symbol; * = kind;
        if (call_ref := call) { if (s := _.resolvedSignatureAt(c, call_ref)) out.push(s); }
    }

    fn resolveLinksInDocumentation(*_, c: *Checker, declaration: NodeRef) {
        const hir = c.hir(declaration.file);
        if (hir.text.len == 0) return;
        const host = if (hir.kindOf(declaration.node) == .VariableDeclaration) hir.parentOf(hir.parentOf(declaration.node)) else declaration.node;
        const comment = _.commentAttachedTo(&hir, host) ?? return;
        let links = extractJsdocLinks(hir.text, comment.start, comment.end);
        for (link of links.slice()) {
            const from_idx = c.reported.len();
            c.reportIfNoValue(declaration.file, host, 0, 0);
            let k = from_idx;
            while (k < c.reported.len()) : (k += 1) {
                unsafe {
                    c.reported.ptr.?[k].start = @as(u32, @intCast(link.start_of_name));
                    c.reported.ptr.?[k].end = @as(u32, @intCast(link.start_of_name + link.name.len));
                }
            }
        }
    }

    fn contextualType(c: *Checker, at_ref: NodeRef): TypeId? { * = c; * = at_ref; return null; }
    fn resolvedSignatureAt(c: *Checker, at_ref: NodeRef): SigId? { * = c; * = at_ref; return null; }
    fn signatureFromDeclaration(c: *Checker, at_ref: NodeRef): SigId? { * = c; * = at_ref; return null; }
    fn visitedKind(c: *Checker, at_ref: NodeRef): VisitedKind? { * = c; * = at_ref; return null; }
    fn typeAtLocationUncached(c: *Checker, at_ref: NodeRef): TypeId { * = c; * = at_ref; return TYPE_ANY; }
    fn findSymbolAtVisitedNode(c: *Checker, vk: VisitedKind): FoundSymbol? { * = c; * = vk; return null; }
    fn tupleInfo(c: *Checker, ty: TypeId): TupleInfo? { * = c; * = ty; return null; }
    fn symbolFlagsOf(c: *Checker, sym: SymbolRef): u32 { * = c; * = sym; return SYM_FLAG_VALUE; }

    fn commentAttachedTo(hir: *const HirFile, host: Node): CommentRange? {
        const start = @as(usize, hir.startOf(host));
        return if (start > 0 && start <= hir.text.len) CommentRange{ start: 0, end: start } else null;
    }
}

fn extractJsdocLinks(text: []const u8, start: usize, end: usize): VecBuf<JsdocLink> {
    let out = VecBuf<JsdocLink>{};
    const limit = if (end < text.len) end else text.len;
    let i = start;
    while (i + 7 < limit) : (i += 1) {
        if (text[i] == '{' && std.mem.eql(u8, text[i + 1..i + 6], "@link")) {
            let p = i + 6;
            while (p < limit && (text[p] == ' ' || text[p] == '\t')) p += 1;
            const name_start = p;
            while (p < limit && text[p] != '.' && text[p] != '}' && text[p] != ' ') p += 1;
            if (p > name_start && p < limit && text[p] == '.') {
                out.push(JsdocLink{ name: text[name_start..p], start_of_name: name_start });
            }
            i = p;
        }
    }
    return move out;
}
