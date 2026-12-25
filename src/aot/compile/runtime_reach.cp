// Source: bun-v1.5.0 src/aot/compile/runtime_reach.rs | Eco: decouple
pub const TOP_LEVEL: u32 = 0;
pub const NO_EXPR: ExprId = std.math.maxInt(u32);
pub const NO_FN: FnId = std.math.maxInt(u32);
pub const NO_SYMBOL: SymbolId = std.math.maxInt(u32);
pub const NO_ATOM: Atom = std.math.maxInt(u32);
pub const FileId = u32;
pub const FnId = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const PatId = u32;
pub const PropId = u32;
pub const MemberId = u32;
pub const ParamId = u32;
pub const CallId = u32;
pub const VarDeclId = u32;
pub const SymbolId = u32;
pub const ModifierId = u32;
pub const ExportId = u32;
pub const ExportItemId = u32;
pub const Atom = u32;
pub const BuiltinId = u16;
pub const RuntimeModule = u16;
pub const RuntimeFunction = u16;
pub const Platforms = u32;
pub const KNOWN_PROTOTYPE: Atom = 1;
pub const BUILTIN_OBJECT_DEFINE_PROPERTY: BuiltinId = 10;
pub const BUILTIN_OBJECT_DEFINE_PROPERTIES: BuiltinId = 11;
pub const BUILTIN_OBJECT_SET_PROTOTYPE_OF: BuiltinId = 12;
pub const BUILTIN_PRIVATE_GLOBALS_TO_CLASS: BuiltinId = 13;
pub const BUILTIN_REFLECT_DEFINE_PROPERTY: BuiltinId = 14;
pub const BUILTIN_OBJECT_KEYS: BuiltinId = 15;
pub const BUILTIN_OBJECT_GET_OWN_PROPERTY_NAMES: BuiltinId = 16;
pub const BUILTIN_REFLECT_OWN_KEYS: BuiltinId = 17;
pub const BUILTIN_PRIVATE_GLOBALS: BuiltinId = 18;
pub const FLAG_EXPORT: u32 = 1 << 0;
pub const FLAG_AMBIENT: u32 = 1 << 1;
pub const FLAG_DEFAULT: u32 = 1 << 2;
pub const FN_FLAG_USES_ARGUMENTS: u32 = 1 << 0;
pub const MODULE_FLAG_IS_PUBLIC: u32 = 1 << 0;

pub struct TextRange { start: u32, end: u32, }

pub struct FunctionRef { file: FileId, function: FnId, }

pub struct FileDeclarator { file: FileId, declarator: VarDeclId, }
pub union(enum) ModuleRef {
    File: FileId, Inner: FileId, Facade: FileId, Check: FileId, Runtime: RuntimeModule, External: u32,
}
pub union(enum) SiteTarget { Module: ModuleRef, OneOf: []const ModuleRef, AnyModule, Nothing, }
pub union(enum) SourceKind { Program, RuntimeFunctions, RuntimeModule: RuntimeModule, Data, Other, }
pub enum FnKind { Decl, Expr, Arrow, Method, Constructor, }
pub enum VarKind { Var, Let, Const, Using, AwaitUsing, }
pub enum MemberKind { Method, Getter, Setter, Constructor, Property, StaticBlock, Other, }
pub enum PropKind { Init, Shorthand, Method, Getter, Setter, Spread, }
pub enum ModifierKind { Decorator, Keyword, }
pub enum IntrinsicKind { PrivateGlobal, PrivateName, Other, }
pub union(enum) ResolvedBuiltin { Intrinsic: IntrinsicKind, Builtin: BuiltinId, DynamicGlobal: BuiltinId, }
pub union(enum) CodeAnswer { HostModule: u16, File: FileId, Erased, Other, }
pub union(enum) ImportSiteKind {
    Require: ExprId,
    ImportMetaRequire: ExprId,
    GetBuiltinModule: ExprId,
    StaticImport: u32,
    Other: u32,
    fn call(): ExprId? {
        return switch (_) {
            .Require => |c| c,
            .ImportMetaRequire => |c| c,
            .GetBuiltinModule => |c| c,
            .StaticImport, .Other => null,
        };
    }
    fn sort_key(): u64 {
        return switch (_) {
            .Require => |c| @as(u64, c),
            .ImportMetaRequire => |c| (@as(u64, 1) << 32) | @as(u64, c),
            .GetBuiltinModule => |c| (@as(u64, 2) << 32) | @as(u64, c),
            .StaticImport => |c| (@as(u64, 3) << 32) | @as(u64, c),
            .Other => |c| (@as(u64, 4) << 32) | @as(u64, c),
        };
    }
}
pub union(enum) FnOwner { Expr: ExprId, Stmt: StmtId, Member: MemberId, Type, None, }
pub union(enum) Binding { Symbol: SymbolId, Arguments, CommonJs, Free, }

pub struct PatternPropertyInit { source: ExprId, first_name: Atom?, }
pub union(enum) BindingInitializer {
    Function: FnId, Expression: ExprId, PatternProperty: PatternPropertyInit, Class: ClassId, Other,
}
pub union(enum) Parent { Expr: ExprId, Stmt: StmtId, VarInit: VarDeclId, Other, }
pub union(enum) PropKey { Name: Atom, Computed: ExprId, Private, None, }
pub union(enum) MemberKey { Name: Atom, Computed: ExprId, PrivateName, }

pub struct MemberKeyInfo { object: ExprId, key: MemberKey, }

pub struct AssignData { has_op: bool, target: ExprId, value: ExprId, }
pub union(enum) ExprKind {
    Ident: Atom, Null, True, False, Number: f64, String: Atom, Dot, Index, Fn: FnId, Class: ClassId,
    Object: []const PropId, Assign: AssignData, Call: CallId, Spread: ExprId, TypeAssertion: ExprId, Other,
}

pub struct IfStmtData { test_expr: ExprId, }
pub union(enum) StmtKind {
    Fn: FnId, Var: []const VarDeclId, Class: ClassId, Expr: ExprId, ExportDefault: ExprId,
    ExportNamed: ExportId, If: IfStmtData, Other,
}
pub union(enum) PatKind { Ident: Atom, Object: []const PropId, Array, Missing, }

pub struct ExprNode {
    kind: ExprKind, pos: u32, end: u32, parent: Parent, is_dead: bool, is_evaluated_ident: bool,
    is_in_type_query: bool, is_only_read: bool, binding: Binding, member_key: MemberKeyInfo?,
    resolved_builtin: ResolvedBuiltin?, builtin_id: BuiltinId?, private_builtin_id: BuiltinId?,
}

pub struct StmtNode { kind: StmtKind, loc: TextRange, is_dead: bool, }

pub struct VarDeclNode { kind: VarKind, flags: u32, pat: PatId, init: ExprId, }

pub struct PatNode { kind: PatKind, initialized_binding: Binding, declared_symbol: SymbolId, }

pub struct PropNode { kind: PropKind, key: PropKey, value: ExprId, pat_value: PatId, is_rest: bool, }

pub struct MemberNode { kind: MemberKind, key: PropKey, loc: TextRange, func: FnId, modifiers: []const ModifierId, }

pub struct ClassNode { flags: u32, declared_symbol: SymbolId, members: []const MemberId, }

pub struct ParamNode { pat: PatId, modifiers: []const ModifierId, }

pub struct CallNode { callee: ExprId, args: []const ExprId, }

pub struct FnNode {
    kind: FnKind, flags: u32, fn_flags: u32, name: Atom, has_body: bool, text_start: u32, anchor: u32,
    owner: FnOwner, declared_symbol: SymbolId, params: []const ParamId, contains_this: bool,
    evaluates_own_this: bool,
}

pub struct ExportItemNode { exported: Atom, binding: Binding, }

pub struct ExportClauseNode { has_module_specifier: bool, type_only: bool, items: []const ExportItemId, }

pub struct SymbolNode { is_stable: bool, initializer: BindingInitializer, }

pub struct ImportSiteRecord { kind: ImportSiteKind, is_computed_unbounded: bool, has_path_alone_reason: bool, }

pub struct LibraryFunctionSpan { function: FnId, written_at: TextRange, }

pub struct ModuleExportRead { module: RuntimeModule, name: []const u8, }

pub struct RuntimeUses {
    modules: std.array_list.Managed(RuntimeModule),
    modules_read_whole: std.array_list.Managed(RuntimeModule),
    exports_read: std.array_list.Managed(ModuleExportRead),
    functions: std.array_list.Managed(RuntimeFunction),
    receivers: std.array_list.Managed(u32),
    lets_in_what_nobody_names: bool,
    roads_to_namespaces: bool,
    static fn init(allocator: std.mem.Allocator): RuntimeUses {
        return RuntimeUses{
            .modules = std.array_list.Managed(RuntimeModule).init(allocator),
            .modules_read_whole = std.array_list.Managed(RuntimeModule).init(allocator),
            .exports_read = std.array_list.Managed(ModuleExportRead).init(allocator),
            .functions = std.array_list.Managed(RuntimeFunction).init(allocator),
            .receivers = std.array_list.Managed(u32).init(allocator),
            .lets_in_what_nobody_names = false,
            .roads_to_namespaces = false,
        };
    }
    ~init() {
        _.modules.deinit();
        _.modules_read_whole.deinit();
        _.exports_read.deinit();
        _.functions.deinit();
        _.receivers.deinit();
    }
    fn clone(allocator: std.mem.Allocator): RuntimeUses! {
        let copy = RuntimeUses.init(allocator);
        errdefer copy.~init();
        copy.modules.appendSlice(_.modules.items)?;
        copy.modules_read_whole.appendSlice(_.modules_read_whole.items)?;
        copy.exports_read.appendSlice(_.exports_read.items)?;
        copy.functions.appendSlice(_.functions.items)?;
        copy.receivers.appendSlice(_.receivers.items)?;
        copy.lets_in_what_nobody_names = _.lets_in_what_nobody_names;
        copy.roads_to_namespaces = _.roads_to_namespaces;
        return copy;
    }
}

pub struct ModuleReadEntry { module: RuntimeModule, names: ([]const Atom)?, }

pub struct SiteTargetEntry { kind: ImportSiteKind, target: SiteTarget, }

pub struct LibraryTree {
    file: FileId,
    version: u32,
    kind: SourceKind,
    runtime_module: RuntimeModule?,
    is_public_module: bool,
    has_source: bool,
    has_eval_scopes: bool,
    body: []const StmtId,
    exprs: []const ExprNode,
    stmts: []const StmtNode,
    var_decls: []const VarDeclNode,
    pats: []const PatNode,
    props: []const PropNode,
    members: []const MemberNode,
    classes: []const ClassNode,
    params: []const ParamNode,
    calls: []const CallNode,
    fns: []const FnNode,
    exports: []const ExportClauseNode,
    export_items: []const ExportItemNode,
    modifiers: []const ModifierKind,
    symbols: []const SymbolNode,
    import_sites: []const ImportSiteRecord,
    site_targets: []const SiteTargetEntry,
    library_functions: []const LibraryFunctionSpan,
    inner_modules: []const FnId,
    code_answers: []const CodeAnswer,
    module_reads: []const ModuleReadEntry,
    named_modules: []const RuntimeModule,
    is_left_out: bool,
    is_placeholder: bool,
    has_graph_record: bool,
    loads_unknown_modules: bool,
    lets_in_what_nobody_names: bool,
    static_uses: *const RuntimeUses,
    fn skip_type_assertions(initial: ExprId): ExprId {
        let cur = initial;
        while (cur != NO_EXPR) {
            switch (_.exprs[cur].kind) {
                .TypeAssertion => |inner| cur = inner,
                else => return cur,
            }
        }
        return cur;
    }
    fn find_site_target(site: ImportSiteKind): SiteTarget? {
        const key = site.sort_key();
        for (entry of _.site_targets) { if (entry.kind.sort_key() == key) return entry.target; }
        return null;
    }
    fn find_parent_past_casts(initial: ExprId): ParentInfo {
        let cur = initial;
        while (true) {
            const p = _.exprs[cur].parent;
            switch (p) {
                .Expr => |user| {
                    if (user != NO_EXPR) {
                        switch (_.exprs[user].kind) {
                            .TypeAssertion => { cur = user; continue; },
                            else => {},
                        }
                    }
                    return ParentInfo{ .expr = cur, .parent = p };
                },
                else => return ParentInfo{ .expr = cur, .parent = p },
            }
        }
    }
}

pub struct ParentInfo { expr: ExprId, parent: Parent, }

pub struct ModuleFileMapping { module: RuntimeModule, file: FileId, }

pub struct FunctionExportMapping { file: FileId, name: []const u8, function: RuntimeFunction, }

pub struct LoadedLibrary {
    trees: []const LibraryTree,
    code_files: []const FileId,
    atom_strings: []const []const u8,
    module_files: []const ModuleFileMapping,
    function_exports: []const FunctionExportMapping,
    worker_threads_module: RuntimeModule?,
    fn file_count(): usize { return _.trees.len; }
    fn tree(file: FileId): (*const LibraryTree)? {
        const trees = _.trees;
        if (file < trees.len) return &trees[file];
        return null;
    }
    fn atom_bytes(atom: Atom): []const u8 { if (atom < _.atom_strings.len) return _.atom_strings[atom]; return ""; }
    fn find_module_file(module: RuntimeModule): FileId? {
        for (m of _.module_files) { if (m.module == module) return m.file; }
        return null;
    }
    fn runtime_function(file: FileId, export_name: []const u8): RuntimeFunction? {
        for (entry of _.function_exports) {
            if (entry.file == file && std.mem.eql(u8, entry.name, export_name)) { return entry.function; }
        }
        return null;
    }
}
pub union(enum) Application { Bound: *const LoadedLibrary, Asks: *const RuntimeUses, }

pub struct FileUsesEntry {
    file: FileId,
    uses: RuntimeUses,
    ~init() { _.uses.~init(); }
}

pub struct UsesOfKeptCode {
    entries: std.array_list.Managed(FileUsesEntry),
    static fn init(allocator: std.mem.Allocator): UsesOfKeptCode {
        return UsesOfKeptCode{ .entries = std.array_list.Managed(FileUsesEntry).init(allocator) };
    }
    ~init() { for (*e of _.entries.items) e.~init(); _.entries.deinit(); }
    fn get(file: FileId): (*const RuntimeUses)? {
        const items = _.entries.items;
        let i: usize = 0;
        while (i < items.len) : (i += 1) { if (items[i].file == file) return &items[i].uses; }
        return null;
    }
}
pub union(enum) UsesReached { OfFiles, OfFilesAndUnseenCode, OfKeptCode: *const UsesOfKeptCode, }

pub struct ReachInput {
    application: Application,
    library: *const LoadedLibrary,
    platform: Platforms,
    used_at_start: []const BuiltinId,
    uses: UsesReached,
    can_load_code_at_run_time: bool,
    fn serves_unseen_code(): bool {
        const is_unseen = switch (_.uses) {
            .OfFilesAndUnseenCode => true,
            else => false,
        };
        return is_unseen || _.can_load_code_at_run_time;
    }
}

pub struct KeptCodeInput {
    application: *const LoadedLibrary, left_out_functions: []const FunctionRef,
    left_out_declarations: []const FileDeclarator, platform: Platforms, runs_tests: bool,
    may_let_in_nothing: bool,
}

pub fn text_of_function(tree: *const LibraryTree, function: FnId): TextRange? {
    const fn_node = tree.fns[function];
    const end: u32 = switch (fn_node.owner) {
        .Expr => |expr| tree.exprs[expr].end,
        .Stmt => |stmt| tree.stmts[stmt].loc.end,
        .Member => |member| tree.members[member].loc.end,
        .Type, .None => return null,
    };
    const start: u32 = switch (fn_node.kind) {
        .Arrow => fn_node.text_start,
        else => fn_node.anchor,
    };
    return TextRange{ .start = start, .end = end };
}

pub fn find_texts_of_inner_modules(
    allocator: std.mem.Allocator,
    tree: *const LibraryTree,
): (std.array_list.Managed(TextRange))! {
    let texts = std.array_list.Managed(TextRange).init(allocator);
    errdefer texts.deinit();
    for (callback of tree.inner_modules) {
        if (range := text_of_function(tree, callback)) { texts.append(range)?; }
    }
    sort_ranges_by_start(texts.items);
    return texts;
}

pub struct FileRanges {
    file: FileId,
    ranges: std.array_list.Managed(TextRange),
    ~init() { _.ranges.deinit(); }
}

fn get_or_create_file_ranges(
    allocator: std.mem.Allocator,
    list: *std.array_list.Managed(FileRanges),
    file: FileId,
): (*std.array_list.Managed(TextRange))! {
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) { if (list.items[i].file == file) return &list.items[i].ranges; }
    let new_ranges = std.array_list.Managed(TextRange).init(allocator);
    errdefer new_ranges.deinit();
    list.append(FileRanges{ .file = file, .ranges = new_ranges })?;
    return &list.items[list.items.len - 1].ranges;
}

pub fn find_texts_left_out(
    allocator: std.mem.Allocator,
    input: *const KeptCodeInput,
): (std.array_list.Managed(FileRanges))! {
    let texts = std.array_list.Managed(FileRanges).init(allocator);
    errdefer { for (*fr of texts.items) fr.~init(); texts.deinit(); }
    for (fref of input.left_out_functions) {
        const tree = input.application.tree(fref.file) ?? continue;
        const func = tree.fns[fref.function];
        let has_decorator = false;
        for (param_id of func.params) {
            for (mod_id of tree.params[param_id].modifiers) {
                if (tree.modifiers[mod_id] == .Decorator) { has_decorator = true; break; }
            }
            if (has_decorator) break;
        }
        if (has_decorator) continue;
        if (range := text_of_function(tree, fref.function)) {
            const dst = get_or_create_file_ranges(allocator, &texts, fref.file)?;
            dst.append(range)?;
        }
    }
    let inner_cache = std.array_list.Managed(FileRanges).init(allocator);
    defer { for (*fr of inner_cache.items) fr.~init(); inner_cache.deinit(); }
    for (item of input.left_out_declarations) {
        const tree = input.application.tree(item.file) ?? continue;
        const decl = tree.var_decls[item.declarator];
        const is_plain = decl.kind == .Var || decl.kind == .Let || decl.kind == .Const;
        if (!is_plain || decl.init == NO_EXPR) continue;
        const is_class = switch (tree.exprs[decl.init].kind) {
            .Class => true,
            else => false,
        };
        if (is_class) continue;
        const text = TextRange{ .start = tree.exprs[decl.init].pos, .end = tree.exprs[decl.init].end };
        let found_inner: (*const std.array_list.Managed(TextRange))? = null;
        for (*cached of inner_cache.items) {
            if (cached.file == item.file) { found_inner = &cached.ranges; break; }
        }
        if (found_inner == null) {
            let computed = find_texts_of_inner_modules(allocator, tree)?;
            errdefer computed.deinit();
            inner_cache.append(FileRanges{ .file = item.file, .ranges = computed })?;
            found_inner = &inner_cache.items[inner_cache.items.len - 1].ranges;
        }
        const inner_slice = found_inner.?.items;
        let first: usize = 0;
        while (first < inner_slice.len && inner_slice[first].start < text.start) : (first += 1) {}
        const dst = get_or_create_file_ranges(allocator, &texts, item.file)?;
        let start = text.start;
        let idx = first;
        while (idx < inner_slice.len) : (idx += 1) {
            const inner = inner_slice[idx];
            if (inner.end > text.end) break;
            if (start <= inner.start) {
                dst.append(TextRange{ .start = start, .end = inner.start })?;
                start = inner.end;
            }
        }
        dst.append(TextRange{ .start = start, .end = text.end })?;
    }
    return texts;
}

pub fn find_texts_kept(allocator: std.mem.Allocator, left_out: []TextRange): (std.array_list.Managed(TextRange))! {
    sort_ranges_by_start_end(left_out);
    let kept = std.array_list.Managed(TextRange).init(allocator);
    errdefer kept.deinit();
    kept.ensureTotalCapacity(left_out.len + 1)?;
    let start: u32 = 0;
    for (text of left_out) {
        if (start < text.start) {
            kept.append(TextRange{ .start = start, .end = text.start })?;
        }
        if (text.end > start) { start = text.end; }
    }
    kept.append(TextRange{ .start = start, .end = std.math.maxInt(u32) })?;
    return kept;
}

pub fn find_uses_of_kept_code(allocator: std.mem.Allocator, input: *const KeptCodeInput): (UsesOfKeptCode?)! {
    let letting_in = std.array_list.Managed(FileId).init(allocator);
    defer letting_in.deinit();
    let others = std.array_list.Managed(FileId).init(allocator);
    defer others.deinit();
    for (file of input.application.code_files) {
        const tree = input.application.tree(file) ?? continue;
        if (asks_nothing_of_library(tree) || !tree.has_source) continue;
        if (tree.lets_in_what_nobody_names) {
            letting_in.append(file)?;
        } else { others.append(file)?; }
    }
    let left_out = find_texts_left_out(allocator, input)?;
    defer { for (*fr of left_out.items) fr.~init(); left_out.deinit(); }
    if (letting_in.items.len == 0 && !input.may_let_in_nothing) { return null; }
    for (file of letting_in.items) {
        let has_entry = false;
        for (fr of left_out.items) {
            if (fr.file == file) { has_entry = true; break; }
        }
        if (!has_entry) return null;
    }
    let found = UsesOfKeptCode.init(allocator);
    errdefer found.~init();
    let all_files = std.array_list.Managed(FileId).init(allocator);
    defer all_files.deinit();
    all_files.appendSlice(letting_in.items)?;
    all_files.appendSlice(others.items)?;
    for (file of all_files.items) {
        const tree = input.application.tree(file) ?? continue;
        let ranges_slice: []TextRange = undefined;
        let empty_ranges: [0]TextRange = undefined;
        ranges_slice = empty_ranges[0..0];
        for (*fr of left_out.items) {
            if (fr.file == file) { ranges_slice = fr.ranges.items; break; }
        }
        let kept = find_texts_kept(allocator, ranges_slice)?;
        defer kept.deinit();
        let uses = tree.static_uses.clone(allocator)?;
        errdefer uses.~init();
        if (uses.lets_in_what_nobody_names) {
            uses.~init();
            found.~init();
            return null;
        }
        found.entries.append(FileUsesEntry{ .file = file, .uses = uses })?;
    }
    return found;
}

pub struct ReachedRuntimeCode {
    is_file_reached: std.array_list.Managed(bool),
    left_out_functions: std.AutoHashMap(FunctionRef, void),
    ~init() { _.is_file_reached.deinit(); _.left_out_functions.deinit(); }
    fn file_is_reached(file: FileId): bool {
        if (file < _.is_file_reached.items.len) { return _.is_file_reached.items[file]; }
        return false;
    }
}

pub struct Unit {
    functions: std.array_list.Managed(FnId),
    id: RuntimeFunction?,
    static fn init(allocator: std.mem.Allocator, id: RuntimeFunction?): Unit {
        return Unit{ .functions = std.array_list.Managed(FnId).init(allocator), .id = id };
    }
    ~init() { _.functions.deinit(); }
    fn clone(allocator: std.mem.Allocator): Unit! {
        let copy = Unit.init(allocator, _.id);
        errdefer copy.~init();
        copy.functions.appendSlice(_.functions.items)?;
        return copy;
    }
}

pub struct Piece { written_at: TextRange, unit: u32, }

pub struct ExportTarget { file: FileId, name: Atom, }
pub union(enum) Interest { Unit: u32, Evaluation: ModuleRef, Export: ExportTarget, EveryExport: ModuleRef, }
pub union(enum) SymbolClass { Unit: u32, ExportObject: FileId, Export: ExportTarget, Other, }
pub union(enum) HolderUse { Member: Atom, Initializer: VarDeclId, NothingRead, Other, }

pub struct NamedExport { name: Atom, interest: Interest, }

pub struct FileUnits {
    is_library: bool,
    units: std.array_list.Managed(Unit),
    pieces: std.array_list.Managed(Piece),
    interests: std.array_list.Managed(std.array_list.Managed(Interest)),
    sites: std.array_list.Managed(std.array_list.Managed(ImportSiteKind)),
    named_exports: std.array_list.Managed(NamedExport),
    is_region_reached: std.array_list.Managed(bool),
    is_every_export_reached: bool,
    static fn without_code(allocator: std.mem.Allocator): FileUnits! {
        let interests = std.array_list.Managed(std.array_list.Managed(Interest)).init(allocator);
        errdefer { for (*l of interests.items) l.deinit(); interests.deinit(); }
        interests.append(std.array_list.Managed(Interest).init(allocator))?;
        let sites = std.array_list.Managed(std.array_list.Managed(ImportSiteKind)).init(allocator);
        errdefer { for (*l of sites.items) l.deinit(); sites.deinit(); }
        sites.append(std.array_list.Managed(ImportSiteKind).init(allocator))?;
        let reached = std.array_list.Managed(bool).init(allocator);
        errdefer reached.deinit();
        reached.append(false)?;
        return FileUnits{
            .is_library = false,
            .units = std.array_list.Managed(Unit).init(allocator),
            .pieces = std.array_list.Managed(Piece).init(allocator),
            .interests = interests,
            .sites = sites,
            .named_exports = std.array_list.Managed(NamedExport).init(allocator),
            .is_region_reached = reached,
            .is_every_export_reached = false,
        };
    }
    ~init() {
        for (*u of _.units.items) u.~init();
        _.units.deinit();
        _.pieces.deinit();
        for (*l of _.interests.items) l.deinit();
        _.interests.deinit();
        for (*l of _.sites.items) l.deinit();
        _.sites.deinit();
        _.named_exports.deinit();
        _.is_region_reached.deinit();
    }
    fn clone(allocator: std.mem.Allocator): FileUnits! {
        let units = std.array_list.Managed(Unit).init(allocator);
        errdefer { for (*u of units.items) u.~init(); units.deinit(); }
        for (u of _.units.items) { units.append(u.clone(allocator)?)?; }
        let pieces = std.array_list.Managed(Piece).init(allocator);
        errdefer pieces.deinit();
        pieces.appendSlice(_.pieces.items)?;
        let interests = std.array_list.Managed(std.array_list.Managed(Interest)).init(allocator);
        errdefer { for (*l of interests.items) l.deinit(); interests.deinit(); }
        for (l of _.interests.items) {
            let sub = std.array_list.Managed(Interest).init(allocator);
            errdefer sub.deinit();
            sub.appendSlice(l.items)?;
            interests.append(sub)?;
        }
        let sites = std.array_list.Managed(std.array_list.Managed(ImportSiteKind)).init(allocator);
        errdefer { for (*l of sites.items) l.deinit(); sites.deinit(); }
        for (l of _.sites.items) {
            let sub = std.array_list.Managed(ImportSiteKind).init(allocator);
            errdefer sub.deinit();
            sub.appendSlice(l.items)?;
            sites.append(sub)?;
        }
        let named_exports = std.array_list.Managed(NamedExport).init(allocator);
        errdefer named_exports.deinit();
        named_exports.appendSlice(_.named_exports.items)?;
        let is_region_reached = std.array_list.Managed(bool).init(allocator);
        errdefer is_region_reached.deinit();
        is_region_reached.appendSlice(_.is_region_reached.items)?;
        return FileUnits{
            .is_library = _.is_library,
            .units = units,
            .pieces = pieces,
            .interests = interests,
            .sites = sites,
            .named_exports = named_exports,
            .is_region_reached = is_region_reached,
            .is_every_export_reached = _.is_every_export_reached,
        };
    }
}

pub struct ExportBindingPair { symbol: SymbolId, expr: ExprId, }

pub struct ExportObject { literal: ExprId, binding: ExportBindingPair?, }

pub struct ExportedFunction { name: Atom, unit: u32, }

pub struct FileScan {
    allocator: std.mem.Allocator,
    input: *const ReachInput,
    file: FileId,
    tree: *const LibraryTree,
    units: std.array_list.Managed(Unit),
    pieces: std.array_list.Managed(Piece),
    unit_of_function: std.AutoHashMap(FnId, u32),
    unit_of_class: std.AutoHashMap(ClassId, u32),
    classes: std.AutoHashMap(SymbolId, SymbolClass),
    export_object: ExportObject?,
    exported_functions: std.array_list.Managed(ExportedFunction),
    names_of_exported_bindings: std.AutoHashMap(ExprId, Atom),
    static fn init(
        allocator: std.mem.Allocator,
        input: *const ReachInput,
        file: FileId,
        tree: *const LibraryTree,
    ): FileScan {
        return FileScan{
            .allocator = allocator,
            .input = input,
            .file = file,
            .tree = tree,
            .units = std.array_list.Managed(Unit).init(allocator),
            .pieces = std.array_list.Managed(Piece).init(allocator),
            .unit_of_function = std.AutoHashMap(FnId, u32).init(allocator),
            .unit_of_class = std.AutoHashMap(ClassId, u32).init(allocator),
            .classes = std.AutoHashMap(SymbolId, SymbolClass).init(allocator),
            .export_object = null,
            .exported_functions = std.array_list.Managed(ExportedFunction).init(allocator),
            .names_of_exported_bindings = std.AutoHashMap(ExprId, Atom).init(allocator),
        };
    }
    ~init() {
        for (*u of _.units.items) u.~init();
        _.units.deinit();
        _.pieces.deinit();
        _.unit_of_function.deinit();
        _.unit_of_class.deinit();
        _.classes.deinit();
        _.exported_functions.deinit();
        _.names_of_exported_bindings.deinit();
    }
    fn add_unit(*_, function: FnId, written_at: TextRange, id: RuntimeFunction?)! {
        const unit_idx: u32 = @intCast(_.units.items.len);
        _.unit_of_function.put(function, unit_idx)?;
        _.pieces.append(Piece{ .written_at = written_at, .unit = unit_idx })?;
        let u = Unit.init(_.allocator, id);
        errdefer u.~init();
        u.functions.append(function)?;
        _.units.append(u)?;
    }
    fn add_class_unit(*_, class_id: ClassId)! {
        const unit_idx: u32 = @intCast(_.units.items.len);
        let u = Unit.init(_.allocator, null);
        errdefer u.~init();
        for (member_id of _.tree.classes[class_id].members) {
            const member = _.tree.members[member_id];
            const has_function = switch (member.kind) {
                .Method, .Getter, .Setter, .Constructor => member.func != NO_FN && _.tree.fns[member.func].has_body,
                else => false,
            };
            const has_plain_key = switch (member.key) {
                .Computed => false,
                else => true,
            };
            let is_decorated = false;
            for (mod_id of member.modifiers) {
                if (_.tree.modifiers[mod_id] == .Decorator) { is_decorated = true; break; }
            }
            if (has_function && has_plain_key && !is_decorated) {
                u.functions.append(member.func)?;
                _.pieces.append(Piece{ .written_at = member.loc, .unit = unit_idx })?;
            }
        }
        if (u.functions.items.len == 0) { u.~init(); return; }
        _.unit_of_class.put(class_id, unit_idx)?;
        _.units.append(u)?;
    }
    fn collect_library_units(*_)! {
        if (!_.tree.has_source) return;
        for (lf of _.tree.library_functions) {
            const func = _.tree.fns[lf.function];
            let id: RuntimeFunction? = null;
            if ((func.flags & FLAG_EXPORT) != 0 && func.name != NO_ATOM) {
                const export_name = _.input.library.atom_bytes(func.name);
                id = _.input.library.runtime_function(_.file, export_name);
            }
            _.add_unit(lf.function, lf.written_at, id)?;
        }
    }
    fn is_stable(binding: Binding): bool {
        return switch (binding) {
            .Symbol => |sym| _.tree.symbols[sym].is_stable,
            .Arguments, .CommonJs, .Free => false,
        };
    }
    fn is_plain_declaration(flags: u32, symbol: SymbolId): bool {
        return (flags & (FLAG_AMBIENT | FLAG_EXPORT | FLAG_DEFAULT)) == 0
            && symbol != NO_SYMBOL
            && _.tree.symbols[symbol].is_stable;
    }
    fn collect_module_units(*_)! {
        if (_.tree.has_eval_scopes) return;
        _.export_object = _.find_export_object();
        _.add_exported_functions()?;
        for (stmt_id of _.tree.body) {
            const stmt = _.tree.stmts[stmt_id];
            if (stmt.is_dead) continue;
            switch (stmt.kind) {
                .Fn => |function| {
                    const func = _.tree.fns[function];
                    if (func.has_body && _.is_plain_declaration(func.flags, func.declared_symbol)) {
                        _.add_unit(function, stmt.loc, null)?;
                    }
                },
                .Var => |declarations| {
                    for (decl_id of declarations) { _.add_function_constant(decl_id)?; }
                },
                .Class => |class_id| {
                    const cls = _.tree.classes[class_id];
                    if (_.is_plain_declaration(cls.flags, cls.declared_symbol)) { _.add_class_unit(class_id)?; }
                },
                else => {},
            }
        }
        _.add_statements_that_set_up_units()?;
    }
    fn find_unit_behind(*_, raw_object: ExprId): (u32?)! {
        let object = _.tree.skip_type_assertions(raw_object);
        if (mk := _.tree.exprs[object].member_key) {
            switch (mk.key) {
                .Name => |name| {
                    if (name == KNOWN_PROTOTYPE) { object = _.tree.skip_type_assertions(mk.object); }
                },
                else => {},
            }
        }
        switch (_.tree.exprs[object].kind) {
            .Ident => {},
            else => return null,
        }
        const symbol: SymbolId = switch (_.tree.exprs[object].binding) {
            .Symbol => |s| s,
            else => return null,
        };
        const cls = _.classify_symbol(symbol)?;
        return switch (cls) {
            .Unit => |u| u,
            .ExportObject, .Export, .Other => null,
        };
    }
    fn is_evaluated_without_calls(
        raw_expr: ExprId,
        functions: *std.array_list.Managed(FnId),
    ): bool! {
        const expr = _.tree.skip_type_assertions(raw_expr);
        switch (_.tree.exprs[expr].kind) {
            .Fn => |function| { functions.append(function)?; return true; },
            .Ident, .Null, .True, .False, .Number, .String => return true,
            .Dot => {
                const mk = _.tree.exprs[expr].member_key ?? return false;
                return switch (mk.key) {
                    .Name => |name| {
                        if (name != KNOWN_PROTOTYPE) return false;
                        const clean_obj = _.tree.skip_type_assertions(mk.object);
                        return switch (_.tree.exprs[clean_obj].kind) {
                            .Ident => true,
                            else => false,
                        };
                    },
                    else => false,
                };
            },
            .Object => |properties| {
                for (prop_id of properties) {
                    const prop = _.tree.props[prop_id];
                    const has_plain_key = switch (prop.key) {
                        .Name => true,
                        .Computed => |k| switch (_.tree.exprs[_.tree.skip_type_assertions(k)].kind) {
                            .Ident => true,
                            else => false,
                        },
                        .None, .Private => false,
                    };
                    if (!has_plain_key || prop.kind == .Spread) return false;
                    if (!(_.is_evaluated_without_calls(prop.value, functions)?)) return false;
                }
                return true;
            },
            else => return false,
        }
    }
    fn find_called_builtin(callee: ExprId): BuiltinId? {
        if (!_.tree.has_source) return null;
        const resolved = _.tree.exprs[callee].resolved_builtin ?? return null;
        return switch (resolved) {
            .Intrinsic => |intr| switch (intr) {
                .PrivateGlobal, .PrivateName => _.tree.exprs[callee].private_builtin_id,
                .Other => _.tree.exprs[callee].builtin_id,
            },
            .Builtin, .DynamicGlobal => _.tree.exprs[callee].builtin_id,
        };
    }
    fn find_unit_that_is_set_up(
        *_,
        expr_id: ExprId,
        functions: *std.array_list.Managed(FnId),
    ): (u32?)! {
        switch (_.tree.exprs[expr_id].kind) {
            .Assign => |a| {
                if (a.has_op) return null;
                const mk = _.tree.exprs[a.target].member_key ?? return null;
                const has_plain_key = switch (mk.key) {
                    .Name => true,
                    .Computed => |k| switch (_.tree.exprs[_.tree.skip_type_assertions(k)].kind) {
                        .Ident => true,
                        else => false,
                    },
                    .PrivateName => false,
                };
                if (!has_plain_key) return null;
                const unit = (_.find_unit_behind(mk.object)?) ?? return null;
                if (_.is_evaluated_without_calls(a.value, functions)?) { return unit; }
                return null;
            },
            .Call => |call_id| {
                const call = _.tree.calls[call_id];
                const callee = _.tree.skip_type_assertions(call.callee);
                const builtin = _.find_called_builtin(callee) ?? return null;
                const sets_up_first = builtin == BUILTIN_OBJECT_DEFINE_PROPERTY
                    || builtin == BUILTIN_OBJECT_DEFINE_PROPERTIES
                    || builtin == BUILTIN_OBJECT_SET_PROTOTYPE_OF
                    || builtin == BUILTIN_PRIVATE_GLOBALS_TO_CLASS;
                if (!sets_up_first || call.args.len == 0) return null;
                const unit = (_.find_unit_behind(call.args[0])?) ?? return null;
                let i: usize = 1;
                while (i < call.args.len) : (i += 1) {
                    if (!(_.is_evaluated_without_calls(call.args[i], functions)?)) { return null; }
                }
                return unit;
            },
            else => return null,
        }
    }
    fn add_statements_that_set_up_units(*_)! {
        for (stmt_id of _.tree.body) {
            const stmt = _.tree.stmts[stmt_id];
            if (stmt.is_dead) continue;
            const expr_id: ExprId = switch (stmt.kind) {
                .Expr => |e| e,
                else => continue,
            };
            let functions = std.array_list.Managed(FnId).init(_.allocator);
            defer functions.deinit();
            const unit_opt = _.find_unit_that_is_set_up(expr_id, &functions)?;
            if (unit := unit_opt) {
                _.pieces.append(Piece{ .written_at = stmt.loc, .unit = unit })?;
                for (func of functions.items) {
                    _.unit_of_function.put(func, unit)?;
                    _.units.items[unit].functions.append(func)?;
                }
            }
        }
    }
    fn add_function_constant(*_, decl_id: VarDeclId)! {
        const node = _.tree.var_decls[decl_id];
        if (node.init == NO_EXPR) return;
        const initializer = _.tree.skip_type_assertions(node.init);
        const function: FnId = switch (_.tree.exprs[initializer].kind) {
            .Fn => |f| f,
            else => { return; },
        };
        const is_ident_pat = switch (_.tree.pats[node.pat].kind) {
            .Ident => true,
            else => false,
        };
        const is_plain_name = is_ident_pat && (node.flags & (FLAG_AMBIENT | FLAG_EXPORT)) == 0;
        if (is_plain_name && _.is_stable(_.tree.pats[node.pat].initialized_binding)) {
            const written_at = TextRange{ .start = _.tree.exprs[initializer].pos, .end = _.tree.exprs[initializer].end };
            _.add_unit(function, written_at, null)?;
        }
    }
    fn find_export_object(): ExportObject? {
        let exported_opt: ExprId? = null;
        for (stmt_id of _.tree.body) {
            switch (_.tree.stmts[stmt_id].kind) {
                .ExportDefault => |e| { exported_opt = _.tree.skip_type_assertions(e); break; },
                else => {},
            }
        }
        const exported = exported_opt ?? return null;
        switch (_.tree.exprs[exported].kind) {
            .Object => return ExportObject{ .literal = exported, .binding = null },
            else => {},
        }
        const symbol: SymbolId = switch (_.tree.exprs[exported].binding) {
            .Symbol => |s| s,
            else => return null,
        };
        if (!_.tree.symbols[symbol].is_stable) return null;
        const initializer: ExprId = switch (_.tree.symbols[symbol].initializer) {
            .Expression => |e| e,
            else => return null,
        };
        const literal = _.tree.skip_type_assertions(initializer);
        return switch (_.tree.exprs[literal].kind) {
            .Object => ExportObject{
                .literal = literal,
                .binding = ExportBindingPair{ .symbol = symbol, .expr = exported },
            },
            else => null,
        };
    }
    fn add_exported_functions(*_)! {
        const eo = _.export_object ?? return;
        const properties: []const PropId = switch (_.tree.exprs[eo.literal].kind) {
            .Object => |props| props,
            else => { return; },
        };
        for (prop_id of properties) {
            const prop = _.tree.props[prop_id];
            if (prop.value == NO_EXPR) continue;
            const value = _.tree.skip_type_assertions(prop.value);
            const name: Atom = switch (prop.key) {
                .Name => |n| n,
                else => continue,
            };
            switch (_.tree.exprs[value].kind) {
                .Fn => |function| {
                    const unit_idx: u32 = @intCast(_.units.items.len);
                    _.exported_functions.append(ExportedFunction{ .name = name, .unit = unit_idx })?;
                    const written_at = TextRange{ .start = _.tree.exprs[value].pos, .end = _.tree.exprs[value].end };
                    _.add_unit(function, written_at, null)?;
                },
                .Ident => {
                    if (prop.kind == .Init || prop.kind == .Shorthand) { _.names_of_exported_bindings.put(value, name)?; }
                },
                else => {},
            }
        }
    }
    fn region_of(position: u32): u32 {
        let following: usize = 0;
        while (following < _.pieces.items.len && _.pieces.items[following].written_at.start <= position) : (following += 1) {}
        if (following > 0) {
            const piece = _.pieces.items[following - 1];
            if (position < piece.written_at.end) { return piece.unit + 1; }
        }
        return TOP_LEVEL;
    }
    fn find_loaded_file(call: ExprId): FileId? {
        const candidates: [3]ImportSiteKind = [
            ImportSiteKind{ .Require = call },
            ImportSiteKind{ .ImportMetaRequire = call },
            ImportSiteKind{ .GetBuiltinModule = call },
        ];
        for (site of candidates) {
            if (target := _.tree.find_site_target(site)) {
                return switch (target) {
                    .Module => |m| switch (m) {
                        .File => |f| f,
                        .Inner => |f| f,
                        .Facade => |f| f,
                        .Check => |f| f,
                        .Runtime, .External => null,
                    },
                    .OneOf, .AnyModule, .Nothing => null,
                };
            }
        }
        return null;
    }
    fn classify_symbol(*_, symbol: SymbolId): SymbolClass! {
        if (cached := _.classes.get(symbol)) { return cached; }
        const computed = _.compute_symbol_class(symbol);
        _.classes.put(symbol, computed)?;
        return computed;
    }
    fn compute_symbol_class(symbol: SymbolId): SymbolClass {
        if (eo := _.export_object) {
            if (b := eo.binding) {
                if (b.symbol == symbol) return SymbolClass{ .ExportObject = _.file };
            }
        }
        if (!_.tree.symbols[symbol].is_stable) return .Other;
        return switch (_.tree.symbols[symbol].initializer) {
            .Function => |function| {
                if (unit := _.unit_of_function.get(function)) {
                    return SymbolClass{ .Unit = unit };
                }
                return .Other;
            },
            .Expression => |raw_init| {
                const initializer = _.tree.skip_type_assertions(raw_init);
                return switch (_.tree.exprs[initializer].kind) {
                    .Fn => |function| {
                        if (unit := _.unit_of_function.get(function)) {
                            return SymbolClass{ .Unit = unit };
                        }
                        return .Other;
                    },
                    else => {
                        if (target := _.find_loaded_file(initializer)) {
                            return SymbolClass{ .ExportObject = target };
                        }
                        return .Other;
                    },
                };
            },
            .PatternProperty => |pp| {
                const target = _.find_loaded_file(_.tree.skip_type_assertions(pp.source)) ?? return .Other;
                const name = pp.first_name ?? return .Other;
                return SymbolClass{ .Export = ExportTarget{ .file = target, .name = name } };
            },
            .Class => |class_id| {
                if (unit := _.unit_of_class.get(class_id)) {
                    return SymbolClass{ .Unit = unit };
                }
                return .Other;
            },
            .Other => .Other,
        };
    }
    fn classify_holder_use(raw_holder: ExprId): HolderUse {
        const info = _.tree.find_parent_past_casts(raw_holder);
        const parent_expr: ExprId = switch (info.parent) {
            .Expr => |p| p,
            .VarInit => |decl| return HolderUse{ .Initializer = decl },
            .Stmt => |stmt| {
                return switch (_.tree.stmts[stmt].kind) {
                    .Expr => .NothingRead,
                    else => .Other,
                };
            },
            .Other => return .Other,
        };
        if (mk := _.tree.exprs[parent_expr].member_key) {
            switch (mk.key) {
                .Name => |name| {
                    if (mk.object == info.expr && _.tree.exprs[parent_expr].is_only_read) {
                        return HolderUse{ .Member = name };
                    }
                },
                else => {},
            }
        }
        return switch (_.tree.exprs[parent_expr].kind) {
            .Call => |call_id| if (_.is_only_looked_at(call_id, info.expr)) .NothingRead else .Other,
            else => .Other,
        };
    }
    fn is_only_looked_at(call_id: CallId, operand: ExprId): bool {
        const call = _.tree.calls[call_id];
        if (call.args.len == 0 || call.args[0] != operand) return false;
        const callee = _.tree.skip_type_assertions(call.callee);
        const builtin = _.find_called_builtin(callee) ?? return false;
        return builtin == BUILTIN_OBJECT_DEFINE_PROPERTY
            || builtin == BUILTIN_OBJECT_DEFINE_PROPERTIES
            || builtin == BUILTIN_REFLECT_DEFINE_PROPERTY
            || builtin == BUILTIN_OBJECT_KEYS
            || builtin == BUILTIN_OBJECT_GET_OWN_PROPERTY_NAMES
            || builtin == BUILTIN_REFLECT_OWN_KEYS;
    }
    fn is_function_only_looked_at(reference: ExprId): bool {
        const parent = _.tree.exprs[reference].parent;
        const call_id: CallId = switch (parent) {
            .Stmt => |stmt| {
                return switch (_.tree.stmts[stmt].kind) {
                    .If => |d| d.test_expr == reference,
                    else => false,
                };
            },
            .Expr => |p| switch (_.tree.exprs[p].kind) {
                .Call => |c| if (_.tree.calls[c].callee != reference) c else return false,
                else => return false,
            },
            else => return false,
        };
        const call = _.tree.calls[call_id];
        const callee = _.tree.skip_type_assertions(call.callee);
        const called: SymbolId = switch (_.tree.exprs[callee].binding) {
            .Symbol => |s| s,
            else => return false,
        };
        const function: FnId = switch (_.tree.symbols[called].initializer) {
            .Function => |f| f,
            else => return false,
        };
        const uses_arguments = (_.tree.fns[function].fn_flags & FN_FLAG_USES_ARGUMENTS) != 0;
        let has_spread = false;
        let arg_index: usize? = null;
        let i: usize = 0;
        while (i < call.args.len) : (i += 1) {
            const arg = call.args[i];
            switch (_.tree.exprs[arg].kind) {
                .Spread => has_spread = true,
                else => {},
            }
            if (arg == reference && arg_index == null) { arg_index = i; }
        }
        if (!_.tree.symbols[called].is_stable || uses_arguments || has_spread) { return false; }
        const index = arg_index ?? return false;
        const params = _.tree.fns[function].params;
        if (index >= params.len) return false;
        const pat = _.tree.params[params[index]].pat;
        switch (_.tree.pats[pat].kind) {
            .Ident => {},
            else => return false,
        }
        const symbol = _.tree.pats[pat].declared_symbol;
        if (symbol == NO_SYMBOL || !_.tree.symbols[symbol].is_stable) return false;
        let expr_i: usize = 0;
        while (expr_i < _.tree.exprs.len) : (expr_i += 1) {
            const node = _.tree.exprs[expr_i];
            const is_ident = switch (node.kind) { .Ident => true, else => false };
            if (!is_ident) continue;
            const matches_sym = switch (node.binding) {
                .Symbol => |s| s == symbol,
                else => false,
            };
            if (!matches_sym) continue;
            switch (node.parent) {
                .Expr => |p| {
                    switch (_.tree.exprs[p].kind) {
                        .Call => |c| { if (!_.is_only_looked_at(c, @intCast(expr_i))) return false; },
                        else => return false,
                    }
                },
                else => return false,
            }
        }
        return true;
    }
    fn is_followed_by_references(*_, pat_id: PatId): bool! {
        return switch (_.tree.pats[pat_id].initialized_binding) {
            .Symbol => |sym| switch (_.classify_symbol(sym)?) {
                .Other => false,
                else => true,
            },
            .Arguments, .CommonJs, .Free => false,
        };
    }
    fn add_initialized_names(
        *_,
        decl_id: VarDeclId,
        target: FileId,
        interests: *std.array_list.Managed(Interest),
    )! {
        const pattern = _.tree.var_decls[decl_id].pat;
        const every_export = Interest{ .EveryExport = ModuleRef{ .File = target } };
        switch (_.tree.pats[pattern].kind) {
            .Ident => {
                if (!(_.is_followed_by_references(pattern)?)) { interests.append(every_export)?; }
            },
            .Object => |properties| {
                for (prop_id of properties) {
                    const prop = _.tree.props[prop_id];
                    if (prop.is_rest) { interests.append(every_export)?; continue; }
                    switch (prop.key) {
                        .Name => |name| {
                            const is_name = switch (_.tree.pats[prop.pat_value].kind) {
                                .Ident => true,
                                else => false,
                            };
                            if (!(is_name && (_.is_followed_by_references(prop.pat_value)?))) {
                                interests.append(Interest{
                                    .Export = ExportTarget{ .file = target, .name = name },
                                })?;
                            }
                        },
                        else => interests.append(every_export)?,
                    }
                }
            },
            .Array, .Missing => interests.append(every_export)?,
        }
    }
    fn add_site(*_, site: ImportSiteKind, interests: *std.array_list.Managed(Interest))! {
        const target_opt = _.tree.find_site_target(site);
        const site_target = target_opt ?? return;
        let target: ModuleRef = undefined;
        switch (site_target) {
            .Module => |m| target = m,
            .OneOf => |candidates| {
                for (cand of candidates) {
                    interests.append(Interest{ .EveryExport = cand })?;
                }
                return;
            },
            .AnyModule, .Nothing => { return; },
        }
        const loaded_call = site.call();
        if (call := loaded_call) {
            switch (target) {
                .File => |file| {
                    interests.append(Interest{ .Evaluation = target })?;
                    switch (_.classify_holder_use(call)) {
                        .Member => |name| {
                            interests.append(Interest{
                                .Export = ExportTarget{ .file = file, .name = name },
                            })?;
                        },
                        .Initializer => |decl_id| { _.add_initialized_names(decl_id, file, interests)?; },
                        .NothingRead => {},
                        .Other => interests.append(Interest{ .EveryExport = target })?,
                    }
                    return;
                },
                else => {},
            }
        }
        interests.append(Interest{ .EveryExport = target })?;
    }
    fn add_named_exports(*_, named_exports: *std.array_list.Managed(NamedExport))! {
        for (stmt_id of _.tree.body) {
            const export_id: ExportId = switch (_.tree.stmts[stmt_id].kind) {
                .ExportNamed => |e| e,
                else => continue,
            };
            const clause = _.tree.exports[export_id];
            if (clause.has_module_specifier || clause.type_only) continue;
            for (item_id of clause.items) {
                const item = _.tree.export_items[item_id];
                const symbol: SymbolId = switch (item.binding) {
                    .Symbol => |s| s,
                    else => continue,
                };
                const cls = _.classify_symbol(symbol)?;
                const interest: Interest = switch (cls) {
                    .Other => Interest{ .Evaluation = ModuleRef{ .File = _.file } },
                    .Unit => |u| Interest{ .Unit = u },
                    .Export => |et| Interest{ .Export = et },
                    .ExportObject => |target| Interest{ .EveryExport = ModuleRef{ .File = target } },
                };
                named_exports.append(NamedExport{ .name = item.exported, .interest = interest })?;
            }
        }
    }
    fn add_names_made_by_evaluation(named_exports: *std.array_list.Managed(NamedExport))! {
        const eo = _.export_object ?? return;
        const properties: []const PropId = switch (_.tree.exprs[eo.literal].kind) {
            .Object => |props| props,
            else => { return; },
        };
        let listed = std.AutoHashMap(Atom, void).init(_.allocator);
        defer listed.deinit();
        for (exp of named_exports.items) {
            listed.put(exp.name, {})?;
        }
        for (prop_id of properties) {
            switch (_.tree.props[prop_id].key) {
                .Name => |name| {
                    if (!listed.contains(name)) {
                        listed.put(name, {})?;
                        named_exports.append(NamedExport{
                            .name = name,
                            .interest = Interest{ .Evaluation = ModuleRef{ .File = _.file } },
                        })?;
                    }
                },
                else => {},
            }
        }
    }
    fn scan(*_): FileUnits! {
        let is_library = false;
        switch (_.tree.kind) {
            .RuntimeFunctions => { _.collect_library_units()?; is_library = true; },
            .RuntimeModule => { _.collect_module_units()?; is_library = false; },
            else => return FileUnits.without_code(_.allocator),
        }
        sort_pieces_by_start(_.pieces.items);
        const region_count = _.units.items.len + 1;
        let interests = std.array_list.Managed(std.array_list.Managed(Interest)).init(_.allocator);
        errdefer { for (*l of interests.items) l.deinit(); interests.deinit(); }
        let sites = std.array_list.Managed(std.array_list.Managed(ImportSiteKind)).init(_.allocator);
        errdefer { for (*l of sites.items) l.deinit(); sites.deinit(); }
        let is_region_reached = std.array_list.Managed(bool).init(_.allocator);
        errdefer is_region_reached.deinit();
        let r: usize = 0;
        while (r < region_count) : (r += 1) {
            interests.append(std.array_list.Managed(Interest).init(_.allocator))?;
            sites.append(std.array_list.Managed(ImportSiteKind).init(_.allocator))?;
            is_region_reached.append(false)?;
        }
        let named_exports = std.array_list.Managed(NamedExport).init(_.allocator);
        errdefer named_exports.deinit();
        let expr_i: usize = 0;
        while (expr_i < _.tree.exprs.len) : (expr_i += 1) {
            const reference: ExprId = @intCast(expr_i);
            const node = _.tree.exprs[expr_i];
            const is_ident = switch (node.kind) { .Ident => true, else => false };
            if (!is_ident) continue;
            const symbol: SymbolId = switch (node.binding) {
                .Symbol => |s| s,
                else => continue,
            };
            const is_evaluated = node.is_evaluated_ident && !node.is_dead && !node.is_in_type_query;
            let is_export_ref = false;
            if (eo := _.export_object) {
                if (b := eo.binding) { is_export_ref = b.expr == reference; }
            }
            if (!is_evaluated || is_export_ref) continue;
            const cls = _.classify_symbol(symbol)?;
            let interest: Interest = undefined;
            let has_interest = true;
            switch (cls) {
                .Other => has_interest = false,
                .Unit => |u| {
                    if (_.is_function_only_looked_at(reference)) {
                        has_interest = false;
                    } else {
                        interest = Interest{ .Unit = u };
                    }
                },
                .Export => |et| interest = Interest{ .Export = et },
                .ExportObject => |target| {
                    switch (_.classify_holder_use(reference)) {
                        .Member => |name| {
                            interest = Interest{ .Export = ExportTarget{ .file = target, .name = name } };
                        },
                        .NothingRead => has_interest = false,
                        .Initializer => |decl_id| {
                            const region = _.region_of(node.pos);
                            _.add_initialized_names(decl_id, target, &interests.items[region])?;
                            has_interest = false;
                        },
                        .Other => {
                            interest = Interest{ .EveryExport = ModuleRef{ .File = target } };
                        },
                    }
                },
            }
            if (!has_interest) continue;
            if (exp_name := _.names_of_exported_bindings.get(reference)) {
                named_exports.append(NamedExport{ .name = exp_name, .interest = interest })?;
            } else { const region = _.region_of(node.pos); interests.items[region].append(interest)?; }
        }
        if (!is_library) { _.add_named_exports(&named_exports)?; }
        for (ef of _.exported_functions.items) {
            named_exports.append(NamedExport{
                .name = ef.name,
                .interest = Interest{ .Unit = ef.unit },
            })?;
        }
        _.add_names_made_by_evaluation(&named_exports)?;
        for (site of _.tree.import_sites) {
            let region: u32 = TOP_LEVEL;
            if (call := site.kind.call()) {
                if (_.tree.exprs[call].is_dead) continue;
                region = _.region_of(_.tree.exprs[call].pos);
            }
            sites.items[region].append(site.kind)?;
            _.add_site(site.kind, &interests.items[region])?;
        }
        const out_units = _.units;
        _.units = std.array_list.Managed(Unit).init(_.allocator);
        const out_pieces = _.pieces;
        _.pieces = std.array_list.Managed(Piece).init(_.allocator);
        return FileUnits{
            .is_library = is_library,
            .units = out_units,
            .pieces = out_pieces,
            .interests = interests,
            .sites = sites,
            .named_exports = named_exports,
            .is_region_reached = is_region_reached,
            .is_every_export_reached = false,
        };
    }
}

pub struct KnownFile {
    file: FileId,
    version: u32,
    units: FileUnits,
    uses: std.array_list.Managed(RuntimeUses?),
    ~init() {
        _.units.~init();
        for (*u of _.uses.items) {
            if (u.* != null) { u.*.?.~init(); u.* = null; }
        }
        _.uses.deinit();
    }
}

pub struct KnownRegions {
    allocator: std.mem.Allocator,
    files: std.array_list.Managed(KnownFile),
    static fn init(allocator: std.mem.Allocator): KnownRegions {
        return KnownRegions{ .allocator = allocator, .files = std.array_list.Managed(KnownFile).init(allocator) };
    }
    ~init() { for (*kf of _.files.items) kf.~init(); _.files.deinit(); }
    fn find_mut(*_, file: FileId): (*KnownFile)? {
        let i: usize = 0;
        while (i < _.files.items.len) : (i += 1) { if (_.files.items[i].file == file) return &_.files.items[i]; }
        return null;
    }
    fn find_const(file: FileId): (*const KnownFile)? {
        const items = _.files.items;
        let i: usize = 0;
        while (i < items.len) : (i += 1) { if (items[i].file == file) return &items[i]; }
        return null;
    }
    fn forget_files_laid_again(*_, library: *const LoadedLibrary) {
        let write_i: usize = 0;
        for (*kf of _.files.items) {
            const cur_ver: u32 = if (t := library.tree(kf.file)) t.version else std.math.maxInt(u32);
            if (kf.version == cur_ver) {
                _.files.items[write_i] = kf.*;
                write_i += 1;
            } else { kf.~init(); }
        }
        _.files.items.len = write_i;
    }
}

pub struct PendingRegion { file: FileId, region: u32, }

pub struct ImportEdge { importer: FileId, imported: FileId, }

pub struct FunctionLocation { file: FileId, unit: u32, }

pub struct SiteModuleTarget { site: ImportSiteKind, module: RuntimeModule?, }

pub struct RegionText {
    file: FileId,
    region: u32,
    ranges: std.array_list.Managed(TextRange),
    targets: std.array_list.Managed(SiteModuleTarget),
    ~init() { _.ranges.deinit(); _.targets.deinit(); }
}

pub fn never_runs(tree: *const LibraryTree): bool { return tree.is_left_out && !tree.is_placeholder; }

pub fn asks_nothing_of_library(tree: *const LibraryTree): bool {
    if (!never_runs(tree)) return false;
    for (answer of tree.code_answers) {
        switch (answer) {
            .File, .Erased => {},
            else => return false,
        }
    }
    return true;
}

pub fn loads_modules_by_computed_names(application: *const LoadedLibrary): bool {
    for (file of application.code_files) {
        const tree = application.tree(file) ?? continue;
        if (never_runs(tree)) continue;
        if (!tree.has_graph_record || !tree.has_source || tree.loads_unknown_modules) { return true; }
        for (site of tree.import_sites) {
            if (site.is_computed_unbounded && !site.has_path_alone_reason) { return true; }
        }
    }
    return false;
}

pub fn find_reached_runtime_code(
    allocator: std.mem.Allocator,
    input: *const ReachInput,
    known: (*KnownRegions)?,
): ReachedRuntimeCode! {
    let walk = Walk.init(allocator, input, known)?;
    defer walk.~init();
    walk.run()?;
    return walk.finish();
}

pub struct Walk {
    allocator: std.mem.Allocator,
    input: *const ReachInput,
    known: (*KnownRegions)?,
    files: std.array_list.Managed(FileUnits?),
    function_by_id: std.AutoHashMap(RuntimeFunction, FunctionLocation),
    is_file_reached: std.array_list.Managed(bool),
    reads_imports_by_name: bool,
    pending: std.array_list.Managed(PendingRegion),
    notes_imports: bool,
    asking_file: FileId?,
    imports: std.array_list.Managed(ImportEdge),
    static fn init(
        allocator: std.mem.Allocator,
        input: *const ReachInput,
        known: (*KnownRegions)?,
    ): Walk! {
        const file_count = input.library.file_count();
        let files = std.array_list.Managed(FileUnits?).init(allocator);
        errdefer files.deinit();
        files.appendNTimes(null, file_count)?;
        let is_file_reached = std.array_list.Managed(bool).init(allocator);
        errdefer is_file_reached.deinit();
        is_file_reached.appendNTimes(false, file_count)?;
        let walk = Walk{
            .allocator = allocator,
            .input = input,
            .known = known,
            .files = files,
            .function_by_id = std.AutoHashMap(RuntimeFunction, FunctionLocation).init(allocator),
            .is_file_reached = is_file_reached,
            .reads_imports_by_name = false,
            .pending = std.array_list.Managed(PendingRegion).init(allocator),
            .notes_imports = false,
            .asking_file = null,
            .imports = std.array_list.Managed(ImportEdge).init(allocator),
        };
        errdefer walk.~init();
        for (file of input.library.code_files) {
            const tree = input.library.tree(file) ?? continue;
            const is_rt_fns = switch (tree.kind) { .RuntimeFunctions => true, else => false };
            if (!is_rt_fns) continue;
            const units = walk.units_of(file)?;
            let idx: u32 = 0;
            for (u of units.units.items) {
                if (fid := u.id) {
                    walk.function_by_id.put(fid, FunctionLocation{ .file = file, .unit = idx })?;
                }
                idx += 1;
            }
        }
        return walk;
    }
    ~init() {
        for (*f of _.files.items) {
            if (f.* != null) { f.*.?.~init(); f.* = null; }
        }
        _.files.deinit();
        _.function_by_id.deinit();
        _.is_file_reached.deinit();
        _.pending.deinit();
        _.imports.deinit();
    }
    fn run(*_)! {
        _.reach_roots()?;
        while (_.pending.items.len > 0) { _.visit_pending_regions()?; }
    }
    fn scan(*_, file: FileId): FileUnits! {
        const tree = _.input.library.tree(file) ?? return FileUnits.without_code(_.allocator);
        if (known := _.known) {
            if (existing := known.find_mut(file)) {
                if (existing.version == tree.version) { return existing.units.clone(_.allocator); }
                existing.units.~init();
                let scanner = FileScan.init(_.allocator, _.input, file, tree);
                defer scanner.~init();
                existing.units = scanner.scan()?;
                existing.version = tree.version;
                for (*u of existing.uses.items) {
                    if (u.* != null) { u.*.?.~init(); u.* = null; }
                }
                existing.uses.clearRetainingCapacity();
                existing.uses.appendNTimes(null, existing.units.interests.items.len)?;
                return existing.units.clone(_.allocator);
            }
            let scanner = FileScan.init(_.allocator, _.input, file, tree);
            defer scanner.~init();
            let scanned = scanner.scan()?;
            errdefer scanned.~init();
            let uses = std.array_list.Managed(RuntimeUses?).init(_.allocator);
            errdefer uses.deinit();
            uses.appendNTimes(null, scanned.interests.items.len)?;
            let copy = scanned.clone(_.allocator)?;
            errdefer copy.~init();
            known.files.append(KnownFile{ .file = file, .version = tree.version, .units = scanned, .uses = uses })?;
            return copy;
        }
        let scanner = FileScan.init(_.allocator, _.input, file, tree);
        defer scanner.~init();
        return scanner.scan();
    }
    fn units_of(*_, file: FileId): (*FileUnits)! {
        if (_.files.items[file] == null) { _.files.items[file] = _.scan(file)?; }
        return &_.files.items[file].?;
    }
    fn note_import(*_, imported: FileId?)! {
        if (importer := _.asking_file) {
            if (imp := imported) {
                _.imports.append(ImportEdge{ .importer = importer, .imported = imp })?;
            }
        }
    }
    fn reach_uses(*_, uses: *const RuntimeUses)! {
        if (_.notes_imports) {
            for (module of uses.modules.items) { _.note_import(_.input.library.find_module_file(module))?; }
        }
        for (module of uses.modules.items) {
            _.evaluate(ModuleRef{ .Runtime = module })?;
        }
        for (module of uses.modules_read_whole.items) {
            _.reach_every_export(ModuleRef{ .Runtime = module })?;
        }
        for (exp of uses.exports_read.items) {
            const single: [1][]const u8 = [exp.name];
            _.reach_exports_named(ModuleRef{ .Runtime = exp.module }, single[0..1])?;
        }
        for (function of uses.functions.items) { _.reach_function(function)?; }
    }
    fn reach_named_imports(*_, application: *const LoadedLibrary, file: FileId): (std.array_list.Managed(RuntimeModule))! {
        let read_by_name = std.array_list.Managed(RuntimeModule).init(_.allocator);
        errdefer read_by_name.deinit();
        if (!_.reads_imports_by_name) return read_by_name;
        let read_whole = std.array_list.Managed(RuntimeModule).init(_.allocator);
        defer read_whole.deinit();
        const tree = application.tree(file) ?? return read_by_name;
        for (mr of tree.module_reads) {
            if (names := mr.names) {
                let text_names = std.array_list.Managed([]const u8).init(_.allocator);
                defer text_names.deinit();
                for (atom of names) {
                    const bytes = application.atom_bytes(atom);
                    let dup = false;
                    for (prev of text_names.items) {
                        if (std.mem.eql(u8, prev, bytes)) { dup = true; break; }
                    }
                    if (!dup) { text_names.append(bytes)?; }
                }
                _.reach_exports_named(ModuleRef{ .Runtime = mr.module }, text_names.items)?;
                read_by_name.append(mr.module)?;
            } else { read_whole.append(mr.module)?; }
        }
        let write_i: usize = 0;
        for (m of read_by_name.items) {
            let is_whole = false;
            for (w of read_whole.items) {
                if (w == m) { is_whole = true; break; }
            }
            if (!is_whole) { read_by_name.items[write_i] = m; write_i += 1; }
        }
        read_by_name.items.len = write_i;
        return read_by_name;
    }
    fn reach_roots(*_)! {
        switch (_.input.application) {
            .Bound => |app| {
                _.reads_imports_by_name = !loads_modules_by_computed_names(app);
                _.reach_what_application_asks(app)?;
            },
            .Asks => |uses| { _.reads_imports_by_name = false; _.reach_uses(uses)?; },
        }
        if (_.input.can_load_code_at_run_time) {
            if (threads := _.input.library.worker_threads_module) {
                _.evaluate(ModuleRef{ .Runtime = threads })?;
            }
        }
        for (file of _.input.library.code_files) {
            const tree = _.input.library.tree(file) ?? continue;
            const is_rt_fns = switch (tree.kind) { .RuntimeFunctions => true, else => false };
            if (!is_rt_fns) continue;
            const units = _.units_of(file)?;
            let has_any_id = false;
            for (u of units.units.items) {
                if (u.id != null) { has_any_id = true; break; }
            }
            if (!has_any_id) { _.reach_all_units(file)?; }
        }
    }
    fn reach_what_application_asks(*_, application: *const LoadedLibrary)! {
        for (file of application.code_files) {
            const tree = application.tree(file) ?? continue;
            if (asks_nothing_of_library(tree)) continue;
            let read_by_name = _.reach_named_imports(application, file)?;
            defer read_by_name.deinit();
            for (answer of tree.code_answers) {
                switch (answer) {
                    .HostModule => |mod_id| {
                        let already_named = false;
                        for (m of read_by_name.items) {
                            if (m == mod_id) { already_named = true; break; }
                        }
                        if (!already_named) {
                            _.reach_every_export(ModuleRef{ .Runtime = mod_id })?;
                        }
                    },
                    else => {},
                }
            }
            if (tree.has_source) {
                let uses_ptr: *const RuntimeUses = tree.static_uses;
                switch (_.input.uses) {
                    .OfKeptCode => |kept_map| {
                        if (u := kept_map.get(file)) { uses_ptr = u; }
                    },
                    .OfFiles, .OfFilesAndUnseenCode => {},
                }
                _.reach_uses(uses_ptr)?;
                for (named_mod of tree.named_modules) {
                    _.reach_every_export(ModuleRef{ .Runtime = named_mod })?;
                }
            }
        }
    }
    fn find_file(module: ModuleRef): FileId? {
        return switch (module) {
            .File => |f| f,
            .Inner => |f| f,
            .Facade => |f| f,
            .Check => |f| f,
            .Runtime => |m| _.input.library.find_module_file(m),
            .External => null,
        };
    }
    fn is_public_module(file: FileId): bool {
        if (tree := _.input.library.tree(file)) { return tree.is_public_module; }
        return false;
    }
    fn reach_region(*_, file: FileId, region: u32): bool! {
        const units = _.units_of(file)?;
        if (units.is_region_reached.items[region]) { return false; }
        units.is_region_reached.items[region] = true;
        _.pending.append(PendingRegion{ .file = file, .region = region })?;
        const is_first_of_file = !_.is_file_reached.items[file];
        _.is_file_reached.items[file] = true;
        if (region == TOP_LEVEL && !_.reads_imports_by_name && _.is_public_module(file)) {
            _.reach_every_export(ModuleRef{ .File = file })?;
        }
        if (is_first_of_file && _.input.can_load_code_at_run_time) { _.reach_all_units(file)?; }
        return is_first_of_file;
    }
    fn reach_all_units(*_, file: FileId)! {
        const count = (_.units_of(file)?).units.items.len;
        let idx: usize = 0;
        while (idx < count) : (idx += 1) { _.reach_unit(file, @intCast(idx))?; }
    }
    fn reach_anonymous_units(*_, file: FileId)! {
        const count = (_.units_of(file)?).units.items.len;
        let idx: usize = 0;
        while (idx < count) : (idx += 1) {
            if ((_.units_of(file)?).units.items[idx].id == null) { _.reach_unit(file, @intCast(idx))?; }
        }
    }
    fn reach_unit(*_, file: FileId, unit: u32)! {
        const is_first_of_file = _.reach_region(file, unit + 1)?;
        if (!(_.units_of(file)?).is_library) { * = _.reach_region(file, TOP_LEVEL)?; return; }
        if (is_first_of_file) { _.reach_anonymous_units(file)?; }
    }
    fn reach_function(*_, function: RuntimeFunction)! {
        if (loc := _.function_by_id.fetchRemove(function)) { _.reach_unit(loc.value.file, loc.value.unit)?; }
    }
    fn evaluate(*_, module: ModuleRef)! {
        const file = _.find_file(module) ?? return;
        if ((_.units_of(file)?).is_library) { _.reach_all_units(file)?; return; }
        * = _.reach_region(file, TOP_LEVEL)?;
    }
    fn reads_this(file: FileId, function: FnId): bool {
        const tree = _.input.library.tree(file) ?? return false;
        const fn_node = tree.fns[function];
        return fn_node.kind != .Arrow && (fn_node.contains_this || fn_node.evaluates_own_this);
    }
    fn reach_export(*_, file: FileId, name: Atom)! {
        _.evaluate(ModuleRef{ .File = file })?;
        let interests = std.array_list.Managed(Interest).init(_.allocator);
        defer interests.deinit();
        {
            const units = _.units_of(file)?;
            for (exp of units.named_exports.items) {
                if (exp.name == name) { interests.append(exp.interest)?; }
            }
        }
        for (interest of interests.items) {
            switch (interest) {
                .Unit => |unit| {
                    const fns = (_.units_of(file)?).units.items[unit].functions.items;
                    if (fns.len == 1 && _.reads_this(file, fns[0])) {
                        _.reach_every_export(ModuleRef{ .File = file })?;
                    }
                },
                else => {},
            }
            _.follow(file, interest)?;
        }
    }
    fn reach_exports_named(*_, module: ModuleRef, names: []const []const u8)! {
        const file = _.find_file(module) ?? return;
        let read_exports = std.array_list.Managed(Atom).init(_.allocator);
        defer read_exports.deinit();
        {
            const units = _.units_of(file)?;
            for (exp of units.named_exports.items) {
                const exp_bytes = _.input.library.atom_bytes(exp.name);
                let is_wanted = false;
                for (n of names) {
                    if (std.mem.eql(u8, exp_bytes, n)) { is_wanted = true; break; }
                }
                if (!is_wanted) continue;
                let already = false;
                for (prev of read_exports.items) {
                    if (prev == exp.name) { already = true; break; }
                }
                if (!already) { read_exports.append(exp.name)?; }
            }
        }
        if (read_exports.items.len != names.len) { _.reach_every_export(module)?; return; }
        for (name of read_exports.items) { _.reach_export(file, name)?; }
    }
    fn reach_every_export(*_, module: ModuleRef)! {
        _.evaluate(module)?;
        const file = _.find_file(module) ?? return;
        let taken = std.array_list.Managed(NamedExport).init(_.allocator);
        defer taken.deinit();
        {
            const units = _.units_of(file)?;
            if (units.is_every_export_reached) return;
            units.is_every_export_reached = true;
            taken.appendSlice(units.named_exports.items)?;
            units.named_exports.clearRetainingCapacity();
        }
        for (exp of taken.items) { _.follow(file, exp.interest)?; }
    }
    fn follow(*_, file: FileId, interest: Interest)! {
        switch (interest) {
            .Unit => |unit| _.reach_unit(file, unit)?,
            .Evaluation => |module| _.evaluate(module)?,
            .Export => |et| _.reach_export(et.file, et.name)?,
            .EveryExport => |module| _.reach_every_export(module)?,
        }
    }
    fn find_target_module(file: FileId, site: ImportSiteKind): RuntimeModule? {
        const tree = _.input.library.tree(file) ?? return null;
        const target = tree.find_site_target(site) ?? return null;
        return switch (target) {
            .Module => |m| switch (m) {
                .File => |t| if (tt := _.input.library.tree(t)) tt.runtime_module else null,
                .Facade => |t| if (tt := _.input.library.tree(t)) tt.runtime_module else null,
                .Check => |t| if (tt := _.input.library.tree(t)) tt.runtime_module else null,
                .Runtime => |rm| rm,
                else => null,
            },
            else => null,
        };
    }
    fn visit_pending_regions(*_)! {
        let batch = std.array_list.Managed(PendingRegion).init(_.allocator);
        defer batch.deinit();
        batch.appendSlice(_.pending.items)?;
        _.pending.clearRetainingCapacity();
        let texts = std.array_list.Managed(RegionText).init(_.allocator);
        defer { for (*t of texts.items) t.~init(); texts.deinit(); }
        for (pr of batch.items) {
            if (rt := _.enter_region(pr.file, pr.region)?) { texts.append(rt)?; }
        }
        for (text of texts.items) {
            let cached_uses: RuntimeUses? = null;
            if (known := _.known) {
                if (kf := known.find_const(text.file)) {
                    if (text.region < kf.uses.items.len) {
                        if (kf.uses.items[text.region] != null) {
                            cached_uses = kf.uses.items[text.region].?.clone(_.allocator)?;
                        }
                    }
                }
            }
            let uses = cached_uses ?? RuntimeUses.init(_.allocator);
            errdefer uses.~init();
            _.asking_file = text.file;
            _.reach_uses(&uses)?;
            _.asking_file = null;
            if (known := _.known) {
                if (kf := known.find_mut(text.file)) {
                    if (text.region < kf.uses.items.len) {
                        if (kf.uses.items[text.region] != null) { kf.uses.items[text.region].?.~init(); }
                        kf.uses.items[text.region] = uses;
                        continue;
                    }
                }
            }
            uses.~init();
        }
    }
    fn note_imports_of_site(*_, file: FileId, site: ImportSiteKind)! {
        if (!_.notes_imports) return;
        const tree = _.input.library.tree(file) ?? return;
        const target_opt = tree.find_site_target(site) ?? return;
        switch (target_opt) {
            .Module => |m| {
                if (t := _.find_file(m)) {
                    _.imports.append(ImportEdge{ .importer = file, .imported = t })?;
                }
            },
            .OneOf => |targets| {
                for (m of targets) {
                    if (t := _.find_file(m)) {
                        _.imports.append(ImportEdge{ .importer = file, .imported = t })?;
                    }
                }
            },
            .AnyModule, .Nothing => {},
        }
    }
    fn enter_region(*_, file: FileId, region: u32): (RegionText?)! {
        let taken_interests = std.array_list.Managed(Interest).init(_.allocator);
        defer taken_interests.deinit();
        let taken_sites = std.array_list.Managed(ImportSiteKind).init(_.allocator);
        defer taken_sites.deinit();
        let ranges = std.array_list.Managed(TextRange).init(_.allocator);
        errdefer ranges.deinit();
        {
            const units = _.units_of(file)?;
            taken_interests.appendSlice(units.interests.items[region].items)?;
            units.interests.items[region].clearRetainingCapacity();
            taken_sites.appendSlice(units.sites.items[region].items)?;
            units.sites.items[region].clearRetainingCapacity();
            if (region > 0) {
                const unit_idx = region - 1;
                for (piece of units.pieces.items) {
                    if (piece.unit == unit_idx) { ranges.append(piece.written_at)?; }
                }
            } else {
                let start: u32 = 0;
                for (piece of units.pieces.items) {
                    ranges.append(TextRange{ .start = start, .end = piece.written_at.start })?;
                    start = piece.written_at.end;
                }
                ranges.append(TextRange{ .start = start, .end = std.math.maxInt(u32) })?;
            }
        }
        for (interest of taken_interests.items) { _.follow(file, interest)?; }
        for (site of taken_sites.items) { _.note_imports_of_site(file, site)?; }
        const tree_opt = _.input.library.tree(file);
        if (tree_opt == null || !tree_opt.?.has_source) { ranges.deinit(); return null; }
        let targets = std.array_list.Managed(SiteModuleTarget).init(_.allocator);
        errdefer targets.deinit();
        for (site of taken_sites.items) {
            targets.append(SiteModuleTarget{ .site = site, .module = _.find_target_module(file, site) })?;
        }
        sort_site_targets(targets.items);
        return RegionText{ .file = file, .region = region, .ranges = ranges, .targets = targets };
    }
    fn finish(*_): ReachedRuntimeCode! {
        let left_out_functions = std.AutoHashMap(FunctionRef, void).init(_.allocator);
        errdefer left_out_functions.deinit();
        let idx: usize = 0;
        while (idx < _.files.items.len) : (idx += 1) {
            if (_.files.items[idx] == null) continue;
            const units = &_.files.items[idx].?;
            const file: FileId = @intCast(idx);
            let u_idx: usize = 0;
            while (u_idx < units.units.items.len) : (u_idx += 1) {
                const is_reached = units.is_region_reached.items[u_idx + 1];
                if (!is_reached) {
                    for (func of units.units.items[u_idx].functions.items) {
                        left_out_functions.put(FunctionRef{ .file = file, .function = func }, {})?;
                    }
                }
            }
        }
        const out_reached = _.is_file_reached;
        _.is_file_reached = std.array_list.Managed(bool).init(_.allocator);
        return ReachedRuntimeCode{ .is_file_reached = out_reached, .left_out_functions = left_out_functions };
    }
}

fn sort_ranges_by_start(slice: []TextRange) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && slice[j - 1].start > key.start) { slice[j] = slice[j - 1]; j -= 1; }
        slice[j] = key;
    }
}

fn sort_ranges_by_start_end(slice: []TextRange) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0
            && (slice[j - 1].start > key.start
                || (slice[j - 1].start == key.start && slice[j - 1].end > key.end)))
        { slice[j] = slice[j - 1]; j -= 1; }
        slice[j] = key;
    }
}

fn sort_pieces_by_start(slice: []Piece) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && slice[j - 1].written_at.start > key.written_at.start) { slice[j] = slice[j - 1]; j -= 1; }
        slice[j] = key;
    }
}

fn sort_site_targets(slice: []SiteModuleTarget) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        const key_val = key.site.sort_key();
        let j: usize = i;
        while (j > 0 && slice[j - 1].site.sort_key() > key_val) { slice[j] = slice[j - 1]; j -= 1; }
        slice[j] = key;
    }
}
