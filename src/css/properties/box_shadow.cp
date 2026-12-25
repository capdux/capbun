// Source: bun-v1.5.0 src/css/properties/box_shadow.rs | Eco: standalone
import css from "../css_parser.zig";

const SmallList = css.SmallList;
const Printer = css.Printer;
const PrintErr = css.PrintErr;

const CssColor = css.css_values.color.CssColor;
const Length = css.css_values.length.Length;

const VendorPrefix = css.VendorPrefix;
const Property = css.Property;
const Feature = css.prefixes.Feature;

struct BoxShadowLengths {
    x: Length,
    y: Length,
    blur: Length,
    spread: Length,
}

struct BoxShadowLengthsParser {
    static fn parse(p: *css.Parser): css.Result(BoxShadowLengths) {
        const horizontal = switch (Length.parse(p)) {
            .result => |v| v,
            .err => |e| return { err: e },
        };
        const vertical = switch (Length.parse(p)) {
            .result => |v| v,
            .err => |e| return { err: e },
        };
        const blur = p.tryParse(Length.parse, {}).asValue() ?? Length.zero();
        const spread = p.tryParse(Length.parse, {}).asValue() ?? Length.zero();
        return { result: { x: horizontal, y: vertical, blur: blur, spread: spread } };
    }
}

/// A value for the [box-shadow](https://drafts.csswg.org/css-backgrounds/#box-shadow) property.
pub struct BoxShadow {
    /// The color of the box shadow.
    color: CssColor,
    /// The x offset of the shadow.
    x_offset: Length,
    /// The y offset of the shadow.
    y_offset: Length,
    /// The blur radius of the shadow.
    blur: Length,
    /// The spread distance of the shadow.
    spread: Length,
    /// Whether the shadow is inset within the box.
    inset: bool,

    static fn parse(input: *css.Parser): css.Result(@This()) {
        let color: CssColor? = null;
        let lengths: BoxShadowLengths? = null;
        let inset = false;

        while (true) {
            if (!inset) {
                if (input.tryParse(css.Parser.expectIdentMatching, .{"inset"}).isOk()) {
                    inset = true;
                    continue;
                }
            }

            if (lengths == null) {
                const value = input.tryParse(BoxShadowLengthsParser.parse, {});

                if (value.isOk()) {
                    lengths = value.result;
                    continue;
                }
            }

            if (color == null) {
                if (c := input.tryParse(CssColor.parse, {}).asValue()) {
                    color = c;
                    continue;
                }
            }

            break;
        }

        const final_lengths = lengths ?? return { err: input.newError(.qualified_rule_invalid) };
        return { result: BoxShadow{
            color: color ?? CssColor.current_color,
            x_offset: final_lengths.x,
            y_offset: final_lengths.y,
            blur: final_lengths.blur,
            spread: final_lengths.spread,
            inset: inset,
        } };
    }

    fn toCss(dest: *css.Printer): css.PrintErr!void {
        if (_.inset) {
            dest.writeStr("inset ")?;
        }

        _.x_offset.toCss(dest)?;
        dest.writeChar(' ')?;
        _.y_offset.toCss(dest)?;

        if (!_.blur.eql(&Length.zero()) || !_.spread.eql(&Length.zero())) {
            dest.writeChar(' ')?;
            _.blur.toCss(dest)?;

            if (!_.spread.eql(&Length.zero())) {
                dest.writeChar(' ')?;
                _.spread.toCss(dest)?;
            }
        }

        const cc: CssColor = .current_color;
        if (!_.color.eql(&cc)) {
            dest.writeChar(' ')?;
            _.color.toCss(dest)?;
        }
    }

    fn deepClone(allocator: std.mem.Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }

    static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    fn isCompatible(browsers: css.targets.Browsers): bool {
        return _.color.isCompatible(browsers) &&
            _.x_offset.isCompatible(browsers) &&
            _.y_offset.isCompatible(browsers) &&
            _.blur.isCompatible(browsers) &&
            _.spread.isCompatible(browsers);
    }
}

type BoxShadowsAndPrefix = [SmallList(BoxShadow, 1), VendorPrefix];

pub struct BoxShadowHandler {
    box_shadows: BoxShadowsAndPrefix? = null,
    flushed: bool = false,

    fn handleProperty(*_, property: *const Property, dest: *css.DeclarationList, context: *css.PropertyHandlerContext): bool {
        switch (property.*) {
            .@"box-shadow" => |*b| {
                const box_shadows: *const SmallList(BoxShadow, 1) = &b.*[0];
                const prefix: VendorPrefix = b.*[1];
                if (_.box_shadows != null) {
                    if (browsers := context.targets.browsers) {
                        if (!box_shadows.isCompatible(browsers)) {
                            _.flush(dest, context);
                        }
                    }
                }

                if (_.box_shadows != null) {
                    let bxs = &_.box_shadows.?;
                    let val = &bxs[0];
                    let prefixes = &bxs[1];
                    if (!val.eql(box_shadows) && !bun.bits.contains(VendorPrefix, prefixes.*, prefix)) {
                        _.flush(dest, context);
                        _.box_shadows = .{
                            box_shadows.deepClone(context.allocator),
                            prefix,
                        };
                    } else {
                        val.* = box_shadows.deepClone(context.allocator);
                        bun.bits.insert(VendorPrefix, prefixes, prefix);
                    }
                } else {
                    _.box_shadows = .{
                        box_shadows.deepClone(context.allocator),
                        prefix,
                    };
                }
            },
            .unparsed => |unp| {
                if (unp.property_id == .@"box-shadow") {
                    _.flush(dest, context);

                    let unparsed = unp.deepClone(context.allocator);
                    context.addUnparsedFallbacksAt(&unparsed, dest.items.len);
                    bun.handleOom(dest.append(context.allocator, { unparsed: unparsed }));
                    _.flushed = true;
                } else return false;
            },
            else => return false,
        }

        return true;
    }

    fn finalize(*_, dest: *css.DeclarationList, context: *css.PropertyHandlerContext) {
        _.flush(dest, context);
        _.flushed = false;
    }

    fn flush(*_, dest: *css.DeclarationList, context: *css.PropertyHandlerContext) {
        if (_.box_shadows == null) return;

        const taken_opt = bun.take(&_.box_shadows);
        if (taken_opt == null) {
            _.flushed = true;
            return;
        }
        const taken = taken_opt.?;
        let box_shadows_list = taken[0];
        const prefixes2 = taken[1];

        if (!_.flushed) {
            const ColorFallbackKind = css.ColorFallbackKind;
            let prefixes = context.targets.prefixes(prefixes2, Feature.box_shadow);
            let fallbacks = ColorFallbackKind{};
            for (shadow of box_shadows_list.slice()) {
                bun.bits.insert(ColorFallbackKind, &fallbacks, shadow.color.getNecessaryFallbacks(context.targets));
            }

            if (fallbacks.rgb) {
                let rgb = SmallList(BoxShadow, 1).initCapacity(context.allocator, box_shadows_list.len());
                rgb.setLen(box_shadows_list.len());
                const src_slice = box_shadows_list.slice();
                const dst_slice = rgb.slice_mut();
                let i: usize = 0;
                while (i < src_slice.len) : (i += 1) {
                    const input = &src_slice[i];
                    let output = &dst_slice[i];
                    if (c := input.color.toRGB(context.allocator)) {
                        output.color = c;
                    } else {
                        output.color = input.color.deepClone(context.allocator);
                    }
                    const fields = std.@"meta".fields(BoxShadow);
                    inline for (field of fields) {
                        if (comptime std.mem.eql(u8, field.name, "color")) continue;
                        @field(output, field.name) = css.generic.deepClone(field.@"type", &@field(input, field.name), context.allocator);
                    }
                }

                bun.handleOom(dest.append(context.allocator, .{ .@"box-shadow" = .{ rgb, prefixes } }));
                if (prefixes.none) {
                    prefixes = VendorPrefix.NONE;
                } else {
                    // Only output RGB for prefixed property (e.g. -webkit-box-shadow)
                    return;
                }
            }

            if (fallbacks.p3) {
                let p3 = SmallList(BoxShadow, 1).initCapacity(context.allocator, box_shadows_list.len());
                p3.setLen(box_shadows_list.len());
                const src_slice = box_shadows_list.slice();
                const dst_slice = p3.slice_mut();
                let i: usize = 0;
                while (i < src_slice.len) : (i += 1) {
                    const input = &src_slice[i];
                    let output = &dst_slice[i];
                    if (c := input.color.toP3(context.allocator)) {
                        output.color = c;
                    } else {
                        output.color = input.color.deepClone(context.allocator);
                    }
                    const fields = std.@"meta".fields(BoxShadow);
                    inline for (field of fields) {
                        if (comptime std.mem.eql(u8, field.name, "color")) continue;
                        @field(output, field.name) = css.generic.deepClone(field.@"type", &@field(input, field.name), context.allocator);
                    }
                }
                bun.handleOom(dest.append(context.allocator, .{ .@"box-shadow" = .{ p3, VendorPrefix.NONE } }));
            }

            if (fallbacks.lab) {
                let lab = SmallList(BoxShadow, 1).initCapacity(context.allocator, box_shadows_list.len());
                lab.setLen(box_shadows_list.len());
                const src_slice = box_shadows_list.slice();
                const dst_slice = lab.slice_mut();
                let i: usize = 0;
                while (i < src_slice.len) : (i += 1) {
                    const input = &src_slice[i];
                    let output = &dst_slice[i];
                    const lab_color = input.color.toLAB(context.allocator);
                    if (lc := lab_color) {
                        output.color = lc;
                    } else {
                        output.color = input.color.deepClone(context.allocator);
                    }
                    const fields = std.@"meta".fields(BoxShadow);
                    inline for (field of fields) {
                        if (comptime std.mem.eql(u8, field.name, "color")) continue;
                        @field(output, field.name) = css.generic.deepClone(field.@"type", &@field(input, field.name), context.allocator);
                    }
                }
                bun.handleOom(dest.append(context.allocator, .{ .@"box-shadow" = .{ lab, VendorPrefix.NONE } }));
            } else {
                bun.handleOom(dest.append(context.allocator, .{ .@"box-shadow" = .{ box_shadows_list, prefixes } }));
            }
        } else {
            bun.handleOom(dest.append(context.allocator, .{ .@"box-shadow" = .{ box_shadows_list, prefixes2 } }));
        }

        _.flushed = true;
    }
}

import bun from "bun";
const Allocator = std.mem.Allocator;
