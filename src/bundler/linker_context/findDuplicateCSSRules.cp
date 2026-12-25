// Source: bun-v1.5.0 src/bundler/linker_context/findDuplicateCSSRules.rs | Eco: decouple
//! esbuild's `DeadRuleRemover`. Here two top-level rules are equal if they print the same.
import input_source_map from "../input_source_map.cp";

pub const OwnedBytes = input_source_map.OwnedBytes;
pub const OwnedList = input_source_map.OwnedList;

pub struct TextRange { start: usize = 0, end: usize = 0, fn len(): usize { return _.end - _.start; } }
pub struct PrintedRule { index: usize = 0, text: TextRange = TextRange{}, hash: u64 = 0 }
pub struct CssMapping { generated_offset: usize = 0, original_offset: usize = 0, source_index: u32 = 0 }

pub struct SourceMapChunk {
    vlq: OwnedBytes, should_ignore: bool = false,
    static fn init(): SourceMapChunk { return SourceMapChunk{ vlq: OwnedBytes.init(), should_ignore: false }; }
    ~init() { _.vlq.~init(); }
}

/// Goes with code that is not final yet: it has duplicate rules, no line limit and no source map.
pub struct RemovableRules {
    rules: OwnedList<PrintedRule>, mappings: OwnedList<CssMapping>,
    static fn init(): RemovableRules { return RemovableRules{ rules: OwnedList<PrintedRule>.init(), mappings: OwnedList<CssMapping>.init() }; }

    fn cutOutOf(*_, code: *OwnedBytes) {
        const rules = _.rules.slice();
        if (rules.len == 0) return;

        const src = code.slice();
        let compacted = OwnedBytes.init();
        compacted.reserve(src.len);
        let start: usize = 0;
        for (rule of rules) {
            if (rule.text.start > start && rule.text.start <= src.len) compacted.appendSlice(src[start..rule.text.start]);
            start = @min(rule.text.end, src.len);
        }
        if (start < src.len) compacted.appendSlice(src[start..]);
        code.~init();
        code.appendSlice(compacted.slice());

        let rule_idx: usize = 0;
        let removed: usize = 0;
        let write_idx: usize = 0;
        let mappings = _.mappings.sliceMut();
        for (mapping of mappings) {
            const offset = mapping.generated_offset;
            while (rule_idx < rules.len && rules[rule_idx].text.end <= offset) {
                removed += rules[rule_idx].text.len();
                rule_idx += 1;
            }
            let updated = mapping;
            updated.generated_offset -= removed;
            if (rule_idx >= rules.len || offset < rules[rule_idx].text.start) {
                mappings[write_idx] = updated;
                write_idx += 1;
            }
        }
        while (_.mappings.len() > write_idx) { * = _.mappings.pop(); }
    }

    ~init() { _.rules.~init(); _.mappings.~init(); }
}

pub struct PrintedCss {
    code: OwnedBytes,
    has_source_map: bool = false, source_map: SourceMapChunk,
    has_removable: bool = false, removable: RemovableRules,
    static fn init(): PrintedCss {
        return PrintedCss{
            code: OwnedBytes.init(), has_source_map: false, source_map: SourceMapChunk.init(),
            has_removable: false, removable: RemovableRules.init(),
        };
    }
    ~init() { _.code.~init(); _.source_map.~init(); _.removable.~init(); }
}

pub enum CompileResultKind: u8 { OkCss = 0, ErrCss = 1, Other = 2 }
pub struct CompileResult {
    kind: CompileResultKind = .Other, source_index: u32 = 0, css: PrintedCss,
    static fn init(): CompileResult { return CompileResult{ kind: .Other, source_index: 0, css: PrintedCss.init() }; }
    ~init() { _.css.~init(); }
}
pub struct CssImportOrder { source_index: u32 = 0, has_conditions: bool = false }

pub const RegenerateCssFn = *const fn (*!?, []const CssImportOrder, usize, []const PrintedRule, *CompileResult) bool;
pub const CssSourceMapChunkFn = *const fn (*!?, u32, []const u8, []const CssMapping, *SourceMapChunk) bool;
pub struct DedupeHooks {
    ctx: *!? = null, regenerate_fn: RegenerateCssFn? = null, css_source_map_chunk_fn: CssSourceMapChunkFn? = null,
}

struct SeenRule { hash: u64, text: []const u8 }

fn seenInsert(table: *OwnedList<SeenRule>, hash: u64, text: []const u8): ([]const u8)? {
    for (*slot of table.sliceMut()) {
        if (slot.hash == hash) { const prev = slot.text; slot.text = text; return prev; }
    }
    table.append(SeenRule{ hash: hash, text: text });
    return null;
}

/// Leaves only the rules that a later one repeats in each `RemovableRules`.
fn findDuplicates(order: []const CssImportOrder, results: []CompileResult) {
    let unconditional = OwnedList<SeenRule>.init();
    const count = @min(order.len, results.len);
    let idx: usize = count;
    while (idx > 0) {
        idx -= 1;
        const entry = order[idx];
        const result = *results[idx];
        if (result.kind != .OkCss || !result.css.has_removable) continue;
        const code = result.css.code.slice();
        let scoped = OwnedList<SeenRule>.init();
        const later = if (!entry.has_conditions) *unconditional else *scoped;
        const orig_rules = result.css.removable.rules.slice();
        later.reserve(orig_rules.len);
        let dupes = OwnedList<PrintedRule>.init();
        let r_idx: usize = orig_rules.len;
        while (r_idx > 0) {
            r_idx -= 1;
            const rule = orig_rules[r_idx];
            if (rule.text.start <= rule.text.end && rule.text.end <= code.len) {
                const text = code[rule.text.start..rule.text.end];
                if (prev := seenInsert(later, rule.hash, text)) {
                    if (std.mem.eql(u8, prev, text)) dupes.append(rule);
                }
            }
        }
        result.css.removable.rules.~init();
        result.css.removable.rules = OwnedList<PrintedRule>.init();
        let d_idx: usize = dupes.len();
        while (d_idx > 0) { d_idx -= 1; result.css.removable.rules.append(dupes.slice()[d_idx]); }
    }
}

pub fn removeDuplicateCssRules(order: []const CssImportOrder, results: []CompileResult, line_limit: usize, hooks: DedupeHooks) {
    findDuplicates(order, results);
    let i: usize = 0;
    while (i < results.len) : (i += 1) {
        const result = *results[i];
        if (result.kind != .OkCss || !result.css.has_removable) continue;
        result.css.has_removable = false;
        // Where a line breaks depends on the rules that are left.
        if (line_limit > 0) {
            if (regen := hooks.regenerate_fn) {
                let wrapped = CompileResult.init();
                if (regen(hooks.ctx, order, i, result.css.removable.rules.slice(), *wrapped) && wrapped.kind == .OkCss) {
                    result.~init();
                    result.kind = wrapped.kind;
                    result.source_index = wrapped.source_index;
                    result.css.code.appendSlice(wrapped.css.code.slice());
                    result.css.has_source_map = wrapped.css.has_source_map;
                    result.css.source_map.should_ignore = wrapped.css.source_map.should_ignore;
                    result.css.source_map.vlq.appendSlice(wrapped.css.source_map.vlq.slice());
                    continue;
                }
            }
        }
        result.css.removable.cutOutOf(*result.css.code);
        if (sm_fn := hooks.css_source_map_chunk_fn) {
            result.css.source_map.~init();
            result.css.source_map = SourceMapChunk.init();
            result.css.has_source_map = sm_fn(
                hooks.ctx, result.source_index, result.css.code.slice(),
                result.css.removable.mappings.slice(), *result.css.source_map,
            );
        }
        result.css.removable.~init();
        result.css.removable = RemovableRules.init();
    }
}
