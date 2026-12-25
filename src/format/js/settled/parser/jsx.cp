// Source: bun-v1.5.0 src/format/js/settled/parser/jsx.rs | Eco: standalone
//! JSX parsing for the settled JS formatter.
import tree from "../tree.cp";

pub const Id = tree.Id; pub const NONE = tree.NONE; pub const K = tree.K;
pub const T = tree.TokenKind; pub const Flag = tree.Flag; pub const Node = tree.Node;

pub enum JsxNameKind: u8 { Attribute, Tag }
/// What the lexer reads around a tag or a `{..}`.
pub enum JsxContext: u8 { Children, Code }
pub enum Gap: u8 { None, Space, Open }
pub enum AttributePosition: u8 { Auto, Multiline }

pub struct JsxStyle { attribute_position: AttributePosition = .Auto, jsx_quote: u8 = '"' }
pub struct LexerCursor {
    src: []const u8 = "", token: T = .Unknown, start: u32 = 0, end: u32 = 0,
    prev_end: u32 = 0, wasted: usize = 0, markup_depth: u32 = 0,
}

pub const VoidFn = *const fn (*!?) void; pub const BoolFn = *const fn (*!?) bool;
pub const OptIdFn = *const fn (*!?) Id?; pub const UsizeFn = *const fn (*!?) usize;
pub const PushFn = *const fn (*!?, Id) void; pub const PassFn = *const fn (*!?, Gap, Gap) void;
pub const EatBetweenFn = *const fn (*!?, Gap, T, Gap) bool; pub const ExpectTokenFn = *const fn (*!?, T) bool;
pub const OddIfFn = *const fn (*!?, bool) void; pub const FlagFn = *const fn (*!?, Id, u32) void;
pub const NodeFn = *const fn (*!?, Id) Node; pub const KindFn = *const fn (*!?, Id) K;
pub const TextFn = *const fn (*!?, Id) []const u8; pub const LeafFn = *const fn (*!?, K) Id;
pub const AddFn = *const fn (*!?, K, T, u32, u32, [4]Id) Id;
pub const Add1Fn = *const fn (*!?, K, u32, Id) Id; pub const Add2Fn = *const fn (*!?, K, u32, Id, Id) Id;
pub const TakeListFn = *const fn (*!?, Id, usize) Id?; pub const CheckAttrFn = *const fn (*!?, Id) bool;
pub const BracketCb = *const fn (*JsxParser) Id?; pub const InBracketsFn = *const fn (*!?, *JsxParser, BracketCb) Id?;

pub struct JsxParserHooks {
    ctx: *!? = null,
    enter_fn: BoolFn? = null, leave_fn: VoidFn? = null, next_fn: VoidFn? = null,
    next_jsx_child_fn: VoidFn? = null, next_jsx_attr_value_fn: VoidFn? = null, rescan_jsx_name_fn: VoidFn? = null,
    pass_fn: PassFn? = null, pass_prefix_fn: VoidFn? = null,
    eat_between_fn: EatBetweenFn? = null, eat_suffix_fn: ExpectTokenFn? = null, expect_fn: ExpectTokenFn? = null,
    in_brackets_fn: InBracketsFn? = null, type_arguments_fn: OptIdFn? = null,
    spread_argument_fn: OptIdFn? = null, assignment_fn: OptIdFn? = null, check_classes_fn: CheckAttrFn? = null,
    odd_fn: VoidFn? = null, odd_if_fn: OddIfFn? = null, flag_fn: FlagFn? = null,
    node_fn: NodeFn? = null, kind_fn: KindFn? = null, text_fn: TextFn? = null,
    leaf_fn: LeafFn? = null, leaf_without_next_fn: LeafFn? = null,
    add_fn: AddFn? = null, add1_fn: Add1Fn? = null, add2_fn: Add2Fn? = null,
    list_base_fn: UsizeFn? = null, push_fn: PushFn? = null, take_list_fn: TakeListFn? = null,
}

fn jsxElementInCode(p: *JsxParser): Id? { return p.jsxElement(.Code); }

pub struct JsxParser {
    lx: LexerCursor = LexerCursor{}, style: JsxStyle = JsxStyle{},
    budget: usize = 0, has_tailwind: bool = false, hooks: JsxParserHooks = JsxParserHooks{},

    fn token(): T { return _.lx.token; }
    fn start(): u32 { return _.lx.start; }
    fn listBase(): usize { if (f := _.hooks.list_base_fn) return f(_.hooks.ctx); return 0; }
    fn node(id: Id): Node { if (f := _.hooks.node_fn) return f(_.hooks.ctx, id); return tree.NODE_NONE; }
    fn kind(id: Id): K { if (f := _.hooks.kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn text(id: Id): []const u8 { if (f := _.hooks.text_fn) return f(_.hooks.ctx, id); return ""; }
    fn eatBetween(*_, a: Gap, t: T, b: Gap): bool { if (f := _.hooks.eat_between_fn) return f(_.hooks.ctx, a, t, b); return false; }
    fn eatSuffix(*_, t: T): bool { if (f := _.hooks.eat_suffix_fn) return f(_.hooks.ctx, t); return false; }
    fn takeList(*_, id: Id, base: usize): Id? { if (f := _.hooks.take_list_fn) return f(_.hooks.ctx, id, base); return id; }
    fn add1(*_, k: K, s: u32, a: Id): Id { if (f := _.hooks.add1_fn) return f(_.hooks.ctx, k, s, a); return NONE; }
    fn add2(*_, k: K, s: u32, a: Id, b: Id): Id { if (f := _.hooks.add2_fn) return f(_.hooks.ctx, k, s, a, b); return NONE; }

    fn jsxExpression(*_): Id? {
        _.lx.markup_depth += 1;
        let id_opt: Id? = null;
        if (f := _.hooks.in_brackets_fn) { id_opt = f(_.hooks.ctx, _, jsxElementInCode); } else { id_opt = _.jsxElement(.Code); }
        _.lx.markup_depth -= 1;
        if (id_opt == null) return null;
        // Adjacent elements, or something that only looks like them.
        const tok = _.token();
        if (tok == .Lt || tok == .Shl || tok == .LtEq || tok == .Gt) return null;
        return id_opt;
    }

    /// At the `<`.
    fn jsxElement(*_, outer: JsxContext): Id? {
        if (f := _.hooks.enter_fn) { if (!f(_.hooks.ctx)) return null; }
        const start_pos = _.start();
        const opening_opt = _.jsxOpening(outer); if (opening_opt == null) return null;
        const opening = opening_opt.?; const base = _.listBase(); let closing: Id = NONE;
        if (!_.node(opening).has(Flag.SELF_CLOSING)) {
            if (!_.jsxChildren()) return null;
            if (f := _.hooks.next_fn) f(_.hooks.ctx);
            if (f := _.hooks.expect_fn) { if (!f(_.hooks.ctx, .Slash)) return null; }
            const name = _.node(opening).a;
            if (name != NONE) {
                const close_opt = _.jsxName(.Tag); if (close_opt == null) return null;
                closing = close_opt.?;
                if (!std.mem.eql(u8, _.text(closing), _.text(name))) return null;
            }
            if (_.token() != .Gt) return null;
            _.leaveJsx(outer);
        }
        if (f := _.hooks.leave_fn) f(_.hooks.ctx);
        if (f := _.hooks.odd_fn) f(_.hooks.ctx);
        return _.takeList(_.add2(.Jsx, start_pos, opening, closing), base);
    }

    fn leaveJsx(*_, next_ctx: JsxContext) {
        if (next_ctx == .Children) { if (f := _.hooks.next_jsx_child_fn) f(_.hooks.ctx); }
        else { if (f := _.hooks.pass_fn) f(_.hooks.ctx, .None, .Open); }
    }

    fn jsxOpening(*_, outer: JsxContext): Id? {
        const start_pos = _.start(); const base = _.listBase();
        if (f := _.hooks.pass_prefix_fn) f(_.hooks.ctx);
        let name: Id = NONE; let type_args: Id = NONE; let flags: u32 = 0;
        if (_.token() != .Gt) {
            const name_opt = _.jsxName(.Tag); if (name_opt == null) return null;
            name = name_opt.?;
            if (_.token() == .Lt) {
                let ta_opt: Id? = null;
                if (f := _.hooks.type_arguments_fn) { ta_opt = f(_.hooks.ctx); }
                if (ta_opt == null) return null;
                type_args = ta_opt.?;
            }
            while (_.token() != .Gt && _.token() != .Slash) {
                const attr_opt = _.jsxAttribute(); if (attr_opt == null) return null;
                if (f := _.hooks.push_fn) f(_.hooks.ctx, attr_opt.?);
            }
            const is_multi = _.style.attribute_position == .Multiline && _.listBase() > base + 1;
            if (f := _.hooks.odd_if_fn) f(_.hooks.ctx, is_multi);
            if (_.eatBetween(.Space, .Slash, .None)) { flags = Flag.SELF_CLOSING; if (_.token() != .Gt) return null; }
        }
        _.leaveJsx(if (flags == 0) .Children else outer);
        const children: [4]Id = [ name, type_args, NONE, NONE ];
        let id: Id = NONE;
        if (f := _.hooks.add_fn) { id = f(_.hooks.ctx, .JsxOpening, .Unknown, flags, start_pos, children); }
        return _.takeList(id, base);
    }

    /// `a`, `a-b`, and in a tag `a.b.c`, as one node.
    fn jsxName(*_, name_kind: JsxNameKind): Id? {
        const start_pos = _.start(); const first = _.token();
        if (!first.isWord() || (name_kind == .Tag && first == .Const)) return null;
        const plain_end = _.lx.end;
        if (f := _.hooks.rescan_jsx_name_fn) f(_.hooks.ctx);
        const has_hyphen = _.lx.end != plain_end;
        if (name_kind == .Attribute) { if (f := _.hooks.leaf_without_next_fn) return f(_.hooks.ctx, .JsxName); return NONE; }
        if (f := _.hooks.next_fn) f(_.hooks.ctx);
        while (_.token() == .Dot) {
            const dot = _.start();
            if (has_hyphen || (!first.isIdentifier() && first != .This) || dot != _.lx.prev_end) return null;
            if (f := _.hooks.pass_fn) f(_.hooks.ctx, .None, .None);
            if (!_.token().isWord() || _.start() != dot + 1) return null;
            if (f := _.hooks.next_fn) f(_.hooks.ctx);
        }
        return _.add1(.JsxName, start_pos, NONE);
    }

    fn jsxAttribute(*_): Id? {
        const start_pos = _.start();
        if (_.eatBetween(.Space, .OpenBrace, .None)) {
            if (!_.eatBetween(.None, .DotDotDot, .None)) return null;
            let arg_opt: Id? = null;
            if (f := _.hooks.spread_argument_fn) { arg_opt = f(_.hooks.ctx); }
            if (arg_opt == null || !_.eatSuffix(.CloseBrace)) return null;
            return _.add1(.JsxSpreadAttr, start_pos, arg_opt.?);
        }
        const name_opt = _.jsxName(.Attribute); if (name_opt == null) return null;
        const name = name_opt.?;
        if (f := _.hooks.pass_fn) f(_.hooks.ctx, .Space, .Open);
        let value: Id = NONE;
        if (_.token() == .Eq) {
            if (f := _.hooks.next_jsx_attr_value_fn) f(_.hooks.ctx);
            if (_.token() == .Str && _.start() == _.lx.prev_end) {
                if (f := _.hooks.leaf_fn) { value = f(_.hooks.ctx, .JsxStr); }
                const txt = _.text(value);
                const is_odd = txt.len == 0 || txt[0] != _.style.jsx_quote || std.mem.indexOfScalar(u8, txt, '&') != null;
                if (f := _.hooks.odd_if_fn) f(_.hooks.ctx, is_odd);
            } else if (_.token() == .OpenBrace) {
                const c_opt = _.jsxContainer(name); if (c_opt == null) return null;
                value = c_opt.?;
            } else return null;
        }
        const id = _.add2(.JsxAttr, start_pos, name, value);
        if (_.has_tailwind) { if (f := _.hooks.check_classes_fn) { if (!f(_.hooks.ctx, id)) return null; } }
        return id;
    }

    /// `attribute`: the name of the one whose value it is
    fn jsxContainer(*_, attribute: Id?): Id? {
        const outer: JsxContext = if (attribute != null) .Code else .Children;
        let may_be_css = true;
        if (attr_id := attribute) { may_be_css = std.mem.eql(u8, _.text(attr_id), "css"); }
        const start_pos = _.start();
        if (f := _.hooks.pass_prefix_fn) f(_.hooks.ctx);
        let expr_id: Id = NONE;
        if (_.token() != .CloseBrace || outer != .Children) {
            let parsed: Id? = null;
            if (f := _.hooks.assignment_fn) { parsed = f(_.hooks.ctx); }
            if (parsed == null) return null;
            expr_id = parsed.?;
        }
        if (_.token() != .CloseBrace) return null;
        if (may_be_css && _.kind(expr_id) == .Template) {
            if (f := _.hooks.flag_fn) f(_.hooks.ctx, expr_id, Flag.ODD);
            if (f := _.hooks.odd_fn) f(_.hooks.ctx);
        }
        _.leaveJsx(outer);
        return _.add1(.JsxContainer, start_pos, expr_id);
    }

    /// Up to the `<` of the closing tag.
    fn jsxChildren(*_): bool {
        while (true) {
            if (_.lx.wasted >= _.budget) return false;
            const tok = _.token(); let child: Id = NONE;
            if (tok == .JsxText) {
                if (f := _.hooks.leaf_without_next_fn) { child = f(_.hooks.ctx, .JsxText); }
                if (f := _.hooks.next_jsx_child_fn) f(_.hooks.ctx);
            } else if (tok == .OpenBrace) {
                const c_opt = _.jsxContainer(null); if (c_opt == null) return false;
                child = c_opt.?;
            } else if (tok == .Lt) {
                const end_idx = _.lx.end as usize;
                if (end_idx < _.lx.src.len && _.lx.src[end_idx] == '/') return true;
                const el_opt = _.jsxElement(.Children); if (el_opt == null) return false;
                child = el_opt.?;
            } else return false;
            if (f := _.hooks.push_fn) f(_.hooks.ctx, child);
        }
    }
}
