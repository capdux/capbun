// Source: bun-v1.5.0 src/format/js/settled/mod.rs | Eco: standalone

import tree_mod from "./tree.cp";
import emit_mod from "./emit/mod.cp";
import stmt_mod from "./parser/statement.cp";

const Id = tree_mod.Id;
const K = tree_mod.K;
const NONE = tree_mod.NONE;
const Node = tree_mod.Node;
const Tree = tree_mod.Tree;
const Flag = tree_mod.Flag;
const OwnedList = tree_mod.OwnedList;
const ByteBuf = tree_mod.ByteBuf;
const Flavor = emit_mod.Flavor;
const Semicolons = emit_mod.Semicolons;
const Hole = emit_mod.Hole;
const LongLine = emit_mod.LongLine;
const ParseLanguage = stmt_mod.ParseLanguage;

pub const PLACEHOLDER = "__bun_fmt_settled__";

pub enum LineEnding: u8 { Lf, Crlf, Auto }
pub enum Verdict: u8 { Formatted, Reduced, Unknown }
pub enum ImportsMode: u8 { Checked, Kept }
pub enum Measured: u8 { Yes, AsBefore, Maybe }
pub enum OpenElision: u8 { None, Measured, Unmeasured }
pub enum CommentKind: u8 { Line, Block }

pub struct SettledComment {
    start: u32,
    end: u32,
    kind: CommentKind,
}

pub struct SettledCheckOptions {
    indent_width: u32 = 2,
    line_width: u32 = 80,
    use_tabs: bool = false,
    flavor: Flavor = .Prettier,
    semicolons: Semicolons = .Always,
    line_ending: LineEnding = .Lf,
    operator_position_start: bool = false,
    experimental_ternaries: bool = false,
    has_custom_parser: bool = false,
    has_range_or_cursor: bool = false,
    insert_pragma: bool = false,
    is_in_markdown: bool = false,
    has_mdx: bool = false,
    is_in_html_file: bool = false,
    has_html_root: bool = false,
    html_template_depth: u32 = 0,
    has_jsdoc: bool = false,
    has_tailwind_oxc_after: bool = false,
    has_tailwind: bool = false,
    has_debug_comments: bool = false,
    has_sort_imports: bool = false,
    sort_only_moves_imports: bool = true,
    sort_only_looks_at_imports: bool = false,
}

/// Consecutive statements that are already formatted.
pub struct Elision {
    start: u32,
    end: u32,
    has_comments: bool,
    has_module_syntax: bool,

    fn indentation(text: []const u8): []const u8 {
        const s: usize = @min(@as(usize, @intCast(_.start)), text.len);
        const before = text[0..s];
        let len: usize = 0;
        while (len < before.len && before[before.len - 1 - len] != '\n') : (len += 1) {}
        return before[before.len - len..];
    }

    fn aroundPlaceholder(semicolons: Semicolons): [2][]const u8 {
        const before: []const u8 = if (!_.has_module_syntax)
            ""
        else if (semicolons == .Always)
            "export {};\n"
        else
            "export {}\n";
        const after: []const u8 = if (!_.has_comments)
            (if (semicolons == .Always) ";" else "")
        else if (semicolons == .Always)
            "; //"
        else
            " //";
        return [before, after];
    }
}

/// Reusable scratch allocations across formatted files.
pub struct Scratch {
    tree: Tree = Tree.init(),
    holes: OwnedList<Hole> = OwnedList<Hole>.init(),
    printed: ByteBuf = ByteBuf.init(),
    elisions: OwnedList<Elision> = OwnedList<Elision>.init(),
    reduced: ByteBuf = ByteBuf.init(),
    lines: ByteBuf = ByteBuf.init(),
    has_skipped: bool = false,
    semicolons: Semicolons = .Always,
    has_carriage_returns: bool = false,
    are_imports_unsettled: bool = false,

    static fn init(): Scratch { return Scratch{}; }
    fn reducedSlice(): []const u8 { return _.reduced.slice(); }

    fn reduce(*_, text: []const u8): Verdict {
        _.reduced.clear();
        let at: usize = 0;
        for (elision of _.elisions.slice()) {
            const around = elision.aroundPlaceholder(_.semicolons);
            const es: usize = @min(@as(usize, @intCast(elision.start)), text.len);
            const kept = if (at <= es) text[at..es] else "";
            if (std.mem.indexOf(u8, kept, PLACEHOLDER) != null) return .Unknown;
            _.reduced.appendSlice(kept);
            _.reduced.appendSlice(around[0]);
            _.reduced.appendSlice(PLACEHOLDER);
            _.reduced.appendSlice(around[1]);
            at = @min(@as(usize, @intCast(elision.end)), text.len);
        }
        const rest = if (at <= text.len) text[at..] else "";
        _.reduced.appendSlice(rest);
        if (_.reduced.len() * 5 < text.len * 4 && std.mem.indexOf(u8, rest, PLACEHOLDER) == null) {
            return .Reduced;
        }
        return .Unknown;
    }

    /// Restores full formatted output by substituting original elided slices back for `PLACEHOLDER`.
    fn restore(
        text: []const u8,
        formatted: []const u8,
        placeholder_count: usize,
        has_placeholder_in_try: bool,
    ): ByteBuf? {
        if (placeholder_count != _.elisions.len() || has_placeholder_in_try) return null;
        if (std.mem.eql(u8, formatted, _.reduced.slice())) {
            let copy = ByteBuf.init();
            copy.appendSlice(text);
            return move copy;
        }
        if (_.has_skipped || _.has_carriage_returns) return null;

        let out = ByteBuf.init();
        let rest = formatted;
        for (elision of _.elisions.slice()) {
            const around = elision.aroundPlaceholder(_.semicolons);
            const idx = std.mem.indexOf(u8, rest, PLACEHOLDER) ?? return null;
            const kept_raw = rest[0..idx];
            const after_ph = rest[idx + PLACEHOLDER.len..];
            if (!std.mem.endsWith(u8, kept_raw, around[0])) return null;
            const kept = kept_raw[0..kept_raw.len - around[0].len];
            const indent = elision.indentation(text);
            if (!std.mem.endsWith(u8, kept, indent)) return null;
            const lines = kept[0..kept.len - indent.len];
            if (!(std.mem.endsWith(u8, lines, "\n") || out.len() + lines.len == 0)) return null;

            out.appendSlice(kept);
            const es: usize = @intCast(elision.start);
            const ee: usize = @intCast(elision.end);
            if (es > text.len || ee > text.len || es > ee) return null;
            out.appendSlice(text[es..ee]);
            if (!std.mem.startsWith(u8, after_ph, around[1])) return null;
            rest = after_ph[around[1].len..];
        }
        if (std.mem.indexOf(u8, rest, PLACEHOLDER) != null) return null;
        out.appendSlice(rest);
        return move out;
    }

    ~init() {
        _.tree.~init();
        _.holes.~init();
        _.printed.~init();
        _.elisions.~init();
        _.reduced.~init();
        _.lines.~init();
    }
}

pub fn areOptionsSupported(options: SettledCheckOptions): bool {
    return options.indent_width >= 1
        && options.indent_width <= 16
        && options.line_width <= 10_000
        && !options.operator_position_start
        && !options.experimental_ternaries
        && !options.has_custom_parser
        && !options.has_range_or_cursor
        && !options.insert_pragma
        && !options.is_in_markdown
        && !options.has_mdx
        && !options.is_in_html_file
        && !options.has_html_root
        && options.html_template_depth == 0
        && !options.has_jsdoc
        && !options.has_tailwind_oxc_after
        && !options.has_debug_comments;
}

pub fn languageOf(path: []const u8): ParseLanguage? {
    const dot = std.mem.lastIndexOfScalar(u8, path, '.') ?? return null;
    const ext = path[dot..];
    let lang: ParseLanguage = .Js;
    if (std.mem.eql(u8, ext, ".js") || std.mem.eql(u8, ext, ".jsx") || std.mem.eql(u8, ext, ".mjs")) {
        lang = .Js;
    } else if (std.mem.eql(u8, ext, ".cjs")) {
        lang = .Cjs;
    } else if (std.mem.eql(u8, ext, ".ts")) {
        lang = .Ts;
    } else if (std.mem.eql(u8, ext, ".tsx")) {
        lang = .Tsx;
    } else if (std.mem.eql(u8, ext, ".mts")) {
        lang = .Mts;
    } else if (std.mem.eql(u8, ext, ".cts")) {
        lang = .Cts;
    } else return null;

    let name_start: usize = 0;
    if (sep := std.mem.lastIndexOfAny(u8, path, "/\\")) { name_start = sep + 1; }
    const name = path[name_start..];
    if (stmt_mod.languageIsTypeScript(lang) && std.mem.indexOf(u8, name, ".d.") != null) {
        return if (std.mem.endsWith(u8, path, ".d.ts")) .Dts else null;
    }
    return lang;
}

pub fn isAllAscii(text: []const u8): bool {
    for (b of text) { if (b >= 0x80) return false; }
    return true;
}

pub fn isTextSupported(text: []const u8, is_ascii: bool): bool {
    const max_len: usize = @as(usize, std.math.maxInt(u32) / 4);
    if (text.len >= max_len || !std.mem.endsWith(u8, text, "\n")) return false;
    if (std.mem.indexOfAny(u8, text, "\x00\r\x7f") != null) return false;
    if (is_ascii) return true;
    if (!std.unicode.utf8ValidateSlice(text)) return false;
    if (std.mem.indexOf(u8, text, "\xe2\x80\xa8") != null) return false;
    if (std.mem.indexOf(u8, text, "\xe2\x80\xa9") != null) return false;
    return true;
}

/// False if the first block of a statement is indented in another style.
pub fn isIndentedAlike(text: []const u8, use_tabs: bool, indent_width: u32): bool {
    const at = std.mem.indexOf(u8, text, "{\n") ?? return true;
    const before = text[0..at];
    let line_start: usize = 0;
    if (nl := std.mem.lastIndexOfScalar(u8, before, '\n')) { line_start = nl + 1; }
    const inside = text[at + 2..];
    let count: usize = 0;
    while (count < inside.len && (inside[count] == ' ' || inside[count] == '\t')) : (count += 1) {}
    if (count == 0) return true;
    if (line_start < text.len && !std.ascii.isAlphabetic(text[line_start])) return true;
    if (use_tabs) return count == 1 && inside[0] == '\t';
    return count == @as(usize, @intCast(indent_width)) && inside[0] == ' ';
}

/// False if `comment` before the first token may be an invalid `/// <reference />`.
pub fn isKnownPragma(comment: SettledComment, src: []const u8): bool {
    const cs: usize = @min(@as(usize, @intCast(comment.start)), src.len);
    const ce: usize = @min(@as(usize, @intCast(comment.end)), src.len);
    if (cs > ce) return true;
    const text = src[cs..ce];
    if (!std.mem.startsWith(u8, text, "///")) return true;
    const trimmed = std.mem.trimLeft(u8, text[3..], " \t");
    if (!std.mem.startsWith(u8, trimmed, "<")) return true;
    const tag = trimmed[1..];
    if (tag.len < 9 || !std.ascii.eqlIgnoreCase(tag[0..9], "reference")) return true;

    const prefixes: [3][]const u8 = ["reference types=\"", "reference path=\"", "reference lib=\""];
    for (pref of prefixes) {
        if (std.mem.startsWith(u8, tag, pref) && std.mem.endsWith(u8, tag, "\" />")) {
            const val = tag[pref.len..tag.len - 4];
            return std.mem.indexOfScalar(u8, val, '"') == null;
        }
    }
    return false;
}

/// Converts CRLF sequences to LF into `out`, returning whether conversion was lossless.
pub fn pushCrlfAsLf(out: *ByteBuf, text: []const u8): bool {
    out.clear();
    let i: usize = 0;
    let cr_count: usize = 0;
    while (i < text.len) : (i += 1) {
        if (text[i] == '\r' && i + 1 < text.len && text[i + 1] == '\n') {
            cr_count += 1;
            continue;
        }
        out.push(text[i]);
    }
    let lf_count: usize = 0;
    for (b of out.slice()) { if (b == '\n') lf_count += 1; }
    return out.len() + lf_count == text.len && cr_count == lf_count;
}

/// State of checking a list of statements at a fixed indentation level.
pub struct StatementList {
    src: []const u8,
    indentation: []const u8,
    flavor: Flavor,
    at: u32,
    end: u32,
    next_comment: usize,
    is_at_line_start: bool = true,
    is_formatted: bool = true,
    measured: Measured = .AsBefore,
    elision: OpenElision = .None,

    static fn init(
        src: []const u8,
        start: u32,
        end: u32,
        next_comment: usize,
        use_tabs: bool,
        flavor: Flavor,
    ): StatementList? {
        const s: usize = @intCast(start);
        if (s > src.len) return null;
        const before = src[0..s];
        const blank: u8 = if (use_tabs) '\t' else ' ';
        let len: usize = 0;
        while (len < before.len && before[before.len - 1 - len] == blank) : (len += 1) {}
        const lines = before[0..before.len - len];
        if (lines.len > 0 && lines[lines.len - 1] != '\n') return null;
        return StatementList{
            src: src,
            indentation: before[before.len - len..],
            flavor: flavor,
            at: start,
            end: end,
            next_comment: next_comment,
        };
    }

    fn nextLine(*_, allows_empty_line: bool): bool {
        const pos: usize = @intCast(_.at);
        if (pos >= _.src.len || _.src[pos] != '\n') return false;
        let rest = _.src[pos + 1..];
        if (allows_empty_line && rest.len > 0 && rest[0] == '\n') {
            rest = rest[1..];
        }
        if (!std.mem.startsWith(u8, rest, _.indentation)) return false;
        const after_ind = rest[_.indentation.len..];
        _.at = @intCast(_.src.len - after_ind.len);
        return true;
    }

    fn consumeComment(*_, comment: SettledComment): bool {
        if (comment.start != _.at) return false;
        _.at = comment.end;
        _.next_comment += 1;
        return true;
    }

    fn upToStatement(*_, start: u32, comments: []const SettledComment): bool {
        while (_.at != start) {
            if (_.next_comment >= comments.len) return false;
            const c = comments[_.next_comment];
            if (!_.consumeComment(c)) return false;
            if (!_.nextLine(true)) return false;
            const s: usize = @intCast(start);
            if (c.kind != .Line && s < _.src.len && (_.src[s] == '(' || _.src[s] == '`')) return false;
        }
        return true;
    }

    fn afterStatement(*_, end: u32, is_last: bool, comments: []const SettledComment): bool {
        _.at = end;
        while (_.next_comment < comments.len && comments[_.next_comment].start < end) {
            _.next_comment += 1;
        }
        const e: usize = @intCast(end);
        if (end == _.end) {
            if (e >= _.src.len) return false;
            const tail = _.src[e..];
            return tail[0] == '\n' || (tail.len >= 3 && tail[0] == ' ' && tail[1] == '/' && tail[2] == '/');
        }
        if (e < _.src.len && _.src[e] == ' ') {
            _.at += 1;
            if (_.next_comment >= comments.len || comments[_.next_comment].kind != .Line) return false;
            if (!_.consumeComment(comments[_.next_comment])) return false;
        }
        if (!is_last) return _.nextLine(true);
        while (_.at != _.end) {
            if (!_.nextLine(true)) return false;
            if (_.next_comment >= comments.len) return false;
            if (!_.consumeComment(comments[_.next_comment])) return false;
        }
        return true;
    }

    fn onlyComments(*_, comments: []const SettledComment): bool {
        while (true) {
            if (_.next_comment >= comments.len) return false;
            if (!_.consumeComment(comments[_.next_comment])) return false;
            if (_.at == _.end) return true;
            if (!_.nextLine(false)) return false;
        }
    }
}

/// Checks whether the failure rate exceeds the settled fast-path budget.
pub fn hasFailedTooOften(failures: u32, successes: u32): bool {
    return failures > 4 + successes / 2;
}

/// Metadata for an unchanged import recorded during settled file checking.
pub struct PrintedImport {
    source: []const u8,
    is_side_effect: bool,
    is_type_only: bool,
    has_default: bool,
    has_namespace: bool,
    has_named: bool,
}

/// Tracks contiguous unchanged imports to verify sort-imports order stability.
pub struct UnchangedImports {
    items: OwnedList<PrintedImport> = OwnedList<PrintedImport>.init(),
    empty_lines: u32 = 0,
    comment_count: u32 = 0,
    unsettled: bool = false,

    static fn init(): UnchangedImports { return UnchangedImports{}; }
    fn isEmpty(): bool { return _.items.len() == 0; }
    fn emptyLine(*_) { _.empty_lines += 1; }
    fn comment(*_) { _.comment_count += 1; }

    fn addImport(*_, imp: PrintedImport) {
        _.items.push(imp);
    }

    fn isOrdered(): bool {
        if (_.unsettled) return false;
        const slice = _.items.slice();
        if (slice.len <= 1) return true;
        let i: usize = 1;
        while (i < slice.len) : (i += 1) {
            if (std.mem.order(u8, slice[i - 1].source, slice[i].source) == .gt) {
                return false;
            }
        }
        return true;
    }

    fn reset(*_) {
        _.items.clear();
        _.empty_lines = 0;
        _.comment_count = 0;
        _.unsettled = false;
    }

    ~init() {
        _.items.deinit();
    }
}

/// Records an import node into `UnchangedImports`, preserving empty-line and comment boundaries.
pub fn addImport(
    imports: *UnchangedImports,
    src: []const u8,
    tree: Tree,
    comments: []const SettledComment,
    gap: u32,
    import_node: Node,
): bool {
    if (!imports.isEmpty()) {
        for (c of comments) {
            if (c.start < gap) continue;
            if (c.start >= import_node.start) break;
            const cs: usize = @min(@as(usize, @intCast(c.start)), src.len);
            if (std.mem.endsWith(u8, src[0..cs], "\n\n")) {
                imports.emptyLine();
            }
            imports.comment();
        }
        const is: usize = @min(@as(usize, @intCast(import_node.start)), src.len);
        if (std.mem.endsWith(u8, src[0..is], "\n\n")) {
            imports.emptyLine();
        }
    }
    const source = tree.node(import_node.d);
    const ss: usize = @intCast(source.start);
    const se: usize = @intCast(source.end);
    if (ss > se || se > src.len) return false;
    imports.addImport(PrintedImport{
        source: src[ss..se],
        is_side_effect: import_node.op == .Str,
        is_type_only: import_node.has(Flag.TYPE_ONLY),
        has_default: import_node.a != NONE,
        has_namespace: import_node.b != NONE,
        has_named: tree.node(import_node.c).len > 0,
    });
    return true;
}

/// Printer outcome flags needed by the settled statement checker.
pub struct PrintOutcome {
    measured_group_fits: bool = false,
    has_placeholder_after_flat_line_break: bool = false,
    has_placeholder_in_try: bool = false,
}

/// Callback hooks connecting `Checker` to the emitter and printer without cyclic imports.
pub struct EmitterBridge {
    ctx: *!? = null,
    compare_statement: *const fn (*!?, Id): u8 = &defaultCompareStatement,
    follow_statement: *const fn (*!?, Id, []const u8): u8 = &defaultFollowStatement,
    write_and_print: *const fn (*!?, Id, []const u8, usize, *ByteBuf, *PrintOutcome): bool = &defaultWriteAndPrint,
    hole_of: *const fn (*!?, Id): Hole = &defaultHoleOf,

    static fn defaultCompareStatement(_ctx: *!?, _id: Id): u8 { return 0; }
    static fn defaultFollowStatement(_ctx: *!?, _id: Id, _indent: []const u8): u8 { return 0; }
    static fn defaultWriteAndPrint(_ctx: *!?, _id: Id, _indent: []const u8, _first_hole: usize, _out: *ByteBuf, _outcome: *PrintOutcome): bool { return false; }
    static fn defaultHoleOf(_ctx: *!?, owner: Id): Hole { return Hole{ owner: owner, start: 0, end: 0 }; }
}

/// Sorts and deduplicates holes in `holes[first_hole..]` by `start` offset.
pub fn normalizeHoles(holes: *OwnedList<Hole>, first_hole: usize) {
    let slice = holes.sliceMut();
    if (slice.len <= first_hole + 1) return;
    let sorted = true;
    let i: usize = first_hole + 1;
    while (i < slice.len) : (i += 1) {
        if (slice[i - 1].start >= slice[i].start) {
            sorted = false;
            break;
        }
    }
    if (sorted) return;
    // Insertion sort on the small per-statement hole slice.
    let j: usize = first_hole + 1;
    while (j < slice.len) : (j += 1) {
        const key = slice[j];
        let k = j;
        while (k > first_hole && slice[k - 1].start > key.start) : (k -= 1) {
            slice[k] = slice[k - 1];
        }
        slice[k] = key;
    }
    // Deduplicate adjacent identical starts in-place.
    let write: usize = first_hole + 1;
    let read: usize = first_hole + 1;
    while (read < slice.len) : (read += 1) {
        if (slice[read].start != slice[write - 1].start) {
            slice[write] = slice[read];
            write += 1;
        }
    }
    holes.truncate(write);
}

/// Compares `printed` output against `src[start..end]` with `PLACEHOLDER` holes spliced out.
pub fn comparePrintedWithHoles(
    src: []const u8,
    printed_in: []const u8,
    start_at: usize,
    end_at: usize,
    holes: []const Hole,
): bool {
    let at = start_at;
    let printed = printed_in;
    for (h of holes) {
        const hs: usize = @intCast(h.start);
        const he: usize = @intCast(h.end);
        if (at > hs || hs > src.len || he > src.len) return false;
        const before = src[at..hs];
        if (!std.mem.startsWith(u8, printed, before)) return false;
        printed = printed[before.len..];
        if (!std.mem.startsWith(u8, printed, PLACEHOLDER)) return false;
        printed = printed[PLACEHOLDER.len..];
        at = he;
    }
    if (at > end_at || end_at > src.len) return false;
    return std.mem.eql(u8, printed, src[at..end_at]);
}

/// Checks whether a comment is inert (cannot affect formatting of surrounding statements).
pub fn isInertComment(c: SettledComment, src: []const u8, flavor: Flavor): bool {
    if (isKnownPragma(c, src)) return false;
    if (flavor == .Prettier) {
        const s: usize = @min(@as(usize, @intCast(c.start)), src.len);
        const e: usize = @min(@as(usize, @intCast(c.end)), src.len);
        if (s < e) {
            const text = src[s..e];
            if (std.mem.indexOf(u8, text, "prettier-ignore") != null) return false;
            if (std.mem.indexOf(u8, text, "oxfmt-ignore") != null) return false;
        }
    }
    return true;
}

/// Collects direct child block/body/case owners inside `id` in source order for hole checking.
pub fn collectListOwners(tree: Tree, id: Id): OwnedList<Id> {
    let rev_owners = OwnedList<Id>.init();
    const start = tree.node(id).start;
    let skips_from: u32 = std.math.maxInt(u32);
    let inner: u32 = @intCast(id);
    while (inner >= 1) : (inner -= 1) {
        const n = tree.node(inner);
        if (n.start < start) break;
        if (n.start >= skips_from) continue;
        switch (n.kind) {
            .Block, .Body, .Case => {
                skips_from = n.start;
                if (n.len > 0) rev_owners.push(inner);
            },
            .Template, .Params, .Extends, .ModuleBlock, .Decorators => {
                skips_from = n.start;
            },
            else => {},
        }
    }
    let out = OwnedList<Id>.init();
    let i = rev_owners.len();
    while (i > 0) {
        i -= 1;
        out.push(rev_owners.slice()[i]);
    }
    return move out;
}

/// Statement-level settledness checker mirroring Rust `Checker<'a, 't>`.
pub struct Checker {
    src: []const u8,
    tree: *Tree,
    comments: []const SettledComment,
    long_lines: []const LongLine,
    next_comment: usize = 0,
    flavor: Flavor = .Prettier,
    use_tabs: bool = false,
    has_sort_imports: bool = false,
    has_given_up: bool = false,
    has_stand_ins: bool = false,
    has_group: bool = false,
    exact: u8 = 0,
    holes: *OwnedList<Hole>,
    printed: *ByteBuf,
    elisions: *OwnedList<Elision>,
    bridge: EmitterBridge = EmitterBridge{},
    counts: [2]u32 = [0, 0],

    fn hasFailedTooOften(): bool {
        return _.counts[0] > 4 + _.counts[1] / 2;
    }

    fn allInertBetween(lo: u32, hi: u32): bool {
        for (c of _.comments) {
            if (c.start < lo) continue;
            if (c.start >= hi) break;
            if (!isInertComment(c, _.src, _.flavor)) return false;
        }
        return true;
    }

    /// Checks a single statement `id` inside `list`, recording elisions on match.
    fn item(*_, list: *StatementList, id: Id, next: u32?) {
        const node = _.tree.node(id);
        const first_elision = _.elisions.len();
        const gap = list.at;
        const starts_well = list.is_at_line_start && list.upToStatement(node.start, _.comments);
        let measured: Measured? = null;
        if (starts_well) {
            measured = _.statement(id, list.indentation);
        } else {
            _.counts[0] += 1;
            if (_.allInertBetween(gap, node.start)) {
                _.listsIn(id);
            }
        }
        if (_.next_comment > list.next_comment) {
            list.next_comment = _.next_comment;
        }
        let next_not_semi = true;
        if (ns := next) {
            const ns_idx: usize = @intCast(ns);
            next_not_semi = ns_idx >= list.src.len || list.src[ns_idx] != ';';
        }
        const ends_well = list.afterStatement(node.end, next == null, _.comments) && next_not_semi;
        list.is_at_line_start = ends_well;
        if (!ends_well) {
            list.at = node.end;
        }
        if (!ends_well || measured == null) {
            list.is_formatted = false;
            list.elision = .None;
            return;
        }
        const m = measured ?? .AsBefore;
        if (m != .AsBefore) {
            list.measured = m;
        }
        _.elisions.truncate(first_elision);
        if (node.kind == .Directive) return;

        const elision: OpenElision = if (m == .Yes || (m == .AsBefore && list.elision == .Measured))
            .Measured
        else
            .Unmeasured;
        const can_end_here = elision == .Measured || list.indentation.len == 0;
        const effective_kind: K = if (node.kind == .Decorated) _.tree.kind(node.b) else node.kind;
        const has_module_syntax = list.indentation.len == 0 && (
            effective_kind == .Import ||
            effective_kind == .Export ||
            effective_kind == .ExportAll ||
            effective_kind == .ExportDefault ||
            effective_kind == .ExportNamed
        );
        const el_len = _.elisions.len();
        if (el_len > 0 && list.elision != .None) {
            list.elision = elision;
            if (can_end_here) {
                const last = &_.elisions.sliceMut()[el_len - 1];
                if (list.next_comment > 0 && list.next_comment - 1 < _.comments.len) {
                    if (_.comments[list.next_comment - 1].start > last.start) {
                        last.has_comments = true;
                    }
                }
                if (has_module_syntax) last.has_module_syntax = true;
                last.end = node.end;
            }
        } else if (can_end_here) {
            list.elision = elision;
            _.elisions.push(Elision{
                start: gap,
                end: node.end,
                has_comments: gap < node.start || node.has(Flag.COMMENT),
                has_module_syntax: has_module_syntax,
            });
        }
    }

    /// Checks whether statement `id` is already formatted.
    fn statement(*_, id: Id, indentation: []const u8): Measured? {
        const node = _.tree.node(id);
        if (node.kind == .Import && node.parent != NONE && _.has_sort_imports) {
            return null;
        }
        while (_.long_lines.len > 0 && _.long_lines[0].end <= node.start) {
            _.long_lines = _.long_lines[1..];
        }
        const long_lines = _.long_lines;
        const no_long = long_lines.len == 0 || long_lines[0].start >= node.end;
        if (no_long && !node.has(Flag.MULTILINE | Flag.COMMENT | Flag.UNSURE)) {
            const cmp = unsafe { _.bridge.compare_statement(_.bridge.ctx, id) };
            if (cmp != 0) {
                _.counts[1] += 1;
                return if (cmp == 2) .Yes else .AsBefore;
            }
        }
        const first_hole = _.holes.len();
        let outcome = PrintOutcome{};
        let has_group = false;
        if (!_.withoutHoles(id, indentation, &outcome, &has_group)) {
            _.counts[0] += 1;
            _.holes.truncate(first_hole);
            if (_.allInertBetween(node.start, node.end)) {
                _.listsIn(id);
            }
            return null;
        }
        _.counts[1] += 1;
        const holes_end = _.holes.len();
        let is_formatted = true;
        let is_measured_in_holes = true;
        let idx = first_hole;
        while (idx < holes_end) : (idx += 1) {
            const h = _.holes.slice()[idx];
            if (hm := _.hole(h)) {
                if (hm == .Yes) {
                    // measured
                } else if (hm == .AsBefore && !outcome.has_placeholder_after_flat_line_break) {
                    // measured as before
                } else {
                    is_measured_in_holes = false;
                }
            } else {
                is_formatted = false;
            }
        }
        if (!is_measured_in_holes) {
            const hole_slice = _.holes.slice()[first_hole..holes_end];
            for (ll of long_lines) {
                if (ll.start >= node.end) break;
                if (hole_slice.len > 0 && hole_slice[0].end < ll.end) {
                    let inside = false;
                    for (hs of hole_slice) {
                        if (hs.start < ll.end && ll.end <= hs.end) {
                            inside = true;
                            break;
                        }
                    }
                    if (!inside) {
                        is_formatted = false;
                        break;
                    }
                }
            }
        }
        _.holes.truncate(first_hole);
        if (!is_formatted) return null;
        const is_measured = has_group && is_measured_in_holes && outcome.measured_group_fits;
        return if (is_measured) .Yes else .Maybe;
    }

    fn withoutHoles(*_, id: Id, indentation: []const u8, outcome: *PrintOutcome, has_group: *bool): bool {
        if (_.tree.node(id).has(Flag.UNSURE)) return false;
        const first_hole = _.holes.len();
        const follow = unsafe { _.bridge.follow_statement(_.bridge.ctx, id, indentation) };
        if (follow != 0) {
            _.has_given_up = false;
            outcome.* = PrintOutcome{ measured_group_fits: true };
            has_group.* = follow == 2;
            return true;
        }
        if (_.has_given_up) return false;
        if (!_.printAndCompare(id, indentation, first_hole, outcome)) {
            if (!_.has_stand_ins || _.has_given_up) return false;
            _.exact = 1;
            const retry = _.printAndCompare(id, indentation, first_hole, outcome);
            _.exact = 0;
            if (!retry) return false;
        }
        if (outcome.has_placeholder_in_try) return false;
        has_group.* = _.has_group;
        return true;
    }

    fn printAndCompare(*_, id: Id, indentation: []const u8, first_hole: usize, outcome: *PrintOutcome): bool {
        _.holes.truncate(first_hole);
        _.printed.clear();
        const ok = unsafe { _.bridge.write_and_print(_.bridge.ctx, id, indentation, first_hole, _.printed, outcome) };
        if (!ok || _.has_given_up) return false;
        normalizeHoles(_.holes, first_hole);
        const node = _.tree.node(id);
        const ns: usize = @intCast(node.start);
        if (ns < indentation.len) return false;
        return comparePrintedWithHoles(
            _.src,
            _.printed.slice(),
            ns - indentation.len,
            @intCast(node.end),
            _.holes.slice()[first_hole..],
        );
    }

    fn hole(*_, h: Hole): Measured? {
        while (_.next_comment < _.comments.len && _.comments[_.next_comment].start < h.start) {
            _.next_comment += 1;
        }
        let stmts = OwnedList<Id>.init();
        for (sid of _.tree.list(h.owner)) {
            stmts.push(sid);
        }
        const list_opt = StatementList.init(_.src, h.start, h.end, _.next_comment, _.flavor, _.use_tabs);
        if (list_opt == null) {
            for (sid of stmts.slice()) {
                _.listsIn(sid);
            }
            return null;
        }
        let list = list_opt ?? return null;
        const sl = stmts.slice();
        if (sl.len == 0) {
            return if (list.onlyComments(_.comments)) .AsBefore else null;
        }
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (_.hasFailedTooOften()) return null;
            const next_start: u32? = if (i + 1 < sl.len) _.tree.node(sl[i + 1]).start else null;
            _.item(&list, sl[i], next_start);
        }
        const last = sl[sl.len - 1];
        if (_.tree.kind(last) == .Directive && _.tree.node(h.owner).has(Flag.COMMENT)) {
            return null;
        }
        return if (list.is_formatted) list.measured else null;
    }

    /// Checks statement lists nested inside an unformatted node `id`.
    fn listsIn(*_, id: Id) {
        let owners = collectListOwners(_.tree.*, id);
        for (owner of owners.slice()) {
            const h = unsafe { _.bridge.hole_of(_.bridge.ctx, owner) };
            * = _.hole(h);
        }
    }
}
