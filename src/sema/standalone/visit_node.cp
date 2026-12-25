// Source: bun-v1.5.0 src/sema/standalone/visit_node.rs | Eco: standalone
//! Nodes written in TypeScript `.types`/`.symbols` baselines (`typeWriterWalker.visitNode`).

pub type FileId = u32; pub type Node = u32; pub type ScopeId = u32;
pub type ExprId = u32; pub type PatId = u32; pub type FnId = u32;
pub type MemberId = u32; pub type PropId = u32; pub type StmtId = u32;
pub type TypeNodeId = u32; pub type EnumMemberId = u32; pub type ImportEqualsId = u32;

pub const NODE_FILE: Node = 0; pub const SCOPE_NONE: ScopeId = 0xFFFF_FFFF; pub const PAT_NONE: PatId = 0xFFFF_FFFF;
pub enum Kind: u8 { Other, QualifiedName, HeritageClause, Identifier, ThrowStatement }
pub union(enum) Decl { Fn: FnId, EnumMember: EnumMemberId, ImportEquals: ImportEqualsId, Other: u32 }

pub union(enum) VisitedKind {
    Expression: ExprId, Parenthesized: ExprId, AccessName: ExprId, ModuleSpecifier: ExprId,
    ImportPhaseName: ExprId, ConstOfAsConst: ExprId, JsxIntrinsicTagName: ExprId,
    DeclarationName: Decl, SpecifierPropertyName: Decl,
    BindingName: PatId, LiteralInBindingPropertyName: PropId, BindingPropertyName: PropId,
    ThisParameter: FnId, LiteralInEnumMemberName: EnumMemberId,
    LiteralInMemberName: MemberId, MemberName: MemberId,
    LiteralInPropertyName: PropId, PropertyName: PropId, ImportAttributeName: PropId,
    LiteralType: TypeNodeId, LiteralTypeOperand: TypeNodeId, TypeReferenceName: TypeNodeId,
    HeritageClauseName: TypeNodeId, HeritageClauseQualifiedName: TypeNodeId,
    ImportTypeQualifierName: TypeNodeId, TypePredicateParameter: TypeNodeId,
    ImportEqualsName: ImportEqualsId, Label: StmtId, JsxNamespacedNamePart,
}

pub struct VisitedNode { start: u32, end: u32, node: Node, kind: VisitedKind }
pub struct SpanRange { start: u32, end: u32 }

pub struct Buf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 16 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        return unsafe { _.ptr.?[_.len] };
    }
    fn clear(*_) { _.len = 0; }
    fn get(idx: usize): T { return unsafe { _.ptr.?[idx] }; }
    fn set(*_, idx: usize, item: T) { unsafe { _.ptr.?[idx] = item; } }
    ~init() { if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len = 0; _.cap = 0; }
}

fn reverse_range(buf: *Buf<VisitedNode>, lo: usize, hi: usize) {
    if (hi <= lo + 1) return;
    let a = lo; let b = hi - 1;
    while (a < b) : (a += 1) {
        const tmp = buf.get(a); buf.set(a, buf.get(b)); buf.set(b, tmp);
        b -= 1;
    }
}

fn rotate_left(buf: *Buf<VisitedNode>, lo: usize, hi: usize, k: usize) {
    const n = hi - lo;
    if (n <= 1 || k == 0 || k >= n) return;
    reverse_range(buf, lo, lo + k);
    reverse_range(buf, lo + k, hi);
    reverse_range(buf, lo, hi);
}

pub fn or_file_scope(scope: ScopeId): ScopeId { return if (scope == SCOPE_NONE) 0 else scope; }

pub struct VisitChecker {
    ctx: *!? = null,
    node_start_fn: *const fn (*!?, FileId, Node) u32, is_in_jsdoc_fn: *const fn (*!?, FileId, u32) bool,
    node_kind_fn: *const fn (*!?, FileId, Node) Kind, node_parent_fn: *const fn (*!?, FileId, Node) Node,
    is_expression_node_fn: *const fn (*!?, FileId, Node) bool, is_declaration_name_fn: *const fn (*!?, FileId, Node) bool,
    visited_kind_fn: *const fn (*!?, FileId, Node) VisitedKind?, is_missing_fn: *const fn (*!?, FileId, Node) bool,
    has_parse_diagnostics_fn: *const fn (*!?, FileId) bool, skip_trivia_from_fn: *const fn (*!?, FileId, u32) u32,
    end_of_node_fn: *const fn (*!?, FileId, Node) u32, end_of_token_before_fn: *const fn (*!?, FileId, u32) u32,
    children_of_fn: *const fn (*!?, FileId, Node, *Buf<Node>) void, stray_decorators_fn: *const fn (*!?, FileId) []const SpanRange,
    binding_prop_value_fn: *const fn (*!?, FileId, PropId) PatId, type_scope_fn: *const fn (*!?, FileId, TypeNodeId) ScopeId,
    stmt_scope_fn: *const fn (*!?, FileId, StmtId) ScopeId, enclosing_expr_fn: *const fn (*!?, FileId, ExprId) ScopeId,
    enclosing_decl_fn: *const fn (*!?, FileId, Decl) ScopeId, enclosing_pat_fn: *const fn (*!?, FileId, PatId) ScopeId,
    enclosing_member_fn: *const fn (*!?, FileId, MemberId) ScopeId, enclosing_prop_fn: *const fn (*!?, FileId, PropId) ScopeId,

    fn visited_nodes(file: FileId): Buf<VisitedNode> {
        let nodes = Buf<VisitedNode>{};
        let work = Buf<Node>{};
        let kids = Buf<Node>{};
        work.push(NODE_FILE);
        const has_diag = _.has_parse_diagnostics_fn(_.ctx, file);
        while (node := work.pop()) {
            const start = _.node_start_fn(_.ctx, file, node);
            if (node != NODE_FILE && _.is_in_jsdoc_fn(_.ctx, file, start)) continue;
            let is_qual_heritage = false;
            if (_.node_kind_fn(_.ctx, file, node) == .QualifiedName) {
                let above = node;
                while (_.node_kind_fn(_.ctx, file, above) == .QualifiedName) {
                    const p = _.node_parent_fn(_.ctx, file, above);
                    if (p == above) break;
                    above = p;
                }
                is_qual_heritage = _.node_kind_fn(_.ctx, file, _.node_parent_fn(_.ctx, file, above)) == .HeritageClause;
            }
            const eligible = _.is_expression_node_fn(_.ctx, file, node)
                || _.node_kind_fn(_.ctx, file, node) == .Identifier
                || _.is_declaration_name_fn(_.ctx, file, node)
                || is_qual_heritage;
            if (eligible) {
                if (kind := _.visited_kind_fn(_.ctx, file, node)) {
                    if (!_.is_missing_fn(_.ctx, file, node)) {
                        const s = if (has_diag) _.skip_trivia_from_fn(_.ctx, file, start) else start;
                        const end = _.end_of_node_fn(_.ctx, file, node);
                        if (s < end) nodes.push(VisitedNode{ start: s, end: end, node: node, kind: kind });
                    } else if (has_diag || _.node_kind_fn(_.ctx, file, _.node_parent_fn(_.ctx, file, node)) == .ThrowStatement) {
                        const prev_end = _.end_of_token_before_fn(_.ctx, file, start);
                        const s = _.skip_trivia_from_fn(_.ctx, file, prev_end);
                        nodes.push(VisitedNode{ start: s, end: s, node: node, kind: kind });
                    }
                }
            }
            kids.clear();
            _.children_of_fn(_.ctx, file, node, *kids);
            let k = kids.len;
            while (k > 0) { k -= 1; work.push(kids.get(k)); }
        }
        for (span of _.stray_decorators_fn(_.ctx, file)) {
            let first: usize = 0;
            while (first < nodes.len) : (first += 1) {
                const it = nodes.get(first);
                if (span.start <= it.start && it.end <= span.end) break;
            }
            if (first >= nodes.len) continue;
            let count: usize = 0;
            while (first + count < nodes.len) : (count += 1) {
                const it = nodes.get(first + count);
                if (!(span.start <= it.start && it.end <= span.end)) break;
            }
            let before_it: usize = 0;
            while (first + count + before_it < nodes.len) : (before_it += 1) {
                if (nodes.get(first + count + before_it).start >= span.start) break;
            }
            rotate_left(*nodes, first, first + count + before_it, count);
        }
        return move nodes;
    }

    fn enclosing_scope_of_visited_node(file: FileId, kind: VisitedKind): ScopeId {
        return switch (kind) {
            .Expression e, .Parenthesized e, .AccessName e, .ModuleSpecifier e,
            .ImportPhaseName e, .ConstOfAsConst e, .JsxIntrinsicTagName e => _.enclosing_expr_fn(_.ctx, file, e),
            .DeclarationName decl, .SpecifierPropertyName decl => _.enclosing_decl_fn(_.ctx, file, decl),
            .BindingName pat => _.enclosing_pat_fn(_.ctx, file, pat),
            .LiteralInBindingPropertyName p, .BindingPropertyName p => {
                const val = _.binding_prop_value_fn(_.ctx, file, p);
                return if (val != PAT_NONE) _.enclosing_pat_fn(_.ctx, file, val) else 0;
            }
            .ThisParameter f => _.enclosing_decl_fn(_.ctx, file, Decl{ Fn: f }),
            .LiteralInEnumMemberName m => _.enclosing_decl_fn(_.ctx, file, Decl{ EnumMember: m }),
            .LiteralInMemberName m, .MemberName m => _.enclosing_member_fn(_.ctx, file, m),
            .LiteralInPropertyName p, .PropertyName p, .ImportAttributeName p => _.enclosing_prop_fn(_.ctx, file, p),
            .LiteralType n, .LiteralTypeOperand n, .TypeReferenceName n, .HeritageClauseName n,
            .HeritageClauseQualifiedName n, .ImportTypeQualifierName n, .TypePredicateParameter n =>
                or_file_scope(_.type_scope_fn(_.ctx, file, n)),
            .ImportEqualsName imp => _.enclosing_decl_fn(_.ctx, file, Decl{ ImportEquals: imp }),
            .Label s => or_file_scope(_.stmt_scope_fn(_.ctx, file, s)),
            .JsxNamespacedNamePart => 0,
        };
    }
}
