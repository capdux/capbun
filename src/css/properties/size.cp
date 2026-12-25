// Source: bun-v1.5.0 src/css/properties/size.rs | Eco: standalone
import css from "../css_parser.zig";

const Printer = css.Printer;
const PrintErr = css.PrintErr;

const PropertyId = css.PropertyId;
const PropertyIdTag = css.PropertyIdTag;
const Property = css.Property;
const UnparsedProperty = css.css_properties.custom.UnparsedProperty;

const PropertyCategory = css.logical.PropertyCategory;

const LengthPercentage = css.css_values.length.LengthPercentage;
const Ratio = css.css_values.ratio.Ratio;

enum SizeKeywordEnum {
    auto,
    @"min-content",
    @"-webkit-min-content",
    @"-moz-min-content",
    @"max-content",
    @"-webkit-max-content",
    @"-moz-max-content",
    stretch,
    @"-webkit-fill-available",
    @"-moz-available",
    @"fit-content",
    @"-webkit-fit-content",
    @"-moz-fit-content",
    contain,
}

fn parseSizeKeywordFn(i: *css.Parser): css.Result(Size) {
    const Map = comptime bun.ComptimeEnumMap(SizeKeywordEnum);
    const ident_res = i.expectIdent();
    if (ident_res == .err) return { err: ident_res.err };
    const ident = ident_res.result;

    if (res := Map.getASCIIICaseInsensitive(ident)) {
        return { result: switch (res) {
            .auto => Size.auto,
            .@"min-content" => Size{ min_content: css.VendorPrefix{ .none = true } },
            .@"-webkit-min-content" => Size{ min_content: css.VendorPrefix{ .webkit = true } },
            .@"-moz-min-content" => Size{ min_content: css.VendorPrefix{ .moz = true } },
            .@"max-content" => Size{ max_content: css.VendorPrefix{ .none = true } },
            .@"-webkit-max-content" => Size{ max_content: css.VendorPrefix{ .webkit = true } },
            .@"-moz-max-content" => Size{ max_content: css.VendorPrefix{ .moz = true } },
            .stretch => Size{ stretch: css.VendorPrefix{ .none = true } },
            .@"-webkit-fill-available" => Size{ stretch: css.VendorPrefix{ .webkit = true } },
            .@"-moz-available" => Size{ stretch: css.VendorPrefix{ .moz = true } },
            .@"fit-content" => Size{ fit_content: css.VendorPrefix{ .none = true } },
            .@"-webkit-fit-content" => Size{ fit_content: css.VendorPrefix{ .webkit = true } },
            .@"-moz-fit-content" => Size{ fit_content: css.VendorPrefix{ .moz = true } },
            .contain => Size.contain,
        } };
    } else return { err: i.newCustomError(css.ParserError.invalid_value) };
}

pub enum BoxSizing {
    /// Exclude the margin/border/padding from the width and height.
    @"content-box",
    /// Include the padding and border (but not the margin) in the width and height.
    @"border-box",
    const css_impl = css.DefineEnumProperty(@This());
    pub const eql = css_impl.eql;
    pub const hash = css_impl.hash;
    pub const parse = css_impl.parse;
    pub const toCss = css_impl.toCss;
    pub const deepClone = css_impl.deepClone;
}

fn parseSize(input: *css.Parser): css.Result(Size) {
    const res = input.tryParse(parseSizeKeywordFn, {});

    if (res == .result) return res;

    if (v := input.tryParse(parseFitContent, {}).asValue()) {
        return { result: Size{ .fit_content_function = v } };
    }

    const lp_res = input.tryParse(LengthPercentage.parse, {});
    if (lp_res == .err) return { err: lp_res.err };
    return { result: Size{ .length_percentage = lp_res.result } };
}

fn toCssSize(this_size: *const Size, dest: *css.Printer): css.PrintErr!void {
    return switch (this_size.*) {
        .auto => dest.writeStr("auto"),
        .contain => dest.writeStr("contain"),
        .min_content => |vp| {
            vp.toCss(dest)?;
            dest.writeStr("min-content")?;
        },
        .max_content => |vp| {
            vp.toCss(dest)?;
            dest.writeStr("max-content")?;
        },
        .fit_content => |vp| {
            vp.toCss(dest)?;
            dest.writeStr("fit-content")?;
        },
        .stretch => |vp| {
            if (vp == css.VendorPrefix{ .none = true }) {
                dest.writeStr("stretch")?;
            } else if (vp == css.VendorPrefix{ .webkit = true }) {
                dest.writeStr("-webkit-fill-available")?;
            } else if (vp == css.VendorPrefix{ .moz = true }) {
                dest.writeStr("-moz-available")?;
            } else {
                bun.unreachablePanic("Unexpected vendor prefixes", {});
            }
        },
        .fit_content_function => |l| {
            dest.writeStr("fit-content(")?;
            l.toCss(dest)?;
            dest.writeChar(')')?;
        },
        .length_percentage => |l| return l.toCss(dest),
    };
}

fn isCompatibleSize(this_size: *const Size, browsers: css.targets.Browsers): bool {
    const F = css.compat.Feature;
    return switch (this_size.*) {
        .length_percentage => |*l| l.isCompatible(browsers),
        .min_content => F.isCompatible(.min_content_size, browsers),
        .max_content => F.isCompatible(.max_content_size, browsers),
        .fit_content => F.isCompatible(.fit_content_size, browsers),
        .fit_content_function => |*l| F.isCompatible(.fit_content_function_size, browsers) && l.isCompatible(browsers),
        .stretch => |*vp| {
            const bits = vp.asBits();
            if (bits == css.VendorPrefix.NONE.asBits()) return F.isCompatible(F.stretch_size, browsers);
            if (bits == css.VendorPrefix.WEBKIT.asBits()) return F.isCompatible(F.webkit_fill_available_size, browsers);
            if (bits == css.VendorPrefix.MOZ.asBits()) return F.isCompatible(F.moz_available_size, browsers);
            return false;
        },
        .contain => false, // ??? no data in mdn
        .auto => true,
    };
}

pub union(enum) Size {
    /// The `auto` keyworda
    auto: void,
    /// An explicit length or percentage.
    length_percentage: LengthPercentage,
    /// The `min-content` keyword.
    min_content: css.VendorPrefix,
    /// The `max-content` keyword.
    max_content: css.VendorPrefix,
    /// The `fit-content` keyword.
    fit_content: css.VendorPrefix,
    /// The `fit-content()` function.
    fit_content_function: LengthPercentage,
    /// The `stretch` keyword, or the `-webkit-fill-available` or `-moz-available` prefixed keywords.
    stretch: css.VendorPrefix,
    /// The `contain` keyword.
    contain: void,

    pub const parse = parseSize;

    pub const toCss = toCssSize;

    pub const isCompatible = isCompatibleSize;

    fn hasVendorPrefix(): bool {
        return switch (_) {
            .stretch, .min_content, .max_content, .fit_content => |vp| vp != css.VendorPrefix{ .none = true },
            else => false,
        };
    }

    fn deepClone(allocator: std.mem.Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }
}

enum MaxSizeIdent {
    none,
    min_content,
    webkit_min_content,
    moz_min_content,
    max_content,
    webkit_max_content,
    moz_max_content,
    stretch,
    webkit_fill_available,
    moz_available,
    fit_content,
    webkit_fit_content,
    moz_fit_content,
    contain,
}

/// A value for the [minimum](https://drafts.csswg.org/css-sizing-3/#min-size-properties)
/// and [maximum](https://drafts.csswg.org/css-sizing-3/#max-size-properties) size properties,
/// e.g. `min-width` and `max-height`.
fn parseMaxSizeKeywordFn(i: *css.Parser): css.Result(MaxSize) {
    const IdentMap = bun.ComptimeStringMap(MaxSizeIdent, .{
        .{ "none", .none },
        .{ "min-content", .min_content },
        .{ "-webkit-min-content", .webkit_min_content },
        .{ "-moz-min-content", .moz_min_content },
        .{ "max-content", .max_content },
        .{ "-webkit-max-content", .webkit_max_content },
        .{ "-moz-max-content", .moz_max_content },
        .{ "stretch", .stretch },
        .{ "-webkit-fill-available", .webkit_fill_available },
        .{ "-moz-available", .moz_available },
        .{ "fit-content", .fit_content },
        .{ "-webkit-fit-content", .webkit_fit_content },
        .{ "-moz-fit-content", .moz_fit_content },
        .{ "contain", .contain },
    });

    const ident_res = i.expectIdent();
    if (ident_res == .err) return { err: ident_res.err };
    const ident = ident_res.result;
    const mapped = IdentMap.getASCIIICaseInsensitive(ident);
    if (mapped == null) return { err: i.newCustomError(css.ParserError.invalid_value) };
    return { result: switch (mapped.?) {
        .none => MaxSize.none,
        .min_content => MaxSize{ min_content: { none: true } },
        .webkit_min_content => MaxSize{ min_content: { webkit: true } },
        .moz_min_content => MaxSize{ min_content: { moz: true } },
        .max_content => MaxSize{ max_content: { none: true } },
        .webkit_max_content => MaxSize{ max_content: { webkit: true } },
        .moz_max_content => MaxSize{ max_content: { moz: true } },
        .stretch => MaxSize{ stretch: { none: true } },
        .webkit_fill_available => MaxSize{ stretch: { webkit: true } },
        .moz_available => MaxSize{ stretch: { moz: true } },
        .fit_content => MaxSize{ fit_content: { none: true } },
        .webkit_fit_content => MaxSize{ fit_content: { webkit: true } },
        .moz_fit_content => MaxSize{ fit_content: { moz: true } },
        .contain => MaxSize.contain,
    } };
}

fn parseMaxSize(input: *css.Parser): css.Result(MaxSize) {
    const res = input.tryParse(parseMaxSizeKeywordFn, {});
    if (res.isOk()) {
        return res;
    }

    if (v := input.tryParse(parseFitContent, {}).asValue()) {
        return { result: MaxSize{ fit_content_function: v } };
    }

    const lp_res = input.tryParse(LengthPercentage.parse, {});
    if (lp_res == .err) return { err: lp_res.err };
    return { result: MaxSize{ length_percentage: lp_res.result } };
}

fn toCssMaxSize(this_ms: *const MaxSize, dest: *css.Printer): css.PrintErr!void {
    switch (this_ms.*) {
        .none => dest.writeStr("none")?,
        .contain => dest.writeStr("contain")?,
        .min_content => |vp| {
            vp.toCss(dest)?;
            dest.writeStr("min-content")?;
        },
        .max_content => |vp| {
            vp.toCss(dest)?;
            dest.writeStr("max-content")?;
        },
        .fit_content => |vp| {
            vp.toCss(dest)?;
            dest.writeStr("fit-content")?;
        },
        .stretch => |vp| {
            if (vp == css.VendorPrefix{ .none = true }) {
                dest.writeStr("stretch")?;
            } else if (vp == css.VendorPrefix{ .webkit = true }) {
                dest.writeStr("-webkit-fill-available")?;
            } else if (vp == css.VendorPrefix{ .moz = true }) {
                dest.writeStr("-moz-available")?;
            } else {
                bun.unreachablePanic("Unexpected vendor prefixes", {});
            }
        },
        .fit_content_function => |l| {
            dest.writeStr("fit-content(")?;
            l.toCss(dest)?;
            dest.writeChar(')')?;
        },
        .length_percentage => |l| l.toCss(dest)?,
    }
}

pub union(enum) MaxSize {
    /// The `none` keyword.
    none: void,
    /// An explicit length or percentage.
    length_percentage: LengthPercentage,
    /// The `min-content` keyword.
    min_content: css.VendorPrefix,
    /// The `max-content` keyword.
    max_content: css.VendorPrefix,
    /// The `fit-content` keyword.
    fit_content: css.VendorPrefix,
    /// The `fit-content()` function.
    fit_content_function: LengthPercentage,
    /// The `stretch` keyword, or the `-webkit-fill-available` or `-moz-available` prefixed keywords.
    stretch: css.VendorPrefix,
    /// The `contain` keyword.
    contain: void,

    pub const parse = parseMaxSize;
    pub const toCss = toCssMaxSize;

    fn isCompatible(browsers: css.targets.Browsers): bool {
        const F = css.compat.Feature;
        return switch (_) {
            .length_percentage => |*l| l.isCompatible(browsers),
            .min_content => F.isCompatible(.min_content_size, browsers),
            .max_content => F.isCompatible(.max_content_size, browsers),
            .fit_content => F.isCompatible(.fit_content_size, browsers),
            .fit_content_function => |*l| F.isCompatible(F.fit_content_function_size, browsers) && l.isCompatible(browsers),
            .stretch => |*vp| blk: {
                const bits = vp.asBits();
                if (bits == css.VendorPrefix.NONE.asBits()) break :blk F.isCompatible(F.stretch_size, browsers);
                if (bits == css.VendorPrefix.WEBKIT.asBits()) break :blk F.isCompatible(F.webkit_fill_available_size, browsers);
                if (bits == css.VendorPrefix.MOZ.asBits()) break :blk F.isCompatible(F.moz_available_size, browsers);
                break :blk false;
            },
            .contain => false, // ??? no data in mdn
            .none => true,
        };
    }

    fn hasVendorPrefix(): bool {
        return switch (_) {
            .stretch, .min_content, .max_content, .fit_content => |vp| vp != css.VendorPrefix{ .none = true },
            else => false,
        };
    }

    fn deepClone(allocator: std.mem.Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }
}

/// A value for the [aspect-ratio](https://drafts.csswg.org/css-sizing-4/#aspect-ratio) property.
pub struct AspectRatio {
    /// The `auto` keyword.
    auto: bool,
    /// A preferred aspect ratio for the box, specified as width / height.
    ratio: Ratio?,

    static fn parse(input: *css.Parser): css.Result(AspectRatio) {
        const location = input.currentSourceLocation();
        let auto_res = input.tryParse(css.Parser.expectIdentMatching, .{"auto"});

        const ratio_res = input.tryParse(Ratio.parse, {});
        if (auto_res.isErr()) {
            auto_res = input.tryParse(css.Parser.expectIdentMatching, .{"auto"});
        }
        if (auto_res.isErr() && ratio_res.isErr()) {
            return { err: location.newCustomError(css.ParserError.invalid_value) };
        }

        return {
            result: AspectRatio{
                auto: auto_res.isOk(),
                ratio: ratio_res.asValue(),
            },
        };
    }

    fn toCss(dest: *css.Printer): css.PrintErr!void {
        if (_.auto) {
            dest.writeStr("auto")?;
        }

        if (*ratio := _.ratio) {
            if (_.auto) dest.writeChar(' ')?;
            ratio.toCss(dest)?;
        }
    }

    fn deepClone(allocator: std.mem.Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }
}

fn parseFitContent(input: *css.Parser): css.Result(LengthPercentage) {
    if (e := input.expectFunctionMatching("fit-content").asErr()) return { err: e };
    const void_val: void = undefined;
    return input.parseNestedBlock(LengthPercentage, void_val, css.voidWrap(LengthPercentage, LengthPercentage.parse));
}

@packed(u16) pub struct SizeProperty {
    width: bool = false,
    height: bool = false,
    @"min-width": bool = false,
    @"min-height": bool = false,
    @"max-width": bool = false,
    @"max-height": bool = false,
    @"block-size": bool = false,
    @"inline-size": bool = false,
    @"min-block-size": bool = false,
    @"min-inline-size": bool = false,
    @"max-block-size": bool = false,
    @"max-inline-size": bool = false,
    __unused: u4 = 0,

    static fn tryFromPropertyIdTag(property_id: PropertyIdTag): SizeProperty? {
        inline for (field of std.@"meta".fields(@This())) {
            if (comptime std.mem.eql(u8, field.name, "__unused")) continue;
            if (@intFromEnum(@field(PropertyIdTag, field.name)) == @intFromEnum(property_id)) {
                let ret: SizeProperty = {};
                @field(ret, field.name) = true;
                return ret;
            }
        }
        return null;
    }
}

pub struct SizeHandler {
    width: Size? = null,
    height: Size? = null,
    min_width: Size? = null,
    min_height: Size? = null,
    max_width: MaxSize? = null,
    max_height: MaxSize? = null,
    block_size: Size? = null,
    inline_size: Size? = null,
    min_block_size: Size? = null,
    min_inline_size: Size? = null,
    max_block_size: MaxSize? = null,
    max_inline_size: MaxSize? = null,
    has_any: bool = false,
    flushed_properties: SizeProperty = {},
    category: PropertyCategory = PropertyCategory.default(),

    const Feature = css.Feature;

    fn handleProperty(*_, property: *const Property, dest: *css.DeclarationList, context: *css.PropertyHandlerContext): bool {
        const logical_supported = !context.shouldCompileLogical(Feature.logical_size);

        switch (property.*) {
            .width => |*v| _.propertyHelper("width", Size, v, PropertyCategory.physical, dest, context),
            .height => |*v| _.propertyHelper("height", Size, v, PropertyCategory.physical, dest, context),
            .@"min-width" => |*v| _.propertyHelper("min_width", Size, v, PropertyCategory.physical, dest, context),
            .@"min-height" => |*v| _.propertyHelper("min_height", Size, v, PropertyCategory.physical, dest, context),
            .@"max-width" => |*v| _.propertyHelper("max_width", MaxSize, v, PropertyCategory.physical, dest, context),
            .@"max-height" => |*v| _.propertyHelper("max_height", MaxSize, v, PropertyCategory.physical, dest, context),
            .@"block-size" => |*v| _.propertyHelper("block_size", Size, v, PropertyCategory.logical, dest, context),
            .@"min-block-size" => |*v| _.propertyHelper("min_block_size", Size, v, PropertyCategory.logical, dest, context),
            .@"max-block-size" => |*v| _.propertyHelper("max_block_size", MaxSize, v, PropertyCategory.logical, dest, context),
            .@"inline-size" => |*v| _.propertyHelper("inline_size", Size, v, PropertyCategory.logical, dest, context),
            .@"min-inline-size" => |*v| _.propertyHelper("min_inline_size", Size, v, PropertyCategory.logical, dest, context),
            .@"max-inline-size" => |*v| _.propertyHelper("max_inline_size", MaxSize, v, PropertyCategory.logical, dest, context),
            .unparsed => |*unparsed| {
                switch (unparsed.property_id) {
                    .width, .height, .@"min-width", .@"max-width", .@"min-height", .@"max-height" => {
                        _.flush(dest, context);
                        bun.bits.insert(SizeProperty, &_.flushed_properties, SizeProperty.tryFromPropertyIdTag(std.meta.activeTag(unparsed.property_id)).?);
                        dest.append(context.allocator, property.deepClone(context.allocator)) catch unreachable;
                    },
                    .@"block-size" => _.logicalUnparsedHelper(property, unparsed, .height, logical_supported, dest, context),
                    .@"min-block-size" => _.logicalUnparsedHelper(property, unparsed, .@"min-height", logical_supported, dest, context),
                    .@"max-block-size" => _.logicalUnparsedHelper(property, unparsed, .@"max-height", logical_supported, dest, context),
                    .@"inline-size" => _.logicalUnparsedHelper(property, unparsed, .width, logical_supported, dest, context),
                    .@"min-inline-size" => _.logicalUnparsedHelper(property, unparsed, .@"min-width", logical_supported, dest, context),
                    .@"max-inline-size" => _.logicalUnparsedHelper(property, unparsed, .@"max-width", logical_supported, dest, context),
                    else => return false,
                }
            },
            else => return false,
        }

        return true;
    }

    inline fn logicalUnparsedHelper(*_, property: *const Property, unparsed: *const UnparsedProperty, comptime physical: PropertyIdTag, logical_supported: bool, dest: *css.DeclarationList, context: *css.PropertyHandlerContext) {
        _.flush(dest, context);
        if (logical_supported) {
            bun.bits.insert(SizeProperty, &_.flushed_properties, SizeProperty.tryFromPropertyIdTag(std.meta.activeTag(unparsed.property_id)).?);
            bun.handleOom(dest.append(context.allocator, property.deepClone(context.allocator)));
        } else {
            dest.append(context.allocator, Property{
                unparsed: unparsed.withPropertyId(
                    context.allocator,
                    @unionInit(PropertyId, @tagName(physical), undefined),
                ),
            }) catch e => bun.handleOom(e);
            @field(_.flushed_properties, @tagName(physical)) = true;
        }
    }

    inline fn propertyHelper(
        *_,
        comptime property: []const u8,
        comptime T: type,
        value: *const T,
        comptime category: PropertyCategory,
        dest: *css.DeclarationList,
        context: *css.PropertyHandlerContext,
    ) {
        // If the category changes betweet logical and physical,
        // or if the value contains syntax that isn't supported across all targets,
        // preserve the previous value as a fallback.

        let needs_flush = @field(PropertyCategory, @tagName(category)) != _.category;
        if (!needs_flush) {
            if (held := @field(_, property)) {
                if (browsers := context.targets.browsers) {
                    needs_flush = !value.isCompatible(browsers);
                } else {
                    // Only targets can tell which prefixed keyword is not needed.
                    needs_flush = held.hasVendorPrefix() || value.hasVendorPrefix();
                }
            }
        }
        if (needs_flush) {
            _.flush(dest, context);
        }

        @field(_, property) = value.deepClone(context.allocator);
        _.category = category;
        _.has_any = true;
    }

    fn flush(*_, dest: *css.DeclarationList, context: *css.PropertyHandlerContext) {
        if (!_.has_any) return;

        _.has_any = false;
        const logical_supported = !context.shouldCompileLogical(Feature.logical_size);

        _.flushPropertyHelper(PropertyIdTag.width, "width", Size, dest, context);
        _.flushPropertyHelper(PropertyIdTag.@"min-width", "min_width", Size, dest, context);
        _.flushPropertyHelper(PropertyIdTag.@"max-width", "max_width", MaxSize, dest, context);
        _.flushPropertyHelper(PropertyIdTag.height, "height", Size, dest, context);
        _.flushPropertyHelper(PropertyIdTag.@"min-height", "min_height", Size, dest, context);
        _.flushPropertyHelper(PropertyIdTag.@"max-height", "max_height", MaxSize, dest, context);
        _.flushLogicalHelper(PropertyIdTag.@"block-size", "block_size", PropertyIdTag.height, Size, logical_supported, dest, context);
        _.flushLogicalHelper(PropertyIdTag.@"min-block-size", "min_block_size", PropertyIdTag.@"min-height", Size, logical_supported, dest, context);
        _.flushLogicalHelper(PropertyIdTag.@"max-block-size", "max_block_size", PropertyIdTag.@"max-height", MaxSize, logical_supported, dest, context);
        _.flushLogicalHelper(PropertyIdTag.@"inline-size", "inline_size", PropertyIdTag.width, Size, logical_supported, dest, context);
        _.flushLogicalHelper(PropertyIdTag.@"min-inline-size", "min_inline_size", PropertyIdTag.@"min-width", Size, logical_supported, dest, context);
        _.flushLogicalHelper(PropertyIdTag.@"max-inline-size", "max_inline_size", PropertyIdTag.@"max-width", MaxSize, logical_supported, dest, context);
    }

    fn finalize(*_, dest: *css.DeclarationList, context: *css.PropertyHandlerContext) {
        _.flush(dest, context);
        _.flushed_properties = SizeProperty{};
    }

    inline fn flushPrefixHelper(
        *_,
        comptime property: PropertyIdTag,
        comptime SizeType: type,
        comptime feature: css.prefixes.Feature,
        dest: *css.DeclarationList,
        context: *css.PropertyHandlerContext,
    ) {
        if (!@field(_.flushed_properties, @tagName(property))) {
            const prefixes = context.targets.prefixes(css.VendorPrefix{ .none = true }, feature).difference(css.VendorPrefix{ .none = true });
            inline for (field of css.VendorPrefix.FIELDS) {
                if (@field(prefixes, field)) {
                    let prefix: css.VendorPrefix = {};
                    @field(prefix, field) = true;
                    dest.append(
                        context.allocator,
                        @unionInit(
                            Property,
                            @tagName(property),
                            @unionInit(SizeType, @tagName(feature), prefix),
                        ),
                    ) catch e => bun.handleOom(e);
                }
            }
        }
    }

    inline fn flushPropertyHelper(
        *_,
        comptime property: PropertyIdTag,
        comptime field: []const u8,
        comptime SizeType: type,
        dest: *css.DeclarationList,
        context: *css.PropertyHandlerContext,
    ) {
        if (val := bun.take(&@field(_, field))) {
            switch (val) {
                .stretch => |vp| {
                    if (vp == css.VendorPrefix{ .none = true }) {
                        _.flushPrefixHelper(property, SizeType, .stretch, dest, context);
                    }
                },
                .min_content => |vp| {
                    if (vp == css.VendorPrefix{ .none = true }) {
                        _.flushPrefixHelper(property, SizeType, .min_content, dest, context);
                    }
                },
                .max_content => |vp| {
                    if (vp == css.VendorPrefix{ .none = true }) {
                        _.flushPrefixHelper(property, SizeType, .max_content, dest, context);
                    }
                },
                .fit_content => |vp| {
                    if (vp == css.VendorPrefix{ .none = true }) {
                        _.flushPrefixHelper(property, SizeType, .fit_content, dest, context);
                    }
                },
                else => {},
            }
            bun.handleOom(dest.append(context.allocator, @unionInit(Property, @tagName(property), val.deepClone(context.allocator))));
            @field(_.flushed_properties, @tagName(property)) = true;
        }
    }

    inline fn flushLogicalHelper(
        *_,
        comptime property: PropertyIdTag,
        comptime field: []const u8,
        comptime physical: PropertyIdTag,
        comptime SizeType: type,
        logical_supported: bool,
        dest: *css.DeclarationList,
        context: *css.PropertyHandlerContext,
    ) {
        if (logical_supported) {
            _.flushPropertyHelper(property, field, SizeType, dest, context);
        } else {
            _.flushPropertyHelper(physical, field, SizeType, dest, context);
        }
    }
}

import bun from "bun";
const Allocator = std.mem.Allocator;
