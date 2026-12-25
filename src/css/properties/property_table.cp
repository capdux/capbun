// Source: bun-v1.5.0 src/css/properties/property_table.rs | Eco: decouple
//! CSS property table: PropertyIdTag, PropertyId, Property, and metadata rows.

import std from "std";

pub err PrintErr { FmtError, InvalidValue }

pub struct VendorPrefix {
    bits: u8 = 0,
    static const NONE: u8 = 1 << 0;
    static const WEBKIT: u8 = 1 << 1;
    static const MOZ: u8 = 1 << 2;
    static const MS: u8 = 1 << 3;
    static const O: u8 = 1 << 4;

    static fn empty(): VendorPrefix { return VendorPrefix{ bits: 0 }; }
    static fn none(): VendorPrefix { return VendorPrefix{ bits: VendorPrefix.NONE }; }
    static fn fromBits(b: u8): VendorPrefix { return VendorPrefix{ bits: b }; }

    fn isEmpty(): bool { return _.bits == 0; }
    fn contains(flag: u8): bool { return (_.bits & flag) == flag; }
    fn intersects(other: VendorPrefix): bool { return (_.bits & other.bits) != 0; }
    fn orNone(): VendorPrefix { return if (_.bits == 0) VendorPrefix.none() else _; }
    fn insert(*_, other: VendorPrefix) { _.bits |= other.bits; }

    static fn stripFrom(name: []const u8): StripResult {
        if (startsWithIgnoreCase(name, "-webkit-")) return StripResult{ prefix: VendorPrefix.fromBits(VendorPrefix.WEBKIT), rest: name[8..] };
        if (startsWithIgnoreCase(name, "-moz-")) return StripResult{ prefix: VendorPrefix.fromBits(VendorPrefix.MOZ), rest: name[5..] };
        if (startsWithIgnoreCase(name, "-ms-")) return StripResult{ prefix: VendorPrefix.fromBits(VendorPrefix.MS), rest: name[4..] };
        if (startsWithIgnoreCase(name, "-o-")) return StripResult{ prefix: VendorPrefix.fromBits(VendorPrefix.O), rest: name[3..] };
        return StripResult{ prefix: VendorPrefix.none(), rest: name };
    }

    fn toCss(dest: *Printer): void!PrintErr {
        if (_.bits == VendorPrefix.WEBKIT) { dest.writeStr("-webkit-")?; }
        else if (_.bits == VendorPrefix.MOZ) { dest.writeStr("-moz-")?; }
        else if (_.bits == VendorPrefix.MS) { dest.writeStr("-ms-")?; }
        else if (_.bits == VendorPrefix.O) { dest.writeStr("-o-")?; }
    }
}

pub struct StripResult { prefix: VendorPrefix, rest: []const u8 }
pub enum CSSWideKeyword { Initial, Inherit, Unset, Revert, RevertLayer }

pub struct CustomPropertyName {
    raw: []const u8 = "",
    is_custom: bool = false,

    static fn empty(): CustomPropertyName { return CustomPropertyName{ raw: "", is_custom: false }; }
    static fn fromStr(name: []const u8): CustomPropertyName {
        const custom = name.len >= 2 && name[0] == '-' && name[1] == '-';
        return CustomPropertyName{ raw: name, is_custom: custom };
    }
    fn asStr(): []const u8 { return _.raw; }
    fn eql(other: CustomPropertyName): bool { return _.is_custom == other.is_custom && std.mem.eql(u8, _.raw, other.raw); }
    fn toCss(dest: *Printer): void!PrintErr { dest.serializeIdentifier(_.raw)?; }
}

pub struct Targets {
    browsers: u32 = 0,
    fn prefixes(pre: VendorPrefix, feature_tag: PropertyIdTag): VendorPrefix { * = feature_tag; return pre; }
}

pub struct Printer {
    minify: bool = false,
    written: usize = 0,

    fn writeChar(*_, ch: u8): void!PrintErr { * = ch; _.written += 1; }
    fn writeStr(*_, s: []const u8): void!PrintErr { _.written += s.len; }
    fn serializeIdentifier(*_, s: []const u8): void!PrintErr { _.written += s.len; }
    fn delim(*_, ch: u8, ws_before: bool): void!PrintErr {
        if (ws_before && !_.minify) _.written += 1;
        * = ch;
        _.written += 1;
        if (!_.minify) _.written += 1;
    }
    fn whitespace(*_): void!PrintErr { if (!_.minify) _.written += 1; }
    fn newline(*_): void!PrintErr { if (!_.minify) _.written += 1; }
    fn bytesWritten(): usize { return _.written; }
}

/// Discriminant-only tag for `Property` / `PropertyId` (`composes` conflict order).
pub enum PropertyIdTag: u16 {
    BackgroundColor, BackgroundImage, BackgroundPositionX, BackgroundPositionY,
    BackgroundPosition, BackgroundSize, BackgroundRepeat, BackgroundAttachment,
    BackgroundClip, BackgroundOrigin, Background,
    BoxShadow, Opacity, Color, Display, Visibility,
    Width, Height, MinWidth, MinHeight, MaxWidth, MaxHeight,
    BlockSize, InlineSize, MinBlockSize, MinInlineSize, MaxBlockSize, MaxInlineSize,
    BoxSizing, AspectRatio,
    Overflow, OverflowX, OverflowY, TextOverflow,
    Position, Top, Bottom, Left, Right,
    InsetBlockStart, InsetBlockEnd, InsetInlineStart, InsetInlineEnd, InsetBlock, InsetInline, Inset,
    BorderSpacing,
    BorderTopColor, BorderBottomColor, BorderLeftColor, BorderRightColor,
    BorderBlockStartColor, BorderBlockEndColor, BorderInlineStartColor, BorderInlineEndColor,
    BorderTopStyle, BorderBottomStyle, BorderLeftStyle, BorderRightStyle,
    BorderBlockStartStyle, BorderBlockEndStyle, BorderInlineStartStyle, BorderInlineEndStyle,
    BorderTopWidth, BorderBottomWidth, BorderLeftWidth, BorderRightWidth,
    BorderBlockStartWidth, BorderBlockEndWidth, BorderInlineStartWidth, BorderInlineEndWidth,
    BorderTopLeftRadius, BorderTopRightRadius, BorderBottomLeftRadius, BorderBottomRightRadius,
    BorderStartStartRadius, BorderStartEndRadius, BorderEndStartRadius, BorderEndEndRadius, BorderRadius,
    BorderImageSource, BorderImageOutset, BorderImageRepeat, BorderImageWidth, BorderImageSlice, BorderImage,
    BorderColor, BorderStyle, BorderWidth,
    BorderBlockColor, BorderBlockStyle, BorderBlockWidth,
    BorderInlineColor, BorderInlineStyle, BorderInlineWidth,
    Border, BorderTop, BorderBottom, BorderLeft, BorderRight,
    BorderBlock, BorderBlockStart, BorderBlockEnd, BorderInline, BorderInlineStart, BorderInlineEnd,
    Outline, OutlineColor, OutlineStyle, OutlineWidth,
    FlexDirection, FlexWrap, FlexFlow, FlexGrow, FlexShrink, FlexBasis, Flex, Order,
    AlignContent, JustifyContent, PlaceContent, AlignSelf, JustifySelf, PlaceSelf,
    AlignItems, JustifyItems, PlaceItems, RowGap, ColumnGap, Gap,
    BoxOrient, BoxDirection, BoxOrdinalGroup, BoxAlign, BoxFlex, BoxFlexGroup, BoxPack, BoxLines,
    FlexPack, FlexOrder, FlexAlign, FlexItemAlign, FlexLinePack, FlexPositive, FlexNegative, FlexPreferredSize,
    MarginTop, MarginBottom, MarginLeft, MarginRight,
    MarginBlockStart, MarginBlockEnd, MarginInlineStart, MarginInlineEnd, MarginBlock, MarginInline, Margin,
    PaddingTop, PaddingBottom, PaddingLeft, PaddingRight,
    PaddingBlockStart, PaddingBlockEnd, PaddingInlineStart, PaddingInlineEnd, PaddingBlock, PaddingInline, Padding,
    ScrollMarginTop, ScrollMarginBottom, ScrollMarginLeft, ScrollMarginRight,
    ScrollMarginBlockStart, ScrollMarginBlockEnd, ScrollMarginInlineStart, ScrollMarginInlineEnd,
    ScrollMarginBlock, ScrollMarginInline, ScrollMargin,
    ScrollPaddingTop, ScrollPaddingBottom, ScrollPaddingLeft, ScrollPaddingRight,
    ScrollPaddingBlockStart, ScrollPaddingBlockEnd, ScrollPaddingInlineStart, ScrollPaddingInlineEnd,
    ScrollPaddingBlock, ScrollPaddingInline, ScrollPadding,
    FontWeight, FontSize, FontStretch, FontFamily, FontStyle, FontVariantCaps, LineHeight, Font,
    TransitionProperty, TransitionDuration, TransitionDelay, TransitionTimingFunction, Transition,
    Animation, AnimationName,
    Transform, TransformOrigin, TransformStyle, TransformBox,
    BackfaceVisibility, Perspective, PerspectiveOrigin, Translate, Rotate, Scale,
    TextDecorationColor, TextEmphasisColor, TextShadow, Direction,
    Composes,
    MaskImage, MaskMode, MaskRepeat, MaskPositionX, MaskPositionY, MaskPosition,
    MaskClip, MaskOrigin, MaskSize, MaskComposite, MaskType, Mask,
    MaskBorderSource, MaskBorderMode, MaskBorderSlice, MaskBorderWidth, MaskBorderOutset, MaskBorderRepeat, MaskBorder,
    WebKitMaskComposite, MaskSourceType, MaskBoxImage, MaskBoxImageSource,
    MaskBoxImageSlice, MaskBoxImageWidth, MaskBoxImageOutset, MaskBoxImageRepeat,
    ColorScheme,
    ViewTransitionName, ViewTransitionClass, ViewTransitionGroup,
    All, Unparsed, Custom,

    fn cssName(): []const u8 {
        if (_ == .All) return "all";
        if (_ == .Unparsed) return "unparsed";
        if (_ == .Custom) return "custom";
        const idx: usize = @intFromEnum(_);
        if (idx < PROPERTY_ROWS.len) return PROPERTY_ROWS[idx].css_name;
        return "custom";
    }

    fn hasPrefix(): bool {
        const idx: usize = @intFromEnum(_);
        return idx < PROPERTY_ROWS.len && PROPERTY_ROWS[idx].has_prefix;
    }

    fn prefixFeature(): PropertyIdTag? {
        const idx: usize = @intFromEnum(_);
        if (idx >= PROPERTY_ROWS.len) return null;
        const row = PROPERTY_ROWS[idx];
        if (!row.has_prefix || row.legacy) return null;
        return _;
    }

    fn isNonNegative(): bool {
        const idx: usize = @intFromEnum(_);
        return idx < PROPERTY_ROWS.len && PROPERTY_ROWS[idx].non_negative;
    }
}

pub struct PropertyRow {
    css_name: []const u8,
    tag: PropertyIdTag,
    allowed_prefixes: u8 = VendorPrefix.NONE,
    has_prefix: bool = false,
    legacy: bool = false,
    non_negative: bool = false,
}

const VP_N: u8 = VendorPrefix.NONE;
const VP_W: u8 = VendorPrefix.WEBKIT;
const VP_M: u8 = VendorPrefix.MOZ;
const VP_MS: u8 = VendorPrefix.MS;
const VP_O: u8 = VendorPrefix.O;

fn rowPlain(n: []const u8, t: PropertyIdTag): PropertyRow { return PropertyRow{ css_name: n, tag: t }; }
fn rowNonNeg(n: []const u8, t: PropertyIdTag): PropertyRow { return PropertyRow{ css_name: n, tag: t, non_negative: true }; }
fn rowPref(n: []const u8, t: PropertyIdTag, p: u8): PropertyRow { return PropertyRow{ css_name: n, tag: t, allowed_prefixes: VP_N | p, has_prefix: true }; }
fn rowPrefNN(n: []const u8, t: PropertyIdTag, p: u8): PropertyRow { return PropertyRow{ css_name: n, tag: t, allowed_prefixes: VP_N | p, has_prefix: true, non_negative: true }; }
fn rowLegacy(n: []const u8, t: PropertyIdTag, p: u8): PropertyRow { return PropertyRow{ css_name: n, tag: t, allowed_prefixes: VP_N | p, has_prefix: true, legacy: true }; }

pub const PROPERTY_ROWS = [
    rowPlain("background-color", .BackgroundColor),
    rowPlain("background-image", .BackgroundImage),
    rowPlain("background-position-x", .BackgroundPositionX),
    rowPlain("background-position-y", .BackgroundPositionY),
    rowPlain("background-position", .BackgroundPosition),
    rowPlain("background-size", .BackgroundSize),
    rowPlain("background-repeat", .BackgroundRepeat),
    rowPlain("background-attachment", .BackgroundAttachment),
    rowPref("background-clip", .BackgroundClip, VP_W | VP_M),
    rowPlain("background-origin", .BackgroundOrigin),
    rowPlain("background", .Background),

    rowPref("box-shadow", .BoxShadow, VP_W | VP_M),
    rowPlain("opacity", .Opacity),
    rowPlain("color", .Color),
    rowPlain("display", .Display),
    rowPlain("visibility", .Visibility),

    rowPlain("width", .Width),
    rowPlain("height", .Height),
    rowPlain("min-width", .MinWidth),
    rowPlain("min-height", .MinHeight),
    rowPlain("max-width", .MaxWidth),
    rowPlain("max-height", .MaxHeight),
    rowPlain("block-size", .BlockSize),
    rowPlain("inline-size", .InlineSize),
    rowPlain("min-block-size", .MinBlockSize),
    rowPlain("min-inline-size", .MinInlineSize),
    rowPlain("max-block-size", .MaxBlockSize),
    rowPlain("max-inline-size", .MaxInlineSize),
    rowPref("box-sizing", .BoxSizing, VP_W | VP_M),
    rowPlain("aspect-ratio", .AspectRatio),

    rowPlain("overflow", .Overflow),
    rowPlain("overflow-x", .OverflowX),
    rowPlain("overflow-y", .OverflowY),
    rowPref("text-overflow", .TextOverflow, VP_O),

    rowPlain("position", .Position),
    rowPlain("top", .Top),
    rowPlain("bottom", .Bottom),
    rowPlain("left", .Left),
    rowPlain("right", .Right),
    rowPlain("inset-block-start", .InsetBlockStart),
    rowPlain("inset-block-end", .InsetBlockEnd),
    rowPlain("inset-inline-start", .InsetInlineStart),
    rowPlain("inset-inline-end", .InsetInlineEnd),
    rowPlain("inset-block", .InsetBlock),
    rowPlain("inset-inline", .InsetInline),
    rowPlain("inset", .Inset),

    rowPlain("border-spacing", .BorderSpacing),
    rowPlain("border-top-color", .BorderTopColor),
    rowPlain("border-bottom-color", .BorderBottomColor),
    rowPlain("border-left-color", .BorderLeftColor),
    rowPlain("border-right-color", .BorderRightColor),
    rowPlain("border-block-start-color", .BorderBlockStartColor),
    rowPlain("border-block-end-color", .BorderBlockEndColor),
    rowPlain("border-inline-start-color", .BorderInlineStartColor),
    rowPlain("border-inline-end-color", .BorderInlineEndColor),

    rowPlain("border-top-style", .BorderTopStyle),
    rowPlain("border-bottom-style", .BorderBottomStyle),
    rowPlain("border-left-style", .BorderLeftStyle),
    rowPlain("border-right-style", .BorderRightStyle),
    rowPlain("border-block-start-style", .BorderBlockStartStyle),
    rowPlain("border-block-end-style", .BorderBlockEndStyle),
    rowPlain("border-inline-start-style", .BorderInlineStartStyle),
    rowPlain("border-inline-end-style", .BorderInlineEndStyle),

    rowNonNeg("border-top-width", .BorderTopWidth),
    rowNonNeg("border-bottom-width", .BorderBottomWidth),
    rowNonNeg("border-left-width", .BorderLeftWidth),
    rowNonNeg("border-right-width", .BorderRightWidth),
    rowNonNeg("border-block-start-width", .BorderBlockStartWidth),
    rowNonNeg("border-block-end-width", .BorderBlockEndWidth),
    rowNonNeg("border-inline-start-width", .BorderInlineStartWidth),
    rowNonNeg("border-inline-end-width", .BorderInlineEndWidth),

    rowPrefNN("border-top-left-radius", .BorderTopLeftRadius, VP_W | VP_M),
    rowPrefNN("border-top-right-radius", .BorderTopRightRadius, VP_W | VP_M),
    rowPrefNN("border-bottom-left-radius", .BorderBottomLeftRadius, VP_W | VP_M),
    rowPrefNN("border-bottom-right-radius", .BorderBottomRightRadius, VP_W | VP_M),
    rowNonNeg("border-start-start-radius", .BorderStartStartRadius),
    rowNonNeg("border-start-end-radius", .BorderStartEndRadius),
    rowNonNeg("border-end-start-radius", .BorderEndStartRadius),
    rowNonNeg("border-end-end-radius", .BorderEndEndRadius),
    rowPref("border-radius", .BorderRadius, VP_W | VP_M),

    rowPlain("border-image-source", .BorderImageSource),
    rowPlain("border-image-outset", .BorderImageOutset),
    rowPlain("border-image-repeat", .BorderImageRepeat),
    rowPlain("border-image-width", .BorderImageWidth),
    rowPlain("border-image-slice", .BorderImageSlice),
    rowPref("border-image", .BorderImage, VP_W | VP_M | VP_O),

    rowPlain("border-color", .BorderColor),
    rowPlain("border-style", .BorderStyle),
    rowNonNeg("border-width", .BorderWidth),
    rowPlain("border-block-color", .BorderBlockColor),
    rowPlain("border-block-style", .BorderBlockStyle),
    rowNonNeg("border-block-width", .BorderBlockWidth),
    rowPlain("border-inline-color", .BorderInlineColor),
    rowPlain("border-inline-style", .BorderInlineStyle),
    rowNonNeg("border-inline-width", .BorderInlineWidth),

    rowPlain("border", .Border),
    rowPlain("border-top", .BorderTop),
    rowPlain("border-bottom", .BorderBottom),
    rowPlain("border-left", .BorderLeft),
    rowPlain("border-right", .BorderRight),
    rowPlain("border-block", .BorderBlock),
    rowPlain("border-block-start", .BorderBlockStart),
    rowPlain("border-block-end", .BorderBlockEnd),
    rowPlain("border-inline", .BorderInline),
    rowPlain("border-inline-start", .BorderInlineStart),
    rowPlain("border-inline-end", .BorderInlineEnd),

    rowPlain("outline", .Outline),
    rowPlain("outline-color", .OutlineColor),
    rowPlain("outline-style", .OutlineStyle),
    rowNonNeg("outline-width", .OutlineWidth),

    rowPref("flex-direction", .FlexDirection, VP_W | VP_MS),
    rowPref("flex-wrap", .FlexWrap, VP_W | VP_MS),
    rowPref("flex-flow", .FlexFlow, VP_W | VP_MS),
    rowPref("flex-grow", .FlexGrow, VP_W),
    rowPref("flex-shrink", .FlexShrink, VP_W),
    rowPrefNN("flex-basis", .FlexBasis, VP_W),
    rowPrefNN("flex", .Flex, VP_W | VP_MS),
    rowPref("order", .Order, VP_W),

    rowPref("align-content", .AlignContent, VP_W),
    rowPref("justify-content", .JustifyContent, VP_W),
    rowPlain("place-content", .PlaceContent),
    rowPref("align-self", .AlignSelf, VP_W),
    rowPlain("justify-self", .JustifySelf),
    rowPlain("place-self", .PlaceSelf),
    rowPref("align-items", .AlignItems, VP_W),
    rowPlain("justify-items", .JustifyItems),
    rowPlain("place-items", .PlaceItems),
    rowNonNeg("row-gap", .RowGap),
    rowNonNeg("column-gap", .ColumnGap),
    rowNonNeg("gap", .Gap),

    rowLegacy("box-orient", .BoxOrient, VP_W | VP_M),
    rowLegacy("box-direction", .BoxDirection, VP_W | VP_M),
    rowLegacy("box-ordinal-group", .BoxOrdinalGroup, VP_W | VP_M),
    rowLegacy("box-align", .BoxAlign, VP_W | VP_M),
    rowLegacy("box-flex", .BoxFlex, VP_W | VP_M),
    rowLegacy("box-flex-group", .BoxFlexGroup, VP_W),
    rowLegacy("box-pack", .BoxPack, VP_W | VP_M),
    rowLegacy("box-lines", .BoxLines, VP_W | VP_M),

    rowLegacy("flex-pack", .FlexPack, VP_MS),
    rowLegacy("flex-order", .FlexOrder, VP_MS),
    rowLegacy("flex-align", .FlexAlign, VP_MS),
    rowLegacy("flex-item-align", .FlexItemAlign, VP_MS),
    rowLegacy("flex-line-pack", .FlexLinePack, VP_MS),
    rowLegacy("flex-positive", .FlexPositive, VP_MS),
    rowLegacy("flex-negative", .FlexNegative, VP_MS),
    rowLegacy("flex-preferred-size", .FlexPreferredSize, VP_MS),

    rowPlain("margin-top", .MarginTop),
    rowPlain("margin-bottom", .MarginBottom),
    rowPlain("margin-left", .MarginLeft),
    rowPlain("margin-right", .MarginRight),
    rowPlain("margin-block-start", .MarginBlockStart),
    rowPlain("margin-block-end", .MarginBlockEnd),
    rowPlain("margin-inline-start", .MarginInlineStart),
    rowPlain("margin-inline-end", .MarginInlineEnd),
    rowPlain("margin-block", .MarginBlock),
    rowPlain("margin-inline", .MarginInline),
    rowPlain("margin", .Margin),

    rowNonNeg("padding-top", .PaddingTop),
    rowNonNeg("padding-bottom", .PaddingBottom),
    rowNonNeg("padding-left", .PaddingLeft),
    rowNonNeg("padding-right", .PaddingRight),
    rowNonNeg("padding-block-start", .PaddingBlockStart),
    rowNonNeg("padding-block-end", .PaddingBlockEnd),
    rowNonNeg("padding-inline-start", .PaddingInlineStart),
    rowNonNeg("padding-inline-end", .PaddingInlineEnd),
    rowNonNeg("padding-block", .PaddingBlock),
    rowNonNeg("padding-inline", .PaddingInline),
    rowNonNeg("padding", .Padding),

    rowPlain("scroll-margin-top", .ScrollMarginTop),
    rowPlain("scroll-margin-bottom", .ScrollMarginBottom),
    rowPlain("scroll-margin-left", .ScrollMarginLeft),
    rowPlain("scroll-margin-right", .ScrollMarginRight),
    rowPlain("scroll-margin-block-start", .ScrollMarginBlockStart),
    rowPlain("scroll-margin-block-end", .ScrollMarginBlockEnd),
    rowPlain("scroll-margin-inline-start", .ScrollMarginInlineStart),
    rowPlain("scroll-margin-inline-end", .ScrollMarginInlineEnd),
    rowPlain("scroll-margin-block", .ScrollMarginBlock),
    rowPlain("scroll-margin-inline", .ScrollMarginInline),
    rowPlain("scroll-margin", .ScrollMargin),

    rowPlain("scroll-padding-top", .ScrollPaddingTop),
    rowPlain("scroll-padding-bottom", .ScrollPaddingBottom),
    rowPlain("scroll-padding-left", .ScrollPaddingLeft),
    rowPlain("scroll-padding-right", .ScrollPaddingRight),
    rowPlain("scroll-padding-block-start", .ScrollPaddingBlockStart),
    rowPlain("scroll-padding-block-end", .ScrollPaddingBlockEnd),
    rowPlain("scroll-padding-inline-start", .ScrollPaddingInlineStart),
    rowPlain("scroll-padding-inline-end", .ScrollPaddingInlineEnd),
    rowPlain("scroll-padding-block", .ScrollPaddingBlock),
    rowPlain("scroll-padding-inline", .ScrollPaddingInline),
    rowPlain("scroll-padding", .ScrollPadding),

    rowPlain("font-weight", .FontWeight),
    rowNonNeg("font-size", .FontSize),
    rowPlain("font-stretch", .FontStretch),
    rowPlain("font-family", .FontFamily),
    rowPlain("font-style", .FontStyle),
    rowPlain("font-variant-caps", .FontVariantCaps),
    rowPlain("line-height", .LineHeight),
    rowPlain("font", .Font),

    rowPref("transition-property", .TransitionProperty, VP_W | VP_M | VP_MS),
    rowPref("transition-duration", .TransitionDuration, VP_W | VP_M | VP_MS),
    rowPref("transition-delay", .TransitionDelay, VP_W | VP_M | VP_MS),
    rowPref("transition-timing-function", .TransitionTimingFunction, VP_W | VP_M | VP_MS),
    rowPref("transition", .Transition, VP_W | VP_M | VP_MS),

    rowPref("animation", .Animation, VP_W | VP_M | VP_MS | VP_O),
    rowPref("animation-name", .AnimationName, VP_W | VP_M | VP_MS | VP_O),

    rowPref("transform", .Transform, VP_W | VP_M | VP_MS | VP_O),
    rowPref("transform-origin", .TransformOrigin, VP_W | VP_M | VP_MS | VP_O),
    rowPref("transform-style", .TransformStyle, VP_W | VP_M),
    rowPlain("transform-box", .TransformBox),
    rowPref("backface-visibility", .BackfaceVisibility, VP_W | VP_M),
    rowPref("perspective", .Perspective, VP_W | VP_M),
    rowPref("perspective-origin", .PerspectiveOrigin, VP_W | VP_M),
    rowPlain("translate", .Translate),
    rowPlain("rotate", .Rotate),
    rowPlain("scale", .Scale),

    rowPref("text-decoration-color", .TextDecorationColor, VP_W | VP_M),
    rowPref("text-emphasis-color", .TextEmphasisColor, VP_W),
    rowPlain("text-shadow", .TextShadow),
    rowPlain("direction", .Direction),

    rowPlain("composes", .Composes),

    rowPref("mask-image", .MaskImage, VP_W),
    rowPlain("mask-mode", .MaskMode),
    rowPref("mask-repeat", .MaskRepeat, VP_W),
    rowPlain("mask-position-x", .MaskPositionX),
    rowPlain("mask-position-y", .MaskPositionY),
    rowPref("mask-position", .MaskPosition, VP_W),
    rowPref("mask-clip", .MaskClip, VP_W),
    rowPref("mask-origin", .MaskOrigin, VP_W),
    rowPref("mask-size", .MaskSize, VP_W),
    rowPlain("mask-composite", .MaskComposite),
    rowPlain("mask-type", .MaskType),
    rowPref("mask", .Mask, VP_W),

    rowPlain("mask-border-source", .MaskBorderSource),
    rowPlain("mask-border-mode", .MaskBorderMode),
    rowPlain("mask-border-slice", .MaskBorderSlice),
    rowPlain("mask-border-width", .MaskBorderWidth),
    rowPlain("mask-border-outset", .MaskBorderOutset),
    rowPlain("mask-border-repeat", .MaskBorderRepeat),
    rowPlain("mask-border", .MaskBorder),

    rowPlain("-webkit-mask-composite", .WebKitMaskComposite),
    rowLegacy("mask-source-type", .MaskSourceType, VP_W),
    rowLegacy("mask-box-image", .MaskBoxImage, VP_W),
    rowLegacy("mask-box-image-source", .MaskBoxImageSource, VP_W),
    rowLegacy("mask-box-image-slice", .MaskBoxImageSlice, VP_W),
    rowLegacy("mask-box-image-width", .MaskBoxImageWidth, VP_W),
    rowLegacy("mask-box-image-outset", .MaskBoxImageOutset, VP_W),
    rowLegacy("mask-box-image-repeat", .MaskBoxImageRepeat, VP_W),

    rowPlain("color-scheme", .ColorScheme),

    rowPlain("view-transition-name", .ViewTransitionName),
    rowPlain("view-transition-class", .ViewTransitionClass),
    rowPlain("view-transition-group", .ViewTransitionGroup),
];

/// A property name and, if it can have one, the vendor prefix it is written with.
pub struct PropertyId {
    tag_val: PropertyIdTag,
    prefix_val: VendorPrefix = VendorPrefix.empty(),
    custom_name: CustomPropertyName = CustomPropertyName.empty(),

    static fn fromTag(t: PropertyIdTag, pre: VendorPrefix): PropertyId {
        return PropertyId{
            tag_val: t,
            prefix_val: if (t.hasPrefix()) pre else VendorPrefix.empty(),
            custom_name: CustomPropertyName.empty(),
        };
    }

    static fn custom(name: CustomPropertyName): PropertyId {
        return PropertyId{ tag_val: .Custom, prefix_val: VendorPrefix.empty(), custom_name: name };
    }

    fn tag(): PropertyIdTag { return _.tag_val; }

    /// The name without a vendor prefix.
    fn cssName(): []const u8 {
        if (_.tag_val == .Custom) return _.custom_name.asStr();
        return _.tag_val.cssName();
    }

    /// Empty for a property that has no prefixed form.
    fn prefix(): VendorPrefix { return if (_.tag_val.hasPrefix()) _.prefix_val else VendorPrefix.empty(); }

    fn withPrefix(pre: VendorPrefix): PropertyId {
        let id = _;
        if (id.tag_val.hasPrefix()) id.prefix_val = pre;
        return id;
    }

    fn addPrefix(*_, pre: VendorPrefix) {
        if (_.tag_val.hasPrefix()) _.prefix_val.insert(pre);
    }

    fn setPrefixesForTargets(*_, targets: Targets) {
        if (feature := _.tag_val.prefixFeature()) { _.prefix_val = targets.prefixes(_.prefix_val, feature); }
    }

    fn eql(other: PropertyId): bool {
        if (_.tag_val == .Custom && other.tag_val == .Custom) return _.custom_name.eql(other.custom_name);
        return _.tag_val == other.tag_val && _.prefix().bits == other.prefix().bits;
    }

    fn hash(): u64 {
        let h: u64 = 14695981039346656037;
        const t: u16 = @intFromEnum(_.tag_val);
        h = (h ^ u64(t)) *% 1099511628211;
        if (_.tag_val == .Custom) {
            for (b of _.custom_name.asStr()) { h = (h ^ u64(b)) *% 1099511628211; }
        }
        return h;
    }

    fn deepClone(): PropertyId { return _; }

    static fn fromNameAndPrefix(prop_name: []const u8, pre: VendorPrefix): PropertyId? {
        for (row of PROPERTY_ROWS) {
            if (eqlIgnoreCaseAscii(row.css_name, prop_name)) {
                if ((row.allowed_prefixes & pre.bits) != 0) return PropertyId.fromTag(row.tag, pre);
                return null;
            }
        }
        if (pre.bits == VendorPrefix.NONE && eqlIgnoreCaseAscii("all", prop_name)) {
            return PropertyId.fromTag(.All, VendorPrefix.empty());
        }
        return null;
    }

    static fn fromString(prop_name: []const u8): PropertyId {
        if (prop_name.len >= 2 && prop_name[0] == '-' && prop_name[1] == '-') {
            return PropertyId.custom(CustomPropertyName.fromStr(prop_name));
        }
        const stripped = VendorPrefix.stripFrom(prop_name);
        if (id := PropertyId.fromNameAndPrefix(stripped.rest, stripped.prefix)) return id;
        return PropertyId.custom(CustomPropertyName.fromStr(prop_name));
    }

    fn toCss(dest: *Printer): void!PrintErr {
        const nm = _.cssName();
        const pref = _.prefix().orNone();
        const flags = [VendorPrefix.WEBKIT, VendorPrefix.MOZ, VendorPrefix.MS, VendorPrefix.O, VendorPrefix.NONE];
        let first = true;
        for (flag of flags) {
            if (!pref.contains(flag)) continue;
            if (!first) { dest.delim(',', false)?; }
            first = false;
            VendorPrefix.fromBits(flag).toCss(dest)?;
            if (_.tag_val == .Custom) { dest.serializeIdentifier(nm)?; } else { dest.writeStr(nm)?; }
        }
    }
}

/// A parsed declaration value.
pub struct Property {
    id: PropertyId,
    variant: PropertyIdTag,
    raw_value: []const u8 = "",
    always_valid: bool = true,
    has_var_or_env: bool = false,

    static fn parsed(id: PropertyId, raw_value: []const u8): Property {
        return Property{ id: id, variant: id.tag(), raw_value: raw_value, always_valid: true, has_var_or_env: false };
    }
    static fn unparsed(id: PropertyId, raw_value: []const u8, always_valid: bool): Property {
        return Property{ id: id, variant: .Unparsed, raw_value: raw_value, always_valid: always_valid, has_var_or_env: false };
    }
    static fn custom(name: CustomPropertyName, raw_value: []const u8, has_var: bool): Property {
        return Property{ id: PropertyId.custom(name), variant: .Custom, raw_value: raw_value, always_valid: false, has_var_or_env: has_var };
    }

    fn propertyId(): PropertyId { return _.id; }
    fn variantTag(): PropertyIdTag { return _.variant; }
    fn isAll(): bool { return eqlIgnoreCaseAscii(_.id.cssName(), "all"); }
    fn isAnyKeyword(kw: []const u8): bool { return eqlIgnoreCaseAscii(_.raw_value, kw); }

    /// An `all` with a value that browsers take.
    fn resetsAll(): bool {
        if (!_.isAll()) return false;
        if (_.variant == .Custom) {
            return _.has_var_or_env
                || _.isAnyKeyword("initial") || _.isAnyKeyword("inherit")
                || _.isAnyKeyword("unset") || _.isAnyKeyword("revert")
                || _.isAnyKeyword("revert-layer") || _.isAnyKeyword("revert-rule");
        }
        return true;
    }

    fn eql(other: Property): bool {
        return _.variant == other.variant && _.id.eql(other.id) && std.mem.eql(u8, _.raw_value, other.raw_value);
    }

    fn deepClone(): Property { return _; }

    fn toCss(dest: *Printer, important: bool): void!PrintErr {
        if (_.variant == .Custom) {
            _.id.custom_name.toCss(dest)?;
            _.afterNameToCss(dest, important)?;
            return;
        }
        const nm = _.id.cssName();
        const pref = _.id.prefix().orNone();
        const flags = [VendorPrefix.WEBKIT, VendorPrefix.MOZ, VendorPrefix.MS, VendorPrefix.O, VendorPrefix.NONE];
        let first = true;
        for (flag of flags) {
            if (!pref.contains(flag)) continue;
            if (!first) { dest.writeChar(';')?; dest.newline()?; }
            first = false;
            VendorPrefix.fromBits(flag).toCss(dest)?;
            dest.writeStr(nm)?;
            _.afterNameToCss(dest, important)?;
        }
    }

    fn afterNameToCss(dest: *Printer, important: bool): void!PrintErr {
        dest.delim(':', false)?;
        dest.writeStr(_.raw_value)?;
        if (important) { dest.whitespace()?; dest.writeStr("!important")?; }
    }
}

pub fn eqlIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (std.ascii.toLower(a[i]) != std.ascii.toLower(b[i])) return false;
    }
    return true;
}

pub fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return eqlIgnoreCaseAscii(haystack[0..prefix.len], prefix);
}
