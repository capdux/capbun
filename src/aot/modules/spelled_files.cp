// Source: bun-v1.5.0 src/aot/modules/spelled_files.rs | Eco: decouple

import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";
import failures_mod from "./failures.cp";
import bindings_mod from "./bindings.cp";

pub const FileId = load_proj.FileId;
pub const SourceKind = load_sources.SourceKind;
pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const ImportSpecifier = bindings_mod.ImportSpecifier;
pub const Atom = u32;
pub const ExprId = u32;

const EMPTY_FILES: [0]FileId = [];

fn lastIndexOfByte(path: []const u8, needle: u8): usize? {
    let i = path.len;
    while (i > 0) { i -= 1; if (path[i] == needle) return i; }
    return null;
}

fn withoutExtension(path: []const u8): []const u8 {
    let name: usize = 0;
    if (slash := lastIndexOfByte(path, '/')) name = slash + 1;
    if (dot := lastIndexOfByte(path[name..], '.')) {
        if (dot > 0) return path[0 .. name + dot];
    }
    return path;
}

pub fn directoryOf(path: []const u8): []const u8 {
    const slash = lastIndexOfByte(path, '/') ?? 0;
    return path[0..slash];
}

pub struct TextThatSpellsFile { written_in: FileId, text: ExprId, spelled: FileId }
pub struct FilePair { importer: FileId, spelled: FileId }
pub struct ImportSiteInfo { kind: ImportSiteKind, specifier_node: ExprId, alternatives: []const ImportSpecifier }
pub union(enum) CodeAnswer { File: FileId, Other: void }
pub union(enum) ExprKind { String: Atom, Call: void, Other: void }
pub struct ParsedNamesInfo { loads_by_unknown_name: bool, unknown_names_at: []const u32, files_missing_at_build_empty: bool, builtins_loads_unknown_modules: bool }

pub struct SpelledFilesView {
    ctx: *!?,
    compiled_files: []const FileId,
    file_name_fn: *const fn (*!?, FileId): []const u8,
    parsed_names_fn: *const fn (*!?, FileId): ParsedNamesInfo?,
    import_sites_fn: *const fn (*!?, FileId): []const ImportSiteInfo,
    code_answers_fn: *const fn (*!?, FileId): ([]const CodeAnswer)?,
    is_compiled_fn: *const fn (*!?, FileId): bool,
    stores_require_fn: *const fn (*!?, FileId): bool,
    expr_count_fn: *const fn (*!?, FileId): u32,
    expr_kind_fn: *const fn (*!?, FileId, ExprId): ExprKind,
    call_const_string_fn: *const fn (*!?, FileId, ExprId): Atom?,
    is_dead_expr_fn: *const fn (*!?, FileId, ExprId): bool,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
    source_kind_fn: *const fn (*!?, FileId): SourceKind,
    runs_tests: bool,
    helpers_of_tests_name_files: bool,
    runs_in_place: bool,
    files_are_named_out_of_sight: bool,
    runs_code_out_of_sight: bool,
    texts_listed_ahead: ([]const TextThatSpellsFile)?,
}

struct SpellingIndex {
    allocator: std.mem.Allocator,
    map: std.StringHashMap(std.array_list.Managed(FileId)),

    static fn init(allocator: std.mem.Allocator): SpellingIndex {
        return SpellingIndex{ allocator: allocator, map: std.StringHashMap(std.array_list.Managed(FileId)).init(allocator) };
    }
    ~init() { let it = _.map.valueIterator(); while (v := it.next()) v.deinit(); _.map.deinit(); }
    fn add(*_, key: []const u8, file: FileId)! {
        const gop = _.map.getOrPut(key)?;
        if (!gop.found_existing) gop.value_ptr.* = std.array_list.Managed(FileId).init(_.allocator);
        gop.value_ptr.append(file)?;
    }
    fn get(key: []const u8): []const FileId {
        if (list := _.map.get(key)) return list.items;
        return EMPTY_FILES[0..0];
    }
}

fn indexBySpelling(allocator: std.mem.Allocator, view: *const SpelledFilesView, only_program: bool): SpellingIndex! {
    let index = SpellingIndex.init(allocator);
    errdefer index.~init();
    for (file of view.compiled_files) {
        if (only_program && view.source_kind_fn(view.ctx, file) != .Program) continue;
        const spelling = withoutExtension(view.file_name_fn(view.ctx, file));
        index.add(spelling, file)?;
        if (std.mem.endsWith(u8, spelling, "/index")) index.add(directoryOf(spelling), file)?;
    }
    return move index;
}

fn isHeldByNoPattern(view: *const SpelledFilesView, file: FileId, site: u32): bool {
    const sites = view.import_sites_fn(view.ctx, file);
    if (@as(usize, site) >= sites.len) return false;
    for (alt of sites[@as(usize, site)].alternatives) {
        switch (alt) { .OneOf, .Unknown => return true, .Constant, .Pattern => {} }
    }
    return false;
}

fn loadsByUnknownName(view: *const SpelledFilesView, file: FileId, check_pattern: bool): bool {
    if (source := view.parsed_names_fn(view.ctx, file)) {
        if (source.loads_by_unknown_name || !source.files_missing_at_build_empty || source.builtins_loads_unknown_modules) return true;
        for (site of source.unknown_names_at) {
            if (!check_pattern || isHeldByNoPattern(view, file, site)) return true;
        }
        return false;
    }
    return true;
}

fn requiresByUnknownName(view: *const SpelledFilesView, file: FileId): bool {
    const parsed = view.parsed_names_fn(view.ctx, file) ?? return false;
    if (parsed.builtins_loads_unknown_modules) return true;
    const sites = view.import_sites_fn(view.ctx, file);
    let all_import = true;
    for (site of parsed.unknown_names_at) {
        if (@as(usize, site) >= sites.len) { all_import = false; break; }
        switch (sites[@as(usize, site)].kind) { .ImportCall => {}, else => { all_import = false; break; } }
    }
    return !all_import || (parsed.loads_by_unknown_name && parsed.unknown_names_at.len == 0);
}

fn joinPath(allocator: std.mem.Allocator, dir: []const u8, rel: []const u8): (std.array_list.Managed(u8))! {
    let parts = std.array_list.Managed([]const u8).init(allocator);
    defer parts.deinit();
    let base_it = std.mem.splitScalar(u8, dir, '/');
    while (seg := base_it.next()) { if (seg.len > 0) parts.append(seg)?; }
    let rel_it = std.mem.splitScalar(u8, rel, '/');
    while (seg := rel_it.next()) {
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) { if (parts.items.len > 0) * = parts.pop(); } else parts.append(seg)?;
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (dir.len > 0 && dir[0] == '/') out.append('/')?;
    let i: usize = 0;
    while (i < parts.items.len) : (i += 1) {
        if (i > 0) out.append('/')?;
        out.appendSlice(parts.items[i])?;
    }
    return move out;
}

fn namesSomething(text: []const u8): bool {
    let it = std.mem.splitScalar(u8, text, '/');
    while (part := it.next()) {
        if (part.len > 0 && !std.mem.eql(u8, part, ".") && !std.mem.eql(u8, part, "..")) return true;
    }
    return false;
}

fn findFilesSpelledBy(
    allocator: std.mem.Allocator,
    view: *const SpelledFilesView,
    index: *const SpellingIndex,
    file: FileId,
): (std.array_list.Managed(TextThatSpellsFile))! {
    let found = std.array_list.Managed(TextThatSpellsFile).init(allocator);
    errdefer found.deinit();
    const directory = directoryOf(view.file_name_fn(view.ctx, file));
    const stores_require = view.stores_require_fn(view.ctx, file);
    const sites = view.import_sites_fn(view.ctx, file);
    let resolved = std.AutoHashMap(ExprId, void).init(allocator);
    defer resolved.deinit();
    for (site of sites) {
        const is_req = switch (site.kind) { .Require => true, else => false };
        if (!stores_require || !is_req) resolved.put(site.specifier_node, {})?;
    }
    const expr_count = view.expr_count_fn(view.ctx, file);
    let idx: u32 = 0;
    while (idx < expr_count) : (idx += 1) {
        const text_atom: Atom = switch (view.expr_kind_fn(view.ctx, file, idx)) {
            .String t => t,
            .Call => view.call_const_string_fn(view.ctx, file, idx) ?? continue,
            .Other => continue,
        };
        if (view.is_dead_expr_fn(view.ctx, file, idx)) continue;
        const text = view.atom_bytes_fn(view.ctx, text_atom);
        const has_prefix = std.mem.startsWith(u8, text, "./") || std.mem.startsWith(u8, text, "../") || std.mem.startsWith(u8, text, "/");
        if (!has_prefix || !namesSomething(text) || resolved.contains(idx)) continue;
        const trimmed_rel = if (std.mem.startsWith(u8, text, "/")) text[1..] else text;
        let joined = joinPath(allocator, directory, trimmed_rel)?;
        defer joined.deinit();
        const path = if (std.mem.endsWith(u8, joined.items, "/")) joined.items[0 .. joined.items.len - 1] else joined.items;
        const spellings: [2][]const u8 = [ path, withoutExtension(path) ];
        for (sp of spellings) {
            for (spelled of index.get(sp)) found.append(TextThatSpellsFile{ written_in: file, text: idx, spelled: spelled })?;
        }
    }
    if (answers := view.code_answers_fn(view.ctx, file)) {
        const n = @min(sites.len, answers.len);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const call_opt: ExprId? = switch (sites[i].kind) { .RequireResolve c => c, .ImportMetaResolve c => c, else => null };
            if (call := call_opt) {
                switch (answers[i]) {
                    .File res => {
                        if (view.is_compiled_fn(view.ctx, res) && !view.is_dead_expr_fn(view.ctx, file, call)) {
                            found.append(TextThatSpellsFile{ written_in: file, text: sites[i].specifier_node, spelled: res })?;
                        }
                    },
                    .Other => {},
                }
            }
        }
    }
    return move found;
}

pub fn findFilesThatUnknownNamesMayRequire(allocator: std.mem.Allocator, view: *const SpelledFilesView): (std.array_list.Managed(FileId))! {
    let any_req = false;
    for (file of view.compiled_files) { if (requiresByUnknownName(view, file)) { any_req = true; break; } }
    if (!any_req) return std.array_list.Managed(FileId).init(allocator);
    let out = std.array_list.Managed(FileId).init(allocator);
    errdefer out.deinit();
    let index = indexBySpelling(allocator, view, false)?;
    for (file of view.compiled_files) {
        let texts = findFilesSpelledBy(allocator, view, &index, file)?;
        for (t of texts.items) out.append(t.spelled)?;
    }
    return move out;
}

pub fn programLoadsByNameThatNoPatternHolds(view: *const SpelledFilesView): bool {
    for (file of view.compiled_files) {
        if (view.source_kind_fn(view.ctx, file) == .Program && loadsByUnknownName(view, file, true)) return true;
    }
    return false;
}

fn lessFilePair(_: void, a: FilePair, b: FilePair): bool {
    return if (a.importer.raw != b.importer.raw) a.importer.raw < b.importer.raw else a.spelled.raw < b.spelled.raw;
}

pub fn listWhatMadeNamesMayFind(
    allocator: std.mem.Allocator,
    texts: []const TextThatSpellsFile,
    require_in_bodies: []const FileId,
    found_by_name: []const FileId,
): (std.array_list.Managed(FilePair))! {
    let out = std.array_list.Managed(FilePair).init(allocator);
    errdefer out.deinit();
    for (t of texts) out.append(FilePair{ importer: t.written_in, spelled: t.spelled })?;
    for (file of require_in_bodies) {
        for (named of found_by_name) out.append(FilePair{ importer: file, spelled: named })?;
    }
    std.mem.sort(FilePair, out.items, {}, lessFilePair);
    let w: usize = 0;
    for (item of out.items) {
        if (w == 0 || out.items[w - 1].importer.raw != item.importer.raw || out.items[w - 1].spelled.raw != item.spelled.raw) {
            out.items[w] = item;
            w += 1;
        }
    }
    out.items.len = w;
    return move out;
}

pub fn isEveryFileFoundByName(view: *const SpelledFilesView): bool {
    if (view.runs_tests) return view.helpers_of_tests_name_files;
    return (view.runs_in_place || view.files_are_named_out_of_sight) && view.runs_code_out_of_sight;
}

pub fn findTextsThatSpellFiles(allocator: std.mem.Allocator, view: *const SpelledFilesView): ((std.array_list.Managed(TextThatSpellsFile))?)! {
    if (isEveryFileFoundByName(view)) return null;
    if (listed := view.texts_listed_ahead) {
        let copy = std.array_list.Managed(TextThatSpellsFile).init(allocator);
        errdefer copy.deinit();
        copy.appendSlice(listed)?;
        return move copy;
    }
    let any_unknown = false;
    for (file of view.compiled_files) { if (loadsByUnknownName(view, file, false)) { any_unknown = true; break; } }
    if (!any_unknown) return null;
    let index = indexBySpelling(allocator, view, true)?;
    let out = std.array_list.Managed(TextThatSpellsFile).init(allocator);
    errdefer out.deinit();
    for (file of view.compiled_files) {
        if (view.source_kind_fn(view.ctx, file) != .Program) continue;
        let texts = findFilesSpelledBy(allocator, view, &index, file)?;
        out.appendSlice(texts.items)?;
    }
    return move out;
}
