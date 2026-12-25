// Source: bun-v1.5.0 src/aot/modules/known_members/stored_enums.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import load_proj from "../../load/project.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const FileId = load_proj.FileId;
pub const Atom = u32;
pub const SymbolId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const EnumId = u32;
pub const PatId = u32;
pub const ParamId = u32;
pub const VarDeclId = u32;
pub const CallSiteId = u32;
pub const EnumMemberId = u32;
pub struct Sym {
    file: FileId,
    id: SymbolId,
    fn eql(other: Sym): bool { return _.file == other.file && _.id == other.id; }
}

pub struct SymPair { holder: Sym, enumeration: Sym, }
pub struct SymbolExpr { symbol: SymbolId, expr: ExprId, }
fn lessThanSymbolExpr(ctx: void, a: SymbolExpr, b: SymbolExpr): bool {
    * = ctx;
    if (a.symbol != b.symbol) return a.symbol < b.symbol;
    return a.expr < b.expr;
}

pub union(enum) ModuleRef { File: FileId, Facade: FileId, Other: void, }
pub union(enum) ImportBinding { Variable: Sym, Other: void, }
pub union(enum) ExportBinding { Variable: Sym, Namespace: ModuleRef, Indirect: ModuleRef, Synthetic: void, }
pub struct ExportEntry { binding: ExportBinding, }
pub struct ImportEntry { symbol: SymbolId, binding: ImportBinding, }
pub struct MemberEntry { access: ExprId, binding: ImportBinding, }
pub struct SpelledModule { module: ModuleRef, }
pub struct SiteRange { start: u32, end: u32, }
pub union(enum) StoredSiteAnswer { Module: ModuleRef, Candidates: SiteRange, AllModules: void, Failed: void, Erased: void, }
pub struct SiteEntry { site_id: u32, answer: StoredSiteAnswer, }
pub struct FileRow {
    file: FileId,
    imports: []const ImportEntry,
    exports: []const ExportEntry,
    members: []const MemberEntry,
    namespace_values: []const ModuleRef,
    sites: []const SiteEntry,
    spellings: []const SpelledModule,
}

pub union(enum) Binding { Symbol: SymbolId, CommonJs: void, Arguments: void, Free: void, }
pub union(enum) BindingInitializer { Function: FnId, Expression: ExprId, Other: void, }
pub union(enum) Decl { Fn: void, Class: void, Enum: EnumId, Module: void, Param: PatId, Var: VarDeclId, Other: void }
pub union(enum) PatParent { Param: ParamId, Other: void }
pub union(enum) Parent { Expr: ExprId, VarInit: VarDeclId, ParamDefault: ParamId, Other: void }
pub struct ParentInfo { outermost: ExprId, parent: Parent }
pub enum FnKind: u8 { Decl = 0, Expr = 1, Arrow = 2, Method = 3 }
pub enum BinOp: u8 { And = 0, Or = 1, Nullish = 2, Comma = 3, Other = 4 }
pub struct DotExpr { obj: ExprId, name: Atom }
pub struct IndexExpr { obj: ExprId }
pub struct AssignExpr { target: ExprId, value: ExprId }
pub union(enum) ExprKind {
    Ident: Atom, Dot: DotExpr, Index: IndexExpr, Fn: FnId, Call: CallSiteId, New: CallSiteId,
    Array: void, Object: void, Class: void, This: void, Super: void, Assign: AssignExpr,
    Binary: BinOp, Cond: void, Await: void, Other: void,
}

pub struct MemberKeyName { obj: ExprId, name: Atom, }
pub struct EnumInfo { name: Atom, members: []const EnumMemberId, }
pub struct FunctionTarget { file: FileId, func: FnId, }
pub struct KnownObjectsView {
    ctx: *!?,
    rows: []const FileRow,
    find_row_fn: *const fn (*!?, FileId): (*const FileRow)?,
    follow_imports_fn: *const fn (*!?, Sym): Sym?,
    is_enum_fn: *const fn (*!?, FileId, SymbolId): bool,
    links_names_alone_fn: *const fn (*!?, u32): bool,
    find_enum_fn: *const fn (*!?, FileId, ExprId): Sym?,
    find_member_fn: *const fn (*!?, Sym, Atom): bool,
    member_binding_fn: *const fn (*!?, FileId, ExprId): ImportBinding?,
    find_parent_fn: *const fn (*!?, FileId, ExprId): ParentInfo,
    is_read_fn: *const fn (*!?, FileId, ExprId): bool,
    enum_count_fn: *const fn (*!?, FileId): u32,
    enum_info_fn: *const fn (*!?, FileId, EnumId): EnumInfo,
    enum_member_name_fn: *const fn (*!?, FileId, EnumMemberId): Atom,
    enum_decl_symbol_fn: *const fn (*!?, FileId, EnumId): SymbolId,
    expr_count_fn: *const fn (*!?, FileId): u32,
    expr_kind_fn: *const fn (*!?, FileId, ExprId): ExprKind,
    skip_type_assertions_fn: *const fn (*!?, FileId, ExprId): ExprId,
    member_key_name_fn: *const fn (*!?, FileId, ExprId): MemberKeyName?,
    binding_fn: *const fn (*!?, FileId, ExprId): Binding,
    is_evaluated_ident_fn: *const fn (*!?, FileId, ExprId): bool,
    initialized_binding_fn: *const fn (*!?, FileId, PatId): Binding,
    pat_is_ident_fn: *const fn (*!?, FileId, PatId): bool,
    var_decl_pat_fn: *const fn (*!?, FileId, VarDeclId): PatId,
    param_pat_fn: *const fn (*!?, FileId, ParamId): PatId,
    fn_param_at_fn: *const fn (*!?, FileId, FnId, usize): ParamId?,
    fn_kind_fn: *const fn (*!?, FileId, FnId): FnKind,
    function_of_this_fn: *const fn (*!?, FileId, ExprId): FnId?,
    call_args_fn: *const fn (*!?, FileId, CallSiteId): []const ExprId,
    call_callee_fn: *const fn (*!?, FileId, CallSiteId): ExprId,
    builtin_of_expr_fn: *const fn (*!?, FileId, ExprId): BuiltinId?,
    binding_initializer_fn: *const fn (*!?, FileId, SymbolId): BindingInitializer,
    first_decl_fn: *const fn (*!?, FileId, SymbolId): Decl?,
    pat_parent_fn: *const fn (*!?, FileId, PatId): PatParent,
    param_fn_fn: *const fn (*!?, FileId, ParamId): FnId,
    is_called_only_where_written_fn: *const fn (*!?, FileId, FnId): bool,
    atom_is_some_fn: *const fn (*!?, Atom): bool,
}

pub struct AtomSet {
    words: std.array_list.Managed(u64),
    static fn init(allocator: std.mem.Allocator): AtomSet {
        return AtomSet{ words: std.array_list.Managed(u64).init(allocator) };
    }
    ~init() { _.words.deinit(); }
    fn insert(*_, name: Atom)! {
        const word = (name as usize) / 64;
        while (_.words.items.len <= word) { _.words.append(0)?; }
        const shift: u6 = ((name % 64) as u6);
        _.words.items[word] |= (@as(u64, 1) << shift);
    }
    fn contains(name: Atom): bool {
        const word = (name as usize) / 64;
        if (word >= _.words.items.len) return false;
        const shift: u6 = ((name % 64) as u6);
        return ((_.words.items[word] >> shift) & 1) != 0;
    }
}

pub struct Search {
    allocator: std.mem.Allocator,
    members: *const KnownObjectsView,
    stored_into: std.AutoHashMap(Sym, void),
    handed_on: std.AutoHashMap(Sym, void),
    listed: std.AutoHashMap(Sym, void),
    held: std.AutoHashMap(SymPair, void),
    pending: std.array_list.Managed(SymPair),
    static fn init(allocator: std.mem.Allocator, members: *const KnownObjectsView): Search {
        return Search{
            allocator: allocator,
            members: members,
            stored_into: std.AutoHashMap(Sym, void).init(allocator),
            handed_on: std.AutoHashMap(Sym, void).init(allocator),
            listed: std.AutoHashMap(Sym, void).init(allocator),
            held: std.AutoHashMap(SymPair, void).init(allocator),
            pending: std.array_list.Managed(SymPair).init(allocator),
        };
    }
    ~init() {
        _.stored_into.deinit();
        _.handed_on.deinit();
        _.listed.deinit();
        _.held.deinit();
        _.pending.deinit();
    }
    fn isEnumVariable(variable: Sym): bool {
        const defined = (_.members.follow_imports_fn(_.members.ctx, variable)) ?? return false;
        return _.members.is_enum_fn(_.members.ctx, defined.file, defined.id);
    }
    fn bindsEnum(binding: ImportBinding): bool {
        return switch (binding) { .Variable v => _.isEnumVariable(v), .Other => false, };
    }
    fn listNamesOfEnums(allocator: std.mem.Allocator, row: *const FileRow): (std.AutoHashMap(SymbolId, void))! {
        let out = std.AutoHashMap(SymbolId, void).init(allocator);
        errdefer out.deinit();
        const count = _.members.enum_count_fn(_.members.ctx, row.file);
        let at: u32 = 0;
        while (at < count) : (at += 1) {
            const sym = _.members.enum_decl_symbol_fn(_.members.ctx, row.file, at);
            out.put(sym, {})?;
        }
        for (imp of row.imports) {
            if (_.bindsEnum(imp.binding)) {
                out.put(imp.symbol, {})?;
            }
        }
        return move out;
    }
    fn exportsEnum(module: ModuleRef): bool {
        const file: FileId = switch (module) { .File f => f, .Facade, .Other => return false, };
        const row = (_.members.find_row_fn(_.members.ctx, file)) ?? return false;
        for (exp of row.exports) {
            switch (exp.binding) {
                .Variable v => { if (_.isEnumVariable(v)) return true; },
                .Namespace, .Indirect, .Synthetic => {},
            }
        }
        return false;
    }
    fn handOnExports(*_, module: ModuleRef, seen: *std.AutoHashMap(FileId, void))! {
        const file: FileId = switch (module) {
            .File f => f,
            .Facade f => f,
            .Other => { return; },
        };
        if (seen.contains(file)) return;
        seen.put(file, {})?;
        const row = (_.members.find_row_fn(_.members.ctx, file)) ?? return;
        for (exp of row.exports) {
            switch (exp.binding) {
                .Variable v => {
                    if (defined := _.members.follow_imports_fn(_.members.ctx, v)) {
                        _.handed_on.put(defined, {})?;
                    }
                },
                .Namespace m => _.handOnExports(m, seen)?,
                .Indirect m => _.handOnExports(m, seen)?,
                .Synthetic => {},
            }
        }
    }
    fn handOnNamespaces(*_, row: *const FileRow, seen: *std.AutoHashMap(FileId, void))! {
        for (module of row.namespace_values) { _.handOnExports(module, seen)?; }
        for (site of row.sites) {
            if (_.members.links_names_alone_fn(_.members.ctx, site.site_id)) continue;
            switch (site.answer) {
                .Module m => _.handOnExports(m, seen)?,
                .Candidates range => {
                    let i: usize = range.start as usize;
                    const end: usize = range.end as usize;
                    while (i < end && i < row.spellings.len) : (i += 1) { _.handOnExports(row.spellings[i].module, seen)?; }
                },
                .AllModules, .Failed, .Erased => {},
            }
        }
    }
    fn loadsEnums(row: *const FileRow): bool {
        for (site of row.sites) {
            if (_.members.links_names_alone_fn(_.members.ctx, site.site_id)) continue;
            switch (site.answer) {
                .Module m => { if (_.exportsEnum(m)) return true; },
                .Candidates, .AllModules, .Failed, .Erased => {},
            }
        }
        return false;
    }
    fn lookAtFile(*_, row: *const FileRow)! {
        for (member of row.members) {
            if (_.bindsEnum(member.binding)) { _.lookAtName(row.file, member.access)?; }
        }
        let names = _.listNamesOfEnums(_.allocator, row)?;
        defer names.deinit();
        const loads_enums = _.loadsEnums(row);
        if (names.count() == 0 && !loads_enums) return;
        const expr_count = _.members.expr_count_fn(_.members.ctx, row.file);
        let idx: u32 = 0;
        while (idx < expr_count) : (idx += 1) {
            const kind = _.members.expr_kind_fn(_.members.ctx, row.file, idx);
            const may_name_enum: bool = switch (kind) {
                .Ident => switch (_.members.binding_fn(_.members.ctx, row.file, idx)) {
                    .Symbol sym => names.contains(sym),
                    .CommonJs, .Arguments, .Free => false,
                },
                .Dot, .Index => loads_enums,
                .Fn, .Call, .New, .Array, .Object, .Class, .This, .Super, .Assign, .Binary, .Cond, .Await, .Other => false,
            };
            if (may_name_enum) { _.lookAtName(row.file, idx)?; }
        }
    }
    fn lookAtName(*_, file: FileId, name: ExprId)! {
        if (!_.isObjectOfRead(file, name)) {
            if (enumeration := _.members.find_enum_fn(_.members.ctx, file, name)) {
                _.handed_on.put(enumeration, {})?;
                _.noteUse(file, name, enumeration)?;
            }
        }
    }
    fn isObjectOfRead(file: FileId, object: ExprId): bool {
        const info = _.members.find_parent_fn(_.members.ctx, file, object);
        return switch (info.parent) {
            .Expr access => {
                if (mk := _.members.member_key_name_fn(_.members.ctx, file, access)) {
                    return mk.obj == info.outermost && _.members.is_read_fn(_.members.ctx, file, access);
                }
                return false;
            },
            .VarInit, .ParamDefault, .Other => false,
        };
    }
    fn hold(*_, holder: Sym, enumeration: Sym)! {
        const pair = SymPair{ holder: holder, enumeration: enumeration };
        if (!_.held.contains(pair)) {
            _.held.put(pair, {})?;
            _.pending.append(pair)?;
        }
    }
    fn holdInPattern(*_, file: FileId, pattern: PatId, enumeration: Sym)! {
        if (!_.members.pat_is_ident_fn(_.members.ctx, file, pattern)) return;
        switch (_.members.initialized_binding_fn(_.members.ctx, file, pattern)) {
            .Symbol id => _.hold(Sym{ file: file, id: id }, enumeration)?,
            .CommonJs, .Arguments, .Free => {},
        }
    }
    fn findFunction(file: FileId, callee: ExprId): FunctionTarget? {
        const kind = _.members.expr_kind_fn(_.members.ctx, file, callee);
        const named: Sym = switch (kind) {
            .Fn func => return FunctionTarget{ file: file, func: func },
            .Ident => switch (_.members.binding_fn(_.members.ctx, file, callee)) {
                .Symbol id => Sym{ file: file, id: id },
                .CommonJs, .Arguments, .Free => return null,
            },
            .Dot, .Index => {
                const mb = (_.members.member_binding_fn(_.members.ctx, file, callee)) ?? return null;
                switch (mb) {
                    .Variable v => v,
                    .Other => return null,
                }
            },
            .Call, .New, .Array, .Object, .Class, .This, .Super, .Assign, .Binary, .Cond, .Await, .Other => return null,
        };
        const defined = (_.members.follow_imports_fn(_.members.ctx, named)) ?? return null;
        return switch (_.members.binding_initializer_fn(_.members.ctx, defined.file, defined.id)) {
            .Function func => FunctionTarget{ file: defined.file, func: func },
            .Expression val => {
                const skipped = _.members.skip_type_assertions_fn(_.members.ctx, defined.file, val);
                return switch (_.members.expr_kind_fn(_.members.ctx, defined.file, skipped)) {
                    .Fn func => FunctionTarget{ file: defined.file, func: func },
                    .Ident, .Dot, .Index, .Call, .New, .Array, .Object, .Class, .This, .Super, .Assign, .Binary, .Cond, .Await, .Other => null,
                };
            },
            .Other => null,
        };
    }
    fn noteArgument(*_, file: FileId, call: ExprId, argument: ExprId, enumeration: Sym)! {
        const site: CallSiteId = switch (_.members.expr_kind_fn(_.members.ctx, file, call)) {
            .Call s => s,
            .New s => s,
            .Ident, .Dot, .Index, .Fn, .Array, .Object, .Class, .This, .Super, .Assign, .Binary, .Cond, .Await, .Other => { return; },
        };
        const args = _.members.call_args_fn(_.members.ctx, file, site);
        let found_index: usize? = null;
        let idx: usize = 0;
        while (idx < args.len) : (idx += 1) {
            if (args[idx] == argument) {
                found_index = idx;
                break;
            }
        }
        const index = found_index ?? return;
        const callee = _.members.skip_type_assertions_fn(_.members.ctx, file, _.members.call_callee_fn(_.members.ctx, file, site));
        const builtin_opt = _.members.builtin_of_expr_fn(_.members.ctx, file, callee);
        if (builtin := builtin_opt) {
            if (index == 0) {
                if (builtin == .ObjectAssign || builtin == .ObjectDefineProperties || builtin == .ObjectDefineProperty ||
                    builtin == .Proxy || builtin == .ProxyRevocable || builtin == .ReflectDefineProperty ||
                    builtin == .ReflectDeleteProperty || builtin == .ReflectSet) {
                    _.stored_into.put(enumeration, {})?;
                }
            }
            return;
        }
        if (target := _.findFunction(file, callee)) {
            if (param := _.members.fn_param_at_fn(_.members.ctx, target.file, target.func, index)) {
                const pat = _.members.param_pat_fn(_.members.ctx, target.file, param);
                _.holdInPattern(target.file, pat, enumeration)?;
            }
        }
    }
    fn noteElement(*_, file: FileId, list: ExprId, enumeration: Sym)! {
        const info = _.members.find_parent_fn(_.members.ctx, file, list);
        const call: ExprId = switch (info.parent) {
            .Expr c => c,
            .VarInit, .ParamDefault, .Other => { return; },
        };
        const site: CallSiteId = switch (_.members.expr_kind_fn(_.members.ctx, file, call)) {
            .Call s => s,
            .Ident, .Dot, .Index, .Fn, .New, .Array, .Object, .Class, .This, .Super, .Assign, .Binary, .Cond, .Await, .Other => { return; },
        };
        const callee = _.members.skip_type_assertions_fn(_.members.ctx, file, _.members.call_callee_fn(_.members.ctx, file, site));
        if (builtin := _.members.builtin_of_expr_fn(_.members.ctx, file, callee)) {
            if (builtin == .ReflectConstruct) {
                _.stored_into.put(enumeration, {})?;
            }
        }
    }
    fn noteMemberParent(*_, file: FileId, object: ExprId, parent: ExprId, obj: ExprId, outermost: ExprId, enumeration: Sym)! {
        if (obj != outermost) return;
        const may_be_member = if (mk := _.members.member_key_name_fn(_.members.ctx, file, parent)) _.members.find_member_fn(_.members.ctx, enumeration, mk.name) else true;
        if (!_.isObjectOfRead(file, object) && may_be_member) { _.stored_into.put(enumeration, {})?; }
    }
    fn noteUse(*_, file: FileId, named: ExprId, enumeration: Sym)! {
        let object = named;
        while (true) {
            const info = _.members.find_parent_fn(_.members.ctx, file, object);
            const parent: ExprId = switch (info.parent) {
                .Expr p => p,
                .VarInit decl => { _.holdInPattern(file, _.members.var_decl_pat_fn(_.members.ctx, file, decl), enumeration)?; return; },
                .ParamDefault param => { _.holdInPattern(file, _.members.param_pat_fn(_.members.ctx, file, param), enumeration)?; return; },
                .Other => { return; },
            };
            switch (_.members.expr_kind_fn(_.members.ctx, file, parent)) {
                .Dot d => { _.noteMemberParent(file, object, parent, d.obj, info.outermost, enumeration)?; return; },
                .Index ix => { _.noteMemberParent(file, object, parent, ix.obj, info.outermost, enumeration)?; return; },
                .Call, .New => { _.noteArgument(file, parent, info.outermost, enumeration)?; return; },
                .Array => { _.listed.put(enumeration, {})?; _.noteElement(file, parent, enumeration)?; return; },
                .Assign assign => {
                    if (assign.value != info.outermost) return;
                    const target = _.members.skip_type_assertions_fn(_.members.ctx, file, assign.target);
                    switch (_.members.expr_kind_fn(_.members.ctx, file, target)) {
                        .Ident => switch (_.members.binding_fn(_.members.ctx, file, target)) {
                            .Symbol id => _.hold(Sym{ file: file, id: id }, enumeration)?,
                            .CommonJs, .Arguments, .Free => {},
                        },
                        .Dot, .Index, .Fn, .Call, .New, .Array, .Object, .Class, .This, .Super, .Assign, .Binary, .Cond, .Await, .Other => {},
                    }
                    object = parent;
                },
                .Binary op => { if (op == .And || op == .Or || op == .Nullish || op == .Comma) { object = parent; } else { return; } },
                .Cond, .Await => object = parent,
                .Ident, .Fn, .Object, .Class, .This, .Super, .Other => { return; },
            }
        }
    }
}

pub fn mayVariableHoldEnum(members: *const KnownObjectsView, file: FileId, variable: SymbolId): bool {
    const first = (members.first_decl_fn(members.ctx, file, variable)) ?? return true;
    return switch (first) {
        .Fn, .Class, .Enum, .Module => false,
        .Param pattern => switch (members.pat_parent_fn(members.ctx, file, pattern)) {
            .Param parameter => {
                const func = members.param_fn_fn(members.ctx, file, parameter);
                return !members.is_called_only_where_written_fn(members.ctx, file, func);
            },
            .Other => true,
        },
        .Var => switch (members.binding_initializer_fn(members.ctx, file, variable)) {
            .Expression val => {
                const skipped = members.skip_type_assertions_fn(members.ctx, file, val);
                return switch (members.expr_kind_fn(members.ctx, file, skipped)) {
                    .Object, .Array, .Fn, .Class, .New => false,
                    .Ident, .Dot, .Index, .Call, .This, .Super, .Assign, .Binary, .Cond, .Await, .Other => true,
                };
            },
            .Function, .Other => true,
        },
        .Other => true,
    };
}

pub fn mayHoldEnum(members: *const KnownObjectsView, file: FileId, object: ExprId): bool {
    const skipped = members.skip_type_assertions_fn(members.ctx, file, object);
    return switch (members.expr_kind_fn(members.ctx, file, skipped)) {
        .Ident => switch (members.binding_fn(members.ctx, file, skipped)) {
            .Symbol variable => mayVariableHoldEnum(members, file, variable),
            .CommonJs => false,
            .Arguments, .Free => true,
        },
        .This => {
            const func = (members.function_of_this_fn(members.ctx, file, skipped)) ?? return false;
            const kind = members.fn_kind_fn(members.ctx, file, func);
            return kind == .Decl || kind == .Expr;
        },
        .Super, .Object, .Array, .Fn, .Class, .New => false,
        .Dot, .Index, .Call, .Assign, .Binary, .Cond, .Await, .Other => true,
    };
}

fn addEnumsStoredByName(allocator: std.mem.Allocator, members: *const KnownObjectsView, handed_on: *const std.AutoHashMap(Sym, void), listed: *const std.AutoHashMap(Sym, void), stored: *std.AutoHashMap(Sym, void))! {
    let enums = AtomSet.init(allocator);
    let members_set = AtomSet.init(allocator);
    for (row of members.rows) {
        const enum_count = members.enum_count_fn(members.ctx, row.file);
        let ei: u32 = 0;
        while (ei < enum_count) : (ei += 1) {
            const info = members.enum_info_fn(members.ctx, row.file, ei);
            if (members.atom_is_some_fn(members.ctx, info.name)) { enums.insert(info.name)?; }
            for (mid of info.members) {
                const mname = members.enum_member_name_fn(members.ctx, row.file, mid);
                if (members.atom_is_some_fn(members.ctx, mname)) { members_set.insert(mname)?; }
            }
        }
    }
    let objects_stored = AtomSet.init(allocator);
    let names_stored = AtomSet.init(allocator);
    let stores_into_call_return = false;
    for (row of members.rows) {
        const expr_count = members.expr_count_fn(members.ctx, row.file);
        let idx: u32 = 0;
        while (idx < expr_count) : (idx += 1) {
            let obj_expr: ExprId = 0;
            let key_opt: Atom? = null;
            switch (members.expr_kind_fn(members.ctx, row.file, idx)) {
                .Dot d => { obj_expr = d.obj; key_opt = d.name; },
                .Index ix => {
                    obj_expr = ix.obj;
                    if (mk := members.member_key_name_fn(members.ctx, row.file, idx)) { key_opt = mk.name; }
                },
                .Ident, .Fn, .Call, .New, .Array, .Object, .Class, .This, .Super, .Assign, .Binary, .Cond, .Await, .Other => continue,
            }
            if (key := key_opt) {
                if (members_set.contains(key) && !members.is_read_fn(members.ctx, row.file, idx) && mayHoldEnum(members, row.file, obj_expr)) { names_stored.insert(key)?; }
            } else {
                const skipped_obj = members.skip_type_assertions_fn(members.ctx, row.file, obj_expr);
                const obj_name_opt: Atom? = switch (members.expr_kind_fn(members.ctx, row.file, skipped_obj)) {
                    .Ident nm => nm,
                    .Dot d => d.name,
                    .Call => { if (!members.is_read_fn(members.ctx, row.file, idx)) { stores_into_call_return = true; } null },
                    .Index, .Fn, .New, .Array, .Object, .Class, .This, .Super, .Assign, .Binary, .Cond, .Await, .Other => null,
                };
                if (nm := obj_name_opt) {
                    if (enums.contains(nm) && !members.is_read_fn(members.ctx, row.file, idx) && mayHoldEnum(members, row.file, obj_expr)) { objects_stored.insert(nm)?; }
                }
            }
        }
    }
    for (row of members.rows) {
        const enum_count = members.enum_count_fn(members.ctx, row.file);
        let ei: u32 = 0;
        while (ei < enum_count) : (ei += 1) {
            const info = members.enum_info_fn(members.ctx, row.file, ei);
            let matched = objects_stored.contains(info.name);
            if (!matched) {
                for (mid of info.members) {
                    if (names_stored.contains(members.enum_member_name_fn(members.ctx, row.file, mid))) { matched = true; break; }
                }
            }
            if (matched) {
                const enumeration = Sym{ file: row.file, id: members.enum_decl_symbol_fn(members.ctx, row.file, ei) };
                if (handed_on.contains(enumeration)) { stored.put(enumeration, {})?; }
            }
        }
    }
    if (stores_into_call_return) {
        let it = listed.keyIterator();
        while (k := it.next()) { stored.put(k.*, {})?; }
    }
}

fn listReferences(allocator: std.mem.Allocator, members: *const KnownObjectsView, file: FileId): (std.array_list.Managed(SymbolExpr))! {
    let refs = std.array_list.Managed(SymbolExpr).init(allocator);
    errdefer refs.deinit();
    const expr_count = members.expr_count_fn(members.ctx, file);
    let idx: u32 = 0;
    while (idx < expr_count) : (idx += 1) {
        const is_ident = switch (members.expr_kind_fn(members.ctx, file, idx)) {
            .Ident => true,
            .Dot, .Index, .Fn, .Call, .New, .Array, .Object, .Class, .This, .Super, .Assign, .Binary, .Cond, .Await, .Other => false,
        };
        if (!is_ident || !members.is_evaluated_ident_fn(members.ctx, file, idx)) continue;
        switch (members.binding_fn(members.ctx, file, idx)) {
            .Symbol sym => refs.append(SymbolExpr{ symbol: sym, expr: idx })?,
            .CommonJs, .Arguments, .Free => {},
        }
    }
    const empty_ctx: void = undefined;
    std.sort.pdq(SymbolExpr, refs.items, empty_ctx, lessThanSymbolExpr);
    return move refs;
}

pub fn findEnumsStoredInto(allocator: std.mem.Allocator, members: *const KnownObjectsView): (std.AutoHashMap(Sym, void))! {
    let search = Search.init(allocator, members);
    let seen = std.AutoHashMap(FileId, void).init(allocator);
    defer seen.deinit();
    for (row of members.rows) {
        search.lookAtFile(&row)?;
        search.handOnNamespaces(&row, &seen)?;
    }
    let refs_by_file = std.AutoHashMap(FileId, std.array_list.Managed(SymbolExpr)).init(allocator);
    defer {
        let it = refs_by_file.valueIterator();
        while (list := it.next()) { list.deinit(); }
        refs_by_file.deinit();
    }
    while (search.pending.items.len > 0) {
        const pair = search.pending.pop().?;
        const holder = pair.holder;
        const enumeration = pair.enumeration;
        if (!refs_by_file.contains(holder.file)) {
            let list = listReferences(allocator, members, holder.file)?;
            refs_by_file.put(holder.file, move list)?;
        }
        const named = refs_by_file.get(holder.file).?.items;
        let lo: usize = 0;
        let hi: usize = named.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (named[mid].symbol < holder.id) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        let i = lo;
        while (i < named.len && named[i].symbol == holder.id) : (i += 1) { search.noteUse(holder.file, named[i].expr, enumeration)?; }
    }
    addEnumsStoredByName(allocator, members, &search.handed_on, &search.listed, &search.stored_into)?;
    let result = std.AutoHashMap(Sym, void).init(allocator);
    errdefer result.deinit();
    let rit = search.stored_into.keyIterator();
    while (k := rit.next()) {
        result.put(k.*, {})?;
    }
    return move result;
}
