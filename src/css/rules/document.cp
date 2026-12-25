// Source: bun-v1.5.0 src/css/rules/document.rs | Eco: standalone
import css from "../css_parser.zig";
const Printer = css.Printer;
const PrintErr = css.PrintErr;
const Location = css.css_rules.Location;

/// A [@-moz-document](https://www.w3.org/TR/2012/WD-css3-conditional-20120911/#at-document) rule.
pub fn MozDocumentRule(comptime R: type): type {
    return struct {
        /// The source text of the conditions. `url-prefix(https://a.b/1.0)` does not survive as tokens.
        prelude: []const u8 = "url-prefix()",
        /// Nested rules within the `@-moz-document` rule.
        rules: css.CssRuleList(R),
        /// The location of the rule in the source file.
        loc: Location,

        const This = @This();

        pub fn toCss(dest: *Printer): PrintErr!void {
            dest.writeStr("@-moz-document ")?;
            dest.writeStr(_.prelude)?;
            dest.whitespace()?;
            dest.writeChar('{')?;
            dest.indent();
            dest.newline()?;
            _.rules.toCss(dest)?;
            dest.dedent();
            dest.newline()?;
            dest.writeChar('}')?;
        }

        pub fn deepClone(*_, allocator: std.mem.Allocator): This {
            return css.implementDeepClone(@This(), _, allocator);
        }
    };
}

