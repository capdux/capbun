// Source: bun-v1.5.0 src/css/selectors/selector.rs | Eco: standalone
import css from "../css_parser.zig";
const CSSString = css.CSSString;
const CSSStringFns = css.CSSStringFns;

pub const Printer = css.Printer;
pub const PrintErr = css.PrintErr;

pub const Selector = parser.Selector;
pub const SelectorList = parser.SelectorList;
pub const Component = parser.Component;
pub const PseudoClass = parser.PseudoClass;
pub const PseudoElement = parser.PseudoElement;

const debug = bun.Output.scoped(.CSS_SELECTORS, .visible);

/// Our implementation of the `SelectorImpl` interface
///
pub struct ImplSelectorsSelectorImpl {
    pub const AttrValue = css.css_values.string.CSSString;
    pub const Identifier = css.css_values.ident.Ident;
    /// An identifier which could be a local name for use in CSS modules
    pub const LocalIdentifier = css.css_values.ident.IdentOrRef;
    pub const LocalName = css.css_values.ident.Ident;
    pub const NamespacePrefix = css.css_values.ident.Ident;
    pub const NamespaceUrl = []const u8;
    pub const BorrowedNamespaceUrl = []const u8;
    pub const BorrowedLocalName = css.css_values.ident.Ident;

    pub const NonTSPseudoClass = parser.PseudoClass;
    pub const PseudoElement = parser.PseudoElement;
    pub const VendorPrefix = css.VendorPrefix;
    pub const ExtraMatchingData = void;
}

pub struct ImplSelectorsLocalIdentifier {
    static fn fromIdent(ident: css.css_values.ident.Ident): ImplSelectorsSelectorImpl.LocalIdentifier {
        return .{ .v = ident };
    }
}

pub struct ImplSelectors {
    pub const SelectorImpl = ImplSelectorsSelectorImpl;
    pub const LocalIdentifier = ImplSelectorsLocalIdentifier;
}

pub struct impl {
    pub const Selectors = ImplSelectors;
}

import parser from "./parser.zig";

/// Returns whether two selector lists are equivalent, i.e. the same minus any vendor prefix differences.
pub fn isEquivalent(selectors: []const Selector, other: []const Selector): bool {
    if (selectors.len != other.len) return false;

    let i: usize = 0;
    while (i < selectors.len) {
        const a = &selectors[i];
        const b = &other[i];
        if (a.len() != b.len()) return false;

        let j: usize = 0;
        while (j < a.components.items.len) {
            const a_comp = &a.components.items[j];
            const b_comp = &b.components.items[j];
            const is_equivalent = blk: {
                if (a_comp.* == Component.non_ts_pseudo_class && b_comp.* == Component.non_ts_pseudo_class) {
                    break :blk a_comp.non_ts_pseudo_class.isEquivalent(&b_comp.non_ts_pseudo_class);
                } else if (a_comp.* == Component.pseudo_element && b_comp.* == Component.pseudo_element) {
                    break :blk a_comp.pseudo_element.isEquivalent(&b_comp.pseudo_element);
                } else if ((a_comp.* == Component.any && b_comp.* == Component.is) ||
                    (a_comp.* == Component.is && b_comp.* == Component.any) ||
                    (a_comp.* == Component.any && b_comp.* == Component.any) ||
                    (a_comp.* == Component.is && b_comp.* == Component.is))
                {
                    const a_selectors = switch (a_comp.*) {
                        .any v => v.selectors,
                        .is v => v,
                        else => unreachable,
                    };
                    const b_selectors = switch (b_comp.*) {
                        .any v => v.selectors,
                        .is v => v,
                        else => unreachable,
                    };
                    break :blk isEquivalent(a_selectors, b_selectors);
                } else {
                    break :blk Component.eql(a_comp, b_comp);
                }
            };

            if (!is_equivalent) {
                return false;
            }
            j += 1;
        }
        i += 1;
    }

    return true;
}

/// The `:-webkit-any()` / `:-moz-any()` copies that one style rule gets. A copy repeats the
/// whole selector list, so one `:is()` that has to stay `:is()` blocks them.
struct AnyLowering {
    prefixes: css.VendorPrefix = {},
    blocked: bool = false,

    fn request(*_, selectors: []const Selector, targets: css.targets.Targets) {
        if (canDownlevelIsToAny(selectors)) {
            bun.bits.insert(css.VendorPrefix, &_.prefixes, targets.prefixes(css.VendorPrefix{ .none = true }, .any_pseudo));
        } else {
            _.blocked = true;
        }
    }
}

/// Downlevels the given selectors to be compatible with the given browser targets.
/// Returns the necessary vendor prefixes.
pub fn downlevelSelectors(allocator: Allocator, selectors: []Selector, targets: css.targets.Targets): css.VendorPrefix {
    let any_lowering = AnyLowering{};
    let necessary_prefixes = downlevelSelectorList(allocator, selectors, targets, &any_lowering);
    if (!any_lowering.blocked) {
        bun.bits.insert(css.VendorPrefix, &necessary_prefixes, any_lowering.prefixes);
    }
    return necessary_prefixes;
}

fn downlevelSelectorList(allocator: Allocator, selectors: []Selector, targets: css.targets.Targets, any_lowering: *AnyLowering): css.VendorPrefix {
    let necessary_prefixes = css.VendorPrefix{};
    let s_i: usize = 0;
    while (s_i < selectors.len) : (s_i += 1) {
        const selector = &selectors[s_i];
        let c_i: usize = 0;
        while (c_i < selector.components.items.len) : (c_i += 1) {
            const component = &selector.components.items[c_i];
            bun.bits.insert(css.VendorPrefix, &necessary_prefixes, downlevelComponentWithAny(allocator, component, targets, any_lowering));
        }
    }
    return necessary_prefixes;
}

pub fn downlevelComponent(allocator: Allocator, component: *Component, targets: css.targets.Targets): css.VendorPrefix {
    let any_lowering = AnyLowering{};
    let necessary_prefixes = downlevelComponentWithAny(allocator, component, targets, &any_lowering);
    if (!any_lowering.blocked) {
        bun.bits.insert(css.VendorPrefix, &necessary_prefixes, any_lowering.prefixes);
    }
    return necessary_prefixes;
}

fn downlevelComponentWithAny(allocator: Allocator, component: *Component, targets: css.targets.Targets, any_lowering: *AnyLowering): css.VendorPrefix {
    return switch (component.*) {
        .non_ts_pseudo_class => |*pc| {
            return switch (pc.*) {
                .dir => |*d| {
                    if (targets.shouldCompileSame(.dir_selector)) {
                        component.* = downlevelDir(allocator, d.direction, targets);
                        return downlevelComponentWithAny(allocator, component, targets, any_lowering);
                    }
                    return css.VendorPrefix{};
                },
                .lang l => {
                    // :lang() with multiple languages is not supported everywhere.
                    // compile this to :is(:lang(a), :lang(b)) etc.
                    if (l.languages.items.len > 1 && targets.shouldCompileSame(.lang_selector_list)) {
                        component.* = .{ .is = langListToSelectors(allocator, l.languages.items) };
                        return downlevelComponentWithAny(allocator, component, targets, any_lowering);
                    }
                    return css.VendorPrefix{};
                },
                else => pc.getNecessaryPrefixes(targets),
            };
        },
        .pseudo_element => |*pe| pe.getNecessaryPrefixes(targets),
        .is selectors => {
            let necessary_prefixes = downlevelSelectorList(allocator, selectors, targets, any_lowering);
            necessary_prefixes.none = true;

            // Convert :is to :-webkit-any/:-moz-any if needed.
            if (targets.shouldCompileSame(.is_selector) && !shouldUnwrapIs(selectors)) {
                any_lowering.request(selectors, targets);
            }

            return necessary_prefixes;
        },
        .negation selectors => {
            let necessary_prefixes = downlevelSelectorList(allocator, selectors, targets, any_lowering);

            // Downlevel :not(.a, .b) -> :not(:is(.a, .b)) if not list is unsupported.
            // We need to use :is() rather than :not(.a):not(.b) to ensure the specificity is equivalent.
            // https://drafts.csswg.org/selectors/#specificity-rules
            if (selectors.len > 1 && targets.shouldCompileSame(.not_selector_list)) {
                necessary_prefixes.none = true;
                if (targets.shouldCompileSame(.is_selector)) {
                    any_lowering.request(selectors, targets);
                }

                const is: Selector = Selector.fromComponent(allocator, Component{ .is = selectors: {
                    let new_selectors = bun.handleOom(unsafe { allocator.alloc(Selector, selectors.len) });
                    let sel_i: usize = 0;
                    while (sel_i < selectors.len) {
                        new_selectors[sel_i] = selectors[sel_i].deepClone(allocator);
                        sel_i += 1;
                    }
                    break :selectors new_selectors;
                } });
                let list = bun.handleOom(ArrayList(Selector).initCapacity(allocator, 1));
                list.appendAssumeCapacity(is);
                component.* = .{ .negation = list.items };
            }

            return necessary_prefixes;
        },
        .where, .has => |s| downlevelSelectorList(allocator, s, targets, any_lowering),
        .any => |*a| downlevelSelectorList(allocator, a.selectors, targets, any_lowering),
        else => css.VendorPrefix{},
    };
}

const RTL_LANGS: []const []const u8 = &.{
    "ae", "ar", "arc", "bcc", "bqi", "ckb", "dv", "fa", "glk", "he", "ku", "mzn", "nqo", "pnb", "ps", "sd", "ug",
    "ur", "yi",
};

pub fn downlevelDir(allocator: Allocator, dir: parser.Direction, targets: css.targets.Targets): Component {
    // Convert :dir to :lang. If supported, use a list of languages in a single :lang,
    // otherwise, use :is/:not, which may be further downleveled to e.g. :-webkit-any.
    if (!targets.shouldCompileSame(.lang_selector_list)) {
        const c = Component{
            .non_ts_pseudo_class = PseudoClass{
                .lang = .{ .languages = lang: {
                    let list = bun.handleOom(ArrayList(string).initCapacity(allocator, RTL_LANGS.len));
                    list.appendSliceAssumeCapacity(RTL_LANGS);
                    break :lang list;
                } },
            },
        };
        if (dir == .ltr) return Component{
            .negation = negation: {
                let list = bun.handleOom(unsafe { allocator.alloc(Selector, 1) });
                list[0] = Selector.fromComponent(allocator, c);
                break :negation list;
            },
        };
        return c;
    } else {
        if (dir == .ltr) return Component{ .negation = langListToSelectors(allocator, RTL_LANGS) };
        return Component{ .is = langListToSelectors(allocator, RTL_LANGS) };
    }
}

fn langListToSelectors(allocator: Allocator, langs: []const []const u8): []Selector {
    let selectors = bun.handleOom(unsafe { allocator.alloc(Selector, langs.len) });
    let l_i: usize = 0;
    while (l_i < langs.len) {
        selectors[l_i] = Selector.fromComponent(allocator, Component{
            .non_ts_pseudo_class = PseudoClass{
                .lang = .{ .languages = langs: {
                    let list = bun.handleOom(ArrayList(string).initCapacity(allocator, 1));
                    list.appendAssumeCapacity(langs[l_i]);
                    break :langs list;
                } },
            },
        });
        l_i += 1;
    }
    return selectors;
}

/// Returns the vendor prefix (if any) used in the given selector list.
/// If multiple vendor prefixes are seen, this is invalid, && an empty result is returned.
pub fn getPrefix(selectors: *const SelectorList): css.VendorPrefix {
    let prefix = css.VendorPrefix{};
    let s_i: usize = 0;
    const sel_slice = selectors.v.slice();
    while (s_i < sel_slice.len) : (s_i += 1) {
        const selector = &sel_slice[s_i];
        let c_i: usize = 0;
        while (c_i < selector.components.items.len) : (c_i += 1) {
            const component: *const Component = &selector.components.items[c_i];
            const p_raw = switch (component.*) {
                // Return none rather than empty for these so that we call downlevel_selectors.
                .non_ts_pseudo_class => |*pc| switch (pc.*) {
                    .lang => css.VendorPrefix{ .none = true },
                    .dir => css.VendorPrefix{ .none = true },
                    else => pc.getPrefix(),
                },
                .is => css.VendorPrefix{ .none = true },
                .where => css.VendorPrefix{ .none = true },
                .has => css.VendorPrefix{ .none = true },
                .negation => css.VendorPrefix{ .none = true },
                .any => |*a| a.vendor_prefix,
                .pseudo_element => |*pe| pe.getPrefix(),
                else => css.VendorPrefix{},
            };

            // A set widened by `downlevelSelectors` (`NONE | WEBKIT`) is still unprefixed.
            const p = if (p_raw.none) css.VendorPrefix{ .none = true } else p_raw;

            if (!p.isEmpty()) {
                // Allow none to be mixed with a prefix.
                let prefix_without_none = prefix;
                prefix_without_none.none = false;
                if (prefix_without_none.isEmpty() || prefix_without_none == p) {
                    bun.bits.insert(css.VendorPrefix, &prefix, p);
                } else {
                    return css.VendorPrefix{};
                }
            }
        }
    }

    return prefix;
}

fn isVendorName(name: []const u8): bool {
    return bun.strings.startsWith(name, "-") && !bun.strings.startsWith(name, "--");
}

fn isVendorOnlyPrefix(prefix: css.VendorPrefix): bool {
    return !prefix.isEmpty() && !prefix.none;
}

/// Whether `selectors` is a list in which the author wrote a vendor prefix. An engine that does
/// not know the prefix drops the whole list, which browser hacks like `.a *::-ms-backdrop, .a`
/// rely on, so such a list prints as written.
pub fn isListWithVendorPrefix(selectors: []const Selector): bool {
    if (selectors.len <= 1) return false;
    for (selector of selectors) {
        for (component of selector.components.items) {
            const has_vp = switch (component) {
                .non_ts_pseudo_class => |*pc| switch (pc.*) {
                    .custom v => isVendorName(v.name),
                    .custom_function v => isVendorName(v.name),
                    else => isVendorOnlyPrefix(pc.getPrefix()),
                },
                .pseudo_element => |*pe| switch (pe.*) {
                    .custom v => isVendorName(v.name),
                    .custom_function v => isVendorName(v.name),
                    .webkit_scrollbar => true,
                    else => isVendorOnlyPrefix(pe.getPrefix()),
                },
                .any => true,
                else => false,
            };
            if (has_vp) return true;
        }
    }
    return false;
}

pub fn isCompatible(selectors: []const parser.Selector, targets: css.targets.Targets): bool {
    const F = css.compat.Feature;
    let s_i: usize = 0;
    while (s_i < selectors.len) : (s_i += 1) {
        const selector = &selectors[s_i];
        let c_i: usize = 0;
        while (c_i < selector.components.items.len) : (c_i += 1) {
            const component = &selector.components.items[c_i];
            const feature = switch (component.*) {
                .id, .class, .local_name => continue,

                .explicit_any_namespace,
                .explicit_no_namespace,
                .default_namespace,
                .namespace => F.namespaces,

                .explicit_universal_type => F.selectors2,

                .attribute_in_no_namespace_exists => F.selectors2,

                .attribute_in_no_namespace x => brk: {
                    if (x.case_sensitivity != parser.attrs.ParsedCaseSensitivity.case_sensitive) break :brk F.case_insensitive;
                    break :brk switch (x.operator) {
                        .equal, .includes, .dash_match => F.selectors2,
                        .prefix, .substring, .suffix => F.selectors3,
                    };
                },

                .attribute_other attr => switch (attr.operation) {
                    .exists => F.selectors2,
                    .with_value => |*x| brk: {
                        if (x.case_sensitivity != parser.attrs.ParsedCaseSensitivity.case_sensitive) break :brk F.case_insensitive;

                        break :brk switch (x.operator) {
                            .equal, .includes, .dash_match => F.selectors2,
                            .prefix, .substring, .suffix => F.selectors3,
                        };
                    },
                },

                .empty, .root => F.selectors3,
                .negation sels => {
                    // :not() selector list is not forgiving.
                    if (!targets.isCompatible(F.selectors3) || !isCompatible(sels, targets)) return false;
                    continue;
                },

                .nth => |*data| brk: {
                    if (data.ty == .child && data.a == 0 && data.b == 1) break :brk F.selectors2;
                    if (data.ty == .col || data.ty == .last_col) return false;
                    break :brk F.selectors3;
                },
                .nth_of => |*n| {
                    if (!targets.isCompatible(F.nth_child_of) || !isCompatible(n.selectors, targets)) return false;
                    continue;
                },

                // These support forgiving selector lists, so no need to check nested selectors.
                .is sels => brk: {
                    // ... except if we are going to unwrap them.
                    if (shouldUnwrapIs(sels) && isCompatible(sels, targets)) continue;
                    break :brk F.is_selector;
                },
                .where, .nesting => F.is_selector,
                .any => return false,
                .has sels => {
                    if (!targets.isCompatible(F.has_selector) || !isCompatible(sels, targets)) return false;
                    continue;
                },

                .scope, .host, .slotted => F.shadowdomv1,

                .part => F.part_pseudo,

                .non_ts_pseudo_class => |*pseudo| brk: {
                    switch (pseudo.*) {
                        .link, .visited, .active, .hover, .focus, .lang => break :brk F.selectors2,

                        .checked, .disabled, .enabled, .target => break :brk F.selectors3,

                        .any_link prefix => {
                            if (prefix == css.VendorPrefix{ .none = true }) break :brk F.any_link;
                        },
                        .indeterminate => break :brk F.indeterminate_pseudo,

                        .fullscreen prefix => {
                            if (prefix == css.VendorPrefix{ .none = true }) break :brk F.fullscreen;
                        },

                        .focus_visible => break :brk F.focus_visible,
                        .focus_within => break :brk F.focus_within,
                        .default => break :brk F.default_pseudo,
                        .dir => break :brk F.dir_selector,
                        .optional => break :brk F.optional_pseudo,
                        .placeholder_shown prefix => {
                            if (prefix == css.VendorPrefix{ .none = true }) break :brk F.placeholder_shown;
                        },

                        inline .read_only, .read_write => |prefix| {
                            if (prefix == css.VendorPrefix{ .none = true }) break :brk F.read_only_write;
                        },

                        .valid, .invalid, .required => break :brk F.form_validation,
                        .in_range, .out_of_range => break :brk F.in_out_of_range,

                        .autofill prefix => {
                            if (prefix == css.VendorPrefix{ .none = true }) break :brk F.autofill;
                        },

                        // Experimental, no browser support.
                        .current,
                        .past,
                        .future,
                        .playing,
                        .paused,
                        .seeking,
                        .stalled,
                        .buffering,
                        .muted,
                        .volume_locked,
                        .target_within,
                        .local_link,
                        .blank,
                        .user_invalid,
                        .user_valid,
                        .defined => return false,

                        .custom => {},

                        else => {},
                    }
                    return false;
                },

                .pseudo_element => |*pseudo| brk: {
                    switch (pseudo.*) {
                        .after, .before => break :brk F.gencontent,
                        .first_line => break :brk F.first_line,
                        .first_letter => break :brk F.first_letter,
                        .selection prefix => {
                            if (prefix == css.VendorPrefix{ .none = true }) break :brk F.selection;
                        },
                        .placeholder prefix => {
                            if (prefix == css.VendorPrefix{ .none = true }) break :brk F.placeholder;
                        },
                        .marker => break :brk F.marker_pseudo,
                        .backdrop prefix => {
                            if (prefix == css.VendorPrefix{ .none = true }) break :brk F.dialog;
                        },
                        .cue => break :brk F.cue,
                        .cue_function => break :brk F.cue_function,
                        .custom => return false,
                        else => {},
                    }
                    return false;
                },

                .combinator => |*combinator| brk: {
                    break :brk switch (combinator.*) {
                        .child, .next_sibling => F.selectors2,
                        .later_sibling => F.selectors3,
                        else => continue,
                    };
                },
            };

            if (!targets.isCompatible(feature)) return false;
        }
    }

    return true;
}

/// Determines whether a selector list contains only unused selectors.
/// A selector is considered unused if it contains a class || id component that exists in the set of unused symbols.
pub fn isUnused(
    selectors: []const parser.Selector,
    unused_symbols: *const std.StringArrayHashMapUnmanaged(void),
    symbols: *const css.SymbolList,
    parent_is_unused: bool,
): bool {
    if (unused_symbols.count() == 0) return false;

    let s_i: usize = 0;
    while (s_i < selectors.len) {
        const selector = &selectors[s_i];
        if (!isSelectorUnused(selector, unused_symbols, symbols, parent_is_unused)) return false;
        s_i += 1;
    }

    return true;
}

fn isSelectorUnused(
    selector: *const parser.Selector,
    unused_symbols: *const std.StringArrayHashMapUnmanaged(void),
    symbols: *const css.SymbolList,
    parent_is_unused: bool,
): bool {
    let c_i: usize = 0;
    while (c_i < selector.components.items.len) {
        const component = &selector.components.items[c_i];
        switch (component.*) {
            .class, .id => |ident| {
                const actual_ident = ident.asOriginalString(symbols);
                if (unused_symbols.contains(actual_ident)) return true;
            },
            .is, .where => |is| {
                if (isUnused(is, unused_symbols, symbols, parent_is_unused)) return true;
            },
            .any a => {
                if (isUnused(a.selectors, unused_symbols, symbols, parent_is_unused)) return true;
            },
            .nesting => {
                if (parent_is_unused) return true;
            },
            else => {},
        }
        c_i += 1;
    }
    return false;
}

struct SerializePseudoClassHelpers {
    static inline fn writePrefixed(
        d: *Printer,
        prefix: css.VendorPrefix,
        comptime val: []const u8,
    ): PrintErr!void {
        d.writeChar(':')?;
        // If the printer has a vendor prefix override, use that.
        const vp = if (!d.vendor_prefix.isEmpty())
            bun.bits.@"and"(css.VendorPrefix, d.vendor_prefix, prefix).orNone()
        else
            prefix;

        vp.toCss(d)?;
        d.writeStr(val)?;
    }
    static inline fn pseudo(
        d: *Printer,
        comptime key: []const u8,
        comptime s: []const u8,
    ): PrintErr!void {
        let class_name: ([]const u8)? = null;
        if (pseudo_classes := d.pseudo_classes) {
            class_name = @field(pseudo_classes, key);
        }

        if (class_name != null) {
            d.writeChar('.')?;
            d.writeIdent(class_name.?, true)?;
        } else {
            d.writeStr(s)?;
        }
    }
}

struct SerializePseudoElementHelpers {
    static fn writePrefix(d: *Printer, prefix: css.VendorPrefix): PrintErr!css.VendorPrefix {
        d.writeStr("::")?;
        // If the printer has a vendor prefix override, use that.
        const vp = if (!d.vendor_prefix.isEmpty())
            bun.bits.@"and"(css.VendorPrefix, d.vendor_prefix, prefix).orNone()
        else
            prefix;
        vp.toCss(d)?;
        debug("VENDOR PREFIX {d} OVERRIDE {d}", .{ vp.asBits(), d.vendor_prefix.asBits() });
        return vp;
    }

    static fn writePrefixed(d: *Printer, prefix: css.VendorPrefix, comptime val: []const u8): PrintErr!void {
        * = writePrefix(d, prefix)?;
        d.writeStr(val)?;
    }
}

/// Where a `&` lands in the printed selector.
pub enum NestingPosition {
    /// Nothing comes before it.
    selector_start,
    /// A combinator comes before it.
    compound_start,
    /// Simple selectors come before it.
    mid_compound,
}

/// Whether `selector` can take the place of a `&` at `position` as written.
fn fitsAt(selector: *const parser.Selector, position: NestingPosition): bool {
    return switch (position) {
        .selector_start => true,
        .compound_start => isSimple(selector),
        .mid_compound => !hasTypeSelector(selector) && isSimple(selector),
    };
}

/// The serialization module ported from lightningcss.
pub struct serialize {
    static fn serializeSelectorList(
        list: []const parser.Selector,
        dest: *Printer,
        context: *const css.StyleContext?,
        is_relative: bool,
    ): PrintErr!void {
        // A relative selector follows an implicit `:scope` and a combinator.
        const start: NestingPosition = if (is_relative) .compound_start else .selector_start;
        let first = true;
        for (selector of list) {
            if (!first) {
                dest.delim(',', false)?;
            }
            first = false;
            serializeSelectorImpl(&selector, dest, context, is_relative, start)?;
        }
    }

    static fn serializeSelector(
        selector: *const parser.Selector,
        dest: *css.Printer,
        context: *const css.StyleContext?,
        __is_relative: bool,
    ): PrintErr!void {
        return serializeSelectorImpl(selector, dest, context, __is_relative, .selector_start);
    }

    /// `start` is where the first simple selector of `selector` lands.
    static fn serializeSelectorImpl(
        selector: *const parser.Selector,
        dest: *css.Printer,
        context: *const css.StyleContext?,
        __is_relative: bool,
        start_in: NestingPosition,
    ): PrintErr!void {
        let is_relative = __is_relative;

        // `:is()` cannot hold a pseudo-element, so a parent selector with one prints as written.
        let start = start_in;
        if (ctx := context) {
            if (start != .selector_start && ctx.selectors.v.len() == 1 && ctx.selectors.v.at(0).hasPseudoElement()) {
                start = .selector_start;
            }
        }

        if (comptime bun.Environment.isDebug) {
            debug("Selector components:\n", {});
            for (*comp of selector.components.items) {
                debug(" {f}\n", .{comp});
            }

            debug("Compound selector iter\n", {});
            let compound_selectors = CompoundSelectorIter{ .sel = selector };
            while (comp := compound_selectors.next()) {
                for (c of comp) {
                    debug("  {f}, ", .{c});
                }
            }
            debug("\n", {});
        }

        // Compound selectors invert the order of their contents, so we need to
        // undo that during serialization.
        //
        // This two-iterator strategy involves walking over the selector twice.
        // We could do something more clever, but selector serialization probably
        // isn't hot enough to justify it, && the stringification likely
        // dominates anyway.
        //
        // NB: A parse-order iterator is a Rev<>, which doesn't expose as_slice(),
        // which we need for |split|. So we split by combinators on a match-order
        // sequence && then reverse.
        let combinators = CombinatorIter{ .sel = selector };
        let compound_selectors = CompoundSelectorIter{ .sel = selector };
        const should_compile_nesting = dest.targets.shouldCompileSame(.nesting);

        let first = true;
        let combinators_exhausted = false;
        while (_compound_ := compound_selectors.next()) {
            bun.debugAssert(!combinators_exhausted);
            let compound = _compound_;

            // Skip implicit :scope in relative selectors (e.g. :has(:scope > foo) -> :has(> foo))
            if (is_relative && compound.len >= 1 && compound[0] == .scope) {
                if (combinator := combinators.next()) {
                    serializeCombinator(&combinator, dest)?;
                }
                compound = compound[1..];
                is_relative = false;
            }

            // https://drafts.csswg.org/cssom/#serializing-selectors
            if (compound.len == 0) continue;

            const has_leading_nesting = compound[0] == .nesting;
            const first_index: usize = if (has_leading_nesting) 1 else 0;
            const compound_position: NestingPosition = if (first) start else .compound_start;
            first = false;

            // 1. If there is only one simple selector in the compound selectors
            //    which is a universal selector, append the result of
            //    serializing the universal selector to s.
            //
            // Check if `!compound{}` first--this can happen if we have
            // something like `... > ::before`, because we store `>` && `::`
            // both as combinators internally.
            //
            // If we are in this case, after we have serialized the universal
            // selector, we skip Step 2 && continue with the algorithm.
            const ns_pair = if (first_index >= compound.len)
                .{ true, first_index }
            else switch (compound[0]) {
                .explicit_any_namespace, .explicit_no_namespace, .namespace => .{ false, first_index + 1 },
                .default_namespace => .{ true, first_index + 1 },
                else => .{ true, first_index },
            };
            const can_elide_namespace = @field(ns_pair, "0");
            const first_non_namespace = @field(ns_pair, "1");
            let perform_step_2 = true;
            const next_combinator = combinators.next();
            if (first_non_namespace == compound.len - 1) {
                // We have to be careful here, because if there is a
                // pseudo element "combinator" there isn't really just
                // the one simple selector. Technically this compound
                // selector contains the pseudo element selector as well
                // -- Combinator::PseudoElement, just like
                // Combinator::SlotAssignment, don't exist in the
                // spec.
                if (next_combinator == .pseudo_element && compound[first_non_namespace].asCombinator() == .slot_assignment) {
                    // do nothing
                } else if (compound[first_non_namespace] == .explicit_universal_type) {
                    // Iterate over everything so we serialize the namespace
                    // too.
                    const swap_nesting = has_leading_nesting && should_compile_nesting;
                    const slice = if (swap_nesting) brk: {
                        // Swap nesting && type selector (e.g. &div -> div&).
                        break :brk compound[@min(1, compound.len)..];
                    } else compound;

                    for (simple of slice) {
                        serializeComponent(&simple, dest, context, .mid_compound)?;
                    }

                    if (swap_nesting) {
                        serializeNesting(dest, context, .mid_compound)?;
                    }

                    // Skip step 2, which is an "otherwise".
                    perform_step_2 = false;
                } else {
                    // do nothing
                }
            }

            // 2. Otherwise, for each simple selector in the compound selectors
            //    that is not a universal selector of which the namespace prefix
            //    maps to a namespace that is not the default namespace
            //    serialize the simple selector && append the result to s.
            //
            // See https://github.com/w3c/csswg-drafts/issues/1606, which is
            // proposing to change this to match up with the behavior asserted
            // in cssom/serialize-namespaced-type-selectors.html, which the
            // following code tries to match.
            if (perform_step_2) {
                const iter = compound;
                let i: usize = 0;
                if (has_leading_nesting &&
                    should_compile_nesting &&
                    isTypeSelector(if (first_non_namespace < compound.len) compound[first_non_namespace] else null))
                {
                    // Swap nesting && type selector (e.g. &div -> div&).
                    // This ensures that the compiled selector is valid. e.g. (div.foo is valid, .foodiv is not).
                    const nesting = &iter[i];
                    i += 1;
                    const local = &iter[i];
                    i += 1;
                    serializeComponent(local, dest, context, .mid_compound)?;

                    // Also check the next item in case of namespaces.
                    if (first_non_namespace > first_index) {
                        const local2 = &iter[i];
                        i += 1;
                        serializeComponent(local2, dest, context, .mid_compound)?;
                    }

                    serializeComponent(nesting, dest, context, .mid_compound)?;
                } else if (has_leading_nesting && should_compile_nesting) {
                    // Nesting selector may serialize differently if it is leading, due to type selectors.
                    i += 1;
                    serializeNesting(dest, context, compound_position)?;
                }

                if (i < compound.len) {
                    // Stays at the start of the compound until something is written.
                    let position: NestingPosition = if (i == 0) compound_position else .mid_compound;
                    for (simple of iter[i..]) {
                        if (simple == .explicit_universal_type) {
                            // Can't have a namespace followed by a pseudo-element
                            // selector followed by a universal selector in the same
                            // compound selector, so we don't have to worry about the
                            // real namespace being in a different `compound`.
                            if (can_elide_namespace) {
                                continue;
                            }
                        }
                        serializeComponent(&simple, dest, context, position)?;
                        position = .mid_compound;
                    }
                }
            }

            // 3. If this is not the last part of the chain of the selector
            //    append a single SPACE (U+0020), followed by the combinator
            //    ">", "+", "~", ">>", "||", as appropriate, followed by another
            //    single SPACE (U+0020) if the combinator was not whitespace, to
            //    s.
            if (c := next_combinator) {
                const c_val = c;
                serializeCombinator(&c_val, dest)?;
            } else {
                combinators_exhausted = true;
            }

            // 4. If this is the last part of the chain of the selector &&
            //    there is a pseudo-element, append "::" followed by the name of
            //    the pseudo-element, to s.
            //
            // (we handle this above)
        }
    }

    static fn serializeComponent(
        component: *const parser.Component,
        dest: *css.Printer,
        context: *const css.StyleContext?,
        position: NestingPosition,
    ): PrintErr!void {
        switch (component.*) {
            .combinator c => return serializeCombinator(&c, dest),
            .attribute_in_no_namespace => |*v| {
                dest.writeChar('[')?;
                css.css_values.ident.IdentFns.toCss(v.local_name, dest)?;
                v.operator.toCss(dest)?;

                if (dest.minify) {
                    // Identifier form goes into the printer's reusable scratch buffer;
                    // the quoted-string length is counted in a discarding writer, so picking
                    // the shorter form allocates nothing.
                    dest.scratchbuf.clearRetainingCapacity();
                    const scratch_writer = dest.scratchbuf.writer();
                    css.serializer.serializeIdentifier(v.value, scratch_writer) catch return dest.addFmtError();
                    const id_len = dest.scratchbuf.items.len;

                    const NullCountingWriter = struct {
                        bytes_written: usize = 0,
                        pub fn writeAll(*_, bytes: []const u8)! {
                            _.bytes_written += bytes.len;
                        }
                        pub fn writeByte(*_, _: u8)! {
                            _.bytes_written += 1;
                        }
                        pub fn writeBytesNTimes(*_, bytes: []const u8, n: usize)! {
                            _.bytes_written += bytes.len * n;
                        }
                        pub fn print(*_, comptime fmt: []const u8, args: auto)! {
                            _.bytes_written += std.fmt.count(fmt, args);
                        }
                    };
                    let count_writer = NullCountingWriter{};
                    css.serializer.serializeString(v.value, &count_writer) catch return dest.addFmtError();

                    if (id_len > 0 && id_len < count_writer.bytes_written) {
                        dest.writeScratchbuf(0, id_len)?;
                    } else {
                        css.CSSStringFns.toCss(&v.value, dest)?;
                    }
                } else {
                    css.CSSStringFns.toCss(&v.value, dest)?;
                }

                switch (v.case_sensitivity) {
                    .case_sensitive, .ascii_case_insensitive_if_in_html_element_in_html_document => {},
                    .ascii_case_insensitive => dest.writeStr(" i")?,
                    .explicit_case_sensitive => dest.writeStr(" s")?,
                }
                return dest.writeChar(']');
            },
            .is, .where, .negation, .any => {
                switch (component.*) {
                    .where => dest.writeStr(":where(")?,
                    .is selectors => {
                        // If there's only one simple selector, serialize it directly.
                        if (shouldUnwrapIs(selectors) && fitsAt(&selectors[0], position)) {
                            return serializeSelectorImpl(&selectors[0], dest, context, false, position);
                        }

                        const vp = dest.vendor_prefix;
                        if ((vp.webkit || vp.moz) && canDownlevelIsToAny(selectors)) {
                            dest.writeChar(':')?;
                            vp.toCss(dest)?;
                            dest.writeStr("any(")?;
                        } else {
                            dest.writeStr(":is(")?;
                        }
                    },
                    .negation => {
                        dest.writeStr(":not(")?;
                    },
                    .any v => {
                        const vp = dest.vendor_prefix._or(v.vendor_prefix);
                        if (vp.webkit || vp.moz) {
                            dest.writeChar(':')?;
                            vp.toCss(dest)?;
                            dest.writeStr("any(")?;
                        } else {
                            dest.writeStr(":is(")?;
                        }
                    },
                    else => unreachable,
                }
                serializeSelectorList(switch (component.*) {
                    .where, .is, .negation => |list| list,
                    .any v => v.selectors,
                    else => unreachable,
                }, dest, context, false)?;
                return dest.writeStr(")");
            },
            .has list => {
                dest.writeStr(":has(")?;
                serializeSelectorList(list, dest, context, true)?;
                return dest.writeStr(")");
            },
            .nth_of nth_of_data => {
                const nth_data = nth_of_data.nthData();
                nth_data.writeStart(dest, true)?;
                bun.debugAssert(nth_data.is_function);
                nth_data.writeAffine(dest)?;
                bun.debugAssert(nth_data.ty == .child || nth_data.ty == .last_child);
                bun.debugAssert(nth_of_data.selectors.len != 0);
                dest.writeStr(" of ")?;
                serializeSelectorList(nth_of_data.selectors, dest, context, false)?;
                return dest.writeChar(')');
            },
            .non_ts_pseudo_class => |*pseudo| {
                return serializePseudoClass(pseudo, dest, context);
            },
            .pseudo_element => |*pseudo| {
                return serializePseudoElement(pseudo, dest, context);
            },
            .nesting => {
                return serializeNesting(dest, context, position);
            },
            .class cls => {
                dest.writeChar('.')?;
                return dest.writeIdentOrRef(cls, dest.css_module != null);
            },
            .id id => {
                dest.writeChar('#')?;
                return dest.writeIdentOrRef(id, dest.css_module != null);
            },
            .host selector => {
                dest.writeStr(":host")?;
                if (sel := selector) {
                    const sel_val = sel;
                    dest.writeChar('(')?;
                    serializeSelector(&sel_val, dest, context, false)?;
                    dest.writeChar(')')?;
                }
                return;
            },
            .slotted => |*selector| {
                dest.writeStr("::slotted(")?;
                serializeSelector(selector, dest, context, false)?;
                dest.writeChar(')')?;
            },
            // .nth => |nth_data| {
            //     try nth_data.writeStart(dest, nth_data.isFunction());
            //     if (nth_data.isFunction()) {
            //         try nth_data.writeAffine(dest);
            //         try dest.writeChar(')');
            //     }
            // },

            else => {
                tocss_servo.toCss_Component(component, dest)?;
            },
        }
    }

    static fn serializeCombinator(
        combinator: *const parser.Combinator,
        dest: *Printer,
    ): PrintErr!void {
        switch (combinator.*) {
            .child => dest.delim('>', true)?,
            .descendant => dest.writeStr(" ")?,
            .next_sibling => dest.delim('+', true)?,
            .later_sibling => dest.delim('~', true)?,
            .deep => dest.writeStr(" /deep/ ")?,
            .deep_descendant => {
                dest.whitespace()?;
                dest.writeStr(">>>")?;
                dest.whitespace()?;
            },
            .pseudo_element, .part, .slot_assignment => {},
        }
    }

    static fn serializePseudoClass(
        pseudo_class: *const parser.PseudoClass,
        dest: *Printer,
        context: *const css.StyleContext?,
    ): PrintErr!void {
        switch (pseudo_class.*) {
            .lang => {
                dest.writeStr(":lang(")?;
                let first = true;
                for (lang of pseudo_class.lang.languages.items) {
                    if (first) {
                        first = false;
                    } else {
                        dest.delim(',', false)?;
                    }
                    css.serializer.serializeIdentifier(lang, dest) catch return dest.addFmtError();
                }
                return dest.writeStr(")");
            },
            .dir => {
                const dir = pseudo_class.dir.direction;
                dest.writeStr(":dir(")?;
                dir.toCss(dest)?;
                return dest.writeStr(")")?;
            },
            else => {},
        }

        const Helpers = SerializePseudoClassHelpers;

        switch (pseudo_class.*) {
            // https://drafts.csswg.org/selectors-4/#useraction-pseudos
            .hover => Helpers.pseudo(dest, "hover", ":hover")?,
            .active => Helpers.pseudo(dest, "active", ":active")?,
            .focus => Helpers.pseudo(dest, "focus", ":focus")?,
            .focus_visible => Helpers.pseudo(dest, "focus_visible", ":focus-visible")?,
            .focus_within => Helpers.pseudo(dest, "focus_within", ":focus-within")?,

            // https://drafts.csswg.org/selectors-4/#time-pseudos
            .current => dest.writeStr(":current")?,
            .past => dest.writeStr(":past")?,
            .future => dest.writeStr(":future")?,

            // https://drafts.csswg.org/selectors-4/#resource-pseudos
            .playing => dest.writeStr(":playing")?,
            .paused => dest.writeStr(":paused")?,
            .seeking => dest.writeStr(":seeking")?,
            .buffering => dest.writeStr(":buffering")?,
            .stalled => dest.writeStr(":stalled")?,
            .muted => dest.writeStr(":muted")?,
            .volume_locked => dest.writeStr(":volume-locked")?,

            // https://fullscreen.spec.whatwg.org/#:fullscreen-pseudo-class
            .fullscreen prefix => {
                dest.writeChar(':')?;
                const vp = if (!dest.vendor_prefix.isEmpty())
                    bits.@"and"(css.VendorPrefix, dest.vendor_prefix, prefix).orNone()
                else
                    prefix;
                vp.toCss(dest)?;
                if (vp == css.VendorPrefix{ .webkit = true } || vp == css.VendorPrefix{ .moz = true }) {
                    dest.writeStr("full-screen")?;
                } else {
                    dest.writeStr("fullscreen")?;
                }
            },

            // https://drafts.csswg.org/selectors/#display-state-pseudos
            .open => dest.writeStr(":open")?,
            .closed => dest.writeStr(":closed")?,
            .modal => dest.writeStr(":modal")?,
            .picture_in_picture => dest.writeStr(":picture-in-picture")?,

            // https://html.spec.whatwg.org/multipage/semantics-other.html#selector-popover-open
            .popover_open => dest.writeStr(":popover-open")?,

            // https://drafts.csswg.org/selectors-4/#the-defined-pseudo
            .defined => dest.writeStr(":defined")?,

            // https://drafts.csswg.org/selectors-4/#location
            .any_link prefix => Helpers.writePrefixed(dest, prefix, "any-link")?,
            .link => dest.writeStr(":link")?,
            .local_link => dest.writeStr(":local-link")?,
            .target => dest.writeStr(":target")?,
            .target_within => dest.writeStr(":target-within")?,
            .visited => dest.writeStr(":visited")?,

            // https://drafts.csswg.org/selectors-4/#input-pseudos
            .enabled => dest.writeStr(":enabled")?,
            .disabled => dest.writeStr(":disabled")?,
            .read_only prefix => Helpers.writePrefixed(dest, prefix, "read-only")?,
            .read_write prefix => Helpers.writePrefixed(dest, prefix, "read-write")?,
            .placeholder_shown prefix => Helpers.writePrefixed(dest, prefix, "placeholder-shown")?,
            .default => dest.writeStr(":default")?,
            .checked => dest.writeStr(":checked")?,
            .indeterminate => dest.writeStr(":indeterminate")?,
            .blank => dest.writeStr(":blank")?,
            .valid => dest.writeStr(":valid")?,
            .invalid => dest.writeStr(":invalid")?,
            .in_range => dest.writeStr(":in-range")?,
            .out_of_range => dest.writeStr(":out-of-range")?,
            .required => dest.writeStr(":required")?,
            .optional => dest.writeStr(":optional")?,
            .user_valid => dest.writeStr(":user-valid")?,
            .user_invalid => dest.writeStr(":user-invalid")?,

            // https://html.spec.whatwg.org/multipage/semantics-other.html#selector-autofill
            .autofill prefix => Helpers.writePrefixed(dest, prefix, "autofill")?,

            .local selector => serializeSelector(selector.selector, dest, context, false)?,
            .global selector => {
                let css_module = dest.css_module;
                if (css_module != null) {
                    dest.css_module = null;
                }
                serializeSelector(selector.selector, dest, context, false)?;
                dest.css_module = css_module;
            },

            // https://webkit.org/blog/363/styling-scrollbars/
            .webkit_scrollbar s => {
                dest.writeStr(switch (s) {
                    .horizontal => ":horizontal",
                    .vertical => ":vertical",
                    .decrement => ":decrement",
                    .increment => ":increment",
                    .start => ":start",
                    .end => ":end",
                    .double_button => ":double-button",
                    .single_button => ":single-button",
                    .no_button => ":no-button",
                    .corner_present => ":corner-present",
                    .window_inactive => ":window-inactive",
                })?;
            },

            .lang => unreachable,
            .dir => unreachable,
            .custom name => {
                dest.writeChar(':')?;
                return dest.writeIdent(name.name, false);
            },
            .custom_function v => {
                dest.writeChar(':')?;
                dest.writeIdent(v.name, false)?;
                dest.writeChar('(')?;
                v.arguments.toCssRaw(dest)?;
                dest.writeChar(')')?;
            },
            .window_inactive => {
                dest.writeStr(":window-inactive")?;
            },
        }
    }

    static fn serializePseudoElement(
        pseudo_element: *const parser.PseudoElement,
        dest: *Printer,
        context: *const css.StyleContext?,
    ): PrintErr!void {
        const Helpers = SerializePseudoElementHelpers;
        // switch (pseudo_element.*) {
        //     // CSS2 pseudo elements support a single colon syntax in addition
        //     // to the more correct double colon for other pseudo elements.
        //     // We use that here because it's supported everywhere && is shorter.
        //     .after => try dest.writeStr(":after"),
        //     .before => try dest.writeStr(":before"),
        //     .marker => try dest.writeStr(":first-letter"),
        //     .selection => |prefix| Helpers.writePrefixed(dest, prefix, "selection"),
        //     .cue => dest.writeStr("::cue"),
        //     .cue_region => dest.writeStr("::cue-region"),
        //     .cue_function => |v| {
        //         dest.writeStr("::cue(");
        //         try serializeSelector(v.selector, dest, context, false);
        //         try dest.writeChar(')');
        //     },
        // }
        switch (pseudo_element.*) {
            // CSS2 pseudo elements support a single colon syntax in addition
            // to the more correct double colon for other pseudo elements.
            // We use that here because it's supported everywhere && is shorter.
            .after => dest.writeStr(":after")?,
            .before => dest.writeStr(":before")?,
            .first_line => dest.writeStr(":first-line")?,
            .first_letter => dest.writeStr(":first-letter")?,
            .marker => dest.writeStr("::marker")?,
            .selection prefix => Helpers.writePrefixed(dest, prefix, "selection")?,
            .cue => dest.writeStr("::cue")?,
            .cue_region => dest.writeStr("::cue-region")?,
            .cue_function v => {
                dest.writeStr("::cue(")?;
                serializeSelector(v.selector, dest, context, false)?;
                dest.writeChar(')')?;
            },
            .cue_region_function v => {
                dest.writeStr("::cue-region(")?;
                serializeSelector(v.selector, dest, context, false)?;
                dest.writeChar(')')?;
            },
            .placeholder prefix => {
                const vp = Helpers.writePrefix(dest, prefix)?;
                if (vp == css.VendorPrefix{ .webkit = true } || vp == css.VendorPrefix{ .ms = true }) {
                    dest.writeStr("input-placeholder")?;
                } else {
                    dest.writeStr("placeholder")?;
                }
            },
            .backdrop prefix => Helpers.writePrefixed(dest, prefix, "backdrop")?,
            .file_selector_button prefix => {
                const vp = Helpers.writePrefix(dest, prefix)?;
                if (vp == css.VendorPrefix{ .webkit = true }) {
                    dest.writeStr("file-upload-button")?;
                } else if (vp == css.VendorPrefix{ .ms = true }) {
                    dest.writeStr("browse")?;
                } else {
                    dest.writeStr("file-selector-button")?;
                }
            },
            .webkit_scrollbar s => {
                dest.writeStr(switch (s) {
                    .scrollbar => "::-webkit-scrollbar",
                    .button => "::-webkit-scrollbar-button",
                    .track => "::-webkit-scrollbar-track",
                    .track_piece => "::-webkit-scrollbar-track-piece",
                    .thumb => "::-webkit-scrollbar-thumb",
                    .corner => "::-webkit-scrollbar-corner",
                    .resizer => "::-webkit-resizer",
                })?;
            },
            .view_transition => dest.writeStr("::view-transition")?,
            .view_transition_group v => {
                dest.writeStr("::view-transition-group(")?;
                v.part.toCss(dest)?;
                dest.writeChar(')')?;
            },
            .view_transition_image_pair v => {
                dest.writeStr("::view-transition-image-pair(")?;
                v.part.toCss(dest)?;
                dest.writeChar(')')?;
            },
            .view_transition_old v => {
                dest.writeStr("::view-transition-old(")?;
                v.part.toCss(dest)?;
                dest.writeChar(')')?;
            },
            .view_transition_new v => {
                dest.writeStr("::view-transition-new(")?;
                v.part.toCss(dest)?;
                dest.writeChar(')')?;
            },
            .view_transition_group_children v => {
                dest.writeStr("::view-transition-group-children(")?;
                v.part.toCss(dest)?;
                dest.writeChar(')')?;
            },
            .details_content => dest.writeStr("::details-content")?,
            .picker_icon => dest.writeStr("::picker-icon")?,
            .checkmark => dest.writeStr("::checkmark")?,
            .picker_function v => {
                dest.writeStr("::picker(")?;
                v.identifier.toCss(dest)?;
                dest.writeChar(')')?;
            },
            .custom val => {
                dest.writeStr("::")?;
                return dest.writeIdent(val.name, false);
            },
            .custom_function v => {
                const name = v.name;
                dest.writeStr("::")?;
                dest.writeIdent(name, false)?;
                dest.writeChar('(')?;
                v.arguments.toCssRaw(dest)?;
                dest.writeChar(')')?;
            },
        }
    }

    const MAX_NESTING_EXPANSION: usize = 65_536;

    static fn serializeNesting(
        dest: *Printer,
        context: (*const css.StyleContext)?,
        position: NestingPosition,
    ): PrintErr!void {
        if (ctx := context) {
            dest.nesting_expansion_count += 1;
            if (dest.nesting_expansion_count > MAX_NESTING_EXPANSION) {
                return dest.newError(css.PrinterErrorKind.maximum_nesting_expansion, null);
            }
            // If there's only one simple selector, just serialize it directly.
            // Otherwise, use an :is() pseudo class.
            // Type selectors are only allowed at the start of a compound selector,
            // so use :is() if that is not the case.
            if (ctx.selectors.v.len() == 1 && fitsAt(ctx.selectors.v.at(0), position)) {
                // A `&` that leads the parent selector lands where this `&` does.
                serializeSelectorImpl(ctx.selectors.v.at(0), dest, ctx.parent, false, position)?;
            } else {
                dest.writeStr(":is(")?;
                serializeSelectorList(ctx.selectors.v.slice(), dest, ctx.parent, false)?;
                dest.writeChar(')')?;
            }
        } else {
            // `&` has no specificity, but only a browser with `@scope` is sure to have `:where()`.
            if (dest.targets.shouldCompileSame(.nesting)) {
                dest.writeStr(if (dest.in_scope_rule) ":where(:scope)" else ":scope")?;
            } else {
                dest.writeChar('&')?;
            }
        }
    }
}

pub struct tocss_servo {
    static fn toCss_SelectorList(
        selectors: []const parser.Selector,
        dest: *css.Printer,
    ): PrintErr!void {
        if (selectors.len == 0) {
            return;
        }

        tocss_servo.toCss_Selector(&selectors[0], dest)?;

        if (selectors.len > 1) {
            for (selector of selectors[1..]) {
                dest.writeStr(", ")?;
                tocss_servo.toCss_Selector(&selector, dest)?;
            }
        }
    }

    static fn toCss_Selector(
        selector: *const parser.Selector,
        dest: *css.Printer,
    ): PrintErr!void {
        // Compound selectors invert the order of their contents, so we need to
        // undo that during serialization.
        //
        // This two-iterator strategy involves walking over the selector twice.
        // We could do something more clever, but selector serialization probably
        // isn't hot enough to justify it, && the stringification likely
        // dominates anyway.
        //
        // NB: A parse-order iterator is a Rev<>, which doesn't expose as_slice(),
        // which we need for |split|. So we split by combinators on a match-order
        // sequence && then reverse.
        let combinators = CombinatorIter{ .sel = selector };
        let compound_selectors = CompoundSelectorIter{ .sel = selector };

        let combinators_exhausted = false;
        while (compound := compound_selectors.next()) {
            bun.debugAssert(!combinators_exhausted);

            // https://drafts.csswg.org/cssom/#serializing-selectors
            if (compound.len == 0) continue;

            // 1. If there is only one simple selector in the compound selectors
            //    which is a universal selector, append the result of
            //    serializing the universal selector to s.
            //
            // Check if `!compound{}` first--this can happen if we have
            // something like `... > ::before`, because we store `>` && `::`
            // both as combinators internally.
            //
            // If we are in this case, after we have serialized the universal
            // selector, we skip Step 2 && continue with the algorithm.
            let can_elide_namespace = true;
            let first_non_namespace: usize = 0;
            if (0 < compound.len) {
                switch (compound[0]) {
                    .explicit_any_namespace, .explicit_no_namespace, .namespace => {
                        can_elide_namespace = false;
                        first_non_namespace = 1;
                    },
                    .default_namespace => {
                        first_non_namespace = 1;
                    },
                    else => {},
                }
            }
            let perform_step_2 = true;
            const next_combinator = combinators.next();
            if (first_non_namespace == compound.len - 1) {
                // We have to be careful here, because if there is a
                // pseudo element "combinator" there isn't really just
                // the one simple selector. Technically this compound
                // selector contains the pseudo element selector as well
                // -- Combinator::PseudoElement, just like
                // Combinator::SlotAssignment, don't exist in the
                // spec.
                if (next_combinator == .pseudo_element && compound[first_non_namespace].asCombinator() == .slot_assignment) {
                    // do nothing
                } else if (compound[first_non_namespace] == .explicit_universal_type) {
                    // Iterate over everything so we serialize the namespace
                    // too.
                    for (simple of compound) {
                        tocss_servo.toCss_Component(&simple, dest)?;
                    }
                    // Skip step 2, which is an "otherwise".
                    perform_step_2 = false;
                } else {
                    // do nothing
                }
            }

            // 2. Otherwise, for each simple selector in the compound selectors
            //    that is not a universal selector of which the namespace prefix
            //    maps to a namespace that is not the default namespace
            //    serialize the simple selector && append the result to s.
            //
            // See https://github.com/w3c/csswg-drafts/issues/1606, which is
            // proposing to change this to match up with the behavior asserted
            // in cssom/serialize-namespaced-type-selectors.html, which the
            // following code tries to match.
            if (perform_step_2) {
                for (simple of compound) {
                    if (simple == .explicit_universal_type) {
                        // Can't have a namespace followed by a pseudo-element
                        // selector followed by a universal selector in the same
                        // compound selector, so we don't have to worry about the
                        // real namespace being in a different `compound`.
                        if (can_elide_namespace) {
                            continue;
                        }
                    }
                    tocss_servo.toCss_Component(&simple, dest)?;
                }
            }

            // 3. If this is not the last part of the chain of the selector
            //    append a single SPACE (U+0020), followed by the combinator
            //    ">", "+", "~", ">>", "||", as appropriate, followed by another
            //    single SPACE (U+0020) if the combinator was not whitespace, to
            //    s.
            if (c := next_combinator) {
                toCss_Combinator(&c, dest)?;
            } else {
                combinators_exhausted = true;
            }

            // 4. If this is the last part of the chain of the selector &&
            //    there is a pseudo-element, append "::" followed by the name of
            //    the pseudo-element, to s.
            //
            // (we handle this above)
        }
    }

    static fn toCss_Component(
        component: *const parser.Component,
        dest: *Printer,
    ): PrintErr!void {
        switch (component.*) {
            .combinator => |*c| toCss_Combinator(c, dest)?,
            .slotted => |*selector| {
                dest.writeStr("::slotted(")?;
                tocss_servo.toCss_Selector(selector, dest)?;
                dest.writeChar(')')?;
            },
            .part part_names => {
                dest.writeStr("::part(")?;
                let i: usize = 0;
                for (name of part_names) {
                    if (i != 0) {
                        dest.writeChar(' ')?;
                    }
                    css.IdentFns.toCss(name, dest)?;
                    i += 1;
                }
                dest.writeChar(')')?;
            },
            .pseudo_element => |*p| {
                p.toCss(dest)?;
            },
            .id s => {
                dest.writeChar('#')?;
                return dest.writeIdentOrRef(s, dest.css_module != null);
            },
            .class s => {
                dest.writeChar('.')?;
                return dest.writeIdentOrRef(s, dest.css_module != null);
            },
            .local_name local_name => {
                local_name.toCss(dest)?;
            },
            .explicit_universal_type => {
                dest.writeChar('*')?;
            },
            .default_namespace => {},

            .explicit_no_namespace => {
                dest.writeChar('|')?;
            },
            .explicit_any_namespace => {
                dest.writeStr("*|")?;
            },
            .namespace ns => {
                css.IdentFns.toCss(ns.prefix, dest)?;
                dest.writeChar('|')?;
            },
            .attribute_in_no_namespace_exists v => {
                dest.writeChar('[')?;
                css.IdentFns.toCss(v.local_name, dest)?;
                dest.writeChar(']')?;
            },
            .attribute_in_no_namespace v => {
                dest.writeChar('[')?;
                css.IdentFns.toCss(v.local_name, dest)?;
                v.operator.toCss(dest)?;
                css.CSSStringFns.toCss(&v.value, dest)?;
                switch (v.case_sensitivity) {
                    .case_sensitive, .ascii_case_insensitive_if_in_html_element_in_html_document => {},
                    .ascii_case_insensitive => dest.writeStr(" i")?,
                    .explicit_case_sensitive => dest.writeStr(" s")?,
                }
                dest.writeChar(']')?;
            },
            .attribute_other attr_selector => {
                attr_selector.toCss(dest)?;
            },
            // Pseudo-classes
            .root => {
                dest.writeStr(":root")?;
            },
            .empty => {
                dest.writeStr(":empty")?;
            },
            .scope => {
                dest.writeStr(":scope")?;
            },
            .host selector => {
                dest.writeStr(":host")?;
                if (sel := selector) {
                    const sel_val = sel;
                    dest.writeChar('(')?;
                    tocss_servo.toCss_Selector(&sel_val, dest)?;
                    dest.writeChar(')')?;
                }
            },
            .nth nth_data => {
                nth_data.writeStart(dest, nth_data.isFunction())?;
                if (nth_data.isFunction()) {
                    nth_data.writeAffine(dest)?;
                    dest.writeChar(')')?;
                }
            },
            .nth_of nth_of_data => {
                const nth_data = nth_of_data.nthData();
                nth_data.writeStart(dest, true)?;
                // A selector must be a function to hold An+B notation
                bun.debugAssert(nth_data.is_function);
                nth_data.writeAffine(dest)?;
                // Only :nth-child || :nth-last-child can be of a selector list
                bun.debugAssert(nth_data.ty == .child || nth_data.ty == .last_child);
                // The selector list should not be empty
                bun.debugAssert(nth_of_data.selectors.len != 0);
                dest.writeStr(" of ")?;
                tocss_servo.toCss_SelectorList(nth_of_data.selectors, dest)?;
                dest.writeChar(')')?;
            },
            .is, .where, .negation, .has, .any => {
                switch (component.*) {
                    .where => dest.writeStr(":where(")?,
                    .is => dest.writeStr(":is(")?,
                    .negation => dest.writeStr(":not(")?,
                    .has => dest.writeStr(":has(")?,
                    .any v => {
                        dest.writeChar(':')?;
                        v.vendor_prefix.toCss(dest)?;
                        dest.writeStr("any(")?;
                    },
                    else => unreachable,
                }
                tocss_servo.toCss_SelectorList(
                    switch (component.*) {
                        .where, .is, .negation, .has => |list| list,
                        .any v => v.selectors,
                        else => unreachable,
                    },
                    dest,
                )?;
                dest.writeStr(")")?;
            },
            .non_ts_pseudo_class => |*pseudo| {
                pseudo.toCss(dest)?;
            },
            .nesting => dest.writeChar('&')?,
        }
    }

    static fn toCss_Combinator(
        combinator: *const parser.Combinator,
        dest: *Printer,
    ): PrintErr!void {
        switch (combinator.*) {
            .child => dest.writeStr(" > ")?,
            .descendant => dest.writeStr(" ")?,
            .next_sibling => dest.writeStr(" + ")?,
            .later_sibling => dest.writeStr(" ~ ")?,
            .deep => dest.writeStr(" /deep/ ")?,
            .deep_descendant => {
                dest.writeStr(" >>> ")?;
            },
            .pseudo_element, .part, .slot_assignment => {},
        }
    }

    static fn toCss_PseudoElement(
        pseudo_element: *const parser.PseudoElement,
        dest: *Printer,
    ): PrintErr!void {
        switch (pseudo_element.*) {
            .before => dest.writeStr("::before")?,
            .after => dest.writeStr("::after")?,
        }
    }
}

pub fn shouldUnwrapIs(selectors: []const parser.Selector): bool {
    if (selectors.len == 1) {
        const first = selectors[0];
        if (!hasTypeSelector(&first) && isSimple(&first)) return true;
    }

    return false;
}

/// `:-webkit-any()` takes no combinators and always weighs (0,1,0) in Blink and WebKit, so a
/// copy of a lighter list such as `:is(span, p)` would outrank the `:is()` rule.
fn canDownlevelIsToAny(selectors: []const parser.Selector): bool {
    let max: u32 = 0;
    for (selector of selectors) {
        if (selector.hasCombinator()) return false;
        max = @max(max, selector.specificity());
    }
    const spec = parser.Specificity.fromU32(max);
    return spec.id_selectors > 0 || spec.class_like_selectors > 0;
}

fn hasTypeSelector(selector: *const parser.Selector): bool {
    let iter = selector.iterRawMatchOrder();
    let first = iter.next();

    if (isNamespace(first)) {
        return isTypeSelector(iter.next());
    }

    return isTypeSelector(first);
}

fn isNamespace(component: (parser.Component)?): bool {
    if (c := component) {
        return switch (c) {
            .explicit_any_namespace, .explicit_no_namespace, .namespace, .default_namespace => true,
            else => false,
        };
    }
    return false;
}

fn isTypeSelector(component: (parser.Component)?): bool {
    if (c := component) {
        return switch (c) {
            .local_name, .explicit_universal_type => true,
            else => false,
        };
    }
    return false;
}

fn isSimple(selector: *const parser.Selector): bool {
    let iter = selector.iterRawParseOrderFrom(0);
    while (component := iter.next()) {
        if (component.isCombinator()) return false;
    }
    return true;
}

struct CombinatorIter {
    sel: *const parser.Selector,
    i: usize = 0,

    /// Original source has this iterator defined like so:
    /// ```rs
    /// selector
    ///   .iter_raw_match_order() // just returns an iterator
    ///   .rev() // reverses the iterator
    ///   .filter_map(|x| x.as_combinator()) // returns only entries which are combinators
    /// ```
    fn next(*_): parser.Combinator? {
        while (_.i < _.sel.components.items.len) {
            defer _.i += 1;
            if (combinator := _.sel.components.items[_.sel.components.items.len - 1 - _.i].asCombinator()) {
                return combinator;
            }
        }
        return null;
    }
}
struct CompoundSelectorIter {
    sel: *const parser.Selector,
    i: usize = 0,

    /// This iterator is basically like doing `selector.components.splitByCombinator()`.
    ///
    /// For example:
    /// ```css
    /// div > p.class
    /// ```
    ///
    /// The iterator would return:
    /// ```
    /// First slice:
    /// .{
    ///   .{ .local_name = "div" }
    /// }
    ///
    /// Second slice:
    /// .{
    ///   .{ .local_name = "p" },
    ///   .{ .class = "class" }
    /// }
    /// ```
    ///
    /// BUT, the selectors are stored in reverse order, so this code needs to split the components backwards.
    ///
    /// Original source has this iterator defined like so:
    /// ```rs
    /// selector
    ///  .iter_raw_match_order()
    ///  .as_slice()
    ///  .split(|x| x.is_combinator()) // splits the slice into subslices by elements that match over the predicate
    ///  .rev() // reverse
    /// ```
    inline fn next(*_): ([]const parser.Component)? {
        // Since we iterating backwards, we convert all indices into "backwards form" by doing `_.sel.components.items.len - 1 - i`
        while (_.i < _.sel.components.items.len) {
            const next_index: usize? = next_index: {
                let j = _.i;
                while (j < _.sel.components.items.len) {
                    if (_.sel.components.items[_.sel.components.items.len - 1 - j].isCombinator()) break :next_index j;
                    j += 1;
                }
                break :next_index null;
            };
            if (combinator_index := next_index) {
                const start = if (combinator_index == 0) 0 else combinator_index - 1;
                const end = _.i;
                const slice = _.sel.components.items[_.sel.components.items.len - 1 - start .. _.sel.components.items.len - end];
                _.i = combinator_index + 1;
                return slice;
            }
            const slice = _.sel.components.items[0 .. _.sel.components.items.len - 1 - _.i + 1];
            _.i = _.sel.components.items.len;
            return slice;
        }
        return null;
    }
}

import bun from "bun";
const bits = bun.bits;

import std from "std";
const ArrayList = unsafe { std.ArrayListUnmanaged };
const Allocator = std.mem.Allocator;
