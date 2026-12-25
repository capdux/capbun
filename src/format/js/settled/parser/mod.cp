// Source: bun-v1.5.0 src/format/js/settled/parser/mod.rs | Eco: standalone
//! A parser for the common part of JavaScript and TypeScript. It accepts nothing that `bun fmt`
//! reports as a syntax error, and builds the tree that the real parser builds. Whatever it isn't
//! sure about, it gives up on: `null` ends the parse, and `Parser.unsure` marks the statement.

import tree_mod from "../tree.cp";

pub const Id = tree_mod.Id;
pub const NONE = tree_mod.NONE;
pub const K = tree_mod.K;
pub const T = tree_mod.TokenKind;
pub const Flag = tree_mod.Flag;
pub const Node = tree_mod.Node;
pub const NODE_NONE = tree_mod.NODE_NONE;
pub const Tree = tree_mod.Tree;
pub const OwnedList = tree_mod.OwnedList;

pub fn countByte(haystack: []const u8, needle: u8): usize {
    let count: usize = 0;
    for (b of haystack) {
        if (b == needle) count += 1;
    }
    return count;
}

pub fn hasPreferredQuotes(text: []const u8, quote: u8): bool {
    const content = if (text.len >= 2) text[1..text.len - 1] else "";
    const other: u8 = '"' + '\'' - quote;
    const prefers_other = countByte(content, quote) > countByte(content, other);
    const preferred: u8 = if (prefers_other) other else quote;
    return text.len > 0 && text[0] == preferred;
}

/// Bitmask of contextual parsing flags.
pub struct Ctx {
    static const RETURN: u32 = 1;
    static const AWAIT: u32 = 1 << 1;
    static const YIELD: u32 = 1 << 2;
    static const BREAK: u32 = 1 << 3;
    static const CONTINUE: u32 = 1 << 4;
    static const SUPER_MEMBER: u32 = 1 << 5;
    static const SUPER_CALL: u32 = 1 << 6;
    static const NEW_TARGET: u32 = 1 << 7;
    static const NO_ARGUMENTS: u32 = 1 << 8;
    /// `in` ends the expression.
    static const NO_IN: u32 = 1 << 9;
    /// At any depth in the initializer of a `for` statement.
    static const FOR_INIT: u32 = 1 << 10;
    /// A `:` can end the expression: `a ? (b) : c => d`.
    static const BEFORE_COLON: u32 = 1 << 11;
    static const NO_CONDITIONAL_TYPE: u32 = 1 << 12;
    static const INFER: u32 = 1 << 13;
    /// After `declare`, or in a declaration file.
    static const AMBIENT: u32 = 1 << 14;
    static const MODULE_ITEM: u32 = 1 << 15;
    static const CASE_ITEM: u32 = 1 << 16;

    /// What ends at an opening bracket.
    static const UNTIL_BRACKET: u32 = NO_IN | BEFORE_COLON | NO_CONDITIONAL_TYPE;
    /// What an arrow function has in common with the code around it.
    static const LEXICAL: u32 =
        SUPER_MEMBER | SUPER_CALL | NEW_TARGET | NO_ARGUMENTS | FOR_INIT | AMBIENT;
}

pub const MAX_DEPTH: u32 = 160;
pub const USUAL_DEPTH: u32 = 40;
/// What walks a tree calls itself for each level.
pub const MAX_HEIGHT: u16 = 600;
/// For `a + b + ..` and `a.b.c..`, which are as deep as they're long.
pub const MAX_CHAIN: u32 = 250;

/// By the extension of the file.
pub enum Language: u8 {
    /// Also `.jsx` and `.mjs`.
    Js,
    Cjs,
    Ts,
    Tsx,
    Mts,
    Cts,
    /// `.d.ts`
    Dts,

    fn isJavascript(): bool {
        return _ == .Js || _ == .Cjs;
    }

    fn isTypescript(): bool {
        return !_.isJavascript();
    }

    fn hasJsx(): bool {
        return _ == .Js || _ == .Cjs || _ == .Tsx;
    }

    fn allowsModuleSyntax(): bool {
        return _ != .Cjs && _ != .Cts;
    }

    /// `<T>() => {}` needs a comma or a constraint.
    fn reservesAngleBrackets(): bool {
        return _ == .Mts || _ == .Cts;
    }
}

pub enum Gap: u8 { None, Space, Open }

pub enum Semicolons: u8 {
    Always,
    AsNeeded,

    fn isAlways(): bool { return _ == .Always; }
    fn isAsNeeded(): bool { return _ == .AsNeeded; }
}

pub enum ArrowParentheses: u8 { Always, AsNeeded }
pub enum AttributePosition: u8 { Auto, Multiline }

/// The options that matter for code on one line.
pub struct Style {
    quote: u8 = '"',
    jsx_quote: u8 = '"',
    semicolons: Semicolons = .Always,
    inside_braces: Gap = .Space,
    arrow_parentheses: ArrowParentheses = .Always,
    attribute_position: AttributePosition = .Auto,
    has_consistent_keys: bool = false,
}

/// The start and end byte offsets of a name.
pub struct Name {
    start: u32 = 0,
    end: u32 = 0,
}

pub struct PrivateNameEntry {
    name: Name = Name{},
    kind: u8 = 0,
}

pub struct LabelEntry {
    name: Name = Name{},
    is_loop: bool = false,
}

pub struct TraitOf {
    static const NEWLINE_BEFORE: u8 = 1;
    static const ESCAPE: u8 = 1 << 1;
    static const UNUSUAL: u8 = 1 << 2;
}

pub struct Position {
    token: T = .Unknown,
    traits: u8 = 0,
    start: u32 = 0,
    end: u32 = 0,
    prev_end: u32 = 0,
    prev_line: u32 = 0,
    prev_comment: u32 = 0,
    prev_odd: u32 = 0,
}

pub struct PeekResult {
    token: T = .Unknown,
    newline_before: bool = false,
}

pub const LexerNextFn = *const fn (*!?, *Position, Gap, Gap) void;
pub const LexerGoBackFn = *const fn (*!?, *Position, Position) void;
pub const LexerPeekFn = *const fn (*!?, *const Position) PeekResult;
pub const StackCheckFn = *const fn (*!?) bool;

pub struct LexerState {
    ctx: *!? = null,
    src: []const u8 = "",
    at: Position = Position{},
    markup_depth: u32 = 0,
    next_fn: LexerNextFn? = null,
    go_back_fn: LexerGoBackFn? = null,
    peek_fn: LexerPeekFn? = null,

    fn next(*_, before: Gap, after: Gap) {
        if (f := _.next_fn) {
            f(_.ctx, &_.at, before, after);
        }
    }

    fn goBack(*_, pos: Position) {
        if (f := _.go_back_fn) {
            f(_.ctx, &_.at, pos);
        } else {
            _.at = pos;
        }
    }

    fn peek(*_): PeekResult {
        if (f := _.peek_fn) {
            return f(_.ctx, &_.at);
        }
        return PeekResult{};
    }
}

/// Reusable RAII scratch buffers owned by `Parser`.
pub struct Buffers {
    stack: OwnedList<Id>,
    private_names: OwnedList<PrivateNameEntry>,
    private_uses: OwnedList<Name>,
    exports: OwnedList<Name>,
    /// With whether they label loops.
    labels: OwnedList<LabelEntry>,
    depths: OwnedList<u16>,

    static fn init(): Buffers {
        return Buffers{
            stack: OwnedList<Id>.init(),
            private_names: OwnedList<PrivateNameEntry>.init(),
            private_uses: OwnedList<Name>.init(),
            exports: OwnedList<Name>.init(),
            labels: OwnedList<LabelEntry>.init(),
            depths: OwnedList<u16>.init(),
        };
    }

    ~init() {
        _.stack.~init();
        _.private_names.~init();
        _.private_uses.~init();
        _.exports.~init();
        _.labels.~init();
        _.depths.~init();
    }

    fn clear(*_) {
        _.stack.clear();
        _.private_names.clear();
        _.private_uses.clear();
        _.exports.clear();
        _.labels.clear();
    }
}

/// Where the last skipped statement is.
pub enum Skipped: u8 {
    Nothing,
    JustBefore,
    FurtherBack,
}

pub struct Snapshot {
    at: Position = Position{},
    markup_depth: u32 = 0,
    nodes: usize = 0,
    lists: usize = 0,
    stack: usize = 0,
    private_uses: usize = 0,
    ctx: u32 = 0,
    depth: u32 = 0,
    is_unsure: bool = false,
    shorthand_defaults: u32 = 0,
}

pub type OptId = Id?;
pub type OptU32 = u32?;
pub const ParseIdCb = *const fn (*Parser) OptId;
pub const ParseU32Cb = *const fn (*Parser) OptU32;
pub const ParseBoolCb = *const fn (*Parser) bool;
pub const LookAheadBoolCb = *const fn (*Parser) bool;

pub struct Parser {
    lx: LexerState,
    tree: Tree,
    buffers: Buffers,
    language: Language,
    style: Style,
    ctx: u32 = 0,
    depth: u32 = 0,
    is_unsure: bool = false,
    /// Number of `{ a = 1 }` that aren't known to be patterns.
    shorthand_defaults: u32 = 0,
    /// How many more bytes may be parsed twice.
    budget: u32 = 4096,
    class_depth: u32 = 0,
    /// The labels before this index are outside the current function.
    first_label: usize = 0,
    /// The number of links in the long chains of the top-level statement.
    links: u32 = 0,
    may_be_too_high: bool = false,
    stack_ctx: *!? = null,
    stack_check_fn: StackCheckFn? = null,
    has_tailwind: bool = false,
    has_default_export: bool = false,
    skipped: Skipped = .Nothing,
    has_module_syntax: bool = false,
    has_skipped_export: bool = false,
    /// An `await` or `import.meta` is the first sign that the file is a module.
    is_module_without_module_syntax: bool = false,

    static fn init(
        move lx_in: LexerState,
        move tree_in: Tree,
        move buffers_in: Buffers,
        language: Language,
        style: Style,
        has_tailwind: bool,
    ): Parser {
        let lx = move lx_in;
        let buffers = move buffers_in;
        buffers.clear();
        lx.next(.Open, .Open);
        const src_len: u32 = @intCast(@min(lx.src.len, std.math.maxInt(u32)));
        const doubled = src_len *| 2;
        const initial_budget: u32 = if (doubled > 4096) doubled else 4096;
        return Parser{
            lx: move lx,
            tree: move tree_in,
            buffers: move buffers,
            language: language,
            style: style,
            budget: initial_budget,
            has_tailwind: has_tailwind,
        };
    }

    ~init() {
        _.tree.~init();
        _.buffers.~init();
    }

    fn token(): T { return _.lx.at.token; }
    fn start(): u32 { return _.lx.at.start; }
    fn newlineBefore(): bool { return (_.lx.at.traits & TraitOf.NEWLINE_BEFORE) != 0; }
    fn hasEscape(): bool { return (_.lx.at.traits & TraitOf.ESCAPE) != 0; }

    fn next(*_) { _.lx.next(.Open, .Open); }

    /// Moves on from a token that's printed between these gaps.
    fn pass(*_, before: Gap, after: Gap) { _.lx.next(before, after); }

    /// Moves on from a word that starts something.
    fn passKeyword(*_) { _.pass(.Open, .Space); }
    fn passPrefix(*_) { _.pass(.Open, .None); }
    fn passInfix(*_) { _.pass(.Space, .Space); }

    fn eat(*_, tok: T): bool { return _.eatBetween(.Open, tok, .Open); }

    fn eatBetween(*_, before: Gap, tok: T, after: Gap): bool {
        const is_it = _.token() == tok;
        if (is_it) _.pass(before, after);
        return is_it;
    }

    fn eatInfix(*_, tok: T): bool { return _.eatBetween(.Space, tok, .Space); }
    fn eatSuffix(*_, tok: T): bool { return _.eatBetween(.None, tok, .Open); }

    /// A `,` or `:`
    fn eatSeparator(*_, tok: T): bool { return _.eatBetween(.None, tok, .Space); }

    fn expect(*_, tok: T): bool { return _.eat(tok); }

    /// Whatever contains the previous token, and hasn't been added yet, may not be printed as it is.
    fn odd(*_) { _.lx.at.prev_odd = _.lx.at.prev_end; }

    fn oddIf(*_, condition: bool) {
        if (condition) _.odd();
    }

    fn has(flag_bits: u32): bool { return (_.ctx & flag_bits) != 0; }

    fn unsure(*_) { _.is_unsure = true; }
    fn unsureIf(*_, condition: bool) { if (condition) _.is_unsure = true; }

    fn requireTypescript(): bool { return _.language.isTypescript(); }

    fn enter(*_): bool {
        _.depth += 1;
        if (_.depth < USUAL_DEPTH) return true;
        return _.enterDeeper();
    }

    fn enterDeeper(*_): bool {
        _.may_be_too_high = true;
        if (_.depth > MAX_DEPTH) return false;
        if (f := _.stack_check_fn) return f(_.stack_ctx);
        return true;
    }

    /// For a loop that puts a node above the one before it. `count` is the number of times it has.
    fn addLink(*_, count: *u32): bool {
        count.* += 1;
        if (count.* > 3) {
            _.links += 1;
            if (_.links > MAX_CHAIN) _.may_be_too_high = true;
        }
        return count.* <= MAX_CHAIN;
    }

    fn isTooHigh(*_): bool {
        const n = _.tree.nodes.len();
        _.buffers.depths.clear();
        _.buffers.depths.reserve(n);
        let k: usize = 0;
        while (k < n) : (k += 1) {
            _.buffers.depths.push(0);
        }
        const nodes = _.tree.nodes.slice();
        let depths = _.buffers.depths.sliceMut();
        if (n <= 1) return false;
        let id: usize = n - 1;
        while (id >= 1) {
            const parent_idx: usize = @intCast(nodes[id].parent);
            const depth_val: u16 = if (parent_idx < depths.len) depths[parent_idx] + 1 else 0;
            if (depth_val > MAX_HEIGHT) return true;
            depths[id] = depth_val;
            if (id == 1) break;
            id -= 1;
        }
        return false;
    }

    fn leave(*_) {
        if (_.depth > 0) _.depth -= 1;
    }

    /// Calls `parse` in the context `new_ctx`.
    fn withId(*_, new_ctx: u32, parse: ParseIdCb): Id? {
        const outer = _.ctx;
        _.ctx = new_ctx;
        const result = parse(_);
        _.ctx = outer;
        return result;
    }

    fn withU32(*_, new_ctx: u32, parse: ParseU32Cb): u32? {
        const outer = _.ctx;
        _.ctx = new_ctx;
        const result = parse(_);
        _.ctx = outer;
        return result;
    }

    fn withBool(*_, new_ctx: u32, parse: ParseBoolCb): bool {
        const outer = _.ctx;
        _.ctx = new_ctx;
        const result = parse(_);
        _.ctx = outer;
        return result;
    }

    fn inBracketsId(*_, parse: ParseIdCb): Id? {
        if (!_.enter()) return null;
        const result = _.withId(_.ctx & ~Ctx.UNTIL_BRACKET, parse);
        if (result == null) return null;
        _.leave();
        return result;
    }

    fn inBracketsU32(*_, parse: ParseU32Cb): u32? {
        if (!_.enter()) return null;
        const result = _.withU32(_.ctx & ~Ctx.UNTIL_BRACKET, parse);
        if (result == null) return null;
        _.leave();
        return result;
    }

    fn inBracketsBool(*_, parse: ParseBoolCb): bool {
        if (!_.enter()) return false;
        const ok = _.withBool(_.ctx & ~Ctx.UNTIL_BRACKET, parse);
        if (!ok) return false;
        _.leave();
        return true;
    }

    fn snapshot(): Snapshot {
        return Snapshot{
            at: _.lx.at,
            markup_depth: _.lx.markup_depth,
            nodes: _.tree.nodes.len(),
            lists: _.tree.lists.len(),
            stack: _.buffers.stack.len(),
            private_uses: _.buffers.private_uses.len(),
            ctx: _.ctx,
            depth: _.depth,
            is_unsure: _.is_unsure,
            shorthand_defaults: _.shorthand_defaults,
        };
    }

    fn rewind(*_, to: Snapshot) {
        const spent = _.lx.at.end -| to.at.start;
        _.budget -|= spent;
        _.lx.goBack(to.at);
        _.lx.markup_depth = to.markup_depth;
        _.tree.nodes.truncate(to.nodes);
        _.tree.lists.truncate(to.lists);
        _.buffers.stack.truncate(to.stack);
        _.buffers.private_uses.truncate(to.private_uses);
        _.ctx = to.ctx;
        _.depth = to.depth;
        _.is_unsure = to.is_unsure;
        _.shorthand_defaults = to.shorthand_defaults;
    }

    /// Calls `look`, which only reads tokens, and goes back.
    fn lookAhead(*_, look: LookAheadBoolCb): bool {
        const at = _.lx.at;
        const result = look(_);
        _.lx.at = at;
        return result;
    }

    fn peek(*_): PeekResult { return _.lx.peek(); }

    fn node(id: Id): Node { return _.tree.node(id); }
    fn kind(id: Id): K { return _.tree.kind(id); }

    fn text(id: Id): []const u8 {
        const n = _.node(id);
        return _.slice(Name{ start: n.start, end: n.end });
    }

    fn slice(name: Name): []const u8 {
        const s: usize = @intCast(name.start);
        const e: usize = @intCast(name.end);
        if (s > _.lx.src.len || e > _.lx.src.len || s > e) return "";
        return _.lx.src[s..e];
    }

    fn flag(*_, id: Id, flags: u32) {
        if (id == NONE) return;
        const idx: usize = @intCast(id);
        let nodes = _.tree.nodes.sliceMut();
        if (idx < nodes.len) {
            nodes[idx].flags |= flags;
        }
    }

    fn adopt(*_, child: Id, parent: Id) {
        if (child == NONE) return;
        const idx: usize = @intCast(child);
        let nodes = _.tree.nodes.sliceMut();
        if (idx < nodes.len) {
            nodes[idx].parent = parent;
        }
    }

    /// Adds the current token as a node and moves on.
    fn leaf(*_, k: K): Id {
        const id = _.leafWithoutNext(k);
        _.next();
        return id;
    }

    fn leafWithoutNext(*_, k: K): Id {
        const id: Id = @intCast(_.tree.nodes.len());
        const f: u32 = if ((_.lx.at.traits & TraitOf.UNUSUAL) != 0) Flag.ODD else 0;
        _.tree.nodes.push(Node{
            kind: k,
            op: _.token(),
            flags: f,
            start: _.lx.at.start,
            end: _.lx.at.end,
        });
        return id;
    }

    /// Adds a node that ends with the previous token.
    fn add(*_, k: K, op: T, flags_in: u32, start_pos: u32, children: [4]Id): Id {
        const id: Id = @intCast(_.tree.nodes.len());
        const at = _.lx.at;
        let flags = flags_in;
        if (at.prev_line > start_pos) flags |= Flag.MULTILINE;
        if (at.prev_comment > start_pos) flags |= Flag.COMMENT;
        if (at.prev_odd > start_pos) flags |= Flag.ODD;
        _.tree.nodes.push(Node{
            kind: k,
            op: op,
            len: 0,
            flags: flags,
            start: start_pos,
            end: at.prev_end,
            a: children[0],
            b: children[1],
            c: children[2],
            d: children[3],
            list: 0,
            parent: NONE,
        });
        _.adopt(children[0], id);
        _.adopt(children[1], id);
        _.adopt(children[2], id);
        _.adopt(children[3], id);
        return id;
    }

    fn add1(*_, k: K, start_pos: u32, a: Id): Id {
        return _.add(k, .Unknown, 0, start_pos, [a, NONE, NONE, NONE]);
    }

    fn add2(*_, k: K, start_pos: u32, a: Id, b: Id): Id {
        return _.add(k, .Unknown, 0, start_pos, [a, b, NONE, NONE]);
    }

    fn listBase(): usize { return _.buffers.stack.len(); }

    fn push(*_, id: Id) { _.buffers.stack.push(id); }

    /// Makes everything pushed since `base` the list of `owner`.
    fn takeList(*_, owner: Id, base: usize): Id? {
        const stack_len = _.buffers.stack.len();
        if (base > stack_len) return null;
        const count = stack_len - base;
        if (count > std.math.maxInt(u16)) return null;
        const len_u16: u16 = @intCast(count);
        const list_start: u32 = @intCast(_.tree.lists.len());
        const items = _.buffers.stack.slice()[base..stack_len];
        _.tree.lists.reserve(count);
        let nodes = _.tree.nodes.sliceMut();
        for (item of items) {
            _.tree.lists.push(item);
            const idx: usize = @intCast(item);
            if (idx >= nodes.len) return null;
            nodes[idx].parent = owner;
        }
        _.buffers.stack.truncate(base);
        const owner_idx: usize = @intCast(owner);
        if (owner_idx >= nodes.len) return null;
        nodes[owner_idx].list = list_start;
        nodes[owner_idx].len = len_u16;
        return owner;
    }

    fn addList(*_, k: K, flags: u32, start_pos: u32, base: usize): Id? {
        const id = _.add(k, .Unknown, flags, start_pos, [NONE, NONE, NONE, NONE]);
        return _.takeList(id, base);
    }

    /// Parses `item`s separated by commas, and the `close` after them. Returns the flags of the list.
    fn commaList(*_, close: T, item: ParseIdCb): u32? {
        if (_.eatSuffix(close)) return 0;
        while (true) {
            const id_opt = item(_);
            if (id_opt == null) return null;
            _.push(id_opt.?);
            if (!_.eatSeparator(.Comma)) {
                const before: Gap = if (close == .CloseBrace) _.style.inside_braces else .None;
                return if (_.eatBetween(before, close, .Open)) 0 else null;
            }
            if (_.eat(close)) {
                _.odd();
                return Flag.TRAILING_COMMA;
            }
        }
    }

    fn passOpenBrace(*_) { _.pass(.Open, _.style.inside_braces); }

    fn semicolon(*_): bool {
        const has_semi = _.eatSuffix(.Semicolon);
        _.oddIf(has_semi != _.style.semicolons.isAlways());
        const tok = _.token();
        return has_semi || tok == .CloseBrace || tok == .Eof || _.newlineBefore();
    }

    /// A name that's being declared.
    fn bindingName(*_): Id? {
        const tok = _.token();
        if (!tok.isIdentifier() || tok == .Eval) return null;
        return _.leaf(.Ident);
    }

    fn word(*_): Id? {
        if (!_.token().isWord()) return null;
        return _.leaf(.Ident);
    }

    fn string(*_): Id? {
        if (_.token() != .Str) return null;
        const has_esc = _.hasEscape();
        const pos: usize = @intCast(_.start());
        const quote_byte: u8 = if (pos < _.lx.src.len) _.lx.src[pos] else 0;
        const id = _.leaf(.Str);
        if (has_esc || quote_byte != _.style.quote) {
            if (has_esc) _.flag(id, Flag.ESCAPE);
            _.oddIf(!hasPreferredQuotes(_.text(id), _.style.quote));
        }
        return id;
    }

    fn hasSkipped(): bool { return _.skipped != .Nothing; }

    /// True if leaving out a statement may change how another one is parsed, or hide an error.
    fn areStatementsLinked(): bool {
        return _.is_module_without_module_syntax
            || (_.has_skipped_export
                && (_.has_default_export || !_.buffers.exports.isEmpty()));
    }

    /// True if two exports may have the same name.
    fn hasDuplicateExports(*_): bool {
        const n = _.buffers.exports.len();
        if (n < 2) return false;
        let names = _.buffers.exports.sliceMut();
        // In-place shell sort comparing export name slices without extra allocation.
        let gap: usize = n / 2;
        while (gap > 0) : (gap /= 2) {
            let i: usize = gap;
            while (i < n) : (i += 1) {
                const temp = names[i];
                const temp_slice = _.slice(temp);
                let j: usize = i;
                while (j >= gap) {
                    const prev_slice = _.slice(names[j - gap]);
                    if (std.mem.order(u8, prev_slice, temp_slice) != .gt) break;
                    names[j] = names[j - gap];
                    j -= gap;
                }
                names[j] = temp;
            }
        }
        let i: usize = 0;
        while (i + 1 < n) : (i += 1) {
            if (std.mem.eql(u8, _.slice(names[i]), _.slice(names[i + 1]))) return true;
        }
        return false;
    }
}
