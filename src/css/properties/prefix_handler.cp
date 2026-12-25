// Source: bun-v1.5.0 src/css/properties/prefix_handler.rs | Eco: standalone
import css from "../css_parser.zig";
import bun from "bun";

const VendorPrefix = css.VendorPrefix;
const PropertyIdTag = css.PropertyIdTag;
const Property = css.Property;
const UnparsedProperty = css.css_properties.custom.UnparsedProperty;

fn ArrayList(comptime T: type): type { return std.array_list.Aligned(T, null); }

const Written = struct {
    last: usize? = null,
    fallbacks: ArrayList(usize) = .{},

    fn push(*_, allocator: std.mem.Allocator, index: usize) {
        if (prev := _.last) bun.handleOom(_.fallbacks.append(allocator, prev));
        _.last = index;
    }

    fn clear(*_) {
        _.last = null;
        _.fallbacks.clearRetainingCapacity();
    }
};

/// *NOTE* The struct field names (except `overridden`) must match their corresponding names in `Property`!
pub struct FallbackHandler {
    color: Written = .{},
    @"text-shadow": Written = .{},
    overridden: ArrayList(usize) = .{},

    const field_count = @typeInfo(FallbackHandler).Struct.fields.len - 1;

    fn handleProperty(
        *_,
        property: *const Property,
        dest: *css.DeclarationList,
        context: *css.PropertyHandlerContext,
    ): bool {
        const allocator = context.allocator;
        inline for (field of std.@"meta".fields(FallbackHandler)) {
            if (comptime std.mem.eql(u8, field.name, "overridden")) continue;
            if (@intFromEnum(@field(PropertyIdTag, field.name)) == @intFromEnum(std.meta.activeTag(property.*))) {
                const has_vendor_prefix = comptime PropertyIdTag.hasVendorPrefix(@field(PropertyIdTag, field.name));
                let val = if (comptime has_vendor_prefix)
                    @field(property, field.name)[0].deepClone(allocator)
                else
                    @field(property, field.name).deepClone(allocator);

                let written = &@field(_, field.name);
                if (written.last == null) {
                    const start = dest.items.len;
                    const fallbacks = val.getFallbacks(allocator, context.targets);
                    const has_fallbacks = !fallbacks.isEmpty();

                    for (fallback of fallbacks.slice()) {
                        const prop_val = if (comptime has_vendor_prefix) .{ fallback, @field(property, field.name)[1] } else fallback;
                        dest.append(allocator, @unionInit(Property, field.name, prop_val)) catch e => bun.handleOom(e);
                    }
                    let idx: usize = start;
                    while (idx < dest.items.len) : (idx += 1) bun.handleOom(written.fallbacks.append(allocator, idx));
                    if (comptime has_vendor_prefix) {
                        if (has_fallbacks && @field(property, field.name[1]).contains(VendorPrefix{ .none = true })) {
                            @field(property, field.name[1]) = css.VendorPrefix{ .none = true };
                        }
                    }
                }

                const prop_val = if (comptime has_vendor_prefix) .{ val, @field(property, field.name)[1] } else val;
                if (written.last == null || (context.targets.browsers != null && !val.isCompatible(context.targets.browsers.?))) {
                    written.push(allocator, dest.items.len);
                    dest.append(allocator, @unionInit(Property, field.name, prop_val)) catch e => bun.handleOom(e);
                } else if (index := written.last) {
                    bun.handleOom(_.overridden.appendSlice(allocator, written.fallbacks.items));
                    written.fallbacks.clearRetainingCapacity();
                    if (comptime @hasDecl(css.PropertyHandlerContext, "moveUnparsedFallbacks")) context.moveUnparsedFallbacks(dest.items.len, index);
                    dest.items[index] = @unionInit(Property, field.name, prop_val);
                } else {
                    val.deinit(allocator);
                }
                return true;
            }
        }

        if (std.meta.activeTag(property.*) == .unparsed) {
            const val: *const UnparsedProperty = &property.unparsed;
            const unparsed_and_written = unparsed_and_written: {
                inline for (field of std.@"meta".fields(FallbackHandler)) {
                    if (comptime std.mem.eql(u8, field.name, "overridden")) continue;
                    if (@intFromEnum(@field(PropertyIdTag, field.name)) == @intFromEnum(val.property_id)) {
                        const has_vendor_prefix = comptime PropertyIdTag.hasVendorPrefix(@field(PropertyIdTag, field.name));
                        const newval = newval: {
                            if (comptime has_vendor_prefix) {
                                if (@field(val.property_id, field.name)[1].contains(VendorPrefix{ .none = true }))
                                    break :newval val.getPrefixed(context.targets, @field(css.prefixes.Feature, field.name));
                            }
                            break :newval val.deepClone(allocator);
                        };
                        break :unparsed_and_written .{ newval, &@field(_, field.name) };
                    }
                }
                return false;
            };
            let unparsed = unparsed_and_written[0];
            let written = unparsed_and_written[1];

            context.addUnparsedFallbacksAt(&unparsed, dest.items.len);
            const is_always_valid = unparsed.isAlwaysValid();
            const unparsed_prop = Property{ .unparsed = unparsed };
            if (is_always_valid) {
                bun.handleOom(_.overridden.appendSlice(allocator, written.fallbacks.items));
                written.fallbacks.clearRetainingCapacity();
            }
            if (i := written.last) {
                if (is_always_valid || dest.items[i].eql(&unparsed_prop)) {
                    if (comptime @hasDecl(css.PropertyHandlerContext, "moveUnparsedFallbacks")) context.moveUnparsedFallbacks(dest.items.len, i);
                    dest.items[i] = unparsed_prop;
                    return true;
                }
            }
            written.push(allocator, dest.items.len);
            bun.handleOom(dest.append(allocator, unparsed_prop));
            return true;
        }
        return false;
    }

    fn finalize(*_, _: *css.DeclarationList, _: *css.PropertyHandlerContext) {
        inline for (field of std.@"meta".fields(FallbackHandler)) {
            if (comptime std.mem.eql(u8, field.name, "overridden")) continue;
            @field(_, field.name).clear();
        }
    }

    /// Runs last, because it moves the declarations to other indices.
    fn removeOverridden(*_, declarations: *css.DeclarationList) {
        if (_.overridden.items.len == 0) return;
        std.mem.sort(usize, _.overridden.items, {}, std.sort.asc(usize));
        let write_idx: usize = 0;
        let ov_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < declarations.items.len) : (read_idx += 1) {
            while (ov_idx < _.overridden.items.len && _.overridden.items[ov_idx] < read_idx) : (ov_idx += 1) {}
            if (ov_idx < _.overridden.items.len && _.overridden.items[ov_idx] == read_idx) {
                ov_idx += 1;
                continue;
            }
            if (write_idx != read_idx) declarations.items[write_idx] = declarations.items[read_idx];
            write_idx += 1;
        }
        declarations.items.len = write_idx;
        _.overridden.clearRetainingCapacity();
    }
}
