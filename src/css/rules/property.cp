// Source: bun-v1.5.0 src/css/rules/property.rs | Eco: standalone
import css from "../css_parser.zig";
const Result = css.Result;
const Printer = css.Printer;
const Maybe = css.Maybe;
const PrintErr = css.PrintErr;
const Location = css.css_rules.Location;
const SyntaxString = css.css_values.syntax.SyntaxString;
const ParsedComponent = css.css_values.syntax.ParsedComponent;

pub struct PropertyRule {
    name: css.css_values.ident.DashedIdent,
    syntax: SyntaxString,
    inherits: bool,
    initial_value: css.css_values.syntax.ParsedComponent?,
    loc: Location,

    static fn parse(name: css.css_values.ident.DashedIdent, input: *css.Parser, loc: Location): Result(PropertyRule) {
        let p = PropertyRuleDeclarationParser{
            syntax: null,
            inherits: null,
            initial_value: null,
        };

        let decl_parser = css.RuleBodyParser(PropertyRuleDeclarationParser).new(input, &p);
        while (decl := decl_parser.next()) {
            if (e := decl.asErr()) {
                return { err: e };
            }
        }

        // `syntax` and `inherits` are always required.
        const parser = decl_parser.parser;
        // TODO(zack): source clones these two, but I omitted here becaues it seems 100% unnecessary
        let syntax: SyntaxString = undefined;
        if (s := parser.syntax) {
            syntax = s;
        } else {
            return { err: decl_parser.input.newCustomError(css.ParserError.at_rule_body_invalid) };
        }

        let inherits: bool = undefined;
        if (inh := parser.inherits) {
            inherits = inh;
        } else {
            return { err: decl_parser.input.newCustomError(css.ParserError.at_rule_body_invalid) };
        }

        // `initial-value` is required unless the syntax is a universal definition.
        let initial_value: ParsedComponent? = null;
        if (start := parser.initial_value) {
            input.reset(&start);
            const val_res = input.parseUntilBefore(
                css.Delimiters{ .semicolon = true },
                ParsedComponent,
                &syntax,
                parsePropertyInitialValue,
            );
            initial_value = switch (val_res) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            while (input.next().isOk()) {}
        } else if (syntax != .universal) {
            return { err: input.newCustomError(css.ParserError.at_rule_body_invalid) };
        }

        return {
            result: PropertyRule{
                name: name,
                syntax: syntax,
                inherits: inherits,
                initial_value: initial_value,
                loc: loc,
            },
        };
    }

    const This = @This();

    fn toCss(dest: *Printer): PrintErr!void {
        // #[cfg(feature = "sourcemap")]
        // dest.add_mapping(self.loc);

        dest.writeStr("@property ")?;
        css.css_values.ident.DashedIdentFns.toCss(_.name, dest)?;
        dest.whitespace()?;
        dest.writeChar('{')?;
        dest.indent();
        dest.newline()?;

        dest.writeStr("syntax:")?;
        dest.whitespace()?;
        _.syntax.toCss(dest)?;
        dest.writeChar(';')?;
        dest.newline()?;

        dest.writeStr("inherits:")?;
        dest.whitespace()?;
        if (_.inherits) {
            dest.writeStr("true")?;
        } else {
            dest.writeStr("false")?;
        }

        if (*initial_value := _.initial_value) {
            dest.writeChar(';')?;
            dest.newline()?;

            dest.writeStr("initial-value:")?;
            dest.whitespace()?;
            // Printed without the targets: they lower `light-dark()` to `var()`, not valid here.
            const saved_targets = dest.targets;
            dest.targets = css.targets.Targets{};
            defer dest.targets = saved_targets;
            initial_value.toCss(dest)?;

            if (!dest.minify) {
                dest.writeChar(';')?;
            }
        }

        dest.dedent();
        dest.newline()?;
        dest.writeChar('}')?;
    }

    static fn deepClone(this_ptr: *const @This(), allocator: std.mem.Allocator): This {
        return css.implementDeepClone(@This(), this_ptr, allocator);
    }
}

pub struct PropertyDeclarationParser {
    pub const Declaration = void;
    const Map = bun.ComptimeStringMap(std.@"meta".FieldEnum(PropertyRuleDeclarationParser), .{
        .{ "syntax", .syntax },
        .{ "inherits", .inherits },
        .{ "initial-value", .initial_value },
    });

    static fn parseValue(p: *PropertyRuleDeclarationParser, name: []const u8, input: *css.Parser): Result(Declaration) {
        // todo_stuff.match_ignore_ascii_case

        //   if (Map.getASCIIICaseInsensitive(
        //   name)) |field| {
        //     return switch (field) {
        //         .syntax => |syntax| {

        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("syntax", name)) {
            const syntax = switch (SyntaxString.parse(input)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            p.syntax = syntax;
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("inherits", name)) {
            const location = input.currentSourceLocation();
            const ident = switch (input.expectIdent()) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            let inherits: bool = false;
            if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("true", ident)) {
                inherits = true;
            } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("false", ident)) {
                inherits = false;
            } else {
                return { err: location.newUnexpectedTokenError({ ident: ident }) };
            }
            p.inherits = inherits;
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("initial-value", name)) {
            p.initial_value = input.state();
            while (input.next().isOk()) {}
        } else {
            return { err: input.newCustomError(css.ParserError.invalid_declaration) };
        }

        return .success;
    }
}

pub struct PropertyRuleBodyItemParser {
    static fn parseQualified(_: *PropertyRuleDeclarationParser): bool {
        return false;
    }

    static fn parseDeclarations(_: *PropertyRuleDeclarationParser): bool {
        return true;
    }
}

pub struct PropertyAtRuleParser {
    pub const Prelude = void;
    pub const AtRule = void;

    static fn parsePrelude(_: *PropertyRuleDeclarationParser, name: []const u8, input: *css.Parser): Result(Prelude) {
        return { err: input.newError(css.BasicParseErrorKind{ .at_rule_invalid = name }) };
    }

    static fn parseBlock(_: *PropertyRuleDeclarationParser, _: Prelude, _: *const css.ParserState, input: *css.Parser): Result(AtRule) {
        return { err: input.newError(css.BasicParseErrorKind.at_rule_body_invalid) };
    }

    static fn ruleWithoutBlock(_: *PropertyRuleDeclarationParser, _: Prelude, _: *const css.ParserState): css.Maybe(AtRule, void) {
        return { err: undefined };
    }
}

pub struct PropertyQualifiedRuleParser {
    pub const Prelude = void;
    pub const QualifiedRule = void;

    static fn parsePrelude(_: *PropertyRuleDeclarationParser, input: *css.Parser): Result(Prelude) {
        return { err: input.newError(css.BasicParseErrorKind.qualified_rule_invalid) };
    }

    static fn parseBlock(_: *PropertyRuleDeclarationParser, _: Prelude, _: *const css.ParserState, input: *css.Parser): Result(QualifiedRule) {
        return { err: input.newError(css.BasicParseErrorKind.qualified_rule_invalid) };
    }
}

pub struct PropertyRuleDeclarationParser {
    syntax: SyntaxString?,
    inherits: bool?,
    /// Where the value starts. It is read once the whole body has given the `syntax`.
    initial_value: css.ParserState?,

    const This = @This();

    pub const DeclarationParser = PropertyDeclarationParser;
    pub const RuleBodyItemParser = PropertyRuleBodyItemParser;
    pub const AtRuleParser = PropertyAtRuleParser;
    pub const QualifiedRuleParser = PropertyQualifiedRuleParser;
}

fn parsePropertyInitialValue(syn: *const SyntaxString, i: *css.Parser): Result(ParsedComponent) {
    if (syn.* == .universal && i.isExhausted()) {
        return {
            result: ParsedComponent{
                .token_list = css.TokenList{
                    .v = {},
                },
            },
        };
    }
    return syn.parseValue(i);
}

import bun from "bun";
