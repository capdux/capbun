// Source: bun-v1.5.0 src/aot/load/import_meta_glob.rs | Eco: decouple

const POSITION: u32 = 0;
const LOCAL_NAME_PREFIX: []const u8 = "%glob:";
const EXPORT_OF_EAGER_ENTRY: []const u8 = "entry";
const EAGER_IN_COMMON_JS: []const u8 = "The \"import.meta.glob\" option \"eager\" needs import statements, so it can't be used in a CommonJS module";
const NOT_CALLED_DIRECTLY: []const u8 = "\"import.meta.glob\" is expanded at transpile time, so call it directly and pass literals";

pub const Atom = u32; pub const ATOM_NONE: Atom = 0;
pub const ExprId = u32; pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const CallId = u32; pub const FnId = u32; pub const ImportId = u32; pub const ParamId = u32; pub const PARAM_NONE: ParamId = 0xFFFF_FFFF;
pub const PatId = u32; pub const StmtId = u32; pub const STMT_NONE: StmtId = 0xFFFF_FFFF;
pub const TypeNodeId = u32; pub const TYPE_NONE: TypeNodeId = 0xFFFF_FFFF;
pub const RARE_IMPORT_META: u32 = 1 << 0;

pub enum Chain: u8 { No, Start, Continue }
pub enum ImportPhase: u8 { Evaluation, Source, Defer }
pub enum ResolutionMode: u8 { None, Require, Import }
pub enum SpecifierKind: u8 { ImportCall, Require }
pub enum Keyword: u8 { Any, Unknown }
pub enum NameKind: u8 { Identifier, StringLiteral }
pub enum PropKind: u8 { Init, Method }
pub enum FnKind: u8 { Decl, Expr, Arrow }
pub enum Strictness: u8 { Sloppy, Strict }
pub enum ModuleFormat: u8 { Esm, CommonJs }
pub enum SourceKind: u8 { Program, Data, Asset }
pub enum TreeChange: u8 { Unchanged, Changed }

pub struct TextRange { pos: u32 = 0, end: u32 = 0 }
pub struct IdList { start: u32 = 0, len: u32 = 0 }
pub struct Span { start: u32 = 0, len: u32 = 0 }
pub struct ListAt { start: u32 = 0, len: u32 = 0 }
pub struct SpecifierUse { spec: Atom, pos: u32, kind: SpecifierKind, mode: ResolutionMode }
pub struct Prop { kind: PropKind, key: Atom, name_kind: NameKind, value: ExprId, pos: u32, start: u32, end: u32, postfix_token: u32 }
pub struct Call { callee: ExprId, args: IdList, type_args: ListAt, close_pos: u32, chain: Chain, is_pure: bool }
pub struct Param { pat: PatId, ty: TypeNodeId, default_expr: ExprId, flags: u32, pos: u32, loc: TextRange }
pub union(enum) FnBody { None: void, Expr: ExprId, Block: IdList }
pub struct Func {
    kind: FnKind, flags: u32, name: Atom, name_pos: u32, type_params: Span, params: Span,
    this_param: ParamId, ret: TypeNodeId, body: FnBody, anchor: u32, start: u32, text_start: u32, strictness: Strictness,
}
pub struct FunctionWrittenByLoader { function: FnId, text: u32, start_in_text: u32, end_in_text: u32 }
pub struct TextWrittenByLoader { start: u32, end: u32, text: Atom }
pub struct ImportSpec { start: u32, imported: Atom, local: Atom, pos: u32, type_only: bool, imported_pos: u32, end: u32, import_id: ImportId }
pub struct Import {
    spec: Atom, default_atom: Atom, default_pos: u32, namespace: Atom, namespace_pos: u32,
    clause_start: u32, clause_end: u32, namespace_start: u32, named: Span, has_named_imports: bool,
    type_only: bool, phase: ImportPhase, mode: ResolutionMode, stmt: StmtId, attributes: ExprId, loaded_as: Atom,
}
pub struct ImportEquals { name: Atom, name_pos: u32, target_spec: Atom, expression: ExprId, flags: u32, stmt: StmtId }

pub union(enum) ExprKind {
    Ident: Atom, String: Atom, Number: f64, ImportMeta: void,
    As: struct { expr: ExprId, ty: TypeNodeId },
    Object: Span, Dot: struct { obj: ExprId, chain: Chain, name: Atom, name_pos: u32, end_pos: u32 },
    Call: CallId, New: CallId, Fn: FnId, ImportCall: struct { args: IdList, phase: ImportPhase },
    Assign: struct { target: ExprId, value: ExprId }, Other: void,
}
pub struct HirExpr { kind: ExprKind, pos: u32, end: u32 }
pub union(enum) StmtKind { Import: ImportId, ImportEquals: u32, Throw: ExprId, Expr: ExprId, Directive: void, Other: void }
pub struct HirStmt { kind: StmtKind, pos: u32 }
pub struct PropEntry { key: Atom, name_kind: NameKind, value: ExprId }

pub struct GlobEntry { key: []const u8, path: []const u8 }
pub struct ImportMetaGlobFiles { entries: []const GlobEntry, import_name: []const u8, import_type: ([]const u8)?, eager: bool, only_keys: bool }
pub struct InvalidImportMetaGlob { start: i32, message: []const u8 }
pub union(enum) GlobResult { Ok: ImportMetaGlobFiles, Err: InvalidImportMetaGlob }
pub struct ExpandedImportMetaGlob { start: i32, result: GlobResult }
pub struct WrittenCall { expression: ExprId, call: CallId, start: u32, end_of_callee: u32 }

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
    allocator: std.mem.Allocator, text: []const u8, is_js_file: bool = false, rare_syntax: u32 = 0,
    strictness: Strictness = .Sloppy, has_module_syntax: bool = false, is_forced_module: bool = false,
    body: IdList = IdList{}, exprs: std.array_list.Managed(HirExpr), calls: std.array_list.Managed(Call),
    props: std.array_list.Managed(Prop), params: std.array_list.Managed(Param), fns: std.array_list.Managed(Func),
    stmts: std.array_list.Managed(HirStmt), imports: std.array_list.Managed(Import),
    import_specs: std.array_list.Managed(ImportSpec), import_equals: std.array_list.Managed(ImportEquals),
    specifier_uses: std.array_list.Managed(SpecifierUse),
    functions_written_by_loader: std.array_list.Managed(FunctionWrittenByLoader),
    texts_written_by_loader: std.array_list.Managed(TextWrittenByLoader),
    id_pool: std.array_list.Managed(u32), pat_count: u32 = 0, type_count: u32 = 0,

    ~init() {
        _.exprs.deinit(); _.calls.deinit(); _.props.deinit(); _.params.deinit(); _.fns.deinit();
        _.stmts.deinit(); _.imports.deinit(); _.import_specs.deinit(); _.import_equals.deinit();
        _.specifier_uses.deinit(); _.functions_written_by_loader.deinit(); _.texts_written_by_loader.deinit(); _.id_pool.deinit();
    }

    fn is_js(): bool { return _.is_js_file; }
    fn expr(*_, kind: ExprKind, pos: u32, end: u32): ExprId! { const id = @as(ExprId, @intCast(_.exprs.items.len)); _.exprs.append(HirExpr{ kind: kind, pos: pos, end: end })?; return id; }
    fn list(*_, items: []const u32): IdList! { const s = @as(u32, @intCast(_.id_pool.items.len)); _.id_pool.appendSlice(items)?; return IdList{ start: s, len: @as(u32, @intCast(items.len)) }; }
    fn ids(l: IdList): []const u32 { const s = @as(usize, l.start); const e = s + @as(usize, l.len); return if (e <= _.id_pool.items.len) _.id_pool.items[s..e] else _.id_pool.items[0..0]; }
    fn add_props(*_, items: []const Prop): Span! { const s = @as(u32, @intCast(_.props.items.len)); _.props.appendSlice(items)?; return Span{ start: s, len: @as(u32, @intCast(items.len)) }; }
    fn add_call(*_, c: Call): CallId! { const id = @as(CallId, @intCast(_.calls.items.len)); _.calls.append(c)?; return id; }
    fn add_fn(*_, f: Func): FnId! { const id = @as(FnId, @intCast(_.fns.items.len)); _.fns.append(f)?; return id; }
    fn add_params(*_, ps: []const Param): Span! { const s = @as(u32, @intCast(_.params.items.len)); _.params.appendSlice(ps)?; return Span{ start: s, len: @as(u32, @intCast(ps.len)) }; }
    fn add_import_specs(*_, specs: []const ImportSpec): Span! { const s = @as(u32, @intCast(_.import_specs.items.len)); _.import_specs.appendSlice(specs)?; return Span{ start: s, len: @as(u32, @intCast(specs.len)) }; }
    fn add_import(*_, imp: Import): ImportId! { const id = @as(ImportId, @intCast(_.imports.items.len)); _.imports.append(imp)?; return id; }
    fn add_import_equals(*_, eq: ImportEquals): u32! { const id = @as(u32, @intCast(_.import_equals.items.len)); _.import_equals.append(eq)?; return id; }
    fn stmt(*_, kind: StmtKind, pos: u32): StmtId! { const id = @as(StmtId, @intCast(_.stmts.items.len)); _.stmts.append(HirStmt{ kind: kind, pos: pos })?; return id; }
    fn skip_type_assertions(id: ExprId): ExprId {
        let cur = id;
        while (true) {
            switch (_.exprs.items[cur].kind) { .As a => cur = a.expr, else => return cur }
        }
    }
}

pub fn quote(allocator: std.mem.Allocator, text: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.append('"')?;
    for (b of text) {
        if (b == '"') out.appendSlice("\\\"")?
        else if (b == '\\') out.appendSlice("\\\\")?
        else if (b == '\n') out.appendSlice("\\n")?
        else if (b == '\r') out.appendSlice("\\r")?
        else if (b == '\t') out.appendSlice("\\t")?
        else out.append(b)?;
    }
    out.append('"')?;
    return out;
}

fn skip_trivia_back(text: []const u8, pos: usize): usize {
    let i = @min(pos, text.len);
    while (i > 0) {
        const b = text[i - 1];
        if (b == ' ' || b == '\t' || b == '\n' || b == '\r') { i -= 1; } else break;
    }
    return i;
}

pub fn find_calls(allocator: std.mem.Allocator, hir: *const FileBuilder, glob: Atom): std.array_list.Managed(WrittenCall)! {
    let calls = std.array_list.Managed(WrittenCall).init(allocator);
    errdefer calls.deinit();
    let idx: usize = 0;
    while (idx < hir.exprs.items.len) : (idx += 1) {
        const expr_id = @as(ExprId, @intCast(idx));
        const call_id = switch (hir.exprs.items[idx].kind) { .Call c => c, else => continue };
        const callee = hir.skip_type_assertions(hir.calls.items[call_id].callee);
        const dot = switch (hir.exprs.items[callee].kind) { .Dot d => d, else => continue };
        if (dot.chain != .No || dot.name != glob || hir.calls.items[call_id].chain != .No) continue;
        const obj_id = hir.skip_type_assertions(dot.obj);
        const is_meta = switch (hir.exprs.items[obj_id].kind) { .ImportMeta => true, else => false };
        if (!is_meta) continue;
        const args = hir.ids(hir.calls.items[call_id].args);
        const first_pos: u32 = if (args.len > 0) hir.exprs.items[args[0]].pos else hir.calls.items[call_id].close_pos;
        const trimmed = skip_trivia_back(hir.text, first_pos);
        const end_of_callee: u32 = if (trimmed > 0) @as(u32, @intCast(trimmed - 1)) else 0;
        calls.append(WrittenCall{ expression: expr_id, call: call_id, start: hir.exprs.items[obj_id].pos, end_of_callee: end_of_callee })?;
    }
    return calls;
}

pub struct GeneratedModule { specifier: std.array_list.Managed(u8), contents: std.array_list.Managed(u8), ~init() { _.specifier.deinit(); _.contents.deinit(); } }

pub struct GlobWriter {
    allocator: std.mem.Allocator,
    file: *FileBuilder,
    atoms: *Interner,
    head: std.array_list.Managed(StmtId),
    format: ModuleFormat,
    generated_modules: std.array_list.Managed(GeneratedModule),
    pos: u32 = POSITION,
    end: u32 = POSITION,
    written: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator, file: *FileBuilder, atoms: *Interner, format: ModuleFormat): GlobWriter {
        return GlobWriter{
            allocator: allocator, file: file, atoms: atoms, format: format,
            head: std.array_list.Managed(StmtId).init(allocator),
            generated_modules: std.array_list.Managed(GeneratedModule).init(allocator),
            written: std.array_list.Managed(u8).init(allocator),
        };
    }

    ~init() {
        _.head.deinit();
        for (*m of _.generated_modules.items) m.~init();
        _.generated_modules.deinit();
        _.written.deinit();
    }

    fn expression(*_, kind: ExprKind): ExprId! { return _.file.expr(kind, _.pos, _.end); }
    fn text(*_, s: []const u8): ExprId! { return _.expression(ExprKind{ String: _.atoms.intern(s)? }); }

    fn specifier(*_, path: []const u8, kind: SpecifierKind): ExprId! {
        _.file.specifier_uses.append(SpecifierUse{ spec: _.atoms.intern(path)?, pos: _.pos, kind: kind, mode: .None })?;
        return _.text(path);
    }

    fn any(*_): TypeNodeId { const id = _.file.type_count; _.file.type_count += 1; return id; }
    fn as_any(*_, expr: ExprId): ExprKind { return ExprKind{ As: .{ .expr = expr, .ty = _.any() } }; }
    fn untyped(*_, expr: ExprId): ExprId! { return if (_.file.is_js()) expr else _.expression(_.as_any(expr)); }

    fn object_kind(*_, entries: []const PropEntry): ExprKind! {
        let props = std.array_list.Managed(Prop).init(_.allocator);
        defer props.deinit();
        for (e of entries) {
            props.append(Prop{ kind: .Init, key: e.key, name_kind: e.name_kind, value: e.value, pos: _.pos, start: _.pos, end: _.end, postfix_token: 0 })?;
        }
        return ExprKind{ Object: _.file.add_props(props.items)? };
    }

    fn object(*_, entries: []const PropEntry): ExprId! { return _.expression(_.object_kind(entries)?); }

    fn object_of(*_, key: []const u8, value: ExprId): ExprId! {
        const single: [1]PropEntry = [PropEntry{ key: _.atoms.intern(key)?, name_kind: .Identifier, value: value }];
        return _.object(single[0..]);
    }

    fn member(*_, obj: ExprId, name: []const u8): ExprId! {
        return _.expression(ExprKind{ Dot: .{ .obj = obj, .chain = .No, .name = _.atoms.intern(name)?, .name_pos = _.pos, .end_pos = _.end } });
    }

    fn call(*_, callee: ExprId, args: []const ExprId): CallId! {
        const close = if (_.end > 0) _.end - 1 else 0;
        return _.file.add_call(Call{ callee: callee, args: _.file.list(args)?, type_args: ListAt{}, close_pos: close, chain: .No, is_pure: false });
    }

    fn arrow(*_, params: Span, body: FnBody, start_in_text: usize): ExprId! {
        const fid = _.file.add_fn(Func{
            kind: .Arrow, flags: 0, name: ATOM_NONE, name_pos: _.pos, type_params: Span{}, params: params,
            this_param: PARAM_NONE, ret: TYPE_NONE, body: body, anchor: _.pos, start: _.pos, text_start: _.pos, strictness: _.file.strictness,
        })?;
        _.file.functions_written_by_loader.append(FunctionWrittenByLoader{
            function: fid, text: @as(u32, @intCast(_.file.texts_written_by_loader.items.len)),
            start_in_text: @as(u32, @intCast(start_in_text)), end_in_text: @as(u32, @intCast(_.written.items.len)),
        })?;
        return _.expression(ExprKind{ Fn: fid });
    }

    fn finish_text(*_, start: u32, end: u32)! {
        const txt = _.atoms.intern(_.written.items)?;
        _.written.clearRetainingCapacity();
        _.file.texts_written_by_loader.append(TextWrittenByLoader{ start: start, end: end, text: txt })?;
    }

    fn attributes(*_, import_type: []const u8): ExprId! { return _.object_of("type", _.text(import_type)?); }

    fn then_export(*_, import_expr: ExprId, name: []const u8): ExprId! {
        const param_atom = _.atoms.intern("m")?;
        const ty_id = if (_.file.is_js()) TYPE_NONE else _.any();
        const pat = _.file.pat_count; _.file.pat_count += 1;
        const single_p: [1]Param = [Param{ pat: pat, ty: ty_id, default_expr: EXPR_NONE, flags: 0, pos: _.pos, loc: TextRange{} }];
        const params = _.file.add_params(single_p[0..])?;
        const module_e = _.expression(ExprKind{ Ident: param_atom })?;
        const export_e = _.member(module_e, name)?;
        _.written.appendSlice(".then(")?;
        const start_in_text = _.written.items.len;
        let dot_safe = name.len > 0 && !std.ascii.isDigit(name[0]);
        for (b of name) { if (!(std.ascii.isAlphanumeric(b) || b == '_' || b == '$')) { dot_safe = false; break; } }
        if (dot_safe) {
            _.written.appendSlice("(m) => m.")?;
            _.written.appendSlice(name)?;
        } else {
            let q = quote(_.allocator, name)?;
            defer q.deinit();
            _.written.appendSlice("(m) => m[")?;
            _.written.appendSlice(q.items)?;
            _.written.append(']')?;
        }
        const cb = _.arrow(params, FnBody{ Expr: export_e }, start_in_text)?;
        _.written.append(')')?;
        const then_m = _.member(import_expr, "then")?;
        const single_a: [1]ExprId = [cb];
        return _.expression(ExprKind{ Call: _.call(then_m, single_a[0..])? });
    }

    fn lazy_entry(*_, files: *const ImportMetaGlobFiles, path: []const u8): ExprId! {
        const start_in_text = _.written.items.len;
        let qpath = quote(_.allocator, path)?;
        defer qpath.deinit();
        _.written.appendSlice("() => import(")?;
        _.written.appendSlice(qpath.items)?;
        let args = std.array_list.Managed(ExprId).init(_.allocator);
        defer args.deinit();
        args.append(_.specifier(path, .ImportCall)?)?;
        if (it := files.import_type) {
            let qtype = quote(_.allocator, it)?;
            defer qtype.deinit();
            _.written.appendSlice(", { with: { type: ")?;
            _.written.appendSlice(qtype.items)?;
            _.written.appendSlice(" } }")?;
            const attrs = _.attributes(it)?;
            args.append(_.object_of("with", attrs)?)?;
        }
        _.written.append(')')?;
        let val = _.expression(ExprKind{ ImportCall: .{ .args = _.file.list(args.items)?, .phase = .Evaluation } })?;
        if (files.import_name.len != 0) val = _.then_export(val, files.import_name)?;
        return _.arrow(Span{}, FnBody{ Expr: val }, start_in_text);
    }

    fn write_require(*_, files: *const ImportMetaGlobFiles, path: []const u8, local: Atom)! {
        const import_type = files.import_type ?? "";
        let spec_buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer spec_buf.deinit();
        spec_buf.appendSlice(LOCAL_NAME_PREFIX)?;
        spec_buf.appendSlice(import_type)?;
        spec_buf.append(':')?;
        spec_buf.appendSlice(path)?;
        let contents = write_module_of_eager_entry(_.allocator, import_type, path)?;
        errdefer contents.deinit();
        const spec = _.atoms.intern(spec_buf.items)?;
        _.generated_modules.append(GeneratedModule{ specifier: spec_buf, contents: contents })?;
        _.file.specifier_uses.append(SpecifierUse{ spec: spec, pos: POSITION, kind: .Require, mode: .None })?;
        const decl = _.file.add_import_equals(ImportEquals{ name: local, name_pos: POSITION, target_spec: spec, expression: EXPR_NONE, flags: 0, stmt: STMT_NONE })?;
        const st = _.file.stmt(StmtKind{ ImportEquals: decl }, POSITION)?;
        _.file.import_equals.items[decl].stmt = st;
        _.head.append(st)?;
    }

    fn write_import(*_, files: *const ImportMetaGlobFiles, path: []const u8, local: Atom)! {
        const imp_id = @as(ImportId, @intCast(_.file.imports.items.len));
        const is_ns = files.import_name.len == 0;
        let named = Span{};
        if (!is_ns) {
            const single: [1]ImportSpec = [ImportSpec{
                start: POSITION, imported: _.atoms.intern(files.import_name)?, local: local, pos: POSITION,
                type_only: false, imported_pos: POSITION, end: POSITION, import_id: imp_id,
            }];
            named = _.file.add_import_specs(single[0..])?;
        }
        const attrs = if (it := files.import_type) _.attributes(it)? else EXPR_NONE;
        * = _.file.add_import(Import{
            spec: _.atoms.intern(path)?, default_atom: ATOM_NONE, default_pos: POSITION,
            namespace: if (is_ns) local else ATOM_NONE, namespace_pos: POSITION,
            clause_start: POSITION, clause_end: POSITION, namespace_start: POSITION,
            named: named, has_named_imports: !is_ns, type_only: false, phase: .Evaluation,
            mode: .None, stmt: STMT_NONE, attributes: attrs, loaded_as: ATOM_NONE,
        })?;
        _.file.has_module_syntax = true;
        _.file.is_forced_module = false;
        _.head.append(_.file.stmt(StmtKind{ Import: imp_id }, POSITION)?)?;
    }

    fn eager_entry(*_, files: *const ImportMetaGlobFiles, path: []const u8): ExprId! {
        let num_buf: [24]u8 = undefined;
        const num_str = std.fmt.bufPrint(num_buf[0..], "{d}", .{_.file.exprs.items.len}) catch "0";
        let local_buf = std.array_list.Managed(u8).init(_.allocator);
        defer local_buf.deinit();
        local_buf.appendSlice(LOCAL_NAME_PREFIX)?;
        local_buf.appendSlice(num_str)?;
        const local = _.atoms.intern(local_buf.items)?;
        switch (_.format) { .CommonJs => _.write_require(files, path, local)?, .Esm => _.write_import(files, path, local)? }
        _.written.appendSlice("$glob$")?;
        _.written.appendSlice(num_str)?;
        let entry = _.expression(ExprKind{ Ident: local })?;
        if (_.format == .Esm) return entry;
        _.written.append('.')?;
        _.written.appendSlice(EXPORT_OF_EAGER_ENTRY)?;
        entry = _.member(entry, EXPORT_OF_EAGER_ENTRY)?;
        if (files.import_name.len == 0) return entry;
        let qimp = quote(_.allocator, files.import_name)?;
        defer qimp.deinit();
        _.written.append('[')?;
        _.written.appendSlice(qimp.items)?;
        _.written.append(']')?;
        return _.member(entry, files.import_name);
    }

    fn write_files(*_, expr_id: ExprId, files: *const ImportMetaGlobFiles)! {
        let props = std.array_list.Managed(PropEntry).init(_.allocator);
        defer props.deinit();
        _.written.appendSlice("({")?;
        for (entry of files.entries) {
            if (props.items.len > 0) _.written.append(',')?;
            let qkey = quote(_.allocator, entry.key)?;
            defer qkey.deinit();
            _.written.append(' ')?;
            _.written.appendSlice(qkey.items)?;
            _.written.appendSlice(": ")?;
            let val: ExprId = EXPR_NONE;
            if (files.only_keys) {
                _.written.append('0')?;
                val = _.expression(ExprKind{ Number: 0.0 })?;
            } else if (files.eager) {
                val = _.eager_entry(files, entry.path)?;
            } else {
                val = _.lazy_entry(files, entry.path)?;
            }
            props.append(PropEntry{ key: _.atoms.intern(entry.key)?, name_kind: .StringLiteral, value: val })?;
        }
        _.written.appendSlice(" })")?;
        _.finish_text(_.pos, _.end)?;
        const kind = if (_.file.is_js()) _.object_kind(props.items)? else _.as_any(_.object(props.items)?);
        _.file.exprs.items[expr_id].kind = kind;
    }

    fn throwing_function(*_, message: []const u8): ExprId! {
        _.written.append('(')?;
        const start_in_text = _.written.items.len;
        let qmsg = quote(_.allocator, message)?;
        defer qmsg.deinit();
        _.written.appendSlice("() => { throw new TypeError(")?;
        _.written.appendSlice(qmsg.items)?;
        _.written.appendSlice("); }")?;
        const te_id = _.expression(ExprKind{ Ident: _.atoms.intern("TypeError")? })?;
        const msg_e = _.text(message)?;
        const single_a: [1]ExprId = [msg_e];
        const err_e = _.expression(ExprKind{ New: _.call(te_id, single_a[0..])? })?;
        const st = _.file.stmt(StmtKind{ Throw: err_e }, _.pos)?;
        const single_s: [1]StmtId = [st];
        const func = _.arrow(Span{}, FnBody{ Block: _.file.list(single_s[0..])? }, start_in_text)?;
        _.written.append(')')?;
        return _.untyped(func);
    }

    fn write_throw(*_, call_ref: *const WrittenCall, message: []const u8)! {
        const callee = _.throwing_function(message)?;
        _.finish_text(_.pos, call_ref.end_of_callee)?;
        _.file.calls.items[call_ref.call].callee = callee;
        _.file.calls.items[call_ref.call].type_args = ListAt{};
    }

    fn write_definition(*_): StmtId! {
        _.pos = POSITION;
        _.end = POSITION;
        const obj = _.untyped(_.expression(ExprKind{ ImportMeta: {} })?)?;
        const target = _.member(obj, "glob")?;
        const val = _.throwing_function(NOT_CALLED_DIRECTLY)?;
        const eof = @as(u32, @intCast(_.file.text.len));
        _.finish_text(eof, eof)?;
        const assign = _.expression(ExprKind{ Assign: .{ .target = target, .value = val } })?;
        return _.file.stmt(StmtKind{ Expr: assign }, POSITION);
    }
}

pub fn write_module_of_eager_entry(allocator: std.mem.Allocator, import_type: []const u8, path: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let qpath = quote(allocator, path)?;
    defer qpath.deinit();
    out.appendSlice("export * as ")?;
    out.appendSlice(EXPORT_OF_EAGER_ENTRY)?;
    out.appendSlice(" from ")?;
    out.appendSlice(qpath.items)?;
    if (import_type.len > 0) {
        let qtype = quote(allocator, import_type)?;
        defer qtype.deinit();
        out.appendSlice(" with { type: ")?;
        out.appendSlice(qtype.items)?;
        out.appendSlice(" }")?;
    }
    out.appendSlice(";\n")?;
    return out;
}

pub fn expand_calls(
    allocator: std.mem.Allocator,
    file: *FileBuilder,
    atoms: *Interner,
    expanded: []const ExpandedImportMetaGlob,
    source_kind: SourceKind,
    is_plugin_module: bool,
    takes_import_statements: bool,
    runs_tests: bool,
): TreeChange! {
    if ((file.rare_syntax & RARE_IMPORT_META) == 0 || source_kind != .Program) return .Unchanged;
    let calls = find_calls(allocator, file, atoms.intern("glob")?)?;
    defer calls.deinit();
    if (calls.items.len == 0) return .Unchanged;
    let any_found = false;
    for (c of calls.items) {
        for (ex of expanded) {
            if (ex.start >= 0 && @as(u32, @intCast(ex.start)) == c.start) { any_found = true; break; }
        }
        if (any_found) break;
    }
    if (!any_found) return .Unchanged;
    const format: ModuleFormat = if (takes_import_statements) .Esm else .CommonJs;
    let writer = GlobWriter.init(allocator, file, atoms, format);
    defer writer.~init();
    let is_expanded = false;
    for (c of calls.items) {
        let matched_idx: usize? = null;
        let ei: usize = 0;
        while (ei < expanded.len) : (ei += 1) {
            if (expanded[ei].start >= 0 && @as(u32, @intCast(expanded[ei].start)) == c.start) { matched_idx = ei; break; }
        }
        if (mi := matched_idx) {
            const w = writer.file.exprs.items[c.expression];
            writer.pos = w.pos;
            writer.end = w.end;
            switch (expanded[mi].result) {
                .Ok files => {
                    if (format == .CommonJs && (runs_tests || is_plugin_module) && files.eager && !files.only_keys && files.entries.len > 0) {
                        writer.write_throw(&c, EAGER_IN_COMMON_JS)?;
                    } else {
                        is_expanded = true;
                        writer.write_files(c.expression, &files)?;
                    }
                },
                .Err invalid => writer.write_throw(&c, invalid.message)?,
            }
        }
    }
    if (runs_tests && is_expanded) {
        const def_stmt = writer.write_definition()?;
        writer.head.insert(0, def_stmt)?;
    }
    let body = std.array_list.Managed(StmtId).init(allocator);
    defer body.deinit();
    body.appendSlice(file.ids(file.body))?;
    let prologue_len: usize = 0;
    let bi = body.items.len;
    while (bi > 0) {
        bi -= 1;
        const is_dir = switch (file.stmts.items[body.items[bi]].kind) { .Directive => true, else => false };
        if (is_dir) { prologue_len = bi + 1; break; }
    }
    let combined = std.array_list.Managed(StmtId).init(allocator);
    defer combined.deinit();
    combined.appendSlice(body.items[0..prologue_len])?;
    combined.appendSlice(writer.head.items)?;
    combined.appendSlice(body.items[prologue_len..])?;
    file.body = file.list(combined.items)?;
    return .Changed;
}
