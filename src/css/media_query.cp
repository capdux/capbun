// Source: bun-v1.5.0 src/css/media_query.rs | Eco: standalone
import css from "./css_parser.zig";
pub const Error = css.Error;

const Length = css.css_values.length.Length;
const CSSNumber = css.css_values.number.CSSNumber;
const CSSNumberFns = css.css_values.number.CSSNumberFns;
const CSSInteger = css.css_values.number.CSSInteger;
const CSSIntegerFns = css.css_values.number.CSSIntegerFns;
const Resolution = css.css_values.resolution.Resolution;
const Ratio = css.css_values.ratio.Ratio;
const Ident = css.css_values.ident.Ident;
const IdentFns = css.css_values.ident.IdentFns;
const EnvironmentVariable = css.css_properties.custom.EnvironmentVariable;
const DashedIdent = css.css_values.ident.DashedIdent;
const DashedIdentFns = css.css_values.ident.DashedIdentFns;

const Printer = css.Printer;
const PrintErr = css.PrintErr;
const Result = css.Result;

struct SliceFreeGuard {
    alloc: Allocator,
    slice: []const u8,
    active: bool,

    ~init() {
        if (_.active) {
            unsafe { _.alloc.free(_.slice); }
        }
    }
}

struct OptValDeinitWithAllocGuard<T: type> {
    val: T?,
    alloc: Allocator,

    ~init() {
        if (*v := _.val) {
            v.deinit(_.alloc);
        }
    }
}

pub fn ValidQueryCondition(comptime T: type) {
    //   fn parse_feature<'t>(input: &mut Parser<'i, 't>) -> Result<Self, ParseError<'i, ParserError<'i>>>;
    * = T.parseFeature;
    //   fn create_negation(condition: Box<Self>) -> Self;
    * = T.createNegation;
    //   fn create_operation(operator: Operator, conditions: Vec<Self>) -> Self;
    * = T.createOperation;
    //   fn parse_style_query<'t>(input: &mut Parser<'i, 't>) -> Result<Self, ParseError<'i, ParserError<'i>>> {
    * = T.parseStyleQuery;
    //   fn needs_parens(&self, parent_operator: Option<Operator>, targets: &Targets) -> bool;
    * = T.needsParens;
}

/// A [media query list](https://drafts.csswg.org/mediaqueries/#mq-list).
pub struct MediaList {
    /// The list of media queries.
    media_queries: ArrayList(MediaQuery) = {},

    /// Parse a media query list from CSS.
    static fn parse(input: *css.Parser): Result(MediaList) {
        const MediaQueryList = ArrayList(MediaQuery);
        let media_queries = MediaQueryList{};
        while (true) {
            const mq = switch (input.parseUntilBefore(css.Delimiters{ .comma = true }, MediaQuery, @as(void, undefined), css.voidWrap(MediaQuery, MediaQuery.parse))) {
                .result => |v| v,
                .err => |e| {
                    if (e.kind == .basic && e.kind.basic == .end_of_input) break;
                    return { err: e };
                },
            };
            bun.handleOom(media_queries.append(input.allocator(), mq));

            if (tok := input.next().asValue()) {
                if (tok.* != .comma) {
                    bun.Output.panic("Unreachable code: expected a comma after parsing a MediaQuery.\n\nThis is a bug in Bun's CSS parser. Please file a bug report at https://github.com/oven-sh/bun/issues/new/choose", {});
                }
            } else break;
        }

        return { result: MediaList{ .media_queries = media_queries } };
    }

    fn toCss(dest: *css.Printer): PrintErr!void {
        if (_.media_queries.items.len == 0) {
            return dest.writeStr("not all");
        }

        let first = true;
        for (query of _.media_queries.items) {
            if (!first) {
                dest.delim(',', false)?;
            }
            first = false;
            query.toCss(dest)?;
        }
        return;
    }

    fn hash(hasher: auto) {
        const self_val = _;
        return css.implementHash(@This(), &self_val, hasher);
    }

    static fn eql(lhs: *const MediaList, rhs: *const MediaList): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    fn deepClone(allocator: std.mem.Allocator): MediaList {
        const mq_ref = &_.media_queries;
        return MediaList{
            media_queries: css.deepClone(MediaQuery, allocator, mq_ref),
        };
    }

    fn cloneWithImportRecords(
        allocator: std.mem.Allocator,
        _: *bun.BabyList(bun.ImportRecord),
    ): @This() {
        return _.deepClone(allocator);
    }

    pub fn cloneWithSrcAndDstImportRecords(
        allocator: std.mem.Allocator,
        src: *const bun.BabyList(bun.ImportRecord),
        dst: *bun.BabyList(bun.ImportRecord),
    ): @This() {
        let queries = bun.handleOom(ArrayList(MediaQuery).initCapacity(allocator, _.media_queries.items.len));
        for (q of _.media_queries.items) {
            queries.appendAssumeCapacity(q.cloneWithSrcAndDstImportRecords(allocator, src, dst));
        }
        return MediaList{
            media_queries: queries,
        };
    }

    /// Returns whether the media query list always matches.
    fn alwaysMatches(): bool {
        // If the media list is empty, it always matches.
        return _.media_queries.items.len == 0 || brk: {
            for (query of _.media_queries.items) {
                if (!query.alwaysMatches()) break :brk false;
            }
            break :brk true;
        };
    }

    /// Returns whether the media query list never matches.
    fn neverMatches(): bool {
        return _.media_queries.items.len > 0 && brk: {
            for (query of _.media_queries.items) {
                if (!query.neverMatches()) break :brk false;
            }
            break :brk true;
        };
    }
}

/// A binary `and` or `or` operator.
pub enum Operator {
    /// The `and` operator.
    @"and",
    /// The `or` operator.
    @"or",

    fn asStr(): []const u8 {
        return css.enum_property_util.asStr(@This(), _);
    }

    static fn parse(input: *css.Parser): Result(@This()) {
        return css.enum_property_util.parse(@This(), input);
    }

    static fn toCss(s: *const @This(), dest: *Printer): PrintErr!void {
        return css.enum_property_util.toCss(@This(), s, dest);
    }
}

/// A [media query](https://drafts.csswg.org/mediaqueries/#media).
pub struct MediaQuery {
    /// The qualifier for this query.
    qualifier: Qualifier?,
    /// The media type for this query, that can be known, unknown, or "all".
    media_type: MediaType,
    /// The condition that this media query contains. This cannot have `or`
    /// in the first level.
    condition: MediaCondition?,
    // ~toCssImpl
    const This = @This();

    fn deepClone(allocator: std.mem.Allocator): MediaQuery {
        let cond: MediaCondition? = null;
        if (c := _.condition) {
            cond = c.deepClone(allocator);
        }
        return MediaQuery{
            qualifier: _.qualifier,
            media_type: _.media_type,
            condition: cond,
        };
    }

    fn cloneWithSrcAndDstImportRecords(allocator: std.mem.Allocator, src: *const bun.BabyList(bun.ImportRecord), dst: *bun.BabyList(bun.ImportRecord)): MediaQuery {
        let cond: MediaCondition? = null;
        if (c := _.condition) {
            cond = c.cloneWithSrcAndDstImportRecords(allocator, src, dst);
        }
        return MediaQuery{
            qualifier: _.qualifier,
            media_type: _.media_type,
            condition: cond,
        };
    }

    fn hash(hasher: auto) {
        const self_val = _;
        return css.implementHash(@This(), &self_val, hasher);
    }

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    /// Returns whether the media query is guaranteed to always match.
    fn alwaysMatches(): bool {
        return _.qualifier == null && _.media_type == .all && _.condition == null;
    }

type OptQualifier = Qualifier?;
type OptMediaType = MediaType?;

static fn _tryParseQualifierAndMediaType(i: *css.Parser): Result(struct { OptQualifier, OptMediaType }) {
    const qualifier = switch (i.tryParse(Qualifier.parse, {})) {
        .result => |vv| vv,
        .err => null,
    };
    const media_type = switch (MediaType.parse(i)) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };
    return { result: .{ qualifier, media_type } };
}

    static fn parse(input: *css.Parser): Result(MediaQuery) {
        const q_and_m = switch (input.tryParse(_tryParseQualifierAndMediaType, {})) {
            .result => |v| v,
            .err => .{ null, null },
        };
        const qualifier = q_and_m[0];
        const explicit_media_type = q_and_m[1];

        const condition = if (explicit_media_type == null)
            switch (MediaCondition.parseWithFlags(input, { allow_or: true })) {
                .result => |v| v,
                .err => |e| return { err: e },
            }
        else if (input.tryParse(css.Parser.expectIdentMatching, .{"and"}).isOk())
            switch (MediaCondition.parseWithFlags(input, {})) {
                .result => |v| v,
                .err => |e| return { err: e },
            }
        else
            null;

        const media_type = explicit_media_type ?? MediaType.all;

        return {
            result: MediaQuery{
                qualifier: qualifier,
                media_type: media_type,
                condition: condition,
            },
        };
    }

    fn toCss(dest: *Printer)! {
        if (_.qualifier != null) {
            let qual = _.qualifier.?;
            qual.toCss(dest)?;
            dest.writeChar(' ')?;
        }

        const mt = _.media_type;
        switch (mt) {
            .all => {
                // We need to print "all" if there's a qualifier, or there's
                // just an empty list of expressions.
                //
                // Otherwise, we'd serialize media queries like "(min-width:
                // 40px)" in "all (min-width: 40px)", which is unexpected.
                if (_.qualifier != null || _.condition == null) {
                    dest.writeStr("all")?;
                }
            },
            .print => {
                dest.writeStr("print")?;
            },
            .screen => {
                dest.writeStr("screen")?;
            },
            .custom => |desc| {
                css.serializer.serializeIdentifier(desc, dest) catch return dest.addFmtError();
            },
        }

        if (condition := _.condition) {
            const needs_parens = if (_.media_type != .all || _.qualifier != null) needs_parens: {
                dest.writeStr(" and ")?;
                break :needs_parens condition == .operation && condition.operation.operator != .@"and";
            } else false;

            return toCssWithParensIfNeeded(&condition, dest, needs_parens);
        }
    }

    fn neverMatches(): bool {
        return _.qualifier == .not && _.media_type == .all && _.condition == null;
    }
}

/// Flags for `parse_query_condition`.
@packed(u8) pub struct QueryConditionFlags {
    /// Whether to allow top-level "or" boolean logic.
    allow_or: bool = false,
    /// Whether to allow style container queries.
    allow_style: bool = false,
    /// Whether we are inside a parenthesized media condition.
    in_parens: bool = false,
    __unused: u5 = 0,
}

pub fn toCssWithParensIfNeeded(
    v: auto,
    dest: *Printer,
    needs_parens: bool,
): PrintErr!void {
    if (needs_parens) {
        dest.writeChar('(')?;
    }
    v.toCss(dest)?;
    if (needs_parens) {
        dest.writeChar(')')?;
    }
    return;
}

/// A [media query qualifier](https://drafts.csswg.org/mediaqueries/#mq-prefix).
pub enum Qualifier {
    /// Prevents older browsers from matching the media query.
    only,
    /// Negates a media query.
    not,

    fn asStr(): []const u8 {
        return css.enum_property_util.asStr(@This(), _);
    }

    static fn parse(input: *css.Parser): Result(@This()) {
        return css.enum_property_util.parse(@This(), input);
    }

    static fn toCss(s: *const @This(), dest: *Printer): PrintErr!void {
        return css.enum_property_util.toCss(@This(), s, dest);
    }

    fn hash(hasher: auto) {
        return css.implementHash(@This(), _, hasher);
    }
}

enum MediaTypeEnumerations { all, print, screen }

/// A [media type](https://drafts.csswg.org/mediaqueries/#media-types) within a media query.
pub enum MediaType {
    /// Matches all devices.
    all,
    /// Matches printers, and devices intended to reproduce a printed
    /// display, such as a web browser showing a document in “Print Preview”.
    print,
    /// Matches all devices that aren’t matched by print.
    screen,
    /// An unknown media type.
    custom: []const u8,

    static fn parse(input: *css.Parser): Result(MediaType) {
        const ident = switch (input.expectIdent()) {
            .result => |v| v,
            .err => |e| return { err: e },
        };
        return { result: MediaType.fromStr(ident) };
    }

    static fn fromStr(ident: []const u8): MediaType {
        const Map = comptime bun.ComptimeEnumMap(MediaTypeEnumerations);
        if (x := Map.getASCIIICaseInsensitive(ident)) return switch (x) {
            .all => .all,
            .print => .print,
            .screen => .screen,
        };
        return { custom: ident };
    }

    pub static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    fn hash(hasher: auto) {
        const self_val = _;
        return css.implementHash(@This(), &self_val, hasher);
    }
}

pub fn operationToCss(comptime QueryCondition: type, operator: Operator, conditions: *const ArrayList(QueryCondition), dest: *Printer): PrintErr!void {
    ValidQueryCondition(QueryCondition);
    const first = &conditions.items[0];
    toCssWithParensIfNeeded(first, dest, first.needsParens(operator, &dest.targets))?;
    if (conditions.items.len == 1) return;
    for (*item of conditions.items[1..]) {
        dest.writeChar(' ')?;
        operator.toCss(dest)?;
        dest.writeChar(' ')?;
        toCssWithParensIfNeeded(item, dest, item.needsParens(operator, &dest.targets))?;
    }
    return;
}

/// Represents a media condition.
///
/// Implements QueryCondition interface.
pub struct MediaConditionOperation {
    operator: Operator,
    conditions: ArrayList(MediaCondition),

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }
}

pub enum MediaCondition {
    feature: MediaFeature,
    not: *MediaCondition,
    operation: MediaConditionOperation,
    unknown: []const u8,

    const This = @This();

    pub static fn toCss(m: *const @This(), dest: *Printer): PrintErr!void {
        switch (m.*) {
            .feature => |f| {
                f.toCss(dest)?;
            },
            .not => |c| {
                dest.writeStr("not ")?;
                toCssWithParensIfNeeded(c, dest, c.needsParens(null, &dest.targets))?;
            },
            .operation => |operation| {
                operationToCss(MediaCondition, operation.operator, &operation.conditions, dest)?;
            },
            .unknown => |s| {
                dest.writeStr(s)?;
            },
        }

        return;
    }

    /// QueryCondition.parseFeature
    pub static fn parseFeature(input: *css.Parser): Result(MediaCondition) {
        const feature = switch (MediaFeature.parse(input)) {
            .err => |e| return { err: e },
            .result => |v| v,
        };
        return { result: MediaCondition{ .feature = feature } };
    }

    /// QueryCondition.createNegation
    pub static fn createNegation(condition: *MediaCondition): MediaCondition {
        return MediaCondition{ .not = condition };
    }

    /// QueryCondition.createOperation
    pub static fn createOperation(operator: Operator, conditions: ArrayList(MediaCondition)): MediaCondition {
        return MediaCondition{
            operation: {
                operator: operator,
                conditions: conditions,
            },
        };
    }

    /// QueryCondition.parseStyleQuery
    pub static fn parseStyleQuery(input: *css.Parser): Result(MediaCondition) {
        return { err: input.newErrorForNextToken() };
    }

    /// QueryCondition.needsParens
    pub fn needsParens(parent_operator: Operator?, targets: *const css.targets.Targets): bool {
        return switch (_) {
            .not => true,
            .operation => |operation| operation.operator != parent_operator,
            .feature => |f| f.needsParens(parent_operator, targets),
            .unknown => false,
        };
    }

    pub static fn parseWithFlags(input: *css.Parser, flags: QueryConditionFlags): Result(MediaCondition) {
        return parseQueryCondition(MediaCondition, input, flags);
    }

    pub fn deepClone(allocator: std.mem.Allocator): MediaCondition {
        return switch (_) {
            .feature => |*f| MediaCondition{ .feature = f.deepClone(allocator) },
            .not => |c| MediaCondition{ .not = bun.create(allocator, MediaCondition, c.deepClone(allocator)) },
            .operation => |op| MediaCondition{
                operation: {
                    operator: op.operator,
                    conditions: css.deepClone(MediaCondition, allocator, &op.conditions),
                },
            },
            .unknown => |s| MediaCondition{ .unknown = s },
        };
    }

    fn cloneWithSrcAndDstImportRecords(allocator: std.mem.Allocator, src: *const bun.BabyList(bun.ImportRecord), dst: *bun.BabyList(bun.ImportRecord)): MediaCondition {
        return switch (_) {
            .feature => |*f| MediaCondition{ .feature = f.cloneWithSrcAndDstImportRecords(allocator, src, dst) },
            .not => |c| MediaCondition{ .not = bun.create(allocator, MediaCondition, c.cloneWithSrcAndDstImportRecords(allocator, src, dst)) },
            .operation => |op| brk: {
                let conds = bun.handleOom(ArrayList(MediaCondition).initCapacity(allocator, op.conditions.items.len));
                for (c of op.conditions.items) {
                    conds.appendAssumeCapacity(c.cloneWithSrcAndDstImportRecords(allocator, src, dst));
                }
                break :brk MediaCondition{
                    operation: {
                        operator: op.operator,
                        conditions: conds,
                    },
                };
            },
            .unknown => |s| MediaCondition{ .unknown = s },
        };
    }

    pub static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    fn hash(hasher: auto) {
        const self_val = _;
        return css.implementHash(@This(), &self_val, hasher);
    }
}

struct UnknownBlockParser {
    static fn parseFn(_: void, i: *css.Parser): Result(void) {
        return i.expectNoErrorToken();
    }
}

fn parseUnknownMediaBlock(input: *css.Parser, start_pos: usize, orig_err: css.ParseError(css.ParserError)): Result(MediaCondition) {
    const void_val: void = undefined;
    if (e := input.parseNestedBlock(void, void_val, UnknownBlockParser.parseFn).asErr()) {
        return { err: e };
    }
    const sliced = input.sliceFrom(start_pos);
    if (!bun.strings.endsWithChar(sliced, ')')) {
        return { err: orig_err };
    }
    return { result: MediaCondition{ .unknown = sliced } };
}

/// Parse a single query condition.
pub fn parseQueryCondition(
    comptime QueryCondition: type,
    input: *css.Parser,
    flags: QueryConditionFlags,
): Result(QueryCondition) {
    input.skipWhitespace();
    const location = input.currentSourceLocation();
    const start_state = input.state();
    const start_pos = input.position();
    const neg_style = brk: {
        const tok = switch (input.next()) {
            .err => |e| return { err: e },
            .result => |v| v,
        };
        switch (tok.*) {
            .open_paren => break :brk .{ false, false },
            .ident => |ident| {
                if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "not")) break :brk .{ true, false };
            },
            .function => |f| {
                if (flags.allow_style &&
                    bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "style"))
                {
                    break :brk .{ false, true };
                }
                if (comptime QueryCondition == MediaCondition) {
                    return parseUnknownMediaBlock(input, start_pos, location.newUnexpectedTokenError(tok.*));
                }
            },
            else => {},
        }
        return { err: location.newUnexpectedTokenError(tok.*) };
    };
    const is_negation = neg_style[0];
    const is_style = neg_style[1];

    const first_condition: QueryCondition = first_condition: {
        const val: u8 = @as(u8, @intFromBool(is_negation)) << 1 | @as(u8, @intFromBool(is_style));
        // (is_negation, is_style)
        switch (val) {
            // (true, false)
            0b10 => {
                const inner_condition = switch (parseParensOrFunction(QueryCondition, input, flags)) {
                    .err => |e| return { err: e },
                    .result => |v| v,
                };
                return { result: QueryCondition.createNegation(bun.create(input.allocator(), QueryCondition, inner_condition)) };
            },
            // (true, true)
            0b11 => {
                const inner_condition = switch (QueryCondition.parseStyleQuery(input)) {
                    .err => |e| return { err: e },
                    .result => |v| v,
                };
                return { result: QueryCondition.createNegation(bun.create(input.allocator(), QueryCondition, inner_condition)) };
            },
            0b00 => break :first_condition switch (parseParenBlock(QueryCondition, input, flags)) {
                .err => |e| {
                    if (comptime QueryCondition == MediaCondition) {
                        input.reset(&start_state);
                        * = input.next();
                        return parseUnknownMediaBlock(input, start_pos, e);
                    }
                    return { err: e };
                },
                .result => |v| v,
            },
            0b01 => break :first_condition switch (QueryCondition.parseStyleQuery(input)) {
                .err => |e| return { err: e },
                .result => |v| v,
            },
        }
    };

    const op_opt = input.tryParse(Operator.parse, {}).asValue();
    if (op_opt == null) return { result: first_condition };
    const operator: Operator = op_opt.?;

    if (!flags.allow_or && operator == .@"or") {
        return { err: location.newUnexpectedTokenError(css.Token{ .ident = "or" }) };
    }

    const QueryConditionList = ArrayList(QueryCondition);
    let conditions = QueryConditionList{};
    conditions.append(
        input.allocator(),
        first_condition,
    ) catch unreachable;
    conditions.append(
        input.allocator(),
        switch (parseParensOrFunction(QueryCondition, input, flags)) {
            .err => |e| return { err: e },
            .result => |v| v,
        },
    ) catch unreachable;

    const delim = switch (operator) {
        .@"and" => "and",
        .@"or" => "or",
    };

    while (true) {
        if (input.tryParse(css.Parser.expectIdentMatching, .{delim}).isErr()) {
            return { result: QueryCondition.createOperation(operator, conditions) };
        }

        conditions.append(
            input.allocator(),
            switch (parseParensOrFunction(QueryCondition, input, flags)) {
                .err => |e| return { err: e },
                .result => |v| v,
            },
        ) catch unreachable;
    }
}

/// Parse a media condition in parentheses, or a style() function.
pub fn parseParensOrFunction(
    comptime QueryCondition: type,
    input: *css.Parser,
    flags: QueryConditionFlags,
): Result(QueryCondition) {
    input.skipWhitespace();
    const location = input.currentSourceLocation();
    const start_state = input.state();
    const start_pos = input.position();
    const t = switch (input.next()) {
        .err => |e| return { err: e },
        .result => |v| v,
    };
    switch (t.*) {
        .open_paren => {
            const res = parseParenBlock(QueryCondition, input, flags);
            if (comptime QueryCondition == MediaCondition) {
                if (e := res.asErr()) {
                    input.reset(&start_state);
                    * = input.next();
                    return parseUnknownMediaBlock(input, start_pos, e);
                }
            }
            return res;
        },
        .function => |f| {
            if (flags.allow_style &&
                bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "style"))
            {
                return QueryCondition.parseStyleQuery(input);
            }
            if (comptime QueryCondition == MediaCondition) {
                return parseUnknownMediaBlock(input, start_pos, location.newUnexpectedTokenError(t.*));
            }
        },
        else => {},
    }
    return { err: location.newUnexpectedTokenError(t.*) };
}

struct ParenBlockClosure<QueryCondition> {
    flags: QueryConditionFlags,
    fn parseNestedBlockFn(*_, i: *css.Parser): Result(QueryCondition) {
        if (inner := i.tryParse(@This().tryParseFn, .{_}).asValue()) {
            return { result: inner };
        }

        return QueryCondition.parseFeature(i);
    }

    static fn tryParseFn(i: *css.Parser, ctx: *@This()): Result(QueryCondition) {
        return parseQueryCondition(QueryCondition, i, ctx.flags);
    }
}

fn parseParenBlock(
    comptime QueryCondition: type,
    input: *css.Parser,
    flags: QueryConditionFlags,
): Result(QueryCondition) {
    // `( <media-condition> )` allows `or` even after a media type: `screen and ((a) or (b))`.
    let inner_flags = flags;
    inner_flags.allow_or = true;
    inner_flags.in_parens = true;
    let closure: ParenBlockClosure<QueryCondition> = {
        flags: inner_flags,
    };
    return input.parseNestedBlock(QueryCondition, &closure, @TypeOf(closure).parseNestedBlockFn);
}

/// A [media feature](https://drafts.csswg.org/mediaqueries/#typedef-media-feature)
pub const MediaFeature = QueryFeature(MediaFeatureId);

pub enum MediaFeatureId {
    /// The [width](https://w3c.github.io/csswg-drafts/mediaqueries-5/#width) media feature.
    width,
    /// The [height](https://w3c.github.io/csswg-drafts/mediaqueries-5/#height) media feature.
    height,
    /// The [aspect-ratio](https://w3c.github.io/csswg-drafts/mediaqueries-5/#aspect-ratio) media feature.
    @"aspect-ratio",
    /// The [orientation](https://w3c.github.io/csswg-drafts/mediaqueries-5/#orientation) media feature.
    orientation,
    /// The [overflow-block](https://w3c.github.io/csswg-drafts/mediaqueries-5/#overflow-block) media feature.
    @"overflow-block",
    /// The [overflow-inline](https://w3c.github.io/csswg-drafts/mediaqueries-5/#overflow-inline) media feature.
    @"overflow-inline",
    /// The [horizontal-viewport-segments](https://w3c.github.io/csswg-drafts/mediaqueries-5/#horizontal-viewport-segments) media feature.
    @"horizontal-viewport-segments",
    /// The [vertical-viewport-segments](https://w3c.github.io/csswg-drafts/mediaqueries-5/#vertical-viewport-segments) media feature.
    @"vertical-viewport-segments",
    /// The [display-mode](https://w3c.github.io/csswg-drafts/mediaqueries-5/#display-mode) media feature.
    @"display-mode",
    /// The [resolution](https://w3c.github.io/csswg-drafts/mediaqueries-5/#resolution) media feature.
    resolution,
    /// The [scan](https://w3c.github.io/csswg-drafts/mediaqueries-5/#scan) media feature.
    scan,
    /// The [grid](https://w3c.github.io/csswg-drafts/mediaqueries-5/#grid) media feature.
    grid,
    /// The [update](https://w3c.github.io/csswg-drafts/mediaqueries-5/#update) media feature.
    update,
    /// The [environment-blending](https://w3c.github.io/csswg-drafts/mediaqueries-5/#environment-blending) media feature.
    @"environment-blending",
    /// The [color](https://w3c.github.io/csswg-drafts/mediaqueries-5/#color) media feature.
    color,
    /// The [color-index](https://w3c.github.io/csswg-drafts/mediaqueries-5/#color-index) media feature.
    @"color-index",
    /// The [monochrome](https://w3c.github.io/csswg-drafts/mediaqueries-5/#monochrome) media feature.
    monochrome,
    /// The [color-gamut](https://w3c.github.io/csswg-drafts/mediaqueries-5/#color-gamut) media feature.
    @"color-gamut",
    /// The [dynamic-range](https://w3c.github.io/csswg-drafts/mediaqueries-5/#dynamic-range) media feature.
    @"dynamic-range",
    /// The [inverted-colors](https://w3c.github.io/csswg-drafts/mediaqueries-5/#inverted-colors) media feature.
    @"inverted-colors",
    /// The [pointer](https://w3c.github.io/csswg-drafts/mediaqueries-5/#pointer) media feature.
    pointer,
    /// The [hover](https://w3c.github.io/csswg-drafts/mediaqueries-5/#hover) media feature.
    hover,
    /// The [any-pointer](https://w3c.github.io/csswg-drafts/mediaqueries-5/#any-pointer) media feature.
    @"any-pointer",
    /// The [any-hover](https://w3c.github.io/csswg-drafts/mediaqueries-5/#any-hover) media feature.
    @"any-hover",
    /// The [nav-controls](https://w3c.github.io/csswg-drafts/mediaqueries-5/#nav-controls) media feature.
    @"nav-controls",
    /// The [video-color-gamut](https://w3c.github.io/csswg-drafts/mediaqueries-5/#video-color-gamut) media feature.
    @"video-color-gamut",
    /// The [video-dynamic-range](https://w3c.github.io/csswg-drafts/mediaqueries-5/#video-dynamic-range) media feature.
    @"video-dynamic-range",
    /// The [scripting](https://w3c.github.io/csswg-drafts/mediaqueries-5/#scripting) media feature.
    scripting,
    /// The [prefers-reduced-motion](https://w3c.github.io/csswg-drafts/mediaqueries-5/#prefers-reduced-motion) media feature.
    @"prefers-reduced-motion",
    /// The [prefers-reduced-transparency](https://w3c.github.io/csswg-drafts/mediaqueries-5/#prefers-reduced-transparency) media feature.
    @"prefers-reduced-transparency",
    /// The [prefers-contrast](https://w3c.github.io/csswg-drafts/mediaqueries-5/#prefers-contrast) media feature.
    @"prefers-contrast",
    /// The [forced-colors](https://w3c.github.io/csswg-drafts/mediaqueries-5/#forced-colors) media feature.
    @"forced-colors",
    /// The [prefers-color-scheme](https://w3c.github.io/csswg-drafts/mediaqueries-5/#prefers-color-scheme) media feature.
    @"prefers-color-scheme",
    /// The [prefers-reduced-data](https://w3c.github.io/csswg-drafts/mediaqueries-5/#prefers-reduced-data) media feature.
    @"prefers-reduced-data",
    /// The [device-width](https://w3c.github.io/csswg-drafts/mediaqueries-5/#device-width) media feature.
    @"device-width",
    /// The [device-height](https://w3c.github.io/csswg-drafts/mediaqueries-5/#device-height) media feature.
    @"device-height",
    /// The [device-aspect-ratio](https://w3c.github.io/csswg-drafts/mediaqueries-5/#device-aspect-ratio) media feature.
    @"device-aspect-ratio",

    /// The non-standard -webkit-device-pixel-ratio media feature.
    @"-webkit-device-pixel-ratio",
    /// The non-standard -moz-device-pixel-ratio media feature.
    @"-moz-device-pixel-ratio",

    pub const valueType = css.DeriveValueType(@This(), ValueTypeMap).valueType;

    pub const ValueTypeMap = .{
        .width = MediaFeatureType.length,
        .height = MediaFeatureType.length,
        .@"aspect-ratio" = MediaFeatureType.ratio,
        .orientation = MediaFeatureType.ident,
        .@"overflow-block" = MediaFeatureType.ident,
        .@"overflow-inline" = MediaFeatureType.ident,
        .@"horizontal-viewport-segments" = MediaFeatureType.integer,
        .@"vertical-viewport-segments" = MediaFeatureType.integer,
        .@"display-mode" = MediaFeatureType.ident,
        .resolution = MediaFeatureType.resolution,
        .scan = MediaFeatureType.ident,
        .grid = MediaFeatureType.boolean,
        .update = MediaFeatureType.ident,
        .@"environment-blending" = MediaFeatureType.ident,
        .color = MediaFeatureType.integer,
        .@"color-index" = MediaFeatureType.integer,
        .monochrome = MediaFeatureType.integer,
        .@"color-gamut" = MediaFeatureType.ident,
        .@"dynamic-range" = MediaFeatureType.ident,
        .@"inverted-colors" = MediaFeatureType.ident,
        .pointer = MediaFeatureType.ident,
        .hover = MediaFeatureType.ident,
        .@"any-pointer" = MediaFeatureType.ident,
        .@"any-hover" = MediaFeatureType.ident,
        .@"nav-controls" = MediaFeatureType.ident,
        .@"video-color-gamut" = MediaFeatureType.ident,
        .@"video-dynamic-range" = MediaFeatureType.ident,
        .scripting = MediaFeatureType.ident,
        .@"prefers-reduced-motion" = MediaFeatureType.ident,
        .@"prefers-reduced-transparency" = MediaFeatureType.ident,
        .@"prefers-contrast" = MediaFeatureType.ident,
        .@"forced-colors" = MediaFeatureType.ident,
        .@"prefers-color-scheme" = MediaFeatureType.ident,
        .@"prefers-reduced-data" = MediaFeatureType.ident,
        .@"device-width" = MediaFeatureType.length,
        .@"device-height" = MediaFeatureType.length,
        .@"device-aspect-ratio" = MediaFeatureType.ratio,
        .@"-webkit-device-pixel-ratio" = MediaFeatureType.number,
        .@"-moz-device-pixel-ratio" = MediaFeatureType.number,
    };

    fn toCssWithPrefix(
        prefix: []const u8,
        dest: *Printer,
    ): PrintErr!void {
        switch (_) {
            .@"-webkit-device-pixel-ratio" => {
                return dest.writeFmt("-webkit-{s}device-pixel-ratio", .{prefix});
            },
            else => {
                dest.writeStr(prefix)?;
                return _.toCss(dest);
            },
        }
    }

    fn asStr(): []const u8 {
        return css.enum_property_util.asStr(@This(), _);
    }

    static fn parse(input: *css.Parser): Result(@This()) {
        return css.enum_property_util.parse(@This(), input);
    }

    static fn toCss(s: *const @This(), dest: *Printer): PrintErr!void {
        return css.enum_property_util.toCss(@This(), s, dest);
    }

    fn hash(hasher: auto) {
        return css.implementHash(@This(), _, hasher);
    }
}

pub fn QueryFeature(comptime FeatureId: type): type {
    return union(enum) {
        /// A plain media feature, e.g. `(min-width: 240px)`.
        plain: struct {
            /// The name of the feature.
            name: MediaFeatureName(FeatureId),
            /// The feature value.
            value: MediaFeatureValue,

            pub fn eql(lhs: *const @This(), rhs: *const @This()): bool {
                return css.implementEql(@This(), lhs, rhs);
            }

            pub fn __generateHash() void {}
        },

        /// A boolean feature, e.g. `(hover)`.
        boolean: struct {
            /// The name of the feature.
            name: MediaFeatureName(FeatureId),

            pub fn eql(lhs: *const @This(), rhs: *const @This()): bool {
                return css.implementEql(@This(), lhs, rhs);
            }

            pub fn __generateHash() void {}
        },

        /// A range, e.g. `(width > 240px)`.
        range: struct {
            /// The name of the feature.
            name: MediaFeatureName(FeatureId),
            /// A comparator.
            operator: MediaFeatureComparison,
            /// The feature value.
            value: MediaFeatureValue,

            pub fn eql(lhs: *const @This(), rhs: *const @This()): bool {
                return css.implementEql(@This(), lhs, rhs);
            }

            pub fn __generateHash() void {}
        },

        /// An interval, e.g. `(120px < width < 240px)`.
        interval: struct {
            /// The name of the feature.
            name: MediaFeatureName(FeatureId),
            /// A start value.
            start: MediaFeatureValue,
            /// A comparator for the start value.
            start_operator: MediaFeatureComparison,
            /// The end value.
            end: MediaFeatureValue,
            /// A comparator for the end value.
            end_operator: MediaFeatureComparison,

            pub fn eql(lhs: *const @This(), rhs: *const @This()): bool {
                return css.implementEql(@This(), lhs, rhs);
            }

            pub fn __generateHash() void {}
        },

        const This = @This();

        pub fn deepClone(allocator: std.mem.Allocator): This {
            return switch (_) {
                .plain => .{
                    .plain = .{
                        .name = _.plain.name,
                        .value = _.plain.value.deepClone(allocator),
                    },
                },
                .boolean => .{
                    .boolean = .{
                        .name = _.boolean.name,
                    },
                },
                .range => .{
                    .range = .{
                        .name = _.range.name,
                        .operator = _.range.operator,
                        .value = _.range.value.deepClone(allocator),
                    },
                },
                .interval => .{
                    .interval = .{
                        .name = _.interval.name,
                        .start = _.interval.start.deepClone(allocator),
                        .start_operator = _.interval.start_operator,
                        .end = _.interval.end.deepClone(allocator),
                        .end_operator = _.interval.end_operator,
                    },
                },
            };
        }

        fn cloneWithSrcAndDstImportRecords(allocator: std.mem.Allocator, src: *const bun.BabyList(bun.ImportRecord), dst: *bun.BabyList(bun.ImportRecord)): This {
            return switch (_) {
                .plain => .{
                    .plain = .{
                        .name = _.plain.name,
                        .value = _.plain.value.cloneWithSrcAndDstImportRecords(allocator, src, dst),
                    },
                },
                .boolean => .{
                    .boolean = .{
                        .name = _.boolean.name,
                    },
                },
                .range => .{
                    .range = .{
                        .name = _.range.name,
                        .operator = _.range.operator,
                        .value = _.range.value.cloneWithSrcAndDstImportRecords(allocator, src, dst),
                    },
                },
                .interval => .{
                    .interval = .{
                        .name = _.interval.name,
                        .start = _.interval.start.cloneWithSrcAndDstImportRecords(allocator, src, dst),
                        .start_operator = _.interval.start_operator,
                        .end = _.interval.end.cloneWithSrcAndDstImportRecords(allocator, src, dst),
                        .end_operator = _.interval.end_operator,
                    },
                },
            };
        }

        pub static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
            return css.implementEql(@This(), lhs, rhs);
        }

        pub fn hash(hasher: auto) {
            return css.implementHash(@This(), &_, hasher);
        }

        pub fn needsParens(parent_operator: Operator?, targets: *const css.Targets): bool {
            return parent_operator != .@"and" &&
                _ == .interval &&
                targets.shouldCompileSame(.media_interval_syntax);
        }

        pub fn toCss(dest: *Printer): PrintErr!void {
            dest.writeChar('(')?;

            switch (_) {
                .boolean => {
                    _.boolean.name.toCss(dest)?;
                },
                .plain => {
                    _.plain.name.toCss(dest)?;
                    dest.delim(':', false)?;
                    _.plain.value.toCss(dest)?;
                },
                .range => {
                    // If range syntax is unsupported, use min/max prefix if possible.
                    if (dest.targets.shouldCompileSame(.media_range_syntax)) {
                        return writeMinMax(
                            &_.range.operator,
                            FeatureId,
                            &_.range.name,
                            &_.range.value,
                            dest,
                        );
                    }
                    _.range.name.toCss(dest)?;
                    _.range.operator.toCss(dest)?;
                    _.range.value.toCss(dest)?;
                },
                .interval => |interval| {
                    if (dest.targets.shouldCompileSame(.media_interval_syntax)) {
                        writeMinMax(
                            &interval.start_operator.opposite(),
                            FeatureId,
                            &interval.name,
                            &interval.start,
                            dest,
                        )?;
                        dest.writeStr(" and (")?;
                        return writeMinMax(
                            &interval.end_operator,
                            FeatureId,
                            &interval.name,
                            &interval.end,
                            dest,
                        );
                    }

                    interval.start.toCss(dest)?;
                    interval.start_operator.toCss(dest)?;
                    interval.name.toCss(dest)?;
                    interval.end_operator.toCss(dest)?;
                    interval.end.toCss(dest)?;
                },
            }

            return dest.writeChar(')');
        }

        pub static fn parse(input: *css.Parser): Result(This) {
            switch (input.tryParse(parseNameFirst, .{})) {
                .result => |res| {
                    return .{ .result = res };
                },
                .err => |e| {
                    if (e.kind == .custom && e.kind.custom == .invalid_media_query) {
                        return .{ .err = e };
                    }
                    return parseValueFirst(input);
                },
            }
            return .success;
        }

        pub static fn parseNameFirst(input: *css.Parser): Result(This) {
            const name_pair = switch (MediaFeatureName(FeatureId).parse(input)) {
                .err => |e| return .{ .err = e },
                .result => |v| v,
            };
            const name: MediaFeatureName(FeatureId) = name_pair[0];
            const legacy_op: MediaFeatureComparison? = name_pair[1];

            let operator: MediaFeatureComparison? = null;
            if (op_val := input.tryParse(consumeOperationOrColon, .{true}).asValue()) {
                operator = op_val;
            } else {
                return .{
                    .result = .{
                        .boolean = .{ .name = name },
                    },
                };
            }

            if (operator != null && legacy_op != null) {
                return .{ .err = input.newCustomError(css.ParserError.invalid_media_query) };
            }

            const value = switch (MediaFeatureValue.parse(input, name.valueType())) {
                .err => |e| return .{ .err = e },
                .result => |v| v,
            };
            if (!value.checkType(name.valueType())) {
                return .{ .err = input.newCustomError(css.ParserError.invalid_media_query) };
            }

            if (op := operator ?? legacy_op) {
                if (!name.valueType().allowsRanges()) {
                    return .{ .err = input.newCustomError(css.ParserError.invalid_media_query) };
                }

                return .{ .result = .{
                    .range = .{
                        .name = name,
                        .operator = op,
                        .value = value,
                    },
                } };
            } else {
                return .{ .result = .{
                    .plain = .{
                        .name = name,
                        .value = value,
                    },
                } };
            }
        }

        pub static fn parseValueFirst(input: *css.Parser): Result(This) {
            // We need to find the feature name first so we know the type.
            const start = input.state();
            const name = name: {
                while (true) {
                    if (result := MediaFeatureName(FeatureId).parse(input).asValue()) {
                        const name: MediaFeatureName(FeatureId) = result[0];
                        const legacy_op: MediaFeatureComparison? = result[1];
                        if (legacy_op != null) {
                            return .{ .err = input.newCustomError(css.ParserError.invalid_media_query) };
                        }
                        break :name name;
                    }
                    if (input.isExhausted()) {
                        return .{ .err = input.newCustomError(css.ParserError.invalid_media_query) };
                    }
                }
            };

            input.reset(&start);

            // Now we can parse the first value.
            const value = switch (MediaFeatureValue.parse(input, name.valueType())) {
                .err => |e| return .{ .err = e },
                .result => |v| v,
            };
            const operator = switch (consumeOperationOrColon(input, false)) {
                .err => |e| return .{ .err = e },
                .result => |v| v,
            };

            // Skip over the feature name again.
            {
                const parsed_pair = switch (MediaFeatureName(FeatureId).parse(input)) {
                    .err => |e| return .{ .err = e },
                    .result => |v| v,
                };
                const feature_name = parsed_pair[0];
                const blah = parsed_pair[1];
                * = blah;
                bun.debugAssert(feature_name.eql(&name));
            }

            if (!name.valueType().allowsRanges() || !value.checkType(name.valueType())) {
                return .{ .err = input.newCustomError(css.ParserError.invalid_media_query) };
            }

            if (end_operator_ := input.tryParse(consumeOperationOrColon, .{false}).asValue()) {
                const start_operator = operator.?;
                const end_operator = end_operator_.?;
                // Start and end operators must be matching.
                const GT: u8 = comptime @intFromEnum(MediaFeatureComparison.@"greater-than");
                const GTE: u8 = comptime @intFromEnum(MediaFeatureComparison.@"greater-than-equal");
                const LT: u8 = comptime @intFromEnum(MediaFeatureComparison.@"less-than");
                const LTE: u8 = comptime @intFromEnum(MediaFeatureComparison.@"less-than-equal");
                const check_val: u8 = @intFromEnum(start_operator) | @intFromEnum(end_operator);
                if (check_val != (GT | GT) &&
                    check_val != (GT | GTE) &&
                    check_val != (GTE | GTE) &&
                    check_val != (LT | LT) &&
                    check_val != (LT | LTE) &&
                    check_val != (LTE | LTE))
                {
                    return .{ .err = input.newCustomError(css.ParserError.invalid_media_query) };
                }

                const end_value = switch (MediaFeatureValue.parse(input, name.valueType())) {
                    .err => |e| return .{ .err = e },
                    .result => |v| v,
                };
                if (!end_value.checkType(name.valueType())) {
                    return .{ .err = input.newCustomError(css.ParserError.invalid_media_query) };
                }

                return .{ .result = .{
                    .interval = .{
                        .name = name,
                        .start = value,
                        .start_operator = start_operator,
                        .end = end_value,
                        .end_operator = end_operator,
                    },
                } };
            } else {
                const final_operator = operator.?.opposite();
                return .{ .result = .{
                    .range = .{
                        .name = name,
                        .operator = final_operator,
                        .value = value,
                    },
                } };
            }
        }
    };
}

/// Consumes `<`, `<=`, `>`, `>=` or `=`, or returns an error.
fn consumeOperation(input: *css.Parser): Result(MediaFeatureComparison) {
    const location = input.currentSourceLocation();
    const token = switch (input.next()) {
        .err => |e| return { err: e },
        .result => |v| v.*,
    };
    return finishOperation(input, location, token);
}

fn finishOperation(input: *css.Parser, location: css.SourceLocation, token: css.Token): Result(MediaFeatureComparison) {
    const first_delim = switch (token) {
        .delim => |oper| oper,
        else => return { err: location.newUnexpectedTokenError(token) },
    };

    switch (first_delim) {
        '=' => return { result: .equal },
        '>' => {
            if (input.tryParse(css.Parser.expectDelim, .{'='}).isOk()) {
                return { result: .@"greater-than-equal" };
            }
            return { result: .@"greater-than" };
        },
        '<' => {
            if (input.tryParse(css.Parser.expectDelim, .{'='}).isOk()) {
                return { result: .@"less-than-equal" };
            }
            return { result: .@"less-than" };
        },
        else => return { err: location.newUnexpectedTokenError({ delim: first_delim }) },
    }
}

/// Consumes an operation or a colon, or returns an error.
fn consumeOperationOrColon(input: *css.Parser, allow_colon: bool): Result(MediaFeatureComparison?) {
    const location = input.currentSourceLocation();
    const token = switch (input.next()) {
        .err => |e| return { err: e },
        .result => |v| v.*,
    };
    if (allow_colon && token == .colon) {
        return { result: null };
    }
    const Res = Result(MediaFeatureComparison?);
    return switch (finishOperation(input, location, token)) {
        .err => |e| Res{ err: e },
        .result => |v| Res{ result: v },
    };
}

pub enum MediaFeatureComparison: u8 {
    /// `=`
    equal = 1,
    /// `>`
    @"greater-than" = 2,
    /// `>=`
    @"greater-than-equal" = 4,
    /// `<`
    @"less-than" = 8,
    /// `<=`
    @"less-than-equal" = 16,

    pub fn asStr(): []const u8 {
        return css.enum_property_util.asStr(@This(), _);
    }

    pub static fn toCss(s: @This(), dest: *Printer): PrintErr!void {
        switch (s) {
            .equal => {
                dest.delim('=', true)?;
            },
            .@"greater-than" => {
                dest.delim('>', true)?;
            },
            .@"greater-than-equal" => {
                dest.whitespace()?;
                dest.writeStr(">=")?;
                dest.whitespace()?;
            },
            .@"less-than" => {
                dest.delim('<', true)?;
            },
            .@"less-than-equal" => {
                dest.whitespace()?;
                dest.writeStr("<=")?;
                dest.whitespace()?;
            },
        }
    }

    pub fn opposite(): @This() {
        return switch (_) {
            .@"greater-than" => .@"less-than",
            .@"greater-than-equal" => .@"less-than-equal",
            .@"less-than" => .@"greater-than",
            .@"less-than-equal" => .@"greater-than-equal",
            .equal => .equal,
        };
    }
}

/// [media feature value](https://drafts.csswg.org/mediaqueries/#typedef-mf-value) within a media query.
///
/// See [MediaFeature](MediaFeature).
pub enum MediaFeatureValue {
    /// A length value.
    length: Length,
    /// A number value.
    number: CSSNumber,
    /// An integer value.
    integer: CSSInteger,
    /// A boolean value.
    boolean: bool,
    /// A resolution.
    resolution: Resolution,
    /// A ratio.
    ratio: Ratio,
    /// An identifier.
    ident: Ident,
    /// An environment variable reference.
    env: EnvironmentVariable,

    pub static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    fn deepClone(allocator: std.mem.Allocator): MediaFeatureValue {
        return switch (_) {
            .length => |l| MediaFeatureValue{ length: l.deepClone(allocator) },
            .number => |n| MediaFeatureValue{ number: n },
            .integer => |i| MediaFeatureValue{ integer: i },
            .boolean => |b| MediaFeatureValue{ boolean: b },
            .resolution => |r| MediaFeatureValue{ resolution: r },
            .ratio => |r| MediaFeatureValue{ ratio: r },
            .ident => |i| MediaFeatureValue{ ident: i },
            .env => |e| MediaFeatureValue{ env: e.deepClone(allocator) },
        };
    }

    fn cloneWithSrcAndDstImportRecords(allocator: std.mem.Allocator, src: *const bun.BabyList(bun.ImportRecord), dst: *bun.BabyList(bun.ImportRecord)): MediaFeatureValue {
        return switch (_) {
            .length => |l| MediaFeatureValue{ length: l.deepClone(allocator) },
            .number => |n| MediaFeatureValue{ number: n },
            .integer => |i| MediaFeatureValue{ integer: i },
            .boolean => |b| MediaFeatureValue{ boolean: b },
            .resolution => |r| MediaFeatureValue{ resolution: r },
            .ratio => |r| MediaFeatureValue{ ratio: r },
            .ident => |i| MediaFeatureValue{ ident: i },
            .env => |e| MediaFeatureValue{ env: e.cloneWithImportRecords(allocator, src, dst) },
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        return switch (_.*) {
            .length => |l| l.deinit(allocator),
            .number => {},
            .integer => {},
            .boolean => {},
            .resolution => {},
            .ratio => {},
            .ident => {},
            .env => |*env| env.deinit(allocator),
        };
    }

    static fn toCss(
        s: *const @This(),
        dest: *Printer,
    ): PrintErr!void {
        switch (s.*) {
            .length => |len| return len.toCss(dest),
            .number => |num| return CSSNumberFns.toCss(&num, dest),
            .integer => |int| return CSSIntegerFns.toCss(&int, dest),
            .boolean => |b| {
                if (b) {
                    return dest.writeChar('1');
                } else {
                    return dest.writeChar('0');
                }
            },
            .resolution => |res| return res.toCss(dest),
            .ratio => |ratio| return ratio.toCss(dest),
            .ident => |id| return IdentFns.toCss(id, dest),
            .env => |env| return env.toCss(dest, false),
        }
    }

    fn checkType(expected_type: MediaFeatureType): bool {
        const vt = _.valueType();
        if (expected_type == .unknown || vt == .unknown) return true;
        return expected_type == vt;
    }

    /// Parses a single media query feature value, with an expected type.
    /// If the type is unknown, pass MediaFeatureType::Unknown instead.
    static fn parse(input: *css.Parser, expected_type: MediaFeatureType): Result(MediaFeatureValue) {
        const parseKnownFn = @field(MediaFeatureValue, "parseKnown");
        if (value := input.tryParse(parseKnownFn, .{expected_type}).asValue()) {
            return { result: value };
        }

        return MediaFeatureValue.parseUnknown(input);
    }

    static fn parseKnown(input: *css.Parser, expected_type: MediaFeatureType): Result(MediaFeatureValue) {
        return {
            result: switch (expected_type) {
                .boolean => {
                    const value = switch (CSSIntegerFns.parse(input)) {
                        .err => |e| return { err: e },
                        .result => |v| v,
                    };
                    if (value != 0 && value != 1) return { err: input.newCustomError(css.ParserError.invalid_value) };
                    return { result: { boolean: value == 1 } };
                },
                .number => MediaFeatureValue{ number: switch (CSSNumberFns.parse(input)) {
                    .result => |v| v,
                    .err => |e| return { err: e },
                } },
                .integer => MediaFeatureValue{ integer: switch (CSSIntegerFns.parse(input)) {
                    .result => |v| v,
                    .err => |e| return { err: e },
                } },
                .length => MediaFeatureValue{ length: switch (Length.parse(input)) {
                    .result => |v| v,
                    .err => |e| return { err: e },
                } },
                .resolution => MediaFeatureValue{ resolution: switch (Resolution.parse(input)) {
                    .result => |v| v,
                    .err => |e| return { err: e },
                } },
                .ratio => MediaFeatureValue{ ratio: switch (Ratio.parse(input)) {
                    .result => |v| v,
                    .err => |e| return { err: e },
                } },
                .ident => MediaFeatureValue{ ident: switch (IdentFns.parse(input)) {
                    .result => |v| v,
                    .err => |e| return { err: e },
                } },
                .unknown => return { err: input.newCustomError(.invalid_value) },
            },
        };
    }

    static fn parseUnknown(input: *css.Parser): Result(MediaFeatureValue) {
        // Ratios are ambiguous with numbers because the second param is optional (e.g. 2/1 == 2).
        // We require the / delimiter when parsing ratios so that 2/1 ends up as a ratio and 2 is
        // parsed as a number.
        if (ratio := input.tryParse(Ratio.parseRequired, {}).asValue()) return { result: { ratio: ratio } };

        // Parse number next so that unitless values are not parsed as lengths.
        if (num := input.tryParse(CSSNumberFns.parse, {}).asValue()) return { result: { number: num } };

        if (res := input.tryParse(Length.parse, {}).asValue()) return { result: { length: res } };

        if (res := input.tryParse(Resolution.parse, {}).asValue()) return { result: { resolution: res } };

        const env_opts = css.ParserOptions.default(input.allocator(), null);
        if (env := input.tryParse(EnvironmentVariable.parse, .{ &env_opts, @as(usize, 0) }).asValue()) return { result: { env: env } };

        const ident = switch (IdentFns.parse(input)) {
            .err => |e| return { err: e },
            .result => |v| v,
        };
        return { result: { ident: ident } };
    }

    fn addF32(allocator: Allocator, other: f32): MediaFeatureValue {
        return switch (_) {
            .length => |len| MediaFeatureValue{ length: len.add(allocator, Length.px(other)) },
            // .length => |len| .{
            //     .length = .{
            //         .value = .{ .px = other },
            //     },
            // },
            .number => |num| MediaFeatureValue{ number: num + other },
            .integer => |num| MediaFeatureValue{ integer: num + if (css.signfns.isSignPositive(other)) @as(i32, 1) else @as(i32, -1) },
            .boolean => |v| MediaFeatureValue{ boolean: v },
            .resolution => |res| MediaFeatureValue{ resolution: res.addF32(allocator, other) },
            .ratio => |ratio| MediaFeatureValue{ ratio: ratio.addF32(allocator, other) },
            .ident => |id| MediaFeatureValue{ ident: id },
            .env => |env| MediaFeatureValue{ env: env }, // TODO: calc support
        };
    }

    pub fn valueType(): MediaFeatureType {
        return switch (_) {
            .length => .length,
            .number => .number,
            .integer => .integer,
            .boolean => .boolean,
            .resolution => .resolution,
            .ratio => .ratio,
            .ident => .ident,
            .env => .unknown,
        };
    }
}

/// The type of a media feature.
pub enum MediaFeatureType {
    /// A length value.
    length,
    /// A number value.
    number,
    /// An integer value.
    integer,
    /// A boolean value, either 0 or 1.
    boolean,
    /// A resolution.
    resolution,
    /// A ratio.
    ratio,
    /// An identifier.
    ident,
    /// An unknown type.
    unknown,

    fn allowsRanges(): bool {
        return switch (_) {
            .length, .number, .integer, .resolution, .ratio, .unknown => true,
            .boolean, .ident => false,
        };
    }
}

pub const MaybeMediaFeatureComparison = MediaFeatureComparison?;

pub fn MediaFeatureName(comptime FeatureId: type): type {
    return union(enum) {
        /// A standard media query feature identifier.
        standard: FeatureId,

        /// A custom author-defined environment variable.
        custom: DashedIdent,

        /// An unknown environment variable.
        unknown: Ident,

        const This = @This();

        pub static fn eql(lhs: *const This, rhs: *const This): bool {
            if (@intFromEnum(lhs.*) != @intFromEnum(rhs.*)) return false;
            return switch (lhs.*) {
                .standard => |fid| fid == rhs.standard,
                .custom => |ident| bun.strings.eql(ident.v, rhs.custom.v),
                .unknown => |ident| bun.strings.eql(ident.v, rhs.unknown.v),
            };
        }

        pub fn valueType(): MediaFeatureType {
            return switch (_) {
                .standard => |standard| standard.valueType(),
                else => .unknown,
            };
        }

        pub static fn toCss(s: *const @This(), dest: *Printer): PrintErr!void {
            return switch (s.*) {
                .standard => |v| v.toCss(dest),
                .custom => |d| DashedIdentFns.toCss(d, dest),
                .unknown => |v| IdentFns.toCss(v, dest),
            };
        }

        pub fn toCssWithPrefix(prefix: []const u8, dest: *Printer): PrintErr!void {
            return switch (_) {
                .standard => |v| v.toCssWithPrefix(prefix, dest),
                .custom => |d| {
                    dest.writeStr(prefix)?;
                    return DashedIdentFns.toCss(d, dest);
                },
                .unknown => |v| {
                    dest.writeStr(prefix)?;
                    return IdentFns.toCss(v, dest);
                },
            };
        }

        /// Parses a media feature name.
        pub static fn parse(input: *css.Parser): Result(struct { This, MaybeMediaFeatureComparison }) {
            const ident = switch (input.expectIdent()) {
                .err => |e| return { err: e },
                .result => |v| v,
            };

            if (bun.strings.startsWith(ident, "--")) {
                return { result: .{
                    {
                        custom: { v: ident },
                    },
                    null,
                } };
            }

            let name = ident;

            // Webkit places its prefixes before "min" and "max". Remove it first, and
            // re-add after removing min/max.
            const is_webkit = bun.strings.startsWithCaseInsensitiveAscii(name, "-webkit-");
            if (is_webkit) {
                name = name[8..];
            }

            const comparator: MediaFeatureComparison? = comparator: {
                if (bun.strings.startsWithCaseInsensitiveAscii(name, "min-")) {
                    name = name[4..];
                    break :comparator .@"greater-than-equal";
                } else if (bun.strings.startsWithCaseInsensitiveAscii(name, "max-")) {
                    name = name[4..];
                    break :comparator .@"less-than-equal";
                } else break :comparator null;
            };

            let free_str = false;
            const _name_guard = SliceFreeGuard{
                alloc: input.allocator(),
                slice: if (is_webkit) name: {
                    // PERF: stack buffer here?
                    free_str = true;
                    // If we made an allocation let's try to free it,
                    // this only works if FeatureId doesn't hold any references to the input string.
                    // i.e. it is an enum
                    comptime {
                        std.debug.assert(@typeInfo(FeatureId) == .@"enum");
                    }
                    break :name bun.handleOom(std.fmt.allocPrint(input.allocator(), "-webkit-{s}", .{name}));
                } else name,
                active: is_webkit,
            };
            const final_name = _name_guard.slice;

            if (standard := css.parse_utility.parseString(
                input.allocator(),
                FeatureId,
                final_name,
                FeatureId.parse,
            ).asValue()) {
                return { result: .{
                    { standard: standard },
                    comparator,
                } };
            }

            return { result: .{
                {
                    unknown: { v: ident },
                },
                null,
            } };
        }

        pub fn hash(hasher: auto) {
            return css.implementHash(@This(), &_, hasher);
        }
    };
}

fn writeMinMax(
    operator: *const MediaFeatureComparison,
    comptime FeatureId: type,
    name: *const MediaFeatureName(FeatureId),
    value: *const MediaFeatureValue,
    dest: *Printer,
): PrintErr!void {
    const prefix = switch (operator.*) {
        .@"greater-than", .@"greater-than-equal" => "min-",
        .@"less-than", .@"less-than-equal" => "max-",
        .equal => null,
    };

    if (p := prefix) {
        name.toCssWithPrefix(p, dest)?;
    } else {
        name.toCss(dest)?;
    }

    dest.delim(':', false)?;

    let adjusted_guard = OptValDeinitWithAllocGuard<MediaFeatureValue>{
        val: switch (operator.*) {
            .@"greater-than" => value.deepClone(dest.allocator).addF32(dest.allocator, 0.001),
            .@"less-than" => value.deepClone(dest.allocator).addF32(dest.allocator, -0.001),
            else => null,
        },
        alloc: dest.allocator,
    };

    if (*val := adjusted_guard.val) {
        val.toCss(dest)?;
    } else {
        value.toCss(dest)?;
    }

    return dest.writeChar(')');
}

import bun from "bun";

const ArrayList = unsafe { std.ArrayListUnmanaged };
const Allocator = std.mem.Allocator;
