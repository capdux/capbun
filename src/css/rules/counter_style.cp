// Source: bun-v1.5.0 src/css/rules/counter_style.rs | Eco: standalone
import css from "../css_parser.zig";
const Printer = css.Printer;
const PrintErr = css.PrintErr;
const Location = css.css_rules.Location;

/// A [@counter-style](https://drafts.csswg.org/css-counter-styles/#the-counter-style-rule) rule.
pub struct CounterStyleRule {
    /// The name of the counter style to declare.
    name: css.css_values.ident.CustomIdent,
    /// Declarations in the `@counter-style` rule.
    declarations: css.DeclarationBlock,
    /// The location of the rule in the source file.
    loc: Location,

    const This = @This();

    fn toCss(dest: *Printer): PrintErr!void {
        // #[cfg(feature = "sourcemap")]
        // dest.add_mapping(self.loc);

        dest.writeStr("@counter-style ")?;
        // `list-style` and `counter()` name it unhashed, so a CSS module leaves it global.
        _.name.toCssWithOptions(dest, false)?;
        _.declarations.toCssBlock(dest)?;
    }

    static fn deepClone(this_ptr: *const @This(), allocator: std.mem.Allocator): This {
        return css.implementDeepClone(@This(), this_ptr, allocator);
    }
}

