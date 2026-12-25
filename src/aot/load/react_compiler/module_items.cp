// Source: bun-v1.5.0 src/aot/load/react_compiler/module_items.rs | Eco: decouple

pub const POSITION: u32 = 0;
const NAME_PREFIX: []const u8 = "%react:";
const OUTLINED: []const u8 = "outlined:";
const SYMBOL_KEY_PREFIX: []const u8 = "react.";
const MEMO_CACHE_SENTINEL: []const u8 = "memo_cache_sentinel";
const EARLY_RETURN_SENTINEL: []const u8 = "early_return_sentinel";

pub const Atom = u32; pub const ATOM_NONE: Atom = 0; pub const KNOWN_REQUIRE: Atom = 1;
pub const ExprId = u32; pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const ImportId = u32; pub const PatId = u32; pub const StmtId = u32; pub const STMT_NONE: StmtId = 0xFFFF_FFFF;
pub const TypeNodeId = u32; pub const TYPE_NONE: TypeNodeId = 0xFFFF_FFFF;

pub enum ModuleFormat: u8 { Esm, CommonJs }
pub enum JsxImportKind: u8 { Jsx, Jsxs, JsxDEV, Fragment, CreateElement }
pub enum JsxImport: u8 {
    Jsx, Jsxs, JsxDev, Fragment, CreateElement,
    fn export_name(): []const u8 {
        return switch (_) {
            .Jsx => "jsx", .Jsxs => "jsxs", .JsxDev => "jsxDEV",
            .Fragment => "Fragment", .CreateElement => "createElement",
        };
    }
}
pub union(enum) SymbolOrigin {
    Source: void, Local: void, NamespaceMember: u32, ImportItem: void, JsxImport: JsxImportKind,
    MemoCacheSentinel: void, EarlyReturnSentinel: void, Outlined: void, ImportNamespace: void, RawTemplate: void,
}
pub struct ObservedSymbol { name: []const u8, origin: SymbolOrigin }
pub struct JsxSettings {
    import_source: []const u8, is_development: bool = false,
    fn runtime_specifier(allocator: std.mem.Allocator): std.array_list.Managed(u8)! {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice(_.import_source)?;
        out.appendSlice(if (_.is_development) "/jsx-dev-runtime" else "/jsx-runtime")?;
        return out;
    }
}

pub enum Chain: u8 { No, Start, Continue }
pub enum ImportPhase: u8 { Evaluation, Source, Defer }
pub enum ResolutionMode: u8 { None, Require, Import }
pub enum Keyword: u8 { Any, Unknown, Never, Void }
pub enum VarKind: u8 { Var, Let, Const }
pub struct TextRange { pos: u32 = 0, end: u32 = 0 }
pub struct IdList { start: u32 = 0, len: u32 = 0 }
pub struct ListAt { start: u32 = 0, len: u32 = 0 }
pub struct Call { callee: ExprId, args: IdList, type_args: ListAt, close_pos: u32, chain: Chain, is_pure: bool }
pub struct DotExpr { obj: ExprId, chain: Chain, name: Atom, name_pos: u32, end_pos: u32 }
pub union(enum) ExprKind { Ident: Atom, String: Atom, Call: u32, Dot: DotExpr, Other: void }
pub struct ExprNode { kind: ExprKind, pos: u32, end: u32 }
pub union(enum) PatKind { Ident: Atom, Other: void }
pub struct PatNode { kind: PatKind, start: u32, end: u32 }
pub union(enum) TypeNodeKind { Keyword: Keyword, Other: void }
pub struct TypeNode { kind: TypeNodeKind, start: u32, end: u32 }
pub struct VarDecl { pat: PatId, ty: TypeNodeId, init: ExprId, kind: VarKind, flags: u32, loc: TextRange }
pub struct ImportSpec { start: u32, imported: Atom, local: Atom, pos: u32, type_only: bool, imported_pos: u32, end: u32, import_id: ImportId }
pub struct Import {
    spec: Atom, default_atom: Atom, default_pos: u32, namespace: Atom, namespace_pos: u32,
    clause_start: u32, clause_end: u32, namespace_start: u32, named: IdList, has_named_imports: bool,
    type_only: bool, phase: ImportPhase, mode: ResolutionMode, stmt: StmtId, attributes: ExprId, loaded_as: Atom,
}
pub union(enum) StmtKind { Import: ImportId, Var: IdList, Directive: Atom, Other: void }
pub struct StmtNode { kind: StmtKind, pos: u32 }
pub struct JsDocComment { pos: u32, text: Atom }
pub struct ImportPair { imported: Atom, local: Atom }

pub struct Interner {
    entries: std.array_list.Managed(std.array_list.Managed(u8)),
    ~init() { for (*e of _.entries.items) e.deinit(); _.entries.deinit(); }
    fn intern(*_, text: []const u8): Atom! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].items, text)) return @as(Atom, @intCast(i + 1));
        }
        let copy = std.array_list.Managed(u8).init(_.entries.allocator);
        errdefer copy.deinit();
        copy.appendSlice(text)?;
        _.entries.append(copy)?;
        return @as(Atom, @intCast(_.entries.items.len));
    }
}

pub struct FileBuilder {
    allocator: std.mem.Allocator, is_js_file: bool = false, has_module_syntax: bool = false, is_forced_module: bool = false,
    body: IdList = IdList{}, exprs: std.array_list.Managed(ExprNode), pats: std.array_list.Managed(PatNode),
    types: std.array_list.Managed(TypeNode), calls: std.array_list.Managed(Call), var_decls: std.array_list.Managed(VarDecl),
    imports: std.array_list.Managed(Import), import_specs: std.array_list.Managed(ImportSpec),
    stmts: std.array_list.Managed(StmtNode), id_pool: std.array_list.Managed(u32),
    mentioned: std.array_list.Managed(Atom), jsdoc_comments: std.array_list.Managed(JsDocComment),
    finished: bool = false,

    ~init() {
        _.exprs.deinit(); _.pats.deinit(); _.types.deinit(); _.calls.deinit(); _.var_decls.deinit();
        _.imports.deinit(); _.import_specs.deinit(); _.stmts.deinit(); _.id_pool.deinit();
        _.mentioned.deinit(); _.jsdoc_comments.deinit();
    }

    fn is_js(): bool { return _.is_js_file; }
    fn expr(*_, kind: ExprKind, pos: u32, end: u32): ExprId! { const id = @as(ExprId, @intCast(_.exprs.items.len)); _.exprs.append(ExprNode{ kind: kind, pos: pos, end: end })?; return id; }
    fn pat(*_, kind: PatKind, start: u32, end: u32): PatId! { const id = @as(PatId, @intCast(_.pats.items.len)); _.pats.append(PatNode{ kind: kind, start: start, end: end })?; return id; }
    fn ty(*_, kind: TypeNodeKind, start: u32, end: u32): TypeNodeId! { const id = @as(TypeNodeId, @intCast(_.types.items.len)); _.types.append(TypeNode{ kind: kind, start: start, end: end })?; return id; }
    fn add_call(*_, c: Call): u32! { const id = @as(u32, @intCast(_.calls.items.len)); _.calls.append(c)?; return id; }
    fn add_var_decls(*_, decls: []const VarDecl): IdList! { const s = @as(u32, @intCast(_.var_decls.items.len)); _.var_decls.appendSlice(decls)?; return IdList{ start: s, len: @as(u32, @intCast(decls.len)) }; }
    fn add_import_specs(*_, specs: []const ImportSpec): IdList! { const s = @as(u32, @intCast(_.import_specs.items.len)); _.import_specs.appendSlice(specs)?; return IdList{ start: s, len: @as(u32, @intCast(specs.len)) }; }
    fn add_import(*_, imp: Import): ImportId! { const id = @as(ImportId, @intCast(_.imports.items.len)); _.imports.append(imp)?; return id; }
    fn stmt(*_, kind: StmtKind, pos: u32): StmtId! { const id = @as(StmtId, @intCast(_.stmts.items.len)); _.stmts.append(StmtNode{ kind: kind, pos: pos })?; return id; }
    fn list(*_, items: []const u32): IdList! { const s = @as(u32, @intCast(_.id_pool.items.len)); _.id_pool.appendSlice(items)?; return IdList{ start: s, len: @as(u32, @intCast(items.len)) }; }
    fn ids(l: IdList): []const u32 { const s = @as(usize, l.start); const e = s + @as(usize, l.len); return if (e <= _.id_pool.items.len) _.id_pool.items[s..e] else _.id_pool.items[0..0]; }
    fn dot(object: ExprId, chain: Chain, name: Atom, name_pos: u32, end_pos: u32): ExprKind { return ExprKind{ Dot: DotExpr{ obj: object, chain: chain, name: name, name_pos: name_pos, end_pos: end_pos } }; }
}

pub struct ModuleImport { path: std.array_list.Managed(u8), imported: std.array_list.Managed(u8), local: Atom, ~init() { _.path.deinit(); _.imported.deinit(); } }

pub struct ModuleItems {
    allocator: std.mem.Allocator, imports: std.array_list.Managed(ModuleImport),
    needs_memo_cache_sentinel: bool = false, needs_early_return_sentinel: bool = false,
    outlined: std.array_list.Managed(StmtId), outlined_count: u32 = 0,

    static fn init(allocator: std.mem.Allocator): ModuleItems {
        return ModuleItems{ allocator: allocator, imports: std.array_list.Managed(ModuleImport).init(allocator), outlined: std.array_list.Managed(StmtId).init(allocator) };
    }
    ~init() { for (*imp of _.imports.items) imp.~init(); _.imports.deinit(); _.outlined.deinit(); }

    fn name_of(*_, atoms: *Interner, jsx: *const JsxSettings, symbol: *const ObservedSymbol): Atom! {
        return switch (symbol.origin) {
            .Source => atoms.intern(symbol.name)?,
            .Local => atoms.intern(symbol.name)?,
            .NamespaceMember => atoms.intern(symbol.name)?,
            .ImportItem => intern_item_name(_.allocator, atoms, "import:", symbol.name)?,
            .JsxImport kind => blk: {
                const imp = jsx_import_of(kind);
                const export_name = imp.export_name();
                const local = intern_item_name(_.allocator, atoms, export_name, "")?;
                switch (imp) {
                    .CreateElement => _.add_import(jsx.import_source, export_name, local)?,
                    else => {
                        let spec = jsx.runtime_specifier(_.allocator)?;
                        defer spec.deinit();
                        _.add_import(spec.items, export_name, local)?;
                    },
                }
                break :blk local;
            },
            .MemoCacheSentinel => blk: { _.needs_memo_cache_sentinel = true; break :blk intern_item_name(_.allocator, atoms, MEMO_CACHE_SENTINEL, "")?; },
            .EarlyReturnSentinel => blk: { _.needs_early_return_sentinel = true; break :blk intern_item_name(_.allocator, atoms, EARLY_RETURN_SENTINEL, "")?; },
            .Outlined => blk: {
                let digits: [16]u8 = undefined;
                const num_str = std.fmt.bufPrint(digits[0..], "{d}", .{_.outlined_count}) catch "";
                _.outlined_count += 1;
                let detail = std.array_list.Managed(u8).init(_.allocator);
                defer detail.deinit();
                detail.appendSlice(num_str)?;
                detail.append(':')?;
                detail.appendSlice(symbol.name)?;
                break :blk intern_item_name(_.allocator, atoms, OUTLINED, detail.items)?;
            },
            .ImportNamespace => intern_item_name(_.allocator, atoms, "namespace:", symbol.name)?,
            .RawTemplate => ATOM_NONE,
        };
    }

    static fn key_of_sentinel(allocator: std.mem.Allocator, atoms: *Interner, origin: SymbolOrigin): (Atom?)! {
        const sentinel: []const u8 = switch (origin) {
            .MemoCacheSentinel => MEMO_CACHE_SENTINEL,
            .EarlyReturnSentinel => EARLY_RETURN_SENTINEL,
            else => return null,
        };
        let buf = std.array_list.Managed(u8).init(allocator);
        defer buf.deinit();
        buf.appendSlice(SYMBOL_KEY_PREFIX)?;
        buf.appendSlice(sentinel)?;
        return atoms.intern(buf.items)?;
    }

    static fn name_shadowing_local(allocator: std.mem.Allocator, atoms: *Interner, name: []const u8): Atom! {
        return intern_item_name(allocator, atoms, "local:", name);
    }

    fn add_import(*_, path: []const u8, imported: []const u8, local: Atom)! {
        for (existing of _.imports.items) {
            if (existing.local == local) return;
        }
        let p = std.array_list.Managed(u8).init(_.allocator);
        errdefer p.deinit();
        p.appendSlice(path)?;
        let imp = std.array_list.Managed(u8).init(_.allocator);
        errdefer imp.deinit();
        imp.appendSlice(imported)?;
        _.imports.append(ModuleImport{ path: p, imported: imp, local: local })?;
    }

    fn write(*_, file: *FileBuilder, atoms: *Interner, format: ModuleFormat)! {
        let keep: usize = 0;
        let idx: usize = 0;
        while (idx < _.imports.items.len) : (idx += 1) {
            if (is_referenced(file, _.imports.items[idx].local)) {
                if (keep != idx) _.imports.items[keep] = _.imports.items[idx];
                keep += 1;
            } else {
                _.imports.items[idx].~init();
            }
        }
        _.imports.items.len = keep;
        let before = std.array_list.Managed(StmtId).init(_.allocator);
        defer before.deinit();
        let pairs = std.array_list.Managed(ImportPair).init(_.allocator);
        defer pairs.deinit();
        let i: usize = 0;
        while (i < _.imports.items.len) : (i += 1) {
            const first_path = _.imports.items[i].path.items;
            let seen_earlier = false;
            let j: usize = 0;
            while (j < i) : (j += 1) {
                if (std.mem.eql(u8, _.imports.items[j].path.items, first_path)) { seen_earlier = true; break; }
            }
            if (seen_earlier) continue;
            pairs.clearRetainingCapacity();
            let k: usize = i;
            while (k < _.imports.items.len) : (k += 1) {
                if (std.mem.eql(u8, _.imports.items[k].path.items, first_path)) {
                    pairs.append(ImportPair{ imported: atoms.intern(_.imports.items[k].imported.items)?, local: _.imports.items[k].local })?;
                }
            }
            switch (format) {
                .Esm => before.append(write_import(_.allocator, file, atoms, first_path, pairs.items)?)?,
                .CommonJs => write_require(_.allocator, file, atoms, first_path, pairs.items, &before)?,
            }
        }
        if (_.needs_memo_cache_sentinel) before.append(declare_sentinel(_.allocator, file, atoms, MEMO_CACHE_SENTINEL)?)?;
        if (_.needs_early_return_sentinel) before.append(declare_sentinel(_.allocator, file, atoms, EARLY_RETURN_SENTINEL)?)?;
        put_around_body(_.allocator, file, before.items, _.outlined.items)?;
    }
}

fn jsx_import_of(kind: JsxImportKind): JsxImport {
    return switch (kind) {
        .Jsx => .Jsx, .Jsxs => .Jsxs, .JsxDEV => .JsxDev, .Fragment => .Fragment, .CreateElement => .CreateElement,
    };
}

pub fn name_of_outlined_function(name: []const u8): ([]const u8)? {
    if (!std.mem.startsWith(u8, name, NAME_PREFIX)) return null;
    const after_prefix = name[NAME_PREFIX.len..];
    if (!std.mem.startsWith(u8, after_prefix, OUTLINED)) return null;
    const numbered = after_prefix[OUTLINED.len..];
    if (colon := std.mem.indexOfScalar(u8, numbered, ':')) return numbered[colon + 1..];
    return null;
}

fn intern_item_name(allocator: std.mem.Allocator, atoms: *Interner, item: []const u8, detail: []const u8): Atom! {
    let buf = std.array_list.Managed(u8).init(allocator);
    defer buf.deinit();
    buf.appendSlice(NAME_PREFIX)?;
    buf.appendSlice(item)?;
    buf.appendSlice(detail)?;
    return atoms.intern(buf.items);
}

fn is_referenced(file: *const FileBuilder, name: Atom): bool {
    for (it of file.exprs.items) {
        switch (it.kind) { .Ident written => { if (written == name) return true; }, else => {} }
    }
    return false;
}

fn add_member(file: *FileBuilder, object: ExprId, name: Atom): ExprId! {
    const kind = file.dot(object, .No, name, POSITION, POSITION);
    return file.expr(kind, POSITION, POSITION);
}

pub fn write_import(allocator: std.mem.Allocator, file: *FileBuilder, atoms: *Interner, path: []const u8, names: []const ImportPair): StmtId! {
    const imp_id = @as(ImportId, @intCast(file.imports.items.len));
    let specs = std.array_list.Managed(ImportSpec).init(allocator);
    defer specs.deinit();
    for (pair of names) {
        specs.append(ImportSpec{
            start: POSITION, imported: pair.imported, local: pair.local, pos: POSITION,
            type_only: false, imported_pos: POSITION, end: POSITION, import_id: imp_id,
        })?;
    }
    const named = file.add_import_specs(specs.items)?;
    * = file.add_import(Import{
        spec: atoms.intern(path)?, default_atom: ATOM_NONE, default_pos: POSITION, namespace: ATOM_NONE, namespace_pos: POSITION,
        clause_start: POSITION, clause_end: POSITION, namespace_start: POSITION, named: named, has_named_imports: true,
        type_only: false, phase: .Evaluation, mode: .None, stmt: STMT_NONE, attributes: EXPR_NONE, loaded_as: ATOM_NONE,
    })?;
    file.has_module_syntax = true;
    file.is_forced_module = false;
    return file.stmt(StmtKind{ Import: imp_id }, POSITION);
}

fn write_require(allocator: std.mem.Allocator, file: *FileBuilder, atoms: *Interner, path: []const u8, names: []const ImportPair, statements: *std.array_list.Managed(StmtId))! {
    const module = intern_item_name(allocator, atoms, "required:", path)?;
    const pat = file.pat(PatKind{ Ident: module }, POSITION, POSITION)?;
    const req = file.expr(ExprKind{ Ident: KNOWN_REQUIRE }, POSITION, POSITION)?;
    statements.append(write_constant(file, pat, req, atoms.intern(path)?)?)?;
    for (pair of names) {
        const object = file.expr(ExprKind{ Ident: module }, POSITION, POSITION)?;
        const init_expr = add_member(file, object, pair.imported)?;
        const local_pat = file.pat(PatKind{ Ident: pair.local }, POSITION, POSITION)?;
        statements.append(write_declaration(file, local_pat, init_expr)?)?;
    }
}

pub fn write_constant(file: *FileBuilder, pat: PatId, callee: ExprId, text: Atom): StmtId! {
    const str_expr = file.expr(ExprKind{ String: text }, POSITION, POSITION)?;
    const single: [1]u32 = [str_expr];
    const args = file.list(single[0..])?;
    const call_id = file.add_call(Call{ callee: callee, args: args, type_args: ListAt{}, close_pos: POSITION, chain: .No, is_pure: false })?;
    const init_expr = file.expr(ExprKind{ Call: call_id }, POSITION, POSITION)?;
    return write_declaration(file, pat, init_expr);
}

fn write_declaration(file: *FileBuilder, pat: PatId, init_expr: ExprId): StmtId! {
    const decls: [1]VarDecl = [VarDecl{ pat: pat, ty: TYPE_NONE, init: init_expr, kind: .Const, flags: 0, loc: TextRange{} }];
    const list = file.add_var_decls(decls[0..])?;
    return file.stmt(StmtKind{ Var: list }, POSITION);
}

fn declare_sentinel(allocator: std.mem.Allocator, file: *FileBuilder, atoms: *Interner, sentinel: []const u8): StmtId! {
    const name = intern_item_name(allocator, atoms, sentinel, "")?;
    const pat = file.pat(PatKind{ Ident: name }, POSITION, POSITION)?;
    const ty_id = if (file.is_js()) TYPE_NONE else file.ty(TypeNodeKind{ Keyword: .Any }, POSITION, POSITION)?;
    const decls: [1]VarDecl = [VarDecl{ pat: pat, ty: ty_id, init: EXPR_NONE, kind: .Var, flags: 0, loc: TextRange{} }];
    const list = file.add_var_decls(decls[0..])?;
    return file.stmt(StmtKind{ Var: list }, POSITION);
}

pub fn put_around_body(allocator: std.mem.Allocator, file: *FileBuilder, before: []const StmtId, after: []const StmtId)! {
    let body = std.array_list.Managed(StmtId).init(allocator);
    defer body.deinit();
    body.appendSlice(file.ids(file.body))?;
    let prologue_len: usize = 0;
    let i = body.items.len;
    while (i > 0) {
        i -= 1;
        const is_dir = switch (file.stmts.items[body.items[i]].kind) { .Directive => true, else => false };
        if (is_dir) { prologue_len = i + 1; break; }
    }
    let combined = std.array_list.Managed(StmtId).init(allocator);
    defer combined.deinit();
    combined.appendSlice(body.items[0..prologue_len])?;
    combined.appendSlice(before)?;
    combined.appendSlice(body.items[prologue_len..])?;
    combined.appendSlice(after)?;
    file.body = file.list(combined.items)?;
}

pub fn finish_file(file: *FileBuilder) {
    file.mentioned.clearRetainingCapacity();
    if (file.jsdoc_comments.items.len > 0 && file.jsdoc_comments.items[0].pos == POSITION) {
        file.jsdoc_comments.items[0].pos = POSITION + 1;
    }
    file.finished = true;
}
