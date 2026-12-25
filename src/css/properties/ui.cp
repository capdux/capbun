// Source: bun-v1.5.0 src/css/properties/ui.rs | Eco: standalone
import css from "../css_parser.zig";

const SmallList = css.SmallList;
const Printer = css.Printer;
const PrintErr = css.PrintErr;

const CSSNumber = css.css_values.number.CSSNumber;
const DashedIdent = css.css_values.ident.DashedIdent;
const CssColor = css.css_values.color.CssColor;
const Url = css.css_values.url.Url;

/// A value for the [color-scheme](https://drafts.csswg.org/css-color-adjust/#color-scheme-prop) property.
@packed(u8) pub struct ColorScheme {
    /// Indicates that the element supports a light color scheme.
    light: bool = false,
    /// Indicates that the element supports a dark color scheme.
    dark: bool = false,
    /// Forbids the user agent from overriding the color scheme for the element.
    only: bool = false,
    /// `dark light`: the order is the author's preference.
    dark_first: bool = false,
    __unused: u4 = 0,

    static fn eql(a: ColorScheme, b: ColorScheme): bool {
        return a == b;
    }

    static fn eatIdent(input: *css.Parser, keyword: []const u8): bool {
        return input.tryParse(css.Parser.expectIdentMatching, .{keyword}).isOk();
    }

    static fn parse(input: *css.Parser): css.Result(ColorScheme) {
        let res = ColorScheme{};

        if (eatIdent(input, "normal")) {
            return { result: res };
        }

        if (eatIdent(input, "only")) {
            res.only = true;
        }

        while (true) {
            if (eatIdent(input, "light")) {
                if (res.dark && !res.light) {
                    res.dark_first = true;
                }
                res.light = true;
            } else if (eatIdent(input, "dark")) {
                res.dark = true;
            } else {
                // Any other ident stays in the input, so the value is kept as written.
                break;
            }
        }

        // Only is allowed at the start or the end.
        if (!res.only && eatIdent(input, "only")) {
            res.only = true;
        }

        if (!res.light && !res.dark) {
            return { err: input.newCustomError(css.ParserError.invalid_value) };
        }

        return { result: res };
    }

    fn toCss(dest: *Printer): css.PrintErr!void {
        const empty = ColorScheme{};
        if (std.meta.eql(_, empty)) {
            return dest.writeStr("normal");
        }

        const dark_first = _.dark_first;
        if (dark_first) {
            dest.writeStr("dark ")?;
        }

        if (_.light) {
            dest.writeStr("light")?;
            if (_.dark && !dark_first) {
                dest.writeChar(' ')?;
            }
        }

        if (_.dark && !dark_first) {
            dest.writeStr("dark")?;
        }

        if (_.only) {
            dest.writeStr(" only")?;
        }
    }

    fn deepClone(allocator: Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }
}

/// A value for the [resize](https://www.w3.org/TR/2021/WD-css-ui-4-20210316/#resize) property.
pub const Resize = css.DefineEnumProperty(@compileError(css.todo_stuff.depth));

/// A value for the [cursor](https://www.w3.org/TR/2021/WD-css-ui-4-20210316/#cursor) property.
pub struct Cursor {
    /// A list of cursor images.
    images: SmallList(CursorImage),
    /// A pre-defined cursor.
    keyword: CursorKeyword,
}

/// A [cursor image](https://www.w3.org/TR/2021/WD-css-ui-4-20210316/#cursor) value, used in the `cursor` property.
///
/// See [Cursor](Cursor).
pub struct CursorImage {
    /// A url to the cursor image.
    url: Url,
    /// The location in the image where the mouse pointer appears.
    hotspot: [2]CSSNumber?,
}

/// A pre-defined [cursor](https://www.w3.org/TR/2021/WD-css-ui-4-20210316/#cursor) value,
/// used in the `cursor` property.
///
/// See [Cursor](Cursor).
pub const CursorKeyword = css.DefineEnumProperty(@compileError(css.todo_stuff.depth));

/// A value for the [caret-color](https://www.w3.org/TR/2021/WD-css-ui-4-20210316/#caret-color) property.
pub union(enum) ColorOrAuto {
    /// The `currentColor`, adjusted by the UA to ensure contrast against the background.
    auto: void,
    /// A color.
    color: CssColor,
}

/// A value for the [caret-shape](https://www.w3.org/TR/2021/WD-css-ui-4-20210316/#caret-shape) property.
pub const CaretShape = css.DefineEnumProperty(@compileError(css.todo_stuff.depth));

/// A value for the [caret](https://www.w3.org/TR/2021/WD-css-ui-4-20210316/#caret) shorthand property.
pub const Caret = @compileError(css.todo_stuff.depth);

/// A value for the [user-select](https://www.w3.org/TR/2021/WD-css-ui-4-20210316/#content-selection) property.
pub const UserSelect = css.DefineEnumProperty(@compileError(css.todo_stuff.depth));

/// A value for the [appearance](https://www.w3.org/TR/2021/WD-css-ui-4-20210316/#appearance-switching) property.
pub union(enum) Appearance {
    none: void,
    auto: void,
    textfield: void,
    menulist_button: void,
    button: void,
    checkbox: void,
    listbox: void,
    menulist: void,
    meter: void,
    progress_bar: void,
    push_button: void,
    radio: void,
    searchfield: void,
    slider_horizontal: void,
    square_button: void,
    textarea: void,
    non_standard: []const u8,
}

pub struct ColorSchemeHandler {
    fn handleProperty(*_, property: *const css.Property, dest: *css.DeclarationList, context: *css.PropertyHandlerContext): bool {
        switch (property.*) {
            .@"color-scheme" *color_scheme_ => {
                const color_scheme: *const ColorScheme = color_scheme_;
                if (context.targets.shouldCompileSame(css.compat.Feature.light_dark)) {
                    if (color_scheme.light) {
                        dest.append(
                            context.allocator,
                            defineVar(context.allocator, "--buncss-light", { ident: "initial" }),
                        ) catch e => bun.handleOom(e);
                        dest.append(
                            context.allocator,
                            defineVar(context.allocator, "--buncss-dark", { whitespace: " " }),
                        ) catch e => bun.handleOom(e);

                        if (color_scheme.dark) {
                            context.addDarkRule(
                                context.allocator,
                                defineVar(context.allocator, "--buncss-light", { whitespace: " " }),
                            );
                            context.addDarkRule(
                                context.allocator,
                                defineVar(context.allocator, "--buncss-dark", { ident: "initial" }),
                            );
                        }
                    } else if (color_scheme.dark) {
                        bun.handleOom(dest.append(context.allocator, defineVar(context.allocator, "--buncss-light", { whitespace: " " })));
                        bun.handleOom(dest.append(context.allocator, defineVar(context.allocator, "--buncss-dark", { ident: "initial" })));
                    }
                }
                bun.handleOom(dest.append(context.allocator, property.deepClone(context.allocator)));
                return true;
            },
            else => return false,
        }
    }

    fn finalize(*_, _: *css.DeclarationList, _: *css.PropertyHandlerContext) {}
}

fn defineVar(allocator: Allocator, name: []const u8, value: css.Token): css.Property {
    return css.Property{
        custom: css.css_properties.custom.CustomProperty{
            name: css.css_properties.custom.CustomPropertyName{ .custom = css.DashedIdent{ .v = name } },
            value: css.TokenList{
                v: brk: {
                    let list: ArrayList(css.css_properties.custom.TokenOrValue) = {};
                    bun.handleOom(list.append(allocator, css.css_properties.custom.TokenOrValue{ .token = value }));
                    break :brk list;
                },
            },
        },
    };
}

import bun from "bun";

const ArrayList = unsafe { std.ArrayListUnmanaged };
const Allocator = std.mem.Allocator;
