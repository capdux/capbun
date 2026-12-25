// Source: bun-v1.5.0 src/sema/parser/parser/pattern.rs | Eco: standalone
//! Binding patterns (`parseIdentifierOrPattern`, array & object destructuring patterns).

pub type PatId = u32; pub type ExprId = u32; pub type Atom = u32; pub type ContextFlags = u32;
pub const PAT_NONE: PatId = 0xFFFF_FFFF; pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const ATOM_NONE: Atom = 0xFFFF_FFFF; pub const ATOM_EMPTY: Atom = 0;
pub const CTX_TYPE: ContextFlags = 1 << 0; pub const RARE_ODD_PRIVATE_NAME: u32 = 1 << 0;

pub enum Token: u8 { OpenBracket, CloseBracket, OpenBrace, CloseBrace, Comma, DotDotDot, Colon, BigInt, Other }
pub enum ListKind: u8 { ArrayBindingElements, ObjectBindingElements }
pub enum NameKind: u8 { Identifier, StringLiteral, NumericLiteral, Computed, Private }
pub struct Span { start: u32 = 0, len: u32 = 0 }
pub struct TextRange { start: u32 = 0, end: u32 = 0 }
pub union(enum) PropKey { None, Name: Atom, Private: Atom, Computed: ExprId }
pub union(enum) PatKind { Ident: Atom, Missing, Array: Span, Object: Span }
pub struct PatElem { pat: PatId, default_expr: ExprId, is_rest: bool, start: u32, end: u32 }
pub struct PatProp {
    key: PropKey, name_kind: NameKind, value: PatId, default_expr: ExprId,
    is_rest: bool, pos: u32, key_pos: u32, end: u32,
}
pub struct MissingIdentResult { name: Atom, pos: u32 }
pub struct PropNameResult { key: PropKey, name_kind: NameKind, key_pos: u32 }

/// Standalone parser hooks mirroring `Parser<'_, GENERAL>` binding pattern methods.
pub struct PatternParser {
    ctx: *!? = null,
    token_fn: *const fn (*!?) Token,
    peek_fn: *const fn (*!?) Token,
    pos_fn: *const fn (*!?) u32,
    full_start_fn: *const fn (*!?) u32,
    prev_end_fn: *const fn (*!?) u32,
    lx_atom_fn: *const fn (*!?) Atom,
    lx_start_fn: *const fn (*!?) u32,
    lx_end_fn: *const fn (*!?) u32,
    lx_text_fn: *const fn (*!?) []const u8,
    next_fn: *const fn (*!?),
    next_after_name_fn: *const fn (*!?),
    eat_fn: *const fn (*!?, Token) bool,
    expect_fn: *const fn (*!?, Token) bool,
    is_binding_identifier_fn: *const fn (*!?) bool,
    is_too_deep_fn: *const fn (*!?) bool,
    recovers_fn: *const fn (*!?) bool,
    has_context_fn: *const fn (*!?, ContextFlags) bool,
    disallow_in_if_cleared_fn: *const fn (*!?) ContextFlags,
    enter_context_fn: *const fn (*!?, ContextFlags, ContextFlags) ContextFlags,
    restore_context_fn: *const fn (*!?, ContextFlags),
    enter_list_fn: *const fn (*!?, ListKind) u32,
    leave_list_fn: *const fn (*!?, u32),
    is_in_list_fn: *const fn (*!?, Token) bool,
    is_at_element_fn: *const fn (*!?, ListKind) bool,
    continues_without_comma_fn: *const fn (*!?, ListKind, u32) bool,
    note_identifier_fn: *const fn (*!?, Atom, u32),
    missing_identifier_fn: *const fn (*!?, u32, u32) MissingIdentResult,
    add_pat_fn: *const fn (*!?, PatKind, u32, u32) PatId,
    pat_pos_fn: *const fn (*!?, PatId) u32?,
    pat_elems_len_fn: *const fn (*!?) usize,
    pat_elems_push_fn: *const fn (*!?, PatElem),
    take_pat_elems_fn: *const fn (*!?, usize) Span,
    pat_props_len_fn: *const fn (*!?) usize,
    pat_props_push_fn: *const fn (*!?, PatProp),
    take_pat_props_fn: *const fn (*!?, usize) Span,
    optional_initializer_fn: *const fn (*!?) ExprId,
    property_name_fn: *const fn (*!?) PropNameResult,
    flag_early_error_fn: *const fn (*!?, u32, TextRange),
    or_rare_syntax_fn: *const fn (*!?, u32),
    bigint_atom_fn: *const fn (*!?, []const u8) Atom,

    /// `parseIdentifierOrPattern`
    fn identifier_or_pattern(*_): PatId {
        return switch (_.token_fn(_.ctx)) {
            .OpenBracket => _.array_binding_pattern(),
            .OpenBrace => _.object_binding_pattern(),
            else => _.binding_identifier(),
        };
    }

    /// `parseBindingIdentifier`
    fn binding_identifier(*_): PatId {
        if (!_.is_binding_identifier_fn(_.ctx)) return _.missing_binding_identifier(0);
        const name = _.lx_atom_fn(_.ctx);
        const start = _.lx_start_fn(_.ctx);
        const end = _.lx_end_fn(_.ctx);
        _.note_identifier_fn(_.ctx, name, start);
        const pat = _.add_pat_fn(_.ctx, PatKind{ Ident: name }, start, end);
        _.next_after_name_fn(_.ctx);
        return pat;
    }

    /// `parseBindingIdentifierWithDiagnostic`, at a token that isn't a binding identifier.
    fn missing_binding_identifier(*_, code_of_private_name: u32): PatId {
        const full = _.full_start_fn(_.ctx);
        const end = _.lx_end_fn(_.ctx);
        const missing = _.missing_identifier_fn(_.ctx, 0, code_of_private_name);
        if (missing.name == ATOM_NONE) return PAT_NONE;
        if (missing.name == ATOM_EMPTY) {
            return _.add_pat_fn(_.ctx, PatKind{ Ident: missing.name }, full, full);
        }
        return _.add_pat_fn(_.ctx, PatKind{ Ident: missing.name }, missing.pos, end);
    }

    /// `parseArrayBindingPattern`
    fn array_binding_pattern(*_): PatId {
        if (_.is_too_deep_fn(_.ctx)) return PAT_NONE;
        const start = _.pos_fn(_.ctx);
        _.next_fn(_.ctx);
        const saved = _.enter_context_fn(_.ctx, 0, _.disallow_in_if_cleared_fn(_.ctx));
        const base = _.pat_elems_len_fn(_.ctx);
        const lists = _.enter_list_fn(_.ctx, .ArrayBindingElements);
        while (_.is_in_list_fn(_.ctx, .CloseBracket) && _.is_at_element_fn(_.ctx, .ArrayBindingElements)) {
            const element = _.full_start_fn(_.ctx);
            if (_.token_fn(_.ctx) == .Comma) {
                const comma = _.pos_fn(_.ctx);
                const full = _.full_start_fn(_.ctx);
                const pat = _.add_pat_fn(_.ctx, .Missing, comma, full);
                _.pat_elems_push_fn(_.ctx, PatElem{ pat: pat, default_expr: EXPR_NONE, is_rest: false, start: comma, end: full });
            } else {
                const elem_start = _.pos_fn(_.ctx);
                const is_rest = _.eat_fn(_.ctx, .DotDotDot);
                const pat = _.identifier_or_pattern();
                const default_expr = _.optional_initializer_fn(_.ctx);
                _.pat_elems_push_fn(_.ctx, PatElem{ pat: pat, default_expr: default_expr, is_rest: is_rest, start: elem_start, end: _.prev_end_fn(_.ctx) });
                if (is_rest && _.token_fn(_.ctx) == .Comma && _.peek_fn(_.ctx) == .CloseBracket) {
                    _.flag_early_error_fn(_.ctx, 1013, TextRange{ start: _.lx_start_fn(_.ctx), end: _.lx_end_fn(_.ctx) });
                }
            }
            if (!_.eat_fn(_.ctx, .Comma) && !_.continues_without_comma_fn(_.ctx, .ArrayBindingElements, element)) break;
        }
        _.leave_list_fn(_.ctx, lists);
        _.restore_context_fn(_.ctx, saved);
        * = _.expect_fn(_.ctx, .CloseBracket);
        const elements = _.take_pat_elems_fn(_.ctx, base);
        return _.add_pat_fn(_.ctx, PatKind{ Array: elements }, start, _.prev_end_fn(_.ctx));
    }

    /// `parseObjectBindingPattern`
    fn object_binding_pattern(*_): PatId {
        if (_.is_too_deep_fn(_.ctx)) return PAT_NONE;
        const start = _.pos_fn(_.ctx);
        _.next_fn(_.ctx);
        const saved = _.enter_context_fn(_.ctx, 0, _.disallow_in_if_cleared_fn(_.ctx));
        const base = _.pat_props_len_fn(_.ctx);
        const lists = _.enter_list_fn(_.ctx, .ObjectBindingElements);
        while (_.is_in_list_fn(_.ctx, .CloseBrace) && _.is_at_element_fn(_.ctx, .ObjectBindingElements)) {
            const element = _.full_start_fn(_.ctx);
            const pos = _.pos_fn(_.ctx);
            let property: PatProp = undefined;
            if (!_.eat_fn(_.ctx, .DotDotDot)) {
                property = _.object_binding_element(pos);
            } else if (_.recovers_fn(_.ctx)) {
                property = _.rest_binding_element(pos);
            } else {
                const key_pos = _.pos_fn(_.ctx);
                const value = _.binding_identifier();
                property = PatProp{
                    key: .None, name_kind: .Identifier, value: value, default_expr: EXPR_NONE,
                    is_rest: true, pos: pos, key_pos: key_pos, end: _.prev_end_fn(_.ctx),
                };
            }
            _.pat_props_push_fn(_.ctx, property);
            if (!_.eat_fn(_.ctx, .Comma)) {
                if (_.continues_without_comma_fn(_.ctx, .ObjectBindingElements, element)) continue;
                break;
            }
            if (property.is_rest && _.token_fn(_.ctx) == .CloseBrace) {
                const prev_end = _.prev_end_fn(_.ctx);
                _.flag_early_error_fn(_.ctx, 1013, TextRange{ start: prev_end - 1, end: prev_end });
            }
        }
        _.leave_list_fn(_.ctx, lists);
        _.restore_context_fn(_.ctx, saved);
        * = _.expect_fn(_.ctx, .CloseBrace);
        const properties = _.take_pat_props_fn(_.ctx, base);
        return _.add_pat_fn(_.ctx, PatKind{ Object: properties }, start, _.prev_end_fn(_.ctx));
    }

    /// `parseObjectBindingElement`, after its `...` if it has one. `pos`: start of its first token.
    fn object_binding_element(*_, pos: u32): PatProp {
        const is_identifier = _.is_binding_identifier_fn(_.ctx);
        let bigint_text: ([]const u8)? = null;
        if (_.token_fn(_.ctx) == .BigInt) bigint_text = _.lx_text_fn(_.ctx);
        const name_end = _.lx_end_fn(_.ctx);
        const prop_name = _.property_name_fn(_.ctx);
        let key = prop_name.key;
        let name_kind = prop_name.name_kind;
        const key_pos = prop_name.key_pos;
        switch (key) {
            .Private => _.or_rare_syntax_fn(_.ctx, RARE_ODD_PRIVATE_NAME),
            else => {},
        }
        if (name_kind == .StringLiteral && _.has_context_fn(_.ctx, CTX_TYPE)) name_kind = .Identifier;
        if (text := bigint_text) key = PropKey{ Name: _.bigint_atom_fn(_.ctx, text) };
        let value: PatId = PAT_NONE;
        if (is_identifier && _.token_fn(_.ctx) != .Colon) {
            switch (key) {
                .Name name => {
                    _.note_identifier_fn(_.ctx, name, key_pos);
                    value = _.add_pat_fn(_.ctx, PatKind{ Ident: name }, key_pos, name_end);
                }
                else => value = PAT_NONE,
            }
        } else {
            * = _.expect_fn(_.ctx, .Colon);
            value = _.identifier_or_pattern();
        }
        const default_expr = _.optional_initializer_fn(_.ctx);
        return PatProp{
            key: key, name_kind: name_kind, value: value, default_expr: default_expr,
            is_rest: false, pos: pos, key_pos: key_pos, end: _.prev_end_fn(_.ctx),
        };
    }

    /// `object_binding_element` after `...`, where grammar check reports property name or initializer.
    fn rest_binding_element(*_, pos: u32): PatProp {
        const is_identifier = _.is_binding_identifier_fn(_.ctx);
        let property = _.object_binding_element(pos);
        property.is_rest = true;
        if (is_identifier) {
            if (pat_pos := _.pat_pos_fn(_.ctx, property.value)) {
                if (pat_pos == property.key_pos) property.key = .None;
            }
        }
        return property;
    }
}
