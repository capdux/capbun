// Source: bun-v1.5.0 src/aot/modules/exports/asked.rs | Eco: decouple

import load_proj from "../../load/project.cp";
import failures_mod from "../failures.cp";
import interop_mod from "../interop.cp";

pub const FileId = load_proj.FileId;
pub const ModuleRef = failures_mod.ModuleRef;
pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const ImportPhase = interop_mod.ImportPhase;
pub const ExternalKind = interop_mod.ExternalKind;
pub const Atom = u32;
pub const ExprId = u32;
pub const SymbolId = u32;
pub const KNOWN_DEFAULT: u32 = 1;
pub const KNOWN_THEN: u32 = 2;
pub const KNOWN_ES_MODULE: u32 = 3;

pub enum DynamicStarTargets: u8 { Empty = 0, NonEmpty = 1 }
pub enum ResolutionKind: u8 { LiveName = 0, Other = 1 }
pub struct IndirectExportData { site: u32, name: Atom, has_written: bool }
pub union(enum) ExportEntry { Local: SymbolId, Indirect: IndirectExportData, Namespace: u32, ImportedNamespace: u32 }
pub struct OwnExportPair { name: Atom, entry: ExportEntry }
pub struct ExportEntries { file: FileId, own: []const OwnExportPair, stars_len: usize }
pub struct Stars {
    edges: []const []const u32,
    is_taken_by_star: []const bool,
    component_of: []const u32,
    components: []const []const usize,
    dynamic_targets: []const DynamicStarTargets,
}
pub struct IndexRange { start: u32, end: u32 }
pub union(enum) ScannedSite { Unresolved: void, Erased: void, Module: ModuleRef, Candidates: IndexRange, AllModules: void }
pub struct ImportSiteScan { kind: ImportSiteKind, scanned: ScannedSite }
pub struct ImportedItemEntry { symbol: SymbolId?, name: Atom?, phase: ImportPhase }
pub enum UnOp: u8 { Delete = 0, PreInc = 1, PreDec = 2, PostInc = 3, PostDec = 4, Other = 5 }
pub struct MemberKeyInfo { object: ExprId, name: Atom }
pub union(enum) Parent { Expr: ExprId, Other: void }
pub union(enum) UserExprKind { Unary: UnOp, AssignTarget: ExprId, CallCallee: ExprId, Other: void }

pub struct AskedNamesView {
    ctx: *!?,
    runs_tests: bool,
    runs_in_place: bool,
    files_are_named_out_of_sight: bool,
    mocks_any_module: bool,
    hands_on_any_module: bool,
    any_module_loads_again: bool,
    mocked_is_empty: bool,
    has_uncompiled_external: bool,
    module_exports_atom: Atom?,
    entry_points: []const FileId,
    compiled_files: []const FileId,
    table_file_fn: *const fn (*!?, ModuleRef): FileId?,
    captured_resolution_fn: *const fn (*!?, ModuleRef, Atom): ResolutionKind,
    scan_sites_fn: *const fn (*!?, FileId): ([]const ImportSiteScan)?,
    scan_spellings_fn: *const fn (*!?, FileId): []const ModuleRef,
    imported_items_fn: *const fn (*!?, FileId, u32): []const ImportedItemEntry,
    is_visible_to_eval_fn: *const fn (*!?, FileId, SymbolId): bool,
    implied_files_fn: *const fn (*!?, FileId): []const FileId,
    expr_count_fn: *const fn (*!?, FileId): u32,
    is_evaluated_ident_fn: *const fn (*!?, FileId, ExprId): bool,
    symbol_binding_fn: *const fn (*!?, FileId, ExprId): SymbolId?,
    bindings_without_expr_fn: *const fn (*!?, FileId): []const SymbolId,
    outermost_type_assertion_fn: *const fn (*!?, FileId, ExprId): ExprId,
    parent_of_expr_fn: *const fn (*!?, FileId, ExprId): Parent,
    member_key_fn: *const fn (*!?, FileId, ExprId): MemberKeyInfo?,
    has_dynamic_lookup_fn: *const fn (*!?, FileId, ExprId): bool,
    is_assignment_target_fn: *const fn (*!?, FileId, ExprId): bool,
    user_expr_kind_fn: *const fn (*!?, FileId, ExprId): UserExprKind,
}

struct SymbolComp { symbol: SymbolId, component: usize }
fn lessSymbolComp(_: void, a: SymbolComp, b: SymbolComp): bool { return a.symbol < b.symbol; }

fn findSymbolComp(items: []const SymbolComp, sym: SymbolId): usize? {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid].symbol == sym) return items[mid].component;
        if (items[mid].symbol < sym) lo = mid + 1 else hi = mid;
    }
    return null;
}

fn findTable(table_files: []const FileId, file: FileId): usize? {
    let lo: usize = 0;
    let hi: usize = table_files.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (table_files[mid].raw == file.raw) return mid;
        if (table_files[mid].raw < file.raw) lo = mid + 1 else hi = mid;
    }
    return null;
}

pub struct AskedNames {
    is_whole: std.array_list.Managed(bool),
    names: std.AutoHashMap(Atom, void),
    left_out: std.AutoHashMap(Atom, void),

    ~init() { _.is_whole.deinit(); _.names.deinit(); _.left_out.deinit(); }

    static fn everything(allocator: std.mem.Allocator, component_count: usize): AskedNames! {
        let is_whole = std.array_list.Managed(bool).init(allocator);
        errdefer is_whole.deinit();
        is_whole.resize(component_count)?;
        for (*w of is_whole.items) w.* = true;
        return AskedNames{
            is_whole: move is_whole,
            names: std.AutoHashMap(Atom, void).init(allocator),
            left_out: std.AutoHashMap(Atom, void).init(allocator),
        };
    }

    fn contains(component: usize, name: Atom): bool { return _.is_whole.items[component] || _.names.contains(name); }
    fn isWhole(component: usize): bool { return _.is_whole.items[component]; }

    static fn find(
        allocator: std.mem.Allocator, view: *const AskedNamesView, entries: []const ExportEntries,
        table_files: []const FileId, stars: *const Stars,
    ): AskedNames! {
        const comp_count = stars.components.len;
        const code_out_of_sight = (view.runs_in_place || view.files_are_named_out_of_sight) && view.has_uncompiled_external;
        let all_stars_empty = true;
        for (m of entries) { if (m.stars_len > 0) { all_stars_empty = false; break; } }
        if (all_stars_empty || view.runs_tests || view.mocks_any_module || view.hands_on_any_module
            || view.any_module_loads_again || code_out_of_sight || !view.mocked_is_empty) {
            return AskedNames.everything(allocator, comp_count);
        }

        let is_whole = std.array_list.Managed(bool).init(allocator);
        errdefer is_whole.deinit();
        is_whole.resize(comp_count)?;
        let comes_to_run = std.array_list.Managed(bool).init(allocator);
        defer comes_to_run.deinit();
        comes_to_run.resize(comp_count)?;
        let ci: usize = 0;
        while (ci < comp_count) : (ci += 1) {
            const is_dyn = stars.dynamic_targets[ci] != .Empty;
            is_whole.items[ci] = is_dyn;
            comes_to_run.items[ci] = is_dyn;
        }

        let names = std.AutoHashMap(Atom, void).init(allocator);
        errdefer names.deinit();
        names.put(KNOWN_THEN, {})?;
        names.put(KNOWN_ES_MODULE, {})?;
        if (ma := view.module_exports_atom) names.put(ma, {})?;

        let owners = std.AutoHashMap(Atom, u32).init(allocator);
        defer owners.deinit();
        let more_than_variables = std.AutoHashMap(Atom, void).init(allocator);
        defer more_than_variables.deinit();
        let handed_on = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
        defer { for (*h of handed_on.items) h.deinit(); handed_on.deinit(); }
        ci = 0;
        while (ci < comp_count) : (ci += 1) handed_on.append(std.array_list.Managed(u32).init(allocator))?;

        let table: usize = 0;
        while (table < entries.len) : (table += 1) {
            const module = entries[table];
            const sites = view.scan_sites_fn(view.ctx, module.file) ?? continue;
            const is_among_stars = module.stars_len > 0 || stars.is_taken_by_star[table];
            for (pair of module.own) {
                let is_variable = false;
                switch (pair.entry) {
                    .Local => is_variable = true,
                    .Indirect ind => {
                        names.put(ind.name, {})?;
                        const handing_on = @as(usize, stars.component_of[table]);
                        switch (sites[@as(usize, ind.site)].scanned) {
                            .Module target => {
                                if (comp := componentOf(view, table_files, stars, target)) {
                                    handed_on.items[handing_on].append(u32(comp))?;
                                } else {
                                    const may_yield = ind.has_written && module.stars_len > 0 && pair.name != KNOWN_DEFAULT && ind.name != KNOWN_DEFAULT;
                                    if (may_yield || view.captured_resolution_fn(view.ctx, target, ind.name) == .LiveName) comes_to_run.items[handing_on] = true;
                                }
                            },
                            else => {},
                        }
                    },
                    .Namespace site => switch (sites[@as(usize, site)].scanned) {
                        .Module target => { if (comp := componentOf(view, table_files, stars, target)) is_whole.items[comp] = true; },
                        else => {},
                    },
                    .ImportedNamespace site => switch (sites[@as(usize, site)].scanned) {
                        .Module target => { if (comp := componentOf(view, table_files, stars, target)) is_whole.items[comp] = true; },
                        else => {},
                    },
                }
                if (!is_variable) more_than_variables.put(pair.name, {})?;
                if (is_among_stars) {
                    const gop = owners.getOrPut(pair.name)?;
                    const had_owner = gop.found_existing;
                    gop.value_ptr.* = u32(table);
                    if (!is_variable || had_owner) names.put(pair.name, {})?;
                }
            }
        }

        for (ep of view.entry_points) {
            if (comp := componentOf(view, table_files, stars, ModuleRef{ File: ep })) is_whole.items[comp] = true;
        }

        let namespaces = std.array_list.Managed(SymbolComp).init(allocator);
        defer namespaces.deinit();
        let may_hold_objects = std.array_list.Managed(SymbolComp).init(allocator);
        defer may_hold_objects.deinit();

        for (file of view.compiled_files) {
            namespaces.clearRetainingCapacity();
            may_hold_objects.clearRetainingCapacity();
            const sites = view.scan_sites_fn(view.ctx, file) ?? continue;
            const spellings = view.scan_spellings_fn(view.ctx, file);
            for (s of sites) {
                const skip_kind = switch (s.kind) { .ExportStar, .ExportFrom => true, else => false };
                if (skip_kind) continue;
                switch (s.scanned) {
                    .Unresolved, .Erased => {},
                    .AllModules => { is_whole.deinit(); names.deinit(); return AskedNames.everything(allocator, comp_count); },
                    .Candidates range => {
                        for (mod_ref of spellings[@as(usize, range.start)..@as(usize, range.end)]) {
                            if (comp := componentOf(view, table_files, stars, mod_ref)) is_whole.items[comp] = true;
                        }
                    },
                    .Module target => switch (s.kind) {
                        .Import import_id => {
                            for (item of view.imported_items_fn(view.ctx, file, import_id)) {
                                if (iname := item.name) {
                                    names.put(iname, {})?;
                                    if (more_than_variables.contains(iname)) {
                                        if (sym := item.symbol) {
                                            if (comp := componentOf(view, table_files, stars, target)) may_hold_objects.append(SymbolComp{ symbol: sym, component: comp })?;
                                        }
                                    }
                                    continue;
                                }
                                const comp = componentOf(view, table_files, stars, target) ?? continue;
                                if (item.phase == .Evaluation) {
                                    if (sym := item.symbol) {
                                        if (!view.is_visible_to_eval_fn(view.ctx, file, sym)) {
                                            namespaces.append(SymbolComp{ symbol: sym, component: comp })?;
                                            continue;
                                        }
                                    }
                                }
                                is_whole.items[comp] = true;
                            }
                        },
                        else => { if (comp := componentOf(view, table_files, stars, target)) is_whole.items[comp] = true; },
                    },
                }
            }
            for (target of view.implied_files_fn(view.ctx, file)) {
                if (comp := componentOf(view, table_files, stars, ModuleRef{ File: target })) is_whole.items[comp] = true;
            }
            retainActive(&namespaces, is_whole.items, stars, entries);
            retainActive(&may_hold_objects, is_whole.items, stars, entries);
            const expr_count = view.expr_count_fn(view.ctx, file);
            if (may_hold_objects.items.len > 0) {
                std.mem.sort(SymbolComp, may_hold_objects.items, {}, lessSymbolComp);
                let ref_id: u32 = 0;
                while (ref_id < expr_count) : (ref_id += 1) {
                    if (!view.is_evaluated_ident_fn(view.ctx, file, ref_id)) continue;
                    const sym = view.symbol_binding_fn(view.ctx, file, ref_id) ?? continue;
                    if (comp := findSymbolComp(may_hold_objects.items, sym)) {
                        if (isObjectOfCalledMember(view, file, ref_id)) is_whole.items[comp] = true;
                    }
                }
            }
            if (namespaces.items.len > 0) {
                std.mem.sort(SymbolComp, namespaces.items, {}, lessSymbolComp);
                for (sym of view.bindings_without_expr_fn(view.ctx, file)) {
                    if (comp := findSymbolComp(namespaces.items, sym)) is_whole.items[comp] = true;
                }
                let ref_id: u32 = 0;
                while (ref_id < expr_count) : (ref_id += 1) {
                    if (!view.is_evaluated_ident_fn(view.ctx, file, ref_id)) continue;
                    const sym = view.symbol_binding_fn(view.ctx, file, ref_id) ?? continue;
                    if (name := findNameReadOff(view, file, ref_id)) {
                        if (name != KNOWN_ES_MODULE) {
                            if (findSymbolComp(namespaces.items, sym) != null) names.put(name, {})?;
                            continue;
                        }
                    }
                    if (comp := findSymbolComp(namespaces.items, sym)) is_whole.items[comp] = true;
                }
            }
        }

        let asking = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
        defer { for (*a of asking.items) a.deinit(); asking.deinit(); }
        ci = 0;
        while (ci < comp_count) : (ci += 1) asking.append(std.array_list.Managed(u32).init(allocator))?;
        ci = 0;
        while (ci < comp_count) : (ci += 1) {
            for (member of stars.components[ci]) {
                for (target of stars.edges[member]) asking.items[@as(usize, stars.component_of[@as(usize, target)])].append(u32(ci))?;
            }
            for (target of handed_on.items[ci].items) asking.items[@as(usize, target)].append(u32(ci))?;
        }

        let reached = std.array_list.Managed(usize).init(allocator);
        defer reached.deinit();
        ci = 0;
        while (ci < comp_count) : (ci += 1) {
            if (comes_to_run.items[ci]) {
                if (hasStars(stars, entries, ci)) is_whole.items[ci] = true;
                reached.append(ci)?;
            }
        }
        while (comp := reached.pop()) {
            for (above of asking.items[comp].items) {
                const au = @as(usize, above);
                if (!comes_to_run.items[au]) {
                    comes_to_run.items[au] = true;
                    if (hasStars(stars, entries, au)) is_whole.items[au] = true;
                    reached.append(au)?;
                }
            }
        }

        let followed = std.array_list.Managed(usize).init(allocator);
        defer followed.deinit();
        ci = 0;
        while (ci < comp_count) : (ci += 1) { if (is_whole.items[ci]) followed.append(ci)?; }
        while (comp := followed.pop()) {
            for (member of stars.components[comp]) {
                for (target of stars.edges[member]) {
                    const tc = @as(usize, stars.component_of[@as(usize, target)]);
                    if (!is_whole.items[tc]) { is_whole.items[tc] = true; followed.append(tc)?; }
                }
            }
            for (target of handed_on.items[comp].items) {
                const tc = @as(usize, target);
                if (!is_whole.items[tc]) { is_whole.items[tc] = true; followed.append(tc)?; }
            }
        }

        let left_out = std.AutoHashMap(Atom, void).init(allocator);
        errdefer left_out.deinit();
        let oit = owners.keyIterator();
        while (k := oit.next()) { if (!names.contains(k.*)) left_out.put(k.*, {})?; }
        return AskedNames{ is_whole: move is_whole, names: move names, left_out: move left_out };
    }
}

fn componentOf(view: *const AskedNamesView, table_files: []const FileId, stars: *const Stars, module: ModuleRef): usize? {
    const tf = view.table_file_fn(view.ctx, module) ?? return null;
    const table = findTable(table_files, tf) ?? return null;
    return @as(usize, stars.component_of[table]);
}

fn hasStars(stars: *const Stars, entries: []const ExportEntries, comp: usize): bool {
    for (member of stars.components[comp]) { if (entries[member].stars_len > 0) return true; }
    return false;
}

fn retainActive(list: *std.array_list.Managed(SymbolComp), is_whole: []const bool, stars: *const Stars, entries: []const ExportEntries) {
    let w: usize = 0;
    for (item of list.items) {
        if (!is_whole[item.component] && hasStars(stars, entries, item.component)) { list.items[w] = item; w += 1; }
    }
    list.items.len = w;
}

fn isObjectOfCalledMember(view: *const AskedNamesView, file: FileId, ref_id: ExprId): bool {
    const object = view.outermost_type_assertion_fn(view.ctx, file, ref_id);
    const member = switch (view.parent_of_expr_fn(view.ctx, file, object)) { .Expr e => e, .Other => return false };
    const mk = view.member_key_fn(view.ctx, file, member) ?? return false;
    if (mk.object != object) return false;
    const callee = view.outermost_type_assertion_fn(view.ctx, file, member);
    const user = switch (view.parent_of_expr_fn(view.ctx, file, callee)) { .Expr e => e, .Other => return false };
    return switch (view.user_expr_kind_fn(view.ctx, file, user)) { .CallCallee c => c == callee, else => false };
}

fn findNameReadOff(view: *const AskedNamesView, file: FileId, ref_id: ExprId): Atom? {
    const member = switch (view.parent_of_expr_fn(view.ctx, file, ref_id)) { .Expr e => e, .Other => return null };
    const mk = view.member_key_fn(view.ctx, file, member) ?? return null;
    const outermost = view.outermost_type_assertion_fn(view.ctx, file, member);
    if (mk.object != ref_id || view.has_dynamic_lookup_fn(view.ctx, file, ref_id) || view.is_assignment_target_fn(view.ctx, file, outermost)) return null;
    const user = switch (view.parent_of_expr_fn(view.ctx, file, outermost)) { .Expr e => e, .Other => return mk.name };
    const is_only_read = switch (view.user_expr_kind_fn(view.ctx, file, user)) {
        .Unary op => op == .Other,
        .AssignTarget t => t != outermost,
        .CallCallee c => c != outermost,
        .Other => true,
    };
    return if (is_only_read) mk.name else null;
}
