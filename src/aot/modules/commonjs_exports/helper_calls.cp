// Source: bun-v1.5.0 src/aot/modules/commonjs_exports/helper_calls.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import load_proj from "../../load/project.cp";
import mod_desc from "../written_descriptor.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const FileId = load_proj.FileId;
pub const WrittenDescriptor = mod_desc.WrittenDescriptor;
pub const DescribedPart = mod_desc.DescribedPart;
pub const HirDescView = mod_desc.HirFileView;
pub const DecisionsDescView = mod_desc.DecisionsView;

pub const Atom = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const PropId = u32;
pub const FnId = u32;
pub const SymbolId = u32;
pub const CallSiteId = u32;
pub const VarDeclId = u32;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const STMT_NONE: StmtId = 0xFFFF_FFFF;
pub const KNOWN_ES_MODULE: Atom = 1;

pub enum KnownMarker: u8 { Present = 0, Absent = 1, }
pub struct StoredGetter { name: Atom, statement: StmtId, getter: ExprId, is_enumerable: bool, }
pub struct StoredValue { name: Atom, statement: StmtId, value: ExprId, }
pub struct StoredAllOf { statement: StmtId, site: u32?, }
pub union(enum) StoredName {
    Getter: StoredGetter,
    Value: StoredValue,
    AllOf: StoredAllOf,

    fn name(): Atom? {
        return switch (_) {
            .Getter g => g.name,
            .Value v => v.name,
            .AllOf => null,
        };
    }
}

pub enum Helper: u8 {
    Export = 0,
    ExportStar = 1,
    ReExport = 2,
    CreateBinding = 3,
    MarkAsModule = 4,
    Other = 5,
}

pub enum Shape: u8 {
    ExportGettersOfLiteral = 0,
    ExportGettersIfMissing = 1,
    ExportMarksModuleAndDefinesGetters = 2,
    CreateBindingDefinesGetter = 3,
    ToCommonJsCopiesOntoNewMarkedObject = 4,
    ExportStar = 5,
    ReExport = 6,
    MarkAsModule = 7,
    Other = 8,

    fn helper(): Helper {
        return switch (_) {
            .ExportGettersOfLiteral, .ExportGettersIfMissing, .ExportMarksModuleAndDefinesGetters => .Export,
            .ExportStar => .ExportStar,
            .ReExport => .ReExport,
            .CreateBindingDefinesGetter => .CreateBinding,
            .MarkAsModule => .MarkAsModule,
            .ToCommonJsCopiesOntoNewMarkedObject, .Other => .Other,
        };
    }
}

pub struct KnownFunctionInfo { shape: Shape, functions: []const FnId, }
pub enum Chain: u8 { No = 0, Optional = 1, }
pub enum FnKind: u8 { Decl = 0, Expr = 1, Arrow = 2, Method = 3, }
pub enum PropKind: u8 {
    Init = 0,
    Shorthand = 1,
    Method = 2,
    Getter = 3,
    Setter = 4,
    Spread = 5,
}

pub union(enum) PropKey { Name: Atom, None: void, Private: Atom, Computed: ExprId, }
pub struct PropInfo { kind: PropKind, key: PropKey, value: ExprId, }
pub struct AssignInfo { is_plain: bool, target: ExprId, value: ExprId, }
pub union(enum) ExprKind {
    Ident: Atom,
    Call: CallSiteId,
    Spread: void,
    Fn: FnId,
    Object: []const PropId,
    Assign: AssignInfo,
    Other: void,
}

pub union(enum) StmtKind { Expr: ExprId, ExportAssign: ExprId, Other: void, }
pub union(enum) Parent { File: void, Expr: ExprId, Stmt: StmtId, VarInit: VarDeclId, Other: void, }
pub enum CommonJsVariable: u8 { Exports = 0, Require = 1, Module = 2, }
pub union(enum) Binding {
    Symbol: SymbolId,
    CommonJs: CommonJsVariable,
    Other: void,

    fn eql(other: Binding): bool {
        return std.meta.eql(_, other);
    }
}

pub union(enum) BindingInitializer { Expression: ExprId, Other: void, }
pub union(enum) ConstantVal { Boolean: bool, String: Atom, Undefined: void, Other: void, }
pub struct CallInfo { callee: ExprId, args: []const ExprId, chain: Chain, }
pub struct ExprSpan { pos: u32, end: u32, }
pub struct StmtSpan { start: u32, end: u32, }
pub struct EmptyObjectInfo { symbol: SymbolId, created_at: u32, }
pub struct PlainCallInfo { callee: ExprId, args: []const ExprId, }
pub struct ParentInfo { outermost: ExprId, parent: Parent, }
pub struct LiteralEntry { pos: u32, shape: Shape, literal: ExprId, }

fn lessThanLiteralEntry(ctx: void, a: LiteralEntry, b: LiteralEntry): bool {
    * = ctx;
    return a.pos < b.pos;
}

pub struct HelperCallView {
    ctx: *!?,
    has_inner: bool,
    desc_hir: *const HirDescView,
    desc_decisions: *const DecisionsDescView,
    expr_count_fn: *const fn (*!?, FileId): u32,
    expr_kind_fn: *const fn (*!?, FileId, ExprId): ExprKind,
    expr_span_fn: *const fn (*!?, FileId, ExprId): ExprSpan,
    stmt_kind_fn: *const fn (*!?, FileId, StmtId): StmtKind,
    stmt_span_fn: *const fn (*!?, FileId, StmtId): StmtSpan,
    call_info_fn: *const fn (*!?, FileId, CallSiteId): CallInfo,
    prop_info_fn: *const fn (*!?, FileId, PropId): PropInfo,
    fn_kind_fn: *const fn (*!?, FileId, FnId): FnKind,
    fn_owner_expr_fn: *const fn (*!?, FileId, FnId): ExprId?,
    skip_type_assertions_fn: *const fn (*!?, FileId, ExprId): ExprId,
    type_assertion_operand_fn: *const fn (*!?, FileId, ExprId): ExprId?,
    parent_of_expr_fn: *const fn (*!?, FileId, ExprId): Parent,
    parent_of_stmt_fn: *const fn (*!?, FileId, StmtId): Parent,
    var_stmt_fn: *const fn (*!?, FileId, VarDeclId): StmtId,
    member_key_object_fn: *const fn (*!?, FileId, ExprId): ExprId?,
    binding_fn: *const fn (*!?, FileId, ExprId): Binding,
    is_evaluated_ident_fn: *const fn (*!?, FileId, ExprId): bool,
    is_stable_binding_fn: *const fn (*!?, FileId, SymbolId): bool,
    is_visible_to_eval_fn: *const fn (*!?, FileId, SymbolId): bool,
    binding_initializer_fn: *const fn (*!?, FileId, SymbolId): BindingInitializer,
    locked_builtin_fn: *const fn (*!?, FileId, ExprId): BuiltinId?,
    builtin_of_expr_fn: *const fn (*!?, FileId, ExprId): BuiltinId?,
    find_helper_fn: *const fn (*!?, FileId, ExprId): KnownFunctionInfo?,
    names_inner_exports_fn: *const fn (*!?, FileId, ExprId): bool,
    constant_fn: *const fn (*!?, FileId, ExprId): ConstantVal?,
    is_plain_name_fn: *const fn (*!?, Atom): bool,
    is_free_require_fn: *const fn (*!?, FileId, ExprId): bool,
    may_replace_require_fn: *const fn (*!?, FileId): bool,
    import_site_of_require_fn: *const fn (*!?, FileId, ExprId): u32?,
    wrapped_body_of_call_fn: *const fn (*!?, FileId, ExprId): FnId?,
    is_dead_expr_fn: *const fn (*!?, FileId, ExprId): bool,
    is_implicitly_read_fn: *const fn (*!?, FileId, SymbolId): bool,
}

pub struct CallReader {
    allocator: std.mem.Allocator,
    view: *const HelperCallView,
    file: FileId,
    statement: StmtId,
    names: *std.array_list.Managed(StoredName),
    marker: *KnownMarker?,

    fn readCall(*_, node: ExprId): bool! {
        const plain = (_.findPlainCall(node)) ?? return false;
        const stmt_opt = _.findExpressionStatement(node);
        const is_own_stmt = stmt_opt != null && stmt_opt.? == _.statement;
        if (!is_own_stmt) {
            return _.readToCommonJs(node, plain.callee, plain.args);
        }
        if (builtin := _.findLockedBuiltin(plain.callee)) {
            if (builtin == .ObjectDefineProperty || builtin == .ReflectDefineProperty) {
                return _.readDefineProperty(plain.args);
            }
            if (builtin == .ObjectAssign) {
                return _.readObjectAssign(plain.args);
            }
            return false;
        }
        const known_opt = _.view.find_helper_fn(_.view.ctx, _.file, plain.callee);
        if (known_opt == null) {
            if (_.mayBeStarOfLibrary(plain.callee)) {
                return _.readExportStar(plain.args);
            }
            return false;
        }
        const known = known_opt.?;
        return switch (known.shape.helper()) {
            .Export => _.readExport(known.shape, plain.args),
            .ExportStar => _.readExportStar(plain.args),
            .ReExport => _.readReExport(plain.args),
            .CreateBinding => _.readCreateBinding(known, plain.args),
            .MarkAsModule => _.readMarkAsModule(plain.args),
            .Other => false,
        };
    }

    fn parent(expression: ExprId): ParentInfo {
        let outermost = expression;
        while (true) {
            const p = _.view.parent_of_expr_fn(_.view.ctx, _.file, outermost);
            switch (p) {
                .Expr user => {
                    if (op := _.view.type_assertion_operand_fn(_.view.ctx, _.file, user)) {
                        if (op == outermost) {
                            outermost = user;
                            continue;
                        }
                    }
                    return ParentInfo{ outermost: outermost, parent: p };
                },
                .File, .Stmt, .VarInit, .Other => return ParentInfo{ outermost: outermost, parent: p },
            }
        }
    }

    fn findExpressionStatement(expression: ExprId): StmtId? {
        return switch (_.parent(expression).parent) {
            .Stmt holder => {
                if (holder == STMT_NONE) return null;
                return switch (_.view.stmt_kind_fn(_.view.ctx, _.file, holder)) {
                    .Expr => holder,
                    .ExportAssign, .Other => null,
                };
            },
            .File, .Expr, .VarInit, .Other => null,
        };
    }

    fn isTopLevelStatement(expression: ExprId): bool {
        const stmt = (_.findExpressionStatement(expression)) ?? return false;
        return switch (_.view.parent_of_stmt_fn(_.view.ctx, _.file, stmt)) {
            .File => true,
            .Expr, .Stmt, .VarInit, .Other => false,
        };
    }

    fn findPlainCall(node: ExprId): PlainCallInfo? {
        if (node == EXPR_NONE) return null;
        const site: CallSiteId = switch (_.view.expr_kind_fn(_.view.ctx, _.file, node)) {
            .Call c => c,
            .Ident, .Spread, .Fn, .Object, .Assign, .Other => return null,
        };
        const call = _.view.call_info_fn(_.view.ctx, _.file, site);
        if (call.chain != .No) return null;
        for (arg of call.args) {
            switch (_.view.expr_kind_fn(_.view.ctx, _.file, arg)) {
                .Spread => return null,
                .Ident, .Call, .Fn, .Object, .Assign, .Other => {},
            }
        }
        return PlainCallInfo{ callee: call.callee, args: call.args };
    }

    fn findLockedBuiltin(callee: ExprId): BuiltinId? {
        const skipped = _.view.skip_type_assertions_fn(_.view.ctx, _.file, callee);
        return _.view.locked_builtin_fn(_.view.ctx, _.file, skipped);
    }

    fn mayBeStarOfLibrary(callee: ExprId): bool {
        const skipped = _.view.skip_type_assertions_fn(_.view.ctx, _.file, callee);
        const obj_raw = (_.view.member_key_object_fn(_.view.ctx, _.file, skipped)) ?? return false;
        const obj = _.view.skip_type_assertions_fn(_.view.ctx, _.file, obj_raw);
        const is_ident = switch (_.view.expr_kind_fn(_.view.ctx, _.file, obj)) {
            .Ident => true,
            .Call, .Spread, .Fn, .Object, .Assign, .Other => false,
        };
        if (!is_ident) return false;
        const holder: SymbolId = switch (_.view.binding_fn(_.view.ctx, _.file, obj)) {
            .Symbol s => s,
            .CommonJs, .Other => return false,
        };
        if (!_.view.is_stable_binding_fn(_.view.ctx, _.file, holder)) return false;
        return switch (_.view.binding_initializer_fn(_.view.ctx, _.file, holder)) {
            .Expression loaded => _.findSiteOfRequire(loaded) != null,
            .Other => false,
        };
    }

    fn isExportsObject(expression: ExprId): bool {
        const expr = _.view.skip_type_assertions_fn(_.view.ctx, _.file, expression);
        if (_.view.has_inner) {
            return _.view.names_inner_exports_fn(_.view.ctx, _.file, expr);
        }
        const is_ident = switch (_.view.expr_kind_fn(_.view.ctx, _.file, expr)) {
            .Ident => true,
            .Call, .Spread, .Fn, .Object, .Assign, .Other => false,
        };
        const is_cjs_exports = is_ident && switch (_.view.binding_fn(_.view.ctx, _.file, expr)) {
            .CommonJs v => v == .Exports,
            .Symbol, .Other => false,
        };
        const builtin = _.view.builtin_of_expr_fn(_.view.ctx, _.file, expr);
        const is_mod_exports = builtin != null && builtin.? == .ModuleObjectExports;
        return is_cjs_exports || is_mod_exports;
    }

    fn findConstant(expression: ExprId): ConstantVal? {
        const expr = _.view.skip_type_assertions_fn(_.view.ctx, _.file, expression);
        return _.view.constant_fn(_.view.ctx, _.file, expr);
    }

    fn isTrueConstant(value: ExprId): bool {
        const c = (_.findConstant(value)) ?? return false;
        return switch (c) {
            .Boolean b => b,
            .String, .Undefined, .Other => false,
        };
    }

    fn findPlainName(key: ExprId): Atom? {
        const c = (_.findConstant(key)) ?? return null;
        return switch (c) {
            .String name => if (_.view.is_plain_name_fn(_.view.ctx, name)) name else null,
            .Boolean, .Undefined, .Other => null,
        };
    }

    fn findNameOfProperty(property: PropId): Atom? {
        const info = _.view.prop_info_fn(_.view.ctx, _.file, property);
        return switch (info.key) {
            .Name name => if (_.view.is_plain_name_fn(_.view.ctx, name)) name else null,
            .None, .Private, .Computed => null,
        };
    }

    fn isMethod(value: ExprId): bool {
        return switch (_.view.expr_kind_fn(_.view.ctx, _.file, value)) {
            .Fn func => _.view.fn_kind_fn(_.view.ctx, _.file, func) == .Method,
            .Ident, .Call, .Spread, .Object, .Assign, .Other => false,
        };
    }

    fn mayAlreadyExist(name: Atom): bool {
        for (entry of _.names.items) {
            if (stored := entry.name()) {
                if (stored == name) return true;
            } else {
                return true;
            }
        }
        return false;
    }

    fn addGetter(*_, name: Atom, getter: ExprId, is_enumerable: bool): bool! {
        const written = _.view.skip_type_assertions_fn(_.view.ctx, _.file, getter);
        const is_fn = switch (_.view.expr_kind_fn(_.view.ctx, _.file, written)) {
            .Fn => true,
            .Ident, .Call, .Spread, .Object, .Assign, .Other => false,
        };
        if (!is_fn) return false;
        _.names.append(StoredName{
            Getter: StoredGetter{
                name: name,
                statement: _.statement,
                getter: getter,
                is_enumerable: is_enumerable,
            },
        })?;
        return true;
    }

    fn addGettersOfLiteral(*_, shape: Shape, literal: ExprId): bool! {
        const skipped = _.view.skip_type_assertions_fn(_.view.ctx, _.file, literal);
        const props: []const PropId = switch (_.view.expr_kind_fn(_.view.ctx, _.file, skipped)) {
            .Object p => p,
            .Ident, .Call, .Spread, .Fn, .Assign, .Other => return false,
        };
        _.names.ensureUnusedCapacity(props.len)?;
        for (id of props) {
            const prop = _.view.prop_info_fn(_.view.ctx, _.file, id);
            const is_getter = if (shape == .ExportGettersOfLiteral)
                prop.kind == .Getter
            else
                (prop.kind == .Init || prop.kind == .Method);
            if (!is_getter) return false;
            const name = (_.findNameOfProperty(id)) ?? return false;
            if (!_.addGetter(name, prop.value, true)?) return false;
        }
        return true;
    }

    fn addValuesOfLiteral(*_, props: []const PropId): bool! {
        _.names.ensureUnusedCapacity(props.len)?;
        for (id of props) {
            const prop = _.view.prop_info_fn(_.view.ctx, _.file, id);
            if (prop.kind != .Init && prop.kind != .Shorthand) return false;
            const name = (_.findNameOfProperty(id)) ?? return false;
            _.names.append(StoredName{
                Value: StoredValue{
                    name: name,
                    statement: _.statement,
                    value: prop.value,
                },
            })?;
        }
        return true;
    }

    fn findSiteOfRequire(source: ExprId): u32? {
        const skipped = _.view.skip_type_assertions_fn(_.view.ctx, _.file, source);
        const site: CallSiteId = switch (_.view.expr_kind_fn(_.view.ctx, _.file, skipped)) {
            .Call c => c,
            .Ident, .Spread, .Fn, .Object, .Assign, .Other => return null,
        };
        const call = _.view.call_info_fn(_.view.ctx, _.file, site);
        const callee = _.view.skip_type_assertions_fn(_.view.ctx, _.file, call.callee);
        if (call.chain != .No || !_.view.is_free_require_fn(_.view.ctx, _.file, callee) || _.view.may_replace_require_fn(_.view.ctx, _.file)) {
            return null;
        }
        return _.view.import_site_of_require_fn(_.view.ctx, _.file, skipped);
    }

    fn addAllOf(*_, source: ExprId): bool! {
        const loads_inner = _.view.has_inner && _.view.wrapped_body_of_call_fn(_.view.ctx, _.file, source) != null;
        let site_opt: u32? = null;
        if (!loads_inner) {
            if (s := _.findSiteOfRequire(source)) {
                site_opt = s;
            } else {
                return false;
            }
        }
        _.names.append(StoredName{
            AllOf: StoredAllOf{
                statement: _.statement,
                site: site_opt,
            },
        })?;
        return true;
    }

    fn readDefineProperty(*_, arguments: []const ExprId): bool! {
        if (arguments.len != 3) return false;
        const object = arguments[0];
        const key = arguments[1];
        const descriptor = arguments[2];
        if (!_.isExportsObject(object)) return false;
        const name = (_.findPlainName(key)) ?? return false;
        const written = (WrittenDescriptor.read(_.view.desc_hir, _.view.desc_decisions, descriptor)) ?? return false;
        return switch (written.part) {
            .Accessor acc => {
                if (acc.setter != null) return false;
                const getter = acc.getter ?? return false;
                let is_enum = false;
                if (e := written.is_enumerable) {
                    is_enum = e;
                } else if (_.mayAlreadyExist(name)) {
                    return false;
                }
                return _.addGetter(name, getter, is_enum);
            },
            .Data data => {
                const value = data.value ?? return false;
                if (name == KNOWN_ES_MODULE) {
                    if (_.isTrueConstant(value)) {
                        _.marker.* = .Present;
                    } else {
                        _.marker.* = null;
                    }
                    return true;
                }
                if (_.isMethod(value)) return false;
                _.names.append(StoredName{
                    Value: StoredValue{
                        name: name,
                        statement: _.statement,
                        value: value,
                    },
                })?;
                return true;
            },
        };
    }

    fn readObjectAssign(*_, arguments: []const ExprId): bool! {
        if (arguments.len == 0) return false;
        if (!_.isExportsObject(arguments[0])) return false;
        let i: usize = 1;
        while (i < arguments.len) : (i += 1) {
            const skipped = _.view.skip_type_assertions_fn(_.view.ctx, _.file, arguments[i]);
            switch (_.view.expr_kind_fn(_.view.ctx, _.file, skipped)) {
                .Object props => {
                    if (!_.addValuesOfLiteral(props)?) return false;
                },
                .Ident, .Call, .Spread, .Fn, .Assign, .Other => {
                    if (!_.addAllOf(arguments[i])?) return false;
                    _.marker.* = null;
                },
            }
        }
        return true;
    }

    fn readExport(*_, shape: Shape, arguments: []const ExprId): bool! {
        if (arguments.len != 2) return false;
        if (!_.isExportsObject(arguments[0])) return false;
        const first = _.names.items.len;
        if (!_.addGettersOfLiteral(shape, arguments[1])?) return false;
        if (shape == .ExportGettersIfMissing) {
            let ai: usize = first;
            while (ai < _.names.items.len) : (ai += 1) {
                const added_name = _.names.items[ai].name();
                let bi: usize = 0;
                while (bi < first) : (bi += 1) {
                    const prev_name = _.names.items[bi].name();
                    if (prev_name == null) return false;
                    if (pn := prev_name) {
                        if (an := added_name) {
                            if (pn == an) return false;
                        }
                    }
                }
            }
        }
        if (shape == .ExportMarksModuleAndDefinesGetters) {
            _.marker.* = .Present;
        }
        return true;
    }

    fn readExportStar(*_, arguments: []const ExprId): bool! {
        if (arguments.len != 2) return false;
        if (!_.isExportsObject(arguments[1])) return false;
        return _.addAllOf(arguments[0]);
    }

    fn readReExport(*_, arguments: []const ExprId): bool! {
        if (arguments.len != 2 && arguments.len != 3) return false;
        const is_first_exports = _.isExportsObject(arguments[0]);
        const is_third_exports = arguments.len == 3 && _.isExportsObject(arguments[2]);
        if (!is_first_exports && !is_third_exports) return false;
        return _.addAllOf(arguments[1]);
    }

    fn readCreateBinding(*_, known: KnownFunctionInfo, arguments: []const ExprId): bool! {
        if (arguments.len != 3 && arguments.len != 4) return false;
        if (known.shape != .CreateBindingDefinesGetter || known.functions.len != 2) return false;
        const getter_expr = (_.view.fn_owner_expr_fn(_.view.ctx, _.file, known.functions[1])) ?? return false;
        if (!_.isExportsObject(arguments[0]) || _.isExportsObject(arguments[1])) return false;
        let name_expr = arguments[2];
        if (arguments.len == 4) {
            const c = _.findConstant(arguments[3]);
            const is_undef = if (cv := c) switch (cv) {
                .Undefined => true,
                .Boolean, .String, .Other => false,
            } else false;
            if (!is_undef) {
                name_expr = arguments[3];
            }
        }
        const name = (_.findPlainName(name_expr)) ?? return false;
        return _.addGetter(name, getter_expr, true);
    }

    fn readMarkAsModule(*_, arguments: []const ExprId): bool! {
        if (arguments.len != 1) return false;
        if (!_.isExportsObject(arguments[0])) return false;
        _.marker.* = .Present;
        return true;
    }

    fn isStoredAsExports(call: ExprId): bool {
        const info = _.parent(call);
        return switch (info.parent) {
            .Expr user => {
                if (user == EXPR_NONE) return false;
                return switch (_.view.expr_kind_fn(_.view.ctx, _.file, user)) {
                    .Assign assign => assign.is_plain && assign.value == info.outermost && _.isExportsObject(assign.target),
                    .Ident, .Call, .Spread, .Fn, .Object, .Other => false,
                };
            },
            .Stmt user => {
                if (user == STMT_NONE) return false;
                return switch (_.view.stmt_kind_fn(_.view.ctx, _.file, user)) {
                    .ExportAssign => true,
                    .Expr, .Other => false,
                };
            },
            .File, .VarInit, .Other => false,
        };
    }

    fn findNewEmptyObject(name_expr: ExprId): EmptyObjectInfo? {
        const expr = _.view.skip_type_assertions_fn(_.view.ctx, _.file, name_expr);
        const is_ident = switch (_.view.expr_kind_fn(_.view.ctx, _.file, expr)) {
            .Ident => true,
            .Call, .Spread, .Fn, .Object, .Assign, .Other => false,
        };
        if (!is_ident) return null;
        const symbol: SymbolId = switch (_.view.binding_fn(_.view.ctx, _.file, expr)) {
            .Symbol s => s,
            .CommonJs, .Other => return null,
        };
        const value: ExprId = switch (_.view.binding_initializer_fn(_.view.ctx, _.file, symbol)) {
            .Expression v => v,
            .Other => return null,
        };
        const skipped_val = _.view.skip_type_assertions_fn(_.view.ctx, _.file, value);
        const props: []const PropId = switch (_.view.expr_kind_fn(_.view.ctx, _.file, skipped_val)) {
            .Object p => p,
            .Ident, .Call, .Spread, .Fn, .Assign, .Other => return null,
        };
        const decl: VarDeclId = switch (_.view.parent_of_expr_fn(_.view.ctx, _.file, value)) {
            .VarInit d => d,
            .File, .Expr, .Stmt, .Other => return null,
        };
        const stmt = _.view.var_stmt_fn(_.view.ctx, _.file, decl);
        const at_file = switch (_.view.parent_of_stmt_fn(_.view.ctx, _.file, stmt)) {
            .File => true,
            .Expr, .Stmt, .VarInit, .Other => false,
        };
        if (props.len == 0 && _.view.is_stable_binding_fn(_.view.ctx, _.file, symbol) && !_.view.is_visible_to_eval_fn(_.view.ctx, _.file, symbol) && at_file) {
            return EmptyObjectInfo{
                symbol: symbol,
                created_at: _.view.expr_span_fn(_.view.ctx, _.file, value).end,
            };
        }
        return null;
    }

    fn readToCommonJs(*_, node: ExprId, callee: ExprId, arguments: []const ExprId): bool! {
        if (arguments.len != 1 || _.view.has_inner) return false;
        const known = (_.view.find_helper_fn(_.view.ctx, _.file, callee)) ?? return false;
        if (known.shape != .ToCommonJsCopiesOntoNewMarkedObject || !_.isStoredAsExports(node)) return false;
        const empty_obj = (_.findNewEmptyObject(arguments[0])) ?? return false;
        const node_span = _.view.expr_span_fn(_.view.ctx, _.file, node);
        if (node_span.pos < empty_obj.created_at || _.view.is_implicitly_read_fn(_.view.ctx, _.file, empty_obj.symbol)) {
            return false;
        }
        const copy_span = _.view.stmt_span_fn(_.view.ctx, _.file, _.statement);
        const copied_binding = Binding{ Symbol: empty_obj.symbol };
        let literals = std.array_list.Managed(LiteralEntry).init(_.allocator);
        defer literals.deinit();

        const expr_count = _.view.expr_count_fn(_.view.ctx, _.file);
        let mention: u32 = 0;
        while (mention < expr_count) : (mention += 1) {
            if (!_.view.is_evaluated_ident_fn(_.view.ctx, _.file, mention)) continue;
            if (!_.view.binding_fn(_.view.ctx, _.file, mention).eql(copied_binding)) continue;
            if (_.view.is_dead_expr_fn(_.view.ctx, _.file, mention)) continue;
            const pinfo = _.parent(mention);
            const user: ExprId = switch (pinfo.parent) {
                .Expr u => u,
                .File, .Stmt, .VarInit, .Other => return false,
            };
            if (user == node) continue;
            const call = (_.findPlainCall(user)) ?? return false;
            const user_span = _.view.expr_span_fn(_.view.ctx, _.file, user);
            if (call.args.len == 0 || call.args[0] != pinfo.outermost || user_span.pos < empty_obj.created_at || !_.isTopLevelStatement(user)) {
                return false;
            }
            const user_known = (_.view.find_helper_fn(_.view.ctx, _.file, call.callee)) ?? return false;
            const h = user_known.shape.helper();
            if (h == .Export && call.args.len == 2 && user_span.end <= copy_span.start) {
                literals.append(LiteralEntry{ pos: user_span.pos, shape: user_known.shape, literal: call.args[1] })?;
            } else if (h == .ReExport && user_span.pos >= copy_span.end) {
                // ReExport after copy is allowed
            } else {
                return false;
            }
        }
        const empty_ctx: void = undefined;
        std.sort.pdq(LiteralEntry, literals.items, empty_ctx, lessThanLiteralEntry);
        const first = _.names.items.len;
        for (entry of literals.items) {
            if (!_.addGettersOfLiteral(entry.shape, entry.literal)?) return false;
        }
        let ci: usize = first;
        while (ci < _.names.items.len) : (ci += 1) {
            if (nm := _.names.items[ci].name()) {
                if (nm == KNOWN_ES_MODULE) return false;
            }
        }
        _.marker.* = .Present;
        return true;
    }
}

pub fn lookAtCall(
    allocator: std.mem.Allocator,
    view: *const HelperCallView,
    file: FileId,
    object_escapes: bool,
    statement: StmtId,
    call: ExprId,
    names: *std.array_list.Managed(StoredName),
    marker: *KnownMarker?,
): bool! {
    if (object_escapes) return false;
    const saved_count = names.items.len;
    const saved_marker = marker.*;
    let reader = CallReader{
        allocator: allocator,
        view: view,
        file: file,
        statement: statement,
        names: names,
        marker: marker,
    };
    const is_understood = reader.readCall(call)?;
    if (!is_understood) {
        names.items.len = saved_count;
        marker.* = saved_marker;
    }
    return is_understood;
}
