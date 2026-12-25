// Source: bun-v1.5.0 src/css/rules/nesting.rs | Eco: standalone
import css from "../css_parser.zig";
const Printer = css.Printer;
const PrintErr = css.PrintErr;
const Location = css.css_rules.Location;
const style = css.css_rules.style;

/// A [@nest](https://www.w3.org/TR/css-nesting-1/#at-nest) rule.
pub fn NestingRule(comptime R: type): type {
    return struct {
        style: style.StyleRule(R),
        loc: Location,
        const This = @This();
        pub fn toCss(*_, dest: *Printer): PrintErr!void {
            if (dest.context() == null) dest.writeStr("@nest ")?;
            return _.style.toCss(dest)?;
        }
        pub fn deepClone(*_, allocator: std.mem.Allocator): This { return css.implementDeepClone(@This(), _, allocator); }
    };
}

/// A [nested declarations rule](https://drafts.csswg.org/css-nesting-1/#nested-declarations-rule).
pub struct NestedDeclarationsRule {
    declarations: css.DeclarationBlock,
    loc: Location,
    const This = @This();
    fn toCss(dest: *Printer): PrintErr!void {
        const len = _.declarations.declarations.items.len + _.declarations.important_declarations.items.len;
        let i: usize = 0;
        for (decl of _.declarations.declarations.items) { if (i > 0) dest.newline()?; decl.toCss(dest, false)?; i += 1; if (i < len || !dest.minify) dest.writeChar(';')?; }
        for (decl of _.declarations.important_declarations.items) { if (i > 0) dest.newline()?; decl.toCss(dest, true)?; i += 1; if (i < len || !dest.minify) dest.writeChar(';')?; }
    }
    static fn deepClone(this_ptr: *const @This(), allocator: std.mem.Allocator): This { return css.implementDeepClone(@This(), this_ptr, allocator); }
}

