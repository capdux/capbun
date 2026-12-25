// Source: bun-v1.5.0 src/sema/hir/runtime_syntax.rs | Eco: standalone
//! Runtime-relevant HIR syntax queries: keys, erasure, directives, strictness, constructors, and hoisting checks.

pub type ClassId = u32; pub type ExprId = u32; pub type FnId = u32; pub type MemberId = u32;
pub type ModifierId = u32; pub type ModuleId = u32; pub type ParamId = u32; pub type PatId = u32;
pub type PatPropId = u32; pub type PropId = u32; pub type StmtId = u32; pub type VarDeclId = u32;
pub type ImportId = u32; pub type ExportId = u32; pub type ImportEqualsId = u32; pub type CallId = u32;
pub type Atom = u32;

pub const ID_NONE: u32 = 0xFFFF_FFFF; pub const ATOM_USE_STRICT: Atom = 1;
pub const ATOM_USE_ASM: Atom = 2; pub const ATOM_PROTO: Atom = 3; pub const ATOM_LET: Atom = 4;
pub const FLAG_STATIC: u32 = 1 << 0; pub const FLAG_TYPE_ONLY: u32 = 1 << 1;
pub const FLAG_AMBIENT: u32 = 1 << 2; pub const FLAG_REPARSED: u32 = 1 << 3;
pub const FLAG_EXPORT: u32 = 1 << 4; pub const FLAG_ABSTRACT: u32 = 1 << 5;
pub const FLAG_ACCESSOR: u32 = 1 << 6; pub const FLAG_PARAMETER_PROPERTY: u32 = 1 << 7;
pub const EXPR_FLAG_PARENTHESIZED: u32 = 1 << 0; pub const EXPR_FLAG_TEMPLATE_LITERAL: u32 = 1 << 1;
pub const TRANSPILED_MARK: []const u8 = "// @bun";

pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub struct ByteRange { start: usize = 0, end: usize = 0 }
pub struct SuperCallResult { stmt: StmtId = ID_NONE, expr: ExprId = ID_NONE }
pub struct BigIntName { pos: u32 = 0, atom: Atom = 0 }

pub enum Strictness: u8 {
    Sloppy, ByModuleFormat, BySyntax,
    fn inModule(): Strictness { return if (_ == .BySyntax) .BySyntax else .ByModuleFormat; }
    fn asWritten(): Strictness { return if (_ == .BySyntax) .BySyntax else .Sloppy; }
}
pub enum ScriptContent: u8 { Code, CodeAndDeclarations }
pub union(enum) ModuleName { Ident: Atom, String: Atom }
pub enum NameKind: u8 { Identifier, StringLiteral, Other }
pub enum PropKind: u8 { Init, Other }
pub union(enum) PropKey {
    Name: Atom, Private: Atom, Computed: ExprId, Other,

    fn eql(other: PropKey): bool {
        return switch (_) {
            .Name a => switch (other) { .Name b => a == b, else => false },
            .Private a => switch (other) { .Private b => a == b, else => false },
            .Computed a => switch (other) { .Computed b => a == b, else => false },
            .Other => switch (other) { .Other => true, else => false },
        };
    }
}
pub enum MemberKind: u8 {
    Property, StaticBlock, Method, Getter, Setter, Constructor,
    CallSignature, ConstructSignature, IndexSignature,
}
pub enum FnKind: u8 { Decl, Expr, Method, Constructor, Other }
pub union(enum) FnBody { None, Expr: ExprId, Block: IdSpan }
pub enum PatKind: u8 { Ident, Other }
pub enum ModifierKind: u8 { Decorator, Other }
pub union(enum) ExprKind {
    String: Atom, Call: CallId, Super, Class: ClassId, Template: IdSpan, Fn: FnId,
    Number, True, False, Null, BigInt, ImportMeta, Other,
}
pub struct DirectiveStmt { expr: ExprId = ID_NONE, raw: Atom = 0 }
pub union(enum) StmtKind {
    Empty, Expr: ExprId, Directive: DirectiveStmt, Interface: u32, TypeAlias: u32,
    ExportAsNamespace: u32, Import: ImportId, ImportEquals: ImportEqualsId,
    ExportNamed: ExportId, ExportStar: bool, ExportDefault: ExprId, Var: IdSpan,
    Fn: FnId, Class: ClassId, Enum: u32, Module: ModuleId, Other,
}

pub struct StmtNode { kind: StmtKind = .Other, start: u32 = 0 }
pub struct ExprNode { kind: ExprKind = .Other, pos: u32 = 0, end: u32 = 0 }
pub struct PropNode { key: PropKey = .Other, pos: u32 = 0, name_kind: NameKind = .Other, kind: PropKind = .Other }
pub struct MemberNode {
    key: PropKey = .Other, name_pos: u32 = 0, kind: MemberKind = .Property, flags: u32 = 0,
    func: FnId = ID_NONE, modifiers: IdSpan = IdSpan{}, init: ExprId = ID_NONE,
}
pub struct PatPropNode { key: PropKey = .Other, key_pos: u32 = 0 }
pub struct FnNode {
    kind: FnKind = .Other, flags: u32 = 0, body: FnBody = .None,
    params: IdSpan = IdSpan{}, start: u32 = 0, strictness: Strictness = .Sloppy,
    fn hasBody(): bool { return switch (_.body) { .None => false, else => true }; }
}
pub struct ClassNode {
    flags: u32 = 0, extends_expr: ExprId = ID_NONE, modifiers: IdSpan = IdSpan{}, members: IdSpan = IdSpan{},
}
pub struct ModuleNode { body: IdSpan = IdSpan{}, is_erased: bool = false }
pub struct ParamNode { pat: PatId = ID_NONE, flags: u32 = 0, modifiers: IdSpan = IdSpan{} }
pub struct KnownEvaluation { start: u32 = 0, end: u32 = 0, in_global_scope: bool = false }

pub struct FileView {
    ctx: *!? = null, is_js: bool = false, has_module_syntax: bool = false,
    has_script_for_project: bool = false, legacy_decorators: bool = false,
    strictness: Strictness = .Sloppy, body: IdSpan = IdSpan{}, text: []const u8 = "",
    bigint_names: []const BigIntName = [], stmts: []const StmtNode = [], stmt_ids: []const StmtId = [],
    exprs: []const ExprNode = [], calls: []const ExprId = [], props: []const PropNode = [],
    members: []const MemberNode = [], pat_props: []const PatPropNode = [], var_flags: []const u32 = [],
    fns: []FnNode = [], classes: []const ClassNode = [], enum_flags: []const u32 = [],
    modules: []const ModuleNode = [], import_equals_flags: []const u32 = [], params: []const ParamNode = [],
    pats: []const PatKind = [], modifiers: []const ModifierKind = [], known_evaluations: []const KnownEvaluation = [],
    is_type_only_import_fn: *const fn (*!?, ImportId) bool, is_type_only_export_fn: *const fn (*!?, ExportId) bool,
    skip_type_assertions_fn: *const fn (*!?, ExprId) ExprId, expr_flags_fn: *const fn (*!?, ExprId) u32,
    is_nested_namespace_fn: *const fn (*!?, StmtId) bool,

    fn hasTypescriptSemantics(): bool { return !_.is_js; }

    fn runtimeKey(key: PropKey, name_pos: u32): PropKey {
        if (_.bigint_names.len == 0) return key;
        let lo: usize = 0;
        let hi = _.bigint_names.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const entry = _.bigint_names[mid];
            if (entry.pos == name_pos) return PropKey{ Name: entry.atom };
            if (entry.pos < name_pos) lo = mid + 1 else hi = mid;
        }
        return key;
    }

    fn runtimePropertyKey(p: PropId): PropKey {
        const node = _.props[@as(usize, @intCast(p))];
        return _.runtimeKey(node.key, node.pos);
    }

    fn runtimeMemberKey(m: MemberId): PropKey {
        const node = _.members[@as(usize, @intCast(m))];
        return _.runtimeKey(node.key, node.name_pos);
    }

    fn runtimeBindingKey(p: PatPropId): PropKey {
        const node = _.pat_props[@as(usize, @intCast(p))];
        return _.runtimeKey(node.key, node.key_pos);
    }

    fn runtimeMemberKind(m: MemberId): MemberKind {
        const node = _.members[@as(usize, @intCast(m))];
        if (node.kind == .Constructor && (node.flags & FLAG_STATIC) != 0) return .Method;
        return node.kind;
    }

    fn runtimeFunctionKind(f: FnId): FnKind {
        const node = _.fns[@as(usize, @intCast(f))];
        if (node.kind == .Constructor && (node.flags & FLAG_STATIC) != 0) return .Method;
        return node.kind;
    }

    fn hasDirectiveInList(statements: IdSpan, target: Atom): bool {
        const start: usize = @intCast(statements.start);
        const end = start + @as(usize, @intCast(statements.len));
        let i = start;
        while (i < end) : (i += 1) {
            const sid: usize = @intCast(_.stmt_ids[i]);
            if (sid < _.stmts.len) {
                switch (_.stmts[sid].kind) {
                    .Directive d => { if (d.raw == target) return true; },
                    else => {},
                }
            }
        }
        return false;
    }

    fn hasUseStrictDirective(fn_body: FnBody): bool {
        return switch (fn_body) {
            .Block stmts => _.hasDirectiveInList(stmts, ATOM_USE_STRICT),
            else => false,
        };
    }

    fn isStrictNamespace(declaration: ModuleId): bool {
        const idx: usize = @intCast(declaration);
        if (idx >= _.modules.len) return false;
        return _.hasDirectiveInList(_.modules[idx].body, ATOM_USE_STRICT);
    }

    fn isErasedStatement(stmt: StmtId): bool {
        const idx: usize = @intCast(stmt);
        if (idx >= _.stmts.len) return false;
        return switch (_.stmts[idx].kind) {
            .Interface => true,
            .TypeAlias => true,
            .ExportAsNamespace => true,
            .Import imp => _.is_type_only_import_fn(_.ctx, imp),
            .ImportEquals alias => {
                const ai: usize = @intCast(alias);
                return ai < _.import_equals_flags.len
                    && (_.import_equals_flags[ai] & (FLAG_TYPE_ONLY | FLAG_AMBIENT)) != 0;
            },
            .ExportNamed exp => _.is_type_only_export_fn(_.ctx, exp),
            .ExportStar type_only => type_only,
            .Var decls => {
                if (decls.len == 0) return false;
                const s: usize = @intCast(decls.start);
                const e = s + @as(usize, @intCast(decls.len));
                let k = s;
                while (k < e) : (k += 1) if ((_.var_flags[k] & FLAG_AMBIENT) == 0) return false;
                return true;
            },
            .Fn f => {
                const fi: usize = @intCast(f);
                return fi < _.fns.len && ((_.fns[fi].flags & FLAG_AMBIENT) != 0 || !_.fns[fi].hasBody());
            },
            .Class c => {
                const ci: usize = @intCast(c);
                return ci < _.classes.len && (_.classes[ci].flags & FLAG_AMBIENT) != 0;
            },
            .Enum e => {
                const ei: usize = @intCast(e);
                return ei < _.enum_flags.len && (_.enum_flags[ei] & FLAG_AMBIENT) != 0;
            },
            .Module m => {
                const mi: usize = @intCast(m);
                return mi < _.modules.len && _.modules[mi].is_erased;
            },
            else => false,
        };
    }

    fn erasesNamespace(flags: u32, ns_body: IdSpan): bool {
        if ((flags & (FLAG_AMBIENT | FLAG_REPARSED)) != 0) return true;
        let is_prologue = true;
        const s: usize = @intCast(ns_body.start);
        const e = s + @as(usize, @intCast(ns_body.len));
        let i = s;
        while (i < e) : (i += 1) {
            const stmt = _.stmt_ids[i];
            const dropped = is_prologue && _.isDroppedDirective(stmt);
            is_prologue = is_prologue && (dropped || _.isErasedStatement(stmt));
            if (!(dropped || !_.isKeptInNamespace(stmt))) return false;
        }
        return true;
    }

    fn isDroppedDirective(statement: StmtId): bool {
        const idx: usize = @intCast(statement);
        if (idx >= _.stmts.len) return false;
        const node = _.stmts[idx];
        const written: ExprId = switch (node.kind) {
            .Expr ex => ex,
            .Directive d => d.expr,
            else => return false,
        };
        const expr_id = _.skip_type_assertions_fn(_.ctx, written);
        const ei: usize = @intCast(expr_id);
        if (ei >= _.exprs.len) return false;
        const ex = _.exprs[ei];
        const not_dir = EXPR_FLAG_PARENTHESIZED | EXPR_FLAG_TEMPLATE_LITERAL;
        return switch (ex.kind) {
            .String val => {
                if (ex.pos != node.start || (_.expr_flags_fn(_.ctx, expr_id) & not_dir) != 0) return false;
                const is_as_long = (ex.end - ex.pos) == 12;
                return val == ATOM_USE_ASM || (val == ATOM_USE_STRICT && !is_as_long);
            },
            else => false,
        };
    }

    fn isKeptInNamespace(statement: StmtId): bool {
        const idx: usize = @intCast(statement);
        if (idx >= _.stmts.len) return true;
        return switch (_.stmts[idx].kind) {
            .Empty => false,
            .ImportEquals alias => {
                const ai: usize = @intCast(alias);
                return !_.isErasedStatement(statement)
                    && (ai >= _.import_equals_flags.len || (_.import_equals_flags[ai] & FLAG_EXPORT) != 0);
            },
            .Var decls => {
                const s: usize = @intCast(decls.start);
                const e = s + @as(usize, @intCast(decls.len));
                let k = s;
                while (k < e) : (k += 1) if (isNsMember(_.var_flags[k])) return true;
                return false;
            },
            .Fn f => {
                const fi: usize = @intCast(f);
                if (fi >= _.fns.len) return true;
                const fn_node = _.fns[fi];
                return isNsMember(fn_node.flags) && (fn_node.hasBody() || (fn_node.flags & FLAG_AMBIENT) != 0);
            },
            .Class c => {
                const ci: usize = @intCast(c);
                return ci >= _.classes.len || isNsMember(_.classes[ci].flags);
            },
            .Enum e => {
                const ei: usize = @intCast(e);
                return ei >= _.enum_flags.len || isNsMember(_.enum_flags[ei]);
            },
            .Module m => {
                const mi: usize = @intCast(m);
                return (mi >= _.modules.len || !_.modules[mi].is_erased)
                    || _.is_nested_namespace_fn(_.ctx, statement);
            },
            else => !_.isErasedStatement(statement),
        };
    }

    fn onlyDeclares(): bool {
        if (!_.hasTypescriptSemantics() || _.body.len == 0) return false;
        const s: usize = @intCast(_.body.start);
        const e = s + @as(usize, @intCast(_.body.len));
        let i = s;
        while (i < e) : (i += 1) if (!_.isErasedStatement(_.stmt_ids[i])) return false;
        return true;
    }

    fn scriptContent(): ScriptContent {
        if (_.hasTypescriptSemantics()) {
            const s: usize = @intCast(_.body.start);
            const e = s + @as(usize, @intCast(_.body.len));
            let i = s;
            while (i < e) : (i += 1) if (_.isErasedStatement(_.stmt_ids[i])) return .CodeAndDeclarations;
        }
        return .Code;
    }

    fn isModuleFor(name: ModuleName): bool { return _.has_module_syntax && !_.declaresAsScript(name); }
    fn declaresAsScript(name: ModuleName): bool {
        const is_str = switch (name) { .String => true, .Ident => false };
        return _.has_script_for_project && is_str;
    }
    fn isStrict(): bool { return _.strictness != .Sloppy; }

    fn setStrictBySyntax(*_) {
        _.strictness = .BySyntax;
        for (*f of _.fns) f.strictness = .BySyntax;
    }

    fn makesSloppyFunctions(): bool {
        for (ev of _.known_evaluations) if (ev.in_global_scope) return true;
        return false;
    }

    fn setStrict(*_) {
        _.strictness = _.strictness.inModule();
        for (*f of _.fns) {
            let lo: usize = 0;
            let hi = _.known_evaluations.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                if (_.known_evaluations[mid].start <= f.start) lo = mid + 1 else hi = mid;
            }
            const by_fn = lo > 0
                && _.known_evaluations[lo - 1].in_global_scope
                && f.start < _.known_evaluations[lo - 1].end;
            if (!by_fn) f.strictness = f.strictness.inModule();
        }
    }

    fn resetStrict(*_) {
        _.strictness = _.strictness.asWritten();
        for (*f of _.fns) f.strictness = f.strictness.asWritten();
    }
}

fn isNsMember(flags: u32): bool { return (flags & FLAG_AMBIENT) == 0 || (flags & FLAG_EXPORT) != 0; }

pub fn isProtoSetter(property: PropNode): bool {
    const is_lit = property.name_kind == .Identifier || property.name_kind == .StringLiteral;
    return is_lit && property.kind == .Init && property.key.eql(PropKey{ Name: ATOM_PROTO });
}

pub fn hasRuntimeMember(hir: FileView, member: MemberId): bool {
    const node = hir.members[@as(usize, @intCast(member))];
    const is_decl_only = (node.flags & (FLAG_AMBIENT | FLAG_ABSTRACT)) != 0;
    return switch (node.kind) {
        .Property => {
            const is_field = (node.flags & FLAG_ACCESSOR) == 0
                || (hir.legacy_decorators && (node.flags & FLAG_AMBIENT) == 0);
            const is_priv = switch (node.key) { .Private => true, else => false };
            return !is_decl_only || (is_field && !is_priv && hasDecorator(hir, node.modifiers));
        },
        .StaticBlock => !is_decl_only,
        .Method => !is_decl_only && node.func != ID_NONE && hir.fns[@as(usize, @intCast(node.func))].hasBody(),
        .Getter => !is_decl_only && node.func != ID_NONE && hir.fns[@as(usize, @intCast(node.func))].hasBody(),
        .Setter => !is_decl_only && node.func != ID_NONE && hir.fns[@as(usize, @intCast(node.func))].hasBody(),
        .Constructor => !is_decl_only && node.func != ID_NONE && hir.fns[@as(usize, @intCast(node.func))].hasBody(),
        .CallSignature => false,
        .ConstructSignature => false,
        .IndexSignature => false,
    };
}

pub fn findRuntimeConstructor(hir: FileView, class_id: ClassId): MemberId? {
    const members = hir.classes[@as(usize, @intCast(class_id))].members;
    let i: u32 = 0;
    while (i < members.len) : (i += 1) {
        const mid: MemberId = members.start + i;
        if (hasRuntimeMember(hir, mid) && hir.runtimeMemberKind(mid) == .Constructor) return mid;
    }
    return null;
}

pub fn isParameterProperty(hir: FileView, param_id: ParamId): bool {
    const node = hir.params[@as(usize, @intCast(param_id))];
    return (node.flags & FLAG_PARAMETER_PROPERTY) != 0 && hir.pats[@as(usize, @intCast(node.pat))] == .Ident;
}

pub fn findSuperCallStatement(hir: FileView, constructor: FnId): SuperCallResult? {
    const stmts: IdSpan = switch (hir.fns[@as(usize, @intCast(constructor))].body) {
        .Block s => s,
        else => return null,
    };
    const start: usize = @intCast(stmts.start);
    const end = start + @as(usize, @intCast(stmts.len));
    let i = start;
    while (i < end) : (i += 1) {
        const sid = hir.stmt_ids[i];
        switch (hir.stmts[@as(usize, @intCast(sid))].kind) {
            .Expr expr => switch (hir.exprs[@as(usize, @intCast(expr))].kind) {
                .Call call => {
                    const callee = hir.calls[@as(usize, @intCast(call))];
                    switch (hir.exprs[@as(usize, @intCast(callee))].kind) {
                        .Super => { return SuperCallResult{ stmt: sid, expr: expr }; },
                        else => {},
                    }
                },
                else => {},
            },
            else => {},
        }
    }
    return null;
}

fn rsHasPrefix(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    let i: usize = 0;
    while (i < prefix.len) : (i += 1) if (haystack[i] != prefix[i]) return false;
    return true;
}

fn rsFindByte(haystack: []const u8, b: u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) if (haystack[i] == b) return i;
    return null;
}

pub fn findTranspiledMark(text: []const u8): ByteRange? {
    let start: usize = 0;
    if (rsHasPrefix(text, "#!")) {
        const nl = rsFindByte(text, '\n');
        if (nl == null) return null;
        start = nl.? + 1;
    }
    if (!rsHasPrefix(text[start..], TRANSPILED_MARK)) return null;
    const end_nl = rsFindByte(text[start..], '\n');
    const end = if (end_nl != null) start + end_nl.? + 1 else text.len;
    return ByteRange{ start: start, end: end };
}

pub fn isMarkedAsCommonjs(mark: []const u8): bool {
    if (mark.len < TRANSPILED_MARK.len) return false;
    let rest = mark[TRANSPILED_MARK.len..];
    while (true) {
        const at = rsFindByte(rest, '@');
        if (at == null) return false;
        const word = rest[at.? + 1..];
        if (rsHasPrefix(word, "bun-cjs")) return true;
        const passed: usize = if (rsHasPrefix(word, "bytecode")) 9 else 1;
        rest = if (passed <= word.len) word[passed..] else "";
    }
}

pub fn mayNameLexicalBinding(name: Atom): bool { return name != ATOM_LET; }

pub fn isMovedToFileStart(hir: FileView, statement: StmtId): bool {
    const can_move = switch (hir.stmts[@as(usize, @intCast(statement))].kind) {
        .Class c => canMoveClass(hir, c),
        .ExportDefault val => canMoveExpression(hir, val),
        else => false,
    };
    return can_move && findTranspiledMark(hir.text) == null;
}

fn canMoveClass(hir: FileView, class_id: ClassId): bool {
    const node = hir.classes[@as(usize, @intCast(class_id))];
    if (node.extends_expr != ID_NONE || hasDecorator(hir, node.modifiers)) return false;
    let i: u32 = 0;
    while (i < node.members.len) : (i += 1) if (!canMoveMember(hir, node.members.start + i)) return false;
    return true;
}

fn canMoveMember(hir: FileView, member: MemberId): bool {
    const node = hir.members[@as(usize, @intCast(member))];
    if (hasDecorator(hir, node.modifiers)) return false;
    if (!hasRuntimeMember(hir, member)) return true;
    const name_idx: usize = @intCast(node.name_pos);
    const has_bracket = name_idx < hir.text.len && hir.text[name_idx] == '[';
    if (node.kind == .StaticBlock || has_bracket) return false;
    if (node.func != ID_NONE) {
        const params = hir.fns[@as(usize, @intCast(node.func))].params;
        let pi: u32 = 0;
        while (pi < params.len) : (pi += 1) {
            if (hasDecorator(hir, hir.params[@as(usize, @intCast(params.start + pi))].modifiers)) return false;
        }
    }
    const is_static_field = node.kind == .Property && (node.flags & FLAG_STATIC) != 0;
    return !is_static_field || node.init == ID_NONE || canMoveExpression(hir, node.init);
}

fn canMoveExpression(hir: FileView, expression: ExprId): bool {
    const target = hir.skip_type_assertions_fn(hir.ctx, expression);
    return switch (hir.exprs[@as(usize, @intCast(target))].kind) {
        .Class c => canMoveClass(hir, c),
        .Template exprs => exprs.len == 0,
        .Fn => true, .Number => true, .True => true, .False => true,
        .Null => true, .BigInt => true, .String => true, .ImportMeta => true,
        else => false,
    };
}

fn hasDecorator(hir: FileView, modifiers: IdSpan): bool {
    const start: usize = @intCast(modifiers.start);
    const end = start + @as(usize, @intCast(modifiers.len));
    let i = start;
    while (i < end) : (i += 1) if (hir.modifiers[i] == .Decorator) return true;
    return false;
}
