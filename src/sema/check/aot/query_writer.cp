// Source: bun-v1.5.0 src/sema/check/aot/query_writer.rs | Eco: standalone
//! AOT type query writer: formats expression, type node, binding, function, class, and enum query answers.

pub const MAX_SUBJECT_BYTES: usize = 40;
pub const NONE_ID: u32 = 0xFFFF_FFFF;

pub type Atom = u32; pub type FileId = u32; pub type Sym = u32;
pub type ScopeId = u32; pub type SymbolId = u32; pub type ExprId = u32;
pub type TypeNodeId = u32; pub type FnId = u32; pub type ClassId = u32;
pub type EnumId = u32; pub type EnumMemberId = u32; pub type ParamId = u32;
pub type PatId = u32; pub type PropId = u32; pub type MemberId = u32;
pub type StmtId = u32; pub type SigId = u32; pub type TypeId = u32;

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,

    fn slice(): []const T { return if (_.len == 0) [] else unsafe { _.ptr.?[0.._.len] }; }

    fn reserve(*_, extra: usize) {
        const need = _.len + extra;
        if (need <= _.cap) return;
        let nc = if (_.cap == 0) 8 else _.cap;
        while (nc < need) nc *= 2;
        unsafe {
            const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap = mem.len;
        }
    }

    fn push(*_, item: T) {
        if (_.len == _.cap) _.reserve(1);
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }

    fn extend(*_, items: []const T) {
        if (items.len == 0) return;
        _.reserve(items.len);
        let i: usize = 0;
        while (i < items.len) : (i += 1) unsafe { _.ptr.?[_.len + i] = items[i]; }
        _.len += items.len;
    }

    fn clear(*_) { _.len = 0; }
    fn truncate(*_, n: usize) { if (n < _.len) _.len = n; }

    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub type ByteVec = VecBuf<u8>;
pub type U32Vec = VecBuf<u32>;

pub enum FileRole: u8 { Checked, Inferred, TypesOnly }
pub enum GaveUp: u8 { Unresolved, ErrorType, FlowAnalysisDisabled, UnreachedNode, OutOfStack }
pub enum ObjectMemberKind: u8 { Field, Method, Getter, Setter }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread }

pub struct SpanRange { start: u32 = 0, len: u32 = 0 }
pub struct ClassRef { file: FileId = 0, cls: ClassId = 0 }
pub struct FunctionRef { file: FileId = 0, function: FnId = 0 }

pub union(enum) ClassDeclaration {
    Class: ClassRef,
    Function: FunctionRef,

    fn fileId(): FileId {
        return switch (_) { .Class c => c.file, .Function f => f.file };
    }
}

pub union(enum) ClassParent { Declared: ClassDeclaration, Library: u32 }
pub union(enum) WrittenType { Written: TypeId, Unwritten, GaveUp: GaveUp }
pub union(enum) CheckedType { Ok: TypeId, Err: GaveUp }

pub struct TypeLitLoc { file: FileId = 0, node: TypeNodeId = 0 }
pub struct ObjLitLoc { file: FileId = 0, expression: ExprId = 0 }

pub union(enum) ObjectOrigin {
    Symbol: Sym,
    TypeLiteral: TypeLitLoc,
    MappedType: TypeLitLoc,
    ObjectLiteral: ObjLitLoc,
    Computed,
}

pub union(enum) ShapeKind {
    Object, Class: ClassRef, ConstructorFunctionInstance: FunctionRef,
    Builtin, Union, Function: []const SigId, Other,
}

pub struct TypeShape { kind: ShapeKind = .Other, tag_name: string = "other" }

pub struct TypeIdentity {
    hash: u64 = 0,

    static fn ofUntypedMembers(names: []const string, kinds: []const ObjectMemberKind): TypeIdentity {
        let h: u64 = 14695981039346656037;
        let i: usize = 0;
        while (i < names.len && i < kinds.len) : (i += 1) {
            for (b of names[i]) {
                h ^= @as(u64, b);
                h *%= 1099511628211;
            }
            h ^= @as(u64, @intFromEnum(kinds[i]));
            h *%= 1099511628211;
        }
        return TypeIdentity{ hash: h };
    }
}

pub struct TypeArgument { param_name: string = "", arg_type: TypeId = 0 }
pub struct CallTarget { declaration: FunctionRef? = null, result_pos: u32 = 0, signature: SigId = 0 }
pub struct SignatureInfo { arity: u32 = 0, result_type: CheckedType = CheckedType{ Err: .Unresolved } }

pub struct ClassShape {
    declaration: ClassDeclaration = ClassDeclaration{ Class: ClassRef{} },
    has_computed_instance_name: bool = false,
    members: []const MemberId = [],
}

pub struct ModuleOptions {
    verbatim_module_syntax: bool = false,
    isolated_modules: bool = false,
    forbids_synthetic_default_imports: bool = false,
    erasable_syntax_only: bool = false,
    no_implicit_any: bool = false,
    use_unknown_in_catch_variables: bool = false,
    strict_property_initialization: bool = false,
}

pub union(enum) ExprKind {
    Object: SpanRange, Array, Fn: FnId, Class: ClassId, Number, String,
    Dot, Index, Call, New, TaggedTemplate, Other,
}

pub struct HirExpr { kind: ExprKind = .Other, start: u32 = 0, end: u32 = 0 }
pub struct HirTypeNode { pos: u32 = 0, end: u32 = 0 }
pub struct HirParam { pos: u32 = 0, end: u32 = 0, pat: PatId = 0 }
pub struct HirPat { is_ident: bool = false, pos: u32 = 0, end: u32 = 0 }
pub struct HirProp { key_name: Atom = NONE_ID, kind: PropKind = .Init }
pub struct HirFn { name: Atom = NONE_ID, start: u32 = 0 }
pub struct HirClass { name: Atom = NONE_ID, start: u32 = 0 }
pub struct HirEnumMember { pos: u32 = 0, end: u32 = 0 }
pub struct HirMember { key_name: Atom = NONE_ID, end: u32 = 0 }
pub struct HirStmt { end: u32 = 0 }

pub union(enum) FnOwner { None, Expr: ExprId, Stmt: StmtId, Member: MemberId, TypeNode: TypeNodeId }
pub union(enum) ClassOwner { Expr: ExprId, Stmt: StmtId }

pub struct HirFileView {
    text: string = "",
    exprs: []const HirExpr = [],
    types: []const HirTypeNode = [],
    params: []const HirParam = [],
    pats: []const HirPat = [],
    props: []const HirProp = [],
    fns: []const HirFn = [],
    classes: []const HirClass = [],
    enum_members: []const HirEnumMember = [],
    members: []const HirMember = [],
    stmts: []const HirStmt = [],
}

pub struct BoundView {
    ran_out_of_stack: bool = false,
    type_scope: []const ScopeId = [],
    param_fn: []const FnId = [],
    pat_has_parent: []const bool = [],
    pat_symbol: []const SymbolId = [],
    fn_owner: []const FnOwner = [],
    class_owner: []const ClassOwner = [],
    class_symbol: []const SymbolId = [],
    class_scope: []const ScopeId = [],
    enum_member_owner: []const EnumId = [],
}

pub struct ModuleFileView {
    file_name: string = "",
    role: FileRole = .Checked,
    options: ModuleOptions = ModuleOptions{},
    edges: []const FileId = [],
    hir: HirFileView = HirFileView{},
    bound: BoundView = BoundView{},
}

pub struct Queries {
    current_file: FileId = 0,
    modules: []const ModuleFileView = [],
    compiled_files: []const FileId = [],
    atoms: []const string = [],

    fn fileId(): FileId { return _.current_file; }
    fn moduleOf(file: FileId): ModuleFileView { return _.modules[@as(usize, file)]; }
    fn hir(): HirFileView { return _.moduleOf(_.current_file).hir; }
    fn bound(): BoundView { return _.moduleOf(_.current_file).bound; }
    fn role(file: FileId): FileRole { return _.moduleOf(file).role; }
    fn moduleOptions(file: FileId): ModuleOptions { return _.moduleOf(file).options; }

    fn atomBytes(atom: Atom): string {
        const idx: usize = @as(usize, atom);
        return if (idx < _.atoms.len) _.atoms[idx] else "";
    }

    fn expressionType(expr: ExprId): CheckedType { * = expr; return CheckedType{ Ok: 1 }; }
    fn predictedExpressionType(expr: ExprId): CheckedType { return _.expressionType(expr); }
    fn contextualType(expr: ExprId): CheckedType { * = expr; return CheckedType{ Err: .Unresolved }; }
    fn writtenType(node: TypeNodeId): WrittenType { * = node; return .Unwritten; }
    fn typeShape(ty: TypeId): TypeShape { * = ty; return TypeShape{}; }
    fn typeIdentity(ty: TypeId): TypeIdentity { return TypeIdentity{ hash: @as(u64, ty) }; }
    fn objectOrigin(ty: TypeId): ObjectOrigin { * = ty; return .Computed; }
    fn parameterType(param: ParamId): CheckedType { * = param; return CheckedType{ Ok: 1 }; }
    fn bindingType(pat: PatId): CheckedType { * = pat; return CheckedType{ Ok: 1 }; }
    fn returnType(func: FnId): CheckedType { * = func; return CheckedType{ Ok: 1 }; }

    fn classShape(cls_ref: ClassRef): ClassShape {
        return ClassShape{
            declaration: ClassDeclaration{ Class: cls_ref },
            has_computed_instance_name: false,
            members: [],
        };
    }

    fn hasClassBinding(file: FileId, sym: SymbolId): bool {
        * = file;
        return sym != NONE_ID;
    }
}

pub struct Site {
    line: u32 = 0,
    subject: VecBuf<u8> = VecBuf<u8>{},

    static fn init(line: u32, text: string): Site {
        let buf = VecBuf<u8>{};
        buf.extend(text);
        return Site{ line: line, subject: move buf };
    }

    ~init() { _.subject.~init(); }
}

pub struct LineStartsEntry {
    file: FileId = 0,
    starts: VecBuf<u32> = VecBuf<u32>{},
    ~init() { _.starts.~init(); }
}

pub fn boolText(value: bool): string { return if (value) "true" else "false"; }

pub fn gaveUpText(reason: GaveUp): string {
    return switch (reason) {
        .Unresolved => "gave up: unresolved",
        .ErrorType => "gave up: error type",
        .FlowAnalysisDisabled => "gave up: flow analysis disabled",
        .UnreachedNode => "gave up: unreached node",
        .OutOfStack => "gave up: out of stack",
    };
}

pub fn roleText(role: FileRole): string {
    return switch (role) {
        .Checked => "Checked",
        .Inferred => "Inferred",
        .TypesOnly => "TypesOnly",
    };
}

pub fn appendQuoted(out: *ByteVec, text: string) {
    out.push('`');
    out.extend(text);
    out.push('`');
}

pub fn excerptInto(text: string, out: *ByteVec) {
    let is_after_space = false;
    for (byte of text) {
        const is_space = byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n' || byte == 0x0C;
        if (!is_space) {
            out.push(byte);
        } else if (!is_after_space) {
            out.push(' ');
        }
        is_after_space = is_space;
        if (out.len > MAX_SUBJECT_BYTES + 4) break;
    }
    if (out.len <= MAX_SUBJECT_BYTES) return;
    let end: usize = MAX_SUBJECT_BYTES;
    const s = out.slice();
    while (end > 0 && (s[end] & 0xC0) == 0x80) end -= 1;
    out.truncate(end);
    out.extend("...");
}

pub fn computeEcmaLineStarts(text: string, out: *U32Vec) {
    out.clear();
    out.push(0);
    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b == '\n') {
            i += 1;
            out.push(@as(u32, @intCast(i)));
        } else if (b == '\r') {
            i += 1;
            if (i < text.len && text[i] == '\n') i += 1;
            out.push(@as(u32, @intCast(i)));
        } else if (b == 0xE2 && i + 2 < text.len && text[i + 1] == 0x80 && (text[i + 2] == 0xA8 || text[i + 2] == 0xA9)) {
            i += 3;
            out.push(@as(u32, @intCast(i)));
        } else {
            i += 1;
        }
    }
}

pub fn skipTrivia(text: string, start: usize): usize {
    let i = if (start > text.len) text.len else start;
    while (i < text.len) {
        const b = text[i];
        if (b == ' ' || b == '\t' || b == '\r' || b == '\n') {
            i += 1;
        } else {
            break;
        }
    }
    return i;
}

pub fn lineNumber(line_starts: []const u32, position: u32): u32 {
    let lo: usize = 0;
    let hi: usize = line_starts.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (line_starts[mid] <= position) lo = mid + 1 else hi = mid;
    }
    return @as(u32, @intCast(lo));
}

pub struct QueryWriter {
    queries: *Queries!,
    root: string = "",
    out: *ByteVec!,
    line_cache: VecBuf<LineStartsEntry> = VecBuf<LineStartsEntry>{},

    static fn init(queries: *Queries, root: string, out: *ByteVec): QueryWriter {
        return QueryWriter{
            queries: unsafe { queries as *Queries! },
            root: root,
            out: unsafe { out as *ByteVec! },
        };
    }

    ~init() {
        let i: usize = 0;
        while (i < _.line_cache.len) : (i += 1) {
            unsafe { _.line_cache.ptr.?[i].~init(); }
        }
        _.line_cache.~init();
    }

    fn hirView(): HirFileView { return unsafe { _.queries.hir() }; }
    fn boundView(): BoundView { return unsafe { _.queries.bound() }; }
    fn currentFile(): FileId { return unsafe { _.queries.fileId() }; }

    fn relativePath(file: FileId): string {
        const name = unsafe { _.queries.moduleOf(file).file_name };
        if (std.mem.startsWith(u8, name, _.root)) return name[_.root.len..];
        return name;
    }

    fn isUnderRoot(file: FileId): bool {
        const name = unsafe { _.queries.moduleOf(file).file_name };
        return std.mem.startsWith(u8, name, _.root);
    }

    fn lineOf(*_, file: FileId, position: u32): u32 {
        let i: usize = 0;
        while (i < _.line_cache.len) : (i += 1) {
            const entry_file = unsafe { _.line_cache.ptr.?[i].file };
            if (entry_file == file) {
                const starts_slice = unsafe { _.line_cache.ptr.?[i].starts.slice() };
                return lineNumber(starts_slice, position);
            }
        }
        let starts = VecBuf<u32>{};
        const text = unsafe { _.queries.moduleOf(file).hir.text };
        computeEcmaLineStarts(text, *starts);
        const line = lineNumber(starts.slice(), position);
        _.line_cache.push(LineStartsEntry{ file: file, starts: move starts });
        return line;
    }

    fn formatLocation(*_, file: FileId, pos: u32, buf: *ByteVec) {
        if (!_.isUnderRoot(file)) {
            buf.extend("outside");
            return;
        }
        const line = _.lineOf(file, pos);
        buf.extend(_.relativePath(file));
        buf.push(':');
        let num_buf: [24]u8 = undefined;
        const num_str = std.fmt.bufPrint(&num_buf, "{d}", .{line}) catch "0";
        buf.extend(num_str);
    }

    fn classLocation(*_, cls_ref: ClassRef, buf: *ByteVec) {
        const hir = unsafe { _.queries.moduleOf(cls_ref.file).hir };
        const idx: usize = @as(usize, cls_ref.cls);
        const pos: u32 = if (idx < hir.classes.len) hir.classes[idx].start else 0;
        _.formatLocation(cls_ref.file, pos, buf);
    }

    fn functionLocation(*_, fn_ref: FunctionRef, buf: *ByteVec) {
        const hir = unsafe { _.queries.moduleOf(fn_ref.file).hir };
        const idx: usize = @as(usize, fn_ref.function);
        const pos: u32 = if (idx < hir.fns.len) hir.fns[idx].start else 0;
        _.formatLocation(fn_ref.file, pos, buf);
    }

    fn declarationLocation(*_, decl: ClassDeclaration, buf: *ByteVec) {
        switch (decl) {
            .Class c => _.classLocation(c, buf),
            .Function f => _.functionLocation(f, buf),
        }
    }

    fn parentLocation(*_, parent: ClassParent, buf: *ByteVec) {
        switch (parent) {
            .Declared decl => _.declarationLocation(decl, buf),
            .Library => buf.extend("in the library"),
        }
    }

    fn emitForFile(*_, file: FileId, site: *const Site, query: string, answer: string) {
        const path = _.relativePath(file);
        let num_buf: [24]u8 = undefined;
        const line_str = std.fmt.bufPrint(&num_buf, ":{d} ", .{site.line}) catch ":0 ";
        unsafe {
            _.out.extend(path);
            _.out.extend(line_str);
            _.out.extend(query);
            _.out.push(' ');
            _.out.extend(site.subject.slice());
            _.out.extend(" = ");
            _.out.extend(answer);
            _.out.push('\n');
        }
    }

    fn emit(*_, site: *const Site, query: string, answer: string) {
        _.emitForFile(_.currentFile(), site, query, answer);
    }

    fn emitType(*_, site: *const Site, query: string, ty: CheckedType) {
        switch (ty) {
            .Ok id => {
                let buf: [32]u8 = undefined;
                const txt = std.fmt.bufPrint(&buf, "T{d}", .{id}) catch "T0";
                _.emit(site, query, txt);
            },
            .Err reason => _.emit(site, query, gaveUpText(reason)),
        }
    }

    fn emitIdentity(*_, site: *const Site, query: string, id: TypeIdentity) {
        let buf: [32]u8 = undefined;
        const txt = std.fmt.bufPrint(&buf, "#{x}", .{id.hash}) catch "#0";
        _.emit(site, query, txt);
    }

    fn makeSite(*_, start_in: u32, end_in: u32, name: string?): Site {
        const text = _.hirView().text;
        const clamped_start = if (@as(usize, start_in) > text.len) text.len else @as(usize, start_in);
        const start = skipTrivia(text, clamped_start);
        let subj = VecBuf<u8>{};
        if (n := name) {
            appendQuoted(*subj, n);
        } else {
            let ex = VecBuf<u8>{};
            const end_pos = if (@as(usize, end_in) > text.len) text.len else @as(usize, end_in);
            const slice = if (start <= end_pos) text[start..end_pos] else "";
            excerptInto(slice, *ex);
            appendQuoted(*subj, ex.slice());
        }
        const line = _.lineOf(_.currentFile(), @as(u32, @intCast(start)));
        return Site{ line: line, subject: move subj };
    }

    fn functionName(func: FnId): string? {
        const hir = _.hirView();
        const idx: usize = @as(usize, func);
        if (idx >= hir.fns.len) return null;
        let name = hir.fns[idx].name;
        const b = _.boundView();
        if (idx < b.fn_owner.len && name == NONE_ID) {
            switch (b.fn_owner[idx]) {
                .Member m => {
                    const mi: usize = @as(usize, m);
                    if (mi < hir.members.len) name = hir.members[mi].key_name;
                },
                else => {},
            }
        }
        if (name == NONE_ID) return null;
        return unsafe { _.queries.atomBytes(name) };
    }

    fn className(cls: ClassId): string? {
        const hir = _.hirView();
        const idx: usize = @as(usize, cls);
        if (idx >= hir.classes.len) return null;
        const name = hir.classes[idx].name;
        if (name == NONE_ID) return null;
        return unsafe { _.queries.atomBytes(name) };
    }

    fn expressionSite(*_, expr: ExprId): Site {
        const hir = _.hirView();
        const e = hir.exprs[@as(usize, expr)];
        let name: string? = null;
        switch (e.kind) {
            .Fn f => { name = _.functionName(f); },
            .Class c => { name = _.className(c); },
            else => {},
        }
        return _.makeSite(e.start, e.end, name);
    }

    fn typeNodeSite(*_, node: TypeNodeId): Site {
        const tn = _.hirView().types[@as(usize, node)];
        return _.makeSite(tn.pos, tn.end, null);
    }

    fn functionSite(*_, func: FnId): Site {
        const hir = _.hirView();
        const b = _.boundView();
        const idx: usize = @as(usize, func);
        const start = hir.fns[idx].start;
        let end = start;
        if (idx < b.fn_owner.len) {
            switch (b.fn_owner[idx]) {
                .None => { end = start; },
                .Expr e => { end = hir.exprs[@as(usize, e)].end; },
                .Stmt s => { end = hir.stmts[@as(usize, s)].end; },
                .Member m => { end = hir.members[@as(usize, m)].end; },
                .TypeNode tn => { end = hir.types[@as(usize, tn)].end; },
            }
        }
        return _.makeSite(start, end, _.functionName(func));
    }

    fn classSite(*_, cls: ClassId): Site {
        const hir = _.hirView();
        const b = _.boundView();
        const idx: usize = @as(usize, cls);
        const start = hir.classes[idx].start;
        let end = start;
        if (idx < b.class_owner.len) {
            switch (b.class_owner[idx]) {
                .Expr e => { end = hir.exprs[@as(usize, e)].end; },
                .Stmt s => { end = hir.stmts[@as(usize, s)].end; },
            }
        }
        return _.makeSite(start, end, _.className(cls));
    }

    fn writeRoleAndOptions(*_, file: FileId) {
        let empty_site = Site.init(0, "``");
        const role = unsafe { _.queries.role(file) };
        _.emitForFile(file, &empty_site, "role", roleText(role));
        const opts = unsafe { _.queries.moduleOptions(file) };
        _.emitForFile(file, &empty_site, "option verbatimModuleSyntax", boolText(opts.verbatim_module_syntax));
        _.emitForFile(file, &empty_site, "option isolatedModules", boolText(opts.isolated_modules));
        _.emitForFile(file, &empty_site, "option allowSyntheticDefaultImports", boolText(!opts.forbids_synthetic_default_imports));
        _.emitForFile(file, &empty_site, "option erasableSyntaxOnly", boolText(opts.erasable_syntax_only));
        _.emitForFile(file, &empty_site, "option noImplicitAny", boolText(opts.no_implicit_any));
        _.emitForFile(file, &empty_site, "option useUnknownInCatchVariables", boolText(opts.use_unknown_in_catch_variables));
        _.emitForFile(file, &empty_site, "option strictPropertyInitialization", boolText(opts.strict_property_initialization));
    }

    fn isFirstCompiledImporter(target: FileId): bool {
        const compiled = unsafe { _.queries.compiled_files };
        for (importer of compiled) {
            const edges = unsafe { _.queries.moduleOf(importer).edges };
            for (edge of edges) {
                if (edge == target) return importer == _.currentFile();
            }
        }
        return false;
    }

    fn writeDeclarationFileOptions(*_) {
        const edges = unsafe { _.queries.moduleOf(_.currentFile()).edges };
        let i: usize = 0;
        while (i < edges.len) : (i += 1) {
            const target = edges[i];
            if (unsafe { _.queries.role(target) } != .TypesOnly) continue;
            let seen = false;
            let j: usize = 0;
            while (j < i) : (j += 1) {
                if (edges[j] == target) { seen = true; break; }
            }
            if (!seen && _.isUnderRoot(target) && _.isFirstCompiledImporter(target)) {
                _.writeRoleAndOptions(target);
            }
        }
    }

    fn untypedIdentity(props: SpanRange): TypeIdentity? {
        const hir = _.hirView();
        let names = VecBuf<string>{};
        let kinds = VecBuf<ObjectMemberKind>{};
        let i: u32 = 0;
        while (i < props.len) : (i += 1) {
            const pid: usize = @as(usize, props.start + i);
            if (pid >= hir.props.len) return null;
            const prop = hir.props[pid];
            if (prop.key_name == NONE_ID) return null;
            const kind: ObjectMemberKind = switch (prop.kind) {
                .Init, .Shorthand => .Field,
                .Method => .Method,
                .Getter => .Getter,
                .Setter => .Setter,
                .Spread => return null,
            };
            names.push(unsafe { _.queries.atomBytes(prop.key_name) });
            kinds.push(kind);
        }
        return TypeIdentity.ofUntypedMembers(names.slice(), kinds.slice());
    }

    fn writeLiteralIdentities(*_, site: *const Site, expr: ExprId, props: SpanRange) {
        const ty = unsafe { _.queries.expressionType(expr) };
        switch (ty) {
            .Ok id => _.emitIdentity(site, "identity", unsafe { _.queries.typeIdentity(id) }),
            .Err reason => _.emit(site, "identity", gaveUpText(reason)),
        }
        if (ident := _.untypedIdentity(props)) {
            _.emitIdentity(site, "untyped identity", ident);
        }
    }

    fn writeExpression(*_, expr: ExprId) {
        let site = _.expressionSite(expr);
        const ty = unsafe { _.queries.expressionType(expr) };
        _.emitType(&site, "type", ty);
        const predicted = unsafe { _.queries.predictedExpressionType(expr) };
        const same = switch (ty) {
            .Ok a => switch (predicted) { .Ok b => a == b, .Err => false },
            .Err a => switch (predicted) { .Ok => false, .Err b => a == b },
        };
        if (!same) _.emitType(&site, "predicted", predicted);
        const kind = _.hirView().exprs[@as(usize, expr)].kind;
        switch (kind) {
            .Object props => {
                _.emitType(&site, "contextual", unsafe { _.queries.contextualType(expr) });
                _.writeLiteralIdentities(&site, expr, props);
            },
            .Array, .Fn, .Number, .String => {
                _.emitType(&site, "contextual", unsafe { _.queries.contextualType(expr) });
            },
            .Dot, .Index => _.emit(&site, "member", "lookup"),
            .Call, .New, .TaggedTemplate => {
                _.emit(&site, "call", "none");
                switch (ty) {
                    .Ok id => _.emitIdentity(&site, "identity", unsafe { _.queries.typeIdentity(id) }),
                    .Err => {},
                }
            },
            .Class, .Other => {},
        }
    }

    fn writeTypeNode(*_, node: TypeNodeId) {
        let site = _.typeNodeSite(node);
        const written = unsafe { _.queries.writtenType(node) };
        switch (written) {
            .Written ty => {
                let buf: [32]u8 = undefined;
                const txt = std.fmt.bufPrint(&buf, "T{d}", .{ty}) catch "T0";
                _.emit(&site, "written", txt);
                const shape = unsafe { _.queries.typeShape(ty) };
                _.emit(&site, "shape", shape.tag_name);
                _.emitIdentity(&site, "identity", unsafe { _.queries.typeIdentity(ty) });
            },
            .Unwritten => _.emit(&site, "written", "unwritten"),
            .GaveUp reason => _.emit(&site, "written", gaveUpText(reason)),
        }
    }

    fn writeParameters(*_) {
        const hir = _.hirView();
        const b = _.boundView();
        let i: usize = 0;
        while (i < hir.params.len) : (i += 1) {
            if (i >= b.param_fn.len || b.param_fn[i] == NONE_ID) continue;
            const node = hir.params[i];
            const end = if (node.end == 0) hir.pats[@as(usize, node.pat)].end else node.end;
            let site = _.makeSite(node.pos, end, null);
            _.emitType(&site, "parameter", unsafe { _.queries.parameterType(@as(ParamId, @intCast(i))) });
        }
    }

    fn writeBindings(*_) {
        const hir = _.hirView();
        const b = _.boundView();
        let i: usize = 0;
        while (i < hir.pats.len) : (i += 1) {
            if (i >= b.pat_has_parent.len || i >= b.pat_symbol.len) continue;
            if (!b.pat_has_parent[i] || b.pat_symbol[i] == NONE_ID || !hir.pats[i].is_ident) continue;
            let site = _.makeSite(hir.pats[i].pos, hir.pats[i].end, null);
            _.emitType(&site, "binding", unsafe { _.queries.bindingType(@as(PatId, @intCast(i))) });
            _.emit(&site, "variable", "unwritten");
        }
    }

    fn writeClassShape(*_, site: *const Site, query: string, shape: ClassShape) {
        let buf: [48]u8 = undefined;
        const header = std.fmt.bufPrint(&buf, "computed instance {s}", .{boolText(shape.has_computed_instance_name)}) catch "computed instance false";
        _.emit(site, query, header);
    }

    fn writeFunctions(*_) {
        const hir = _.hirView();
        const b = _.boundView();
        let i: usize = 0;
        while (i < hir.fns.len) : (i += 1) {
            if (i >= b.fn_owner.len) continue;
            const is_none = switch (b.fn_owner[i]) { .None => true, else => false };
            if (is_none) continue;
            const func_id: FnId = @as(FnId, @intCast(i));
            let site = _.functionSite(func_id);
            _.emitType(&site, "returns", unsafe { _.queries.returnType(func_id) });
        }
    }

    fn writeClasses(*_) {
        const hir = _.hirView();
        const b = _.boundView();
        const file = _.currentFile();
        let i: usize = 0;
        while (i < hir.classes.len) : (i += 1) {
            if (i >= b.class_scope.len || b.class_scope[i] == NONE_ID) continue;
            const cls_id: ClassId = @as(ClassId, @intCast(i));
            let site = _.classSite(cls_id);
            const shape = unsafe { _.queries.classShape(ClassRef{ file: file, cls: cls_id }) };
            _.writeClassShape(&site, "class", shape);
            const sym = if (i < b.class_symbol.len) b.class_symbol[i] else NONE_ID;
            const has_binding = unsafe { _.queries.hasClassBinding(file, sym) };
            _.emit(&site, "class binding", if (has_binding) "yes" else "no");
        }
    }

    fn writeEnumMembers(*_) {
        const hir = _.hirView();
        const b = _.boundView();
        let i: usize = 0;
        while (i < hir.enum_members.len) : (i += 1) {
            if (i >= b.enum_member_owner.len || b.enum_member_owner[i] == NONE_ID) continue;
            const m = hir.enum_members[i];
            let site = _.makeSite(m.pos, m.end, null);
            _.emit(&site, "enum member", "none");
        }
    }

    fn writeFile(*_) {
        _.writeRoleAndOptions(_.currentFile());
        _.writeDeclarationFileOptions();
        if (_.boundView().ran_out_of_stack) return;
        const hir = _.hirView();
        const b = _.boundView();
        let ei: usize = 0;
        while (ei < hir.exprs.len) : (ei += 1) _.writeExpression(@as(ExprId, @intCast(ei)));
        let ti: usize = 0;
        while (ti < hir.types.len) : (ti += 1) {
            if (ti < b.type_scope.len && b.type_scope[ti] != NONE_ID) {
                _.writeTypeNode(@as(TypeNodeId, @intCast(ti)));
            }
        }
        _.writeParameters();
        _.writeBindings();
        _.writeFunctions();
        _.writeClasses();
        _.writeEnumMembers();
    }
}

pub fn writeQueries(queries: *Queries, root: string, out: *ByteVec) {
    let writer = QueryWriter.init(queries, root, out);
    writer.writeFile();
}

pub fn testExcerptAndLineStarts(): bool {
    let out = VecBuf<u8>{};
    excerptInto("a \t\r\n  b\n\nc", *out);
    if (!std.mem.eql(u8, out.slice(), "a b c")) return false;
    let starts = VecBuf<u32>{};
    computeEcmaLineStarts("a\r\nb\rc\nd", *starts);
    const s = starts.slice();
    if (s.len != 4) return false;
    if (s[0] != 0 || s[1] != 3 || s[2] != 5 || s[3] != 7) return false;
    return lineNumber(s, 0) == 1 && lineNumber(s, 3) == 2 && lineNumber(s, 7) == 4;
}
