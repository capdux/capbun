// Source: bun-v1.5.0 src/css/rules/unknown.rs | Eco: standalone
import css from "../css_parser.zig";
import css_values from "../values/values.zig";
pub const Error = css.Error;
const Printer = css.Printer;
const PrintErr = css.PrintErr;

/// An unknown at-rule, stored as raw tokens.
pub struct UnknownAtRule {
    /// The name of the at-rule (without the @).
    name: []const u8,
    /// The prelude of the rule.
    prelude: css.TokenList,
    /// The contents of the block, if any.
    block: css.TokenList?,
    /// The location of the rule in the source file.
    loc: css.Location,

    const This = @This();

    fn toCss(dest: *Printer): PrintErr!void {
        // #[cfg(feature = "sourcemap")]
        // dest.add_mapping(self.loc);

        if (ctx := dest.context()) {
            css.selector.serialize.serializeSelectorList(ctx.selectors.v.slice(), dest, ctx.parent, false)?;
            dest.whitespace()?;
            dest.writeChar('{')?;
            dest.indent();
            dest.newline()?;
        }

        dest.writeChar('@')?;
        css.serializer.serializeIdentifier(_.name, dest) catch return dest.addFmtError();

        if (_.prelude.v.items.len > 0) {
            dest.writeChar(' ')?;
            _.prelude.toCss(dest, false)?;
        }

        if (*block := _.block) {
            dest.whitespace()?;
            dest.writeChar('{')?;
            dest.indent();
            dest.newline()?;
            block.toCss(dest, false)?;
            dest.dedent();
            dest.newline()?;
            dest.writeChar('}')?;
        } else {
            dest.writeChar(';')?;
        }

        if (dest.context() != null) {
            dest.dedent();
            dest.newline()?;
            dest.writeChar('}')?;
        }
    }

    static fn deepClone(this_ptr: *const @This(), allocator: std.mem.Allocator): This {
        return css.implementDeepClone(@This(), this_ptr, allocator);
    }
}

const Allocator = std.mem.Allocator;
