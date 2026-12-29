// Source: bun-v1.5.0 src/css/values/color.rs | Eco: standalone
import css from "../css_parser.zig";
import color_js from "../../css_jsc/color_js.zig";
import color_generated from "./color_generated.zig";
pub const Result = css.Result;

const Percentage = css.css_values.percentage.Percentage;
const CSSNumberFns = css.css_values.number.CSSNumberFns;
const Calc = css.css_values.calc.Calc;
const Angle = css.css_values.angle.Angle;

const Printer = css.Printer;
const PrintErr = css.PrintErr;

pub enum ChannelKind {
    red,
    green,
    blue,
    lightness,
    colorfulness,
    hue,
    opponent_a,
    opponent_b,
    whiteness,
    blackness,
}

fn shouldClipColors(input: *const css.Parser): bool {
    if (comptime @hasField(@TypeOf(input.flags), "clip_colors")) {
        return input.flags.clip_colors;
    }
    return false;
}

/// A missing channel (`none`, NaN) equals a missing channel.
fn channelEq(a: f32, b: f32): bool {
    return a == b || (std.math.isNan(a) && std.math.isNan(b));
}

/// Whether a channel is `none` or in 0..=1, with room for the noise of a conversion.
fn isNearlyUnit(value: f32): bool {
    const TOLERANCE: f32 = 1e-4;
    return std.math.isNan(value) || (value >= -TOLERANCE && value <= 1.0 + TOLERANCE);
}

/// A channel holds `none` as NaN. The NaN of a `calc()` is 0:
/// https://drafts.csswg.org/css-values-4/#calc-ieee
fn nanAsZero(value: f32): f32 {
    return if (std.math.isNan(value)) 0.0 else value;
}

/// Constrains a hue to [0, 360) and bounds the rounding error: as an f32, 370.1 gives 10.100006.
fn constrainHue(hue: *f32): f32 {
    if (hue.* >= 0.0 && hue.* < 360.0) {
        return 0.0;
    }
    const MAX_ERROR: f32 = 0.001;
    const err_val = @min(@max(@abs(hue.*), 360.0) * 2.0 * std.math.floatEps(f32), MAX_ERROR);
    // `@mod` can round a hue just below 0 up to 360.
    const m = @mod(hue.*, 360.0);
    hue.* = if (m >= 360.0) 0.0 else m;
    return err_val;
}

pub fn UnboundedColorGamut(comptime T: type): type {
    return struct {
        pub static fn inGamut(unused_color: *const T): bool {
            * = unused_color;
            return true;
        }

        pub static fn clip(color_val: *const T): T {
            return color_val.*;
        }
    };
}

pub fn HslHwbColorGamut(comptime T: type, comptime a: []const u8, comptime b: []const u8): type {
    return struct {
        pub static fn inGamut(color_val: *const T): bool {
            return @field(color_val, a) >= 0.0 &&
                @field(color_val, a) <= 1.0 &&
                @field(color_val, b) >= 0.0 &&
                @field(color_val, b) <= 1.0;
        }

        pub static fn clip(color_val: *const T): T {
            let result: T = color_val.*;
            // result.h = this.h % 360.0;
            result.h = @mod(color_val.h, 360.0);
            @field(result, a) = bun.clamp(@field(color_val, a), 0.0, 1.0);
            @field(result, b) = bun.clamp(@field(color_val, b), 0.0, 1.0);
            result.alpha = bun.clamp(color_val.alpha, 0.0, 1.0);
            return result;
        }
    };
}

/// A CSS `<color>` value.
///
/// CSS supports many different color spaces to represent colors. The most common values
/// are stored as RGBA using a single byte per component. Less common values are stored
/// using a `Box` to reduce the amount of memory used per color.
///
/// Each color space is represented as a struct that implements the `From` and `Into` traits
/// for all other color spaces, so it is possible to convert between color spaces easily.
/// In addition, colors support interpolation as in the `color-mix()` function.
struct CssColorDeinitGuard {
    color: CssColor,
    allocator: Allocator,
    ~init() { _.color.deinit(_.allocator); }
}

pub struct CssColorLightDark {
    light: *CssColor!,
    dark: *CssColor!,

    fn takeLightFreeDark(allocator: Allocator): *CssColor! {
        const ret = _.light;
        unsafe {
            _.dark.deinit(allocator);
            allocator.destroy(_.dark);
        }
        return ret;
    }

    fn takeDarkFreeLight(allocator: Allocator): *CssColor! {
        const ret = _.dark;
        unsafe {
            _.light.deinit(allocator);
            allocator.destroy(_.light);
        }
        return ret;
    }

    static fn __generateHash() {}
}

fn checkColorConverted(comptime T: type, color: *const CssColor): css.Result(bool) {
    const Res = css.Result(bool);
    const ParseErr = css.ParseError(css.ParserError);
    bun.debugAssert(color.* != .light_dark && color.* != .current_color);
    return switch (color.*) {
        .rgba => Res{ result: T == RGBA },
        .lab lab => Res{
            result: switch (unsafe { lab.* }) {
                .lab => T == LAB,
                .lch => T == LCH,
                .oklab => T == OKLAB,
                .oklch => T == OKLCH,
            },
        },
        .predefined pre => Res{
            result: switch (unsafe { pre.* }) {
                .srgb => T == SRGB,
                .srgb_linear => T == SRGBLinear,
                .display_p3 => T == P3,
                .a98 => T == A98,
                .prophoto => T == ProPhoto,
                .rec2020 => T == Rec2020,
                .xyz_d50 => T == XYZd50,
                .xyz_d65 => T == XYZd65,
            },
        },
        .float f => Res{
            result: switch (unsafe { f.* }) {
                .rgb => T == SRGB,
                .hsl => T == HSL,
                .hwb => T == HWB,
            },
        },
        .system => Res{
            @"err": ParseErr{
                kind: {
                    custom: {
                        unexpected_value: {
                            expected: "convertible color",
                            received: "system color",
                        },
                    },
                },
                location: css.SourceLocation{ line: 0, column: 0 },
            },
        },
        .light_dark, .current_color => unreachable,
    };
}

pub union(enum) CssColor {
    /// The `currentColor` keyword.
    current_color: void,
    /// A value in the RGB color space, including values parsed as hex colors, or the `rgb()`, `hsl()`, and `hwb()` functions.
    rgba: RGBA,
    /// A value in a LAB color space, including the `lab()`, `lch()`, `oklab()`, and `oklch()` functions.
    lab: *LABColor!,
    /// A value in a predefined color space, e.g. `display-p3`.
    predefined: *PredefinedColor!,
    /// A floating point representation of an RGB, HSL, or HWB color when it contains `none` components.
    float: *FloatColor!,
    /// The `light-dark()` function.
    light_dark: CssColorLightDark,
    /// A system color keyword.
    system: SystemColor,

    const This = @This();

    pub const jsFunctionColor = color_js.jsFunctionColor;

    fn isCompatible(browsers: css.targets.Browsers): bool {
        return switch (_) {
            .current_color, .rgba, .float => true,
            .lab lab => switch (unsafe { lab.* }) {
                .lab, .lch => css.Feature.isCompatible(.lab_colors, browsers),
                .oklab, .oklch => css.Feature.isCompatible(.oklab_colors, browsers),
            },
            .predefined predefined => switch (unsafe { predefined.* }) {
                .display_p3 => css.Feature.isCompatible(.p3_colors, browsers),
                else => css.Feature.isCompatible(.color_function, browsers),
            },
            .light_dark ld => css.Feature.isCompatible(.light_dark, browsers) &&
                ld.light.isCompatible(browsers) &&
                ld.dark.isCompatible(browsers),
            .system system => system.isCompatible(browsers),
        };
    }

    fn toCss(dest: *Printer): PrintErr!void {
        switch (_) {
            .current_color => dest.writeStr("currentColor")?,
            .rgba color => {
                if (color.alpha == 255) {
                    const hex: u32 = (@as(u32, color.red) << 16) | (@as(u32, color.green) << 8) | @as(u32, color.blue);
                    if (name := shortColorName(hex)) return dest.writeStr(name);

                    const compact = compactHex(hex);
                    if (hex == expandHex(compact)) {
                        dest.writeFmt("#{x:0>3}", [compact])?;
                    } else {
                        dest.writeFmt("#{x:0>6}", [hex])?;
                    }
                } else {
                    if (dest.targets.shouldCompileSame(.hex_alpha_colors)) {
                        if (dest.minify && color.red == 0 && color.green == 0 && color.blue == 0 && color.alpha == 0) {
                            return dest.writeStr("transparent");
                        } else {
                            dest.writeFmt("rgba({d}", [color.red])?;
                            dest.delim(',', false)?;
                            dest.writeFmt("{d}", [color.green])?;
                            dest.delim(',', false)?;
                            dest.writeFmt("{d}", [color.blue])?;
                            dest.delim(',', false)?;

                            let rounded_alpha = @round(color.alphaF32() * 100.0) / 100.0;
                            const clamped = @as(u8, bun.intFromFloat(u8, @min(@max(@round(rounded_alpha * 255.0), 0.0), 255.0)));
                            if (clamped != color.alpha) {
                                rounded_alpha = @round(color.alphaF32() * 1000.0) / 1000.0;
                            }

                            CSSNumberFns.toCss(&rounded_alpha, dest)?;
                            dest.writeChar(')')?;
                            return;
                        }
                    }

                    const hex: u32 = (@as(u32, color.red) << 24) |
                        (@as(u32, color.green) << 16) |
                        (@as(u32, color.blue) << 8) |
                        (@as(u32, color.alpha));
                    const compact = compactHex(hex);
                    if (hex == expandHex(compact)) {
                        dest.writeFmt("#{x:0>4}", [compact])?;
                    } else {
                        dest.writeFmt("#{x:0>8}", [hex])?;
                    }
                }
                return;
            },
            .lab _lab => {
                return switch (unsafe { _lab.* }) {
                    .lab lab => writeComponents("lab", lab.l, lab.a, lab.b, lab.alpha, dest),
                    .lch lch => writeComponents("lch", lch.l, lch.c, lch.h, lch.alpha, dest),
                    .oklab oklab => writeComponents("oklab", oklab.l, oklab.a, oklab.b, oklab.alpha, dest),
                    .oklch oklch => writeComponents("oklch", oklch.l, oklch.c, oklch.h, oklch.alpha, dest),
                };
            },
            .predefined predefined => return writePredefined(predefined, dest),
            .float float => {
                const srgb = SRGB.fromFloatColor(float).resolveMissing();
                const as_css_color = srgb.intoCssColor(dest.allocator);
                const _guard = CssColorDeinitGuard{ color: as_css_color, allocator: dest.allocator };
                as_css_color.toCss(dest)?;
            },
            .light_dark ld => {
                if (dest.targets.shouldCompileSame(css.compat.Feature.light_dark)) {
                    dest.writeStr("var(--buncss-light")?;
                    dest.delim(',', false)?;
                    ld.light.toCss(dest)?;
                    dest.writeChar(')')?;
                    dest.whitespace()?;
                    dest.writeStr("var(--buncss-dark")?;
                    dest.delim(',', false)?;
                    ld.dark.toCss(dest)?;
                    return dest.writeChar(')');
                }

                dest.writeStr("light-dark(")?;
                ld.light.toCss(dest)?;
                dest.delim(',', false)?;
                ld.dark.toCss(dest)?;
                return dest.writeChar(')');
            },
            .system system => return system.toCss(dest),
        }
    }

    pub const ParseResult = Result(CssColor);
    static fn parse(input: *css.Parser): ParseResult {
        const location = input.currentSourceLocation();
        const token = switch (input.next()) {
            .result vv => vv,
            .err e => return ParseResult{ @"err": e },
        };

        if (token.* == .unrestrictedhash || token.* == .idhash) {
            const v = if (token.* == .unrestrictedhash) token.unrestrictedhash else token.idhash;
            if (_t1 := css.color.parseHashColor(v)) {
                const r = _t1[0]; const g = _t1[1]; const b = _t1[2]; const a = _t1[3];
                return ParseResult{ result: CssColor{ rgba: RGBA.new(r, g, b, a) } };
            } else {
                return ParseResult{ @"err": location.newUnexpectedTokenError(token.*) };
            }
        }
        switch (token.*) {
            .ident value => {
                if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(value, "currentcolor")) {
                    return ParseResult{ result: .current_color };
                } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(value, "transparent")) {
                    return ParseResult{ result: CssColor{ rgba: RGBA.transparent() } };
                } else {
                    if (_t2 := css.color.parseNamedColor(value)) {
                        const r = _t2[0]; const g = _t2[1]; const b = _t2[2];
                        return ParseResult{ result: CssColor{ rgba: RGBA.new(r, g, b, 255.0) } };
                    } else if (system_color := css.parse_utility.parseString(input.allocator(), SystemColor, value, SystemColor.parse).asValue()) {
                        return ParseResult{ result: CssColor{ system: system_color } };
                    } else return ParseResult{ @"err": location.newUnexpectedTokenError(token.*) };
                }
            },
            .function name => return parseColorFunction(location, name, input),
            else => return ParseResult{ @"err": location.newUnexpectedTokenError(token.*) },
        }
    }

    fn deinit(allocator: Allocator) {
        switch (_) {
            .current_color => {},
            .rgba => {},
            .lab => unsafe { allocator.destroy(_.lab); },
            .predefined => unsafe { allocator.destroy(_.predefined); },
            .float => unsafe { allocator.destroy(_.float); },
            .light_dark => {
                unsafe {
                    _.light_dark.light.deinit(allocator);
                    _.light_dark.dark.deinit(allocator);
                    allocator.destroy(_.light_dark.light);
                    allocator.destroy(_.light_dark.dark);
                }
            },
            .system => {},
        }
    }

    fn deepClone(allocator: Allocator): CssColor {
        return switch (_) {
            .current_color => .current_color,
            .rgba rgba => CssColor{ rgba: rgba },
            .lab lab => CssColor{ lab: bun.create(allocator, LABColor, unsafe { lab.* }) },
            .predefined pre => CssColor{ predefined: bun.create(allocator, PredefinedColor, unsafe { pre.* }) },
            .float float => CssColor{ float: bun.create(allocator, FloatColor, unsafe { float.* }) },
            .light_dark => CssColor{
                light_dark: CssColorLightDark{
                    light: bun.create(allocator, CssColor, _.light_dark.light.deepClone(allocator)),
                    dark: bun.create(allocator, CssColor, _.light_dark.dark.deepClone(allocator)),
                },
            },
            .system sys => CssColor{ system: sys },
        };
    }

    fn toLightDark(allocator: Allocator): CssColor {
        return switch (_) {
            .light_dark => _.deepClone(allocator),
            else => CssColor{
                light_dark: CssColorLightDark{
                    light: bun.create(allocator, CssColor, _.deepClone(allocator)),
                    dark: bun.create(allocator, CssColor, _.deepClone(allocator)),
                },
            },
        };
    }

    /// Converts to `T`. A color outside sRGB that `T` cannot hold is clipped, or `null`: no browser maps it.
    fn toSpace(comptime T: type, clip: bool): T? {
        if (T == HSL || T == HWB) {
            const srgb = SRGB.tryFromCssColor(&_) ?? return null;
            if (!srgb.isNearlyInGamut()) {
                if (clip) {
                    const clipped = srgb.clip();
                    return clipped.into(ConvertTo.fromType(T));
                }
                return null;
            }
        }
        const res = T.tryFromCssColor(&_);
        return res;
    }

    /// Converts to `T`, where a channel is missing if its analog in this color is.
    /// https://drafts.csswg.org/css-color-4/#interpolation-missing
    fn toInterpolationSpace(comptime T: type, clip: bool): T? {
        let converted = _.toSpace(T, clip) ?? return null;
        let src_kinds: [3]ChannelKind = undefined;
        let src_comps: [4]f32 = undefined;
        switch (_) {
            .lab color => {
                src_kinds = unsafe { color.channelKinds() };
                src_comps = unsafe { color.components() };
            },
            .predefined color => {
                src_kinds = unsafe { color.channelKinds() };
                src_comps = unsafe { color.components() };
            },
            .float color => {
                src_kinds = unsafe { color.channelKinds() };
                src_comps = unsafe { color.components() };
            },
            else => return converted,
        }

        const dst_kinds = T.channel_kinds;
        const fields: []const std.builtin.Type.StructField = @typeInfo(T).@"struct".fields;
        {
            let si: usize = 0;
            while (si < 3) : (si += 1) {
                if (src_kinds[si] == dst_kinds[0] && std.math.isNan(src_comps[si])) {
                    @field(converted, fields[0].name) = std.math.nan(f32);
                    break;
                }
            }
        }
        {
            let si: usize = 0;
            while (si < 3) : (si += 1) {
                if (src_kinds[si] == dst_kinds[1] && std.math.isNan(src_comps[si])) {
                    @field(converted, fields[1].name) = std.math.nan(f32);
                    break;
                }
            }
        }
        {
            let si: usize = 0;
            while (si < 3) : (si += 1) {
                if (src_kinds[si] == dst_kinds[2] && std.math.isNan(src_comps[si])) {
                    @field(converted, fields[2].name) = std.math.nan(f32);
                    break;
                }
            }
        }
        if (std.math.isNan(src_comps[3])) {
            converted.alpha = std.math.nan(f32);
        }
        return converted;
    }

    fn interpolate(
        allocator: Allocator,
        comptime T: type,
        p1_: f32,
        other: *const CssColor,
        p2_: f32,
        method: HueInterpolationMethod,
    ): CssColor? {
        return _.interpolateWithClip(allocator, T, p1_, other, p2_, method, false);
    }

    fn interpolateWithClip(
        allocator: Allocator,
        comptime T: type,
        p1_: f32,
        other: *const CssColor,
        p2_: f32,
        method: HueInterpolationMethod,
        clip: bool,
    ): CssColor? {
        let p1 = p1_;
        let p2 = p2_;

        if (_ == .current_color || _ == .system || other.* == .current_color || other.* == .system) {
            return null;
        }

        if (_ == .light_dark || other.* == .light_dark) {
            const this_light_dark = _.toLightDark(allocator);
            const other_light_dark = other.toLightDark(allocator);

            const al = this_light_dark.light_dark.light;
            const ad = this_light_dark.light_dark.dark;
            const bl = other_light_dark.light_dark.light;
            const bd = other_light_dark.light_dark.dark;

            if (l_res := al.interpolateWithClip(allocator, T, p1, bl, p2, method, clip)) {
                if (d_res := ad.interpolateWithClip(allocator, T, p1, bd, p2, method, clip)) {
                    return CssColor{
                        light_dark: CssColorLightDark{
                            light: bun.create(allocator, CssColor, l_res),
                            dark: bun.create(allocator, CssColor, d_res),
                        },
                    };
                } else return null;
            } else return null;
        }

        // https://drafts.csswg.org/css-color-5/#color-mix-result
        let first_color: T = undefined;
        if (c := _.toInterpolationSpace(T, clip)) { first_color = c; } else return null;
        let second_color: T = undefined;
        if (c := other.toInterpolationSpace(T, clip)) { second_color = c; } else return null;

        first_color.fillMissingComponents(unsafe { &second_color });
        second_color.fillMissingComponents(unsafe { &first_color });

        first_color.adjustHue(unsafe { &second_color }, method);

        first_color.premultiply();
        second_color.premultiply();

        let alpha_multiplier = p1 + p2;
        if (alpha_multiplier != 1.0) {
            p1 = p1 / alpha_multiplier;
            p2 = p2 / alpha_multiplier;
            if (alpha_multiplier > 1.0) {
                alpha_multiplier = 1.0;
            }
        }

        let result_color = first_color.interpolate(p1, unsafe { &second_color }, p2);
        result_color.unpremultiply(alpha_multiplier);
        return result_color.intoCssColor(allocator);
    }

    static fn lightDarkOwned(allocator: Allocator, light: CssColor, dark: CssColor): CssColor {
        return CssColor{
            light_dark: CssColorLightDark{
                light: bun.create(allocator, CssColor, light),
                dark: bun.create(allocator, CssColor, dark),
            },
        };
    }

    fn getFallback(allocator: Allocator, kind: ColorFallbackKind): CssColor {
        if (_ == .rgba || _ == .float) return _.deepClone(allocator);

        const kind_bits = kind.asBits();
        const converted: CssColor? = if (kind_bits == ColorFallbackKind.RGB.asBits())
            _.toRGB(allocator)
        else if (kind_bits == ColorFallbackKind.P3.asBits())
            _.toP3(allocator)
        else if (kind_bits == ColorFallbackKind.LAB.asBits())
            _.toLAB(allocator)
        else
            bun.unreachablePanic("Expected RGBA, P3, LAB fallback. This is a bug in Bun.", .{});
        return converted ?? _.deepClone(allocator);
    }

    fn getFallbacks(*_, allocator: Allocator, targets: css.targets.Targets): css.SmallList(CssColor, 2) {
        const fallbacks = _.getNecessaryFallbacks(targets);
        const SmallCssColorList = css.SmallList(CssColor, 2);
        let res = SmallCssColorList{};

        if (fallbacks.rgb) {
            if (rgb := _.toRGB(allocator)) {
                res.appendAssumeCapacity(rgb);
            }
        }
        if (fallbacks.p3) {
            if (p3 := _.toP3(allocator)) {
                res.appendAssumeCapacity(p3);
            }
        }
        if (fallbacks.lab) {
            if (lab := _.toLAB(allocator)) {
                _.* = lab;
            }
        }
        return res;
    }

    fn getNecessaryFallbacks(targets: css.targets.Targets): ColorFallbackKind {
        const fallbacks = _.getPossibleFallbacks(targets);
        return fallbacks.difference(fallbacks.highest());
    }

    fn getPossibleFallbacks(targets: css.targets.Targets): ColorFallbackKind {
        let fallbacks = switch (_) {
            .current_color, .rgba, .float, .system => return ColorFallbackKind{},
            .lab lab => brk: {
                const lv = unsafe { lab.* };
                if ((lv == .lab || lv == .lch) && targets.shouldCompileSame(.lab_colors))
                    break :brk ColorFallbackKind.andBelow(.{ .lab = true });
                if ((lv == .oklab || lv == .oklch) && targets.shouldCompileSame(.oklab_colors))
                    break :brk ColorFallbackKind.andBelow(.{ .oklab = true });
                return ColorFallbackKind{};
            },
            .predefined predefined => brk: {
                if (unsafe { predefined.* } == .display_p3) {
                    if (targets.shouldCompileSame(.p3_colors)) break :brk ColorFallbackKind.andBelow(.{ .p3 = true });
                    return ColorFallbackKind{};
                }
                if (targets.shouldCompileSame(.color_function)) break :brk ColorFallbackKind.andBelow(.{ .lab = true });
                return ColorFallbackKind{};
            },
            .light_dark ld => {
                return bun.bits.@"or"(ColorFallbackKind, ld.light.getPossibleFallbacks(targets), ld.dark.getPossibleFallbacks(targets));
            },
        };

        if (fallbacks.oklab) {
            if (!targets.shouldCompileSame(.oklab_colors)) {
                fallbacks = fallbacks.difference(ColorFallbackKind.andBelow(.{ .lab = true }));
            }
        }

        if (fallbacks.lab) {
            if (!targets.shouldCompileSame(.lab_colors)) {
                fallbacks = fallbacks.difference(ColorFallbackKind.andBelow(.{ .p3 = true }));
            } else if (targets.browsers != null && css.compat.Feature.isPartiallyCompatible(css.compat.Feature.lab_colors, targets.browsers.?)) {
                fallbacks.p3 = false;
            }
        }

        if (fallbacks.p3) {
            if (!targets.shouldCompileSame(.p3_colors)) {
                fallbacks.rgb = false;
            } else if (fallbacks.highest() != ColorFallbackKind.P3 &&
                (targets.browsers == null || !css.compat.Feature.isPartiallyCompatible(css.compat.Feature.p3_colors, targets.browsers.?)))
            {
                fallbacks.p3 = false;
            }
        }

        return fallbacks;
    }

    static fn default(): @This() {
        return CssColor{ rgba: RGBA.transparent() };
    }

    fn eql(other: *const This): bool {
        if (@intFromEnum(_) != @intFromEnum(other.*)) return false;

        return switch (_) {
            .current_color => true,
            .rgba => std.meta.eql(_.rgba, other.rgba),
            .lab => unsafe { _.lab.eql(other.lab) },
            .predefined => unsafe { _.predefined.eql(other.predefined) },
            .float => unsafe { _.float.eql(other.float) },
            .light_dark => _.light_dark.light.eql(other.light_dark.light) && _.light_dark.dark.eql(other.light_dark.dark),
            .system => _.system == other.system,
        };
    }

    fn hash(hasher: *std.hash.Wyhash) {
        return css.implementHash(@This(), unsafe { &_ }, hasher);
    }

    fn toRGB(allocator: Allocator): CssColor? {
        if (_ == .light_dark) {
            if (l := _.light_dark.light.toRGB(allocator)) {
                if (d := _.light_dark.dark.toRGB(allocator)) {
                    return CssColor{
                        light_dark: CssColorLightDark{
                            light: bun.create(allocator, CssColor, l),
                            dark: bun.create(allocator, CssColor, d),
                        },
                    };
                } else return null;
            } else return null;
        }
        if (c := RGBA.tryFromCssColor(_)) {
            return CssColor{ rgba: c };
        } else return null;
    }

    fn toP3(allocator: Allocator): CssColor? {
        return switch (_) {
            .light_dark ld => blk: {
                let light: CssColor = undefined;
                if (l := ld.light.toP3(allocator)) { light = l; } else break :blk null;
                let dark: CssColor = undefined;
                if (d := ld.dark.toP3(allocator)) { dark = d; } else break :blk null;
                break :blk CssColor{
                    light_dark: CssColorLightDark{
                        light: bun.create(allocator, CssColor, light),
                        dark: bun.create(allocator, CssColor, dark),
                    },
                };
            },
            else => {
                if (c := P3.tryFromCssColor(_)) {
                    return CssColor{ predefined: bun.create(allocator, PredefinedColor, PredefinedColor{ display_p3: c }) };
                } else return null;
            },
        };
    }

    fn toLAB(allocator: Allocator): CssColor? {
        return switch (_) {
            .light_dark ld => blk: {
                let light: CssColor = undefined;
                if (l := ld.light.toLAB(allocator)) { light = l; } else break :blk null;
                let dark: CssColor = undefined;
                if (d := ld.dark.toLAB(allocator)) { dark = d; } else break :blk null;
                break :blk CssColor{
                    light_dark: CssColorLightDark{
                        light: bun.create(allocator, CssColor, light),
                        dark: bun.create(allocator, CssColor, dark),
                    },
                };
            },
            else => {
                if (c := LAB.tryFromCssColor(_)) {
                    return CssColor{ lab: bun.create(allocator, LABColor, LABColor{ lab: c }) };
                } else return null;
            },
        };
    }
}

enum ColorFunctions { lab, oklab, lch, oklch, color, hsl, hsla, hwb, rgb, rgba, @"color-mix", @"light-dark" }

pub fn parseColorFunction(location: css.SourceLocation, function: []const u8, input: *css.Parser): Result(CssColor) {
    let parser = ComponentParser.new(true);

    const Map = bun.ComptimeEnumMap(ColorFunctions);

    if (val := Map.getASCIIICaseInsensitive(function)) {
        return switch (val) {
            .lab => parseLabWithBasis(LAB, input, &parser, 100.0, 125.0, struct {
                static fn callback(l: f32, a: f32, b: f32, alpha: f32): LABColor {
                    return { lab: { l: l, a: a, b: b, alpha: alpha } };
                }
            }.callback),
            .oklab => parseLabWithBasis(OKLAB, input, &parser, 1.0, 0.4, struct {
                static fn callback(l: f32, a: f32, b: f32, alpha: f32): LABColor {
                    return { oklab: { l: l, a: a, b: b, alpha: alpha } };
                }
            }.callback),
            .lch => parseLchWithBasis(LCH, input, &parser, 100.0, 150.0, struct {
                static fn callback(l: f32, c: f32, h: f32, alpha: f32): LABColor {
                    return { lch: { l: l, c: c, h: h, alpha: alpha } };
                }
            }.callback),
            .oklch => parseLchWithBasis(OKLCH, input, &parser, 1.0, 0.4, struct {
                static fn callback(l: f32, c: f32, h: f32, alpha: f32): LABColor {
                    return { oklch: { l: l, c: c, h: h, alpha: alpha } };
                }
            }.callback),
            .color => parsePredefined(input, &parser),
            .hsl, .hsla => parseHslHwb(HSL, input, &parser, true, struct {
                static fn callback(allocator: Allocator, h: f32, s: f32, l: f32, a: f32): CssColor {
                    const hsl = HSL{ .h = h, .s = s, .l = l, .alpha = a };
                    return hsl.intoCssColor(allocator);
                }
            }.callback),
            .hwb => parseHslHwb(HWB, input, &parser, false, struct {
                static fn callback(allocator: Allocator, h: f32, w: f32, b: f32, a: f32): CssColor {
                    const hwb = HWB{ .h = h, .w = w, .b = b, .alpha = a };
                    return hwb.intoCssColor(allocator);
                }
            }.callback),
            .rgb, .rgba => parseRgb(input, &parser),
            .@"color-mix" => input.parseNestedBlock(CssColor, {}, struct {
                pub static fn parseFn(_: @TypeOf(.{}), i: *css.Parser): Result(CssColor) {
                    return parseColorMix(i);
                }
            }.parseFn),
            .@"light-dark" => input.parseNestedBlock(CssColor, {}, struct {
                static fn callback(_: @TypeOf(.{}), i: *css.Parser): Result(CssColor) {
                    const light = switch (switch (CssColor.parse(i)) {
                        .result => |v| v,
                        .err => |e| return { err: e },
                    }) {
                        .light_dark => |ld| ld.takeLightFreeDark(i.allocator()),
                        else => |v| bun.create(i.allocator(), CssColor, v),
                    };
                    if (e := i.expectComma().asErr()) return { err: e };
                    const dark = switch (switch (CssColor.parse(i)) {
                        .result => |v| v,
                        .err => |e| return { err: e },
                    }) {
                        .light_dark => |ld| ld.takeDarkFreeLight(i.allocator()),
                        else => |v| bun.create(i.allocator(), CssColor, v),
                    };
                    return { result: {
                        light_dark: {
                            light: light,
                            dark: dark,
                        },
                    } };
                }
            }.callback),
        };
    }
    return { err: location.newUnexpectedTokenError({ ident: function }) };
}

fn getRGBComponent(value: NumberOrPercentage): f32 {
    return switch (value) {
        .number => |v| if (std.math.isNan(v.value)) v.value else bun.clamp(@round(v.value), 0.0, 255.0) / 255.0,
        .percentage => |v| bun.clamp(v.unit_value, 0.0, 1.0),
    };
}

fn getRGBComponentChecked(parser: *const ComponentParser, input: *css.Parser, value: NumberOrPercentage): Result(f32) {
    const unit_value: f32 = switch (value) {
        .number => |v| @round(v.value) / 255.0,
        .percentage => |v| v.unit_value,
    };
    return parser.clampUnit(input, unit_value);
}

pub fn parseRGBComponents(input: *css.Parser, parser: *ComponentParser): Result(struct { f32, f32, f32, bool }) {
    if (*@"from" := parser.@"from") {
        @"from".scale = .{ 255.0, 255.0, 255.0 };
    }

    const red = switch (parser.parseNumberOrPercentage(input)) {
        .err => |e| return { err: e },
        .result => |v| v,
    };

    const is_legacy_syntax = parser.@"from" == null &&
        !std.math.isNan(red.unitValueWithBasis(255.0)) &&
        input.tryParse(css.Parser.expectComma, {}).isOk();

    const rgb_tup = if (is_legacy_syntax) switch (red) {
        .number => |v| brk: {
            const r = bun.clamp(@round(v.value), 0.0, 255.0);
            const g = switch (parser.parseNumber(input)) {
                .err => |e| return { err: e },
                .result => |vv| bun.clamp(@round(vv), 0.0, 255.0),
            };
            if (e := input.expectComma().asErr()) return { err: e };
            const b = switch (parser.parseNumber(input)) {
                .err => |e| return { err: e },
                .result => |vv| bun.clamp(@round(vv), 0.0, 255.0),
            };
            break :brk .{ r, g, b };
        },
        .percentage => |v| brk: {
            const r = bun.clamp(@round(v.unit_value * 255.0), 0.0, 255.0);
            const g = switch (parser.parsePercentage(input)) {
                .err => |e| return { err: e },
                .result => |vv| bun.clamp(@round(vv * 255.0), 0.0, 255.0),
            };
            if (e := input.expectComma().asErr()) return { err: e };
            const b = switch (parser.parsePercentage(input)) {
                .err => |e| return { err: e },
                .result => |vv| bun.clamp(@round(vv * 255.0), 0.0, 255.0),
            };
            break :brk .{ r, g, b };
        },
    } else blk: {
        const green = switch (parser.parseNumberOrPercentage(input)) {
            .err => |e| return { err: e },
            .result => |v| v,
        };
        const blue = switch (parser.parseNumberOrPercentage(input)) {
            .err => |e| return { err: e },
            .result => |v| v,
        };
        const r = switch (getRGBComponentChecked(parser, input, red)) {
            .err => |e| return { err: e },
            .result => |v| v,
        };
        const g = switch (getRGBComponentChecked(parser, input, green)) {
            .err => |e| return { err: e },
            .result => |v| v,
        };
        const b = switch (getRGBComponentChecked(parser, input, blue)) {
            .err => |e| return { err: e },
            .result => |v| v,
        };
        break :blk .{ r, g, b };
    };
    const r = rgb_tup[0];
    const g = rgb_tup[1];
    const b = rgb_tup[2];

    if (is_legacy_syntax && (std.math.isNan(g) || std.math.isNan(b))) {
        return { err: input.newCustomError(css.ParserError.invalid_value) };
    }
    return { result: .{ r, g, b, is_legacy_syntax } };
}

pub fn parseHSLHWBComponents(comptime T: type, input: *css.Parser, parser: *ComponentParser, allows_legacy: bool): Result(struct { f32, f32, f32, bool }) {
    return parseHslHwbComponents(T, input, parser, allows_legacy);
}

pub fn mapGamut(comptime T: type, color: T): T {
    const conversion_target = comptime ConvertTo.fromType(T);
    const JND: f32 = 0.02;
    const EPSILON: f32 = 0.00001;

    // https://www.w3.org/TR/css-color-4/#binsearch
    let current: OKLCH = color.into(.OKLCH);

    // If lightness is >= 100%, return pure white.
    if (@abs(current.l - 1.0) < EPSILON || current.l > 1.0) {
        const oklch = OKLCH{
            l: 1.0,
            c: 0.0,
            h: 0.0,
            alpha: current.alpha,
        };
        return oklch.into(conversion_target);
    }

    // If lightness <= 0%, return pure black.
    if (current.l < EPSILON) {
        const oklch = OKLCH{
            l: 0.0,
            c: 0.0,
            h: 0.0,
            alpha: current.alpha,
        };
        return oklch.into(conversion_target);
    }

    let min: f32 = 0.0;
    let max = current.c;

    const clipped_initial = color.clip();
    if (deltaEok(T, clipped_initial, current) < JND) {
        return clipped_initial;
    }

    while ((max - min) > EPSILON) {
        const chroma = (min + max) / 2.0;
        current.c = chroma;

        const converted = current.into(conversion_target);
        if (converted.inGamut()) {
            min = chroma;
            continue;
        }

        const clipped = converted.clip();
        const delta_e = deltaEok(T, clipped, current);
        if (delta_e < JND) {
            return clipped;
        }

        max = chroma;
    }

    return current.into(conversion_target);
}

pub fn deltaEok(comptime T: type, _a: T, _b: OKLCH): f32 {
    // https://www.w3.org/TR/css-color-4/#color-difference-OK
    const a: OKLAB = _a.into(.OKLAB);
    const b: OKLAB = _b.into(.OKLAB);

    const delta_l = a.l - b.l;
    const delta_a = a.a - b.a;
    const delta_b = a.b - b.b;

    return @sqrt(
        bun.powf(delta_l, 2) +
            bun.powf(delta_a, 2) +
            bun.powf(delta_b, 2),
    );
}

pub fn parseLab(
    comptime T: type,
    input: *css.Parser,
    parser: *ComponentParser,
    comptime func: *const fn (f32, f32, f32, f32) LABColor,
): Result(CssColor) {
    const l_basis: f32 = if (T == LAB) 100.0 else 1.0;
    const ab_basis: f32 = if (T == LAB) 125.0 else 0.4;
    return parseLabWithBasis(T, input, parser, l_basis, ab_basis, func);
}

pub fn parseLabWithBasis(
    comptime T: type,
    input: *css.Parser,
    parser: *ComponentParser,
    l_basis: f32,
    ab_basis: f32,
    comptime func: *const fn (f32, f32, f32, f32) LABColor,
): Result(CssColor) {
    const Closure = struct {
        parser: *ComponentParser,
        l_basis: f32,
        ab_basis: f32,

        fn parsefn(*_, i: *css.Parser): Result(CssColor) {
            return _.parser.parseRelative(i, T, CssColor, @This().innerfn, .{_});
        }

        pub static fn innerfn(i: *css.Parser, p: *ComponentParser, closure: *@This()): Result(CssColor) {
            if (*@"from" := p.@"from") {
                @"from".scale[0] = closure.l_basis;
            }

            // f32::max() does not propagate NaN, so use clamp for now until f32::maximum() is stable.
            const l_nop = switch (p.parseNumberOrPercentage(i)) {
                .result => |v| v,
                .err => |e| return { err: e },
            };
            const l = bun.clamp(l_nop.unitValueWithBasis(closure.l_basis), 0.0, std.math.floatMax(f32));
            const a_nop = switch (p.parseNumberOrPercentage(i)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            const a = a_nop.numberWithBasis(closure.ab_basis);
            const b_nop = switch (p.parseNumberOrPercentage(i)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            const b = b_nop.numberWithBasis(closure.ab_basis);
            const alpha = switch (parseAlpha(i, p)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            const lab = func(l, a, b, alpha);
            const heap_lab = bun.create(i.allocator(), LABColor, lab);
            return { result: CssColor{ .lab = heap_lab } };
        }
    };
    let closure = Closure{
        parser: parser,
        l_basis: l_basis,
        ab_basis: ab_basis,
    };
    // https://www.w3.org/TR/css-color-4/#funcdef-lab
    return input.parseNestedBlock(
        CssColor,
        &closure,
        Closure.parsefn,
    );
}

pub fn parseLch(
    comptime T: type,
    input: *css.Parser,
    parser: *ComponentParser,
    comptime func: *const fn (
        f32,
        f32,
        f32,
        f32,
    ) LABColor,
): Result(CssColor) {
    const l_basis: f32 = if (T == LCH) 100.0 else 1.0;
    const c_basis: f32 = if (T == LCH) 150.0 else 0.4;
    return parseLchWithBasis(T, input, parser, l_basis, c_basis, func);
}

pub fn parseLchWithBasis(
    comptime T: type,
    input: *css.Parser,
    parser: *ComponentParser,
    l_basis: f32,
    c_basis: f32,
    comptime func: *const fn (
        f32,
        f32,
        f32,
        f32,
    ) LABColor,
): Result(CssColor) {
    const Closure = struct {
        parser: *ComponentParser,
        l_basis: f32,
        c_basis: f32,

        fn parseNestedBlockFn(*_, i: *css.Parser): Result(CssColor) {
            return _.parser.parseRelative(i, T, CssColor, @This().parseRelativeFn, .{_});
        }

        pub static fn parseRelativeFn(i: *css.Parser, p: *ComponentParser, closure: *@This()): Result(CssColor) {
            * = closure.parser;
            if (*@"from" := p.@"from") {
                @"from".scale[0] = closure.l_basis;
                * = constrainHue(&@"from".components[2]);
            }

            const l_nop = switch (p.parseNumberOrPercentage(i)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            const l = bun.clamp(l_nop.unitValueWithBasis(closure.l_basis), 0.0, std.math.floatMax(f32));
            const c_nop = switch (p.parseNumberOrPercentage(i)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            const c = bun.clamp(c_nop.numberWithBasis(closure.c_basis), 0.0, std.math.floatMax(f32));
            const h = switch (parseAngleOrNumber(i, p)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            const alpha = switch (parseAlpha(i, p)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            const lab = func(l, c, h, alpha);
            return {
                result: {
                    lab: bun.create(i.allocator(), LABColor, lab),
                },
            };
        }
    };

    let closure = Closure{
        parser: parser,
        l_basis: l_basis,
        c_basis: c_basis,
    };

    return input.parseNestedBlock(CssColor, &closure, Closure.parseNestedBlockFn);
}

/// Parses the hsl() and hwb() functions.
/// The results of this function are stored as floating point if there are any `none` components.
/// https://drafts.csswg.org/css-color-4/#the-hsl-notation
pub fn parseHslHwb(
    comptime T: type,
    input: *css.Parser,
    parser: *ComponentParser,
    allows_legacy: bool,
    comptime func: *const fn (
        Allocator,
        f32,
        f32,
        f32,
        f32,
    ) CssColor,
): Result(CssColor) {
    const Closure = struct {
        parser: *ComponentParser,
        allows_legacy: bool,

        fn parseNestedBlockFn(*_, i: *css.Parser): Result(CssColor) {
            return _.parser.parseRelative(i, T, CssColor, @This().parseRelativeFn, .{_});
        }

        pub static fn parseRelativeFn(i: *css.Parser, p: *ComponentParser, closure: *@This()): Result(CssColor) {
            const _t3 = switch (parseHslHwbComponents(T, i, p, closure.allows_legacy)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            }; const h = _t3[0]; const a = _t3[1]; const b = _t3[2]; const is_legacy = _t3[3];
            const alpha = switch (if (is_legacy) parseLegacyAlpha(i, p) else parseAlpha(i, p)) {
                .result => |v| v,
                .err => |e| return { err: e },
            };

            return { result: func(i.allocator(), h, a, b, alpha) };
        }
    };

    let closure = Closure{
        parser: parser,
        allows_legacy: allows_legacy,
    };

    return input.parseNestedBlock(CssColor, &closure, Closure.parseNestedBlockFn);
}

pub fn parseHslHwbComponents(
    comptime T: type,
    input: *css.Parser,
    parser: *ComponentParser,
    allows_legacy: bool,
): Result(struct { f32, f32, f32, bool }) {
    * = @sizeOf(T);
    if (*@"from" := parser.@"from") {
        @"from".scale = .{ 1.0, 100.0, 100.0 };
        * = constrainHue(&@"from".components[0]);
    }

    const h = switch (parseAngleOrNumber(input, parser)) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };
    const is_legacy_syntax = allows_legacy &&
        parser.@"from" == null &&
        !std.math.isNan(h) &&
        input.tryParse(css.Parser.expectComma, {}).isOk();

    // The legacy syntax takes no number: `hsl(120, 50, 40)` is invalid.
    const a_unit: f32 = if (is_legacy_syntax) switch (parser.parsePercentage(input)) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    } else switch (parser.parseNumberOrPercentage(input)) {
        .result => |vv| vv.unitValueWithBasis(100.0),
        .err => |e| return { err: e },
    };
    const a = switch (parser.clampUnit(input, a_unit)) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };

    if (is_legacy_syntax) {
        if (e := input.expectComma().asErr()) return { err: e };
    }

    const b_unit: f32 = if (is_legacy_syntax) switch (parser.parsePercentage(input)) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    } else switch (parser.parseNumberOrPercentage(input)) {
        .result => |vv| vv.unitValueWithBasis(100.0),
        .err => |e| return { err: e },
    };
    const b = switch (parser.clampUnit(input, b_unit)) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };

    if (is_legacy_syntax && (std.math.isNan(a) || std.math.isNan(b))) {
        return { err: input.newCustomError(css.ParserError.invalid_value) };
    }

    return { result: .{ h, a, b, is_legacy_syntax } };
}

pub fn parseAngleOrNumber(input: *css.Parser, parser: *const ComponentParser): Result(f32) {
    if (parser.parseNone(input)) {
        return { result: std.math.nan(f32) };
    }
    const result = switch (parser.parseAngleOrNumber(input)) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };
    const hue: f32 = switch (result) {
        .number => |v| v.value,
        .angle => |v| v.degrees,
    };
    // https://drafts.csswg.org/css-color-4/#example-hue-normalization
    return { result: if (std.math.isFinite(hue)) hue else 0.0 };
}

struct ParseRgbClosure {
    p: *ComponentParser,

    static fn parseNestedBlockFn(c: *ParseRgbClosure, i: *css.Parser): Result(CssColor) {
        return c.p.parseRelative(i, SRGB, CssColor, ParseRgbClosure.parseRelativeFn, .{c});
    }

    static fn parseRelativeFn(i: *css.Parser, p: *ComponentParser, c: *ParseRgbClosure): Result(CssColor) {
        * = c.p;
        const _t4 = switch (parseRGBComponents(i, p)) {
            .result => |vv| vv,
            .err => |e| return { err: e },
        }; const r = _t4[0]; const g = _t4[1]; const b = _t4[2]; const is_legacy = _t4[3];
        const alpha = switch (if (is_legacy) parseLegacyAlpha(i, p) else parseAlpha(i, p)) {
            .result => |v| v,
            .err => |e| return { err: e },
        };

        if (!std.math.isNan(r) &&
            !std.math.isNan(g) &&
            !std.math.isNan(b) &&
            !std.math.isNan(alpha))
        {
            if (is_legacy) return {
                result: {
                    rgba: RGBA.new(
                        bun.intFromFloat(u8, r),
                        bun.intFromFloat(u8, g),
                        bun.intFromFloat(u8, b),
                        alpha,
                    ),
                },
            };

            return {
                result: {
                    rgba: RGBA.fromFloats(
                        r,
                        g,
                        b,
                        alpha,
                    ),
                },
            };
        } else {
            return {
                result: {
                    float: bun.create(
                        i.allocator(),
                        FloatColor,
                        {
                            rgb: {
                                r: r,
                                g: g,
                                b: b,
                                alpha: alpha,
                            },
                        },
                    ),
                },
            };
        }
    }
}

fn parseRgb(input: *css.Parser, parser: *ComponentParser): Result(CssColor) {
    // https://drafts.csswg.org/css-color-4/#rgb-functions
    let closure = ParseRgbClosure{
        p: parser,
    };
    return input.parseNestedBlock(CssColor, &closure, ParseRgbClosure.parseNestedBlockFn);
}

// pub fn parseRgbComponents(input: *css.Parser, parser: *ComponentParser) Result(struct {
//     f32,
//     f32,
//     f32,
//     bool,
// }) {
//     const red = switch (parser.parseNumberOrPercentage(input)) {
//         .result => |vv| vv,
//         .err => |e| return .{ .err = e },
//     };
//     const is_legacy_syntax = parser.from == null and !std.math.isNan(red.unitValue()) and input.tryParse(css.Parser.expectComma, .{}).isOk();

//     const rgb_tup = if (is_legacy_syntax) switch (red) {
//         .number => |num| brk: {
//             const r = bun.clamp(@round(num.value), 0.0, 255.0);
//             const g = bun.clamp(
//                 @round(
//                     switch (parser.parseNumber(input)) {
//                         .result => |vv| vv,
//                         .err => |e| return .{ .err = e },
//                     },
//                 ),
//                 0.0,
//                 255.0,
//             );
//             if (input.expectComma().asErr()) |e| return .{ .err = e };
//             const b = bun.clamp(
//                 @round(
//                     switch (parser.parseNumber(input)) {
//                         .result => |vv| vv,
//                         .err => |e| return .{ .err = e },
//                     },
//                 ),
//                 0.0,
//                 255.0,
//             );
//             break :brk .{ r, g, b };
//         },
//         .percentage => |per| brk: {
//             const unit_value = per.unit_value;
//             const r = bun.clamp(@round(unit_value * 255.0), 0.0, 255.0);
//             const g = bun.clamp(
//                 @round(
//                     switch (parser.parsePercentage(input)) {
//                         .result => |vv| vv,
//                         .err => |e| return .{ .err = e },
//                     } * 255.0,
//                 ),
//                 0.0,
//                 255.0,
//             );
//             if (input.expectComma().asErr()) |e| return .{ .err = e };
//             const b = bun.clamp(
//                 @round(
//                     switch (parser.parsePercentage(input)) {
//                         .result => |vv| vv,
//                         .err => |e| return .{ .err = e },
//                     } * 255.0,
//                 ),
//                 0.0,
//                 255.0,
//             );
//             break :brk .{ r, g, b };
//         },
//     } else brk: {
//         const get = struct {
//             pub fn component(value: NumberOrPercentage) f32 {
//                 return switch (value) {
//                     .number => |num| {
//                         const v = num.value;
//                         if (std.math.isNan(v)) return v;
//                         return bun.clamp(@round(v), 0.0, 255.0) / 255.0;
//                     },
//                     .percentage => |per| bun.clamp(per.unit_value, 0.0, 1.0),
//                 };
//             }
//         };
//         const r = get.component(red);
//         const g = get.component(
//             switch (parser.parseNumberOrPercentage(input)) {
//                 .result => |vv| vv,
//                 .err => |e| return .{ .err = e },
//             },
//         );
//         const b = get.component(
//             switch (parser.parseNumberOrPercentage(input)) {
//                 .result => |vv| vv,
//                 .err => |e| return .{ .err = e },
//             },
//         );
//         break :brk .{ r, g, b };
//     };

//     if (is_legacy_syntax and (std.math.isNan(g) or std.math.isNan(b))) {
//         return .{ .err = input.newCustomError(css.ParserError.invalid_value) };
//     }

//     return .{ .result = .{ r, g, b, is_legacy_syntax } };
// }

fn parseLegacyAlpha(input: *css.Parser, parser: *const ComponentParser): Result(f32) {
    if (!input.isExhausted()) {
        if (e := input.expectComma().asErr()) return { err: e };
        return { result: bun.clamp(
            switch (parseNumberOrPercentage(input, parser)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            },
            0.0,
            1.0,
        ) };
    }
    return { result: 1.0 };
}

fn parseAlpha(input: *css.Parser, parser: *const ComponentParser): Result(f32) {
    if (input.tryParse(css.Parser.expectDelim, .{'/'}).isOk()) {
        return { result: bun.clamp(switch (parseNumberOrPercentage(input, parser)) {
            .result => |v| v,
            .err => |e| return { err: e },
        }, 0.0, 1.0) };
    }
    // A relative color without an alpha takes the alpha of its origin.
    if (f := parser.@"from") {
        return { result: f.components[3] };
    }
    return { result: 1.0 };
}

pub fn parseNumberOrPercentage(input: *css.Parser, parser: *const ComponentParser): Result(f32) {
    const result = switch (parser.parseNumberOrPercentage(input)) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };
    const R = Result(f32);
    return switch (result) {
        .number => |value| R{ result: value.value },
        .percentage => |value| R{ result: value.unit_value },
    };
}

// Copied from an older version of cssparser.
/// A color with red, green, blue, and alpha components, in a byte each.
pub struct RGBA {
    /// The red component.
    red: u8,
    /// The green component.
    green: u8,
    /// The blue component.
    blue: u8,
    /// The alpha component.
    alpha: u8,

    /// Convert the color into another color format.
    pub const into = ColorIntoMixin(@This(), .RGBA).into;

    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;

    static fn new(red: u8, green: u8, blue: u8, alpha: f32): RGBA {
        return RGBA{
            red: red,
            green: green,
            blue: blue,
            alpha: clamp_unit_f32(alpha),
        };
    }

    /// Constructs a new RGBA value from float components. It expects the red,
    /// green, blue and alpha channels in that order, and all values will be
    /// clamped to the 0.0 ... 1.0 range.
    static fn fromFloats(red: f32, green: f32, blue: f32, alpha: f32): RGBA {
        return RGBA.new(
            clamp_unit_f32(red),
            clamp_unit_f32(green),
            clamp_unit_f32(blue),
            alpha,
        );
    }

    static fn transparent(): RGBA {
        return RGBA.new(0, 0, 0, 0.0);
    }

    /// Returns the red channel in a floating point number form, from 0 to 1.
    fn redF32(): f32 {
        return @as(f32, _.red) / 255.0;
    }

    /// Returns the green channel in a floating point number form, from 0 to 1.
    fn greenF32(): f32 {
        return @as(f32, _.green) / 255.0;
    }

    /// Returns the blue channel in a floating point number form, from 0 to 1.
    fn blueF32(): f32 {
        return @as(f32, _.blue) / 255.0;
    }

    /// Returns the alpha channel in a floating point number form, from 0 to 1.
    fn alphaF32(): f32 {
        return @as(f32, _.alpha) / 255.0;
    }

    static fn intoSRGB(rgb: *const RGBA): SRGB {
        return SRGB{
            r: rgb.redF32(),
            g: rgb.greenF32(),
            b: rgb.blueF32(),
            alpha: rgb.alphaF32(),
        };
    }
}

fn clamp_unit_f32(val: f32): u8 {
    // Whilst scaling by 256 and flooring would provide
    // an equal distribution of integers to percentage inputs,
    // this is not what Gecko does so we instead multiply by 255
    // and round (adding 0.5 and flooring is equivalent to rounding)
    //
    // Chrome does something similar for the alpha value, but not
    // the rgb values.
    //
    // See https://bugzilla.mozilla.org/show_bug.cgi?id=1340484
    //
    // Clamping to 256 and rounding after would let 1.0 map to 256, and
    // `256.0_f32 as u8` is undefined behavior:
    //
    // https://github.com/rust-lang/rust/issues/10184
    return clamp_floor_256_f32(val * 255.0);
}

fn clamp_floor_256_f32(val: f32): u8 {
    return bun.intFromFloat(u8, @min(255.0, @max(0.0, @round(val))));
    //   val.round().max(0.).min(255.) as u8
}

/// A color in a LAB color space, including the `lab()`, `lch()`, `oklab()`, and `oklch()` functions.
pub union(enum) LABColor {
    /// A `lab()` color.
    lab: LAB,
    /// An `lch()` color.
    lch: LCH,
    /// An `oklab()` color.
    oklab: OKLAB,
    /// An `oklch()` color.
    oklch: OKLCH,

    static fn newLAB(l: f32, a: f32, b: f32, alpha: f32): LABColor {
        return LABColor{
            lab: LAB.new(l, a, b, alpha),
        };
    }

    static fn newOKLAB(l: f32, a: f32, b: f32, alpha: f32): LABColor {
        return LABColor{
            lab: OKLAB.new(l, a, b, alpha),
        };
    }

    static fn newLCH(l: f32, a: f32, b: f32, alpha: f32): LABColor {
        return LABColor{
            lab: LCH.new(l, a, b, alpha),
        };
    }

    static fn newOKLCH(l: f32, a: f32, b: f32, alpha: f32): LABColor {
        return LABColor{
            lab: LCH.new(l, a, b, alpha),
        };
    }

    fn hash(hasher: *std.hash.Wyhash) {
        return css.implementHash(@This(), unsafe { &_ }, hasher);
    }

    fn channelKinds(): [3]ChannelKind {
        return switch (_) {
            .lab => LAB.channel_kinds,
            .lch => LCH.channel_kinds,
            .oklab => OKLAB.channel_kinds,
            .oklch => OKLCH.channel_kinds,
        };
    }

    fn components(): [4]f32 {
        const t = switch (_) {
            .lab v => v.components(),
            .lch v => v.components(),
            .oklab v => v.components(),
            .oklch v => v.components(),
        };
        return .{ t[0], t[1], t[2], t[3] };
    }

    fn eql(other: *const LABColor): bool {
        if (@intFromEnum(_) != @intFromEnum(other.*)) return false;
        const a = _.components();
        const b = other.components();
        return channelEq(a[0], b[0]) && channelEq(a[1], b[1]) && channelEq(a[2], b[2]) && channelEq(a[3], b[3]);
    }
}

/// A color in a predefined color space, e.g. `display-p3`.
pub union(enum) PredefinedColor {
    /// A color in the `srgb` color space.
    srgb: SRGB,
    /// A color in the `srgb-linear` color space.
    srgb_linear: SRGBLinear,
    /// A color in the `display-p3` color space.
    display_p3: P3,
    /// A color in the `a98-rgb` color space.
    a98: A98,
    /// A color in the `prophoto-rgb` color space.
    prophoto: ProPhoto,
    /// A color in the `rec2020` color space.
    rec2020: Rec2020,
    /// A color in the `xyz-d50` color space.
    xyz_d50: XYZd50,
    /// A color in the `xyz-d65` color space.
    xyz_d65: XYZd65,

    fn hash(hasher: *std.hash.Wyhash) {
        return css.implementHash(@This(), unsafe { &_ }, hasher);
    }

    fn channelKinds(): [3]ChannelKind {
        return switch (_) {
            .srgb => SRGB.channel_kinds,
            .srgb_linear => SRGBLinear.channel_kinds,
            .display_p3 => P3.channel_kinds,
            .a98 => A98.channel_kinds,
            .prophoto => ProPhoto.channel_kinds,
            .rec2020 => Rec2020.channel_kinds,
            .xyz_d50 => XYZd50.channel_kinds,
            .xyz_d65 => XYZd65.channel_kinds,
        };
    }

    fn components(): [4]f32 {
        const t = switch (_) {
            .srgb v => v.components(),
            .srgb_linear v => v.components(),
            .display_p3 v => v.components(),
            .a98 v => v.components(),
            .prophoto v => v.components(),
            .rec2020 v => v.components(),
            .xyz_d50 v => v.components(),
            .xyz_d65 v => v.components(),
        };
        return .{ t[0], t[1], t[2], t[3] };
    }

    fn eql(other: *const PredefinedColor): bool {
        if (@intFromEnum(_) != @intFromEnum(other.*)) return false;
        const a = _.components();
        const b = other.components();
        return channelEq(a[0], b[0]) && channelEq(a[1], b[1]) && channelEq(a[2], b[2]) && channelEq(a[3], b[3]);
    }
}

/// A floating point representation of color types that
/// are usually stored as RGBA. These are used when there
/// are any `none` components, which are represented as NaN.
pub union(enum) FloatColor {
    /// An RGB color.
    rgb: SRGB,
    /// An HSL color.
    hsl: HSL,
    /// An HWB color.
    hwb: HWB,

    fn hash(hasher: *std.hash.Wyhash) {
        return css.implementHash(@This(), unsafe { &_ }, hasher);
    }

    fn channelKinds(): [3]ChannelKind {
        return switch (_) {
            .rgb => SRGB.channel_kinds,
            .hsl => HSL.channel_kinds,
            .hwb => HWB.channel_kinds,
        };
    }

    fn components(): [4]f32 {
        const t = switch (_) {
            .rgb v => v.components(),
            .hsl v => v.components(),
            .hwb v => v.components(),
        };
        return .{ t[0], t[1], t[2], t[3] };
    }

    fn eql(other: *const FloatColor): bool {
        if (@intFromEnum(_) != @intFromEnum(other.*)) return false;
        const a = _.components();
        const b = other.components();
        return channelEq(a[0], b[0]) && channelEq(a[1], b[1]) && channelEq(a[2], b[2]) && channelEq(a[3], b[3]);
    }
}

/// A CSS [system color](https://drafts.csswg.org/css-color/#css-system-colors) keyword.
/// *NOTE* these are intentionally in flat case
pub enum SystemColor {
    /// Background of accented user interface controls.
    accentcolor,
    /// Text of accented user interface controls.
    accentcolortext,
    /// Text in active links. For light backgrounds, traditionally red.
    activetext,
    /// The base border color for push buttons.
    buttonborder,
    /// The face background color for push buttons.
    buttonface,
    /// Text on push buttons.
    buttontext,
    /// Background of application content or documents.
    canvas,
    /// Text in application content or documents.
    canvastext,
    /// Background of input fields.
    field,
    /// Text in input fields.
    fieldtext,
    /// Disabled text. (Often, but not necessarily, gray.)
    graytext,
    /// Background of selected text, for example from ::selection.
    highlight,
    /// Text of selected text.
    highlighttext,
    /// Text in non-active, non-visited links. For light backgrounds, traditionally blue.
    linktext,
    /// Background of text that has been specially marked (such as by the HTML mark element).
    mark,
    /// Text that has been specially marked (such as by the HTML mark element).
    marktext,
    /// Background of selected items, for example a selected checkbox.
    selecteditem,
    /// Text of selected items.
    selecteditemtext,
    /// Text in visited links. For light backgrounds, traditionally purple.
    visitedtext,

    // Deprecated colors: https://drafts.csswg.org/css-color/#deprecated-system-colors

    /// Active window border. Same as ButtonBorder.
    activeborder,
    /// Active window caption. Same as Canvas.
    activecaption,
    /// Background color of multiple document interface. Same as Canvas.
    appworkspace,
    /// Desktop background. Same as Canvas.
    background,
    /// The color of the border facing the light source for 3-D elements that appear 3-D due to one layer of surrounding border. Same as ButtonFace.
    buttonhighlight,
    /// The color of the border away from the light source for 3-D elements that appear 3-D due to one layer of surrounding border. Same as ButtonFace.
    buttonshadow,
    /// Text in caption, size box, and scrollbar arrow box. Same as CanvasText.
    captiontext,
    /// Inactive window border. Same as ButtonBorder.
    inactiveborder,
    /// Inactive window caption. Same as Canvas.
    inactivecaption,
    /// Color of text in an inactive caption. Same as GrayText.
    inactivecaptiontext,
    /// Background color for tooltip controls. Same as Canvas.
    infobackground,
    /// Text color for tooltip controls. Same as CanvasText.
    infotext,
    /// Menu background. Same as Canvas.
    menu,
    /// Text in menus. Same as CanvasText.
    menutext,
    /// Scroll bar gray area. Same as Canvas.
    scrollbar,
    /// The color of the darker (generally outer) of the two borders away from the light source for 3-D elements that appear 3-D due to two concentric layers of surrounding border. Same as ButtonBorder.
    threeddarkshadow,
    /// The face background color for 3-D elements that appear 3-D due to two concentric layers of surrounding border. Same as ButtonFace.
    threedface,
    /// The color of the lighter (generally outer) of the two borders facing the light source for 3-D elements that appear 3-D due to two concentric layers of surrounding border. Same as ButtonBorder.
    threedhighlight,
    /// The color of the darker (generally inner) of the two borders facing the light source for 3-D elements that appear 3-D due to two concentric layers of surrounding border. Same as ButtonBorder.
    threedlightshadow,
    /// The color of the lighter (generally inner) of the two borders away from the light source for 3-D elements that appear 3-D due to two concentric layers of surrounding border. Same as ButtonBorder.
    threedshadow,
    /// Window background. Same as Canvas.
    window,
    /// Window frame. Same as ButtonBorder.
    windowframe,
    /// Text in windows. Same as CanvasText.
    windowtext,

    fn isCompatible(browsers: css.targets.Browsers): bool {
        return switch (_) {
            .accentcolor, .accentcolortext => css.Feature.isCompatible(.accent_system_color, browsers),
            else => true,
        };
    }

    fn asStr(): []const u8 {
        return css.enum_property_util.asStr(@This(), _);
    }

    static fn parse(input: *css.Parser): Result(@This()) {
        return css.enum_property_util.parse(@This(), input);
    }

    static fn toCss(c: *const SystemColor, dest: *Printer): PrintErr!void {
        return css.enum_property_util.toCss(@This(), c, dest);
    }
}

/// A color in the [CIE Lab](https://www.w3.org/TR/css-color-4/#cie-lab) color space.
pub struct LAB {
    /// The lightness component.
    l: f32,
    /// The a component.
    a: f32,
    /// The b component.
    b: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const types = colorspace_impl.types;
    pub const channels = colorspace_impl.channels;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = UnboundedColorGamut(@This());
    pub const clip = gamut_impl.clip;
    pub const inGamut = gamut_impl.inGamut;

    fn adjustPowerlessComponents(*_) { AdjustPowerlessLAB(LAB).adjustPowerlessComponents(_); }
    const interpolate_impl = DeriveInterpolate(@This(), "l", "a", "b");
    pub const fillMissingComponents = interpolate_impl.fillMissingComponents;
    pub const interpolate = interpolate_impl.interpolate;
    fn premultiply(*_) { RecangularPremultiply(LAB, "l", "a", "b").premultiply(_); }
    fn unpremultiply(*_, a: f32) { RecangularPremultiply(LAB, "l", "a", "b").unpremultiply(_, a); }

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .LAB).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(LAB, .LAB)(_, allocator); }

    pub const ChannelTypeMap = {
        l: ChannelType{ .percentage = true },
        a: ChannelType{ .number = true },
        b: ChannelType{ .number = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .lightness, .opponent_a, .opponent_b };

    fn adjustHue(_: *@This(), _: *@This(), _: HueInterpolationMethod)  {}
}

/// A color in the [`sRGB`](https://www.w3.org/TR/css-color-4/#predefined-sRGB) color space.
pub struct SRGB {
    /// The red component.
    r: f32,
    /// The green component.
    g: f32,
    /// The blue component.
    b: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const channels = colorspace_impl.channels;
    pub const types = colorspace_impl.types;
    pub const hasMissing = colorspace_impl.hasMissing;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = BoundedColorGamut(@This());
    pub const clip = gamut_impl.clip;
    pub const inGamut = gamut_impl.inGamut;

    const interpolate_impl = DeriveInterpolate(@This(), "r", "g", "b");
    pub const fillMissingComponents = interpolate_impl.fillMissingComponents;
    pub const interpolate = interpolate_impl.interpolate;
    fn premultiply(*_) { RecangularPremultiply(SRGB, "r", "g", "b").premultiply(_); }
    fn unpremultiply(*_, a: f32) { RecangularPremultiply(SRGB, "r", "g", "b").unpremultiply(_, a); }

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .SRGB).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(SRGB, .SRGB)(_, allocator); }

    pub const ChannelTypeMap = {
        r: ChannelType{ .percentage = true },
        g: ChannelType{ .percentage = true },
        b: ChannelType{ .percentage = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .red, .green, .blue };

    fn isNearlyInGamut(): bool {
        return isNearlyUnit(_.r) && isNearlyUnit(_.g) && isNearlyUnit(_.b);
    }

    fn adjustPowerlessComponents(_: *@This())  {}
    fn adjustHue(_: *@This(), _: *@This(), _: HueInterpolationMethod)  {}

    static fn intoRGBA(_rgb: *const SRGB): RGBA {
        const rgb = _rgb.resolve();
        return RGBA.fromFloats(
            rgb.r,
            rgb.g,
            rgb.b,
            rgb.alpha,
        );
    }
}

/// A color in the [`hsl`](https://www.w3.org/TR/css-color-4/#the-hsl-notation) color space.
pub struct HSL {
    /// The hue component.
    h: f32,
    /// The saturation component.
    s: f32,
    /// The lightness component.
    l: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const channels = colorspace_impl.channels;
    pub const types = colorspace_impl.types;
    pub const hasMissing = colorspace_impl.hasMissing;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = HslHwbColorGamut(@This(), "s", "l");
    pub const clip = gamut_impl.clip;
    pub const inGamut = gamut_impl.inGamut;

    fn premultiply(*_) { PolarPremultiply(HSL, "s", "l").premultiply(_); }
    fn unpremultiply(*_, a: f32) { PolarPremultiply(HSL, "s", "l").unpremultiply(_, a); }
    const interpolate_impl = DeriveInterpolate(@This(), "h", "s", "l");
    pub const fillMissingComponents = interpolate_impl.fillMissingComponents;
    pub const interpolate = interpolate_impl.interpolate;

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .HSL).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(HSL, .HSL)(_, allocator); }

    pub const ChannelTypeMap = {
        h: ChannelType{ .angle = true },
        s: ChannelType{ .percentage = true },
        l: ChannelType{ .percentage = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .hue, .colorfulness, .lightness };

    fn adjustPowerlessComponents(*_) {
        // If the saturation of an HSL color is 0%, then the hue component is powerless.
        // If the lightness of an HSL color is 0% or 100%, both the saturation and hue components are powerless.
        if (@abs(_.s) < std.math.floatEps(f32)) {
            _.h = std.math.nan(f32);
        }

        if (@abs(_.l) < std.math.floatEps(f32) || @abs(_.l - 1.0) < std.math.floatEps(f32)) {
            _.h = std.math.nan(f32);
            _.s = std.math.nan(f32);
        }
    }

    fn adjustHue(*_, other: *HSL, method: HueInterpolationMethod) {
        let m = method;
        * = m.interpolate(&_.h, &other.h);
    }
}

/// A color in the [`hwb`](https://www.w3.org/TR/css-color-4/#the-hwb-notation) color space.
pub struct HWB {
    /// The hue component.
    h: f32,
    /// The whiteness component.
    w: f32,
    /// The blackness component.
    b: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const channels = colorspace_impl.channels;
    pub const types = colorspace_impl.types;
    pub const hasMissing = colorspace_impl.hasMissing;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = HslHwbColorGamut(@This(), "w", "b");
    pub const inGamut = gamut_impl.inGamut;
    pub const clip = gamut_impl.clip;

    fn premultiply(*_) { PolarPremultiply(HWB, "w", "b").premultiply(_); }
    fn unpremultiply(*_, a: f32) { PolarPremultiply(HWB, "w", "b").unpremultiply(_, a); }
    const interpolate_impl = DeriveInterpolate(@This(), "h", "w", "b");
    pub const fillMissingComponents = interpolate_impl.fillMissingComponents;
    pub const interpolate = interpolate_impl.interpolate;

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .HWB).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(HWB, .HWB)(_, allocator); }

    pub const ChannelTypeMap = {
        h: ChannelType{ .angle = true },
        w: ChannelType{ .percentage = true },
        b: ChannelType{ .percentage = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .hue, .whiteness, .blackness };

    fn adjustPowerlessComponents(*_) {
        // If white+black is equal to 100% (after normalization), it defines an achromatic color,
        // i.e. some shade of gray, without any hint of the chosen hue. In this case, the hue component is powerless.
        if (@abs(_.w + _.b - 1.0) < std.math.floatEps(f32)) {
            _.h = std.math.nan(f32);
        }
    }

    fn adjustHue(*_, other: *HWB, method: HueInterpolationMethod) {
        let m = method;
        * = m.interpolate(&_.h, &other.h);
    }
}

/// A color in the [`sRGB-linear`](https://www.w3.org/TR/css-color-4/#predefined-sRGB-linear) color space.
pub struct SRGBLinear {
    /// The red component.
    r: f32,
    /// The green component.
    g: f32,
    /// The blue component.
    b: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const channels = colorspace_impl.channels;
    pub const types = colorspace_impl.types;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = BoundedColorGamut(@This());
    pub const clip = gamut_impl.clip;
    pub const inGamut = gamut_impl.inGamut;

    const interpolate_impl = DeriveInterpolate(@This(), "r", "g", "b");
    pub const fillMissingComponents = interpolate_impl.fillMissingComponents;
    pub const interpolate = interpolate_impl.interpolate;
    fn premultiply(*_) { RecangularPremultiply(SRGBLinear, "r", "g", "b").premultiply(_); }
    fn unpremultiply(*_, a: f32) { RecangularPremultiply(SRGBLinear, "r", "g", "b").unpremultiply(_, a); }

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .SRGBLinear).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(SRGBLinear, .SRGBLinear)(_, allocator); }

    pub const ChannelTypeMap = {
        r: ChannelType{ .percentage = true },
        g: ChannelType{ .percentage = true },
        b: ChannelType{ .percentage = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .red, .green, .blue };

    fn adjustPowerlessComponents(_: *@This())  {}
    fn adjustHue(_: *@This(), _: *@This(), _: HueInterpolationMethod)  {}
}

/// A color in the [`display-p3`](https://www.w3.org/TR/css-color-4/#predefined-display-p3) color space.
pub struct P3 {
    /// The red component.
    r: f32,
    /// The green component.
    g: f32,
    /// The blue component.
    b: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const channels = colorspace_impl.channels;
    pub const types = colorspace_impl.types;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = BoundedColorGamut(@This());
    pub const clip = gamut_impl.clip;
    pub const inGamut = gamut_impl.inGamut;

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .P3).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(P3, .P3)(_, allocator); }

    pub const ChannelTypeMap = {
        r: ChannelType{ .percentage = true },
        g: ChannelType{ .percentage = true },
        b: ChannelType{ .percentage = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .red, .green, .blue };
}

/// A color in the [`a98-rgb`](https://www.w3.org/TR/css-color-4/#predefined-a98-rgb) color space.
pub struct A98 {
    /// The red component.
    r: f32,
    /// The green component.
    g: f32,
    /// The blue component.
    b: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const channels = colorspace_impl.channels;
    pub const types = colorspace_impl.types;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = BoundedColorGamut(@This());
    pub const clip = gamut_impl.clip;
    pub const inGamut = gamut_impl.inGamut;

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .A98).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(A98, .A98)(_, allocator); }

    pub const ChannelTypeMap = {
        r: ChannelType{ .percentage = true },
        g: ChannelType{ .percentage = true },
        b: ChannelType{ .percentage = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .red, .green, .blue };
}

/// A color in the [`prophoto-rgb`](https://www.w3.org/TR/css-color-4/#predefined-prophoto-rgb) color space.
pub struct ProPhoto {
    /// The red component.
    r: f32,
    /// The green component.
    g: f32,
    /// The blue component.
    b: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const channels = colorspace_impl.channels;
    pub const types = colorspace_impl.types;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = BoundedColorGamut(@This());
    pub const clip = gamut_impl.clip;
    pub const inGamut = gamut_impl.inGamut;

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .ProPhoto).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(ProPhoto, .ProPhoto)(_, allocator); }

    pub const ChannelTypeMap = {
        r: ChannelType{ .percentage = true },
        g: ChannelType{ .percentage = true },
        b: ChannelType{ .percentage = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .red, .green, .blue };
}

/// A color in the [`rec2020`](https://www.w3.org/TR/css-color-4/#predefined-rec2020) color space.
pub struct Rec2020 {
    /// The red component.
    r: f32,
    /// The green component.
    g: f32,
    /// The blue component.
    b: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const channels = colorspace_impl.channels;
    pub const types = colorspace_impl.types;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = BoundedColorGamut(@This());
    pub const clip = gamut_impl.clip;
    pub const inGamut = gamut_impl.inGamut;

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .Rec2020).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(Rec2020, .Rec2020)(_, allocator); }

    pub const ChannelTypeMap = {
        r: ChannelType{ .percentage = true },
        g: ChannelType{ .percentage = true },
        b: ChannelType{ .percentage = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .red, .green, .blue };
}

/// A color in the [`xyz-d50`](https://www.w3.org/TR/css-color-4/#predefined-xyz) color space.
pub struct XYZd50 {
    /// The x component.
    x: f32,
    /// The y component.
    y: f32,
    /// The z component.
    z: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const channels = colorspace_impl.channels;
    pub const types = colorspace_impl.types;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = UnboundedColorGamut(@This());
    pub const clip = gamut_impl.clip;
    pub const inGamut = gamut_impl.inGamut;

    const interpolate_impl = DeriveInterpolate(@This(), "x", "y", "z");
    pub const fillMissingComponents = interpolate_impl.fillMissingComponents;
    pub const interpolate = interpolate_impl.interpolate;
    const recangular_impl = RecangularPremultiply(@This(), "x", "y", "z");
    pub const premultiply = recangular_impl.premultiply;
    pub const unpremultiply = recangular_impl.unpremultiply;

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .XYZd50).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(XYZd50, .XYZd50)(_, allocator); }

    pub const ChannelTypeMap = {
        x: ChannelType{ .percentage = true },
        y: ChannelType{ .percentage = true },
        z: ChannelType{ .percentage = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .red, .green, .blue };

    fn adjustPowerlessComponents(_: *@This())  {}
    fn adjustHue(_: *@This(), _: *@This(), _: HueInterpolationMethod)  {}
}

/// A color in the [`xyz-d65`](https://www.w3.org/TR/css-color-4/#predefined-xyz) color space.
pub struct XYZd65 {
    /// The x component.
    x: f32,
    /// The y component.
    y: f32,
    /// The z component.
    z: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const channels = colorspace_impl.channels;
    pub const types = colorspace_impl.types;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = UnboundedColorGamut(@This());
    pub const clip = gamut_impl.clip;
    pub const inGamut = gamut_impl.inGamut;

    const interpolate_impl = DeriveInterpolate(@This(), "x", "y", "z");
    pub const fillMissingComponents = interpolate_impl.fillMissingComponents;
    pub const interpolate = interpolate_impl.interpolate;
    fn premultiply(*_) { RecangularPremultiply(XYZd65, "x", "y", "z").premultiply(_); }
    fn unpremultiply(*_, a: f32) { RecangularPremultiply(XYZd65, "x", "y", "z").unpremultiply(_, a); }

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .XYZd65).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(XYZd65, .XYZd65)(_, allocator); }

    pub const ChannelTypeMap = {
        x: ChannelType{ .percentage = true },
        y: ChannelType{ .percentage = true },
        z: ChannelType{ .percentage = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .red, .green, .blue };

    fn adjustPowerlessComponents(_: *@This())  {}
    fn adjustHue(_: *@This(), _: *@This(), _: HueInterpolationMethod)  {}
}

/// A color in the [CIE LCH](https://www.w3.org/TR/css-color-4/#cie-lab) color space.
pub struct LCH {
    /// The lightness component.
    l: f32,
    /// The chroma component.
    c: f32,
    /// The hue component.
    h: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const channels = colorspace_impl.channels;
    pub const types = colorspace_impl.types;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = UnboundedColorGamut(@This());
    pub const clip = gamut_impl.clip;
    pub const inGamut = gamut_impl.inGamut;

    fn adjustPowerlessComponents(*_) { AdjustPowerlessLCH(LCH).adjustPowerlessComponents(_); }
    fn adjustHue(*_, other: *LCH, method: HueInterpolationMethod) { AdjustPowerlessLCH(LCH).adjustHue(_, other, method); }
    const interpolate_impl = DeriveInterpolate(@This(), "l", "c", "h");
    pub const fillMissingComponents = interpolate_impl.fillMissingComponents;
    pub const interpolate = interpolate_impl.interpolate;
    fn premultiply(*_) { PolarPremultiply(LCH, "l", "c").premultiply(_); }
    fn unpremultiply(*_, a: f32) { PolarPremultiply(LCH, "l", "c").unpremultiply(_, a); }

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .LCH).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(LCH, .LCH)(_, allocator); }

    pub const ChannelTypeMap = {
        l: ChannelType{ .percentage = true },
        c: ChannelType{ .number = true },
        h: ChannelType{ .angle = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .lightness, .colorfulness, .hue };
}

/// A color in the [OKLab](https://www.w3.org/TR/css-color-4/#ok-lab) color space.
pub struct OKLAB {
    /// The lightness component.
    l: f32,
    /// The a component.
    a: f32,
    /// The b component.
    b: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const channels = colorspace_impl.channels;
    pub const types = colorspace_impl.types;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = UnboundedColorGamut(@This());
    pub const clip = gamut_impl.clip;
    pub const inGamut = gamut_impl.inGamut;

    fn adjustPowerlessComponents(*_) { AdjustPowerlessLAB(OKLAB).adjustPowerlessComponents(_); }
    const interpolate_impl = DeriveInterpolate(@This(), "l", "a", "b");
    pub const fillMissingComponents = interpolate_impl.fillMissingComponents;
    pub const interpolate = interpolate_impl.interpolate;
    fn premultiply(*_) { RecangularPremultiply(OKLAB, "l", "a", "b").premultiply(_); }
    fn unpremultiply(*_, a: f32) { RecangularPremultiply(OKLAB, "l", "a", "b").unpremultiply(_, a); }

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .OKLAB).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(OKLAB, .OKLAB)(_, allocator); }

    pub const ChannelTypeMap = {
        l: ChannelType{ .percentage = true },
        a: ChannelType{ .number = true },
        b: ChannelType{ .number = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .lightness, .opponent_a, .opponent_b };

    fn adjustHue(_: *@This(), _: *@This(), _: HueInterpolationMethod)  {}
}

/// A color in the [OKLCH](https://www.w3.org/TR/css-color-4/#ok-lab) color space.
pub struct OKLCH {
    /// The lightness component.
    l: f32,
    /// The chroma component.
    c: f32,
    /// The hue component.
    h: f32,
    /// The alpha component.
    alpha: f32,

    const colorspace_impl = DefineColorspace(@This(), ChannelTypeMap);
    pub const components = colorspace_impl.components;
    pub const channels = colorspace_impl.channels;
    pub const types = colorspace_impl.types;
    pub const resolveMissing = colorspace_impl.resolveMissing;
    pub const resolve = colorspace_impl.resolve;
    const conversions_impl = ColorspaceConversions(@This());
    pub const fromLABColor = conversions_impl.fromLABColor;
    pub const fromPredefinedColor = conversions_impl.fromPredefinedColor;
    pub const fromFloatColor = conversions_impl.fromFloatColor;
    pub const tryFromCssColor = conversions_impl.tryFromCssColor;
    pub const hash = conversions_impl.hash;
    const gamut_impl = UnboundedColorGamut(@This());
    pub const clip = gamut_impl.clip;
    pub const inGamut = gamut_impl.inGamut;

    fn adjustPowerlessComponents(*_) { AdjustPowerlessLCH(OKLCH).adjustPowerlessComponents(_); }
    fn adjustHue(*_, other: *OKLCH, method: HueInterpolationMethod) { AdjustPowerlessLCH(OKLCH).adjustHue(_, other, method); }
    const interpolate_impl = DeriveInterpolate(@This(), "l", "c", "h");
    pub const fillMissingComponents = interpolate_impl.fillMissingComponents;
    pub const interpolate = interpolate_impl.interpolate;

    fn premultiply(*_) { PolarPremultiply(OKLCH, "l", "c").premultiply(_); }
    fn unpremultiply(*_, a: f32) { PolarPremultiply(OKLCH, "l", "c").unpremultiply(_, a); }

    /// Convert this color into another color format.
    pub const into = ColorIntoMixin(@This(), .OKLCH).into;
    fn intoCssColor(allocator: Allocator): CssColor { return ImplementIntoCssColor(OKLCH, .OKLCH)(_, allocator); }

    pub const ChannelTypeMap = {
        l: ChannelType{ .percentage = true },
        c: ChannelType{ .number = true },
        h: ChannelType{ .angle = true },
    };
    pub const channel_kinds: [3]ChannelKind = .{ .lightness, .colorfulness, .hue };
}

pub struct ComponentParser {
    allow_none: bool,
    @"from": RelativeComponentParser?,

    static fn new(allow_none: bool): ComponentParser {
        return ComponentParser{
            allow_none: allow_none,
            @"from": null,
        };
    }

    /// `func` must be a function like:
    /// fn (*css.Parser, *ComponentParser, ...args)
    fn parseRelative(
        *_,
        input: *css.Parser,
        comptime T: type,
        comptime C: type,
        comptime func: auto,
        args_: auto,
    ): Result(C) {
        if (input.tryParse(css.Parser.expectIdentMatching, .{"from"}).isOk()) {
            const from_val = switch (CssColor.parse(input)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            return _.parseFrom(from_val, input, T, C, func, args_);
        }

        const args = bun.@"meta".ConcatArgs2(func, input, _, args_);
        return @call(.auto, func, args);
    }

    fn parseFrom(
        *_,
        from_val: CssColor,
        input: *css.Parser,
        comptime T: type,
        comptime C: type,
        comptime func: auto,
        args_: auto,
    ): Result(C) {
        if (from_val == .light_dark) {
            const state = input.state();
            const light = switch (_.parseFrom(unsafe { from_val.light_dark.light.* }, input, T, C, func, args_)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            input.reset(&state);
            const dark = switch (_.parseFrom(unsafe { from_val.light_dark.dark.* }, input, T, C, func, args_)) {
                .result => |vv| vv,
                .err => |e| return { err: e },
            };
            return { result: C.lightDarkOwned(input.allocator(), light, dark) };
        }

        const opt_from = from_val.toSpace(T, shouldClipColors(input));
        if (opt_from == null) return { err: input.newCustomError(css.ParserError.invalid_value) };
        const new_from = opt_from.?.resolveMissing();

        _.@"from" = RelativeComponentParser.new(&new_from);

        const args = bun.@"meta".ConcatArgs2(func, input, _, args_);
        return @call(.auto, func, args);
    }

    /// Clamps a channel of `rgb()`, `hsl()` or `hwb()`. A relative color out of range does not
    /// parse: no browser clamps it.
    fn clampUnit(input: *const css.Parser, value: f32): Result(f32) {
        if (_.@"from" != null && !shouldClipColors(input) && !isNearlyUnit(value)) {
            return { err: input.newCustomError(css.ParserError.invalid_value) };
        }
        return { result: bun.clamp(value, 0.0, 1.0) };
    }

    fn parseNone(input: *css.Parser): bool {
        return _.allow_none && input.tryParse(css.Parser.expectIdentMatching, .{"none"}).isOk();
    }

    fn parseNumberOrPercentage(input: *css.Parser): Result(NumberOrPercentage) {
        if (_.@"from" != null) {
            if (res := input.tryParse(RelativeComponentParser.parseNumberOrPercentage, .{&_.@"from".?}).asValue()) {
                return { result: res };
            }
        }

        if (value := input.tryParse(CSSNumberFns.parse, {}).asValue()) {
            return { result: NumberOrPercentage{ .number = { value: nanAsZero(value) } } };
        } else if (value := input.tryParse(Percentage.parse, {}).asValue()) {
            return {
                result: NumberOrPercentage{
                    percentage: { unit_value: nanAsZero(value.v) },
                },
            };
        } else if (_.parseNone(input)) {
            return { result: NumberOrPercentage{
                number: {
                    value: std.math.nan(f32),
                },
            } };
        } else {
            return { err: input.newCustomError(css.ParserError.invalid_value) };
        }
    }

    fn parseAngleOrNumber(input: *css.Parser): Result(css.color.AngleOrNumber) {
        if (_.@"from" != null) {
            if (res := input.tryParse(RelativeComponentParser.parseAngleOrNumber, .{&_.@"from".?}).asValue()) {
                return { result: res };
            }
        }

        if (angle := input.tryParse(Angle.parse, {}).asValue()) {
            return {
                result: {
                    angle: {
                        degrees: angle.toDegrees(),
                    },
                },
            };
        } else if (value := input.tryParse(CSSNumberFns.parse, {}).asValue()) {
            return {
                result: {
                    number: {
                        value: value,
                    },
                },
            };
        } else {
            return { err: input.newCustomError(css.ParserError.invalid_value) };
        }
    }

    fn parsePercentage(input: *css.Parser): Result(f32) {
        if (val := input.tryParse(Percentage.parse, {}).asValue()) {
            return { result: nanAsZero(val.v) };
        } else if (_.parseNone(input)) {
            return { result: std.math.nan(f32) };
        } else {
            return { err: input.newCustomError(css.ParserError.invalid_value) };
        }
    }

    fn parseNumber(input: *css.Parser): Result(f32) {
        if (val := input.tryParse(CSSNumberFns.parse, {}).asValue()) {
            return { result: nanAsZero(val) };
        } else if (_.parseNone(input)) {
            return { result: std.math.nan(f32) };
        } else {
            return { err: input.newCustomError(css.ParserError.invalid_value) };
        }
    }
}

pub struct NumberOrPercentageNumber {
    /// The numeric value parsed, as a float.
    value: f32,
}

pub struct NumberOrPercentagePercentage {
    /// The value as a float, divided by 100 so that the nominal range is
    /// 0.0 to 1.0.
    unit_value: f32,
}

/// Either a number or a percentage.
pub union(enum) NumberOrPercentage {
    /// `<number>`.
    number: NumberOrPercentageNumber,
    /// `<percentage>`
    percentage: NumberOrPercentagePercentage,

    /// Return the value as a percentage.
    fn unitValue(): f32 {
        return _.unitValueWithBasis(1.0);
    }

    /// The value as a fraction of `basis`, the number that `100%` stands for.
    fn unitValueWithBasis(basis: f32): f32 {
        return switch (_) {
            .number v => v.value / basis,
            .percentage v => v.unit_value,
        };
    }

    /// Return the value as a number with a percentage adjusted to the
    /// `percentage_basis`.
    fn value(percentage_basis: f32): f32 {
        return _.numberWithBasis(percentage_basis);
    }

    /// The value as a number, where `100%` stands for `basis`.
    fn numberWithBasis(basis: f32): f32 {
        return switch (_) {
            .number v => v.value,
            .percentage v => v.unit_value * basis,
        };
    }
}

struct RelAngleClosure {
    angle: Angle,
    parser: *const RelativeComponentParser,
    static fn tryParseFn(i: *css.Parser, t: *RelAngleClosure): Result(Angle) {
        if (val := Calc(Angle).parseWith(i, t, RelAngleClosure.calcParseIdentFn).asValue()) {
            if (val == .value) {
                return { result: val.value.* };
            }
        }
        return { err: i.newCustomError(css.ParserError.invalid_value) };
    }

    static fn calcParseIdentFn(t: *RelAngleClosure, ident: []const u8): Calc(Angle)? {
        if (pair := t.parser.getIdentWithScale(ident, ChannelType{ angle: true, number: true })) {
            t.angle = { deg: pair[0] };
            const CalcAngle = Calc(Angle);
            return CalcAngle{
                value: &t.angle,
            };
        } else return null;
    }
}

struct RelNumOrPercClosure {
    parser: *const RelativeComponentParser,
    percentage: Percentage = .{ .v = 0 },

    static fn parsefn(i: *css.Parser, c: *RelNumOrPercClosure): Result(Percentage) {
        if (calc_value := Calc(Percentage).parseWith(i, c, RelNumOrPercClosure.calcparseident).asValue()) {
            if (calc_value == .value) return { result: calc_value.value.* };
        }
        return { err: i.newCustomError(css.ParserError.invalid_value) };
    }

    static fn calcparseident(c: *RelNumOrPercClosure, ident: []const u8): Calc(Percentage)? {
        if (pair := c.parser.getIdentWithScale(ident, ChannelType{ percentage: true })) {
            c.percentage = { v: pair[0] };
            return {
                value: &c.percentage,
            };
        } else return null;
    }
}

struct RelPercClosure {
    parser: *const RelativeComponentParser,
    temp: Percentage = .{ .v = 0 },
}

struct RelCalcClosure {
    p: *const RelativeComponentParser,
    allowed_types: ChannelType,

    static fn parseIdentFn(c: *RelCalcClosure, ident: []const u8): Calc(f32)? {
        if (v := c.p.getNumber(ident, c.allowed_types)) {
            return { number: v };
        } else return null;
    }
}

struct ParsePredefinedClosure {
    p: *ComponentParser,
}

enum PredefinedColorVariants {
    srgb,
    @"srgb-linear",
    @"display-p3",
    @"a98-rgb",
    @"prophoto-rgb",
    rec2020,
    @"xyz-d50",
    @"xyz-d65",
    xyz,
}

struct RelativeComponentParser {
    names: [ []const u8, []const u8, []const u8 ],
    components: [4]f32,
    types: [ ChannelType, ChannelType, ChannelType ],
    /// A keyword is the number `component * scale`: `r` runs to 255, the `l` of `lab()` to 100.
    scale: [3]f32,

    static fn new(color: auto): RelativeComponentParser {
        const c = color.components();
        return RelativeComponentParser{
            names: color.channels(),
            components: [ c[0], c[1], c[2], c[3] ],
            types: color.types(),
            scale: [ 1.0, 1.0, 1.0 ],
        };
    }

    static fn parseAngleOrNumber(input: *css.Parser, parser: *const RelativeComponentParser): Result(css.color.AngleOrNumber) {
        if (value := input.tryParse(
            RelativeComponentParser.parseIdent,
            {
                parser,
                ChannelType{ angle: true, number: true },
            },
        ).asValue()) {
            return { result: {
                number: {
                    value: value,
                },
            } };
        }

        if (value := input.tryParse(
            RelativeComponentParser.parseCalc,
            {
                parser,
                ChannelType{ angle: true, number: true },
            },
        ).asValue()) {
            return { result: {
                number: {
                    value: value,
                },
            } };
        }

        let closure = RelAngleClosure{
            angle: undefined,
            parser: parser,
        };
        if (value := input.tryParse(RelAngleClosure.tryParseFn, {&closure}).asValue()) {
            return { result: {
                angle: {
                    degrees: value.toDegrees(),
                },
            } };
        }

        return { err: input.newErrorForNextToken() };
    }

    static fn parseNumberOrPercentage(input: *css.Parser, parser: *const RelativeComponentParser): Result(NumberOrPercentage) {
        if (value := input.tryParse(RelativeComponentParser.parseIdent, { parser, ChannelType{ percentage: true, number: true } }).asValue()) {
            return { result: NumberOrPercentage{ number: { value: value } } };
        }

        if (value := input.tryParse(RelativeComponentParser.parseCalc, { parser, ChannelType{ percentage: true, number: true } }).asValue()) {
            return { result: NumberOrPercentage{
                number: {
                    value: nanAsZero(value),
                },
            } };
        }

        // A keyword as a percentage, `calc(l + 15%)`, which browsers reject.
        {
            let closure = RelNumOrPercClosure{
                parser: parser,
            };
            if (value := input.tryParse(RelNumOrPercClosure.parsefn, {
                &closure,
            }).asValue()) {
                return { result: NumberOrPercentage{
                    percentage: {
                        unit_value: nanAsZero(value.v),
                    },
                } };
            }
        }

        return { err: input.newErrorForNextToken() };
    }

    static fn parsePercentage(
        input: *css.Parser,
        parser: *const RelativeComponentParser,
    ): Result(f32) {
        if (value := input.tryParse(RelativeComponentParser.parseIdent, { parser, ChannelType{ percentage: true } }).asValue()) {
            return { result: value };
        }

        let _closure = RelPercClosure{ parser: parser };
        if (value := input.tryParse(struct {
            static fn parseFn(i: *css.Parser, closure: *RelPercClosure): Result(Percentage) {
                const calc_value = switch (Calc(Percentage).parseWith(i, closure, parseIdentFn)) {
                    .result => |v| v,
                    .err => return { err: i.newCustomError(css.ParserError.invalid_value) },
                };
                if (calc_value == .value) return { result: calc_value.value.* };
                return { err: i.newCustomError(css.ParserError.invalid_value) };
            }

            static fn parseIdentFn(closure: *RelPercClosure, ident: []const u8): Calc(Percentage)? {
                if (v := closure.parser.getIdent(ident, ChannelType{ percentage: true })) {
                    closure.temp = { v: v };
                    const CalcPerc = Calc(Percentage);
                    return CalcPerc{ value: &closure.temp };
                } else return null;
            }
        }.parseFn, {&_closure}).asValue()) {
            return { result: value.v };
        }

        return { err: input.newErrorForNextToken() };
    }

    static fn parseNumber(
        input: *css.Parser,
        parser: *const RelativeComponentParser,
    ): Result(f32) {
        if (value := input.tryParse(
            RelativeComponentParser.parseIdent,
            { parser, ChannelType{ number: true } },
        ).asValue()) {
            return { result: value };
        }

        if (value := input.tryParse(
            RelativeComponentParser.parseCalc,
            { parser, ChannelType{ number: true } },
        ).asValue()) {
            return { result: value };
        }

        return { err: input.newErrorForNextToken() };
    }

    static fn parseIdent(
        input: *css.Parser,
        parser: *const RelativeComponentParser,
        allowed_types: ChannelType,
    ): Result(f32) {
        const ident_str = switch (input.expectIdent()) {
            .result => |v| v,
            .err => |e| return { err: e },
        };
        if (v := parser.getNumber(ident_str, allowed_types)) {
            return { result: v };
        } else return { err: input.newErrorForNextToken() };
    }

    static fn parseCalc(
        input: *css.Parser,
        parser: *const RelativeComponentParser,
        allowed_types: ChannelType,
    ): Result(f32) {
        let closure = RelCalcClosure{
            p: parser,
            allowed_types: allowed_types,
        };
        if (calc_val := Calc(f32).parseWith(input, &closure, RelCalcClosure.parseIdentFn).asValue()) {
            // PERF: I don't like this redundant allocation
            if (calc_val == .value) return { result: calc_val.value.* };
            if (calc_val == .number) return { result: calc_val.number };
        }
        return { err: input.newCustomError(css.ParserError.invalid_value) };
    }

    fn getNumber(
        ident: []const u8,
        allowed_types: ChannelType,
    ): f32? {
        if (pair := _.getIdentWithScale(ident, allowed_types)) {
            return pair[0] * pair[1];
        }
        return null;
    }

    fn getIdent(
        ident: []const u8,
        allowed_types: ChannelType,
    ): f32? {
        if (pair := _.getIdentWithScale(ident, allowed_types)) {
            return pair[0];
        }
        return null;
    }

    /// The component that the keyword names, and its scale.
    fn getIdentWithScale(
        ident: []const u8,
        allowed_types: ChannelType,
    ): ([2]f32)? {
        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, _.names[0]) &&
            bits.intersects(ChannelType, allowed_types, _.types[0]))
        {
            return .{ _.components[0], _.scale[0] };
        }

        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, _.names[1]) &&
            bits.intersects(ChannelType, allowed_types, _.types[1]))
        {
            return .{ _.components[1], _.scale[1] };
        }

        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, _.names[2]) &&
            bits.intersects(ChannelType, allowed_types, _.types[2]))
        {
            return .{ _.components[2], _.scale[2] };
        }

        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "alpha") && allowed_types.percentage) {
            return .{ _.components[3], 1.0 };
        }

        return null;
    }
}

/// A channel type for a color space.
/// TODO(zack): why tf is this bitflags?
@packed(u8)
pub struct ChannelType {
    /// Channel represents a percentage.
    percentage: bool = false,
    /// Channel represents an angle.
    angle: bool = false,
    /// Channel represents a number.
    number: bool = false,
    __unused: u5 = 0,
}

pub fn parsePredefined(input: *css.Parser, parser: *ComponentParser): Result(CssColor) {
    let closure = ParsePredefinedClosure{
        p: parser,
    };
    const res = switch (input.parseNestedBlock(CssColor, &closure, struct {
        // https://www.w3.org/TR/css-color-4/#color-function
        pub static fn parseFn(c: *ParsePredefinedClosure, i: *css.Parser): Result(CssColor) {
            const @"from": CssColor? = if (i.tryParse(css.Parser.expectIdentMatching, .{"from"}).isOk())
                switch (CssColor.parse(i)) {
                    .result => |vv| vv,
                    .err => |e| return { err: e },
                }
            else
                null;

            const colorspace = switch (i.expectIdent()) {
                .result => |v| v,
                .err => |e| return { err: e },
            };

            if (f := @"from") {
                if (f == .light_dark) {
                    const state = i.state();
                    const light = switch (parsePredefinedRelative(i, c.p, colorspace, f.light_dark.light)) {
                        .result => |vv| vv,
                        .err => |e| return { err: e },
                    };
                    i.reset(&state);
                    const dark = switch (parsePredefinedRelative(i, c.p, colorspace, f.light_dark.dark)) {
                        .result => |vv| vv,
                        .err => |e| return { err: e },
                    };
                    return { result: CssColor{
                        light_dark: {
                            light: bun.create(
                                i.allocator(),
                                CssColor,
                                light,
                            ),
                            dark: bun.create(
                                i.allocator(),
                                CssColor,
                                dark,
                            ),
                        },
                    } };
                }
            }

            if (@"from" != null) {
                return parsePredefinedRelative(i, c.p, colorspace, &@"from".?);
            }
            return parsePredefinedRelative(i, c.p, colorspace, null);
        }
    }.parseFn)) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };

    return { result: res };
}

pub fn parsePredefinedRelative(
    input: *css.Parser,
    parser: *ComponentParser,
    colorspace: []const u8,
    _from: (*const CssColor)?,
): Result(CssColor) {
    const location = input.currentSourceLocation();
    if (from_val := _from) {
        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("srgb", colorspace)) {
            if (v := SRGB.tryFromCssColor(from_val)) {
                parser.@"from" = RelativeComponentParser.new(v.resolveMissing());
            } else return { err: input.newCustomError(css.ParserError.invalid_value) };
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("srgb-linear", colorspace)) {
            if (v := SRGBLinear.tryFromCssColor(from_val)) {
                parser.@"from" = RelativeComponentParser.new(v.resolveMissing());
            } else return { err: input.newCustomError(css.ParserError.invalid_value) };
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("display-p3", colorspace)) {
            if (v := P3.tryFromCssColor(from_val)) {
                parser.@"from" = RelativeComponentParser.new(v.resolveMissing());
            } else return { err: input.newCustomError(css.ParserError.invalid_value) };
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("a98-rgb", colorspace)) {
            if (v := A98.tryFromCssColor(from_val)) {
                parser.@"from" = RelativeComponentParser.new(v.resolveMissing());
            } else return { err: input.newCustomError(css.ParserError.invalid_value) };
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("prophoto-rgb", colorspace)) {
            if (v := ProPhoto.tryFromCssColor(from_val)) {
                parser.@"from" = RelativeComponentParser.new(v.resolveMissing());
            } else return { err: input.newCustomError(css.ParserError.invalid_value) };
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("rec2020", colorspace)) {
            if (v := Rec2020.tryFromCssColor(from_val)) {
                parser.@"from" = RelativeComponentParser.new(v.resolveMissing());
            } else return { err: input.newCustomError(css.ParserError.invalid_value) };
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("xyz-d50", colorspace)) {
            if (v := XYZd50.tryFromCssColor(from_val)) {
                parser.@"from" = RelativeComponentParser.new(v.resolveMissing());
            } else return { err: input.newCustomError(css.ParserError.invalid_value) };
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("xyz", colorspace) ||
            bun.strings.eqlCaseInsensitiveASCIIICheckLength("xyz-d65", colorspace))
        {
            if (v := XYZd65.tryFromCssColor(from_val)) {
                parser.@"from" = RelativeComponentParser.new(v.resolveMissing());
            } else return { err: input.newCustomError(css.ParserError.invalid_value) };
        } else {
            return { err: location.newUnexpectedTokenError({ ident: colorspace }) };
        }
    }

    // Out of gamut values should not be clamped, i.e. values < 0 or > 1 should be preserved.
    // The browser will gamut-map the color for the target device that it is rendered on.
    const a = switch (input.tryParse(parseNumberOrPercentage, .{parser})) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };
    const b = switch (input.tryParse(parseNumberOrPercentage, .{parser})) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };
    const c = switch (input.tryParse(parseNumberOrPercentage, .{parser})) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };
    const alpha = switch (parseAlpha(input, parser)) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };

    let predefined: PredefinedColor = undefined;
    const Map = bun.ComptimeEnumMap(PredefinedColorVariants);
    if (ret := Map.getAnyCase(colorspace)) {
        predefined = switch (ret) {
            .srgb => PredefinedColor{ srgb: SRGB{
                r: a,
                g: b,
                b: c,
                alpha: alpha,
            } },
            .@"srgb-linear" => PredefinedColor{ srgb_linear: SRGBLinear{
                r: a,
                g: b,
                b: c,
                alpha: alpha,
            } },
            .@"display-p3" => PredefinedColor{ display_p3: P3{
                r: a,
                g: b,
                b: c,
                alpha: alpha,
            } },
            .@"a98-rgb" => PredefinedColor{ a98: A98{
                r: a,
                g: b,
                b: c,
                alpha: alpha,
            } },
            .@"prophoto-rgb" => PredefinedColor{ prophoto: ProPhoto{
                r: a,
                g: b,
                b: c,
                alpha: alpha,
            } },
            .rec2020 => PredefinedColor{ rec2020: Rec2020{
                r: a,
                g: b,
                b: c,
                alpha: alpha,
            } },
            .@"xyz-d50" => PredefinedColor{ xyz_d50: XYZd50{
                x: a,
                y: b,
                z: c,
                alpha: alpha,
            } },
            .@"xyz-d65", .xyz => PredefinedColor{ xyz_d65: XYZd65{
                x: a,
                y: b,
                z: c,
                alpha: alpha,
            } },
        };
    } else return { err: location.newUnexpectedTokenError({ ident: colorspace }) };

    return { result: {
        predefined: bun.create(
            input.allocator(),
            PredefinedColor,
            predefined,
        ),
    } };
}

/// A color type that is used as a fallback when compiling colors for older browsers.
@packed(u8)
pub struct ColorFallbackKind {
    rgb: bool = false,
    p3: bool = false,
    lab: bool = false,
    oklab: bool = false,
    __unused: u4 = 0,

    const P3 = ColorFallbackKind{ p3: true };
    const RGB = ColorFallbackKind{ rgb: true };
    const LAB = ColorFallbackKind{ lab: true };
    const OKLAB = ColorFallbackKind{ oklab: true };

    fn lowest(): ColorFallbackKind {
        return bun.bits.@"and"(
            ColorFallbackKind,
            _,
            fromBitsTruncate(bun.wrappingNegation(@as(u8, @bitCast(_)))),
        );
    }

    fn highest(): ColorFallbackKind {
        // This finds the highest set bit.
        if (_.isEmpty()) return ColorFallbackKind{};

        const zeroes: u3 = @intCast(@as(u4, 7) - bun.bits.leadingZeros(ColorFallbackKind, _));
        return fromBitsTruncate(@as(u8, 1) << zeroes);
    }

    static fn difference(left: @This(), right: @This()): ColorFallbackKind {
        return @bitCast(@as(u8, @bitCast(left)) - @as(u8, @bitCast(right)));
    }

    fn andBelow(): ColorFallbackKind {
        if (_.isEmpty()) return ColorFallbackKind{};

        return bun.bits.@"or"(ColorFallbackKind, _, fromBitsTruncate(@as(u8, @bitCast(_)) - 1));
    }

    fn supportsCondition(): css.SupportsCondition {
        const bits_val = _.asBits();
        let s: []const u8 = undefined;
        if (bits_val == ColorFallbackKind.P3.asBits()) {
            s = "color(display-p3 0 0 0)";
        } else if (bits_val == ColorFallbackKind.LAB.asBits()) {
            s = "lab(0% 0 0)";
        } else {
            bun.unreachablePanic("Expected P3 or LAB. This is a bug in Bun.", {});
        }

        return css.SupportsCondition{
            declaration: {
                property_id: .color,
                value: s,
            },
        };
    }

    fn isEmpty(): bool {
        return @as(u8, @bitCast(_)) == 0;
    }

    static fn fromBitsTruncate(b: u8): ColorFallbackKind {
        let cfk: ColorFallbackKind = @bitCast(b);
        cfk.__unused = 0;
        return cfk;
    }

    fn asBits(): u8 {
        return @bitCast(_);
    }
}

/// A [color space](https://www.w3.org/TR/css-color-4/#interpolation-space) keyword
/// used in interpolation functions such as `color-mix()`.
pub enum ColorSpaceName {
    srgb,
    @"srgb-linear",
    lab,
    oklab,
    xyz,
    @"xyz-d50",
    @"xyz-d65",
    hsl,
    hwb,
    lch,
    oklch,

    fn asStr(): []const u8 {
        return css.enum_property_util.asStr(@This(), _);
    }

    static fn parse(input: *css.Parser): Result(@This()) {
        return css.enum_property_util.parse(@This(), input);
    }

    fn toCss(dest: *Printer): PrintErr!void {
        return css.enum_property_util.toCss(@This(), _, dest);
    }
}

pub fn parseColorMix(input: *css.Parser): Result(CssColor) {
    if (e := input.expectIdentMatching("in").asErr()) return { err: e };
    const method = switch (ColorSpaceName.parse(input)) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };

    const R_hue = Result(HueInterpolationMethod);
    const hue_method_: Result(HueInterpolationMethod) = if (switch (method) {
        .hsl, .hwb, .lch, .oklch => true,
        else => false,
    }) brk: {
        const hue_method = input.tryParse(HueInterpolationMethod.parse, {});
        if (hue_method.isOk()) {
            if (e := input.expectIdentMatching("hue").asErr()) return { err: e };
        }
        break :brk hue_method;
    } else R_hue{ result: HueInterpolationMethod.shorter };

    const hue_method = hue_method_.unwrapOr(HueInterpolationMethod.shorter);
    if (e := input.expectComma().asErr()) return { err: e };

    const first_percent_ = input.tryParse(css.Parser.expectPercentage, {});
    const first_color = switch (CssColor.parse(input)) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };
    const first_percent = switch (first_percent_) {
        .result => |v| v,
        .err => switch (input.tryParse(css.Parser.expectPercentage, {})) {
            .result => |vv| vv,
            .err => null,
        },
    };
    if (e := input.expectComma().asErr()) return { err: e };

    const second_percent_ = input.tryParse(css.Parser.expectPercentage, {});
    const second_color = switch (CssColor.parse(input)) {
        .result => |vv| vv,
        .err => |e| return { err: e },
    };
    const second_percent = switch (second_percent_) {
        .result => |vv| vv,
        .err => switch (input.tryParse(css.Parser.expectPercentage, {})) {
            .result => |vv| vv,
            .err => null,
        },
    };
    if (p := first_percent) {
        if (p < 0.0 || p > 1.0) return { err: input.newCustomError(css.ParserError.invalid_value) };
    }
    if (p := second_percent) {
        if (p < 0.0 || p > 1.0) return { err: input.newCustomError(css.ParserError.invalid_value) };
    }

    // https://drafts.csswg.org/css-color-5/#color-mix-percent-norm
    const p_tup = if (first_percent == null && second_percent == null) .{ @as(f32, 0.5), @as(f32, 0.5) } else brk: {
        const p2 = second_percent ?? (@as(f32, 1.0) - first_percent.?);
        const p1 = first_percent ?? (@as(f32, 1.0) - second_percent.?);
        break :brk .{ p1, p2 };
    };
    const p1 = p_tup[0];
    const p2 = p_tup[1];

    if ((p1 + p2) == 0.0) return { err: input.newCustomError(css.ParserError.invalid_value) };

    const clip = shouldClipColors(input);
    const res_opt = switch (method) {
        .srgb => first_color.interpolateWithClip(input.allocator(), SRGB, p1, &second_color, p2, hue_method, clip),
        .@"srgb-linear" => first_color.interpolateWithClip(input.allocator(), SRGBLinear, p1, &second_color, p2, hue_method, clip),
        .hsl => first_color.interpolateWithClip(input.allocator(), HSL, p1, &second_color, p2, hue_method, clip),
        .hwb => first_color.interpolateWithClip(input.allocator(), HWB, p1, &second_color, p2, hue_method, clip),
        .lab => first_color.interpolateWithClip(input.allocator(), LAB, p1, &second_color, p2, hue_method, clip),
        .lch => first_color.interpolateWithClip(input.allocator(), LCH, p1, &second_color, p2, hue_method, clip),
        .oklab => first_color.interpolateWithClip(input.allocator(), OKLAB, p1, &second_color, p2, hue_method, clip),
        .oklch => first_color.interpolateWithClip(input.allocator(), OKLCH, p1, &second_color, p2, hue_method, clip),
        .xyz, .@"xyz-d65" => first_color.interpolateWithClip(input.allocator(), XYZd65, p1, &second_color, p2, hue_method, clip),
        .@"xyz-d50" => first_color.interpolateWithClip(input.allocator(), XYZd50, p1, &second_color, p2, hue_method, clip),
    };
    if (res_opt == null) return { err: input.newCustomError(css.ParserError.invalid_value) };
    const result = res_opt.?;

    return { result: result };
}

/// A hue [interpolation method](https://www.w3.org/TR/css-color-4/#typedef-hue-interpolation-method)
/// used in interpolation functions such as `color-mix()`.
pub enum HueInterpolationMethod {
    /// Angles are adjusted so that θ₂ - θ₁ ∈ [-180, 180].
    shorter,
    /// Angles are adjusted so that θ₂ - θ₁ ∈ {0, [180, 360)}.
    longer,
    /// Angles are adjusted so that θ₂ - θ₁ ∈ [0, 360).
    increasing,
    /// Angles are adjusted so that θ₂ - θ₁ ∈ (-360, 0].
    decreasing,
    /// No fixup is performed. Angles are interpolated in the same way as every other component.
    specified,

    fn asStr(): []const u8 {
        return css.enum_property_util.asStr(@This(), _);
    }

    static fn parse(input: *css.Parser): Result(@This()) {
        const res = switch (css.enum_property_util.parse(@This(), input)) {
            .result => |v| v,
            .err => |e| return { err: e },
        };
        if (res == .specified) {
            return { err: input.newCustomError(css.ParserError.invalid_value) };
        }
        return { result: res };
    }

    fn toCss(dest: *Printer): PrintErr!void {
        return css.enum_property_util.toCss(@This(), _, dest);
    }

    fn interpolate(
        a: *f32,
        b: *f32,
    ) {
        // https://drafts.csswg.org/css-color/#hue-interpolation
        const err_val = @max(constrainHue(a), constrainHue(b));
        let delta = b.* - a.*;
        // Each fixup changes direction at a multiple of 180, and 10.1 and 370.1 are one hue.
        const nearest_half_turn = @round(delta / 180.0) * 180.0;
        if (@abs(delta - nearest_half_turn) < err_val) {
            delta = @rem(nearest_half_turn, 360.0);
            b.* = a.* + delta;
        }

        switch (_) {
            .shorter => {
                // https://www.w3.org/TR/css-color-4/#hue-shorter
                if (delta > 180.0) {
                    a.* += 360.0;
                } else if (delta < -180.0) {
                    b.* += 360.0;
                }
            },
            .longer => {
                // https://www.w3.org/TR/css-color-4/#hue-longer
                if (0.0 < delta && delta < 180.0) {
                    a.* += 360.0;
                } else if (-180.0 < delta && delta <= 0.0) {
                    b.* += 360.0;
                }
            },
            .increasing => {
                // https://www.w3.org/TR/css-color-4/#hue-increasing
                if (delta < 0.0) {
                    b.* += 360.0;
                }
            },
            .decreasing => {
                // https://www.w3.org/TR/css-color-4/#hue-decreasing
                if (delta > 0.0) {
                    a.* += 360.0;
                }
            },
            .specified => {},
        }
    }
}

/// The "powerless hue ε" of each space: https://drafts.csswg.org/css-color-4/#powerless
const LCH_POWERLESS_HUE_EPSILON: f32 = 0.0015;
const OKLCH_POWERLESS_HUE_EPSILON: f32 = 0.000004;
const HSL_POWERLESS_HUE_EPSILON: f32 = 0.00001; // a saturation of 0.001%
const HWB_POWERLESS_HUE_EPSILON: f32 = 0.00001; // whiteness + blackness of 99.999%

type F32x3 = [f32, f32, f32];
fn rectangularToPolar(l: f32, a: f32, b: f32, powerless_hue_epsilon: f32): F32x3 {
    // https://github.com/w3c/csswg-drafts/blob/50337328484f7fcdd9ab6fe9ded6011815b1707e/css-color-4/conversions.js#L362-L449
    const c = @sqrt(bun.powf(a, 2) + bun.powf(b, 2));
    if (c <= powerless_hue_epsilon) {
        return .{ l, 0.0, std.math.nan(f32) };
    }

    let h = std.math.atan2(b, a) * 180.0 / std.math.pi;
    if (h < 0.0) {
        h += 360.0;
    }

    h = @mod(h, 360.0);
    return .{ l, c, h };
}

pub fn ColorspaceConversions(comptime T: type): type {
    return struct {
        const convert_type: ConvertTo = .fromType(T);

        pub static fn fromLABColor(color: *const LABColor): T {
            return switch (color.*) {
                inline else => |*v| v.into(convert_type),
            };
        }

        pub static fn fromPredefinedColor(color: *const PredefinedColor): T {
            return switch (color.*) {
                inline else => |*v| v.into(convert_type),
            };
        }

        pub static fn fromFloatColor(color: *const FloatColor): T {
            return switch (color.*) {
                inline else => |*v| v.into(convert_type),
            };
        }

        pub static fn tryFromCssColor(color: *const CssColor): T? {
            return switch (color.*) {
                .rgba => |*rgba| rgba.into(convert_type),
                .lab => |lab| fromLABColor(lab),
                .predefined => |predefined| fromPredefinedColor(predefined),
                .float => |float| fromFloatColor(float),
                .current_color => null,
                .light_dark => null,
                .system => null,
            };
        }

        pub static fn hash(color_val: *const T, hasher: *std.hash.Wyhash) {
            return css.implementHash(T, color_val, hasher);
        }
    };
}

pub fn DefineColorspace(comptime T: type, comptime ChannelTypeMap: auto): type {
    const fields: []const std.builtin.Type.StructField = @typeInfo(T).@"struct".fields;
    const a = fields[0].name;
    const b = fields[1].name;
    const c = fields[2].name;
    const alpha = "alpha";
    if (!@hasField(T, "alpha")) {
        @compileError("A Colorspace must define an alpha field");
    }

    if (!@hasField(@TypeOf(ChannelTypeMap), a)) {
        @compileError("A Colorspace must define a field for each channel, missing: " ++ a);
    }
    if (!@hasField(@TypeOf(ChannelTypeMap), b)) {
        @compileError("A Colorspace must define a field for each channel, missing: " ++ b);
    }
    if (!@hasField(@TypeOf(ChannelTypeMap), c)) {
        @compileError("A Colorspace must define a field for each channel, missing: " ++ c);
    }

    return struct {
        pub static fn components(color_val: *const T): struct { f32, f32, f32, f32 } {
            return .{
                @field(color_val, a),
                @field(color_val, b),
                @field(color_val, c),
                @field(color_val, alpha),
            };
        }

        pub static fn channels(_: *const T): struct { []const u8, []const u8, []const u8 } {
            return .{ a, b, c };
        }

        pub static fn types(_: *const T): struct { ChannelType, ChannelType, ChannelType } {
            return .{
                @field(ChannelTypeMap, a),
                @field(ChannelTypeMap, b),
                @field(ChannelTypeMap, c),
            };
        }

        pub static fn hasMissing(color_val: *const T): bool {
            return std.math.isNan(@field(color_val, a)) ||
                std.math.isNan(@field(color_val, b)) ||
                std.math.isNan(@field(color_val, c)) ||
                std.math.isNan(@field(color_val, alpha));
        }

        pub static fn resolveMissing(color_val: *const T): T {
            let result: T = color_val.*;
            @field(result, a) = if (std.math.isNan(@field(color_val, a))) 0.0 else @field(color_val, a);
            @field(result, b) = if (std.math.isNan(@field(color_val, b))) 0.0 else @field(color_val, b);
            @field(result, c) = if (std.math.isNan(@field(color_val, c))) 0.0 else @field(color_val, c);
            @field(result, alpha) = if (std.math.isNan(@field(color_val, alpha))) 0.0 else @field(color_val, alpha);
            return result;
        }

        pub static fn resolve(color_val: *const T): T {
            let resolved = resolveMissing(color_val);
            if (!resolved.inGamut()) {
                resolved = mapGamut(T, resolved);
            }
            return resolved;
        }
    };
}

pub fn BoundedColorGamut(comptime T: type): type {
    const fields: []const std.builtin.Type.StructField = std.@"meta".fields(T);
    const a = fields[0].name;
    const b = fields[1].name;
    const c = fields[2].name;
    return struct {
        pub static fn inGamut(color_val: *const T): bool {
            return @field(color_val, a) >= 0.0 &&
                @field(color_val, a) <= 1.0 &&
                @field(color_val, b) >= 0.0 &&
                @field(color_val, b) <= 1.0 &&
                @field(color_val, c) >= 0.0 &&
                @field(color_val, c) <= 1.0;
        }

        pub static fn clip(color_val: *const T): T {
            let result: T = color_val.*;
            @field(result, a) = bun.clamp(@field(color_val, a), 0.0, 1.0);
            @field(result, b) = bun.clamp(@field(color_val, b), 0.0, 1.0);
            @field(result, c) = bun.clamp(@field(color_val, c), 0.0, 1.0);
            result.alpha = bun.clamp(color_val.alpha, 0.0, 1.0);
            return result;
        }
    };
}

pub fn DeriveInterpolate(
    comptime T: type,
    comptime a: []const u8,
    comptime b: []const u8,
    comptime c: []const u8,
): type {
    if (!@hasField(T, a)) @compileError("Missing field: " ++ a);
    if (!@hasField(T, b)) @compileError("Missing field: " ++ b);
    if (!@hasField(T, c)) @compileError("Missing field: " ++ c);

    return struct {
        pub static fn fillMissingComponents(color_val: *T, other: *T) {
            if (std.math.isNan(@field(color_val, a))) {
                @field(color_val, a) = @field(other, a);
            }

            if (std.math.isNan(@field(color_val, b))) {
                @field(color_val, b) = @field(other, b);
            }

            if (std.math.isNan(@field(color_val, c))) {
                @field(color_val, c) = @field(other, c);
            }

            if (std.math.isNan(color_val.alpha)) {
                color_val.alpha = other.alpha;
            }
        }

        pub static fn interpolate(color_val: *const T, p1: f32, other: *const T, p2: f32): T {
            let result: T = undefined;
            @field(result, a) = @field(color_val, a) * p1 + @field(other, a) * p2;
            @field(result, b) = @field(color_val, b) * p1 + @field(other, b) * p2;
            @field(result, c) = @field(color_val, c) * p1 + @field(other, c) * p2;
            result.alpha = color_val.alpha * p1 + other.alpha * p2;
            return result;
        }
    };
}

// pub fn DerivePredefined(comptime T: type, comptime predefined_color_field: []const u8) type {
//     return struct {
//         pub fn
//     };
// }

pub fn RecangularPremultiply(
    comptime T: type,
    comptime a: []const u8,
    comptime b: []const u8,
    comptime c: []const u8,
): type {
    if (!@hasField(T, a)) @compileError("Missing field: " ++ a);
    if (!@hasField(T, b)) @compileError("Missing field: " ++ b);
    if (!@hasField(T, c)) @compileError("Missing field: " ++ c);
    return struct {
        static fn premultiply(col: *T) {
            if (!std.math.isNan(col.alpha)) {
                @field(col, a) *= col.alpha;
                @field(col, b) *= col.alpha;
                @field(col, c) *= col.alpha;
            }
        }

        static fn unpremultiply(col: *T, alpha_multiplier: f32) {
            if (!std.math.isNan(col.alpha) && col.alpha != 0.0) {
                // PERF: precalculate 1/alpha?
                @field(col, a) /= col.alpha;
                @field(col, b) /= col.alpha;
                @field(col, c) /= col.alpha;
                col.alpha *= alpha_multiplier;
            }
        }
    };
}

pub fn PolarPremultiply(
    comptime T: type,
    comptime a: []const u8,
    comptime b: []const u8,
): type {
    if (!@hasField(T, a)) @compileError("Missing field: " ++ a);
    if (!@hasField(T, b)) @compileError("Missing field: " ++ b);
    return struct {
        static fn premultiply(col: *T) {
            if (!std.math.isNan(col.alpha)) {
                @field(col, a) *= col.alpha;
                @field(col, b) *= col.alpha;
            }
        }

        static fn unpremultiply(col: *T, alpha_multiplier: f32) {
            // this.h %= 360.0;
            col.h = @mod(col.h, 360.0);
            if (!std.math.isNan(col.alpha) && col.alpha != 0.0) {
                // PERF: precalculate 1/alpha?
                @field(col, a) /= col.alpha;
                @field(col, b) /= col.alpha;
                col.alpha *= alpha_multiplier;
            }
        }
    };
}

pub fn AdjustPowerlessLAB(comptime T: type): type {
    return struct {
        static fn adjustPowerlessComponents(col: *T) {
            // If the lightness of a LAB color is 0%, both the a and b components are powerless.
            if (@abs(col.l) < std.math.floatEps(f32)) {
                col.a = std.math.nan(f32);
                col.b = std.math.nan(f32);
            }
        }
    };
}

pub fn AdjustPowerlessLCH(comptime T: type): type {
    return struct {
        static fn adjustPowerlessComponents(col: *T) {
            // If the chroma of an LCH color is 0%, the hue component is powerless.
            // If the lightness of an LCH color is 0%, both the hue and chroma components are powerless.
            if (@abs(col.c) < std.math.floatEps(f32)) {
                col.h = std.math.nan(f32);
            }

            if (@abs(col.l) < std.math.floatEps(f32)) {
                col.c = std.math.nan(f32);
                col.h = std.math.nan(f32);
            }
        }

        static fn adjustHue(col: *T, other: *T, method: HueInterpolationMethod) {
            let m = method;
            * = m.interpolate(&col.h, &other.h);
        }
    };
}

pub fn shortColorName(v: u32): ([]const u8)? {
    // These names are shorter than their hex codes
    return switch (v) {
        0x000080 => "navy",
        0x008000 => "green",
        0x008080 => "teal",
        0x4b0082 => "indigo",
        0x800000 => "maroon",
        0x800080 => "purple",
        0x808000 => "olive",
        0x808080 => "gray",
        0xa0522d => "sienna",
        0xa52a2a => "brown",
        0xc0c0c0 => "silver",
        0xcd853f => "peru",
        0xd2b48c => "tan",
        0xda70d6 => "orchid",
        0xdda0dd => "plum",
        0xee82ee => "violet",
        0xf0e68c => "khaki",
        0xf0ffff => "azure",
        0xf5deb3 => "wheat",
        0xf5f5dc => "beige",
        0xfa8072 => "salmon",
        0xfaf0e6 => "linen",
        0xff0000 => "red",
        0xff6347 => "tomato",
        0xff7f50 => "coral",
        0xffa500 => "orange",
        0xffc0cb => "pink",
        0xffd700 => "gold",
        0xffe4c4 => "bisque",
        0xfffafa => "snow",
        0xfffff0 => "ivory",
        else => return null,
    };
}

// From esbuild: https://github.com/evanw/esbuild/blob/18e13bdfdca5cd3c7a2fae1a8bd739f8f891572c/internal/css_parser/css_decls_color.go#L218
// 0xAABBCCDD => 0xABCD
pub fn compactHex(v: u32): u32 {
    return ((v & 0x0FF00000) >> 12) | ((v & 0x00000FF0) >> 4);
}

// 0xABCD => 0xAABBCCDD
pub fn expandHex(v: u32): u32 {
    return ((v & 0xF000) << 16) |
        ((v & 0xFF00) << 12) |
        ((v & 0x0FF0) << 8) |
        ((v & 0x00FF) << 4) |
        (v & 0x000F);
}

pub fn writeComponents(
    name: []const u8,
    a: f32,
    b: f32,
    c: f32,
    alpha: f32,
    dest: *Printer,
): PrintErr!void {
    dest.writeStr(name)?;
    dest.writeChar('(')?;
    if (std.math.isNan(a)) {
        dest.writeStr("none")?;
    } else {
        const pct = Percentage{ v: a };
        pct.toCss(dest)?;
    }
    dest.writeChar(' ')?;
    writeComponent(b, dest)?;
    dest.writeChar(' ')?;
    writeComponent(c, dest)?;
    if (std.math.isNan(alpha) || @abs(alpha - 1.0) > std.math.floatEps(f32)) {
        dest.delim('/', true)?;
        writeComponent(alpha, dest)?;
    }
    return dest.writeChar(')');
}

pub fn writeComponent(c: f32, dest: *Printer): PrintErr!void {
    if (std.math.isNan(c)) {
        return dest.writeStr("none");
    } else {
        return CSSNumberFns.toCss(&c, dest);
    }
}

pub fn writePredefined(
    predefined: *const PredefinedColor,
    dest: *Printer,
): PrintErr!void {
    const name: []const u8 = switch (predefined.*) {
        .srgb => "srgb",
        .srgb_linear => "srgb-linear",
        .display_p3 => "display-p3",
        .a98 => "a98-rgb",
        .prophoto => "prophoto-rgb",
        .rec2020 => "rec2020",
        .xyz_d50 => "xyz-d50",
        // "xyz" has better compatibility (Safari 15) than "xyz-d65", and it is shorter.
        .xyz_d65 => "xyz",
    };
    const comps: [4]f32 = switch (predefined.*) {
        .srgb => |*c| [ c.r, c.g, c.b, c.alpha ],
        .srgb_linear => |*c| [ c.r, c.g, c.b, c.alpha ],
        .display_p3 => |*c| [ c.r, c.g, c.b, c.alpha ],
        .a98 => |*c| [ c.r, c.g, c.b, c.alpha ],
        .prophoto => |*c| [ c.r, c.g, c.b, c.alpha ],
        .rec2020 => |*c| [ c.r, c.g, c.b, c.alpha ],
        .xyz_d50 => |*c| [ c.x, c.y, c.z, c.alpha ],
        .xyz_d65 => |*c| [ c.x, c.y, c.z, c.alpha ],
    };
    const a = comps[0];
    const b = comps[1];
    const c = comps[2];
    const alpha = comps[3];

    dest.writeStr("color(")?;
    dest.writeStr(name)?;
    dest.writeChar(' ')?;
    writeComponent(a, dest)?;
    dest.writeChar(' ')?;
    writeComponent(b, dest)?;
    dest.writeChar(' ')?;
    writeComponent(c, dest)?;

    if (std.math.isNan(alpha) || @abs(alpha - 1.0) > std.math.floatEps(f32)) {
        dest.delim('/', true)?;
        writeComponent(alpha, dest)?;
    }

    return dest.writeChar(')');
}

@c {
    fn powf(a: f32, b: f32): f32;
}

pub fn gamSrgb(r: f32, g: f32, b: f32): F32x3 {
    // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L31
    // convert an array of linear-light sRGB values in the range 0.0-1.0
    // to gamma corrected form
    // https://en.wikipedia.org/wiki/SRGB
    // Extended transfer function:
    // For negative values, linear portion extends on reflection
    // of axis, then uses reflected pow below that

    const rr = gamSrgbComponent(r);
    const gg = gamSrgbComponent(g);
    const bb = gamSrgbComponent(b);
    return .{
        rr,
        gg,
        bb,
    };
}

pub fn linSrgb(r: f32, g: f32, b: f32): F32x3 {
    // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L11
    // convert sRGB values where in-gamut values are in the range [0 - 1]
    // to linear light (un-companded) form.
    // https://en.wikipedia.org/wiki/SRGB
    // Extended transfer function:
    // for negative values, linear portion is extended on reflection of axis,
    // then reflected power function is used.

    return .{
        linSrgbComponent(r),
        linSrgbComponent(g),
        linSrgbComponent(b),
    };
}

fn gamSrgbComponent(c: f32): f32 {
    const abs = @abs(c);
    if (abs > 0.0031308) {
        const sign: f32 = if (c < 0.0) @as(f32, -1.0) else @as(f32, 1.0);
        const x: f32 = powf(abs, 1.0 / 2.4);
        const y: f32 = 1.055 * x;
        const z: f32 = y - 0.055;
        return sign * z;
    }

    return 12.92 * c;
}

fn linSrgbComponent(c: f32): f32 {
    const abs = @abs(c);
    if (abs < 0.04045) {
        return c / 12.92;
    }

    const sign: f32 = if (c < 0.0) -1.0 else 1.0;
    return sign * bun.powf(
        ((abs + 0.055) / 1.055),
        2.4,
    );
}

fn linA98rgbComponent(c: f32): f32 {
    const sign: f32 = if (c < 0.0) @as(f32, -1.0) else @as(f32, 1.0);
    return sign * bun.powf(@abs(c), 563.0 / 256.0);
}

fn linProPhotoComponent(c: f32): f32 {
    const ET2: f32 = 16.0 / 512.0;
    const abs = @abs(c);
    if (abs <= ET2) {
        return c / 16.0;
    }
    const sign: f32 = if (c < 0.0) -1.0 else 1.0;
    return sign * bun.powf(abs, 1.8);
}

fn linRec2020Component(c: f32): f32 {
    const A: f32 = 1.09929682680944;
    const B: f32 = 0.018053968510807;

    const abs = @abs(c);
    if (abs < B * 4.5) {
        return c / 4.5;
    }

    const sign: f32 = if (c < 0.0) -1.0 else 1.0;
    return sign * bun.powf(
        (abs + A - 1.0) / A,
        1.0 / 0.45,
    );
}

fn gamProPhotoComponent(c: f32): f32 {
    const ET: f32 = 1.0 / 512.0;
    const abs = @abs(c);
    if (abs >= ET) {
        const sign: f32 = if (c < 0.0) -1.0 else 1.0;
        return sign * bun.powf(abs, 1.0 / 1.8);
    }
    return 16.0 * c;
}

fn gamA98Component(c: f32): f32 {
    const sign: f32 = if (c < 0.0) -1.0 else 1.0;
    return sign * bun.powf(@abs(c), 256.0 / 563.0);
}

fn gamRec2020Component(c: f32): f32 {
    const A: f32 = 1.09929682680944;
    const B: f32 = 0.018053968510807;

    const abs = @abs(c);
    if (abs > B) {
        const sign: f32 = if (c < 0.0) -1.0 else 1.0;
        return sign * (A * bun.powf(abs, 0.45) - (A - 1.0));
    }

    return 4.5 * c;
}

/// PERF: SIMD?
pub fn multiplyMatrix(m: *const [9]f32, x: f32, y: f32, z: f32): F32x3 {
    const xd = @as(f64, x);
    const yd = @as(f64, y);
    const zd = @as(f64, z);
    const a: f32 = @floatCast(@as(f64, m[0]) * xd + @as(f64, m[1]) * yd + @as(f64, m[2]) * zd);
    const b: f32 = @floatCast(@as(f64, m[3]) * xd + @as(f64, m[4]) * yd + @as(f64, m[5]) * zd);
    const c: f32 = @floatCast(@as(f64, m[6]) * xd + @as(f64, m[7]) * yd + @as(f64, m[8]) * zd);
    return .{ a, b, c };
}

pub fn polarToRectangular(l: f32, c: f32, h: f32): F32x3 {
    // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L385

    const a = c * @cos(h * std.math.pi / 180.0);
    const b = c * @sin(h * std.math.pi / 180.0);
    return .{ l, a, b };
}

// Evaluated in f32: rounded from f64, a grey converts to lab() with a and b around 1e-5.
const D50: [3]f32 = .{ @as(f32, 0.3457) / @as(f32, 0.3585), 1.00000, (@as(f32, 1.0) - @as(f32, 0.3457) - @as(f32, 0.3585)) / @as(f32, 0.3585) };

struct _convert_RGBA {}

struct _convert_LAB {
    static fn intoCssColor(c: *const LAB, allocator: Allocator): CssColor {
        return CssColor{ .lab = bun.create(
            allocator,
            LABColor,
            LABColor{ .lab = c.* },
        ) };
    }

    static fn intoLCH(_lab: *const LAB): LCH {
        const lab = _lab.resolveMissing();
        const _t5 = rectangularToPolar(lab.l, lab.a, lab.b, LCH_POWERLESS_HUE_EPSILON); const l = _t5[0]; const c = _t5[1]; const h = _t5[2];
        return LCH{
            l: l,
            c: c,
            h: h,
            alpha: lab.alpha,
        };
    }

    static fn intoXYZd50(_lab: *const LAB): XYZd50 {
        // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L352
        const K: f32 = @floatCast(@as(f64, 24389.0) / @as(f64, 27.0)); // 29^3/3^3
        const E: f32 = @floatCast(@as(f64, 216.0) / @as(f64, 24389.0)); // 6^3/29^3

        const lab = _lab.resolveMissing();
        const l = lab.l * 100.0;
        const a = lab.a;
        const b = lab.b;

        // compute f, starting with the luminance-related term
        const f1: f32 = (l + 16.0) / 116.0;
        const f0: f32 = a / 500.0 + f1;
        const f2: f32 = f1 - b / 200.0;

        // compute xyz
        const x = if (bun.powf(f0, 3) > E)
            bun.powf(f0, 3)
        else
            (116.0 * f0 - 16.0) / K;

        const y = if (l > K * E) bun.powf((l + 16.0) / 116.0, 3) else l / K;

        const z = if (bun.powf(f2, 3) > E)
            bun.powf(f2, 3)
        else
            (@as(f32, 116.0) * f2 - 16.0) / K;

        const final_x = x * D50[0];
        const final_y = y * D50[1];
        const final_z = z * D50[2];

        // Compute XYZ by scaling xyz by reference white
        return XYZd50{
            x: final_x,
            y: final_y,
            z: final_z,
            alpha: lab.alpha,
        };
    }
}

struct _convert_SRGB {
    static fn intoCssColor(srgb: *const SRGB, allocator: Allocator): CssColor {
        if (!srgb.isNearlyInGamut()) {
            return CssColor{ .predefined = bun.create(allocator, PredefinedColor, PredefinedColor{ .srgb = srgb.* }) };
        } else if (srgb.hasMissing()) {
            return CssColor{ .float = bun.create(allocator, FloatColor, FloatColor{ .rgb = srgb.* }) };
        } else {
            return CssColor{ .rgba = srgb.into(.RGBA) };
        }
    }

    static fn intoSRGBLinear(rgb: *const SRGB): SRGBLinear {
        const srgb = rgb.resolveMissing();
        const _t6 = linSrgb(srgb.r, srgb.g, srgb.b); const r = _t6[0]; const g = _t6[1]; const b = _t6[2];
        return SRGBLinear{
            r: r,
            g: g,
            b: b,
            alpha: srgb.alpha,
        };
    }

    static fn intoHSL(_rgb: *const SRGB): HSL {
        // https://drafts.csswg.org/css-color/#rgb-to-hsl
        const rgb = _rgb.resolve();
        const r = rgb.r;
        const g = rgb.g;
        const b = rgb.b;
        const max = @max(
            @max(r, g),
            b,
        );
        const min = @min(@min(r, g), b);
        let h = std.math.nan(f32);
        let s: f32 = 0.0;
        const l = (min + max) / 2.0;
        const d = max - min;

        // A converted grey has rounding noise here. Near black and white it becomes any saturation.
        const ACHROMATIC_NOISE_FLOOR: f32 = 0.000001;

        if (d > ACHROMATIC_NOISE_FLOOR) {
            s = if (l == 0.0 || l == 1.0)
                0.0
            else
                (max - l) / @min(l, 1.0 - l);

            if (max == r) {
                h = (g - b) / d + (if (g < b) @as(f32, 6.0) else @as(f32, 0.0));
            } else if (max == g) {
                h = (b - r) / d + 2.0;
            } else if (max == b) {
                h = (r - g) / d + 4.0;
            }

            h = h * 60.0;
        }

        if (s <= HSL_POWERLESS_HUE_EPSILON) {
            h = std.math.nan(f32);
            s = 0.0;
        }

        return HSL{
            h: h,
            s: s,
            l: l,
            alpha: rgb.alpha,
        };
    }

    static fn intoHWB(_rgb: *const SRGB): HWB {
        const rgb = _rgb.resolve();
        const hsl = rgb.into(.HSL);
        const r = rgb.r;
        const g = rgb.g;
        const _b = rgb.b;
        const w = @min(@min(r, g), _b);
        const b = 1.0 - @max(@max(r, g), _b);
        return HWB{
            h: if (w + b >= 1.0 - HWB_POWERLESS_HUE_EPSILON) std.math.nan(f32) else hsl.h,
            w: w,
            b: b,
            alpha: rgb.alpha,
        };
    }
}

struct _convert_HSL {
    static fn intoCssColor(c: *const HSL, allocator: Allocator): CssColor {
        if (c.hasMissing()) {
            return CssColor{ .float = bun.create(allocator, FloatColor, FloatColor{ .hsl = c.* }) };
        }
        return CssColor{ .rgba = c.into(.RGBA) };
    }

    static fn intoSRGB(hsl_: *const HSL): SRGB {
        // https://drafts.csswg.org/css-color/#hsl-to-rgb
        const hsl = hsl_.resolveMissing();
        const h = (hsl.h - 360.0 * @floor(hsl.h / 360.0)) / 360.0;
        const _t7 = css.color.hslToRgb(h, hsl.s, hsl.l); const r = _t7[0]; const g = _t7[1]; const b = _t7[2];
        return SRGB{
            r: r,
            g: g,
            b: b,
            alpha: hsl.alpha,
        };
    }
}

struct _convert_HWB {
    static fn intoCssColor(c: *const HWB, allocator: Allocator): CssColor {
        if (c.hasMissing()) {
            return CssColor{ .float = bun.create(allocator, FloatColor, FloatColor{ .hwb = c.* }) };
        }
        return CssColor{ .rgba = c.into(.RGBA) };
    }

    static fn intoSRGB(_hwb: *const HWB): SRGB {
        // https://drafts.csswg.org/css-color/#hwb-to-rgb
        const hwb = _hwb.resolveMissing();
        const h = hwb.h;
        const w = hwb.w;
        const b = hwb.b;

        if (w + b >= 1.0) {
            const gray = w / (w + b);
            return SRGB{
                r: gray,
                g: gray,
                b: gray,
                alpha: hwb.alpha,
            };
        }

        const hsl = HSL{
            h: h,
            s: 1.0,
            l: 0.5,
            alpha: hwb.alpha,
        };
        let rgba = hsl.into(.SRGB);
        const x = 1.0 - w - b;
        rgba.r = rgba.r * x + w;
        rgba.g = rgba.g * x + w;
        rgba.b = rgba.b * x + w;
        return rgba;
    }
}

struct _convert_SRGBLinear {
    static fn intoPredefinedColor(rgb: *const SRGBLinear): PredefinedColor {
        return PredefinedColor{ .srgb_linear = rgb.* };
    }

    static fn intoCssColor(rgb: *const SRGBLinear, allocator: Allocator): CssColor {
        return CssColor{
            predefined: bun.create(
                allocator,
                PredefinedColor,
                rgb.into(.PredefinedColor),
            ),
        };
    }

    static fn intoSRGB(_rgb: *const SRGBLinear): SRGB {
        const rgb = _rgb.resolveMissing();
        const _t8 = gamSrgb(rgb.r, rgb.g, rgb.b); const r = _t8[0]; const g = _t8[1]; const b = _t8[2];
        return SRGB{
            r: r,
            g: g,
            b: b,
            alpha: rgb.alpha,
        };
    }

    static fn intoXYZd65(_rgb: *const SRGBLinear): XYZd65 {
        // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L50
        // convert an array of linear-light sRGB values to CIE XYZ
        // using sRGB's own white, D65 (no chromatic adaptation)
        const MATRIX: [9]f32 = .{
            0.41239079926595934,
            0.357584339383878,
            0.1804807884018343,
            0.21263900587151027,
            0.715168678767756,
            0.07219231536073371,
            0.01933081871559182,
            0.11919477979462598,
            0.9505321522496607,
        };

        const rgb = _rgb.resolveMissing();
        const _t9 = multiplyMatrix(&MATRIX, rgb.r, rgb.g, rgb.b); const x = _t9[0]; const y = _t9[1]; const z = _t9[2];
        return XYZd65{
            x: x,
            y: y,
            z: z,
            alpha: rgb.alpha,
        };
    }
}

struct _convert_P3 {
    static fn intoPredefinedColor(rgb: *const P3): PredefinedColor {
        return PredefinedColor{ .display_p3 = rgb.* };
    }

    static fn intoCssColor(rgb: *const P3, allocator: Allocator): CssColor {
        return CssColor{
            predefined: bun.create(
                allocator,
                PredefinedColor,
                rgb.into(.PredefinedColor),
            ),
        };
    }

    static fn intoXYZd65(_p3: *const P3): XYZd65 {
        // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L91
        // convert linear-light display-p3 values to CIE XYZ
        // using D65 (no chromatic adaptation)
        // http://www.brucelindbloom.com/index.html?Eqn_RGB_XYZ_Matrix.html
        const MATRIX: [9]f32 = .{
            0.4865709486482162,
            0.26566769316909306,
            0.1982172852343625,
            0.2289745640697488,
            0.6917385218365064,
            0.079286914093745,
            0.0000000000000000,
            0.04511338185890264,
            1.043944368900976,
        };

        const p3 = _p3.resolveMissing();
        const _t10 = linSrgb(p3.r, p3.g, p3.b); const r = _t10[0]; const g = _t10[1]; const b = _t10[2];
        const _t11 = multiplyMatrix(&MATRIX, r, g, b); const x = _t11[0]; const y = _t11[1]; const z = _t11[2];
        return XYZd65{
            x: x,
            y: y,
            z: z,
            alpha: p3.alpha,
        };
    }
}

struct _convert_A98 {
    static fn intoPredefinedColor(rgb: *const A98): PredefinedColor {
        return PredefinedColor{ .a98 = rgb.* };
    }

    static fn intoCssColor(rgb: *const A98, allocator: Allocator): CssColor {
        return CssColor{
            predefined: bun.create(
                allocator,
                PredefinedColor,
                rgb.into(.PredefinedColor),
            ),
        };
    }

    static fn intoXYZd65(_a98: *const A98): XYZd65 {
        // convert an array of a98-rgb values in the range 0.0 - 1.0
        // to linear light (un-companded) form.
        // negative values are also now accepted
        const a98 = _a98.resolveMissing();
        const r = linA98rgbComponent(a98.r);
        const g = linA98rgbComponent(a98.g);
        const b = linA98rgbComponent(a98.b);

        // convert an array of linear-light a98-rgb values to CIE XYZ
        // http://www.brucelindbloom.com/index.html?Eqn_RGB_XYZ_Matrix.html
        // has greater numerical precision than section 4.3.5.3 of
        // https://www.adobe.com/digitalimag/pdfs/AdobeRGB1998.pdf
        // but the values below were calculated from first principles
        // from the chromaticity coordinates of R G B W
        // see matrixmaker.html
        const MATRIX: [9]f32 = .{
            0.5766690429101305,
            0.1855582379065463,
            0.1882286462349947,
            0.29734497525053605,
            0.6273635662554661,
            0.07529145849399788,
            0.02703136138641234,
            0.07068885253582723,
            0.9913375368376388,
        };

        const _t12 = multiplyMatrix(&MATRIX, r, g, b); const x = _t12[0]; const y = _t12[1]; const z = _t12[2];
        return XYZd65{
            x: x,
            y: y,
            z: z,
            alpha: a98.alpha,
        };
    }
}

struct _convert_ProPhoto {
    static fn intoPredefinedColor(rgb: *const ProPhoto): PredefinedColor {
        return PredefinedColor{ .prophoto = rgb.* };
    }

    static fn intoCssColor(rgb: *const ProPhoto, allocator: Allocator): CssColor {
        return CssColor{
            predefined: bun.create(
                allocator,
                PredefinedColor,
                rgb.into(.PredefinedColor),
            ),
        };
    }

    static fn intoXYZd50(_prophoto: *const ProPhoto): XYZd50 {
        const prophoto = _prophoto.resolveMissing();
        const r = linProPhotoComponent(prophoto.r);
        const g = linProPhotoComponent(prophoto.g);
        const b = linProPhotoComponent(prophoto.b);

        // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L155
        // convert an array of linear-light prophoto-rgb values to CIE XYZ
        // using  D50 (so no chromatic adaptation needed afterwards)
        // http://www.brucelindbloom.com/index.html?Eqn_RGB_XYZ_Matrix.html
        const MATRIX: [9]f32 = .{
            0.7977604896723027,
            0.13518583717574031,
            0.0313493495815248,
            0.2880711282292934,
            0.7118432178101014,
            0.00008565396060525902,
            0.0,
            0.0,
            0.8251046025104601,
        };

        const _t13 = multiplyMatrix(&MATRIX, r, g, b); const x = _t13[0]; const y = _t13[1]; const z = _t13[2];
        return XYZd50{
            x: x,
            y: y,
            z: z,
            alpha: prophoto.alpha,
        };
    }
}

struct _convert_Rec2020 {
    static fn intoPredefinedColor(rgb: *const Rec2020): PredefinedColor {
        return PredefinedColor{ .rec2020 = rgb.* };
    }

    static fn intoCssColor(rgb: *const Rec2020, allocator: Allocator): CssColor {
        return CssColor{
            predefined: bun.create(
                allocator,
                PredefinedColor,
                rgb.into(.PredefinedColor),
            ),
        };
    }

    static fn intoXYZd65(_rec2020: *const Rec2020): XYZd65 {
        const rec2020 = _rec2020.resolveMissing();
        const r = linRec2020Component(rec2020.r);
        const g = linRec2020Component(rec2020.g);
        const b = linRec2020Component(rec2020.b);

        // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L276
        // convert an array of linear-light rec2020 values to CIE XYZ
        // using  D65 (no chromatic adaptation)
        // http://www.brucelindbloom.com/index.html?Eqn_RGB_XYZ_Matrix.html
        const MATRIX: [9]f32 = .{
            0.6369580483012914,
            0.14461690358620832,
            0.1688809751641721,
            0.2627002120112671,
            0.6779980715188708,
            0.05930171646986196,
            0.000000000000000,
            0.028072693049087428,
            1.060985057710791,
        };

        const _t14 = multiplyMatrix(&MATRIX, r, g, b); const x = _t14[0]; const y = _t14[1]; const z = _t14[2];

        return XYZd65{
            x: x,
            y: y,
            z: z,
            alpha: rec2020.alpha,
        };
    }
}

struct _convert_XYZd50 {
    static fn intoPredefinedColor(rgb: *const XYZd50): PredefinedColor {
        return PredefinedColor{ .xyz_d50 = rgb.* };
    }

    static fn intoCssColor(rgb: *const XYZd50, allocator: Allocator): CssColor {
        return CssColor{
            predefined: bun.create(
                allocator,
                PredefinedColor,
                rgb.into(.PredefinedColor),
            ),
        };
    }

    static fn intoLAB(_xyz: *const XYZd50): LAB {
        // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L332
        // Assuming XYZ is relative to D50, convert to CIE LAB
        // from CIE standard, which now defines these as a rational fraction
        const E: f32 = 216.0 / 24389.0; // 6^3/29^3
        const K: f32 = 24389.0 / 27.0; // 29^3/3^3

        // compute xyz, which is XYZ scaled relative to reference white
        const xyz = _xyz.resolveMissing();
        const x = xyz.x / D50[0];
        const y = xyz.y / D50[1];
        const z = xyz.z / D50[2];

        // now compute f

        const f0 = if (x > E) std.math.cbrt(x) else (K * x + 16.0) / 116.0;

        const f1 = if (y > E) std.math.cbrt(y) else (K * y + 16.0) / 116.0;

        const f2 = if (z > E) std.math.cbrt(z) else (K * z + 16.0) / 116.0;

        const l = ((116.0 * f1) - 16.0) / 100.0;
        const a = 500.0 * (f0 - f1);
        const b = 200.0 * (f1 - f2);

        return LAB{
            l: l,
            a: a,
            b: b,
            alpha: xyz.alpha,
        };
    }

    static fn intoXYZd65(_xyz: *const XYZd50): XYZd65 {
        // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L105
        const MATRIX: [9]f32 = .{
            0.9554734527042182,
            -0.023098536874261423,
            0.0632593086610217,
            -0.028369706963208136,
            1.0099954580058226,
            0.021041398966943008,
            0.012314001688319899,
            -0.020507696433477912,
            1.3303659366080753,
        };

        const xyz = _xyz.resolveMissing();
        const _t15 = multiplyMatrix(&MATRIX, xyz.x, xyz.y, xyz.z); const x = _t15[0]; const y = _t15[1]; const z = _t15[2];
        return XYZd65{
            x: x,
            y: y,
            z: z,
            alpha: xyz.alpha,
        };
    }

    static fn intoProPhoto(_xyz: *const XYZd50): ProPhoto {
        // convert XYZ to linear-light prophoto-rgb
        const MATRIX: [9]f32 = .{
            1.3457989731028281,
            -0.25558010007997534,
            -0.05110628506753401,
            -0.5446224939028347,
            1.5082327413132781,
            0.02053603239147973,
            0.0,
            0.0,
            1.2119675456389454,
        };
        const xyz = _xyz.resolveMissing();
        const _t16 = multiplyMatrix(&MATRIX, xyz.x, xyz.y, xyz.z); const r1 = _t16[0]; const g1 = _t16[1]; const b1 = _t16[2];
        const r = gamProPhotoComponent(r1);
        const g = gamProPhotoComponent(g1);
        const b = gamProPhotoComponent(b1);
        return ProPhoto{
            r: r,
            g: g,
            b: b,
            alpha: xyz.alpha,
        };
    }
}

struct _convert_XYZd65 {
    static fn intoPredefinedColor(rgb: *const XYZd65): PredefinedColor {
        return PredefinedColor{ .xyz_d65 = rgb.* };
    }

    static fn intoCssColor(rgb: *const XYZd65, allocator: Allocator): CssColor {
        return CssColor{
            predefined: bun.create(
                allocator,
                PredefinedColor,
                rgb.into(.PredefinedColor),
            ),
        };
    }

    static fn intoXYZd50(_xyz: *const XYZd65): XYZd50 {
        // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L319

        const MATRIX: [9]f32 = .{
            1.0479298208405488,
            0.022946793341019088,
            -0.05019222954313557,
            0.029627815688159344,
            0.990434484573249,
            -0.01707382502938514,
            -0.009243058152591178,
            0.015055144896577895,
            0.7518742899580008,
        };

        const xyz = _xyz.resolveMissing();
        const _t17 = multiplyMatrix(&MATRIX, xyz.x, xyz.y, xyz.z); const x = _t17[0]; const y = _t17[1]; const z = _t17[2];
        return XYZd50{
            x: x,
            y: y,
            z: z,
            alpha: xyz.alpha,
        };
    }

    static fn intoSRGBLinear(_xyz: *const XYZd65): SRGBLinear {
        // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L62
        const MATRIX: [9]f32 = .{
            3.2409699419045226,
            -1.537383177570094,
            -0.4986107602930034,
            -0.9692436362808796,
            1.8759675015077202,
            0.04155505740717559,
            0.05563007969699366,
            -0.20397695888897652,
            1.0569715142428786,
        };

        const xyz = _xyz.resolveMissing();
        const _t18 = multiplyMatrix(&MATRIX, xyz.x, xyz.y, xyz.z); const r = _t18[0]; const g = _t18[1]; const b = _t18[2];
        return SRGBLinear{
            r: r,
            g: g,
            b: b,
            alpha: xyz.alpha,
        };
    }

    static fn intoA98(_xyz: *const XYZd65): A98 {
        // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L222
        // convert XYZ to linear-light a98-rgb

        const MATRIX: [9]f32 = .{
            2.0415879038107465,
            -0.5650069742788596,
            -0.34473135077832956,
            -0.9692436362808795,
            1.8759675015077202,
            0.04155505740717557,
            0.013444280632031142,
            -0.11836239223101838,
            1.0151749943912054,
        };

        const xyz = _xyz.resolveMissing();
        const _t19 = multiplyMatrix(&MATRIX, xyz.x, xyz.y, xyz.z); const r1 = _t19[0]; const g1 = _t19[1]; const b1 = _t19[2];
        const r = gamA98Component(r1);
        const g = gamA98Component(g1);
        const b = gamA98Component(b1);
        return A98{
            r: r,
            g: g,
            b: b,
            alpha: xyz.alpha,
        };
    }

    static fn intoRec2020(_xyz: *const XYZd65): Rec2020 {
        // convert XYZ to linear-light rec2020
        const MATRIX: [9]f32 = .{
            1.7166511879712674,
            -0.35567078377639233,
            -0.25336628137365974,
            -0.6666843518324892,
            1.6164812366349395,
            0.01576854581391113,
            0.017639857445310783,
            -0.042770613257808524,
            0.9421031212354738,
        };

        const xyz = _xyz.resolveMissing();
        const _t20 = multiplyMatrix(&MATRIX, xyz.x, xyz.y, xyz.z); const r1 = _t20[0]; const g1 = _t20[1]; const b1 = _t20[2];
        const r = gamRec2020Component(r1);
        const g = gamRec2020Component(g1);
        const b = gamRec2020Component(b1);
        return Rec2020{
            r: r,
            g: g,
            b: b,
            alpha: xyz.alpha,
        };
    }

    static fn intoOKLAB(_xyz: *const XYZd65): OKLAB {
        // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L400
        const XYZ_TO_LMS: [9]f32 = .{
            0.8190224432164319,
            0.3619062562801221,
            -0.12887378261216414,
            0.0329836671980271,
            0.9292868468965546,
            0.03614466816999844,
            0.048177199566046255,
            0.26423952494422764,
            0.6335478258136937,
        };

        const LMS_TO_OKLAB: [9]f32 = .{
            0.2104542553,
            0.7936177850,
            -0.0040720468,
            1.9779984951,
            -2.4285922050,
            0.4505937099,
            0.0259040371,
            0.7827717662,
            -0.8086757660,
        };

        const cbrt = std.math.cbrt;

        const xyz = _xyz.resolveMissing();
        const _t21 = multiplyMatrix(&XYZ_TO_LMS, xyz.x, xyz.y, xyz.z); const a1 = _t21[0]; const b1 = _t21[1]; const c1 = _t21[2];
        const _t22 = multiplyMatrix(&LMS_TO_OKLAB, cbrt(a1), cbrt(b1), cbrt(c1)); const l = _t22[0]; const a = _t22[1]; const b = _t22[2];

        return OKLAB{
            l: l,
            a: a,
            b: b,
            alpha: xyz.alpha,
        };
    }

    static fn intoP3(_xyz: *const XYZd65): P3 {
        // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L105
        const MATRIX: [9]f32 = .{
            2.493496911941425,
            -0.9313836179191239,
            -0.40271078445071684,
            -0.8294889695615747,
            1.7626640603183463,
            0.023624685841943577,
            0.03584583024378447,
            -0.07617238926804182,
            0.9568845240076872,
        };

        const xyz = _xyz.resolveMissing();
        const _t23 = multiplyMatrix(&MATRIX, xyz.x, xyz.y, xyz.z); const r1 = _t23[0]; const g1 = _t23[1]; const b1 = _t23[2];
        const _t24 = gamSrgb(r1, g1, b1); const r = _t24[0]; const g = _t24[1]; const b = _t24[2]; // same as sRGB
        return P3{
            r: r,
            g: g,
            b: b,
            alpha: xyz.alpha,
        };
    }
}

struct _convert_LCH {
    static fn intoCssColor(c: *const LCH, allocator: Allocator): CssColor {
        return CssColor{ .lab = bun.create(
            allocator,
            LABColor,
            LABColor{ .lch = c.* },
        ) };
    }

    static fn intoLAB(_lch: *const LCH): LAB {
        const lch = _lch.resolveMissing();
        const _t25 = polarToRectangular(lch.l, lch.c, lch.h); const l = _t25[0]; const a = _t25[1]; const b = _t25[2];
        return LAB{
            l: l,
            a: a,
            b: b,
            alpha: lch.alpha,
        };
    }
}

struct _convert_OKLAB {
    static fn intoCssColor(c: *const OKLAB, allocator: Allocator): CssColor {
        return CssColor{ .lab = bun.create(
            allocator,
            LABColor,
            LABColor{ .oklab = c.* },
        ) };
    }

    static fn intoOKLAB(labb: *const OKLAB): OKLAB {
        return labb.*;
    }

    static fn intoOKLCH(labb: *const OKLAB): OKLCH {
        const lab = labb.resolveMissing();
        const _t26 = rectangularToPolar(lab.l, lab.a, lab.b, OKLCH_POWERLESS_HUE_EPSILON); const l = _t26[0]; const c = _t26[1]; const h = _t26[2];
        return OKLCH{
            l: l,
            c: c,
            h: h,
            alpha: lab.alpha,
        };
    }

    static fn intoXYZd65(_lab: *const OKLAB): XYZd65 {
        // https://github.com/w3c/csswg-drafts/blob/fba005e2ce9bcac55b49e4aa19b87208b3a0631e/css-color-4/conversions.js#L418
        const LMS_TO_XYZ: [9]f32 = .{
            1.2268798733741557,
            -0.5578149965554813,
            0.28139105017721583,
            -0.04057576262431372,
            1.1122868293970594,
            -0.07171106666151701,
            -0.07637294974672142,
            -0.4214933239627914,
            1.5869240244272418,
        };

        const OKLAB_TO_LMS: [9]f32 = .{
            0.99999999845051981432,
            0.39633779217376785678,
            0.21580375806075880339,
            1.0000000088817607767,
            -0.1055613423236563494,
            -0.063854174771705903402,
            1.0000000546724109177,
            -0.089484182094965759684,
            -1.2914855378640917399,
        };

        const lab = _lab.resolveMissing();
        const _t27 = multiplyMatrix(&OKLAB_TO_LMS, lab.l, lab.a, lab.b); const a = _t27[0]; const b = _t27[1]; const c = _t27[2];
        const _t28 = multiplyMatrix(
            &LMS_TO_XYZ,
            bun.powf(a, 3),
            bun.powf(b, 3),
            bun.powf(c, 3),
        ); const x = _t28[0]; const y = _t28[1]; const z = _t28[2];

        return XYZd65{
            x: x,
            y: y,
            z: z,
            alpha: lab.alpha,
        };
    }
}

struct _convert_OKLCH {
    static fn intoCssColor(c: *const OKLCH, allocator: Allocator): CssColor {
        return CssColor{ .lab = bun.create(
            allocator,
            LABColor,
            LABColor{ .oklch = c.* },
        ) };
    }

    static fn intoOKLAB(_lch: *const OKLCH): OKLAB {
        const lch = _lch.resolveMissing();
        const _t29 = polarToRectangular(lch.l, lch.c, lch.h); const l = _t29[0]; const a = _t29[1]; const b = _t29[2];
        return OKLAB{
            l: l,
            a: a,
            b: b,
            alpha: lch.alpha,
        };
    }

    static fn intoOKLCH(x: *const OKLCH): OKLCH {
        return x.*;
    }
}

struct color_conversions {
    const convert_RGBA = _convert_RGBA;
    const convert_LAB = _convert_LAB;
    const convert_SRGB = _convert_SRGB;
    const convert_HSL = _convert_HSL;
    const convert_HWB = _convert_HWB;
    const convert_SRGBLinear = _convert_SRGBLinear;
    const convert_P3 = _convert_P3;
    const convert_A98 = _convert_A98;
    const convert_ProPhoto = _convert_ProPhoto;
    const convert_Rec2020 = _convert_Rec2020;
    const convert_XYZd50 = _convert_XYZd50;
    const convert_XYZd65 = _convert_XYZd65;
    const convert_LCH = _convert_LCH;
    const convert_OKLAB = _convert_OKLAB;
    const convert_OKLCH = _convert_OKLCH;
}

pub enum ConvertTo {
    RGBA,
    LAB,
    SRGB,
    HSL,
    HWB,
    SRGBLinear,
    P3,
    A98,
    ProPhoto,
    Rec2020,
    XYZd50,
    XYZd65,
    LCH,
    OKLAB,
    OKLCH,
    PredefinedColor,
    static fn fromType(comptime T: type): ConvertTo {
        return @field(ConvertTo, bun.@"meta".typeName(T));
    }
    static fn Type(comptime space: ConvertTo): type {
        return switch (space) {
            .RGBA => RGBA,
            .LAB => LAB,
            .SRGB => SRGB,
            .HSL => HSL,
            .HWB => HWB,
            .SRGBLinear => SRGBLinear,
            .P3 => P3,
            .A98 => A98,
            .ProPhoto => ProPhoto,
            .Rec2020 => Rec2020,
            .XYZd50 => XYZd50,
            .XYZd65 => XYZd65,
            .LCH => LCH,
            .OKLAB => OKLAB,
            .OKLCH => OKLCH,
            .PredefinedColor => PredefinedColor,
        };
    }
}
pub struct ColorIntoNames {
    const RGBA = "intoRGBA";
    const LAB = "intoLAB";
    const SRGB = "intoSRGB";
    const HSL = "intoHSL";
    const HWB = "intoHWB";
    const SRGBLinear = "intoSRGBLinear";
    const P3 = "intoP3";
    const A98 = "intoA98";
    const ProPhoto = "intoProPhoto";
    const Rec2020 = "intoRec2020";
    const XYZd50 = "intoXYZd50";
    const XYZd65 = "intoXYZd65";
    const LCH = "intoLCH";
    const OKLAB = "intoOKLAB";
    const OKLCH = "intoOKLCH";
    const PredefinedColor = "intoPredefinedColor";
}

pub fn ColorIntoMixin(comptime T: type, comptime space: ConvertTo): type {
    const space_tag = @tagName(space);
    const ns = "convert_" ++ space_tag;
    const handwritten_conversions = @field(color_conversions, ns);
    const generated_conversions = @field(generated_color_conversions, ns);
    return struct {
        pub const into_names = ColorIntoNames;

        pub static fn into(color: *const T, comptime target_space: ConvertTo): target_space.Type() {
            if (target_space == space) return color.*;

            const name = @field(into_names, @tagName(target_space));

            const function = if (@hasDecl(handwritten_conversions, name))
                @field(handwritten_conversions, name)
            else if (@hasDecl(generated_conversions, name))
                @field(generated_conversions, name)
            else if (@hasDecl(T, name))
                @field(T, name)
            else
                @compileError("No conversion from " ++ space_tag ++ " to " ++ @tagName(target_space));

            return function(color);
        }
    };
}

pub fn ImplementIntoCssColor(comptime T: type, comptime space: ConvertTo): fn (*const T, Allocator): CssColor {
    const ns = "convert_" ++ @tagName(space);
    return @field(color_conversions, ns).intoCssColor;
}

const generated_color_conversions = color_generated.generated_color_conversions;
const Allocator = std.mem.Allocator;

import bun from "bun";
const bits = bun.bits;
