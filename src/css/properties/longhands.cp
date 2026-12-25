// Source: bun-v1.5.0 src/css/properties/longhands.rs | Eco: decouple
//! A set of the longhands that an `@supports` rule with a color fallback can set.

import pt from "./property_table.cp";

const Property = pt.Property;
const PropertyId = pt.PropertyId;
const PropertyIdTag = pt.PropertyIdTag;
const VendorPrefix = pt.VendorPrefix;

const BORDER_COLOR_BIT: u64 = 0x000F;
const BORDER_WIDTH_BIT: u64 = 0x00F0;
const BORDER_STYLE_BIT: u64 = 0x0F00;
const BORDER_BLOCK_COLOR: u64 = 0x003000;
const BORDER_INLINE_COLOR: u64 = 0x00C000;
const BORDER_BLOCK_WIDTH: u64 = 0x030000;
const BORDER_INLINE_WIDTH: u64 = 0x0C0000;
const BORDER_BLOCK_STYLE: u64 = 0x300000;
const BORDER_INLINE_STYLE: u64 = 0xC00000;
const BORDER_SHORTHAND_BITS: u64 = BORDER_COLOR_BIT | BORDER_WIDTH_BIT | BORDER_STYLE_BIT;
const BORDER_ALL_BITS: u64 = 0xFFFFFF;
const BORDER_IMAGE_ALL_BITS: u64 = 0x1F;
const BACKGROUND_ALL_BITS: u64 = 0x03FF;
const BACKGROUND_CLIP_BIT: u64 = 1 << 8;

/// A set of the longhands that an `@supports` rule with a color fallback can set.
pub struct Longhands {
    bits: u64 = 0,
    static const BORDER_IMAGE_SHIFT: u6 = 24;
    static const BACKGROUND_SHIFT: u6 = 32;
    static const UNKNOWN_BACKGROUND: u64 = 1 << 48;
    static const BOX_SHADOW: u64 = 1 << 49;
    static const COLOR: u64 = 1 << 50;
    static const TEXT_SHADOW: u64 = 1 << 51;

    static fn empty(): Longhands { return Longhands{ bits: 0 }; }

    static fn of(property_id: PropertyId): Longhands {
        const tag = property_id.tag();
        if (tag == .Custom) {
            if (property_id.custom_name.is_custom) return Longhands.empty();
            return Longhands.ofUnknown(property_id.custom_name.asStr());
        }
        const mask: u64 = switch (tag) {
            .Color => Longhands.COLOR,
            .TextShadow => Longhands.TEXT_SHADOW,
            .BoxShadow => Longhands.BOX_SHADOW,
            .BackgroundClip => BACKGROUND_CLIP_BIT << Longhands.BACKGROUND_SHIFT,
            .Background => (BACKGROUND_ALL_BITS << Longhands.BACKGROUND_SHIFT) | Longhands.UNKNOWN_BACKGROUND,
            .Border => BORDER_SHORTHAND_BITS | (BORDER_IMAGE_ALL_BITS << Longhands.BORDER_IMAGE_SHIFT),
            else => borderBits(tag)
                | (borderImageBits(tag) << Longhands.BORDER_IMAGE_SHIFT)
                | (backgroundBits(tag) << Longhands.BACKGROUND_SHIFT),
        };
        return Longhands{ bits: mask };
    }

    static fn ofUnknown(name: []const u8): Longhands {
        const stripped = VendorPrefix.stripFrom(name);
        const known = PropertyId.fromString(stripped.rest);
        if (known.tag() != .Custom) return Longhands.of(known); // `-webkit-background-size`
        if (pt.startsWithIgnoreCase(stripped.rest, "background-")) return Longhands{ bits: Longhands.UNKNOWN_BACKGROUND };
        if (stripped.prefix.bits != VendorPrefix.NONE && pt.startsWithIgnoreCase(stripped.rest, "border-")) {
            return Longhands{ bits: BORDER_ALL_BITS }; // `-webkit-border-start`
        }
        return Longhands.empty();
    }

    /// Empty if a browser with P3 colors may drop the declaration.
    static fn alwaysSetBy(declaration: Property): Longhands {
        if (declaration.resetsAll()) return Longhands{ bits: 0xFFFF_FFFF_FFFF_FFFF };
        const property_id = declaration.propertyId();
        const is_always_valid = switch (declaration.variantTag()) {
            .Unparsed => declaration.always_valid || declaration.isAnyKeyword("revert"),
            .Custom => false,
            else => true,
        };
        if (is_always_valid && property_id.prefix().orNone().contains(VendorPrefix.NONE)) {
            return Longhands.of(property_id);
        }
        return Longhands.empty();
    }

    /// A logical side can be any physical side.
    fn inAnyWritingMode(): Longhands {
        let out = _;
        if ((_.bits & (BORDER_BLOCK_COLOR | BORDER_INLINE_COLOR)) != 0) out.bits |= BORDER_COLOR_BIT;
        if ((_.bits & (BORDER_BLOCK_WIDTH | BORDER_INLINE_WIDTH)) != 0) out.bits |= BORDER_WIDTH_BIT;
        if ((_.bits & (BORDER_BLOCK_STYLE | BORDER_INLINE_STYLE)) != 0) out.bits |= BORDER_STYLE_BIT;
        return out;
    }

    fn contains(other: Longhands): bool { return (_.bits & other.bits) == other.bits; }
    fn intersects(other: Longhands): bool { return (_.bits & other.bits) != 0; }
    fn insert(*_, other: Longhands) { _.bits |= other.bits; }
}

fn borderBits(tag: PropertyIdTag): u64 {
    return switch (tag) {
        .BorderTopColor => 1 << 0, .BorderBottomColor => 1 << 1, .BorderLeftColor => 1 << 2, .BorderRightColor => 1 << 3,
        .BorderTopWidth => 1 << 4, .BorderBottomWidth => 1 << 5, .BorderLeftWidth => 1 << 6, .BorderRightWidth => 1 << 7,
        .BorderTopStyle => 1 << 8, .BorderBottomStyle => 1 << 9, .BorderLeftStyle => 1 << 10, .BorderRightStyle => 1 << 11,
        .BorderBlockStartColor => 1 << 12, .BorderBlockEndColor => 1 << 13,
        .BorderInlineStartColor => 1 << 14, .BorderInlineEndColor => 1 << 15,
        .BorderBlockStartWidth => 1 << 16, .BorderBlockEndWidth => 1 << 17,
        .BorderInlineStartWidth => 1 << 18, .BorderInlineEndWidth => 1 << 19,
        .BorderBlockStartStyle => 1 << 20, .BorderBlockEndStyle => 1 << 21,
        .BorderInlineStartStyle => 1 << 22, .BorderInlineEndStyle => 1 << 23,
        .BorderColor => BORDER_COLOR_BIT, .BorderWidth => BORDER_WIDTH_BIT, .BorderStyle => BORDER_STYLE_BIT,
        .BorderBlockColor => BORDER_BLOCK_COLOR, .BorderInlineColor => BORDER_INLINE_COLOR,
        .BorderBlockWidth => BORDER_BLOCK_WIDTH, .BorderInlineWidth => BORDER_INLINE_WIDTH,
        .BorderBlockStyle => BORDER_BLOCK_STYLE, .BorderInlineStyle => BORDER_INLINE_STYLE,
        .BorderTop => (1 << 0) | (1 << 4) | (1 << 8),
        .BorderBottom => (1 << 1) | (1 << 5) | (1 << 9),
        .BorderLeft => (1 << 2) | (1 << 6) | (1 << 10),
        .BorderRight => (1 << 3) | (1 << 7) | (1 << 11),
        .BorderBlock => BORDER_BLOCK_COLOR | BORDER_BLOCK_WIDTH | BORDER_BLOCK_STYLE,
        .BorderBlockStart => (1 << 12) | (1 << 16) | (1 << 20),
        .BorderBlockEnd => (1 << 13) | (1 << 17) | (1 << 21),
        .BorderInline => BORDER_INLINE_COLOR | BORDER_INLINE_WIDTH | BORDER_INLINE_STYLE,
        .BorderInlineStart => (1 << 14) | (1 << 18) | (1 << 22),
        .BorderInlineEnd => (1 << 15) | (1 << 19) | (1 << 23),
        else => 0,
    };
}

fn borderImageBits(tag: PropertyIdTag): u64 {
    return switch (tag) {
        .BorderImageSource => 1 << 0, .BorderImageSlice => 1 << 1, .BorderImageWidth => 1 << 2,
        .BorderImageOutset => 1 << 3, .BorderImageRepeat => 1 << 4, .BorderImage => BORDER_IMAGE_ALL_BITS,
        else => 0,
    };
}

fn backgroundBits(tag: PropertyIdTag): u64 {
    return switch (tag) {
        .BackgroundColor => 1 << 0, .BackgroundImage => 1 << 1,
        .BackgroundPositionX => 1 << 2, .BackgroundPositionY => 1 << 3, .BackgroundPosition => (1 << 2) | (1 << 3),
        .BackgroundSize => 1 << 4, .BackgroundRepeat => 1 << 5, .BackgroundAttachment => 1 << 6,
        .BackgroundOrigin => 1 << 7, .BackgroundClip => BACKGROUND_CLIP_BIT,
        else => 0,
    };
}
