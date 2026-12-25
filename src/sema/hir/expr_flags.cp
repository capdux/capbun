// Source: bun-v1.5.0 src/sema/hir/expr_flags.rs | Eco: standalone
//! Per-expression flags, template parts, member key extraction, and type assertion unwrapping.

pub type Atom = u32;
pub type ExprId = u32;

pub const ATOM_NONE: Atom = 0;
pub const FAR_IN_BRACKETS: u16 = 0xFFFF;

pub struct ExprFlags {
    bits: u16 = 0,
    static const PARENTHESIZED: u16 = 1 << 0;
    static const BRACKET_ACCESS: u16 = 1 << 1;
    static const OPTIONAL_CHAIN_LINK: u16 = 1 << 2;
    static const PRIVATE_NAME: u16 = 1 << 3;
    static const TEMPLATE_LITERAL: u16 = 1 << 4;
    static const RESOLVED_AT_RUNTIME: u16 = 1 << 5;
    static const PASSED_LITERAL: u16 = 1 << 6;
    static const REPLACED_BY_PARSER: u16 = 1 << 7;
    static const WRITTEN_FOR_DEFINE: u16 = 1 << 8;

    static fn empty(): ExprFlags { return ExprFlags{ bits: 0 }; }
    static fn of(bits: u16): ExprFlags { return ExprFlags{ bits: bits }; }
    fn contains(mask: u16): bool { return (_.bits & mask) == mask; }
    fn intersects(mask: u16): bool { return (_.bits & mask) != 0; }
    fn union_with(other: ExprFlags): ExprFlags { return ExprFlags{ bits: _.bits | other.bits }; }
}

pub struct TemplatePart { cooked: Atom? = null, raw: Atom = 0 }
pub struct TemplatePartStart { expr: ExprId, start: u32 }
pub struct JsxAttrText { expr: ExprId, text: Atom }
pub union(enum) MemberKey { Name: Atom, PrivateName: Atom, Computed: ExprId }
pub struct MemberAccess { obj: ExprId, key: MemberKey }
pub enum Chain: u8 { No, Start, Continue }
pub struct DotExpr { obj: ExprId, name: Atom, chain: Chain, name_before_end: u16 }
pub struct IndexExpr { obj: ExprId, index: ExprId, chain: Chain }
pub struct TemplateExpr { expr_count: u32, first_text: Atom }

pub union(enum) ExprKind {
    Dot: DotExpr,
    Index: IndexExpr,
    PrivateIdentifier: Atom,
    Template: TemplateExpr,
    String: Atom,
    As: ExprId,
    Satisfies: ExprId,
    AsConst: ExprId,
    NonNull: ExprId,
    Instantiation: ExprId,
    Other: void,
}

pub struct Expr { kind: ExprKind = .Other, pos: u32 = 0, end: u32 = 0 }

pub fn chain_flags(chain: Chain): ExprFlags {
    return match (chain) {
        .Start => ExprFlags.of(ExprFlags.OPTIONAL_CHAIN_LINK),
        .No, .Continue => ExprFlags.empty(),
    };
}

pub fn kind_flags(kind: ExprKind): ExprFlags {
    return match (kind) {
        .Dot d => chain_flags(d.chain),
        .Index ix => ExprFlags.of(ExprFlags.BRACKET_ACCESS).union_with(chain_flags(ix.chain)),
        .PrivateIdentifier _ => ExprFlags.of(ExprFlags.PRIVATE_NAME),
        else => ExprFlags.empty(),
    };
}

fn is_ascii_bytes(bytes: []const u8): bool {
    for (b of bytes) if (b >= 0x80) return false;
    return true;
}

pub struct FileExprView {
    exprs: []const Expr = [],
    flags: []const ExprFlags = [],
    template_part_starts: []const TemplatePartStart = [],
    all_template_parts: []const TemplatePart = [],
    jsx_attribute_texts: []const JsxAttrText = [],
    is_js_file: bool = false,

    fn expr_flags(e: ExprId): ExprFlags {
        const idx = usize(e);
        return if (idx < _.flags.len) _.flags[idx] else ExprFlags.empty();
    }
    fn template_part_count(template: ExprId): usize {
        const idx = usize(template);
        if (idx < _.exprs.len) {
            return match (_.exprs[idx].kind) {
                .Template t => usize(t.expr_count) + 1,
                else => 1,
            };
        }
        return 1;
    }
    fn template_parts(template: ExprId): []const TemplatePart {
        let lo: usize = 0;
        let hi: usize = _.template_part_starts.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.template_part_starts[mid].expr;
            if (cur < template) lo = mid + 1
            else if (cur > template) hi = mid
            else {
                const first = usize(_.template_part_starts[mid].start);
                const count = _.template_part_count(template);
                if (first + count <= _.all_template_parts.len) return _.all_template_parts[first .. first + count];
                break;
            }
        }
        let empty: [0]TemplatePart = undefined;
        return empty[0..0];
    }
    fn index_member_key(index: ExprId): MemberKey {
        const idx = usize(index);
        if (idx < _.exprs.len) {
            return match (_.exprs[idx].kind) {
                .String text => MemberKey{ Name: text },
                .Template t => if (t.expr_count == 0) MemberKey{ Name: t.first_text } else MemberKey{ Computed: index },
                else => MemberKey{ Computed: index },
            };
        }
        return MemberKey{ Computed: index };
    }
    fn member_key(e: ExprId): MemberAccess? {
        const idx = usize(e);
        if (idx >= _.exprs.len) return null;
        return match (_.exprs[idx].kind) {
            .Dot d => if (_.expr_flags(e).contains(ExprFlags.PRIVATE_NAME))
                MemberAccess{ obj: d.obj, key: MemberKey{ PrivateName: d.name } }
            else
                MemberAccess{ obj: d.obj, key: MemberKey{ Name: d.name } },
            .Index ix => MemberAccess{ obj: ix.obj, key: _.index_member_key(ix.index) },
            else => null,
        };
    }
    fn written_kind(e: ExprId): ExprKind {
        const kind = _.exprs[usize(e)].kind;
        return match (kind) {
            .Dot d => if (d.name_before_end == FAR_IN_BRACKETS)
                ExprKind{ Index: IndexExpr{ obj: d.obj, index: e - 1, chain: d.chain } }
            else
                kind,
            else => kind,
        };
    }
    fn checked_kind(e: ExprId): ExprKind {
        const kind = _.exprs[usize(e)].kind;
        return match (kind) {
            .Dot d => if (d.name_before_end == FAR_IN_BRACKETS && !_.is_js_file) _.written_kind(e) else kind,
            else => kind,
        };
    }
    fn is_written_in_brackets(e: ExprId): bool { return _.expr_flags(e).contains(ExprFlags.BRACKET_ACCESS); }
    fn is_replaced_by_parser(e: ExprId): bool {
        return _.expr_flags(e).intersects(ExprFlags.REPLACED_BY_PARSER | ExprFlags.WRITTEN_FOR_DEFINE);
    }
    fn ends_before(value: ExprId, name: ExprId): bool {
        return value < name &&
            (!_.expr_flags(name).contains(ExprFlags.WRITTEN_FOR_DEFINE) ||
                _.exprs[usize(value)].end <= _.exprs[usize(name)].pos);
    }
    fn is_name_resolved_by_transpiler(access: ExprId, name: []const u8): bool {
        match (_.exprs[usize(access)].kind) {
            .Index ix => { if (_.expr_flags(ix.index).contains(ExprFlags.PASSED_LITERAL)) return false; },
            else => {},
        }
        return !_.is_written_in_brackets(access) || is_ascii_bytes(name);
    }
    fn jsx_attribute_text(value: ExprId): Atom {
        let lo: usize = 0;
        let hi: usize = _.jsx_attribute_texts.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.jsx_attribute_texts[mid].expr;
            if (cur < value) lo = mid + 1 else if (cur > value) hi = mid else return _.jsx_attribute_texts[mid].text;
        }
        const idx = usize(value);
        if (idx < _.exprs.len) {
            return match (_.exprs[idx].kind) { .String text => text, else => ATOM_NONE };
        }
        return ATOM_NONE;
    }
    fn type_assertion_operand(e: ExprId): ExprId? {
        const idx = usize(e);
        if (idx >= _.exprs.len) return null;
        return match (_.exprs[idx].kind) {
            .As expr => expr,
            .Satisfies expr => expr,
            .AsConst expr => expr,
            .NonNull expr => expr,
            .Instantiation expr => expr,
            else => null,
        };
    }
    fn skip_type_assertions(start: ExprId): ExprId {
        let cur = start;
        while (op := _.type_assertion_operand(cur)) cur = op;
        return cur;
    }
}

pub struct FileBuilderFlags {
    exprs: []Expr = [],
    flags: []ExprFlags = [],
    len_val: usize = 0,

    fn add_flags(*_, e: ExprId, added: ExprFlags) {
        _.flags[usize(e)] = _.flags[usize(e)].union_with(added);
    }
    fn pop_expr(*_): Expr? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return _.exprs[_.len_val];
    }
}
