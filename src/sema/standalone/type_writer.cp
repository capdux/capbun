// Source: bun-v1.5.0 src/sema/standalone/type_writer.rs | Eco: standalone
//! Prints the type at every expression and declaration name in a file for baseline output.

pub type FileId = u32; pub type ExprId = u32; pub type StmtId = u32; pub type TypeId = u32;
pub type TypeNodeId = u32; pub type ScopeId = u32; pub type ModuleId = u32; pub type ImportId = u32;
pub type ImportSpecId = u32; pub type ExportSpecId = u32; pub type ImportEqualsId = u32;
pub type ClassId = u32; pub type SymbolId = u32; pub type NodeId = u32;
pub const ID_NONE: u32 = 0xFFFF_FFFF; pub const TYPE_ERROR: TypeId = 0xFFFF_FFFF;
pub const NODE_FILE: NodeId = 0; pub const ERROR_TYPE_TEXT: string = "\x01error";

pub enum ModuleInstanceState: u8 { Uninstantiated, Instantiated, ConstEnumOnly }
pub enum ResolutionMode: u8 { Import, Require, None }
pub enum PartKind: u8 { Base, Extends, Label, Other }
pub enum NodeKind: u8 {
    BindingElement, PropertyAccessExpression, QualifiedName, MetaProperty,
    ImportSpecifier, ExportSpecifier, ModuleDeclaration, ImportClause,
    ImportEqualsDeclaration, ExportAssignment, Other,
}

pub union(enum) Decl {
    Interface: u32, TypeParam: u32, Module: ModuleId, ImportDefault: ImportId, ImportNamespace: ImportId,
    ImportSpec: ImportSpecId, ExportSpec: ExportSpecId, ExportStarAs: StmtId, ImportEquals: ImportEqualsId, Other: void,
}

pub union(enum) VisitedKind {
    Expression: ExprId, Parenthesized: ExprId, AccessName: ExprId, DeclarationName: Decl,
    SpecifierPropertyName: Decl, ConstOfAsConst: void, TypePredicateParameter: void,
    TypeReferenceName: IndexedTypeNode, HeritageClauseName: IndexedTypeNode,
    HeritageClauseQualifiedName: IndexedTypeNode, ImportTypeQualifierName: IndexedTypeNode, Other: void,
}

pub struct IndexedTypeNode { node: TypeNodeId, index: u32 }
pub struct VisitedNode { node: NodeId, kind: VisitedKind, start: u32, end: u32 }
pub struct EnclosingModuleSpecifier { mode: ResolutionMode, has_attributes: bool }
pub struct NonNullEnd { end: u32 }

pub union(enum) ExprKind { Null: void, As: TypeNodeId, Satisfies: TypeNodeId, AsConst: void, Other: void }
pub union(enum) TypeNodeKind { Ref: usize, Import: ImportTypeInfo, Other: void }
pub union(enum) NodeData { Stmt: StmtId, Expr: ExprId, Other: void }
pub struct ImportTypeInfo { name_len: usize, is_typeof: bool }

pub struct OwnedText {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    static fn cloneFrom(src: []const u8): OwnedText {
        if (src.len == 0) return OwnedText{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, src.len) catch @panic("OOM");
            @memcpy(mem, src);
            return OwnedText{ ptr: mem.ptr, len_val: mem.len };
        }
    }
    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return "";
    }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.len_val]); }
        _.ptr = null;
        _.len_val = 0;
    }
}

pub struct TypeAtLocation { start: u32, end: u32, type_text: OwnedText }

pub struct TypeAtLocationList {
    ptr: ([*]TypeAtLocation!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    fn push(*_, move item: TypeAtLocation) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(TypeAtLocation, nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = move item; } }
        _.len_val += 1;
    }
    fn slice(): []const TypeAtLocation {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]TypeAtLocation = undefined;
        return empty[0..0];
    }
    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) { unsafe { p[i].type_text.~init(); } }
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

struct CachedExprType { has: bool = false, ty: TypeId = 0, text: OwnedText = OwnedText{} }

struct TypeWalk {
    ptr: ([*]CachedExprType!)? = null,
    len_val: usize = 0,
    static fn init(expr_count: usize): TypeWalk {
        if (expr_count == 0) return TypeWalk{};
        unsafe {
            let mem = std.heap.c_allocator.alloc(CachedExprType, expr_count) catch @panic("OOM");
            let i: usize = 0;
            while (i < expr_count) : (i += 1) mem[i] = CachedExprType{};
            return TypeWalk{ ptr: mem.ptr, len_val: mem.len };
        }
    }
    fn getCached(idx: usize, ty: TypeId): ([]const u8)? {
        if (idx >= _.len_val) return null;
        if (p := _.ptr) {
            const entry = unsafe { p[idx] };
            if (entry.has && entry.ty == ty) return entry.text.slice();
        }
        return null;
    }
    fn setCached(*_, idx: usize, ty: TypeId, text: []const u8) {
        if (idx >= _.len_val) return;
        if (_.ptr != null) {
            unsafe {
                let p = _.ptr.?;
                p[idx].text.~init();
                p[idx] = CachedExprType{ has: true, ty: ty, text: OwnedText.cloneFrom(text) };
            }
        }
    }
    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) { unsafe { p[i].text.~init(); } }
            unsafe { std.heap.c_allocator.free(p[0.._.len_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
    }
}

pub struct TypeWriterCtx {
    ctx: *!? = null,
    enclosing_module_specifier: EnclosingModuleSpecifier? = null,
    expr_count: *const fn (*!?, FileId) usize,
    is_js_file: *const fn (*!?, FileId) bool,
    visited_nodes: *const fn (*!?, FileId) []const VisitedNode,
    disable_flow_analysis: *const fn (*!?, FileId),
    clear_rechecked: *const fn (*!?),
    non_null_ends: *const fn (*!?, FileId, ExprId) []const NonNullEnd,
    enclosing_scope: *const fn (*!?, FileId, VisitedKind) ScopeId,
    node_parent: *const fn (*!?, FileId, NodeId) NodeId,
    node_part: *const fn (*!?, FileId, NodeId) PartKind,
    node_kind: *const fn (*!?, FileId, NodeId) NodeKind,
    node_data: *const fn (*!?, FileId, NodeId) NodeData,
    node_name: *const fn (*!?, FileId, NodeId) NodeId,
    node_expr: *const fn (*!?, FileId, NodeId) NodeId,
    type_to_baseline: *const fn (*!?, FileId, ScopeId, NodeId, TypeId, EnclosingModuleSpecifier?) []const u8,
    is_in_with: *const fn (*!?, FileId, u32) bool,
    class_of_node: *const fn (*!?, FileId, NodeId) ClassId,
    class_sym: *const fn (*!?, FileId, ClassId) SymbolId,
    first_base_type: *const fn (*!?, SymbolId) TypeId?,
    is_any_type: *const fn (*!?, TypeId) bool,
    type_with_this_arg: *const fn (*!?, TypeId, SymbolId) TypeId,
    get_type_of_visited: *const fn (*!?, FileId, VisitedKind, u32) TypeId,
    expr_kind: *const fn (*!?, FileId, ExprId) ExprKind,
    is_type_in_jsdoc: *const fn (*!?, FileId, TypeNodeId) bool,
    is_module_ident: *const fn (*!?, FileId, ModuleId) bool,
    module_state: *const fn (*!?, FileId, ModuleId) ModuleInstanceState,
    type_node_kind: *const fn (*!?, FileId, TypeNodeId) TypeNodeKind,
    is_global_module_stmt: *const fn (*!?, FileId, StmtId) bool,
    is_jsx_intrinsic_tag: *const fn (*!?, FileId, NodeId, ExprId) bool,
    can_reach_flow_limit: *const fn (*!?, FileId) bool,
    is_flow_too_deep: *const fn (*!?, FileId, ExprId) bool,
    fn_or_module_block_of: *const fn (*!?, FileId, ExprId) NodeId,
    decl_module_spec: *const fn (*!?, FileId, Decl) EnclosingModuleSpecifier?,
}

pub struct TypeWriter {
    c: TypeWriterCtx,

    fn typesAtLocations(*_, file: FileId): TypeAtLocationList {
        if (_.isFlowAnalysisLeftDisabled(file)) _.c.disable_flow_analysis(_.c.ctx, file);
        let walk = TypeWalk.init(_.c.expr_count(_.c.ctx, file));
        const nodes = _.c.visited_nodes(_.c.ctx, file);
        let results = TypeAtLocationList{};
        for (node of nodes) _.writeTypeOfVisitedNode(file, node, &walk, &results);
        _.c.clear_rechecked(_.c.ctx);
        return results;
    }

    fn writeTypeOfVisitedNode(*_, file: FileId, node: VisitedNode, walk: *TypeWalk, results: *TypeAtLocationList) {
        if (_.isOmittedFromTypes(file, node.kind)) return;
        const ty = _.getTypeOfWrittenNode(file, node);
        const type_text = if (ty == TYPE_ERROR && _.isErrorTypePrintedAsAny(file, node.node))
            OwnedText.cloneFrom("any")
        else
            _.typeTextOfVisitedNode(file, node, ty, walk);
        const text_slice = type_text.slice();
        results.push(TypeAtLocation{ start: node.start, end: node.end, type_text: OwnedText.cloneFrom(text_slice) });
        switch (node.kind) {
            .Expression e => {
                const inside = _.c.non_null_ends(_.c.ctx, file, e);
                let i = inside.len;
                while (i > 0) {
                    i -= 1;
                    results.push(TypeAtLocation{ start: node.start, end: inside[i].end, type_text: OwnedText.cloneFrom(text_slice) });
                }
            },
            else => {},
        }
    }

    fn typeTextOfVisitedNode(*_, file: FileId, node: VisitedNode, ty: TypeId, walk: *TypeWalk): OwnedText {
        const repeated: usize? = switch (node.kind) {
            .Expression e, .Parenthesized e, .AccessName e => e,
            else => null,
        };
        if (idx := repeated) {
            if (cached := walk.getCached(idx, ty)) return OwnedText.cloneFrom(cached);
        }
        const scope = _.c.enclosing_scope(_.c.ctx, file, node.kind);
        switch (node.kind) {
            .DeclarationName d, .SpecifierPropertyName d => {
                _.c.enclosing_module_specifier = _.moduleSpecifierOfDeclaration(file, d);
            },
            else => {},
        }
        const parent = _.c.node_parent(_.c.ctx, file, node.node);
        const printed = _.c.type_to_baseline(_.c.ctx, file, scope, parent, ty, _.c.enclosing_module_specifier);
        _.c.enclosing_module_specifier = null;
        if (idx := repeated) walk.setCached(idx, ty, printed);
        return OwnedText.cloneFrom(printed);
    }

    fn getTypeOfWrittenNode(*_, file: FileId, node: VisitedNode): TypeId {
        const is_expr_like = switch (node.kind) { .Expression _, .Parenthesized _, .AccessName _ => true, else => false };
        if (is_expr_like && !_.c.is_in_with(_.c.ctx, file, node.start)) {
            const parent = _.c.node_parent(_.c.ctx, file, node.node);
            const part = _.c.node_part(_.c.ctx, file, parent);
            if (part == .Base || part == .Extends) {
                const cls_sym = _.c.class_sym(_.c.ctx, file, _.c.class_of_node(_.c.ctx, file, parent));
                if (base := _.c.first_base_type(_.c.ctx, cls_sym)) {
                    if (!_.c.is_any_type(_.c.ctx, base)) return _.c.type_with_this_arg(_.c.ctx, base, cls_sym);
                }
            }
        }
        return _.c.get_type_of_visited(_.c.ctx, file, node.kind, node.start);
    }

    fn isOmittedFromTypes(file: FileId, kind: VisitedKind): bool {
        return switch (kind) {
            .Expression e => switch (_.c.expr_kind(_.c.ctx, file, e)) {
                .Null => true,
                .As ty, .Satisfies ty => ty != ID_NONE && _.c.is_type_in_jsdoc(_.c.ctx, file, ty),
                .AsConst => _.c.is_js_file(_.c.ctx, file),
                .Other => false,
            },
            .DeclarationName d => switch (d) {
                .Interface _, .TypeParam _ => true,
                .Module m => _.c.is_module_ident(_.c.ctx, file, m) && _.c.module_state(_.c.ctx, file, m) != .Instantiated,
                else => false,
            },
            .ConstOfAsConst, .TypePredicateParameter => true,
            .TypeReferenceName t, .HeritageClauseName t, .HeritageClauseQualifiedName t => switch (_.c.type_node_kind(_.c.ctx, file, t.node)) {
                .Ref name_len => (@as(usize, t.index) + 1) == name_len,
                else => true,
            },
            .ImportTypeQualifierName t => switch (_.c.type_node_kind(_.c.ctx, file, t.node)) {
                .Import info => !info.is_typeof && (@as(usize, t.index) + 1) == info.name_len,
                else => false,
            },
            else => false,
        };
    }

    fn isErrorTypePrintedAsAny(file: FileId, node: NodeId): bool {
        const parent = _.c.node_parent(_.c.ctx, file, node);
        const pk = _.c.node_kind(_.c.ctx, file, parent);
        if (pk == .BindingElement || pk == .PropertyAccessExpression || pk == .QualifiedName ||
            pk == .MetaProperty || pk == .ImportSpecifier || pk == .ExportSpecifier) return true;
        if (_.c.node_part(_.c.ctx, file, node) == .Label) return true;
        if (pk == .ModuleDeclaration) {
            return switch (_.c.node_data(_.c.ctx, file, parent)) {
                .Stmt s => _.c.is_global_module_stmt(_.c.ctx, file, s),
                else => false,
            };
        }
        if (pk == .ImportClause || pk == .ImportEqualsDeclaration) return _.c.node_name(_.c.ctx, file, parent) == node;
        if (pk == .ExportAssignment) return _.c.node_expr(_.c.ctx, file, parent) == node;
        return switch (_.c.node_data(_.c.ctx, file, node)) {
            .Expr tag => _.c.is_jsx_intrinsic_tag(_.c.ctx, file, node, tag),
            else => false,
        };
    }

    fn isFlowAnalysisLeftDisabled(*_, file: FileId): bool {
        if (!_.c.can_reach_flow_limit(_.c.ctx, file)) return false;
        const n = _.c.expr_count(_.c.ctx, file);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const e: ExprId = @intCast(i);
            if (_.c.is_flow_too_deep(_.c.ctx, file, e) && _.c.fn_or_module_block_of(_.c.ctx, file, e) == NODE_FILE) return true;
        }
        return false;
    }

    fn moduleSpecifierOfDeclaration(file: FileId, decl: Decl): EnclosingModuleSpecifier? {
        return _.c.decl_module_spec(_.c.ctx, file, decl);
    }
}
