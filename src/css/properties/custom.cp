// Source: bun-v1.5.0 src/css/properties/custom.rs | Eco: standalone
import css from "../css_parser.zig";
import css_values from "../values/values.zig";
pub const Printer = css.Printer;
pub const PrintErr = css.PrintErr;
const DashedIdent = css_values.ident.DashedIdent;
const DashedIdentFns = css_values.ident.DashedIdentFns;
const Ident = css_values.ident.Ident;
const IdentFns = css_values.ident.IdentFns;
pub const Result = css.Result;

pub const CssColor = css.css_values.color.CssColor;
pub const RGBA = css.css_values.color.RGBA;
pub const SRGB = css.css_values.color.SRGB;
pub const HSL = css.css_values.color.HSL;
pub const CSSInteger = css.css_values.number.CSSInteger;
pub const CSSIntegerFns = css.css_values.number.CSSIntegerFns;
pub const CSSNumberFns = css.css_values.number.CSSNumberFns;
pub const Percentage = css.css_values.percentage.Percentage;
pub const Url = css.css_values.url.Url;
pub const DashedIdentReference = css.css_values.ident.DashedIdentReference;
pub const CustomIdent = css.css_values.ident.CustomIdent;
pub const CustomIdentFns = css.css_values.ident.CustomIdentFns;
pub const LengthValue = css.css_values.length.LengthValue;
pub const Angle = css.css_values.angle.Angle;
pub const Time = css.css_values.time.Time;
pub const Resolution = css.css_values.resolution.Resolution;
pub const AnimationName = css.css_properties.animation.AnimationName;
const ComponentParser = css.css_values.color.ComponentParser;

const SupportsCondition = css.SupportsCondition;

pub type TokenListFallbacks = [SupportsCondition, TokenList];

pub struct ParseRawClosure {
    options: *const css.ParserOptions,
    depth: usize,
    tokens: *ArrayList(TokenOrValue),
    static fn parsefn(c: *@This(), input2: *css.Parser): Result(void) {
        return TokenListFns.parseRaw(
            input2,
            c.tokens,
            c.options,
            c.depth + 1,
        );
    }
}

pub struct ParseVarClosure {
    options: *const css.ParserOptions,
    depth: usize,
    tokens: *ArrayList(TokenOrValue),
    static fn parsefn(c: *@This(), input2: *css.Parser): Result(TokenOrValue) {
        const thevar = switch (Variable.parse(input2, c.options, c.depth + 1)) {
            .result => |vv| vv,
            .err => |e| return { err: e },
        };
        return { result: TokenOrValue{ .@"var" = thevar } };
    }
}

pub struct ParseEnvClosure {
    options: *const css.ParserOptions,
    depth: usize,
    static fn parsefn(c: *@This(), input2: *css.Parser): Result(TokenOrValue) {
        const env = switch (EnvironmentVariable.parseNested(input2, c.options, c.depth + 1)) {
            .result => |vv| vv,
            .err => |e| return { err: e },
        };
        return { result: TokenOrValue{ .env = env } };
    }
}

pub struct ParseArgsClosure {
    options: *const css.ParserOptions,
    depth: usize,
    static fn parsefn(c: *@This(), input2: *css.Parser): Result(TokenList) {
        const args = switch (TokenListFns.parse(input2, c.options, c.depth + 1)) {
            .result => |vv| vv,
            .err => |e| return { err: e },
        };
        return { result: args };
    }
}

pub struct ParseIntoClosure {
    options: *const css.ParserOptions,
    depth: usize,
    tokens: *ArrayList(TokenOrValue),
    static fn parsefn(c: *@This(), input2: *css.Parser): Result(void) {
        return TokenListFns.parseInto(
            input2,
            c.tokens,
            c.options,
            c.depth + 1,
        );
    }
}

pub struct UnresolvedColorRgbClosure {
    options: *const css.ParserOptions,
    parser: *ComponentParser,
    token_list_failed: *bool,
    static fn parsefn(c: *@This(), input2: *css.Parser): Result(UnresolvedColor) {
        return c.parser.parseRelative(input2, SRGB, UnresolvedColor, @This().innerParseFn, .{ c.options, c.token_list_failed });
    }
    static fn innerParseFn(i: *css.Parser, p: *ComponentParser, opts: *const css.ParserOptions, token_list_failed: *bool): Result(UnresolvedColor) {
        const rgb = switch (css.css_values.color.parseRGBComponents(i, p)) {
            .result vv => vv,
            .err e => return { err: e },
        };
        const r = rgb[0];
        const g = rgb[1];
        const b = rgb[2];
        const is_legacy = rgb[3];
        if (is_legacy) {
            return { err: i.newCustomError(css.ParserError.invalid_value) };
        }
        if (e := i.expectDelim('/').asErr()) return { err: e };
        const alpha = switch (TokenListFns.parse(i, opts, 0)) {
            .result vv => vv,
            .err e => {
                token_list_failed.* = true;
                return { err: e };
            },
        };
        return { result: UnresolvedColor{
            RGB: {
                r: r,
                g: g,
                b: b,
                alpha: alpha,
            },
        } };
    }
}

pub struct UnresolvedColorHslClosure {
    options: *const css.ParserOptions,
    parser: *ComponentParser,
    token_list_failed: *bool,
    static fn parsefn(c: *@This(), input2: *css.Parser): Result(UnresolvedColor) {
        return c.parser.parseRelative(input2, HSL, UnresolvedColor, @This().innerParseFn, .{ c.options, c.token_list_failed });
    }
    static fn innerParseFn(i: *css.Parser, p: *ComponentParser, opts: *const css.ParserOptions, token_list_failed: *bool): Result(UnresolvedColor) {
        const hsl = switch (css.css_values.color.parseHSLHWBComponents(HSL, i, p, false)) {
            .result vv => vv,
            .err e => return { err: e },
        };
        const h = hsl[0];
        const s = hsl[1];
        const l = hsl[2];
        const is_legacy = hsl[3];
        if (is_legacy) {
            return { err: i.newCustomError(css.ParserError.invalid_value) };
        }
        if (e := i.expectDelim('/').asErr()) return { err: e };
        const alpha = switch (TokenListFns.parse(i, opts, 0)) {
            .result vv => vv,
            .err e => {
                token_list_failed.* = true;
                return { err: e };
            },
        };
        return { result: UnresolvedColor{
            HSL: {
                h: h,
                s: s,
                l: l,
                alpha: alpha,
            },
        } };
    }
}

pub struct UnresolvedColorLightDarkClosure {
    options: *const css.ParserOptions,
    parser: *ComponentParser,
    token_list_failed: *bool,
    static fn parsefn(c: *@This(), input2: *css.Parser): Result(UnresolvedColor) {
        // Scan for a top-level comma before buffering light/dark halves so
        // nested light-dark() without a comma fails in O(1) without O(2^n) backtracking.
        let has_comma = false;
        {
            const scan_state = input2.state();
            defer input2.reset(&scan_state);
            while (tok := input2.nextIncludingWhitespace().asValue()) {
                if (tok.* == .comma) {
                    has_comma = true;
                    break;
                }
            }
        }
        if (!has_comma) {
            return { err: input2.newCustomError(css.ParserError.invalid_value) };
        }

        // errdefer doesn't fire on `return .{ .err = ... }` — Result(T) is a
        // tagged union, not an error union. Clean up `light` inline.
        let light = switch (input2.parseUntilBefore(css.Delimiters{ comma: true }, TokenList, c, @This().parsefn2)) {
            .result vv => vv,
            .err e => {
                c.token_list_failed.* = true;
                return { err: e };
            },
        };
        if (e := input2.expectComma().asErr()) {
            light.deinit(input2.allocator());
            return { err: e };
        }
        const dark = switch (TokenListFns.parse(input2, c.options, 0)) {
            .result vv => vv,
            .err e => {
                light.deinit(input2.allocator());
                c.token_list_failed.* = true;
                return { err: e };
            },
        };
        return { result: UnresolvedColor{
            light_dark: {
                light: light,
                dark: dark,
            },
        } };
    }

    static fn parsefn2(c: *@This(), input2: *css.Parser): Result(TokenList) {
        return TokenListFns.parse(input2, c.options, 1);
    }
}

pub struct EnvVarParseClosure {
    options: *const css.ParserOptions,
    depth: usize,
    static fn parsefn(c: *@This(), i: *css.Parser): Result(EnvironmentVariable) {
        return EnvironmentVariable.parseNested(i, c.options, c.depth);
    }
}

pub struct UnparsedPropertyClosure {
    options: *const css.ParserOptions,
    static fn parseFn(closure: *const @This(), i: *css.Parser): Result(TokenList) {
        return TokenList.parse(i, closure.options, 0);
    }
}

pub struct CustomPropertyClosure {
    options: *const css.ParserOptions,
    static fn parsefn(c: *@This(), input2: *css.Parser): Result(TokenList) {
        return TokenListFns.parse(input2, c.options, 0);
    }
}
const ColorFallbackKind = css.ColorFallbackKind;

/// PERF: nullable optimization
pub struct TokenList {
    v: ArrayList(TokenOrValue) = {},

    const This = @This();

    fn deinit(*_, allocator: Allocator) {
        for (*token_or_value of _.v.items) {
            token_or_value.deinit(allocator);
        }
        _.v.deinit(allocator);
    }

    fn toCss(
        dest: *Printer,
        is_custom_property: bool,
    ): PrintErr!void {
        if (!dest.minify && _.v.items.len == 1 && _.v.items[0].isWhitespace()) {
            return;
        }

        // A blank can mean something (`.a .b`, `type(<number>)`): only the stored ones print.
        let i: usize = 0;
        while (i < _.v.items.len) : (i += 1) {
            const token_or_value = &_.v.items[i];
            switch (token_or_value.*) {
                .color => |color| color.toCss(dest)?,
                .unresolved_color => |color| color.toCss(dest, is_custom_property)?,
                .url => |url| {
                    if (dest.dependencies != null && is_custom_property) {
                        const recs = dest.getImportRecords()?;
                        if (!url.isAbsolute(recs)) {
                            return dest.newError(css.PrinterErrorKind{
                                ambiguous_url_in_custom_property: { url: recs.at(url.import_record_idx).path.pretty },
                            }, url.loc);
                        }
                    }
                    url.toCss(dest)?;
                },
                .@"var" => |var_val| var_val.toCss(dest, is_custom_property)?,
                .env => |env| env.toCss(dest, is_custom_property)?,
                .function => |f| f.toCss(dest, is_custom_property)?,
                .length => |v| {
                    // Do not serialize unitless zero lengths in custom properties as it may break calc().
                    const vu = v.toUnitValue();
                    const value = vu[0];
                    const unit = vu[1];
                    css.serializer.serializeDimension(value, unit, dest)?;
                },
                .angle => |v| v.toCss(dest)?,
                .time => |v| v.toCss(dest)?,
                .resolution => |v| v.toCss(dest)?,
                .dashed_ident => |v| DashedIdentFns.toCss(v, dest)?,
                .animation_name => |v| {
                    let av = v;
                    av.toCss(dest)?;
                },
                .raw => |r| dest.writeStr(r)?,
                .token => |token| switch (token) {
                    .whitespace => {
                        if (!(dest.minify && _.canOmitWhitespace(i))) {
                            token.toCss(dest)?;
                        }
                    },
                    .comma => dest.delim(',', false)?,
                    .dimension => {
                        css.serializer.serializeDimension(token.dimension.num.value, token.dimension.unit, dest)?;
                    },
                    .number => |v| {
                        css.css_values.number.CSSNumberFns.toCss(&v.value, dest)?;
                    },
                    else => token.toCss(dest)?,
                },
            }
        }
    }

    fn toCssRaw(dest: *Printer): PrintErr!void {
        for (token_or_value of _.v.items) {
            if (token_or_value == .token) {
                token_or_value.token.toCss(dest)?;
            } else if (token_or_value == .raw) {
                dest.writeStr(token_or_value.raw)?;
            } else {
                return dest.addFmtError();
            }
        }
    }

    static fn numericTokenNeedsRaw(raw: []const u8, value: f32, prev_is_non_ws: bool, next_byte: u8?): bool {
        if (raw.len == 0) return false;
        if (next_byte == @as(u8, '.') || (prev_is_non_ws && raw[0] == '.')) {
            return true;
        }
        if (!std.math.isFinite(value)) return false;
        let idx: usize = 0;
        if (raw[idx] == '+' || raw[idx] == '-') idx += 1;
        let first_nz: usize? = null;
        let last_nz: usize = 0;
        while (idx < raw.len) : (idx += 1) {
            const c = raw[idx];
            if (c >= '0' && c <= '9') {
                if (c != '0') {
                    if (first_nz == null) first_nz = idx;
                    last_nz = idx;
                }
            } else if (c == '.' || c == 'e' || c == 'E') {
                return false;
            } else {
                break;
            }
        }
        if (fnz := first_nz) {
            return (last_nz - fnz + 1) > 6;
        }
        return false;
    }

    static fn getDelim(item: TokenOrValue): u32? {
        return switch (item) {
            .token => |t| switch (t) {
                .delim => |d| d,
                else => null,
            },
            else => null,
        };
    }

    static fn isCloseToken(item: TokenOrValue): bool {
        return switch (item) {
            .token => |t| switch (t) {
                .close_paren, .close_square, .close_curly => true,
                else => false,
            },
            else => false,
        };
    }

    /// Whether the items around the blank at `i` read the same without it.
    fn canOmitWhitespace(i: usize): bool {
        if (i == 0 || i + 1 >= _.v.items.len) return false;
        const prev = _.v.items[i - 1];
        const next = _.v.items[i + 1];
        const prev_delim = TokenList.getDelim(prev);
        const next_delim = TokenList.getDelim(next);

        // calc() needs the blanks around `+` and `-`.
        if (prev_delim == '+' || prev_delim == '-' || next_delim == '+' || next_delim == '-') {
            return false;
        }
        // `/*` and `*/` delimit a comment, `*=` is one token.
        if (prev_delim == '/' && next_delim == '*') return false;
        if (prev_delim == '*' && (next_delim == '/' || next_delim == '=')) return false;
        if (prev_delim == '/' && next == .token && next.token == .substring_match) return false;
        if (prev_delim == '*' || prev_delim == '/' || next_delim == '*' || next_delim == '/') return true;

        if (TokenList.isCloseToken(prev) || TokenList.isCloseToken(next)) return true;
        return switch (prev) {
            .@"var", .env, .function => true,
            .token => |t| switch (t) {
                .open_paren, .open_square, .open_curly => true,
                else => false,
            },
            else => false,
        };
    }

    static fn parse(input: *css.Parser, options: *const css.ParserOptions, depth: usize): Result(TokenList) {
        let tokens: ArrayList(TokenOrValue) = .{}; // PERF: deinit on error
        if (e := TokenListFns.parseInto(input, &tokens, options, depth).asErr()) return { err: e };

        // Slice off leading and trailing whitespace if there are at least two tokens.
        // If there is only one token, we must preserve it. e.g. `--foo: ;` is valid.
        if (tokens.items.len >= 2) {
            if (tokens.items[tokens.items.len - 1].isWhitespace()) {
                * = tokens.pop();
            }
            if (tokens.items[0].isWhitespace()) {
                * = tokens.orderedRemove(0);
            }
        }

        return { result: { v: tokens } };
    }

    static fn parseWithOptions(input: *css.Parser, options: *const css.ParserOptions): Result(TokenList) {
        return parse(input, options, 0);
    }

    static fn parseRaw(
        input: *css.Parser,
        tokens: *ArrayList(TokenOrValue),
        options: *const css.ParserOptions,
        depth: usize,
    ): Result(void) {
        if (depth > 500) {
            return { err: input.newCustomError(css.ParserError.maximum_nesting_depth) };
        }

        while (true) {
            const state = input.state();
            const token = switch (input.nextIncludingWhitespace()) {
                .result => |vv| vv,
                .err => break,
            };
            switch (token.*) {
                .open_paren, .open_square, .open_curly => {
                    tokens.append(
                        input.allocator(),
                        { token: token.* },
                    ) catch unreachable;
                    const closing_delimiter: css.Token = switch (token.*) {
                        .open_paren => .close_paren,
                        .open_square => .close_square,
                        .open_curly => .close_curly,
                        else => unreachable,
                    };
                    let closure = ParseRawClosure{
                        options: options,
                        depth: depth,
                        tokens: tokens,
                    };
                    if (e := input.parseNestedBlock(void, &closure, ParseRawClosure.parsefn).asErr()) return { err: e };
                    tokens.append(
                        input.allocator(),
                        { token: closing_delimiter },
                    ) catch unreachable;
                },
                .function => {
                    tokens.append(
                        input.allocator(),
                        { token: token.* },
                    ) catch unreachable;
                    let closure = ParseRawClosure{
                        options: options,
                        depth: depth,
                        tokens: tokens,
                    };
                    if (e := input.parseNestedBlock(void, &closure, ParseRawClosure.parsefn).asErr()) return { err: e };
                    tokens.append(
                        input.allocator(),
                        { token: .close_paren },
                    ) catch unreachable;
                },
                else => {
                    if (token.isParseError()) {
                        return .{
                            .err = .{
                                .kind = .{ .basic = .{ .unexpected_token = token.* } },
                                .location = state.sourceLocation(),
                            },
                        };
                    }
                    tokens.append(
                        input.allocator(),
                        { token: token.* },
                    ) catch unreachable;
                },
            }
        }

        return .success;
    }

    static fn parseInto(
        input: *css.Parser,
        tokens: *ArrayList(TokenOrValue),
        options: *const css.ParserOptions,
        depth: usize,
    ): Result(void) {
        if (depth > 500) {
            return { err: input.newCustomError(css.ParserError.maximum_nesting_depth) };
        }

        while (true) {
            const state = input.state();
            const tok = switch (input.nextIncludingWhitespace()) {
                .result => |vv| vv,
                .err => break,
            };
            switch (tok.*) {
                .whitespace, .comment => {
                    // A run of whitespace and comments is one space, or nothing next to a comma.
                    const is_ws_or_comma = if (tokens.items.len > 0) switch (tokens.items[tokens.items.len - 1]) {
                        .token => |t| switch (t) {
                            .whitespace, .comma => true,
                            else => false,
                        },
                        else => false,
                    } else false;
                    if (!is_ws_or_comma) {
                        tokens.append(
                            input.allocator(),
                            { token: { whitespace: " " } },
                        ) catch unreachable;
                    }
                    continue;
                },
                .comma => {
                    if (tokens.items.len > 0 && tokens.items[tokens.items.len - 1].isWhitespace()) {
                        * = tokens.pop();
                    }
                },
                .function => |f| {
                    // Attempt to parse embedded color values into hex tokens.
                    if (color := tryParseColorToken(f, &state, input)) {
                        tokens.append(
                            input.allocator(),
                            { color: color },
                        ) catch unreachable;
                    } else {
                        let token_list_failed = false;
                        const unresolved_res = input.tryParse(UnresolvedColor.parseWithFlag, .{ f, options, &token_list_failed });
                        if (color := unresolved_res.asValue()) {
                            tokens.append(
                                input.allocator(),
                                { unresolved_color: color },
                            ) catch unreachable;
                        } else if (token_list_failed) {
                            return { err: unresolved_res.err };
                        } else if (bun.strings.eql(f, "url")) {
                        input.reset(&state);
                        tokens.append(
                            input.allocator(),
                            { url: switch (Url.parse(input)) {
                                .result => |vv| vv,
                                .err => |e| return { err: e },
                            } },
                        ) catch unreachable;
                    } else if (bun.strings.eql(f, "var")) {
                        let closure = ParseVarClosure{
                            options: options,
                            depth: depth,
                            tokens: tokens,
                        };
                        const var_val = switch (input.parseNestedBlock(TokenOrValue, &closure, ParseVarClosure.parsefn)) {
                            .result => |vv| vv,
                            .err => |e| return { err: e },
                        };
                        tokens.append(
                            input.allocator(),
                            var_val,
                        ) catch unreachable;
                    } else if (bun.strings.eql(f, "env")) {
                        let closure = ParseEnvClosure{
                            options: options,
                            depth: depth,
                        };
                        const env = switch (input.parseNestedBlock(TokenOrValue, &closure, ParseEnvClosure.parsefn)) {
                            .result => |vv| vv,
                            .err => |e| return { err: e },
                        };
                        tokens.append(
                            input.allocator(),
                            env,
                        ) catch unreachable;
                    } else {
                        let closure = ParseArgsClosure{
                            options: options,
                            depth: depth,
                        };
                        const arguments = switch (input.parseNestedBlock(TokenList, &closure, ParseArgsClosure.parsefn)) {
                            .result => |vv| vv,
                            .err => |e| return { err: e },
                        };
                        tokens.append(
                            input.allocator(),
                            {
                                function: {
                                    name: { v: f },
                                    arguments: arguments,
                                },
                            },
                        ) catch unreachable;
                    }
                    }
                    continue;
                },
                .unrestrictedhash, .idhash => {
                    const h = switch (tok.*) {
                        .unrestrictedhash => |h| h,
                        .idhash => |h| h,
                        else => unreachable,
                    };
                    brk: {
                        if (rgba_val := css.color.parseHashColor(h)) {
                            tokens.append(
                                input.allocator(),
                                TokenOrValue{
                                    color: CssColor{ rgba: RGBA.new(rgba_val[0], rgba_val[1], rgba_val[2], rgba_val[3]) },
                                },
                            ) catch unreachable;
                        } else {
                            tokens.append(
                                input.allocator(),
                                TokenOrValue{ token: css.Token{ unrestrictedhash: h } },
                            ) catch unreachable;
                            break :brk;
                        }
                    }
                    continue;
                },
                .unquoted_url => {
                    input.reset(&state);
                    tokens.append(
                        input.allocator(),
                        { url: switch (Url.parse(input)) {
                            .result => |vv| vv,
                            .err => |e| return { err: e },
                        } },
                    ) catch unreachable;
                    continue;
                },
                .ident => |name| {
                    if (bun.strings.startsWith(name, "--")) {
                        tokens.append(input.allocator(), { dashed_ident: { v: name } }) catch unreachable;
                        continue;
                    }
                },
                .open_paren, .open_square, .open_curly => {
                    tokens.append(
                        input.allocator(),
                        { token: tok.* },
                    ) catch unreachable;
                    const closing_delimiter: css.Token = switch (tok.*) {
                        .open_paren => .close_paren,
                        .open_square => .close_square,
                        .open_curly => .close_curly,
                        else => unreachable,
                    };
                    let closure = ParseIntoClosure{
                        options: options,
                        depth: depth,
                        tokens: tokens,
                    };
                    if (e := input.parseNestedBlock(void, &closure, ParseIntoClosure.parsefn).asErr()) return { err: e };
                    tokens.append(
                        input.allocator(),
                        { token: closing_delimiter },
                    ) catch unreachable;
                    continue;
                },
                .number => |num| {
                    const raw = input.sliceFrom(state.position);
                    const prev_is_non_ws = tokens.items.len > 0 && !tokens.items[tokens.items.len - 1].isWhitespace();
                    if (numericTokenNeedsRaw(raw, num.value, prev_is_non_ws, input.input.tokenizer.nextByte())) {
                        tokens.append(
                            input.allocator(),
                            TokenOrValue{ raw: raw },
                        ) catch unreachable;
                        continue;
                    }
                },
                .percentage => |p| {
                    const raw = input.sliceFrom(state.position);
                    const prev_is_non_ws = tokens.items.len > 0 && !tokens.items[tokens.items.len - 1].isWhitespace();
                    if (numericTokenNeedsRaw(raw, p.unit_value * 100.0, prev_is_non_ws, input.input.tokenizer.nextByte())) {
                        tokens.append(
                            input.allocator(),
                            TokenOrValue{ raw: raw },
                        ) catch unreachable;
                        continue;
                    }
                },
                .dimension => |dim| {
                    const raw = input.sliceFrom(state.position);
                    const prev_is_non_ws = tokens.items.len > 0 && !tokens.items[tokens.items.len - 1].isWhitespace();
                    if (numericTokenNeedsRaw(raw, dim.num.value, prev_is_non_ws, input.input.tokenizer.nextByte())) {
                        tokens.append(
                            input.allocator(),
                            TokenOrValue{ raw: raw },
                        ) catch unreachable;
                        continue;
                    }
                    let value = TokenOrValue{ token: tok.* };
                    if (length := LengthValue.tryFromToken(tok).asValue()) {
                        value = TokenOrValue{ length: length };
                    } else if (angle := Angle.tryFromToken(tok).asValue()) {
                        value = TokenOrValue{ angle: angle };
                    } else if (time := Time.tryFromToken(tok).asValue()) {
                        value = TokenOrValue{ time: time };
                    } else if (resolution := Resolution.tryFromToken(tok).asValue()) {
                        value = TokenOrValue{ resolution: resolution };
                    }

                    tokens.append(
                        input.allocator(),
                        value,
                    ) catch unreachable;

                    continue;
                },
                else => {},
            }

            if (tok.isParseError()) {
                return {
                    err: {
                        kind: { basic: { unexpected_token: tok.* } },
                        location: state.sourceLocation(),
                    },
                };
            }

            tokens.append(
                input.allocator(),
                { token: tok.* },
            ) catch unreachable;
        }

        return .success;
    }

    fn getFallback(allocator: Allocator, kind: ColorFallbackKind): @This() {
        let tokens = TokenList{};
        bun.handleOom(tokens.v.ensureTotalCapacity(allocator, _.v.items.len));
        tokens.v.items.len = _.v.items.len;
        let i: usize = 0;
        while (i < _.v.items.len) : (i += 1) {
            const old = &_.v.items[i];
            let target_item = &tokens.v.items[i];
            target_item.* = switch (old.*) {
                .color => |*color| TokenOrValue{ color: color.getFallback(allocator, kind) },
                .function => |*f| TokenOrValue{ function: f.getFallback(allocator, kind) },
                .@"var" => |*v| TokenOrValue{ @"var": v.getFallback(allocator, kind) },
                .env => |*e| TokenOrValue{ env: e.getFallback(allocator, kind) },
                else => old.deepClone(allocator),
            };
        }
        tokens.v.items.len = _.v.items.len;
        return tokens;
    }

    pub const Fallbacks = TokenListFallbacks;
    fn getFallbacks(*_, allocator: Allocator, targets: css.targets.Targets): css.SmallList(Fallbacks, 2) {
        // Get the full list of possible fallbacks, and remove the lowest one, which will replace
        // the original declaration. The remaining fallbacks need to be added as @supports rules.
        let fallbacks = _.getNecessaryFallbacks(targets);
        const lowest_fallback = fallbacks.lowest();
        bun.bits.remove(ColorFallbackKind, &fallbacks, lowest_fallback);

        let res: css.SmallList(Fallbacks, 2) = .{};
        if (fallbacks.p3) {
            const p3_kind = ColorFallbackKind{ p3: true };
            res.appendAssumeCapacity(.{
                p3_kind.supportsCondition(),
                _.getFallback(allocator, p3_kind),
            });
        }

        if (fallbacks.lab) {
            const lab_kind = ColorFallbackKind{ lab: true };
            res.appendAssumeCapacity(.{
                lab_kind.supportsCondition(),
                _.getFallback(allocator, lab_kind),
            });
        }

        if (!lowest_fallback.isEmpty()) {
            let idx: usize = 0;
            while (idx < _.v.items.len) : (idx += 1) {
                const token_or_value = &_.v.items[idx];
                switch (token_or_value.*) {
                    .color => |*color| {
                        color.* = color.getFallback(allocator, lowest_fallback);
                    },
                    .function => |*f| {
                        f.* = f.getFallback(allocator, lowest_fallback);
                    },
                    .@"var" => |*v| {
                        if (*fallback := v.fallback) {
                            fallback = fallback.getFallback(allocator, lowest_fallback);
                        }
                    },
                    .env => |*v| {
                        if (*fallback := v.fallback) {
                            fallback = fallback.getFallback(allocator, lowest_fallback);
                        }
                    },
                    else => {},
                }
            }
        }

        return res;
    }

    fn getNecessaryFallbacks(targets: css.targets.Targets): ColorFallbackKind {
        let fallbacks = ColorFallbackKind{};
        for (token_or_value of _.v.items) {
            switch (token_or_value) {
                .color => |color| {
                    bun.bits.insert(ColorFallbackKind, &fallbacks, color.getPossibleFallbacks(targets));
                },
                .function => |f| {
                    if (!f.isRelativeColor()) {
                        bun.bits.insert(ColorFallbackKind, &fallbacks, f.arguments.getNecessaryFallbacks(targets));
                    }
                },
                .@"var" => |v| {
                    if (*fallback := v.fallback) {
                        bun.bits.insert(ColorFallbackKind, &fallbacks, fallback.getNecessaryFallbacks(targets));
                    }
                },
                .env => |v| {
                    if (*fallback := v.fallback) {
                        bun.bits.insert(ColorFallbackKind, &fallbacks, fallback.getNecessaryFallbacks(targets));
                    }
                },
                else => {},
            }
        }

        return fallbacks;
    }

    fn hasVarOrEnv(): bool {
        for (tok of _.v.items) {
            switch (tok) {
                .@"var", .env => return true,
                .function => |f| {
                    if (f.arguments.hasVarOrEnv()) return true;
                },
                else => {},
            }
        }
        return false;
    }

    fn isAnyKeyword(keywords: []const []const u8): bool {
        if (_.v.items.len != 1) return false;
        if (_.v.items[0] != .token) return false;
        if (_.v.items[0].token != .ident) return false;
        const ident = _.v.items[0].token.ident;
        for (kw of keywords) {
            if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, kw)) return true;
        }
        return false;
    }

    static fn eql(lhs: *const TokenList, rhs: *const TokenList): bool {
        return css.generic.eqlList(TokenOrValue, &lhs.v, &rhs.v);
    }

    static fn hash(val: *const @This(), hasher: *std.hash.Wyhash) {
        return css.implementHash(@This(), val, hasher);
    }

    fn deepClone(allocator: Allocator): TokenList {
        const v_ref = &_.v;
        return {
            v: css.deepClone(TokenOrValue, allocator, v_ref),
        };
    }

    fn cloneWithImportRecords(allocator: Allocator, src: *const bun.BabyList(bun.ImportRecord), dst: *bun.BabyList(bun.ImportRecord)): TokenList {
        let list = bun.handleOom(ArrayList(TokenOrValue).initCapacity(allocator, _.v.items.len));
        for (tok of _.v.items) {
            list.appendAssumeCapacity(tok.cloneWithImportRecords(allocator, src, dst));
        }
        return {
            v: list,
        };
    }
}
pub const TokenListFns = TokenList;

/// A color value with an unresolved alpha value (e.g. a variable).
/// These can be converted from the modern slash syntax to older comma syntax.
/// This can only be done when the only unresolved component is the alpha
/// since variables can resolve to multiple tokens.
pub struct UnresolvedColorRGB {
    /// The red component.
    r: f32,
    /// The green component.
    g: f32,
    /// The blue component.
    b: f32,
    /// The unresolved alpha component.
    alpha: TokenList,
    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }
    static fn __generateHash() {}
}

pub struct UnresolvedColorHSL {
    /// The hue component.
    h: f32,
    /// The saturation component.
    s: f32,
    /// The lightness component.
    l: f32,
    /// The unresolved alpha component.
    alpha: TokenList,
    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }
    static fn __generateHash() {}
}

pub struct UnresolvedColorLightDark {
    /// The light value.
    light: TokenList,
    /// The dark value.
    dark: TokenList,

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    static fn __generateHash() {}
}

fn unresolvedColorConv(c: f32): i32 {
    return bun.intFromFloat(i32, bun.clamp(@round(c * 255.0), 0.0, 255.0));
}

pub union(enum) UnresolvedColor {
    /// An rgb() color.
    RGB: UnresolvedColorRGB,
    /// An hsl() color.
    HSL: UnresolvedColorHSL,
    /// The light-dark() function.
    light_dark: UnresolvedColorLightDark,
    const This = @This();

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    fn hash(hasher: *std.hash.Wyhash) {
        const s = _;
        return css.implementHash(@This(), unsafe { &s }, hasher);
    }

    fn deepClone(allocator: Allocator): This {
        return switch (_) {
            .RGB => |*rgb| UnresolvedColor{ RGB: UnresolvedColorRGB{ r: rgb.r, g: rgb.g, b: rgb.b, alpha: rgb.alpha.deepClone(allocator) } },
            .HSL => |*hsl| UnresolvedColor{ HSL: UnresolvedColorHSL{ h: hsl.h, s: hsl.s, l: hsl.l, alpha: hsl.alpha.deepClone(allocator) } },
            .light_dark => |*light_dark| UnresolvedColor{
                light_dark: UnresolvedColorLightDark{
                    light: light_dark.light.deepClone(allocator),
                    dark: light_dark.dark.deepClone(allocator),
                },
            },
        };
    }

    fn deinit(*_, allocator: Allocator) {
        return switch (_.*) {
            .RGB => |*rgb| rgb.alpha.deinit(allocator),
            .HSL => |*hsl| hsl.alpha.deinit(allocator),
            .light_dark => |*light_dark| {
                light_dark.light.deinit(allocator);
                light_dark.dark.deinit(allocator);
            },
        };
    }

    fn toCss(
        dest: *Printer,
        is_custom_property: bool,
    ): PrintErr!void {
        switch (_) {
            .RGB rgb => {
                if (dest.targets.shouldCompileSame(.space_separated_color_notation)) {
                    dest.writeStr("rgba(")?;
                    css.to_css.integer(i32, unresolvedColorConv(rgb.r), dest)?;
                    dest.delim(',', false)?;
                    css.to_css.integer(i32, unresolvedColorConv(rgb.g), dest)?;
                    dest.delim(',', false)?;
                    css.to_css.integer(i32, unresolvedColorConv(rgb.b), dest)?;
                    dest.delim(',', false)?;
                    rgb.alpha.toCss(dest, is_custom_property)?;
                    dest.writeChar(')')?;
                    return;
                }

                dest.writeStr("rgb(")?;
                css.to_css.integer(i32, unresolvedColorConv(rgb.r), dest)?;
                dest.writeChar(' ')?;
                css.to_css.integer(i32, unresolvedColorConv(rgb.g), dest)?;
                dest.writeChar(' ')?;
                css.to_css.integer(i32, unresolvedColorConv(rgb.b), dest)?;
                dest.delim('/', true)?;
                rgb.alpha.toCss(dest, is_custom_property)?;
                dest.writeChar(')')?;
            },
            .HSL hsl => {
                if (dest.targets.shouldCompileSame(.space_separated_color_notation)) {
                    dest.writeStr("hsla(")?;
                    CSSNumberFns.toCss(&hsl.h, dest)?;
                    dest.delim(',', false)?;
                    (Percentage{ v: hsl.s }).toCss(dest)?;
                    dest.delim(',', false)?;
                    (Percentage{ v: hsl.l }).toCss(dest)?;
                    dest.delim(',', false)?;
                    hsl.alpha.toCss(dest, is_custom_property)?;
                    dest.writeChar(')')?;
                    return;
                }

                dest.writeStr("hsl(")?;
                CSSNumberFns.toCss(&hsl.h, dest)?;
                dest.writeChar(' ')?;
                (Percentage{ v: hsl.s }).toCss(dest)?;
                dest.writeChar(' ')?;
                (Percentage{ v: hsl.l }).toCss(dest)?;
                dest.delim('/', true)?;
                hsl.alpha.toCss(dest, is_custom_property)?;
                dest.writeChar(')')?;
                return;
            },
            .light_dark => |*ld| {
                const light: *const TokenList = &ld.light;
                const dark: *const TokenList = &ld.dark;

                if (!dest.targets.isCompatible(.light_dark)) {
                    dest.writeStr("var(--buncss-light")?;
                    dest.delim(',', false)?;
                    light.toCss(dest, is_custom_property)?;
                    dest.writeChar(')')?;
                    dest.whitespace()?;
                    dest.writeStr("var(--buncss-dark")?;
                    dest.delim(',', false)?;
                    dark.toCss(dest, is_custom_property)?;
                    return dest.writeChar(')')?;
                }

                dest.writeStr("light-dark(")?;
                light.toCss(dest, is_custom_property)?;
                dest.delim(',', false)?;
                dark.toCss(dest, is_custom_property)?;
                dest.writeChar(')')?;
            },
        }
    }

    static fn parse(
        input: *css.Parser,
        f: []const u8,
        options: *const css.ParserOptions,
    ): Result(UnresolvedColor) {
        let token_list_failed = false;
        return parseWithFlag(input, f, options, &token_list_failed);
    }

    static fn parseWithFlag(
        input: *css.Parser,
        f: []const u8,
        options: *const css.ParserOptions,
        token_list_failed: *bool,
    ): Result(UnresolvedColor) {
        let parser = ComponentParser.new(false);
        // css.todo_stuff.match_ignore_ascii_case
        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "rgb")) {
            let closure = UnresolvedColorRgbClosure{
                options: options,
                parser: &parser,
                token_list_failed: token_list_failed,
            };
            return input.parseNestedBlock(UnresolvedColor, &closure, UnresolvedColorRgbClosure.parsefn);
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "hsl")) {
            let closure = UnresolvedColorHslClosure{
                options: options,
                parser: &parser,
                token_list_failed: token_list_failed,
            };
            return input.parseNestedBlock(UnresolvedColor, &closure, UnresolvedColorHslClosure.parsefn);
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "light-dark")) {
            let closure = UnresolvedColorLightDarkClosure{
                options: options,
                parser: &parser,
                token_list_failed: token_list_failed,
            };
            return input.parseNestedBlock(UnresolvedColor, &closure, UnresolvedColorLightDarkClosure.parsefn);
        } else {
            return { err: input.newCustomError(css.ParserError.invalid_value) };
        }
    }

    static fn lightDarkOwned(allocator: Allocator, light: UnresolvedColor, dark: UnresolvedColor): UnresolvedColor {
        let lightlist = bun.handleOom(ArrayList(TokenOrValue).initCapacity(allocator, 1));
        bun.handleOom(lightlist.append(allocator, TokenOrValue{ unresolved_color: light }));
        let darklist = bun.handleOom(ArrayList(TokenOrValue).initCapacity(allocator, 1));
        bun.handleOom(darklist.append(allocator, TokenOrValue{ unresolved_color: dark }));
        return UnresolvedColor{
            light_dark: {
                light: css.TokenList{ v: lightlist },
                dark: css.TokenList{ v: darklist },
            },
        };
    }
}

/// A CSS variable reference.
pub struct Variable {
    /// The variable name.
    name: DashedIdentReference,
    /// A fallback value in case the variable is not defined.
    fallback: TokenList?,

    const This = @This();

    fn deinit(*_, allocator: Allocator) {
        if (*fallback := _.fallback) {
            fallback.deinit(allocator);
        }
    }

    static fn parse(
        input: *css.Parser,
        options: *const css.ParserOptions,
        depth: usize,
    ): Result(This) {
        const name = switch (DashedIdentReference.parseWithOptions(input, options)) {
            .result => |vv| vv,
            .err => |e| return { err: e },
        };

        const fallback = if (input.tryParse(css.Parser.expectComma, {}).isOk())
            switch (TokenList.parse(input, options, depth)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            }
        else
            null;

        return { result: Variable{ .name = name, fallback: fallback } };
    }

    fn toCss(
        dest: *Printer,
        is_custom_property: bool,
    ): PrintErr!void {
        dest.writeStr("var(")?;
        _.name.toCss(dest)?;
        if (*fallback := _.fallback) {
            dest.delim(',', false)?;
            fallback.toCss(dest, is_custom_property)?;
        }
        return dest.writeChar(')')?;
    }

    fn getFallback(allocator: Allocator, kind: ColorFallbackKind): @This() {
        let fallback_val: TokenList? = null;
        if (fallback := _.fallback) {
            fallback_val = fallback.getFallback(allocator, kind);
        }
        return Variable{
            name: _.name,
            fallback: fallback_val,
        };
    }

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    static fn hash(val: *const @This(), hasher: *std.hash.Wyhash) {
        return css.implementHash(@This(), val, hasher);
    }

    fn deepClone(allocator: Allocator): Variable {
        let fallback_val: TokenList? = null;
        if (fallback := _.fallback) {
            fallback_val = fallback.deepClone(allocator);
        }
        return Variable{
            name: _.name,
            fallback: fallback_val,
        };
    }

    fn cloneWithImportRecords(allocator: Allocator, src: *const bun.BabyList(bun.ImportRecord), dst: *bun.BabyList(bun.ImportRecord)): Variable {
        let fallback_val: TokenList? = null;
        if (fallback := _.fallback) {
            fallback_val = fallback.cloneWithImportRecords(allocator, src, dst);
        }
        return Variable{
            name: _.name,
            fallback: fallback_val,
        };
    }
}

/// A CSS environment variable reference.
pub struct EnvironmentVariable {
    /// The environment variable name.
    name: EnvironmentVariableName,
    /// Optional indices into the dimensions of the environment variable.
    /// TODO(zack): this could totally be a smallvec, why isn't it?
    indices: ArrayList(CSSInteger) = .{},
    /// A fallback value in case the variable is not defined.
    fallback: TokenList?,

    fn deinit(*_, allocator: Allocator) {
        _.indices.deinit(allocator);
        if (*fallback := _.fallback) {
            fallback.deinit(allocator);
        }
    }

    static fn parse(input: *css.Parser, options: *const css.ParserOptions, depth: usize): Result(EnvironmentVariable) {
        if (e := input.expectFunctionMatching("env").asErr()) return { err: e };
        let closure = EnvVarParseClosure{
            options: options,
            depth: depth,
        };
        return input.parseNestedBlock(EnvironmentVariable, &closure, EnvVarParseClosure.parsefn);
    }

    static fn parseNested(input: *css.Parser, options: *const css.ParserOptions, depth: usize): Result(EnvironmentVariable) {
        const name = switch (EnvironmentVariableName.parse(input)) {
            .result => |vv| vv,
            .err => |e| return { err: e },
        };
        let indices: ArrayList(i32) = .{};
        while (idx := switch (input.tryParse(CSSIntegerFns.parse, {})) {
            .result => |v| v,
            .err => null,
        }) {
            indices.append(
                input.allocator(),
                idx,
            ) catch unreachable;
        }

        const fallback = if (input.tryParse(css.Parser.expectComma, {}).isOk())
            switch (TokenListFns.parse(input, options, depth + 1)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            }
        else
            null;

        return { result: EnvironmentVariable{
            name: name,
            indices: indices,
            fallback: fallback,
        } };
    }

    fn toCss(
        dest: *Printer,
        is_custom_property: bool,
    ): PrintErr!void {
        dest.writeStr("env(")?;
        _.name.toCss(dest)?;

        for (index of _.indices.items) {
            dest.writeChar(' ')?;
            css.to_css.integer(i32, index, dest)?;
        }

        if (*fallback := _.fallback) {
            dest.delim(',', false)?;
            fallback.toCss(dest, is_custom_property)?;
        }

        return dest.writeChar(')')?;
    }

    fn getFallback(allocator: Allocator, kind: ColorFallbackKind): @This() {
        let fallback_val: TokenList? = null;
        if (fallback := _.fallback) {
            fallback_val = fallback.getFallback(allocator, kind);
        }
        return EnvironmentVariable{
            name: _.name,
            indices: bun.handleOom(_.indices.clone(allocator)),
            fallback: fallback_val,
        };
    }

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    static fn hash(val: *const @This(), hasher: *std.hash.Wyhash) {
        return css.implementHash(@This(), val, hasher);
    }

    fn deepClone(allocator: Allocator): EnvironmentVariable {
        let fallback_val: TokenList? = null;
        if (fallback := _.fallback) {
            fallback_val = fallback.deepClone(allocator);
        }
        return EnvironmentVariable{
            name: _.name,
            indices: bun.handleOom(_.indices.clone(allocator)),
            fallback: fallback_val,
        };
    }

    fn cloneWithImportRecords(allocator: Allocator, src: *const bun.BabyList(bun.ImportRecord), dst: *bun.BabyList(bun.ImportRecord)): EnvironmentVariable {
        let fallback_val: TokenList? = null;
        if (fallback := _.fallback) {
            fallback_val = fallback.cloneWithImportRecords(allocator, src, dst);
        }
        return EnvironmentVariable{
            name: _.name,
            indices: bun.handleOom(_.indices.clone(allocator)),
            fallback: fallback_val,
        };
    }
}

/// A CSS environment variable name.
pub union(enum) EnvironmentVariableName {
    /// A UA-defined environment variable.
    ua: UAEnvironmentVariable,
    /// A custom author-defined environment variable.
    custom: DashedIdentReference,
    /// An unknown environment variable.
    unknown: CustomIdent,

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }
    fn hash(hasher: *std.hash.Wyhash) {
        const s = _;
        return css.implementHash(@This(), unsafe { &s }, hasher);
    }

    static fn parse(input: *css.Parser): Result(EnvironmentVariableName) {
        if (ua := input.tryParse(UAEnvironmentVariable.parse, .{}).asValue()) {
            return { result: { ua: ua } };
        }

        if (dashed := input.tryParse(DashedIdentReference.parseWithOptions, .{
            &css.ParserOptions.default(
                input.allocator(),
                null,
            ),
        }).asValue()) {
            return { result: { custom: dashed } };
        }

        const ident = switch (CustomIdentFns.parse(input)) {
            .result vv => vv,
            .err e => return { err: e },
        };
        return { result: { unknown: ident } };
    }

    fn toCss(dest: *Printer): PrintErr!void {
        return switch (_) {
            .ua ua => ua.toCss(dest),
            .custom custom => custom.toCss(dest),
            .unknown unknown => CustomIdentFns.toCss(unknown, dest),
        };
    }
}

/// A UA-defined environment variable name.
pub enum UAEnvironmentVariable {
    /// The safe area inset from the top of the viewport.
    @"safe-area-inset-top",
    /// The safe area inset from the right of the viewport.
    @"safe-area-inset-right",
    /// The safe area inset from the bottom of the viewport.
    @"safe-area-inset-bottom",
    /// The safe area inset from the left of the viewport.
    @"safe-area-inset-left",
    /// The viewport segment width.
    @"viewport-segment-width",
    /// The viewport segment height.
    @"viewport-segment-height",
    /// The viewport segment top position.
    @"viewport-segment-top",
    /// The viewport segment left position.
    @"viewport-segment-left",
    /// The viewport segment bottom position.
    @"viewport-segment-bottom",
    /// The viewport segment right position.
    @"viewport-segment-right",

    const css_impl = css.DefineEnumProperty(@This());
    pub const eql = css_impl.eql;
    pub const hash = css_impl.hash;
    pub const parse = css_impl.parse;
    pub const toCss = css_impl.toCss;
    pub const deepClone = css_impl.deepClone;
}

/// A custom CSS function.
pub struct Function {
    /// The function name.
    name: Ident,
    /// The function arguments.
    arguments: TokenList,

    fn isRelativeColor(): bool {
        const n = _.name.v;
        const is_color_fn = bun.strings.eqlCaseInsensitiveASCIIICheckLength(n, "rgb") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(n, "rgba") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(n, "hsl") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(n, "hsla") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(n, "hwb") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(n, "lab") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(n, "lch") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(n, "oklab") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(n, "oklch") ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength(n, "color");
        if (!is_color_fn) return false;
        for (tok of _.arguments.v.items) {
            if (tok.isWhitespace()) continue;
            if (tok == .token && tok.token == .ident) {
                return bun.strings.eqlCaseInsensitiveASCIIICheckLength(tok.token.ident, "from");
            }
            return false;
        }
        return false;
    }

    const This = @This();

    fn deinit(*_, allocator: Allocator) {
        _.arguments.deinit(allocator);
    }

    fn toCss(
        dest: *Printer,
        is_custom_property: bool,
    ): PrintErr!void {
        IdentFns.toCss(_.name, dest)?;
        dest.writeChar('(')?;
        _.arguments.toCss(dest, is_custom_property)?;
        return dest.writeChar(')')?;
    }

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    static fn hash(val: *const @This(), hasher: *std.hash.Wyhash) {
        return css.implementHash(@This(), val, hasher);
    }

    fn deepClone(allocator: Allocator): Function {
        return {
            name: _.name,
            arguments: _.arguments.deepClone(allocator),
        };
    }

    fn cloneWithImportRecords(allocator: Allocator, src: *const bun.BabyList(bun.ImportRecord), dst: *bun.BabyList(bun.ImportRecord)): Function {
        return {
            name: _.name,
            arguments: _.arguments.cloneWithImportRecords(allocator, src, dst),
        };
    }

    fn getFallback(allocator: Allocator, kind: ColorFallbackKind): @This() {
        return Function{
            name: _.name.deepClone(allocator),
            arguments: _.arguments.getFallback(allocator, kind),
        };
    }
}

/// A raw CSS token, or a parsed value.
pub union(enum) TokenOrValue {
    /// A token.
    token: css.Token,
    /// A parsed CSS color.
    color: CssColor,
    /// A color with unresolved components.
    unresolved_color: UnresolvedColor,
    /// A parsed CSS url.
    url: Url,
    /// A CSS variable reference.
    @"var": Variable,
    /// A CSS environment variable reference.
    env: EnvironmentVariable,
    /// A custom CSS function.
    function: Function,
    /// A length.
    length: LengthValue,
    /// An angle.
    angle: Angle,
    /// A time.
    time: Time,
    /// A resolution.
    resolution: Resolution,
    /// A dashed ident.
    dashed_ident: DashedIdent,
    /// An animation name.
    animation_name: AnimationName,
    /// A raw source slice preserved verbatim.
    raw: []const u8,

    static fn eql(lhs: *const TokenOrValue, rhs: *const TokenOrValue): bool {
        return css.implementEql(TokenOrValue, lhs, rhs);
    }

    fn hash(hasher: *std.hash.Wyhash) {
        const s = _;
        return css.implementHash(@This(), unsafe { &s }, hasher);
    }

    fn deepClone(allocator: Allocator): TokenOrValue {
        return switch (_.*) {
            .token => _.*,
            .color => |*color| TokenOrValue{ color: color.deepClone(allocator) },
            .unresolved_color => |*color| TokenOrValue{ unresolved_color: color.deepClone(allocator) },
            .url => _.*,
            .@"var" => |*@"var"| TokenOrValue{ @"var": @"var".deepClone(allocator) },
            .env => |*env| TokenOrValue{ env: env.deepClone(allocator) },
            .function => |*f| TokenOrValue{ function: f.deepClone(allocator) },
            .length => _.*,
            .angle => _.*,
            .time => _.*,
            .resolution => _.*,
            .dashed_ident => _.*,
            .animation_name => _.*,
            .raw => _.*,
        };
    }

    fn cloneWithImportRecords(allocator: Allocator, src: *const bun.BabyList(bun.ImportRecord), dst: *bun.BabyList(bun.ImportRecord)): TokenOrValue {
        return switch (_.*) {
            .token => _.*,
            .color => |*color| TokenOrValue{ color: color.deepClone(allocator) },
            .unresolved_color => |*color| TokenOrValue{ unresolved_color: color.deepClone(allocator) },
            .url => |url| brk: {
                let new_url = url;
                if (url.import_record_idx < src.len) {
                    const new_idx: u32 = @intCast(dst.len);
                    bun.handleOom(dst.append(allocator, src.at(url.import_record_idx).*));
                    new_url.import_record_idx = new_idx;
                }
                break :brk TokenOrValue{ url: new_url };
            },
            .@"var" => |*@"var"| TokenOrValue{ @"var": @"var".cloneWithImportRecords(allocator, src, dst) },
            .env => |*env| TokenOrValue{ env: env.cloneWithImportRecords(allocator, src, dst) },
            .function => |*f| TokenOrValue{ function: f.cloneWithImportRecords(allocator, src, dst) },
            .length => _.*,
            .angle => _.*,
            .time => _.*,
            .resolution => _.*,
            .dashed_ident => _.*,
            .animation_name => _.*,
            .raw => _.*,
        };
    }

    fn deinit(*_, allocator: Allocator) {
        return switch (_.*) {
            .token => {},
            .color => |*color| color.deinit(allocator),
            .unresolved_color => |*color| color.deinit(allocator),
            .url => {},
            .@"var" => |*@"var"| @"var".deinit(allocator),
            .env => |*env| env.deinit(allocator),
            .function => |*f| f.deinit(allocator),
            .length => {},
            .angle => {},
            .time => {},
            .resolution => {},
            .dashed_ident => {},
            .animation_name => {},
            .raw => {},
        };
    }

    fn isWhitespace(): bool {
        switch (_) {
            .token tok => return tok == .whitespace,
            else => return false,
        }
    }
}

/// A known property with an unparsed value.
///
/// This type is used when the value of a known property could not
/// be parsed, e.g. in the case css `var()` references are encountered.
/// In this case, the raw tokens are stored instead.
pub struct UnparsedProperty {
    /// The id of the property.
    property_id: css.PropertyId,
    /// The property value, stored as a raw token list.
    value: TokenList,

    /// A browser drops a value that it cannot parse, and uses the declaration before it.
    fn isAlwaysValid(): bool {
        const common_kws: [3][]const u8 = [ "initial", "inherit", "unset" ];
        if (_.value.hasVarOrEnv() || _.value.isAnyKeyword(&common_kws)) return true;
        if (_.property_id == .@"text-shadow" || _.property_id == .@"box-shadow") {
            const none_kws: [1][]const u8 = [ "none" ];
            return _.value.isAnyKeyword(&none_kws);
        }
        return false;
    }

    static fn parse(property_id: css.PropertyId, input: *css.Parser, options: *const css.ParserOptions): Result(UnparsedProperty) {
        const value = switch (input.parseUntilBefore(css.Delimiters{ .bang = true, .semicolon = true }, TokenList, &UnparsedPropertyClosure{ options: options }, UnparsedPropertyClosure.parseFn)) {
            .result => |v| v,
            .err => |e| return { err: e },
        };

        return { result: UnparsedProperty{ property_id: property_id, value: value } };
    }

    fn getPrefixed(allocator: Allocator, targets: css.Targets, feature: css.prefixes.Feature): UnparsedProperty {
        let clone = _.deepClone(allocator);
        const prefix = _.property_id.prefix();
        clone.property_id = clone.property_id.withPrefix(targets.prefixes(prefix.orNone(), feature));
        return clone;
    }

    /// Returns a new UnparsedProperty with the same value and the given property id.
    fn withPropertyId(allocator: Allocator, property_id: css.PropertyId): UnparsedProperty {
        return UnparsedProperty{ property_id: property_id, value: _.value.deepClone(allocator) };
    }

    fn deepClone(allocator: Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }
}

/// A CSS custom property, representing any unknown property.
pub struct CustomProperty {
    /// The name of the property.
    name: CustomPropertyName,
    /// The property value, stored as a raw token list.
    value: TokenList,

    static fn parse(name: CustomPropertyName, input: *css.Parser, options: *const css.ParserOptions): Result(CustomProperty) {
        let closure = CustomPropertyClosure{
            options: options,
        };

        let value = switch (input.parseUntilBefore(
            css.Delimiters{
                bang: true,
                semicolon: true,
            },
            TokenList,
            &closure,
            CustomPropertyClosure.parsefn,
        )) {
            .result => |v| v,
            .err => |e| return { err: e },
        };

        if (name == .unknown) {
            const prop_name = name.unknown.v;
            const is_anim_name = bun.strings.eqlCaseInsensitiveASCIIICheckLength(prop_name, "animation-name") ||
                bun.strings.eqlCaseInsensitiveASCIIICheckLength(prop_name, "-webkit-animation-name") ||
                bun.strings.eqlCaseInsensitiveASCIIICheckLength(prop_name, "-moz-animation-name") ||
                bun.strings.eqlCaseInsensitiveASCIIICheckLength(prop_name, "-o-animation-name");
            const is_anim = !is_anim_name && (bun.strings.eqlCaseInsensitiveASCIIICheckLength(prop_name, "animation") ||
                bun.strings.eqlCaseInsensitiveASCIIICheckLength(prop_name, "-webkit-animation") ||
                bun.strings.eqlCaseInsensitiveASCIIICheckLength(prop_name, "-moz-animation") ||
                bun.strings.eqlCaseInsensitiveASCIIICheckLength(prop_name, "-o-animation"));
            if (is_anim_name || is_anim) {
                for (*tok of value.v.items) {
                    if (tok == .token) {
                        switch (tok.token) {
                            .ident => |ident| {
                                const is_kw = bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "none") ||
                                    bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "initial") ||
                                    bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "inherit") ||
                                    bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "unset") ||
                                    bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "default") ||
                                    bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "revert") ||
                                    bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "revert-layer") ||
                                    (is_anim && (bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "normal") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "reverse") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "alternate") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "alternate-reverse") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "running") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "paused") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "forwards") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "backwards") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "both") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "infinite") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "ease") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "linear") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "ease-in") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "ease-out") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "ease-in-out") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "step-start") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "step-end") ||
                                        bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "auto")));
                                if (!is_kw) {
                                    tok = { animation_name: { ident: { v: ident } } };
                                }
                            },
                            .quoted_string => |s| {
                                tok = { animation_name: { string: s } };
                            },
                            else => {},
                        }
                    }
                }
            }
        }

        return { result: CustomProperty{
            name: name,
            value: value,
        } };
    }

    fn deepClone(allocator: Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }
}

/// A CSS custom property name.
pub union(enum) CustomPropertyName {
    /// An author-defined CSS custom property.
    custom: DashedIdent,
    /// An unknown CSS property.
    unknown: Ident,

    fn toCss(dest: *Printer): PrintErr!void {
        return switch (_) {
            .custom custom => custom.toCss(dest)?,
            .unknown unknown => css.serializer.serializeIdentifier(unknown.v, dest) catch return dest.addFmtError(),
        };
    }

    static fn fromStr(name: []const u8): CustomPropertyName {
        if (bun.strings.startsWith(name, "--")) return { custom: { v: name } };
        return { unknown: { v: name } };
    }

    fn asStr(): []const u8 {
        switch (_) {
            .custom custom => return custom.v,
            .unknown unknown => return unknown.v,
        }
    }

    fn deepClone(allocator: Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), unsafe { &s }, allocator);
    }

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }
}

pub fn tryParseColorToken(f: []const u8, state: *const css.ParserState, input: *css.Parser): CssColor? {
    // css.todo_stuff.match_ignore_ascii_case
    if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "rgb") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "rgba") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "hsl") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "hsla") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "hwb") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "lab") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "lch") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "oklab") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "oklch") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "color") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "color-mix") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(f, "light-dark"))
    {
        const s = input.state();
        input.reset(state);
        if (color := CssColor.parse(input).asValue()) {
            return color;
        }
        input.reset(&s);
    }

    return null;
}

import bun from "bun";

fn ArrayList(comptime T: type): type {
    return std.array_list.Aligned(T, null);
}
const Allocator = std.mem.Allocator;
