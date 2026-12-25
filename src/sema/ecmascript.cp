// Source: bun-v1.5.0 src/sema/ecmascript.rs | Eco: standalone
//! Reports TypeScript-only syntax accepted by the parser in JavaScript files
//! (`checkGrammar..` diagnostics: disallowed modifiers, `!`/`?`, `this` param, etc.).

pub type Flags = u32;
pub const FLAG_EXPORT: Flags = 1 << 0;
pub const FLAG_STATIC: Flags = 1 << 1;
pub const FLAG_ACCESSOR: Flags = 1 << 2;
pub const FLAG_ASYNC: Flags = 1 << 3;
pub const FLAG_DEFAULT: Flags = 1 << 4;
pub const FLAG_DEFINITE: Flags = 1 << 5;
pub const FLAG_OPTIONAL: Flags = 1 << 6;
pub const FLAG_ALL: Flags = 0xFFFF_FFFF;
pub const JAVASCRIPT_MODIFIERS: Flags = FLAG_EXPORT | FLAG_STATIC | FLAG_ACCESSOR | FLAG_ASYNC | FLAG_DEFAULT;
pub const KNOWN_THIS_ATOM: u32 = 1;

pub enum ModifierKind: u8 { Keyword, Decorator }
pub enum StmtKind: u8 { Module, ExportAsNamespace, Other }
pub enum ModuleNameKind: u8 { Ident, StringLit, Global }
pub enum PatKind: u8 { Ident, Other }
pub enum MemberKind: u8 { Method, Constructor, Property, Getter, Setter, StaticBlock, Other }
pub enum PropKind: u8 { Method, Other }
pub enum DiagnosticKind: u8 { Js }

pub struct Span { start: u32 = 0, len: u32 = 0 }
pub struct Modifier { kind: ModifierKind = .Keyword, flag: Flags = 0, pos: u32 = 0 }
pub struct Stmt { kind: StmtKind = .Other, start: u32 = 0, module_name: ModuleNameKind = .Ident, modifiers: Span = Span{} }
pub struct VarDecl { flags: Flags = 0, pat_end: u32 = 0 }
pub struct Param { pat_kind: PatKind = .Other, atom: u32 = 0, pos: u32 = 0 }
pub struct Member { kind: MemberKind = .Other, flags: Flags = 0, start: u32 = 0, name_pos: u32 = 0, modifiers: Span = Span{} }
pub struct Prop { kind: PropKind = .Other, postfix_token: u32 = 0 }
pub struct PropModifiers { prop_idx: u32 = 0, modifiers: Span = Span{} }
pub struct Found { pos: u32 = 0, code: u32 = 0, arg: []const u8 = "" }
pub struct Diagnostic { kind: DiagnosticKind = .Js, pos: u32 = 0, len: u32 = 0, code: u32 = 0, arg: []const u8 = "" }
pub const IsInJsdocFn = *const fn (*!?, u32) bool;

pub struct DiagBuf {
    ptr: ([*]Diagnostic!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn slice(): []const Diagnostic { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return []; }

    fn push(*_, d: Diagnostic) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(Diagnostic, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = d; }
        _.len_val += 1;
    }

    ~init() {
        if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
    }
}

pub struct FileBuilder {
    stmts: []const Stmt = [],
    var_decls: []const VarDecl = [],
    params: []const Param = [],
    members: []const Member = [],
    props: []const Prop = [],
    modifiers_of_props: []const PropModifiers = [],
    all_modifiers: []const Modifier = [],
    jsdoc_ctx: *!? = null,
    is_in_jsdoc_fn: IsInJsdocFn? = null,
    diags: DiagBuf = DiagBuf{},

    fn isInJsdoc(pos: u32): bool { if (f := _.is_in_jsdoc_fn) return f(_.jsdoc_ctx, pos); return false; }

    fn modifierList(span: Span): []const Modifier {
        const s = span.start as usize; const e = s + (span.len as usize);
        return if (e <= _.all_modifiers.len) _.all_modifiers[s..e] else [];
    }

    fn diagnostics(): []const Diagnostic { return _.diags.slice(); }
}

pub fn modifierText(flag: Flags): []const u8 {
    if (flag == FLAG_EXPORT) return "export";
    if (flag == FLAG_STATIC) return "static";
    if (flag == FLAG_ACCESSOR) return "accessor";
    if (flag == FLAG_ASYNC) return "async";
    if (flag == FLAG_DEFAULT) return "default";
    return "";
}

pub fn misplaced(modifiers: []const Modifier, allowed: Flags, relevant: Flags): Found? {
    let seen: Flags = 0;
    for (m of modifiers) {
        if (m.kind != .Keyword || (relevant & m.flag) == 0) continue;
        if ((allowed & m.flag) != m.flag || (seen & m.flag) == m.flag || (m.flag == FLAG_STATIC && seen != 0)) {
            return Found{ pos: m.pos, code: 1042, arg: modifierText(m.flag) };
        }
        seen |= m.flag;
    }
    return null;
}

fn positionOf(sign: u8, text: []const u8, start_pos: u32): u32 {
    const start = start_pos as usize;
    if (start >= text.len) return start_pos;
    if (idx := std.mem.indexOfScalar(u8, text[start..], sign)) return start_pos + (idx as u32);
    return start_pos;
}

fn pushFound(out: *DiagBuf, pos: u32, code: u32, arg: []const u8) {
    out.push(Diagnostic{ kind: .Js, pos: pos, len: 0, code: code, arg: arg });
}

pub fn reportTypescriptOnlySyntax(file: *FileBuilder, text: []const u8) {
    let found = DiagBuf{};
    for (stmt of file.stmts) {
        if (file.isInJsdoc(stmt.start)) continue;
        if (stmt.kind == .Module && stmt.module_name != .Ident) pushFound(*found, stmt.start, 8006, "module");
        else if (stmt.kind == .ExportAsNamespace) pushFound(*found, stmt.start, 8006, "export as namespace");
        else if (stmt.modifiers.len != 0) {
            if (f := misplaced(file.modifierList(stmt.modifiers), JAVASCRIPT_MODIFIERS, JAVASCRIPT_MODIFIERS)) pushFound(*found, f.pos, f.code, f.arg);
        }
    }
    for (decl of file.var_decls) {
        if ((decl.flags & FLAG_DEFINITE) != 0) pushFound(*found, positionOf('!', text, decl.pat_end), 1255, "");
    }
    for (param of file.params) {
        if (param.pat_kind == .Ident && param.atom == KNOWN_THIS_ATOM && !file.isInJsdoc(param.pos)) pushFound(*found, param.pos, 1003, "");
    }
    for (member of file.members) {
        if (file.isInJsdoc(member.start)) continue;
        const allowed: Flags = switch (member.kind) {
            .Method, .Constructor => FLAG_STATIC | FLAG_ASYNC,
            .Property => FLAG_STATIC | FLAG_ACCESSOR,
            .Getter, .Setter => FLAG_STATIC,
            .StaticBlock => 0,
            .Other => continue,
        };
        if ((member.flags & FLAG_DEFINITE) != 0) pushFound(*found, positionOf('!', text, member.name_pos), 1255, "");
        if ((member.flags & FLAG_OPTIONAL) != 0 && member.kind != .Property && member.kind != .Method) {
            pushFound(*found, positionOf('?', text, member.name_pos), 8009, "?");
        }
        const mods = file.modifierList(member.modifiers);
        if (f := misplaced(mods, allowed, JAVASCRIPT_MODIFIERS)) pushFound(*found, f.pos, f.code, f.arg);
        if (member.kind == .StaticBlock) {
            for (m of mods) {
                if (m.kind == .Decorator) { pushFound(*found, m.pos, 1206, ""); break; }
            }
        }
    }
    for (prop of file.props) {
        if (prop.postfix_token == 0) continue;
        const idx = prop.postfix_token as usize;
        if (idx < text.len && text[idx] == '!') pushFound(*found, prop.postfix_token, 1255, "");
        else if (prop.kind != .Method) pushFound(*found, prop.postfix_token, 1162, "");
    }
    for (pm of file.modifiers_of_props) {
        const is_method = (pm.prop_idx as usize) < file.props.len && file.props[pm.prop_idx as usize].kind == .Method;
        const allowed: Flags = if (is_method) FLAG_ASYNC else 0;
        const relevant: Flags = if (is_method) JAVASCRIPT_MODIFIERS else FLAG_ALL;
        if (f := misplaced(file.modifierList(pm.modifiers), allowed, relevant)) pushFound(*found, f.pos, f.code, f.arg);
    }
    for (d of found.slice()) file.diags.push(d);
}
