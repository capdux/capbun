// Source: bun-v1.5.0 src/aot/compile/program_reach/loaded_objects.rs | Eco: decouple
pub const MOST_STEPS_TO_PROMISE: usize = 16;
pub const NO_EXPR: ExprId = std.math.maxInt(u32);
pub const NO_STMT: StmtId = std.math.maxInt(u32);
pub const NO_SYMBOL: SymbolId = std.math.maxInt(u32);
pub const Atom = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const PatId = u32;
pub const CallId = u32;
pub const SymbolId = u32;
pub const VarDeclId = u32;
pub const PropId = u32;
pub const ParamId = u32;
pub const ElemId = u32;
pub const CaseId = u32;
pub const MemberId = u32;
pub const KNOWN_THEN: Atom = 1;
pub const KNOWN_LENGTH: Atom = 2;
pub const KNOWN_ES_MODULE: Atom = 3;
pub const KNOWN_MODULE_EXPORTS: Atom = 4;
pub const FLAG_PARAMETER_PROPERTY: u32 = 1 << 0;
pub const FLAG_REST: u32 = 1 << 1;
pub const FLAG_GENERATOR: u32 = 1 << 2;
pub const FLAG_ASYNC: u32 = 1 << 3;
pub const FLAG_STRICT: u32 = 1 << 4;
pub const FN_FLAG_USES_ARGUMENTS: u32 = 1 << 0;
pub const FN_FLAG_HAS_DIRECT_EVAL: u32 = 1 << 1;
pub const FN_FLAG_MENTIONS_OWN_NAME: u32 = 1 << 2;

pub struct Sym { file: FileId, id: SymbolId, }
pub union(enum) ModuleRef { File: FileId, Facade: FileId, Inner: FileId, Check: FileId, Runtime: u16, External: u32, }

pub fn module_ref_eql(a: ModuleRef, b: ModuleRef): bool {
    return switch (a) {
        .File => |af| switch (b) { .File => |bf| af == bf, else => false },
        .Facade => |af| switch (b) { .Facade => |bf| af == bf, else => false },
        .Inner => |af| switch (b) { .Inner => |bf| af == bf, else => false },
        .Check => |af| switch (b) { .Check => |bf| af == bf, else => false },
        .Runtime => |ar| switch (b) { .Runtime => |br| ar == br, else => false },
        .External => |ae| switch (b) { .External => |be| ae == be, else => false },
    };
}

pub fn module_with_code(module: ModuleRef): ModuleRef {
    return switch (module) {
        .Facade => |file| ModuleRef{ .File = file },
        .Check => |file| ModuleRef{ .File = file },
        else => module,
    };
}
pub enum ImportPhase { Evaluation, Defer, Source, }
pub enum Shape { EsModule, Names, Value, AsToday, }
pub enum BuiltinId { Promise, PromiseAll, PromiseResolve, PromiseTry, PromisePrototypeThen, PromisePrototypeCatch, PromisePrototypeFinally, Other, }
pub enum BindingKind { Var, Let, Const, Function, Parameter, Class, Import, Other, }
pub enum BindingStability { Stable, NotInitializedOnce, Stored, NoBinding, Linked, VisibleToEval, MappedArgument, ContainerMember, }
pub enum InitialState { Undefined, Uninitialized, Initialized, }
pub enum VarKind { Var, Let, Const, Using, AwaitUsing, }
pub enum FnKind { Decl, Expr, Arrow, Method, Constructor, }
pub enum PropKind { Init, Shorthand, Method, Getter, Setter, Spread, }
pub enum BinOp { And, Or, Nullish, Comma, EqEqEq, NotEqEq, EqEq, NotEq, Other, }
pub enum UnOp { Not, Typeof, Void, Other, }
pub union(enum) Holds {
    Object,
    Promise,
    /// The list that `Promise.all` makes, with the object at this place.
    List: usize,
    PromiseOfList: usize,
    /// What a promise holds that is resolved with it.
    fn promised(): Holds {
        return switch (_) {
            .Object, .Promise => .Promise,
            .List => |place| Holds{ .PromiseOfList = place },
            .PromiseOfList => |place| Holds{ .PromiseOfList = place },
        };
    }
    fn awaited(): Holds {
        return switch (_) {
            .Object, .Promise => .Object,
            .List => |place| Holds{ .List = place },
            .PromiseOfList => |place| Holds{ .List = place },
        };
    }
    fn eql(other: Holds): bool {
        return switch (_) {
            .Object => switch (other) { .Object => true, else => false },
            .Promise => switch (other) { .Promise => true, else => false },
            .List => |a| switch (other) { .List => |b| a == b, else => false },
            .PromiseOfList => |a| switch (other) { .PromiseOfList => |b| a == b, else => false },
        };
    }
}
/// What gets a value that is read off an object.
pub union(enum) Reader {
    Expression: ExprId,
    Pattern: PatId,
    fn eql(other: Reader): bool {
        return switch (_) {
            .Expression => |a| switch (other) { .Expression => |b| a == b, else => false },
            .Pattern => |a| switch (other) { .Pattern => |b| a == b, else => false },
        };
    }
}

pub struct ModuleNamePair { module: ModuleRef, name: Atom, }
pub struct CalledBoundExportData { module: ModuleRef, name: Atom, variable: Sym, }
pub struct CalledOffNamespaceData { function: Sym, module: ModuleRef, }
pub union(enum) Interest {
    Evaluation: ModuleRef, HandedOnNamespace: ModuleRef, Export: ModuleNamePair,
    CalledExport: ModuleNamePair, BoundExport: ModuleNamePair, CalledBoundExport: CalledBoundExportData,
    NamespaceExport: ModuleNamePair, CalledOffNamespace: CalledOffNamespaceData, EveryExport: ModuleRef,
    Other,
}
pub union(enum) ReadOf {
    Member,
    Variable,
    CalledVariable: Sym,
    /// An object whose members the build knows.
    KnownObject: Interest?,
}

pub struct NameRead { name: Atom, reader: Reader?, is_called: bool, read_of: ReadOf, }
pub struct NamespaceExport { module: ModuleRef, phase: ImportPhase, }
pub union(enum) ExportBinding { Variable: Sym, Namespace: NamespaceExport, Other, }
pub union(enum) ExportLookup { Found: ExportBinding, Missing, }
pub union(enum) ImportBinding { Variable: Sym, Namespace: NamespaceExport, Other, }
pub union(enum) Site { Evaluate: ModuleRef, Other, }
pub union(enum) Binding { Symbol: SymbolId, Free, Arguments, CommonJs, }
pub union(enum) BindingInitializer {
    Expression: ExprId,
    Function: FnId,
    None,
    fn function_of(hir: *const HirFile): FnId? {
        return switch (_) {
            .Function => |fid| fid,
            .Expression => |expr| switch (hir.exprs[expr].kind) { .Fn => |fid| fid, else => null, },
            .None => null,
        };
    }
}
pub union(enum) Decl { Param: PatId, Fn: FnId, Other, }
pub union(enum) FnOwner { Stmt: StmtId, Expr: ExprId, Member: MemberId, Type, None, }
pub union(enum) Parent { Expr: ExprId, Stmt: StmtId, Case: CaseId, VarInit: VarDeclId, FnBody: FnId, None, }
pub union(enum) PatParent { Param: ParamId, Other, }
pub union(enum) Constant { Null, Undefined, Number: f64, Boolean: bool, String: Atom, }
pub union(enum) FoldedValue { Constant: Constant, Unknown, }
pub union(enum) PropKey { Name: Atom, Other, }
pub union(enum) MemberKey { Name: Atom, Other, }

pub struct MemberKeyResult { object: ExprId, key: MemberKey, }
pub struct BinaryExprData { op: BinOp, left: ExprId, right: ExprId, }
pub struct UnaryExprData { op: UnOp, operand: ExprId, }
pub struct CondExprData { test_expr: ExprId, yes: ExprId, no: ExprId, }
pub struct AssignExprData { op: BinOp?, target: ExprId, value: ExprId, }
pub struct IndexExprData { obj: ExprId, index: ExprId, }
pub struct DotExprData { obj: ExprId, name: Atom, }
pub union(enum) ExprKind {
    Ident: Atom, Await: ExprId, Call: CallId, New: CallId, Dot: DotExprData, Index: IndexExprData,
    Unary: UnaryExprData, Binary: BinaryExprData, Cond: CondExprData, Assign: AssignExprData,
    Array: []const ExprId, Object: []const PropId, Spread: ExprId, Fn: FnId, ImportCall, Missing,
    TypeAssertion: ExprId, Other,
}

pub struct IfStmtData { test_expr: ExprId, }
pub struct ForStmtData { test_expr: ExprId, update: ExprId, }
pub union(enum) StmtKind { Expr: ExprId, If: IfStmtData, While: IfStmtData, DoWhile: IfStmtData, For: ForStmtData, Return: ExprId, Other, }
pub union(enum) PatKind { Missing, Ident: Atom, Object: []const PropId, Array: []const ElemId, }
pub union(enum) FnBody { Expr: ExprId, Block: []const StmtId, None, }

pub struct ExprNode {
    kind: ExprKind, parent: Parent, is_dead: bool, is_evaluated_ident: bool, is_in_type_query: bool,
    is_only_read: bool, is_called: bool, binding: Binding, static_binding: Binding?, folded: FoldedValue,
    known_object_interest: (Interest?)?, promise_fn: BuiltinId?,
}

pub struct StmtNode { kind: StmtKind, parent: Parent, }
pub struct VarDeclNode { kind: VarKind, pat: PatId, }
pub struct PropNode { kind: PropKind, key: PropKey, value: PatId, is_rest: bool, }
pub struct ElemNode { pat: PatId, is_rest: bool, }
pub struct PatNode { kind: PatKind, parent: PatParent, static_initialized_symbol: SymbolId?, has_module_of_pattern: bool, }
pub struct ParamNode { pat: PatId, flags: u32, }
pub struct CallNode { callee: ExprId, args: []const ExprId, }
pub struct FnNode {
    kind: FnKind,
    flags: u32,
    fn_flags: u32,
    body: FnBody,
    params: []const ParamId,
    owner: FnOwner,
    declared_symbol: SymbolId,
    finds_itself: bool,
    fn is_strict(): bool { return (_.flags & FLAG_STRICT) != 0; }
}

pub struct SymbolNode {
    kind: BindingKind, stability: BindingStability, initial_state: InitialState, has_stores: bool,
    is_visible_to_eval: bool, is_named_by_export: bool, is_commonjs_exported: bool, exported_value: SymbolId,
    decls: []const Decl, initializer: BindingInitializer, imported_from: ModuleRef?,
}

pub struct ExportEntry { module: ModuleRef, name: Atom, binding: ExportBinding, }
pub struct MemberBindingEntry { expr: ExprId, binding: ImportBinding, accessed_module: ModuleRef?, }
pub struct SiteEntry { call: ExprId, site: Site, }
pub struct ModuleShapeEntry { module: ModuleRef, shape: Shape, }
pub struct HirFile {
    exprs: []const ExprNode,
    stmts: []const StmtNode,
    var_decls: []const VarDeclNode,
    props: []const PropNode,
    elems: []const ElemNode,
    pats: []const PatNode,
    params: []const ParamNode,
    calls: []const CallNode,
    fns: []const FnNode,
    symbols: []const SymbolNode,
    case_stmts: []const StmtId,
    annex_b_block_symbols: []const SymbolId,
    copied_param_symbols: []const SymbolId,
    bindings_read_without_expr: []const SymbolId,
    exports: []const ExportEntry,
    file_exports: []const ExportEntry,
    members_of_import_calls: []const ExprId,
    member_bindings: []const MemberBindingEntry,
    sites: []const SiteEntry,
    shapes: []const ModuleShapeEntry,
    has_module_exports_atom: bool,
    fn skip_type_assertions(initial: ExprId): ExprId {
        let cur = initial;
        while (cur != NO_EXPR) { switch (_.exprs[cur].kind) { .TypeAssertion => |inner| cur = inner, else => return cur, } }
        return cur;
    }
    fn member_key(member: ExprId): MemberKeyResult? {
        return switch (_.exprs[member].kind) {
            .Dot => |d| MemberKeyResult{ .object = d.obj, .key = MemberKey{ .Name = d.name } },
            .Index => |idx| {
                const folded = _.exprs[_.skip_type_assertions(idx.index)].folded;
                return switch (folded) {
                    .Constant => |c| switch (c) {
                        .String => |atom| MemberKeyResult{ .object = idx.obj, .key = MemberKey{ .Name = atom } },
                        else => MemberKeyResult{ .object = idx.obj, .key = .Other },
                    },
                    .Unknown => MemberKeyResult{ .object = idx.obj, .key = .Other },
                };
            },
            else => null,
        };
    }
    fn find_export(module: ModuleRef, name: Atom): ExportLookup {
        for (entry of _.exports) { if (entry.name == name && module_ref_eql(entry.module, module)) { return ExportLookup{ .Found = entry.binding }; } }
        return .Missing;
    }
    fn member_binding(expr: ExprId): ImportBinding? { for (entry of _.member_bindings) { if (entry.expr == expr) return entry.binding; } return null; }
    fn find_module_accessed(expr: ExprId): ModuleRef? {
        for (entry of _.member_bindings) { if (entry.expr == expr) return entry.accessed_module; }
        return null;
    }
    fn shape_of(module: ModuleRef): Shape { for (entry of _.shapes) { if (module_ref_eql(entry.module, module)) return entry.shape; } return .AsToday; }
    fn site_of(call: ExprId): Site? { for (entry of _.sites) { if (entry.call == call) return entry.site; } return null; }
}

pub fn find_method_of_promise(name: Atom): BuiltinId? {
    if (name == KNOWN_THEN) return .PromisePrototypeThen;
    if (name == 5) return .PromisePrototypeCatch;
    if (name == 6) return .PromisePrototypeFinally;
    return null;
}
/// What the search asks of a file, found when it is asked for the first time.
pub struct ReferencesBySymbol {
    /// Where the references to each symbol begin.
    firsts: std.array_list.Managed(u32),
    references: std.array_list.Managed(ExprId),
    ~init() { _.firsts.deinit(); _.references.deinit(); }
    static fn collect(allocator: std.mem.Allocator, hir: *const HirFile): ReferencesBySymbol! {
        let named_syms = std.array_list.Managed(SymbolId).init(allocator);
        defer named_syms.deinit();
        let named_refs = std.array_list.Managed(ExprId).init(allocator);
        defer named_refs.deinit();
        let symbol_count: usize = 0;
        let idx: usize = 0;
        while (idx < hir.exprs.len) : (idx += 1) {
            const node = hir.exprs[idx];
            const is_ident = switch (node.kind) { .Ident => true, else => false };
            if (!node.is_evaluated_ident || !is_ident || node.is_dead || node.is_in_type_query) { continue; }
            switch (node.binding) {
                .Symbol => |symbol| {
                    named_syms.append(symbol)?;
                    named_refs.append(@intCast(idx))?;
                    if (@as(usize, symbol) + 1 > symbol_count) { symbol_count = @as(usize, symbol) + 1; }
                },
                else => {},
            }
        }
        let firsts = std.array_list.Managed(u32).init(allocator);
        errdefer firsts.deinit();
        firsts.appendNTimes(0, symbol_count + 1)?;
        for (symbol of named_syms.items) { firsts.items[@as(usize, symbol) + 1] += 1; }
        let count: u32 = 0;
        for (*first of firsts.items) { count += first.*; first.* = count; }
        let places = std.array_list.Managed(u32).init(allocator);
        defer places.deinit();
        places.appendSlice(firsts.items)?;
        let references = std.array_list.Managed(ExprId).init(allocator);
        errdefer references.deinit();
        references.appendNTimes(0, named_refs.items.len)?;
        let i: usize = 0;
        while (i < named_syms.items.len) : (i += 1) {
            const sym = named_syms.items[i];
            const place = places.items[sym];
            references.items[place] = named_refs.items[i];
            places.items[sym] = place + 1;
        }
        return ReferencesBySymbol{ .firsts = firsts, .references = references };
    }
    fn of(symbol: SymbolId): []const ExprId {
        const idx: usize = symbol;
        if (idx + 1 >= _.firsts.items.len) { return &.{}; }
        const first: usize = _.firsts.items[idx];
        const end: usize = _.firsts.items[idx + 1];
        return _.references.items[first..end];
    }
}

pub struct ReferencesOfFile {
    by_symbol: ReferencesBySymbol?,
    /// Sorted: the variables of the file that other files read, or that no expression names where they are read.
    read_elsewhere: (std.array_list.Managed(SymbolId))?,
    static fn init(): ReferencesOfFile { return ReferencesOfFile{ .by_symbol = null, .read_elsewhere = null }; }
    ~init() {
        if (_.by_symbol != null) { _.by_symbol.?.~init(); _.by_symbol = null; }
        if (_.read_elsewhere != null) { _.read_elsewhere.?.deinit(); _.read_elsewhere = null; }
    }
}

pub struct ParentResult { value: ExprId, parent: Parent, }
pub struct NamespaceReadResult { module: ModuleRef, reader: Reader, }
pub struct MemberReadResult { member: ExprId, name: Atom, }
pub struct CallOfResult { user: ExprId, call: CallId, }
pub struct PendingValue { value: ExprId, holds: Holds, }
pub struct SeenVariable { symbol: SymbolId, holds: Holds, }
pub struct SeenFunction { function: FnId, holds: Holds, }
pub struct PendingNamespace {
    module: ModuleRef,
    names: std.array_list.Managed(NameRead),
    ~init() { _.names.deinit(); }
}

pub struct FollowedEntry { module: ModuleRef, reader: Reader, }
pub struct InterestAt { at: ExprId, interest: Interest, }
pub struct FileScan {
    allocator: std.mem.Allocator,
    file: FileId,
    makes_executable: bool,
    hir: *const HirFile,
    references: ReferencesOfFile,
    interests: std.array_list.Managed(InterestAt),
    region_interests: std.array_list.Managed(std.array_list.Managed(Interest)),
    static fn init(allocator: std.mem.Allocator, file: FileId, makes_executable: bool, hir: *const HirFile): FileScan {
        return FileScan{
            .allocator = allocator,
            .file = file,
            .makes_executable = makes_executable,
            .hir = hir,
            .references = ReferencesOfFile.init(),
            .interests = std.array_list.Managed(InterestAt).init(allocator),
            .region_interests = std.array_list.Managed(std.array_list.Managed(Interest)).init(allocator),
        };
    }
    ~init() {
        _.references.~init();
        _.interests.deinit();
        for (*list of _.region_interests.items) { list.deinit(); }
        _.region_interests.deinit();
    }
    fn add_interest(*_, at: ExprId, interest: Interest)! { _.interests.append(InterestAt{ .at = at, .interest = interest })?; }
    fn find_parent(initial: ExprId): ParentResult {
        let cur = initial;
        while (true) {
            const parent = _.hir.exprs[cur].parent;
            switch (parent) {
                .Expr => |user| {
                    if (user != NO_EXPR) {
                        switch (_.hir.exprs[user].kind) { .TypeAssertion => { cur = user; continue; }, else => {}, }
                    }
                    return ParentResult{ .value = cur, .parent = parent };
                },
                else => return ParentResult{ .value = cur, .parent = parent },
            }
        }
    }
    fn is_called(expr: ExprId): bool { return _.hir.exprs[expr].is_called; }
    fn interest_in_known_object(expr: ExprId): (Interest?)? { return _.hir.exprs[expr].known_object_interest; }
    fn find_module_imported_from(symbol: SymbolId): ModuleRef? { return _.hir.symbols[symbol].imported_from; }
    fn find_member_read_from(object: ExprId): MemberReadResult? {
        const res = _.find_parent(object);
        switch (res.parent) {
            .Expr => |user| {
                if (user == NO_EXPR) return null;
                if (mk := _.hir.member_key(user)) {
                    if (mk.object == res.value) {
                        switch (mk.key) { .Name => |name| return MemberReadResult{ .member = user, .name = name }, .Other => return null, }
                    }
                }
                return null;
            },
            else => return null,
        }
    }
    /// The names read off the object of a module that `value` holds or promises, unless the object goes out of sight.
    fn find_names_read_off(*_, value: ExprId, holds: Holds): ((std.array_list.Managed(NameRead))?)! {
        if (!_.makes_executable) { return null; }
        let search = Search.init(_.allocator, _);
        defer search.~init();
        search.pending.append(PendingValue{ .value = value, .holds = holds })?;
        return search.find_names()?;
    }
    fn add_names_read(*_, at: ExprId, module: ModuleRef, names: []const NameRead)! {
        let followed = std.array_list.Managed(FollowedEntry).init(_.allocator);
        defer followed.deinit();
        let pending = std.array_list.Managed(PendingNamespace).init(_.allocator);
        defer { for (*item of pending.items) { item.~init(); } pending.deinit(); }
        let initial_names = std.array_list.Managed(NameRead).init(_.allocator);
        errdefer initial_names.deinit();
        initial_names.appendSlice(names)?;
        pending.append(PendingNamespace{ .module = module, .names = initial_names })?;
        while (pending.items.len > 0) {
            let entry = pending.pop().?;
            defer entry.~init();
            const cur_module = entry.module;
            for (read of entry.names.items) {
                let interest: Interest = .Other;
                let skip = false;
                switch (read.read_of) {
                    .Member => {
                        if (read.is_called) {
                            interest = Interest{ .CalledExport = ModuleNamePair{ .module = cur_module, .name = read.name } };
                        } else { interest = Interest{ .Export = ModuleNamePair{ .module = cur_module, .name = read.name } }; }
                    },
                    .Variable => { interest = Interest{ .BoundExport = ModuleNamePair{ .module = cur_module, .name = read.name } }; },
                    .CalledVariable => |variable| {
                        interest = Interest{
                            .CalledBoundExport = CalledBoundExportData{
                                .module = cur_module,
                                .name = read.name,
                                .variable = variable,
                            },
                        };
                    },
                    .KnownObject => |known_opt| { if (known_interest := known_opt) { _.add_interest(at, known_interest)?; } skip = true; },
                }
                if (skip) continue;
                if (ns := _.find_namespace_read(cur_module, read)) {
                    const sub_names_opt = _.find_names_read_by(ns.reader)?;
                    if (sub_names := sub_names_opt) {
                        _.add_interest(
                            at,
                            Interest{ .NamespaceExport = ModuleNamePair{ .module = cur_module, .name = read.name } },
                        )?;
                        let already_seen = false;
                        for (f of followed.items) { if (module_ref_eql(f.module, ns.module) && f.reader.eql(ns.reader)) { already_seen = true; break; } }
                        if (!already_seen) {
                            followed.append(FollowedEntry{ .module = ns.module, .reader = ns.reader })?;
                            pending.append(PendingNamespace{ .module = ns.module, .names = sub_names })?;
                        } else { let drop_names = sub_names; drop_names.deinit(); }
                        continue;
                    }
                }
                _.add_interest(at, interest)?;
            }
        }
    }
    /// `names.call()`, where `names` is the object that `import()` gives.
    fn add_calls_off_loaded_modules(*_)! {
        for (member of _.hir.members_of_import_calls) {
            if (mb := _.hir.member_binding(member)) {
                switch (mb) {
                    .Variable => |function| {
                        if (module := _.hir.find_module_accessed(member)) {
                            if (!_.hir.exprs[member].is_dead && _.is_called(member)) {
                                _.add_interest(
                                    member,
                                    Interest{
                                        .CalledOffNamespace = CalledOffNamespaceData{
                                            .function = function,
                                            .module = module,
                                        },
                                    },
                                )?;
                            }
                        }
                    },
                    else => {},
                }
            }
        }
    }
    /// `names.inner.read`, where `inner` is the namespace of another module.
    fn add_names_read_off_member(*_, object: ExprId, interest: Interest): bool! {
        if (!_.makes_executable) return false;
        let module: ModuleRef = undefined;
        switch (interest) { .Export => |pair| module = pair.module, else => return false, }
        const member_read = _.find_member_read_from(object) ?? return false;
        const read = NameRead{
            .name = member_read.name,
            .reader = Reader{ .Expression = member_read.member },
            .is_called = false,
            .read_of = .Member,
        };
        const is_namespace = _.find_namespace_read(module, read) != null;
        if (is_namespace) { const single: [1]NameRead = [read]; _.add_names_read(object, module, single[0..1])?; }
        return is_namespace;
    }
    /// `export * as name`
    fn find_namespace_read(module: ModuleRef, read: NameRead): NamespaceReadResult? {
        switch (_.hir.find_export(module_with_code(module), read.name)) {
            .Found => |binding| switch (binding) {
                .Namespace => |ns| {
                    if (ns.phase == .Evaluation) {
                        const reader = read.reader ?? return null;
                        return NamespaceReadResult{ .module = ns.module, .reader = reader };
                    }
                    return null;
                },
                else => return null,
            },
            .Missing => return null,
        }
    }
    fn find_names_read_by(*_, reader: Reader): ((std.array_list.Managed(NameRead))?)! {
        let search = Search.init(_.allocator, _);
        defer search.~init();
        switch (reader) {
            .Expression => |value| { search.pending.append(PendingValue{ .value = value, .holds = .Object })?; },
            .Pattern => |pattern| { if (!(search.follow_into_pattern(pattern, .Object)?)) { return null; } },
        }
        return search.find_names()?;
    }
    /// `import * as names`, where what is read off the object is in sight though the object itself goes somewhere.
    fn add_names_read_off_namespace(
        *_,
        symbol: SymbolId,
        reference: ExprId,
        binding: ImportBinding,
        interest: Interest,
    ): bool! {
        if (!_.makes_executable) return false;
        let module: ModuleRef = undefined;
        switch (binding) { .Namespace => |ns| { if (ns.phase != .Evaluation) return false; module = ns.module; }, else => return false, }
        switch (interest) { .EveryExport => {}, else => return false, }
        const names_opt = _.find_names_read_off(reference, .Object)?;
        if (names := names_opt) {
            let owned_names = names;
            defer owned_names.deinit();
            _.add_interest(reference, Interest{ .Evaluation = module })?;
            if (imported_from := _.find_module_imported_from(symbol)) {
                if (!module_ref_eql(module_with_code(imported_from), module_with_code(module))) {
                    const handed_on = Interest{ .HandedOnNamespace = module_with_code(module) };
                    _.add_interest(reference, handed_on)?;
                }
            }
            _.add_names_read(reference, module, owned_names.items)?;
            return true;
        }
        return false;
    }
    fn find_names_read_off_required(*_, call: ExprId, module: ModuleRef): ((std.array_list.Managed(NameRead))?)! {
        return switch (_.hir.shape_of(module)) { .EsModule => _.find_names_read_off(call, .Object), .Names, .Value, .AsToday => null, };
    }
    fn is_every_name_read_in_sight(*_, call: ExprId, module: ModuleRef): bool! {
        if (call == NO_EXPR) return false;
        let is_site = false;
        if (site := _.hir.site_of(call)) {
            switch (site) { .Evaluate => |target| is_site = module_ref_eql(target, module), .Other => {}, }
        }
        if (!is_site) return false;
        const names_opt = _.find_names_read_off_required(call, module)?;
        if (names := names_opt) { let owned = names; owned.deinit(); return true; }
        return false;
    }
    fn add_names_that_require_looks_for(*_, module: ModuleRef, region: u32)! {
        let candidate_count: usize = 1;
        let candidates: [2]Atom = [KNOWN_ES_MODULE, KNOWN_MODULE_EXPORTS];
        if (_.hir.has_module_exports_atom) { candidate_count = 2; }
        let i: usize = 0;
        while (i < candidate_count) : (i += 1) {
            const name = candidates[i];
            switch (_.hir.find_export(module, name)) {
                .Found => {
                    _.region_interests.items[region].append(
                        Interest{ .Export = ModuleNamePair{ .module = module, .name = name } },
                    )?;
                },
                .Missing => {},
            }
        }
    }
    fn references_to(*_, symbol: SymbolId): ([]const ExprId)! {
        if (_.references.by_symbol == null) { _.references.by_symbol = ReferencesBySymbol.collect(_.allocator, _.hir)?; }
        return _.references.by_symbol.?.of(symbol);
    }
    fn list_variables_read_elsewhere(): (std.array_list.Managed(SymbolId))! {
        let found = std.array_list.Managed(SymbolId).init(_.allocator);
        errdefer found.deinit();
        for (exp of _.hir.file_exports) {
            switch (exp.binding) { .Variable => |variable| { if (variable.file == _.file) { found.append(variable.id)?; } }, else => {}, }
        }
        for (sym of _.hir.bindings_read_without_expr) { found.append(sym)?; }
        const empty_ctx: void = undefined;
        std.mem.sort(SymbolId, found.items, empty_ctx, std.sort.asc(SymbolId));
        let write_i: usize = 0;
        for (sym of found.items) { if (write_i == 0 || found.items[write_i - 1] != sym) { found.items[write_i] = sym; write_i += 1; } }
        found.items.len = write_i;
        return found;
    }
    fn is_read_elsewhere(*_, symbol: SymbolId): bool! {
        if (_.references.read_elsewhere == null) { _.references.read_elsewhere = _.list_variables_read_elsewhere()?; }
        const sym_node = _.hir.symbols[symbol];
        if (sym_node.is_named_by_export || sym_node.is_commonjs_exported) { return true; }
        const slice = _.references.read_elsewhere.?.items;
        return binary_search_symbol(slice, symbol);
    }
    /// The code that TypeScript writes for an export of a namespace or a parameter property reads the variable.
    fn is_read_by_typescript(symbol: SymbolId): bool {
        const sym_node = _.hir.symbols[symbol];
        if (sym_node.exported_value != symbol) return true;
        for (decl of sym_node.decls) {
            switch (decl) {
                .Param => |pat| {
                    switch (_.hir.pats[pat].parent) { .Param => |param_id| { if ((_.hir.params[param_id].flags & FLAG_PARAMETER_PROPERTY) != 0) { return true; } },
                        .Other => {},
                    }
                },
                else => {},
            }
        }
        return false;
    }
    fn is_followed_variable(*_, symbol: SymbolId): bool! {
        const sym_node = _.hir.symbols[symbol];
        const is_variable = switch (sym_node.kind) { .Var, .Let, .Const, .Function, .Parameter => true, else => false, };
        if (!is_variable) return false;
        const is_in_sight = switch (sym_node.stability) {
            .Stable, .NotInitializedOnce => true,
            .Stored => sym_node.has_stores,
            .NoBinding, .Linked, .VisibleToEval, .MappedArgument, .ContainerMember => false,
        };
        if (!is_in_sight) return false;
        for (annex of _.hir.annex_b_block_symbols) { if (annex == symbol) return false; }
        for (copied of _.hir.copied_param_symbols) { if (copied == symbol) return false; }
        if (sym_node.is_visible_to_eval) return false;
        if (_.is_read_elsewhere(symbol)?) return false;
        return !_.is_read_by_typescript(symbol);
    }
    fn find_function_around(initial_stmt: StmtId): FnId? {
        let statement = initial_stmt;
        while (true) {
            switch (_.hir.stmts[statement].parent) {
                .Stmt => |outer| { if (outer == NO_STMT) return null; statement = outer; },
                .Case => |case_id| {
                    const outer = _.hir.case_stmts[case_id];
                    if (outer == NO_STMT) return null;
                    statement = outer;
                },
                .FnBody => |function| return function,
                else => return null,
            }
        }
    }
}

fn binary_search_symbol(slice: []const SymbolId, target: SymbolId): bool {
    let low: usize = 0;
    let high: usize = slice.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const val = slice[mid];
        if (val == target) return true;
        if (val < target) { low = mid + 1; } else { high = mid; } }
    return false;
}

pub struct Search {
    scan: *FileScan!,
    pending: std.array_list.Managed(PendingValue),
    variables: std.array_list.Managed(SeenVariable),
    functions: std.array_list.Managed(SeenFunction),
    names: std.array_list.Managed(NameRead),
    static fn init(allocator: std.mem.Allocator, scan: *FileScan!): Search {
        return Search{
            .scan = scan,
            .pending = std.array_list.Managed(PendingValue).init(allocator),
            .variables = std.array_list.Managed(SeenVariable).init(allocator),
            .functions = std.array_list.Managed(SeenFunction).init(allocator),
            .names = std.array_list.Managed(NameRead).init(allocator),
        };
    }
    ~init() {
        _.pending.deinit();
        _.variables.deinit();
        _.functions.deinit();
        _.names.deinit();
    }
    fn find_names(*_): ((std.array_list.Managed(NameRead))?)! {
        while (_.pending.items.len > 0) {
            const item = _.pending.pop().?;
            const ok = _.follow(item.value, item.holds)?;
            if (!ok) return null;
        }
        const out = _.names;
        _.names = std.array_list.Managed(NameRead).init(_.pending.allocator);
        return out;
    }
    fn follow(*_, value: ExprId, holds: Holds): bool! {
        const res = unsafe { _.scan.find_parent(value) };
        return switch (res.parent) {
            .Expr => |user| { if (user == NO_EXPR) return false; return _.follow_into_expression(user, res.value, holds); },
            .Stmt => |statement| { if (statement == NO_STMT) return false; return _.follow_into_statement(statement, res.value, holds); },
            .VarInit => |decl_id| {
                const decl = unsafe { _.scan.hir.var_decls[decl_id] };
                return switch (decl.kind) { .Var, .Let, .Const => _.follow_into_pattern(decl.pat, holds), .Using, .AwaitUsing => false, };
            },
            .FnBody => |function| _.follow_out_of(function, holds),
            else => false,
        };
    }
    fn follow_into_statement(*_, statement: StmtId, value: ExprId, holds: Holds): bool! {
        const hir = unsafe { _.scan.hir };
        return switch (hir.stmts[statement].kind) {
            .Expr => true,
            .If => |d| d.test_expr == value,
            .While => |d| d.test_expr == value,
            .DoWhile => |d| d.test_expr == value,
            .For => |d| d.test_expr == value || d.update == value,
            .Return => { const function = unsafe { _.scan.find_function_around(statement) } ?? return false; return _.follow_out_of(function, holds); },
            .Other => false,
        };
    }
    fn follow_into_expression(*_, user: ExprId, value: ExprId, holds: Holds): bool! {
        const hir = unsafe { _.scan.hir };
        switch (hir.exprs[user].kind) {
            .Await => {
                _.resolve_promise_with(holds)?;
                _.pending.append(PendingValue{ .value = user, .holds = holds.awaited() })?;
                return true;
            },
            .Call => |call| return _.follow_into_argument(call, value, holds),
            .Dot, .Index => return _.follow_into_member(user, value, holds),
            .Unary => |u| { return switch (u.op) { .Not, .Typeof, .Void => true, .Other => false, }; },
            .Binary => |b| {
                switch (b.op) {
                    .And, .Comma => {
                        if (b.left == value) return true;
                        _.pending.append(PendingValue{ .value = user, .holds = holds })?;
                        return true;
                    },
                    .Or, .Nullish => { _.pending.append(PendingValue{ .value = user, .holds = holds })?; return true; },
                    .EqEqEq, .NotEqEq => return true,
                    .EqEq, .NotEq => { const other = if (b.left == value) b.right else b.left; return _.is_null_or_undefined(other); },
                    .Other => return false,
                }
            },
            .Cond => |c| { if (c.test_expr != value) { _.pending.append(PendingValue{ .value = user, .holds = holds })?; } return true; },
            .Assign => |a| { return _.follow_assignment(user, a.op, a.target, a.value == value, holds); },
            .Array => { if (_.is_assigned_to(user)) return true; return _.follow_into_promise_all(user, value, holds); },
            else => return false,
        }
    }
    /// `[value] = list`
    fn is_assigned_to(list: ExprId): bool {
        const res = unsafe { _.scan.find_parent(list) };
        switch (res.parent) {
            .Expr => |user| {
                if (user == NO_EXPR) return false;
                const hir = unsafe { _.scan.hir };
                return switch (hir.exprs[user].kind) { .Assign => |a| a.op == null && a.target == res.value, else => false, };
            },
            else => return false,
        }
    }
    fn fold(expression: ExprId): FoldedValue {
        const hir = unsafe { _.scan.hir };
        const clean = hir.skip_type_assertions(expression);
        return hir.exprs[clean].folded;
    }
    fn is_null_or_undefined(expression: ExprId): bool {
        return switch (_.fold(expression)) { .Constant => |c| switch (c) { .Null, .Undefined => true, else => false, }, .Unknown => false, };
    }
    /// `promise.then(callback); var callback = ..`
    fn may_be_undefined(name_expr: ExprId): bool {
        const hir = unsafe { _.scan.hir };
        const clean = hir.skip_type_assertions(name_expr);
        switch (hir.exprs[clean].kind) { .Ident => {}, else => return false, }
        return switch (hir.exprs[clean].binding) { .Symbol => |symbol| hir.symbols[symbol].initial_state == .Undefined, else => true, };
    }
    /// Resolving a promise with an object calls the object's `then`.
    fn resolve_promise_with(*_, holds: Holds)! {
        switch (holds) { .Object => { _.names.append(NameRead{ .name = KNOWN_THEN, .reader = null, .is_called = true, .read_of = .Member })?; },
            else => {},
        }
    }
    fn follow_assignment(*_, assignment: ExprId, op: BinOp?, target: ExprId, is_assigned: bool, holds: Holds): bool! {
        if (op == null && !is_assigned) return true;
        if (bin_op := op) {
            switch (bin_op) { .And, .Or, .Nullish => {}, else => return false, }
        }
        _.pending.append(PendingValue{ .value = assignment, .holds = holds })?;
        if (!is_assigned) return true;
        return _.follow_into_target(target, holds);
    }
    /// `target = value`
    fn follow_into_target(*_, raw_target: ExprId, holds: Holds): bool! {
        const hir = unsafe { _.scan.hir };
        const target = hir.skip_type_assertions(raw_target);
        switch (hir.exprs[target].kind) {
            .Ident => {
                const sb = hir.exprs[target].static_binding ?? return false;
                return switch (sb) { .Symbol => |variable| _.follow_into_variable(variable, holds), else => false, };
            },
            .Object => |properties| {
                switch (holds) { .Object => {}, else => return false, }
                for (prop_id of properties) {
                    const prop = hir.props[prop_id];
                    const is_name = prop.kind == .Init || prop.kind == .Shorthand;
                    if (!is_name) return false;
                    switch (prop.key) { .Name => |name| _.read_name_by_pattern(name, null, .Member)?, .Other => return false, }
                }
                return true;
            },
            .Array => |items| {
                const place: usize = switch (holds) { .List => |p| p, else => return false, };
                for (item of items) {
                    switch (hir.exprs[item].kind) { .Spread => return false, else => {}, }
                }
                if (place >= items.len) return true;
                const elem_target = items[place];
                return switch (hir.exprs[elem_target].kind) {
                    .Missing => true,
                    .Ident, .Object => _.follow_into_target(elem_target, .Object),
                    else => false,
                };
            },
            else => return false,
        }
    }
    fn read_name_by_pattern(*_, name: Atom, reader: PatId?, read_of: ReadOf)! {
        let r: Reader? = null;
        if (pat := reader) { r = Reader{ .Pattern = pat }; }
        _.names.append(NameRead{ .name = name, .reader = r, .is_called = false, .read_of = read_of })?;
    }
    fn follow_into_member(*_, member: ExprId, object: ExprId, holds: Holds): bool! {
        switch (holds) { .List => |place| return _.follow_into_element_read(member, object, place), else => {}, }
        const hir = unsafe { _.scan.hir };
        const mk = hir.member_key(member) ?? return false;
        const name: Atom = switch (mk.key) { .Name => |n| n, .Other => return false, };
        if (mk.object != object) return false;
        switch (holds) {
            .Object => {
                if (!hir.exprs[member].is_only_read) return false;
                const binding = hir.member_binding(member);
                const is_called = unsafe { _.scan.is_called(member) };
                let read_of: ReadOf = .Member;
                if (b := binding) {
                    switch (b) {
                        .Variable => |variable| {
                            if (known_opt := unsafe { _.scan.interest_in_known_object(member) }) {
                                read_of = ReadOf{ .KnownObject = known_opt };
                            } else if (is_called) { read_of = ReadOf{ .CalledVariable = variable }; } else { read_of = .Variable; } },
                        else => {},
                    }
                }
                _.names.append(NameRead{
                    .name = name,
                    .reader = Reader{ .Expression = member },
                    .is_called = is_called,
                    .read_of = read_of,
                })?;
                return true;
            },
            .List => return false,
            .Promise, .PromiseOfList => return _.follow_into_method_of_promise(member, name, holds),
        }
    }
    fn follow_into_element_read(*_, member: ExprId, list: ExprId, place: usize): bool! {
        const hir = unsafe { _.scan.hir };
        // A call hands the list on as its `this`.
        if (!hir.exprs[member].is_only_read || unsafe { _.scan.is_called(member) }) { return false; }
        switch (hir.exprs[member].kind) {
            .Index => |idx| {
                if (idx.obj != list) return false;
                switch (_.fold(idx.index)) {
                    .Constant => |c| switch (c) {
                        .Number => |read| {
                            if (read == @as(f64, @floatFromInt(place))) { _.pending.append(PendingValue{ .value = member, .holds = .Object })?; }
                            return true;
                        },
                        else => return false,
                    },
                    .Unknown => return false,
                }
            },
            .Dot => |d| return d.name == KNOWN_LENGTH,
            else => return false,
        }
    }
    fn find_call_of(callee: ExprId): CallOfResult? {
        const res = unsafe { _.scan.find_parent(callee) };
        switch (res.parent) {
            .Expr => |user| {
                if (user == NO_EXPR) return null;
                const hir = unsafe { _.scan.hir };
                return switch (hir.exprs[user].kind) {
                    .Call => |call_id| {
                        if (hir.calls[call_id].callee == res.value) { return CallOfResult{ .user = user, .call = call_id }; }
                        return null;
                    },
                    else => null,
                };
            },
            else => return null,
        }
    }
    fn follow_into_method_of_promise(*_, method: ExprId, name: Atom, holds: Holds): bool! {
        const hir = unsafe { _.scan.hir };
        const found = _.find_call_of(method) ?? return false;
        const builtin = find_method_of_promise(name) ?? return false;
        switch (builtin) {
            .PromisePrototypeCatch, .PromisePrototypeFinally => { _.pending.append(PendingValue{ .value = found.user, .holds = holds })?; return true; },
            .PromisePrototypeThen => {
                const args = hir.calls[found.call].args;
                if (args.len > 0 && !_.is_null_or_undefined(args[0])) {
                    const first = args[0];
                    if (_.may_be_undefined(first)) { _.pending.append(PendingValue{ .value = found.user, .holds = holds })?; }
                    return _.follow_into_function(first, 0, holds.awaited());
                }
                _.pending.append(PendingValue{ .value = found.user, .holds = holds })?;
                return true;
            },
            else => return false,
        }
    }
    fn follow_into_argument(*_, call_id: CallId, value: ExprId, holds: Holds): bool! {
        const hir = unsafe { _.scan.hir };
        const call = hir.calls[call_id];
        const place = _.find_place_of_argument(call.args, value) ?? return false;
        return _.follow_into_function(call.callee, place, holds);
    }
    fn find_place_of_argument(arguments: []const ExprId, value: ExprId): usize? {
        const hir = unsafe { _.scan.hir };
        let i: usize = 0;
        while (i < arguments.len) : (i += 1) {
            const arg = arguments[i];
            if (arg == value) return i;
            switch (hir.exprs[arg].kind) { .Spread => return null, else => {}, }
        }
        return null;
    }
    /// `callee` is called, and the argument at `place` is the value.
    fn follow_into_function(*_, callee: ExprId, place: usize, holds: Holds): bool! {
        const hir = unsafe { _.scan.hir };
        const id = _.find_called_function(hir.skip_type_assertions(callee)) ?? return false;
        const func = hir.fns[id];
        const ways_to_arguments = FN_FLAG_USES_ARGUMENTS
            | FN_FLAG_HAS_DIRECT_EVAL
            | FN_FLAG_MENTIONS_OWN_NAME;
        const is_in_sight = switch (func.kind) {
            .Arrow => true,
            .Decl, .Expr => (func.fn_flags & ways_to_arguments) == 0 && func.is_strict(),
            .Method, .Constructor => false,
        };
        if (!is_in_sight) return false;
        switch (func.body) { .None => return false, else => {}, }
        let check_end = place + 1;
        if (check_end > func.params.len) { check_end = func.params.len; }
        let i: usize = 0;
        while (i < check_end) : (i += 1) { if ((hir.params[func.params[i]].flags & FLAG_REST) != 0) { return false; } }
        if (place < func.params.len) { return _.follow_into_pattern(hir.params[func.params[place]].pat, holds); }
        return true;
    }
    fn follow_into_promise_all(*_, list: ExprId, value: ExprId, holds: Holds): bool! {
        const hir = unsafe { _.scan.hir };
        const items: []const ExprId = switch (hir.exprs[list].kind) { .Array => |arr| arr, else => return false, };
        const place: usize = switch (holds) { .Object, .Promise => _.find_place_of_argument(items, value) ?? return false, .List, .PromiseOfList => return false, };
        const res = unsafe { _.scan.find_parent(list) };
        const all_expr: ExprId = switch (res.parent) { .Expr => |u| if (u != NO_EXPR) u else return false, else => return false, };
        const call_id: CallId = switch (hir.exprs[all_expr].kind) { .Call => |c| c, else => return false, };
        const call = hir.calls[call_id];
        const promise_fn = _.find_function_of_promise(call.callee);
        if (promise_fn == null || promise_fn.? != .PromiseAll || call.args.len != 1 || call.args[0] != res.value) { return false; }
        _.resolve_promise_with(holds)?;
        _.pending.append(PendingValue{ .value = all_expr, .holds = Holds{ .PromiseOfList = place } })?;
        return true;
    }
    fn find_function_of_promise(callee: ExprId): BuiltinId? { const hir = unsafe { _.scan.hir }; return hir.exprs[callee].promise_fn; }
    fn follow_into_element(*_, list: PatId, index: usize): bool! {
        const hir = unsafe { _.scan.hir };
        const elements: []const ElemId = switch (hir.pats[list].kind) { .Array => |elems| elems, else => return false, };
        for (elem_id of elements) { if (hir.elems[elem_id].is_rest) return false; }
        if (index < elements.len) { return _.follow_into_pattern(hir.elems[elements[index]].pat, .Object); }
        return true;
    }
    fn follow_into_pattern(*_, pattern: PatId, holds: Holds): bool! {
        const hir = unsafe { _.scan.hir };
        switch (hir.pats[pattern].kind) {
            .Missing => return true,
            .Ident => { const sym = hir.pats[pattern].static_initialized_symbol ?? return false; return _.follow_into_variable(sym, holds); },
            .Object => |properties| {
                switch (holds) { .Object => {}, else => return false, }
                const read_of: ReadOf = if (hir.pats[pattern].has_module_of_pattern) .Variable else .Member;
                for (prop_id of properties) {
                    const prop = hir.props[prop_id];
                    if (prop.is_rest) return false;
                    switch (prop.key) { .Name => |name| _.read_name_by_pattern(name, prop.value, read_of)?, .Other => return false, }
                }
                return true;
            },
            .Array => { const place: usize = switch (holds) { .List => |p| p, else => return false, }; return _.follow_into_element(pattern, place); },
        }
    }
    fn follow_into_variable(*_, variable: SymbolId, holds: Holds): bool! {
        for (seen of _.variables.items) { if (seen.symbol == variable && seen.holds.eql(holds)) { return true; } }
        _.variables.append(SeenVariable{ .symbol = variable, .holds = holds })?;
        if (!(unsafe { _.scan.is_followed_variable(variable)? })) { return false; }
        const hir = unsafe { _.scan.hir };
        const refs = unsafe { _.scan.references_to(variable)? };
        for (reference of refs) {
            if (hir.exprs[reference].static_binding == null) return false;
            _.pending.append(PendingValue{ .value = reference, .holds = holds })?;
        }
        return true;
    }
    fn find_initializer_of_stable(name_expr: ExprId): BindingInitializer? {
        const hir = unsafe { _.scan.hir };
        const sb = hir.exprs[name_expr].static_binding ?? return null;
        return switch (sb) {
            .Symbol => |symbol| { if (hir.symbols[symbol].stability == .Stable) { return hir.symbols[symbol].initializer; } return null; },
            else => null,
        };
    }
    fn find_called_function(callee: ExprId): FnId? {
        const hir = unsafe { _.scan.hir };
        const func_id: FnId = switch (hir.exprs[callee].kind) {
            .Fn => |fid| fid,
            .Ident => { const init_val = _.find_initializer_of_stable(callee) ?? return null; return init_val.function_of(hir) ?? return null; },
            else => return null,
        };
        if ((hir.fns[func_id].flags & FLAG_GENERATOR) != 0) return null;
        return func_id;
    }
    fn find_only_result(function: FnId): ExprId? {
        const hir = unsafe { _.scan.hir };
        return switch (hir.fns[function].body) {
            .Expr => |result| result,
            .Block => |statements| {
                if (statements.len == 0) return null;
                return switch (hir.stmts[statements[0]].kind) { .Return => |result| if (result != NO_EXPR) result else null, else => null, };
            },
            .None => null,
        };
    }
    fn is_then_catch_or_finally(method: Atom): bool {
        if (builtin := find_method_of_promise(method)) {
            return switch (builtin) { .PromisePrototypeThen, .PromisePrototypeCatch, .PromisePrototypeFinally => true, else => false, };
        }
        return false;
    }
    /// `false` if the promise in the variable may have got a `then` of its own.
    fn prove_has_no_own_then(*_, promise: SymbolId): bool! {
        if (!(unsafe { _.scan.is_followed_variable(promise)? })) { return false; }
        const hir = unsafe { _.scan.hir };
        const refs = unsafe { _.scan.references_to(promise)? };
        for (reference of refs) {
            if (hir.exprs[reference].static_binding == null) return false;
            const res = unsafe { _.scan.find_parent(reference) };
            const user: ExprId = switch (res.parent) { .Expr => |u| if (u != NO_EXPR) u else return false, else => return false, };
            switch (hir.exprs[user].kind) {
                .Await => {},
                .Dot, .Index => {
                    const mk = hir.member_key(user) ?? return false;
                    const name: Atom = switch (mk.key) { .Name => |n| n, .Other => return false, };
                    if (mk.object != res.value) return false;
                    if (_.find_call_of(user) == null) return false;
                    if (!_.is_then_catch_or_finally(name)) return false;
                },
                else => return false,
            }
        }
        return true;
    }
    /// `false` if `value` may be an object that is no promise, or one with a `then` of its own.
    fn prove_promise(*_, initial_value: ExprId): bool! {
        const hir = unsafe { _.scan.hir };
        let pending = std.array_list.Managed(ExprId).init(_.pending.allocator);
        defer pending.deinit();
        pending.append(initial_value)?;
        let step: usize = 0;
        while (step < MOST_STEPS_TO_PROMISE) : (step += 1) {
            if (pending.items.len == 0) return true;
            const popped = pending.pop().?;
            const value = hir.skip_type_assertions(popped);
            switch (hir.exprs[value].kind) {
                .ImportCall => {},
                .Ident => {
                    const init_val = _.find_initializer_of_stable(value) ?? return false;
                    const initializer: ExprId = switch (init_val) { .Expression => |e| e, else => return false, };
                    const promise: SymbolId = switch (hir.exprs[value].binding) { .Symbol => |s| s, else => return false, };
                    if (!(_.prove_has_no_own_then(promise)?)) return false;
                    pending.append(initializer)?;
                },
                .Cond => |c| { pending.append(c.yes)?; pending.append(c.no)?; },
                .New => |call_id| {
                    const made = _.find_function_of_promise(hir.calls[call_id].callee) ?? return false;
                    if (made != .Promise) return false;
                },
                .Call => |call_id| {
                    const call = hir.calls[call_id];
                    const callee = hir.skip_type_assertions(call.callee);
                    if (func_builtin := _.find_function_of_promise(callee)) {
                        // It gives a promise back that it is given.
                        let given: ExprId? = null;
                        const first_arg: ExprId? = if (call.args.len > 0) call.args[0] else null;
                        switch (func_builtin) {
                            .PromiseResolve => given = first_arg,
                            .PromiseTry => {
                                if (cb_expr := first_arg) {
                                    const cb = _.find_called_function(hir.skip_type_assertions(cb_expr)) ?? return false;
                                    if ((hir.fns[cb].flags & FLAG_ASYNC) == 0) { given = _.find_only_result(cb) ?? return false; }
                                }
                            },
                            else => {},
                        }
                        if (g := given) {
                            const is_const = switch (_.fold(g)) { .Constant => true, .Unknown => false, };
                            if (!is_const) { pending.append(g)?; }
                        }
                        continue;
                    }
                    if (mk := hir.member_key(callee)) {
                        const name: Atom = switch (mk.key) { .Name => |n| n, .Other => return false, };
                        if (!_.is_then_catch_or_finally(name)) return false;
                        pending.append(mk.object)?;
                    } else {
                        const func_id = _.find_called_function(callee) ?? return false;
                        if ((hir.fns[func_id].flags & FLAG_ASYNC) == 0) {
                            const only_res = _.find_only_result(func_id) ?? return false;
                            pending.append(only_res)?;
                        }
                    }
                },
                else => return false,
            }
        }
        return false;
    }
    /// Whoever calls `function` gets the value.
    fn follow_into_caller(*_, function_expr: ExprId, holds: Holds): bool! {
        if (found := _.find_call_of(function_expr)) { _.pending.append(PendingValue{ .value = found.user, .holds = holds })?; return true; }
        const hir = unsafe { _.scan.hir };
        const res = unsafe { _.scan.find_parent(function_expr) };
        const user: ExprId = switch (res.parent) { .Expr => |u| if (u != NO_EXPR) u else return false, else => return false, };
        const call_id: CallId = switch (hir.exprs[user].kind) { .Call => |c| c, else => return false, };
        const call = hir.calls[call_id];
        const place = _.find_place_of_argument(call.args, res.value) ?? return false;
        const callee = hir.skip_type_assertions(call.callee);
        const mk = hir.member_key(callee) ?? return false;
        const name: Atom = switch (mk.key) { .Name => |n| n, .Other => return false, };
        const method_builtin = find_method_of_promise(name) ?? return false;
        let gives_result = false;
        switch (method_builtin) {
            .PromisePrototypeThen => { if (place >= 2) return false; gives_result = true; },
            .PromisePrototypeCatch => { if (place != 0) return false; gives_result = true; },
            .PromisePrototypeFinally => { if (place != 0) return false; gives_result = false; },
            else => return false,
        }
        // The `then` of another object sees what its callback returns.
        if (!(_.prove_promise(user)?)) return false;
        _.resolve_promise_with(holds)?;
        if (gives_result) { _.pending.append(PendingValue{ .value = user, .holds = holds.promised() })?; }
        return true;
    }
    fn follow_out_of(*_, function: FnId, holds: Holds): bool! {
        const hir = unsafe { _.scan.hir };
        for (seen of _.functions.items) { if (seen.function == function && seen.holds.eql(holds)) { return true; } }
        _.functions.append(SeenFunction{ .function = function, .holds = holds })?;
        const func = hir.fns[function];
        if ((func.flags & FLAG_GENERATOR) != 0) return false;
        // Whom such a function calls may ask for its caller.
        if (!func.is_strict()) return false;
        let result = holds;
        if ((func.flags & FLAG_ASYNC) != 0) { _.resolve_promise_with(holds)?; result = holds.promised(); }
        let name: SymbolId = NO_SYMBOL;
        switch (func.owner) {
            .Stmt => { if (func.declared_symbol == NO_SYMBOL) return false; name = func.declared_symbol; },
            .Expr => |written| {
                if (func.finds_itself) return false;
                const res = unsafe { _.scan.find_parent(written) };
                switch (res.parent) {
                    .VarInit => |decl_id| {
                        const pattern = hir.var_decls[decl_id].pat;
                        switch (hir.pats[pattern].kind) { .Ident => { name = hir.pats[pattern].static_initialized_symbol ?? return false; }, else => return false, }
                    },
                    else => return _.follow_into_caller(written, result),
                }
            },
            .Member, .Type, .None => return false,
        }
        const is_callable_kind = switch (func.kind) { .Decl, .Expr, .Arrow => true, .Method, .Constructor => false, };
        if (!is_callable_kind || !(unsafe { _.scan.is_followed_variable(name)? })) { return false; }
        const refs = unsafe { _.scan.references_to(name)? };
        for (reference of refs) {
            if (hir.exprs[reference].static_binding == null) return false;
            if (!(_.follow_into_caller(reference, result)?)) return false;
        }
        return true;
    }
}
