// Source: bun-v1.5.0 src/aot/compile/removable/dead_zone.rs | Eco: decouple

pub const ExprId = u32;
pub const StmtId = u32;
pub const PatId = u32;
pub const ClassId = u32;
pub const MemberId = u32;
pub const FnId = u32;
pub const SymbolId = u32;
pub const FileId = u32;
pub const NO_STMT: StmtId = std.math.maxInt(u32);

pub enum BindingKind { Local, Import, ClassInnerName }
pub enum BindingStability { Stable, Mutable, ContainerMember }
pub enum InitialState { Undefined, Initialized, Uninitialized }
pub enum MemberKind { Method, Field, StaticBlock, Other }
pub union(enum) PatParent { Prop: PatId, Elem: PatId, Var: u32, Param: u32, None }
pub union(enum) ClassOwner { Stmt: StmtId, Expr: ExprId }
pub union(enum) FnOwner { Member: MemberId, Other }
pub union(enum) Binding { Symbol: SymbolId, Arguments, CommonJs, Free }
pub struct Sym { file: FileId, id: SymbolId }
pub struct DeclStmtSpan { stmt: StmtId, end: u32 }
pub struct MemberNode { is_static: bool, kind: MemberKind, owner_class: ClassId? }
pub struct StmtNode { end: u32, parent: Parent, is_for_in_or_of_left: StmtId?, is_moved_to_file_start: bool }
pub struct SymbolInfo { stability: BindingStability, kind: BindingKind, initial_state: InitialState, init_decl: Decl?, import_export: Sym? }

pub union(enum) Parent {
    Expr: ExprId, Stmt: StmtId, VarInit: u32,
    Prop: u32, PropKey: u32, MethodKey: u32,
    PatPropDefault: u32, PatKey: u32, PatElemDefault: u32,
    Case: u32, EnumInit: u32, Module: u32,
    ClassExtends: ClassId, ClassDecorator: ClassId,
    MemberKey: MemberId, MemberDecorator: MemberId, MemberInit: MemberId,
    FnBody: FnId, ParamDefault: u32, ParamDecorator: u32,
    File, None,
}

pub union(enum) Decl {
    Var: PatId, Require: PatId, Class: ClassId, Enum: u32,
    Module: u32, ImportEquals: u32, ExportExpr: StmtId, Other,
}

pub struct ExprNode {
    pos: u32,
    is_ident: bool,
    is_member_access: bool,
    is_dead: bool,
    is_evaluated_ident: bool,
    parent: Parent,
    binding: Binding,
    children: []const ExprId,
}

pub struct DeadZoneContext {
    hoists_classes: bool,
    has_modules: bool,
    exprs: []const ExprNode,
    stmts: []const StmtNode,
    pat_parents: []const PatParent,
    var_stmts: []const StmtId,
    var_ends: []const u32,
    prop_owners: []const ExprId,
    pat_prop_values: []const PatId,
    pat_elem_pats: []const PatId,
    case_stmts: []const StmtId,
    enum_member_stmts: []const StmtId?,
    module_stmts: []const StmtId,
    enum_decl_stmts: []const StmtId,
    import_equals_stmts: []const StmtId,
    class_owners: []const ClassOwner,
    members: []const MemberNode,
    fn_owners: []const FnOwner,
    fn_classes: []const ClassId?,
    symbols: []const SymbolInfo,
    export_initial_states: []const InitialState,
    export_may_run_before: []const bool,
    member_exports: []const Sym?,
    parents_cache: std.AutoHashMap(ExprId, Parent),

    static fn init(allocator: std.mem.Allocator): DeadZoneContext {
        return DeadZoneContext{
            hoists_classes: false, has_modules: false,
            exprs: [], stmts: [], pat_parents: [], var_stmts: [], var_ends: [],
            prop_owners: [], pat_prop_values: [], pat_elem_pats: [], case_stmts: [],
            enum_member_stmts: [], module_stmts: [], enum_decl_stmts: [], import_equals_stmts: [],
            class_owners: [], members: [], fn_owners: [], fn_classes: [], symbols: [],
            export_initial_states: [], export_may_run_before: [], member_exports: [],
            parents_cache: std.AutoHashMap(ExprId, Parent).init(allocator),
        };
    }

    ~init() { _.parents_cache.deinit(); }

    fn pattern_owner(initial: PatId): Parent {
        let pattern = initial;
        while (true) {
            switch (_.pat_parents[pattern]) {
                .Prop, .Elem => |outer| pattern = outer,
                .Var => |d| return Parent{ VarInit: d },
                .Param => |p| return Parent{ ParamDefault: p },
                .None => return .None,
            }
        }
    }

    fn parent_above_expressions(*_, expression: ExprId): Parent! {
        const LONG: usize = 32;
        let node = expression;
        let steps: usize = 0;
        let above: Parent = .None;
        while (true) {
            if (cached := _.parents_cache.get(node)) { above = cached; break; }
            const p = _.exprs[node].parent;
            switch (p) {
                .Expr => |outer| { node = outer; steps += 1; },
                else => { above = p; break; },
            }
        }
        if (steps >= LONG) {
            let cur = expression;
            let i: usize = 0;
            while (i < steps) : (i += 1) {
                _.parents_cache.put(cur, above)?;
                switch (_.exprs[cur].parent) { .Expr => |outer| cur = outer, else => break }
            }
        }
        return above;
    }

    fn class_parent(class_id: ClassId): Parent {
        return switch (_.class_owners[class_id]) {
            .Stmt => |s| Parent{ Stmt: s },
            .Expr => |e| Parent{ Expr: e },
        };
    }

    fn member_parent(member: MemberId): Parent {
        if (cid := _.members[member].owner_class) return _.class_parent(cid);
        return .None;
    }

    fn inline_parent(*_, node: Parent): Parent! {
        return switch (node) {
            .Expr => |e| _.parent_above_expressions(e)?,
            .Stmt => |s| _.stmts[s].parent,
            .VarInit => |d| Parent{ Stmt: _.var_stmts[d] },
            .Prop, .PropKey, .MethodKey => |p| Parent{ Expr: _.prop_owners[p] },
            .PatPropDefault, .PatKey => |p| _.pattern_owner(_.pat_prop_values[p]),
            .PatElemDefault => |el| _.pattern_owner(_.pat_elem_pats[el]),
            .Case => |c| Parent{ Stmt: _.case_stmts[c] },
            .EnumInit => |m| if (s := _.enum_member_stmts[m]) Parent{ Stmt: s } else .None,
            .Module => |ns| Parent{ Stmt: _.module_stmts[ns] },
            .ClassExtends, .ClassDecorator => |c| _.class_parent(c),
            .MemberKey, .MemberDecorator => |m| _.member_parent(m),
            .MemberInit => |m| if (_.members[m].is_static) _.member_parent(m) else .None,
            .FnBody => |f| switch (_.fn_owners[f]) {
                .Member => |m| if (_.members[m].kind == .StaticBlock) _.member_parent(m) else .None,
                .Other => .None,
            },
            .ParamDefault, .ParamDecorator, .File, .None => .None,
        };
    }

    fn runs_inline_in(*_, read: ExprId, container: Parent): bool! {
        let node = _.parent_above_expressions(read)?;
        while (node != .None && !parent_eql(node, container)) {
            node = _.inline_parent(node)?;
        }
        return node != .None;
    }

    fn runs_in_static_initializer(*_, read: ExprId, class_id: ClassId): bool! {
        let node = _.parent_above_expressions(read)?;
        while (node != .None) {
            const parent = _.inline_parent(node)?;
            const node_class: ClassId? = switch (node) {
                .ClassExtends, .ClassDecorator => |c| c,
                .MemberKey, .MemberDecorator, .MemberInit => |m| _.members[m].owner_class,
                .FnBody => |f| _.fn_classes[f],
                else => null,
            };
            if (nc := node_class) {
                if (nc == class_id) return parent != .None && (node == .MemberInit || node == .FnBody);
            }
            node = parent;
        }
        return false;
    }

    fn declaration_statement(declaration: Decl): DeclStmtSpan? {
        let stmt: StmtId = NO_STMT;
        switch (declaration) {
            .Var, .Require => |name| switch (_.pattern_owner(name)) {
                .VarInit => |d| return DeclStmtSpan{ stmt: _.var_stmts[d], end: _.var_ends[d] },
                else => return null,
            },
            .Class => |c| switch (_.class_owners[c]) { .Stmt => |s| stmt = s, .Expr => return null },
            .Enum => |d| stmt = _.enum_decl_stmts[d],
            .Module => |ns| stmt = _.module_stmts[ns],
            .ImportEquals => |alias| stmt = _.import_equals_stmts[alias],
            .ExportExpr => |s| stmt = s,
            .Other => return null,
        }
        if (stmt == NO_STMT) return null;
        return DeclStmtSpan{ stmt: stmt, end: _.stmts[stmt].end };
    }

    fn is_initialized_at(*_, read: ExprId, symbol: SymbolId): bool! {
        return switch (_.symbols[symbol].initial_state) {
            .Undefined, .Initialized => true,
            .Uninitialized => _.has_initializer_run_at(read, symbol)?,
        };
    }

    fn has_initializer_run_at(*_, read: ExprId, symbol: SymbolId): bool! {
        const info = _.symbols[symbol];
        if (info.stability == .ContainerMember) return true;
        if (info.kind == .Import) return _.is_import_initialized(symbol);
        const declaration = info.init_decl ?? return false;
        if (info.kind == .ClassInnerName && declaration == .Class) {
            return _.runs_in_static_initializer(read, declaration.Class)?;
        }
        const span = _.declaration_statement(declaration) ?? return false;
        const container = _.stmts[span.stmt].parent;
        let is_loop_var = false;
        if (container == .Stmt) {
            if (left := _.stmts[container.Stmt].is_for_in_or_of_left) is_loop_var = left == span.stmt;
        }
        const is_declared_earlier = span.end <= _.exprs[read].pos
            || (_.hoists_classes && container == .File && _.stmts[span.stmt].is_moved_to_file_start);
        return is_declared_earlier && !is_loop_var && _.runs_inline_in(read, container)?;
    }

    fn is_export_initialized(export_sym: Sym): bool {
        return switch (_.export_initial_states[export_sym.id]) {
            .Undefined, .Initialized => true,
            .Uninitialized => !_.has_modules || !_.export_may_run_before[export_sym.file],
        };
    }

    fn is_import_initialized(symbol: SymbolId): bool {
        if (!_.has_modules) return true;
        if (exp := _.symbols[symbol].import_export) return _.is_export_initialized(exp);
        return true;
    }

    fn is_member_initialized(member: ExprId): bool {
        if (!_.has_modules) return true;
        if (exp := _.member_exports[member]) return _.is_export_initialized(exp);
        return true;
    }

    fn reads_only_initialized_names(*_, allocator: std.mem.Allocator, expression: ExprId): bool! {
        if (_.exprs[expression].is_ident) return _.is_name_initialized(expression)?;
        let stack = std.array_list.Managed(ExprId).init(allocator);
        defer stack.deinit();
        stack.append(expression)?;
        while (stack.items.len > 0) {
            const cur = stack.pop().?;
            const node = _.exprs[cur];
            if (node.is_dead) continue;
            let ok = true;
            if (node.is_ident) {
                ok = !node.is_evaluated_ident || _.is_name_initialized(cur)?;
            } else if (node.is_member_access) {
                ok = _.is_member_initialized(cur);
            }
            if (!ok) return false;
            stack.appendSlice(node.children)?;
        }
        return true;
    }

    fn is_name_initialized(*_, name: ExprId): bool! {
        return switch (_.exprs[name].binding) {
            .Symbol => |sym| _.is_initialized_at(name, sym)?,
            .Arguments, .CommonJs, .Free => true,
        };
    }
}

fn parent_eql(a: Parent, b: Parent): bool {
    if (std.meta.activeTag(a) != std.meta.activeTag(b)) return false;
    return switch (a) {
        .Expr => |v| v == b.Expr,
        .Stmt => |v| v == b.Stmt,
        .VarInit => |v| v == b.VarInit,
        .File, .None => true,
        else => false,
    };
}
