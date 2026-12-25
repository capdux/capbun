// Source: bun-v1.5.0 src/format/js/settled/parser/class.rs | Eco: standalone
//! Class declarations, expressions, decorators, modifiers, methods and fields.

import tree_mod from "../tree.cp";
import pmod from "./mod.cp";

pub const Id = tree_mod.Id; pub const NONE = tree_mod.NONE; pub const K = tree_mod.K;
pub const T = tree_mod.TokenKind; pub const Flag = tree_mod.Flag; pub const Node = tree_mod.Node;
pub const Ctx = pmod.Ctx; pub const Gap = pmod.Gap; pub const Name = pmod.Name;
pub const PrivateNameEntry = pmod.PrivateNameEntry; pub const Parser = pmod.Parser;

const GETTER: u8 = 1; const SETTER: u8 = 2; const STATIC: u8 = 4;

pub enum Owner: u8 { Function, Arrow, Method, Constructor, Signature }
pub struct IdPair { first: Id = NONE, second: Id = NONE }
pub struct PrefixResult { op: T = .Unknown, flags: u32 = 0 }
pub struct KeyResult { key: Id = NONE, flags: u32 = 0 }

pub type OptId = Id?; pub type OptBool = bool?;
pub type OptPrefix = PrefixResult?; pub type OptKey = KeyResult?;
pub const OptIdFn = *const fn (*!?, *Parser) OptId; pub const OptBoolFn = *const fn (*!?, *Parser) OptBool;
pub const U32OptIdFn = *const fn (*!?, *Parser, u32) OptId; pub const BoolFn = *const fn (*!?, *Parser) bool;
pub const CallFn = *const fn (*!?, *Parser, u32, Id, Id, u32, *u32) OptId; pub const BlockFn = *const fn (*!?, *Parser, K) OptId;
pub const IndexSigFn = *const fn (*!?, *Parser, u32, u32) OptId; pub const MethodPrefixFn = *const fn (*!?, *Parser) OptPrefix;
pub const PropKeyFn = *const fn (*!?, *Parser) OptKey; pub const MethodValFn = *const fn (*!?, *Parser, T, u32, u32, Owner) OptId;

pub struct ClassHooks {
    ctx: *!? = null,
    type_name_fn: OptIdFn? = null, optional_type_parameters_fn: U32OptIdFn? = null,
    heritage_fn: BoolFn? = null, type_arguments_in_expression_fn: OptIdFn? = null,
    call_fn: CallFn? = null, is_followed_by_key_fn: OptBoolFn? = null,
    block_without_labels_fn: BlockFn? = null, is_index_signature_fn: BoolFn? = null,
    index_signature_fn: IndexSigFn? = null, method_prefix_fn: MethodPrefixFn? = null,
    property_key_fn: PropKeyFn? = null, method_value_fn: MethodValFn? = null,
    optional_type_annotation_fn: OptIdFn? = null, assignment_fn: OptIdFn? = null,
}

fn hasAll(flags: u32, all: u32): bool { return (flags & all) == all; }

pub struct ClassParser {
    hooks: ClassHooks = ClassHooks{},

    /// At the `class`.
    fn class(*_, p: *Parser, start_pos: u32, flags: u32): Id? {
        if (!p.enter()) return null;
        p.next();
        let name: Id = NONE;
        const tok = p.token();
        if (tok != .OpenBrace && tok != .Extends && tok != .Implements && tok != .Lt) {
            if (f := _.hooks.type_name_fn) { const n_opt = f(_.hooks.ctx, p); if (n_opt == null) return null; name = n_opt.?; } else return null;
        }
        let type_params: Id = NONE;
        if (f := _.hooks.optional_type_parameters_fn) {
            const tp_opt = f(_.hooks.ctx, p, Flag.CONST | Flag.IN | Flag.OUT);
            if (tp_opt == null) return null;
            type_params = tp_opt.?;
        }
        let ext: Id = NONE;
        if (p.eat(.Extends)) {
            const ext_start = p.start();
            const sup_opt = _.superclass(p);
            if (sup_opt == null) return null;
            ext = p.add2(.Extends, ext_start, sup_opt.?.first, sup_opt.?.second);
        }
        const base = p.listBase();
        if (p.token() == .Implements) {
            if (!p.requireTypescript()) return null;
            if (f := _.hooks.heritage_fn) { if (!f(_.hooks.ctx, p)) return null; } else return null;
        }
        const body_opt = _.classBody(p, flags, ext != NONE);
        if (body_opt == null) return null;
        p.leave();
        return p.takeList(p.add(.Class, .Unknown, flags, start_pos, [name, type_params, ext, body_opt.?]), base);
    }

    /// With its type arguments.
    fn superclass(*_, p: *Parser): IdPair? {
        const start_pos = p.start();
        if (!p.token().isIdentifier()) return null;
        let e = p.leaf(.Ident); let calls: u32 = 0; let count: u32 = 0;
        while (true) {
            if (!p.addLink(&count)) return null;
            let type_args: Id = NONE;
            if (p.token() == .Lt) {
                if (f := _.hooks.type_arguments_in_expression_fn) { const ta = f(_.hooks.ctx, p); if (ta == null) return null; type_args = ta.?; } else return null;
            }
            const tok = p.token();
            if (tok == .OpenBrace || tok == .Implements) return IdPair{ first: e, second: type_args };
            if (tok == .OpenParen && !p.has(Ctx.AMBIENT)) {
                if (f := _.hooks.call_fn) { const c = f(_.hooks.ctx, p, start_pos, e, type_args, 0, &calls); if (c == null) return null; e = c.?; } else return null;
            } else if (tok == .Dot && type_args == NONE) {
                const m = _.member(p, start_pos, e); if (m == null) return null; e = m.?;
            } else return null;
        }
    }

    fn member(p: *Parser, start_pos: u32, object: Id): Id? {
        p.pass(.None, .None);
        if (p.newlineBefore()) return null;
        const name_opt = p.word();
        if (name_opt == null) return null;
        return p.add2(.Dot, start_pos, object, name_opt.?);
    }

    fn optionalDecorators(*_, p: *Parser): Id? {
        return if (p.token() == .At) _.decorators(p) else NONE;
    }

    fn decorators(*_, p: *Parser): Id? {
        if (p.has(Ctx.AMBIENT)) return null;
        const start_pos = p.start();
        const base = p.listBase();
        while (p.token() == .At) {
            const saved_ctx = p.ctx;
            p.ctx = (p.ctx & Ctx.FOR_INIT) | Ctx.NO_ARGUMENTS;
            const e_opt = _.decorator(p);
            p.ctx = saved_ctx;
            if (e_opt == null) return null;
            p.push(e_opt.?);
        }
        p.odd();
        return p.addList(.Decorators, 0, start_pos, base);
    }

    /// `@a`, `@a.b`, `@a.b()`
    fn decorator(*_, p: *Parser): Id? {
        p.passPrefix();
        const start_pos = p.start();
        const first_node = p.tree.nodes.len();
        if (p.token() != .Ident || start_pos != p.lx.at.prev_end) return null;
        let e = p.leaf(.Ident);
        let count: u32 = 0;
        while (p.token() == .Dot) {
            const m_opt = _.member(p, start_pos, e);
            if (m_opt == null) return null;
            e = m_opt.?;
            if (!p.addLink(&count)) return null;
        }
        let type_args: Id = NONE;
        if (p.token() == .Lt) {
            if (f := _.hooks.type_arguments_in_expression_fn) { const ta = f(_.hooks.ctx, p); if (ta == null) return null; type_args = ta.?; } else return null;
        }
        if (type_args != NONE && p.token() != .OpenParen) return null;
        if (p.token() == .OpenParen) {
            const may_have_templates = std.mem.eql(u8, p.text(e), "Component");
            let calls: u32 = 0;
            if (f := _.hooks.call_fn) { const c = f(_.hooks.ctx, p, start_pos, e, type_args, 0, &calls); if (c == null) return null; e = c.?; } else return null;
            if (may_have_templates) {
                const all_nodes = p.tree.nodes.slice();
                if (first_node > all_nodes.len) return null;
                let has_tpl = false;
                for (it of all_nodes[first_node..all_nodes.len]) { if (it.kind == .Template) { has_tpl = true; break; } }
                p.unsureIf(has_tpl);
            }
        }
        const nt = p.token();
        if (!(nt.isWord() || nt == .At || nt == .Str || nt == .PrivateName || nt == .OpenBrace || nt == .Star)) return null;
        return e;
    }

    fn classBody(*_, p: *Parser, class_flags: u32, is_derived: bool): Id? {
        const start_pos = p.start();
        const base = p.listBase();
        const first_name = p.buffers.private_names.len();
        const first_use = p.buffers.private_uses.len();
        if (!p.expect(.OpenBrace)) return null;
        p.class_depth += 1;
        let has_constructor = false;
        let members_ok = false;
        if (p.enter()) {
            const saved_ctx = p.ctx;
            p.ctx = p.ctx & ~Ctx.UNTIL_BRACKET;
            members_ok = true;
            while (!p.eat(.CloseBrace)) {
                const member_opt = _.classMember(p, class_flags, is_derived, first_name);
                if (member_opt == null) { members_ok = false; break; }
                const member_id = member_opt.?;
                const mnode = p.node(member_id);
                if (mnode.op == .Constructor && p.node(mnode.b).d != NONE) {
                    if (has_constructor) { members_ok = false; break; }
                    has_constructor = true;
                }
                p.push(member_id);
            }
            p.ctx = saved_ctx;
            if (members_ok) p.leave();
        }
        p.class_depth -= 1;
        const uses_len = p.buffers.private_uses.len();
        const names_len = p.buffers.private_names.len();
        if (first_name > names_len || first_use > uses_len) return null;
        let kept = first_use;
        let i = first_use;
        while (i < uses_len) : (i += 1) {
            const use_name = p.buffers.private_uses.slice()[i];
            const use_slice = p.slice(use_name);
            let is_declared = false;
            for (entry of p.buffers.private_names.slice()[first_name..names_len]) {
                if (std.mem.eql(u8, p.slice(entry.name), use_slice)) { is_declared = true; break; }
            }
            if (!is_declared) {
                let uses_mut = p.buffers.private_uses.sliceMut();
                uses_mut[kept] = use_name;
                kept += 1;
            }
        }
        p.buffers.private_uses.truncate(kept);
        p.buffers.private_names.truncate(first_name);
        if (!members_ok || (p.class_depth == 0 && kept != 0)) return null;
        return p.addList(.ClassBody, 0, start_pos, base);
    }

    fn modifiers(*_, p: *Parser): u32? {
        let flags: u32 = 0;
        while (true) {
            let modifier: u32 = 0;
            switch (p.token()) {
                .Declare => modifier = Flag.DECLARE,
                .Public => modifier = Flag.PUBLIC,
                .Protected => modifier = Flag.PROTECTED,
                .Private => modifier = Flag.PRIVATE,
                .Static => modifier = Flag.STATIC,
                .Abstract => modifier = Flag.ABSTRACT,
                .Override => modifier = Flag.OVERRIDE,
                .Readonly => modifier = Flag.READONLY,
                .Accessor, .Export, .Default, .Const, .In => {
                    if (f := _.hooks.is_followed_by_key_fn) {
                        const followed = f(_.hooks.ctx, p);
                        if (followed == null || followed.?) return null;
                    }
                    return flags;
                },
                else => return flags,
            }
            if (f := _.hooks.is_followed_by_key_fn) {
                const followed = f(_.hooks.ctx, p);
                if (followed == null) return null;
                if (!followed.?) return flags;
            } else return flags;
            const is_second_acc = (modifier & Flag.ACCESSIBILITY) != 0 && (flags & Flag.ACCESSIBILITY) != 0;
            if (modifier <= flags || is_second_acc) return null;
            if (modifier != Flag.STATIC && !p.language.isTypescript()) return null;
            flags |= modifier;
            p.passKeyword();
        }
    }

    fn classMember(*_, p: *Parser, class_flags: u32, is_derived: bool, first_name: usize): Id? {
        const start_pos = p.start();
        const kept = p.ctx & (Ctx.FOR_INIT | Ctx.AMBIENT);
        const is_ambient = p.has(Ctx.AMBIENT);
        if (p.token() == .Static && p.peek().token == .OpenBrace) {
            if (is_ambient) return null;
            p.next();
            const saved_ctx = p.ctx;
            p.ctx = kept | Ctx.SUPER_MEMBER | Ctx.NEW_TARGET | Ctx.NO_ARGUMENTS;
            let block_opt: Id? = null;
            if (f := _.hooks.block_without_labels_fn) block_opt = f(_.hooks.ctx, p, .Block);
            p.ctx = saved_ctx;
            if (block_opt == null) return null;
            return p.add1(.StaticBlock, start_pos, block_opt.?);
        }
        const dec_opt = _.optionalDecorators(p);
        if (dec_opt == null) return null;
        const decs = dec_opt.?;
        const flags_opt = _.modifiers(p);
        if (flags_opt == null) return null;
        let flags = flags_opt.?;
        if (decs != NONE && (flags & (Flag.ABSTRACT | Flag.DECLARE)) != 0) return null;
        if ((flags & Flag.OVERRIDE) != 0 && !is_derived) return null;
        if ((flags & Flag.DECLARE) != 0 && ((flags & Flag.OVERRIDE) != 0 || is_ambient)) return null;
        if ((flags & Flag.ABSTRACT) != 0) {
            if ((class_flags & Flag.ABSTRACT) == 0 || (flags & (Flag.PRIVATE | Flag.STATIC | Flag.DECLARE)) != 0) return null;
        }
        if (p.token() == .OpenBracket) {
            let is_idx = false;
            if (f := _.hooks.is_index_signature_fn) is_idx = f(_.hooks.ctx, p);
            if (is_idx) {
                if ((flags & ~(Flag.STATIC | Flag.READONLY)) != 0 || decs != NONE) return null;
                let id_opt: Id? = null;
                if (f := _.hooks.index_signature_fn) id_opt = f(_.hooks.ctx, p, start_pos, flags);
                if (id_opt == null || !p.semicolon()) return null;
                return _.extendSpan(p, id_opt.?);
            }
        }
        let op: T = .Unknown; let fn_flags: u32 = 0;
        if (f := _.hooks.method_prefix_fn) { const pr = f(_.hooks.ctx, p); if (pr == null) return null; op = pr.?.op; fn_flags = pr.?.flags; } else return null;
        const tok = p.token();
        let key: Id = NONE; let key_flags: u32 = 0;
        if (tok == .PrivateName) { key = p.leaf(.PrivateName); }
        else if (f := _.hooks.property_key_fn) { const kr = f(_.hooks.ctx, p); if (kr == null) return null; key = kr.?.key; key_flags = kr.?.flags; }
        else return null;
        flags |= key_flags;
        const key_text = p.text(key);
        if (tok == .PrivateName) {
            const not_allowed = Flag.ACCESSIBILITY | Flag.ABSTRACT | Flag.DECLARE | Flag.OVERRIDE;
            if ((flags & not_allowed) != 0 || is_ambient || std.mem.eql(u8, key_text, "#constructor")) return null;
            if (!_.declarePrivateName(p, key, op, flags, first_name)) return null;
        } else if (tok == .Str && key_text.len >= 4) {
            const sub = key_text[1..4];
            if (std.mem.eql(u8, sub, "con") || std.mem.eql(u8, sub, "pro")) return null;
        } else if (tok == .Ident) {
            if (hasAll(flags, Flag.STATIC) && std.mem.eql(u8, key_text, "prototype")) return null;
        }
        if (p.eatSuffix(.Question)) {
            if (!p.requireTypescript() || op == .Get || op == .Set || tok == .Constructor) return null;
            flags |= Flag.OPTIONAL;
        }
        if (op == .Unknown && p.token() != .OpenParen && p.token() != .Lt) {
            if (tok == .Constructor) return null;
            return _.field(p, start_pos, key, flags, decs);
        }
        if ((flags & (Flag.READONLY | Flag.DECLARE)) != 0) return null;
        let mctx: u32 = Ctx.SUPER_MEMBER;
        let owner: Owner = .Method;
        if (tok == .Constructor) {
            if (op != .Unknown || (flags & ~Flag.ACCESSIBILITY) != 0 || decs != NONE) return null;
            op = .Constructor;
            owner = .Constructor;
            if (is_derived) mctx |= Ctx.SUPER_CALL;
        } else if (op == .Unknown) {
            op = .OpenParen;
        }
        let val_opt: Id? = null;
        if (f := _.hooks.method_value_fn) val_opt = f(_.hooks.ctx, p, op, fn_flags, mctx, owner);
        if (val_opt == null) return null;
        const value = val_opt.?;
        const func = p.node(value);
        if (op == .Constructor && (func.b != NONE || func.c != NONE)) return null;
        let param_has_dec = false;
        for (param_id of p.tree.list(func.params())) {
            if (p.node(param_id).d != NONE) { param_has_dec = true; break; }
        }
        if (param_has_dec && (func.d == NONE || (class_flags & Flag.DECLARATION) == 0)) return null;
        if (func.d == NONE) {
            const is_accessor = op == .Get || op == .Set;
            if (decs != NONE || fn_flags != 0 || tok == .PrivateName) return null;
            if (is_accessor && !is_ambient && !hasAll(flags, Flag.ABSTRACT)) return null;
            if (!p.semicolon()) return null;
        } else if (hasAll(flags, Flag.ABSTRACT)) return null;
        return p.add(.Method, op, flags, start_pos, [key, value, NONE, decs]);
    }

    /// Makes `id` end with the previous token, a semicolon on the same line.
    fn extendSpan(p: *Parser, id: Id): Id {
        const end_pos = p.lx.at.prev_end;
        p.unsureIf(end_pos > p.node(id).end + 1);
        const idx: usize = @intCast(id);
        let nodes = p.tree.nodes.sliceMut();
        if (idx < nodes.len) nodes[idx].end = end_pos;
        return id;
    }

    fn declarePrivateName(p: *Parser, key: Id, op: T, flags: u32, first_name: usize): bool {
        let kbits: u8 = if (op == .Get) GETTER else if (op == .Set) SETTER else (GETTER | SETTER);
        if ((flags & Flag.STATIC) != 0) kbits |= STATIC;
        const all_names = p.buffers.private_names.slice();
        if (first_name > all_names.len) return false;
        const declared = all_names[first_name..all_names.len];
        if (declared.len >= 200) return false;
        const key_text = p.text(key);
        for (entry of declared) {
            if (std.mem.eql(u8, p.slice(entry.name), key_text) && (kbits ^ entry.kind) != (GETTER | SETTER)) return false;
        }
        const knode = p.node(key);
        p.buffers.private_names.push(PrivateNameEntry{ name: Name{ start: knode.start, end: knode.end }, kind: kbits });
        return true;
    }

    fn field(*_, p: *Parser, start_pos: u32, key: Id, flags_in: u32, decs: Id): Id? {
        let flags = flags_in;
        const has_no_value = (flags & (Flag.ABSTRACT | Flag.DECLARE)) != 0 || p.has(Ctx.AMBIENT);
        if (p.token() == .Bang && !p.newlineBefore()) {
            if ((flags & (Flag.OPTIONAL | Flag.STATIC)) != 0 || has_no_value) return null;
            p.pass(.None, .Open);
            if (p.token() != .Colon) return null;
            flags |= Flag.DEFINITE;
        }
        let ty: Id = NONE;
        if (f := _.hooks.optional_type_annotation_fn) { const ty_opt = f(_.hooks.ctx, p); if (ty_opt == null) return null; ty = ty_opt.?; }
        let value: Id = NONE;
        if (p.eatInfix(.Eq)) {
            if ((flags & Flag.DEFINITE) != 0 || has_no_value) return null;
            const saved_ctx = p.ctx;
            p.ctx = Ctx.SUPER_MEMBER | Ctx.NEW_TARGET | Ctx.NO_ARGUMENTS | (p.ctx & Ctx.FOR_INIT);
            let val_opt: Id? = null;
            if (f := _.hooks.assignment_fn) val_opt = f(_.hooks.ctx, p);
            p.ctx = saved_ctx;
            if (val_opt == null) return null;
            value = val_opt.?;
        }
        if (!p.semicolon()) return null;
        p.oddIf(p.style.semicolons.isAsNeeded());
        return p.add(.Field, .Unknown, flags, start_pos, [key, ty, value, decs]);
    }
}
