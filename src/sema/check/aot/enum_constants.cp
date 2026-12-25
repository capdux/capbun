// Source: bun-v1.5.0 src/sema/check/aot/enum_constants.rs | Eco: standalone
//! Evaluates compile-time enum constants and determines which enum accesses are known to the transpiler.

pub type Atom = u32;
pub type FileId = u32;
pub type ExprId = u32;
pub type EnumMemberId = u32;
pub type EnumId = u32;
pub type Node = u32;
pub type SymbolId = u32;

pub const NODE_NONE: Node = 0xFFFF_FFFF;
pub const SYM_NONE: SymbolId = 0xFFFF_FFFF;
pub const KNOWN_NAN: Atom = 1;
pub const KNOWN_INFINITY: Atom = 2;

pub const READS_OTHER_FILE_OR_VARIABLE: u8 = 1 << 0;
pub const RESTS_ON_INEXACT_POWER: u8 = 1 << 1;
pub const ALL_RUN_TIME_INPUTS: u8 = READS_OTHER_FILE_OR_VARIABLE | RESTS_ON_INEXACT_POWER;

pub const EXPR_FLAG_OPTIONAL_CHAIN_LINK: u32 = 1 << 0;
pub const SYM_FLAG_NAMESPACE: u32 = 1 << 0;
pub const SYM_FLAG_ALIAS: u32 = 1 << 1;
pub const SYM_FLAG_VALUE: u32 = 1 << 2;
pub const SYM_FLAG_ENUM_MEMBER: u32 = 1 << 3;
pub const SYM_FLAG_CONST_ENUM: u32 = 1 << 4;

pub enum BinOp: u8 { Pow, Other }
pub enum NodeKind: u8 { EnumDeclaration, Other }
pub enum EnumReach: u8 { OwnFile, ConstEnums }

pub union(enum) EnumValue { Number: u64, String: Atom }
pub union(enum) Decl { Enum: EnumId, Module: u32, EnumMember: EnumMemberId, Other: u32 }
pub union(enum) Binding { Symbol: SymbolId, Arguments: u32, CommonJs: u8, Free: void }
pub struct EnumConstant {
    value: EnumValue,
    reads_other_file_or_variable: bool = false,
    rests_on_inexact_power: bool = false,
    fn valueKnownToBuild(): EnumValue? { if (_.reads_other_file_or_variable || _.rests_on_inexact_power) return null; return _.value; }
}
pub struct Sym { file: FileId = 0, id: SymbolId = SYM_NONE, fn eql(o: Sym): bool { return _.file == o.file && _.id == o.id; } }

pub struct FileDecl { file: FileId = 0, decl: Decl = .Other(0) }
pub struct FileEnumMember { file: FileId = 0, member: EnumMemberId = 0 }
pub union(enum) MemberKey { Name: Atom, Other: void }
pub struct ExprMemberKey { object: ExprId = 0, key: MemberKey = .Other }
pub struct LinkTarget { object: ExprId = 0, name: Atom = 0 }
pub struct EvaluatedEnumValue { value: EnumValue? = null, run_time_inputs: u8 = 0 }
pub struct BoundSymbolInfo { name: Atom = 0, flags: u32 = 0, decls: []const Decl = [] }
pub struct PathMember { holder: Sym = Sym{}, member: Sym = Sym{}, is_path_declared_here: bool = false }

pub fn isExactPower(base: f64, exponent: f64): bool {
    if (!std.math.isFinite(base) || !std.math.isFinite(exponent)) return false;
    if (exponent < 0.0 || exponent != @trunc(exponent) || exponent > 53.0) return false;
    if (base != @trunc(base)) return false;
    const res = std.math.pow(f64, base, exponent);
    return std.math.isFinite(res) && @abs(res) <= 9007199254740991.0;
}

pub fn runTimeInputsOfOperator(op: BinOp?, left: EnumValue?, right: EnumValue?): u8 {
    if (op == null || op.? != .Pow) return 0;
    if (lv := left) {
        switch (lv) {
            .Number base => {
                if (rv := right) {
                    switch (rv) {
                        .Number exp => { if (isExactPower(@as(f64, @bitCast(base)), @as(f64, @bitCast(exp)))) return 0; return RESTS_ON_INEXACT_POWER; }
                        .String _ => return RESTS_ON_INEXACT_POWER,
                    }
                }
                return RESTS_ON_INEXACT_POWER;
            }
            .String _ => return RESTS_ON_INEXACT_POWER,
        }
    }
    return RESTS_ON_INEXACT_POWER;
}

pub struct HirView {
    ctx: *!? = null,
    has_enums: bool = false,
    nearest_holder_fn: (*const fn (*!?, Node) Node)? = null,
    parent_fn: (*const fn (*!?, Node) Node)? = null,
    expr_node_fn: (*const fn (*!?, ExprId) Node)? = null,
    decl_node_fn: (*const fn (*!?, Decl) Node)? = null,
    member_node_fn: (*const fn (*!?, EnumMemberId) Node)? = null,
    node_kind_fn: (*const fn (*!?, Node) NodeKind)? = null,
    member_key_fn: (*const fn (*!?, ExprId) ExprMemberKey?)? = null,
    expr_flags_fn: (*const fn (*!?, ExprId) u32)? = null,
    expr_pos_fn: (*const fn (*!?, ExprId) u32)? = null,
    member_pos_fn: (*const fn (*!?, EnumMemberId) u32)? = null,
    start_of_fn: (*const fn (*!?, ExprId) u32)? = null,
    is_in_known_eval_fn: (*const fn (*!?, u32) bool)? = null,
    is_written_in_brackets_fn: (*const fn (*!?, ExprId) bool)? = null,
    is_name_resolved_fn: (*const fn (*!?, ExprId, []const u8) bool)? = null,
    skip_type_assertions_fn: (*const fn (*!?, ExprId) ExprId)? = null,
    is_ambient_enum_fn: (*const fn (*!?, EnumId) bool)? = null,

    fn nearestHolder(node: Node): Node { if (f := _.nearest_holder_fn) return f(_.ctx, node); return NODE_NONE; }
    fn parent(node: Node): Node { if (f := _.parent_fn) return f(_.ctx, node); return NODE_NONE; }
    fn exprNode(id: ExprId): Node { if (f := _.expr_node_fn) return f(_.ctx, id); return NODE_NONE; }
    fn declNode(d: Decl): Node { if (f := _.decl_node_fn) return f(_.ctx, d); return NODE_NONE; }
    fn memberNode(m: EnumMemberId): Node { if (f := _.member_node_fn) return f(_.ctx, m); return NODE_NONE; }
    fn kind(node: Node): NodeKind { if (f := _.node_kind_fn) return f(_.ctx, node); return .Other; }
    fn memberKey(id: ExprId): ExprMemberKey? { if (f := _.member_key_fn) return f(_.ctx, id); return null; }
    fn exprFlags(id: ExprId): u32 { if (f := _.expr_flags_fn) return f(_.ctx, id); return 0; }
    fn exprPos(id: ExprId): u32 { if (f := _.expr_pos_fn) return f(_.ctx, id); return 0; }
    fn memberPos(m: EnumMemberId): u32 { if (f := _.member_pos_fn) return f(_.ctx, m); return 0; }
    fn startOf(id: ExprId): u32 { if (f := _.start_of_fn) return f(_.ctx, id); return 0; }
    fn isInKnownEval(pos: u32): bool { if (f := _.is_in_known_eval_fn) return f(_.ctx, pos); return false; }
    fn isWrittenInBrackets(id: ExprId): bool { if (f := _.is_written_in_brackets_fn) return f(_.ctx, id); return false; }
    fn isNameResolved(id: ExprId, bytes: []const u8): bool { if (f := _.is_name_resolved_fn) return f(_.ctx, id, bytes); return false; }
    fn skipTypeAssertions(id: ExprId): ExprId { if (f := _.skip_type_assertions_fn) return f(_.ctx, id); return id; }
    fn isAmbientEnum(id: EnumId): bool { if (f := _.is_ambient_enum_fn) return f(_.ctx, id); return false; }
}

pub struct BoundView {
    ctx: *!? = null,
    binding_fn: (*const fn (*!?, ExprId) Binding)? = null,
    symbol_info_fn: (*const fn (*!?, SymbolId) BoundSymbolInfo)? = null,
    symbol_of_expr_fn: (*const fn (*!?, ExprId) SymbolId)? = null,
    declared_symbol_fn: (*const fn (*!?, Decl) SymbolId)? = null,
    lookup_in_scope_fn: (*const fn (*!?, SymbolId, Atom) SymbolId?)? = null,
    last_made_member_fn: (*const fn (*!?, EnumMemberId) EnumMemberId?)? = null,
    has_runtime_value_fn: (*const fn (*!?, SymbolId) bool)? = null,
    enum_member_owner_fn: (*const fn (*!?, EnumMemberId) EnumId)? = null,

    fn binding(id: ExprId): Binding { if (f := _.binding_fn) return f(_.ctx, id); return .Free; }
    fn symbolInfo(id: SymbolId): BoundSymbolInfo { if (f := _.symbol_info_fn) return f(_.ctx, id); return BoundSymbolInfo{}; }
    fn symbolOfExpr(id: ExprId): SymbolId { if (f := _.symbol_of_expr_fn) return f(_.ctx, id); return SYM_NONE; }
    fn declaredSymbol(d: Decl): SymbolId { if (f := _.declared_symbol_fn) return f(_.ctx, d); return SYM_NONE; }
    fn lookupInScope(sym: SymbolId, name: Atom): SymbolId? { if (f := _.lookup_in_scope_fn) return f(_.ctx, sym, name); return null; }
    fn lastMadeMember(m: EnumMemberId): EnumMemberId? { if (f := _.last_made_member_fn) return f(_.ctx, m); return null; }
    fn hasRuntimeValue(sym: SymbolId): bool { if (f := _.has_runtime_value_fn) return f(_.ctx, sym); return false; }
    fn enumMemberOwner(m: EnumMemberId): EnumId { if (f := _.enum_member_owner_fn) return f(_.ctx, m); return 0; }
}

pub struct FilesView {
    ctx: *!? = null,
    hir_fn: (*const fn (*!?, FileId) HirView)? = null,
    bound_fn: (*const fn (*!?, FileId) BoundView)? = null,
    atom_bytes_fn: (*const fn (*!?, Atom) []const u8)? = null,
    flags_fn: (*const fn (*!?, Sym) u32)? = null,
    canonical_fn: (*const fn (*!?, Sym) Sym)? = null,
    resolve_alias_as_fn: (*const fn (*!?, Sym, u32) Sym?)? = null,
    namespace_member_fn: (*const fn (*!?, Sym, Atom) Sym?)? = null,
    decls_of_fn: (*const fn (*!?, Sym) []const FileDecl)? = null,
    is_compiled_fn: (*const fn (*!?, FileId) bool)? = null,
    sym_fn: (*const fn (*!?, FileId, SymbolId) Sym)? = null,
    global_fn: (*const fn (*!?, Atom, u32) Sym?)? = null,

    fn hir(file: FileId): HirView { if (f := _.hir_fn) return f(_.ctx, file); return HirView{}; }
    fn bound(file: FileId): BoundView { if (f := _.bound_fn) return f(_.ctx, file); return BoundView{}; }
    fn atomBytes(name: Atom): []const u8 { if (f := _.atom_bytes_fn) return f(_.ctx, name); return ""; }
    fn flags(s: Sym): u32 { if (f := _.flags_fn) return f(_.ctx, s); return 0; }
    fn canonical(s: Sym): Sym { if (f := _.canonical_fn) return f(_.ctx, s); return s; }
    fn resolveAliasAs(s: Sym, mask: u32): Sym? { if (f := _.resolve_alias_as_fn) return f(_.ctx, s, mask); return null; }
    fn namespaceMember(holder: Sym, name: Atom): Sym? { if (f := _.namespace_member_fn) return f(_.ctx, holder, name); return null; }
    fn declsOf(s: Sym): []const FileDecl { if (f := _.decls_of_fn) return f(_.ctx, s); let e: [0]FileDecl = undefined; return e[0..0]; }
    fn isCompiled(file: FileId): bool { if (f := _.is_compiled_fn) return f(_.ctx, file); return false; }
    fn sym(file: FileId, id: SymbolId): Sym { if (f := _.sym_fn) return f(_.ctx, file, id); return Sym{ file: file, id: id }; }
    fn global(name: Atom, mask: u32): Sym? { if (f := _.global_fn) return f(_.ctx, name, mask); return null; }
}

pub fn isDeclaredAround(hir: HirView, declarations: []const Decl, name: ExprId): bool {
    let holders: [64]Node = undefined;
    let count: usize = 0;
    let around = hir.nearestHolder(hir.exprNode(name));
    while (around != NODE_NONE && count < 64) {
        holders[count] = around;
        count += 1;
        around = hir.nearestHolder(around);
    }
    for (decl of declarations) {
        const p = hir.parent(hir.declNode(decl));
        let i: usize = 0;
        while (i < count) : (i += 1) {
            if (holders[i] == p) return true;
        }
    }
    return false;
}

pub fn findLinkFollowedByTranspiler(hir: HirView, link: ExprId, bytes_ctx: *!?, bytes_of: (*const fn (*!?, Atom) []const u8)?): LinkTarget? {
    if (mk := hir.memberKey(link)) return findLinkUnderKeyFollowedByTranspiler(hir, link, mk, bytes_ctx, bytes_of);
    return null;
}

fn findLinkUnderKeyFollowedByTranspiler(hir: HirView, link: ExprId, member_key: ExprMemberKey, bytes_ctx: *!?, bytes_of: (*const fn (*!?, Atom) []const u8)?): LinkTarget? {
    let name: Atom = 0;
    switch (member_key.key) { .Name n => { name = n; }, .Other => return null }
    const is_optional = (hir.exprFlags(link) & EXPR_FLAG_OPTIONAL_CHAIN_LINK) != 0;
    let bytes: []const u8 = "";
    if (f := bytes_of) bytes = f(bytes_ctx, name);
    const is_followed = !is_optional && !hir.isInKnownEval(hir.exprPos(link))
        && (!hir.isWrittenInBrackets(link) || hir.isNameResolved(link, bytes));
    if (!is_followed) return null;
    return LinkTarget{ object: member_key.object, name: name };
}

fn countHolders(hir: HirView, start: Node): usize {
    let node = start;
    let count: usize = 0;
    while (node != NODE_NONE) { node = hir.nearestHolder(node); count += 1; }
    return count;
}

pub fn isMemberVisitedBefore(hir: HirView, member: EnumMemberId, access: ExprId): bool {
    let toward_member = hir.memberNode(member);
    let toward_access = hir.exprNode(access);
    const above_member = countHolders(hir, toward_member);
    const above_access = countHolders(hir, toward_access);
    let i = above_access;
    while (i < above_member) : (i += 1) toward_member = hir.nearestHolder(toward_member);
    let j = above_member;
    while (j < above_access) : (j += 1) toward_access = hir.nearestHolder(toward_access);
    while (hir.nearestHolder(toward_member) != hir.nearestHolder(toward_access)) {
        toward_member = hir.nearestHolder(toward_member);
        toward_access = hir.nearestHolder(toward_access);
    }
    const m_enum = hir.kind(toward_member) == .EnumDeclaration;
    const a_enum = hir.kind(toward_access) == .EnumDeclaration;
    if (m_enum != a_enum) return m_enum;
    return hir.memberPos(member) < hir.startOf(access);
}

fn followMemberPath(files: FilesView, file: FileId, path: ExprId, resolve_ctx: *!?, resolve_first: (*const fn (*!?, ExprId) Sym?)?): PathMember? {
    const hir = files.hir(file);
    let names: [32]Atom = undefined;
    let count: usize = 0;
    let first = path;
    while (member_key := hir.memberKey(first)) {
        if (found := findLinkUnderKeyFollowedByTranspiler(hir, first, member_key, files.ctx, files.atom_bytes_fn)) {
            if (count < 32) { names[count] = found.name; count += 1; }
            first = hir.skipTypeAssertions(found.object);
        } else return null;
    }
    if (count == 0) return null;
    if (rf := resolve_first) { if (root := rf(resolve_ctx, first)) return followNamesBelow(files, file, first, root, names[0..count]); }
    return null;
}

fn followNamesBelow(files: FilesView, file: FileId, first: ExprId, root: Sym, names: []const Atom): PathMember? {
    const hir = files.hir(file);
    const bound = files.bound(file);
    let end = PathMember{ holder: root, member: root, is_path_declared_here: true };
    let idx = names.len;
    while (idx > 0) {
        idx -= 1;
        end.holder = end.member;
        if ((files.flags(end.holder) & SYM_FLAG_NAMESPACE) == 0) return null;
        if (link := findMemberListedUnderName(files, end.holder, names[idx])) {
            if ((files.flags(link) & SYM_FLAG_ALIAS) != 0) end.is_path_declared_here = false;
            if (resolved := files.resolveAliasAs(link, SYM_FLAG_VALUE)) { end.member = files.canonical(resolved); } else return null;
        } else return null;
    }
    switch (bound.binding(first)) {
        .Symbol sym_id => {
            const info = bound.symbolInfo(sym_id);
            end.is_path_declared_here = end.is_path_declared_here && (info.flags & SYM_FLAG_ALIAS) == 0 && isDeclaredAround(hir, info.decls, first);
        }
        .Arguments _ => { end.is_path_declared_here = false; }
        .CommonJs _ => { end.is_path_declared_here = false; }
        .Free => { end.is_path_declared_here = false; }
    }
    return end;
}

fn findMemberListedUnderName(files: FilesView, holder: Sym, name: Atom): Sym? {
    if (exported := files.namespaceMember(holder, name)) return exported;
    for (fd of files.declsOf(holder)) {
        let is_container = false;
        switch (fd.decl) { .Enum _ => { is_container = true; }, .Module _ => { is_container = true; }, .EnumMember _ => {}, .Other _ => {} }
        if (!is_container || !files.isCompiled(fd.file)) continue;
        const bound = files.bound(fd.file);
        const binding = bound.declaredSymbol(fd.decl);
        if (id := bound.lookupInScope(binding, bound.symbolInfo(binding).name)) {
            if (member := files.namespaceMember(Sym{ file: fd.file, id: id }, name)) {
                if ((files.flags(member) & SYM_FLAG_ENUM_MEMBER) != 0) return member;
            }
        }
    }
    return null;
}

fn findEnumMemberAtEnd(files: FilesView, file: FileId, end: PathMember, reach: EnumReach): FileEnumMember? {
    const is_const_enum_elsewhere = reach == .ConstEnums && (files.flags(end.holder) & SYM_FLAG_CONST_ENUM) != 0;
    if (!end.is_path_declared_here && !is_const_enum_elsewhere) return null;
    if ((files.flags(end.member) & SYM_FLAG_ENUM_MEMBER) == 0 || !hasCompiledValue(files, file, end.member, end.is_path_declared_here)) return null;
    for (fd of files.declsOf(end.member)) {
        switch (fd.decl) {
            .EnumMember m => { if (last := files.bound(fd.file).lastMadeMember(m)) return FileEnumMember{ file: fd.file, member: last }; }
            .Enum _ => {}, .Module _ => {}, .Other _ => {},
        }
    }
    return null;
}

fn hasCompiledValue(files: FilesView, user: FileId, symbol: Sym, is_declared_here: bool): bool {
    if (!files.isCompiled(user)) return false;
    for (fd of files.declsOf(symbol)) {
        const is_in_reach = if (is_declared_here) fd.file == user else files.isCompiled(fd.file);
        const bound = files.bound(fd.file);
        if (!is_in_reach || !bound.hasRuntimeValue(bound.declaredSymbol(fd.decl))) return false;
    }
    return true;
}

struct OwnEnumResolveCtx { files: FilesView, file: FileId }

fn resolveOwnEnumFirst(raw: *!?, first: ExprId): Sym? {
    const ctx_ptr: *const OwnEnumResolveCtx! = unsafe { @ptrCast(@alignCast(raw.?)) };
    const ctx = unsafe { ctx_ptr.* };
    const bound = ctx.files.bound(ctx.file);
    const sym_id = bound.symbolOfExpr(first);
    if (sym_id == SYM_NONE) return null;
    switch (bound.binding(first)) {
        .Symbol b => { if ((bound.symbolInfo(b).flags & SYM_FLAG_ALIAS) != 0) return null; }
        .Arguments _ => return null, .CommonJs _ => return null, .Free => return null,
    }
    if (named := ctx.files.resolveAliasAs(ctx.files.sym(ctx.file, sym_id), SYM_FLAG_VALUE)) return ctx.files.canonical(named);
    return null;
}

pub fn findMemberFollowedByTranspiler(files: FilesView, file: FileId, access: ExprId): EnumMemberId? {
    if (!files.hir(file).has_enums) return null;
    let rctx = OwnEnumResolveCtx{ files: files, file: file };
    const raw: *!? = unsafe { @ptrCast(&rctx) };
    if (end := followMemberPath(files, file, access, raw, resolveOwnEnumFirst)) {
        if (found := findEnumMemberAtEnd(files, file, end, .OwnFile)) {
            if (isMemberVisitedBefore(files.hir(file), found.member, access)) return found.member;
        }
    }
    return null;
}

struct CheckerResolveCtx { checker: CheckerView, file: FileId }
fn resolveCheckerFirst(raw: *!?, first: ExprId): Sym? {
    const ctx_ptr: *const CheckerResolveCtx! = unsafe { @ptrCast(@alignCast(raw.?)) };
    const ctx = unsafe { ctx_ptr.* };
    return ctx.checker.resolveEntityNameExpression(ctx.file, first, SYM_FLAG_VALUE);
}

pub struct CheckerView {
    ctx: *!? = null,
    files: FilesView = FilesView{},
    get_enum_member_value_fn: (*const fn (*!?, FileId, EnumMemberId) EvaluatedEnumValue)? = null,
    resolve_entity_name_expr_fn: (*const fn (*!?, FileId, ExprId, u32) Sym?)? = null,

    fn getEnumMemberValue(file: FileId, member: EnumMemberId): EvaluatedEnumValue { if (f := _.get_enum_member_value_fn) return f(_.ctx, file, member); return EvaluatedEnumValue{}; }
    fn resolveEntityNameExpression(file: FileId, entity: ExprId, mask: u32): Sym? { if (f := _.resolve_entity_name_expr_fn) return f(_.ctx, file, entity, mask); return null; }
    fn isLeftToRunTime(file: FileId, entity: ExprId): bool { return _.files.isCompiled(file) && !_.namesOneDeclaration(file, entity); }
    fn namesOneDeclaration(file: FileId, entity: ExprId): bool {
        if (symbol := _.resolveConstantEntity(file, entity)) return _.isGlobalNumber(symbol) || _.files.declsOf(symbol).len == 1;
        return false;
    }
    fn resolveConstantEntity(file: FileId, entity: ExprId): Sym? {
        const hir = _.files.hir(file);
        if (hir.memberKey(entity) == null) return _.resolveEntityNameExpression(file, entity, SYM_FLAG_VALUE);
        const named_opt = _.resolveMemberPath(file, entity);
        if (named_opt == null) return null;
        const named = named_opt.?;
        const bound = _.files.bound(file);
        const declarations = _.files.declsOf(named.member);
        let all_own = true;
        for (fd of declarations) {
            switch (fd.decl) {
                .EnumMember m => { if (fd.file != file || hir.isAmbientEnum(bound.enumMemberOwner(m))) { all_own = false; break; } }
                .Enum _ => {}, .Module _ => {}, .Other _ => {},
            }
        }
        if (named.member.file != file || !all_own) return named.member;
        if (!named.is_path_declared_here) return null;
        for (fd of declarations) {
            switch (fd.decl) {
                .EnumMember m => { if (fd.file == file && !isMemberVisitedBefore(hir, m, entity)) return null; }
                .Enum _ => {}, .Module _ => {}, .Other _ => {},
            }
        }
        return named.member;
    }
    fn resolveMemberPath(file: FileId, path: ExprId): PathMember? {
        let rctx = CheckerResolveCtx{ checker: _, file: file };
        const raw: *!? = unsafe { @ptrCast(&rctx) };
        return followMemberPath(_.files, file, path, raw, resolveCheckerFirst);
    }
    fn isGlobalNumber(symbol: Sym): bool {
        const globals: [2]Atom = [KNOWN_NAN, KNOWN_INFINITY];
        for (name of globals) {
            if (g := _.files.global(name, SYM_FLAG_VALUE)) { if (g.eql(symbol)) return true; }
        }
        return false;
    }
}

pub struct Queries {
    checker: CheckerView,
    file: FileId,

    fn computeEnumConstant(*_, file: FileId, member: EnumMemberId): EnumConstant? {
        const ev = _.checker.getEnumMemberValue(file, member);
        if (val := ev.value) {
            return EnumConstant{
                value: val,
                reads_other_file_or_variable: (ev.run_time_inputs & READS_OTHER_FILE_OR_VARIABLE) != 0,
                rests_on_inexact_power: (ev.run_time_inputs & RESTS_ON_INEXACT_POWER) != 0,
            };
        }
        return null;
    }
    fn restsOnInexactPower(*_, member: Sym): bool {
        for (fd of _.checker.files.declsOf(member)) {
            switch (fd.decl) {
                .EnumMember m => {
                    const ev = _.checker.getEnumMemberValue(fd.file, m);
                    if (ev.value == null || (ev.run_time_inputs & RESTS_ON_INEXACT_POWER) != 0) return true;
                }
                .Enum _ => return true, .Module _ => return true, .Other _ => return true,
            }
        }
        return false;
    }
    fn computeConstantEnumAccess(*_, access: ExprId): EnumValue? {
        if (found := _.findAccessedEnumMember(access, .ConstEnums)) {
            if (found.file == _.file && !isMemberVisitedBefore(_.checker.files.hir(_.file), found.member, access)) return null;
            if (c := _.computeEnumConstant(found.file, found.member)) return c.valueKnownToBuild();
        }
        return null;
    }
    fn computeAccessedEnumMember(access: ExprId): EnumMemberId? {
        if (found := _.findAccessedEnumMember(access, .OwnFile)) {
            if (isMemberVisitedBefore(_.checker.files.hir(_.file), found.member, access)) return found.member;
        }
        return null;
    }
    fn findAccessedEnumMember(access: ExprId, reach: EnumReach): FileEnumMember? {
        if (end := _.checker.resolveMemberPath(_.file, access)) {
            return findEnumMemberAtEnd(_.checker.files, _.file, end, reach);
        }
        return null;
    }
}
