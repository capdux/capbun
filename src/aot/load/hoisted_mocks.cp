// Source: bun-v1.5.0 src/aot/load/hoisted_mocks.rs | Eco: decouple

pub type Atom = u32; pub type ExprId = u32; pub type CallId = u32; pub type StmtId = u32;
pub type ImportId = u32; pub type ImportSpecId = u32; pub type ExportNamedId = u32;
pub type ExportSpecId = u32; pub type ImportEqualsId = u32; pub type PatId = u32;
pub type VarId = u32; pub type TypeNodeId = u32; pub type SymbolId = u32;

pub const ATOM_NONE: Atom = 0;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const STMT_NONE: StmtId = 0xFFFF_FFFF;
pub const TYPE_NONE: TypeNodeId = 0xFFFF_FFFF;
pub const FAR_IN_BRACKETS: u32 = 0xFFFF_FFFF;

pub const ATOM_VI: Atom = 1;
pub const ATOM_VITEST: Atom = 2;
pub const ATOM_JEST: Atom = 3;
pub const ATOM_MOCK: Atom = 4;
pub const ATOM_UNMOCK: Atom = 5;
pub const ATOM_DO_MOCK: Atom = 6;
pub const ATOM_DO_UNMOCK: Atom = 7;
pub const ATOM_HOISTED: Atom = 8;
pub const ATOM_UNDEFINED: Atom = 9;
pub const ATOM_DEFAULT: Atom = 10;
pub const ATOM_TYPE: Atom = 11;
pub const ATOM_EMBED: Atom = 12;

pub const EXPR_FLAG_PARENTHESIZED: u32 = 1 << 0;
pub const RARE_TOP_LEVEL_AWAIT: u32 = 1 << 0;

pub const NAMESPACE_PREFIX: []const u8 = "%import:";

pub fn is_namespace_of_hoisted_import(name: []const u8): bool {
    return std.mem.startsWith(u8, name, NAMESPACE_PREFIX);
}

pub fn shown_name_of_namespace(name: []const u8): ([]const u8)? {
    if (is_namespace_of_hoisted_import(name)) {
        return name[NAMESPACE_PREFIX.len..];
    }
    return null;
}

pub enum Runner: u8 { Bun, Vitest, Jest }
pub enum ModuleFormat: u8 { Esm, CommonJs }
pub enum Chain: u8 { No, Start, Continue }
pub enum ImportPhase: u8 { Evaluation, Source, Defer }
pub enum ResolutionMode: u8 { None, Require, Import }
pub enum SpecifierKind: u8 { ImportCall, Require }
pub enum VarKind: u8 { Var, Let, Const, Using, AwaitUsing }
pub enum PatKind: u8 { Ident, Other }
pub enum PropKind: u8 { Init, Shorthand, Method }
pub enum UnOp: u8 { Minus, Other }
pub enum BinOp: u8 { Comma, Other }

pub struct FileOfTestRun {
    entry_point: bool = false,
    fn is_entry_point(): bool { return _.entry_point; }
}

enum MockApi: u8 {
    Vi,
    Jest,

    static fn from_export_name(atom_name: Atom): MockApi? {
        if (atom_name == ATOM_VI || atom_name == ATOM_VITEST) return .Vi;
        if (atom_name == ATOM_JEST) return .Jest;
        return null;
    }
}

enum Place: u8 {
    BeforeHoisted,
    Hoisted,
    LoweredImport,
    InPlace,
}

pub struct UseEntry {
    expression: ExprId,
    import_id: ImportId,
    member: Atom,
}

pub struct StmtPlace { stmt: StmtId, place: Place }
pub struct ExportedNs { export_spec: ExportSpecId, import_id: ImportId }
pub struct ExprPair { written: ExprId, path: ExprId }
pub struct ImportedApi { symbol: SymbolId, api: MockApi }
pub struct MemberBinding { symbol: SymbolId, import_id: ImportId, member: Atom }
pub struct ImportLocal { import_id: ImportId, local: Atom }
pub struct StmtImportPair { stmt: StmtId, import_id: ImportId }
pub struct ClosingTagEdit { tag: ExprId, import_id: ImportId, member: Atom }
pub struct ParenEntry { expr: ExprId, pos: u32, end: u32 }
pub struct SpecifierUse { spec: Atom, pos: u32, kind: SpecifierKind, mode: ResolutionMode }
pub struct TextRange { start: u32 = 0, end: u32 = 0 }

pub union(enum) Binding {
    Symbol: SymbolId,
    Arguments: u32,
    CommonJs: u32,
    Free: void,
}

pub union(enum) Decl {
    ImportDefault: ImportId,
    ImportNamespace: ImportId,
    ImportSpec: ImportSpecId,
}

pub struct DeclNameEntry {
    decl: Decl,
    local: Atom,
    member: Atom,
}

pub struct DotData { obj: ExprId, name: Atom, chain: Chain = .No, name_before_end: u32 = 0 }
pub struct UnaryData { op: UnOp = .Other, operand: ExprId = EXPR_NONE }
pub struct BinaryData { op: BinOp = .Other, left: ExprId = EXPR_NONE, right: ExprId = EXPR_NONE }
pub struct ImportCallData { first_arg: ExprId = EXPR_NONE, phase: ImportPhase = .Evaluation }

pub union(enum) ExprKind {
    Ident: Atom,
    String: Atom,
    Number: f64,
    BigInt: Atom,
    True: void,
    False: void,
    Null: void,
    Template: bool,
    Unary: UnaryData,
    Binary: BinaryData,
    Call: CallId,
    TaggedTemplate: CallId,
    Dot: DotData,
    Await: ExprId,
    ImportCall: ImportCallData,
    TypeAssertion: ExprId,
    Other: void,
}

pub struct ExprNode { kind: ExprKind = .Other, pos: u32 = 0, end: u32 = 0, flags: u32 = 0 }
pub struct CallNode { callee: ExprId = EXPR_NONE, first_arg: ExprId = EXPR_NONE, chain: Chain = .No }
pub struct PatNode { kind: PatKind = .Other, name: Atom = ATOM_NONE, pos: u32 = 0, end: u32 = 0 }
pub struct VarDeclNode { pat: PatId = 0, ty: TypeNodeId = TYPE_NONE, init_expr: ExprId = EXPR_NONE, kind: VarKind = .Const, flags: u32 = 0, loc: TextRange = TextRange{} }
pub struct PropNode { kind: PropKind = .Init, value: ExprId = EXPR_NONE }
pub struct JsxNode { tag: ExprId = EXPR_NONE, close_tag: ExprId = EXPR_NONE }
pub struct ImportSpecNode { imported: Atom = ATOM_NONE, local: Atom = ATOM_NONE, type_only: bool = false }
pub struct ImportNode {
    spec: Atom = ATOM_NONE,
    default_atom: Atom = ATOM_NONE,
    namespace: Atom = ATOM_NONE,
    named_start: u32 = 0,
    named_len: u32 = 0,
    has_named_imports: bool = false,
    type_only: bool = false,
    phase: ImportPhase = .Evaluation,
    attributes: ExprId = EXPR_NONE,
    stmt: StmtId = STMT_NONE,
    loaded_as: Atom = ATOM_NONE,
}
pub struct ExportSpecNode { local: Atom = ATOM_NONE, type_only: bool = false }
pub struct ExportNamedNode {
    has_module_specifier: bool = false,
    type_only: bool = false,
    items_start: u32 = 0,
    items_len: u32 = 0,
}

pub union(enum) StmtKind {
    Directive: void,
    Import: ImportId,
    ExportNamed: ExportNamedId,
    Expr: ExprId,
    Var: TextRange,
    Other: void,
}

pub struct StmtNode { kind: StmtKind = .Other, start: u32 = 0, loc: TextRange = TextRange{} }

pub struct ImportAttrEntry { attrs_expr: ExprId, key: Atom }
pub struct DeclSymbolEntry { decl: Decl, symbol: SymbolId }

pub struct AtomInterner {
    entries: std.array_list.Managed(OwnedBytes),

    static fn init(allocator: std.mem.Allocator): AtomInterner {
        return AtomInterner{ entries: std.array_list.Managed(OwnedBytes).init(allocator) };
    }

    ~init() {
        for (*e of _.entries.items) { e.~init(); }
        _.entries.deinit();
    }

    fn bytes(atom: Atom): []const u8 {
        const idx: usize = atom;
        if (idx < _.entries.items.len) return _.entries.items[idx].slice();
        return "";
    }

    fn intern(*_, text: []const u8): Atom! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].slice(), text)) return @intCast(i);
        }
        const id: Atom = @intCast(_.entries.items.len);
        _.entries.append(OwnedBytes.copy_from(_.entries.allocator, text)?)?;
        return id;
    }
}

pub struct OwnedBytes {
    buf: std.array_list.Managed(u8),

    static fn copy_from(allocator: std.mem.Allocator, src: []const u8): OwnedBytes! {
        let b = std.array_list.Managed(u8).init(allocator);
        errdefer b.deinit();
        b.appendSlice(src)?;
        return OwnedBytes{ buf: b };
    }

    fn slice(): []const u8 { return _.buf.items; }
    ~init() { _.buf.deinit(); }
}

pub struct FileBuilder {
    allocator: std.mem.Allocator,
    is_js_file: bool,
    body: std.array_list.Managed(StmtId),
    stmts: std.array_list.Managed(StmtNode),
    exprs: std.array_list.Managed(ExprNode),
    calls: std.array_list.Managed(CallNode),
    pats: std.array_list.Managed(PatNode),
    var_decls: std.array_list.Managed(VarDeclNode),
    props: std.array_list.Managed(PropNode),
    jsx: std.array_list.Managed(JsxNode),
    imports: std.array_list.Managed(ImportNode),
    import_specs: std.array_list.Managed(ImportSpecNode),
    export_named: std.array_list.Managed(ExportNamedNode),
    export_specs: std.array_list.Managed(ExportSpecNode),
    import_attrs: []const ImportAttrEntry,
    import_equals_count: u32,
    parens: std.array_list.Managed(ParenEntry),
    specifier_uses: std.array_list.Managed(SpecifierUse),
    rare_syntax: u32,
    has_module_syntax: bool,

    fn is_js(): bool { return _.is_js_file; }

    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr;
        let guard: u32 = 0;
        while (guard < 64) : (guard += 1) {
            const idx: usize = cur;
            if (idx >= _.exprs.items.len) return cur;
            switch (_.exprs.items[idx].kind) {
                .TypeAssertion inner => { cur = inner; },
                else => return cur,
            }
        }
        return cur;
    }

    fn is_type_only_import(import_id: ImportId): bool {
        const idx: usize = import_id;
        if (idx >= _.imports.items.len) return true;
        const node = _.imports.items[idx];
        if (node.type_only) return true;
        if (node.default_atom != ATOM_NONE || node.namespace != ATOM_NONE) return false;
        if (node.named_len == 0) return false;
        let i: u32 = 0;
        while (i < node.named_len) : (i += 1) {
            const sid: usize = node.named_start + i;
            if (sid < _.import_specs.items.len && !_.import_specs.items[sid].type_only) return false;
        }
        return true;
    }

    fn has_import_attribute(attrs_expr: ExprId, key: Atom): bool {
        for (a of _.import_attrs) {
            if (a.attrs_expr == attrs_expr && a.key == key) return true;
        }
        return false;
    }

    fn add_expr(*_, kind: ExprKind, pos: u32, end: u32): ExprId! {
        const id: ExprId = @intCast(_.exprs.items.len);
        _.exprs.append(ExprNode{ kind: kind, pos: pos, end: end, flags: 0 })?;
        return id;
    }

    fn add_pat(*_, kind: PatKind, name: Atom, pos: u32, end: u32): PatId! {
        const id: PatId = @intCast(_.pats.items.len);
        _.pats.append(PatNode{ kind: kind, name: name, pos: pos, end: end })?;
        return id;
    }

    fn add_var_decl(*_, decl: VarDeclNode): TextRange! {
        const start: u32 = @intCast(_.var_decls.items.len);
        _.var_decls.append(decl)?;
        return TextRange{ start: start, end: start + 1 };
    }

    fn add_stmt(*_, kind: StmtKind, start: u32, loc: TextRange): StmtId! {
        const id: StmtId = @intCast(_.stmts.items.len);
        _.stmts.append(StmtNode{ kind: kind, start: start, loc: loc })?;
        return id;
    }

    fn add_import(*_, node: ImportNode): ImportId! {
        const id: ImportId = @intCast(_.imports.items.len);
        _.imports.append(node)?;
        return id;
    }

    ~init() {
        _.body.deinit();
        _.stmts.deinit();
        _.exprs.deinit();
        _.calls.deinit();
        _.pats.deinit();
        _.var_decls.deinit();
        _.props.deinit();
        _.jsx.deinit();
        _.imports.deinit();
        _.import_specs.deinit();
        _.export_named.deinit();
        _.export_specs.deinit();
        _.parens.deinit();
        _.specifier_uses.deinit();
    }
}

pub struct BoundView {
    expr_bindings: []const Binding,
    evaluated_idents: []const bool,
    decl_symbols: []const DeclSymbolEntry,
    implicitly_named_symbols: []const SymbolId,
    entity_root_bindings: []const Binding,

    fn binding(expr: ExprId): Binding {
        const idx: usize = expr;
        return if (idx < _.expr_bindings.len) _.expr_bindings[idx] else .Free;
    }

    fn is_evaluated_ident(expr: ExprId): bool {
        const idx: usize = expr;
        return if (idx < _.evaluated_idents.len) _.evaluated_idents[idx] else true;
    }

    fn declared_symbol(decl: Decl): SymbolId? {
        for (e of _.decl_symbols) {
            if (decl_eql(e.decl, decl)) return e.symbol;
        }
        return null;
    }

    fn is_named_implicitly(sym: SymbolId): bool {
        for (s of _.implicitly_named_symbols) {
            if (s == sym) return true;
        }
        return false;
    }
}

fn decl_eql(a: Decl, b: Decl): bool {
    switch (a) {
        .ImportDefault x => {
            switch (b) { .ImportDefault y => return x == y, else => return false }
        },
        .ImportNamespace x => {
            switch (b) { .ImportNamespace y => return x == y, else => return false }
        },
        .ImportSpec x => {
            switch (b) { .ImportSpec y => return x == y, else => return false }
        },
    }
}

pub struct TransformRequest {
    hir: *const FileBuilder,
    bound: *const BoundView,
    module_format: ModuleFormat = .Esm,
}

pub struct Plan {
    places: std.array_list.Managed(StmtPlace),
    uses: std.array_list.Managed(UseEntry),
    named_implicitly: std.array_list.Managed(ImportId),
    exported_namespaces: std.array_list.Managed(ExportedNs),
    paths_written_as_imports: std.array_list.Managed(ExprPair),

    static fn init(allocator: std.mem.Allocator): Plan {
        return Plan{
            places: std.array_list.Managed(StmtPlace).init(allocator),
            uses: std.array_list.Managed(UseEntry).init(allocator),
            named_implicitly: std.array_list.Managed(ImportId).init(allocator),
            exported_namespaces: std.array_list.Managed(ExportedNs).init(allocator),
            paths_written_as_imports: std.array_list.Managed(ExprPair).init(allocator),
        };
    }

    ~init() {
        _.places.deinit();
        _.uses.deinit();
        _.named_implicitly.deinit();
        _.exported_namespaces.deinit();
        _.paths_written_as_imports.deinit();
    }

    fn apply(file: *FileBuilder, atoms: *AtomInterner)! {
        const allocator = file.allocator;
        for (pair of _.paths_written_as_imports.items) {
            if (pair.written < file.exprs.items.len && pair.path < file.exprs.items.len) {
                file.exprs.items[pair.written] = file.exprs.items[pair.path];
            }
        }

        let lowered = std.array_list.Managed(StmtImportPair).init(allocator);
        defer lowered.deinit();
        for (sp of _.places.items) {
            if (sp.place == .LoweredImport && sp.stmt < file.stmts.items.len) {
                switch (file.stmts.items[sp.stmt].kind) {
                    .Import imp_id => { lowered.append(StmtImportPair{ stmt: sp.stmt, import_id: imp_id })?; },
                    else => {},
                }
            }
        }

        let locals = std.array_list.Managed(ImportLocal).init(allocator);
        defer locals.deinit();
        let pos: usize = 0;
        while (pos < lowered.items.len) : (pos += 1) {
            const pair = lowered.items[pos];
            let local_buf = std.array_list.Managed(u8).init(allocator);
            defer local_buf.deinit();
            local_buf.appendSlice(NAMESPACE_PREFIX)?;
            const ns_bytes = atoms.bytes(file.imports.items[pair.import_id].namespace);
            if (ns_bytes.len == 0) {
                local_buf.appendSlice("import_")?;
                append_sanitized_ident(&local_buf, atoms.bytes(file.imports.items[pair.import_id].spec))?;
                local_buf.append('$')?;
                append_usize_decimal(&local_buf, pos + 1)?;
            } else {
                local_buf.appendSlice(ns_bytes)?;
            }
            const interned = atoms.intern(local_buf.items)?;
            locals.append(ImportLocal{ import_id: pair.import_id, local: interned })?;
        }
        sort_import_locals(&locals);

        let callees = find_callees(allocator, file)?;
        defer callees.deinit();

        for (u of _.uses.items) {
            if (loc := lookup_local(locals.items, u.import_id)) {
                const is_callee = binary_search_u32(callees.items, u.expression);
                write_use(file, u.expression, loc, u.member, is_callee)?;
            }
        }
        sort_parens(&file.parens);

        for (*prop of file.props.items) {
            if (prop.kind == .Shorthand && find_use_by_expr(_.uses.items, prop.value) != null) {
                prop.kind = .Init;
            }
        }

        let closing_tags = std.array_list.Managed(ClosingTagEdit).init(allocator);
        defer closing_tags.deinit();
        for (jsx of file.jsx.items) {
            const is_written = jsx.close_tag == EXPR_NONE || find_use_by_expr(_.uses.items, jsx.close_tag) != null;
            if (!is_written) {
                if (opening := find_use_by_expr(_.uses.items, jsx.tag)) {
                    closing_tags.append(ClosingTagEdit{
                        tag: jsx.close_tag,
                        import_id: opening.import_id,
                        member: opening.member,
                    })?;
                }
            }
        }
        for (ct of closing_tags.items) {
            if (ct.tag < file.exprs.items.len) {
                switch (file.exprs.items[ct.tag].kind) {
                    .Ident => {
                        if (loc := lookup_local(locals.items, ct.import_id)) {
                            write_use(file, ct.tag, loc, ct.member, false)?;
                        }
                    },
                    else => {},
                }
            }
        }

        if (_.places.items.len == 0) return;

        for (en of _.exported_namespaces.items) {
            if (en.export_spec < file.export_specs.items.len) {
                if (loc := lookup_local(locals.items, en.import_id)) {
                    file.export_specs.items[en.export_spec].local = loc;
                }
            }
        }

        let loads = std.array_list.Managed(StmtId).init(allocator);
        defer loads.deinit();
        for (pair of lowered.items) {
            const is_named_imp = contains_u32(_.named_implicitly.items, pair.import_id);
            let is_exp_ns = false;
            for (en of _.exported_namespaces.items) { if (en.import_id == pair.import_id) { is_exp_ns = true; break; } }
            let is_used_expr = false;
            for (u of _.uses.items) { if (u.import_id == pair.import_id) { is_used_expr = true; break; } }
            const is_used = is_named_imp || is_exp_ns || is_used_expr;
            let local: Atom = ATOM_NONE;
            if (is_used) {
                if (loc := lookup_local(locals.items, pair.import_id)) { local = loc; }
            }
            loads.append(write_load(file, pair.stmt, pair.import_id, local)?)?;
            if (is_named_imp) {
                file.imports.items[pair.import_id].loaded_as = local;
            }
            keep_for_types_alone(file, pair.stmt, pair.import_id, &loads)?;
        }

        let new_body = std.array_list.Managed(StmtId).init(allocator);
        errdefer new_body.deinit();
        for (sp of _.places.items) { if (sp.place == .BeforeHoisted) { new_body.append(sp.stmt)?; } }
        for (sp of _.places.items) { if (sp.place == .Hoisted) { new_body.append(sp.stmt)?; } }
        new_body.appendSlice(loads.items)?;
        for (sp of _.places.items) { if (sp.place == .InPlace) { new_body.append(sp.stmt)?; } }
        file.body.clearRetainingCapacity();
        file.body.appendSlice(new_body.items)?;
        new_body.deinit();

        if (lowered.items.len > 0) {
            file.rare_syntax |= RARE_TOP_LEVEL_AWAIT;
            file.has_module_syntax = true;
        }
    }
}

struct MockCallInfo { api: MockApi, name: Atom }

struct Planner {
    allocator: std.mem.Allocator,
    hir: *const FileBuilder,
    request: *const TransformRequest,
    atoms: *const AtomInterner,
    runner: Runner,
    imported_apis: std.array_list.Managed(ImportedApi),

    static fn init(
        allocator: std.mem.Allocator,
        request: *const TransformRequest,
        atoms: *const AtomInterner,
        runner: Runner,
    ): Planner! {
        const hir = request.hir;
        let apis = std.array_list.Managed(ImportedApi).init(allocator);
        errdefer apis.deinit();
        for (stmt_id of hir.body.items) {
            if (stmt_id >= hir.stmts.items.len) continue;
            switch (hir.stmts.items[stmt_id].kind) {
                .Import imp_id => {
                    if (imp_id >= hir.imports.items.len) continue;
                    const imp = hir.imports.items[imp_id];
                    if (imp.type_only || !is_test_module(atoms.bytes(imp.spec))) continue;
                    let i: u32 = 0;
                    while (i < imp.named_len) : (i += 1) {
                        const sid: ImportSpecId = imp.named_start + i;
                        if (sid >= hir.import_specs.items.len) break;
                        if (api := MockApi.from_export_name(hir.import_specs.items[sid].imported)) {
                            if (sym := request.bound.declared_symbol(Decl{ ImportSpec: sid })) {
                                apis.append(ImportedApi{ symbol: sym, api: api })?;
                            }
                        }
                    }
                },
                else => {},
            }
        }
        return Planner{
            allocator: allocator,
            hir: hir,
            request: request,
            atoms: atoms,
            runner: runner,
            imported_apis: apis,
        };
    }

    ~init() { _.imported_apis.deinit(); }

    fn find_api(object: ExprId): MockApi? {
        if (object >= _.hir.exprs.items.len) return null;
        let name: Atom = ATOM_NONE;
        switch (_.hir.exprs.items[object].kind) {
            .Ident n => { name = n; },
            else => return null,
        }
        switch (_.request.bound.binding(object)) {
            .Free => {
                if (api := MockApi.from_export_name(name)) {
                    if (api == .Jest && _.runner == .Vitest) return null;
                    return api;
                }
                return null;
            },
            .Symbol sym => {
                for (entry of _.imported_apis.items) {
                    if (entry.symbol == sym) return entry.api;
                }
                return null;
            },
            .Arguments, .CommonJs => return null,
        }
    }

    fn without_type_syntax(expression: ExprId): ExprId {
        return _.hir.skip_type_assertions(expression);
    }

    fn find_mock_call(expression_in: ExprId): MockCallInfo? {
        const expression = _.without_type_syntax(expression_in);
        let callee = expression;
        if (expression < _.hir.exprs.items.len) {
            switch (_.hir.exprs.items[expression].kind) {
                .Await val => { callee = _.without_type_syntax(val); },
                else => {},
            }
        }
        let last_name: Atom? = null;
        let guard: u32 = 0;
        while (guard < 32) : (guard += 1) {
            if (callee >= _.hir.exprs.items.len) return null;
            let call_id: CallId = 0;
            switch (_.hir.exprs.items[callee].kind) {
                .Call c => { call_id = c; },
                else => return null,
            }
            if (call_id >= _.hir.calls.items.len) return null;
            const call = _.hir.calls.items[call_id];
            const callee_inner = _.without_type_syntax(call.callee);
            if (callee_inner >= _.hir.exprs.items.len) return null;
            let dot = DotData{ obj: EXPR_NONE, name: ATOM_NONE };
            switch (_.hir.exprs.items[callee_inner].kind) {
                .Dot d => { dot = d; },
                else => return null,
            }
            if (call.chain != .No || dot.chain != .No || dot.name_before_end == FAR_IN_BRACKETS) return null;
            const is_chain = last_name != null;
            if (is_chain && dot.name != ATOM_MOCK && dot.name != ATOM_UNMOCK) return null;
            if (last_name == null) { last_name = dot.name; }
            const obj = _.without_type_syntax(dot.obj);
            if (obj >= _.hir.exprs.items.len) return null;
            switch (_.hir.exprs.items[obj].kind) {
                .Ident => {
                    if (api := _.find_api(obj)) {
                        if (!is_chain || api == .Jest) {
                            return MockCallInfo{ api: api, name: last_name.? };
                        }
                    }
                    return null;
                },
                .Call => { callee = obj; },
                else => return null,
            }
        }
        return null;
    }

    fn is_hoisted(statement: StmtId): bool {
        if (statement >= _.hir.stmts.items.len) return false;
        switch (_.hir.stmts.items[statement].kind) {
            .Expr value => {
                if (mc := _.find_mock_call(value)) {
                    return mc.name == ATOM_MOCK || mc.name == ATOM_UNMOCK
                        || (mc.api == .Vi && mc.name == ATOM_HOISTED);
                }
                return false;
            },
            .Var range => {
                let i: u32 = range.start;
                while (i < range.end && i < _.hir.var_decls.items.len) : (i += 1) {
                    const decl = _.hir.var_decls.items[i];
                    if (decl.kind == .Using || decl.kind == .AwaitUsing || decl.init_expr == EXPR_NONE) continue;
                    if (mc := _.find_mock_call(decl.init_expr)) {
                        if (mc.api == .Vi && mc.name == ATOM_HOISTED) return true;
                    }
                }
                return false;
            },
            else => return false,
        }
    }

    fn is_primitive_literal(expression_in: ExprId): bool {
        const expression = _.without_type_syntax(expression_in);
        if (expression >= _.hir.exprs.items.len) return false;
        switch (_.hir.exprs.items[expression].kind) {
            .String, .Number, .BigInt, .True, .False, .Null => return true,
            .Template has_exprs => return !has_exprs,
            .Unary u => {
                if (u.op != .Minus) return false;
                const op = _.without_type_syntax(u.operand);
                if (op >= _.hir.exprs.items.len) return false;
                switch (_.hir.exprs.items[op].kind) {
                    .Number, .BigInt => return true,
                    else => return false,
                }
            },
            .Ident name => return name == ATOM_UNDEFINED && _.request.bound.binding(expression) == .Free,
            else => return false,
        }
    }

    fn declares_primitive_literals_alone(statement: StmtId): bool {
        if (statement >= _.hir.stmts.items.len) return false;
        switch (_.hir.stmts.items[statement].kind) {
            .Var range => {
                if (range.start >= range.end) return false;
                let i: u32 = range.start;
                while (i < range.end && i < _.hir.var_decls.items.len) : (i += 1) {
                    const decl = _.hir.var_decls.items[i];
                    if (decl.kind != .Const && decl.kind != .Let) return false;
                    if (decl.pat >= _.hir.pats.items.len || _.hir.pats.items[decl.pat].kind != .Ident) return false;
                    if (decl.init_expr == EXPR_NONE || !_.is_primitive_literal(decl.init_expr)) return false;
                }
                return true;
            },
            else => return false,
        }
    }

    fn runs_imports_in_turn(body: []const StmtId): bool {
        if (_.runner != .Vitest) return false;
        let count: usize = 0;
        for (stmt of body) {
            if (stmt >= _.hir.stmts.items.len) continue;
            switch (_.hir.stmts.items[stmt].kind) {
                .Import imp_id => {
                    if (!_.hir.is_type_only_import(imp_id)
                        && !is_test_module(_.atoms.bytes(_.hir.imports.items[imp_id].spec)))
                    {
                        count += 1;
                    }
                },
                else => {},
            }
        }
        return count >= 2;
    }

    fn find_names_in_export_clauses(body: []const StmtId): std.array_list.Managed(Atom)! {
        let out = std.array_list.Managed(Atom).init(_.allocator);
        errdefer out.deinit();
        for (stmt of body) {
            if (stmt >= _.hir.stmts.items.len) continue;
            switch (_.hir.stmts.items[stmt].kind) {
                .ExportNamed exp_id => {
                    if (exp_id >= _.hir.export_named.items.len) continue;
                    const exp = _.hir.export_named.items[exp_id];
                    if (exp.has_module_specifier || exp.type_only) continue;
                    let i: u32 = 0;
                    while (i < exp.items_len) : (i += 1) {
                        const sid: usize = exp.items_start + i;
                        if (sid < _.hir.export_specs.items.len && !_.hir.export_specs.items[sid].type_only) {
                            out.append(_.hir.export_specs.items[sid].local)?;
                        }
                    }
                },
                else => {},
            }
        }
        return out;
    }

    fn find_exported_namespaces(body: []const StmtId, lowered: []const ImportId): std.array_list.Managed(ExportedNs)! {
        let out = std.array_list.Managed(ExportedNs).init(_.allocator);
        errdefer out.deinit();
        for (stmt of body) {
            if (stmt >= _.hir.stmts.items.len) continue;
            switch (_.hir.stmts.items[stmt].kind) {
                .ExportNamed exp_id => {
                    if (exp_id >= _.hir.export_named.items.len) continue;
                    const exp = _.hir.export_named.items[exp_id];
                    if (exp.has_module_specifier || exp.type_only) continue;
                    let i: u32 = 0;
                    while (i < exp.items_len) : (i += 1) {
                        const sid: ExportSpecId = exp.items_start + i;
                        if (sid >= _.hir.export_specs.items.len || _.hir.export_specs.items[sid].type_only) continue;
                        const local = _.hir.export_specs.items[sid].local;
                        for (imp_id of lowered) {
                            if (_.hir.imports.items[imp_id].namespace == local) {
                                out.append(ExportedNs{ export_spec: sid, import_id: imp_id })?;
                                break;
                            }
                        }
                    }
                },
                else => {},
            }
        }
        return out;
    }

    fn names_of(import_id: ImportId): std.array_list.Managed(DeclNameEntry)! {
        let out = std.array_list.Managed(DeclNameEntry).init(_.allocator);
        errdefer out.deinit();
        if (import_id >= _.hir.imports.items.len) return out;
        const node = _.hir.imports.items[import_id];
        if (node.default_atom != ATOM_NONE) {
            out.append(DeclNameEntry{ decl: Decl{ ImportDefault: import_id }, local: node.default_atom, member: ATOM_DEFAULT })?;
        }
        if (node.namespace != ATOM_NONE) {
            out.append(DeclNameEntry{ decl: Decl{ ImportNamespace: import_id }, local: node.namespace, member: ATOM_NONE })?;
        }
        let i: u32 = 0;
        while (i < node.named_len) : (i += 1) {
            const sid: ImportSpecId = node.named_start + i;
            if (sid < _.hir.import_specs.items.len && !_.hir.import_specs.items[sid].type_only) {
                const spec = _.hir.import_specs.items[sid];
                out.append(DeclNameEntry{ decl: Decl{ ImportSpec: sid }, local: spec.local, member: spec.imported })?;
            }
        }
        return out;
    }

    fn place_import(import_id: ImportId, exported: []const Atom): Place! {
        if (import_id >= _.hir.imports.items.len) return .InPlace;
        const node = _.hir.imports.items[import_id];
        if (node.type_only || node.spec == ATOM_NONE) return .InPlace;
        const path = _.atoms.bytes(node.spec);
        if (is_test_module(path) || std.mem.eql(u8, path, "bun")) return .BeforeHoisted;
        const chooses_loader = node.attributes != EXPR_NONE
            && (_.hir.has_import_attribute(node.attributes, ATOM_TYPE)
                || _.hir.has_import_attribute(node.attributes, ATOM_EMBED));
        if (node.phase != .Evaluation || chooses_loader) return .InPlace;
        let names = _.names_of(import_id)?;
        defer names.deinit();
        for (entry of names.items) {
            if (entry.member != ATOM_NONE && contains_u32(exported, entry.local)) return .InPlace;
        }
        return .LoweredImport;
    }

    fn is_named_implicitly(import_id: ImportId): bool! {
        const bound = _.request.bound;
        let names = _.names_of(import_id)?;
        defer names.deinit();
        for (entry of names.items) {
            if (sym := bound.declared_symbol(entry.decl)) {
                if (bound.is_named_implicitly(sym)) return true;
                for (rb of bound.entity_root_bindings) {
                    switch (rb) {
                        .Symbol s => { if (s == sym) return true; },
                        else => {},
                    }
                }
            }
        }
        return false;
    }

    fn find_uses(lowered: []const ImportId): std.array_list.Managed(UseEntry)! {
        let members = std.array_list.Managed(MemberBinding).init(_.allocator);
        defer members.deinit();
        for (imp_id of lowered) {
            let names = _.names_of(imp_id)?;
            defer names.deinit();
            for (entry of names.items) {
                if (sym := _.request.bound.declared_symbol(entry.decl)) {
                    members.append(MemberBinding{ symbol: sym, import_id: imp_id, member: entry.member })?;
                }
            }
        }
        let out = std.array_list.Managed(UseEntry).init(_.allocator);
        errdefer out.deinit();
        const bound = _.request.bound;
        let ei: usize = 0;
        while (ei < _.hir.exprs.items.len) : (ei += 1) {
            const expr_id: ExprId = @intCast(ei);
            switch (_.hir.exprs.items[ei].kind) {
                .Ident => {},
                else => continue,
            }
            if (!bound.is_evaluated_ident(expr_id)) continue;
            switch (bound.binding(expr_id)) {
                .Symbol sym => {
                    for (mb of members.items) {
                        if (mb.symbol == sym) {
                            out.append(UseEntry{ expression: expr_id, import_id: mb.import_id, member: mb.member })?;
                            break;
                        }
                    }
                },
                else => {},
            }
        }
        return out;
    }

    fn find_paths_written_as_imports(): std.array_list.Managed(ExprPair)! {
        let out = std.array_list.Managed(ExprPair).init(_.allocator);
        errdefer out.deinit();
        for (expr of _.hir.exprs.items) {
            let call_id: CallId = 0;
            switch (expr.kind) {
                .Call c => { call_id = c; },
                else => continue,
            }
            if (call_id >= _.hir.calls.items.len) continue;
            const call = _.hir.calls.items[call_id];
            const callee_inner = _.without_type_syntax(call.callee);
            if (callee_inner >= _.hir.exprs.items.len) continue;
            let dot = DotData{ obj: EXPR_NONE, name: ATOM_NONE };
            switch (_.hir.exprs.items[callee_inner].kind) {
                .Dot d => { dot = d; },
                else => continue,
            }
            if (dot.name_before_end == FAR_IN_BRACKETS || call.first_arg == EXPR_NONE) continue;
            const first = _.without_type_syntax(call.first_arg);
            let written = first;
            if (first < _.hir.exprs.items.len) {
                switch (_.hir.exprs.items[first].kind) {
                    .Await val => { written = _.without_type_syntax(val); },
                    else => {},
                }
            }
            if (written >= _.hir.exprs.items.len) continue;
            let path_expr: ExprId = EXPR_NONE;
            switch (_.hir.exprs.items[written].kind) {
                .ImportCall ic => { path_expr = ic.first_arg; },
                else => continue,
            }
            if (path_expr == EXPR_NONE) continue;
            const takes_path = dot.name == ATOM_MOCK || dot.name == ATOM_UNMOCK
                || dot.name == ATOM_DO_MOCK || dot.name == ATOM_DO_UNMOCK;
            const obj = _.without_type_syntax(dot.obj);
            if (takes_path && _.find_api(obj) != null) {
                out.append(ExprPair{ written: written, path: path_expr })?;
            }
        }
        return out;
    }
}

pub fn plan(
    allocator: std.mem.Allocator,
    request: *const TransformRequest,
    atoms: *const AtomInterner,
    runner: Runner,
    file_of_run: FileOfTestRun,
): (Plan?)! {
    let planner = Planner.init(allocator, request, atoms, runner)?;
    const hir = planner.hir;
    let paths_written = planner.find_paths_written_as_imports()?;
    errdefer paths_written.deinit();

    const body = hir.body.items;
    let any_hoisted = false;
    for (stmt of body) {
        if (planner.is_hoisted(stmt)) { any_hoisted = true; break; }
    }
    const moves = any_hoisted || (file_of_run.is_entry_point() && planner.runs_imports_in_turn(body));
    if (!moves) {
        if (paths_written.items.len == 0) {
            paths_written.deinit();
            return null;
        }
        let p = Plan.init(allocator);
        p.paths_written_as_imports.deinit();
        p.paths_written_as_imports = paths_written;
        return p;
    }

    let exported = planner.find_names_in_export_clauses(body)?;
    defer exported.deinit();
    const lowers_imports = request.module_format == .Esm;

    let places = std.array_list.Managed(StmtPlace).init(allocator);
    errdefer places.deinit();
    for (stmt of body) {
        let pl: Place = .InPlace;
        if (stmt < hir.stmts.items.len) {
            switch (hir.stmts.items[stmt].kind) {
                .Directive => { pl = .BeforeHoisted; },
                .Import imp_id => {
                    pl = if (lowers_imports) planner.place_import(imp_id, exported.items)? else .InPlace;
                },
                else => {
                    if (planner.is_hoisted(stmt) || planner.declares_primitive_literals_alone(stmt)) {
                        pl = .Hoisted;
                    }
                },
            }
        }
        places.append(StmtPlace{ stmt: stmt, place: pl })?;
    }

    let lowered = std.array_list.Managed(ImportId).init(allocator);
    defer lowered.deinit();
    for (sp of places.items) {
        if (sp.place == .LoweredImport && sp.stmt < hir.stmts.items.len) {
            switch (hir.stmts.items[sp.stmt].kind) {
                .Import imp_id => { lowered.append(imp_id)?; },
                else => {},
            }
        }
    }

    let uses = planner.find_uses(lowered.items)?;
    errdefer uses.deinit();
    let named_imp = std.array_list.Managed(ImportId).init(allocator);
    errdefer named_imp.deinit();
    for (imp_id of lowered.items) {
        if (planner.is_named_implicitly(imp_id)?) { named_imp.append(imp_id)?; }
    }
    let exp_ns = planner.find_exported_namespaces(body, lowered.items)?;
    errdefer exp_ns.deinit();

    if (!hir.is_js()) {
        for (*sp of places.items) {
            if (sp.place != .LoweredImport || sp.stmt >= hir.stmts.items.len) continue;
            switch (hir.stmts.items[sp.stmt].kind) {
                .Import imp_id => {
                    const node = hir.imports.items[imp_id];
                    const has_names = node.default_atom != ATOM_NONE || node.namespace != ATOM_NONE || node.named_len > 0;
                    let used = contains_u32(named_imp.items, imp_id);
                    if (!used) {
                        for (u of uses.items) { if (u.import_id == imp_id) { used = true; break; } }
                    }
                    if (!used) {
                        for (en of exp_ns.items) { if (en.import_id == imp_id) { used = true; break; } }
                    }
                    if (has_names && !used) { sp.place = .InPlace; }
                },
                else => {},
            }
        }
    }

    let w: usize = 0;
    for (u of uses.items) {
        let still_lowered = false;
        for (sp of places.items) {
            if (sp.place == .LoweredImport && sp.stmt < hir.stmts.items.len) {
                switch (hir.stmts.items[sp.stmt].kind) {
                    .Import imp_id => { if (imp_id == u.import_id) { still_lowered = true; break; } },
                    else => {},
                }
            }
        }
        if (still_lowered) {
            uses.items[w] = u;
            w += 1;
        }
    }
    uses.shrinkRetainingCapacity(w);

    return Plan{
        places: places,
        uses: uses,
        named_implicitly: named_imp,
        exported_namespaces: exp_ns,
        paths_written_as_imports: paths_written,
    };
}

fn is_test_module(path: []const u8): bool {
    return std.mem.eql(u8, path, "bun:test")
        || std.mem.eql(u8, path, "vitest")
        || std.mem.eql(u8, path, "@jest/globals");
}

fn contains_u32(slice: []const u32, needle: u32): bool {
    for (v of slice) { if (v == needle) return true; }
    return false;
}

fn binary_search_u32(haystack: []const u32, needle: u32): bool {
    let lo: usize = 0;
    let hi: usize = haystack.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (haystack[mid] == needle) return true;
        if (haystack[mid] < needle) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

fn find_callees(allocator: std.mem.Allocator, file: *const FileBuilder): std.array_list.Managed(ExprId)! {
    let callees = std.array_list.Managed(ExprId).init(allocator);
    errdefer callees.deinit();
    for (expr of file.exprs.items) {
        let call_id: CallId? = null;
        switch (expr.kind) {
            .Call c => { call_id = c; },
            .TaggedTemplate c => { call_id = c; },
            else => {},
        }
        if (cid := call_id) {
            if (cid < file.calls.items.len) {
                callees.append(file.skip_type_assertions(file.calls.items[cid].callee))?;
            }
        }
    }
    let items = callees.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1] > key) : (j -= 1) { items[j] = items[j - 1]; }
        items[j] = key;
    }
    return callees;
}

fn write_use(
    file: *FileBuilder,
    expression: ExprId,
    namespace: Atom,
    member: Atom,
    is_callee: bool,
)! {
    const pos = file.exprs.items[expression].pos;
    const end = file.exprs.items[expression].end;
    if (member == ATOM_NONE) {
        file.exprs.items[expression].kind = ExprKind{ Ident: namespace };
        return;
    }
    const obj = file.add_expr(ExprKind{ Ident: namespace }, pos, end)?;
    const read_kind = ExprKind{ Dot: DotData{ obj: obj, name: member, chain: .No, name_before_end: pos } };
    if (!is_callee) {
        file.exprs.items[expression].kind = read_kind;
        return;
    }
    const read = file.add_expr(read_kind, pos, end)?;
    const zero = file.add_expr(ExprKind{ Number: 0.0 }, pos, pos)?;
    file.exprs.items[expression].kind = ExprKind{ Binary: BinaryData{ op: .Comma, left: zero, right: read } };
    if ((file.exprs.items[expression].flags & EXPR_FLAG_PARENTHESIZED) == 0) {
        file.parens.append(ParenEntry{ expr: expression, pos: pos, end: end })?;
        file.exprs.items[expression].flags |= EXPR_FLAG_PARENTHESIZED;
    }
}

fn write_load(file: *FileBuilder, statement: StmtId, import_id: ImportId, local: Atom): StmtId! {
    const start = file.stmts.items[statement].start;
    const loc = file.stmts.items[statement].loc;
    const path = file.imports.items[import_id].spec;
    file.specifier_uses.append(SpecifierUse{
        spec: path, pos: start, kind: .ImportCall, mode: .None,
    })?;
    const path_expr = file.add_expr(ExprKind{ String: path }, start, loc.end)?;
    const load_expr = file.add_expr(ExprKind{ ImportCall: ImportCallData{ first_arg: path_expr, phase: .Evaluation } }, start, loc.end)?;
    const loaded = file.add_expr(ExprKind{ Await: load_expr }, start, loc.end)?;
    let kind: StmtKind = StmtKind{ Expr: loaded };
    if (local != ATOM_NONE) {
        const pat = file.add_pat(.Ident, local, start, start)?;
        const range = file.add_var_decl(VarDeclNode{
            pat: pat, ty: TYPE_NONE, init_expr: loaded, kind: .Const, flags: 0, loc: loc,
        })?;
        kind = StmtKind{ Var: range };
    }
    return file.add_stmt(kind, start, loc);
}

fn keep_for_types_alone(
    file: *FileBuilder,
    statement: StmtId,
    import_id: ImportId,
    out: *std.array_list.Managed(StmtId),
)! {
    file.imports.items[import_id].type_only = true;
    const node = file.imports.items[import_id];
    const stands_beside_others = node.has_named_imports || node.namespace != ATOM_NONE;
    if (file.is_js() || (node.default_atom == ATOM_NONE && !stands_beside_others)) return;
    let i: u32 = 0;
    while (i < node.named_len) : (i += 1) {
        const sid: usize = node.named_start + i;
        if (sid < file.import_specs.items.len) { file.import_specs.items[sid].type_only = false; }
    }
    if (node.default_atom == ATOM_NONE || !stands_beside_others) {
        out.append(statement)?;
        return;
    }
    file.imports.items[import_id].default_atom = ATOM_NONE;
    let def_node = node;
    def_node.namespace = ATOM_NONE;
    def_node.named_start = 0;
    def_node.named_len = 0;
    def_node.has_named_imports = false;
    def_node.stmt = STMT_NONE;
    const def_id = file.add_import(def_node)?;
    const start = file.stmts.items[statement].start;
    const loc = file.stmts.items[statement].loc;
    out.append(statement)?;
    out.append(file.add_stmt(StmtKind{ Import: def_id }, start, loc)?)?;
}

fn sort_import_locals(locals: *std.array_list.Managed(ImportLocal)) {
    let items = locals.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].import_id > key.import_id) : (j -= 1) { items[j] = items[j - 1]; }
        items[j] = key;
    }
}

fn lookup_local(locals: []const ImportLocal, import_id: ImportId): Atom? {
    let lo: usize = 0;
    let hi: usize = locals.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (locals[mid].import_id == import_id) return locals[mid].local;
        if (locals[mid].import_id < import_id) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn find_use_by_expr(uses: []const UseEntry, expr: ExprId): UseEntry? {
    for (u of uses) {
        if (u.expression == expr) return u;
    }
    return null;
}

fn sort_parens(parens: *std.array_list.Managed(ParenEntry)) {
    let items = parens.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].expr > key.expr) : (j -= 1) { items[j] = items[j - 1]; }
        items[j] = key;
    }
}

fn append_sanitized_ident(out: *std.array_list.Managed(u8), bytes: []const u8)! {
    for (b of bytes) {
        const is_alnum = (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9');
        out.append(if (is_alnum) b else '_')?;
    }
}

fn append_usize_decimal(out: *std.array_list.Managed(u8), val: usize)! {
    let buf: [24]u8 = undefined;
    let n = val;
    let idx: usize = 0;
    if (n == 0) {
        out.append('0')?;
        return;
    }
    while (n > 0) : (n /= 10) {
        buf[idx] = @intCast('0' + (n % 10));
        idx += 1;
    }
    while (idx > 0) {
        idx -= 1;
        out.append(buf[idx])?;
    }
}
