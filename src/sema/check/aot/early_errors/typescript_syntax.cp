// Source: bun-v1.5.0 src/sema/check/aot/early_errors/typescript_syntax.rs | Eco: standalone

pub type FileId = u32; pub type Node = u32; pub type ExprId = u32; pub type StmtId = u32;
pub type PatId = u32; pub type ParamId = u32; pub type MemberId = u32; pub type TypeNodeId = u32;
pub type FnId = u32; pub type ClassId = u32; pub type ExportSpecId = u32; pub type ImportId = u32;
pub type ExportId = u32; pub type ImportEqualsId = u32; pub type ModuleId = u32; pub type Atom = u32;
pub type Flags = u32;

pub const FLAGS_STATIC: Flags = 1 << 0; pub const FLAGS_PARAMETER_PROPERTY: Flags = 1 << 1;
pub const FLAGS_REST: Flags = 1 << 2; pub const FLAGS_OPTIONAL: Flags = 1 << 3;
pub const FLAGS_TYPE_ONLY: Flags = 1 << 4; pub const RARE_JSDOC_TYPE: u32 = 1 << 0;
pub const KNOWN_THIS: Atom = 1; pub const KNOWN_CONSTRUCTOR: Atom = 2; pub const KNOWN_LET: Atom = 3;

pub struct Span { file: FileId, start: u32, end: u32 }
pub struct TextLoc { start: u32, end: u32 }
pub enum DiagnosticClass: u8 { EarlyError, TypeScriptGrammar }
pub enum FnKind: u8 { Function, Method, Constructor, Getter, Setter, Arrow, IndexSignature }
pub enum MemberKind: u8 { Property, Method, IndexSignature, Other }
pub enum JSDocTypeKind: u8 { Nullable, NonNullable, Optional, Variadic, Other }
pub enum Fixity: u8 { Prefix, Postfix } pub enum ExprTag: u8 { This, Other }
pub enum SyntaxKind: u8 { ModuleDeclaration, EnumDeclaration, Other }
pub enum SignatureOwner: u8 { Class, Type, Code }
pub union(enum) DiagnosticArg { None, Atom: Atom }
pub union(enum) PatKind { Ident: Atom, Object: u32, Array: u32, Missing }
pub union(enum) ModifierKind { Keyword: u8, Decorator: u32 }
pub union(enum) FnOwner { Member: MemberId, Type: u32, Expr: ExprId, Stmt: StmtId, None }
pub union(enum) MemberOwner { Interface: u32, TypeLiteral: u32, Class: ClassId, None }
pub union(enum) Parent { File, Module: ModuleId, Other }
pub union(enum) ModuleName { Ident: Atom, String: Atom, Global }
pub union(enum) ImportEqualsTarget { Require: Atom, EntityName: u32 }
pub union(enum) TypeNodeKind { JSDoc: JSDocTypeInfo, Other }
pub union(enum) StmtKind {
    Module: ModuleId, ImportEquals: ImportEqualsId, ExportAssign: ExprId,
    ExportAsNamespace: Atom, Import: ImportId, ExportNamed: ExportId, ExportStar: bool, Other,
}
pub struct JSDocTypeInfo { kind: JSDocTypeKind, fixity: Fixity }
pub struct TupleElemInfo { written: TypeNodeId } pub struct ExportSpecInfo { local_pos: u32, pos: u32 }
pub struct ExportInfo { has_module_specifier: bool, type_only: bool, items: []const ExportSpecId }
pub struct ImportInfo { type_only: bool }
pub struct ImportEqualsInfo { name: Atom, name_pos: u32, target: ImportEqualsTarget, flags: Flags }
pub struct ModuleInfo { name: ModuleName, name_pos: u32 }
pub struct ParamInfo { pat: PatId, flags: Flags, has_default: bool, modifiers: []const ModifierKind }
pub struct FnInfo { kind: FnKind, flags: Flags, has_body: bool, this_param: ParamId?, params: []const ParamId }
pub struct MemberInfo { kind: MemberKind, start: u32, loc: TextLoc, has_ty: bool, init: ExprId? }
pub struct EnumMemberInfo { pos: u32, name: Atom } pub struct EnumDeclInfo { stmt: StmtId, members: []const EnumMemberInfo }
pub struct StmtInfo { kind: StmtKind, start: u32, ambient: bool, parent: Parent }
pub struct EarlyDiagnostic { span: Span, code: u32, arg: DiagnosticArg, diag_class: DiagnosticClass }

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const mem = unsafe { std.heap.page_allocator.alloc(T, new_cap) } catch return;
            if (old := _.ptr) {
                if (_.len > 0) unsafe { std.mem.copyForwards(T, mem[0.._.len], old[0.._.len]); }
                unsafe { std.heap.page_allocator.free(old[0.._.cap]); }
            }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
        if (_.ptr != null) { unsafe { _.ptr.?[_.len] = item; } _.len += 1; }
    }
    fn contains_atom(target: Atom): bool {
        for (v of _.slice()) { if (v == target) return true; }
        return false;
    }
    ~init() {
        if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }
}

pub struct HirView {
    is_js_file: bool = false, has_parse_diags: bool = false, rare_syntax: u32 = 0, text: []const u8 = "",
    exports: []const ExportInfo = [], export_specs: []const ExportSpecInfo = [],
    imports: []const ImportInfo = [], import_equals: []const ImportEqualsInfo = [],
    modules: []const ModuleInfo = [], fns: []const FnInfo = [], params: []const ParamInfo = [],
    pats: []const PatKind = [], types: []const TypeNodeKind = [], tuple_elems: []const TupleElemInfo = [],
    members: []const MemberInfo = [], enums: []const EnumDeclInfo = [], stmts: []const StmtInfo = [],
    this_exprs: []const ExprId = [], this_containers: []const SyntaxKind = [], this_ambients: []const bool = [],
}
pub struct BoundView { fn_owners: []const FnOwner = [], member_owners: []const MemberOwner = [] }

fn is_ident_byte(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_' || b == '$';
}

fn is_reserved_word(name: []const u8): bool {
    const kws: [16][]const u8 = [
        "break", "case", "catch", "class", "const", "continue", "default", "delete",
        "else", "enum", "export", "extends", "false", "finally", "for", "function",
    ];
    for (kw of kws) { if (std.mem.eql(u8, name, kw)) return true; }
    const kws2: [16][]const u8 = [
        "if", "import", "in", "instanceof", "new", "null", "return", "super",
        "switch", "this", "throw", "true", "try", "typeof", "var", "void",
    ];
    for (kw of kws2) { if (std.mem.eql(u8, name, kw)) return true; }
    return std.mem.eql(u8, name, "while") || std.mem.eql(u8, name, "with") || std.mem.eql(u8, name, "do");
}

fn line_end(text: []const u8, start: usize): usize {
    let i = start;
    while (i < text.len) : (i += 1) { if (text[i] == '\n' || text[i] == '\r') return i; }
    return text.len;
}
fn skip_trivia(text: []const u8, start: usize): usize {
    let i = start;
    while (i < text.len) : (i += 1) { if (text[i] != ' ' && text[i] != '\t' && text[i] != '\n' && text[i] != '\r') return i; }
    return text.len;
}

pub struct Checker {
    hir: HirView = HirView{}, bound: BoundView = BoundView{},
    diagnostics: VecBuf<EarlyDiagnostic> = VecBuf<EarlyDiagnostic>{},
    ~init() { _.diagnostics.~init(); }

    fn end_of_name_at(pos: u32): u32 {
        let i: usize = pos as usize;
        if (i < _.hir.text.len && (_.hir.text[i] == '"' || _.hir.text[i] == '\'')) {
            const q = _.hir.text[i]; i += 1;
            while (i < _.hir.text.len && _.hir.text[i] != q) : (i += 1) {}
            if (i < _.hir.text.len) i += 1;
            return i as u32;
        }
        while (i < _.hir.text.len && is_ident_byte(_.hir.text[i])) : (i += 1) {}
        return i as u32;
    }
    fn early_grammar_error_at(*_, span: Span, code: u32, arg: DiagnosticArg) {
        if (!_.hir.has_parse_diags) _.diagnostics.push(EarlyDiagnostic{ span: span, code: code, arg: arg, diag_class: .EarlyError });
    }
    fn early_grammar_error_on_node(*_, file: FileId, node: Node, code: u32, arg: DiagnosticArg) {
        _.early_grammar_error_at(Span{ file: file, start: node, end: node }, code, arg);
    }
    fn check_typescript_syntax_early_errors(*_, file: FileId) {
        if (_.hir.is_js_file) return;
        _.check_parameter_early_errors(file); _.check_signature_early_errors(file);
        _.check_type_member_early_errors(file); _.check_jsdoc_type_early_errors(file);
        _.check_enum_member_early_errors(file); _.check_this_container_early_errors(file);
    }

    fn check_local_export_names(*_, file: FileId) {
        for (exp of _.hir.exports) {
            for (item of exp.items) {
                const spec = _.hir.export_specs[item as usize];
                const end = _.end_of_name_at(spec.local_pos);
                let is_ref = false;
                if ((spec.local_pos as usize) <= (end as usize) && (end as usize) <= _.hir.text.len) {
                    const name = _.hir.text[(spec.local_pos as usize)..(end as usize)];
                    is_ref = name.len > 0 && name[0] != '"' && name[0] != '\'' && !is_reserved_word(name);
                }
                if (!is_ref && !exp.has_module_specifier) _.early_grammar_error_at(Span{ file: file, start: spec.local_pos, end: end }, 1003, .None);
                const positions: [2]u32 = [spec.local_pos, spec.pos];
                for (position of positions) {
                    if ((position as usize) < _.hir.text.len && _.hir.text[position as usize] == '#') _.early_grammar_error_at(Span{ file: file, start: position, end: 0 }, 1003, .None);
                }
            }
        }
    }
    fn check_parameter_early_errors(*_, file: FileId) {
        for (function of _.hir.fns) {
            if (!function.has_body) continue;
            if (function.kind == .Setter && function.params.len == 0) {
                if (this_p := function.this_param) _.early_grammar_error_on_node(file, this_p, 1049, .None);
            }
            const kind: FnKind = if ((function.flags & FLAGS_STATIC) != 0 && function.kind == .Constructor) .Method else function.kind;
            if (this_p := function.this_param) _.check_parameter_syntax(file, kind, this_p);
            for (p of function.params) _.check_parameter_syntax(file, kind, p);
            for (p of function.params) {
                switch (_.hir.pats[_.hir.params[p as usize].pat as usize]) {
                    .Ident id => { if (id == KNOWN_THIS && kind != .Arrow) _.early_grammar_error_on_node(file, p, 2680, DiagnosticArg{ Atom: KNOWN_THIS }); },
                    else => {},
                }
            }
        }
    }

    fn check_parameter_syntax(*_, file: FileId, function: FnKind, p: ParamId) {
        const parameter = _.hir.params[p as usize];
        const pat = _.hir.pats[parameter.pat as usize];
        if (function == .Arrow) {
            switch (pat) {
                .Ident id => { if (id == KNOWN_THIS) { _.early_grammar_error_on_node(file, p, 2730, .None); return; } },
                else => {},
            }
        }
        if (parameter.modifiers.len == 0) return;
        if ((parameter.flags & FLAGS_PARAMETER_PROPERTY) == 0) return;
        let code: u32 = 0;
        if (function != .Constructor) { code = 2369; }
        else if ((parameter.flags & FLAGS_REST) != 0) { code = 1317; }
        else {
            switch (pat) {
                .Object _ => { code = 1187; },
                .Array _ => { code = 1187; },
                .Ident id => { if (id == KNOWN_CONSTRUCTOR) { code = 2398; } else return; },
                .Missing => { return; },
            }
        }
        _.early_grammar_error_on_node(file, p, code, .None);
    }

    fn check_signature_early_errors(*_, file: FileId) {
        let index: usize = 0;
        while (index < _.hir.fns.len) : (index += 1) {
            const function = _.hir.fns[index];
            if (function.has_body || function.kind == .IndexSignature) continue;
            const owner: SignatureOwner = switch (_.bound.fn_owners[index]) {
                .Member m => switch (_.bound.member_owners[m as usize]) { .Class _ => .Class, else => .Type },
                .Type _ => .Type, else => .Code,
            };
            const last: usize = if (function.params.len == 0) 0 else function.params.len - 1;
            let place: usize = 0;
            while (place < function.params.len) : (place += 1) {
                const p = function.params[place];
                const parameter = _.hir.params[p as usize];
                const is_rest = (parameter.flags & FLAGS_REST) != 0;
                let has_keyword = false; let has_decorator = false;
                for (m of parameter.modifiers) {
                    switch (m) { .Keyword _ => { has_keyword = true; }, .Decorator _ => { has_decorator = true; } }
                }
                let code: u32 = 0;
                if (has_keyword && (owner == .Type || function.kind != .Constructor)) { code = 2369; }
                else if (owner != .Class && has_decorator) { code = 1206; }
                else if (parameter.has_default && is_rest) { code = 1048; }
                else if (parameter.has_default && owner == .Type) { code = if ((parameter.flags & FLAGS_OPTIONAL) != 0) 1015 else 2371; }
                else if (is_rest && place != last && owner != .Type) { code = 1014; }
                else continue;
                _.early_grammar_error_on_node(file, p, code, .None);
            }
        }
    }

    fn check_jsdoc_type_early_errors(*_, file: FileId) {
        if ((_.hir.rare_syntax & RARE_JSDOC_TYPE) == 0) return;
        let index: usize = 0;
        while (index < _.hir.types.len) : (index += 1) {
            switch (_.hir.types[index]) {
                .JSDoc info => {
                    const ty: TypeNodeId = index as u32;
                    let in_tuple = false;
                    for (el of _.hir.tuple_elems) { if (el.written == ty) { in_tuple = true; break; } }
                    const is_read_over = info.fixity == .Postfix && (info.kind != .Nullable || in_tuple);
                    if (!is_read_over) { _.early_grammar_error_on_node(file, ty, 8020, .None); }
                },
                .Other => {},
            }
        }
    }

    fn check_type_member_early_errors(*_, file: FileId) {
        let index: usize = 0;
        while (index < _.hir.members.len) : (index += 1) {
            const member = _.hir.members[index];
            let initializer_code: u32 = 0;
            switch (_.bound.member_owners[index]) {
                .Interface _ => { initializer_code = 1246; },
                .TypeLiteral _ => { initializer_code = 1247; },
                .Class _ => {
                    if (member.kind == .IndexSignature && !member.has_ty) _.early_grammar_error_at(Span{ file: file, start: member.start, end: member.loc.end }, 1021, .None);
                    continue;
                },
                .None => continue,
            }
            if (init_id := member.init) _.early_grammar_error_at(Span{ file: file, start: init_id, end: init_id }, initializer_code, .None);
        }
    }

    fn check_enum_member_early_errors(*_, file: FileId) {
        for (decl of _.hir.enums) {
            if (_.hir.stmts[decl.stmt as usize].ambient) continue;
            let names = VecBuf<Atom>{};
            for (member of decl.members) {
                const first: u8? = if ((member.pos as usize) < _.hir.text.len) _.hir.text[member.pos as usize] else null;
                let code: u32 = 0;
                if (ch := first) {
                    if (ch == '[') { code = 1164; }
                    else if (ch == '#') { code = 18024; }
                    else if ((ch >= '0' && ch <= '9') || ch == '.') { code = 2452; }
                }
                if (code == 0) {
                    if (names.contains_atom(member.name)) { code = 2300; }
                    else { names.push(member.name); continue; }
                }
                const at = Span{ file: file, start: member.pos, end: _.end_of_name_at(member.pos) };
                const arg: DiagnosticArg = if (code == 2300) DiagnosticArg{ Atom: member.name } else .None;
                _.early_grammar_error_at(at, code, arg);
            }
        }
    }

    fn check_this_container_early_errors(*_, file: FileId) {
        if (_.hir.enums.len == 0 && _.hir.modules.len == 0) return;
        let i: usize = 0;
        while (i < _.hir.this_exprs.len) : (i += 1) {
            const code: u32 = switch (_.hir.this_containers[i]) {
                .ModuleDeclaration => 2331, .EnumDeclaration => 2332, .Other => continue,
            };
            if (!_.hir.this_ambients[i]) _.early_grammar_error_on_node(file, _.hir.this_exprs[i], code, .None);
        }
    }

    fn check_typescript_statement_position(*_, file: FileId, s: StmtId) {
        const stmt = _.hir.stmts[s as usize];
        const is_module_element = switch (stmt.parent) { .File => true, .Module _ => true, .Other => false };
        let code: u32 = 0;
        switch (stmt.kind) {
            .Module m => {
                const mod_info = _.hir.modules[m as usize];
                switch (mod_info.name) {
                    .Global => {
                        if (stmt.ambient || _.has_line_break_after_name(mod_info.name_pos)) return;
                        code = if (!is_module_element) 1235 else 2670;
                    },
                    .Ident _ => { if (!is_module_element) { code = 1235; } else return; },
                    .String _ => { if (!is_module_element) { code = 1235; } else if (stmt.ambient) { return; } else { code = 1035; } },
                }
            },
            .ImportEquals imp => {
                if (!is_module_element) { code = 1232; }
                else {
                    const info = _.hir.import_equals[imp as usize];
                    const is_req = switch (info.target) { .Require _ => true, .EntityName _ => false };
                    if (info.name == KNOWN_LET && is_req && (info.flags & FLAGS_TYPE_ONLY) == 0 && !stmt.ambient) {
                        const end = _.end_of_name_at(info.name_pos);
                        _.early_grammar_error_at(Span{ file: file, start: info.name_pos, end: end }, 2480, .None);
                    }
                    return;
                }
            },
            .ExportAssign _ => { if (!is_module_element) { code = 1231; } else return; },
            .ExportAsNamespace _ => { if (!is_module_element) { code = 1316; } else return; },
            else => { return; },
        }
        _.early_grammar_error_at(Span{ file: file, start: stmt.start, end: 0 }, code, .None);
    }

    fn has_line_break_after_name(name_pos: u32): bool {
        const end = _.end_of_name_at(name_pos) as usize;
        return line_end(_.hir.text, end) < skip_trivia(_.hir.text, end);
    }

    fn check_module_syntax_in_namespace(*_, file: FileId, s: StmtId, code: u32) {
        const stmt = _.hir.stmts[s as usize];
        let mod_id: ModuleId = 0;
        switch (stmt.parent) { .Module m => { mod_id = m; }, else => return }
        const is_type_only: bool = switch (stmt.kind) {
            .Import imp => _.hir.imports[imp as usize].type_only,
            .ExportNamed exp => _.hir.exports[exp as usize].type_only,
            .ExportStar to => to,
            else => false,
        };
        const is_ident_mod = switch (_.hir.modules[mod_id as usize].name) { .Ident _ => true, else => false };
        if (is_ident_mod && !is_type_only && !stmt.ambient) {
            _.early_grammar_error_at(Span{ file: file, start: stmt.start, end: 0 }, code, .None);
        }
    }
}
