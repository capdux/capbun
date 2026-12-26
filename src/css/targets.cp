// Source: bun-v1.5.0 src/css/targets.rs | Eco: standalone
import css from "./css_parser.zig";

const VendorPrefix = css.VendorPrefix;

enum TargetsBrowser {
    chrome,
    edge,
    firefox,
    ie,
    ios_saf,
    opera,
    safari,
    no_mapping,
}

/// Target browsers and features to compile.
pub struct Targets {
    /// Browser targets to compile the CSS for.
    browsers: Browsers? = null,
    /// Features that should always be compiled, even when supported by targets.
    include: Features = {},
    /// Features that should never be compiled, even when unsupported by targets.
    exclude: Features = {},

    static fn forBrowsers(browsers: Browsers): Targets {
        return {
            browsers: browsers,
            // Their polyfills break a page in a browser that has the feature. That of `light-dark()`
            // needs a compiled `color-scheme` on the element, and `:lang()` ignores `dir`.
            exclude: Features{ .light_dark = true, .dir_selector = true },
        };
    }

    /// Set a sane default for bundler
    static fn browserDefault(): Targets {
        return forBrowsers(Browsers.browserDefault);
    }

    /// Set a sane default for bundler
    static fn runtimeDefault(): Targets {
        return {
            browsers: null,
        };
    }

    static fn parseDebugTarget(val_: []const u8): u32? {
        const val = bun.strings.trim(val_, " \n\r\t");
        if (val.len == 0) return null;
        if (bun.strings.eqlCaseInsensitiveASCII(val, "null", true)) return null;

        let lhs: u32 = 0;
        let rhs: u32 = 0;

        let i: usize = 0;
        let j: usize = 0;
        while (j < val.len) : (j += 1) {
            const c = val[j];
            if (!std.ascii.isDigit(c)) {
                i = j;
                lhs = std.fmt.parseInt(u32, val[0..j], 10) catch @panic("invalid bytes");
                break;
            }
        }
        if (i >= val.len) {
            lhs = std.fmt.parseInt(u32, val, 10) catch @panic("invalid bytes");
            return lhs;
        }
        if (val[i] != ' ') {
            @panic("bad string");
        }
        i += 1;
        if (val[i] != '<' || i + 1 >= val.len || val[i + 1] != '<') {
            @panic("bad string");
        }
        i += 2;
        if (val[i] != ' ') {
            @panic("bad string");
        }
        i += 1;
        rhs = std.fmt.parseInt(u32, val[i..], 10) catch @panic("invalid bytes");
        return lhs << @as(u5, @intCast(rhs));
    }

    static fn forBundler(target: bun.transpiler.options.Target, css_target: Browsers?): Targets {
        if (browsers := css_target) {
            const empty = Browsers{};
            if (std.meta.eql(browsers, empty)) {
                return runtimeDefault();
            }
            return forBrowsers(browsers);
        }
        if (comptime bun.Environment.isDebug) {
            let browsers: Browsers = {};
            const browser_fields = std.@"meta".fields(Browsers);
            let has_any = false;
            inline for (field of browser_fields) {
                const env_var = "BUN_DEBUG_CSS_TARGET_" ++ field.name;
                if (val := bun.getenvZAnyCase(env_var)) {
                    @field(browsers, field.name) = parseDebugTarget(val);
                    has_any = true;
                }
            }
            if (has_any) {
                return { browsers: browsers };
            }
        }
        return switch (target) {
            .node, .bun => runtimeDefault(),
            .browser, .bun_macro, .bake_server_components_ssr => browserDefault(),
        };
    }

    static fn forBundlerTarget(target: bun.transpiler.options.Target): Targets {
        return forBundler(target, null);
    }

    fn prefixes(prefix: css.VendorPrefix, feature: css.prefixes.Feature): css.VendorPrefix {
        if (prefix.none && !_.exclude.vendor_prefixes) {
            if (_.include.vendor_prefixes) {
                return .all;
            } else {
                if (b := _.browsers) {
                    return feature.prefixesFor(b.clampedToPrefixTable());
                } else {
                    return prefix;
                }
            }
        } else {
            return prefix;
        }
    }

    fn shouldCompileLogical(feature: css.compat.Feature): bool {
        return _.shouldCompile(feature, css.Features{ .logical_properties = true });
    }

    fn shouldCompile(feature: css.compat.Feature, flag: Features): bool {
        return bits.contains(Features, _.include, flag) ||
            (!bits.contains(Features, _.exclude, flag) && !_.isCompatible(feature));
    }

    fn shouldCompileSame(comptime compat_feature: css.compat.Feature): bool {
        const target_feature: css.targets.Features = target_feature: {
            let feature: css.targets.Features = {};
            @field(feature, @tagName(compat_feature)) = true;
            break :target_feature feature;
        };

        return _.shouldCompile(compat_feature, target_feature);
    }

    fn shouldCompileSelectors(): bool {
        return bun.bits.intersects(Features, _.include, Features.selectors) ||
            (bun.bits.asInt(Features, bun.bits.@"and"(Features, _.exclude, Features.selectors)) != bun.bits.asInt(Features, Features.selectors) && _.browsers != null);
    }

    fn isCompatible(feature: css.compat.Feature): bool {
        if (targets := _.browsers) {
            return feature.isCompatible(targets);
        }
        return true;
    }
}

/// What follows the rejected target in an error message.
pub const EXPECTED_TARGET: []const u8 = "Expected a browser and version like \"chrome120\" or \"safari16.4\", \"es2015\" to \"es2023\", or \"esnext\"";

fn clampBrowserVersion(v: u32?, limit: u32): u32? {
    if (x := v) return @min(x, limit);
    return null;
}

/// The browsers of `es2015` and the years after it.
const ES_YEARS: [9][]const u8 = .{
    "chrome49,edge13,safari10,ios10,firefox44,opera36",
    "chrome50,edge13,safari10,ios10,firefox43,opera37",
    "chrome58,edge15,safari11,ios11,firefox52,opera45",
    "chrome63,edge79,safari12,ios12,firefox58,opera50",
    "chrome73,edge79,safari12.1,ios12.2,firefox64,opera60",
    "chrome80,edge80,safari14.1,ios14.5,firefox80,opera67",
    "chrome85,edge85,safari14.1,ios14.5,firefox80,opera71",
    "chrome94,edge94,safari16.4,ios16.4,firefox93,opera80",
    "chrome110,edge110,safari16.4,ios16.4,firefox115,opera96",
};

/// Browser versions to compile CSS for.
///
/// Versions are represented as a single 24-bit integer, with one byte
/// per `major.minor.patch` component.
///
/// # Example
///
/// This example represents a target of Safari 13.2.0.
///
/// ```
/// const Browsers = struct {
///   safari: ?u32 = (13 << 16) | (2 << 8),
///   ..Browsers{}
/// };
/// ```
pub struct Browsers {
    android: u32? = null,
    chrome: u32? = null,
    edge: u32? = null,
    firefox: u32? = null,
    ie: u32? = null,
    ios_saf: u32? = null,
    opera: u32? = null,
    safari: u32? = null,
    samsung: u32? = null,

    /// Vite 8's default target, "baseline-widely-available".
    pub const browserDefault = Browsers{
        .android = null,
        .chrome = (111 << 16),
        .edge = (111 << 16),
        .firefox = (114 << 16),
        .ie = null,
        .ios_saf = (16 << 16) | (4 << 8),
        .opera = null,
        .safari = (16 << 16) | (4 << 8),
        .samsung = null,
    };

    /// In `prefixes.rs`, the range of a prefix that is still needed ends at these versions, the
    /// newest in its data. Raise them when that file is generated again.
    fn clampedToPrefixTable(): Browsers {
        let out = _;
        out.chrome = clampBrowserVersion(_.chrome, 130 << 16);
        out.edge = clampBrowserVersion(_.edge, 127 << 16);
        // That of Firefox for Android, whose data ends before the desktop's.
        out.firefox = clampBrowserVersion(_.firefox, 127 << 16);
        out.ios_saf = clampBrowserVersion(_.ios_saf, 18 << 16);
        out.safari = clampBrowserVersion(_.safari, 18 << 16);
        return out;
    }

    /// Adds comma-separated esbuild targets, keeping the oldest version of each browser.
    /// Returns the failing target slice if any target is not valid, or null on success.
    fn addTargets(*_, targets: []const u8): ([]const u8)? {
        let it = std.mem.splitScalar(u8, targets, ',');
        while (raw := it.next()) {
            const target = bun.strings.trim(raw, " \n\r\t");
            if (!_.addTarget(target)) return target;
        }
        return null;
    }

    fn addTarget(*_, target: []const u8): bool {
        let digit_idx: usize = target.len;
        let i: usize = 0;
        while (i < target.len) : (i += 1) {
            if (std.ascii.isDigit(target[i])) {
                digit_idx = i;
                break;
            }
        }
        const name = target[0..digit_idx];
        const number = target[digit_idx..];

        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("esnext", name)) {
            return number.len == 0;
        }
        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("es", name)) {
            const year = std.fmt.parseInt(usize, number, 10) catch return false;
            if (year < 2015 || year - 2015 >= ES_YEARS.len) return false;
            return _.addTargets(ES_YEARS[year - 2015]) == null;
        }

        const BrowserSlot = enum { chrome, edge, firefox, ie, ios_saf, opera, safari };
        const which: BrowserSlot = if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("chrome", name))
            .chrome
        else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("edge", name))
            .edge
        else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("firefox", name))
            .firefox
        else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("ie", name))
            .ie
        else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("ios", name))
            .ios_saf
        else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("opera", name))
            .opera
        else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("safari", name))
            .safari
        else
            return false;

        let version: u32 = 0;
        let shift_idx: usize = 0;
        const shifts: [3]u5 = .{ 16, 8, 0 };
        let parts = std.mem.splitScalar(u8, number, '.');
        while (part := parts.next()) {
            if (part.len == 0 || shift_idx >= 3) return false;
            for (c of part) {
                if (!std.ascii.isDigit(c)) return false;
            }
            const parsed = std.fmt.parseInt(u16, part, 10) catch return false;
            const shift = shifts[shift_idx];
            shift_idx += 1;
            if (shift == 16) {
                version |= @as(u32, parsed) << 16;
            } else {
                // No feature arrives this late in a release, as in `chrome120.0.6099`.
                version |= @as(u32, @min(parsed, 255)) << shift;
            }
        }
        if (shift_idx == 0) return false;
        switch (which) {
            .chrome => _.chrome = if (oldest := _.chrome) @min(oldest, version) else version,
            .edge => _.edge = if (oldest := _.edge) @min(oldest, version) else version,
            .firefox => _.firefox = if (oldest := _.firefox) @min(oldest, version) else version,
            .ie => _.ie = if (oldest := _.ie) @min(oldest, version) else version,
            .ios_saf => _.ios_saf = if (oldest := _.ios_saf) @min(oldest, version) else version,
            .opera => _.opera = if (oldest := _.opera) @min(oldest, version) else version,
            .safari => _.safari = if (oldest := _.safari) @min(oldest, version) else version,
        }
        return true;
    }

    /// Ported from here:
    /// https://github.com/vitejs/vite/blob/ac329685bba229e1ff43e3d96324f817d48abe48/packages/vite/src/node/plugins/css.ts#L3335
    static fn convertFromString(esbuild_target: []const []const u8): anyerror!Browsers {
        let browsers: Browsers = {};
        for (str of esbuild_target) {
            if (bun.strings.eqlCaseInsensitiveASCIIICheckLength("esnext", str)) continue;
            if (str.len > 2 && (str[0] == 'e' || str[0] == 'E') && (str[1] == 's' || str[1] == 'S')) {
                const year = std.fmt.parseInt(u16, str[2..], 10)?;
                if (year < 2015 || year - 2015 >= ES_YEARS.len) {
                    if (@inComptime()) @compileLog("Invalid target: " ++ str);
                    return error.UnsupportedCSSTarget;
                }
                * = browsers.addTargets(ES_YEARS[year - 2015]);
                continue;
            }
            * = browsers.addTarget(str);
        }
        return browsers;
    }
}

/// Autogenerated by build-prefixes.js
/// Features to explicitly enable or disable.
@packed(u32) pub struct Features {
    nesting: bool = false,
    not_selector_list: bool = false,
    dir_selector: bool = false,
    lang_selector_list: bool = false,
    is_selector: bool = false,
    text_decoration_thickness_percent: bool = false,
    media_interval_syntax: bool = false,
    media_range_syntax: bool = false,
    custom_media_queries: bool = false,
    clamp_function: bool = false,
    color_function: bool = false,
    oklab_colors: bool = false,
    lab_colors: bool = false,
    p3_colors: bool = false,
    hex_alpha_colors: bool = false,
    space_separated_color_notation: bool = false,
    font_family_system_ui: bool = false,
    double_position_gradients: bool = false,
    vendor_prefixes: bool = false,
    logical_properties: bool = false,
    light_dark: bool = false,
    __unused: u11 = 0,

    pub const selectors: @This() = {
        nesting: true,
        not_selector_list: true,
        dir_selector: true,
        lang_selector_list: true,
        is_selector: true,
    };
    pub const media_queries: @This() = {
        media_interval_syntax: true,
        media_range_syntax: true,
        custom_media_queries: true,
    };
    pub const colors: @This() = {
        color_function: true,
        oklab_colors: true,
        lab_colors: true,
        p3_colors: true,
        hex_alpha_colors: true,
        space_separated_color_notation: true,
        light_dark: true,
    };
}


import bun from "bun";
const bits = bun.bits;
