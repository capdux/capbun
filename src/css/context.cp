// Source: bun-v1.5.0 src/css/context.rs | Eco: standalone
import css from "./css_parser.zig";

const MediaRule = css.css_rules.media.MediaRule;
const MediaQuery = css.media_query.MediaQuery;
const MediaCondition = css.media_query.MediaCondition;
const MediaList = css.media_query.MediaList;
const MediaFeature = css.media_query.MediaFeature;
const MediaFeatureId = css.media_query.MediaFeatureId;

const UnparsedProperty = css.css_properties.custom.UnparsedProperty;

/// The declarations of a rule that is generated next to the style rule in hand.
pub struct StagedDeclarations {
    declarations: ArrayList(css.Property) = {},
    important_declarations: ArrayList(css.Property) = {},

    fn list(*_, important: bool): *ArrayList(css.Property) { return if (important) &_.important_declarations else &_.declarations; }
    fn isEmpty(): bool { return _.declarations.items.len == 0 && _.important_declarations.items.len == 0; }
    fn clear(*_) { _.declarations.clearRetainingCapacity(); _.important_declarations.clearRetainingCapacity(); }
    fn append(*_, allocator: Allocator, other: *StagedDeclarations) {
        bun.handleOom(_.declarations.appendSlice(allocator, other.declarations.items));
        bun.handleOom(_.important_declarations.appendSlice(allocator, other.important_declarations.items));
        other.clear();
    }
    fn deinit(*_, allocator: Allocator) {
        css.deepDeinit(css.Property, allocator, &_.declarations);
        css.deepDeinit(css.Property, allocator, &_.important_declarations);
    }
    fn resetItems(*_, allocator: Allocator) {
        for (*item of _.declarations.items) item.deinit(allocator);
        for (*item of _.important_declarations.items) item.deinit(allocator);
        _.clear();
    }
}

pub struct SupportsEntry {
    condition: css.SupportsCondition,
    declarations: ArrayList(css.Property),
    important_declarations: ArrayList(css.Property),
    decl_indices: ArrayList(usize?) = {},
    important_decl_indices: ArrayList(usize?) = {},

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.condition.deinit(allocator);
        css.deepDeinit(css.Property, allocator, &_.declarations);
        css.deepDeinit(css.Property, allocator, &_.important_declarations);
        _.decl_indices.deinit(allocator);
        _.important_decl_indices.deinit(allocator);
    }
}

pub enum DeclarationContext {
    none,
    style_rule,
    keyframes,
    style_attribute,
}

pub struct PropertyHandlerContext {
    allocator: Allocator,
    targets: css.targets.Targets,
    is_important: bool,
    supports: ArrayList(SupportsEntry),
    ltr: StagedDeclarations,
    rtl: StagedDeclarations,
    dark: StagedDeclarations,
    context: DeclarationContext,
    unused_symbols: *const std.StringArrayHashMapUnmanaged(void),

    static fn new(
        allocator: Allocator,
        targets: css.targets.Targets,
        unused_symbols: *const std.StringArrayHashMapUnmanaged(void),
    ): PropertyHandlerContext {
        return PropertyHandlerContext{
            allocator: allocator,
            targets: targets,
            is_important: false,
            supports: {},
            ltr: {},
            rtl: {},
            dark: {},
            context: DeclarationContext.none,
            unused_symbols: unused_symbols,
        };
    }

    fn child(context: DeclarationContext): PropertyHandlerContext {
        return PropertyHandlerContext{
            allocator: _.allocator,
            targets: _.targets,
            is_important: false,
            supports: {},
            ltr: {},
            rtl: {},
            dark: {},
            context: context,
            unused_symbols: _.unused_symbols,
        };
    }

    fn addDarkRule(*_, allocator: Allocator, property: css.Property) {
        bun.handleOom(_.dark.list(_.is_important).append(allocator, property));
    }

    fn addLogicalRule(*_, allocator: Allocator, ltr: css.Property, rtl: css.Property) {
        _.ltr.list(_.is_important).append(allocator, ltr) catch unreachable;
        _.rtl.list(_.is_important).append(allocator, rtl) catch unreachable;
    }

    /// Whether `getSupportsRules` or `getAdditionalRules` would build a rule.
    fn hasStagedRules(): bool {
        return _.supports.items.len > 0 || !_.ltr.isEmpty() || !_.rtl.isEmpty() || !_.dark.isEmpty();
    }

    /// The `:dir()` rules print after the rule, so they would beat the `all` that resets them.
    fn removeLogicalRules(*_) {
        if (_.context == DeclarationContext.style_rule) {
            _.ltr.clear();
            _.rtl.clear();
        }
    }

    fn shouldCompileLogical(feature: css.compat.Feature): bool {
        // Don't convert logical properties in style attributes because
        // our fallbacks rely on extra rules to define --ltr and --rtl.
        if (_.context == DeclarationContext.style_attribute) return false;

        return _.targets.shouldCompileLogical(feature);
    }

    fn getSupportsRules(
        *_,
        comptime T: type,
        style_rule: *const css.StyleRule(T),
    ): ArrayList(css.CssRule(T)) {
        if (_.supports.items.len == 0) {
            return {};
        }

        const CssRuleT = css.CssRule(T);
        const SupportsRuleT = css.SupportsRule(T);
        const CssRuleListT = css.CssRuleList(T);
        const StyleRuleT = css.StyleRule(T);
        const CssRuleArrayListT = ArrayList(CssRuleT);
        let dest = CssRuleArrayListT.initCapacity(
            _.allocator,
            _.supports.items.len,
        ) catch e => bun.handleOom(e);

        for (*entry of _.supports.items) {
            dest.appendAssumeCapacity(CssRuleT{
                supports: SupportsRuleT{
                    condition: entry.condition.deepClone(_.allocator),
                    rules: CssRuleListT{
                        v: v: {
                            let v = bun.handleOom(CssRuleArrayListT.initCapacity(_.allocator, 1));

                            v.appendAssumeCapacity({ style: StyleRuleT{
                                selectors: style_rule.selectors.deepClone(_.allocator),
                                vendor_prefix: css.VendorPrefix{ none: true },
                                declarations: css.DeclarationBlock{
                                    declarations: css.deepClone(css.Property, _.allocator, &entry.declarations),
                                    important_declarations: css.deepClone(css.Property, _.allocator, &entry.important_declarations),
                                },
                                rules: {},
                                loc: style_rule.loc,
                            } });

                            break :v v;
                        },
                    },
                    loc: style_rule.loc,
                },
            });
        }

        return dest;
    }

    fn getAdditionalRules(
        comptime T: type,
        style_rule: *const css.StyleRule(T),
    ): ArrayList(css.CssRule(T)) {
        // TODO: :dir/:lang raises the specificity of the selector. Use :where to lower it?
        const CssRuleT = css.CssRule(T);
        const StyleRuleT = css.StyleRule(T);
        const MediaRuleT = MediaRule(T);
        const CssRuleArrayListT = ArrayList(CssRuleT);
        const MediaQueryList = ArrayList(MediaQuery);
        let dest = CssRuleArrayListT{};

        if (!_.ltr.isEmpty()) {
            _.getAdditionalRulesHelper(T, "ltr", "ltr", style_rule, &dest);
        }

        if (!_.rtl.isEmpty()) {
            _.getAdditionalRulesHelper(T, "rtl", "rtl", style_rule, &dest);
        }

        if (!_.dark.isEmpty()) {
            dest.append(_.allocator, CssRuleT{
                media: MediaRuleT{
                    query: MediaList{
                        media_queries: brk: {
                            let list = MediaQueryList.initCapacity(
                                _.allocator,
                                1,
                            ) catch e => bun.handleOom(e);

                            list.appendAssumeCapacity(MediaQuery{
                                qualifier: null,
                                media_type: .all,
                                condition: MediaCondition{
                                    feature: MediaFeature{
                                        plain: {
                                            name: { standard: MediaFeatureId.@"prefers-color-scheme" },
                                            value: { ident: { v: "dark" } },
                                        },
                                    },
                                },
                            });

                            break :brk list;
                        },
                    },
                    rules: brk: {
                        let list: css.CssRuleList(T) = {};

                        list.v.append(_.allocator, CssRuleT{
                            style: StyleRuleT{
                                selectors: style_rule.selectors.deepClone(_.allocator),
                                vendor_prefix: css.VendorPrefix{ none: true },
                                declarations: css.DeclarationBlock{
                                    declarations: css.deepClone(css.Property, _.allocator, &_.dark.declarations),
                                    important_declarations: css.deepClone(css.Property, _.allocator, &_.dark.important_declarations),
                                },
                                rules: {},
                                loc: style_rule.loc,
                            },
                        }) catch e => bun.handleOom(e);

                        break :brk list;
                    },
                    loc: style_rule.loc,
                },
            }) catch e => bun.handleOom(e);
        }

        return dest;
    }
    fn getAdditionalRulesHelper(
        comptime T: type,
        comptime dir: []const u8,
        comptime decls: []const u8,
        sty: *const css.StyleRule(T),
        dest: *ArrayList(css.CssRule(T)),
    ) {
        let selectors = sty.selectors.deepClone(_.allocator);
        for (*selector of selectors.v.slice_mut()) {
            const direction = @field(css.selector.parser.Direction, dir);
            selector.append(_.allocator, if (_.targets.isCompatible(.dir_selector))
                css.Component{
                    non_ts_pseudo_class: css.PseudoClass{
                        dir: { direction: direction },
                    },
                }
            else
                css.selector.downlevelDir(_.allocator, direction, _.targets));
        }

        const StyleRuleT = css.StyleRule(T);
        const rule = StyleRuleT{
            selectors: selectors,
            vendor_prefix: css.VendorPrefix{ none: true },
            declarations: css.DeclarationBlock{
                declarations: css.deepClone(css.Property, _.allocator, &@field(_, decls).declarations),
                important_declarations: css.deepClone(css.Property, _.allocator, &@field(_, decls).important_declarations),
            },
            rules: {},
            loc: sty.loc,
        };

        bun.handleOom(dest.append(_.allocator, { style: rule }));
    }

    fn reset(*_) {
        for (*supp of _.supports.items) {
            supp.deinit(_.allocator);
        }
        _.supports.clearRetainingCapacity();

        _.ltr.resetItems(_.allocator);
        _.rtl.resetItems(_.allocator);
        _.dark.resetItems(_.allocator);
    }

    const SupportsEntryPtr = *SupportsEntry;

    fn addConditionalProperty(*_, condition: css.SupportsCondition, property: css.Property) {
        _.addConditionalPropertyAt(condition, property, null);
    }

    fn addConditionalPropertyAt(*_, condition: css.SupportsCondition, property: css.Property, index: usize?) {
        if (_.context != DeclarationContext.style_rule) return;

        let found_idx: usize? = null;
        for (i of 0.._.supports.items.len) {
            if (condition.eql(&_.supports.items[i].condition)) {
                found_idx = @as(usize, @intCast(i));
                break;
            }
        }
        if (idx := found_idx) {
            const entry = &_.supports.items[idx];
            if (_.is_important) {
                bun.handleOom(entry.important_declarations.append(_.allocator, property));
                bun.handleOom(entry.important_decl_indices.append(_.allocator, index));
            } else {
                bun.handleOom(entry.declarations.append(_.allocator, property));
                bun.handleOom(entry.decl_indices.append(_.allocator, index));
            }
        } else {
            const PropList = ArrayList(css.Property);
            const IdxList = ArrayList(usize?);
            let important_declarations = PropList{};
            let declarations = PropList{};
            let important_decl_indices = IdxList{};
            let decl_indices = IdxList{};
            if (_.is_important) {
                bun.handleOom(important_declarations.append(_.allocator, property));
                bun.handleOom(important_decl_indices.append(_.allocator, index));
            } else {
                bun.handleOom(declarations.append(_.allocator, property));
                bun.handleOom(decl_indices.append(_.allocator, index));
            }
            _.supports.append(_.allocator, SupportsEntry{
                condition: condition,
                declarations: declarations,
                important_declarations: important_declarations,
                decl_indices: decl_indices,
                important_decl_indices: important_decl_indices,
            }) catch e => bun.handleOom(e);
        }
    }

    fn moveUnparsedFallbacks(*_, src_idx: usize, dst_idx: usize) {
        let write_entry: usize = 0;
        let read_entry: usize = 0;
        while (read_entry < _.supports.items.len) : (read_entry += 1) {
            let entry = &_.supports.items[read_entry];
            let props = if (_.is_important) &entry.important_declarations else &entry.declarations;
            let idxs = if (_.is_important) &entry.important_decl_indices else &entry.decl_indices;

            let w: usize = 0;
            let r: usize = 0;
            while (r < props.items.len) : (r += 1) {
                const idx = idxs.items[r];
                if (idx == dst_idx) {
                    props.items[r].deinit(_.allocator);
                    continue;
                }
                if (w != r) props.items[w] = props.items[r];
                idxs.items[w] = if (idx == src_idx) dst_idx else idx;
                w += 1;
            }
            props.items.len = w;
            idxs.items.len = w;

            if (entry.declarations.items.len == 0 && entry.important_declarations.items.len == 0) {
                entry.deinit(_.allocator);
                continue;
            }
            if (write_entry != read_entry) _.supports.items[write_entry] = _.supports.items[read_entry];
            write_entry += 1;
        }
        _.supports.items.len = write_entry;
    }

    fn addUnparsedFallbacks(*_, unparsed: *UnparsedProperty) {
        _.addUnparsedFallbacksAt(unparsed, 0);
    }

    /// `index` is where `unparsed` goes in the list of declarations.
    fn addUnparsedFallbacksAt(*_, unparsed: *UnparsedProperty, index: usize) {
        if (_.context != DeclarationContext.style_rule && _.context != DeclarationContext.style_attribute) {
            return;
        }

        const fallbacks = unparsed.value.getFallbacks(_.allocator, _.targets);

        for (condition_and_fallback of fallbacks.slice()) {
            _.addConditionalPropertyAt(condition_and_fallback[0], css.Property{
                unparsed: UnparsedProperty{
                    property_id: unparsed.property_id.deepClone(_.allocator),
                    value: condition_and_fallback[1],
                },
            }, index);
        }
    }
}

import bun from "bun";

const ArrayList = unsafe { std.ArrayListUnmanaged };
const Allocator = std.mem.Allocator;
