// Source: bun-v1.5.0 src/format/js/settled/parser/types.rs | Eco: standalone
//! TypeScript type parsing for the settled JS formatter.

import tree_mod from "../tree.cp";
import pmod from "./mod.cp";

pub const Id = tree_mod.Id;
pub const NONE = tree_mod.NONE;
pub const K = tree_mod.K;
pub const T = tree_mod.TokenKind;
pub const Flag = tree_mod.Flag;
pub const Node = tree_mod.Node;
pub const Ctx = pmod.Ctx;
pub const Gap = pmod.Gap;
pub const Parser = pmod.Parser;

pub enum Owner: u8 { Function, Arrow, Method, Constructor, Signature }

pub struct KeyResult { key: Id = NONE, flags: u32 = 0 }
pub struct SignatureResult { type_params: Id = NONE, params: Id = NONE, return_type: Id = NONE }

pub type OptId = Id?;
pub type OptBool = bool?;
pub const ParamsFn = *const fn (*!?, *Parser, Gap, Owner) OptId;
pub const AddFnNodeFn = *const fn (*!?, *Parser, K, T, u32, u32, [4]Id, Id) Id;
pub const TemplateOfFn = *const fn (*!?, *Parser, K, bool, *TypesParser, TypeParseCb) OptId;
pub const PropKeyFn = *const fn (*!?, *Parser) KeyResult?;
pub const CheckAccessorFn = *const fn (*!?, *Parser, T, Id) bool;
pub const SignatureFn = *const fn (*!?, *Parser, Gap, Owner) SignatureResult?;
pub const IsFollowedByKeyFn = *const fn (*!?, *Parser) OptBool;
pub const TypeParseCb = *const fn (*TypesParser, *Parser) OptId;

pub struct TypesHooks {
    ctx: *!? = null,
    parameters_fn: ParamsFn? = null,
    add_function_fn: AddFnNodeFn? = null,
    template_of_fn: TemplateOfFn? = null,
    property_key_fn: PropKeyFn? = null,
    check_accessor_fn: CheckAccessorFn? = null,
    signature_fn: SignatureFn? = null,
    is_followed_by_key_fn: IsFollowedByKeyFn? = null,
}

pub fn isTypeKeyword(tok: T): bool {
    return switch (tok) {
        .Any, .Bigint, .Boolean, .Never, .Null, .Number, .Object,
        .String, .Symbol, .This, .Undefined, .UnknownWord, .Void => true,
        else => false,
    };
}

fn cbParseTy(tp: *TypesParser, p: *Parser): Id? { return tp.ty(p); }
fn cbParseTypeOp(tp: *TypesParser, p: *Parser): Id? { return tp.typeOperator(p); }
fn cbParseIntersection(tp: *TypesParser, p: *Parser): Id? {
    return tp.listOfTypes(p, .Intersection, .Amp, cbParseTypeOp);
}

fn lookNamedTupleElem(p: *Parser): bool {
    p.next();
    * = p.eat(.Question);
    return p.token() == .Colon;
}

fn lookMappedType(p: *Parser): bool {
    p.next();
    if (p.token() == .Plus || p.token() == .Minus) return true;
    * = p.eat(.Readonly);
    if (!p.eat(.OpenBracket) || !p.token().isWord()) return false;
    p.next();
    return p.token() == .In;
}

fn lookIndexSignature(p: *Parser): bool {
    p.next();
    if (!p.token().isWord()) return false;
    p.next();
    const tok = p.token();
    return tok == .Colon || tok == .Comma || tok == .Question;
}

pub struct TypesParser {
    hooks: TypesHooks = TypesHooks{},

    /// The name of a class, interface, alias, enum, namespace or type parameter.
    fn typeName(p: *Parser): Id? {
        if (p.token() != .Ident) return null;
        return p.leaf(.Ident);
    }

    fn optionalTypeAnnotation(*_, p: *Parser): Id? {
        if (!p.eatSeparator(.Colon)) return NONE;
        if (!p.requireTypescript()) return null;
        return _.ty(p);
    }

    fn typeInExpression(*_, p: *Parser): Id? {
        const ty_opt = _.ty(p);
        if (ty_opt == null) return null;
        // `a as B?`, `a as B!`
        if (p.token() == .Bang) return null;
        if (p.token() == .Question) {
            const next_tok = p.peek().token;
            const starts_type = next_tok.isIdentifier()
                || next_tok == .Str || next_tok == .Num || next_tok == .Null
                || next_tok == .OpenBrace || next_tok == .OpenBracket;
            if (!starts_type) return null;
        }
        return ty_opt;
    }

    fn ty(*_, p: *Parser): Id? {
        const tok = p.token();
        if (tok.isWord()) {
            const next_tok = p.peek().token;
            if (next_tok.endsExpression() || next_tok == .Gt || next_tok == .Eq || next_tok == .OpenBrace) {
                if (tok == .Ident) {
                    const name = p.leaf(.Ident);
                    return p.add1(.TypeRef, p.node(name).start, name);
                }
                if (isTypeKeyword(tok)) {
                    return p.leaf(.TypeKeyword);
                }
            }
        }
        if (!p.enter()) return null;
        const ty_opt = _.typeInner(p);
        if (ty_opt == null) return null;
        p.leave();
        return ty_opt;
    }

    fn typeInner(*_, p: *Parser): Id? {
        const start_pos = p.start();
        switch (p.token()) {
            .Lt => return _.functionType(p, start_pos, .Unknown, 0),
            .New => {
                p.next();
                return _.functionType(p, start_pos, .New, 0);
            },
            .Abstract => {
                if (!_.nextIs(p, .New)) return null;
                p.next();
                return _.functionType(p, start_pos, .New, Flag.ABSTRACT);
            },
            .OpenParen => {
                if (p.budget == 0) return null;
                const snap = p.snapshot();
                let params_opt: Id? = null;
                if (f := _.hooks.parameters_fn) params_opt = f(_.hooks.ctx, p, .Open, .Signature);
                if (params_opt != null && p.token() == .Arrow) {
                    return _.functionTypeRest(p, start_pos, .Unknown, 0, NONE, params_opt.?);
                }
                p.rewind(snap);
            },
            else => {},
        }
        const check_opt = _.unionType(p);
        if (check_opt == null) return null;
        const check = check_opt.?;
        if (p.token() != .Extends || p.has(Ctx.NO_CONDITIONAL_TYPE)) return check;
        if (p.newlineBefore()) return null;
        p.next();
        const saved_ctx = p.ctx;
        p.ctx = p.ctx | Ctx.NO_CONDITIONAL_TYPE | Ctx.INFER;
        const ext_opt = _.ty(p);
        p.ctx = saved_ctx;
        if (ext_opt == null) return null;
        if (!p.expect(.Question)) return null;
        const yes_opt = _.ty(p);
        if (yes_opt == null) return null;
        if (!p.expect(.Colon)) return null;
        const no_opt = _.ty(p);
        if (no_opt == null) return null;
        return p.add(.Conditional, .Unknown, 0, start_pos, [check, ext_opt.?, yes_opt.?, no_opt.?]);
    }

    fn nextIs(p: *Parser, tok: T): bool {
        p.next();
        return p.token() == tok && !p.newlineBefore();
    }

    fn functionType(*_, p: *Parser, start_pos: u32, op: T, flags: u32): Id? {
        const tp_opt = _.optionalTypeParameters(p, Flag.CONST);
        if (tp_opt == null) return null;
        let params_opt: Id? = null;
        if (f := _.hooks.parameters_fn) params_opt = f(_.hooks.ctx, p, .Open, .Signature);
        if (params_opt == null) return null;
        return _.functionTypeRest(p, start_pos, op, flags, tp_opt.?, params_opt.?);
    }

    fn functionTypeRest(*_, p: *Parser, start_pos: u32, op: T, flags: u32, type_params: Id, params: Id): Id? {
        if (!p.eatInfix(.Arrow)) return null;
        const ret_opt = _.returnType(p);
        if (ret_opt == null) return null;
        const ret = ret_opt.?;
        if (op == .New && p.kind(ret) == .Predicate) return null;
        const children: [4]Id = [NONE, type_params, ret, NONE];
        if (f := _.hooks.add_function_fn) {
            return f(_.hooks.ctx, p, .FnType, op, flags, start_pos, children, params);
        }
        return p.add(.FnType, op, flags, start_pos, children);
    }

    fn returnType(*_, p: *Parser): Id? {
        if (!p.requireTypescript()) return null;
        const start_pos = p.start();
        const tok = p.token();
        let flags: u32 = 0;
        if (tok == .Asserts) {
            p.next();
            if (p.newlineBefore()) return null;
            flags = Flag.ASSERTS;
        } else if (!(tok.isIdentifier() || tok == .This) || !_.isBeforeIs(p)) {
            return _.ty(p);
        }
        let name: Id = NONE;
        if (p.token() == .This) {
            name = p.leaf(.This);
        } else if (p.token() == .Is) {
            return null;
        } else {
            const b_opt = p.bindingName();
            if (b_opt == null) return null;
            name = b_opt.?;
        }
        let ret_ty: Id = NONE;
        if (p.token() == .Is) {
            if (p.newlineBefore()) return null;
            p.next();
            const t_opt = _.ty(p);
            if (t_opt == null) return null;
            ret_ty = t_opt.?;
        }
        return p.add(.Predicate, .Unknown, flags, start_pos, [name, ret_ty, NONE, NONE]);
    }

    fn isBeforeIs(p: *Parser): bool {
        const end_idx: usize = @intCast(p.lx.at.end);
        if (end_idx < p.lx.src.len) {
            const ch = p.lx.src[end_idx];
            if (ch == '<' || ch == '[' || ch == '.' || ch == ';' || ch == ',' || ch == ')') {
                return false;
            }
        }
        return p.peek().token == .Is;
    }

    fn unionType(*_, p: *Parser): Id? {
        return _.listOfTypes(p, .Union, .Bar, cbParseIntersection);
    }

    fn listOfTypes(*_, p: *Parser, k: K, separator: T, member: TypeParseCb): Id? {
        const start_pos = p.start();
        const has_leading = p.eat(separator);
        const first_opt = member(_, p);
        if (first_opt == null) return null;
        const first = first_opt.?;
        if (p.token() != separator) {
            return if (!has_leading) first else null;
        }
        const base = p.listBase();
        p.push(first);
        while (p.eatInfix(separator)) {
            const next_opt = member(_, p);
            if (next_opt == null) return null;
            p.push(next_opt.?);
        }
        const stack_slice = p.buffers.stack.slice();
        if (base > stack_slice.len) return null;
        let has_inter = false;
        for (it of stack_slice[base..stack_slice.len]) {
            if (p.kind(it) == .Intersection) { has_inter = true; break; }
        }
        p.oddIf(has_inter);
        return p.addList(k, 0, start_pos, base);
    }

    fn typeOperator(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const op = p.token();
        if (op == .Keyof || op == .Readonly || op == .Unique) {
            p.passKeyword();
            if (!p.enter()) return null;
            const operand_opt = _.typeOperator(p);
            if (operand_opt == null) return null;
            const operand = operand_opt.?;
            p.leave();
            p.oddIf(p.kind(operand) == .TypeOperator);
            const onode = p.node(operand);
            const is_bare = !onode.has(Flag.PARENS);
            if (op == .Readonly) {
                if (!((onode.kind == .ArrayType || onode.kind == .Tuple) && is_bare)) return null;
            } else if (op == .Unique) {
                if (!(onode.kind == .TypeKeyword && onode.op == .Symbol && is_bare)) return null;
            }
            return p.add(.TypeOperator, op, 0, start_pos, [operand, NONE, NONE, NONE]);
        }
        if (op == .Infer) {
            if (!p.has(Ctx.INFER)) return null;
            p.next();
            const param_start = p.start();
            const name_opt = _.typeName(p);
            if (name_opt == null) return null;
            let constraint: Id = NONE;
            if (p.eat(.Extends)) {
                const saved_ctx = p.ctx;
                p.ctx = p.ctx | Ctx.NO_CONDITIONAL_TYPE;
                const c_opt = _.ty(p);
                p.ctx = saved_ctx;
                if (c_opt == null) return null;
                constraint = c_opt.?;
                const is_certain = p.has(Ctx.NO_CONDITIONAL_TYPE) || p.token() != .Question;
                if (!is_certain) return null;
            }
            const param = p.add2(.TypeParam, param_start, name_opt.?, constraint);
            return p.add1(.Infer, start_pos, param);
        }
        const saved_ctx = p.ctx;
        p.ctx = p.ctx & ~Ctx.UNTIL_BRACKET;
        const res = _.postfixType(p);
        p.ctx = saved_ctx;
        return res;
    }

    fn postfixType(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const first_opt = _.primaryType(p);
        if (first_opt == null) return null;
        let cur = first_opt.?;
        let count: u32 = 0;
        while (p.token() == .OpenBracket && !p.newlineBefore()) {
            const ck = p.kind(cur);
            p.oddIf(ck == .TypeQuery || ck == .ImportType);
            p.pass(.None, .None);
            if (p.eatSuffix(.CloseBracket)) {
                cur = p.add1(.ArrayType, start_pos, cur);
            } else {
                const idx_opt = _.ty(p);
                if (idx_opt == null) return null;
                if (!p.eatSuffix(.CloseBracket)) return null;
                cur = p.add2(.IndexedAccess, start_pos, cur, idx_opt.?);
            }
            if (!p.addLink(&count)) return null;
        }
        return cur;
    }

    fn primaryType(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const tok = p.token();
        if (tok == .Ident) return _.typeReference(p);
        if (isTypeKeyword(tok)) {
            const id = p.leaf(.TypeKeyword);
            const nt = p.token();
            if (nt == .Dot || nt == .Lt || nt == .Is) return null;
            return id;
        }
        switch (tok) {
            .Str, .Num, .BigInt, .True, .False, .Minus => {
                let literal: Id = NONE;
                if (tok == .Str) {
                    const s_opt = p.string();
                    if (s_opt == null) return null;
                    literal = s_opt.?;
                } else if (tok == .Num) {
                    literal = p.leaf(.Num);
                } else if (tok == .BigInt) {
                    literal = p.leaf(.BigInt);
                } else if (tok == .Minus) {
                    if (!_.nextIs(p, .Num)) return null;
                    const num_id = p.leaf(.Num);
                    literal = p.add(.Unary, .Minus, 0, start_pos, [num_id, NONE, NONE, NONE]);
                } else {
                    literal = p.leaf(.Bool);
                }
                return p.add(.LiteralType, tok, 0, start_pos, [literal, NONE, NONE, NONE]);
            },
            .Template, .TemplateHead => {
                if (f := _.hooks.template_of_fn) {
                    return f(_.hooks.ctx, p, .TemplateType, false, _, cbParseTy);
                }
                return null;
            },
            .OpenBrace => {
                if (_.isMappedType(p)) return _.mappedType(p, start_pos);
                return _.typeMembers(p, .TypeLiteral);
            },
            .OpenBracket => return _.tuple(p, start_pos),
            .OpenParen => {
                p.next();
                const inner_opt = _.ty(p);
                if (inner_opt == null) return null;
                if (!p.expect(.CloseParen)) return null;
                p.flag(inner_opt.?, Flag.PARENS | Flag.ODD);
                return inner_opt;
            },
            .Typeof => {
                p.passKeyword();
                if (p.token() == .Import) return _.importType(p, start_pos, Flag.TYPEOF);
                if (!p.token().isIdentifier() && p.token() != .This) return null;
                const name_opt = _.entityName(p);
                if (name_opt == null) return null;
                const ta_opt = _.optionalTypeArguments(p);
                if (ta_opt == null) return null;
                return p.add2(.TypeQuery, start_pos, name_opt.?, ta_opt.?);
            },
            .Import => return _.importType(p, start_pos, 0),
            .Component, .Global, .Hook, .Module, .Namespace, .Require => return _.typeReference(p),
            else => return null,
        }
    }

    fn entityName(p: *Parser): Id? {
        const start_pos = p.start();
        const first_opt = p.word();
        if (first_opt == null) return null;
        let name = first_opt.?;
        let count: u32 = 0;
        while (p.eatBetween(.None, .Dot, .None)) {
            if (p.newlineBefore()) return null;
            const right_opt = p.word();
            if (right_opt == null) return null;
            name = p.add2(.QualifiedName, start_pos, name, right_opt.?);
            if (!p.addLink(&count)) return null;
        }
        return name;
    }

    fn typeReference(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const name_opt = _.entityName(p);
        if (name_opt == null) return null;
        const ta_opt = _.optionalTypeArguments(p);
        if (ta_opt == null) return null;
        return p.add2(.TypeRef, start_pos, name_opt.?, ta_opt.?);
    }

    /// At the `extends` of an interface or the `implements` of a class.
    fn heritage(*_, p: *Parser): bool {
        while (true) {
            p.next();
            if (p.token() != .Ident) return false;
            const ty_opt = _.typeReference(p);
            if (ty_opt == null) return false;
            p.push(ty_opt.?);
            if (p.token() != .Comma) return true;
        }
    }

    fn importType(*_, p: *Parser, start_pos: u32, flags: u32): Id? {
        p.next();
        if (!p.eatBetween(.None, .OpenParen, .None)) return null;
        const src_opt = p.string();
        if (src_opt == null) return null;
        if (!p.eatSuffix(.CloseParen)) return null;
        let name: Id = NONE;
        if (p.eatBetween(.None, .Dot, .None)) {
            const n_opt = _.entityName(p);
            if (n_opt == null) return null;
            name = n_opt.?;
        }
        const ta_opt = _.optionalTypeArguments(p);
        if (ta_opt == null) return null;
        return p.add(.ImportType, .Unknown, flags, start_pos, [src_opt.?, name, ta_opt.?, NONE]);
    }

    fn optionalTypeArguments(*_, p: *Parser): Id? {
        const tok = p.token();
        if (tok == .Lt && !p.newlineBefore()) return _.typeArguments(p);
        if (tok == .Shl) return null;
        return NONE;
    }

    fn typeArguments(*_, p: *Parser): Id? {
        if (!p.requireTypescript()) return null;
        const start_pos = p.start();
        const base = p.listBase();
        p.pass(.None, .None);
        if (!p.enter()) return null;
        const saved_ctx = p.ctx;
        p.ctx = p.ctx & ~Ctx.UNTIL_BRACKET;
        const flags_opt = _.commaTypeList(p, .Gt);
        p.ctx = saved_ctx;
        if (flags_opt == null) return null;
        p.leave();
        if (flags_opt.? != 0 || p.listBase() <= base) return null;
        return p.addList(.TypeArgs, 0, start_pos, base);
    }

    fn commaTypeList(*_, p: *Parser, close: T): u32? {
        if (p.eatSuffix(close)) return 0;
        while (true) {
            const id_opt = _.ty(p);
            if (id_opt == null) return null;
            p.push(id_opt.?);
            if (!p.eatSeparator(.Comma)) {
                return if (p.eatBetween(.None, close, .Open)) 0 else null;
            }
            if (p.eat(close)) {
                p.odd();
                return Flag.TRAILING_COMMA;
            }
        }
    }

    fn optionalTypeParameters(*_, p: *Parser, allowed_modifiers: u32): Id? {
        if (p.token() == .Lt) return _.typeParameters(p, allowed_modifiers);
        return NONE;
    }

    fn typeParameters(*_, p: *Parser, allowed_modifiers: u32): Id? {
        if (!p.requireTypescript()) return null;
        const start_pos = p.start();
        const base = p.listBase();
        p.next();
        let needs_default = false;
        let list_flags: u32 = 0;
        if (!p.eatSuffix(.Gt)) {
            while (true) {
                const p_start = p.start();
                let p_flags: u32 = 0;
                if (p.eat(.Const)) p_flags |= Flag.CONST;
                if (p.eat(.In)) p_flags |= Flag.IN;
                if (p.eat(.Out)) p_flags |= Flag.OUT;
                if ((p_flags & ~allowed_modifiers) != 0) return null;
                const name_opt = _.typeName(p);
                if (name_opt == null) return null;
                let constraint: Id = NONE;
                if (p.eat(.Extends)) {
                    const c_opt = _.ty(p);
                    if (c_opt == null) return null;
                    constraint = c_opt.?;
                }
                let default_ty: Id = NONE;
                if (p.eat(.Eq)) {
                    const d_opt = _.ty(p);
                    if (d_opt == null) return null;
                    default_ty = d_opt.?;
                }
                if (default_ty == NONE && needs_default) return null;
                needs_default = default_ty != NONE;
                const param_id = p.add(.TypeParam, .Unknown, p_flags, p_start, [name_opt.?, constraint, default_ty, NONE]);
                p.push(param_id);
                if (!p.eatSeparator(.Comma)) {
                    if (!p.eatBetween(.None, .Gt, .Open)) return null;
                    break;
                }
                if (p.eat(.Gt)) {
                    p.odd();
                    list_flags = Flag.TRAILING_COMMA;
                    break;
                }
            }
        }
        if (p.listBase() <= base) return null;
        return p.addList(.TypeParams, list_flags, start_pos, base);
    }

    fn tuple(*_, p: *Parser, start_pos: u32): Id? {
        const base = p.listBase();
        p.passPrefix();
        let is_after_optional = false;
        let list_flags: u32 = 0;
        if (!p.eatSuffix(.CloseBracket)) {
            while (true) {
                const e_start = p.start();
                let e_flags: u32 = if (p.eat(.DotDotDot)) Flag.REST else 0;
                const is_named = p.token().isWord() && p.lookAhead(lookNamedTupleElem);
                let elem_id: Id = NONE;
                if (is_named) {
                    const name_opt = p.bindingName();
                    if (name_opt == null) return null;
                    if (p.eatSuffix(.Question)) {
                        if (e_flags != 0) return null;
                        e_flags = Flag.OPTIONAL;
                    }
                    p.pass(.None, .Space);
                    const ty_opt = _.ty(p);
                    if (ty_opt == null) return null;
                    elem_id = p.add(.NamedElement, .Unknown, e_flags, e_start, [name_opt.?, ty_opt.?, NONE, NONE]);
                } else {
                    const ty_opt = _.ty(p);
                    if (ty_opt == null) return null;
                    const elem_ty = ty_opt.?;
                    if (e_flags != 0) {
                        elem_id = p.add1(.RestType, e_start, elem_ty);
                    } else if (p.eat(.Question)) {
                        p.odd();
                        e_flags = Flag.OPTIONAL;
                        const tnode = p.node(elem_ty);
                        const is_postfix = tnode.has(Flag.PARENS) || switch (tnode.kind) {
                            .TypeKeyword, .TypeRef, .ArrayType, .TypeLiteral,
                            .Tuple, .IndexedAccess, .TypeQuery => true,
                            else => false,
                        };
                        if (!is_postfix) return null;
                        elem_id = p.add1(.OptionalType, e_start, elem_ty);
                    } else {
                        elem_id = elem_ty;
                    }
                }
                if (e_flags == 0 && is_after_optional) return null;
                if (e_flags == Flag.OPTIONAL) is_after_optional = true;
                p.push(elem_id);
                if (!p.eatSeparator(.Comma)) {
                    if (!p.eatBetween(.None, .CloseBracket, .Open)) return null;
                    break;
                }
                if (p.eat(.CloseBracket)) {
                    p.odd();
                    list_flags = Flag.TRAILING_COMMA;
                    break;
                }
            }
        }
        return p.addList(.Tuple, list_flags, start_pos, base);
    }

    fn isMappedType(p: *Parser): bool { return p.lookAhead(lookMappedType); }

    fn mappedType(*_, p: *Parser, start_pos: u32): Id? {
        p.next();
        let op: T = .Unknown;
        let flags: u32 = 0;
        if (p.token() == .Plus || p.token() == .Minus) {
            op = p.token();
            if (!_.nextIs(p, .Readonly)) return null;
        }
        if (p.eat(.Readonly)) flags |= Flag.READONLY;
        if (!p.expect(.OpenBracket)) return null;
        const name_opt = _.typeName(p);
        if (name_opt == null) return null;
        if (!p.expect(.In)) return null;
        const constraint_opt = _.ty(p);
        if (constraint_opt == null) return null;
        let rename: Id = NONE;
        if (p.eat(.As)) {
            const r_opt = _.ty(p);
            if (r_opt == null) return null;
            rename = r_opt.?;
        }
        if (!p.expect(.CloseBracket)) return null;
        if (p.token() == .Plus) flags |= Flag.IN;
        else if (p.token() == .Minus) flags |= Flag.OUT;
        if ((flags & (Flag.IN | Flag.OUT)) != 0) {
            if (!_.nextIs(p, .Question)) return null;
        }
        if (p.eat(.Question)) flags |= Flag.OPTIONAL;
        if (!p.expect(.Colon)) return null;
        const val_ty_opt = _.ty(p);
        if (val_ty_opt == null) return null;
        * = p.eat(.Semicolon);
        if (!p.expect(.CloseBrace)) return null;
        return p.add(.Mapped, op, flags, start_pos, [name_opt.?, constraint_opt.?, rename, val_ty_opt.?]);
    }

    fn typeMembers(*_, p: *Parser, k: K): Id? {
        const start_pos = p.start();
        const base = p.listBase();
        if (p.token() != .OpenBrace) return null;
        p.passOpenBrace();
        let before_brace: Gap = .None;
        while (!p.eatBetween(before_brace, .CloseBrace, .Open)) {
            const member_opt = _.typeMember(p);
            if (member_opt == null) return null;
            p.push(member_opt.?);
            if (p.eatSeparator(.Semicolon)) {
                p.oddIf(p.token() == .CloseBrace);
            } else if (p.eat(.Comma)) {
                p.odd();
            } else {
                if (p.token() != .CloseBrace && !p.newlineBefore()) return null;
            }
            before_brace = p.style.inside_braces;
        }
        return p.addList(k, 0, start_pos, base);
    }

    fn typeMember(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const tok = p.token();
        if (tok == .New) {
            const pk = p.peek().token;
            if (pk == .OpenParen || pk == .Lt) p.next();
        }
        if (p.token() == .OpenParen || p.token() == .Lt) {
            const val_opt = _.bareSignature(p, .Open);
            if (val_opt == null) return null;
            return p.add(.CallSignature, tok, 0, start_pos, [NONE, val_opt.?, NONE, NONE]);
        }
        let op: T = .OpenParen;
        let flags: u32 = 0;
        if (tok == .Readonly || tok == .Get || tok == .Set) {
            let followed = false;
            if (f := _.hooks.is_followed_by_key_fn) {
                const f_opt = f(_.hooks.ctx, p);
                if (f_opt == null) return null;
                followed = f_opt.?;
            }
            if (followed) {
                p.passKeyword();
                if (tok == .Readonly) { flags = Flag.READONLY; } else { op = tok; }
            }
        }
        if (p.token() == .OpenBracket && _.isIndexSignature(p)) {
            if (op != .OpenParen) return null;
            return _.indexSignature(p, start_pos, flags);
        }
        let key: Id = NONE;
        let key_flags: u32 = 0;
        if (f := _.hooks.property_key_fn) {
            const kr_opt = f(_.hooks.ctx, p);
            if (kr_opt == null) return null;
            key = kr_opt.?.key;
            key_flags = kr_opt.?.flags;
        } else return null;
        if (key_flags != 0) {
            const knode = p.node(key);
            const is_name = (knode.kind == .Ident || knode.kind == .Dot) && !knode.has(Flag.CHAIN);
            if (!is_name) return null;
        }
        flags |= key_flags;
        if (p.eatSuffix(.Question)) {
            if (op != .OpenParen) return null;
            flags |= Flag.OPTIONAL;
        }
        if (p.token() == .OpenParen || p.token() == .Lt) {
            if ((flags & Flag.READONLY) != 0) return null;
            const val_opt = _.bareSignature(p, .None);
            if (val_opt == null) return null;
            if (f := _.hooks.check_accessor_fn) {
                if (!f(_.hooks.ctx, p, op, val_opt.?)) return null;
            }
            return p.add(.MethodSignature, op, flags, start_pos, [key, val_opt.?, NONE, NONE]);
        }
        if (op != .OpenParen || p.token() != .Colon) return null;
        const ty_opt = _.optionalTypeAnnotation(p);
        if (ty_opt == null) return null;
        return p.add(.PropertySignature, .Unknown, flags, start_pos, [key, ty_opt.?, NONE, NONE]);
    }

    fn bareSignature(*_, p: *Parser, before: Gap): Id? {
        const start_pos = p.start();
        if (f := _.hooks.signature_fn) {
            const sig_opt = f(_.hooks.ctx, p, before, .Signature);
            if (sig_opt == null) return null;
            const sig = sig_opt.?;
            const children: [4]Id = [NONE, sig.type_params, sig.return_type, NONE];
            if (af := _.hooks.add_function_fn) {
                return af(_.hooks.ctx, p, .Fn, .Unknown, 0, start_pos, children, sig.params);
            }
            return p.add(.Fn, .Unknown, 0, start_pos, children);
        }
        return null;
    }

    fn isIndexSignature(p: *Parser): bool { return p.lookAhead(lookIndexSignature); }

    fn indexSignature(*_, p: *Parser, start_pos: u32, flags: u32): Id? {
        if (!p.requireTypescript()) return null;
        p.next();
        const param_start = p.start();
        const name_opt = p.bindingName();
        if (name_opt == null) return null;
        if (!p.expect(.Colon)) return null;
        const key_opt = _.ty(p);
        if (key_opt == null) return null;
        const key = key_opt.?;
        const knode = p.node(key);
        const is_allowed = knode.op == .String || knode.op == .Number || knode.op == .Symbol;
        const valid_key = (knode.kind == .TypeKeyword && is_allowed)
            || (knode.kind == .TemplateType && knode.len > 1);
        if (!valid_key) return null;
        const param = p.add2(.Param, param_start, name_opt.?, key);
        if (!p.expect(.CloseBracket)) return null;
        if (!p.expect(.Colon)) return null;
        const val_ty_opt = _.ty(p);
        if (val_ty_opt == null) return null;
        return p.add(.IndexSignature, .Unknown, flags, start_pos, [param, val_ty_opt.?, NONE, NONE]);
    }
}
