// Source: bun-v1.5.0 src/css/rules/mangle.rs | Eco: decouple
//! What `--minify-syntax` does to a list of rules, after esbuild's `mangleRules`.

import std from "std";
import pt from "../properties/property_table.cp";

const Printer = pt.Printer;
const PrintErr = pt.PrintErr;
const MAX_RECURSION_DEPTH: u32 = 256;
const MAX_MEDIA_LEVELS: usize = 4;
const MAX_SELECTORS: usize = 16;

pub struct Location { source_index: u32 = 0, line: u32 = 0, column: u32 = 0 }
pub struct LayerName { parts_count: usize = 0, fn appendFrom(*_, other: LayerName) { _.parts_count += other.parts_count; } }
pub struct Keyframe { declarations_empty: bool = false }
pub struct Selector { hash: u64 = 0, fn eql(other: Selector): bool { return _.hash == other.hash; } }

pub struct MediaList {
    query_hash: u64 = 0, never_matches_flag: bool = false,
    fn eql(other: MediaList): bool { return _.query_hash == other.query_hash && _.never_matches_flag == other.never_matches_flag; }
    fn neverMatches(): bool { return _.never_matches_flag; }
}
pub struct SelectorList {
    ptr: [*]Selector! = undefined, len_val: usize = 0, cap_val: usize = 0,
    static fn init(): SelectorList { return SelectorList{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn sliceMut(*_): []Selector {
        if (_.len_val == 0) { let empty: [0]Selector = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    ~init() { if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.cap_val = 0; _.len_val = 0; } }
}
pub struct KeyframesRule {
    ptr: [*]Keyframe! = undefined, len_val: usize = 0, cap_val: usize = 0,
    fn retainNonEmpty(*_) {
        let w: usize = 0; let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            const k = unsafe { _.ptr[i] };
            if (!k.declarations_empty) { unsafe { _.ptr[w] = k; } w += 1; }
        }
        _.len_val = w;
    }
    ~init() { if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.cap_val = 0; _.len_val = 0; } }
}
pub struct StyleRule {
    selectors: SelectorList, declarations_empty: bool = false, rules: CssRuleList, loc: Location,
    fn isEmpty(): bool { return _.declarations_empty && _.rules.isEmpty(); }
    ~init() { _.selectors.~init(); _.rules.~init(); }
}
pub struct MediaRule { query: MediaList, rules: CssRuleList, loc: Location, ~init() { _.rules.~init(); } }
pub struct BlockRule { rules: CssRuleList, loc: Location, ~init() { _.rules.~init(); } }
pub struct LayerBlockRule { name: LayerName? = null, rules: CssRuleList, loc: Location, ~init() { _.rules.~init(); } }
pub struct LayerStatementRule { single_name: LayerName? = null, count: usize = 0, loc: Location }

pub union(enum) CssRule {
    Style: StyleRule, Media: MediaRule, Supports: BlockRule, Container: BlockRule,
    MozDocument: BlockRule, Scope: BlockRule, StartingStyle: BlockRule,
    LayerBlock: LayerBlockRule, LayerStatement: LayerStatementRule, Keyframes: KeyframesRule,
    RemovableLeaf: Location, NonRemovable,

    fn loc(): Location? {
        return switch (_) {
            .Style r => r.loc, .Media r => r.loc, .Supports r => r.loc, .Container r => r.loc,
            .MozDocument r => r.loc, .Scope r => r.loc, .StartingStyle r => r.loc,
            .LayerBlock r => r.loc, .LayerStatement r => r.loc, .RemovableLeaf l => l, else => null,
        };
    }

    fn startIfRemovable(dest: *Printer): usize?!PrintErr {
        if (!_.isRemovable() || _.loc() == null) return null;
        return dest.bytesWritten();
    }
    fn isRemovable(): bool {
        return switch (_) {
            .Style r => r.rules.allRemovable(), .Media r => r.rules.allRemovable(),
            .Supports r => r.rules.allRemovable(), .Container r => r.rules.allRemovable(),
            .MozDocument r => r.rules.allRemovable(), .Scope r => r.rules.allRemovable(),
            .StartingStyle r => r.rules.allRemovable(),
            .Keyframes, .RemovableLeaf => true, .LayerBlock, .LayerStatement, .NonRemovable => false,
        };
    }
    ~init() {
        switch (_) {
            .Style *r => r.~init(), .Media *r => r.~init(), .Supports *r => r.~init(),
            .Container *r => r.~init(), .MozDocument *r => r.~init(), .Scope *r => r.~init(),
            .StartingStyle *r => r.~init(), .LayerBlock *r => r.~init(), .Keyframes *r => r.~init(),
            .LayerStatement, .RemovableLeaf, .NonRemovable => {},
        }
    }
}

/// Owned RAII rule list with deterministic cleanup (`~init()`).
pub struct CssRuleList {
    ptr: [*]CssRule! = undefined, len_val: usize = 0, cap_val: usize = 0,
    static fn init(): CssRuleList { return CssRuleList{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn push(*_, move rule: CssRule) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(CssRule, new_cap) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr[_.len_val] = move rule; }
        _.len_val += 1;
    }
    fn take(*_): CssRuleList {
        let out = CssRuleList{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = undefined; _.len_val = 0; _.cap_val = 0;
        return move out;
    }
    fn clear(*_) { let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { _.ptr[i].~init(); } } _.len_val = 0; }
    fn allRemovable(): bool {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) { if (!unsafe { _.ptr[i].isRemovable() }) return false; }
        return true;
    }
    ~init() { _.clear(); if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.cap_val = 0; } }
}

struct Context {
    depth: u32 = 0, enclosing_at_media: (*const MediaList!)? = null, outer_context: (*const Context!)? = null, is_in_style_rule: bool = false,
    fn isSafeToRecurse(): bool { return _.depth < MAX_RECURSION_DEPTH; }
    fn isInAtMedia(query: MediaList): bool {
        let cur_media = _.enclosing_at_media; let cur_outer = _.outer_context; let level: usize = 0;
        while (level < MAX_MEDIA_LEVELS) : (level += 1) {
            if (mp := cur_media) { if (unsafe { mp.eql(query) }) return true; } else break;
            if (op := cur_outer) { cur_media = unsafe { op.enclosing_at_media }; cur_outer = unsafe { op.outer_context }; } else break;
        }
        return false;
    }
}

pub fn mangleStyleSheet(rules: *CssRuleList) {
    mangleRules(rules, Context{ depth: 0, enclosing_at_media: null, outer_context: null, is_in_style_rule: false });
}

fn mangleRules(list: *CssRuleList, context: Context) {
    if (list.isEmpty() || !context.isSafeToRecurse()) return;
    if (context.enclosing_at_media != null && !context.is_in_style_rule) unwrapRepeatedAtMedia(list, context);
    let w: usize = 0; let i: usize = 0;
    while (i < list.len_val) : (i += 1) {
        let rule = unsafe { move list.ptr[i] };
        mangleContents(&rule, context);
        let keep = true;
        switch (rule) {
            .Style s => { keep = !s.isEmpty(); },
            .Media m => { keep = !m.rules.isEmpty() && !m.query.neverMatches(); },
            .Supports s => { keep = !s.rules.isEmpty(); },
            .LayerBlock *layer => {
                if (layer.rules.isEmpty()) {
                    if (!context.is_in_style_rule && layer.name != null) {
                        const nm = layer.name; const loc = layer.loc;
                        rule.~init();
                        rule = CssRule{ LayerStatement: LayerStatementRule{ single_name: nm, count: 1, loc: loc } };
                    } else { keep = layer.name != null; }
                }
            },
            else => {},
        }
        if (keep) { unsafe { list.ptr[w] = move rule; } w += 1; } else { rule.~init(); }
    }
    list.len_val = w;
}

/// From the outside in, so that a rule does not move again for each level around it.
fn unwrapRepeatedAtMedia(list: *CssRuleList, context: Context) {
    let has_repeated = false; let i: usize = 0;
    while (i < list.len_val) : (i += 1) {
        switch (unsafe { list.ptr[i] }) { .Media m => { if (context.isInAtMedia(m.query)) { has_repeated = true; break; } }, else => {} }
    }
    if (!has_repeated) return;
    let taken = list.take(); let j: usize = 0;
    while (j < taken.len_val) : (j += 1) {
        let rule = unsafe { move taken.ptr[j] };
        switch (rule) {
            .Media *m => {
                if (context.isInAtMedia(m.query)) {
                    let inner = m.rules.take();
                    unwrapRepeatedAtMedia(&inner, context);
                    let k: usize = 0;
                    while (k < inner.len_val) : (k += 1) { list.push(unsafe { move inner.ptr[k] }); }
                    inner.len_val = 0; rule.~init(); continue;
                }
            },
            else => {},
        }
        list.push(move rule);
    }
    taken.len_val = 0;
}

fn mangleContents(rule: *CssRule, context: Context) {
    let inner = context; inner.depth += 1;
    switch (rule) {
        .Keyframes *kf => kf.retainNonEmpty(),
        .Media *media => { inner.enclosing_at_media = unsafe { &media.query }; inner.outer_context = unsafe { &context }; mangleRules(&media.rules, inner); },
        .Style *style => { removeDuplicateSelectors(&style.selectors); inner.is_in_style_rule = true; mangleRules(&style.rules, inner); },
        .LayerBlock *layer => {
            mangleRules(&layer.rules, inner);
            if (layer.name != null && layer.rules.len_val == 1) {
                let only = unsafe { &layer.rules.ptr[0] };
                switch (only) {
                    .LayerBlock *inner_lb => {
                        if (inner_name := inner_lb.name) {
                            let merged = layer.name.?; merged.appendFrom(inner_name); layer.name = merged;
                            let lifted = inner_lb.rules.take(); layer.rules.clear(); layer.rules.~init(); layer.rules = move lifted;
                        }
                    },
                    .LayerStatement ls => {
                        if (ls.count == 1) { if (inner_name := ls.single_name) { let merged = layer.name.?; merged.appendFrom(inner_name); layer.name = merged; layer.rules.clear(); } }
                    },
                    else => {},
                }
            }
        },
        .Scope *b => mangleRules(&b.rules, inner), .Supports *b => mangleRules(&b.rules, inner),
        .Container *b => mangleRules(&b.rules, inner), .MozDocument *b => mangleRules(&b.rules, inner),
        .StartingStyle *b => mangleRules(&b.rules, inner), else => {},
    }
}

fn containsSelector(items: []const Selector, one: Selector): bool {
    for (other of items) { if (other.eql(one)) return true; }
    return false;
}

fn removeDuplicateSelectors(list: *SelectorList) {
    if (list.len_val > MAX_SELECTORS || list.len_val <= 1) return;
    let items = list.sliceMut(); let w: usize = 0; let i: usize = 0;
    while (i < items.len) : (i += 1) { if (!containsSelector(items[0..w], items[i])) { items[w] = items[i]; w += 1; } }
    list.len_val = w;
}
