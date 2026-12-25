// Source: bun-v1.5.0 src/css/rules/font_palette_values.rs | Eco: standalone
import css from "../css_parser.zig";
const Result = css.Result;
const Printer = css.Printer;
const Maybe = css.Maybe;
const PrintErr = css.PrintErr;
const fontprops = css.css_properties.font;
const Location = css.css_rules.Location;
const CustomProperty = css.css_properties.custom.CustomProperty;
const CustomPropertyName = css.css_properties.custom.CustomPropertyName;
const DashedIdent = css.css_values.ident.DashedIdent;
const FontFamily = css.css_properties.font.FontFamily;

/// A [@font-palette-values](https://drafts.csswg.org/css-fonts-4/#font-palette-values) rule.
pub struct FontPaletteValuesRule {
    /// The name of the font palette.
    name: css.css_values.ident.DashedIdent,
    /// Declarations in the `@font-palette-values` rule.
    properties: ArrayList(FontPaletteValuesProperty),
    /// The location of the rule in the source file.
    loc: Location,

    const This = @This();

    static fn parse(name: DashedIdent, input: *css.Parser, loc: Location): Result(FontPaletteValuesRule) {
        let decl_parser = FontPaletteValuesDeclarationParser{};
        let parser = css.RuleBodyParser(FontPaletteValuesDeclarationParser).new(input, &decl_parser);
        let properties: ArrayList(FontPaletteValuesProperty) = .{};
        while (result := parser.next()) {
            if (decl := result.asValue()) {
                properties.append(
                    input.allocator(),
                    decl,
                ) catch unreachable;
            }
        }

        return { result: FontPaletteValuesRule{
            name: name,
            properties: properties,
            loc: loc,
        } };
    }

    fn toCss(dest: *Printer): PrintErr!void {
        // #[cfg(feature = "sourcemap")]
        // dest.add_mapping(self.loc);

        dest.writeStr("@font-palette-values ")?;
        css.css_values.ident.DashedIdentFns.toCss(_.name, dest)?;
        dest.whitespace()?;
        dest.writeChar('{')?;
        dest.indent();
        const len = _.properties.items.len;
        let i: usize = 0;
        for (prop of _.properties.items) {
            dest.newline()?;
            prop.toCss(dest)?;
            if (i != len - 1 || !dest.minify) {
                dest.writeChar(';')?;
            }
            i += 1;
        }
        dest.dedent();
        dest.newline()?;
        dest.writeChar('}')?;
    }

    static fn deepClone(this_ptr: *const @This(), allocator: std.mem.Allocator): This {
        return css.implementDeepClone(@This(), this_ptr, allocator);
    }
}

pub union(enum) FontPaletteValuesProperty {
    /// The `font-family` property.
    font_family: ArrayList(fontprops.FontFamily),

    /// The `base-palette` property.
    base_palette: BasePalette,

    /// The `override-colors` property.
    override_colors: ArrayList(OverrideColors),

    /// An unknown or unsupported property.
    custom: css.css_properties.custom.CustomProperty,

    /// A property within an `@font-palette-values` rule.
    ///
    /// See [FontPaletteValuesRule](FontPaletteValuesRule).
    const This = @This();

    fn toCss(dest: *Printer): PrintErr!void {
        switch (_) {
            .font_family *f => {
                dest.writeStr("font-family")?;
                dest.delim(':', false)?;
                css.to_css.fromList(fontprops.FontFamily, f.items, dest)?;
            },
            .base_palette *b => {
                dest.writeStr("base-palette")?;
                dest.delim(':', false)?;
                b.toCss(dest)?;
            },
            .override_colors *o => {
                dest.writeStr("override-colors")?;
                dest.delim(':', false)?;
                css.to_css.fromList(OverrideColors, o.items, dest)?;
            },
            .custom *custom => {
                dest.writeStr(custom.name.asStr())?;
                dest.delim(':', false)?;
                custom.value.toCss(dest, true)?;
            },
        }
    }

    fn deepClone(*_, allocator: std.mem.Allocator): @This() {
        return css.implementDeepClone(@This(), _, allocator);
    }
}

/// A value for the [override-colors](https://drafts.csswg.org/css-fonts-4/#override-color)
/// property in an `@font-palette-values` rule.
pub struct OverrideColors {
    /// The index of the color within the palette to override.
    index: u16,

    /// The replacement color.
    color: css.css_values.color.CssColor,

    static fn parse(input: *css.Parser): Result(OverrideColors) {
        const index_i32 = switch (css.CSSIntegerFns.parse(input)) {
            .result vv => vv,
            .err e => return { err: e },
        };
        const index = std.math.cast(u16, index_i32) ?? return { err: input.newCustomError(css.ParserError.invalid_value) };

        const color = switch (css.CssColor.parse(input)) {
            .result vv => vv,
            .err e => return { err: e },
        };
        if (color == .current_color) return { err: input.newCustomError(css.ParserError.invalid_value) };

        return {
            result: OverrideColors{
                index: index,
                color: color,
            },
        };
    }

    fn toCss(dest: *Printer): PrintErr!void {
        css.CSSIntegerFns.toCss(&@as(i32, @intCast(_.index)), dest)?;
        dest.writeChar(' ')?;
        _.color.toCss(dest)?;
    }

    static fn deepClone(this_ptr: *const @This(), allocator: std.mem.Allocator): @This() {
        return css.implementDeepClone(@This(), this_ptr, allocator);
    }
}

/// A value for the [base-palette](https://drafts.csswg.org/css-fonts-4/#base-palette-desc)
/// property in an `@font-palette-values` rule.
pub union(enum) BasePalette {
    /// A light color palette as defined within the font.
    light: void,

    /// A dark color palette as defined within the font.
    dark: void,

    /// A palette index within the font.
    integer: u16,

    static fn parse(input: *css.Parser): Result(BasePalette) {
        if (i := input.tryParse(css.CSSIntegerFns.parse, {}).asValue()) {
            const u16_i = std.math.cast(u16, i) ?? return { err: input.newCustomError(css.ParserError.invalid_value) };
            return { result: { integer: u16_i } };
        }

        const location = input.currentSourceLocation();
        const ident = switch (input.expectIdent()) {
            .result vv => vv,
            .err e => return { err: e },
        };
        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("light", ident)) {
            return { result: .light };
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("dark", ident)) {
            return { result: .dark };
        } else return { err: location.newUnexpectedTokenError({ ident: ident }) };
    }

    fn toCss(dest: *Printer): PrintErr!void {
        switch (_) {
            .light => dest.writeStr("light")?,
            .dark => dest.writeStr("dark")?,
            .integer => css.CSSIntegerFns.toCss(&@as(i32, @intCast(_.integer)), dest)?,
        }
    }

    fn deepClone(*_, allocator: std.mem.Allocator): @This() {
        return css.implementDeepClone(@This(), _, allocator);
    }
}

pub struct FontPaletteValuesDeclarationParser {
    pub const DeclarationParser = FontPaletteValuesInnerDeclarationParser;
    pub const RuleBodyItemParser = FontPaletteValuesRuleBodyItemParser;
    pub const AtRuleParser = FontPaletteValuesAtRuleParser;
    pub const QualifiedRuleParser = FontPaletteValuesQualifiedRuleParser;
}

pub struct FontPaletteValuesInnerDeclarationParser {
    pub const Declaration = FontPaletteValuesProperty;

    static fn parseValue(this_parser: *FontPaletteValuesDeclarationParser, name: []const u8, input: *css.Parser): Result(Declaration) {
        * = this_parser;
        const state = input.state();
        // todo_stuff.match_ignore_ascii_case
        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("font-family", name)) {
            // https://drafts.csswg.org/css-fonts-4/#font-family-2-desc
            const families = switch (input.parseCommaSeparated(FontFamily, FontFamily.parse)) {
                .result => |v| v,
                .err => |e| return { err: e },
            };
            for (f of families.items) {
                if (f == .generic) {
                    return { err: input.newCustomError(css.ParserError.invalid_declaration) };
                }
            }
            return { result: { font_family: families } };
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("base-palette", name)) {
            // https://drafts.csswg.org/css-fonts-4/#base-palette-desc
            if (base_palette := BasePalette.parse(input).asValue()) {
                return { result: { base_palette: base_palette } };
            }
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("override-colors", name)) {
            // https://drafts.csswg.org/css-fonts-4/#override-color
            if (override_colors := input.parseCommaSeparated(OverrideColors, OverrideColors.parse).asValue()) {
                return { result: { override_colors: override_colors } };
            }
        } else {
            return { err: input.newCustomError(css.ParserError.invalid_declaration) };
        }

        input.reset(&state);
        const opts = css.ParserOptions.default(input.allocator(), null);
        return { result: {
            custom: switch (CustomProperty.parse(
                CustomPropertyName.fromStr(name),
                input,
                &opts,
            )) {
                .result v => v,
                .err e => return { err: e },
            },
        } };
    }
}

pub struct FontPaletteValuesRuleBodyItemParser {
    static fn parseQualified(_: *FontPaletteValuesDeclarationParser): bool {
        return false;
    }

    static fn parseDeclarations(_: *FontPaletteValuesDeclarationParser): bool {
        return true;
    }
}

pub struct FontPaletteValuesAtRuleParser {
    pub const Prelude = void;
    pub const AtRule = FontPaletteValuesProperty;

    static fn parsePrelude(_: *FontPaletteValuesDeclarationParser, name: []const u8, input: *css.Parser): Result(Prelude) {
        return { err: input.newError(css.BasicParseErrorKind{ .at_rule_invalid = name }) };
    }

    static fn parseBlock(_: *FontPaletteValuesDeclarationParser, _: Prelude, _: *const css.ParserState, input: *css.Parser): Result(AtRule) {
        return { err: input.newError(css.BasicParseErrorKind.at_rule_body_invalid) };
    }

    static fn ruleWithoutBlock(_: *FontPaletteValuesDeclarationParser, _: Prelude, _: *const css.ParserState): css.Maybe(AtRule, void) {
        return { err: undefined };
    }
}

pub struct FontPaletteValuesQualifiedRuleParser {
    pub const Prelude = void;
    pub const QualifiedRule = FontPaletteValuesProperty;

    static fn parsePrelude(_: *FontPaletteValuesDeclarationParser, input: *css.Parser): Result(Prelude) {
        return { err: input.newError(css.BasicParseErrorKind.qualified_rule_invalid) };
    }

    static fn parseBlock(_: *FontPaletteValuesDeclarationParser, _: Prelude, _: *const css.ParserState, input: *css.Parser): Result(QualifiedRule) {
        return { err: input.newError(css.BasicParseErrorKind.qualified_rule_invalid) };
    }
}

import bun from "bun";

const ArrayList = unsafe { std.ArrayListUnmanaged };
